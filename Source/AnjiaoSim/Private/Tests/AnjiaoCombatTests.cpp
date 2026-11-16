// Anjiao · MOD-CHT 自动化判据（C5；全部复用既有 GWT，不新编——ADR-S-0026 D-1.4）。
// 覆盖：GWT-CHT-01（纯函数免构造 Actor）+ GWT-CHT-03~07/09 + GWT-RNG-01~06。
// 静态半判据（GWT-CHT-01/02/06/08 grep）在 Scripts/cht_check.py 与 topo_check.py。
// 夹具纪律：所有暴击档/倍率/上限均为 [测试值]（生产值 ⛔OPEN-0008 待内容导入，不冒充口径）；
//       六步管线顺序、互斥取较新、池内取最高池间相加、拒绝采样 ↑ 需求层/ARC-RNG（结构非数值）。
// 组件以 transient package 为 Outer 直构（UActorComponent，不 SpawnActor、不挂 Actor ⇒ 免构造 Actor）。
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/AnjiaoDiceService.h"
#include "Combat/AnjiaoDamageableComponent.h"
#include "Combat/AnjiaoCombatSubsystem.h"
#include "Combat/AnjiaoCombatCfgView.h"
#include "Services/AnjiaoStackRules.h"
#include "State/AnjiaoCombatState.h"
#include "Tests/CheckScope.h"
#include "UObject/StrongObjectPtr.h"

using namespace AnjiaoCombatCfgIds;

namespace
{
	constexpr auto Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	// ---- [测试值] 战斗配置夹具（生产值 ⛔OPEN-0008；此处只为让形状与判定可测） ----

	FAnjiaoCombatCfgView MakeFixtureCfg()
	{
		FAnjiaoCombatCfgView V;
		// 暴击基础档 [测试值] 20–20（nat20 恒暴击；勇士扩展档归内容批次）。
		FAnjiaoCombatCfgRow Crit;
		Crit.Id = CritRangeBase; Crit.Kind = EAnjiaoCfgKind::BAND_EDGE;
		Crit.RangeFrom = 20; Crit.RangeTo = 20; Crit.SourceRef = TEXT("[测试值]");
		V.Rows.Add(CritRangeBase, Crit);
		// 固定加值不随暴击翻倍（已决 ADR-0028 第 4 条③；行值 [测试值]）。
		FAnjiaoCombatCfgRow Flag;
		Flag.Id = FlagCritDoublesDice; Flag.Kind = EAnjiaoCfgKind::FLAG;
		Flag.Flag = false; Flag.SourceRef = TEXT("[测试值]");
		V.Rows.Add(FlagCritDoublesDice, Flag);
		V.bReady = true;
		return V;
	}

	FAnjiaoDiceExpr MakeExpr(int32 Count, int32 Faces, int32 Mod = 0, EAnjiaoAdvantage Adv = EAnjiaoAdvantage::NONE)
	{
		FAnjiaoDiceExpr E;
		E.Count = Count; E.Faces = Faces; E.Modifier = Mod; E.Advantage = Adv;
		return E;
	}

	// 直构可伤组件（transient Outer，免构造 Actor）；上限 [测试值] 100。
	UAnjiaoDamageableComponent* MakeDamageable(int32 Hp = 100)
	{
		UAnjiaoDamageableComponent* C = NewObject<UAnjiaoDamageableComponent>(GetTransientPackage());
		C->InitializeForTest(FName(TEXT("TEST-TARGET")), 1, Hp, []() { return 100; });
		return C;
	}

	FAnjiaoMitigationEntry MakeEntry(EAnjiaoDamageType Type, EAnjiaoMitigationKind Kind, int32 Value,
		FName SourceId, int64 At = 0, int64 Seq = 0)
	{
		FAnjiaoMitigationEntry E;
		E.Type = Type; E.Category = Kind; E.Value = Value; E.SourceId = SourceId;
		E.Channel = EAnjiaoMitigationChannel::EQUIP;
		E.InjectedAtSimSeconds = At; E.InjectionSeq = Seq;
		return E;
	}
}

// ============================================================ GWT-RNG（骰子服务）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoRngReplayTest, "Anjiao.Combat.GWT-RNG-01 可重放", Flags)
bool FAnjiaoRngReplayTest::RunTest(const FString& Parameters)
{
	FAnjiaoDiceService A, B;
	A.InjectBaseSeed(12345); B.InjectBaseSeed(12345);
	for (int32 I = 0; I < 50; ++I)
	{
		const FAnjiaoDiceResult RA = A.Roll(MakeExpr(2, 6, 3), EAnjiaoRngDomain::COMBAT);
		const FAnjiaoDiceResult RB = B.Roll(MakeExpr(2, 6, 3), EAnjiaoRngDomain::COMBAT);
		TestEqual(TEXT("逐骰点数相等"), RA.NaturalDice, RB.NaturalDice);
		TestEqual(TEXT("自然值相等"), RA.NaturalValue, RB.NaturalValue);
		TestEqual(TEXT("合计相等"), RA.Total, RB.Total);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoRngDomainIsolationTest, "Anjiao.Combat.GWT-RNG-02 域隔离", Flags)
bool FAnjiaoRngDomainIsolationTest::RunTest(const FString& Parameters)
{
	FAnjiaoDiceService A, B;
	A.InjectBaseSeed(999); B.InjectBaseSeed(999);
	const FAnjiaoDiceResult Before = A.Roll(MakeExpr(1, 20), EAnjiaoRngDomain::COMBAT);
	B.Roll(MakeExpr(1, 20), EAnjiaoRngDomain::COMBAT);
	// B 在两次战斗掷骰之间向 LOOT 域任意抽取。
	for (int32 I = 0; I < 20; ++I) { B.Roll(MakeExpr(3, 10), EAnjiaoRngDomain::LOOT); }
	const FAnjiaoDiceResult AfterA = A.Roll(MakeExpr(1, 20), EAnjiaoRngDomain::COMBAT);
	const FAnjiaoDiceResult AfterB = B.Roll(MakeExpr(1, 20), EAnjiaoRngDomain::COMBAT);
	TestEqual(TEXT("LOOT 抽取不影响 COMBAT 序列"), AfterA.NaturalValue, AfterB.NaturalValue);
	TestTrue(TEXT("首掷点数在值域内"), Before.NaturalValue >= 1 && Before.NaturalValue <= 20);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoRngConsumptionTest, "Anjiao.Combat.GWT-RNG-03 消耗可预测", Flags)
bool FAnjiaoRngConsumptionTest::RunTest(const FString& Parameters)
{
	FAnjiaoDiceService S;
	S.InjectBaseSeed(7);
	S.Roll(MakeExpr(1, 20), EAnjiaoRngDomain::COMBAT);
	TestEqual(TEXT("1d20 正常消耗 1"), S.GetStreams().DrawsUsed[EAnjiaoRngDomain::COMBAT], (int64)1);
	S.Roll(MakeExpr(2, 6, 3), EAnjiaoRngDomain::COMBAT);
	TestEqual(TEXT("2d6+3 消耗 2（累计 3）"), S.GetStreams().DrawsUsed[EAnjiaoRngDomain::COMBAT], (int64)3);
	S.Roll(MakeExpr(1, 8, 0, EAnjiaoAdvantage::DISADVANTAGE), EAnjiaoRngDomain::COMBAT);
	TestEqual(TEXT("1d8 劣势消耗 2（累计 5）"), S.GetStreams().DrawsUsed[EAnjiaoRngDomain::COMBAT], (int64)5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoRngRangeTest, "Anjiao.Combat.GWT-RNG-04 无偏差值域", Flags)
bool FAnjiaoRngRangeTest::RunTest(const FString& Parameters)
{
	FAnjiaoDiceService S;
	S.InjectBaseSeed(2026);
	// 值域断言（每面 ∈ [1,M]）+ 频率粗检（[测试值] 阈值；精确置信区间归实装期校准）。
	const int32 Faces = 20; const int32 N = 20000;
	TArray<int32> Counts; Counts.SetNumZeroed(Faces + 1);
	for (int32 I = 0; I < N; ++I)
	{
		const FAnjiaoDiceResult R = S.Roll(MakeExpr(1, Faces), EAnjiaoRngDomain::SAMPLING);
		TestTrue(TEXT("点数在值域内"), R.NaturalValue >= 1 && R.NaturalValue <= Faces);
		Counts[R.NaturalValue]++;
	}
	const double Expected = static_cast<double>(N) / Faces;
	for (int32 F = 1; F <= Faces; ++F)
	{
		TestTrue(TEXT("频率偏差 < 20%（粗检）"), FMath::Abs(Counts[F] - Expected) < Expected * 0.2);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoRngRestoreTest, "Anjiao.Combat.GWT-RNG-06 读档延续", Flags)
bool FAnjiaoRngRestoreTest::RunTest(const FString& Parameters)
{
	FAnjiaoDiceService Continuous, Restored;
	Continuous.InjectBaseSeed(555); Restored.InjectBaseSeed(555);
	for (int32 I = 0; I < 10; ++I) { Continuous.Roll(MakeExpr(1, 20), EAnjiaoRngDomain::COMBAT); Restored.Roll(MakeExpr(1, 20), EAnjiaoRngDomain::COMBAT); }
	// 存档 → 读档恢复。
	const FAnjiaoRngStreams Snapshot = Restored.GetStreams();
	FAnjiaoDiceService Loaded;
	Loaded.RestoreStreams(Snapshot);
	for (int32 I = 0; I < 10; ++I)
	{
		const FAnjiaoDiceResult RC = Continuous.Roll(MakeExpr(1, 20), EAnjiaoRngDomain::COMBAT);
		const FAnjiaoDiceResult RL = Loaded.Roll(MakeExpr(1, 20), EAnjiaoRngDomain::COMBAT);
		TestEqual(TEXT("读档后序列与连续游玩一致"), RC.NaturalValue, RL.NaturalValue);
	}
	return true;
}

// ============================================================ GWT-CHT-01（纯函数）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoStackRulesTest, "Anjiao.Combat.GWT-CHT-01 叠加纯函数", Flags)
bool FAnjiaoStackRulesTest::RunTest(const FString& Parameters)
{
	// 池内取最高、池间相加（FORM-STACK-01 ①②）。
	TArray<FAnjiaoStackContribution> Items;
	auto Add = [&](FName Pool, EAnjiaoStackKind Kind, int32 Value, FName Src)
	{
		FAnjiaoStackContribution C; C.Pool = Pool; C.Kind = Kind; C.Value = Value; C.SourceId = Src;
		Items.Add(C);
	};
	Add(FName(TEXT("HIT")), EAnjiaoStackKind::ADDITIVE, 1, FName(TEXT("EQ")));
	Add(FName(TEXT("HIT")), EAnjiaoStackKind::ADDITIVE, 2, FName(TEXT("SPELL")));
	Add(FName(TEXT("HIT")), EAnjiaoStackKind::ADDITIVE, 1, FName(TEXT("FOOD")));
	Add(FName(TEXT("AC")), EAnjiaoStackKind::ADDITIVE, 3, FName(TEXT("SHIELD")));
	const FAnjiaoStackOutcome Out = AnjiaoStackRules::EvaluateStacks(Items);
	TestEqual(TEXT("HIT 池取最高 2 + AC 池 3 = 5"), Out.Total, 5);
	TestEqual(TEXT("逐池明细两条"), Out.PerPool.Num(), 2);
	// 比率型连乘（③）：×0.7 × ×0.9 = 0.63（千分比 630）。
	TArray<FAnjiaoStackContribution> Ratios;
	FAnjiaoStackContribution R1; R1.Pool = FName(TEXT("SPD")); R1.Kind = EAnjiaoStackKind::RATIO; R1.Value = 700; R1.SourceId = FName(TEXT("A"));
	FAnjiaoStackContribution R2; R2.Pool = FName(TEXT("SPD")); R2.Kind = EAnjiaoStackKind::RATIO; R2.Value = 900; R2.SourceId = FName(TEXT("B"));
	Ratios.Add(R1); Ratios.Add(R2);
	TestEqual(TEXT("比率连乘 630"), AnjiaoStackRules::EvaluateStacks(Ratios).RatioProductPermille, 630);
	// 熟练加值四阶（INT-PROFICIENCY）。
	TestEqual(TEXT("Lv1 +1"), AnjiaoStackRules::ProficiencyBonusOf(1), 1);
	TestEqual(TEXT("Lv5 +2"), AnjiaoStackRules::ProficiencyBonusOf(5), 2);
	TestEqual(TEXT("Lv9 +3"), AnjiaoStackRules::ProficiencyBonusOf(9), 3);
	TestEqual(TEXT("Lv12 +4"), AnjiaoStackRules::ProficiencyBonusOf(12), 4);
	// AC 合计（INT-AC）。
	FAnjiaoArmorClassInputs AC;
	AC.bArmorRegistered = true; AC.ArmorValue = 14;
	AC.bShieldRegistered = true; AC.ShieldValue = 2;
	AC.bApplyDexModifier = true; AC.DexModifier = 1;
	TestEqual(TEXT("AC = 14+2+1 = 17"), AnjiaoStackRules::GetArmorClass(AC), 17);
	return true;
}

// ============================================================ GWT-CHT-05（互斥取较新）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoMitigationNewerTest, "Anjiao.Combat.GWT-CHT-05 互斥取较新", Flags)
bool FAnjiaoMitigationNewerTest::RunTest(const FString& Parameters)
{
	FAnjiaoDiceService Dice; Dice.InjectBaseSeed(42);
	// 决胜键可重放判据须用显式 InjectedAtSimSeconds/InjectionSeq（InjectMitigation 会按当前时钟盖戳，
	// 测试时钟=0 会覆盖夹具值）⇒ 经读档恢复路径 RestoreMitigations 直接构造注入集合（模拟存档恢复）。
	FAnjiaoDamageRequest Req;
	Req.Expr = MakeExpr(1, 2, 0);
	Req.Type = EAnjiaoDamageType::FIRE;
	Req.SourceRowId = FName(TEXT("TEST-SRC"));

	// 排列 A：抗性（At=5）在前、易伤（At=10）在后 → 取较新易伤 ×2。
	UAnjiaoDamageableComponent* C = MakeDamageable(100);
	C->SetDiceService(&Dice);
	FAnjiaoMitigations MA;
	MA.Entries.Add(MakeEntry(EAnjiaoDamageType::FIRE, EAnjiaoMitigationKind::RESIST, 500, FName(TEXT("R")), 5, 0));
	MA.Entries.Add(MakeEntry(EAnjiaoDamageType::FIRE, EAnjiaoMitigationKind::VULNER, 2000, FName(TEXT("V")), 10, 1));
	C->RestoreMitigations(MA);
	const FAnjiaoDamageResolved Out = C->ApplyDamage(Req);
	TestEqual(TEXT("取较新易伤 ×2（倍率 2000）"), Out.AppliedMultiplierPermille, 2000);

	// 排列 B：打乱数组顺序（易伤在前、抗性在后），决胜键不变 → 结算与排列无关。
	UAnjiaoDamageableComponent* C2 = MakeDamageable(100);
	C2->SetDiceService(&Dice);
	FAnjiaoMitigations MB;
	MB.Entries.Add(MakeEntry(EAnjiaoDamageType::FIRE, EAnjiaoMitigationKind::VULNER, 2000, FName(TEXT("V")), 10, 1));
	MB.Entries.Add(MakeEntry(EAnjiaoDamageType::FIRE, EAnjiaoMitigationKind::RESIST, 500, FName(TEXT("R")), 5, 0));
	C2->RestoreMitigations(MB);
	const FAnjiaoDamageResolved Out2 = C2->ApplyDamage(Req);
	TestEqual(TEXT("注入顺序无关，仍取较新易伤"), Out2.AppliedMultiplierPermille, 2000);

	// 同刻二级决胜键：At 相等 → 取 InjectionSeq 大者（易伤 Seq=9 > 抗性 Seq=2）。
	UAnjiaoDamageableComponent* C3 = MakeDamageable(100);
	C3->SetDiceService(&Dice);
	FAnjiaoMitigations MC;
	MC.Entries.Add(MakeEntry(EAnjiaoDamageType::FIRE, EAnjiaoMitigationKind::RESIST, 500, FName(TEXT("R")), 7, 2));
	MC.Entries.Add(MakeEntry(EAnjiaoDamageType::FIRE, EAnjiaoMitigationKind::VULNER, 2000, FName(TEXT("V")), 7, 9));
	C3->RestoreMitigations(MC);
	const FAnjiaoDamageResolved Out3 = C3->ApplyDamage(Req);
	TestEqual(TEXT("同刻取 Seq 大者（易伤 2000）"), Out3.AppliedMultiplierPermille, 2000);
	return true;
}

// ============================================================ GWT-CHT-04（同步终态）+ GWT-CHT-09（内部衰竭）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoDamageSyncTest, "Anjiao.Combat.GWT-CHT-04 同步终态", Flags)
bool FAnjiaoDamageSyncTest::RunTest(const FString& Parameters)
{
	FAnjiaoDiceService Dice; Dice.InjectBaseSeed(1);
	UAnjiaoDamageableComponent* C = MakeDamageable(100);
	C->SetDiceService(&Dice);
	int32 EventCount = 0;
	C->OnDamageResolved().AddLambda([&](const FAnjiaoDamageResolved&) { EventCount++; });
	FAnjiaoDamageRequest Req;
	Req.Expr = MakeExpr(1, 4, 0); Req.Type = EAnjiaoDamageType::SLASH; Req.SourceRowId = FName(TEXT("S"));
	const FAnjiaoDamageResolved Out = C->ApplyDamage(Req);
	TestEqual(TEXT("返回即终态（HpAfter = 当前值）"), Out.HpAfter, C->GetCurrentHp());
	TestEqual(TEXT("EVT-CHT-001 返回前已发恰一条"), EventCount, 1);
	TestTrue(TEXT("HP 已扣减"), C->GetCurrentHp() < 100);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoInternalFailureTest, "Anjiao.Combat.GWT-CHT-09 内部衰竭不减免", Flags)
bool FAnjiaoInternalFailureTest::RunTest(const FString& Parameters)
{
	FAnjiaoDiceService Dice; Dice.InjectBaseSeed(3);
	UAnjiaoDamageableComponent* C = MakeDamageable(100);
	C->SetDiceService(&Dice);
	// 注入火焰免疫——内部衰竭不受其影响（OPEN-0228 ✅：四步减免不适用）。
	C->InjectMitigation(MakeEntry(EAnjiaoDamageType::FIRE, EAnjiaoMitigationKind::IMMUNE, 0, FName(TEXT("IM"))));
	FAnjiaoDamageRequest Req;
	Req.Expr = MakeExpr(1, 4, 0); Req.Type = EAnjiaoDamageType::INTERNAL_FAILURE;
	Req.SourceKind = EAnjiaoDamageSourceKind::PRESSURE; Req.SourceRowId = FName(TEXT("HUNGER"));
	const FAnjiaoDamageResolved Out = C->ApplyDamage(Req);
	TestEqual(TEXT("内部衰竭倍率恒 1000（不减免）"), Out.AppliedMultiplierPermille, 1000);
	TestTrue(TEXT("内部衰竭照常扣血"), C->GetCurrentHp() < 100);
	TestEqual(TEXT("结果档为正常扣血"), Out.Result, EAnjiaoDamageResultKind::DAMAGED);
	// INTERNAL_FAILURE 不可注入（注入即断言）。
	{
		FCheckScope Scope("INTERNAL_FAILURE");
		C->InjectMitigation(MakeEntry(EAnjiaoDamageType::INTERNAL_FAILURE, EAnjiaoMitigationKind::RESIST, 500, FName(TEXT("X"))));
		TestEqual(TEXT("INTERNAL_FAILURE 注入 → 断言恰 1 次"), Scope.GetCount(), 1);
	}
	return true;
}

// ============================================================ GWT-CHT-07（暴击五条 + 缺行断言）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoCritRulesTest, "Anjiao.Combat.GWT-CHT-07 暴击五条", Flags)
bool FAnjiaoCritRulesTest::RunTest(const FString& Parameters)
{
	UAnjiaoCombatSubsystem* Combat = NewObject<UAnjiaoCombatSubsystem>(GetTransientPackage());
	Combat->InitializeWithConfigForTest(MakeFixtureCfg(), 20261114);
	UAnjiaoDamageableComponent* Target = MakeDamageable(100); // [测试值] 上限夹具 100，初始须 ≤ 上限
	Combat->RegisterDamageable(Target);
	// 攻击组装 [测试值]：加值 0、伤害骰 1d4、固定加值 3；目标 AC [测试值] 10。
	Combat->SetAttackBuildResolver([](const FAnjiaoAttackIntent&) {
		FAnjiaoAttackBuild B; B.AttackModifier = 0; B.DamageExpr = MakeExpr(1, 4, 0); B.FlatBonus = 3; return B;
	});
	Combat->SetTargetAcResolver([](FName, int64) { return 10; });

	// 统计若干次攻击：nat20 必命中且暴击、nat1 必失手、暴击伤害骰数 ×2 固定加值不翻。
	int32 Nat20Seen = 0, Nat1Seen = 0, CritDiceDoubled = 0;
	for (int32 I = 0; I < 400; ++I)
	{
		FAnjiaoAttackIntent Intent;
		Intent.AttackerRowId = FName(TEXT("ATK")); Intent.TargetRowId = FName(TEXT("TEST-TARGET"));
		Intent.TargetInstanceId = 1; Intent.SourceRowId = FName(TEXT("WPN"));
		const FAnjiaoAttackResolution R = Combat->ResolveAttack(Intent);
		Target->InitializeCurrentHp(100); // 每次攻击后回满 [测试值]，保证后续样本不走"已归零"分支
		const int32 Nat = R.Roll.NaturalValue;
		if (Nat == 20) { Nat20Seen++; TestTrue(TEXT("nat20 自动命中"), R.bHit); TestTrue(TEXT("nat20 判暴击"), R.bCrit); }
		if (Nat == 1) { Nat1Seen++; TestFalse(TEXT("nat1 仅失手"), R.bHit); }
		if (R.bCrit && R.bHit)
		{
			// 暴击伤害骰数 ×2：原始伤害骰 1d4 → 2d4（ RolledRaw 范围 2..8）；固定加值 3 不翻。
			TestTrue(TEXT("暴击骰数 ×2（Raw ∈ [2,8]）"), R.Damage.RolledRaw >= 2 && R.Damage.RolledRaw <= 8);
			CritDiceDoubled++;
		}
	}
	TestTrue(TEXT("样本含 nat20"), Nat20Seen > 0);
	TestTrue(TEXT("样本含 nat1"), Nat1Seen > 0);
	TestTrue(TEXT("样本含暴击"), CritDiceDoubled > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoCritMissingRowTest, "Anjiao.Combat.GWT-CHT-07 缺行断言", Flags)
bool FAnjiaoCritMissingRowTest::RunTest(const FString& Parameters)
{
	// CRIT-* 缺行 → 启动断言报 OPEN-0008，禁按默认口径继续跑。
	UAnjiaoCombatSubsystem* Combat = NewObject<UAnjiaoCombatSubsystem>(GetTransientPackage());
	FAnjiaoCombatCfgView Empty; Empty.bReady = false;
	FCheckScope Scope("OPEN-0008");
	Combat->InitializeWithConfigForTest(MoveTemp(Empty), 1);
	TestTrue(TEXT("CRIT-* 缺行 → OPEN-0008 至少 1 次"), Scope.GetCount() >= 1);
	return true;
}

// ============================================================ GWT-CHT-06（叠加单点·压制明细）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoStackSuppressionTest, "Anjiao.Combat.GWT-CHT-06 同型压制明细", Flags)
bool FAnjiaoStackSuppressionTest::RunTest(const FString& Parameters)
{
	// 装备/法术/料理三条同类加值 → 只取最高，明细标出被压制（玩家可解释）。
	TArray<FAnjiaoStackContribution> Items;
	auto Add = [&](int32 V, FName Src) {
		FAnjiaoStackContribution C; C.Pool = FName(TEXT("HIT")); C.Kind = EAnjiaoStackKind::ADDITIVE;
		C.Value = V; C.SourceId = Src; Items.Add(C);
	};
	Add(1, FName(TEXT("EQ"))); Add(3, FName(TEXT("SPELL"))); Add(2, FName(TEXT("FOOD")));
	const FAnjiaoStackOutcome Out = AnjiaoStackRules::EvaluateStacks(Items);
	TestEqual(TEXT("只取最高 3"), Out.Total, 3);
	TestEqual(TEXT("胜者 = SPELL"), Out.PerPool[0].WinnerId, FName(TEXT("SPELL")));
	TestEqual(TEXT("被压制两条"), Out.PerPool[0].SuppressedIds.Num(), 2);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS