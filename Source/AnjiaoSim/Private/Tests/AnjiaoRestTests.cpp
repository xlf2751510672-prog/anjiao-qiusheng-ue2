// Anjiao · C12 休息链自动化判据（GWT-REST-01~07 运行时半；静态半在 Scripts/rest_check.py）。
// 夹具手法同 C3~C11：transient Outer 直构、免构造 Actor、[测试值] 配置、FCheckScope 捕获断言、每夹具独立时钟。
// 休息链步序权威在 UAnjiaoCharacterComponent::RequestRest（MOD-CHR，SEQ-REST S1~S6/L1~L9）。
#if WITH_DEV_AUTOMATION_TESTS

#include "AnjiaoC12Fixture.h"

using namespace AnjiaoC12;

namespace
{
	// 建帐篷（长休载体；落成态）。
	void BuildTent(FFixture& F)
	{
		F.Facility->BeginBuild(FName(TEXT("FAC-TENT")), EAnjiaoFacilityTier::T0, FAnjiaoCellKey());
		// 快进过建造工时（10 秒）落成。
		F.Clock->RequestFastForward(F.Clock->GetSimSeconds() + 20);
	}

	// 建木床（长休载体高档；内容导入批分档判据用）。
	void BuildBed(FFixture& F)
	{
		FAnjiaoCellKey BedCell; BedCell.X = 5; BedCell.Y = 5;
		F.Facility->BeginBuild(FName(TEXT("FAC-BED")), EAnjiaoFacilityTier::T0, BedCell);
		F.Clock->RequestFastForward(F.Clock->GetSimSeconds() + 20);
	}
}

// ============================================================ GWT-REST-01：短休产出与生命骰

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoRest01Test, "Anjiao.Rest.GWT-REST-01.ShortRestHitDie", Flags)
bool FAnjiaoRest01Test::RunTest(const FString& Parameters)
{
	FFixture F; F.Setup(false);
	// 饥饿压低到非饱腹档（周期体力恢复走 NORMAL 档，600 秒仅 +6，不掩盖 S3 半量恢复断言；
	// 需求层短休期间清醒可活动，周期恢复照跑是正常行为，↑ 需/13-combat 2.3.8）。
	F.Char->ApplyHungerDelta(-50, FName(TEXT("TEST-HUNGER-DRAIN")));
	// 体力未满（50）+ HD 剩余 ≥1（等级 1，已用 0）。
	F.Char->SpendVigor(50, FName(TEXT("TEST-DRAIN")));
	const int32 HpBefore = F.Dmg->GetCurrentHp();
	// 扣 8 HP（>生命骰 6）：恢复不触 MaxHp 钳制，可精确断言（夹具 CON 10 ⇒ MaxHp 12）。
	F.Dmg->ApplyHpDelta(-8, FName(TEXT("TEST-WOUND")));
	const int32 HpWounded = F.Dmg->GetCurrentHp();

	int32 RestEventCount = 0, ClsResetCount = 0;
	F.Char->OnRestSettled().AddLambda([&RestEventCount](const FAnjiaoRestSettledEvent&) { ++RestEventCount; });
	F.Prog->OnFeatureUsesReset().AddLambda([&ClsResetCount](const FAnjiaoFeatureResetEvent&) { ++ClsResetCount; });

	const FAnjiaoRestOutcome Out = F.Char->RequestRest(EAnjiaoRestKind::SHORT, /*bSpendHitDie*/ true);
	TestTrue(TEXT("短休结算成功"), Out.bSettled);
	// 体力 = 周期恢复（NORMAL 档 600 秒 +6）+ S3 半量恢复（上限 100 半量 50），钳在域内 ⇒ 100。
	TestEqual(TEXT("体力恢复至上限（周期+S3 半量）"), F.Char->GetPressureReadout(EAnjiaoPressureId::VIGOR).CurrentValue, 100);
	// HP 恢复 = 固定值 6 + CON 调整值（夹具默认 CON 10 ⇒ +0；不掷骰，↑ 需/15-class 5.1）。
	const int32 ConMod = AnjiaoAttributeRules::AbilityModifierOf(F.Char->GetAbilityScore(EAnjiaoAbility::CON));
	TestEqual(TEXT("生命骰恢复 = 固定值+CON"), F.Dmg->GetCurrentHp(), HpWounded + 6 + ConMod);
	TestEqual(TEXT("HD 已用恰 +1"), F.Char->GetAttributes().HitDiceSpent, 1);
	TestEqual(TEXT("EVT-CHR-002 恰一条"), RestEventCount, 1);
	TestEqual(TEXT("EVT-CLS-002 恰一条"), ClsResetCount, 1);

	// HD 剩余 = 0 时再消耗 ⇒ 拒绝零副作用。
	const FAnjiaoHitDieOutcome Reject = F.Char->SpendHitDie();
	TestFalse(TEXT("HD 耗尽拒绝"), Reject.bSpent);
	TestEqual(TEXT("HD 已用不变"), F.Char->GetAttributes().HitDiceSpent, 1);

	// 需求层样本（↑ 需/12-character 3.1.2d：STR 17 / CON 14）：生命骰 = 6 + CON(+2) = 8。
	F.Char->SetBaseAbilityScore(EAnjiaoAbility::STR, 17, FName(TEXT("TEST-SAMPLE")));
	F.Char->SetBaseAbilityScore(EAnjiaoAbility::CON, 14, FName(TEXT("TEST-SAMPLE")));
	F.Char->ResetHitDice();
	F.Dmg->ApplyHpDelta(-10, FName(TEXT("TEST-WOUND2")));
	const int32 HpWounded2 = F.Dmg->GetCurrentHp();
	const FAnjiaoRestOutcome Out2 = F.Char->RequestRest(EAnjiaoRestKind::SHORT, /*bSpendHitDie*/ true);
	TestTrue(TEXT("样本短休结算成功"), Out2.bSettled);
	// 生命骰恰一颗 = 6 + CON(+2) = 8（HP 无周期恢复，精确断言）。
	TestEqual(TEXT("样本生命骰恢复 8（6+CON2）"), F.Dmg->GetCurrentHp(), HpWounded2 + 8);
	TestEqual(TEXT("样本 HD 已用恰 +1"), F.Char->GetAttributes().HitDiceSpent, 1);
	return true;
}

// ============================================================ GWT-REST-02：长休跨夜与全回

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoRest02Test, "Anjiao.Rest.GWT-REST-02.LongRestFull", Flags)
bool FAnjiaoRest02Test::RunTest(const FString& Parameters)
{
	FFixture F; F.Setup(false);
	BuildTent(F);
	// 起点设为夜间（SimSeconds=0 落夜间）；扣体力/HP/理智 + 用 HD + 用法术位（战士无法术位，用能力次数）。
	F.Char->SpendVigor(60, FName(TEXT("TEST-DRAIN")));
	// 扣 MaxHp−1：SpendHitDie 回 6 后余 5，长休帐篷档 +7 不触 MaxHp 钳制（可精确断言）。
	F.Dmg->ApplyHpDelta(-(F.Dmg->GetMaxHp() - 1), FName(TEXT("TEST-WOUND")));
	F.Char->SpendHitDie(); // HD 已用 1（回 6 HP）
	F.Prog->SpendFeatureUse(AnjiaoClsCfgIds::FeatureSecondWind); // 能力次数已用

	int32 RestEventCount = 0;
	F.Char->OnRestSettled().AddLambda([&RestEventCount](const FAnjiaoRestSettledEvent& E)
	{
		if (E.RestKind == EAnjiaoRestKind::LONG) { ++RestEventCount; }
	});

	const int64 Before = F.Clock->GetSimSeconds();
	const FAnjiaoRestOutcome Out = F.Char->RequestRest(EAnjiaoRestKind::LONG, false);
	TestTrue(TEXT("长休结算成功"), Out.bSettled);
	// 时钟到达次日拂晓（6:00）。
	const int64 Arrived = F.Clock->GetSimSeconds();
	TestTrue(TEXT("时钟推进到次日拂晓"), Arrived > Before);
	TestEqual(TEXT("到达时刻 6:00"), AnjiaoTimeRules::HourOfDay(AnjiaoTimeRules::SecOfDay(Arrived)), 6);
	// HP 恢复（帐篷载体档 65%，↑ 需/13-combat 2.3.8）+ 体力全恢复 + HD 全回满 + 能力次数清零。
	// 基线 5（MaxHp−1 伤口 − HD 回 6）+ MaxHp×65%=7 ⇒ 12 恰不触钳制，精确断言。
	TestEqual(TEXT("HP 按帐篷档 65% 恢复"), F.Dmg->GetCurrentHp(), 5 + F.Dmg->GetMaxHp() * 65 / 100);
	TestEqual(TEXT("体力全恢复"), F.Char->GetPressureReadout(EAnjiaoPressureId::VIGOR).CurrentValue, 100);
	TestEqual(TEXT("HD 全回满"), F.Char->GetAttributes().HitDiceSpent, 0);
	TestEqual(TEXT("能力次数清零"), F.Prog->GetFeatureReadout(AnjiaoClsCfgIds::FeatureSecondWind).UsesRemaining, 1);
	TestEqual(TEXT("EVT-CHR-002 LONG 恰一条"), RestEventCount, 1);
	return true;
}

// ============================================================ GWT-REST-04：代谢减半不是加满

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoRest04Test, "Anjiao.Rest.GWT-REST-04.MetabolismHalf", Flags)
bool FAnjiaoRest04Test::RunTest(const FString& Parameters)
{
	FFixture F; F.Setup(false);
	BuildTent(F);
	// 睡前饥饿 X=100；长休跨夜（含一个日锚点 6:00）。
	const int32 HungerBefore = F.Char->GetPressureReadout(EAnjiaoPressureId::HUNGER).CurrentValue;
	const FAnjiaoRestOutcome Out = F.Char->RequestRest(EAnjiaoRestKind::LONG, false);
	TestTrue(TEXT("长休结算成功"), Out.bSettled);
	const int32 HungerAfter = F.Char->GetPressureReadout(EAnjiaoPressureId::HUNGER).CurrentValue;
	// 醒来饥饿 < 睡前（扣了代谢），且不是满值（代谢减半，不是加满）。
	TestTrue(TEXT("醒来饥饿低于睡前（扣代谢）"), HungerAfter < HungerBefore);
	TestTrue(TEXT("醒来饥饿不是加满（仍 ≤ 睡前）"), HungerAfter <= HungerBefore);
	// 代谢减半：扣减量 = 正常代谢 ×0.5（日代谢 40+CON×2=40，减半 20）。
	// 注：长休窗口内日锚点按倍率计账；扣减量应为 20（40×0.5）。
	TestEqual(TEXT("代谢减半扣 20"), HungerBefore - HungerAfter, 20);
	return true;
}

// ============================================================ GWT-REST-05：准入零副作用 + 不降级

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoRest05Test, "Anjiao.Rest.GWT-REST-05.AdmissionZeroSideEffect", Flags)
bool FAnjiaoRest05Test::RunTest(const FString& Parameters)
{
	FFixture F; F.Setup(false);
	// 无帐篷 ⇒ 长休拒绝（不降级为短休）。
	const int64 ClockBefore = F.Clock->GetSimSeconds();
	const int32 VigorBefore = F.Char->GetPressureReadout(EAnjiaoPressureId::VIGOR).CurrentValue;
	const FAnjiaoRestOutcome NoFacility = F.Char->RequestRest(EAnjiaoRestKind::LONG, false);
	TestFalse(TEXT("无设施长休拒绝"), NoFacility.bSettled);
	TestEqual(TEXT("拒绝时时钟零变化"), F.Clock->GetSimSeconds(), ClockBefore);
	TestEqual(TEXT("拒绝时体力零变化"), F.Char->GetPressureReadout(EAnjiaoPressureId::VIGOR).CurrentValue, VigorBefore);

	// 战斗态 ⇒ 短休也拒绝。
	BuildTent(F);
	F.Gate->ReportCombatAnchor(EAnjiaoCombatAnchorKind::DAMAGE_TAKEN, 1, F.Clock->GetSimSeconds());
	const FAnjiaoRestOutcome InCombat = F.Char->RequestRest(EAnjiaoRestKind::SHORT, true);
	TestFalse(TEXT("战斗态短休拒绝"), InCombat.bSettled);
	return true;
}

// ============================================================ 内容导入批：长休 HP 载体分档（床档 50/65/75，↑ 需/13-combat 2.3.8）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoRestCarrierTierTest, "Anjiao.Rest.CarrierTier.HpRatioByCarrier", Flags)
bool FAnjiaoRestCarrierTierTest::RunTest(const FString& Parameters)
{
	// ① 最优载体 = HP 档最高（帐篷 65 + 木床 75 ⇒ 取木床）。
	{
		FFixture F; F.Setup(false);
		BuildTent(F);
		BuildBed(F);
		F.Dmg->ApplyHpDelta(-10, FName(TEXT("TEST-WOUND"))); // MaxHp 12 ⇒ 伤后 2
		const FAnjiaoRestOutcome Out = F.Char->RequestRest(EAnjiaoRestKind::LONG, false);
		TestTrue(TEXT("双载体长休结算成功"), Out.bSettled);
		TestEqual(TEXT("HP 按最优载体木床档 75% 恢复"), F.Dmg->GetCurrentHp(), 2 + F.Dmg->GetMaxHp() * 75 / 100);
	}
	// ② 单帐篷 ⇒ 65% 档。
	{
		FFixture F; F.Setup(false);
		BuildTent(F);
		F.Dmg->ApplyHpDelta(-10, FName(TEXT("TEST-WOUND")));
		const FAnjiaoRestOutcome Out = F.Char->RequestRest(EAnjiaoRestKind::LONG, false);
		TestTrue(TEXT("单帐篷长休结算成功"), Out.bSettled);
		TestEqual(TEXT("HP 按帐篷档 65% 恢复"), F.Dmg->GetCurrentHp(), 2 + F.Dmg->GetMaxHp() * 65 / 100);
	}
	// ③ 单木床 ⇒ 75% 档。
	{
		FFixture F; F.Setup(false);
		BuildBed(F);
		F.Dmg->ApplyHpDelta(-10, FName(TEXT("TEST-WOUND")));
		const FAnjiaoRestOutcome Out = F.Char->RequestRest(EAnjiaoRestKind::LONG, false);
		TestTrue(TEXT("单木床长休结算成功"), Out.bSettled);
		TestEqual(TEXT("HP 按木床档 75% 恢复"), F.Dmg->GetCurrentHp(), 2 + F.Dmg->GetMaxHp() * 75 / 100);
	}
	// ④ 无档行载体 ⇒ 回落基础行 50% 下限（不猜值；地铺语义，经存档恢复口注入实例）。
	{
		FFixture F; F.Setup(false);
		FAnjiaoFacilityInstances Inst;
		FAnjiaoFacilityEntry FloorBed;
		FloorBed.FacilityInstanceId = 1;
		FloorBed.RowId = FName(TEXT("FAC-FLOOR-BED")); // 无 PRS-MULT-REST-LONG-HP-FAC-FLOOR-BED 档行
		FloorBed.BuildDeadlineSimSeconds = -1; // 落成
		Inst.Instances.Add(FloorBed);
		Inst.NextFacilityInstanceId = 2;
		FAnjiaoFacilitySlots Slots; FAnjiaoFacilityWear Wear; FAnjiaoFacilityStorage Storage;
		F.Facility->ImportState(MoveTemp(Inst), MoveTemp(Slots), MoveTemp(Wear), MoveTemp(Storage));
		// 设施条件放宽（模拟地铺合法）：载体接缝返回地铺行，RequestRest 查无档行 ⇒ 回落基础行。
		F.Char->SetRestFacilityCheckFn([]() -> bool { return true; });
		F.Char->SetLongRestCarrierFn([]() -> FName { return FName(TEXT("FAC-FLOOR-BED")); });
		F.Dmg->ApplyHpDelta(-10, FName(TEXT("TEST-WOUND")));
		const FAnjiaoRestOutcome Out = F.Char->RequestRest(EAnjiaoRestKind::LONG, false);
		TestTrue(TEXT("无档行载体长休结算成功（回落）"), Out.bSettled);
		TestEqual(TEXT("HP 回落基础行 50% 下限"), F.Dmg->GetCurrentHp(), 2 + F.Dmg->GetMaxHp() * 50 / 100);
	}
	// ⑤ 无任何载体 ⇒ 拒绝（零副作用，不降级）。
	{
		FFixture F; F.Setup(false);
		const FAnjiaoRestOutcome Out = F.Char->RequestRest(EAnjiaoRestKind::LONG, false);
		TestFalse(TEXT("无载体长休拒绝"), Out.bSettled);
		TestEqual(TEXT("拒绝理由 = 无设施"), Out.BlockReasonRowId, FName(TEXT("REST-BLOCK-NO-FACILITY")));
	}
	return true;
}

// ============================================================ GWT-REST-07：休息幂等（能力次数清零同周期短路）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoRest07Test, "Anjiao.Rest.GWT-REST-07.Idempotent", Flags)
bool FAnjiaoRest07Test::RunTest(const FString& Parameters)
{
	FFixture F; F.Setup(false);
	F.Prog->SpendFeatureUse(AnjiaoClsCfgIds::FeatureSecondWind);
	int32 ClsResetCount = 0;
	F.Prog->OnFeatureUsesReset().AddLambda([&ClsResetCount](const FAnjiaoFeatureResetEvent&) { ++ClsResetCount; });
	// 同一模拟秒连调两次 ResetFeatureUses（同周期）⇒ 第二次短路。
	F.Prog->ResetFeatureUses(EAnjiaoRestKind::LONG);
	F.Prog->ResetFeatureUses(EAnjiaoRestKind::LONG);
	TestEqual(TEXT("同周期清零只发一条沿"), ClsResetCount, 1);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
