// Anjiao · 内容管线实现（C2，ARC-DATAPIPELINE D-1~D-6 / ADR-S-0012 / SEQ-BOOT B2~B5）。
// 本文件是八张表（七类业务 + DT_AssetBinding）的唯一加载路径：
//   缺表即断言（D-1，不空表继续）→ RowStruct 同一性 → 字段集断言（B3/GWT-DATA-03）
//   → 行 ID 非空/唯一/键值一致（B4）→ 值拷贝进快照（D-2）→ 跨表缺行报 ⛔OPEN-*（B5）。
// 运行时零写表路径（GWT-DATA-02）：UDataTable* 只在本函数栈内，不出管线；对外只有 const 行指针。
// C3 提取：受检加载模板移入共享头 AnjiaoCheckedTableLoad.h（二十一张表同一套加载纪律，
// 技术配置表归各 owning 批次经同一模板加载）；本文件行为零变化。
#include "Data/AnjiaoContentSubsystem.h"
#include "Data/AnjiaoCheckedTableLoad.h"

using namespace AnjiaoCheckedTableLoad;

void UAnjiaoContentSubsystem::LoadContent()
{
	// SEQ-BOOT I-2：快照启动期一次成型、永不重建；第二次加载即违例。
	checkf(!bLoaded,
		TEXT("[Anjiao] SEQ-BOOT I-2: content snapshot must form exactly once — second LoadContent is a violation (ARC-DATAPIPELINE D-3)."));

	// ---- 字段 manifest（照 63 §2.1~2.7；slots×2 不建字段 ⛔OPEN-0133、exposure_delta 不派生） ----
	const TArray<FName> ItemFields = FieldSet({
		TEXT("RowId"), TEXT("DisplayName"), TEXT("Category"), TEXT("WeightKg"), TEXT("StackMax"),
		TEXT("Rarity"), TEXT("Quality"), TEXT("BaseValueGold"), TEXT("bSpoils"), TEXT("SpoilPeriodDays"),
		TEXT("SourceRowIds"), TEXT("UseRowIds"), TEXT("BaseDura"), TEXT("Tags") });
	const TArray<FName> RecipeFields = FieldSet({
		TEXT("RowId"), TEXT("ProductId"), TEXT("Inputs"), TEXT("FacilityRowId"), TEXT("Drive"),
		TEXT("WorkSeconds"), TEXT("VigorCost"), TEXT("HungerCost"), TEXT("CraftMult"), TEXT("Tier"),
		TEXT("UnlockReqRowId"), TEXT("OutputPerCycle") });
	const TArray<FName> FacilityFields = FieldSet({
		TEXT("RowId"), TEXT("FootprintCells"), TEXT("BuildCost"), TEXT("BuildWorkSeconds"), TEXT("Drive"),
		TEXT("CycleInputs"), TEXT("CycleSeconds"), TEXT("CycleOutputs"), TEXT("WearLayer"), TEXT("FacilityCategory") });
	const TArray<FName> CreatureFields = FieldSet({
		TEXT("RowId"), TEXT("DisplayName"), TEXT("BiomeRowId"), TEXT("Danger"), TEXT("BodySize"),
		TEXT("MaxHp"), TEXT("BaseAc"), TEXT("DamageDice"), TEXT("Hostility"), TEXT("YieldTotalKg"),
		TEXT("Drops"), TEXT("RespawnPeriodDays"), TEXT("Notes") });
	const TArray<FName> SpellFields = FieldSet({
		TEXT("RowId"), TEXT("DisplayName"), TEXT("Level"), TEXT("CastingSeconds"), TEXT("RangeCells"),
		TEXT("DurationSimSeconds"), TEXT("bConcentration"), TEXT("Resolution"), TEXT("DamageExpr"),
		TEXT("DamageType"), TEXT("VigorCost"), TEXT("CooldownSeconds"), TEXT("UpcastNote"),
		TEXT("ClassRowIds"), TEXT("IpStatus"), TEXT("bReleaseFirst") });
	const TArray<FName> FoodFields = FieldSet({
		TEXT("RowId"), TEXT("DisplayName"), TEXT("Tier"), TEXT("HungerRecover"), TEXT("SanityRecover"),
		TEXT("BuffRowId"), TEXT("WeightKg"), TEXT("ShelfLifeDays"), TEXT("bRawRisk"), TEXT("Ingredients"),
		TEXT("FacilityRowId"), TEXT("PriceGold") });
	const TArray<FName> EquipmentFields = FieldSet({
		TEXT("RowId"), TEXT("Slot"), TEXT("AcBonus"), TEXT("DamageDice"), TEXT("PropertyRowIds"),
		TEXT("StrRequirement"), TEXT("bStealthDisadvantage"), TEXT("WeightKg"), TEXT("Rarity"),
		TEXT("BaseDura"), TEXT("bSpoils"), TEXT("SpoilPeriodDays"), TEXT("MaterialTier"),
		TEXT("Cw"), TEXT("Wp"), TEXT("Sc"), TEXT("Obtain") });
	const TArray<FName> BindingFields = FieldSet({
		TEXT("AssetId"), TEXT("RowRef"), TEXT("SlotKind"), TEXT("Placeholder"), TEXT("Final"),
		TEXT("Status"), TEXT("MatInstance"), TEXT("CollisionProfile"), TEXT("SocketHints"), TEXT("Tier"),
		TEXT("SourceKind"), TEXT("SourceNote"), TEXT("Tris"), TEXT("TexSize") });

	// ---- B2~B4：八张表（七类业务 + 资产绑定；十三张技术配置表归 C3+ 各 owning 批次） ----
	LoadTableChecked<FAnjiaoItemRow>(TEXT("/Game/Data/DT_Items.DT_Items"),
		FAnjiaoItemRow::StaticStruct(), ItemFields, &FAnjiaoItemRow::RowId, Snapshot.Items,
		TEXT("Anjiao SEQ-BOOT B4 (C2 content pipeline)"));
	LoadTableChecked<FAnjiaoRecipeRow>(TEXT("/Game/Data/DT_Recipes.DT_Recipes"),
		FAnjiaoRecipeRow::StaticStruct(), RecipeFields, &FAnjiaoRecipeRow::RowId, Snapshot.Recipes,
		TEXT("Anjiao SEQ-BOOT B4 (C2 content pipeline)"));
	LoadTableChecked<FAnjiaoFacilityRow>(TEXT("/Game/Data/DT_Facilities.DT_Facilities"),
		FAnjiaoFacilityRow::StaticStruct(), FacilityFields, &FAnjiaoFacilityRow::RowId, Snapshot.Facilities,
		TEXT("Anjiao SEQ-BOOT B4 (C2 content pipeline)"));
	LoadTableChecked<FAnjiaoCreatureRow>(TEXT("/Game/Data/DT_Creatures.DT_Creatures"),
		FAnjiaoCreatureRow::StaticStruct(), CreatureFields, &FAnjiaoCreatureRow::RowId, Snapshot.Creatures,
		TEXT("Anjiao SEQ-BOOT B4 (C2 content pipeline)"));
	LoadTableChecked<FAnjiaoSpellRow>(TEXT("/Game/Data/DT_Spells.DT_Spells"),
		FAnjiaoSpellRow::StaticStruct(), SpellFields, &FAnjiaoSpellRow::RowId, Snapshot.Spells,
		TEXT("Anjiao SEQ-BOOT B4 (C2 content pipeline)"));
	LoadTableChecked<FAnjiaoFoodRow>(TEXT("/Game/Data/DT_Food.DT_Food"),
		FAnjiaoFoodRow::StaticStruct(), FoodFields, &FAnjiaoFoodRow::RowId, Snapshot.Food,
		TEXT("Anjiao SEQ-BOOT B4 (C2 content pipeline)"));
	LoadTableChecked<FAnjiaoEquipmentRow>(TEXT("/Game/Data/DT_Equipment.DT_Equipment"),
		FAnjiaoEquipmentRow::StaticStruct(), EquipmentFields, &FAnjiaoEquipmentRow::RowId, Snapshot.Equipment,
		TEXT("Anjiao SEQ-BOOT B4 (C2 content pipeline)"));
	LoadTableChecked<FAnjiaoAssetBindingRow>(TEXT("/Game/Data/DT_AssetBinding.DT_AssetBinding"),
		FAnjiaoAssetBindingRow::StaticStruct(), BindingFields, &FAnjiaoAssetBindingRow::AssetId, AssetBindings,
		TEXT("Anjiao SEQ-BOOT B4 (C2 content pipeline)"));

	// ---- B5：跨表引用缺行 → 记 MissingRows 并报 ⛔OPEN-*（不回落默认值）。
	// 只查目标表明确的引用；多表目标（source_refs/use_refs/unlock_req）与未加载表
	// （biome/buff/class/property）留接缝，归各自 owning 批次，本批不猜目标。
	auto ReportMissing = [this](FName Ref, FName SourceRow, const TCHAR* Context)
	{
		Snapshot.MissingRows.AddUnique(Ref);
		UE_LOG(LogTemp, Warning,
			TEXT("[Anjiao] SEQ-BOOT B5: %s references missing row '%s' (source '%s') — ⛔OPEN-0008 ")
			TEXT("(content-import batch); no default fallback (ADR-S-0012 D-1)."),
			Context, *Ref.ToString(), *SourceRow.ToString());
	};
	auto CheckItemRef = [&](FName Ref, FName SourceRow, const TCHAR* Context)
	{
		if (!Ref.IsNone() && !Snapshot.Items.Contains(Ref))
		{
			ReportMissing(Ref, SourceRow, Context);
		}
	};
	auto CheckFacilityRef = [&](FName Ref, FName SourceRow, const TCHAR* Context)
	{
		if (!Ref.IsNone() && !Snapshot.Facilities.Contains(Ref))
		{
			ReportMissing(Ref, SourceRow, Context);
		}
	};
	for (const TPair<FName, FAnjiaoRecipeRow>& P : Snapshot.Recipes)
	{
		const FAnjiaoRecipeRow& R = P.Value;
		CheckItemRef(R.ProductId, R.RowId, TEXT("recipe.product_item_id"));
		CheckFacilityRef(R.FacilityRowId, R.RowId, TEXT("recipe.facility_id"));
		for (const FAnjiaoItemAmount& A : R.Inputs)
		{
			CheckItemRef(A.ItemRowId, R.RowId, TEXT("recipe.inputs[]"));
		}
	}
	for (const TPair<FName, FAnjiaoFacilityRow>& P : Snapshot.Facilities)
	{
		const FAnjiaoFacilityRow& R = P.Value;
		for (const FAnjiaoItemAmount& A : R.BuildCost)
		{
			CheckItemRef(A.ItemRowId, R.RowId, TEXT("facility.build_cost[]"));
		}
		for (const FAnjiaoItemAmount& A : R.CycleInputs)
		{
			CheckItemRef(A.ItemRowId, R.RowId, TEXT("facility.inputs[]"));
		}
		for (const FAnjiaoItemAmount& A : R.CycleOutputs)
		{
			CheckItemRef(A.ItemRowId, R.RowId, TEXT("facility.outputs[]"));
		}
	}
	for (const TPair<FName, FAnjiaoCreatureRow>& P : Snapshot.Creatures)
	{
		const FAnjiaoCreatureRow& R = P.Value;
		for (const FAnjiaoDropEntry& D : R.Drops)
		{
			CheckItemRef(D.ItemRowId, R.RowId, TEXT("creature.drops[]"));
		}
	}
	for (const TPair<FName, FAnjiaoFoodRow>& P : Snapshot.Food)
	{
		const FAnjiaoFoodRow& R = P.Value;
		CheckFacilityRef(R.FacilityRowId, R.RowId, TEXT("food.facility_id"));
		for (const FAnjiaoItemAmount& A : R.Ingredients)
		{
			CheckItemRef(A.ItemRowId, R.RowId, TEXT("food.ingredients[]"));
		}
	}

	// ---- 绑定表闭合：同一 RowRef + SlotKind 只准一行（64 §2 / GWT-ABIND-05，重复即断言） ----
	TMap<FName, uint32> SlotMaskByRowRef;
	for (const TPair<FName, FAnjiaoAssetBindingRow>& P : AssetBindings)
	{
		const FAnjiaoAssetBindingRow& B = P.Value;
		const uint32 Bit = 1u << static_cast<uint32>(B.SlotKind);
		uint32& Mask = SlotMaskByRowRef.FindOrAdd(B.RowRef);
		checkf((Mask & Bit) == 0,
			TEXT("[Anjiao] GWT-ABIND-05: duplicate binding for RowRef '%s' slot %d (AssetId '%s') — import must fail (需求层 R1)."),
			*B.RowRef.ToString(), static_cast<int32>(B.SlotKind), *B.AssetId.ToString());
		Mask |= Bit;
	}

	bLoaded = true;
	UE_LOG(LogTemp, Log,
		TEXT("[Anjiao] Content snapshot formed (SEQ-BOOT B2~B5): Items=%d Recipes=%d Facilities=%d ")
		TEXT("Creatures=%d Spells=%d Food=%d Equipment=%d AssetBinding=%d MissingRows=%d. ")
		TEXT("C2 = shape-only pipeline; row values ⛔OPEN-0008 belong to content-import batch."),
		Snapshot.Items.Num(), Snapshot.Recipes.Num(), Snapshot.Facilities.Num(),
		Snapshot.Creatures.Num(), Snapshot.Spells.Num(), Snapshot.Food.Num(),
		Snapshot.Equipment.Num(), AssetBindings.Num(), Snapshot.MissingRows.Num());
}

// ---- IAnjiaoContentApi：只读访问；未命中记 MissingRows（63 §2.9"快照自身"写），不猜值 ----

const FAnjiaoItemRow* UAnjiaoContentSubsystem::FindItemRow(FName RowId) const
{
	const FAnjiaoItemRow* Row = Snapshot.Items.Find(RowId);
	if (!Row)
	{
		Snapshot.MissingRows.AddUnique(RowId);
	}
	return Row;
}

const FAnjiaoRecipeRow* UAnjiaoContentSubsystem::FindRecipeRow(FName RowId) const
{
	const FAnjiaoRecipeRow* Row = Snapshot.Recipes.Find(RowId);
	if (!Row)
	{
		Snapshot.MissingRows.AddUnique(RowId);
	}
	return Row;
}

const FAnjiaoFacilityRow* UAnjiaoContentSubsystem::FindFacilityRow(FName RowId) const
{
	const FAnjiaoFacilityRow* Row = Snapshot.Facilities.Find(RowId);
	if (!Row)
	{
		Snapshot.MissingRows.AddUnique(RowId);
	}
	return Row;
}

const FAnjiaoCreatureRow* UAnjiaoContentSubsystem::FindCreatureRow(FName RowId) const
{
	const FAnjiaoCreatureRow* Row = Snapshot.Creatures.Find(RowId);
	if (!Row)
	{
		Snapshot.MissingRows.AddUnique(RowId);
	}
	return Row;
}

const FAnjiaoSpellRow* UAnjiaoContentSubsystem::FindSpellRow(FName RowId) const
{
	const FAnjiaoSpellRow* Row = Snapshot.Spells.Find(RowId);
	if (!Row)
	{
		Snapshot.MissingRows.AddUnique(RowId);
	}
	return Row;
}

const FAnjiaoFoodRow* UAnjiaoContentSubsystem::FindFoodRow(FName RowId) const
{
	const FAnjiaoFoodRow* Row = Snapshot.Food.Find(RowId);
	if (!Row)
	{
		Snapshot.MissingRows.AddUnique(RowId);
	}
	return Row;
}

const FAnjiaoEquipmentRow* UAnjiaoContentSubsystem::FindEquipmentRow(FName RowId) const
{
	const FAnjiaoEquipmentRow* Row = Snapshot.Equipment.Find(RowId);
	if (!Row)
	{
		Snapshot.MissingRows.AddUnique(RowId);
	}
	return Row;
}

const FAnjiaoAssetBindingRow* UAnjiaoContentSubsystem::FindAssetBinding(FName AssetId) const
{
	const FAnjiaoAssetBindingRow* Row = AssetBindings.Find(AssetId);
	if (!Row)
	{
		Snapshot.MissingRows.AddUnique(AssetId);
	}
	return Row;
}

const TArray<FName>& UAnjiaoContentSubsystem::GetMissingRows() const
{
	return Snapshot.MissingRows;
}