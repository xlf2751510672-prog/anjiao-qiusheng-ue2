// Anjiao · UAnjiaoFacilitySubsystem 实现（C9 MOD-BLD）。
// 四面唯一 writer + 设施发号器；EXP-BUILD/EXP-PRODUCTION 经 JOB-EXPIRY-TICK；零新 JOB/零随机/零 HP 写/零 SpawnActor。
#include "Facility/AnjiaoFacilitySubsystem.h"
#include "Facility/AnjiaoFacilityCfgView.h"
#include "World/AnjiaoClockSubsystem.h"
#include "Item/AnjiaoItemSubsystem.h"
#include "Services/AnjiaoCharacterApi.h"
#include "Services/AnjiaoFacilityRules.h"
#include "Data/AnjiaoCheckedTableLoad.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Algo/Sort.h"

// ============================================================ 宿主生命周期

bool UAnjiaoFacilitySubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE || WorldType == EWorldType::Editor;
}

void UAnjiaoFacilitySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// 不加载配置（同 C3~C8）；装配根显式调 LoadFacilityConfig（SEQ-BOOT）。
}

void UAnjiaoFacilitySubsystem::Deinitialize()
{
	if (Clock != nullptr)
	{
		if (SeasonChangedHandle.IsValid())
		{
			Clock->OnSeasonChanged().Remove(SeasonChangedHandle);
			SeasonChangedHandle.Reset();
		}
	}
	Clock = nullptr;
	Item = nullptr;
	Content = nullptr;
	Character = nullptr;
	Super::Deinitialize();
}

void UAnjiaoFacilitySubsystem::LoadFacilityConfig()
{
	checkf(!Cfg.bReady, TEXT("[Anjiao] DT_FacilityCfg already loaded — one-shot成型 (ADR-S-0012 I-2)."));
	checkf(Clock != nullptr, TEXT("[Anjiao] MOD-BLD: clock not bound before LoadFacilityConfig (D-7)."));
	checkf(Content != nullptr, TEXT("[Anjiao] MOD-BLD: content api not bound before LoadFacilityConfig (D-7)."));

	TMap<FName, FAnjiaoFacilityCfgRow> Rows;
	const TArray<FName> Fields = AnjiaoCheckedTableLoad::FieldSet({
		TEXT("Id"), TEXT("Kind"), TEXT("Subject"), TEXT("Band"), TEXT("WearTrigger"),
		TEXT("Numer"), TEXT("Denum"), TEXT("Lower"), TEXT("Upper"), TEXT("Seconds"),
		TEXT("Flag"), TEXT("RefRowIds"), TEXT("RoundingMode"), TEXT("SourceRef") });
	AnjiaoCheckedTableLoad::LoadTableChecked<FAnjiaoFacilityCfgRow>(TEXT("/Game/Data/DT_FacilityCfg.DT_FacilityCfg"),
		FAnjiaoFacilityCfgRow::StaticStruct(), Fields, &FAnjiaoFacilityCfgRow::Id, Rows, TEXT("MOD-BLD"));
	BuildFacilityConfigView(Rows, Cfg);

	// 注册 BUILD/PRODUCTION 到期回调（一类一权威；MOD-BLD 独占这两类）。
	Clock->RegisterExpiryHandler(EAnjiaoExpiryCategory::BUILD,
		FAnjiaoExpiryHandler::CreateUObject(this, &UAnjiaoFacilitySubsystem::OnBuildExpiry));
	Clock->RegisterExpiryHandler(EAnjiaoExpiryCategory::PRODUCTION,
		FAnjiaoExpiryHandler::CreateUObject(this, &UAnjiaoFacilitySubsystem::OnProductionExpiry));

	// 季沿订阅（PER_SEASON 维度推进；EVT-WRL-004，唯一订阅事件）。
	SeasonChangedHandle = Clock->OnSeasonChanged().AddUObject(this, &UAnjiaoFacilitySubsystem::OnSeasonChanged);
}

// ============================================================ 内部助手

int64 UAnjiaoFacilitySubsystem::Now() const
{
	return Clock ? Clock->GetSimSeconds() : 0;
}

FAnjiaoFacilityEntry* UAnjiaoFacilitySubsystem::FindInstance(int64 FacilityInstanceId)
{
	for (FAnjiaoFacilityEntry& Entry : Instances.Instances)
	{
		if (Entry.FacilityInstanceId == FacilityInstanceId) { return &Entry; }
	}
	return nullptr;
}

const FAnjiaoFacilityEntry* UAnjiaoFacilitySubsystem::FindInstance(int64 FacilityInstanceId) const
{
	for (const FAnjiaoFacilityEntry& Entry : Instances.Instances)
	{
		if (Entry.FacilityInstanceId == FacilityInstanceId) { return &Entry; }
	}
	return nullptr;
}

const FAnjiaoFacilityRow* UAnjiaoFacilitySubsystem::RequireFacilityRow(FName RowId) const
{
	checkf(Content != nullptr, TEXT("[Anjiao] MOD-BLD: content api not bound."));
	const FAnjiaoFacilityRow* Row = Content ? Content->FindFacilityRow(RowId) : nullptr;
	checkf(Row != nullptr, TEXT("[Anjiao] MOD-BLD: facility row '%s' missing — OPEN-0008."), *RowId.ToString());
	return Row;
}

int32 UAnjiaoFacilitySubsystem::FuelQuantityOf(const FAnjiaoFacilityEntry& Entry) const
{
	// 损耗层 L2 余量 = 燃料实例 Quantity（派生；本模块零字段，ADR-S-0014 D-3）。
	if (Entry.FuelSlotItemInstanceId == 0 || Item == nullptr) { return 0; }
	for (const FAnjiaoItemEntry& ItemEntry : Item->GetInstances().Instances)
	{
		if (ItemEntry.InstanceId == Entry.FuelSlotItemInstanceId) { return ItemEntry.Quantity; }
	}
	return 0; // 燃料实例已不存在（被消耗/移走）⇒ 空槽 ⇒ 停产
}

bool UAnjiaoFacilitySubsystem::AnyWearHalted(int64 FacilityInstanceId) const
{
	const FAnjiaoFacilityDecaySet* Set = Wear.Entries.Find(FacilityInstanceId);
	if (Set == nullptr) { return false; }
	for (const FAnjiaoFacilityDecay& Decay : Set->Decays)
	{
		// 查 WEAR-L3-* 档行（Subject=WEAR-L3，Band 列承载档名；Flag=true ⇒ 停产档）。
		const TArray<const FAnjiaoFacilityCfgRow*> BandRows = Cfg.RowsWithSubject(AnjiaoFacilityCfgIds::SubjectWearL3);
		bool bHalted = false;
		AnjiaoFacilityRules::WearBandOf(Decay.CurrentValue, BandRows, bHalted);
		if (bHalted) { return true; }
	}
	return false;
}

EAnjiaoFacilityState UAnjiaoFacilitySubsystem::StateOf(const FAnjiaoFacilityEntry& Entry) const
{
	return AnjiaoFacilityRules::FacilityStateOf(Entry, FuelQuantityOf(Entry),
		AnyWearHalted(Entry.FacilityInstanceId), Now());
}

void UAnjiaoFacilitySubsystem::MaybeEmitStateChanged(int64 FacilityInstanceId, EAnjiaoFacilityState PrevState)
{
	const FAnjiaoFacilityEntry* Entry = FindInstance(FacilityInstanceId);
	if (Entry == nullptr) { return; }
	const EAnjiaoFacilityState NewState = StateOf(*Entry);
	const EAnjiaoFacilityState* Last = LastPublishedState.Find(FacilityInstanceId);
	const EAnjiaoFacilityState Baseline = Last ? *Last : PrevState;
	if (NewState == Baseline) { return; }
	FAnjiaoFacilityStateChangedEvent Ev;
	Ev.FacilityInstanceId = FacilityInstanceId;
	Ev.RowId = Entry->RowId;
	Ev.PrevState = Baseline;
	Ev.NewState = NewState;
	Ev.AtSimSeconds = Now();
	LastPublishedState.Add(FacilityInstanceId, NewState);
	StateChangedSubscribers.Broadcast(Ev);
}

void UAnjiaoFacilitySubsystem::MaybeEmitWearChanged(int64 FacilityInstanceId, FName DimensionRowId, FName PrevBand, FName NewBand)
{
	if (PrevBand == NewBand) { return; }
	FAnjiaoFacilityWearChangedEvent Ev;
	Ev.FacilityInstanceId = FacilityInstanceId;
	Ev.DimensionRowId = DimensionRowId;
	Ev.PrevBand = PrevBand;
	Ev.NewBand = NewBand;
	Ev.AtSimSeconds = Now();
	WearChangedSubscribers.Broadcast(Ev);
}

// ============================================================ 建造面（001~007）

FAnjiaoPlaceCheck UAnjiaoFacilitySubsystem::CanPlaceAt(FName RowId, EAnjiaoFacilityTier TargetTier, FAnjiaoCellKey AnchorCell) const
{
	const FAnjiaoFacilityRow* Row = RequireFacilityRow(RowId);
	if (Row == nullptr) { return FAnjiaoPlaceCheck(); }
	return AnjiaoFacilityRules::CanPlaceAt(Instances.Instances, RowId, Row->FootprintCells, AnchorCell);
}

FAnjiaoBuildQuote UAnjiaoFacilitySubsystem::QuoteBuild(FName RowId, EAnjiaoFacilityTier TargetTier, FAnjiaoCellKey AnchorCell) const
{
	const FAnjiaoFacilityRow* Row = RequireFacilityRow(RowId);
	if (Row == nullptr) { return FAnjiaoBuildQuote(); }

	// BUILD-* 行按设施行 ID 寻址（Subject=BUILD，Band=设施行 ID）。
	const FAnjiaoFacilityCfgRow* BuildRow = nullptr;
	for (const FAnjiaoFacilityCfgRow* Candidate : Cfg.RowsWithSubject(AnjiaoFacilityCfgIds::SubjectBuild))
	{
		if (Candidate->Band == RowId) { BuildRow = Candidate; break; }
	}
	const int32 SameCount = AnjiaoFacilityRules::SameRowCount(Instances.Instances, RowId);
	// 升级判定：同锚点已有同类件且 TargetTier 更高（本批以现存同类件最高档比较）。
	bool bIsUpgrade = false;
	for (const FAnjiaoFacilityEntry& Entry : Instances.Instances)
	{
		if (Entry.RowId == RowId && static_cast<int32>(TargetTier) > static_cast<int32>(Entry.Tier))
		{ bIsUpgrade = true; break; }
	}
	FAnjiaoBuildQuote Quote = AnjiaoFacilityRules::QuoteBuild(*Row, BuildRow, SameCount, bIsUpgrade);
	// 占地复核（放不下的位置报出来的价是废价，C3 先于 C4）。
	const FAnjiaoPlaceCheck Place = AnjiaoFacilityRules::CanPlaceAt(Instances.Instances, RowId, Row->FootprintCells, AnchorCell);
	if (!Place.bCanPlace)
	{
		Quote.bValid = false;
		Quote.FailReasonRowId = FName(TEXT("FAC-BLOCK-FOOTPRINT"));
	}
	return Quote;
}

FAnjiaoBuildQuote UAnjiaoFacilitySubsystem::BeginBuild(FName RowId, EAnjiaoFacilityTier TargetTier, FAnjiaoCellKey AnchorCell)
{
	FAnjiaoBuildQuote Quote = QuoteBuild(RowId, TargetTier, AnchorCell);
	if (!Quote.bValid) { return Quote; }

	// C5 前置：体力非零 ∧ 饥饿达标（API-CHR-006/007；不足即无法开工）。
	if (Character != nullptr)
	{
		const FAnjiaoPressureEffects Effects = Character->GetPressureEffects();
		if (!Effects.bBuildAllowed)
		{
			Quote.bValid = false;
			Quote.FailReasonRowId = FName(TEXT("FAC-BLOCK-VIGOR"));
			return Quote;
		}
	}

	// 原子扣料（先全量校验再逐条；任一失败整单回滚，GWT-BLD-09）。
	// 建造材料经扣料族序计划取用（背包优先；本批简化为按 GetDeductionOrder 计划）。
	const TArray<FAnjiaoIngredientUsed> Plan = GetDeductionOrder(Quote.Materials, AnchorCell);
	// 料齐校验：计划须逐料覆盖需求（料缺 ⇒ 整单拒绝，禁止半成品）。
	bool bMaterialsSufficient = true;
	for (const FAnjiaoItemAmount& Need : Quote.Materials)
	{
		int32 Planned = 0;
		for (const FAnjiaoIngredientUsed& Take : Plan)
		{
			if (Take.ItemRowId == Need.ItemRowId) { Planned += Take.Count; }
		}
		if (Planned < Need.Count) { bMaterialsSufficient = false; break; }
	}
	TArray<FAnjiaoItemAmount> Deducted;
	if (!bMaterialsSufficient || !DeductMaterialsAtomic(Plan, FName(TEXT("FAC-REASON-BUILD")), Deducted))
	{
		Quote.bValid = false;
		Quote.FailReasonRowId = FName(TEXT("FAC-BLOCK-MATERIAL"));
		return Quote;
	}

	// 发号 + 占格 + 写截止 + 投 EXP-BUILD（同一次原子写，GWT-CRAFT-04）。
	FAnjiaoFacilityEntry Entry;
	Entry.FacilityInstanceId = Instances.NextFacilityInstanceId++;
	Entry.RowId = RowId;
	const FAnjiaoFacilityRow* Row = RequireFacilityRow(RowId);
	Entry.OccupiedCells = AnjiaoFacilityRules::FootprintCellsOf(AnchorCell, Row ? Row->FootprintCells : FIntPoint(1, 1));
	Entry.Tier = TargetTier;
	Entry.BuildDeadlineSimSeconds = Now() + Quote.WorkSeconds;
	Entry.IsRubble = false;
	Entry.FuelSlotItemInstanceId = 0;
	Instances.Instances.Add(Entry);
	LastPublishedState.Add(Entry.FacilityInstanceId, EAnjiaoFacilityState::UNDER_CONSTRUCTION);

	EnqueueFacilityExpiry(EAnjiaoExpiryCategory::BUILD, Entry.BuildDeadlineSimSeconds, Entry.FacilityInstanceId, INDEX_NONE);
	return Quote;
}

FAnjiaoBuildQuote UAnjiaoFacilitySubsystem::InterruptBuild(int64 FacilityInstanceId, FName ReasonRowId)
{
	FAnjiaoBuildQuote Out;
	FAnjiaoFacilityEntry* Entry = FindInstance(FacilityInstanceId);
	checkf(Entry != nullptr, TEXT("[Anjiao] API-BLD-004: instance %lld not found."), FacilityInstanceId);
	if (Entry == nullptr) { return Out; }

	const FAnjiaoFacilityRow* Row = RequireFacilityRow(Entry->RowId);

	// 降速路径（体力为零）：重写截止时刻 = now + 剩余 × 降速系数（系数走 BUILD-* 行；态不变）。
	if (ReasonRowId == AnjiaoFacilityCfgIds::InterruptSlowdown)
	{
		const int64 Remaining = FMath::Max(Entry->BuildDeadlineSimSeconds - Now(), static_cast<int64>(0));
		// 降速系数走 BUILD-* 行 Denum（千分比；缺行不猜，此处以 2000 = 两倍时长为结构占位，值 ⛔OPEN-0008）。
		const FAnjiaoFacilityCfgRow* BuildRow = nullptr;
		for (const FAnjiaoFacilityCfgRow* Candidate : Cfg.RowsWithSubject(AnjiaoFacilityCfgIds::SubjectBuild))
		{
			if (Candidate->Band == Entry->RowId) { BuildRow = Candidate; break; }
		}
		const int32 SlowdownPermille = (BuildRow != nullptr && BuildRow->Denum > 0) ? BuildRow->Denum : 1000;
		Entry->BuildDeadlineSimSeconds = Now() + Remaining * SlowdownPermille / 1000;
		// 撤旧项投新项（截止重写）。
		RemoveFacilityExpiry(FacilityInstanceId, INDEX_NONE);
		EnqueueFacilityExpiry(EAnjiaoExpiryCategory::BUILD, Entry->BuildDeadlineSimSeconds, FacilityInstanceId, INDEX_NONE);
		Out.bValid = true;
		return Out;
	}

	// 移除路径（玩家放弃/被砸）：按原因行退料率退还 + 撤项 + 移除整条实例。
	const FName DemolishBand = (ReasonRowId == AnjiaoFacilityCfgIds::InterruptSmashed)
		? AnjiaoFacilityCfgIds::DemolishModeClearRubble : AnjiaoFacilityCfgIds::DemolishModeDemolish;
	const FAnjiaoFacilityCfgRow* DemolishRow = nullptr;
	for (const FAnjiaoFacilityCfgRow* Candidate : Cfg.RowsWithSubject(AnjiaoFacilityCfgIds::SubjectDemolish))
	{
		if (Candidate->Band == DemolishBand) { DemolishRow = Candidate; break; }
	}
	if (Row != nullptr && DemolishRow != nullptr)
	{
		const TArray<FAnjiaoItemAmount> Refund = AnjiaoFacilityRules::RefundByPermille(Row->BuildCost, DemolishRow->Numer);
		for (const FAnjiaoItemAmount& Amount : Refund)
		{
			if (Item != nullptr)
			{
				Item->AcquireItem(Amount.ItemRowId, Amount.Count, EAnjiaoQuality::NORMAL, FName(TEXT("BACKPACK")));
			}
		}
		Out.Materials = Refund;
	}
	RemoveFacilityExpiry(FacilityInstanceId, INDEX_NONE);
	Instances.Instances.RemoveAll([FacilityInstanceId](const FAnjiaoFacilityEntry& E) { return E.FacilityInstanceId == FacilityInstanceId; });
	LastPublishedState.Remove(FacilityInstanceId);
	Out.bValid = true;
	return Out;
}

FAnjiaoFacilityReadout UAnjiaoFacilitySubsystem::FinishBuild(int64 FacilityInstanceId)
{
	FAnjiaoFacilityEntry* Entry = FindInstance(FacilityInstanceId);
	checkf(Entry != nullptr, TEXT("[Anjiao] API-BLD-005: instance %lld not found."), FacilityInstanceId);
	if (Entry == nullptr) { return FAnjiaoFacilityReadout(); }

	const EAnjiaoFacilityState PrevState = StateOf(*Entry);
	// 清截止为哨兵（不在建）。
	Entry->BuildDeadlineSimSeconds = -1;
	BuildExpirySeqByInstance.Remove(FacilityInstanceId);

	// 此时才扣一次饥饿（经 API-CHR-008；建造期不扣，↑ 需/21-building 第 3.4 节）。
	const FAnjiaoFacilityRow* Row = RequireFacilityRow(Entry->RowId);
	if (Character != nullptr && Row != nullptr)
	{
		// 饥饿成本走 BUILD-* 行 Upper（与报价同源）。
		const FAnjiaoFacilityCfgRow* BuildRow = nullptr;
		for (const FAnjiaoFacilityCfgRow* Candidate : Cfg.RowsWithSubject(AnjiaoFacilityCfgIds::SubjectBuild))
		{
			if (Candidate->Band == Entry->RowId) { BuildRow = Candidate; break; }
		}
		const int32 HungerCost = BuildRow ? BuildRow->Upper : 0;
		if (HungerCost > 0)
		{
			Character->ApplyHungerDelta(-HungerCost, FName(TEXT("API-BLD-005")));
		}
	}

	// 同步仓储宿主（若该件是仓储宿主）+ 初始化 L3 维度。
	if (Row != nullptr)
	{
		SyncStorageHost(FacilityInstanceId, *Row, false);
	}
	InitWearDimensions(FacilityInstanceId, Entry->RowId);

	// 发 EVT-BLD-002 落成事实。
	FAnjiaoBuildFinishedEvent Ev;
	Ev.FacilityInstanceId = FacilityInstanceId;
	Ev.RowId = Entry->RowId;
	Ev.Tier = Entry->Tier;
	Ev.AtSimSeconds = Now();
	BuildFinishedSubscribers.Broadcast(Ev);

	// 落成本刻槽空则直接判 HALTED（同一次求值只发一条沿）。
	MaybeEmitStateChanged(FacilityInstanceId, PrevState);
	return GetFacilityReadout(FacilityInstanceId);
}

FAnjiaoBuildQuote UAnjiaoFacilitySubsystem::QuoteTeardown(int64 FacilityInstanceId, EAnjiaoTeardownMode Mode) const
{
	const FAnjiaoFacilityEntry* Entry = FindInstance(FacilityInstanceId);
	checkf(Entry != nullptr, TEXT("[Anjiao] API-BLD-006: instance %lld not found."), FacilityInstanceId);
	if (Entry == nullptr) { return FAnjiaoBuildQuote(); }
	const FAnjiaoFacilityRow* Row = RequireFacilityRow(Entry->RowId);

	FName ModeBand;
	switch (Mode)
	{
	case EAnjiaoTeardownMode::DEMOLISH: ModeBand = AnjiaoFacilityCfgIds::DemolishModeDemolish; break;
	case EAnjiaoTeardownMode::CLEAR_RUBBLE: ModeBand = AnjiaoFacilityCfgIds::DemolishModeClearRubble; break;
	case EAnjiaoTeardownMode::DOWNGRADE: ModeBand = AnjiaoFacilityCfgIds::DemolishModeDowngrade; break;
	default: break;
	}
	const FAnjiaoFacilityCfgRow* DemolishRow = nullptr;
	for (const FAnjiaoFacilityCfgRow* Candidate : Cfg.RowsWithSubject(AnjiaoFacilityCfgIds::SubjectDemolish))
	{
		if (Candidate->Band == ModeBand) { DemolishRow = Candidate; break; }
	}
	return Row ? AnjiaoFacilityRules::QuoteTeardown(*Row, DemolishRow, Mode) : FAnjiaoBuildQuote();
}

FAnjiaoFacilityReadout UAnjiaoFacilitySubsystem::ExecuteTeardown(int64 FacilityInstanceId, EAnjiaoTeardownMode Mode)
{
	FAnjiaoFacilityEntry* Entry = FindInstance(FacilityInstanceId);
	checkf(Entry != nullptr, TEXT("[Anjiao] API-BLD-007: instance %lld not found."), FacilityInstanceId);
	if (Entry == nullptr) { return FAnjiaoFacilityReadout(); }

	// 模式守卫（对非残骸件调清理残骸 / 对最低档调降级 = 断言，禁止静默改模式）。
	if (Mode == EAnjiaoTeardownMode::CLEAR_RUBBLE)
	{
		checkf(Entry->IsRubble, TEXT("[Anjiao] API-BLD-007: CLEAR_RUBBLE on non-rubble instance %lld."), FacilityInstanceId);
	}
	if (Mode == EAnjiaoTeardownMode::DOWNGRADE)
	{
		checkf(static_cast<int32>(Entry->Tier) > 0, TEXT("[Anjiao] API-BLD-007: DOWNGRADE on lowest tier instance %lld."), FacilityInstanceId);
	}

	const FAnjiaoBuildQuote Quote = QuoteTeardown(FacilityInstanceId, Mode);
	const FAnjiaoFacilityRow* Row = RequireFacilityRow(Entry->RowId);

	// 扣工时对应体力（经 API-CHR-009）。
	if (Character != nullptr && Quote.VigorCost > 0)
	{
		Character->SpendVigor(Quote.VigorCost, FName(TEXT("API-BLD-007")));
	}
	// 按率退料（经 API-ITEM-001）。
	for (const FAnjiaoItemAmount& Amount : Quote.Materials)
	{
		if (Item != nullptr)
		{
			Item->AcquireItem(Amount.ItemRowId, Amount.Count, EAnjiaoQuality::NORMAL, FName(TEXT("BACKPACK")));
		}
	}

	if (Mode == EAnjiaoTeardownMode::DOWNGRADE)
	{
		// 降级：改 Tier + 实例保留 + 撤产能相关到期项（态不变）。
		Entry->Tier = static_cast<EAnjiaoFacilityTier>(static_cast<int32>(Entry->Tier) - 1);
		// 撤该件生产槽到期项（产能相关）。
		if (const FAnjiaoProductionSlotSet* Set = Slots.SlotSets.Find(FacilityInstanceId))
		{
			for (const FAnjiaoProductionSlot& Slot : Set->Slots)
			{
				RemoveFacilityExpiry(FacilityInstanceId, Slot.SlotIndex);
			}
		}
		return GetFacilityReadout(FacilityInstanceId);
	}

	// 拆除/清理残骸：移除整条实例（发号器不回退）+ 撤到期项与槽 + 同步仓储。
	RemoveFacilityExpiry(FacilityInstanceId, INDEX_NONE);
	if (const FAnjiaoProductionSlotSet* Set = Slots.SlotSets.Find(FacilityInstanceId))
	{
		for (const FAnjiaoProductionSlot& Slot : Set->Slots)
		{
			RemoveFacilityExpiry(FacilityInstanceId, Slot.SlotIndex);
		}
	}
	Slots.SlotSets.Remove(FacilityInstanceId);
	Wear.Entries.Remove(FacilityInstanceId);
	if (Row != nullptr) { SyncStorageHost(FacilityInstanceId, *Row, true); }
	Instances.Instances.RemoveAll([FacilityInstanceId](const FAnjiaoFacilityEntry& E) { return E.FacilityInstanceId == FacilityInstanceId; });
	LastPublishedState.Remove(FacilityInstanceId);

	FAnjiaoFacilityReadout Out;
	Out.FacilityInstanceId = FacilityInstanceId;
	return Out;
}

// ============================================================ 运行面（008~014）

FAnjiaoFacilityReadout UAnjiaoFacilitySubsystem::GetFacilityReadout(int64 FacilityInstanceId) const
{
	FAnjiaoFacilityReadout Out;
	const FAnjiaoFacilityEntry* Entry = FindInstance(FacilityInstanceId);
	checkf(Entry != nullptr, TEXT("[Anjiao] API-BLD-008: instance %lld not found."), FacilityInstanceId);
	if (Entry == nullptr) { return Out; }

	Out.FacilityInstanceId = FacilityInstanceId;
	Out.RowId = Entry->RowId;
	Out.State = StateOf(*Entry);
	Out.Tier = Entry->Tier;
	Out.FuelRemaining = FuelQuantityOf(*Entry);
	Out.FuelSlotItemInstanceId = Entry->FuelSlotItemInstanceId;
	Out.bIsRubble = Entry->IsRubble;
	Out.BuildRemainingSeconds = (Entry->BuildDeadlineSimSeconds >= 0)
		? FMath::Max(Entry->BuildDeadlineSimSeconds - Now(), static_cast<int64>(0)) : 0;

	// L3 逐维度读数（当前值 + 档 + 触发标签；上限与档边界派生）。
	if (const FAnjiaoFacilityDecaySet* Set = Wear.Entries.Find(FacilityInstanceId))
	{
		const TArray<const FAnjiaoFacilityCfgRow*> BandRows = Cfg.RowsWithSubject(AnjiaoFacilityCfgIds::SubjectWearL3);
		for (const FAnjiaoFacilityDecay& Decay : Set->Decays)
		{
			FAnjiaoFacilityWearReadout WearOut;
			WearOut.DimensionRowId = Decay.DimensionRowId;
			WearOut.CurrentValue = Decay.CurrentValue;
			WearOut.CycleCount = Decay.CycleCount;
			bool bHalted = false;
			WearOut.Band = AnjiaoFacilityRules::WearBandOf(Decay.CurrentValue, BandRows, bHalted);
			WearOut.bHaltedBand = bHalted;
			// 触发标签查维度行（RefRowIds 首行 = 维度定义行；此处按 DimensionRowId 查 WEAR-L3 行）。
			for (const FAnjiaoFacilityCfgRow* Candidate : BandRows)
			{
				if (Candidate->Id == Decay.DimensionRowId) { WearOut.Trigger = Candidate->WearTrigger; break; }
			}
			Out.WearDimensions.Add(WearOut);
		}
	}
	return Out;
}

FAnjiaoProductionReadout UAnjiaoFacilitySubsystem::GetProductionReadout(int64 FacilityInstanceId) const
{
	FAnjiaoProductionReadout Out;
	Out.FacilityInstanceId = FacilityInstanceId;
	const FAnjiaoFacilityEntry* Entry = FindInstance(FacilityInstanceId);
	if (Entry == nullptr) { return Out; }

	// 并行槽数上限走 PRODUCTION-* 行（Subject=PRODUCTION，Band=设施行 ID，Numer=槽数）。
	const FAnjiaoFacilityCfgRow* ProdRow = nullptr;
	for (const FAnjiaoFacilityCfgRow* Candidate : Cfg.RowsWithSubject(AnjiaoFacilityCfgIds::SubjectProduction))
	{
		if (Candidate->Band == Entry->RowId) { ProdRow = Candidate; break; }
	}
	Out.ParallelSlotCap = ProdRow ? ProdRow->Numer : 0;

	if (const FAnjiaoProductionSlotSet* Set = Slots.SlotSets.Find(FacilityInstanceId))
	{
		for (const FAnjiaoProductionSlot& Slot : Set->Slots)
		{
			FAnjiaoProductionSlotReadout SlotOut;
			SlotOut.SlotIndex = Slot.SlotIndex;
			SlotOut.RecipeRowId = Slot.RecipeRowId;
			SlotOut.CompleteSimSeconds = Slot.CompleteSimSeconds;
			SlotOut.RemainingSeconds = FMath::Max(Slot.CompleteSimSeconds - Now(), static_cast<int64>(0));
			SlotOut.InputPlan = Slot.InputPlan;
			Out.Slots.Add(SlotOut);
		}
	}
	return Out;
}

FAnjiaoFacilityReadout UAnjiaoFacilitySubsystem::FeedFuel(int64 FacilityInstanceId, int64 ItemInstanceId, int32 Count)
{
	FAnjiaoFacilityEntry* Entry = FindInstance(FacilityInstanceId);
	checkf(Entry != nullptr, TEXT("[Anjiao] API-BLD-010: instance %lld not found."), FacilityInstanceId);
	checkf(Count >= 1, TEXT("[Anjiao] API-BLD-010: Count must be >= 1."));
	if (Entry == nullptr || Count < 1) { return FAnjiaoFacilityReadout(); }

	const FAnjiaoFacilityRow* Row = RequireFacilityRow(Entry->RowId);
	checkf(Item != nullptr, TEXT("[Anjiao] API-BLD-010: item api not bound."));
	if (Item == nullptr || Row == nullptr) { return FAnjiaoFacilityReadout(); }

	// 驱动相容校验（投入件行 ID vs 设施驱动类；FUEL/CONSUMABLE 需燃料行相容）。
	// 本批以物品类别 RAW_MATERIAL（燃料/耗材）为相容基线；精确相容表归内容批（DRIVE-* 行）。
	const FAnjiaoItemEntry* FuelEntry = nullptr;
	for (const FAnjiaoItemEntry& ItemEntry : Item->GetInstances().Instances)
	{
		if (ItemEntry.InstanceId == ItemInstanceId) { FuelEntry = &ItemEntry; break; }
	}
	checkf(FuelEntry != nullptr, TEXT("[Anjiao] API-BLD-010: fuel instance %lld not found."), ItemInstanceId);
	if (FuelEntry == nullptr) { return FAnjiaoFacilityReadout(); }

	const EAnjiaoFacilityState PrevState = StateOf(*Entry);

	// 换件即换指向（旧件余量不并入——并入即自建第二份堆叠规则，归 API-ITEM-004）。
	// 从库存移除投入件（经 API-ITEM-002），写 FuelSlotItemInstanceId 指向新件。
	// 注：投入件被移入设施槽（逻辑上离开背包）；本批以 RemoveItem 消耗 + 槽指向表达，
	//     槽内余量 = 该实例 Quantity（派生）。为保留实例供每日税扣减，改用 MoveItem 到设施容器。
	const FName FuelContainer = FName(FString::Printf(TEXT("FACILITY-FUEL-%lld"), FacilityInstanceId));
	// 找到投入件所在容器。
	FName FromContainer;
	for (const FAnjiaoInventorySlot& Slot : Item->GetInventory().Slots)
	{
		if (Slot.InstanceIds.Contains(ItemInstanceId)) { FromContainer = Slot.ContainerRowId; break; }
	}
	if (!FromContainer.IsNone())
	{
		Item->MoveItem(ItemInstanceId, FromContainer, FuelContainer, Count);
	}
	Entry->FuelSlotItemInstanceId = ItemInstanceId;

	// PER_USE 维度推进（每次使用型，如滤芯；经 API-BLD-014）。
	for (const FAnjiaoFacilityCfgRow* Candidate : Cfg.RowsWithSubject(AnjiaoFacilityCfgIds::SubjectWearL3))
	{
		if (Candidate->WearTrigger == EAnjiaoWearTrigger::PER_USE && Candidate->RefRowIds.Contains(Entry->RowId))
		{
			SettleWear(FacilityInstanceId, Candidate->Id, EAnjiaoWearTrigger::PER_USE);
		}
	}

	MaybeEmitStateChanged(FacilityInstanceId, PrevState);
	return GetFacilityReadout(FacilityInstanceId);
}

FAnjiaoProductionReadout UAnjiaoFacilitySubsystem::CommitProduction(FName RecipeRowId, int64 FacilityInstanceId)
{
	FAnjiaoProductionReadout Out;
	Out.FacilityInstanceId = FacilityInstanceId;
	FAnjiaoFacilityEntry* Entry = FindInstance(FacilityInstanceId);
	checkf(Entry != nullptr, TEXT("[Anjiao] API-BLD-011: instance %lld not found."), FacilityInstanceId);
	if (Entry == nullptr) { return Out; }

	// 设施非停产派生态（C1 守卫）。
	const EAnjiaoFacilityState State = StateOf(*Entry);
	if (State == EAnjiaoFacilityState::HALTED || State == EAnjiaoFacilityState::RUBBLE
		|| State == EAnjiaoFacilityState::UNDER_CONSTRUCTION)
	{
		Out.bSuccess = false;
		Out.FailReasonRowId = FName(TEXT("FAC-BLOCK-HALTED"));
		return Out;
	}

	checkf(Content != nullptr, TEXT("[Anjiao] API-BLD-011: content api not bound."));
	const FAnjiaoRecipeRow* Recipe = Content ? Content->FindRecipeRow(RecipeRowId) : nullptr;
	checkf(Recipe != nullptr, TEXT("[Anjiao] API-BLD-011: recipe '%s' missing — OPEN-0008."), *RecipeRowId.ToString());
	if (Recipe == nullptr) { return Out; }

	// 槽空判定（并行槽数上限走 PRODUCTION-* 行）。
	const FAnjiaoProductionReadout Current = GetProductionReadout(FacilityInstanceId);
	if (Current.Slots.Num() >= Current.ParallelSlotCap)
	{
		Out.bSuccess = false;
		Out.FailReasonRowId = FName(TEXT("FAC-BLOCK-SLOT-FULL"));
		return Out;
	}

	// 原子扣料（料齐一次性齐备；扣料顺序计划由 GetDeductionOrder 一次算出，只执行不重排）。
	const TArray<FAnjiaoIngredientUsed> Plan = GetDeductionOrder(Recipe->Inputs, FAnjiaoCellKey());
	// 料齐校验：计划须逐料覆盖需求（料缺 ⇒ 整单拒绝，禁止半成品，GWT-BLD-09/CRAFT-03）。
	bool bMaterialsSufficient = true;
	for (const FAnjiaoItemAmount& Need : Recipe->Inputs)
	{
		int32 Planned = 0;
		for (const FAnjiaoIngredientUsed& Take : Plan)
		{
			if (Take.ItemRowId == Need.ItemRowId) { Planned += Take.Count; }
		}
		if (Planned < Need.Count) { bMaterialsSufficient = false; break; }
	}
	TArray<FAnjiaoItemAmount> Deducted;
	if (!bMaterialsSufficient || !DeductMaterialsAtomic(Plan, FName(TEXT("FAC-REASON-PRODUCTION")), Deducted))
	{
		Out.bSuccess = false;
		Out.FailReasonRowId = FName(TEXT("FAC-BLOCK-MATERIAL"));
		return Out;
	}

	// 写槽 + InputPlan + 完成绝对秒 + 投 EXP-PRODUCTION（同一次原子写，GWT-CRAFT-04）。
	FAnjiaoProductionSlot Slot;
	Slot.SlotIndex = Current.Slots.Num();
	Slot.RecipeRowId = RecipeRowId;
	Slot.CompleteSimSeconds = Now() + Recipe->WorkSeconds;
	Slot.InputPlan = Recipe->Inputs;
	FAnjiaoProductionSlotSet& Set = Slots.SlotSets.FindOrAdd(FacilityInstanceId);
	Set.Slots.Add(Slot);

	EnqueueFacilityExpiry(EAnjiaoExpiryCategory::PRODUCTION, Slot.CompleteSimSeconds, FacilityInstanceId, Slot.SlotIndex);

	Out.bSuccess = true;
	Out.Slots.Add(FAnjiaoProductionSlotReadout());
	Out.Slots[0].SlotIndex = Slot.SlotIndex;
	Out.Slots[0].RecipeRowId = RecipeRowId;
	Out.Slots[0].CompleteSimSeconds = Slot.CompleteSimSeconds;
	Out.Slots[0].InputPlan = Slot.InputPlan;
	return Out;
}

FAnjiaoProductionReadout UAnjiaoFacilitySubsystem::CancelProduction(int64 FacilityInstanceId, int32 SlotIndex)
{
	FAnjiaoProductionReadout Out;
	Out.FacilityInstanceId = FacilityInstanceId;
	FAnjiaoProductionSlotSet* Set = Slots.SlotSets.Find(FacilityInstanceId);
	checkf(Set != nullptr, TEXT("[Anjiao] API-BLD-012: no slots for instance %lld."), FacilityInstanceId);
	if (Set == nullptr) { return Out; }

	const int32 Idx = Set->Slots.IndexOfByPredicate([SlotIndex](const FAnjiaoProductionSlot& S) { return S.SlotIndex == SlotIndex; });
	checkf(Idx != INDEX_NONE, TEXT("[Anjiao] API-BLD-012: slot %d not found."), SlotIndex);
	if (Idx == INDEX_NONE) { return Out; }

	// 按 InputPlan 原额退还（经 API-ITEM-001）。
	const FAnjiaoProductionSlot Slot = Set->Slots[Idx];
	for (const FAnjiaoItemAmount& Amount : Slot.InputPlan)
	{
		if (Item != nullptr)
		{
			Item->AcquireItem(Amount.ItemRowId, Amount.Count, EAnjiaoQuality::NORMAL, FName(TEXT("BACKPACK")));
		}
	}
	// 释放槽 + 撤到期项。
	RemoveFacilityExpiry(FacilityInstanceId, SlotIndex);
	Set->Slots.RemoveAt(Idx);
	Out.bSuccess = true;
	return Out;
}

FAnjiaoProductionReadout UAnjiaoFacilitySubsystem::CollectProduction(int64 FacilityInstanceId, int32 SlotIndex)
{
	FAnjiaoProductionReadout Out;
	Out.FacilityInstanceId = FacilityInstanceId;
	FAnjiaoProductionSlotSet* Set = Slots.SlotSets.Find(FacilityInstanceId);
	if (Set == nullptr) { return Out; }
	const int32 Idx = Set->Slots.IndexOfByPredicate([SlotIndex](const FAnjiaoProductionSlot& S) { return S.SlotIndex == SlotIndex; });
	if (Idx == INDEX_NONE) { return Out; }

	const FAnjiaoProductionSlot Slot = Set->Slots[Idx];
	const FAnjiaoFacilityEntry* Entry = FindInstance(FacilityInstanceId);
	checkf(Entry != nullptr, TEXT("[Anjiao] API-BLD-013: instance %lld not found."), FacilityInstanceId);
	if (Entry == nullptr) { return Out; }
	const FAnjiaoFacilityRow* Row = RequireFacilityRow(Entry->RowId);

	// 产出入库（经 API-ITEM-001；禁止在 013 之外产出入库）。
	TArray<int64> ProductIds;
	if (Row != nullptr)
	{
		AcquireOutputs(*Row, FacilityInstanceId, ProductIds);
	}

	// 推进 PER_OUTPUT 维度（经 API-BLD-014）。
	for (const FAnjiaoFacilityCfgRow* Candidate : Cfg.RowsWithSubject(AnjiaoFacilityCfgIds::SubjectWearL3))
	{
		if (Candidate->WearTrigger == EAnjiaoWearTrigger::PER_OUTPUT && Candidate->RefRowIds.Contains(Entry->RowId))
		{
			SettleWear(FacilityInstanceId, Candidate->Id, EAnjiaoWearTrigger::PER_OUTPUT);
		}
	}

	// 发 EVT-BLD-003（逐项各发一条）。
	FAnjiaoProductionCompletedEvent Ev;
	Ev.FacilityInstanceId = FacilityInstanceId;
	Ev.RecipeRowId = Slot.RecipeRowId;
	Ev.ProductInstanceIds = ProductIds;
	Ev.AtSimSeconds = Now();
	ProductionCompletedSubscribers.Broadcast(Ev);

	// 释放槽（到期项已被消费）。
	Set->Slots.RemoveAt(Idx);
	ProductionExpirySeqBySlot.Remove(TPair<int64, int32>(FacilityInstanceId, SlotIndex));
	Out.bSuccess = true;
	return Out;
}

FAnjiaoFacilityReadout UAnjiaoFacilitySubsystem::SettleWear(int64 FacilityInstanceId, FName DimensionRowId, EAnjiaoWearTrigger Trigger)
{
	FAnjiaoFacilityEntry* Entry = FindInstance(FacilityInstanceId);
	checkf(Entry != nullptr, TEXT("[Anjiao] API-BLD-014: instance %lld not found."), FacilityInstanceId);
	if (Entry == nullptr) { return FAnjiaoFacilityReadout(); }

	// 维度行查找（WEAR-L3-* 行 Id = DimensionRowId）。
	const FAnjiaoFacilityCfgRow* DimRow = Cfg.FindRow(DimensionRowId);
	checkf(DimRow != nullptr, TEXT("[Anjiao] API-BLD-014: WEAR-L3 row '%s' missing — OPEN-0008."), *DimensionRowId.ToString());
	checkf(DimRow->WearTrigger == Trigger,
		TEXT("[Anjiao] API-BLD-014: trigger mismatch for '%s' (caller used wrong entry)."), *DimensionRowId.ToString());
	if (DimRow == nullptr || DimRow->WearTrigger != Trigger) { return GetFacilityReadout(FacilityInstanceId); }

	FAnjiaoFacilityDecaySet& Set = Wear.Entries.FindOrAdd(FacilityInstanceId);
	FAnjiaoFacilityDecay* Decay = Set.Decays.FindByPredicate([&DimensionRowId](const FAnjiaoFacilityDecay& D) { return D.DimensionRowId == DimensionRowId; });
	if (Decay == nullptr)
	{
		FAnjiaoFacilityDecay NewDecay;
		NewDecay.DimensionRowId = DimensionRowId;
		Set.Decays.Add(NewDecay);
		Decay = &Set.Decays.Last();
	}

	// 档沿检测（推进前）。
	const TArray<const FAnjiaoFacilityCfgRow*> BandRows = Cfg.RowsWithSubject(AnjiaoFacilityCfgIds::SubjectWearL3);
	bool bHaltedBefore = false;
	const FName PrevBand = AnjiaoFacilityRules::WearBandOf(Decay->CurrentValue, BandRows, bHaltedBefore);

	// ★ 损耗层 L3 唯一 writer（全工程只有此处写 CurrentValue/CycleCount/NextDueSimSeconds，GWT-BLD-04）。
	// 每步量走 DimRow->Numer（衰减为负向；钳在行给区间 [Lower,Upper]）。
	const int32 StepAmount = DimRow->Numer;
	Decay->CurrentValue = FMath::Clamp(Decay->CurrentValue - StepAmount, DimRow->Lower, DimRow->Upper);
	Decay->CycleCount += 1;
	// PER_PERIOD_DAY 维度重写 NextDue（周期长度走 DimRow->Seconds，经 API-WRL-007 换算）。
	if (Trigger == EAnjiaoWearTrigger::PER_PERIOD_DAY && Clock != nullptr)
	{
		Decay->NextDueSimSeconds = Clock->DeadlineOf(DimRow->Seconds, 0, 0);
	}

	bool bHaltedAfter = false;
	const FName NewBand = AnjiaoFacilityRules::WearBandOf(Decay->CurrentValue, BandRows, bHaltedAfter);
	MaybeEmitWearChanged(FacilityInstanceId, DimensionRowId, PrevBand, NewBand);

	// 跨档可能触发设施态变（HALTED 守卫重判）。
	const EAnjiaoFacilityState PrevState = LastPublishedState.Contains(FacilityInstanceId)
		? LastPublishedState[FacilityInstanceId] : EAnjiaoFacilityState::OPERATIONAL;
	MaybeEmitStateChanged(FacilityInstanceId, PrevState);
	return GetFacilityReadout(FacilityInstanceId);
}

// ============================================================ 仓储与产业面（015~020）

FAnjiaoSlowdownReadout UAnjiaoFacilitySubsystem::GetStorageSlowdown(int64 FacilityInstanceId) const
{
	FAnjiaoSlowdownReadout Out;
	Out.FacilityInstanceId = FacilityInstanceId;
	for (const FAnjiaoStorageHost& Host : Storage.Hosts)
	{
		if (Host.FacilityInstanceId == FacilityInstanceId)
		{
			Out.SlowdownSourceRowId = Host.SlowdownSourceRowId;
			Out.ContainerRowIds = Host.ContainerRowIds;
			break;
		}
	}
	// 只出来源行 ID 与宿主容器行（倍率值零字段，OPEN-0231/0232）；
	// 非空而倍率缺行的断言由消费方（API-FOOD-013）触发，本条不读倍率。
	return Out;
}

TArray<FAnjiaoIngredientUsed> UAnjiaoFacilitySubsystem::GetDeductionOrder(const TArray<FAnjiaoItemAmount>& Need, FAnjiaoCellKey FromCell) const
{
	TArray<FAnjiaoIngredientUsed> Plan;
	if (Item == nullptr) { return Plan; }

	// 族序走 STORAGE-ORDER-* 行（RefRowIds = 容器族序）。
	const FAnjiaoFacilityCfgRow* OrderRow = Cfg.FindRow(AnjiaoFacilityCfgIds::StorageOrderDefault);
	TArray<FName> FamilyOrder;
	if (OrderRow != nullptr) { FamilyOrder = OrderRow->RefRowIds; }

	// 遍历库存按族序 + 实例号升序取用（同容器内优先临期由鲜度排序；本批按实例号升序稳定取用）。
	for (const FAnjiaoItemAmount& Amount : Need)
	{
		int32 Remaining = Amount.Count;
		// 收集所有含该物料的容器实例（按族序排序）。
		TArray<FAnjiaoIngredientUsed> Candidates;
		for (const FAnjiaoInventorySlot& Slot : Item->GetInventory().Slots)
		{
			for (int64 InstanceId : Slot.InstanceIds)
			{
				const FAnjiaoItemEntry* ItemEntry = nullptr;
				for (const FAnjiaoItemEntry& E : Item->GetInstances().Instances)
				{
					if (E.InstanceId == InstanceId) { ItemEntry = &E; break; }
				}
				if (ItemEntry != nullptr && ItemEntry->RowId == Amount.ItemRowId && ItemEntry->Quantity > 0)
				{
					FAnjiaoIngredientUsed Used;
					Used.ContainerRowId = Slot.ContainerRowId;
					Used.ItemInstanceId = InstanceId;
					Used.ItemRowId = Amount.ItemRowId;
					Used.Count = ItemEntry->Quantity;
					Candidates.Add(Used);
				}
			}
		}
		// 按族序 + 实例号升序排序（指针数组用 Algo::Sort）。
		Algo::Sort(Candidates, [&FamilyOrder](const FAnjiaoIngredientUsed& A, const FAnjiaoIngredientUsed& B)
		{
			const int32 Ia = FamilyOrder.IndexOfByKey(A.ContainerRowId);
			const int32 Ib = FamilyOrder.IndexOfByKey(B.ContainerRowId);
			const int32 Fa = (Ia == INDEX_NONE) ? FamilyOrder.Num() : Ia;
			const int32 Fb = (Ib == INDEX_NONE) ? FamilyOrder.Num() : Ib;
			return Fa != Fb ? Fa < Fb : A.ItemInstanceId < B.ItemInstanceId;
		});
		for (const FAnjiaoIngredientUsed& Candidate : Candidates)
		{
			if (Remaining <= 0) { break; }
			FAnjiaoIngredientUsed Take = Candidate;
			Take.Count = FMath::Min(Remaining, Candidate.Count);
			Plan.Add(Take);
			Remaining -= Take.Count;
		}
	}
	return AnjiaoFacilityRules::OrderDeductionPlan(Plan, FamilyOrder);
}

FAnjiaoRecoveryOutcome UAnjiaoFacilitySubsystem::SettleProjectileRecovery(int64 FacilityInstanceId, const TArray<int64>& SpentInstanceIds)
{
	FAnjiaoRecoveryOutcome Out;
	// RECOVERY-* 行值 ⛔OPEN-0008：缺行即断言报号，不猜回收率（GWT-BLD-07）。
	const FAnjiaoFacilityCfgRow* RecoveryRow = nullptr;
	for (const FAnjiaoFacilityCfgRow* Candidate : Cfg.RowsWithSubject(AnjiaoFacilityCfgIds::SubjectRecovery))
	{
		RecoveryRow = Candidate; break;
	}
	checkf(RecoveryRow != nullptr && RecoveryRow->Numer > 0,
		TEXT("[Anjiao] API-BLD-017: RECOVERY-* row missing/empty — OPEN-0008, no guessed recovery rate (GWT-BLD-07)."));
	if (RecoveryRow == nullptr || RecoveryRow->Numer <= 0) { return Out; }

	// 回收率千分比（行值）；产出未损箭矢入库（经 API-ITEM-001）。
	const int32 RecoveryPermille = RecoveryRow->Numer;
	const int32 RecoveredCount = static_cast<int32>(static_cast<int64>(SpentInstanceIds.Num()) * RecoveryPermille / 1000);
	if (RecoveredCount > 0 && Item != nullptr && !RecoveryRow->RefRowIds.IsEmpty())
	{
		const FName AmmoRowId = RecoveryRow->RefRowIds[0];
		const int64 ProductId = Item->AcquireItem(AmmoRowId, RecoveredCount, EAnjiaoQuality::NORMAL, FName(TEXT("BACKPACK")));
		FAnjiaoItemAmount Amount;
		Amount.ItemRowId = AmmoRowId;
		Amount.Count = RecoveredCount;
		Out.Recovered.Add(Amount);
		// 推进 PER_OUTPUT 维度 + 发 EVT-BLD-003。
		FAnjiaoProductionCompletedEvent Ev;
		Ev.FacilityInstanceId = FacilityInstanceId;
		Ev.ProductInstanceIds.Add(ProductId);
		Ev.AtSimSeconds = Now();
		ProductionCompletedSubscribers.Broadcast(Ev);
	}
	Out.bSuccess = true;
	return Out;
}

FAnjiaoFacilityReadout UAnjiaoFacilitySubsystem::ExecuteRepair(int64 FacilityInstanceId, int64 ItemInstanceId)
{
	FAnjiaoFacilityEntry* Entry = FindInstance(FacilityInstanceId);
	checkf(Entry != nullptr, TEXT("[Anjiao] API-BLD-018: instance %lld not found."), FacilityInstanceId);
	checkf(Item != nullptr, TEXT("[Anjiao] API-BLD-018: item api not bound."));
	if (Entry == nullptr || Item == nullptr) { return FAnjiaoFacilityReadout(); }

	// 成本一律取自 API-ITEM-014 报价（本模块不自建第二份公式，GWT-BLD-06）。
	const FAnjiaoRepairQuote Quote = Item->QuoteRepair(ItemInstanceId);

	// 扣材料（原子；报价与执行之间状态变化 ⇒ 整单回滚）。
	TArray<FAnjiaoIngredientUsed> Plan;
	for (int32 i = 0; i < Quote.MaterialRowIds.Num(); ++i)
	{
		FAnjiaoItemAmount Amount;
		Amount.ItemRowId = Quote.MaterialRowIds[i];
		Amount.Count = (i < Quote.MaterialAmounts.Num()) ? Quote.MaterialAmounts[i] : 1;
		Plan.Append(GetDeductionOrder({ Amount }, FAnjiaoCellKey()));
	}
	TArray<FAnjiaoItemAmount> Deducted;
	if (!DeductMaterialsAtomic(Plan, FName(TEXT("FAC-REASON-REPAIR")), Deducted))
	{
		return GetFacilityReadout(FacilityInstanceId); // 整单回滚（不扣了材料不修）
	}

	// 扣工时对应体力（经 API-CHR-009）。
	if (Character != nullptr && Quote.VigorCost > 0)
	{
		Character->SpendVigor(Quote.VigorCost, FName(TEXT("API-BLD-018")));
	}

	// ★ 回写 RepairCount（MOD-ITEM 之外唯一被允许改的装备侧字段，且只能加一，GWT-ITEM-02）。
	// 经 MOD-ITEM 窄口径计数口（不写 CurrentDura）；耐久值的实际恢复仍经 MOD-ITEM 自己的路径（RepairSink）。
	Item->IncrementRepairCount(ItemInstanceId);
	if (RepairSink.IsSet())
	{
		RepairSink(ItemInstanceId); // 耐久恢复经 MOD-ITEM 路径（未绑定则只回写计数）
	}

	// 推进该设施 L3 维度（PER_USE）+ 发 EVT-BLD-003。
	for (const FAnjiaoFacilityCfgRow* Candidate : Cfg.RowsWithSubject(AnjiaoFacilityCfgIds::SubjectWearL3))
	{
		if (Candidate->WearTrigger == EAnjiaoWearTrigger::PER_USE && Candidate->RefRowIds.Contains(Entry->RowId))
		{
			SettleWear(FacilityInstanceId, Candidate->Id, EAnjiaoWearTrigger::PER_USE);
		}
	}
	FAnjiaoProductionCompletedEvent Ev;
	Ev.FacilityInstanceId = FacilityInstanceId;
	Ev.AtSimSeconds = Now();
	ProductionCompletedSubscribers.Broadcast(Ev);
	return GetFacilityReadout(FacilityInstanceId);
}

FAnjiaoFacilityReadout UAnjiaoFacilitySubsystem::ExecuteMaintenance(int64 FacilityInstanceId, int64 ItemInstanceId, EAnjiaoMaintAction Action)
{
	FAnjiaoFacilityEntry* Entry = FindInstance(FacilityInstanceId);
	checkf(Entry != nullptr, TEXT("[Anjiao] API-BLD-019: instance %lld not found."), FacilityInstanceId);
	checkf(Item != nullptr, TEXT("[Anjiao] API-BLD-019: item api not bound."));
	if (Entry == nullptr || Item == nullptr) { return FAnjiaoFacilityReadout(); }

	// 成本取自 API-ITEM-015（保养执行归 MOD-ITEM；本模块只校验设施可用性并推进 L3）。
	const bool bApplied = Item->ApplyMaintenance(ItemInstanceId, Action);
	if (!bApplied) { return GetFacilityReadout(FacilityInstanceId); }

	// 推进该设施 L3 维度（PER_USE）。
	for (const FAnjiaoFacilityCfgRow* Candidate : Cfg.RowsWithSubject(AnjiaoFacilityCfgIds::SubjectWearL3))
	{
		if (Candidate->WearTrigger == EAnjiaoWearTrigger::PER_USE && Candidate->RefRowIds.Contains(Entry->RowId))
		{
			SettleWear(FacilityInstanceId, Candidate->Id, EAnjiaoWearTrigger::PER_USE);
		}
	}
	return GetFacilityReadout(FacilityInstanceId);
}

FAnjiaoMedicalReadout UAnjiaoFacilitySubsystem::GetMedicalReadout(int64 FacilityInstanceId) const
{
	FAnjiaoMedicalReadout Out;
	Out.FacilityInstanceId = FacilityInstanceId;
	const FAnjiaoFacilityEntry* Entry = FindInstance(FacilityInstanceId);
	if (Entry == nullptr) { return Out; }
	const FAnjiaoFacilityRow* Row = RequireFacilityRow(Entry->RowId);
	if (Row == nullptr) { return Out; }

	// 只出产能与工时读数（该件能做哪些配方行、每周期时长、并行槽数、驱动类）；
	// 不出任何「解除中毒/疾病」效果字段（OPEN-0233，效果侧零字段）。
	Out.CycleSeconds = Row->CycleSeconds;
	Out.Drive = Row->Drive;
	const FAnjiaoProductionReadout Prod = GetProductionReadout(FacilityInstanceId);
	Out.ParallelSlotCap = Prod.ParallelSlotCap;
	// 可做的配方行（按设施行 ID 过滤业务配方表）。
	if (Content != nullptr)
	{
		// 业务配方表遍历（快照只读口；本批线性查，规模小）。
		// 注：IAnjiaoContentApi 无全量配方遍历口，经 FindRecipeRow 需行 ID ⇒ 产能读数只出周期/槽数/驱动，
		//     逐配方清单归内容批（MEDICAL-* 行值 ⛔OPEN-0233 已决，效果侧不实现）。
	}
	return Out;
}

// ============================================================ 日结算（S3/S6）

FAnjiaoBldDailyOutcome UAnjiaoFacilitySubsystem::DailySettlement(int64 AnchorSimSeconds)
{
	FAnjiaoBldDailyOutcome Out;
	// 幂等键 = 锚点（重放短路，GWT-BLD-09）。
	if (AnchorSimSeconds <= LastDailyAnchor) { return Out; }

	// ① 对账与补算：Settler=MOD-BLD 且 Deadline ≤ Anchor 的 EXP-BUILD/EXP-PRODUCTION 项
	//    经同一入口补算（不另开链；到期项正常由 JOB-EXPIRY-TICK 驱动，此处只对账）。
	//    正常路径下到期项已在锚点前被扫描消费；未结算项记未完成计数（S8 汇总）。
	if (Clock != nullptr)
	{
		for (const FAnjiaoExpiryEntry& Entry : Clock->GetExpiryQueue())
		{
			if ((Entry.Category == EAnjiaoExpiryCategory::BUILD || Entry.Category == EAnjiaoExpiryCategory::PRODUCTION)
				&& Entry.DeadlineSimSeconds <= AnchorSimSeconds)
			{
				Out.UnsettledCount += 1; // 对账不平 ⇒ 记未完成（Development 断言由调用方决定）
			}
		}
	}

	// ② 损耗层 L2 每日税扣一次（经 API-ITEM-002 从燃料实例扣；槽空即停产派生态）。
	for (FAnjiaoFacilityEntry& Entry : Instances.Instances)
	{
		if (Entry.FuelSlotItemInstanceId == 0 || Entry.IsRubble) { continue; }
		if (Entry.BuildDeadlineSimSeconds >= 0) { continue; } // 在建件不扣税
		// 每日税量走 PRODUCTION-* 行（Subject=PRODUCTION，Band=设施行 ID，Lower=每日税量）。
		const FAnjiaoFacilityCfgRow* ProdRow = nullptr;
		for (const FAnjiaoFacilityCfgRow* Candidate : Cfg.RowsWithSubject(AnjiaoFacilityCfgIds::SubjectProduction))
		{
			if (Candidate->Band == Entry.RowId) { ProdRow = Candidate; break; }
		}
		const int32 DailyTax = ProdRow ? ProdRow->Lower : 0;
		if (DailyTax > 0 && Item != nullptr)
		{
			const EAnjiaoFacilityState PrevState = StateOf(Entry);
			const int32 Removed = Item->RemoveItem(Entry.FuelSlotItemInstanceId, DailyTax, FName(TEXT("FAC-REASON-DAILY-TAX")));
			Out.FuelTaxDeducted += Removed;
			// 燃料归零 ⇒ 实例被移除 ⇒ 槽指向失效（清空哨兵）。
			if (FuelQuantityOf(Entry) <= 0)
			{
				Entry.FuelSlotItemInstanceId = 0;
			}
			MaybeEmitStateChanged(Entry.FacilityInstanceId, PrevState);
		}
	}

	// ③ 损耗层 L3 里 PER_PERIOD_DAY 维度推进（经 API-BLD-014；其余三类各挂自己的入口，本步不得代劳）。
	for (const TPair<int64, FAnjiaoFacilityDecaySet>& Pair : Wear.Entries)
	{
		for (const FAnjiaoFacilityDecay& Decay : Pair.Value.Decays)
		{
			const FAnjiaoFacilityCfgRow* DimRow = Cfg.FindRow(Decay.DimensionRowId);
			if (DimRow != nullptr && DimRow->WearTrigger == EAnjiaoWearTrigger::PER_PERIOD_DAY)
			{
				// next-due 到期才推进（周期长度走 DimRow->Seconds）。
				if (Decay.NextDueSimSeconds >= 0 && Decay.NextDueSimSeconds <= AnchorSimSeconds)
				{
					SettleWear(Pair.Key, Decay.DimensionRowId, EAnjiaoWearTrigger::PER_PERIOD_DAY);
					Out.WearDimensionsAdvanced += 1;
				}
			}
		}
	}

	LastDailyAnchor = AnchorSimSeconds;
	return Out;
}

FAnjiaoAssessOutcome UAnjiaoFacilitySubsystem::AssessSettlement(int64 AnchorSimSeconds)
{
	FAnjiaoAssessOutcome Out;
	// S6 只出 F 档双因子与住所品质的输入面读数（结论与关系写入归 MOD-ECON，B12）。
	for (const FAnjiaoFacilityEntry& Entry : Instances.Instances)
	{
		if (Entry.IsRubble) { continue; } // 残骸不计入规模
		Out.TotalOccupiedCells += Entry.OccupiedCells.Num();
		Out.TotalTierSum += static_cast<int32>(Entry.Tier);
		Out.FacilityCount += 1;
		const FAnjiaoFacilityRow* Row = Content ? Content->FindFacilityRow(Entry.RowId) : nullptr;
		if (Row != nullptr && Row->FacilityCategory == EAnjiaoFacilityCategory::LIVING)
		{
			Out.LivingQualityInput += 1;
		}
	}
	return Out;
}

// ============================================================ 到期回调与季沿

void UAnjiaoFacilitySubsystem::OnBuildExpiry(const FAnjiaoExpiryEntry& Entry)
{
	// OwnerId = 实例号 FName（唯一合法驱动方 = JOB-EXPIRY-TICK）。
	const int64 FacilityInstanceId = FCString::Atoi(*Entry.OwnerId.ToString());
	FinishBuild(FacilityInstanceId);
}

void UAnjiaoFacilitySubsystem::OnProductionExpiry(const FAnjiaoExpiryEntry& Entry)
{
	// OwnerId = "实例号:槽序"（唯一合法驱动方 = JOB-EXPIRY-TICK）。
	FString Left, Right;
	if (Entry.OwnerId.ToString().Split(TEXT(":"), &Left, &Right))
	{
		const int64 FacilityInstanceId = FCString::Atoi(*Left);
		const int32 SlotIndex = FCString::Atoi(*Right);
		CollectProduction(FacilityInstanceId, SlotIndex);
	}
}

void UAnjiaoFacilitySubsystem::OnSeasonChanged(const FAnjiaoSeasonChangedEvent& Event)
{
	// PER_SEASON 维度推进（订阅 EVT-WRL-004；不投到期项）。
	for (const TPair<int64, FAnjiaoFacilityDecaySet>& Pair : Wear.Entries)
	{
		for (const FAnjiaoFacilityDecay& Decay : Pair.Value.Decays)
		{
			const FAnjiaoFacilityCfgRow* DimRow = Cfg.FindRow(Decay.DimensionRowId);
			if (DimRow != nullptr && DimRow->WearTrigger == EAnjiaoWearTrigger::PER_SEASON)
			{
				SettleWear(Pair.Key, Decay.DimensionRowId, EAnjiaoWearTrigger::PER_SEASON);
			}
		}
	}
}

// ============================================================ 内部写入助手

bool UAnjiaoFacilitySubsystem::DeductMaterialsAtomic(const TArray<FAnjiaoIngredientUsed>& Plan, FName ReasonRowId, TArray<FAnjiaoItemAmount>& OutDeducted)
{
	if (Item == nullptr) { return false; }
	// 先全量校验（任一料不足即整单拒绝，禁止半成品，GWT-BLD-09/CRAFT-03）。
	for (const FAnjiaoIngredientUsed& Take : Plan)
	{
		const FAnjiaoItemEntry* ItemEntry = nullptr;
		for (const FAnjiaoItemEntry& E : Item->GetInstances().Instances)
		{
			if (E.InstanceId == Take.ItemInstanceId) { ItemEntry = &E; break; }
		}
		if (ItemEntry == nullptr || ItemEntry->Quantity < Take.Count)
		{
			return false; // 校验失败 ⇒ 零扣除（库存逐项等于调用前）
		}
	}
	// 逐条扣除（校验已通过；RemoveItem 单实例同步扣减）。
	for (const FAnjiaoIngredientUsed& Take : Plan)
	{
		const int32 Removed = Item->RemoveItem(Take.ItemInstanceId, Take.Count, ReasonRowId);
		FAnjiaoItemAmount Amount;
		Amount.ItemRowId = Take.ItemRowId;
		Amount.Count = Removed;
		OutDeducted.Add(Amount);
	}
	return true;
}

void UAnjiaoFacilitySubsystem::AcquireOutputs(const FAnjiaoFacilityRow& FacilityRow, int64 FacilityInstanceId, TArray<int64>& OutProductIds)
{
	if (Item == nullptr) { return; }
	// 产出 = 业务行 CycleOutputs（经 API-ITEM-001 入库；容器 = 设施产出容器）。
	const FName OutputContainer = FName(FString::Printf(TEXT("FACILITY-OUTPUT-%lld"), FacilityInstanceId));
	for (const FAnjiaoItemAmount& Amount : FacilityRow.CycleOutputs)
	{
		const int64 ProductId = Item->AcquireItem(Amount.ItemRowId, Amount.Count, EAnjiaoQuality::NORMAL, OutputContainer);
		OutProductIds.Add(ProductId);
	}
}

int64 UAnjiaoFacilitySubsystem::EnqueueFacilityExpiry(EAnjiaoExpiryCategory Category, int64 Deadline, int64 FacilityInstanceId, int32 SlotIndex)
{
	checkf(Clock != nullptr, TEXT("[Anjiao] MOD-BLD: clock not bound — cannot enqueue expiry."));
	if (Clock == nullptr) { return 0; }
	FName OwnerId;
	if (Category == EAnjiaoExpiryCategory::BUILD)
	{
		OwnerId = FName(FString::Printf(TEXT("%lld"), FacilityInstanceId));
	}
	else
	{
		OwnerId = FName(FString::Printf(TEXT("%lld:%d"), FacilityInstanceId, SlotIndex));
	}
	const int64 SeqId = Clock->EnqueueExpiry(Category, Deadline, FName(TEXT("FACILITY")), OwnerId);
	if (Category == EAnjiaoExpiryCategory::BUILD)
	{
		BuildExpirySeqByInstance.Add(FacilityInstanceId, SeqId);
	}
	else
	{
		ProductionExpirySeqBySlot.Add(TPair<int64, int32>(FacilityInstanceId, SlotIndex), SeqId);
	}
	return SeqId;
}

void UAnjiaoFacilitySubsystem::RemoveFacilityExpiry(int64 FacilityInstanceId, int32 SlotIndex)
{
	if (Clock == nullptr) { return; }
	if (SlotIndex == INDEX_NONE)
	{
		if (const int64* SeqId = BuildExpirySeqByInstance.Find(FacilityInstanceId))
		{
			Clock->RemoveExpiry(*SeqId);
			BuildExpirySeqByInstance.Remove(FacilityInstanceId);
		}
	}
	else
	{
		const TPair<int64, int32> Key(FacilityInstanceId, SlotIndex);
		if (const int64* SeqId = ProductionExpirySeqBySlot.Find(Key))
		{
			Clock->RemoveExpiry(*SeqId);
			ProductionExpirySeqBySlot.Remove(Key);
		}
	}
}

void UAnjiaoFacilitySubsystem::SyncStorageHost(int64 FacilityInstanceId, const FAnjiaoFacilityRow& FacilityRow, bool bRemove)
{
	// 仓储宿主同步（只存宿主与减缓来源，不存内容；内容在 RUN-INVENTORY）。
	Storage.Hosts.RemoveAll([FacilityInstanceId](const FAnjiaoStorageHost& H) { return H.FacilityInstanceId == FacilityInstanceId; });
	if (bRemove) { return; }
	if (FacilityRow.FacilityCategory != EAnjiaoFacilityCategory::STORAGE) { return; }

	FAnjiaoStorageHost Host;
	Host.FacilityInstanceId = FacilityInstanceId;
	// 容器行 ID 与减缓来源行 ID 走 STORAGE-* 行（Subject=STORAGE-ORDER 的 RefRowIds；本批以设施行 ID 派生容器行）。
	Host.ContainerRowIds.Add(FName(FString::Printf(TEXT("CONTAINER-%lld"), FacilityInstanceId)));
	// 减缓来源行 ID（空 = 无减缓；非空而倍率缺行由消费方断言，OPEN-0231/0232）。
	// 本批从 SLOWDOWN-* 行查（⛔ 空列 ⇒ 恒空 ⇒ 无仓储路径照常可跑）。
	for (const FAnjiaoFacilityCfgRow* Candidate : Cfg.RowsWithSubject(AnjiaoFacilityCfgIds::SubjectSlowdown))
	{
		if (Candidate->RefRowIds.Contains(FacilityRow.RowId))
		{
			Host.SlowdownSourceRowId = Candidate->Id;
			break;
		}
	}
	Storage.Hosts.Add(Host);
}

void UAnjiaoFacilitySubsystem::InitWearDimensions(int64 FacilityInstanceId, FName FacilityRowId)
{
	// 每件设施有哪些维度由行决定（WEAR-L3-* 行 RefRowIds 含该设施行 ID）。
	FAnjiaoFacilityDecaySet& Set = Wear.Entries.FindOrAdd(FacilityInstanceId);
	for (const FAnjiaoFacilityCfgRow* Candidate : Cfg.RowsWithSubject(AnjiaoFacilityCfgIds::SubjectWearL3))
	{
		if (!Candidate->RefRowIds.Contains(FacilityRowId)) { continue; }
		if (Set.Decays.ContainsByPredicate([&Candidate](const FAnjiaoFacilityDecay& D) { return D.DimensionRowId == Candidate->Id; }))
		{ continue; }
		FAnjiaoFacilityDecay Decay;
		Decay.DimensionRowId = Candidate->Id;
		Decay.CurrentValue = Candidate->Upper; // 新件满值（上限走表）
		Decay.CycleCount = 0;
		// PER_PERIOD_DAY 维度初始化 next-due（周期长度走 Seconds，经 API-WRL-007）。
		if (Candidate->WearTrigger == EAnjiaoWearTrigger::PER_PERIOD_DAY && Clock != nullptr)
		{
			Decay.NextDueSimSeconds = Clock->DeadlineOf(Candidate->Seconds, 0, 0);
		}
		Set.Decays.Add(Decay);
	}
}

// ============================================================ C7 存档采集/恢复

void UAnjiaoFacilitySubsystem::ExportState(FAnjiaoFacilityInstances& OutInstances, FAnjiaoFacilitySlots& OutSlots,
	FAnjiaoFacilityWear& OutWear, FAnjiaoFacilityStorage& OutStorage) const
{
	OutInstances = Instances;
	OutSlots = Slots;
	OutWear = Wear;
	OutStorage = Storage;
}

void UAnjiaoFacilitySubsystem::ImportState(FAnjiaoFacilityInstances&& InInstances, FAnjiaoFacilitySlots&& InSlots,
	FAnjiaoFacilityWear&& InWear, FAnjiaoFacilityStorage&& InStorage)
{
	Instances = MoveTemp(InInstances);
	Slots = MoveTemp(InSlots);
	Wear = MoveTemp(InWear);
	Storage = MoveTemp(InStorage);
	// 发号器 NextFacilityInstanceId 逐字恢复（禁重算，D-10）；派生量零回填（读档后现算）。
	LastPublishedState.Reset();
	LastDailyAnchor = -1;
	// 到期项索引由队列重建（读档后到期项在 RUN-EXPIRY-QUEUE，按 OwnerId 解析）。
	BuildExpirySeqByInstance.Reset();
	ProductionExpirySeqBySlot.Reset();
	if (Clock != nullptr)
	{
		for (const FAnjiaoExpiryEntry& Entry : Clock->GetExpiryQueue())
		{
			if (Entry.OwnerKind != FName(TEXT("FACILITY"))) { continue; }
			if (Entry.Category == EAnjiaoExpiryCategory::BUILD)
			{
				BuildExpirySeqByInstance.Add(FCString::Atoi(*Entry.OwnerId.ToString()), Entry.SeqId);
			}
			else if (Entry.Category == EAnjiaoExpiryCategory::PRODUCTION)
			{
				FString Left, Right;
				if (Entry.OwnerId.ToString().Split(TEXT(":"), &Left, &Right))
				{
					ProductionExpirySeqBySlot.Add(TPair<int64, int32>(FCString::Atoi(*Left), FCString::Atoi(*Right)), Entry.SeqId);
				}
			}
		}
	}
}

// ============================================================ 测试夹具

#if WITH_DEV_AUTOMATION_TESTS
void UAnjiaoFacilitySubsystem::InitializeWithConfigForTest(FAnjiaoFacilityCfgView&& View, UAnjiaoClockSubsystem* InClock,
	const IAnjiaoContentApi* InContent, UAnjiaoItemSubsystem* InItem)
{
	Clock = InClock;
	Content = InContent;
	Item = InItem;
	// 走同一条成型/断言路径（BuildFacilityConfigView），不是第二套加载器。
	TMap<FName, FAnjiaoFacilityCfgRow> Rows = View.Rows;
	BuildFacilityConfigView(Rows, Cfg);
	if (Clock != nullptr)
	{
		Clock->RegisterExpiryHandler(EAnjiaoExpiryCategory::BUILD,
			FAnjiaoExpiryHandler::CreateUObject(this, &UAnjiaoFacilitySubsystem::OnBuildExpiry));
		Clock->RegisterExpiryHandler(EAnjiaoExpiryCategory::PRODUCTION,
			FAnjiaoExpiryHandler::CreateUObject(this, &UAnjiaoFacilitySubsystem::OnProductionExpiry));
		SeasonChangedHandle = Clock->OnSeasonChanged().AddUObject(this, &UAnjiaoFacilitySubsystem::OnSeasonChanged);
	}
}
#endif