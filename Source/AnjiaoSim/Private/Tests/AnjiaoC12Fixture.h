// Anjiao · C12 共享测试夹具（创建链/休息链/UI/五链贯通；夹具手法同 C3~C11）。
// transient Outer 直构、免构造 Actor、[测试值] 配置、FCheckScope 捕获断言、每夹具独立时钟。
// 纪律：夹具值标 [测试值]，不冒充生产口径（⛔ 值仍待内容导入批次）；判据词避撞（AddRow/Flush/2.0/100.0/0.3048）。
// 本夹具被多个测试 cpp 包含（inline 函数 + 匿名命名空间各 cpp 独立，AnjiaoSim bUseUnity=false）。
#pragma once

#ifndef ANJIAO_C12_FIXTURE_H
#define ANJIAO_C12_FIXTURE_H

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Tests/CheckScope.h"
#include "World/AnjiaoClockSubsystem.h"
#include "World/AnjiaoWorldIndexSubsystem.h"
#include "Character/AnjiaoPressureTickService.h"
#include "Character/AnjiaoCharacterComponent.h"
#include "Character/AnjiaoPressureCfgView.h"
#include "Progression/AnjiaoProgressionComponent.h"
#include "Progression/AnjiaoClsCfgView.h"
#include "Combat/AnjiaoCombatSubsystem.h"
#include "Combat/AnjiaoCombatCfgView.h"
#include "Combat/AnjiaoDamageableComponent.h"
#include "Combat/AnjiaoDiceService.h"
#include "Item/AnjiaoItemSubsystem.h"
#include "Item/AnjiaoItemCfgView.h"
#include "Input/AnjiaoActionGateSubsystem.h"
#include "Input/AnjiaoActionCfgView.h"
#include "Facility/AnjiaoFacilitySubsystem.h"
#include "Facility/AnjiaoFacilityCfgView.h"
#include "Food/AnjiaoFoodSubsystem.h"
#include "Food/AnjiaoFoodCfgView.h"
#include "Eco/AnjiaoEcoSubsystem.h"
#include "Eco/AnjiaoEcoCfgView.h"
#include "Magic/AnjiaoMagicSubsystem.h"
#include "Magic/AnjiaoMgcCfgView.h"
#include "Dungeon/AnjiaoDungeonSubsystem.h"
#include "Dungeon/AnjiaoDunCfgView.h"
#include "Economy/AnjiaoEconomySubsystem.h"
#include "Save/AnjiaoSaveWorldBridge.h"
#include "AnjiaoSaveSubsystem.h"
#include "Services/AnjiaoAttributeRules.h"
#include "Services/AnjiaoStackRules.h"
#include "Services/AnjiaoTimeRules.h"
#include "Data/AnjiaoContentRows.h"
#include "Data/AnjiaoContentSnapshot.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "UObject/StrongObjectPtr.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

namespace AnjiaoC12
{
	constexpr auto Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	// ---- [测试值] 内容快照夹具 ----
	struct FTestContent : public IAnjiaoContentApi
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

	inline void PutItem(FTestContent& C, FName Id, EAnjiaoItemCategory Cat, double Weight, int32 BaseDura, int32 StackMax = 0)
	{
		FAnjiaoItemRow R;
		R.RowId = Id; R.Category = Cat; R.WeightKg = Weight; R.BaseDura = BaseDura; R.StackMax = StackMax;
		R.Quality = EAnjiaoQuality::NORMAL;
		C.Snap.Items.Add(Id, R);
	}

	inline FAnjiaoCalendarView MakeCalendar()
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

	// ---- [测试值] 压力配置（含 C12 休息参数行） ----
	inline FAnjiaoPressureCfgView MakePressureCfg()
	{
		using namespace AnjiaoPressureCfgIds;
		FAnjiaoPressureCfgView V;
		auto Put = [&V](FName Id, EAnjiaoPressureId P, EAnjiaoCfgKind K, int32 Lower, int32 Upper, int32 Numer, int32 Denum,
			EAnjiaoPressureBand Band = EAnjiaoPressureBand::HUNGER_SATED)
		{
			FAnjiaoPressureCfgRow R;
			R.Id = Id; R.Pressure = P; R.Kind = K; R.Lower = Lower; R.Upper = Upper; R.Numer = Numer; R.Denum = Denum;
			R.Band = Band; R.RoundingMode = EAnjiaoRoundingMode::ACCUMULATE; R.SourceRef = TEXT("[测试值]");
			V.Rows.Add(Id, R);
			if (K == EAnjiaoCfgKind::BAND_EDGE) { V.BandRows.FindOrAdd(P).Add(R); }
		};
		const EAnjiaoPressureId H = EAnjiaoPressureId::HUNGER, Vi = EAnjiaoPressureId::VIGOR, S = EAnjiaoPressureId::SANITY;
		const EAnjiaoCfgKind BE = EAnjiaoCfgKind::BAND_EDGE;
		Put(BandHungerSated, H, BE, 0, 1000, 0, 1);
		Put(BandVigorReady, Vi, BE, 0, 1000, 0, 1, EAnjiaoPressureBand::VIGOR_READY);
		Put(BandSanityStable, S, BE, 0, 1000, 0, 1, EAnjiaoPressureBand::SANITY_STABLE);
		Put(PeriodVigorRegen, Vi, EAnjiaoCfgKind::PERIOD, 0, 0, 10, 1);
		Put(PeriodHungerHp, H, EAnjiaoCfgKind::PERIOD, 0, 0, 10, 1);
		Put(PeriodSanityDark, S, EAnjiaoCfgKind::PERIOD, 0, 0, 10, 1);
		Put(RateVigorRegen, Vi, EAnjiaoCfgKind::RATE, 0, 0, 1, 1, EAnjiaoPressureBand::VIGOR_READY);
		Put(CapHungerBase, H, EAnjiaoCfgKind::CAP, 0, 0, 100, 1);
		Put(CapVigorBase, Vi, EAnjiaoCfgKind::CAP, 0, 0, 100, 1);
		Put(CapSanityBase, S, EAnjiaoCfgKind::CAP, 0, 0, 100, 1);
		Put(MultCapPerMod, H, EAnjiaoCfgKind::MULT, 0, 0, 5, 1);
		Put(CapCarryPerStr, H, EAnjiaoCfgKind::CAP, 0, 0, 15, 2);
		Put(MultCarryStop, H, EAnjiaoCfgKind::MULT, 0, 0, 3, 2);
		Put(CapHungerMetaBase, H, EAnjiaoCfgKind::CAP, 0, 0, 40, 1);
		Put(MultHungerMetaPerMod, H, EAnjiaoCfgKind::MULT, 0, 0, 2, 1);
		Put(CapHungerDaily, H, EAnjiaoCfgKind::CAP, 0, 0, 80, 1);
		Put(CapSanityDaily, S, EAnjiaoCfgKind::CAP, 0, 0, 30, 1);
		Put(CapHungerHpAmt, H, EAnjiaoCfgKind::CAP, 0, 0, 5, 1);
		Put(MultVigorDoubled, Vi, EAnjiaoCfgKind::MULT, 0, 0, 2, 1);
		Put(MultVigorHalved, Vi, EAnjiaoCfgKind::MULT, 0, 0, 1, 2);
		Put(FlagSanityDecay, H, EAnjiaoCfgKind::FLAG, 0, 0, 1, 1);
		// C12 休息参数行 [测试值=需求层已定初值]（短休 600 秒/半量体力；长休 HP 50%/理智 30/代谢 ×0.5）。
		Put(RestShortDuration, Vi, EAnjiaoCfgKind::PERIOD, 0, 0, 600, 1);
		Put(RestShortVigorRatio, Vi, EAnjiaoCfgKind::MULT, 0, 0, 1, 2);
		Put(RestLongHpRatio, H, EAnjiaoCfgKind::MULT, 0, 0, 1, 2);
		// 长休载体档行（内容导入批；[测试值]=需求层已定床档 帐篷65/木床+床垫75，↑ 需/13-combat 2.3.8）。
		// 行 ID 约定 = RestLongHpRatio + "-" + 设施行 ID；无档行载体回落基础行 50% 下限。
		Put(FName(TEXT("PRS-MULT-REST-LONG-HP-FAC-TENT")), H, EAnjiaoCfgKind::MULT, 0, 0, 65, 100);
		Put(FName(TEXT("PRS-MULT-REST-LONG-HP-FAC-BED")), H, EAnjiaoCfgKind::MULT, 0, 0, 75, 100);
		Put(RestLongSanityAmount, S, EAnjiaoCfgKind::CAP, 0, 0, 30, 1);
		Put(MultLongRestMetabolism, H, EAnjiaoCfgKind::MULT, 0, 0, 1, 2);
		for (TPair<EAnjiaoPressureId, TArray<FAnjiaoPressureCfgRow>>& Pair : V.BandRows)
		{
			Pair.Value.Sort([](const FAnjiaoPressureCfgRow& A, const FAnjiaoPressureCfgRow& B) { return A.Lower < B.Lower; });
		}
		V.bReady = true;
		return V;
	}

	// ---- [测试值] 职业配置（战士 + 风格 + 能力 + XP 曲线 + 熟练选项） ----
	inline FAnjiaoClsCfgView MakeClsCfg()
	{
		using namespace AnjiaoClsCfgIds;
		FAnjiaoClsCfgView V;
		auto Put = [&V](FName Id, auto Fill)
		{
			FAnjiaoClsCfgRow R; R.Id = Id; R.SourceRef = TEXT("[测试值]"); Fill(R); V.Rows.Add(Id, R);
		};
		Put(ClassFighter, [](FAnjiaoClsCfgRow& R) { R.HpFixedPerLevel = 6; R.CasterKind = EAnjiaoCasterKind::NONE; });
		Put(ClassCapFighter, [](FAnjiaoClsCfgRow& R) { R.LevelCap = 12; });
		for (int32 L = 1; L <= 12; ++L)
		{
			FAnjiaoClsCfgRow Xp; Xp.Id = FName(*FString::Printf(TEXT("CLS-XP-%02d"), L));
			Xp.XpThreshold = (L - 1) * 300; Xp.SourceRef = TEXT("[测试值]");
			V.Rows.Add(Xp.Id, Xp);
		}
		Put(XpSrcKill, [](FAnjiaoClsCfgRow& R) { R.XpGrant = 50; R.bOnce = false; });
		Put(FeatureSecondWind, [](FAnjiaoClsCfgRow& R) { R.UnlockLevel = 1; R.UsesCap = 1; R.ResetOn = EAnjiaoRestKind::LONG; });
		Put(FeatureActionSurge, [](FAnjiaoClsCfgRow& R) { R.UnlockLevel = 2; R.UsesCap = 1; R.ResetOn = EAnjiaoRestKind::LONG; });
		Put(StyleDefense, [](FAnjiaoClsCfgRow& R) { R.ContributionPool = FName(TEXT("AC_OTHER")); R.ContributionKind = EAnjiaoStackKind::ADDITIVE; R.ContributionValue = 1; });
		Put(StyleAttack, [](FAnjiaoClsCfgRow& R) { R.ContributionPool = FName(TEXT("HIT")); R.ContributionKind = EAnjiaoStackKind::ADDITIVE; R.ContributionValue = 1; });
		Put(StyleDualWield, [](FAnjiaoClsCfgRow& R) { R.ContributionPool = FName(TEXT("OFFHAND")); R.ContributionKind = EAnjiaoStackKind::ADDITIVE; R.ContributionValue = 1; });
		Put(FName(TEXT("CLS-PROF-ATHLETICS")), [](FAnjiaoClsCfgRow& R) {});
		Put(FName(TEXT("CLS-PROF-PERCEPTION")), [](FAnjiaoClsCfgRow& R) {});
		V.bReady = true;
		return V;
	}

	// ---- [测试值] 物品配置（含换装行 + 起始装备标签） ----
	inline FAnjiaoItemCfgView MakeItemCfg()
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
		Put(AnjiaoItemCfgIds::PrereqStr, EAnjiaoCfgKind::CAP, FName(TEXT("PREREQ")), 0, 1, 1000, 1000);
		// 换装行（Seconds=耗时，Flag=战斗内允许；护甲 BODY 非战斗才可换 [测试值]）。
		const FName SWAP = FName(TEXT("SWAP"));
		Put(AnjiaoItemCfgIds::SwapMain, EAnjiaoCfgKind::PERIOD, SWAP, 0, 1, 0, 0, 2, true);
		Put(AnjiaoItemCfgIds::SwapBody, EAnjiaoCfgKind::PERIOD, SWAP, 0, 1, 0, 0, 5, false);
		Put(AnjiaoItemCfgIds::SwapOff, EAnjiaoCfgKind::PERIOD, SWAP, 0, 1, 0, 0, 2, true);
		V.bReady = true;
		return V;
	}

	// ---- [测试值] 战斗配置 ----
	inline FAnjiaoCombatCfgView MakeCombatCfg()
	{
		using namespace AnjiaoCombatCfgIds;
		FAnjiaoCombatCfgView V;
		FAnjiaoCombatCfgRow Crit;
		Crit.Id = CritRangeBase; Crit.Kind = EAnjiaoCfgKind::BAND_EDGE;
		Crit.RangeFrom = 20; Crit.RangeTo = 20; Crit.SourceRef = TEXT("[测试值]");
		V.Rows.Add(CritRangeBase, Crit);
		FAnjiaoCombatCfgRow Flag;
		Flag.Id = FlagCritDoublesDice; Flag.Kind = EAnjiaoCfgKind::FLAG;
		Flag.Flag = false; Flag.SourceRef = TEXT("[测试值]");
		V.Rows.Add(FlagCritDoublesDice, Flag);
		V.bReady = true;
		return V;
	}

	// ---- [测试值] 动作配置（含换装锁行 + 脱战秒数） ----
	inline FAnjiaoActionCfgView MakeActionCfg()
	{
		using namespace AnjiaoActionCfgIds;
		FAnjiaoActionCfgView V;
		auto PutExec = [&V](FName Id, int32 Exec, bool bAttack, int32 IntervalMillis)
		{
			FAnjiaoActionCfgRow R; R.Id = Id; R.ExecSeconds = Exec; R.bIsAttack = bAttack; R.bLocksMovement = bAttack;
			R.IntervalMillis = IntervalMillis; R.SourceRef = TEXT("[测试值]"); V.Rows.Add(Id, R);
		};
		PutExec(ExecAttackMelee, 2, true, 3000);
		PutExec(ExecAttackRanged, 2, true, 3000);
		FAnjiaoActionCfgRow MeleeInterval; MeleeInterval.Id = IntervalAttackMelee; MeleeInterval.IntervalMillis = 3000; MeleeInterval.SourceRef = TEXT("[测试值]");
		V.Rows.Add(IntervalAttackMelee, MeleeInterval);
		FAnjiaoActionCfgRow RangedInterval; RangedInterval.Id = IntervalAttackRanged; RangedInterval.IntervalMillis = 3000; RangedInterval.SourceRef = TEXT("[测试值]");
		V.Rows.Add(IntervalAttackRanged, RangedInterval);
		FAnjiaoActionCfgRow Stand; Stand.Id = StandRanged; Stand.StandThresholdMillis = 1000; Stand.SourceRef = TEXT("[测试值]");
		V.Rows.Add(StandRanged, Stand);
		FAnjiaoActionCfgRow Combat; Combat.Id = CombatExit; Combat.CombatExitSeconds = 5; Combat.SourceRef = TEXT("[测试值]");
		V.Rows.Add(CombatExit, Combat);
		// 换装锁行（槽位→动作行映射；BODY 护甲换装动作）。
		FAnjiaoActionCfgRow SwapBody; SwapBody.Id = FName(TEXT("ACT-SWAP-LOCK-BODY")); SwapBody.Slot = static_cast<int32>(EAnjiaoSlot::BODY);
		SwapBody.SwapActionRowId = FName(TEXT("ACT-EXEC-SWAP-BODY")); SwapBody.SourceRef = TEXT("[测试值]");
		V.Rows.Add(SwapBody.Id, SwapBody);
		FAnjiaoActionCfgRow SwapExec; SwapExec.Id = FName(TEXT("ACT-EXEC-SWAP-BODY")); SwapExec.ExecSeconds = 5; SwapExec.SourceRef = TEXT("[测试值]");
		V.Rows.Add(SwapExec.Id, SwapExec);
		V.bReady = true;
		return V;
	}

	// ---- [测试值] 设施配置（含长休载体帐篷） ----
	inline FAnjiaoFacilityCfgView MakeFacilityCfg()
	{
		using namespace AnjiaoFacilityCfgIds;
		FAnjiaoFacilityCfgView V;
		auto Put = [&V](FName Id, EAnjiaoCfgKind K, FName Subject, int32 Numer, int32 Denum, int32 Lower = 0, int32 Upper = 0, int32 Seconds = 0, bool Flag = false, FName Band = NAME_None, TArray<FName> Refs = {})
		{
			FAnjiaoFacilityCfgRow R;
			R.Id = Id; R.Kind = K; R.Subject = Subject; R.Numer = Numer; R.Denum = Denum;
			R.Lower = Lower; R.Upper = Upper; R.Seconds = Seconds; R.Flag = Flag; R.Band = Band;
			R.RefRowIds = Refs; R.SourceRef = TEXT("[测试值]");
			V.Rows.Add(Id, R);
		};
		Put(StorageOrderDefault, EAnjiaoCfgKind::CAP, SubjectStorageOrder, 0, 1, 0, 0, 0, false, NAME_None, { FName(TEXT("BAG-MAIN")) });
		Put(FName(TEXT("FAC-BUILD-TENT")), EAnjiaoCfgKind::PERIOD, SubjectBuild, 0, 2000, 0, 0, 10, true, FName(TEXT("FAC-TENT")));
		Put(FName(TEXT("FAC-BUILD-BED")), EAnjiaoCfgKind::PERIOD, SubjectBuild, 0, 2000, 0, 0, 10, true, FName(TEXT("FAC-BED")));
		V.bReady = true;
		return V;
	}

	// ---- [测试值] 食物配置（代谢四参数 + 腐坏三层档） ----
	inline FAnjiaoFoodCfgView MakeFoodCfg()
	{
		using namespace AnjiaoFoodCfgIds;
		FAnjiaoFoodCfgView V;
		auto Put = [&V](FName Id, EAnjiaoCfgKind K, FName Subject, int32 Numer, int32 Denum, FName Band = NAME_None, int32 Lower = 0, int32 Upper = 0)
		{
			FAnjiaoFoodCfgRow R;
			R.Id = Id; R.Kind = K; R.Subject = Subject; R.Numer = Numer; R.Denum = Denum; R.Band = Band;
			R.Lower = Lower; R.Upper = Upper; R.SourceRef = TEXT("[测试值]");
			V.Rows.Add(Id, R);
		};
		Put(FName(TEXT("FOOD-METAB-BASE")), EAnjiaoCfgKind::CAP, SubjectMetab, 40, 1, MetabBase);
		Put(FName(TEXT("FOOD-METAB-DAYSHARE")), EAnjiaoCfgKind::MULT, SubjectMetab, 1000, 1000, MetabDayShare);
		Put(FName(TEXT("FOOD-METAB-LONGREST")), EAnjiaoCfgKind::MULT, SubjectMetab, 500, 1000, MetabLongRest);
		Put(FName(TEXT("FOOD-METAB-CAP")), EAnjiaoCfgKind::CAP, SubjectMetab, 80, 1, MetabCap);
		Put(FName(TEXT("FOOD-BAND-SPOIL-FRESH")), EAnjiaoCfgKind::BAND_EDGE, SubjectSpoilBand, 0, 1, SpoilBandFresh, 667, 1000);
		Put(FName(TEXT("FOOD-BAND-SPOIL-NEAR")), EAnjiaoCfgKind::BAND_EDGE, SubjectSpoilBand, 0, 1, SpoilBandNearExpiry, 334, 666);
		Put(FName(TEXT("FOOD-BAND-SPOIL-ROTTEN")), EAnjiaoCfgKind::BAND_EDGE, SubjectSpoilBand, 0, 1, SpoilBandRotten, 0, 333);
		V.bReady = true;
		return V;
	}

	// ---- [测试值] 生态配置（尸体四档 + 失温四档 + 采集再生） ----
	inline FAnjiaoEcoCfgView MakeEcoCfg()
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
		Put(FName(TEXT("ECO-STAGE-FRESH")), EAnjiaoCfgKind::BAND_EDGE, SubjectCorpseStage, 0, 1, 667, 1000, 0, false, StageFresh);
		Put(FName(TEXT("ECO-STAGE-PENDING")), EAnjiaoCfgKind::BAND_EDGE, SubjectCorpseStage, 0, 1, 334, 666, 0, false, StagePendingRot);
		Put(FName(TEXT("ECO-STAGE-ROTTEN")), EAnjiaoCfgKind::BAND_EDGE, SubjectCorpseStage, 0, 1, 1, 333, 0, false, StageRotten);
		Put(FName(TEXT("ECO-STAGE-BONES")), EAnjiaoCfgKind::BAND_EDGE, SubjectCorpseStage, 0, 1, -1000, 0, 0, false, StageBones);
		Put(DemandTemperateComfort, EAnjiaoCfgKind::CAP, SubjectThermal, 0, 1, 0, 1, 0, false, ThermalDemand);
		Put(BandSlight, EAnjiaoCfgKind::BAND_EDGE, SubjectThermal, 0, 1, -1, 0, 0, false, ThermalBand);
		Put(BandMild, EAnjiaoCfgKind::BAND_EDGE, SubjectThermal, 0, 1, -3, -2, 0, false, ThermalBand);
		Put(BandSevere, EAnjiaoCfgKind::BAND_EDGE, SubjectThermal, 0, 1, -5, -4, 0, false, ThermalBand);
		Put(BandFrostbite, EAnjiaoCfgKind::BAND_EDGE, SubjectThermal, 0, 1, -1000, -6, 0, false, ThermalBand);
		Put(FName(TEXT("ECO-REGEN-BERRY")), EAnjiaoCfgKind::PERIOD, SubjectRegen, 0, 1, 0, 0, AnjiaoTimeRules::DayLengthSimSeconds, false, NAME_None, { FName(TEXT("CRE-BERRY")) });
		// 尸体 span 五体型 + 狼尸体映射 + 狼种群行（击杀链被引用行须补全，C10 教训）。
		Put(FName(TEXT("ECO-SPAN-CORPSE-MEDIUM")), EAnjiaoCfgKind::PERIOD, SubjectCorpseSpan, 0, 1, 0, 0, 3 * AnjiaoTimeRules::DayLengthSimSeconds, false, SpanMedium);
		Put(FName(TEXT("ECO-CORPSE-ROW-WOLF")), EAnjiaoCfgKind::CAP, SubjectCorpseRow, 0, 1, 0, 0, 0, false, FName(TEXT("CRE-WOLF")), { FName(TEXT("ITEM-WOLF-CORPSE")) });
		const FName Wolf = FName(TEXT("CRE-WOLF"));
		Put(FName(TEXT("ECO-SPAWN-CAP-WOLF")), EAnjiaoCfgKind::CAP, SubjectSpawn, 5, 1, 0, 0, 0, false, SpawnCap, { Wolf });
		Put(FName(TEXT("ECO-SPAWN-PERIOD-WOLF")), EAnjiaoCfgKind::PERIOD, SubjectSpawn, 0, 1, 0, 0, AnjiaoTimeRules::DayLengthSimSeconds, false, SpawnPeriod, { Wolf });
		Put(FName(TEXT("ECO-SPAWN-WINDOW-WOLF")), EAnjiaoCfgKind::PERIOD, SubjectSpawn, 0, 1, 0, 0, AnjiaoTimeRules::DayLengthSimSeconds, false, SpawnWindow, { Wolf });
		Put(FName(TEXT("ECO-SPAWN-THRESHOLD-WOLF")), EAnjiaoCfgKind::MULT, SubjectSpawn, 600, 1000, 0, 0, 0, false, SpawnThreshold, { Wolf });
		Put(FName(TEXT("ECO-SPAWN-DURATION-WOLF")), EAnjiaoCfgKind::PERIOD, SubjectSpawn, 0, 1, 0, 0, 2 * AnjiaoTimeRules::DayLengthSimSeconds, false, SpawnDuration, { Wolf });
		Put(FName(TEXT("ECO-SPAWN-MULT-WOLF")), EAnjiaoCfgKind::MULT, SubjectSpawn, 2, 1, 0, 0, 0, false, SpawnMult, { Wolf });
		V.bReady = true;
		return V;
	}

	// ---- [测试值] 法术配置（CD 三类 + 专注阈值 + 记忆 + 环位上限） ----
	inline FAnjiaoMgcCfgView MakeMgcCfg()
	{
		using namespace AnjiaoMgcCfgIds;
		FAnjiaoMgcCfgView V;
		auto Put = [&V](FName Id, EAnjiaoCfgKind K, FName Subject, int32 Numer, int32 Denum, int32 Seconds = 0, FName Band = NAME_None)
		{
			FAnjiaoMgcCfgRow R;
			R.Id = Id; R.Kind = K; R.Subject = Subject; R.Numer = Numer; R.Denum = Denum; R.Seconds = Seconds; R.Band = Band;
			R.SourceRef = TEXT("[测试值]");
			V.Rows.Add(Id, R);
		};
		Put(FName(TEXT("MGC-CD-CANTRIP")), EAnjiaoCfgKind::PERIOD, SubjectCd, 0, 1, 2, CdCantrip);
		Put(FName(TEXT("MGC-CD-SPELL")), EAnjiaoCfgKind::PERIOD, SubjectCd, 0, 1, 20, CdSpell);
		Put(FName(TEXT("MGC-CD-REACTION")), EAnjiaoCfgKind::PERIOD, SubjectCd, 0, 1, 20, CdReaction);
		Put(FName(TEXT("MGC-CONC-THRESHOLD")), EAnjiaoCfgKind::MULT, SubjectConcentration, 200, 1000, 0, ConcentrationThreshold);
		Put(FName(TEXT("MGC-CONC-DCFLOOR")), EAnjiaoCfgKind::CAP, SubjectConcentration, 10, 1, 0, ConcentrationDcFloor);
		Put(FName(TEXT("MGC-MEMORIZE-BONUS")), EAnjiaoCfgKind::CAP, SubjectMemorize, 4, 1, 0, MemorizeBonus);
		// 战士无环位（CasterKind NONE）；环位上限行供施法者测试用。
		for (int32 Ring = 1; Ring <= 6; ++Ring)
		{
			Put(FAnjiaoMgcCfgView::SlotCapRowId(1, Ring), EAnjiaoCfgKind::CAP, SubjectSlotCap, Ring == 1 ? 2 : 0, 1);
		}
		V.bReady = true;
		return V;
	}

	// ---- [测试值] 地牢配置（INS/DEATH 已决 + GEN/ROOM/EXIT 结构行） ----
	inline FAnjiaoDunCfgView MakeDunCfg()
	{
		using namespace AnjiaoDunCfgIds;
		FAnjiaoDunCfgView V;
		auto Put = [&V](FName Id, EAnjiaoCfgKind K, FName Subject, FName Band, int32 Numer, int32 Denum, int32 Lower = 0, int32 Upper = 0, int32 Seconds = 0)
		{
			FAnjiaoDunCfgRow R;
			R.Id = Id; R.Kind = K; R.Subject = Subject; R.Band = Band; R.Numer = Numer; R.Denum = Denum;
			R.Lower = Lower; R.Upper = Upper; R.Seconds = Seconds; R.SourceRef = TEXT("[测试值]");
			V.Rows.Add(Id, R);
		};
		Put(RowLifeFixed, EAnjiaoCfgKind::CAP, SubjectInsLife, InsLifeFixed, 200, 1);
		Put(RowLifeSurcharge, EAnjiaoCfgKind::CAP, SubjectInsLife, InsLifeSurcharge, 300, 1);
		Put(RowLifeRatio, EAnjiaoCfgKind::MULT, SubjectInsLife, InsLifeRatio, 130, 1000);
		Put(RowLifeWindow, EAnjiaoCfgKind::PERIOD, SubjectInsLife, InsLifeWindow, 2, 1, 0, 0, 2);
		Put(RowEquipRatio1, EAnjiaoCfgKind::MULT, SubjectInsEquip, InsEquipRatio1, 80, 1000);
		Put(RowEquipRatio2, EAnjiaoCfgKind::MULT, SubjectInsEquip, InsEquipRatio2, 150, 1000);
		Put(RowEquipCountCap, EAnjiaoCfgKind::CAP, SubjectInsEquip, InsEquipCountCap, 2, 1);
		Put(RowDeathPenaltyBase, EAnjiaoCfgKind::MULT, SubjectDeath, DeathPenaltyBase, 200, 1000);
		Put(RowDeathPenaltyStep, EAnjiaoCfgKind::MULT, SubjectDeath, DeathPenaltyStep, 100, 1000);
		Put(RowGenRooms, EAnjiaoCfgKind::BAND_EDGE, SubjectGen, FName(TEXT("ROOMS")), 0, 1, 5, 8);
		Put(RowRoomPool, EAnjiaoCfgKind::CAP, SubjectRoom, FName(TEXT("POOL")), 0, 1);
		Put(RowExitEntry, EAnjiaoCfgKind::CAP, SubjectExit, ExitKindEntry, 0, 1);
		Put(RowExitDeep, EAnjiaoCfgKind::CAP, SubjectExit, ExitKindDeep, 0, 1);
		V.bReady = true;
		return V;
	}

	// ---- 全栈夹具（独立时钟 + 各子系统 + 角色 + 存档） ----
	struct FFixture
	{
		TStrongObjectPtr<UGameInstance> Host;
		TStrongObjectPtr<UAnjiaoClockSubsystem> Clock;
		TStrongObjectPtr<UWorld> World;
		TStrongObjectPtr<UAnjiaoPressureTickService> Pressure;
		TStrongObjectPtr<UAnjiaoCharacterComponent> Char;
		TStrongObjectPtr<UAnjiaoProgressionComponent> Prog;
		TStrongObjectPtr<UAnjiaoDamageableComponent> Dmg;
		TStrongObjectPtr<UAnjiaoItemSubsystem> Item;
		TStrongObjectPtr<UAnjiaoCombatSubsystem> Combat;
		TStrongObjectPtr<UAnjiaoActionGateSubsystem> Gate;
		TStrongObjectPtr<UAnjiaoFacilitySubsystem> Facility;
		TStrongObjectPtr<UAnjiaoFoodSubsystem> Food;
		TStrongObjectPtr<UAnjiaoEcoSubsystem> Eco;
		TStrongObjectPtr<UAnjiaoMagicSubsystem> Magic;
		TStrongObjectPtr<UAnjiaoDungeonSubsystem> Dun;
		TStrongObjectPtr<UAnjiaoWorldIndexSubsystem> WorldIndex;
		TStrongObjectPtr<UAnjiaoSaveWorldBridge> Bridge;
		TStrongObjectPtr<UAnjiaoSaveSubsystem> Save;
		FTestContent Content;
		FString TempDir;
		bool bCombatBlocks = false;

		void Setup(bool bWithSave = false)
		{
			Host.Reset(NewObject<UGameInstance>(GetTransientPackage()));
			Clock.Reset(NewObject<UAnjiaoClockSubsystem>(Host.Get()));
			Clock->InitializeWithCalendarForTest(MakeCalendar());
			World.Reset(NewObject<UWorld>(GetTransientPackage()));

			// 内容：起始装备（长剑/短弓/箭矢/皮甲/小刀/干粮/水袋/火把/绷带）+ 浆果节点 + 狼。
			PutItem(Content, FName(TEXT("ITEM-LONGSWORD")), EAnjiaoItemCategory::WEAPON, 1.5, 100);
			PutItem(Content, FName(TEXT("ITEM-SHORTBOW")), EAnjiaoItemCategory::WEAPON, 1.0, 100);
			PutItem(Content, FName(TEXT("ITEM-ARROW")), EAnjiaoItemCategory::OTHER, 0.05, 0, 99);
			PutItem(Content, FName(TEXT("ITEM-LEATHER-ARMOR")), EAnjiaoItemCategory::ARMOR, 5.0, 100);
			PutItem(Content, FName(TEXT("ITEM-KNIFE-DT1")), EAnjiaoItemCategory::TOOL, 0.5, 100);
			PutItem(Content, FName(TEXT("ITEM-RATION")), EAnjiaoItemCategory::FOOD, 0.3, 0, 99);
			PutItem(Content, FName(TEXT("ITEM-WATERSKIN")), EAnjiaoItemCategory::OTHER, 1.0, 0);
			PutItem(Content, FName(TEXT("ITEM-TORCH")), EAnjiaoItemCategory::OTHER, 0.5, 0, 99);
			PutItem(Content, FName(TEXT("ITEM-BANDAGE")), EAnjiaoItemCategory::OTHER, 0.1, 0, 99);
			// 起始装备标签（创建链遍历用）。
			for (FName Id : { FName(TEXT("ITEM-LONGSWORD")), FName(TEXT("ITEM-SHORTBOW")), FName(TEXT("ITEM-LEATHER-ARMOR")),
				FName(TEXT("ITEM-KNIFE-DT1")), FName(TEXT("ITEM-WATERSKIN")) })
			{
				Content.Snap.Items[Id].Tags.Add(FName(TEXT("起始")));
			}
			Content.Snap.Items[FName(TEXT("ITEM-ARROW"))].Tags.Add(FName(TEXT("起始")));
			Content.Snap.Items[FName(TEXT("ITEM-RATION"))].Tags.Add(FName(TEXT("起始")));
			Content.Snap.Items[FName(TEXT("ITEM-TORCH"))].Tags.Add(FName(TEXT("起始")));
			Content.Snap.Items[FName(TEXT("ITEM-BANDAGE"))].Tags.Add(FName(TEXT("起始")));
			// 皮甲装备行（AC 11 + 敏捷）。
			FAnjiaoEquipmentRow Armor; Armor.RowId = FName(TEXT("ITEM-LEATHER-ARMOR")); Armor.Slot = EAnjiaoSlot::BODY; Armor.AcBonus = 11;
			Content.Snap.Equipment.Add(Armor.RowId, Armor);
			// 浆果节点 + 狼（采集/战斗链用）。
			FAnjiaoCreatureRow Berry; Berry.RowId = FName(TEXT("CRE-BERRY")); Berry.BodySize = EAnjiaoBodySize::TINY;
			FAnjiaoDropEntry BerryDrop; BerryDrop.ItemRowId = FName(TEXT("ITEM-BERRY")); BerryDrop.Count = 1; Berry.Drops.Add(BerryDrop);
			Content.Snap.Creatures.Add(Berry.RowId, Berry);
			PutItem(Content, FName(TEXT("ITEM-BERRY")), EAnjiaoItemCategory::FOOD, 0.2, 0, 99);
			FAnjiaoCreatureRow Wolf; Wolf.RowId = FName(TEXT("CRE-WOLF")); Wolf.BodySize = EAnjiaoBodySize::MEDIUM;
			Wolf.MaxHp = 20; Wolf.BaseAc = 12; Wolf.Hostility = FName(TEXT("HOSTILE-ACTIVE"));
			FAnjiaoDropEntry Meat; Meat.ItemRowId = FName(TEXT("ITEM-MEAT")); Meat.Count = 1; Wolf.Drops.Add(Meat);
			Content.Snap.Creatures.Add(Wolf.RowId, Wolf);
			PutItem(Content, FName(TEXT("ITEM-MEAT")), EAnjiaoItemCategory::FOOD, 1.0, 0);
			PutItem(Content, FName(TEXT("ITEM-WOLF-CORPSE")), EAnjiaoItemCategory::RAW_MATERIAL, 20.0, 0);
			Content.Snap.Items[FName(TEXT("ITEM-WOLF-CORPSE"))].SourceRowIds.Add(FName(TEXT("CRE-WOLF")));
			// 帐篷设施行（长休载体）。
			FAnjiaoFacilityRow Tent; Tent.RowId = FName(TEXT("FAC-TENT")); Tent.FootprintCells = FIntPoint(2, 2);
			Tent.BuildWorkSeconds = 10; Tent.FacilityCategory = EAnjiaoFacilityCategory::STRUCTURE;
			Content.Snap.Facilities.Add(Tent.RowId, Tent);
			// 木床设施行（长休载体高档；内容导入批分档测试用）。
			FAnjiaoFacilityRow Bed; Bed.RowId = FName(TEXT("FAC-BED")); Bed.FootprintCells = FIntPoint(2, 2);
			Bed.BuildWorkSeconds = 10; Bed.FacilityCategory = EAnjiaoFacilityCategory::STRUCTURE;
			Content.Snap.Facilities.Add(Bed.RowId, Bed);

			// 角色（免构造 Actor）+ 压力服务。
			Pressure.Reset(NewObject<UAnjiaoPressureTickService>(World.Get()));
			Pressure->InitializeWithConfigForTest(MakePressureCfg(), Clock.Get());
			Char.Reset(NewObject<UAnjiaoCharacterComponent>(GetTransientPackage()));
			FAnjiaoCharacterAttributes Attr;
			Attr.BaseScores.Add(EAnjiaoAbility::STR, 10);
			Attr.BaseScores.Add(EAnjiaoAbility::DEX, 10);
			Attr.BaseScores.Add(EAnjiaoAbility::CON, 10);
			Attr.BaseScores.Add(EAnjiaoAbility::INT, 10);
			Attr.BaseScores.Add(EAnjiaoAbility::WIS, 10);
			Attr.BaseScores.Add(EAnjiaoAbility::CHA, 10);
			FAnjiaoPressures Press;
			Press.CurrentValues.Add(EAnjiaoPressureId::HUNGER, 100);
			Press.CurrentValues.Add(EAnjiaoPressureId::VIGOR, 100);
			Press.CurrentValues.Add(EAnjiaoPressureId::SANITY, 100);
			Char->InitializeForTest(MakePressureCfg(), MoveTemp(Attr), MoveTemp(Press));
			Pressure->RegisterCharacter(Char.Get());

			// 成长组件。
			Prog.Reset(NewObject<UAnjiaoProgressionComponent>(GetTransientPackage()));
			FAnjiaoClsProgression P; P.ClassRowId = AnjiaoClsCfgIds::ClassFighter; P.Level = 1; P.XpTotal = 0;
			Prog->InitializeForTest(MakeClsCfg(), MoveTemp(P));
			Prog->SetSimSecondsResolver([this]() -> int64 { return Clock->GetSimSeconds(); });
			Prog->SetPointsRequestSink([this](int32 Delta, FName Cause) { Char->GrantDistributablePoints(Delta, Cause); });
			Prog->SetAllocatePointSink([this](EAnjiaoAbility A, int32 S) -> bool { return Char->ConsumeDistributablePoint(A, S); });

			// 物品 + 战斗 + 可伤。
			Item.Reset(NewObject<UAnjiaoItemSubsystem>(World.Get()));
			Item->InitializeWithConfigForTest(MakeItemCfg(), Clock.Get(), &Content);
			Item->SetSimSecondsResolver([this]() -> int64 { return Clock->GetSimSeconds(); });
			Item->RegisterCharacter(Char.Get());
			Combat.Reset(NewObject<UAnjiaoCombatSubsystem>(World.Get()));
			Combat->InitializeWithConfigForTest(MakeCombatCfg(), 20261115);
			Dmg.Reset(NewObject<UAnjiaoDamageableComponent>(GetTransientPackage()));
			Dmg->InitializeIdentity(FName(TEXT("PLAYER")), 1);
			Dmg->SetMaxHpResolver([this]() -> int32
			{
				const FAnjiaoLevelReadout Level = Prog->GetLevelReadout();
				const int32 Fixed = Prog->HpFixedPerLevel(Level.ClassRowId);
				const int32 ConMod = AnjiaoAttributeRules::AbilityModifierOf(Char->GetAbilityScore(EAnjiaoAbility::CON));
				const int32 StrMod = AnjiaoAttributeRules::AbilityModifierOf(Char->GetAbilityScore(EAnjiaoAbility::STR));
				return AnjiaoAttributeRules::MaxHpOf(Level.Level, Fixed, ConMod, StrMod) + Char->GetMaxHpModifierTotalAt(Clock->GetSimSeconds());
			});
			Dmg->SetSimSecondsResolver([this]() -> int64 { return Clock->GetSimSeconds(); });
			Dmg->InitializeCurrentHp(Dmg->GetMaxHp());
			Combat->RegisterDamageable(Dmg.Get());

			// 角色接缝（等级/固定值/治疗/归零扣血）。
			Char->SetLevelResolver([this]() -> int32 { return Prog->GetLevelReadout().Level; });
			Char->SetHitDieFixedResolver([this]() -> int32 { return Prog->HpFixedPerLevel(Prog->GetLevelReadout().ClassRowId); });
			Char->SetHealSink([this](int32 Amt) { Dmg->ApplyHpDelta(Amt, FName(TEXT("REST-HEAL"))); });
			Char->SetDamageSink([this](int32 Amt)
			{
				FAnjiaoDamageRequest Req; Req.Expr.Count = 0; Req.Type = EAnjiaoDamageType::INTERNAL_FAILURE;
				Req.FlatBonus = Amt; Req.SourceRowId = FName(TEXT("HUNGER")); Dmg->ApplyDamage(Req);
			});

			// 门控。
			Gate.Reset(NewObject<UAnjiaoActionGateSubsystem>(World.Get()));
			Gate->InitializeForTest(MakeActionCfg(), Clock.Get());
			Gate->SetCharacterApi(Char.Get());
			Gate->SetClsApi(Prog.Get());
			Gate->SetItemApi(Item.Get());
			// T1 provider 注册（同生产装配根 / C8 夹具口径）：执行窗口截止参与时钟边界集，
			// 快进与逐帧同链解锁（GWT-INP-04/09）；漏注册 ⇒ 快进不解锁、存档面带进行中动作。
			TWeakObjectPtr<UAnjiaoActionGateSubsystem> WeakGate(Gate.Get());
			FAnjiaoActionTickProvider ActionProvider;
			ActionProvider.GetNextDue = [WeakGate]() -> int64
			{
				UAnjiaoActionGateSubsystem* G = WeakGate.Get();
				return G ? G->GetNextActionDue() : MAX_int64;
			};
			ActionProvider.SettleTo = [WeakGate](int64 S)
			{
				if (UAnjiaoActionGateSubsystem* G = WeakGate.Get()) { G->SettleActionTo(S); }
			};
			Clock->RegisterActionTickProvider(MoveTemp(ActionProvider));

			// 设施 + 食物 + 生态 + 法术 + 地牢。
			Facility.Reset(NewObject<UAnjiaoFacilitySubsystem>(World.Get()));
			Facility->SetClock(Clock.Get()); Facility->SetItemApi(Item.Get()); Facility->SetContentApi(&Content);
			Facility->SetCharacterApi(Char.Get());
			Facility->InitializeWithConfigForTest(MakeFacilityCfg(), Clock.Get(), &Content, Item.Get());
			Food.Reset(NewObject<UAnjiaoFoodSubsystem>(World.Get()));
			Food->SetClock(Clock.Get()); Food->SetItemApi(Item.Get()); Food->SetFacilityApi(Facility.Get());
			Food->SetContentApi(&Content); Food->SetCharacterApi(Char.Get());
			Food->InitializeWithConfigForTest(MakeFoodCfg(), Clock.Get(), &Content, Item.Get(), Facility.Get());
			Eco.Reset(NewObject<UAnjiaoEcoSubsystem>(World.Get()));
			Eco->SetClock(Clock.Get()); Eco->SetItemApi(Item.Get()); Eco->SetContentApi(&Content);
			Eco->SetCharacterApi(Char.Get()); Eco->SetDiceApi(&Combat->GetDiceService().Get());
			Eco->SetChunkKeyResolver([](FAnjiaoCellKey Cell) -> FAnjiaoChunkKey { return UAnjiaoWorldIndexSubsystem::ChunkKeyFromCell(Cell, 8); });
			Eco->InitializeWithConfigForTest(MakeEcoCfg(), Clock.Get(), &Content, Item.Get());
			Magic.Reset(NewObject<UAnjiaoMagicSubsystem>(World.Get()));
			Magic->SetClock(Clock.Get()); Magic->SetContentApi(&Content); Magic->SetCharacterApi(Char.Get());
			Magic->SetClsApi(Prog.Get()); Magic->SetDiceApi(&Combat->GetDiceService().Get());
			Magic->SetDamageableApi(Dmg.Get()); Magic->SetCombatApi(Combat.Get()); Magic->SetInputApi(Gate.Get());
			Magic->SetCharacterIdentity(FName(TEXT("PLAYER")), 1);
			Magic->InitializeWithConfigForTest(MakeMgcCfg(), Clock.Get(), &Content);
			Dun.Reset(NewObject<UAnjiaoDungeonSubsystem>(World.Get()));
			Dun->SetClock(Clock.Get()); Dun->SetContentApi(&Content); Dun->SetItemApi(Item.Get());
			Dun->SetInputApi(Gate.Get()); Dun->SetCharacterApi(Char.Get()); Dun->SetDamageableApi(Dmg.Get());
			Dun->SetClsApi(Prog.Get()); Dun->SetDiceApi(&Combat->GetDiceService().Get());
			Dun->SetCharacterIdentity(FName(TEXT("PLAYER")), 1); Dun->SetBackpackContainer(FName(TEXT("BAG-MAIN")));
			Dun->InitializeWithConfigForTest(MakeDunCfg(), Clock.Get(), &Content);

			// 休息链上游接缝。
			Char->SetFastForwardFn([this](int64 T) -> int64 { return Clock->RequestFastForward(T); });
			Char->SetCombatReadoutFn([this]() -> bool { return Gate->GetCombatStateReadout().bBlocksSave; });
			// 载体合法性 = 存在档行 PRS-MULT-REST-LONG-HP-<设施行ID>（同生产 HasRestFacility 口径，禁子串猜测）。
			auto IsCarrierInstance = [this](const FAnjiaoFacilityEntry& E) -> bool
			{
				if (E.IsRubble || E.BuildDeadlineSimSeconds >= 0) { return false; }
				const FName TierRowId = FName(*(AnjiaoPressureCfgIds::RestLongHpRatio.ToString()
					+ TEXT("-") + E.RowId.ToString()));
				return Char->GetPressureCfgViewForCarrier().FindRow(TierRowId) != nullptr;
			};
			Char->SetRestFacilityCheckFn([this, IsCarrierInstance]() -> bool
			{
				for (const FAnjiaoFacilityEntry& E : Facility->GetInstances().Instances)
				{
					if (IsCarrierInstance(E)) { return true; }
				}
				return false;
			});
			Char->SetLongRestCarrierFn([this, IsCarrierInstance]() -> FName
			{
				// 最优载体 = HP 档比例最高（同生产 GetLongRestCarrier 口径）。
				FName Best = NAME_None;
				int32 BestNumer = -1;
				for (const FAnjiaoFacilityEntry& E : Facility->GetInstances().Instances)
				{
					if (!IsCarrierInstance(E)) { continue; }
					const FName TierRowId = FName(*(AnjiaoPressureCfgIds::RestLongHpRatio.ToString()
						+ TEXT("-") + E.RowId.ToString()));
					const FAnjiaoPressureCfgRow* TierRow = Char->GetPressureCfgViewForCarrier().FindRow(TierRowId);
					if (TierRow && TierRow->Numer > BestNumer) { BestNumer = TierRow->Numer; Best = E.RowId; }
				}
				return Best;
			});
			Char->SetResetFeatureUsesFn([this](EAnjiaoRestKind K) { Prog->ResetFeatureUses(K); });
			Char->SetLongRestSlotRecoveryFn([this]() { Magic->RecoverAllSlotsLongRest(); });
			Char->SetMaxHpReadoutFn([this]() -> int32 { return Dmg->GetMaxHp(); });
			Char->SetLongRestTargetFn([this](int64 Now) -> int64
			{
				// 最近下一个拂晓（当日拂晓已过则次日；不跳过中间日锚点，GWT-REST-04 单夜口径）。
				const int32 Today = AnjiaoTimeRules::DayIndexOf(Now);
				int64 T = AnjiaoTimeRules::SimSecondsAt(Today, 6, 0);
				if (T <= Now) { T += AnjiaoTimeRules::DayLengthSimSeconds; }
				return T;
			});
			Char->SetMetabolismResolver([this]() -> FAnjiaoMetabolismParams { return Food->GetDailyMetabolism(); });

			// 换装接缝。
			Item->SetSwapBeginActionFn([this](const FAnjiaoActionIntent& I) -> FAnjiaoActionQuote { return Gate->BeginAction(I); });
			Item->SetSwapCombatReadoutFn([this]() -> bool { return Gate->GetCombatStateReadout().bBlocksSave; });
			Item->SetSwapActionRowResolver([this](EAnjiaoSlot Slot) -> FName
			{
				for (const FAnjiaoActionCfgRow* Row : Gate->GetConfigView().RowsWithPrefix(TEXT("ACT-SWAP-LOCK-")))
				{
					if (Row && Row->Slot == static_cast<int32>(Slot)) { return Row->SwapActionRowId; }
				}
				return NAME_None;
			});

			// 存档（可选）。
			if (bWithSave)
			{
				TempDir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("AnjiaoC12Tests"), FString::Printf(TEXT("fx_%d"), FMath::Rand()));
				IFileManager::Get().MakeDirectory(*TempDir, true);
				WorldIndex.Reset(NewObject<UAnjiaoWorldIndexSubsystem>(World.Get()));
				Bridge.Reset(NewObject<UAnjiaoSaveWorldBridge>(World.Get()));
				Bridge->InitializeForTest(Clock.Get(), Pressure.Get(), Item.Get(), Combat.Get(), WorldIndex.Get(),
					Gate.Get(), Prog.Get(), Facility.Get(), Food.Get(), Eco.Get(), Magic.Get(), Dun.Get());
				Save.Reset(NewObject<UAnjiaoSaveSubsystem>(Host.Get()));
				Save->InitializeForTest(TempDir, Bridge.Get(), [this](bool& bOut) -> bool { bOut = bCombatBlocks; return true; });
				Dun->SetSaveApi(Save.Get());
				Char->SetRestSaveRequestFn([this](EAnjiaoRestKind K, int64 Arrived)
				{
					Save->RequestSave(K == EAnjiaoRestKind::LONG ? EAnjiaoSaveTrigger::LONG_REST : EAnjiaoSaveTrigger::REALTIME_INTERVAL, Arrived);
				});
			}
		}

		void Teardown()
		{
			if (!TempDir.IsEmpty())
			{
				IFileManager::Get().DeleteDirectory(*TempDir, false, true);
			}
		}

		int64 Acquire(FName RowId, int32 Qty = 1)
		{
			return Item->AcquireItem(RowId, Qty, EAnjiaoQuality::NORMAL, FName(TEXT("BAG-MAIN")));
		}
	};
}

#endif // ANJIAO_C12_FIXTURE_H
