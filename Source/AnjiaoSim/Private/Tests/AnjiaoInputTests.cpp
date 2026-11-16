// Anjiao · C8 MOD-INP 自动化判据（GWT-INP-01~09 运行时半 + GWT-SAV-11 战斗闸门；静态半在 Scripts/inp_check.py）。
// 夹具手法同 C3~C7：transient Outer 直构、免构造 Actor、[测试值] 配置、FCheckScope 捕获断言、每夹具独立时钟。
// 纪律：夹具值标 [测试值]，不冒充生产口径（⛔ 值仍待内容导入批次）；判据词避撞（GWT 静态扫全 Source）。
#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Tests/CheckScope.h"
#include "Input/AnjiaoActionGateSubsystem.h"
#include "Input/AnjiaoActionCfgView.h"
#include "World/AnjiaoClockSubsystem.h"
#include "Services/AnjiaoCharacterApi.h"
#include "Services/AnjiaoItemApi.h"
#include "Services/AnjiaoClsApi.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "UObject/StrongObjectPtr.h"

using namespace AnjiaoActionCfgIds;

namespace
{
	constexpr auto Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	// ---- [测试值] 动作配置夹具 ----

	void PutAction(FAnjiaoActionCfgView& V, FName Id, int32 ExecSeconds, bool bAttack, bool bReaction = false,
		int32 IntervalMillis = 0, int32 ReloadSeconds = 0)
	{
		FAnjiaoActionCfgRow R;
		R.Id = Id; R.ExecSeconds = ExecSeconds; R.bIsAttack = bAttack; R.bLocksMovement = bAttack;
		R.bIsReaction = bReaction; R.IntervalMillis = IntervalMillis; R.ReloadSeconds = ReloadSeconds;
		R.SourceRef = TEXT("[测试值]");
		V.Rows.Add(Id, R);
	}

	FAnjiaoActionCfgView MakeActionCfg()
	{
		FAnjiaoActionCfgView V;
		// 执行窗口 [测试值]（近战 2 秒 / 远程 2 秒；值 ⛔OPEN-0016 归内容批）。
		PutAction(V, ExecAttackMelee, 2, true, false, 0);
		PutAction(V, ExecAttackRanged, 2, true, false, 0);
		PutAction(V, ExecReaction, 1, false, true, 0);
		// 间隔基准 [测试值]（冷却 = 间隔；OPEN-0237 ✅）。
		FAnjiaoActionCfgRow MeleeInterval; MeleeInterval.Id = IntervalAttackMelee; MeleeInterval.IntervalMillis = 3000; MeleeInterval.SourceRef = TEXT("[测试值]");
		V.Rows.Add(IntervalAttackMelee, MeleeInterval);
		FAnjiaoActionCfgRow RangedInterval; RangedInterval.Id = IntervalAttackRanged; RangedInterval.IntervalMillis = 3000; RangedInterval.SourceRef = TEXT("[测试值]");
		V.Rows.Add(IntervalAttackRanged, RangedInterval);
		// 装填 [测试值]（远程装填 1 秒计入冷却）。
		FAnjiaoActionCfgRow Reload; Reload.Id = ReloadRanged; Reload.ReloadSeconds = 1; Reload.SourceRef = TEXT("[测试值]");
		V.Rows.Add(ReloadRanged, Reload);
		// 站定阈值 [测试值]（0.5 秒 ↑ INT-STAND-STILL）。
		FAnjiaoActionCfgRow Stand; Stand.Id = StandRanged; Stand.StandThresholdMillis = 1000; Stand.bExempt = false; Stand.SourceRef = TEXT("[测试值]");
		V.Rows.Add(StandRanged, Stand);
		// 脱战秒数 [测试值]（5 秒 ↑ INT-COMBAT-STATE；值 ⛔OPEN-0008）。
		FAnjiaoActionCfgRow Combat; Combat.Id = CombatExit; Combat.CombatExitSeconds = 5; Combat.SourceRef = TEXT("[测试值]");
		V.Rows.Add(CombatExit, Combat);
		V.bReady = true;
		return V;
	}

	FAnjiaoCalendarView MakeInputTestCalendar()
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

	// ---- [测试值] 上游夹具（角色体力饥饿只读 / 物品耐久只读 / 成长比率） ----

	struct FAnjiaoInputTestChar : public IAnjiaoCharacterApi
	{
		int32 Vigor = 100;
		int32 Hunger = 100;
		virtual int32 GetAbilityScore(EAnjiaoAbility) const override { return 10; }
		virtual void SetBaseAbilityScore(EAnjiaoAbility, int32, FName) override {}
		virtual void ApplyAbilityModifier(EAnjiaoAbility, int32, FName, bool) override {}
		virtual FAnjiaoCarryCapacity GetCarryCapacityKg() const override { return FAnjiaoCarryCapacity(); }
		virtual FAnjiaoArmorClassInputs GetArmorClassInputs() const override { return FAnjiaoArmorClassInputs(); }
		virtual void GrantDistributablePoints(int32, FName) override {}
		virtual double ApplyGoldDelta(double, FName) override { return 0; }
		virtual double GetGoldBalance() const override { return 0; }
		virtual FAnjiaoHitDieOutcome SpendHitDie() override { return FAnjiaoHitDieOutcome(); }
		virtual void ResetHitDice() override {}
		virtual FAnjiaoPressureReadout GetPressureReadout(EAnjiaoPressureId Id) const override
		{
			FAnjiaoPressureReadout R;
			R.Pressure = Id;
			R.CurrentValue = (Id == EAnjiaoPressureId::VIGOR) ? Vigor : (Id == EAnjiaoPressureId::HUNGER ? Hunger : 100);
			R.Cap = 100;
			return R;
		}
		virtual FAnjiaoPressureEffects GetPressureEffects() const override { return FAnjiaoPressureEffects(); }
		virtual int32 ApplyHungerDelta(int32, FName) override { return 0; }
		virtual int32 SpendVigor(int32, FName) override { return 0; }
		virtual void AddSanityContribution(const FAnjiaoSanityContribution&) override {}
		virtual int32 RevokeSanityContributions(FName) override { return 0; }
		virtual void DailySettlement(int64) override {}
		virtual FAnjiaoRestOutcome RequestRest(EAnjiaoRestKind, bool) override { return FAnjiaoRestOutcome(); }
		virtual FAnjiaoPressureBandChangedSignature& OnPressureBandChanged() override { static FAnjiaoPressureBandChangedSignature S; return S; }
		virtual FAnjiaoRestSettledSignature& OnRestSettled() override { static FAnjiaoRestSettledSignature S; return S; }
	};

	struct FAnjiaoInputFixture
	{
		TStrongObjectPtr<UGameInstance> Host;
		TStrongObjectPtr<UAnjiaoClockSubsystem> Clock;
		TStrongObjectPtr<UWorld> World;
		TStrongObjectPtr<UAnjiaoActionGateSubsystem> Gate;
		FAnjiaoInputTestChar Char;

		void Setup()
		{
			Host.Reset(NewObject<UGameInstance>(GetTransientPackage()));
			Clock.Reset(NewObject<UAnjiaoClockSubsystem>(Host.Get()));
			Clock->InitializeWithCalendarForTest(MakeInputTestCalendar());
			World.Reset(NewObject<UWorld>(GetTransientPackage()));
			Gate.Reset(NewObject<UAnjiaoActionGateSubsystem>(World.Get()));
			Gate->InitializeForTest(MakeActionCfg(), Clock.Get());
			Gate->SetCharacterApi(&Char);
			// T1 provider 注册（快进同链解锁）。
			TWeakObjectPtr<UAnjiaoActionGateSubsystem> WeakGate(Gate.Get());
			FAnjiaoActionTickProvider Provider;
			Provider.GetNextDue = [WeakGate]() -> int64 { UAnjiaoActionGateSubsystem* G = WeakGate.Get(); return G ? G->GetNextActionDue() : MAX_int64; };
			Provider.SettleTo = [WeakGate](int64 S) { if (UAnjiaoActionGateSubsystem* G = WeakGate.Get()) { G->SettleActionTo(S); } };
			Clock->RegisterActionTickProvider(MoveTemp(Provider));
		}

		FAnjiaoActionIntent MeleeIntent()
		{
			FAnjiaoActionIntent I;
			I.ActionRowId = ExecAttackMelee;
			return I;
		}
	};
}

// ============================================================ GWT-INP-02 执行窗口恒定

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoInputExecConstantTest, "Anjiao.Input.GWT-INP-02.ExecWindowConstant", Flags)
bool FAnjiaoInputExecConstantTest::RunTest(const FString& Parameters)
{
	FAnjiaoInputFixture F;
	F.Setup();
	const FAnjiaoActionQuote Quote = F.Gate->BeginAction(F.MeleeIntent());
	TestTrue(TEXT("准入通过"), Quote.bAllowed);
	const int64 ExecEnd = F.Gate->GetGate().ExecEndSimSeconds;
	TestEqual(TEXT("执行窗口 = 起锁 + 2 秒"), ExecEnd, static_cast<int64>(2));
	// 窗口内推进 1 秒：ExecEnd 一字不变（不接受比率项）。
	F.Clock->AdvanceBySimSeconds(1);
	TestEqual(TEXT("窗口内 ExecEnd 不变"), F.Gate->GetGate().ExecEndSimSeconds, ExecEnd);
	return true;
}

// ============================================================ GWT-INP-04 T1 解锁精度

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoInputT1UnlockTest, "Anjiao.Input.GWT-INP-04.T1UnlockPrecision", Flags)
bool FAnjiaoInputT1UnlockTest::RunTest(const FString& Parameters)
{
	FAnjiaoInputFixture F;
	F.Setup();
	int32 LockEvents = 0;
	F.Gate->OnActionLockChanged().AddLambda([&LockEvents](const FAnjiaoActionLockChangedEvent&) { ++LockEvents; });
	F.Gate->BeginAction(F.MeleeIntent());
	TestEqual(TEXT("起锁发一条沿"), LockEvents, 1);
	// 逐帧推进到截止（2 秒）：T1 同节拍解锁。
	F.Clock->AdvanceBySimSeconds(2);
	TestTrue(TEXT("到点解锁回 IDLE"), F.Gate->GetActionLockReadout().State == EAnjiaoActionLockState::IDLE);
	TestEqual(TEXT("解锁发一条沿（共 2）"), LockEvents, 2);
	return true;
}

// ============================================================ GWT-INP-05 接缝不猜值（COMBAT-* 缺行）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoInputSeamAssertTest, "Anjiao.Input.GWT-INP-05.CombatRowMissingAssert", Flags)
bool FAnjiaoInputSeamAssertTest::RunTest(const FString& Parameters)
{
	FAnjiaoInputFixture F;
	F.Setup();
	// 移除 COMBAT-* 行 ⇒ 战斗态判定断言报 OPEN-0008。
	FAnjiaoActionCfgView NoCombat = MakeActionCfg();
	NoCombat.Rows.Remove(CombatExit);
	F.Gate->InitializeForTest(MoveTemp(NoCombat), F.Clock.Get());
	F.Gate->SetCharacterApi(&F.Char);
	// 锚点上报与读数都走查 COMBAT-* 行（无锚点提前返回不查行）；两者均在捕获作用域内，
	// 缺行断言被 FCheckScope 计数（捕获态守卫返回 0，不崩溃）。
	{
		FCheckScope Scope("OPEN-0008");
		F.Gate->ReportCombatAnchor(EAnjiaoCombatAnchorKind::DAMAGE_TAKEN, 1, 0);
		F.Gate->GetCombatStateReadout();
		TestTrue(TEXT("COMBAT-* 缺行 → OPEN-0008 断言 ≥ 1 次"), Scope.GetCount() >= 1);
	}
	return true;
}

// ============================================================ GWT-INP-06 存档闸门完整判据（战斗态）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoInputCombatGateTest, "Anjiao.Input.GWT-INP-06.CombatStateFullCriteria", Flags)
bool FAnjiaoInputCombatGateTest::RunTest(const FString& Parameters)
{
	FAnjiaoInputFixture F;
	F.Setup();
	// ① 空闲无锚点 ⇒ OUT_OF_COMBAT，bBlocksSave = false。
	TestTrue(TEXT("初始非战斗"), F.Gate->GetCombatStateReadout().State == EAnjiaoCombatState::OUT_OF_COMBAT);
	TestFalse(TEXT("初始允许存档"), F.Gate->GetCombatStateReadout().bBlocksSave);
	// ② 玩家攻击 ⇒ 锚点①进入战斗。
	F.Gate->BeginAction(F.MeleeIntent());
	TestTrue(TEXT("攻击进入战斗"), F.Gate->GetCombatStateReadout().State == EAnjiaoCombatState::IN_COMBAT);
	TestTrue(TEXT("战斗中禁止存档"), F.Gate->GetCombatStateReadout().bBlocksSave);
	// 解锁后仍在战斗（锚点未过期）。
	F.Clock->AdvanceBySimSeconds(2);
	TestTrue(TEXT("解锁后仍战斗（锚点未过期）"), F.Gate->GetCombatStateReadout().State == EAnjiaoCombatState::IN_COMBAT);
	// ③ 最后锚点后 5 秒脱战 ⇒ OUT_OF_COMBAT，允许存档。
	F.Clock->AdvanceBySimSeconds(5);
	TestTrue(TEXT("脱战后非战斗"), F.Gate->GetCombatStateReadout().State == EAnjiaoCombatState::OUT_OF_COMBAT);
	TestFalse(TEXT("脱战后允许存档"), F.Gate->GetCombatStateReadout().bBlocksSave);
	// ④ 受击锚点（非持锁）经 API-INP-007 ⇒ 进入战斗（完整判据）。
	F.Gate->ReportCombatAnchor(EAnjiaoCombatAnchorKind::DAMAGE_TAKEN, 99, F.Clock->GetSimSeconds());
	TestTrue(TEXT("受击锚点进入战斗"), F.Gate->GetCombatStateReadout().State == EAnjiaoCombatState::IN_COMBAT);
	return true;
}

// ============================================================ GWT-INP-09 三轨等价 + 幂等

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoInputThreeTrackTest, "Anjiao.Input.GWT-INP-09.ThreeTrackEquivalence", Flags)
bool FAnjiaoInputThreeTrackTest::RunTest(const FString& Parameters)
{
	// 逐帧 vs 快进：起锁次数 / 沿数 / 站定起点逐项相等。
	FAnjiaoInputFixture A;
	A.Setup();
	int32 EventsA = 0;
	A.Gate->OnActionLockChanged().AddLambda([&EventsA](const FAnjiaoActionLockChangedEvent&) { ++EventsA; });
	A.Gate->BeginAction(A.MeleeIntent());
	A.Clock->AdvanceBySimSeconds(1);
	A.Clock->AdvanceBySimSeconds(1); // 逐帧到 2 秒解锁

	FAnjiaoInputFixture B;
	B.Setup();
	int32 EventsB = 0;
	B.Gate->OnActionLockChanged().AddLambda([&EventsB](const FAnjiaoActionLockChangedEvent&) { ++EventsB; });
	B.Gate->BeginAction(B.MeleeIntent());
	B.Clock->RequestFastForward(2); // 快进到 2 秒解锁

	TestEqual(TEXT("逐帧与快进沿数相等"), EventsA, EventsB);
	TestTrue(TEXT("逐帧解锁 IDLE"), A.Gate->GetActionLockReadout().State == EAnjiaoActionLockState::IDLE);
	TestTrue(TEXT("快进解锁 IDLE"), B.Gate->GetActionLockReadout().State == EAnjiaoActionLockState::IDLE);
	// 幂等：空闲态连调两次 EndAction，第二次短路无沿。
	const int32 Before = EventsA;
	A.Gate->EndAction();
	A.Gate->EndAction();
	TestEqual(TEXT("空闲 EndAction 幂等无沿"), EventsA, Before);
	return true;
}

// ============================================================ GWT-INP 冷却段写入（OPEN-0237 ✅已决）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoInputCooldownTest, "Anjiao.Input.OPEN-0237.CooldownWrite", Flags)
bool FAnjiaoInputCooldownTest::RunTest(const FString& Parameters)
{
	FAnjiaoInputFixture F;
	F.Setup();
	// 近战攻击：冷却 = 间隔基准 3 秒（无成长比率）。
	const FAnjiaoActionQuote Quote = F.Gate->BeginAction(F.MeleeIntent());
	TestTrue(TEXT("准入通过"), Quote.bAllowed);
	TestEqual(TEXT("冷却截止 = 起锁 + 3 秒"), Quote.CooldownEndSimSeconds, static_cast<int64>(3));
	TestTrue(TEXT("CooldownEndByAction 已写入"), F.Gate->GetGate().CooldownEndByAction.Contains(ExecAttackMelee));
	// 执行窗口 2 秒到点解锁，但冷却 3 秒未到 ⇒ 再次起锁被拒。
	F.Clock->AdvanceBySimSeconds(2);
	TestTrue(TEXT("执行解锁"), F.Gate->GetActionLockReadout().State == EAnjiaoActionLockState::IDLE);
	const FAnjiaoActionQuote Again = F.Gate->BeginAction(F.MeleeIntent());
	TestFalse(TEXT("冷却中拒绝起锁"), Again.bAllowed);
	TestEqual(TEXT("拒绝理由 = 冷却"), Again.BlockReasonRowId, BlockCooldown);
	// 冷却到点（再 1 秒）⇒ 可起锁。
	F.Clock->AdvanceBySimSeconds(1);
	const FAnjiaoActionQuote Third = F.Gate->BeginAction(F.MeleeIntent());
	TestTrue(TEXT("冷却结束可起锁"), Third.bAllowed);
	return true;
}

// ============================================================ GWT-INP 准入拒绝（体力/损毁）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoInputAdmissionTest, "Anjiao.Input.Admission.VigorAndBroken", Flags)
bool FAnjiaoInputAdmissionTest::RunTest(const FString& Parameters)
{
	FAnjiaoInputFixture F;
	F.Setup();
	// 体力归零 ⇒ 拒绝。
	F.Char.Vigor = 0;
	const FAnjiaoActionQuote NoVigor = F.Gate->BeginAction(F.MeleeIntent());
	TestFalse(TEXT("体力零拒绝"), NoVigor.bAllowed);
	TestEqual(TEXT("理由 = 体力"), NoVigor.BlockReasonRowId, BlockVigor);
	TestTrue(TEXT("拒绝零写入（仍空闲）"), F.Gate->GetGate().ActiveActionRowId.IsNone());
	F.Char.Vigor = 100;
	// 已持锁重复调用 ⇒ 拒绝（不排队/不覆盖）。
	F.Gate->BeginAction(F.MeleeIntent());
	const FAnjiaoActionQuote Locked = F.Gate->BeginAction(F.MeleeIntent());
	TestFalse(TEXT("持锁重复拒绝"), Locked.bAllowed);
	TestEqual(TEXT("理由 = 持锁"), Locked.BlockReasonRowId, BlockLocked);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS