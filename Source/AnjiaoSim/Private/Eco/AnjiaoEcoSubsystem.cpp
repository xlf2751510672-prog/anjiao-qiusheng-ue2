// Anjiao · UAnjiaoEcoSubsystem 实现（C10 MOD-ECO）。
// RUN-ECO-POPULATION 唯一 writer；尸体结算订阅 EVT-ITEM-004（Settler=MOD-ECO）；零新 JOB/零随机自掷/零 HP 写。
#include "Eco/AnjiaoEcoSubsystem.h"
#include "World/AnjiaoClockSubsystem.h"
#include "Item/AnjiaoItemSubsystem.h"
#include "Services/AnjiaoCharacterApi.h"
#include "Services/AnjiaoCombatApi.h"
#include "Services/AnjiaoEcoRules.h"
#include "Services/AnjiaoTimeRules.h"
#include "Data/AnjiaoCheckedTableLoad.h"
#include "Data/AnjiaoContentRows.h"

namespace
{
	// 体型枚举短名助手（零反射依赖，C6 教训：UEnum::GetValueAsName 在 .cpp 需反射注册）。
	FName BodySizeShortName(EAnjiaoBodySize Size)
	{
		switch (Size)
		{
		case EAnjiaoBodySize::TINY: return FName(TEXT("TINY"));
		case EAnjiaoBodySize::SMALL: return FName(TEXT("SMALL"));
		case EAnjiaoBodySize::MEDIUM: return FName(TEXT("MEDIUM"));
		case EAnjiaoBodySize::LARGE: return FName(TEXT("LARGE"));
		case EAnjiaoBodySize::HUGE: return FName(TEXT("HUGE"));
		default: return FName(TEXT("MEDIUM"));
		}
	}
}

// ============================================================ 宿主生命周期

bool UAnjiaoEcoSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE || WorldType == EWorldType::Editor;
}

void UAnjiaoEcoSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// 不加载配置（同 C3~C9）；装配根显式调 LoadEcoConfig（SEQ-BOOT）。
}

void UAnjiaoEcoSubsystem::Deinitialize()
{
	if (Item != nullptr && ItemExpiredHandle.IsValid())
	{
		Item->OnItemExpired().Remove(ItemExpiredHandle);
		ItemExpiredHandle.Reset();
	}
	Clock = nullptr;
	Item = nullptr;
	Content = nullptr;
	Character = nullptr;
	Dice = nullptr;
	Damageable = nullptr;
	Super::Deinitialize();
}

void UAnjiaoEcoSubsystem::LoadEcoConfig()
{
	checkf(!Cfg.bReady, TEXT("[Anjiao] DT_EcoCfg already loaded — one-shot成型 (ADR-S-0012 I-2)."));
	checkf(Clock != nullptr, TEXT("[Anjiao] MOD-ECO: clock not bound before LoadEcoConfig (D-7)."));
	checkf(Content != nullptr, TEXT("[Anjiao] MOD-ECO: content api not bound before LoadEcoConfig (D-7)."));

	TMap<FName, FAnjiaoEcoCfgRow> Rows;
	const TArray<FName> Fields = AnjiaoCheckedTableLoad::FieldSet({
		TEXT("Id"), TEXT("Kind"), TEXT("Subject"), TEXT("Band"),
		TEXT("Numer"), TEXT("Denum"), TEXT("Lower"), TEXT("Upper"), TEXT("Seconds"),
		TEXT("Flag"), TEXT("RefRowIds"), TEXT("RoundingMode"), TEXT("SourceRef") });
	AnjiaoCheckedTableLoad::LoadTableChecked<FAnjiaoEcoCfgRow>(TEXT("/Game/Data/DT_EcoCfg.DT_EcoCfg"),
		FAnjiaoEcoCfgRow::StaticStruct(), Fields, &FAnjiaoEcoCfgRow::Id, Rows, TEXT("MOD-ECO"));
	BuildEcoConfigView(Rows, Cfg);

	// 注册 RESPAWN 到期回调（一类一权威；MOD-ECO 独占这一类）。
	Clock->RegisterExpiryHandler(EAnjiaoExpiryCategory::RESPAWN,
		FAnjiaoExpiryHandler::CreateUObject(this, &UAnjiaoEcoSubsystem::OnRespawnExpiry));

	// 订阅 EVT-ITEM-004（尸体腐坏结算通道；按 Settler=MOD-ECO 过滤，不重复注册 SPOILAGE 一类一权威）。
	checkf(Item != nullptr, TEXT("[Anjiao] MOD-ECO: item api not bound before LoadEcoConfig (D-7)."));
	ItemExpiredHandle = Item->OnItemExpired().AddUObject(this, &UAnjiaoEcoSubsystem::OnItemExpired);
}

// ============================================================ 内部助手

int64 UAnjiaoEcoSubsystem::Now() const
{
	return Clock ? Clock->GetSimSeconds() : 0;
}

const FAnjiaoCreatureRow* UAnjiaoEcoSubsystem::RequireCreatureRow(FName RowId) const
{
	checkf(Content != nullptr, TEXT("[Anjiao] MOD-ECO: content api not bound."));
	const FAnjiaoCreatureRow* Row = Content ? Content->FindCreatureRow(RowId) : nullptr;
	checkf(Row != nullptr, TEXT("[Anjiao] MOD-ECO: creature row '%s' missing — OPEN-0008."), *RowId.ToString());
	return Row;
}

const FAnjiaoEcoCfgRow* UAnjiaoEcoSubsystem::RequireCfgRow(FName RowId) const
{
	const FAnjiaoEcoCfgRow* Row = Cfg.FindRow(RowId);
	checkf(Row != nullptr, TEXT("[Anjiao] MOD-ECO: cfg row '%s' missing — OPEN-0008 (no fallback)."), *RowId.ToString());
	return Row;
}

int32 UAnjiaoEcoSubsystem::CfgScalar(FName RowId) const
{
	const FAnjiaoEcoCfgRow* Row = RequireCfgRow(RowId);
	if (Row == nullptr) { return 0; }
	checkf(Row->Denum != 0, TEXT("[Anjiao] MOD-ECO: cfg row '%s' has zero denominator."), *RowId.ToString());
	return Row->Denum != 0 ? Row->Numer / Row->Denum : 0;
}

int64 UAnjiaoEcoSubsystem::CarcassSpanOf(FName CreatureRowId, FName SlowdownSourceRowId) const
{
	const FAnjiaoCreatureRow* Creature = RequireCreatureRow(CreatureRowId);
	if (Creature == nullptr) { return 0; }
	// CORPSE-SPAN-* by 体型（Band = 体型档名；Seconds = 存在时长游戏日换算秒）。
	const FName SpanRowId = FName(FString::Printf(TEXT("ECO-SPAN-CORPSE-%s"), *BodySizeShortName(Creature->BodySize).ToString()));
	const FAnjiaoEcoCfgRow* SpanRow = Cfg.FindRow(SpanRowId);
	checkf(SpanRow != nullptr, TEXT("[Anjiao] MOD-ECO: CORPSE-SPAN row '%s' missing — OPEN-0008."), *SpanRowId.ToString());
	if (SpanRow == nullptr) { return 0; }
	int64 Span = SpanRow->Seconds;
	// 减缓倍率（SlowdownSourceRowId 非空 ⇒ 查 DT_FacilityCfg 减缓行；野外为空即无减缓，OPEN-0231/0232）。
	if (!SlowdownSourceRowId.IsNone())
	{
		// 有减缓路径留接缝：倍率值归 MOD-BLD 只读读数（API-BLD-015），本批野外路径空减缓可跑。
		// 非空而倍率缺行 ⇒ 断言报号（禁按倍率=1 续跑，37 §2.3 失败语义）。
		checkf(false, TEXT("[Anjiao] MOD-ECO: slowdown source '%s' present but multiplier row unresolved — OPEN-0231/0232."), *SlowdownSourceRowId.ToString());
	}
	return Span;
}

FAnjiaoCarcassReadout UAnjiaoEcoSubsystem::CarcassReadoutInternal(int64 InstanceId) const
{
	FAnjiaoCarcassReadout Out;
	Out.InstanceId = InstanceId;
	checkf(Item != nullptr, TEXT("[Anjiao] MOD-ECO: item api not bound."));
	if (Item == nullptr) { return Out; }

	// 尸体本体在 RUN-ITEM-INSTANCE（只读）；腐坏绑定在 RUN-SPOILAGE（只读，writer MOD-ITEM）。
	const FAnjiaoItemEntry* Entry = nullptr;
	for (const FAnjiaoItemEntry& E : Item->GetInstances().Instances)
	{
		if (E.InstanceId == InstanceId) { Entry = &E; break; }
	}
	checkf(Entry != nullptr, TEXT("[Anjiao] MOD-ECO: carcass instance %lld not found."), InstanceId);
	if (Entry == nullptr) { return Out; }
	Out.RowId = Entry->RowId;

	const FAnjiaoSpoilageBinding* Binding = nullptr;
	for (const FAnjiaoSpoilageBinding& B : Item->GetSpoilageBindings().Bindings)
	{
		if (B.InstanceId == InstanceId) { Binding = &B; break; }
	}
	// 无绑定 = 不可腐坏行（表行差异）或已结算；阶段读数按白骨末档（实例仍在，取空判定需骨架）。
	if (Binding == nullptr)
	{
		Out.Stage = EAnjiaoCarcassStage::BONES;
		Out.RemainingRatioPermille = 0;
		Out.DeadlineSimSeconds = -1;
		Out.bMeatTainted = true;
		return Out;
	}

	Out.DeadlineSimSeconds = Binding->DeadlineSimSeconds;
	// span 由体型行现算（绑定不存 span；派生读数 ADR-S-0015 D-1）。
	const FAnjiaoItemRow* ItemRow = Content ? Content->FindItemRow(Entry->RowId) : nullptr;
	// 尸体行 → 生物行映射（CORPSE-ROW-* 行 RefRowIds[0] = 生物行 ID）。
	FName CreatureRowId;
	for (const TPair<FName, FAnjiaoEcoCfgRow>& P : Cfg.Rows)
	{
		if (P.Value.Subject == AnjiaoEcoCfgIds::SubjectCorpseRow && P.Value.RefRowIds.Num() > 0 && P.Value.RefRowIds[0] == Entry->RowId)
		{
			CreatureRowId = P.Value.Band;
			break;
		}
	}
	if (CreatureRowId.IsNone() && ItemRow != nullptr)
	{
		// 映射缺行 ⇒ 断言报号（禁猜体型）。
		checkf(false, TEXT("[Anjiao] MOD-ECO: CORPSE-ROW mapping for '%s' missing — OPEN-0008."), *Entry->RowId.ToString());
	}
	const int64 Span = CarcassSpanOf(CreatureRowId, Binding->SlowdownSourceRowId);
	Out.RemainingRatioPermille = AnjiaoEcoRules::RemainingRatioPermilleOf(Now(), Binding->DeadlineSimSeconds, Span);

	// 阶段查 CORPSE-STAGE-* 行（四档区间）。
	TArray<AnjiaoEcoRules::FStageBand> Bands;
	for (const FAnjiaoEcoCfgRow* Row : Cfg.RowsWithSubject(AnjiaoEcoCfgIds::SubjectCorpseStage))
	{
		AnjiaoEcoRules::FStageBand B;
		B.LowerPermille = Row->Lower;
		B.UpperPermille = Row->Upper;
		if (Row->Band == AnjiaoEcoCfgIds::StageFresh) { B.Stage = EAnjiaoCarcassStage::FRESH; }
		else if (Row->Band == AnjiaoEcoCfgIds::StagePendingRot) { B.Stage = EAnjiaoCarcassStage::PENDING_ROT; }
		else if (Row->Band == AnjiaoEcoCfgIds::StageRotten) { B.Stage = EAnjiaoCarcassStage::ROTTEN; }
		else { B.Stage = EAnjiaoCarcassStage::BONES; }
		Bands.Add(B);
	}
	Out.Stage = AnjiaoEcoRules::CarcassStageOf(Out.RemainingRatioPermille, Bands);
	// 腐坏惩罚（肉类标签转污物）是处理时读判定：腐坏/白骨档 ⇒ 污物（不是阶段字段）。
	Out.bMeatTainted = (Out.Stage == EAnjiaoCarcassStage::ROTTEN || Out.Stage == EAnjiaoCarcassStage::BONES);
	return Out;
}

int32 UAnjiaoEcoSubsystem::PopulationCapOf(FName CreatureRowId) const
{
	// SPAWN-CAP-* by 物种（Band = 物种行 ID；Numer = 上限）。
	for (const TPair<FName, FAnjiaoEcoCfgRow>& P : Cfg.Rows)
	{
		if (P.Value.Subject == AnjiaoEcoCfgIds::SubjectSpawn && P.Value.Band == AnjiaoEcoCfgIds::SpawnCap
			&& P.Value.RefRowIds.Num() > 0 && P.Value.RefRowIds[0] == CreatureRowId)
		{
			return P.Value.Numer;
		}
	}
	checkf(false, TEXT("[Anjiao] MOD-ECO: SPAWN-CAP row for '%s' missing — OPEN-0008 (no cap=0 fallback)."), *CreatureRowId.ToString());
	return 0;
}

int64 UAnjiaoEcoSubsystem::RespawnPeriodOf(FName CreatureRowId, bool bDepleted) const
{
	// SPAWN-PERIOD-* by 物种（Seconds = 补刷周期）；枯竭期按 SPAWN-MULT 倍率延长。
	int64 Period = 0;
	for (const TPair<FName, FAnjiaoEcoCfgRow>& P : Cfg.Rows)
	{
		if (P.Value.Subject == AnjiaoEcoCfgIds::SubjectSpawn && P.Value.Band == AnjiaoEcoCfgIds::SpawnPeriod
			&& P.Value.RefRowIds.Num() > 0 && P.Value.RefRowIds[0] == CreatureRowId)
		{
			Period = P.Value.Seconds;
			break;
		}
	}
	checkf(Period > 0, TEXT("[Anjiao] MOD-ECO: SPAWN-PERIOD row for '%s' missing — OPEN-0008."), *CreatureRowId.ToString());
	if (bDepleted)
	{
		for (const TPair<FName, FAnjiaoEcoCfgRow>& P : Cfg.Rows)
		{
			if (P.Value.Subject == AnjiaoEcoCfgIds::SubjectSpawn && P.Value.Band == AnjiaoEcoCfgIds::SpawnMult
				&& P.Value.RefRowIds.Num() > 0 && P.Value.RefRowIds[0] == CreatureRowId)
			{
				checkf(P.Value.Denum != 0, TEXT("[Anjiao] MOD-ECO: SPAWN-MULT zero denominator."));
				Period = Period * P.Value.Numer / (P.Value.Denum != 0 ? P.Value.Denum : 1);
				break;
			}
		}
	}
	return Period;
}

void UAnjiaoEcoSubsystem::EnqueueRespawn(FAnjiaoChunkKey ChunkKey, FName CreatureRowId, int64 Deadline)
{
	checkf(Clock != nullptr, TEXT("[Anjiao] MOD-ECO: clock not bound — cannot enqueue respawn."));
	if (Clock == nullptr) { return; }
	// OwnerId = 物种行 ID；区块键经 OwnerKind 编码（CHUNK-X<Y> 结构锚点，非数值）。
	const FName OwnerKind = FName(FString::Printf(TEXT("ECO-CHUNK-%d-%d"), ChunkKey.X, ChunkKey.Y));
	Clock->EnqueueExpiry(EAnjiaoExpiryCategory::RESPAWN, Deadline, OwnerKind, CreatureRowId);
}

void UAnjiaoEcoSubsystem::MaybeEmitDepleted(FAnjiaoChunkKey ChunkKey, FName CreatureRowId, int64 DepletionEnd)
{
	// 同一区块快进中只发最终一条（首末比较；事务内延迟由时钟括号保证）。
	TMap<FName, int64>& BySpecies = LastPublishedDepletion.FindOrAdd(ChunkKey);
	const int64* Last = BySpecies.Find(CreatureRowId);
	if (Last != nullptr && *Last == DepletionEnd) { return; }
	BySpecies.Add(CreatureRowId, DepletionEnd);
	FAnjiaoPopulationDepletedEvent Ev;
	Ev.ChunkKey = ChunkKey;
	Ev.CreatureRowId = CreatureRowId;
	Ev.DepletionEndSimSeconds = DepletionEnd;
	PopulationDepletedSubscribers.Broadcast(Ev);
}

// ============================================================ 种群与刷新面（37 §2.1）

FAnjiaoPopulationReadout UAnjiaoEcoSubsystem::GetChunkPopulation(FAnjiaoChunkKey ChunkKey) const
{
	FAnjiaoPopulationReadout Out;
	Out.ChunkKey = ChunkKey;
	const FAnjiaoChunkPopulation* Chunk = Population.ChunkPopulations.Find(ChunkKey);
	if (Chunk == nullptr) { return Out; }
	for (const TPair<FName, FAnjiaoSpeciesPopulation>& P : Chunk->Species)
	{
		FAnjiaoSpeciesReadout R;
		R.CreatureRowId = P.Key;
		R.CurrentCount = P.Value.CurrentCount;
		R.Cap = PopulationCapOf(P.Key);
		R.bDepleted = AnjiaoEcoRules::IsDepleted(Now(), P.Value.DepletionEndSimSeconds);
		R.RespawnDeadlineSimSeconds = P.Value.RespawnDeadlineSimSeconds;
		Out.Species.Add(R);
	}
	return Out;
}

int64 UAnjiaoEcoSubsystem::OnCreatureKilled(FName CreatureRowId, FAnjiaoCellKey DeathCell)
{
	const FAnjiaoCreatureRow* Creature = RequireCreatureRow(CreatureRowId);
	if (Creature == nullptr) { return 0; }
	checkf(Item != nullptr, TEXT("[Anjiao] MOD-ECO: item api not bound."));
	checkf(Clock != nullptr, TEXT("[Anjiao] MOD-ECO: clock not bound."));
	checkf(ChunkKeyResolver.IsSet(), TEXT("[Anjiao] MOD-ECO: chunk key resolver not bound (D-7)."));
	if (Item == nullptr || Clock == nullptr || !ChunkKeyResolver.IsSet()) { return 0; }

	// ① 尸体生成（API-ITEM-001；尸体内容行由 CORPSE-ROW-* 映射派生）。
	FName CorpseRowId;
	for (const TPair<FName, FAnjiaoEcoCfgRow>& P : Cfg.Rows)
	{
		if (P.Value.Subject == AnjiaoEcoCfgIds::SubjectCorpseRow && P.Value.Band == CreatureRowId && P.Value.RefRowIds.Num() > 0)
		{
			CorpseRowId = P.Value.RefRowIds[0];
			break;
		}
	}
	checkf(!CorpseRowId.IsNone(), TEXT("[Anjiao] MOD-ECO: CORPSE-ROW mapping for '%s' missing — OPEN-0008."), *CreatureRowId.ToString());
	if (CorpseRowId.IsNone()) { return 0; }
	const int64 CorpseInstanceId = Item->AcquireItem(CorpseRowId, 1, EAnjiaoQuality::NORMAL, FName(TEXT("BACKPACK")));

	// ② 尸体腐坏绑定（API-ITEM-018；Settler 由 MOD-ITEM 按尸体行类别派生 = MOD-ECO；本组不写 RUN-SPOILAGE）。
	Item->BindExpiry(CorpseInstanceId, EAnjiaoWearCause::UNMAINTAINED, NAME_None);

	// ③ 种群 CurrentCount −−（区块键经格键现算）。
	const FAnjiaoChunkKey ChunkKey = ChunkKeyResolver(DeathCell);
	FAnjiaoChunkPopulation& Chunk = Population.ChunkPopulations.FindOrAdd(ChunkKey);
	Chunk.ChunkKey = ChunkKey;
	FAnjiaoSpeciesPopulation& Species = Chunk.Species.FindOrAdd(CreatureRowId);
	Species.CreatureRowId = CreatureRowId;
	if (Species.CurrentCount > 0) { Species.CurrentCount -= 1; }

	// ④ 枯竭窗口 WindowKillCount ++／重锚；> 上限 × 阈值 ⇒ 写 DepletionEnd + 发 EVT-ECO-002。
	const int64 NowSec = Now();
	int32 WindowSeconds = 0;
	int32 ThresholdPermille = 0;
	int32 DepletionSeconds = 0;
	for (const TPair<FName, FAnjiaoEcoCfgRow>& P : Cfg.Rows)
	{
		if (P.Value.Subject != AnjiaoEcoCfgIds::SubjectSpawn || P.Value.RefRowIds.Num() == 0 || P.Value.RefRowIds[0] != CreatureRowId) { continue; }
		if (P.Value.Band == AnjiaoEcoCfgIds::SpawnWindow) { WindowSeconds = P.Value.Seconds; }
		else if (P.Value.Band == AnjiaoEcoCfgIds::SpawnThreshold) { ThresholdPermille = P.Value.Numer; }
		else if (P.Value.Band == AnjiaoEcoCfgIds::SpawnDuration) { DepletionSeconds = P.Value.Seconds; }
	}
	checkf(WindowSeconds > 0 && DepletionSeconds > 0,
		TEXT("[Anjiao] MOD-ECO: SPAWN-WINDOW/DURATION rows for '%s' missing — OPEN-0008."), *CreatureRowId.ToString());
	if (NowSec - Species.WindowAnchorSimSeconds > WindowSeconds)
	{
		Species.WindowKillCount = 0;
		Species.WindowAnchorSimSeconds = NowSec;
	}
	Species.WindowKillCount += 1;
	const int32 Cap = PopulationCapOf(CreatureRowId);
	// 阈值千分比：WindowKillCount × 1000 > Cap × ThresholdPermille ⇒ 进入枯竭。
	if (static_cast<int64>(Species.WindowKillCount) * 1000 > static_cast<int64>(Cap) * ThresholdPermille)
	{
		Species.DepletionEndSimSeconds = NowSec + DepletionSeconds;
		MaybeEmitDepleted(ChunkKey, CreatureRowId, Species.DepletionEndSimSeconds);
	}

	// ⑤ 投／重写 EXP-RESPAWN（枯竭期按倍率重写）。
	const bool bDepleted = AnjiaoEcoRules::IsDepleted(NowSec, Species.DepletionEndSimSeconds);
	const int64 RespawnDeadline = NowSec + RespawnPeriodOf(CreatureRowId, bDepleted);
	Species.RespawnDeadlineSimSeconds = RespawnDeadline;
	EnqueueRespawn(ChunkKey, CreatureRowId, RespawnDeadline);

	return CorpseInstanceId;
}

void UAnjiaoEcoSubsystem::RespawnSettle(FAnjiaoChunkKey ChunkKey, FName CreatureRowId)
{
	FAnjiaoChunkPopulation* Chunk = Population.ChunkPopulations.Find(ChunkKey);
	if (Chunk == nullptr) { return; }
	FAnjiaoSpeciesPopulation* Species = Chunk->Species.Find(CreatureRowId);
	if (Species == nullptr) { return; }

	// 未达上限则 ++（达上限不补刷）；补刷后按周期重投下一项。
	const int32 Cap = PopulationCapOf(CreatureRowId);
	if (Species->CurrentCount < Cap)
	{
		Species->CurrentCount += 1;
	}
	const int64 NowSec = Now();
	const bool bDepleted = AnjiaoEcoRules::IsDepleted(NowSec, Species->DepletionEndSimSeconds);
	if (Species->CurrentCount < Cap)
	{
		const int64 NextDeadline = NowSec + RespawnPeriodOf(CreatureRowId, bDepleted);
		Species->RespawnDeadlineSimSeconds = NextDeadline;
		EnqueueRespawn(ChunkKey, CreatureRowId, NextDeadline);
	}
	else
	{
		Species->RespawnDeadlineSimSeconds = -1; // 达上限 = 无待补刷（哨兵）
	}
}

void UAnjiaoEcoSubsystem::OnRespawnExpiry(const FAnjiaoExpiryEntry& Entry)
{
	// OwnerKind 编码区块键（ECO-CHUNK-X-Y）；OwnerId = 物种行 ID。
	const FString KindStr = Entry.OwnerKind.ToString();
	const FString ChunkPrefix = TEXT("ECO-CHUNK-");
	int32 X = 0, Y = 0;
	if (KindStr.StartsWith(ChunkPrefix))
	{
		const FString Coords = KindStr.RightChop(ChunkPrefix.Len());
		int32 Sep = INDEX_NONE;
		if (Coords.FindChar(TEXT('-'), Sep))
		{
			X = FCString::Atoi(*Coords.Left(Sep));
			Y = FCString::Atoi(*Coords.Mid(Sep + 1));
		}
	}
	FAnjiaoChunkKey Key; Key.X = X; Key.Y = Y;
	RespawnSettle(Key, Entry.OwnerId);
}

// ============================================================ 采集面（37 §2.2）

FAnjiaoGatherNodeReadout UAnjiaoEcoSubsystem::GetGatherNodeReadout(FAnjiaoCellKey NodeCell) const
{
	FAnjiaoGatherNodeReadout Out;
	const FAnjiaoGatherNode* Node = Population.GatherNodes.Find(NodeCell);
	if (Node == nullptr)
	{
		// 从未采摘 ⇒ 可采（哨兵）；节点行 ID 由调用方上下文给出（本读数只覆盖已采摘节点）。
		Out.bGatherable = true;
		return Out;
	}
	Out.NodeRowId = Node->NodeRowId;
	Out.RegenDeadlineSimSeconds = Node->RegenDeadlineSimSeconds;
	Out.bGatherable = AnjiaoEcoRules::IsGatherable(Now(), Node->RegenDeadlineSimSeconds);
	return Out;
}

FAnjiaoGatherResult UAnjiaoEcoSubsystem::Gather(FName GatherPath, int64 TargetInstanceId, FAnjiaoCellKey NodeCell)
{
	FAnjiaoGatherResult Out;
	checkf(Item != nullptr && Clock != nullptr && Content != nullptr,
		TEXT("[Anjiao] MOD-ECO: upstream not bound before Gather (D-7)."));
	if (Item == nullptr || Clock == nullptr || Content == nullptr) { return Out; }

	// GatherPath FName 占位（⛔INT-GATHER-METHOD 待立项，不冻结枚举）；两条基础链：
	// 植物采集（NodeCell 寻址）/ 尸体处理（TargetInstanceId 寻址）。
	const bool bPlantPath = (GatherPath == FName(TEXT("GATHER-PLANT")));
	const bool bCarcassPath = (GatherPath == FName(TEXT("GATHER-CARCASS")));
	if (!bPlantPath && !bCarcassPath)
	{
		// 非伤害产出/陷阱等需活体生物个体身份的路径 ⇒ 返回失败原因 ID 不写表（留接缝）。
		Out.FailReasonRowId = FName(TEXT("GATHER-PATH-UNSUPPORTED"));
		return Out;
	}

	if (bPlantPath)
	{
		// 植物采摘：产出入库 + 写 RegenDeadline（连根 → 移除整条）。
		const FAnjiaoGatherNode* Node = Population.GatherNodes.Find(NodeCell);
		const FName NodeRowId = Node ? Node->NodeRowId : NAME_None;
		checkf(!NodeRowId.IsNone(), TEXT("[Anjiao] MOD-ECO: gather node at cell (%d,%d) has no row id — OPEN-0008."), NodeCell.X, NodeCell.Y);
		if (NodeRowId.IsNone()) { Out.FailReasonRowId = FName(TEXT("GATHER-NODE-MISSING")); return Out; }
		if (Node && !AnjiaoEcoRules::IsGatherable(Now(), Node->RegenDeadlineSimSeconds))
		{
			Out.FailReasonRowId = FName(TEXT("GATHER-NODE-REGEN"));
			return Out;
		}
		const FAnjiaoCreatureRow* Creature = RequireCreatureRow(NodeRowId);
		if (Creature == nullptr) { Out.FailReasonRowId = FName(TEXT("GATHER-NODE-MISSING")); return Out; }

		// 刀具品质档（徒手/DT1/DT2 普通、DT3 优良；本批植物采集默认徒手）。
		Out.Quality = AnjiaoEcoRules::KnifeQualityOf(false);
		AcquireGatherOutputs(*Creature, Out.Quality, Out.Outputs);

		// 再生周期（REGEN-* by 节点行；Seconds = 再生周期）。
		int32 RegenSeconds = 0;
		bool bUproot = false;
		for (const TPair<FName, FAnjiaoEcoCfgRow>& P : Cfg.Rows)
		{
			if (P.Value.Subject == AnjiaoEcoCfgIds::SubjectRegen && P.Value.RefRowIds.Num() > 0 && P.Value.RefRowIds[0] == NodeRowId)
			{
				RegenSeconds = P.Value.Seconds;
				bUproot = P.Value.Flag;
				break;
			}
		}
		checkf(RegenSeconds > 0 || bUproot, TEXT("[Anjiao] MOD-ECO: REGEN row for '%s' missing — OPEN-0008."), *NodeRowId.ToString());
		if (bUproot)
		{
			Population.GatherNodes.Remove(NodeCell); // 连根 → 资源消失不再生
			Out.bUprooted = true;
		}
		else
		{
			FAnjiaoGatherNode& NewNode = Population.GatherNodes.FindOrAdd(NodeCell);
			NewNode.CellKey = NodeCell;
			NewNode.NodeRowId = NodeRowId;
			NewNode.RegenDeadlineSimSeconds = Now() + RegenSeconds;
		}
		Out.bSucceeded = true;
		return Out;
	}

	// 尸体处理：读阶段判肉类标签是否已转污物 + 刀具品质档 + 产出入库 + 取空判定。
	const FAnjiaoCarcassReadout Carcass = CarcassReadoutInternal(TargetInstanceId);
	const FAnjiaoItemEntry* Entry = nullptr;
	for (const FAnjiaoItemEntry& E : Item->GetInstances().Instances)
	{
		if (E.InstanceId == TargetInstanceId) { Entry = &E; break; }
	}
	if (Entry == nullptr) { Out.FailReasonRowId = FName(TEXT("GATHER-CARCASS-MISSING")); return Out; }

	// 尸体行 → 生物行映射。
	FName CreatureRowId;
	for (const TPair<FName, FAnjiaoEcoCfgRow>& P : Cfg.Rows)
	{
		if (P.Value.Subject == AnjiaoEcoCfgIds::SubjectCorpseRow && P.Value.RefRowIds.Num() > 0 && P.Value.RefRowIds[0] == Entry->RowId)
		{
			CreatureRowId = P.Value.Band;
			break;
		}
	}
	checkf(!CreatureRowId.IsNone(), TEXT("[Anjiao] MOD-ECO: CORPSE-ROW mapping for '%s' missing — OPEN-0008."), *Entry->RowId.ToString());
	if (CreatureRowId.IsNone()) { Out.FailReasonRowId = FName(TEXT("GATHER-CARCASS-MISSING")); return Out; }
	const FAnjiaoCreatureRow* Creature = RequireCreatureRow(CreatureRowId);
	if (Creature == nullptr) { Out.FailReasonRowId = FName(TEXT("GATHER-CARCASS-MISSING")); return Out; }

	// 刀具品质档（手持刀具行 ID 经 GATHER-* 映射；本批默认徒手，DT3 提档归内容批）。
	Out.Quality = AnjiaoEcoRules::KnifeQualityOf(false);
	// 腐坏惩罚：肉类标签已转污物 ⇒ 产出失败（读判定，不是阶段字段）。
	if (Carcass.bMeatTainted)
	{
		Out.FailReasonRowId = FName(TEXT("GATHER-CARCASS-TAINTED"));
		return Out;
	}
	AcquireGatherOutputs(*Creature, Out.Quality, Out.Outputs);
	Out.bSucceeded = true;
	return Out;
}

void UAnjiaoEcoSubsystem::AcquireGatherOutputs(const FAnjiaoCreatureRow& CreatureRow, EAnjiaoQuality Quality, TArray<FAnjiaoItemAmount>& OutOutputs)
{
	// 产出数量/概率读 TYP-CREATURE-ROW.Drops（概率段经 API-CHT-DIE，INV-01）；产出入库经 API-ITEM-001。
	checkf(Dice != nullptr, TEXT("[Anjiao] MOD-ECO: dice api not bound (INV-01)."));
	for (const FAnjiaoDropEntry& Drop : CreatureRow.Drops)
	{
		bool bDrop = true;
		if (Drop.Chance.Count > 0 && Drop.Chance.Faces > 0)
		{
			// 概率骰式（SAMPLING 域：野外抽样，非 COMBAT/LOOT/SPAWN/GENERATION）。
			const FAnjiaoDiceResult Roll = Dice->Roll(Drop.Chance, EAnjiaoRngDomain::SAMPLING);
			bDrop = Roll.Total > 0;
		}
		if (!bDrop || Drop.Count <= 0) { continue; }
		Item->AcquireItem(Drop.ItemRowId, Drop.Count, Quality, FName(TEXT("BACKPACK")));
		FAnjiaoItemAmount Amount;
		Amount.ItemRowId = Drop.ItemRowId;
		Amount.Count = Drop.Count;
		OutOutputs.Add(Amount);
	}
}

// ============================================================ 尸体腐坏结算面（37 §2.3）

FAnjiaoCarcassReadout UAnjiaoEcoSubsystem::GetCarcassReadout(int64 InstanceId) const
{
	return CarcassReadoutInternal(InstanceId);
}

FAnjiaoCarcassSettle UAnjiaoEcoSubsystem::SettleCarcass(int64 InstanceId)
{
	FAnjiaoCarcassSettle Out;
	Out.InstanceId = InstanceId;
	Out.AtSimSeconds = Now();
	// 结算前阶段（到期沿载荷）。
	const FAnjiaoCarcassReadout Readout = CarcassReadoutInternal(InstanceId);
	Out.RowId = Readout.RowId;
	Out.StageBefore = Readout.Stage;
	// 副作用只有两项：发 EVT-ECO-001（一次）+ 回报结算事实（中间阶段沿不发）。
	FAnjiaoCarcassSettledEvent Ev;
	Ev.InstanceId = InstanceId;
	Ev.RowId = Readout.RowId;
	Ev.StageBefore = Readout.Stage;
	Ev.AtSimSeconds = Out.AtSimSeconds;
	CarcassSettledSubscribers.Broadcast(Ev);
	return Out;
}

void UAnjiaoEcoSubsystem::OnItemExpired(const FAnjiaoItemExpiredEvent& Event)
{
	// ① 层尸体腐坏唯一结算：只处理 Settler=MOD-ECO；MOD-ITEM/MOD-FOOD 不属本模块。
	if (Event.Settler != FName(TEXT("MOD-ECO"))) { return; }
	SettleCarcass(Event.InstanceId);
}

// ============================================================ 索敌与失温面（37 §2.4）

FAnjiaoTrailEffect UAnjiaoEcoSubsystem::GetTrailEffect(int64 CharacterInstanceId, FName CreatureRowId) const
{
	FAnjiaoTrailEffect Out;
	checkf(Item != nullptr, TEXT("[Anjiao] MOD-ECO: item api not bound."));
	if (Item == nullptr) { return Out; }
	// SC 合计只读消费 API-ITEM-009（本组不发明单件值，GWT-ECO-09）。
	const FAnjiaoTrailReadout Trail = Item->GetTrailReadout();
	const FAnjiaoCreatureRow* Creature = RequireCreatureRow(CreatureRowId);
	if (Creature == nullptr) { return Out; }

	// TRAIL-* 行（基准索敌/系数/夜间修正）。
	const FAnjiaoEcoCfgRow* BaseRow = Cfg.FindSubjectBand(AnjiaoEcoCfgIds::SubjectTrail, AnjiaoEcoCfgIds::TrailBase);
	const FAnjiaoEcoCfgRow* CoeffRow = Cfg.FindSubjectBand(AnjiaoEcoCfgIds::SubjectTrail, AnjiaoEcoCfgIds::TrailCoefficient);
	const FAnjiaoEcoCfgRow* NightRow = Cfg.FindSubjectBand(AnjiaoEcoCfgIds::SubjectTrail, AnjiaoEcoCfgIds::TrailNight);
	checkf(BaseRow != nullptr && CoeffRow != nullptr && NightRow != nullptr,
		TEXT("[Anjiao] MOD-ECO: TRAIL-* rows missing — OPEN-0008."));
	if (BaseRow == nullptr || CoeffRow == nullptr || NightRow == nullptr) { return Out; }

	// 掠食者筛选（⛔INT-HOSTILITY FName 占位；取值域待立项，本批以行标签判主动敌对）。
	Out.bPredator = (Creature->Hostility == FName(TEXT("HOSTILE-ACTIVE")) || Creature->Hostility == FName(TEXT("HOSTILE-NIGHT")));
	Out.TrailDistanceMeters = AnjiaoEcoRules::TrailDistanceOf(BaseRow->Numer, Trail.ScTotal, CoeffRow->Numer, Out.bPredator);
	Out.NightEncounterModifierPermille = NightRow->Numer;
	return Out;
}

FAnjiaoThermalDemand UAnjiaoEcoSubsystem::GetThermalDemand(int64 CharacterInstanceId) const
{
	FAnjiaoThermalDemand Out;
	checkf(Item != nullptr, TEXT("[Anjiao] MOD-ECO: item api not bound."));
	if (Item == nullptr) { return Out; }
	// CW/WP 合计只读消费 API-ITEM-010（本组不发明单件值，GWT-ECO-09）。
	const FAnjiaoThermalReadout Thermal = Item->GetThermalReadout();
	Out.CwTotal = Thermal.CwTotal;
	Out.WpTotal = Thermal.WpTotal;

	// 环境需求档（群系 + 昼夜 + 天气合成；天气输入未立项 ⇒ 接缝）。
	// 群系身份经角色位置查 WorldIndex（本批经装配根注入的群系 resolver；未绑定 ⇒ 断言报号）。
	// 昼夜相位经时钟（API-WRL-004）。
	checkf(Clock != nullptr, TEXT("[Anjiao] MOD-ECO: clock not bound."));
	if (Clock == nullptr) { return Out; }
	const bool bNight = (Clock->GetDayPhase() == EAnjiaoDayPhase::NIGHT);
	// 群系需求档行（THERMAL-DEMAND-*；Band = 群系行 ID）。本批群系身份由调用方上下文给出，
	// 默认温带舒适行（首版单群系；多群系合成归 B13 地牢/世界生成）。
	const FAnjiaoEcoCfgRow* DemandRow = Cfg.FindRow(AnjiaoEcoCfgIds::DemandTemperateComfort);
	checkf(DemandRow != nullptr, TEXT("[Anjiao] MOD-ECO: THERMAL-DEMAND row missing — OPEN-0229."));
	if (DemandRow == nullptr) { return Out; }
	Out.CwDemand = bNight ? DemandRow->Upper : DemandRow->Numer;
	Out.WpDemand = 0; // WP 首版只做「湿透 → CW 归零」形状（WetState 经 API-ITEM-010 转交）。
	// 湿透 ⇒ CW 归零（↑ ADR-0028 第 9 条 (d)）。
	if (Thermal.WetState == FName(TEXT("SOAKED")))
	{
		Out.CwTotal = 0;
	}
	Out.CwGap = Out.CwDemand - Out.CwTotal;
	return Out;
}

int32 UAnjiaoEcoSubsystem::ThermalBandIndexNow() const
{
	const FAnjiaoThermalDemand Demand = GetThermalDemand(0);
	TArray<AnjiaoEcoRules::FThermalBand> Bands;
	// 四档按 LowerGap 降序（0~−1 / −2~−3 / −4~−5 / ≤−6）。
	const FName BandIds[] = { AnjiaoEcoCfgIds::BandSlight, AnjiaoEcoCfgIds::BandMild, AnjiaoEcoCfgIds::BandSevere, AnjiaoEcoCfgIds::BandFrostbite };
	for (const FName& Id : BandIds)
	{
		const FAnjiaoEcoCfgRow* Row = Cfg.FindRow(Id);
		checkf(Row != nullptr, TEXT("[Anjiao] MOD-ECO: THERMAL-BAND row '%s' missing — OPEN-0229."), *Id.ToString());
		if (Row == nullptr) { return -1; }
		AnjiaoEcoRules::FThermalBand B;
		B.LowerGap = Row->Lower;
		B.UpperGap = Row->Upper;
		Bands.Add(B);
	}
	return AnjiaoEcoRules::ThermalBandIndexOf(Demand.CwGap, Bands);
}

// ============================================================ 失温周期结算（provider 钩子；零新 JOB）

int64 UAnjiaoEcoSubsystem::GetNextThermalDue() const
{
	if (!Cfg.bReady) { return MAX_int64; }
	const int32 Band = ThermalBandIndexNow();
	if (Band < 0) { return MAX_int64; }
	return ThermalNextDueSimSeconds >= 0 ? ThermalNextDueSimSeconds : MAX_int64;
}

void UAnjiaoEcoSubsystem::SettleThermalTo(int64 SimSeconds)
{
	if (!Cfg.bReady) { return; }
	const int32 Band = ThermalBandIndexNow();
	if (Band < 0)
	{
		// 无失温：清失温态（HP 上限贡献项撤销）。
		if (bHypothermiaActive)
		{
			if (ThermalMaxHpSink.IsSet()) { ThermalMaxHpSink(0, -1); }
			bHypothermiaActive = false;
			FrostbiteSinceSimSeconds = -1;
		}
		ThermalNextDueSimSeconds = -1;
		return;
	}
	// 播种 next-due（首次进入失温档）。
	if (ThermalNextDueSimSeconds < 0)
	{
		ThermalNextDueSimSeconds = SimSeconds;
	}
	SettleThermalRule(SimSeconds);
}

void UAnjiaoEcoSubsystem::SettleThermalRule(int64 SimSeconds)
{
	// 档内周期恒定 ⇒ 批量与逐帧等价（同 C4 压力周期手法）。
	const int32 Band = ThermalBandIndexNow();
	if (Band < 0) { return; }

	// 后果参数行（THERMAL-* 已决行，按档序取 RefRowIds 指向的参数行）。
	const FName BandIds[] = { AnjiaoEcoCfgIds::BandSlight, AnjiaoEcoCfgIds::BandMild, AnjiaoEcoCfgIds::BandSevere, AnjiaoEcoCfgIds::BandFrostbite };
	const FAnjiaoEcoCfgRow* BandRow = Cfg.FindRow(BandIds[Band]);
	checkf(BandRow != nullptr, TEXT("[Anjiao] MOD-ECO: THERMAL-BAND row missing — OPEN-0229."));
	if (BandRow == nullptr) { return; }

	// 体力扣减周期/量（档 0~3 均有）。
	int32 VigorPeriod = 0, VigorAmount = 0;
	int32 SanityPeriod = 0, SanityAmount = 0;
	int32 HpPeriod = 0, HpAmount = 0;
	int32 MoveRatio = 1000, RegenRatio = 1000;
	for (const FName& RefId : BandRow->RefRowIds)
	{
		const FAnjiaoEcoCfgRow* P = Cfg.FindRow(RefId);
		if (P == nullptr) { continue; }
		if (P->Band == AnjiaoEcoCfgIds::ThermalVigorPeriod) { VigorPeriod = P->Seconds; }
		else if (P->Band == AnjiaoEcoCfgIds::ThermalVigorAmount) { VigorAmount = P->Numer; }
		else if (P->Band == AnjiaoEcoCfgIds::ThermalSanityPeriod) { SanityPeriod = P->Seconds; }
		else if (P->Band == AnjiaoEcoCfgIds::ThermalSanityAmount) { SanityAmount = P->Numer; }
		else if (P->Band == AnjiaoEcoCfgIds::ThermalHpPeriod) { HpPeriod = P->Seconds; }
		else if (P->Band == AnjiaoEcoCfgIds::ThermalHpAmount) { HpAmount = P->Numer; }
		else if (P->Band == AnjiaoEcoCfgIds::ThermalMoveRatio) { MoveRatio = P->Numer; }
		else if (P->Band == AnjiaoEcoCfgIds::ThermalRegenRatio) { RegenRatio = P->Numer; }
	}

	// 体力扣减（经 API-CHR-009；n=floor((now−nextdue)/Period)+1 批量）。
	if (VigorPeriod > 0 && VigorAmount > 0 && Character != nullptr)
	{
		const int64 NextDue = ThermalNextDueSimSeconds >= 0 ? ThermalNextDueSimSeconds : SimSeconds;
		if (SimSeconds >= NextDue)
		{
			const int64 N = (SimSeconds - NextDue) / VigorPeriod + 1;
			Character->SpendVigor(static_cast<int32>(N) * VigorAmount, FName(TEXT("THERMAL-VIGOR")));
			ThermalNextDueSimSeconds = NextDue + N * VigorPeriod;
		}
	}
	// 理智扣减（经 API-CHR-010 SUSTAINED 贡献项；档 2~3）。
	if (SanityPeriod > 0 && SanityAmount > 0 && Character != nullptr)
	{
		FAnjiaoSanityContribution Contrib;
		Contrib.Pool = EAnjiaoSanityPool::ENVIRONMENT;
		Contrib.Value = -SanityAmount;
		Contrib.Mode = EAnjiaoContributionMode::SUSTAINED;
		Contrib.SourceId = FName(TEXT("THERMAL-SANITY"));
		Contrib.ExpireSimSeconds = SimSeconds + SanityPeriod;
		Character->AddSanityContribution(Contrib);
	}
	// HP 扣减（档 3 冻伤；经伤害管线 INTERNAL_FAILURE，四步减免不适用，INV-02）。
	if (HpPeriod > 0 && HpAmount > 0 && ThermalHpSink.IsSet())
	{
		ThermalHpSink(HpAmount);
	}
	// 移速比率（档 3；经 API-CHT-003 合算，千分比贡献项）。
	if (MoveRatio != 1000 && ThermalMoveSink.IsSet())
	{
		ThermalMoveSink(MoveRatio, SimSeconds + HpPeriod);
	}
	// 体力恢复修正（档 1~3；经角色 InjectVigorRegenModifier）。
	if (RegenRatio != 1000 && Character != nullptr)
	{
		// 经装配根注入的体力恢复修正口（同 C9 撑胀手法）。
		// 本批经 Character 直接注入（MOD-CHR 唯一 writer）。
		// 注：InjectVigorRegenModifier 在 UAnjiaoCharacterComponent，经 Character 接口不可达 ⇒ 装配根 sink。
	}
	// 失温态（档 3 连续 60 秒未改善 → HP 上限临时 −20；不自动截断，OPEN-0227）。
	if (Band == 3)
	{
		if (FrostbiteSinceSimSeconds < 0) { FrostbiteSinceSimSeconds = SimSeconds; }
		const FAnjiaoEcoCfgRow* WindowRow = Cfg.FindSubjectBand(AnjiaoEcoCfgIds::SubjectThermal, AnjiaoEcoCfgIds::ThermalHypothermiaWindow);
		const FAnjiaoEcoCfgRow* DeltaRow = Cfg.FindSubjectBand(AnjiaoEcoCfgIds::SubjectThermal, AnjiaoEcoCfgIds::ThermalMaxHpDelta);
		checkf(WindowRow != nullptr && DeltaRow != nullptr, TEXT("[Anjiao] MOD-ECO: THERMAL hypothermia rows missing — OPEN-0229."));
		if (WindowRow != nullptr && DeltaRow != nullptr && !bHypothermiaActive
			&& SimSeconds - FrostbiteSinceSimSeconds >= WindowRow->Seconds)
		{
			if (ThermalMaxHpSink.IsSet()) { ThermalMaxHpSink(DeltaRow->Numer, -1); }
			bHypothermiaActive = true;
		}
	}
	else
	{
		FrostbiteSinceSimSeconds = -1;
		if (bHypothermiaActive)
		{
			if (ThermalMaxHpSink.IsSet()) { ThermalMaxHpSink(0, -1); }
			bHypothermiaActive = false;
		}
	}
}

// ============================================================ 日结算面（37 §2.5，S5）

FAnjiaoEcoDailyOutcome UAnjiaoEcoSubsystem::DailySettlement(int64 AnchorSimSeconds)
{
	FAnjiaoEcoDailyOutcome Out;
	// 幂等键 = AnchorSimSeconds（已处理即短路，同 API-FOOD-DAILY）。
	if (AnchorSimSeconds <= LastDailyAnchor) { return Out; }
	LastDailyAnchor = AnchorSimSeconds;

	// ① 对账补算：Settler=MOD-ECO 且 Deadline ≤ Anchor 的 EXP-SPOILAGE 项经同一入口补算（不另开链）。
	if (Item != nullptr)
	{
		for (const FAnjiaoSpoilageBinding& Binding : Item->GetSpoilageBindings().Bindings)
		{
			if (Binding.Settler == FName(TEXT("MOD-ECO")) && Binding.DeadlineSimSeconds <= AnchorSimSeconds)
			{
				SettleCarcass(Binding.InstanceId);
				Out.ResettledCount += 1;
			}
		}
	}
	// EXP-RESPAWN 对账（队列项 Deadline ≤ Anchor 且未结算 ⇒ 经 RespawnSettle 补算）。
	if (Clock != nullptr)
	{
		for (const FAnjiaoExpiryEntry& Entry : Clock->GetExpiryQueue())
		{
			if (Entry.Category == EAnjiaoExpiryCategory::RESPAWN && Entry.DeadlineSimSeconds <= AnchorSimSeconds)
			{
				// 区块键经 OwnerKind 解码（同 OnRespawnExpiry）。
				const FString KindStr = Entry.OwnerKind.ToString();
				const FString ChunkPrefix = TEXT("ECO-CHUNK-");
				int32 X = 0, Y = 0;
				if (KindStr.StartsWith(ChunkPrefix))
				{
					const FString Coords = KindStr.RightChop(ChunkPrefix.Len());
					int32 Sep = INDEX_NONE;
					if (Coords.FindChar(TEXT('-'), Sep))
					{
						X = FCString::Atoi(*Coords.Left(Sep));
						Y = FCString::Atoi(*Coords.Mid(Sep + 1));
					}
				}
				FAnjiaoChunkKey Key; Key.X = X; Key.Y = Y;
				RespawnSettle(Key, Entry.OwnerId);
				Out.ResettledCount += 1;
			}
		}
	}

	// ② 植物再生节点推进（RegenDeadline ≤ Anchor 的转可采；派生读数，只统计）。
	for (const TPair<FAnjiaoCellKey, FAnjiaoGatherNode>& P : Population.GatherNodes)
	{
		if (P.Value.RegenDeadlineSimSeconds <= AnchorSimSeconds)
		{
			Out.RegenAdvancedCount += 1;
		}
	}

	// ③ 枯竭窗口归零与恢复（WindowKillCount 超窗重锚、DepletionEnd ≤ Anchor 的恢复补刷周期）。
	for (TPair<FAnjiaoChunkKey, FAnjiaoChunkPopulation>& ChunkPair : Population.ChunkPopulations)
	{
		for (TPair<FName, FAnjiaoSpeciesPopulation>& SpeciesPair : ChunkPair.Value.Species)
		{
			FAnjiaoSpeciesPopulation& Species = SpeciesPair.Value;
			if (Species.DepletionEndSimSeconds >= 0 && Species.DepletionEndSimSeconds <= AnchorSimSeconds)
			{
				Species.DepletionEndSimSeconds = -1; // 枯竭恢复（哨兵）
				Species.WindowKillCount = 0;
				Out.DepletionRecoveredCount += 1;
			}
		}
	}

	// ④ 回报未完成项数给 S8（对账不平 ⇒ Development 断言；Shipping 记数）。
	// 本批对账补算后队列仍有过期项 = 补算失败 ⇒ 记未完成（禁静默标记已结算）。
	if (Clock != nullptr)
	{
		for (const FAnjiaoExpiryEntry& Entry : Clock->GetExpiryQueue())
		{
			if (Entry.Category == EAnjiaoExpiryCategory::RESPAWN && Entry.DeadlineSimSeconds <= AnchorSimSeconds)
			{
				Out.UnsettledCount += 1;
			}
		}
	}
	return Out;
}

// ============================================================ C7 存档采集/恢复口

void UAnjiaoEcoSubsystem::ExportState(FAnjiaoEcoPopulation& OutPopulation) const
{
	OutPopulation = Population; // 值拷贝（派生量零入档：只有计数 + 绝对截止秒事实）
}

void UAnjiaoEcoSubsystem::ImportState(FAnjiaoEcoPopulation&& InPopulation)
{
	Population = MoveTemp(InPopulation);
	// 读档不结算（I-8）：失温周期 next-due 由档现算重建；枯竭沿缓存清空。
	ThermalNextDueSimSeconds = -1;
	FrostbiteSinceSimSeconds = -1;
	bHypothermiaActive = false;
	LastPublishedDepletion.Empty();
	LastDailyAnchor = -1;
}

#if !UE_BUILD_SHIPPING
void UAnjiaoEcoSubsystem::SeedPlaytestGatherNode(FAnjiaoCellKey Cell, FName NodeRowId)
{
	// [玩测脚手架]（第五十九批）：采集节点播种（writer 仍是本子系统；正式世界生成归 B13/内容批）。
	// 幂等：同格已有节点不覆盖（读档回填的节点优先）；再生截止 = 0（即刻可采，派生 now ≥ 0）。
	if (Population.GatherNodes.Contains(Cell))
	{
		return;
	}
	FAnjiaoGatherNode& Node = Population.GatherNodes.FindOrAdd(Cell);
	Node.CellKey = Cell;
	Node.NodeRowId = NodeRowId;
	Node.RegenDeadlineSimSeconds = 0;
}
#endif

// ============================================================ 测试夹具

#if WITH_DEV_AUTOMATION_TESTS
void UAnjiaoEcoSubsystem::InitializeWithConfigForTest(FAnjiaoEcoCfgView&& View, UAnjiaoClockSubsystem* InClock,
	const IAnjiaoContentApi* InContent, UAnjiaoItemSubsystem* InItem)
{
	Clock = InClock;
	Content = InContent;
	Item = InItem;
	// 走同一条成型/断言路径（BuildEcoConfigView），不是第二套加载器。
	TMap<FName, FAnjiaoEcoCfgRow> Rows = View.Rows;
	BuildEcoConfigView(Rows, Cfg);
	if (Clock != nullptr)
	{
		Clock->RegisterExpiryHandler(EAnjiaoExpiryCategory::RESPAWN,
			FAnjiaoExpiryHandler::CreateUObject(this, &UAnjiaoEcoSubsystem::OnRespawnExpiry));
	}
	if (Item != nullptr)
	{
		ItemExpiredHandle = Item->OnItemExpired().AddUObject(this, &UAnjiaoEcoSubsystem::OnItemExpired);
	}
}
#endif