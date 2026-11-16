// Anjiao · UAnjiaoSaveSubsystem — MOD-SAV 进程级宿主（C7；15-save-pipeline / 50-SEQ/51）。
// GameInstance 级（ARC-OWNERSHIP D-2 白名单第④件：存档会话，跨 World 不销毁）。
// 持有：挂起请求集（幂等键去重）+ 索引缓存 + 设置 + 实时计时器（D-6，唯一实时读点，只产请求不产结算）。
// 纪律：只序列化与迁移、不认识任何系统规则（D-1）——零 HP/压力/耐久/金币赋值点、零战斗态自持（D-7）、
//       零随机（INV-01）、零 JOB-*（写盘同步在帧边界，I-7 唯一写盘点 = Flush）。
// 收面/回填经 IAnjiaoSaveBridge（Core 接口，Sim 实现，装配根 D-7 注入）——Save 不依赖 Sim（B-3）。
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "Services/AnjiaoSaveApi.h"
#include "Services/AnjiaoSaveBridge.h"
#include "State/AnjiaoSaveState.h"
#include "AnjiaoSaveSubsystem.generated.h"

/**
 * 战斗态读数接缝（D-7）：只经 API-INP-005 GetCombatStateReadout 读 bBlocksSave 一位。
 * C8（MOD-INP）实装后由装配根注入；未绑定 ⇒ 保守拒绝 + Development 断言（禁默认放行）。
 * 返回 true = 读数可用（bOutBlocksSave 有效）；false = 读数缺失（MOD-INP 未装配/门控未初始化）。
 */
using FAnjiaoCombatReadoutFn = TFunction<bool(bool& bOutBlocksSave)>;

/** 挂起请求（幂等键去重；Trigger + Key）。 */
struct FAnjiaoPendingSaveRequest
{
	EAnjiaoSaveTrigger Trigger = EAnjiaoSaveTrigger::PHASE_CHANGE;
	int64 IdempotencyKey = 0;
	/** 手动槽名（仅 MANUAL 触发用；自动触发为空）。 */
	FString ManualDisplayName;
	/** 是否手动请求（手动战斗拒绝不挂起；自动战斗挂起）。 */
	bool bManual = false;
};

UCLASS()
class ANJIAOSAVE_API UAnjiaoSaveSubsystem : public UGameInstanceSubsystem, public IAnjiaoSaveApi, public FTickableGameObject
{
	GENERATED_BODY()

public:
	// ---- UGameInstanceSubsystem ----
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// ---- 启动（装配根唯一调用点，SEQ-BOOT B6~B8） ----

	/**
	 * SEQ-BOOT B6：面清单三件套自检（21 面各有载荷节点 + writer + 迁移函数；缺一断言报面名，GWT-SAV-03）。
	 * B7：读设置（独立文件，损坏重建出厂值 + 记日志）。B8：读索引（只列槽不载槽，损坏视为无槽）。
	 * SaveDir = 存档根目录（绝对路径）；测试经 InitializeForTest 注入临时目录。
	 */
	void BootSaveSession(const FString& SaveDir);

	/** 注入面采集/回写桥（装配根 D-7 单点；Sim 侧 UAnjiaoSaveWorldBridge 实现）。 */
	void SetBridge(IAnjiaoSaveBridge* InBridge) { Bridge = InBridge; }

	/** 注入战斗态读数接缝（C8 MOD-INP；未绑定 ⇒ CanSaveNow 保守拒绝 + 断言，D-7）。 */
	void SetCombatReadout(FAnjiaoCombatReadoutFn Fn) { CombatReadout = MoveTemp(Fn); }

	/** 设置只读面（MOD-UI 读；writer 仍是 MOD-UI 经设置界面，本宿主只持文件缓存）。 */
	const FAnjiaoSettings& GetSettings() const { return Settings; }

	/**
	 * C12 设置落盘口（RUN-SETTINGS 唯一 writer = MOD-UI；本宿主只代写独立文件，不解释设置语义）。
	 * MOD-UI 的 UAnjiaoSettingsService 改完设置后经此口原子写 settings.cfg（独立小版本，不进迁移链）。
	 * 写失败返回 false（原文件不动）；难度不在此（属进度面 header.Difficulty，GWT-UI-07）。
	 */
	bool PersistSettings(const FAnjiaoSettings& InSettings);

	/**
	 * C12 读档世界切换接缝（SEQ-LOAD L6；装配根 D-7 注入）。
	 * LoadSlot 在回填前调用：返回 true=已切换到目标世界（或确认当前世界即目标），false=切换失败拒载。
	 * 未绑定 ⇒ 视为当前世界即目标（首版单主世界，地牢流送同 World，ADR-S-0003 D-4）；主菜单/读档跨图归本接缝。
	 */
	void SetWorldSwitchFn(TFunction<bool(int32)> Fn) { WorldSwitchFn = MoveTemp(Fn); }

	/**
	 * 当前会话难度只读口（C11 MOD-DUN 死亡流程消费；读档时缓存 header.Difficulty，写档沿用）。
	 * 难度真源在 RUN-SAVE-HEADER.Difficulty（创建链 B15 注入）；本宿主只缓存最近读/写槽的难度，零游戏状态。
	 * 未读/写任何槽 ⇒ 默认硬核（与新自动槽默认一致，保守）。
	 */
	virtual EAnjiaoDifficulty GetCurrentDifficulty() const override { return CurrentDifficulty; }

	/**
	 * C12 创建链难度落 header（SEQ-CHAR-CREATE C8；难度属进度面，B7 D-8 / I-C5）。
	 * 创建时选定难度 ⇒ 写会话难度缓存（写档时盖 header.Difficulty）；不进 RUN-SETTINGS（GWT-UI-07）。
	 */
	void SetSessionDifficulty(EAnjiaoDifficulty InDifficulty) { CurrentDifficulty = InDifficulty; }

	/**
	 * 最近自动档槽 ID 只读口（C11 MOD-DUN 简单模式 LOAD_RECENT 消费；API-SAV-004 读最近自动档）。
	 * 以索引为准（GWT-SAV-04）：可用 ∧ 非终结的自动槽中概要日序最大者（同序取槽 ID 大者）；无 ⇒ 0。
	 * 概要日序是显示副本（真源在槽内 SEC-CLOCK），选「最近」用概要即可（读档后以槽内为准）。
	 */
	virtual int32 GetMostRecentAutoSlotId() const override;

	// ---- IAnjiaoSaveApi（API-SAV-001~010 + DAILY） ----
	virtual bool RequestSave(EAnjiaoSaveTrigger Trigger, int64 IdempotencyKey) override;
	virtual EAnjiaoMigrateOutcome Flush() override;
	virtual bool SaveManual(const FString& DisplayName) override;
	virtual EAnjiaoMigrateOutcome LoadSlot(int32 SlotId) override;
	virtual TArray<FAnjiaoSaveIndexEntry> ListSlots() const override;
	virtual FAnjiaoSaveHeader GetHeader(int32 SlotId) const override;
	virtual FAnjiaoSaveGate CanSaveNow() const override;
	virtual EAnjiaoMigrateOutcome Migrate(FAnjiaoSaveSlot& InOutSlot, int32 FromVersion) override;
	virtual bool MarkTerminated(int32 SlotId) override;
	virtual FString ExportDebugJson(int32 SlotId) const override;
	virtual void SettleDailySummary(int64 AnchorSimSeconds) override;
	virtual FAnjiaoSlotWrittenSignature& OnSlotWritten() override { return SlotWrittenSubscribers; }
	virtual FAnjiaoSaveFaultSignature& OnSaveFault() override { return SaveFaultSubscribers; }

	// ---- T0 帧边界消费（FTickableGameObject；写盘只在帧边界且链外，D-5/I-7） ----
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override;

	/**
	 * 链执行标记（SEQ-* 链内禁止写盘，I-7/W4）：链开始置真、链尾置假。
	 * 由 Sim 侧时钟/快进链经装配根接缝调用（C7 接缝：本批时钟链经 SetChainActive 标记）。
	 * 链内到达的请求挂起至链尾之后的第一个帧边界。
	 */
	void SetChainActive(bool bInChain) { bChainActive = bInChain; }
	bool IsChainActive() const { return bChainActive; }

	// ---- 诊断读数（非编号 API，判据用） ----
	int32 GetPendingRequestCount() const { return PendingRequests.Num(); }
	int64 GetFlushCount() const { return FlushCount; }
	int64 GetRealtimeTimerTickCount() const { return RealtimeTimerTickCount; }
	const FAnjiaoSaveIndex& GetIndexCache() const { return IndexCache; }

	/** [玩测脚手架] 索引槽数只读反射口（R5 全链冒烟经 Python 读权威状态；零规则零写）。 */
	UFUNCTION(BlueprintPure, Category = "Anjiao|Playtest")
	int32 PlaytestReadSlotCount() const { return IndexCache.Slots.Num(); }

	/** [玩测脚手架] 最近自动槽只读反射口（经既有 GetMostRecentAutoSlotId 转抄；零规则零写）。 */
	UFUNCTION(BlueprintPure, Category = "Anjiao|Playtest")
	int32 PlaytestReadMostRecentAutoSlot() const { return GetMostRecentAutoSlotId(); }

	/** [玩测脚手架] 写盘次数只读反射口（经既有诊断读数转抄；零规则零写）。 */
	UFUNCTION(BlueprintPure, Category = "Anjiao|Playtest")
	int64 PlaytestReadFlushCount() const { return FlushCount; }

#if WITH_DEV_AUTOMATION_TESTS
	/** 测试夹具注入口：直构存档目录 + 桥 + 战斗读数，绕过资产加载与装配根。 */
	void InitializeForTest(const FString& InSaveDir, IAnjiaoSaveBridge* InBridge, FAnjiaoCombatReadoutFn InCombatReadout);

	/** 测试直投手动请求（绕过 UI；生产经 SaveManual）。 */
	void DrainPendingForTest() { DrainPendingRequests(); }

	/** 测试读实时计时器间隔（[技术值]，D-6；不入档、重启重算）。 */
	void SetRealtimeIntervalForTest(float InSeconds) { RealtimeIntervalSeconds = InSeconds; }
#endif

private:
	// ---- 内部助手 ----

	/** 槽文件绝对路径（按 SlotId）。 */
	FString SlotPath(int32 SlotId) const;
	FString IndexPath() const;
	FString SettingsPath() const;

	/** 选下一个自动槽（轮转 AUTO_1→2→3→1，D-4）；返回槽 ID 并推进指针。 */
	int32 NextAutoSlotId();

	/** 分配新槽 ID（手动无限；索引内单调递增）。 */
	int32 AllocateSlotId();

	/** 收面 + 盖 header（含 18 处冗余副本）→ 写盘 → 更新索引 → 发 EVT-SAV-001（W5~W7）。 */
	EAnjiaoMigrateOutcome WriteSlotInternal(int32 SlotId, EAnjiaoSaveSlotKind Kind, const FString& DisplayName);

	/** 把索引缓存落盘（写盘成功后，W6 索引后置）。 */
	bool PersistIndex();

	/** 更新索引行（写盘/终结/读档后）；不存在则新增。 */
	void UpsertIndexEntry(int32 SlotId, EAnjiaoSaveSlotKind Kind, const FString& DisplayName,
		int32 SchemaVersion, int32 DayIndex, bool bTerminated, bool bAvailable);

	/** 帧边界消费挂起请求（W1~W7；链内/战斗中挂起，不丢弃）。 */
	void DrainPendingRequests();

	/** 发 EVT-SAV-002 故障事件。 */
	void EmitFault(int32 SlotId, EAnjiaoSaveFaultKind Kind, FName ReasonRowId);

	/** 盖 header 的 18 处面级冗余副本（D-2；写档时从 header 盖章）。 */
	void StampSectionCopies(FAnjiaoSaveSlot& Slot) const;

	/** 读档不变式校验（L10；经桥 ValidateRestored + header 副本一致性）。 */
	bool ValidateLoadedSlot(const FAnjiaoSaveSlot& Slot) const;

	/** B6 三件套自检（21 面载荷节点 + 迁移函数完备；缺迁移断言报面名）。 */
	void ValidateManifest() const;

	// ---- 状态（存档会话；零 RUN-* 游戏状态，D-1） ----

	/** 挂起请求集（幂等键去重；重启即清空，不入档）。 */
	TArray<FAnjiaoPendingSaveRequest> PendingRequests;

	/** 索引缓存（「有哪些槽」唯一事实源在盘上索引文件，本缓存是其内存映像，GWT-SAV-04）。 */
	FAnjiaoSaveIndex IndexCache;

	/** 设置缓存（独立文件，不进迁移链）。 */
	FAnjiaoSettings Settings;

	/** 当前会话难度缓存（C11；读档时取 header.Difficulty，写档沿用；默认硬核保守，零游戏状态）。 */
	EAnjiaoDifficulty CurrentDifficulty = EAnjiaoDifficulty::HARDCORE;

	/** 存档根目录（绝对路径）。 */
	FString SaveDirectory;

	/** 下一个槽 ID（索引内单调；手动无限）。 */
	int32 NextSlotId = 1;

	/** 链执行标记（I-7：链内禁止写盘）。 */
	bool bChainActive = false;

	/** 启动完成标记（B6~B8 跑完）。 */
	bool bBooted = false;

	/** 实时计时器（D-6：唯一实时读点，只产 REALTIME_INTERVAL 请求，不读任何 RUN-*）。 */
	float RealtimeAccumulatorSeconds = 0.0f;
	float RealtimeIntervalSeconds = 300.0f; // [技术值] 每 5 实时分钟（D-6；不入档、重启重算，记回执）
	int64 RealtimeRequestSeq = 0; // 进程内单调写档序号（幂等键，不落盘）

	/** 诊断计数。 */
	int64 FlushCount = 0;
	int64 RealtimeTimerTickCount = 0;

	/** 桥（Sim 实现，装配根注入；未绑定 ⇒ Flush/Load 断言报号）。 */
	IAnjiaoSaveBridge* Bridge = nullptr;

	/** 战斗态读数接缝（C8 注入；未绑定 ⇒ 保守拒绝）。 */
	FAnjiaoCombatReadoutFn CombatReadout;

	/** C12 读档世界切换接缝（SEQ-LOAD L6；未绑定 ⇒ 当前世界即目标，首版单主世界）。 */
	TFunction<bool(int32)> WorldSwitchFn;

	/** 事件订阅口（唯一发布点本宿主）。 */
	FAnjiaoSlotWrittenSignature SlotWrittenSubscribers;
	FAnjiaoSaveFaultSignature SaveFaultSubscribers;
};