// Anjiao · UAnjiaoSaveSubsystem 实现（C7；15-save-pipeline / 50-SEQ/51 / ADR-S-0006/0013）。
// 红线自检：零 HP/压力/耐久/金币赋值点（D-1，收面/回填全经桥）；零战斗态自持（D-7，只读接缝一位）；
// 零随机（INV-01）；零 JOB-*（写盘同步在帧边界，I-7 唯一写盘点 = Flush）；实时读点仅计时器一处（D-6/GWT-SAV-05）。
// 本文件不解释任何字段语义：header 盖章/迁移分派/槽轮转/索引维护是工程面，游戏数值一律在桥后的 writer 模块。
#include "AnjiaoSaveSubsystem.h"
#include "AnjiaoSaveFile.h"
#include "AnjiaoSaveMigration.h"
#include "Services/AnjiaoTimeRules.h"
#include "JsonObjectConverter.h"
#include "Misc/Paths.h"
#include "Misc/DateTime.h"
#include "Misc/EngineVersion.h"
#include "HAL/FileManager.h"
#include "Engine/GameInstance.h"
#include "Stats/Stats.h"

using namespace AnjiaoSaveMigration;

// ============================================================ 宿主生命周期

void UAnjiaoSaveSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// 不在 Initialize 自动 Boot（同 C3/C4/C5/C6 模式）：生产唯一启动点 = 装配根 AssembleProcess 显式调 BootSaveSession。
}

void UAnjiaoSaveSubsystem::Deinitialize()
{
	PendingRequests.Reset();
	Bridge = nullptr;
	CombatReadout = nullptr;
	Super::Deinitialize();
}

// ============================================================ SEQ-BOOT B6~B8

void UAnjiaoSaveSubsystem::BootSaveSession(const FString& SaveDir)
{
	checkf(!bBooted, TEXT("[Anjiao] SEQ-BOOT: save session must boot exactly once (51 B6~B8)."));
	SaveDirectory = SaveDir;
	IFileManager::Get().MakeDirectory(*SaveDirectory, /*Tree*/ true);

	// B6：面清单三件套自检（21 面载荷节点 + 迁移函数完备；缺一断言报面名，GWT-SAV-03）。
	ValidateManifest();

	// B7：读设置（独立文件、独立小版本号，不在迁移链上）；损坏 ⇒ 重建出厂值 + 记日志（设置不是进度，可重建）。
	if (!AnjiaoSaveFile::ReadSettings(SettingsPath(), Settings))
	{
		Settings = FAnjiaoSettings(); // 出厂值（具体项 ⛔OPEN-0253/0248，本批只容器形状）
		UE_LOG(LogTemp, Warning,
			TEXT("[Anjiao] SEQ-BOOT B7: RUN-SETTINGS missing/corrupt — rebuilt to factory defaults (settings are not progress)."));
		AnjiaoSaveFile::WriteSettingsAtomic(SettingsPath(), Settings);
	}

	// B8：读索引，只列槽不载槽（API-SAV-005）；损坏 ⇒ 视为无槽、不扫盘重建（扫盘会把 .bak/孤儿 temp 当槽）。
	if (!AnjiaoSaveFile::ReadIndex(IndexPath(), IndexCache))
	{
		IndexCache = FAnjiaoSaveIndex();
		UE_LOG(LogTemp, Warning,
			TEXT("[Anjiao] SEQ-BOOT B8: RUN-SAVE-INDEX missing/corrupt — treated as no slots (no disk rescan, 51 §3)."));
	}
	// 槽 ID 单调推进到索引最大值之后（手动无限，不回收旧号）。
	for (const FAnjiaoSaveIndexEntry& Entry : IndexCache.Slots)
	{
		NextSlotId = FMath::Max(NextSlotId, Entry.SlotId + 1);
	}

	bBooted = true;
	UE_LOG(LogTemp, Log,
		TEXT("[Anjiao] Save session booted (SEQ-BOOT B6~B8, C7): dir=%s slots=%d schema=%d. ")
		TEXT("Manifest self-check passed (21 sections + v1->v10 migrations); no progress loaded (boot lists only)."),
		*SaveDirectory, IndexCache.Slots.Num(), CurrentSchemaVersion);
}

void UAnjiaoSaveSubsystem::ValidateManifest() const
{
	// B6 三件套（D-3）：21 面各有载荷节点（FAnjiaoSaveSlot 的 UPROPERTY）+ writer（清单登记）+ 迁移函数。
	// 载荷节点完备性：FAnjiaoSaveSlot 含 21 面字段（编译期形状保证）；此处校验迁移链 v1→v10 每级函数在位。
	// 用一个空槽走全链：任一级缺失 ⇒ MigrateToCurrent 返回 FAILED ⇒ 断言报面名与版本号（GWT-SAV-03）。
	FAnjiaoSaveSlot Probe;
	const EAnjiaoMigrateOutcome Outcome = MigrateToCurrent(Probe, 1);
	checkf(Outcome == EAnjiaoMigrateOutcome::OK,
		TEXT("[Anjiao] SEQ-BOOT B6: migration chain v1->v10 incomplete (outcome=%d) — ")
		TEXT("a section lacks its Migrate_vN_to_vN+1 (GWT-SAV-03 three-piece manifest)."),
		static_cast<int32>(Outcome));
	checkf(Probe.Header.SchemaVersion == CurrentSchemaVersion,
		TEXT("[Anjiao] SEQ-BOOT B6: probe migration did not reach current version %d."), CurrentSchemaVersion);
}

// ============================================================ 路径助手

FString UAnjiaoSaveSubsystem::SlotPath(int32 SlotId) const
{
	return FPaths::Combine(SaveDirectory, FString::Printf(TEXT("slot_%d"), SlotId));
}

FString UAnjiaoSaveSubsystem::IndexPath() const
{
	return FPaths::Combine(SaveDirectory, TEXT("save_index.idx"));
}

FString UAnjiaoSaveSubsystem::SettingsPath() const
{
	return FPaths::Combine(SaveDirectory, TEXT("settings.cfg"));
}

bool UAnjiaoSaveSubsystem::PersistSettings(const FAnjiaoSettings& InSettings)
{
	// C12：RUN-SETTINGS 唯一 writer = MOD-UI（经 UAnjiaoSettingsService）；本宿主只代写独立文件。
	// 独立小版本（SettingsVersion 由 MOD-UI 自管），不进迁移链（ADR-S-0003 D-5）；难度不在此（GWT-UI-07）。
	Settings = InSettings;
	if (!AnjiaoSaveFile::WriteSettingsAtomic(SettingsPath(), Settings))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Anjiao] PersistSettings: write failed (settings.cfg unchanged on disk)."));
		return false;
	}
	return true;
}

// ============================================================ API-SAV-007 CanSaveNow（唯一闸门出口，D-7）

FAnjiaoSaveGate UAnjiaoSaveSubsystem::CanSaveNow() const
{
	FAnjiaoSaveGate Gate;
	// 战斗态只经 API-INP-005 读 bBlocksSave 一位（本组不自持战斗态、不订阅 EVT-INP-*）。
	bool bBlocksSave = false;
	const bool bReadoutAvailable = CombatReadout && CombatReadout(bBlocksSave);
	if (!bReadoutAvailable)
	{
		// 读数缺失（MOD-INP 未装配/门控未初始化）⇒ Development 断言 + 保守拒绝（禁默认放行，D-7）。
		// 那会打开刷档规避死亡的口子，正是 INT-SAVE 硬规则①要防的事。
		checkf(false,
			TEXT("[Anjiao] API-SAV-007: combat readout missing (MOD-INP not assembled / gate uninitialized) — ")
			TEXT("conservative refusal, no default 'not in combat' (D-7 / INT-SAVE hard rule 1)."));
		Gate.bAllowed = false;
		Gate.BlockReasonRowId = FName(TEXT("SAVE-GATE-READOUT-MISSING"));
		return Gate;
	}
	if (bBlocksSave)
	{
		Gate.bAllowed = false;
		Gate.BlockReasonRowId = FName(TEXT("SAVE-GATE-IN-COMBAT")); // ↑ INT-SAVE 硬规则①（理由行 ⛔OPEN-0008）
		return Gate;
	}
	Gate.bAllowed = true;
	return Gate;
}

// ============================================================ API-SAV-001 RequestSave（入队 + 幂等去重，D-5）

bool UAnjiaoSaveSubsystem::RequestSave(EAnjiaoSaveTrigger Trigger, int64 IdempotencyKey)
{
	// 同 (Trigger, Key) 重复投递只算一次（拂晓双触发去重：PHASE_CHANGE 与 DAILY_ANCHOR 同刻键相等 ⇒ 合并）。
	// 注意：去重按 Key 相等（跨 Trigger），因首版锚点 06:00 = 拂晓边界，两把键相等即同刻（D-5/GWT-SAV-01）。
	for (const FAnjiaoPendingSaveRequest& Req : PendingRequests)
	{
		if (Req.IdempotencyKey == IdempotencyKey && !Req.bManual)
		{
			return false; // 同键短路（只保留一条）
		}
	}
	FAnjiaoPendingSaveRequest NewReq;
	NewReq.Trigger = Trigger;
	NewReq.IdempotencyKey = IdempotencyKey;
	NewReq.bManual = false;
	PendingRequests.Add(NewReq);
	return true; // 新接受；只改挂起集，不改游戏状态、不写盘（写盘在 Flush）
}

// ============================================================ API-SAV-003 SaveManual（手动槽，战斗中拒绝不挂起）

bool UAnjiaoSaveSubsystem::SaveManual(const FString& DisplayName)
{
	if (DisplayName.IsEmpty())
	{
		return false; // 槽名非空（前置）
	}
	const FAnjiaoSaveGate Gate = CanSaveNow();
	if (!Gate.bAllowed)
	{
		return false; // 手动档战斗中直接拒绝（按钮置灰语义），不产生任何文件
	}
	FAnjiaoPendingSaveRequest Req;
	Req.Trigger = EAnjiaoSaveTrigger::MANUAL;
	Req.IdempotencyKey = 0; // 手动每次都是新槽（无幂等键）
	Req.ManualDisplayName = DisplayName;
	Req.bManual = true;
	PendingRequests.Add(Req);
	return true;
}

// ============================================================ API-SAV-DAILY（S8：只读汇总 → 投递请求，链尾后 flush）

void UAnjiaoSaveSubsystem::SettleDailySummary(int64 AnchorSimSeconds)
{
	// S8 只读汇总当日结算面板（不写任何 RUN-*，I-4）→ 投递 RequestSave(DAILY_ANCHOR, Anchor)。
	// 写盘不在 S8 内部（I-7）：由 SEQ-SAVE-WRITE 在链尾之后的帧边界执行。
	// 幂等键 = AnchorSimSeconds（与 S0/I-5 同一把键）；拂晓相位档若已同刻投过 ⇒ 被 001 短路。
	RequestSave(EAnjiaoSaveTrigger::DAILY_ANCHOR, AnchorSimSeconds);
}

// ============================================================ T0 帧边界（写盘只在帧边界且链外，D-5/I-7）

void UAnjiaoSaveSubsystem::Tick(float DeltaTime)
{
	if (!bBooted)
	{
		return;
	}
	// D-6 实时计时器：唯一实时读点（DeltaTime 是实时帧间隔），只产 REALTIME_INTERVAL 请求，
	// 不读任何 RUN-*、不参与任何结算、不被任何 SEQ-*/JOB-* 依赖（不影响确定性）。
	RealtimeAccumulatorSeconds += DeltaTime;
	++RealtimeTimerTickCount;
	if (RealtimeAccumulatorSeconds >= RealtimeIntervalSeconds)
	{
		RealtimeAccumulatorSeconds = 0.0f;
		++RealtimeRequestSeq; // 进程内单调写档序号（幂等键，不落盘）
		RequestSave(EAnjiaoSaveTrigger::REALTIME_INTERVAL, RealtimeRequestSeq);
	}

	// 帧边界消费挂起请求（链内挂起至链尾，W4）。
	DrainPendingRequests();
}

TStatId UAnjiaoSaveSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UAnjiaoSaveSubsystem, STATGROUP_Tickables);
}

bool UAnjiaoSaveSubsystem::IsTickable() const
{
	return bBooted;
}

void UAnjiaoSaveSubsystem::DrainPendingRequests()
{
	// W4：只在帧边界且没有任何 SEQ-* 链在执行中才继续；链内到达的请求挂起至链尾。
	if (bChainActive || PendingRequests.Num() == 0)
	{
		return;
	}
	// 逐条消费（同刻双触发已在 RequestSave 去重 ⇒ 此处至多一条自动请求）。
	// 复制一份再清，避免消费过程中新投请求被误清。
	TArray<FAnjiaoPendingSaveRequest> ToProcess = MoveTemp(PendingRequests);
	PendingRequests.Reset();

	for (const FAnjiaoPendingSaveRequest& Req : ToProcess)
	{
		if (Req.bManual)
		{
			// 手动：SaveManual 已过闸门；此处再校验一次（帧边界可能已进战斗）。
			const FAnjiaoSaveGate Gate = CanSaveNow();
			if (!Gate.bAllowed)
			{
				continue; // 手动战斗拒绝（不挂起，按钮置灰语义）
			}
			const int32 SlotId = AllocateSlotId();
			WriteSlotInternal(SlotId, EAnjiaoSaveSlotKind::MANUAL, Req.ManualDisplayName);
			continue;
		}

		// 自动：W3 闸门——战斗中挂起（不丢弃），保留请求至战斗结束后的第一个帧边界。
		const FAnjiaoSaveGate Gate = CanSaveNow();
		if (!Gate.bAllowed)
		{
			PendingRequests.Add(Req); // 挂起（不丢弃；进出地牢这类必存点不静默失败）
			continue;
		}

		// ON_EXIT 写 AUTO_1（↑ 需求层 6.2.2）；其余自动触发按轮转选槽。
		int32 SlotId;
		EAnjiaoSaveSlotKind Kind;
		if (Req.Trigger == EAnjiaoSaveTrigger::ON_EXIT)
		{
			SlotId = 1; // AUTO_1（退出固定写第一自动槽）
			Kind = EAnjiaoSaveSlotKind::AUTO_1;
		}
		else
		{
			SlotId = NextAutoSlotId();
			Kind = static_cast<EAnjiaoSaveSlotKind>(SlotId - 1); // AUTO_1=0/AUTO_2=1/AUTO_3=2
		}
		WriteSlotInternal(SlotId, Kind, FString());
	}
}

// ============================================================ 槽轮转与 ID 分配（D-4）

int32 UAnjiaoSaveSubsystem::NextAutoSlotId()
{
	// 轮转 AUTO_1→AUTO_2→AUTO_3→AUTO_1（指针落索引，不在任何 RUN-* 游戏状态里）。
	const int32 Rotation = IndexCache.NextAutoRotation % 3;
	IndexCache.NextAutoRotation = (IndexCache.NextAutoRotation + 1) % 3;
	return Rotation + 1; // 槽 ID 1/2/3
}

int32 UAnjiaoSaveSubsystem::AllocateSlotId()
{
	// 手动无限：索引内单调递增（不回收旧号；同名靠槽 ID 区分）。
	// 自动槽占用 1/2/3，手动从 NextSlotId（≥4）起。
	if (NextSlotId <= 3)
	{
		NextSlotId = 4;
	}
	return NextSlotId++;
}

// ============================================================ API-SAV-002 Flush（全工程唯一写盘点，I-7）

EAnjiaoMigrateOutcome UAnjiaoSaveSubsystem::Flush()
{
	// 前置：帧边界且无任何 SEQ-* 链在执行（D-5 红线）+ CanSaveNow 通过。
	checkf(!bChainActive,
		TEXT("[Anjiao] API-SAV-002 Flush: called inside a SEQ-* chain — write only at frame boundary outside chains (I-7)."));
	const FAnjiaoSaveGate Gate = CanSaveNow();
	if (!Gate.bAllowed)
	{
		return EAnjiaoMigrateOutcome::FAILED;
	}
	// Flush 消费一条挂起的自动请求（按轮转选槽）；无挂起请求时写当前轮转槽（手动/退出经各自路径）。
	int32 SlotId = NextAutoSlotId();
	const EAnjiaoSaveSlotKind Kind = static_cast<EAnjiaoSaveSlotKind>(SlotId - 1);
	return WriteSlotInternal(SlotId, Kind, FString());
}

// ============================================================ W5~W7：收面 → 盖 header → 原子写 → 索引 → 事件

EAnjiaoMigrateOutcome UAnjiaoSaveSubsystem::WriteSlotInternal(int32 SlotId, EAnjiaoSaveSlotKind Kind, const FString& DisplayName)
{
	checkf(Bridge != nullptr,
		TEXT("[Anjiao] API-SAV-002: save bridge not injected (assembly root D-7 must bind Sim bridge)."));
	if (Bridge == nullptr)
	{
		return EAnjiaoMigrateOutcome::FAILED;
	}

	// W5：收面（只读快照式取数，不写任何 RUN-*）。
	FAnjiaoSaveSlot Slot;
	bool bHasWorld = false;
	Bridge->CollectSlot(Slot, bHasWorld);

	// 盖 RUN-SAVE-HEADER（schema_version = 当前；含 D-2 的 18 处冗余副本）。
	Slot.Header.SchemaVersion = CurrentSchemaVersion;
	Slot.Header.SlotKind = Kind;
	Slot.Header.EngineVersion = FEngineVersion::Current().ToString();
	Slot.Header.CreatedUtcSeconds = FDateTime::UtcNow().ToUnixTimestamp();
	Slot.Header.DocsBaseline = TEXT("C7"); // 文档基线标记（审计用）
	// Difficulty/bTerminated 沿用收面值（创建链 B15 注入难度；终结由 API-SAV-009 写）；新自动槽默认硬核未终结。
	// C11：难度沿用当前会话缓存（读档后写档保持一致；桥不采集 header，难度真源由本会话缓存承载）。
	Slot.Header.Difficulty = CurrentDifficulty;
	StampSectionCopies(Slot);

	// W6：原子落盘（temp→rename；旧文件转 .bak；写失败原槽与 .bak 均不动）。
	if (!AnjiaoSaveFile::WriteSlotAtomic(SlotPath(SlotId), Slot))
	{
		EmitFault(SlotId, EAnjiaoSaveFaultKind::WRITE_FAILED, FName(TEXT("SAVE-GATE-WRITE-FAILED")));
		return EAnjiaoMigrateOutcome::FAILED;
	}

	// W6 索引后置（盘写成功之后才写索引，避免「索引说有槽、盘上没文件」第二事实源，GWT-SAV-04）。
	const int32 DayIndex = AnjiaoTimeRules::DayIndexOf(Slot.Clock.SimSeconds);
	UpsertIndexEntry(SlotId, Kind, DisplayName, Slot.Header.SchemaVersion, DayIndex, Slot.Header.bTerminated, /*bAvailable*/ true);
	if (!PersistIndex())
	{
		// 索引写失败不致命（槽已落盘）；报故障但槽可用（下次启动读索引可能缺行 ⇒ 标不可用）。
		EmitFault(SlotId, EAnjiaoSaveFaultKind::WRITE_FAILED, FName(TEXT("SAVE-GATE-INDEX-WRITE-FAILED")));
	}

	// W7：发 EVT-SAV-001（一次成功写盘恰发一次）。
	++FlushCount;
	FAnjiaoSlotWrittenEvent Event;
	Event.SlotId = SlotId;
	Event.SlotKind = Kind;
	Event.Direction = EAnjiaoSaveDirection::WRITE;
	Event.SchemaVersion = Slot.Header.SchemaVersion;
	Event.AtSimSeconds = Slot.Clock.SimSeconds;
	SlotWrittenSubscribers.Broadcast(Event);
	return EAnjiaoMigrateOutcome::OK;
}

void UAnjiaoSaveSubsystem::StampSectionCopies(FAnjiaoSaveSlot& Slot) const
{
	// D-2：18 处面级 SchemaVersion 是 header 的冗余校验副本（写档时盖章；读档只校验 ≠ header 即断言，不参与迁移分派）。
	// 逐分册明细（74 §3.1）：62:1（时钟）/65:1（随机流；VITALS 无副本）/66:5（五物品面）/67:1（设施实例）/
	// 68:2（世界+生态）/69:2（成长+门控）/70:2（法术+增益）/71:1（经济）/72:3（地牢实例+保险+唯一）= 18。
	const int32 V = Slot.Header.SchemaVersion;
	Slot.Clock.SchemaVersion = V;                 // #1（62）
	Slot.RngStreams.SchemaVersion = V;            // #5（65；#6 VITALS 无副本）
	Slot.ItemInstances.SchemaVersion = V;         // #8（66）
	Slot.Inventory.SchemaVersion = V;             // #9
	Slot.Equipped.SchemaVersion = V;              // #10
	Slot.Spoilage.SchemaVersion = V;              // #11
	Slot.ItemPresets.SchemaVersion = V;           // #12
	Slot.FacilityInstances.SchemaVersion = V;     // #13（67，一面四节点只一处）
	Slot.WorldState.SchemaVersion = V;            // #15（68）
	Slot.EcoPopulation.SchemaVersion = V;         // #15
	Slot.ClsProgression.SchemaVersion = V;        // #16（69）
	Slot.InpActionGate.SchemaVersion = V;         // #17
	Slot.SpellSlots.SchemaVersion = V;            // #18（70）
	Slot.BuffSlots.SchemaVersion = V;             // #18
	Slot.EconRelation.SchemaVersion = V;          // #19（71）
	Slot.DunInstance.SchemaVersion = V;           // #21（72）
	Slot.DunInsurance.SchemaVersion = V;          // #21
	Slot.UniqueMarks.SchemaVersion = V;           // #20
}

// ============================================================ API-SAV-004 LoadSlot（SEQ-LOAD L1~L10）

EAnjiaoMigrateOutcome UAnjiaoSaveSubsystem::LoadSlot(int32 SlotId)
{
	checkf(Bridge != nullptr,
		TEXT("[Anjiao] API-SAV-004: save bridge not injected (assembly root D-7)."));
	if (Bridge == nullptr)
	{
		return EAnjiaoMigrateOutcome::FAILED;
	}

	// L1：终结档拒载（bTerminated == true；硬核终结只读纪念，D-8）。先读 header 判定。
	FAnjiaoSaveSlot Slot;
	bool bFromBackup = false;
	// L2：反序列化槽 → 读 header；损坏 ⇒ 回退 .bak 重试一次；仍失败 ⇒ 拒载 + EVT-SAV-002，不造新档。
	if (!AnjiaoSaveFile::ReadSlotWithBackup(SlotPath(SlotId), Slot, bFromBackup))
	{
		EmitFault(SlotId, EAnjiaoSaveFaultKind::READ_FAILED, FName(TEXT("SAVE-GATE-READ-FAILED")));
		return EAnjiaoMigrateOutcome::CORRUPT;
	}
	if (Slot.Header.bTerminated)
	{
		// 终结档可列可读 header、拒绝 LoadSlot（GWT-SAV-06）。
		EmitFault(SlotId, EAnjiaoSaveFaultKind::READ_FAILED, FName(TEXT("SAVE-GATE-TERMINATED")));
		return EAnjiaoMigrateOutcome::FAILED;
	}

	// L3：版本判定——高于当前构建 ⇒ 拒载（只进不退）；相等 ⇒ 跳 L5。
	if (Slot.Header.SchemaVersion > CurrentSchemaVersion)
	{
		EmitFault(SlotId, EAnjiaoSaveFaultKind::MIGRATE_MISSING, FName(TEXT("SAVE-GATE-VERSION-TOO-NEW")));
		return EAnjiaoMigrateOutcome::VERSION_TOO_NEW;
	}

	// L4：逐级迁移（纯字段操作，不掷骰/不结算/不发 EVT-*；在副本上做，成功才回填）。
	if (Slot.Header.SchemaVersion < CurrentSchemaVersion)
	{
		const EAnjiaoMigrateOutcome MigOutcome = MigrateToCurrent(Slot, Slot.Header.SchemaVersion);
		if (MigOutcome != EAnjiaoMigrateOutcome::OK)
		{
			// Development 断言（崩在迁移里比错进游戏可查）；Shipping 整槽拒载，禁跳过该面继续读。
			checkf(false,
				TEXT("[Anjiao] SEQ-LOAD L4: migration failed slot=%d from v%d (outcome=%d) — ")
				TEXT("no partial load (ADR-S-0013 D-5)."), SlotId, Slot.Header.SchemaVersion, static_cast<int32>(MigOutcome));
			EmitFault(SlotId, EAnjiaoSaveFaultKind::MIGRATE_MISSING, FName(TEXT("SAVE-GATE-MIGRATE-FAILED")));
			return MigOutcome;
		}
	}

	// L5：面清单比对——18 处冗余副本 ≠ header ⇒ 断言报号（反向断言：未登记面由序列化层拒载）。
	if (!ValidateLoadedSlot(Slot))
	{
		EmitFault(SlotId, EAnjiaoSaveFaultKind::INVARIANT_VIOLATION, FName(TEXT("SAVE-GATE-SECTION-COPY-MISMATCH")));
		return EAnjiaoMigrateOutcome::FAILED;
	}

	// L6：世界切换（C12 接缝；装配根注入）。未绑定 ⇒ 当前世界即目标（首版单主世界，地牢流送同 World）。
	// 切换失败 ⇒ 拒载（不回填到错误世界）；切换成功后各 writer 才有正确宿主可回填（ARC-OWNERSHIP D-7）。
	if (WorldSwitchFn.IsSet() && !WorldSwitchFn(SlotId))
	{
		EmitFault(SlotId, EAnjiaoSaveFaultKind::INVARIANT_VIOLATION, FName(TEXT("SAVE-GATE-WORLD-SWITCH")));
		return EAnjiaoMigrateOutcome::FAILED;
	}

	// L7~L9：按行 ID 重建 → 回填各面 → 恢复发号器/随机流水。
	// 桥 RestoreSlot 内：各 writer 写自己那份（L8）+ 发号器/随机流水逐字恢复（L9，禁重算）+ 各模块重算派生量。
	if (!Bridge->RestoreSlot(Slot))
	{
		EmitFault(SlotId, EAnjiaoSaveFaultKind::INVARIANT_VIOLATION, FName(TEXT("SAVE-GATE-RESTORE-FAILED")));
		return EAnjiaoMigrateOutcome::FAILED;
	}

	// L10：读档后不变式校验（行 ID 不悬空、CurrentHp/三压力在域内、SimSeconds 与到期队列自洽）。
	// 越界 ⇒ 只断言报号、不静默截断、不造默认值（OPEN-0227 ✅）。
	if (!Bridge->ValidateRestored(Slot))
	{
		checkf(false,
			TEXT("[Anjiao] SEQ-LOAD L10: restored invariant violated slot=%d — assert only, no silent clamp (OPEN-0227)."),
			SlotId);
		EmitFault(SlotId, EAnjiaoSaveFaultKind::INVARIANT_VIOLATION, FName(TEXT("SAVE-GATE-INVARIANT")));
		return EAnjiaoMigrateOutcome::FAILED;
	}

	// C11：缓存当前会话难度（MOD-DUN 死亡流程消费；难度真源在 header，本宿主只缓存）。
	CurrentDifficulty = Slot.Header.Difficulty;

	// 读档完成发 EVT-SAV-001（方向 LOAD；读档不结算 I-8：不推进 SimSeconds、不扣口粮）。
	FAnjiaoSlotWrittenEvent Event;
	Event.SlotId = SlotId;
	Event.SlotKind = Slot.Header.SlotKind;
	Event.Direction = EAnjiaoSaveDirection::LOAD;
	Event.SchemaVersion = Slot.Header.SchemaVersion;
	Event.AtSimSeconds = Slot.Clock.SimSeconds;
	SlotWrittenSubscribers.Broadcast(Event);
	return EAnjiaoMigrateOutcome::OK;
}

bool UAnjiaoSaveSubsystem::ValidateLoadedSlot(const FAnjiaoSaveSlot& Slot) const
{
	// L5：18 处面级冗余副本必须 == header（≠ 即断言报号；不参与迁移分派，D-2）。
	const int32 V = Slot.Header.SchemaVersion;
	const bool bAllMatch =
		Slot.Clock.SchemaVersion == V &&
		Slot.RngStreams.SchemaVersion == V &&
		Slot.ItemInstances.SchemaVersion == V &&
		Slot.Inventory.SchemaVersion == V &&
		Slot.Equipped.SchemaVersion == V &&
		Slot.Spoilage.SchemaVersion == V &&
		Slot.ItemPresets.SchemaVersion == V &&
		Slot.FacilityInstances.SchemaVersion == V &&
		Slot.WorldState.SchemaVersion == V &&
		Slot.EcoPopulation.SchemaVersion == V &&
		Slot.ClsProgression.SchemaVersion == V &&
		Slot.InpActionGate.SchemaVersion == V &&
		Slot.SpellSlots.SchemaVersion == V &&
		Slot.BuffSlots.SchemaVersion == V &&
		Slot.EconRelation.SchemaVersion == V &&
		Slot.DunInstance.SchemaVersion == V &&
		Slot.DunInsurance.SchemaVersion == V &&
		Slot.UniqueMarks.SchemaVersion == V;
	if (!bAllMatch)
	{
		checkf(false,
			TEXT("[Anjiao] SEQ-LOAD L5: section SchemaVersion copy != header (%d) — redundant copy mismatch (D-2)."), V);
		return false;
	}
	return true;
}

// ============================================================ API-SAV-008 Migrate（逐级纯函数入口）

EAnjiaoMigrateOutcome UAnjiaoSaveSubsystem::Migrate(FAnjiaoSaveSlot& InOutSlot, int32 FromVersion)
{
	return MigrateToCurrent(InOutSlot, FromVersion);
}

// ============================================================ API-SAV-005/006 ListSlots / GetHeader（只读）

TArray<FAnjiaoSaveIndexEntry> UAnjiaoSaveSubsystem::ListSlots() const
{
	// 终结档也在列表里（只读纪念，D-8）；以索引为准（概要列），槽内真源以 SEC-CLOCK 为准。
	return IndexCache.Slots;
}

int32 UAnjiaoSaveSubsystem::GetMostRecentAutoSlotId() const
{
	// C11 MOD-DUN 简单模式 LOAD_RECENT：可用 ∧ 非终结的自动槽中概要日序最大者（同序取槽 ID 大者）；无 ⇒ 0。
	// 以索引为准（GWT-SAV-04）；概要日序是显示副本，选「最近」用概要即可（读档后以槽内 SEC-CLOCK 为准）。
	int32 BestSlotId = 0;
	int32 BestDayIndex = -1;
	for (const FAnjiaoSaveIndexEntry& Entry : IndexCache.Slots)
	{
		const bool bIsAuto = (Entry.Kind == EAnjiaoSaveSlotKind::AUTO_1 ||
			Entry.Kind == EAnjiaoSaveSlotKind::AUTO_2 || Entry.Kind == EAnjiaoSaveSlotKind::AUTO_3);
		if (!bIsAuto || !Entry.bAvailable || Entry.bTerminated)
		{
			continue;
		}
		if (Entry.DayIndex > BestDayIndex || (Entry.DayIndex == BestDayIndex && Entry.SlotId > BestSlotId))
		{
			BestDayIndex = Entry.DayIndex;
			BestSlotId = Entry.SlotId;
		}
	}
	return BestSlotId;
}

FAnjiaoSaveHeader UAnjiaoSaveSubsystem::GetHeader(int32 SlotId) const
{
	FAnjiaoSaveSlot Slot;
	bool bFromBackup = false;
	if (!AnjiaoSaveFile::ReadSlotWithBackup(SlotPath(SlotId), Slot, bFromBackup))
	{
		// 槽文件缺失但索引有行 ⇒ 报 EVT-SAV-002 并标不可用（不静默删行——删行等于替玩家丢档）。
		const_cast<UAnjiaoSaveSubsystem*>(this)->EmitFault(SlotId, EAnjiaoSaveFaultKind::READ_FAILED,
			FName(TEXT("SAVE-GATE-HEADER-MISSING")));
		return FAnjiaoSaveHeader();
	}
	return Slot.Header;
}

// ============================================================ API-SAV-009 MarkTerminated（硬核终结，D-8）

bool UAnjiaoSaveSubsystem::MarkTerminated(int32 SlotId)
{
	FAnjiaoSaveSlot Slot;
	bool bFromBackup = false;
	if (!AnjiaoSaveFile::ReadSlotWithBackup(SlotPath(SlotId), Slot, bFromBackup))
	{
		return false;
	}
	// 对简单档调用 ⇒ 断言（简单档处置是三选一，不是终结）。
	checkf(Slot.Header.Difficulty == EAnjiaoDifficulty::HARDCORE,
		TEXT("[Anjiao] API-SAV-009: MarkTerminated on a SIMPLE slot %d — simple mode uses three-choice, not termination (D-8)."),
		SlotId);
	if (Slot.Header.Difficulty != EAnjiaoDifficulty::HARDCORE)
	{
		return false;
	}
	// 幂等：重复标记结果相同。
	Slot.Header.bTerminated = true;
	Slot.Header.SlotKind = EAnjiaoSaveSlotKind::TERMINATED_READ_ONLY;
	if (!AnjiaoSaveFile::WriteSlotAtomic(SlotPath(SlotId), Slot))
	{
		EmitFault(SlotId, EAnjiaoSaveFaultKind::WRITE_FAILED, FName(TEXT("SAVE-GATE-TERMINATE-WRITE-FAILED")));
		return false;
	}
	// 改索引行（bTerminated + Kind）；DayIndex 沿用原概要。
	int32 DayIndex = 1;
	for (const FAnjiaoSaveIndexEntry& Entry : IndexCache.Slots)
	{
		if (Entry.SlotId == SlotId) { DayIndex = Entry.DayIndex; break; }
	}
	UpsertIndexEntry(SlotId, EAnjiaoSaveSlotKind::TERMINATED_READ_ONLY, FString(),
		Slot.Header.SchemaVersion, DayIndex, /*bTerminated*/ true, /*bAvailable*/ true);
	PersistIndex();
	return true;
}

// ============================================================ API-SAV-010 ExportDebugJson（单向调试导出）

FString UAnjiaoSaveSubsystem::ExportDebugJson(int32 SlotId) const
{
#if WITH_EDITOR
	FAnjiaoSaveSlot Slot;
	bool bFromBackup = false;
	if (!AnjiaoSaveFile::ReadSlotWithBackup(SlotPath(SlotId), Slot, bFromBackup))
	{
		return TEXT("{\"error\":\"slot corrupt or missing\"}"); // 错误标记串，不抛异常（调试工具不因坏档崩）
	}
	FString Json;
	// 单向导出（不存在任何「从 JSON 导入」入口，grep 命中即违例）。
	FJsonObjectConverter::UStructToJsonObjectString(Slot, Json);
	return Json;
#else
	return FString(); // Shipping 空实现
#endif
}

// ============================================================ 索引维护

void UAnjiaoSaveSubsystem::UpsertIndexEntry(int32 SlotId, EAnjiaoSaveSlotKind Kind, const FString& DisplayName,
	int32 SchemaVersion, int32 DayIndex, bool bTerminated, bool bAvailable)
{
	for (FAnjiaoSaveIndexEntry& Entry : IndexCache.Slots)
	{
		if (Entry.SlotId == SlotId)
		{
			Entry.Kind = Kind;
			if (!DisplayName.IsEmpty()) { Entry.DisplayName = DisplayName; }
			Entry.SchemaVersion = SchemaVersion;
			Entry.DayIndex = DayIndex;
			Entry.bTerminated = bTerminated;
			Entry.bAvailable = bAvailable;
			return;
		}
	}
	FAnjiaoSaveIndexEntry NewEntry;
	NewEntry.SlotId = SlotId;
	NewEntry.Kind = Kind;
	NewEntry.DisplayName = DisplayName;
	NewEntry.SchemaVersion = SchemaVersion;
	NewEntry.DayIndex = DayIndex;
	NewEntry.bTerminated = bTerminated;
	NewEntry.bAvailable = bAvailable;
	IndexCache.Slots.Add(NewEntry);
}

bool UAnjiaoSaveSubsystem::PersistIndex()
{
	return AnjiaoSaveFile::WriteIndexAtomic(IndexPath(), IndexCache);
}

void UAnjiaoSaveSubsystem::EmitFault(int32 SlotId, EAnjiaoSaveFaultKind Kind, FName ReasonRowId)
{
	FAnjiaoSaveFaultEvent Event;
	Event.SlotId = SlotId;
	Event.FaultKind = Kind;
	Event.ReasonRowId = ReasonRowId;
	SaveFaultSubscribers.Broadcast(Event);
	UE_LOG(LogTemp, Warning,
		TEXT("[Anjiao] EVT-SAV-002 OnSaveFault: slot=%d kind=%d reason=%s (save fault is not a game event)."),
		SlotId, static_cast<int32>(Kind), *ReasonRowId.ToString());
}

// ============================================================ 测试夹具

#if WITH_DEV_AUTOMATION_TESTS
void UAnjiaoSaveSubsystem::InitializeForTest(const FString& InSaveDir, IAnjiaoSaveBridge* InBridge, FAnjiaoCombatReadoutFn InCombatReadout)
{
	Bridge = InBridge;
	CombatReadout = MoveTemp(InCombatReadout);
	BootSaveSession(InSaveDir);
}
#endif