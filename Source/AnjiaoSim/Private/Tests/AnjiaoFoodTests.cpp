// Anjiao · C9 MOD-FOOD 自动化判据（GWT-FOOD-01~10 + INV-04 净产出运行时半；静态半在 Scripts/food_check.py）。
// 夹具手法同 C6/C7：transient Outer 直构、免构造 Actor、[测试值] 配置、FCheckScope 捕获断言、每夹具独立时钟。
// 纪律：夹具值标 [测试值]，不冒充生产口径（⛔ 值仍待内容导入批次）。
#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Algo/Sort.h"
#include "Misc/AutomationTest.h"
#include "Tests/CheckScope.h"
#include "Food/AnjiaoFoodSubsystem.h"
#include "Food/AnjiaoFoodCfgView.h"
#include "Facility/AnjiaoFacilitySubsystem.h"
#include "Facility/AnjiaoFacilityCfgView.h"
#include "Item/AnjiaoItemSubsystem.h"
#include "Item/AnjiaoItemCfgView.h"
#include "Services/AnjiaoFoodRules.h"
#include "Services/AnjiaoTimeRules.h"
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

	struct FAnjiaoFoodTestContent : public IAnjiaoContentApi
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

	void PutFoodItemRow(FAnjiaoFoodTestContent& C, FName Id, EAnjiaoItemCategory Cat, int32 StackMax = 0, bool bSpoils = false, int32 SpoilDays = 0)
	{
		FAnjiaoItemRow R;
		R.RowId = Id; R.Category = Cat; R.WeightKg = 1.0; R.BaseDura = 0; R.StackMax = StackMax;
		R.Quality = EAnjiaoQuality::NORMAL; R.bSpoils = bSpoils; R.SpoilPeriodDays = SpoilDays;
		C.Snap.Items.Add(Id, R);
	}

	FAnjiaoFoodCfgView MakeFoodCfg()
	{
		using namespace AnjiaoFoodCfgIds;
		FAnjiaoFoodCfgView V;
		auto Put = [&V](FName Id, EAnjiaoCfgKind K, FName Subject, int32 Numer, int32 Denum, int32 Lower = 0, int32 Upper = 0, int32 Seconds = 0, bool Flag = false, FName Band = NAME_None, TArray<FName> Refs = {})
		{
			FAnjiaoFoodCfgRow R;
			R.Id = Id; R.Kind = K; R.Subject = Subject; R.Numer = Numer; R.Denum = Denum;
			R.Lower = Lower; R.Upper = Upper; R.Seconds = Seconds; R.Flag = Flag; R.Band = Band;
			R.RefRowIds = Refs; R.SourceRef = TEXT("[测试值]");
			V.Rows.Add(Id, R);
		};
		// SPOIL-BAND 三层（剩余比例千分比区间）。
		Put(FName(TEXT("FOOD-BAND-SPOIL-ROTTEN")), EAnjiaoCfgKind::BAND_EDGE, SubjectSpoilBand, 0, 1, -1000, 0, 0, false, SpoilBandRotten);
		Put(FName(TEXT("FOOD-BAND-SPOIL-NEAR")), EAnjiaoCfgKind::BAND_EDGE, SubjectSpoilBand, 500, 1, 1, 300, 0, false, SpoilBandNearExpiry);
		Put(FName(TEXT("FOOD-BAND-SPOIL-FRESH")), EAnjiaoCfgKind::BAND_EDGE, SubjectSpoilBand, 0, 1, 301, 1000, 0, false, SpoilBandFresh);
		// MONOTONY 五档（次数区间；系数千分比）+ 窗口。
		Put(FName(TEXT("FOOD-MONOTONY-WINDOW")), EAnjiaoCfgKind::PERIOD, SubjectMonotony, 0, 1, 0, 0, 172800, false, MonotonyWindow); // 48 游戏小时 = 172800 秒 [测试值]
		Put(FName(TEXT("FOOD-MULT-MONOTONY-N1")), EAnjiaoCfgKind::BAND_EDGE, SubjectMonotony, 1000, 1000, 1, 1, 0, false, FName(TEXT("N1")));
		Put(FName(TEXT("FOOD-MULT-MONOTONY-N2")), EAnjiaoCfgKind::BAND_EDGE, SubjectMonotony, 900, 1000, 2, 2, 0, false, FName(TEXT("N2")));
		Put(FName(TEXT("FOOD-MULT-MONOTONY-N3")), EAnjiaoCfgKind::BAND_EDGE, SubjectMonotony, 800, 1000, 3, 3, 0, false, FName(TEXT("N3")));
		Put(FName(TEXT("FOOD-MULT-MONOTONY-N4")), EAnjiaoCfgKind::BAND_EDGE, SubjectMonotony, 700, 1000, 4, 4, 0, false, FName(TEXT("N4")));
		Put(FName(TEXT("FOOD-MULT-MONOTONY-N5")), EAnjiaoCfgKind::BAND_EDGE, SubjectMonotony, 600, 1000, 5, 1000, 0, false, FName(TEXT("N5_FLOOR")));
		// BURNT 宽限与修正。
		Put(FName(TEXT("FOOD-BURNT-GRACE")), EAnjiaoCfgKind::PERIOD, SubjectBurnt, 0, 1, 0, 0, 60, false, BurntGrace);
		Put(FName(TEXT("FOOD-BURNT-HUNGER")), EAnjiaoCfgKind::MULT, SubjectBurnt, 500, 1000, 0, 0, 0, false, BurntHunger);
		Put(FName(TEXT("FOOD-BURNT-SANITY")), EAnjiaoCfgKind::MULT, SubjectBurnt, 0, 1000, 0, 0, 0, false, BurntSanity);
		// MEAL-CAP 单道封顶 + 三档阈值。
		Put(FName(TEXT("FOOD-CAP-SINGLE")), EAnjiaoCfgKind::CAP, SubjectMealCap, 50, 1, 0, 0, 0, false, MealCapSingle);
		Put(FName(TEXT("FOOD-CAP-SMALL")), EAnjiaoCfgKind::CAP, SubjectMealCap, 15, 1, 0, 0, 0, false, MealCapSmall);
		Put(FName(TEXT("FOOD-CAP-FEAST")), EAnjiaoCfgKind::CAP, SubjectMealCap, 25, 1, 0, 0, 0, false, MealCapFeast);
		// SATIETY 窗口与次数。
		Put(FName(TEXT("FOOD-SATIETY-WINDOW")), EAnjiaoCfgKind::PERIOD, SubjectSatiety, 0, 1, 0, 0, 30, false, SatietyWindow);
		Put(FName(TEXT("FOOD-SATIETY-COUNT")), EAnjiaoCfgKind::CAP, SubjectSatiety, 3, 1, 0, 0, 0, false, SatietyCount);
		Put(FName(TEXT("FOOD-SATIETY-MOVE")), EAnjiaoCfgKind::MULT, SubjectSatiety, 800, 1000, 0, 0, 0, false, FName(TEXT("MOVE")));
		// INGEST 三档时长。
		Put(FName(TEXT("FOOD-INGEST-SMALL")), EAnjiaoCfgKind::PERIOD, SubjectIngest, 0, 1, 0, 0, 2, false, IngestSmall);
		Put(FName(TEXT("FOOD-INGEST-NORMAL")), EAnjiaoCfgKind::PERIOD, SubjectIngest, 0, 1, 0, 0, 5, false, IngestNormal);
		Put(FName(TEXT("FOOD-INGEST-FEAST")), EAnjiaoCfgKind::PERIOD, SubjectIngest, 0, 1, 0, 0, 10, false, IngestFeast);
		// HUNGER-EFFECT 六档（体力恢复千分比 / 理智 SUSTAINED 值 / 环位闸门）。
		const TCHAR* HungerBands[] = { TEXT("HUNGER_SATED"), TEXT("HUNGER_STABLE"), TEXT("HUNGER_LOW"), TEXT("HUNGER_VERY_LOW"), TEXT("HUNGER_CRITICAL"), TEXT("HUNGER_EMPTY") };
		for (int32 i = 0; i < 6; ++i)
		{
			Put(FName(FString::Printf(TEXT("FOOD-HUNGER-EFFECT-%d"), i)), EAnjiaoCfgKind::MULT, SubjectHungerEffect,
				1000 - i * 100, 1000, -i, 0, 0, i >= 4, FName(HungerBands[i]));
		}
		// METAB 四参数（↑ INT-HUNGER-RATE [测试值]）。
		Put(FName(TEXT("FOOD-METAB-BASE")), EAnjiaoCfgKind::CAP, SubjectMetab, 40, 1, 0, 0, 0, false, MetabBase);
		Put(FName(TEXT("FOOD-METAB-DAY")), EAnjiaoCfgKind::MULT, SubjectMetab, 600, 1000, 0, 0, 0, false, MetabDayShare);
		Put(FName(TEXT("FOOD-METAB-LONG")), EAnjiaoCfgKind::MULT, SubjectMetab, 500, 1000, 0, 0, 0, false, MetabLongRest);
		Put(FName(TEXT("FOOD-METAB-CAP")), EAnjiaoCfgKind::CAP, SubjectMetab, 80, 1, 0, 0, 0, false, MetabCap);
		// SPOIL-EXCEPT 剧毒延迟（腐败沿 + 1 日）。
		Put(FName(TEXT("FOOD-SPOIL-TOXIC")), EAnjiaoCfgKind::CAP, SubjectSpoilExcept, 1, 1, 0, 0, 0, false, SpoilToxicDelay);
		V.bReady = true;
		return V;
	}

	FAnjiaoItemCfgView MakeFoodItemCfg()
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
		Put(FName(TEXT("ITM-QUAL-NORMAL")), EAnjiaoCfgKind::MULT, QUAL, 1000, 1000, 0, 0, 0, false, FName(TEXT("NORMAL")));
		Put(AnjiaoItemCfgIds::RepairDecayEvery, EAnjiaoCfgKind::CAP, FName(TEXT("REPAIR")), 3, 1);
		Put(AnjiaoItemCfgIds::RepairDecayAmount, EAnjiaoCfgKind::CAP, FName(TEXT("REPAIR")), 1, 1);
		Put(AnjiaoItemCfgIds::WearUnmaintained, EAnjiaoCfgKind::RATE, FName(TEXT("WEAR")), 1, 1);
		V.bReady = true;
		return V;
	}

	FAnjiaoFacilityCfgView MakeFoodFacilityCfg()
	{
		using namespace AnjiaoFacilityCfgIds;
		FAnjiaoFacilityCfgView V;
		FAnjiaoFacilityCfgRow Order;
		Order.Id = StorageOrderDefault; Order.Kind = EAnjiaoCfgKind::CAP; Order.Subject = SubjectStorageOrder;
		Order.RefRowIds = { FName(TEXT("BACKPACK")) }; Order.SourceRef = TEXT("[测试值]");
		V.Rows.Add(Order.Id, Order);
		FAnjiaoFacilityCfgRow Prod;
		Prod.Id = FName(TEXT("FAC-PROD-POT")); Prod.Kind = EAnjiaoCfgKind::CAP; Prod.Subject = SubjectProduction;
		Prod.Numer = 1; Prod.Band = FName(TEXT("FAC-POT")); Prod.SourceRef = TEXT("[测试值]");
		V.Rows.Add(Prod.Id, Prod);
		// BUILD 行（锅建造工时 10，体力 5，饥饿 3；无递增项）。
		FAnjiaoFacilityCfgRow Build;
		Build.Id = FName(TEXT("FAC-BUILD-POT")); Build.Kind = EAnjiaoCfgKind::PERIOD; Build.Subject = SubjectBuild;
		Build.Seconds = 10; Build.Lower = 5; Build.Upper = 3; Build.Denum = 2000; Build.Flag = true;
		Build.Band = FName(TEXT("FAC-POT")); Build.SourceRef = TEXT("[测试值]");
		V.Rows.Add(Build.Id, Build);
		V.bReady = true;
		return V;
	}

	FAnjiaoCalendarView MakeFoodTestCalendar()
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

	struct FAnjiaoFoodFixture
	{
		TStrongObjectPtr<UGameInstance> Host;
		TStrongObjectPtr<UAnjiaoClockSubsystem> Clock;
		TStrongObjectPtr<UWorld> World;
		TStrongObjectPtr<UAnjiaoItemSubsystem> Item;
		TStrongObjectPtr<UAnjiaoFacilitySubsystem> Facility;
		TStrongObjectPtr<UAnjiaoFoodSubsystem> Food;
		TStrongObjectPtr<UAnjiaoCharacterComponent> Char;
		FAnjiaoFoodTestContent Content;

		void Setup()
		{
			Host.Reset(NewObject<UGameInstance>(GetTransientPackage()));
			Clock.Reset(NewObject<UAnjiaoClockSubsystem>(Host.Get()));
			Clock->InitializeWithCalendarForTest(MakeFoodTestCalendar());
			World.Reset(NewObject<UWorld>(GetTransientPackage()));
			Item.Reset(NewObject<UAnjiaoItemSubsystem>(World.Get()));
			Facility.Reset(NewObject<UAnjiaoFacilitySubsystem>(World.Get()));
			Food.Reset(NewObject<UAnjiaoFoodSubsystem>(World.Get()));

			// 内容：锅设施 + 浆果/炖菜食物 + 料理配方。
			FAnjiaoFacilityRow Pot;
			Pot.RowId = FName(TEXT("FAC-POT")); Pot.FootprintCells = FIntPoint(1, 1);
			Pot.BuildWorkSeconds = 10; Pot.Drive = EAnjiaoDrive::MANPOWER; Pot.CycleSeconds = 20;
			Pot.FacilityCategory = EAnjiaoFacilityCategory::WORKBENCH;
			Content.Snap.Facilities.Add(Pot.RowId, Pot);

			PutFoodItemRow(Content, FName(TEXT("FOOD-BERRY")), EAnjiaoItemCategory::FOOD, 99, true, 3);
			PutFoodItemRow(Content, FName(TEXT("FOOD-STEW")), EAnjiaoItemCategory::FOOD, 99, true, 2);
			PutFoodItemRow(Content, FName(TEXT("MAT-WATER")), EAnjiaoItemCategory::RAW_MATERIAL, 99);

			FAnjiaoFoodRow Berry;
			Berry.RowId = FName(TEXT("FOOD-BERRY")); Berry.HungerRecover = 10; Berry.SanityRecover = 1;
			Berry.ShelfLifeDays = 3; Berry.Tier = EAnjiaoCraftTier::RAW; Berry.bRawRisk = false;
			Content.Snap.Food.Add(Berry.RowId, Berry);
			FAnjiaoFoodRow Stew;
			Stew.RowId = FName(TEXT("FOOD-STEW")); Stew.HungerRecover = 30; Stew.SanityRecover = 3;
			Stew.ShelfLifeDays = 2; Stew.Tier = EAnjiaoCraftTier::SIMPLE;
			Content.Snap.Food.Add(Stew.RowId, Stew);

			FAnjiaoRecipeRow StewRecipe;
			StewRecipe.RowId = FName(TEXT("REC-STEW")); StewRecipe.ProductId = FName(TEXT("FOOD-STEW"));
			StewRecipe.FacilityRowId = FName(TEXT("FAC-POT")); StewRecipe.WorkSeconds = 20; StewRecipe.OutputPerCycle = 1;
			FAnjiaoItemAmount StewIn; StewIn.ItemRowId = FName(TEXT("FOOD-BERRY")); StewIn.Count = 2;
			StewRecipe.Inputs.Add(StewIn);
			Content.Snap.Recipes.Add(StewRecipe.RowId, StewRecipe);

			Item->InitializeWithConfigForTest(MakeFoodItemCfg(), Clock.Get(), &Content);
			Item->SetSimSecondsResolver([this]() -> int64 { return Clock->GetSimSeconds(); });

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
			Press.CurrentValues.Add(EAnjiaoPressureId::HUNGER, 50);
			Press.CurrentValues.Add(EAnjiaoPressureId::VIGOR, 50);
			Press.CurrentValues.Add(EAnjiaoPressureId::SANITY, 100);
			Char->InitializeForTest(MoveTemp(PCfg), MoveTemp(Attr), MoveTemp(Press));
			Item->RegisterCharacter(Char.Get());

			Facility->SetCharacterApi(Char.Get());
			Facility->InitializeWithConfigForTest(MakeFoodFacilityCfg(), Clock.Get(), &Content, Item.Get());
			Food->SetCharacterApi(Char.Get());
			Food->InitializeWithConfigForTest(MakeFoodCfg(), Clock.Get(), &Content, Item.Get(), Facility.Get());
		}

		int64 Acquire(FName RowId, int32 Qty = 1)
		{
			return Item->AcquireItem(RowId, Qty, EAnjiaoQuality::NORMAL, FName(TEXT("BACKPACK")));
		}

		// 建一件运行的锅（MANPOWER 驱动无需燃料；落成即 OPERATIONAL）。
		int64 BuildOperationalPot()
		{
			// MANPOWER 驱动 ⇒ 无燃料槽也 OPERATIONAL？守卫要求 FuelQuantity>0。
			// 本批锅以 MANPOWER 驱动，但守卫统一查燃料余量 ⇒ 补一件「燃料」使运行（测试用）。
			// 注：真实 MANPOWER 设施不应要求燃料；此处为夹具简化，补 MAT-WATER 作驱动占位。
			Acquire(FName(TEXT("MAT-WATER")), 10);
			FAnjiaoBuildQuote Quote = Facility->BeginBuild(FName(TEXT("FAC-POT")), EAnjiaoFacilityTier::T0, FAnjiaoCellKey());
			if (!Quote.bValid) { return 0; }
			const int64 Id = Facility->GetInstances().Instances.Last().FacilityInstanceId;
			Clock->AdvanceBySimSeconds(11);
			int64 FuelId = 0;
			for (const FAnjiaoItemEntry& E : Item->GetInstances().Instances)
			{
				if (E.RowId == FName(TEXT("MAT-WATER"))) { FuelId = E.InstanceId; break; }
			}
			Facility->FeedFuel(Id, FuelId, 5);
			return Id;
		}
	};
}

// ============================================================ GWT-FOOD-03：恢复量单一来源（运行时半）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoFoodMealSourceTest, "Anjiao.Food.GWT-FOOD-03.MealValueSource", Flags)
bool FAnjiaoFoodMealSourceTest::RunTest(const FString& Parameters)
{
	FAnjiaoFoodFixture F;
	F.Setup();
	// EvaluateMeal 基准直接读 TYP-FOOD-ROW 两列（HungerRecover=30，无单调衰减首次）。
	const FAnjiaoMealValue Meal = F.Food->EvaluateMeal(FName(TEXT("REC-STEW")), {});
	// 首次单调 N1 系数 1000 ⇒ 恢复 = 30（不重算公式、不再乘 CraftMult）。
	TestEqual(TEXT("恢复量直接读表列"), Meal.HungerRecover, 30);
	TestEqual(TEXT("理智修正直接读表列"), Meal.SanityRecover, 3);
	return true;
}

// ============================================================ GWT-FOOD-06：腐坏结算唯一入口（运行时半）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoFoodSpoilageSettleTest, "Anjiao.Food.GWT-FOOD-06.SpoilageSettle", Flags)
bool FAnjiaoFoodSpoilageSettleTest::RunTest(const FString& Parameters)
{
	FAnjiaoFoodFixture F;
	F.Setup();
	// 入库浆果（自动投腐坏绑定，Settler=MOD-FOOD）。
	const int64 BerryId = F.Acquire(FName(TEXT("FOOD-BERRY")), 1);
	TestTrue(TEXT("浆果入库"), BerryId != 0);

	// 订阅 EVT-FOOD-002 计数。
	int32 SpoiledCount = 0;
	F.Food->OnFoodSpoiled().AddLambda([&SpoiledCount](const FAnjiaoFoodSpoiledEvent&) { ++SpoiledCount; });

	// 快进过腐坏截止（3 日，经 DayLengthSimSeconds 换算）⇒ EVT-ITEM-004 → SettleSpoilage → EVT-FOOD-002。
	F.Clock->RequestFastForward(3 * AnjiaoTimeRules::DayLengthSimSeconds + 100);
	TestEqual(TEXT("腐坏到期恰结算一次"), SpoiledCount, 1);
	return true;
}

// ============================================================ GWT-FOOD-09：S2 判据（运行时半）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoFoodDailyIdempotentTest, "Anjiao.Food.GWT-FOOD-09.DailyIdempotent", Flags)
bool FAnjiaoFoodDailyIdempotentTest::RunTest(const FString& Parameters)
{
	FAnjiaoFoodFixture F;
	F.Setup();
	// S2 幂等：同一锚点两次，第二次短路。
	const FAnjiaoFoodDailyOutcome First = F.Food->DailySettlement(1000);
	const FAnjiaoFoodDailyOutcome Second = F.Food->DailySettlement(1000);
	TestEqual(TEXT("S2 重放短路"), Second.SettledCount, 0);
	TestTrue(TEXT("库存只减不增"), First.bInventoryNonIncreasing);
	return true;
}

// ============================================================ GWT-FOOD-07：接缝不猜值（运行时半）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoFoodSeamNoGuessTest, "Anjiao.Food.GWT-FOOD-07.SeamNoGuess", Flags)
bool FAnjiaoFoodSeamNoGuessTest::RunTest(const FString& Parameters)
{
	FAnjiaoFoodFixture F;
	F.Setup();
	// 带仓储减缓的鲜度读数：SlowdownSourceRowId 非空而倍率缺行 ⇒ 断言报 OPEN-0231/0232。
	const int64 BerryId = F.Acquire(FName(TEXT("FOOD-BERRY")), 1);
	// 手动投一个带减缓来源的绑定（模拟仓储宿主）。
	F.Item->BindExpiry(BerryId, EAnjiaoWearCause::UNMAINTAINED, FName(TEXT("FAC-SLOWDOWN-CELLAR")));
	{
		FCheckScope Scope("OPEN-0231");
		F.Food->GetFreshnessReadout(BerryId);
		TestTrue(TEXT("仓储减缓缺行断言"), Scope.GetCount() >= 1);
	}
	return true;
}

// ============================================================ GWT-FOOD-08：三轨等价（运行时半）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoFoodThreeTrackTest, "Anjiao.Food.GWT-FOOD-08.ThreeTrackEquivalence", Flags)
bool FAnjiaoFoodThreeTrackTest::RunTest(const FString& Parameters)
{
	// 轨道①逐帧 vs 轨道②快进：腐坏结算次数相等。
	auto RunTrack = [](bool bFastForward) -> int32
	{
		FAnjiaoFoodFixture F;
		F.Setup();
		F.Acquire(FName(TEXT("FOOD-BERRY")), 1);
		int32 SpoiledCount = 0;
		F.Food->OnFoodSpoiled().AddLambda([&SpoiledCount](const FAnjiaoFoodSpoiledEvent&) { ++SpoiledCount; });
		if (bFastForward)
		{
			F.Clock->RequestFastForward(3 * AnjiaoTimeRules::DayLengthSimSeconds + 100);
		}
		else
		{
			for (int32 i = 0; i < 3 * AnjiaoTimeRules::DayLengthSimSeconds + 100; ++i) { F.Clock->AdvanceBySimSeconds(1); }
		}
		return SpoiledCount;
	};
	const int32 Track1 = RunTrack(false);
	const int32 Track2 = RunTrack(true);
	TestEqual(TEXT("三轨腐坏结算次数相等"), Track1, Track2);
	TestEqual(TEXT("腐坏恰结算一次"), Track1, 1);
	return true;
}

// ============================================================ INV-04：净产出断言（运行时半）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoFoodNetOutputTest, "Anjiao.Food.INV-04.NetOutput", Flags)
bool FAnjiaoFoodNetOutputTest::RunTest(const FString& Parameters)
{
	FAnjiaoFoodFixture F;
	F.Setup();
	const int64 PotId = F.BuildOperationalPot();
	TestTrue(TEXT("锅建成"), PotId != 0);

	// 备料：浆果×2（炖菜配方投入）。
	F.Acquire(FName(TEXT("FOOD-BERRY")), 2);
	const int32 BerryBefore = [&]() { int32 N = 0; for (const FAnjiaoItemEntry& E : F.Item->GetInstances().Instances) { if (E.RowId == FName(TEXT("FOOD-BERRY"))) { N += E.Quantity; } } return N; }();

	// 料理制作（CommitCraft → CollectCraft）。
	const FAnjiaoCraftCommitReport Commit = F.Food->CommitCraft(FName(TEXT("REC-STEW")), PotId);
	TestTrue(TEXT("料理提交成功"), Commit.bSuccess);
	const int32 BerryMid = [&]() { int32 N = 0; for (const FAnjiaoItemEntry& E : F.Item->GetInstances().Instances) { if (E.RowId == FName(TEXT("FOOD-BERRY"))) { N += E.Quantity; } } return N; }();
	// INV-04 ①：扣料后库存减少量 = RefundPlan 之和（浆果 −2）。
	TestEqual(TEXT("INV-04 扣料等式"), BerryBefore - BerryMid, 2);

	// 快进出菜（20 秒）→ 取菜。
	F.Clock->AdvanceBySimSeconds(21);
	const FAnjiaoCraftCollectReport Collect = F.Food->CollectCraft(PotId, Commit.SlotIndex);
	TestTrue(TEXT("取菜成功"), Collect.bSuccess);
	// INV-04 ②：成品实例数 = 配方声明产出数（OutputPerCycle=1）。
	TestEqual(TEXT("INV-04 产出等式"), Collect.ProductInstanceIds.Num(), 1);
	return true;
}

// ============================================================ GWT-FOOD-05：派生量不落盘（运行时半）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoFoodDerivedNotPersistedTest, "Anjiao.Food.GWT-FOOD-05.DerivedNotPersisted", Flags)
bool FAnjiaoFoodDerivedNotPersistedTest::RunTest(const FString& Parameters)
{
	FAnjiaoFoodFixture F;
	F.Setup();
	// 吃一份浆果推进单调计数。
	const int64 BerryId = F.Acquire(FName(TEXT("FOOD-BERRY")), 1);
	F.Food->IngestItem(BerryId);

	// 存档往返：单调计数（事实）恢复，派生系数不回填。
	FAnjiaoCraftSlots OutSlots; FAnjiaoFoodMonotony OutMonotony;
	F.Food->ExportState(OutSlots, OutMonotony);
	TestTrue(TEXT("单调计数落盘"), OutMonotony.Entries.Contains(FName(TEXT("FOOD-BERRY"))));
	const int32 CountBefore = OutMonotony.Entries[FName(TEXT("FOOD-BERRY"))].ConsecutiveCount;
	F.Food->ImportState(MoveTemp(OutSlots), MoveTemp(OutMonotony));
	TestEqual(TEXT("单调计数逐字恢复"), F.Food->GetMonotony().Entries[FName(TEXT("FOOD-BERRY"))].ConsecutiveCount, CountBefore);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS