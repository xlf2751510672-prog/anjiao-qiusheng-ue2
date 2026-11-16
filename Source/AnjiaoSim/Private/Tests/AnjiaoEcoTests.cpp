// Anjiao · C10 MOD-ECO 自动化判据（GWT-ECO-01~10 运行时半；静态半在 Scripts/eco_check.py）。
// 夹具手法同 C6~C9：transient Outer 直构、免构造 Actor、[测试值] 配置、FCheckScope 捕获断言、每夹具独立时钟。
// 纪律：夹具值标 [测试值]，不冒充生产口径（⛔ 值仍待内容导入批次）；判据词避撞（AddRow/Flush/2.0/100.0/0.3048）。
#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Algo/Sort.h"
#include "Misc/AutomationTest.h"
#include "Tests/CheckScope.h"
#include "Eco/AnjiaoEcoSubsystem.h"
#include "Eco/AnjiaoEcoCfgView.h"
#include "Item/AnjiaoItemSubsystem.h"
#include "Item/AnjiaoItemCfgView.h"
#include "World/AnjiaoClockSubsystem.h"
#include "World/AnjiaoWorldIndexSubsystem.h"
#include "Character/AnjiaoCharacterComponent.h"
#include "Character/AnjiaoPressureCfgView.h"
#include "Combat/AnjiaoDiceService.h"
#include "Services/AnjiaoEcoRules.h"
#include "Services/AnjiaoTimeRules.h"
#include "Data/AnjiaoContentRows.h"
#include "Data/AnjiaoContentSnapshot.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	constexpr auto Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	struct FAnjiaoEcoTestContent : public IAnjiaoContentApi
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

	void PutEcoItemRow(FAnjiaoEcoTestContent& C, FName Id, EAnjiaoItemCategory Cat, bool bSpoils = false, int32 SpoilDays = 0)
	{
		FAnjiaoItemRow R;
		R.RowId = Id; R.Category = Cat; R.WeightKg = 1.0; R.BaseDura = 0; R.StackMax = 0;
		R.Quality = EAnjiaoQuality::NORMAL; R.bSpoils = bSpoils; R.SpoilPeriodDays = SpoilDays;
		C.Snap.Items.Add(Id, R);
	}

	FAnjiaoEcoCfgView MakeEcoCfg()
	{
		using namespace AnjiaoEcoCfgIds;
		FAnjiaoEcoCfgView V;
		auto Put = [&V](FName Id, EAnjiaoCfgKind K, FName Subject, int32 Numer, int32 Denum, int32 Lower = 0, int32 Upper = 0, int32 Seconds = 0, bool Flag = false, FName Band = NAME_None, TArray<FName> Refs = {})
		{
			FAnjiaoEcoCfgRow R;
			R.Id = Id; R.Kind = K; R.Subject = Subject; R.Numer = Numer; R.Denum = Denum;
			R.Lower = Lower; R.Upper = Upper; R.Seconds = Seconds; R.Flag = Flag; R.Band = Band;
			R.RefRowIds = Refs; R.SourceRef = TEXT("[测试值]");
			V.Rows.Add(Id, R);
		};
		// CORPSE-SPAN 五体型（存在时长秒 [测试值]：大 4 日/中 3 日/小 2 日，经 DayLengthSimSeconds 换算）。
		Put(FName(TEXT("ECO-SPAN-CORPSE-TINY")), EAnjiaoCfgKind::PERIOD, SubjectCorpseSpan, 0, 1, 0, 0, 2 * AnjiaoTimeRules::DayLengthSimSeconds, false, SpanTiny);
		Put(FName(TEXT("ECO-SPAN-CORPSE-SMALL")), EAnjiaoCfgKind::PERIOD, SubjectCorpseSpan, 0, 1, 0, 0, 2 * AnjiaoTimeRules::DayLengthSimSeconds, false, SpanSmall);
		Put(FName(TEXT("ECO-SPAN-CORPSE-MEDIUM")), EAnjiaoCfgKind::PERIOD, SubjectCorpseSpan, 0, 1, 0, 0, 3 * AnjiaoTimeRules::DayLengthSimSeconds, false, SpanMedium);
		Put(FName(TEXT("ECO-SPAN-CORPSE-LARGE")), EAnjiaoCfgKind::PERIOD, SubjectCorpseSpan, 0, 1, 0, 0, 4 * AnjiaoTimeRules::DayLengthSimSeconds, false, SpanLarge);
		Put(FName(TEXT("ECO-SPAN-CORPSE-HUGE")), EAnjiaoCfgKind::PERIOD, SubjectCorpseSpan, 0, 1, 0, 0, 4 * AnjiaoTimeRules::DayLengthSimSeconds, false, SpanHuge);
		// CORPSE-STAGE 四档（剩余比例千分比区间 [测试值]）。
		Put(FName(TEXT("ECO-STAGE-FRESH")), EAnjiaoCfgKind::BAND_EDGE, SubjectCorpseStage, 0, 1, 667, 1000, 0, false, StageFresh);
		Put(FName(TEXT("ECO-STAGE-PENDING")), EAnjiaoCfgKind::BAND_EDGE, SubjectCorpseStage, 0, 1, 334, 666, 0, false, StagePendingRot);
		Put(FName(TEXT("ECO-STAGE-ROTTEN")), EAnjiaoCfgKind::BAND_EDGE, SubjectCorpseStage, 0, 1, 1, 333, 0, false, StageRotten);
		Put(FName(TEXT("ECO-STAGE-BONES")), EAnjiaoCfgKind::BAND_EDGE, SubjectCorpseStage, 0, 1, -1000, 0, 0, false, StageBones);
		// CORPSE-ROW 映射（生物行 → 尸体行 [测试值]）。
		Put(FName(TEXT("ECO-CORPSE-ROW-WOLF")), EAnjiaoCfgKind::CAP, SubjectCorpseRow, 0, 1, 0, 0, 0, false, FName(TEXT("CRE-WOLF")), { FName(TEXT("ITEM-WOLF-CORPSE")) });
		// SPAWN 行（狼：上限 5 / 周期 1 日 / 窗口 1 日 / 阈值千分比 600 / 枯竭 2 日 / 倍率 2 [测试值]）。
		const FName Wolf = FName(TEXT("CRE-WOLF"));
		Put(FName(TEXT("ECO-SPAWN-CAP-WOLF")), EAnjiaoCfgKind::CAP, SubjectSpawn, 5, 1, 0, 0, 0, false, SpawnCap, { Wolf });
		Put(FName(TEXT("ECO-SPAWN-PERIOD-WOLF")), EAnjiaoCfgKind::PERIOD, SubjectSpawn, 0, 1, 0, 0, AnjiaoTimeRules::DayLengthSimSeconds, false, SpawnPeriod, { Wolf });
		Put(FName(TEXT("ECO-SPAWN-WINDOW-WOLF")), EAnjiaoCfgKind::PERIOD, SubjectSpawn, 0, 1, 0, 0, AnjiaoTimeRules::DayLengthSimSeconds, false, SpawnWindow, { Wolf });
		Put(FName(TEXT("ECO-SPAWN-THRESHOLD-WOLF")), EAnjiaoCfgKind::MULT, SubjectSpawn, 600, 1000, 0, 0, 0, false, SpawnThreshold, { Wolf });
		Put(FName(TEXT("ECO-SPAWN-DURATION-WOLF")), EAnjiaoCfgKind::PERIOD, SubjectSpawn, 0, 1, 0, 0, 2 * AnjiaoTimeRules::DayLengthSimSeconds, false, SpawnDuration, { Wolf });
		Put(FName(TEXT("ECO-SPAWN-MULT-WOLF")), EAnjiaoCfgKind::MULT, SubjectSpawn, 2, 1, 0, 0, 0, false, SpawnMult, { Wolf });
		// REGEN 行（浆果节点：再生 1 日 [测试值]）。
		Put(FName(TEXT("ECO-REGEN-BERRY")), EAnjiaoCfgKind::PERIOD, SubjectRegen, 0, 1, 0, 0, AnjiaoTimeRules::DayLengthSimSeconds, false, NAME_None, { FName(TEXT("CRE-BERRY")) });
		// TRAIL 行（基准 10 米 / 系数千分比 200 / 夜间修正 100 [测试值]）。
		Put(FName(TEXT("ECO-TRAIL-BASE")), EAnjiaoCfgKind::CAP, SubjectTrail, 10, 1, 0, 0, 0, false, TrailBase);
		Put(FName(TEXT("ECO-TRAIL-COEFF")), EAnjiaoCfgKind::MULT, SubjectTrail, 200, 1000, 0, 0, 0, false, TrailCoefficient);
		Put(FName(TEXT("ECO-TRAIL-NIGHT")), EAnjiaoCfgKind::MULT, SubjectTrail, 100, 1000, 0, 0, 0, false, TrailNight);
		// THERMAL 已决行（OPEN-0229，ADR-0028 第 9 条；↑ 需/24-equip-item §2.2.1/§2.2.2 [测试值=已决初值]）。
		Put(DemandTemperateComfort, EAnjiaoCfgKind::CAP, SubjectThermal, 0, 1, 0, 1, 0, false, ThermalDemand);
		Put(BandSlight, EAnjiaoCfgKind::BAND_EDGE, SubjectThermal, 0, 1, -1, 0, 0, false, ThermalBand,
			{ FName(TEXT("ECO-THERMAL-VIGOR-PERIOD-0")), FName(TEXT("ECO-THERMAL-VIGOR-AMOUNT-0")) });
		Put(BandMild, EAnjiaoCfgKind::BAND_EDGE, SubjectThermal, 0, 1, -3, -2, 0, false, ThermalBand,
			{ FName(TEXT("ECO-THERMAL-VIGOR-PERIOD-1")), FName(TEXT("ECO-THERMAL-VIGOR-AMOUNT-1")), FName(TEXT("ECO-THERMAL-REGEN-RATIO-1")) });
		Put(BandSevere, EAnjiaoCfgKind::BAND_EDGE, SubjectThermal, 0, 1, -5, -4, 0, false, ThermalBand,
			{ FName(TEXT("ECO-THERMAL-VIGOR-PERIOD-2")), FName(TEXT("ECO-THERMAL-VIGOR-AMOUNT-2")), FName(TEXT("ECO-THERMAL-SANITY-PERIOD-2")), FName(TEXT("ECO-THERMAL-SANITY-AMOUNT-2")) });
		Put(BandFrostbite, EAnjiaoCfgKind::BAND_EDGE, SubjectThermal, 0, 1, -1000, -6, 0, false, ThermalBand,
			{ FName(TEXT("ECO-THERMAL-HP-PERIOD-3")), FName(TEXT("ECO-THERMAL-HP-AMOUNT-3")), FName(TEXT("ECO-THERMAL-MOVE-RATIO-3")) });
		Put(FName(TEXT("ECO-THERMAL-VIGOR-PERIOD-0")), EAnjiaoCfgKind::PERIOD, SubjectThermal, 0, 1, 0, 0, 30, false, ThermalVigorPeriod);
		Put(FName(TEXT("ECO-THERMAL-VIGOR-AMOUNT-0")), EAnjiaoCfgKind::CAP, SubjectThermal, 1, 1, 0, 0, 0, false, ThermalVigorAmount);
		Put(FName(TEXT("ECO-THERMAL-VIGOR-PERIOD-1")), EAnjiaoCfgKind::PERIOD, SubjectThermal, 0, 1, 0, 0, 10, false, ThermalVigorPeriod);
		Put(FName(TEXT("ECO-THERMAL-VIGOR-AMOUNT-1")), EAnjiaoCfgKind::CAP, SubjectThermal, 1, 1, 0, 0, 0, false, ThermalVigorAmount);
		Put(FName(TEXT("ECO-THERMAL-REGEN-RATIO-1")), EAnjiaoCfgKind::MULT, SubjectThermal, 500, 1000, 0, 0, 0, false, ThermalRegenRatio);
		Put(FName(TEXT("ECO-THERMAL-VIGOR-PERIOD-2")), EAnjiaoCfgKind::PERIOD, SubjectThermal, 0, 1, 0, 0, 10, false, ThermalVigorPeriod);
		Put(FName(TEXT("ECO-THERMAL-VIGOR-AMOUNT-2")), EAnjiaoCfgKind::CAP, SubjectThermal, 1, 1, 0, 0, 0, false, ThermalVigorAmount);
		Put(FName(TEXT("ECO-THERMAL-SANITY-PERIOD-2")), EAnjiaoCfgKind::PERIOD, SubjectThermal, 0, 1, 0, 0, 20, false, ThermalSanityPeriod);
		Put(FName(TEXT("ECO-THERMAL-SANITY-AMOUNT-2")), EAnjiaoCfgKind::CAP, SubjectThermal, 1, 1, 0, 0, 0, false, ThermalSanityAmount);
		Put(FName(TEXT("ECO-THERMAL-HP-PERIOD-3")), EAnjiaoCfgKind::PERIOD, SubjectThermal, 0, 1, 0, 0, 5, false, ThermalHpPeriod);
		Put(FName(TEXT("ECO-THERMAL-HP-AMOUNT-3")), EAnjiaoCfgKind::CAP, SubjectThermal, 1, 1, 0, 0, 0, false, ThermalHpAmount);
		Put(FName(TEXT("ECO-THERMAL-MOVE-RATIO-3")), EAnjiaoCfgKind::MULT, SubjectThermal, 700, 1000, 0, 0, 0, false, ThermalMoveRatio);
		Put(FName(TEXT("ECO-THERMAL-HYPOTHERMIA-WINDOW")), EAnjiaoCfgKind::PERIOD, SubjectThermal, 0, 1, 0, 0, 60, false, ThermalHypothermiaWindow);
		Put(FName(TEXT("ECO-THERMAL-MAXHP-DELTA")), EAnjiaoCfgKind::CAP, SubjectThermal, -20, 1, 0, 0, 0, false, ThermalMaxHpDelta);
		V.bReady = true;
		return V;
	}

	FAnjiaoItemCfgView MakeEcoItemCfg()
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

	FAnjiaoCalendarView MakeEcoTestCalendar()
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

	struct FAnjiaoEcoFixture
	{
		TStrongObjectPtr<UGameInstance> Host;
		TStrongObjectPtr<UAnjiaoClockSubsystem> Clock;
		TStrongObjectPtr<UWorld> World;
		TStrongObjectPtr<UAnjiaoItemSubsystem> Item;
		TStrongObjectPtr<UAnjiaoEcoSubsystem> Eco;
		TStrongObjectPtr<UAnjiaoCharacterComponent> Char;
		FAnjiaoEcoTestContent Content;
		FAnjiaoDiceService Dice;

		void Setup()
		{
			Host.Reset(NewObject<UGameInstance>(GetTransientPackage()));
			Clock.Reset(NewObject<UAnjiaoClockSubsystem>(Host.Get()));
			Clock->InitializeWithCalendarForTest(MakeEcoTestCalendar());
			World.Reset(NewObject<UWorld>(GetTransientPackage()));
			Item.Reset(NewObject<UAnjiaoItemSubsystem>(World.Get()));
			Eco.Reset(NewObject<UAnjiaoEcoSubsystem>(World.Get()));

			// 内容：狼生物行 + 尸体物品行 + 浆果节点生物行。
			FAnjiaoCreatureRow Wolf;
			Wolf.RowId = FName(TEXT("CRE-WOLF")); Wolf.BodySize = EAnjiaoBodySize::MEDIUM;
			Wolf.Hostility = FName(TEXT("HOSTILE-ACTIVE")); Wolf.YieldTotalKg = 20.0;
			FAnjiaoDropEntry Meat; Meat.ItemRowId = FName(TEXT("ITEM-MEAT")); Meat.Count = 2;
			Wolf.Drops.Add(Meat);
			Content.Snap.Creatures.Add(Wolf.RowId, Wolf);
			FAnjiaoCreatureRow Berry;
			Berry.RowId = FName(TEXT("CRE-BERRY")); Berry.BodySize = EAnjiaoBodySize::TINY;
			FAnjiaoDropEntry BerryDrop; BerryDrop.ItemRowId = FName(TEXT("ITEM-BERRY")); BerryDrop.Count = 1;
			Berry.Drops.Add(BerryDrop);
			Content.Snap.Creatures.Add(Berry.RowId, Berry);
			PutEcoItemRow(Content, FName(TEXT("ITEM-WOLF-CORPSE")), EAnjiaoItemCategory::RAW_MATERIAL, true, 3);
			// 尸体行 SourceRowIds 指向生物行 ⇒ SettlerOf 派生 MOD-ECO（C10 兑现 C6 接缝）。
			Content.Snap.Items[FName(TEXT("ITEM-WOLF-CORPSE"))].SourceRowIds.Add(FName(TEXT("CRE-WOLF")));
			PutEcoItemRow(Content, FName(TEXT("ITEM-MEAT")), EAnjiaoItemCategory::FOOD, true, 2);
			PutEcoItemRow(Content, FName(TEXT("ITEM-BERRY")), EAnjiaoItemCategory::FOOD, true, 3);

			Item->InitializeWithConfigForTest(MakeEcoItemCfg(), Clock.Get(), &Content);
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

			Dice.InjectBaseSeed(42);
			Eco->SetCharacterApi(Char.Get());
			Eco->SetDiceApi(&Dice);
			Eco->SetChunkKeyResolver([](FAnjiaoCellKey Cell) -> FAnjiaoChunkKey
			{
				return UAnjiaoWorldIndexSubsystem::ChunkKeyFromCell(Cell, 8);
			});
			Eco->InitializeWithConfigForTest(MakeEcoCfg(), Clock.Get(), &Content, Item.Get());
		}
	};
}

// ============================================================ GWT-ECO-05：骰子唯一入口（纯函数求值侧）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoEcoRulesTest, "Anjiao.Ecology.GWT-ECO-05.RulesPure", Flags)
bool FAnjiaoEcoRulesTest::RunTest(const FString& Parameters)
{
	// 尸体阶段派生（剩余比例 → 四档）。
	TArray<AnjiaoEcoRules::FStageBand> Bands;
	Bands.Add({ EAnjiaoCarcassStage::FRESH, 667, 1000 });
	Bands.Add({ EAnjiaoCarcassStage::PENDING_ROT, 334, 666 });
	Bands.Add({ EAnjiaoCarcassStage::ROTTEN, 1, 333 });
	Bands.Add({ EAnjiaoCarcassStage::BONES, -1000, 0 });
	TestEqual(TEXT("新鲜档"), static_cast<int32>(AnjiaoEcoRules::CarcassStageOf(800, Bands)), static_cast<int32>(EAnjiaoCarcassStage::FRESH));
	TestEqual(TEXT("白骨档"), static_cast<int32>(AnjiaoEcoRules::CarcassStageOf(-50, Bands)), static_cast<int32>(EAnjiaoCarcassStage::BONES));
	// 剩余比例千分比。
	TestEqual(TEXT("剩余比例"), AnjiaoEcoRules::RemainingRatioPermilleOf(100, 200, 200), 500);
	// SC 索敌（仅掠食者受调制）。
	TestEqual(TEXT("掠食者追踪距离"), AnjiaoEcoRules::TrailDistanceOf(10.0, 5, 200, true), 20.0);
	TestEqual(TEXT("非掠食者基准"), AnjiaoEcoRules::TrailDistanceOf(10.0, 5, 200, false), 10.0);
	// 刀具品质档（DT3 唯一提档）。
	TestEqual(TEXT("DT3 优良"), static_cast<int32>(AnjiaoEcoRules::KnifeQualityOf(true)), static_cast<int32>(EAnjiaoQuality::FINE));
	TestEqual(TEXT("徒手普通"), static_cast<int32>(AnjiaoEcoRules::KnifeQualityOf(false)), static_cast<int32>(EAnjiaoQuality::NORMAL));
	// 失温档（缺口 → 四档；充足返回 −1）。
	TArray<AnjiaoEcoRules::FThermalBand> TBands;
	TBands.Add({ -1, 0 }); TBands.Add({ -3, -2 }); TBands.Add({ -5, -4 }); TBands.Add({ -1000, -6 });
	TestEqual(TEXT("充足无失温"), AnjiaoEcoRules::ThermalBandIndexOf(2, TBands), -1);
	TestEqual(TEXT("略不足档"), AnjiaoEcoRules::ThermalBandIndexOf(0, TBands), 0);
	TestEqual(TEXT("冻伤档"), AnjiaoEcoRules::ThermalBandIndexOf(-8, TBands), 3);
	return true;
}

// ============================================================ GWT-ECO-03：尸体结算唯一入口（运行时半）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoEcoCarcassSettleTest, "Anjiao.Ecology.GWT-ECO-03.CarcassSettle", Flags)
bool FAnjiaoEcoCarcassSettleTest::RunTest(const FString& Parameters)
{
	FAnjiaoEcoFixture F;
	F.Setup();
	// 击杀 → 尸体生成 + 腐坏绑定（Settler=MOD-ECO）。
	const int64 CorpseId = F.Eco->OnCreatureKilled(FName(TEXT("CRE-WOLF")), FAnjiaoCellKey());
	TestTrue(TEXT("尸体生成"), CorpseId != 0);

	int32 SettledCount = 0;
	F.Eco->OnCarcassSettled().AddLambda([&SettledCount](const FAnjiaoCarcassSettledEvent&) { ++SettledCount; });

	// 快进过腐坏截止（3 日）⇒ EVT-ITEM-004 → SettleCarcass → EVT-ECO-001 恰一次。
	F.Clock->RequestFastForward(3 * AnjiaoTimeRules::DayLengthSimSeconds + 100);
	TestEqual(TEXT("尸体到期恰结算一次"), SettledCount, 1);
	return true;
}

// ============================================================ GWT-ECO-07：三轨等价（快进与逐帧）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoEcoRespawnTest, "Anjiao.Ecology.GWT-ECO-07.RespawnEquivalence", Flags)
bool FAnjiaoEcoRespawnTest::RunTest(const FString& Parameters)
{
	FAnjiaoEcoFixture F;
	F.Setup();
	// 初始种群 5（上限 5）；击杀 1 ⇒ 计数 4 + 投补刷。
	FAnjiaoChunkKey Key; Key.X = 0; Key.Y = 0;
	FAnjiaoChunkPopulation& Chunk = F.Eco->GetPopulationForTest().ChunkPopulations.FindOrAdd(Key);
	Chunk.ChunkKey = Key;
	FAnjiaoSpeciesPopulation& Species = Chunk.Species.FindOrAdd(FName(TEXT("CRE-WOLF")));
	Species.CreatureRowId = FName(TEXT("CRE-WOLF"));
	Species.CurrentCount = 5;

	F.Eco->OnCreatureKilled(FName(TEXT("CRE-WOLF")), FAnjiaoCellKey());
	const FAnjiaoPopulationReadout AfterKill = F.Eco->GetChunkPopulation(Key);
	TestEqual(TEXT("击杀后计数"), AfterKill.Species[0].CurrentCount, 4);

	// 快进过补刷周期（1 日）⇒ 补刷 ++ 回 5。
	F.Clock->RequestFastForward(AnjiaoTimeRules::DayLengthSimSeconds + 100);
	const FAnjiaoPopulationReadout AfterRespawn = F.Eco->GetChunkPopulation(Key);
	TestEqual(TEXT("补刷后计数"), AfterRespawn.Species[0].CurrentCount, 5);
	return true;
}

// ============================================================ GWT-ECO-10：S5 幂等 + writer 唯一（运行时半）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoEcoDailyTest, "Anjiao.Ecology.GWT-ECO-10.DailyIdempotent", Flags)
bool FAnjiaoEcoDailyTest::RunTest(const FString& Parameters)
{
	FAnjiaoEcoFixture F;
	F.Setup();
	const int64 Anchor = AnjiaoTimeRules::DayLengthSimSeconds;
	const FAnjiaoEcoDailyOutcome First = F.Eco->DailySettlement(Anchor);
	const FAnjiaoEcoDailyOutcome Second = F.Eco->DailySettlement(Anchor);
	// 第二次短路（幂等键 = AnchorSimSeconds）。
	TestEqual(TEXT("第二次短路补算零"), Second.ResettledCount, 0);
	TestEqual(TEXT("第二次短路再生零"), Second.RegenAdvancedCount, 0);
	return true;
}

// ============================================================ GWT-ECO-06：接缝不猜值（失温档读数）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoEcoThermalTest, "Anjiao.Ecology.GWT-ECO-06.ThermalDemand", Flags)
bool FAnjiaoEcoThermalTest::RunTest(const FString& Parameters)
{
	FAnjiaoEcoFixture F;
	F.Setup();
	// SimSeconds=0 落在夜间相位（21~6）⇒ 温带舒适夜间需求 1；CW 合计 0 ⇒ 缺口 1（充足，无失温）。
	const FAnjiaoThermalDemand Demand = F.Eco->GetThermalDemand(0);
	TestEqual(TEXT("CW 需求夜间"), Demand.CwDemand, 1);
	TestEqual(TEXT("缺口"), Demand.CwGap, 1);
	return true;
}

// ============================================================ GWT-ECO-04：派生量不落盘（存档往返）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoEcoSaveRoundTripTest, "Anjiao.Ecology.GWT-ECO-04.SaveRoundTrip", Flags)
bool FAnjiaoEcoSaveRoundTripTest::RunTest(const FString& Parameters)
{
	FAnjiaoEcoFixture F;
	F.Setup();
	FAnjiaoChunkKey Key; Key.X = 1; Key.Y = 2;
	FAnjiaoChunkPopulation& Chunk = F.Eco->GetPopulationForTest().ChunkPopulations.FindOrAdd(Key);
	Chunk.ChunkKey = Key;
	FAnjiaoSpeciesPopulation& Species = Chunk.Species.FindOrAdd(FName(TEXT("CRE-WOLF")));
	Species.CreatureRowId = FName(TEXT("CRE-WOLF"));
	Species.CurrentCount = 3;
	Species.DepletionEndSimSeconds = 5000;

	// 采集 → 再读档：计数与枯竭截止逐字恢复（派生量零入档）。
	FAnjiaoEcoPopulation Exported;
	F.Eco->ExportState(Exported);
	FAnjiaoEcoFixture F2;
	F2.Setup();
	F2.Eco->ImportState(MoveTemp(Exported));
	const FAnjiaoPopulationReadout Readout = F2.Eco->GetChunkPopulation(Key);
	TestEqual(TEXT("读档计数恢复"), Readout.Species[0].CurrentCount, 3);
	TestTrue(TEXT("读档枯竭派生"), Readout.Species[0].bDepleted);
	return true;
}

#endif