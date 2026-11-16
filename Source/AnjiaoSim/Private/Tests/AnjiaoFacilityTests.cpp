// Anjiao · C9 MOD-BLD 自动化判据（GWT-BLD-01~10 + GWT-CRAFT-01~08 运行时半；静态半在 Scripts/bld_check.py）。
// 夹具手法同 C6/C7：transient Outer 直构、免构造 Actor、[测试值] 配置、FCheckScope 捕获断言、每夹具独立时钟。
// 纪律：夹具值标 [测试值]，不冒充生产口径（⛔ 值仍待内容导入批次）。
#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Algo/Sort.h"
#include "Misc/AutomationTest.h"
#include "Tests/CheckScope.h"
#include "Facility/AnjiaoFacilitySubsystem.h"
#include "Facility/AnjiaoFacilityCfgView.h"
#include "Food/AnjiaoFoodSubsystem.h"
#include "Food/AnjiaoFoodCfgView.h"
#include "Item/AnjiaoItemSubsystem.h"
#include "Item/AnjiaoItemCfgView.h"
#include "Services/AnjiaoFacilityRules.h"
#include "Data/AnjiaoContentRows.h"
#include "Data/AnjiaoContentSnapshot.h"
#include "World/AnjiaoClockSubsystem.h"
#include "Character/AnjiaoCharacterComponent.h"
#include "Character/AnjiaoPressureCfgView.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	constexpr auto Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	// ---- [测试值] 内容快照夹具 ----
	struct FAnjiaoFacilityTestContent : public IAnjiaoContentApi
	{
		FAnjiaoContentSnapshot Snap;
		virtual const FAnjiaoItemRow* FindItemRow(FName RowId) const override { return Snap.Items.Find(RowId); }
		virtual const FAnjiaoRecipeRow* FindRecipeRow(FName RowId) const override { return Snap.Recipes.Find(RowId); }
		virtual const FAnjiaoFacilityRow* FindFacilityRow(FName RowId) const override { return Snap.Facilities.Find(RowId); }
		virtual const FAnjiaoCreatureRow* FindCreatureRow(FName RowId) const override { return Snap.Creatures.Find(RowId); }
		virtual const FAnjiaoSpellRow* FindSpellRow(FName RowId) const override { return Snap.Spells.Find(RowId); }
		virtual const FAnjiaoFoodRow* FindFoodRow(FName RowId) const override { return Snap.Food.Find(RowId); }
		virtual const FAnjiaoEquipmentRow* FindEquipmentRow(FName RowId) const override { return Snap.Equipment.Find(RowId); }
		virtual const FAnjiaoAssetBindingRow* FindAssetBinding(FName AssetId) const override { return nullptr; }
		virtual const TArray<FName>& GetMissingRows() const override { return Snap.MissingRows; }
	};

	void PutItemRow(FAnjiaoFacilityTestContent& C, FName Id, EAnjiaoItemCategory Cat, int32 StackMax = 0, bool bSpoils = false, int32 SpoilDays = 0)
	{
		FAnjiaoItemRow R;
		R.RowId = Id; R.Category = Cat; R.WeightKg = 1.0; R.BaseDura = 0; R.StackMax = StackMax;
		R.Quality = EAnjiaoQuality::NORMAL; R.bSpoils = bSpoils; R.SpoilPeriodDays = SpoilDays;
		C.Snap.Items.Add(Id, R);
	}

	// ---- [测试值] 设施配置夹具 ----
	void PutFacCfg(FAnjiaoFacilityCfgView& V, FName Id, EAnjiaoCfgKind Kind, FName Subject, int32 Numer, int32 Denum,
		int32 Lower = 0, int32 Upper = 0, int32 Seconds = 0, bool Flag = false, FName Band = NAME_None,
		EAnjiaoWearTrigger Trigger = EAnjiaoWearTrigger::PER_PERIOD_DAY, TArray<FName> Refs = {})
	{
		FAnjiaoFacilityCfgRow R;
		R.Id = Id; R.Kind = Kind; R.Subject = Subject; R.Numer = Numer; R.Denum = Denum;
		R.Lower = Lower; R.Upper = Upper; R.Seconds = Seconds; R.Flag = Flag; R.Band = Band;
		R.WearTrigger = Trigger; R.RefRowIds = Refs; R.SourceRef = TEXT("[测试值]");
		V.Rows.Add(Id, R);
	}

	FAnjiaoFacilityCfgView MakeFacilityCfg()
	{
		using namespace AnjiaoFacilityCfgIds;
		FAnjiaoFacilityCfgView V;
		const FName BUILD = SubjectBuild, DEM = SubjectDemolish, PROD = SubjectProduction, WEAR = SubjectWearL3;
		// BUILD 行（Band=设施行 ID；Seconds=工时，Lower=体力，Upper=饥饿，Denum=降速千分比，Flag=可分段）。
		PutFacCfg(V, FName(TEXT("FAC-BUILD-KILN")), EAnjiaoCfgKind::PERIOD, BUILD, 0, 2000, 5, 3, 60, true, FName(TEXT("FAC-KILN")));
		PutFacCfg(V, FName(TEXT("FAC-BUILD-POT")), EAnjiaoCfgKind::PERIOD, BUILD, 0, 2000, 5, 3, 30, true, FName(TEXT("FAC-POT")));
		// DEMOLISH 三模式（Numer=退料千分比，Seconds=工时，Lower=体力）。
		PutFacCfg(V, FName(TEXT("FAC-DEM-DEMOLISH")), EAnjiaoCfgKind::MULT, DEM, 500, 1000, 2, 0, 20, false, DemolishModeDemolish);
		PutFacCfg(V, FName(TEXT("FAC-DEM-CLEAR")), EAnjiaoCfgKind::MULT, DEM, 250, 1000, 2, 0, 15, false, DemolishModeClearRubble);
		PutFacCfg(V, FName(TEXT("FAC-DEM-DOWN")), EAnjiaoCfgKind::MULT, DEM, 300, 1000, 1, 0, 10, false, DemolishModeDowngrade);
		// PRODUCTION 行（Band=设施行 ID；Numer=并行槽数，Lower=每日税量）。
		PutFacCfg(V, FName(TEXT("FAC-PROD-KILN")), EAnjiaoCfgKind::CAP, PROD, 2, 1, 1, 0, 0, false, FName(TEXT("FAC-KILN")));
		PutFacCfg(V, FName(TEXT("FAC-PROD-POT")), EAnjiaoCfgKind::CAP, PROD, 1, 1, 1, 0, 0, false, FName(TEXT("FAC-POT")));
		// WEAR-L3 维度行（RefRowIds 含设施行 ID；Numer=每步量，Upper=满值，Lower=下限，Flag=停产档）。
		PutFacCfg(V, FName(TEXT("FAC-WEAR-L3-KILN-WALL")), EAnjiaoCfgKind::BAND_EDGE, WEAR, 10, 1, 0, 100, 0, false, FName(TEXT("GOOD")),
			EAnjiaoWearTrigger::PER_OUTPUT, { FName(TEXT("FAC-KILN")) });
		// 停产档行是档边界定义（WearBandOf 查它），不作为维度初始化（RefRowIds 空 ⇒ InitWearDimensions 跳过）。
		PutFacCfg(V, FName(TEXT("FAC-WEAR-L3-KILN-HALT")), EAnjiaoCfgKind::BAND_EDGE, WEAR, 0, 1, 0, 0, 0, true, FName(TEXT("HALTED")),
			EAnjiaoWearTrigger::PER_OUTPUT, {});
		// 扣料族序行（RefRowIds = 容器族序）。
		PutFacCfg(V, StorageOrderDefault, EAnjiaoCfgKind::CAP, SubjectStorageOrder, 0, 1, 0, 0, 0, false, NAME_None,
			EAnjiaoWearTrigger::PER_PERIOD_DAY, { FName(TEXT("BACKPACK")), FName(TEXT("BAG-MAIN")) });
		// ASSESS 双因子边界（值 ⛔OPEN-0008，结构在位）。
		PutFacCfg(V, FName(TEXT("FAC-ASSESS-CELL")), EAnjiaoCfgKind::BAND_EDGE, SubjectAssess, 0, 1, 0, 100, 0, false, AssessCellFactor);
		// 三组 ⛔ 空列（SLOWDOWN/MEDICAL/RECOVERY）不填值（GWT-BLD-07 触发式断言）。
		V.bReady = true;
		return V;
	}

	// ---- [测试值] 物品配置夹具（最小可启动集，复用 C7 行集） ----
	FAnjiaoItemCfgView MakeFacilityItemCfg()
	{
		FAnjiaoItemCfgView V;
		auto Put = [&V](FName Id, EAnjiaoCfgKind K, FName Subject, int32 Numer, int32 Denum, int32 Lower = 0, int32 Upper = 0, int32 Seconds = 0, bool Flag = false, FName Band = NAME_None)
		{
			FAnjiaoItemCfgRow R;
			R.Id = Id; R.Kind = K; R.Subject = Subject; R.Numer = Numer; R.Denum = Denum;
			R.Lower = Lower; R.Upper = Upper; R.Seconds = Seconds; R.Flag = Flag; R.Band = Band;
			R.SourceRef = TEXT("[测试值]");
			V.Rows.Add(Id, R);
		};
		const FName ENC = FName(TEXT("ENC")), DB = FName(TEXT("DURA-BAND"));
		Put(AnjiaoItemCfgIds::BandEncNormal, EAnjiaoCfgKind::BAND_EDGE, ENC, 0, 1, 0, 74, 0, false, FName(TEXT("NORMAL")));
		Put(AnjiaoItemCfgIds::BandEncOverloaded, EAnjiaoCfgKind::BAND_EDGE, ENC, 0, 1, 75, 112, 0, false, FName(TEXT("OVERLOADED")));
		Put(AnjiaoItemCfgIds::BandEncImmobile, EAnjiaoCfgKind::BAND_EDGE, ENC, 0, 1, 113, 1000, 0, false, FName(TEXT("IMMOBILE")));
		Put(AnjiaoItemCfgIds::BandDuraGood, EAnjiaoCfgKind::BAND_EDGE, DB, 0, 1, 70, 100, 0, false, FName(TEXT("GOOD")));
		Put(AnjiaoItemCfgIds::BandDuraWorn, EAnjiaoCfgKind::BAND_EDGE, DB, 0, 1, 40, 69, 0, false, FName(TEXT("WORN")));
		Put(AnjiaoItemCfgIds::BandDuraDamaged, EAnjiaoCfgKind::BAND_EDGE, DB, 0, 1, 15, 39, 0, false, FName(TEXT("DAMAGED")));
		Put(AnjiaoItemCfgIds::BandDuraFailing, EAnjiaoCfgKind::BAND_EDGE, DB, 0, 1, 1, 14, 0, false, FName(TEXT("FAILING")));
		Put(AnjiaoItemCfgIds::BandDuraBroken, EAnjiaoCfgKind::BAND_EDGE, DB, 0, 1, 0, 0, 0, false, FName(TEXT("BROKEN")));
		Put(AnjiaoItemCfgIds::StackUseQuality, EAnjiaoCfgKind::FLAG, FName(TEXT("STACK")), 1, 1, 0, 0, 0, true);
		Put(AnjiaoItemCfgIds::StackUseDura, EAnjiaoCfgKind::FLAG, FName(TEXT("STACK")), 1, 1, 0, 0, 0, true);
		const FName MAT = AnjiaoItemCfgIds::SubjectMaterialDura, QUAL = AnjiaoItemCfgIds::SubjectQualityDura;
		Put(FName(TEXT("ITM-MAT-M0")), EAnjiaoCfgKind::MULT, MAT, 800, 1000, 0, 0, 0, false, FName(TEXT("M0")));
		Put(FName(TEXT("ITM-MAT-M1")), EAnjiaoCfgKind::MULT, MAT, 1000, 1000, 0, 0, 0, false, FName(TEXT("M1")));
		Put(FName(TEXT("ITM-QUAL-NORMAL")), EAnjiaoCfgKind::MULT, QUAL, 1000, 1000, 0, 0, 0, false, FName(TEXT("NORMAL")));
		Put(AnjiaoItemCfgIds::RepairDecayEvery, EAnjiaoCfgKind::CAP, FName(TEXT("REPAIR")), 3, 1);
		Put(AnjiaoItemCfgIds::RepairDecayAmount, EAnjiaoCfgKind::CAP, FName(TEXT("REPAIR")), 1, 1);
		Put(AnjiaoItemCfgIds::WearUnmaintained, EAnjiaoCfgKind::RATE, FName(TEXT("WEAR")), 1, 1);
		V.bReady = true;
		return V;
	}

	FAnjiaoCalendarView MakeFacilityTestCalendar()
	{
		FAnjiaoCalendarView View;
		View.Phases.Add({ EAnjiaoDayPhase::DAY, 6, 21 });
		View.Phases.Add({ EAnjiaoDayPhase::NIGHT, 21, 6 });
		View.AnchorHour = 6; View.AnchorMinute = 0;
		View.Seasons.Add({ EAnjiaoSeason::GROWING, 8 });
		View.Seasons.Add({ EAnjiaoSeason::BARREN, 8 });
		View.CellsPerEdge = 8;
		return View;
	}

	// ---- 设施测试夹具：独立时钟 + 物品 + 设施 + 食物 ----
	struct FAnjiaoFacilityFixture
	{
		TStrongObjectPtr<UGameInstance> Host;
		TStrongObjectPtr<UAnjiaoClockSubsystem> Clock;
		TStrongObjectPtr<UWorld> World;
		TStrongObjectPtr<UAnjiaoItemSubsystem> Item;
		TStrongObjectPtr<UAnjiaoFacilitySubsystem> Facility;
		TStrongObjectPtr<UAnjiaoFoodSubsystem> Food;
		TStrongObjectPtr<UAnjiaoCharacterComponent> Char;
		FAnjiaoFacilityTestContent Content;

		void Setup()
		{
			Host.Reset(NewObject<UGameInstance>(GetTransientPackage()));
			Clock.Reset(NewObject<UAnjiaoClockSubsystem>(Host.Get()));
			Clock->InitializeWithCalendarForTest(MakeFacilityTestCalendar());
			World.Reset(NewObject<UWorld>(GetTransientPackage()));
			Item.Reset(NewObject<UAnjiaoItemSubsystem>(World.Get()));
			Facility.Reset(NewObject<UAnjiaoFacilitySubsystem>(World.Get()));
			Food.Reset(NewObject<UAnjiaoFoodSubsystem>(World.Get()));

			// 内容夹具：设施（窑/锅）+ 材料 + 燃料 + 食物 + 配方。
			FAnjiaoFacilityRow Kiln;
			Kiln.RowId = FName(TEXT("FAC-KILN")); Kiln.FootprintCells = FIntPoint(2, 2);
			Kiln.BuildWorkSeconds = 60; Kiln.Drive = EAnjiaoDrive::FUEL; Kiln.CycleSeconds = 30;
			Kiln.FacilityCategory = EAnjiaoFacilityCategory::PRODUCTION; Kiln.WearLayer = EAnjiaoDuraLayer::L3_DECAY;
			FAnjiaoItemAmount KilnCost; KilnCost.ItemRowId = FName(TEXT("MAT-CLAY")); KilnCost.Count = 2;
			Kiln.BuildCost.Add(KilnCost);
			FAnjiaoItemAmount KilnOut; KilnOut.ItemRowId = FName(TEXT("MAT-BRICK")); KilnOut.Count = 1;
			Kiln.CycleOutputs.Add(KilnOut);
			Content.Snap.Facilities.Add(Kiln.RowId, Kiln);

			FAnjiaoFacilityRow Pot;
			Pot.RowId = FName(TEXT("FAC-POT")); Pot.FootprintCells = FIntPoint(1, 1);
			Pot.BuildWorkSeconds = 30; Pot.Drive = EAnjiaoDrive::FUEL; Pot.CycleSeconds = 20;
			Pot.FacilityCategory = EAnjiaoFacilityCategory::WORKBENCH;
			FAnjiaoItemAmount PotCost; PotCost.ItemRowId = FName(TEXT("MAT-CLAY")); PotCost.Count = 1;
			Pot.BuildCost.Add(PotCost);
			Content.Snap.Facilities.Add(Pot.RowId, Pot);

			PutItemRow(Content, FName(TEXT("MAT-CLAY")), EAnjiaoItemCategory::RAW_MATERIAL, 99);
			PutItemRow(Content, FName(TEXT("MAT-BRICK")), EAnjiaoItemCategory::RAW_MATERIAL, 99);
			PutItemRow(Content, FName(TEXT("FUEL-WOOD")), EAnjiaoItemCategory::RAW_MATERIAL, 99);
			PutItemRow(Content, FName(TEXT("FOOD-BERRY")), EAnjiaoItemCategory::FOOD, 99, true, 3);
			PutItemRow(Content, FName(TEXT("FOOD-STEW")), EAnjiaoItemCategory::FOOD, 99, true, 2);

			FAnjiaoFoodRow Berry;
			Berry.RowId = FName(TEXT("FOOD-BERRY")); Berry.HungerRecover = 10; Berry.SanityRecover = 1;
			Berry.ShelfLifeDays = 3; Berry.Tier = EAnjiaoCraftTier::RAW; Berry.bRawRisk = true;
			Content.Snap.Food.Add(Berry.RowId, Berry);
			FAnjiaoFoodRow Stew;
			Stew.RowId = FName(TEXT("FOOD-STEW")); Stew.HungerRecover = 30; Stew.SanityRecover = 3;
			Stew.ShelfLifeDays = 2; Stew.Tier = EAnjiaoCraftTier::SIMPLE;
			Content.Snap.Food.Add(Stew.RowId, Stew);

			// 生产配方（窑产砖）：材料 MAT-CLAY×1，工时 30。
			FAnjiaoRecipeRow BrickRecipe;
			BrickRecipe.RowId = FName(TEXT("REC-BRICK")); BrickRecipe.ProductId = FName(TEXT("MAT-BRICK"));
			BrickRecipe.FacilityRowId = FName(TEXT("FAC-KILN")); BrickRecipe.WorkSeconds = 30;
			BrickRecipe.OutputPerCycle = 1;
			FAnjiaoItemAmount BrickIn; BrickIn.ItemRowId = FName(TEXT("MAT-CLAY")); BrickIn.Count = 1;
			BrickRecipe.Inputs.Add(BrickIn);
			Content.Snap.Recipes.Add(BrickRecipe.RowId, BrickRecipe);

			// 料理配方（锅炖菜）：材料 FOOD-BERRY×2，工时 20。
			FAnjiaoRecipeRow StewRecipe;
			StewRecipe.RowId = FName(TEXT("REC-STEW")); StewRecipe.ProductId = FName(TEXT("FOOD-STEW"));
			StewRecipe.FacilityRowId = FName(TEXT("FAC-POT")); StewRecipe.WorkSeconds = 20;
			StewRecipe.OutputPerCycle = 1;
			FAnjiaoItemAmount StewIn; StewIn.ItemRowId = FName(TEXT("FOOD-BERRY")); StewIn.Count = 2;
			StewRecipe.Inputs.Add(StewIn);
			Content.Snap.Recipes.Add(StewRecipe.RowId, StewRecipe);

			Item->InitializeWithConfigForTest(MakeFacilityItemCfg(), Clock.Get(), &Content);
			Item->SetSimSecondsResolver([this]() -> int64 { return Clock->GetSimSeconds(); });

			// 角色（免构造 Actor）：体力非零供开工前置。
			Char.Reset(NewObject<UAnjiaoCharacterComponent>(GetTransientPackage()));
			FAnjiaoPressureCfgView PCfg;
			auto PutP = [&PCfg](FName Id, EAnjiaoPressureId P, EAnjiaoCfgKind K, int32 Lower, int32 Upper, int32 Numer, int32 Denum, EAnjiaoPressureBand Band = EAnjiaoPressureBand::HUNGER_SATED)
			{
				FAnjiaoPressureCfgRow R;
				R.Id = Id; R.Pressure = P; R.Kind = K; R.Lower = Lower; R.Upper = Upper; R.Numer = Numer; R.Denum = Denum;
				R.Band = Band; R.RoundingMode = EAnjiaoRoundingMode::ACCUMULATE; R.SourceRef = TEXT("[测试值]");
				PCfg.Rows.Add(Id, R);
				if (K == EAnjiaoCfgKind::BAND_EDGE) { PCfg.BandRows.FindOrAdd(P).Add(R); }
			};
			using namespace AnjiaoPressureCfgIds;
			const EAnjiaoPressureId H = EAnjiaoPressureId::HUNGER, Vi = EAnjiaoPressureId::VIGOR, S = EAnjiaoPressureId::SANITY;
			PutP(BandHungerSated, H, EAnjiaoCfgKind::BAND_EDGE, 0, 1000, 0, 1);
			PutP(BandVigorReady, Vi, EAnjiaoCfgKind::BAND_EDGE, 0, 1000, 0, 1, EAnjiaoPressureBand::VIGOR_READY);
			PutP(BandSanityStable, S, EAnjiaoCfgKind::BAND_EDGE, 0, 1000, 0, 1, EAnjiaoPressureBand::SANITY_STABLE);
			PutP(PeriodVigorRegen, Vi, EAnjiaoCfgKind::PERIOD, 0, 0, 10, 1);
			PutP(PeriodHungerHp, H, EAnjiaoCfgKind::PERIOD, 0, 0, 10, 1);
			PutP(PeriodSanityDark, S, EAnjiaoCfgKind::PERIOD, 0, 0, 10, 1);
			PutP(RateVigorRegen, Vi, EAnjiaoCfgKind::RATE, 0, 0, 1, 1, EAnjiaoPressureBand::VIGOR_READY);
			PutP(CapHungerBase, H, EAnjiaoCfgKind::CAP, 0, 0, 100, 1);
			PutP(CapVigorBase, Vi, EAnjiaoCfgKind::CAP, 0, 0, 100, 1);
			PutP(CapSanityBase, S, EAnjiaoCfgKind::CAP, 0, 0, 100, 1);
			PutP(MultCapPerMod, H, EAnjiaoCfgKind::MULT, 0, 0, 5, 1);
			PutP(CapCarryPerStr, H, EAnjiaoCfgKind::CAP, 0, 0, 15, 2);
			PutP(MultCarryStop, H, EAnjiaoCfgKind::MULT, 0, 0, 3, 2);
			PutP(CapHungerMetaBase, H, EAnjiaoCfgKind::CAP, 0, 0, 40, 1);
			PutP(MultHungerMetaPerMod, H, EAnjiaoCfgKind::MULT, 0, 0, 2, 1);
			PutP(CapHungerDaily, H, EAnjiaoCfgKind::CAP, 0, 0, 80, 1);
			PutP(CapSanityDaily, S, EAnjiaoCfgKind::CAP, 0, 0, 20, 1);
			PutP(CapHungerHpAmt, H, EAnjiaoCfgKind::CAP, 0, 0, 5, 1);
			PutP(MultVigorDoubled, Vi, EAnjiaoCfgKind::MULT, 0, 0, 2, 1);
			PutP(MultVigorHalved, Vi, EAnjiaoCfgKind::MULT, 0, 0, 1, 2);
			for (TPair<EAnjiaoPressureId, TArray<FAnjiaoPressureCfgRow>>& Pair : PCfg.BandRows)
			{
				Pair.Value.Sort([](const FAnjiaoPressureCfgRow& A, const FAnjiaoPressureCfgRow& B) { return A.Lower < B.Lower; });
			}
			PCfg.bReady = true;
			FAnjiaoCharacterAttributes Attr;
			Attr.BaseScores.Add(EAnjiaoAbility::STR, 10);
			Attr.BaseScores.Add(EAnjiaoAbility::DEX, 12);
			Attr.BaseScores.Add(EAnjiaoAbility::CON, 14);
			Attr.BaseScores.Add(EAnjiaoAbility::INT, 13);
			Attr.BaseScores.Add(EAnjiaoAbility::WIS, 10);
			Attr.BaseScores.Add(EAnjiaoAbility::CHA, 8);
			FAnjiaoPressures Press;
			Press.CurrentValues.Add(EAnjiaoPressureId::HUNGER, 100);
			Press.CurrentValues.Add(EAnjiaoPressureId::VIGOR, 50);
			Press.CurrentValues.Add(EAnjiaoPressureId::SANITY, 100);
			Char->InitializeForTest(MoveTemp(PCfg), MoveTemp(Attr), MoveTemp(Press));
			Item->RegisterCharacter(Char.Get());

			Facility->SetCharacterApi(Char.Get());
			Facility->InitializeWithConfigForTest(MakeFacilityCfg(), Clock.Get(), &Content, Item.Get());
			Food->SetCharacterApi(Char.Get());
			Food->InitializeWithConfigForTest(MakeFoodCfgForFacility(), Clock.Get(), &Content, Item.Get(), Facility.Get());
		}

		// 食物配置夹具（设施测试共用；最小可启动集）。
		static FAnjiaoFoodCfgView MakeFoodCfgForFacility()
		{
			using namespace AnjiaoFoodCfgIds;
			FAnjiaoFoodCfgView V;
			auto Put = [&V](FName Id, EAnjiaoCfgKind K, FName Subject, int32 Numer, int32 Denum, int32 Lower = 0, int32 Upper = 0, int32 Seconds = 0, bool Flag = false, FName Band = NAME_None)
			{
				FAnjiaoFoodCfgRow R;
				R.Id = Id; R.Kind = K; R.Subject = Subject; R.Numer = Numer; R.Denum = Denum;
				R.Lower = Lower; R.Upper = Upper; R.Seconds = Seconds; R.Flag = Flag; R.Band = Band;
				R.SourceRef = TEXT("[测试值]");
				V.Rows.Add(Id, R);
			};
			// SPOIL-BAND 三层（剩余比例千分比区间）。
			Put(FName(TEXT("FOOD-BAND-SPOIL-ROTTEN")), EAnjiaoCfgKind::BAND_EDGE, SubjectSpoilBand, 0, 1, -1000, 0, 0, false, SpoilBandRotten);
			Put(FName(TEXT("FOOD-BAND-SPOIL-NEAR")), EAnjiaoCfgKind::BAND_EDGE, SubjectSpoilBand, 500, 1, 1, 300, 0, false, SpoilBandNearExpiry);
			Put(FName(TEXT("FOOD-BAND-SPOIL-FRESH")), EAnjiaoCfgKind::BAND_EDGE, SubjectSpoilBand, 0, 1, 301, 1000, 0, false, SpoilBandFresh);
			// METAB 四参数（↑ INT-HUNGER-RATE [测试值]）。
			Put(FName(TEXT("FOOD-METAB-BASE")), EAnjiaoCfgKind::CAP, SubjectMetab, 40, 1, 0, 0, 0, false, MetabBase);
			Put(FName(TEXT("FOOD-METAB-DAY")), EAnjiaoCfgKind::MULT, SubjectMetab, 600, 1000, 0, 0, 0, false, MetabDayShare);
			Put(FName(TEXT("FOOD-METAB-LONG")), EAnjiaoCfgKind::MULT, SubjectMetab, 500, 1000, 0, 0, 0, false, MetabLongRest);
			Put(FName(TEXT("FOOD-METAB-CAP")), EAnjiaoCfgKind::CAP, SubjectMetab, 80, 1, 0, 0, 0, false, MetabCap);
			V.bReady = true;
			return V;
		}

		int64 Acquire(FName RowId, int32 Qty = 1)
		{
			return Item->AcquireItem(RowId, Qty, EAnjiaoQuality::NORMAL, FName(TEXT("BACKPACK")));
		}

		// 建一件窑并落成（补燃料使其 OPERATIONAL）。
		int64 BuildOperationalKiln()
		{
			Acquire(FName(TEXT("MAT-CLAY")), 10);
			Acquire(FName(TEXT("FUEL-WOOD")), 10);
			FAnjiaoBuildQuote Quote = Facility->BeginBuild(FName(TEXT("FAC-KILN")), EAnjiaoFacilityTier::T0, FAnjiaoCellKey());
			if (!Quote.bValid) { return 0; }
			const int64 Id = Facility->GetInstances().Instances.Last().FacilityInstanceId;
			// 快进到落成（EXP-BUILD 回调）。
			Clock->AdvanceBySimSeconds(61);
			// 补燃料（FeedFuel）。
			int64 FuelId = 0;
			for (const FAnjiaoItemEntry& E : Item->GetInstances().Instances)
			{
				if (E.RowId == FName(TEXT("FUEL-WOOD"))) { FuelId = E.InstanceId; break; }
			}
			Facility->FeedFuel(Id, FuelId, 5);
			return Id;
		}
	};
}

// ============================================================ GWT-BLD-04：损耗层 L3 唯一 writer（运行时半）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoBldWearWriterTest, "Anjiao.Facility.GWT-BLD-04.WearWriter", Flags)
bool FAnjiaoBldWearWriterTest::RunTest(const FString& Parameters)
{
	FAnjiaoFacilityFixture F;
	F.Setup();
	const int64 Id = F.BuildOperationalKiln();
	TestTrue(TEXT("窑建成"), Id != 0);

	// 推进 PER_OUTPUT 维度（经 API-BLD-014；唯一 writer）。
	const FAnjiaoFacilityReadout Before = F.Facility->GetFacilityReadout(Id);
	F.Facility->SettleWear(Id, FName(TEXT("FAC-WEAR-L3-KILN-WALL")), EAnjiaoWearTrigger::PER_OUTPUT);
	const FAnjiaoFacilityReadout After = F.Facility->GetFacilityReadout(Id);

	// 当前值递减（每步量 10）、次数 +1。
	bool bFound = false;
	for (const FAnjiaoFacilityWearReadout& W : After.WearDimensions)
	{
		if (W.DimensionRowId == FName(TEXT("FAC-WEAR-L3-KILN-WALL")))
		{
			bFound = true;
			TestEqual(TEXT("L3 当前值递减"), W.CurrentValue, 90);
			TestEqual(TEXT("L3 次数进位"), W.CycleCount, 1);
		}
	}
	TestTrue(TEXT("L3 维度存在"), bFound);
	return true;
}

// ============================================================ GWT-BLD-09：扣料原子 + S3 幂等（运行时半）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoBldAtomicDeductTest, "Anjiao.Facility.GWT-BLD-09.AtomicDeduct", Flags)
bool FAnjiaoBldAtomicDeductTest::RunTest(const FString& Parameters)
{
	FAnjiaoFacilityFixture F;
	F.Setup();
	const int64 Id = F.BuildOperationalKiln();
	TestTrue(TEXT("窑建成"), Id != 0);

	// 库存不足时 CommitProduction 整单回滚（料缺 ⇒ 槽空、库存不变）。
	const int32 ClayBefore = [&]() { int32 N = 0; for (const FAnjiaoItemEntry& E : F.Item->GetInstances().Instances) { if (E.RowId == FName(TEXT("MAT-CLAY"))) { N += E.Quantity; } } return N; }();
	// 耗尽粘土（移到只剩 0）：先收集实例号与数量再逐个扣（避免遍历中改数组）。
	TArray<TPair<int64, int32>> ClayToDrain;
	for (const FAnjiaoItemEntry& E : F.Item->GetInstances().Instances)
	{
		if (E.RowId == FName(TEXT("MAT-CLAY")))
		{
			ClayToDrain.Add(TPair<int64, int32>(E.InstanceId, E.Quantity));
		}
	}
	for (const TPair<int64, int32>& Pair : ClayToDrain)
	{
		F.Item->RemoveItem(Pair.Key, Pair.Value, FName(TEXT("TEST-DRAIN")));
	}
	const FAnjiaoProductionReadout Failed = F.Facility->CommitProduction(FName(TEXT("REC-BRICK")), Id);
	TestFalse(TEXT("料缺整单拒绝"), Failed.bSuccess);
	const int32 ClayAfter = [&]() { int32 N = 0; for (const FAnjiaoItemEntry& E : F.Item->GetInstances().Instances) { if (E.RowId == FName(TEXT("MAT-CLAY"))) { N += E.Quantity; } } return N; }();
	TestEqual(TEXT("库存零变化"), ClayAfter, 0);
	TestEqual(TEXT("槽仍为空"), F.Facility->GetProductionReadout(Id).Slots.Num(), 0);

	// S3 幂等：同一锚点两次，第二次短路（L2 税只扣一次）。
	F.Acquire(FName(TEXT("FUEL-WOOD")), 10);
	const FAnjiaoBldDailyOutcome First = F.Facility->DailySettlement(1000);
	const FAnjiaoBldDailyOutcome Second = F.Facility->DailySettlement(1000);
	TestEqual(TEXT("S3 重放短路"), Second.FuelTaxDeducted, 0);
	return true;
}

// ============================================================ GWT-BLD-10：发号器确定性（运行时半）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoBldIssuerTest, "Anjiao.Facility.GWT-BLD-10.IssuerDeterminism", Flags)
bool FAnjiaoBldIssuerTest::RunTest(const FString& Parameters)
{
	FAnjiaoFacilityFixture F;
	F.Setup();
	F.Acquire(FName(TEXT("MAT-CLAY")), 20);

	// 建两件 → 实例号单调递增。
	F.Facility->BeginBuild(FName(TEXT("FAC-KILN")), EAnjiaoFacilityTier::T0, FAnjiaoCellKey());
	const int64 First = F.Facility->GetInstances().Instances.Last().FacilityInstanceId;
	FAnjiaoCellKey SecondAnchor; SecondAnchor.X = 5;
	F.Facility->BeginBuild(FName(TEXT("FAC-KILN")), EAnjiaoFacilityTier::T0, SecondAnchor);
	const int64 Second = F.Facility->GetInstances().Instances.Last().FacilityInstanceId;
	TestTrue(TEXT("发号器单调递增"), Second > First);

	// 存档往返：发号器逐字恢复、不撞号。
	FAnjiaoFacilityInstances OutInst; FAnjiaoFacilitySlots OutSlots; FAnjiaoFacilityWear OutWear; FAnjiaoFacilityStorage OutStorage;
	F.Facility->ExportState(OutInst, OutSlots, OutWear, OutStorage);
	const int64 NextBefore = OutInst.NextFacilityInstanceId;
	F.Facility->ImportState(MoveTemp(OutInst), MoveTemp(OutSlots), MoveTemp(OutWear), MoveTemp(OutStorage));
	TestEqual(TEXT("发号器逐字恢复"), F.Facility->GetInstances().NextFacilityInstanceId, NextBefore);
	TestTrue(TEXT("发号器领先最大实例号"), NextBefore > Second);
	return true;
}

// ============================================================ GWT-BLD-07：接缝不猜值（运行时半）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoBldSeamNoGuessTest, "Anjiao.Facility.GWT-BLD-07.SeamNoGuess", Flags)
bool FAnjiaoBldSeamNoGuessTest::RunTest(const FString& Parameters)
{
	FAnjiaoFacilityFixture F;
	F.Setup();
	const int64 Id = F.BuildOperationalKiln();

	// RECOVERY-* 空列 ⇒ 弹药回收断言报 OPEN-0008（不猜回收率）。
	{
		FCheckScope Scope("OPEN-0008");
		F.Facility->SettleProjectileRecovery(Id, { 1, 2, 3 });
		TestEqual(TEXT("弹药回收缺行断言恰 1 次"), Scope.GetCount(), 1);
	}
	return true;
}

// ============================================================ GWT-CRAFT-04：投项与写入同一步（运行时半）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoCraftExpirySyncTest, "Anjiao.Facility.GWT-CRAFT-04.ExpirySync", Flags)
bool FAnjiaoCraftExpirySyncTest::RunTest(const FString& Parameters)
{
	FAnjiaoFacilityFixture F;
	F.Setup();
	const int64 Id = F.BuildOperationalKiln();
	F.Acquire(FName(TEXT("MAT-CLAY")), 5);

	// 诊断：确认设施运行态与燃料余量。
	const FAnjiaoFacilityReadout FacReadout = F.Facility->GetFacilityReadout(Id);
	TestEqual(TEXT("设施应为运行态"), static_cast<int32>(FacReadout.State), static_cast<int32>(EAnjiaoFacilityState::OPERATIONAL));

	// CommitProduction 成功 ⇒ 恰一项 EXP-PRODUCTION，Deadline 与槽 CompleteSimSeconds 逐字相等。
	const FAnjiaoProductionReadout Committed = F.Facility->CommitProduction(FName(TEXT("REC-BRICK")), Id);
	TestTrue(TEXT("生产提交成功"), Committed.bSuccess);
	if (!Committed.bSuccess)
	{
		AddError(FString::Printf(TEXT("CommitProduction 失败：理由=%s，设施态=%d，燃料余量=%d"),
			*Committed.FailReasonRowId.ToString(), static_cast<int32>(FacReadout.State), FacReadout.FuelRemaining));
		return false;
	}

	int32 ProdExpiryCount = 0;
	int64 ExpiryDeadline = -1;
	for (const FAnjiaoExpiryEntry& Entry : F.Clock->GetExpiryQueue())
	{
		if (Entry.Category == EAnjiaoExpiryCategory::PRODUCTION && Entry.OwnerKind == FName(TEXT("FACILITY")))
		{
			++ProdExpiryCount;
			ExpiryDeadline = Entry.DeadlineSimSeconds;
		}
	}
	TestEqual(TEXT("恰一项 EXP-PRODUCTION"), ProdExpiryCount, 1);
	const FAnjiaoProductionReadout Readout = F.Facility->GetProductionReadout(Id);
	if (Readout.Slots.Num() == 0)
	{
		AddError(TEXT("GetProductionReadout 返回空槽"));
		return false;
	}
	TestEqual(TEXT("到期项截止与槽完成秒逐字相等"), ExpiryDeadline, Readout.Slots[0].CompleteSimSeconds);
	return true;
}

// ============================================================ GWT-CRAFT-06：退还原额/按率（运行时半）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoCraftRefundTest, "Anjiao.Facility.GWT-CRAFT-06.Refund", Flags)
bool FAnjiaoCraftRefundTest::RunTest(const FString& Parameters)
{
	FAnjiaoFacilityFixture F;
	F.Setup();
	const int64 Id = F.BuildOperationalKiln();
	F.Acquire(FName(TEXT("MAT-CLAY")), 5);

	const int32 ClayBefore = [&]() { int32 N = 0; for (const FAnjiaoItemEntry& E : F.Item->GetInstances().Instances) { if (E.RowId == FName(TEXT("MAT-CLAY"))) { N += E.Quantity; } } return N; }();
	F.Facility->CommitProduction(FName(TEXT("REC-BRICK")), Id);
	const int32 ClayMid = [&]() { int32 N = 0; for (const FAnjiaoItemEntry& E : F.Item->GetInstances().Instances) { if (E.RowId == FName(TEXT("MAT-CLAY"))) { N += E.Quantity; } } return N; }();
	TestEqual(TEXT("扣料后粘土减 1"), ClayMid, ClayBefore - 1);

	// 取消 ⇒ 原额退还（库存回到调用前）。
	F.Facility->CancelProduction(Id, 0);
	const int32 ClayAfter = [&]() { int32 N = 0; for (const FAnjiaoItemEntry& E : F.Item->GetInstances().Instances) { if (E.RowId == FName(TEXT("MAT-CLAY"))) { N += E.Quantity; } } return N; }();
	TestEqual(TEXT("取消原额退还"), ClayAfter, ClayBefore);
	TestEqual(TEXT("槽释放"), F.Facility->GetProductionReadout(Id).Slots.Num(), 0);
	return true;
}

// ============================================================ GWT-CRAFT-01：共用前置顺序（运行时半）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoCraftPreconditionTest, "Anjiao.Facility.GWT-CRAFT-01.Precondition", Flags)
bool FAnjiaoCraftPreconditionTest::RunTest(const FString& Parameters)
{
	FAnjiaoFacilityFixture F;
	F.Setup();
	F.Acquire(FName(TEXT("MAT-CLAY")), 10);
	F.Acquire(FName(TEXT("FUEL-WOOD")), 10);

	// 在建件（未落成）⇒ CommitProduction 拒绝（HALTED/UNDER_CONSTRUCTION 守卫）。
	F.Facility->BeginBuild(FName(TEXT("FAC-KILN")), EAnjiaoFacilityTier::T0, FAnjiaoCellKey());
	const int64 Id = F.Facility->GetInstances().Instances.Last().FacilityInstanceId;
	F.Acquire(FName(TEXT("MAT-CLAY")), 5);
	const FAnjiaoProductionReadout Rejected = F.Facility->CommitProduction(FName(TEXT("REC-BRICK")), Id);
	TestFalse(TEXT("在建件拒绝生产"), Rejected.bSuccess);
	return true;
}

// ============================================================ GWT-BLD-08 / GWT-CRAFT-07：三轨等价（运行时半）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoBldThreeTrackTest, "Anjiao.Facility.GWT-BLD-08.ThreeTrackEquivalence", Flags)
bool FAnjiaoBldThreeTrackTest::RunTest(const FString& Parameters)
{
	// 轨道①：逐帧推进到落成。
	FAnjiaoFacilityFixture F1;
	F1.Setup();
	F1.Acquire(FName(TEXT("MAT-CLAY")), 10);
	F1.Facility->BeginBuild(FName(TEXT("FAC-KILN")), EAnjiaoFacilityTier::T0, FAnjiaoCellKey());
	const int64 Id1 = F1.Facility->GetInstances().Instances.Last().FacilityInstanceId;
	for (int32 i = 0; i < 61; ++i) { F1.Clock->AdvanceBySimSeconds(1); }
	const FAnjiaoFacilityReadout Track1 = F1.Facility->GetFacilityReadout(Id1);

	// 轨道②：快进到落成。
	FAnjiaoFacilityFixture F2;
	F2.Setup();
	F2.Acquire(FName(TEXT("MAT-CLAY")), 10);
	F2.Facility->BeginBuild(FName(TEXT("FAC-KILN")), EAnjiaoFacilityTier::T0, FAnjiaoCellKey());
	const int64 Id2 = F2.Facility->GetInstances().Instances.Last().FacilityInstanceId;
	F2.Clock->RequestFastForward(61);
	const FAnjiaoFacilityReadout Track2 = F2.Facility->GetFacilityReadout(Id2);

	// 两轨状态档与实例号逐项相等（落成后均 HALTED——未补燃料）。
	TestEqual(TEXT("三轨状态档相等（逐帧 vs 快进）"), static_cast<int32>(Track1.State), static_cast<int32>(Track2.State));
	TestEqual(TEXT("三轨实例号相等"), Id1, Id2);
	TestEqual(TEXT("落成后不在建"), Track1.BuildRemainingSeconds, static_cast<int64>(0));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS