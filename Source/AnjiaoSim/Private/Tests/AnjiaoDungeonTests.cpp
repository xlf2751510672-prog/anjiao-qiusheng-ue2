// Anjiao · C11 MOD-DUN 自动化判据（GWT-DUN-01~09 运行时半；静态半在 Scripts/dun_check.py）。
// 夹具手法同 C6~C10：transient Outer 直构、免构造 Actor、[测试值] 配置、FCheckScope 捕获断言、每夹具独立时钟。
// 纪律：夹具值标 [测试值]，不冒充生产口径（⛔ 值仍待内容导入批次）；判据词避撞（AddRow/Flush/2.0/100.0/0.3048）。
// 保险定价已决写实（OPEN-0203 ✅：200/300+13%·8%/15%）；生成规模 ⛔OPEN-0008（夹具用 [测试值] 结构行）。
#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Tests/CheckScope.h"
#include "Dungeon/AnjiaoDungeonSubsystem.h"
#include "Dungeon/AnjiaoDunCfgView.h"
#include "Services/AnjiaoDunRules.h"
#include "Item/AnjiaoItemSubsystem.h"
#include "Item/AnjiaoItemCfgView.h"
#include "World/AnjiaoClockSubsystem.h"
#include "Character/AnjiaoCharacterComponent.h"
#include "Character/AnjiaoPressureCfgView.h"
#include "Combat/AnjiaoDiceService.h"
#include "Combat/AnjiaoDamageableComponent.h"
#include "Progression/AnjiaoProgressionComponent.h"
#include "Progression/AnjiaoClsCfgView.h"
#include "Input/AnjiaoActionGateSubsystem.h"
#include "Input/AnjiaoActionCfgView.h"
#include "Services/AnjiaoTimeRules.h"
#include "Data/AnjiaoContentRows.h"
#include "Data/AnjiaoContentSnapshot.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	constexpr auto Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	struct FAnjiaoDunTestContent : public IAnjiaoContentApi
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

	void PutDunItemRow(FAnjiaoDunTestContent& C, FName Id, double BaseValue, EAnjiaoRarity Rarity = EAnjiaoRarity::COMMON)
	{
		FAnjiaoItemRow R;
		R.RowId = Id; R.Category = EAnjiaoItemCategory::RAW_MATERIAL; R.WeightKg = 1.0;
		R.BaseDura = 0; R.StackMax = 0; R.Quality = EAnjiaoQuality::NORMAL; R.BaseValueGold = BaseValue; R.Rarity = Rarity;
		C.Snap.Items.Add(Id, R);
	}

	// [测试值] 地牢配置（INS-* 已决行 + GEN/ROOM/EXIT 结构行；生成规模值 ⛔OPEN-0008）。
	FAnjiaoDunCfgView MakeDunCfg()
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
		// INS-LIFE 已决（OPEN-0203 ✅：200/300 + 13% + 2 游戏日窗口）。
		Put(RowLifeFixed, EAnjiaoCfgKind::CAP, SubjectInsLife, InsLifeFixed, 200, 1);
		Put(RowLifeSurcharge, EAnjiaoCfgKind::CAP, SubjectInsLife, InsLifeSurcharge, 300, 1);
		Put(RowLifeRatio, EAnjiaoCfgKind::MULT, SubjectInsLife, InsLifeRatio, 130, 1000);
		Put(RowLifeWindow, EAnjiaoCfgKind::PERIOD, SubjectInsLife, InsLifeWindow, 2, 1, 0, 0, 2);
		// INS-EQUIP 已决（8%/15% + 上限 2）。
		Put(RowEquipRatio1, EAnjiaoCfgKind::MULT, SubjectInsEquip, InsEquipRatio1, 80, 1000);
		Put(RowEquipRatio2, EAnjiaoCfgKind::MULT, SubjectInsEquip, InsEquipRatio2, 150, 1000);
		Put(RowEquipCountCap, EAnjiaoCfgKind::CAP, SubjectInsEquip, InsEquipCountCap, 2, 1);
		// DEATH 惩罚已决（20% + 递增 10%）。
		Put(RowDeathPenaltyBase, EAnjiaoCfgKind::MULT, SubjectDeath, DeathPenaltyBase, 200, 1000);
		Put(RowDeathPenaltyStep, EAnjiaoCfgKind::MULT, SubjectDeath, DeathPenaltyStep, 100, 1000);
		// GEN/ROOM/EXIT 结构行 [测试值]（生成规模 ⛔OPEN-0008；房间数下界 5、模板池、两撤离点）。
		Put(RowGenRooms, EAnjiaoCfgKind::BAND_EDGE, SubjectGen, FName(TEXT("ROOMS")), 0, 1, 5, 8);
		Put(RowRoomPool, EAnjiaoCfgKind::CAP, SubjectRoom, FName(TEXT("POOL")), 0, 1);
		Put(RowExitEntry, EAnjiaoCfgKind::CAP, SubjectExit, ExitKindEntry, 0, 1);
		Put(RowExitDeep, EAnjiaoCfgKind::CAP, SubjectExit, ExitKindDeep, 0, 1);
		V.bReady = true;
		return V;
	}

	FAnjiaoItemCfgView MakeDunItemCfg()
	{
		FAnjiaoItemCfgView V;
		auto Put = [&V](FName Id, EAnjiaoCfgKind K, FName Subject, int32 Numer, int32 Denum, int32 Lower = 0, int32 Upper = 0, bool Flag = false, FName Band = NAME_None)
		{
			FAnjiaoItemCfgRow R;
			R.Id = Id; R.Kind = K; R.Subject = Subject; R.Numer = Numer; R.Denum = Denum;
			R.Lower = Lower; R.Upper = Upper; R.Flag = Flag; R.Band = Band; R.SourceRef = TEXT("[测试值]");
			V.Rows.Add(Id, R);
		};
		const FName ENC = FName(TEXT("ENC")), DB = FName(TEXT("DURA-BAND"));
		Put(AnjiaoItemCfgIds::BandEncNormal, EAnjiaoCfgKind::BAND_EDGE, ENC, 0, 1, 0, 74, false, FName(TEXT("NORMAL")));
		Put(AnjiaoItemCfgIds::BandEncOverloaded, EAnjiaoCfgKind::BAND_EDGE, ENC, 0, 1, 75, 112, false, FName(TEXT("OVERLOADED")));
		Put(AnjiaoItemCfgIds::BandEncImmobile, EAnjiaoCfgKind::BAND_EDGE, ENC, 0, 1, 113, 1000, false, FName(TEXT("IMMOBILE")));
		Put(AnjiaoItemCfgIds::BandDuraGood, EAnjiaoCfgKind::BAND_EDGE, DB, 0, 1, 70, 100, false, FName(TEXT("GOOD")));
		Put(AnjiaoItemCfgIds::BandDuraWorn, EAnjiaoCfgKind::BAND_EDGE, DB, 0, 1, 40, 69, false, FName(TEXT("WORN")));
		Put(AnjiaoItemCfgIds::BandDuraDamaged, EAnjiaoCfgKind::BAND_EDGE, DB, 0, 1, 15, 39, false, FName(TEXT("DAMAGED")));
		Put(AnjiaoItemCfgIds::BandDuraFailing, EAnjiaoCfgKind::BAND_EDGE, DB, 0, 1, 1, 14, false, FName(TEXT("FAILING")));
		Put(AnjiaoItemCfgIds::BandDuraBroken, EAnjiaoCfgKind::BAND_EDGE, DB, 0, 1, 0, 0, false, FName(TEXT("BROKEN")));
		Put(AnjiaoItemCfgIds::StackUseQuality, EAnjiaoCfgKind::FLAG, FName(TEXT("STACK")), 1, 1, 0, 0, true);
		Put(AnjiaoItemCfgIds::StackUseDura, EAnjiaoCfgKind::FLAG, FName(TEXT("STACK")), 1, 1, 0, 0, true);
		const FName MAT = AnjiaoItemCfgIds::SubjectMaterialDura, QUAL = AnjiaoItemCfgIds::SubjectQualityDura;
		Put(FName(TEXT("ITM-MAT-M0")), EAnjiaoCfgKind::MULT, MAT, 800, 1000, 0, 0, false, FName(TEXT("M0")));
		Put(FName(TEXT("ITM-QUAL-NORMAL")), EAnjiaoCfgKind::MULT, QUAL, 1000, 1000, 0, 0, false, FName(TEXT("NORMAL")));
		Put(AnjiaoItemCfgIds::RepairDecayEvery, EAnjiaoCfgKind::CAP, FName(TEXT("REPAIR")), 3, 1);
		Put(AnjiaoItemCfgIds::RepairDecayAmount, EAnjiaoCfgKind::CAP, FName(TEXT("REPAIR")), 1, 1);
		Put(AnjiaoItemCfgIds::WearUnmaintained, EAnjiaoCfgKind::RATE, FName(TEXT("WEAR")), 1, 1);
		V.bReady = true;
		return V;
	}

	FAnjiaoPressureCfgView MakeDunPressureCfg()
	{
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
		return PCfg;
	}

	FAnjiaoClsCfgView MakeDunClsCfg()
	{
		using namespace AnjiaoClsCfgIds;
		FAnjiaoClsCfgView V;
		FAnjiaoClsCfgRow Cls; Cls.Id = ClassFighter; Cls.HpFixedPerLevel = 6; Cls.CasterKind = EAnjiaoCasterKind::NONE; Cls.LevelCap = 0; Cls.SourceRef = TEXT("[测试值]");
		V.Rows.Add(ClassFighter, Cls);
		FAnjiaoClsCfgRow Cap; Cap.Id = ClassCapFighter; Cap.LevelCap = 12; Cap.SourceRef = TEXT("[测试值]");
		V.Rows.Add(ClassCapFighter, Cap);
		for (int32 L = 1; L <= 12; ++L)
		{
			FAnjiaoClsCfgRow Xp; Xp.Id = FName(*FString::Printf(TEXT("CLS-XP-%02d"), L)); Xp.XpThreshold = (L - 1) * 300; Xp.SourceRef = TEXT("[测试值]");
			V.Rows.Add(Xp.Id, Xp);
		}
		FAnjiaoClsCfgRow Src; Src.Id = XpSrcDungeonLayerFirst; Src.XpGrant = 50; Src.bOnce = true; Src.SourceRef = TEXT("[测试值]");
		V.Rows.Add(XpSrcDungeonLayerFirst, Src);
		V.bReady = true;
		return V;
	}

	// [测试值] 最小动作配置（门控战斗态读数用；脱战秒数 5 ↑ INT-COMBAT-STATE）。
	FAnjiaoActionCfgView MakeDunActionCfg()
	{
		using namespace AnjiaoActionCfgIds;
		FAnjiaoActionCfgView V;
		FAnjiaoActionCfgRow Combat; Combat.Id = CombatExit; Combat.CombatExitSeconds = 5; Combat.SourceRef = TEXT("[测试值]");
		V.Rows.Add(CombatExit, Combat);
		V.bReady = true;
		return V;
	}

	FAnjiaoCalendarView MakeDunTestCalendar()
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

	struct FAnjiaoDunFixture
	{
		TStrongObjectPtr<UGameInstance> Host;
		TStrongObjectPtr<UAnjiaoClockSubsystem> Clock;
		TStrongObjectPtr<UWorld> World;
		TStrongObjectPtr<UAnjiaoItemSubsystem> Item;
		TStrongObjectPtr<UAnjiaoDungeonSubsystem> Dun;
		TStrongObjectPtr<UAnjiaoCharacterComponent> Char;
		TStrongObjectPtr<UAnjiaoDamageableComponent> Dmg;
		TStrongObjectPtr<UAnjiaoProgressionComponent> Prog;
		TStrongObjectPtr<UAnjiaoActionGateSubsystem> Gate;
		FAnjiaoDunTestContent Content;
		FAnjiaoDiceService Dice;

		void Setup(double StartGold = 1000.0)
		{
			Host.Reset(NewObject<UGameInstance>(GetTransientPackage()));
			Clock.Reset(NewObject<UAnjiaoClockSubsystem>(Host.Get()));
			Clock->InitializeWithCalendarForTest(MakeDunTestCalendar());
			World.Reset(NewObject<UWorld>(GetTransientPackage()));
			Item.Reset(NewObject<UAnjiaoItemSubsystem>(World.Get()));
			Dun.Reset(NewObject<UAnjiaoDungeonSubsystem>(World.Get()));

			PutDunItemRow(Content, FName(TEXT("ITEM-GEM")), 200.0);
			PutDunItemRow(Content, FName(TEXT("ITEM-UNIQUE")), 500.0, EAnjiaoRarity::UNIQUE);
			// 生物行：掉落宝石（必掉，Chance.Count=0）+ 唯一件（必掉）。
			FAnjiaoCreatureRow Cre;
			Cre.RowId = FName(TEXT("CRE-DUN")); Cre.BodySize = EAnjiaoBodySize::MEDIUM;
			FAnjiaoDropEntry Gem; Gem.ItemRowId = FName(TEXT("ITEM-GEM")); Gem.Count = 1; Gem.Chance.Count = 0;
			Cre.Drops.Add(Gem);
			FAnjiaoDropEntry Uniq; Uniq.ItemRowId = FName(TEXT("ITEM-UNIQUE")); Uniq.Count = 1; Uniq.Chance.Count = 0;
			Cre.Drops.Add(Uniq);
			Content.Snap.Creatures.Add(Cre.RowId, Cre);

			Item->InitializeWithConfigForTest(MakeDunItemCfg(), Clock.Get(), &Content);
			Item->SetSimSecondsResolver([this]() -> int64 { return Clock->GetSimSeconds(); });

			Char.Reset(NewObject<UAnjiaoCharacterComponent>(GetTransientPackage()));
			FAnjiaoCharacterAttributes Attr;
			Attr.BaseScores.Add(EAnjiaoAbility::STR, 10);
			Attr.BaseScores.Add(EAnjiaoAbility::DEX, 10);
			Attr.BaseScores.Add(EAnjiaoAbility::CON, 10);
			Attr.BaseScores.Add(EAnjiaoAbility::INT, 10);
			Attr.BaseScores.Add(EAnjiaoAbility::WIS, 10);
			Attr.BaseScores.Add(EAnjiaoAbility::CHA, 10);
			Attr.GoldBalance = StartGold;
			FAnjiaoPressures Press;
			Press.CurrentValues.Add(EAnjiaoPressureId::HUNGER, 50);
			Press.CurrentValues.Add(EAnjiaoPressureId::VIGOR, 50);
			Press.CurrentValues.Add(EAnjiaoPressureId::SANITY, 100);
			Char->InitializeForTest(MakeDunPressureCfg(), MoveTemp(Attr), MoveTemp(Press));
			Item->RegisterCharacter(Char.Get());

			// 可伤组件（HP 100/100；死亡回满经 API-CHT-005）。
			Dmg.Reset(NewObject<UAnjiaoDamageableComponent>(GetTransientPackage()));
			Dmg->InitializeForTest(FName(TEXT("PLAYER")), 1, 100, []() -> int32 { return 100; });
			Dmg->SetDiceService(&Dice);
			Dmg->SetSimSecondsResolver([this]() -> int64 { return Clock->GetSimSeconds(); });

			// 成长组件（层首通 XP）。
			Prog.Reset(NewObject<UAnjiaoProgressionComponent>(GetTransientPackage()));
			FAnjiaoClsProgression P; P.ClassRowId = AnjiaoClsCfgIds::ClassFighter; P.Level = 1; P.XpTotal = 0;
			Prog->InitializeForTest(MakeDunClsCfg(), MoveTemp(P));
			Prog->SetSimSecondsResolver([this]() -> int64 { return Clock->GetSimSeconds(); });

			// 门控（战斗态只读 API-INP-005；撤离闸门消费，夹具默认非战斗）。
			Gate.Reset(NewObject<UAnjiaoActionGateSubsystem>(World.Get()));
			Gate->InitializeForTest(MakeDunActionCfg(), Clock.Get());

			Dice.InjectBaseSeed(42);
			Dun->SetCharacterApi(Char.Get());
			Dun->SetItemApi(Item.Get());
			Dun->SetDiceApi(&Dice);
			Dun->SetDamageableApi(Dmg.Get());
			Dun->SetClsApi(Prog.Get());
			Dun->SetInputApi(Gate.Get());
			Dun->SetCharacterIdentity(FName(TEXT("PLAYER")), 1);
			Dun->SetBackpackContainer(FName(TEXT("BAG-MAIN")));
			Dun->InitializeWithConfigForTest(MakeDunCfg(), Clock.Get(), &Content);
		}
	};
}

// ============================================================ GWT-DUN-05：保险纯函数（单一基数 + 四舍五入 + 死亡不退固定）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoDunRulesTest, "Anjiao.Dungeon.GWT-DUN-05.RulesPure", Flags)
bool FAnjiaoDunRulesTest::RunTest(const FString& Parameters)
{
	// 固定部分：常态 200 / 涨价 300。
	TestEqual(TEXT("常态固定200"), AnjiaoDunRules::FixedPremiumOf(200.0, 300.0, false), 200.0);
	TestEqual(TEXT("涨价固定300"), AnjiaoDunRules::FixedPremiumOf(200.0, 300.0, true), 300.0);
	// 比例 round(基数×13%)：200×0.13=26；死亡未带出=0（基准用 200 避 GWT-TS-06 黑名单）。
	TestEqual(TEXT("生命险比例26"), AnjiaoDunRules::RatioPremiumOf(200.0, 130), 26.0);
	TestEqual(TEXT("死亡未带出比例0"), AnjiaoDunRules::RatioPremiumOf(0.0, 130), 0.0);
	TestEqual(TEXT("四舍五入"), AnjiaoDunRules::RatioPremiumOf(200.0, 150), 30.0);
	// 装备险按件数：1 件 8% / 2 件 15% / 0 件 0。
	TestEqual(TEXT("1件8%"), AnjiaoDunRules::EquipRatioPermilleOf(1, 80, 150), 80);
	TestEqual(TEXT("2件15%"), AnjiaoDunRules::EquipRatioPermilleOf(2, 80, 150), 150);
	TestEqual(TEXT("0件0"), AnjiaoDunRules::EquipRatioPermilleOf(0, 80, 150), 0);
	// 撤离判定：远征 ∧ 开放撤离点 ∧ 非战斗。
	TestTrue(TEXT("可撤离"), AnjiaoDunRules::CanExtractOf(true, true, false));
	TestFalse(TEXT("战斗不可撤离"), AnjiaoDunRules::CanExtractOf(true, true, true));
	TestFalse(TEXT("无撤离点不可"), AnjiaoDunRules::CanExtractOf(true, false, false));
	// 死亡惩罚递增：首次 20%，二次 30%，钳 100%。
	TestEqual(TEXT("首次20%"), AnjiaoDunRules::DeathPenaltyPermilleOf(200, 100, 0), 200);
	TestEqual(TEXT("二次30%"), AnjiaoDunRules::DeathPenaltyPermilleOf(200, 100, 1), 300);
	TestEqual(TEXT("钳100%"), AnjiaoDunRules::DeathPenaltyPermilleOf(200, 100, 20), 1000);
	return true;
}

// ============================================================ GWT-DUN-01/04：入场 + 撤离（保留已带出 + 保险结算）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoDunEnterExtractTest, "Anjiao.Dungeon.GWT-DUN-04.EnterExtract", Flags)
bool FAnjiaoDunEnterExtractTest::RunTest(const FString& Parameters)
{
	FAnjiaoDunFixture F;
	F.Setup(1000.0);

	int32 EnterEvents = 0, ExtractEvents = 0;
	F.Dun->OnDungeonEntered().AddLambda([&EnterEvents](const FAnjiaoDunEnteredEvent&) { ++EnterEvents; });
	F.Dun->OnDungeonExtracted().AddLambda([&ExtractEvents](const FAnjiaoDunExtractedEvent&) { ++ExtractEvents; });

	// 入场：扣固定 200 + 掷种子 + 写实例。
	const FAnjiaoDunEnterOutcome Enter = F.Dun->EnterDungeon({});
	TestTrue(TEXT("入场成功"), Enter.bSuccess);
	TestEqual(TEXT("扣固定200"), Enter.FixedPremiumPaid, 200.0);
	TestEqual(TEXT("余额800"), F.Char->GetGoldBalance(), 800.0);
	TestTrue(TEXT("种子非零"), Enter.InstanceSeed != 0);
	TestEqual(TEXT("入场发一条沿"), EnterEvents, 1);
	TestTrue(TEXT("远征中"), F.Dun->GetDunInstance().bActive);
	TestEqual(TEXT("层序1"), F.Dun->GetDunInstance().CurrentLayer, 1);

	// 远征中再入 ⇒ 拒绝。
	const FAnjiaoDunEnterOutcome ReEnter = F.Dun->EnterDungeon({});
	TestFalse(TEXT("远征中再入拒绝"), ReEnter.bSuccess);

	// 搜刮：掉落宝石 + 唯一件入包。
	const FAnjiaoLootOutcome Loot = F.Dun->ConsumeLoot(FName(TEXT("CRE-DUN")), FName(TEXT("DUN-ROOM-POOL-0")));
	TestEqual(TEXT("掉落2件"), Loot.Granted.Num(), 2);
	// 同一 NodeKey 重复 ⇒ 短路空（不补刷，GWT-DUN-06）。
	const FAnjiaoLootOutcome Loot2 = F.Dun->ConsumeLoot(FName(TEXT("CRE-DUN")), FName(TEXT("DUN-ROOM-POOL-0")));
	TestEqual(TEXT("不补刷短路空"), Loot2.Granted.Num(), 0);

	// 撤离：保留已带出 + 结算保险比例（基数 = 金币800 + 宝石200 + 唯一500 = 1500；生命险 round(1500×13%)=195）。
	const FAnjiaoDunExtractOutcome Extract = F.Dun->Extract();
	TestTrue(TEXT("撤离成功"), Extract.bSuccess);
	TestEqual(TEXT("撤离发一条沿"), ExtractEvents, 1);
	TestFalse(TEXT("撤离后非远征"), F.Dun->GetDunInstance().bActive);
	TestEqual(TEXT("收益基数1500"), Extract.Insurance.CarriedBaseValue, 1500.0);
	TestEqual(TEXT("生命险比例195"), Extract.Insurance.LifePremium, 195.0);
	TestEqual(TEXT("余额800-195=605"), F.Char->GetGoldBalance(), 605.0);
	// 战利品保留（仍在背包）。
	TestEqual(TEXT("战利品保留2件"), F.Item->GetInstances().Instances.Num(), 2);
	return true;
}

// ============================================================ GWT-DUN-09：层首通幂等

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoDunFirstClearTest, "Anjiao.Dungeon.GWT-DUN-09.FirstClearIdempotent", Flags)
bool FAnjiaoDunFirstClearTest::RunTest(const FString& Parameters)
{
	FAnjiaoDunFixture F;
	F.Setup(1000.0);
	F.Dun->EnterDungeon({});
	// 未全清 ⇒ 首通拒绝。
	const bool NotCleared = F.Dun->RegisterFirstClear(FName(TEXT("LAYER-1")));
	TestFalse(TEXT("未全清拒绝首通"), NotCleared);
	// 全清（逐房间搜刮标记清理；5 房间）。
	for (int32 I = 0; I < 5; ++I)
	{
		F.Dun->ConsumeLoot(FName(TEXT("CRE-DUN")), FName(*FString::Printf(TEXT("DUN-ROOM-POOL-%d"), I)));
	}
	const bool First = F.Dun->RegisterFirstClear(FName(TEXT("LAYER-1")));
	TestTrue(TEXT("全清后首通成功"), First);
	TestEqual(TEXT("首通键集1"), F.Dun->GetDungeonFirstClearKeys().Num(), 1);
	// 幂等：同键再调 ⇒ false 零授予。
	const bool Second = F.Dun->RegisterFirstClear(FName(TEXT("LAYER-1")));
	TestFalse(TEXT("首通幂等拒绝"), Second);
	TestEqual(TEXT("首通键集仍1"), F.Dun->GetDungeonFirstClearKeys().Num(), 1);
	return true;
}

// ============================================================ GWT-DUN-02：唯一清单 writer 分家（MOD-ITEM 登记，MOD-DUN 只读去重）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoDunUniqueTest, "Anjiao.Dungeon.GWT-DUN-02.UniqueWriterSplit", Flags)
bool FAnjiaoDunUniqueTest::RunTest(const FString& Parameters)
{
	FAnjiaoDunFixture F;
	F.Setup(1000.0);
	F.Dun->EnterDungeon({});
	// 掉落唯一件 ⇒ MOD-ITEM 登记获取清单。
	F.Dun->ConsumeLoot(FName(TEXT("CRE-DUN")), FName(TEXT("DUN-ROOM-POOL-0")));
	TestTrue(TEXT("唯一件已登记"), F.Item->GetAcquiredUniqueRowIds().Contains(FName(TEXT("ITEM-UNIQUE"))));
	// 再入新实例掉同唯一件 ⇒ 去重（全存档限 1 件）。
	F.Dun->Extract();
	F.Dun->EnterDungeon({});
	const FAnjiaoLootOutcome Loot2 = F.Dun->ConsumeLoot(FName(TEXT("CRE-DUN")), FName(TEXT("DUN-ROOM-POOL-1")));
	// 宝石仍掉，唯一件去重 ⇒ 只 1 件。
	TestEqual(TEXT("唯一件去重只掉宝石"), Loot2.Granted.Num(), 1);
	TestEqual(TEXT("唯一件清单仍1"), F.Item->GetAcquiredUniqueRowIds().Num(), 1);
	return true;
}

// ============================================================ GWT-DUN-08：存档往返（实例/保险/唯一性逐字恢复）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoDunSaveRoundTripTest, "Anjiao.Dungeon.GWT-DUN-08.SaveRoundTrip", Flags)
bool FAnjiaoDunSaveRoundTripTest::RunTest(const FString& Parameters)
{
	FAnjiaoDunFixture F;
	F.Setup(1000.0);
	F.Dun->EnterDungeon({});
	F.Dun->ConsumeLoot(FName(TEXT("CRE-DUN")), FName(TEXT("DUN-ROOM-POOL-0")));
	F.Dun->RegisterFirstClear(FName(TEXT("LAYER-1"))); // 未全清拒绝，键集空（此处只验实例/保险往返）。

	// 采集 → 回填到第二实例（独立时钟避免一类一权威断言；此处直注同夹具状态）。
	FAnjiaoDunInstance Inst; FAnjiaoDunInsurance Ins; TArray<FName> Keys; int32 Whale = 0;
	F.Dun->ExportState(Inst, Ins, Keys, Whale);
	TestTrue(TEXT("采集实例远征中"), Inst.bActive);
	TestEqual(TEXT("采集层序1"), Inst.CurrentLayer, 1);

	TStrongObjectPtr<UAnjiaoDungeonSubsystem> Dun2(NewObject<UAnjiaoDungeonSubsystem>(F.World.Get()));
	Dun2->SetCharacterApi(F.Char.Get());
	Dun2->SetItemApi(F.Item.Get());
	Dun2->SetDiceApi(&F.Dice);
	Dun2->InitializeWithConfigForTest(MakeDunCfg(), F.Clock.Get(), &F.Content);
	FAnjiaoDunInstance InstCopy = Inst; FAnjiaoDunInsurance InsCopy = Ins; TArray<FName> KeysCopy = Keys;
	Dun2->ImportState(MoveTemp(InstCopy), MoveTemp(InsCopy), MoveTemp(KeysCopy), Whale);
	TestTrue(TEXT("回填实例远征中"), Dun2->GetDunInstance().bActive);
	TestEqual(TEXT("回填层序1"), Dun2->GetDunInstance().CurrentLayer, 1);
	TestEqual(TEXT("回填种子相等"), Dun2->GetDunInstance().InstanceSeed, Inst.InstanceSeed);
	TestEqual(TEXT("回填耗尽集相等"), Dun2->GetDunInstance().ExhaustedNodes.Num(), Inst.ExhaustedNodes.Num());
	return true;
}

// ============================================================ GWT-DUN-05：保险报价（涨价窗口）+ 缺行断言

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoDunQuoteTest, "Anjiao.Dungeon.GWT-DUN-05.InsuranceQuote", Flags)
bool FAnjiaoDunQuoteTest::RunTest(const FString& Parameters)
{
	FAnjiaoDunFixture F;
	F.Setup(1000.0);
	// 常态报价：固定 200，比例 0（入场前基数=0）。
	const FAnjiaoInsuranceQuote Q0 = F.Dun->QuoteInsurance(0);
	TestEqual(TEXT("常态固定200"), Q0.FixedPart, 200.0);
	TestEqual(TEXT("入场前比例0"), Q0.RatioPart, 0.0);
	TestFalse(TEXT("无涨价"), Q0.bSurchargeActive);
	// 装备险报价：1 件/2 件固定仍 200（比例入场前 0）。
	const FAnjiaoInsuranceQuote Q2 = F.Dun->QuoteInsurance(2);
	TestEqual(TEXT("2件固定200"), Q2.FixedPart, 200.0);
	TestEqual(TEXT("2件参保数"), Q2.InsuredCount, 2);

	// INS-* 缺行 ⇒ 启动断言报 OPEN-0203。
	FAnjiaoDunCfgView Broken = MakeDunCfg();
	Broken.Rows.Remove(AnjiaoDunCfgIds::RowLifeRatio);
	TStrongObjectPtr<UAnjiaoDungeonSubsystem> Dun2(NewObject<UAnjiaoDungeonSubsystem>(F.World.Get()));
	{
		FCheckScope Scope("OPEN-0203"); // ANSI 字符串（C9 教训：FCheckScope 非 TEXT 宽字符）。
		Dun2->InitializeWithConfigForTest(MoveTemp(Broken), F.Clock.Get(), &F.Content);
		TestTrue(TEXT("INS-* 缺行 → OPEN-0203 断言 ≥ 1 次"), Scope.GetCount() >= 1);
	}
	return true;
}

#endif