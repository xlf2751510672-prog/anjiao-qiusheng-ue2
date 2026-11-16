// Anjiao · C8 MOD-CLS 自动化判据（GWT-CLS-01~10 运行时半；静态半在 Scripts/cls_check.py）。
// 夹具手法同 C3~C7：transient Outer 直构、免构造 Actor、[测试值] 配置、FCheckScope 捕获断言。
// 纪律：夹具值标 [测试值]，不冒充生产口径（⛔ 值仍待内容导入批次）；判据词避撞。
#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Tests/CheckScope.h"
#include "Progression/AnjiaoProgressionComponent.h"
#include "Progression/AnjiaoClsCfgView.h"
#include "Services/AnjiaoClsRules.h"
#include "Services/AnjiaoStackRules.h"
#include "UObject/StrongObjectPtr.h"

using namespace AnjiaoClsCfgIds;

namespace
{
	constexpr auto Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	// ---- [测试值] 职业配置夹具 ----

	void PutCls(FAnjiaoClsCfgView& V, FName Id, int32 HpFixed, EAnjiaoCasterKind Kind, int32 MaxRing, int32 Cap)
	{
		FAnjiaoClsCfgRow R;
		R.Id = Id; R.HpFixedPerLevel = HpFixed; R.CasterKind = Kind; R.MaxRing = MaxRing; R.LevelCap = Cap;
		R.SourceRef = TEXT("[测试值]");
		V.Rows.Add(Id, R);
	}

	void PutXp(FAnjiaoClsCfgView& V, int32 Level, int32 Threshold)
	{
		FAnjiaoClsCfgRow R;
		R.Id = FName(*FString::Printf(TEXT("CLS-XP-%02d"), Level));
		R.XpThreshold = Threshold;
		R.SourceRef = TEXT("[测试值]");
		V.Rows.Add(R.Id, R);
	}

	void PutXpSrc(FAnjiaoClsCfgView& V, FName Id, int32 Grant, bool bOnce)
	{
		FAnjiaoClsCfgRow R;
		R.Id = Id; R.XpGrant = Grant; R.bOnce = bOnce; R.SourceRef = TEXT("[测试值]");
		V.Rows.Add(Id, R);
	}

	void PutFeature(FAnjiaoClsCfgView& V, FName Id, int32 Unlock, int32 Cap, EAnjiaoRestKind Reset,
		FName Pool = NAME_None, int32 Value = 0, EAnjiaoStackKind Kind = EAnjiaoStackKind::ADDITIVE)
	{
		FAnjiaoClsCfgRow R;
		R.Id = Id; R.UnlockLevel = Unlock; R.UsesCap = Cap; R.ResetOn = Reset;
		R.ContributionPool = Pool; R.ContributionValue = Value; R.ContributionKind = Kind;
		R.SourceRef = TEXT("[测试值]");
		V.Rows.Add(Id, R);
	}

	FAnjiaoClsCfgView MakeClsCfg()
	{
		FAnjiaoClsCfgView V;
		// 战士 [测试值]（d10→6，非施法者，12 级封顶）。
		PutCls(V, ClassFighter, 6, EAnjiaoCasterKind::NONE, 0, 0);
		PutCls(V, ClassCapFighter, 0, EAnjiaoCasterKind::NONE, 0, 12);
		// XP 曲线 [测试值]（1→12 级阈值；值 ⛔OPEN-0008）。
		PutXp(V, 1, 0); PutXp(V, 2, 300); PutXp(V, 3, 900); PutXp(V, 4, 2200);
		PutXp(V, 5, 4200); PutXp(V, 6, 7000); PutXp(V, 7, 10500); PutXp(V, 8, 15000);
		PutXp(V, 9, 20500); PutXp(V, 10, 27000); PutXp(V, 11, 35000); PutXp(V, 12, 45000);
		// 经验来源 [测试值]（击杀可重复 10；首次制作一次性 10）。
		PutXpSrc(V, XpSrcKill, 10, false);
		PutXpSrc(V, XpSrcCraftFirst, 10, true);
		// 战士能力 [测试值]（回气 Lv1 长休 1 次；额外攻击 Lv5 −30%；强化 Lv11 −50%）。
		PutFeature(V, FeatureSecondWind, 1, 1, EAnjiaoRestKind::LONG);
		PutFeature(V, FeatureActionSurge, 2, 1, EAnjiaoRestKind::LONG);
		PutFeature(V, FeatureExtraAttack, 5, 0, EAnjiaoRestKind::LONG, FName(TEXT("ATTACK_INTERVAL")), 700, EAnjiaoStackKind::RATIO);
		PutFeature(V, FeatureExtraAttackImproved, 11, 0, EAnjiaoRestKind::LONG, FName(TEXT("ATTACK_INTERVAL")), 500, EAnjiaoStackKind::RATIO);
		// 风格 [测试值]（防御 AC+1）。
		FAnjiaoClsCfgRow Style; Style.Id = StyleDefense; Style.ContributionPool = FName(TEXT("AC_OTHER"));
		Style.ContributionValue = 1; Style.ContributionKind = EAnjiaoStackKind::ADDITIVE; Style.SourceRef = TEXT("[测试值]");
		V.Rows.Add(StyleDefense, Style);
		// 子职 [测试值]（勇士 Lv3）。
		FAnjiaoClsCfgRow Sub; Sub.Id = SubclassChampion; Sub.ParentClassRowId = ClassFighter; Sub.SubclassTierLevel = 3; Sub.SourceRef = TEXT("[测试值]");
		V.Rows.Add(SubclassChampion, Sub);
		// 武器专精 [测试值]（+1 档）。
		FAnjiaoClsCfgRow Mastery; Mastery.Id = FName(TEXT("CLS-MASTERY-LONGSWORD")); Mastery.MasteryDiceStep = 1; Mastery.SourceRef = TEXT("[测试值]");
		V.Rows.Add(Mastery.Id, Mastery);
		V.bReady = true;
		return V;
	}

	struct FAnjiaoProgressionFixture
	{
		TStrongObjectPtr<UAnjiaoProgressionComponent> Prog;
		int32 PointsRequested = 0;
		int32 HpFullLevels = 0;

		void Setup(int32 StartLevel = 1, int32 StartXp = 0)
		{
			Prog.Reset(NewObject<UAnjiaoProgressionComponent>(GetTransientPackage()));
			FAnjiaoClsProgression P;
			P.ClassRowId = ClassFighter;
			P.Level = StartLevel;
			P.XpTotal = StartXp;
			Prog->InitializeForTest(MakeClsCfg(), MoveTemp(P));
			Prog->SetPointsRequestSink([this](int32 Delta, FName) { PointsRequested += Delta; });
			Prog->SetLevelUpHpSink([this](int32) { ++HpFullLevels; });
			Prog->SetSimSecondsResolver([]() -> int64 { return 0; });
		}
	};
}

// ============================================================ GWT-CLS-03 加值单点（转调 API-CHT-002）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoClsProficiencyTest, "Anjiao.Progression.GWT-CLS-03.ProficiencySinglePoint", Flags)
bool FAnjiaoClsProficiencyTest::RunTest(const FString& Parameters)
{
	FAnjiaoProgressionFixture F;
	F.Setup(1, 0);
	// 四阶 +1/+2/+3/+4 锚定 1/5/9/12（恒等于 API-CHT-002）。
	TestEqual(TEXT("Lv1 加值 = API-CHT-002"), F.Prog->GetProficiencyBonus(), AnjiaoStackRules::ProficiencyBonusOf(1));
	F.Prog->RestoreFromSave([&]{ FAnjiaoClsProgression P; P.ClassRowId = ClassFighter; P.Level = 5; return P; }());
	TestEqual(TEXT("Lv5 加值 +2"), F.Prog->GetProficiencyBonus(), 2);
	F.Prog->RestoreFromSave([&]{ FAnjiaoClsProgression P; P.ClassRowId = ClassFighter; P.Level = 9; return P; }());
	TestEqual(TEXT("Lv9 加值 +3"), F.Prog->GetProficiencyBonus(), 3);
	F.Prog->RestoreFromSave([&]{ FAnjiaoClsProgression P; P.ClassRowId = ClassFighter; P.Level = 12; return P; }());
	TestEqual(TEXT("Lv12 加值 +4"), F.Prog->GetProficiencyBonus(), 4);
	return true;
}

// ============================================================ GWT-CLS-04 XP 封顶 + 每级一条沿

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoClsXpCapTest, "Anjiao.Progression.GWT-CLS-04.XpCapAndPerLevelEvent", Flags)
bool FAnjiaoClsXpCapTest::RunTest(const FString& Parameters)
{
	FAnjiaoProgressionFixture F;
	F.Setup(1, 0);
	int32 LevelEvents = 0;
	F.Prog->OnLevelChanged().AddLambda([&LevelEvents](const FAnjiaoLevelChangedEvent&) { ++LevelEvents; });
	// 授予 900 XP ⇒ 连升到 3 级（阈值 300/900），每级一条沿（共 2）。
	const FAnjiaoXpGrantOutcome Out = F.Prog->GrantXp(XpSrcKill, 90);
	TestEqual(TEXT("授予 900 XP"), Out.XpGranted, 900);
	TestEqual(TEXT("连升 2 级"), Out.LevelsGained, 2);
	TestEqual(TEXT("每级一条沿（共 2）"), LevelEvents, 2);
	TestEqual(TEXT("等级 = 3"), F.Prog->GetProgression().Level, 3);
	// 封顶：12 级再授予 ⇒ 等级不变、bCapReached、无沿。
	F.Prog->RestoreFromSave([&]{ FAnjiaoClsProgression P; P.ClassRowId = ClassFighter; P.Level = 12; P.XpTotal = 45000; return P; }());
	const int32 Before = LevelEvents;
	const FAnjiaoXpGrantOutcome CapOut = F.Prog->GrantXp(XpSrcKill, 100);
	TestTrue(TEXT("封顶 bCapReached"), CapOut.bCapReached);
	TestEqual(TEXT("封顶等级不变"), F.Prog->GetProgression().Level, 12);
	TestEqual(TEXT("封顶无沿"), LevelEvents, Before);
	return true;
}

// ============================================================ GWT-CLS-05 一次性选定不可改

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoClsSelectOnceTest, "Anjiao.Progression.GWT-CLS-05.SelectOnceImmutable", Flags)
bool FAnjiaoClsSelectOnceTest::RunTest(const FString& Parameters)
{
	FAnjiaoProgressionFixture F;
	F.Setup(1, 0);
	TestTrue(TEXT("Lv1 选风格成功"), F.Prog->SelectFightingStyle(StyleDefense));
	TestFalse(TEXT("再选风格拒绝（终身不可改）"), F.Prog->SelectFightingStyle(StyleDefense));
	TestEqual(TEXT("风格字段不变"), F.Prog->GetProgression().FightingStyleRowId, StyleDefense);
	// 子职 Lv3 才可選。
	TestFalse(TEXT("Lv1 选子职拒绝（等级不足）"), F.Prog->SelectSubclass(SubclassChampion));
	F.Prog->RestoreFromSave([&]{ FAnjiaoClsProgression P; P.ClassRowId = ClassFighter; P.Level = 3; return P; }());
	TestTrue(TEXT("Lv3 选子职成功"), F.Prog->SelectSubclass(SubclassChampion));
	TestFalse(TEXT("再选子职拒绝"), F.Prog->SelectSubclass(SubclassChampion));
	return true;
}

// ============================================================ GWT-CLS-06 接缝不猜值（缺行断言）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoClsSeamAssertTest, "Anjiao.Progression.GWT-CLS-06.MissingRowAssert", Flags)
bool FAnjiaoClsSeamAssertTest::RunTest(const FString& Parameters)
{
	FAnjiaoProgressionFixture F;
	F.Setup(1, 0);
	// XP-SRC 缺行 ⇒ 断言报 OPEN-0008/0019。
	{
		FCheckScope Scope("OPEN-0008");
		F.Prog->GrantXp(FName(TEXT("CLS-XP-SRC-NONEXIST")), 1);
		TestTrue(TEXT("XP 来源缺行 → 断言 ≥ 1 次"), Scope.GetCount() >= 1);
	}
	// FEATURE 缺行 ⇒ 断言报 OPEN-0008。
	{
		FCheckScope Scope("OPEN-0008");
		F.Prog->GetFeatureReadout(FName(TEXT("CLS-FEATURE-NONEXIST")));
		TestTrue(TEXT("能力缺行 → 断言 ≥ 1 次"), Scope.GetCount() >= 1);
	}
	// API-CLS-008 只回选择、不报错（空选择合法）。
	TestTrue(TEXT("空专精选择合法"), F.Prog->GetWeaponMasterySelection().IsNone());
	return true;
}

// ============================================================ GWT-CLS-08 只出贡献项

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoClsContributionTest, "Anjiao.Progression.GWT-CLS-08.ContributionOnly", Flags)
bool FAnjiaoClsContributionTest::RunTest(const FString& Parameters)
{
	FAnjiaoProgressionFixture F;
	F.Setup(5, 4200);
	F.Prog->SelectFightingStyle(StyleDefense);
	// 风格贡献项（防御 AC+1，ADDITIVE）。
	const TArray<FAnjiaoStackContribution> Style = F.Prog->GetStyleContributions();
	TestEqual(TEXT("风格出 1 项贡献"), Style.Num(), 1);
	TestTrue(TEXT("风格贡献 ADDITIVE"), Style[0].Kind == EAnjiaoStackKind::ADDITIVE);
	TestEqual(TEXT("风格贡献值 +1"), Style[0].Value, 1);
	// 攻击间隔 RATIO 贡献（Lv5 −30% ⇒ 700）。
	const FAnjiaoStackContribution Interval = F.Prog->GetAttackIntervalContribution();
	TestTrue(TEXT("间隔贡献 RATIO"), Interval.Kind == EAnjiaoStackKind::RATIO);
	TestEqual(TEXT("Lv5 间隔比率 700"), Interval.Value, 700);
	// Lv11 替换 −50%（不叠加）。
	F.Prog->RestoreFromSave([&]{ FAnjiaoClsProgression P; P.ClassRowId = ClassFighter; P.Level = 11; P.FightingStyleRowId = StyleDefense; return P; }());
	TestEqual(TEXT("Lv11 间隔比率 500（替换）"), F.Prog->GetAttackIntervalContribution().Value, 500);
	return true;
}

// ============================================================ GWT-CLS-09 休息幂等

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoClsRestIdempotentTest, "Anjiao.Progression.GWT-CLS-09.RestIdempotent", Flags)
bool FAnjiaoClsRestIdempotentTest::RunTest(const FString& Parameters)
{
	FAnjiaoProgressionFixture F;
	F.Setup(1, 0);
	int32 ResetEvents = 0;
	F.Prog->OnFeatureUsesReset().AddLambda([&ResetEvents](const FAnjiaoFeatureResetEvent&) { ++ResetEvents; });
	// 消耗回气 1 次。
	TestTrue(TEXT("回气可消耗"), F.Prog->SpendFeatureUse(FeatureSecondWind));
	TestFalse(TEXT("回气次数耗尽"), F.Prog->SpendFeatureUse(FeatureSecondWind));
	// 长休清零 ⇒ 发一条沿；同周期再调短路。
	F.Prog->ResetFeatureUses(EAnjiaoRestKind::LONG);
	TestEqual(TEXT("长休发一条沿"), ResetEvents, 1);
	TestEqual(TEXT("回气次数清零"), F.Prog->GetFeatureReadout(FeatureSecondWind).UsesRemaining, 1);
	F.Prog->ResetFeatureUses(EAnjiaoRestKind::LONG);
	TestEqual(TEXT("同周期再调短路（仍 1 条）"), ResetEvents, 1);
	return true;
}

// ============================================================ GWT-CLS-10 一次性来源幂等 + 已授予集单点

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoClsOnceXpTest, "Anjiao.Progression.GWT-CLS-10.OnceXpIdempotent", Flags)
bool FAnjiaoClsOnceXpTest::RunTest(const FString& Parameters)
{
	FAnjiaoProgressionFixture F;
	F.Setup(1, 0);
	const FName Key = FName(TEXT("RECIPE-BREAD"));
	// 首次授予 ⇒ 10 XP + 键入集。
	const FAnjiaoXpGrantOutcome First = F.Prog->GrantXpOnce(XpSrcCraftFirst, Key);
	TestEqual(TEXT("首次授予 10 XP"), First.XpGranted, 10);
	TestFalse(TEXT("首次非已授予"), First.bAlreadyGranted);
	TestTrue(TEXT("键入 OnceXpKeys"), F.Prog->GetProgression().OnceXpKeys.Contains(Key));
	// 同键再调 ⇒ 零授予、bAlreadyGranted、XpTotal 不变。
	const int32 XpBefore = F.Prog->GetProgression().XpTotal;
	const FAnjiaoXpGrantOutcome Second = F.Prog->GrantXpOnce(XpSrcCraftFirst, Key);
	TestEqual(TEXT("二次零授予"), Second.XpGranted, 0);
	TestTrue(TEXT("二次 bAlreadyGranted"), Second.bAlreadyGranted);
	TestEqual(TEXT("XpTotal 不变"), F.Prog->GetProgression().XpTotal, XpBefore);
	// 一次性来源误用 GrantXp ⇒ 断言 + 零副作用（断言消息含 GrantXpOnce，过滤词与之匹配）。
	{
		FCheckScope Scope("GrantXpOnce");
		const FAnjiaoXpGrantOutcome Misuse = F.Prog->GrantXp(XpSrcCraftFirst, 1);
		TestEqual(TEXT("误用零授予"), Misuse.XpGranted, 0);
		TestTrue(TEXT("误用断言 ≥ 1 次"), Scope.GetCount() >= 1);
	}
	return true;
}

// ============================================================ GWT-CLS 半施法者取整 + 武器专精骰梯

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoClsRulesTest, "Anjiao.Progression.Rules.HalfCasterAndMastery", Flags)
bool FAnjiaoClsRulesTest::RunTest(const FString& Parameters)
{
	// 半施法者：减半四舍五入、至少 0、最高 3 环。
	TestEqual(TEXT("0 级 → 0 环"), AnjiaoClsRules::HalfCasterRings(0), 0);
	TestEqual(TEXT("3 级 → 2 环（1.5 四舍五入）"), AnjiaoClsRules::HalfCasterRings(3), 2);
	TestEqual(TEXT("5 级 → 3 环"), AnjiaoClsRules::HalfCasterRings(5), 3);
	TestEqual(TEXT("12 级 → 3 环封顶"), AnjiaoClsRules::HalfCasterRings(12), 3);
	// 武器专精骰梯：+1 档进一位，到顶（7 = 3d6）不再升。
	FAnjiaoClsCfgRow Mastery; Mastery.MasteryDiceStep = 1;
	TestEqual(TEXT("0 档 → 1 档"), AnjiaoClsRules::EvaluateMasteryStep(0, &Mastery), 1);
	TestEqual(TEXT("6 档 → 7 档"), AnjiaoClsRules::EvaluateMasteryStep(6, &Mastery), 7);
	TestEqual(TEXT("7 档到顶不再升"), AnjiaoClsRules::EvaluateMasteryStep(7, &Mastery), 7);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS