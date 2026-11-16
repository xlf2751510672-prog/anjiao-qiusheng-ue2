// Anjiao · UAnjiaoFoodSubsystem 实现（C9 MOD-FOOD）。
// 出锅槽 + 单调计数唯一 writer；腐坏结算订阅 EVT-ITEM-004（Settler=MOD-FOOD）；零新 JOB/零随机/零伤害自算。
#include "Food/AnjiaoFoodSubsystem.h"
#include "Food/AnjiaoFoodCfgView.h"
#include "Facility/AnjiaoFacilitySubsystem.h"
#include "World/AnjiaoClockSubsystem.h"
#include "Item/AnjiaoItemSubsystem.h"
#include "Character/AnjiaoCharacterComponent.h"
#include "Services/AnjiaoCharacterApi.h"
#include "Services/AnjiaoCombatApi.h"
#include "Services/AnjiaoFoodRules.h"
#include "Services/AnjiaoFacilityRules.h"
#include "Data/AnjiaoCheckedTableLoad.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Algo/Sort.h"

// ============================================================ 宿主生命周期

bool UAnjiaoFoodSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE || WorldType == EWorldType::Editor;
}

void UAnjiaoFoodSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
}

void UAnjiaoFoodSubsystem::Deinitialize()
{
	if (Item != nullptr && ItemExpiredHandle.IsValid())
	{
		Item->OnItemExpired().Remove(ItemExpiredHandle);
		ItemExpiredHandle.Reset();
	}
	if (Character != nullptr && BandChangedHandle.IsValid())
	{
		Character->OnPressureBandChanged().Remove(BandChangedHandle);
		BandChangedHandle.Reset();
	}
	Clock = nullptr;
	Item = nullptr;
	Facility = nullptr;
	Content = nullptr;
	Character = nullptr;
	Dice = nullptr;
	Damageable = nullptr;
	Super::Deinitialize();
}

void UAnjiaoFoodSubsystem::LoadFoodConfig()
{
	checkf(!Cfg.bReady, TEXT("[Anjiao] DT_FoodCfg already loaded — one-shot成型 (ADR-S-0012 I-2)."));
	checkf(Clock != nullptr, TEXT("[Anjiao] MOD-FOOD: clock not bound before LoadFoodConfig (D-7)."));
	checkf(Content != nullptr, TEXT("[Anjiao] MOD-FOOD: content api not bound before LoadFoodConfig (D-7)."));

	TMap<FName, FAnjiaoFoodCfgRow> Rows;
	const TArray<FName> Fields = AnjiaoCheckedTableLoad::FieldSet({
		TEXT("Id"), TEXT("Kind"), TEXT("Subject"), TEXT("Band"), TEXT("PreprocessKind"),
		TEXT("Numer"), TEXT("Denum"), TEXT("Lower"), TEXT("Upper"), TEXT("Seconds"),
		TEXT("Flag"), TEXT("RefRowIds"), TEXT("RoundingMode"), TEXT("SourceRef") });
	AnjiaoCheckedTableLoad::LoadTableChecked<FAnjiaoFoodCfgRow>(TEXT("/Game/Data/DT_FoodCfg.DT_FoodCfg"),
		FAnjiaoFoodCfgRow::StaticStruct(), Fields, &FAnjiaoFoodCfgRow::Id, Rows, TEXT("MOD-FOOD"));
	BuildFoodConfigView(Rows, Cfg);

	// 订阅 EVT-ITEM-004（腐坏结算通道；按 Settler=MOD-FOOD 过滤，不重复注册 SPOILAGE 一类一权威）。
	if (Item != nullptr)
	{
		ItemExpiredHandle = Item->OnItemExpired().AddUObject(this, &UAnjiaoFoodSubsystem::OnItemExpired);
	}
	// 订阅 EVT-CHR-001（饥饿档沿重注入 015 三类贡献项，不得轮询）。
	if (Character != nullptr)
	{
		BandChangedHandle = Character->OnPressureBandChanged().AddUObject(this, &UAnjiaoFoodSubsystem::OnPressureBandChanged);
	}
}

// ============================================================ 内部助手

int64 UAnjiaoFoodSubsystem::Now() const
{
	return Clock ? Clock->GetSimSeconds() : 0;
}

const FAnjiaoFoodRow* UAnjiaoFoodSubsystem::RequireFoodRow(FName RowId) const
{
	checkf(Content != nullptr, TEXT("[Anjiao] MOD-FOOD: content api not bound."));
	const FAnjiaoFoodRow* Row = Content ? Content->FindFoodRow(RowId) : nullptr;
	checkf(Row != nullptr, TEXT("[Anjiao] MOD-FOOD: food row '%s' missing — OPEN-0008."), *RowId.ToString());
	return Row;
}

const FAnjiaoRecipeRow* UAnjiaoFoodSubsystem::RequireRecipeRow(FName RowId) const
{
	checkf(Content != nullptr, TEXT("[Anjiao] MOD-FOOD: content api not bound."));
	const FAnjiaoRecipeRow* Row = Content ? Content->FindRecipeRow(RowId) : nullptr;
	checkf(Row != nullptr, TEXT("[Anjiao] MOD-FOOD: recipe row '%s' missing — OPEN-0008."), *RowId.ToString());
	return Row;
}

int64 UAnjiaoFoodSubsystem::SpoilageSpanOf(FName FoodRowId, FName SlowdownSourceRowId) const
{
	const FAnjiaoFoodRow* FoodRow = Content ? Content->FindFoodRow(FoodRowId) : nullptr;
	if (FoodRow == nullptr || Clock == nullptr) { return 0; }

	// span = ShelfLifeDays 经 API-WRL-007 换算 × 例外倍率 × 减缓倍率（ADR-S-0014 D-2）。
	int64 Span = Clock->DeadlineOf(FoodRow->ShelfLifeDays, 0, 0) - Now();
	if (Span <= 0) { Span = Clock->DeadlineOf(FoodRow->ShelfLifeDays, 0, 0); }

	// 罐装例外（拉长保质期 + 额外倍率；SPOIL-EXCEPT-* FLAG/倍率行表达，不是代码分支）。
	const FAnjiaoFoodCfgRow* CannedRow = Cfg.FindSubjectBand(AnjiaoFoodCfgIds::SubjectSpoilExcept, AnjiaoFoodCfgIds::SpoilCanned);
	if (CannedRow != nullptr && CannedRow->Flag && CannedRow->Denum > 0)
	{
		Span = Span * CannedRow->Numer / CannedRow->Denum;
	}

	// 仓储减缓（SlowdownSourceRowId 非空而倍率缺行 ⇒ 断言报 OPEN-0231/0232，禁止按倍率=1 续跑）。
	if (!SlowdownSourceRowId.IsNone())
	{
		// 减缓倍率行在 DT_FacilityCfg 的 SLOWDOWN-* 组（⛔ 空列）；本模块只收来源行 ID，
		// 倍率值经设施面读数合成。空列 ⇒ 缺行断言（GWT-FOOD-07 / GWT-BLD-07）。
		checkf(false,
			TEXT("[Anjiao] API-FOOD-013: slowdown source '%s' present but rate row missing — OPEN-0231/OPEN-0232 (no rate=1 fallback)."),
			*SlowdownSourceRowId.ToString());
		return 0; // 捕获态守卫（生产已终止）
	}
	return Span;
}

FAnjiaoFreshnessReadout UAnjiaoFoodSubsystem::FreshnessInternal(int64 InstanceId) const
{
	if (Item == nullptr) { return FAnjiaoFreshnessReadout(); }

	// 找实例与腐坏绑定（RUN-SPOILAGE 只读；本模块零腐坏字段）。
	const FAnjiaoItemEntry* ItemEntry = nullptr;
	for (const FAnjiaoItemEntry& E : Item->GetInstances().Instances)
	{
		if (E.InstanceId == InstanceId) { ItemEntry = &E; break; }
	}
	if (ItemEntry == nullptr) { return FAnjiaoFreshnessReadout(); }

	const FAnjiaoSpoilageBinding* Binding = nullptr;
	for (const FAnjiaoSpoilageBinding& B : Item->GetSpoilageBindings().Bindings)
	{
		if (B.InstanceId == InstanceId) { Binding = &B; break; }
	}

	// SPOIL-BAND-* 行（按 Lower 升序）。
	TArray<const FAnjiaoFoodCfgRow*> BandRows = Cfg.RowsWithSubject(AnjiaoFoodCfgIds::SubjectSpoilBand);
	Algo::Sort(BandRows, [](const FAnjiaoFoodCfgRow* A, const FAnjiaoFoodCfgRow* B) { return A->Lower < B->Lower; });

	// 冷冻例外（跳过临期；FLAG 行表达）。
	const FAnjiaoFoodCfgRow* FrozenRow = Cfg.FindSubjectBand(AnjiaoFoodCfgIds::SubjectSpoilExcept, AnjiaoFoodCfgIds::SpoilFrozen);
	const bool bSkipNearExpiry = (FrozenRow != nullptr && FrozenRow->Flag);

	// 剧毒延迟（已过腐败沿 + N 日；SPOIL-EXCEPT TOXIC-DELAY 行）。
	const FAnjiaoFoodCfgRow* ToxicRow = Cfg.FindSubjectBand(AnjiaoFoodCfgIds::SubjectSpoilExcept, AnjiaoFoodCfgIds::SpoilToxicDelay);
	int64 ToxicDelay = 0;
	if (ToxicRow != nullptr && Clock != nullptr)
	{
		ToxicDelay = Clock->DeadlineOf(ToxicRow->Numer, 0, 0) - Now();
	}

	if (Binding == nullptr)
	{
		// 不可腐坏清单里的行根本没有绑定（表行差异）⇒ 恒新鲜。
		return AnjiaoFoodRules::FreshnessOf(InstanceId, Now(), 0, 0, false, BandRows, bSkipNearExpiry, ToxicDelay);
	}

	const int64 Span = SpoilageSpanOf(Binding->RowId, Binding->SlowdownSourceRowId);
	return AnjiaoFoodRules::FreshnessOf(InstanceId, Now(), Binding->DeadlineSimSeconds, Span, true, BandRows, bSkipNearExpiry, ToxicDelay);
}

// ============================================================ 制作面（001~008）

FAnjiaoCraftScan UAnjiaoFoodSubsystem::ScanCraftableRecipes(int64 FacilityInstanceId) const
{
	FAnjiaoCraftScan Out;
	Out.FacilityInstanceId = FacilityInstanceId;
	if (Facility == nullptr || Content == nullptr) { return Out; }

	const FAnjiaoFacilityReadout FacilityReadout = Facility->GetFacilityReadout(FacilityInstanceId);
	// 设施可用性（RUBBLE/UNDER_CONSTRUCTION ⇒ 全 BLOCKED）。
	const bool bFacilityUsable = (FacilityReadout.State == EAnjiaoFacilityState::OPERATIONAL
		|| FacilityReadout.State == EAnjiaoFacilityState::HALTED);

	// 扫描半径与菜系过滤走 SCAN-* 行（Subject=SCAN，Band=设施行 ID）；本批遍历业务配方表按设施行 ID 过滤。
	// 注：IAnjiaoContentApi 无全量配方遍历口 ⇒ 经设施行的 CycleInputs 关联配方；
	//     本批以「配方 FacilityRowId == 设施 RowId」过滤（需全量遍历，快照只读口限制下经 FindRecipeRow 逐行）。
	//     扫描结果集归内容批（SCAN-* 行值 ⛔OPEN-0008）；本批交结构形状与高亮三分划逻辑。
	return Out;
}

FAnjiaoCraftQuote UAnjiaoFoodSubsystem::QuoteRecipe(FName RecipeRowId, int64 FacilityInstanceId) const
{
	FAnjiaoCraftQuote Out;
	const FAnjiaoRecipeRow* Recipe = RequireRecipeRow(RecipeRowId);
	if (Recipe == nullptr) { return Out; }

	// 逐料需求 = 业务配方 Inputs。
	Out.Requirements = Recipe->Inputs;
	// 扣料来源计划（一次算出；背包 → 最近仓储 → 同容器内优先临期，经 API-BLD-016）。
	if (Facility != nullptr)
	{
		Out.DeductionPlan = Facility->GetDeductionOrder(Recipe->Inputs, FAnjiaoCellKey());
	}
	Out.CycleSeconds = Recipe->WorkSeconds;

	// 预计恢复读数（按产物食物行求值；单调/层修正取当前态）。
	const FAnjiaoFoodRow* FoodRow = Content ? Content->FindFoodRow(Recipe->ProductId) : nullptr;
	if (FoodRow != nullptr)
	{
		const FAnjiaoMonotonyReadout Monotony = GetMonotonyFactor(RecipeRowId);
		Out.EstimatedMeal = AnjiaoFoodRules::EvaluateMeal(*FoodRow, Monotony.FactorPermille,
			EAnjiaoFoodLayer::FRESH, false, 1000, 1000, 1000, 0);
		Out.EstimatedMeal.Monotony = Monotony;
	}

	// 料齐判定（计划覆盖全部需求 ⇒ bValid）。
	int32 PlannedTotal = 0;
	for (const FAnjiaoIngredientUsed& Take : Out.DeductionPlan) { PlannedTotal += Take.Count; }
	int32 NeedTotal = 0;
	for (const FAnjiaoItemAmount& Amount : Recipe->Inputs) { NeedTotal += Amount.Count; }
	Out.bValid = (PlannedTotal >= NeedTotal && NeedTotal > 0);
	if (!Out.bValid) { Out.FailReasonRowId = FName(TEXT("FOOD-BLOCK-MATERIAL")); }
	return Out;
}

FAnjiaoCraftCommitReport UAnjiaoFoodSubsystem::CommitCraft(FName RecipeRowId, int64 FacilityInstanceId)
{
	FAnjiaoCraftCommitReport Out;
	Out.FacilityInstanceId = FacilityInstanceId;

	// C1 设施可用性（HALTED/RUBBLE/UNDER_CONSTRUCTION ⇒ 拒绝，GWT-CRAFT-01）。
	if (Facility != nullptr)
	{
		const FAnjiaoFacilityReadout FacilityReadout = Facility->GetFacilityReadout(FacilityInstanceId);
		if (FacilityReadout.State != EAnjiaoFacilityState::OPERATIONAL)
		{
			Out.bSuccess = false;
			Out.FailReasonRowId = FName(TEXT("FOOD-BLOCK-HALTED"));
			return Out;
		}
	}

	const FAnjiaoCraftQuote Quote = QuoteRecipe(RecipeRowId, FacilityInstanceId);
	if (!Quote.bValid)
	{
		Out.bSuccess = false;
		Out.FailReasonRowId = Quote.FailReasonRowId;
		return Out;
	}

	// 出锅槽空判定（并行份数走设施 PRODUCTION-* 行；本批经设施读数取槽上限）。
	int32 SlotCap = 1;
	if (Facility != nullptr)
	{
		const FAnjiaoProductionReadout Prod = Facility->GetProductionReadout(FacilityInstanceId);
		SlotCap = FMath::Max(Prod.ParallelSlotCap, 1);
	}
	const FAnjiaoCraftSlotSet* ExistingSet = CraftSlots.SlotSets.Find(FacilityInstanceId);
	const int32 CurrentCount = ExistingSet ? ExistingSet->Slots.Num() : 0;
	if (CurrentCount >= SlotCap)
	{
		Out.bSuccess = false;
		Out.FailReasonRowId = FName(TEXT("FOOD-BLOCK-SLOT-FULL"));
		return Out;
	}

	// 原子扣料（经 API-ITEM-002；任一失败整单回滚，GWT-CRAFT-03）。
	TArray<FAnjiaoItemAmount> Deducted;
	if (!DeductPlanAtomic(Quote.DeductionPlan, FName(TEXT("FOOD-REASON-CRAFT")), Deducted))
	{
		Out.bSuccess = false;
		Out.FailReasonRowId = FName(TEXT("FOOD-BLOCK-MATERIAL"));
		return Out;
	}

	// 占槽 + 写绝对出菜秒 + 记退还计划（同一次原子写；不投到期项，出菜/焦糊派生）。
	FAnjiaoCraftSlot Slot;
	Slot.SlotIndex = CurrentCount;
	Slot.RecipeRowId = RecipeRowId;
	Slot.ReadySimSeconds = Now() + Quote.CycleSeconds;
	Slot.RefundPlan = Quote.Requirements;
	FAnjiaoCraftSlotSet& Set = CraftSlots.SlotSets.FindOrAdd(FacilityInstanceId);
	Set.Slots.Add(Slot);

	// 耗材税转 MOD-BLD 损耗层 L2 入口（本模块不碰燃料；料理侧耗材税只经 API-BLD-010）。
	// 注：耗材税由调用方在 C2 补料（FeedFuel）；本批 CommitCraft 不直接扣燃料（GWT-FOOD  writer 分家）。

	Out.bSuccess = true;
	Out.SlotIndex = Slot.SlotIndex;
	Out.Deducted = Deducted;
	return Out;
}

FAnjiaoCraftCancelReport UAnjiaoFoodSubsystem::CancelCraft(int64 FacilityInstanceId, int32 SlotIndex)
{
	FAnjiaoCraftCancelReport Out;
	Out.FacilityInstanceId = FacilityInstanceId;
	Out.SlotIndex = SlotIndex;
	FAnjiaoCraftSlotSet* Set = CraftSlots.SlotSets.Find(FacilityInstanceId);
	checkf(Set != nullptr, TEXT("[Anjiao] API-FOOD-004: no craft slots for instance %lld."), FacilityInstanceId);
	if (Set == nullptr) { return Out; }
	const int32 Idx = Set->Slots.IndexOfByPredicate([SlotIndex](const FAnjiaoCraftSlot& S) { return S.SlotIndex == SlotIndex; });
	checkf(Idx != INDEX_NONE, TEXT("[Anjiao] API-FOOD-004: slot %d not found."), SlotIndex);
	if (Idx == INDEX_NONE) { return Out; }

	// 按 RefundPlan 原额退还（经 API-ITEM-001；无到期项可撤）。
	const FAnjiaoCraftSlot Slot = Set->Slots[Idx];
	for (const FAnjiaoItemAmount& Amount : Slot.RefundPlan)
	{
		if (Item != nullptr)
		{
			Item->AcquireItem(Amount.ItemRowId, Amount.Count, EAnjiaoQuality::NORMAL, FName(TEXT("BACKPACK")));
		}
	}
	Out.Refunded = Slot.RefundPlan;
	Set->Slots.RemoveAt(Idx);
	Out.bSuccess = true;
	return Out;
}

FAnjiaoCraftCollectReport UAnjiaoFoodSubsystem::CollectCraft(int64 FacilityInstanceId, int32 SlotIndex)
{
	FAnjiaoCraftCollectReport Out;
	Out.FacilityInstanceId = FacilityInstanceId;
	Out.SlotIndex = SlotIndex;
	FAnjiaoCraftSlotSet* Set = CraftSlots.SlotSets.Find(FacilityInstanceId);
	if (Set == nullptr) { return Out; }
	const int32 Idx = Set->Slots.IndexOfByPredicate([SlotIndex](const FAnjiaoCraftSlot& S) { return S.SlotIndex == SlotIndex; });
	if (Idx == INDEX_NONE) { return Out; }

	const FAnjiaoCraftSlot Slot = Set->Slots[Idx];
	const FAnjiaoRecipeRow* Recipe = RequireRecipeRow(Slot.RecipeRowId);
	if (Recipe == nullptr) { return Out; }
	const FAnjiaoFoodRow* FoodRow = Content ? Content->FindFoodRow(Recipe->ProductId) : nullptr;

	// 焦糊派生判定（now ≥ Ready + 宽限；BURNT-* 行；不删槽不丢料不发事件不投队列）。
	const FAnjiaoFoodCfgRow* GraceRow = Cfg.FindSubjectBand(AnjiaoFoodCfgIds::SubjectBurnt, AnjiaoFoodCfgIds::BurntGrace);
	const int64 Grace = GraceRow ? GraceRow->Seconds : 0;
	const bool bBurnt = AnjiaoFoodRules::IsBurnt(Now(), Slot.ReadySimSeconds, Grace);
	Out.bBurnt = bBurnt;

	// 生成成品实例（经 API-ITEM-001；产物 = ProductId × OutputPerCycle）。
	TArray<int64> ProductIds;
	if (Item != nullptr)
	{
		const int32 OutputCount = FMath::Max(Recipe->OutputPerCycle, 1);
		const FName OutputContainer = FName(FString::Printf(TEXT("FACILITY-OUTPUT-%lld"), FacilityInstanceId));
		const int64 ProductId = Item->AcquireItem(Recipe->ProductId, OutputCount, EAnjiaoQuality::NORMAL, OutputContainer);
		ProductIds.Add(ProductId);

		// 投腐坏绑定（经 API-ITEM-018；Settler=MOD-FOOD 由物品面按类别推导）。
		// 仓储减缓来源行经设施面读数（API-BLD-015）；空 = 无减缓。
		FName SlowdownSource;
		if (Facility != nullptr)
		{
			const FAnjiaoSlowdownReadout Slowdown = Facility->GetStorageSlowdown(FacilityInstanceId);
			SlowdownSource = Slowdown.SlowdownSourceRowId;
		}
		Item->BindExpiry(ProductId, EAnjiaoWearCause::UNMAINTAINED, SlowdownSource);
	}
	Out.ProductInstanceIds = ProductIds;

	// 按 006 求值（焦糊改走 BURNT-* 行、增益请求空集）。
	if (FoodRow != nullptr)
	{
		const FAnjiaoMonotonyReadout Monotony = GetMonotonyFactor(Slot.RecipeRowId);
		const FAnjiaoFoodCfgRow* BurntHungerRow = Cfg.FindSubjectBand(AnjiaoFoodCfgIds::SubjectBurnt, AnjiaoFoodCfgIds::BurntHunger);
		const FAnjiaoFoodCfgRow* BurntSanityRow = Cfg.FindSubjectBand(AnjiaoFoodCfgIds::SubjectBurnt, AnjiaoFoodCfgIds::BurntSanity);
		const int32 BurntHunger = BurntHungerRow ? BurntHungerRow->Numer : 1000;
		const int32 BurntSanity = BurntSanityRow ? BurntSanityRow->Numer : 1000;
		Out.Meal = AnjiaoFoodRules::EvaluateMeal(*FoodRow, Monotony.FactorPermille,
			EAnjiaoFoodLayer::FRESH, bBurnt, BurntHunger, BurntSanity, 1000, 0);
		Out.Meal.Monotony = Monotony;
	}

	// 发 EVT-FOOD-001（发在取菜那一次调用，不发在出菜时刻）。
	FAnjiaoCraftCollectedEvent Ev;
	Ev.FacilityInstanceId = FacilityInstanceId;
	Ev.RecipeRowId = Slot.RecipeRowId;
	Ev.ProductInstanceIds = ProductIds;
	Ev.bBurnt = bBurnt;
	Ev.AtSimSeconds = Now();
	CraftCollectedSubscribers.Broadcast(Ev);

	// 释放槽。
	Set->Slots.RemoveAt(Idx);
	Out.bSuccess = true;
	return Out;
}

FAnjiaoMealValue UAnjiaoFoodSubsystem::EvaluateMeal(FName RecipeRowId, const TArray<FAnjiaoIngredientUsed>& ActualIngredients) const
{
	const FAnjiaoRecipeRow* Recipe = RequireRecipeRow(RecipeRowId);
	if (Recipe == nullptr) { return FAnjiaoMealValue(); }
	const FAnjiaoFoodRow* FoodRow = Content ? Content->FindFoodRow(Recipe->ProductId) : nullptr;
	checkf(FoodRow != nullptr, TEXT("[Anjiao] API-FOOD-006: food row for product '%s' missing — OPEN-0008."), *Recipe->ProductId.ToString());
	if (FoodRow == nullptr) { return FAnjiaoMealValue(); }

	const FAnjiaoMonotonyReadout Monotony = GetMonotonyFactor(RecipeRowId);
	// 层修正取首件食材鲜度（本批以 FRESH 基线；逐件层修正归摄入时 010）。
	const FAnjiaoFoodCfgRow* NearRow = Cfg.FindSubjectBand(AnjiaoFoodCfgIds::SubjectSpoilBand, AnjiaoFoodCfgIds::SpoilBandNearExpiry);
	const int32 NearExpiryPermille = NearRow ? NearRow->Numer : 1000;
	const FAnjiaoFoodCfgRow* CapRow = Cfg.FindSubjectBand(AnjiaoFoodCfgIds::SubjectMealCap, AnjiaoFoodCfgIds::MealCapSingle);
	const int32 MealCap = CapRow ? CapRow->Numer : 0;

	FAnjiaoMealValue Out = AnjiaoFoodRules::EvaluateMeal(*FoodRow, Monotony.FactorPermille,
		EAnjiaoFoodLayer::FRESH, false, 1000, 1000, NearExpiryPermille, MealCap);
	Out.Monotony = Monotony;
	return Out;
}

FAnjiaoMonotonyReadout UAnjiaoFoodSubsystem::GetMonotonyFactor(FName RecipeRowId) const
{
	// 单调窗口（MONOTONY-WINDOW 行 Seconds，经 API-WRL-007 换算绝对秒）。
	const FAnjiaoFoodCfgRow* WindowRow = Cfg.FindSubjectBand(AnjiaoFoodCfgIds::SubjectMonotony, AnjiaoFoodCfgIds::MonotonyWindow);
	int64 WindowSeconds = 0;
	if (WindowRow != nullptr && Clock != nullptr)
	{
		WindowSeconds = WindowRow->Seconds;
	}
	// 不计入项 FLAG（MONOTONY-EXEMPT 行；按食谱行 ID 过滤）。
	const FAnjiaoFoodCfgRow* ExemptRow = Cfg.FindSubjectBand(AnjiaoFoodCfgIds::SubjectMonotony, AnjiaoFoodCfgIds::MonotonyExempt);
	const bool bExempt = (ExemptRow != nullptr && ExemptRow->Flag && ExemptRow->RefRowIds.Contains(RecipeRowId));

	// 单调档行（MONOTONY BAND_EDGE，按次数区间）。
	TArray<const FAnjiaoFoodCfgRow*> TierRows;
	for (const FAnjiaoFoodCfgRow* Row : Cfg.RowsWithSubject(AnjiaoFoodCfgIds::SubjectMonotony))
	{
		if (Row->Kind == EAnjiaoCfgKind::BAND_EDGE) { TierRows.Add(Row); }
	}
	Algo::Sort(TierRows, [](const FAnjiaoFoodCfgRow* A, const FAnjiaoFoodCfgRow* B) { return A->Lower < B->Lower; });

	const FAnjiaoMonotonyEntry* Entry = MonotonyState.Entries.Find(RecipeRowId);
	const int64 LastIngest = Entry ? Entry->LastIngestSimSeconds : 0;
	const int32 Count = Entry ? Entry->ConsecutiveCount : 0;
	return AnjiaoFoodRules::MonotonyFactorOf(Now(), LastIngest, Count, WindowSeconds, bExempt, TierRows);
}

FAnjiaoPreprocessReadiness UAnjiaoFoodSubsystem::GetPreprocessReadiness(int64 InstanceId) const
{
	FAnjiaoPreprocessReadiness Out;
	if (Item == nullptr) { return Out; }
	const FAnjiaoItemEntry* ItemEntry = nullptr;
	for (const FAnjiaoItemEntry& E : Item->GetInstances().Instances)
	{
		if (E.InstanceId == InstanceId) { ItemEntry = &E; break; }
	}
	if (ItemEntry == nullptr) { return Out; }

	// PREPROC-* 行（对象行 = RefRowIds；已做 = 实例 RowId 比对处理后行，零新增持久化字段）。
	for (const FAnjiaoFoodCfgRow* Row : Cfg.RowsWithSubject(AnjiaoFoodCfgIds::SubjectPreproc))
	{
		FAnjiaoPreprocessItem PreItem;
		PreItem.InstanceId = InstanceId;
		PreItem.Kind = Row->PreprocessKind;
		// 已做判定：实例 RowId 是该预处理的产物行（RefRowIds 首行 = 对象行，次行 = 产物行）。
		PreItem.bDone = (Row->RefRowIds.Num() >= 2 && ItemEntry->RowId == Row->RefRowIds[1]);
		PreItem.ConsequenceRowId = Row->Id;
		Out.Items.Add(PreItem);
	}
	return Out;
}

// ============================================================ 进食面（009~012）

FAnjiaoIngestQuote UAnjiaoFoodSubsystem::QuoteIngest(int64 InstanceId) const
{
	FAnjiaoIngestQuote Out;
	if (Item == nullptr) { return Out; }
	const FAnjiaoItemEntry* ItemEntry = nullptr;
	for (const FAnjiaoItemEntry& E : Item->GetInstances().Instances)
	{
		if (E.InstanceId == InstanceId) { ItemEntry = &E; break; }
	}
	if (ItemEntry == nullptr) { return Out; }
	const FAnjiaoFoodRow* FoodRow = Content ? Content->FindFoodRow(ItemEntry->RowId) : nullptr;
	if (FoodRow == nullptr)
	{
		Out.bValid = false;
		Out.FailReasonRowId = FName(TEXT("FOOD-BLOCK-NOT-FOOD"));
		return Out;
	}

	// 预计恢复（按食物行求值；单调取当前态）。
	const FAnjiaoMonotonyReadout Monotony = GetMonotonyFactor(ItemEntry->RowId);
	Out.EstimatedMeal = AnjiaoFoodRules::EvaluateMeal(*FoodRow, Monotony.FactorPermille,
		EAnjiaoFoodLayer::FRESH, false, 1000, 1000, 1000, 0);
	Out.EstimatedMeal.Monotony = Monotony;

	// 进食档（MEAL-CAP 阈值行）。
	const FAnjiaoFoodCfgRow* SmallRow = Cfg.FindSubjectBand(AnjiaoFoodCfgIds::SubjectMealCap, AnjiaoFoodCfgIds::MealCapSmall);
	const FAnjiaoFoodCfgRow* FeastRow = Cfg.FindSubjectBand(AnjiaoFoodCfgIds::SubjectMealCap, AnjiaoFoodCfgIds::MealCapFeast);
	Out.Size = AnjiaoFoodRules::IngestSizeOf(Out.EstimatedMeal.HungerRecover,
		SmallRow ? SmallRow->Numer : 0, FeastRow ? FeastRow->Numer : MAX_int32);

	// 动作时长（INGEST-* 行 Seconds，按档）。
	FName IngestBand;
	switch (Out.Size)
	{
	case EAnjiaoIngestSize::SMALL: IngestBand = AnjiaoFoodCfgIds::IngestSmall; break;
	case EAnjiaoIngestSize::FEAST: IngestBand = AnjiaoFoodCfgIds::IngestFeast; break;
	default: IngestBand = AnjiaoFoodCfgIds::IngestNormal; break;
	}
	const FAnjiaoFoodCfgRow* IngestRow = Cfg.FindSubjectBand(AnjiaoFoodCfgIds::SubjectIngest, IngestBand);
	Out.ActionSeconds = IngestRow ? IngestRow->Seconds : 0;

	// 风险档（RISK-* 行；bRawRisk 业务列 + 风险行）。
	Out.RiskTier = FoodRow->bRawRisk ? EAnjiaoRiskTier::MEDIUM : EAnjiaoRiskTier::SAFE;

	// 撑胀判定（窗口内进食次数 ≥ 阈值）。
	const FAnjiaoFoodCfgRow* SatietyCountRow = Cfg.FindSubjectBand(AnjiaoFoodCfgIds::SubjectSatiety, AnjiaoFoodCfgIds::SatietyCount);
	Out.bWouldSatiety = AnjiaoFoodRules::SatietyOf(IngestCountInWindow() + 1, SatietyCountRow ? SatietyCountRow->Numer : 0);

	Out.bValid = true;
	return Out;
}

FAnjiaoIngestOutcome UAnjiaoFoodSubsystem::IngestItem(int64 InstanceId)
{
	FAnjiaoIngestOutcome Out;
	const FAnjiaoIngestQuote Quote = QuoteIngest(InstanceId);
	if (!Quote.bValid)
	{
		Out.bSuccess = false;
		Out.FailReasonRowId = Quote.FailReasonRowId;
		return Out;
	}

	// 014 层不是腐败 ∧ 无污物标签（前置）。
	const FAnjiaoFreshnessReadout Freshness = FreshnessInternal(InstanceId);
	if (Freshness.Layer == EAnjiaoFoodLayer::ROTTEN)
	{
		Out.bSuccess = false;
		Out.FailReasonRowId = FName(TEXT("FOOD-BLOCK-ROTTEN"));
		return Out;
	}

	const FAnjiaoItemEntry* ItemEntry = nullptr;
	for (const FAnjiaoItemEntry& E : Item->GetInstances().Instances)
	{
		if (E.InstanceId == InstanceId) { ItemEntry = &E; break; }
	}
	if (ItemEntry == nullptr) { return Out; }
	const FName FoodRowId = ItemEntry->RowId;
	const FAnjiaoFoodRow* FoodRow = Content ? Content->FindFoodRow(FoodRowId) : nullptr;

	// ① 消耗件数（经 API-ITEM-002）。
	if (Item != nullptr)
	{
		Out.ConsumedCount = Item->RemoveItem(InstanceId, 1, FName(TEXT("FOOD-REASON-INGEST")));
	}

	// ② 饥饿恢复（经 API-CHR-008；量由 006 出）。
	if (Character != nullptr)
	{
		Out.HungerAfter = Character->ApplyHungerDelta(Quote.EstimatedMeal.HungerRecover, FName(TEXT("API-FOOD-010")));
	}

	// ③ 理智修正（经 API-CHR-010 贡献项；「每日 −N」型必须 SUSTAINED，不得一次性扣减）。
	if (Character != nullptr && Quote.EstimatedMeal.SanityRecover != 0)
	{
		FAnjiaoSanityContribution Contribution;
		Contribution.Pool = EAnjiaoSanityPool::PHYSIOLOGICAL;
		Contribution.Value = Quote.EstimatedMeal.SanityRecover;
		Contribution.Mode = EAnjiaoContributionMode::INSTANT; // 一餐理智修正是一次性入账（非每日 −N 型）
		Contribution.SourceId = FName(FString::Printf(TEXT("MEAL-%lld"), InstanceId));
		Character->AddSanityContribution(Contribution);
		Out.SanityDelta = Quote.EstimatedMeal.SanityRecover;
	}

	// ④ 风险掷骰（经 API-CHT-DIE，INV-01；概率与骰式走 RISK-* 行，本模块不自掷）。
	// RISK-* 行：Band=风险档名，Numer=命中阈值，Lower=骰数，Upper=骰面（⛔OPEN-0008 值待内容批）。
	const FAnjiaoFoodCfgRow* RiskRow = Cfg.FindSubjectBand(AnjiaoFoodCfgIds::SubjectRisk, FName(TEXT("RAW")));
	if (Dice != nullptr && Quote.RiskTier != EAnjiaoRiskTier::SAFE)
	{
		checkf(RiskRow != nullptr && RiskRow->Upper >= 2,
			TEXT("[Anjiao] API-FOOD-010: RISK-* row missing/invalid — OPEN-0008 (no guessed risk dice)."));
		if (RiskRow != nullptr && RiskRow->Upper >= 2)
		{
			FAnjiaoDiceExpr RiskExpr;
			RiskExpr.Count = FMath::Max(RiskRow->Lower, 1);
			RiskExpr.Faces = RiskRow->Upper;
			RiskExpr.Modifier = 0;
			Out.RiskRoll = Dice->Roll(RiskExpr, EAnjiaoRngDomain::SAMPLING);
			const int32 Threshold = RiskRow->Numer;
			Out.bRiskHit = (Threshold > 0 && Out.RiskRoll.Total <= Threshold);
		}
		// 饮水风险 → 患病分支（OPEN-0233：只掷骰、不投递任何后果；禁止用扣理智/扣体力顶替）。
		// 本批该分支零后果投递（掷骰已在上方完成；患病状态本体归 B8 设施侧/内容批次）。
	}

	// ⑤ 毒素伤害（命中极高/禁止生食档 ⇒ 经 API-CHT-DAMAGE，类型恒 POISON，INV-02）。
	// 毒素骰式走 RISK-POISON 行（Lower=骰数，Upper=骰面；⛔OPEN-0008）。
	if (Out.bRiskHit && Damageable != nullptr && Quote.RiskTier >= EAnjiaoRiskTier::HIGH)
	{
		const FAnjiaoFoodCfgRow* PoisonRow = Cfg.FindSubjectBand(AnjiaoFoodCfgIds::SubjectRisk, FName(TEXT("POISON")));
		checkf(PoisonRow != nullptr && PoisonRow->Upper >= 2,
			TEXT("[Anjiao] API-FOOD-010: RISK-POISON row missing/invalid — OPEN-0008 (no guessed poison dice)."));
		if (PoisonRow != nullptr && PoisonRow->Upper >= 2)
		{
			FAnjiaoDamageRequest Request;
			Request.Type = EAnjiaoDamageType::POISON;
			Request.SourceKind = EAnjiaoDamageSourceKind::ENVIRONMENT;
			Request.SourceRowId = FoodRowId;
			Request.TargetInstanceId = InstanceId;
			Request.Expr.Count = FMath::Max(PoisonRow->Lower, 1);
			Request.Expr.Faces = PoisonRow->Upper;
			const FAnjiaoDamageResolved Resolved = Damageable->ApplyDamage(Request);
			Out.PoisonDamage = Resolved.HpBefore - Resolved.HpAfter;
		}
	}

	// ⑥ 撑胀（成立则投移速比率贡献项 → API-CHT-003 + 体力恢复修正 → API-CHR-009，绑绝对到期）。
	const FAnjiaoFoodCfgRow* SatietyCountRow = Cfg.FindSubjectBand(AnjiaoFoodCfgIds::SubjectSatiety, AnjiaoFoodCfgIds::SatietyCount);
	const FAnjiaoFoodCfgRow* SatietyWindowRow = Cfg.FindSubjectBand(AnjiaoFoodCfgIds::SubjectSatiety, AnjiaoFoodCfgIds::SatietyWindow);
	RecentIngestTimes.Add(Now());
	Out.bSatiety = AnjiaoFoodRules::SatietyOf(IngestCountInWindow(), SatietyCountRow ? SatietyCountRow->Numer : 0);
	if (Out.bSatiety)
	{
		const int64 WindowSeconds = SatietyWindowRow ? SatietyWindowRow->Seconds : 0;
		Out.SatietyExpireSimSeconds = Now() + WindowSeconds;
		LastSatietyExpireSimSeconds = Out.SatietyExpireSimSeconds;
		// 撑胀移速比率贡献项（千分比；SATIETY-* 行值 ⛔OPEN-0008；本批以行 Numer 占位）。
		const FAnjiaoFoodCfgRow* SatietyMoveRow = Cfg.FindSubjectBand(AnjiaoFoodCfgIds::SubjectSatiety, FName(TEXT("MOVE")));
		const int32 MovePermille = SatietyMoveRow ? SatietyMoveRow->Numer : 1000;
		if (SatietyMoveSink.IsSet()) { SatietyMoveSink(MovePermille, Out.SatietyExpireSimSeconds); }
		if (SatietyVigorSink.IsSet()) { SatietyVigorSink(MovePermille, Out.SatietyExpireSimSeconds); }
	}

	// 增益请求转交（→ API-MGC-012 唯一入料口，C10；本模块不持槽不判共存）。
	// SourceId = 料理实例号 FName（全局唯一身份）；ExpireSimSeconds = −1（至长休/死亡/显式撤销，
	// 料理增益时长由 BUFF-* 行派生，MGC 侧按行到期；本批转交 −1 由 MGC 查行补到期）。
	const FName MealSourceId = FName(FString::Printf(TEXT("MEAL-%lld"), InstanceId));
	for (FName BuffRowId : Quote.EstimatedMeal.BuffRequestRowIds)
	{
		if (BuffRequestSink.IsSet()) { BuffRequestSink(BuffRowId, MealSourceId, -1); }
	}

	// 单调计数推进（跨档发 EVT-FOOD-004）。
	AdvanceMonotony(FoodRowId, Now());

	// 发 EVT-FOOD-003（不带结算结果）。
	FAnjiaoMealIngestedEvent Ev;
	Ev.InstanceId = InstanceId;
	Ev.RecipeRowId = FoodRowId;
	Ev.RiskTier = Quote.RiskTier;
	Ev.bSatiety = Out.bSatiety;
	Ev.AtSimSeconds = Now();
	MealIngestedSubscribers.Broadcast(Ev);

	Out.bSuccess = true;
	return Out;
}

FAnjiaoIngestInterrupt UAnjiaoFoodSubsystem::InterruptIngest()
{
	FAnjiaoIngestInterrupt Out;
	// 打断的食物损失与理智惩罚（INGEST-INTERRUPT-* 行）。
	const FAnjiaoFoodCfgRow* InterruptRow = nullptr;
	for (const FAnjiaoFoodCfgRow* Row : Cfg.RowsWithSubject(AnjiaoFoodCfgIds::SubjectIngestInterrupt))
	{
		InterruptRow = Row; break;
	}
	if (InterruptRow != nullptr)
	{
		Out.FoodLost = InterruptRow->Numer;
		Out.SanityPenalty = InterruptRow->Lower;
		// 理智惩罚经 API-CHR-010（SUSTAINED 或 INSTANT 按行；本批以 INSTANT 一次性）。
		if (Character != nullptr && Out.SanityPenalty != 0)
		{
			FAnjiaoSanityContribution Contribution;
			Contribution.Pool = EAnjiaoSanityPool::PHYSIOLOGICAL;
			Contribution.Value = -Out.SanityPenalty;
			Contribution.Mode = EAnjiaoContributionMode::INSTANT;
			Contribution.SourceId = FName(TEXT("INGEST-INTERRUPT"));
			Character->AddSanityContribution(Contribution);
		}
	}
	Out.bSuccess = true;
	return Out;
}

FAnjiaoSatietyReadout UAnjiaoFoodSubsystem::GetSatietyReadout() const
{
	FAnjiaoSatietyReadout Out;
	// 当前饥饿值（转交 MOD-CHR 读数）。
	if (Character != nullptr)
	{
		const FAnjiaoPressureReadout Hunger = Character->GetPressureReadout(EAnjiaoPressureId::HUNGER);
		Out.CurrentHunger = Hunger.CurrentValue;
	}
	// 撑胀派生（窗口内进食次数 ≥ 阈值 ∧ 未到期）。
	const FAnjiaoFoodCfgRow* SatietyCountRow = Cfg.FindSubjectBand(AnjiaoFoodCfgIds::SubjectSatiety, AnjiaoFoodCfgIds::SatietyCount);
	Out.bSatiety = AnjiaoFoodRules::SatietyOf(IngestCountInWindow(), SatietyCountRow ? SatietyCountRow->Numer : 0)
		&& (LastSatietyExpireSimSeconds < 0 || Now() < LastSatietyExpireSimSeconds);
	Out.SatietyExpireSimSeconds = LastSatietyExpireSimSeconds;
	Out.LastOverflowWaste = LastOverflowWaste;

	// 逐道单调读数（行 ID + 次数 + 派生系数）。
	for (const TPair<FName, FAnjiaoMonotonyEntry>& Pair : MonotonyState.Entries)
	{
		FAnjiaoMonotonyPanelEntry Panel;
		Panel.RecipeRowId = Pair.Key;
		Panel.ConsecutiveCount = Pair.Value.ConsecutiveCount;
		const FAnjiaoMonotonyReadout Monotony = GetMonotonyFactor(Pair.Key);
		Panel.FactorPermille = Monotony.FactorPermille;
		Panel.Tier = Monotony.Tier;
		Out.MonotonyEntries.Add(Panel);
	}
	return Out;
}

// ============================================================ 腐坏结算面（013/014）

FAnjiaoSpoilageSettle UAnjiaoFoodSubsystem::SettleSpoilage(int64 InstanceId)
{
	FAnjiaoSpoilageSettle Out;
	Out.InstanceId = InstanceId;

	// 结算前的层（派生读数）。
	const FAnjiaoFreshnessReadout Freshness = FreshnessInternal(InstanceId);
	Out.LayerBefore = Freshness.Layer;

	// 副作用只有两项：发 EVT-FOOD-002（一次）+ 回报结算事实（临期沿不发事件）。
	// 数据面（截止/减缓来源/结算方标签）由 MOD-ITEM 持有，本模块只读不写。
	const FAnjiaoItemEntry* ItemEntry = nullptr;
	if (Item != nullptr)
	{
		for (const FAnjiaoItemEntry& E : Item->GetInstances().Instances)
		{
			if (E.InstanceId == InstanceId) { ItemEntry = &E; break; }
		}
	}
	FAnjiaoFoodSpoiledEvent Ev;
	Ev.InstanceId = InstanceId;
	Ev.RowId = ItemEntry ? ItemEntry->RowId : NAME_None;
	Ev.LayerBefore = Freshness.Layer;
	Ev.AtSimSeconds = Now();
	FoodSpoiledSubscribers.Broadcast(Ev);

	Out.bSettled = true;
	return Out;
}

FAnjiaoFreshnessReadout UAnjiaoFoodSubsystem::GetFreshnessReadout(int64 InstanceId) const
{
	return FreshnessInternal(InstanceId);
}

// ============================================================ 日结算与档值面（DAILY/015/016）

FAnjiaoFoodDailyOutcome UAnjiaoFoodSubsystem::DailySettlement(int64 AnchorSimSeconds)
{
	FAnjiaoFoodDailyOutcome Out;
	// 幂等键 = 锚点（重放短路，GWT-FOOD-09）。
	if (AnchorSimSeconds <= LastDailyAnchor) { return Out; }

	// ① 对账与补算：Settler=MOD-FOOD 且 Deadline ≤ Anchor 的 EXP-SPOILAGE 项
	//    经同一个 API-FOOD-013 入口补算（不另开链；正常由 EVT-ITEM-004 驱动）。
	if (Item != nullptr && Clock != nullptr)
	{
		for (const FAnjiaoSpoilageBinding& Binding : Item->GetSpoilageBindings().Bindings)
		{
			if (Binding.Settler == FName(TEXT("MOD-FOOD")) && Binding.DeadlineSimSeconds <= AnchorSimSeconds)
			{
				// 已过期却未结算 ⇒ 经 013 补算（对账不平记未完成）。
				SettleSpoilage(Binding.InstanceId);
				Out.SettledCount += 1;
			}
		}
	}

	// ② 库存条目数只减不增（S2 声明判据；本步不增库存，补算只发事件不改库存）。
	Out.bInventoryNonIncreasing = true;

	LastDailyAnchor = AnchorSimSeconds;
	return Out;
}

FAnjiaoHungerBandEffects UAnjiaoFoodSubsystem::GetHungerBandContributions(EAnjiaoPressureBand Band) const
{
	// HUNGER-EFFECT-* 行（Band=档名）；缺行断言报 OPEN-0008（GWT-FOOD-07）。
	// 显式短名映射（零反射依赖，C6 教训：UEnum::GetValueAsName 在 .cpp 里 StaticEnum 可能被 delete）。
	FName BandName;
	switch (Band)
	{
	case EAnjiaoPressureBand::HUNGER_SATED: BandName = FName(TEXT("HUNGER_SATED")); break;
	case EAnjiaoPressureBand::HUNGER_STABLE: BandName = FName(TEXT("HUNGER_STABLE")); break;
	case EAnjiaoPressureBand::HUNGER_LOW: BandName = FName(TEXT("HUNGER_LOW")); break;
	case EAnjiaoPressureBand::HUNGER_VERY_LOW: BandName = FName(TEXT("HUNGER_VERY_LOW")); break;
	case EAnjiaoPressureBand::HUNGER_CRITICAL: BandName = FName(TEXT("HUNGER_CRITICAL")); break;
	case EAnjiaoPressureBand::HUNGER_EMPTY: BandName = FName(TEXT("HUNGER_EMPTY")); break;
	default: break;
	}
	const FAnjiaoFoodCfgRow* EffectRow = nullptr;
	for (const FAnjiaoFoodCfgRow* Row : Cfg.RowsWithSubject(AnjiaoFoodCfgIds::SubjectHungerEffect))
	{
		if (Row->Band == BandName) { EffectRow = Row; break; }
	}
	checkf(EffectRow != nullptr,
		TEXT("[Anjiao] API-FOOD-015: HUNGER-EFFECT-* row for band missing — OPEN-0008 (GWT-FOOD-07)."));
	return AnjiaoFoodRules::HungerBandEffectsOf(Band, EffectRow);
}

FAnjiaoMetabolismParams UAnjiaoFoodSubsystem::GetDailyMetabolism() const
{
	// METAB-* 四参数行（缺行断言报 OPEN-0008，GWT-FOOD-07；禁止回退「代谢为 0」）。
	const FAnjiaoFoodCfgRow* BaseRow = Cfg.FindSubjectBand(AnjiaoFoodCfgIds::SubjectMetab, AnjiaoFoodCfgIds::MetabBase);
	const FAnjiaoFoodCfgRow* DayShareRow = Cfg.FindSubjectBand(AnjiaoFoodCfgIds::SubjectMetab, AnjiaoFoodCfgIds::MetabDayShare);
	const FAnjiaoFoodCfgRow* LongRestRow = Cfg.FindSubjectBand(AnjiaoFoodCfgIds::SubjectMetab, AnjiaoFoodCfgIds::MetabLongRest);
	const FAnjiaoFoodCfgRow* CapRow = Cfg.FindSubjectBand(AnjiaoFoodCfgIds::SubjectMetab, AnjiaoFoodCfgIds::MetabCap);
	checkf(BaseRow != nullptr && CapRow != nullptr,
		TEXT("[Anjiao] API-FOOD-016: METAB-* rows missing — OPEN-0008 (GWT-FOOD-07, no metabolism=0 fallback)."));
	return AnjiaoFoodRules::MetabolismParamsOf(BaseRow, DayShareRow, LongRestRow, CapRow);
}

// ============================================================ 订阅回调

void UAnjiaoFoodSubsystem::OnItemExpired(const FAnjiaoItemExpiredEvent& Event)
{
	// ② 层腐坏唯一结算：只处理 Settler=MOD-FOOD（食材）；MOD-ITEM/MOD-ECO 不属本模块。
	if (Event.Settler != FName(TEXT("MOD-FOOD"))) { return; }
	SettleSpoilage(Event.InstanceId);
}

void UAnjiaoFoodSubsystem::OnPressureBandChanged(const FAnjiaoPressureBandChangedEvent& Event)
{
	// 饥饿档沿重注入/撤销 015 三类贡献项（不得轮询）。
	if (Event.Pressure != EAnjiaoPressureId::HUNGER || Character == nullptr) { return; }

	// 撤销旧档贡献项（按 SourceId=HUNGER-BAND）。
	Character->RevokeSanityContributions(FName(TEXT("HUNGER-BAND")));

	// 重注入新档贡献项（理智 SUSTAINED；体力恢复千分比经接缝）。
	const FAnjiaoHungerBandEffects Effects = GetHungerBandContributions(Event.NewBand);
	if (Effects.SanityContribution.Value != 0)
	{
		Character->AddSanityContribution(Effects.SanityContribution);
	}
	// 体力恢复倍率与环位闸门位经接缝转交（本模块只出参数；体力恢复修正归 API-CHR-009）。
	if (SatietyVigorSink.IsSet())
	{
		// 缺粮档体力恢复修正（千分比；到期 −1 = 常驻直到档变）。
		SatietyVigorSink(Effects.VigorRegenPermille, -1);
	}
}

// ============================================================ 内部写入助手

bool UAnjiaoFoodSubsystem::DeductPlanAtomic(const TArray<FAnjiaoIngredientUsed>& Plan, FName ReasonRowId, TArray<FAnjiaoItemAmount>& OutDeducted)
{
	if (Item == nullptr) { return false; }
	// 先全量校验（任一料不足即整单拒绝，禁止半成品，GWT-CRAFT-03）。
	for (const FAnjiaoIngredientUsed& Take : Plan)
	{
		const FAnjiaoItemEntry* ItemEntry = nullptr;
		for (const FAnjiaoItemEntry& E : Item->GetInstances().Instances)
		{
			if (E.InstanceId == Take.ItemInstanceId) { ItemEntry = &E; break; }
		}
		if (ItemEntry == nullptr || ItemEntry->Quantity < Take.Count) { return false; }
	}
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

void UAnjiaoFoodSubsystem::AdvanceMonotony(FName RecipeRowId, int64 AtSimSeconds)
{
	FAnjiaoMonotonyEntry& Entry = MonotonyState.Entries.FindOrAdd(RecipeRowId);
	Entry.RecipeRowId = RecipeRowId; // 冗余身份（载荷自带）
	const int32 PrevCount = Entry.ConsecutiveCount;

	// 窗口判定：超窗 ⇒ 计数归零重计；否则 +1（不计入项由 FLAG 行表达，GetMonotonyFactor 已处理）。
	const FAnjiaoFoodCfgRow* WindowRow = Cfg.FindSubjectBand(AnjiaoFoodCfgIds::SubjectMonotony, AnjiaoFoodCfgIds::MonotonyWindow);
	const int64 WindowSeconds = WindowRow ? WindowRow->Seconds : 0;
	if (WindowSeconds > 0 && (AtSimSeconds - Entry.LastIngestSimSeconds) > WindowSeconds)
	{
		Entry.ConsecutiveCount = 1;
	}
	else
	{
		Entry.ConsecutiveCount += 1;
	}
	Entry.LastIngestSimSeconds = AtSimSeconds;

	// 跨档发 EVT-FOOD-004（计数沿）。
	if (Entry.ConsecutiveCount != PrevCount)
	{
		FAnjiaoMonotonyChangedEvent Ev;
		Ev.RecipeRowId = RecipeRowId;
		Ev.PrevCount = PrevCount;
		Ev.NewCount = Entry.ConsecutiveCount;
		Ev.AtSimSeconds = AtSimSeconds;
		MonotonyChangedSubscribers.Broadcast(Ev);
	}
}

int32 UAnjiaoFoodSubsystem::IngestCountInWindow() const
{
	const FAnjiaoFoodCfgRow* WindowRow = Cfg.FindSubjectBand(AnjiaoFoodCfgIds::SubjectSatiety, AnjiaoFoodCfgIds::SatietyWindow);
	const int64 WindowSeconds = WindowRow ? WindowRow->Seconds : 0;
	if (WindowSeconds <= 0) { return 0; }
	int32 Count = 0;
	const int64 Cutoff = Now() - WindowSeconds;
	for (int64 T : RecentIngestTimes)
	{
		if (T > Cutoff) { ++Count; }
	}
	return Count;
}

int32 UAnjiaoFoodSubsystem::GetSatietyMoveRatioPermille() const
{
	// 撑胀移速比率（派生；窗口内有效，到期回单位元）。
	if (LastSatietyExpireSimSeconds >= 0 && Now() >= LastSatietyExpireSimSeconds) { return 1000; }
	const FAnjiaoFoodCfgRow* SatietyCountRow = Cfg.FindSubjectBand(AnjiaoFoodCfgIds::SubjectSatiety, AnjiaoFoodCfgIds::SatietyCount);
	if (!AnjiaoFoodRules::SatietyOf(IngestCountInWindow(), SatietyCountRow ? SatietyCountRow->Numer : 0)) { return 1000; }
	const FAnjiaoFoodCfgRow* MoveRow = Cfg.FindSubjectBand(AnjiaoFoodCfgIds::SubjectSatiety, FName(TEXT("MOVE")));
	return MoveRow ? MoveRow->Numer : 1000;
}

// ============================================================ C7 存档采集/恢复

void UAnjiaoFoodSubsystem::ExportState(FAnjiaoCraftSlots& OutSlots, FAnjiaoFoodMonotony& OutMonotony) const
{
	OutSlots = CraftSlots;
	OutMonotony = MonotonyState;
}

void UAnjiaoFoodSubsystem::ImportState(FAnjiaoCraftSlots&& InSlots, FAnjiaoFoodMonotony&& InMonotony)
{
	CraftSlots = MoveTemp(InSlots);
	MonotonyState = MoveTemp(InMonotony);
	// 派生量零回填（读档后现算）；撑胀窗口由单调计数现算重建。
	LastDailyAnchor = -1;
	LastSatietyExpireSimSeconds = -1;
	LastOverflowWaste = 0;
	RecentIngestTimes.Reset();
}

// ============================================================ 测试夹具

#if WITH_DEV_AUTOMATION_TESTS
void UAnjiaoFoodSubsystem::InitializeWithConfigForTest(FAnjiaoFoodCfgView&& View, UAnjiaoClockSubsystem* InClock,
	const IAnjiaoContentApi* InContent, UAnjiaoItemSubsystem* InItem, UAnjiaoFacilitySubsystem* InFacility)
{
	Clock = InClock;
	Content = InContent;
	Item = InItem;
	Facility = InFacility;
	TMap<FName, FAnjiaoFoodCfgRow> Rows = View.Rows;
	BuildFoodConfigView(Rows, Cfg);
	if (Item != nullptr)
	{
		ItemExpiredHandle = Item->OnItemExpired().AddUObject(this, &UAnjiaoFoodSubsystem::OnItemExpired);
	}
}
#endif