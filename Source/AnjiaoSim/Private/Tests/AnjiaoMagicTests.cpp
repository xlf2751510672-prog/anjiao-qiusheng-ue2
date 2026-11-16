// Anjiao · C10 MOD-MGC 自动化判据（GWT-MGC-01~10 运行时半；静态半在 Scripts/mgc_check.py）。
// 夹具手法同 C6~C9：transient Outer 直构、免构造 Actor、[测试值] 配置、FCheckScope 捕获断言、每夹具独立时钟。
// 纪律：夹具值标 [测试值]，不冒充生产口径（⛔ 值仍待内容导入批次）；判据词避撞。
#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Tests/CheckScope.h"
#include "Magic/AnjiaoMagicSubsystem.h"
#include "Magic/AnjiaoMgcCfgView.h"
#include "World/AnjiaoClockSubsystem.h"
#include "Character/AnjiaoCharacterComponent.h"
#include "Character/AnjiaoPressureCfgView.h"
#include "Progression/AnjiaoProgressionComponent.h"
#include "Progression/AnjiaoClsCfgView.h"
#include "Combat/AnjiaoDiceService.h"
#include "Combat/AnjiaoDamageableComponent.h"
#include "Services/AnjiaoMagicRules.h"
#include "Services/AnjiaoStackRules.h"
#include "Services/AnjiaoTimeRules.h"
#include "Data/AnjiaoContentRows.h"
#include "Data/AnjiaoContentSnapshot.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	constexpr auto Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	struct FAnjiaoMgcTestContent : public IAnjiaoContentApi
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

	FAnjiaoMgcCfgView MakeMgcCfg()
	{
		using namespace AnjiaoMgcCfgIds;
		FAnjiaoMgcCfgView V;
		auto Put = [&V](FName Id, EAnjiaoCfgKind K, FName Subject, int32 Numer, int32 Denum, int32 Lower = 0, int32 Upper = 0, int32 Seconds = 0, bool Flag = false, FName Band = NAME_None)
		{
			FAnjiaoMgcCfgRow R;
			R.Id = Id; R.Kind = K; R.Subject = Subject; R.Numer = Numer; R.Denum = Denum;
			R.Lower = Lower; R.Upper = Upper; R.Seconds = Seconds; R.Flag = Flag; R.Band = Band;
			R.SourceRef = TEXT("[测试值]");
			V.Rows.Add(Id, R);
		};
		// SLOT-CAP 全施法者表 [测试值]（1 级 1 环 2 个；2 级 1 环 3 个；其余环 0）。
		Put(FAnjiaoMgcCfgView::SlotCapRowId(1, 1), EAnjiaoCfgKind::CAP, SubjectSlotCap, 2, 1);
		Put(FAnjiaoMgcCfgView::SlotCapRowId(1, 2), EAnjiaoCfgKind::CAP, SubjectSlotCap, 0, 1);
		Put(FAnjiaoMgcCfgView::SlotCapRowId(1, 3), EAnjiaoCfgKind::CAP, SubjectSlotCap, 0, 1);
		Put(FAnjiaoMgcCfgView::SlotCapRowId(1, 4), EAnjiaoCfgKind::CAP, SubjectSlotCap, 0, 1);
		Put(FAnjiaoMgcCfgView::SlotCapRowId(1, 5), EAnjiaoCfgKind::CAP, SubjectSlotCap, 0, 1);
		Put(FAnjiaoMgcCfgView::SlotCapRowId(1, 6), EAnjiaoCfgKind::CAP, SubjectSlotCap, 0, 1);
		Put(FAnjiaoMgcCfgView::SlotCapRowId(2, 1), EAnjiaoCfgKind::CAP, SubjectSlotCap, 3, 1);
		// SLOT-RECOVERY（每环饥饿 2 / 秒 5 [测试值=已定初值]）。
		Put(FName(TEXT("MGC-RECOVERY-HUNGER")), EAnjiaoCfgKind::CAP, SubjectSlotRecovery, 2, 1, 0, 0, 0, false, RecoveryHungerPerRing);
		Put(FName(TEXT("MGC-RECOVERY-SECONDS")), EAnjiaoCfgKind::PERIOD, SubjectSlotRecovery, 0, 1, 0, 0, 5, false, RecoverySecondsPerRing);
		// CONCENTRATION（阈值千分比 200 = 20%；DC 下限 10 [已决]）。
		Put(FName(TEXT("MGC-CONC-THRESHOLD")), EAnjiaoCfgKind::MULT, SubjectConcentration, 200, 1000, 0, 0, 0, false, ConcentrationThreshold);
		Put(FName(TEXT("MGC-CONC-DCFLOOR")), EAnjiaoCfgKind::CAP, SubjectConcentration, 10, 1, 0, 0, 0, false, ConcentrationDcFloor);
		// MEMORIZE（+4 常数）。
		Put(FName(TEXT("MGC-MEMORIZE-BONUS")), EAnjiaoCfgKind::CAP, SubjectMemorize, 4, 1, 0, 0, 0, false, MemorizeBonus);
		// CD（戏法全局 2 秒 / 单法术 20 秒 / 反应 20 秒 [测试值=已定初值]）。
		Put(FName(TEXT("MGC-CD-CANTRIP")), EAnjiaoCfgKind::PERIOD, SubjectCd, 0, 1, 0, 0, 2, false, CdCantrip);
		Put(FName(TEXT("MGC-CD-SPELL")), EAnjiaoCfgKind::PERIOD, SubjectCd, 0, 1, 0, 0, 20, false, CdSpell);
		Put(FName(TEXT("MGC-CD-REACTION")), EAnjiaoCfgKind::PERIOD, SubjectCd, 0, 1, 0, 0, 20, false, CdReaction);
		// BUFF 行（料理 A5 耐冻：移速比率千分比 1100 [测试值]；法术护盾：AC_OTHER +2 [测试值]）。
		FAnjiaoMgcCfgRow MealBuff;
		MealBuff.Id = FName(TEXT("MGC-BUFF-MEAL-A5")); MealBuff.Kind = EAnjiaoCfgKind::MULT; MealBuff.Subject = SubjectBuff;
		MealBuff.Pool = FName(TEXT("MOVE")); MealBuff.StackKind = EAnjiaoStackKind::RATIO; MealBuff.StackValue = 1100;
		MealBuff.SourceRef = TEXT("[测试值]");
		V.Rows.Add(MealBuff.Id, MealBuff);
		FAnjiaoMgcCfgRow SpellBuff;
		SpellBuff.Id = FName(TEXT("MGC-BUFF-SPELL-SHIELD")); SpellBuff.Kind = EAnjiaoCfgKind::CAP; SpellBuff.Subject = SubjectBuff;
		SpellBuff.Pool = FName(TEXT("AC_OTHER")); SpellBuff.StackKind = EAnjiaoStackKind::ADDITIVE; SpellBuff.StackValue = 2;
		SpellBuff.SourceRef = TEXT("[测试值]");
		V.Rows.Add(SpellBuff.Id, SpellBuff);
		V.bReady = true;
		return V;
	}

	FAnjiaoCalendarView MakeMgcTestCalendar()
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

	void PutMgcCls(FAnjiaoClsCfgView& V, FName Id, EAnjiaoCasterKind Kind, int32 MaxRing, int32 Cap, EAnjiaoAbility CastingAbility = EAnjiaoAbility::INT)
	{
		FAnjiaoClsCfgRow R;
		R.Id = Id; R.HpFixedPerLevel = 6; R.CasterKind = Kind; R.MaxRing = MaxRing; R.LevelCap = Cap;
		R.CastingAbility = CastingAbility; R.bHasCastingAbility = (Kind != EAnjiaoCasterKind::NONE);
		R.SourceRef = TEXT("[测试值]");
		V.Rows.Add(Id, R);
	}

	FAnjiaoClsCfgView MakeMgcClsCfg()
	{
		FAnjiaoClsCfgView V;
		// 法师 [测试值]（全施法者，最高 6 环，12 级封顶，智力施法）。
		PutMgcCls(V, FName(TEXT("CLS-CLASS-WIZARD")), EAnjiaoCasterKind::FULL, 6, 0);
		PutMgcCls(V, FName(TEXT("CLS-CLASS-CAP-WIZARD")), EAnjiaoCasterKind::NONE, 0, 12);
		// XP 曲线 [测试值]。
		for (int32 Lv = 1; Lv <= 12; ++Lv)
		{
			FAnjiaoClsCfgRow R;
			R.Id = FName(*FString::Printf(TEXT("CLS-XP-%02d"), Lv));
			R.XpThreshold = (Lv - 1) * 300;
			R.SourceRef = TEXT("[测试值]");
			V.Rows.Add(R.Id, R);
		}
		V.bReady = true;
		return V;
	}

	struct FAnjiaoMagicFixture
	{
		TStrongObjectPtr<UGameInstance> Host;
		TStrongObjectPtr<UAnjiaoClockSubsystem> Clock;
		TStrongObjectPtr<UWorld> World;
		TStrongObjectPtr<UAnjiaoMagicSubsystem> Magic;
		TStrongObjectPtr<UAnjiaoCharacterComponent> Char;
		TStrongObjectPtr<UAnjiaoProgressionComponent> Prog;
		TStrongObjectPtr<UAnjiaoDamageableComponent> Damageable;
		FAnjiaoMgcTestContent Content;
		FAnjiaoDiceService Dice;

		void Setup(int32 Level = 1)
		{
			Host.Reset(NewObject<UGameInstance>(GetTransientPackage()));
			Clock.Reset(NewObject<UAnjiaoClockSubsystem>(Host.Get()));
			Clock->InitializeWithCalendarForTest(MakeMgcTestCalendar());
			World.Reset(NewObject<UWorld>(GetTransientPackage()));
			Magic.Reset(NewObject<UAnjiaoMagicSubsystem>(World.Get()));

			// 内容：专注法术 A/B + 戏法 + 增益法术。
			auto PutSpell = [this](FName Id, int32 Ring, bool bConcentration, int32 Duration = 0)
			{
				FAnjiaoSpellRow R;
				R.RowId = Id; R.Level = Ring; R.bConcentration = bConcentration;
				R.CastingSeconds = 2; R.DurationSimSeconds = Duration; R.VigorCost = 1;
				R.ClassRowIds.Add(FName(TEXT("CLS-CLASS-WIZARD")));
				Content.Snap.Spells.Add(Id, R);
			};
			// 专注法术 Duration=0（增益行归内容批 ⛔OPEN-0008；本批专注替换/清空不依赖增益注入）。
			PutSpell(FName(TEXT("SPELL-A")), 1, true, 0);
			PutSpell(FName(TEXT("SPELL-B")), 1, true, 0);
			PutSpell(FName(TEXT("SPELL-CANTRIP")), 0, false, 0);
			PutSpell(FName(TEXT("SPELL-SHIELD")), 1, false, 0);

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
			Attr.BaseScores.Add(EAnjiaoAbility::INT, 16);
			Attr.BaseScores.Add(EAnjiaoAbility::WIS, 10);
			Attr.BaseScores.Add(EAnjiaoAbility::CHA, 8);
			FAnjiaoPressures Press;
			Press.CurrentValues.Add(EAnjiaoPressureId::HUNGER, 80);
			Press.CurrentValues.Add(EAnjiaoPressureId::VIGOR, 80);
			Press.CurrentValues.Add(EAnjiaoPressureId::SANITY, 100);
			Char->InitializeForTest(MoveTemp(PCfg), MoveTemp(Attr), MoveTemp(Press));

			Prog.Reset(NewObject<UAnjiaoProgressionComponent>(GetTransientPackage()));
			FAnjiaoClsProgression P;
			P.ClassRowId = FName(TEXT("CLS-CLASS-WIZARD"));
			P.Level = Level;
			Prog->InitializeForTest(MakeMgcClsCfg(), MoveTemp(P));

			Damageable.Reset(NewObject<UAnjiaoDamageableComponent>(GetTransientPackage()));
			Damageable->InitializeForTest(FName(TEXT("TEST-CHAR")), 1, 100, []() { return 100; });
			Dice.InjectBaseSeed(42);
			Damageable->SetDiceService(&Dice);

			Magic->SetCharacterApi(Char.Get());
			Magic->SetClsApi(Prog.Get());
			Magic->SetDiceApi(&Dice);
			Magic->SetDamageableApi(Damageable.Get());
			Magic->SetCharacterIdentity(FName(TEXT("TEST-CHAR")), 1);
			Magic->InitializeWithConfigForTest(MakeMgcCfg(), Clock.Get(), &Content);
		}
	};
}

// ============================================================ GWT-MGC-09：DC/攻击骰单点（纯函数）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoMgcDcTest, "Anjiao.Magic.GWT-MGC-09.DcSinglePoint", Flags)
bool FAnjiaoMgcDcTest::RunTest(const FString& Parameters)
{
	// DC = 8 + 熟练 + 施法调整值（逐档与 ↑ 相等）。
	TestEqual(TEXT("DC 合成"), AnjiaoMagicRules::SpellSaveDC(2, 3), 13);
	TestEqual(TEXT("攻击修正合成"), AnjiaoMagicRules::SpellAttackBonus(2, 3), 5);
	// 半施法者逐环减半四舍五入、最高 3 环。
	TestEqual(TEXT("半施法者 1 环"), AnjiaoMagicRules::HalfCasterRingCap(3, 1, true), 2);
	TestEqual(TEXT("半施法者 4 环为零"), AnjiaoMagicRules::HalfCasterRingCap(3, 4, true), 0);
	TestEqual(TEXT("全施法者不减"), AnjiaoMagicRules::HalfCasterRingCap(3, 4, false), 3);
	// 记忆容量 = 等级 + 调整值 + 4。
	TestEqual(TEXT("记忆容量"), AnjiaoMagicRules::MemorizeCapOf(1, 3, 4), 8);
	// 专注阈值（单次 ≥20% MaxHp）。
	TestTrue(TEXT("20% 触发"), AnjiaoMagicRules::ShouldRollConcentrationSave(20, 100, 200));
	TestTrue(TEXT("19% 不触发"), !AnjiaoMagicRules::ShouldRollConcentrationSave(19, 100, 200));
	// 专注 DC = max(10, 伤害/2)。
	TestEqual(TEXT("DC 下限"), AnjiaoMagicRules::ConcentrationSaveDC(10, 10), 10);
	TestEqual(TEXT("DC 伤害半"), AnjiaoMagicRules::ConcentrationSaveDC(40, 10), 20);
	return true;
}

// ============================================================ GWT-MGC-01：专注互斥唯一（运行时半）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoMgcConcentrationTest, "Anjiao.Magic.GWT-MGC-01.ConcentrationExclusive", Flags)
bool FAnjiaoMgcConcentrationTest::RunTest(const FString& Parameters)
{
	FAnjiaoMagicFixture F;
	F.Setup();
	// 记忆两法术。
	TArray<FName> Memorized = { FName(TEXT("SPELL-A")), FName(TEXT("SPELL-B")) };
	TestTrue(TEXT("记忆成功"), F.Magic->SetMemorizedSpells(Memorized));

	int32 ConcChangedCount = 0;
	F.Magic->OnConcentrationChanged().AddLambda([&ConcChangedCount](const FAnjiaoConcentrationChangedEvent&) { ++ConcChangedCount; });

	// 施放专注法术 A ⇒ CONCENTRATING。
	const FAnjiaoCastOutcome CastA = F.Magic->CastSpell(FName(TEXT("SPELL-A")), 0);
	TestTrue(TEXT("施放 A 成功"), CastA.bCast);
	TestEqual(TEXT("专注指向 A"), F.Magic->GetConcentrationReadout().ConcentrationSpellRowId, FName(TEXT("SPELL-A")));

	// 施放专注法术 B ⇒ 替换（前者立即中断，恰一条沿）。
	const int32 BeforeReplace = ConcChangedCount;
	const FAnjiaoCastOutcome CastB = F.Magic->CastSpell(FName(TEXT("SPELL-B")), 0);
	TestTrue(TEXT("施放 B 成功"), CastB.bCast);
	TestEqual(TEXT("专注指向 B"), F.Magic->GetConcentrationReadout().ConcentrationSpellRowId, FName(TEXT("SPELL-B")));
	TestEqual(TEXT("替换恰一条沿"), ConcChangedCount - BeforeReplace, 1);

	// HP 归零 ⇒ 专注清空。
	F.Damageable->ApplyHpDelta(-100, FName(TEXT("TEST-DMG")));
	TestTrue(TEXT("死亡清专注"), F.Magic->GetConcentrationReadout().ConcentrationSpellRowId.IsNone());
	return true;
}

// ============================================================ GWT-MGC-02：法术位 writer 唯一（运行时半）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoMgcSlotTest, "Anjiao.Magic.GWT-MGC-02.SlotWriter", Flags)
bool FAnjiaoMgcSlotTest::RunTest(const FString& Parameters)
{
	FAnjiaoMagicFixture F;
	F.Setup();
	// 1 级 1 环上限 2 [测试值]；剩余 = 上限 − 已用。
	const FAnjiaoSpellSlotReadout Before = F.Magic->GetSpellSlotReadout();
	TestEqual(TEXT("初始剩余"), Before.RemainingByRing[1], 2);
	// 消耗两次 ⇒ 剩余 0；第三次拒绝。
	TestTrue(TEXT("第一次消耗"), F.Magic->SpendSlot(1, FName(TEXT("SPELL-A"))));
	TestTrue(TEXT("第二次消耗"), F.Magic->SpendSlot(1, FName(TEXT("SPELL-B"))));
	TestTrue(TEXT("第三次拒绝"), !F.Magic->SpendSlot(1, FName(TEXT("SPELL-A"))));
	const FAnjiaoSpellSlotReadout After = F.Magic->GetSpellSlotReadout();
	TestEqual(TEXT("耗尽剩余零"), After.RemainingByRing[1], 0);
	// 戏法不消耗（Ring=0 短路 true）。
	TestTrue(TEXT("戏法短路"), F.Magic->SpendSlot(0, FName(TEXT("SPELL-CANTRIP"))));
	return true;
}

// ============================================================ GWT-MGC-08：单法术冷却独立（运行时半）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoMgcCooldownTest, "Anjiao.Magic.GWT-MGC-08.CooldownIndependent", Flags)
bool FAnjiaoMgcCooldownTest::RunTest(const FString& Parameters)
{
	FAnjiaoMagicFixture F;
	F.Setup();
	TArray<FName> Memorized = { FName(TEXT("SPELL-A")), FName(TEXT("SPELL-B")) };
	F.Magic->SetMemorizedSpells(Memorized);
	// 施放 A ⇒ A 冷却 20 秒；B 不受影响。
	F.Magic->CastSpell(FName(TEXT("SPELL-A")), 0);
	const FAnjiaoCastQuote QuoteB = F.Magic->QuoteCast(FName(TEXT("SPELL-B")), 0);
	TestTrue(TEXT("B 冷却不受 A 影响"), QuoteB.bAllowed);
	// A 冷却中 ⇒ 拒绝。
	const FAnjiaoCastQuote QuoteA = F.Magic->QuoteCast(FName(TEXT("SPELL-A")), 0);
	TestTrue(TEXT("A 冷却中拒绝"), !QuoteA.bAllowed);
	// 快进过冷却 ⇒ A 可用。
	F.Clock->RequestFastForward(21);
	const FAnjiaoCastQuote QuoteAAfter = F.Magic->QuoteCast(FName(TEXT("SPELL-A")), 0);
	TestTrue(TEXT("冷却结束 A 可用"), QuoteAAfter.bAllowed);
	return true;
}

// ============================================================ GWT-MGC-10：增益三槽独立 + 顶替 + 清空（运行时半）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoMgcBuffTest, "Anjiao.Magic.GWT-MGC-10.BuffSlots", Flags)
bool FAnjiaoMgcBuffTest::RunTest(const FString& Parameters)
{
	FAnjiaoMagicFixture F;
	F.Setup();
	// 三槽各注入一增益。
	TestTrue(TEXT("料理槽注入"), F.Magic->ApplyBuff(FName(TEXT("MGC-BUFF-MEAL-A5")), EAnjiaoBuffSource::MEAL, FName(TEXT("MEAL-1")), 100));
	TestTrue(TEXT("药剂槽注入"), F.Magic->ApplyBuff(FName(TEXT("MGC-BUFF-MEAL-A5")), EAnjiaoBuffSource::POTION, FName(TEXT("POTION-1")), 100));
	TestTrue(TEXT("灵药槽注入"), F.Magic->ApplyBuff(FName(TEXT("MGC-BUFF-MEAL-A5")), EAnjiaoBuffSource::ELIXIR, FName(TEXT("ELIXIR-1")), -1));
	const FAnjiaoBuffReadout Before = F.Magic->GetBuffReadout();
	TestEqual(TEXT("三槽各一"), Before.SourceSlots.Num(), 3);

	// 吃带新增益料理 ⇒ 只顶替料理槽。
	F.Magic->ApplyBuff(FName(TEXT("MGC-BUFF-MEAL-A5")), EAnjiaoBuffSource::MEAL, FName(TEXT("MEAL-2")), 200);
	const FAnjiaoBuffReadout After = F.Magic->GetBuffReadout();
	TestEqual(TEXT("料理槽顶替"), After.SourceSlots[EAnjiaoBuffSlotKind::MEAL].SourceId, FName(TEXT("MEAL-2")));
	TestEqual(TEXT("药剂槽不变"), After.SourceSlots[EAnjiaoBuffSlotKind::POTION].SourceId, FName(TEXT("POTION-1")));
	TestEqual(TEXT("灵药槽不变"), After.SourceSlots[EAnjiaoBuffSlotKind::ELIXIR].SourceId, FName(TEXT("ELIXIR-1")));

	// 空请求短路不清 buff。
	F.Magic->ApplyBuff(NAME_None, EAnjiaoBuffSource::MEAL, NAME_None, -1);
	TestEqual(TEXT("空请求后三槽仍在"), F.Magic->GetBuffReadout().SourceSlots.Num(), 3);

	// 长休 ⇒ 三槽与法术列表全清。
	FAnjiaoRestSettledEvent Rest;
	Rest.RestKind = EAnjiaoRestKind::LONG;
	Rest.ArrivedSimSeconds = 300;
	F.Char->OnRestSettled().Broadcast(Rest);
	TestEqual(TEXT("长休清空三槽"), F.Magic->GetBuffReadout().SourceSlots.Num(), 0);
	return true;
}

// ============================================================ GWT-MGC-04：叠加单点 + 增益唯一入料口（运行时半）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoMgcContribTest, "Anjiao.Magic.GWT-MGC-04.ContribCollectOnly", Flags)
bool FAnjiaoMgcContribTest::RunTest(const FString& Parameters)
{
	FAnjiaoMagicFixture F;
	F.Setup();
	F.Magic->ApplyBuff(FName(TEXT("MGC-BUFF-MEAL-A5")), EAnjiaoBuffSource::MEAL, FName(TEXT("MEAL-1")), 100);
	// GetBuffContributions 只收集贡献项（不求值）。
	const TArray<FAnjiaoStackContribution> Contribs = F.Magic->GetBuffContributions();
	TestEqual(TEXT("收集一项"), Contribs.Num(), 1);
	TestEqual(TEXT("池名"), Contribs[0].Pool, FName(TEXT("MOVE")));
	TestEqual(TEXT("比率值"), Contribs[0].Value, 1100);
	// 合算唯一在 API-CHT-003（本测试验证收集侧不求值：值原样）。
	const FAnjiaoStackOutcome Outcome = AnjiaoStackRules::EvaluateStacks(Contribs);
	TestEqual(TEXT("合算比率连乘"), Outcome.RatioProductPermille, 1100);
	return true;
}

// ============================================================ GWT-MGC-07：三轨等价（存档往返）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoMgcSaveRoundTripTest, "Anjiao.Magic.GWT-MGC-07.SaveRoundTrip", Flags)
bool FAnjiaoMgcSaveRoundTripTest::RunTest(const FString& Parameters)
{
	FAnjiaoMagicFixture F;
	F.Setup();
	TArray<FName> Memorized = { FName(TEXT("SPELL-A")) };
	F.Magic->SetMemorizedSpells(Memorized);
	F.Magic->SpendSlot(1, FName(TEXT("SPELL-A")));
	F.Magic->ApplyBuff(FName(TEXT("MGC-BUFF-SPELL-SHIELD")), EAnjiaoBuffSource::SPELL, FName(TEXT("SPELL-SHIELD")), 500);

	// 采集 → 再读档：已用/记忆/专注/增益逐项恢复（派生量零入档）。
	FAnjiaoSpellSlots ExportedSlots;
	FAnjiaoBuffSlots ExportedBuffs;
	F.Magic->ExportState(ExportedSlots, ExportedBuffs);
	FAnjiaoMagicFixture F2;
	F2.Setup();
	F2.Magic->ImportState(MoveTemp(ExportedSlots), MoveTemp(ExportedBuffs));
	const FAnjiaoSpellSlotReadout Readout = F2.Magic->GetSpellSlotReadout();
	TestEqual(TEXT("读档已用恢复"), Readout.RemainingByRing[1], 1);
	TestEqual(TEXT("读档记忆恢复"), Readout.Memorized.Num(), 1);
	TestEqual(TEXT("读档增益恢复"), F2.Magic->GetBuffReadout().SpellBuffs.Num(), 1);
	return true;
}

// ============================================================ GWT-MGC-06：接缝不猜值（缺行断言）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoMgcMissingRowTest, "Anjiao.Magic.GWT-MGC-06.MissingRowAssert", Flags)
bool FAnjiaoMgcMissingRowTest::RunTest(const FString& Parameters)
{
	FAnjiaoMagicFixture F;
	F.Setup();
	// SLOT-CAP 缺 3 级行 ⇒ 读数断言报 OPEN-0008/0021（FCheckScope 捕获）。
	FAnjiaoClsProgression P = F.Prog->GetProgression();
	P.Level = 3;
	F.Prog->RestoreFromSave(P);
	FCheckScope Scope("SLOT-CAP");
	F.Magic->GetSpellSlotReadout();
	TestTrue(TEXT("缺行断言被捕获"), Scope.GetCount() > 0);
	return true;
}

#endif