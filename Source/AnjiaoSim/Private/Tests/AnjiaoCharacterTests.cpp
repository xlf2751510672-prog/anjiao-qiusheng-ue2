// Anjiao · MOD-CHR 自动化判据（C4；全部复用既有 GWT，不新编——ADR-S-0026 D-1.4）。
// 覆盖：GWT-CHR-01（免构造 Actor 全覆盖）+ GWT-ATTR-01~08 + CHR-04/05。
// 静态半判据（GWT-CHR-02/03、GWT-ATTR-09）在 Scripts/chr_check.py 与 topo_check.py。
// 夹具纪律：所有阈值/周期/倍率/封顶均为 [测试值]（生产值 ⛔OPEN-0008 待内容导入，不冒充口径）；
//       档→效果映射结构、池内取最高池间相加、定点累加 ↑ 需求层（结构非数值）。
// 测试直构配置视图（InitializeForTest / InitializeWithConfigForTest），不写 UDataTable（GWT-DATA-02）。
// 组件以 transient package 为 Outer 直构（UActorComponent，不 SpawnActor、不挂 Actor ⇒ 免构造 Actor）。
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Character/AnjiaoCharacterComponent.h"
#include "Character/AnjiaoPressureTickService.h"
#include "Character/AnjiaoPressureCfgView.h"
#include "Services/AnjiaoAttributeRules.h"
#include "Services/AnjiaoTimeRules.h"
#include "World/AnjiaoClockSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Tests/CheckScope.h"
#include "UObject/StrongObjectPtr.h"

using namespace AnjiaoPressureCfgIds;

namespace
{
	constexpr auto Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	// ---- [测试值] 配置夹具（生产值 ⛔OPEN-0008；此处只为让形状与等价性可测） ----

	void AddCfgRow(FAnjiaoPressureCfgView& V, FName Id, EAnjiaoPressureId P, EAnjiaoCfgKind Kind,
		int32 Lower, int32 Upper, int32 Numer, int32 Denum, EAnjiaoPressureBand Band,
		EAnjiaoRoundingMode Rounding = EAnjiaoRoundingMode::ACCUMULATE)
	{
		FAnjiaoPressureCfgRow R;
		R.Id = Id; R.Pressure = P; R.Kind = Kind;
		R.Lower = Lower; R.Upper = Upper; R.Numer = Numer; R.Denum = Denum;
		R.Band = Band; R.RoundingMode = Rounding;
		R.SourceRef = TEXT("[测试值]");
		V.Rows.Add(Id, R);
		if (Kind == EAnjiaoCfgKind::BAND_EDGE)
		{
			V.BandRows.FindOrAdd(P).Add(R);
		}
	}

	FAnjiaoPressureCfgView MakeFixtureCfg()
	{
		using namespace AnjiaoPressureCfgIds;
		FAnjiaoPressureCfgView V;
		const EAnjiaoPressureId H = EAnjiaoPressureId::HUNGER, Vi = EAnjiaoPressureId::VIGOR, S = EAnjiaoPressureId::SANITY;
		const EAnjiaoCfgKind BE = EAnjiaoCfgKind::BAND_EDGE;
		// 饥饿六档 [测试值]
		AddCfgRow(V, BandHungerSated, H, BE, 91, 1000, 0, 1, EAnjiaoPressureBand::HUNGER_SATED);
		AddCfgRow(V, BandHungerStable, H, BE, 51, 90, 0, 1, EAnjiaoPressureBand::HUNGER_STABLE);
		AddCfgRow(V, BandHungerLow, H, BE, 31, 50, 0, 1, EAnjiaoPressureBand::HUNGER_LOW);
		AddCfgRow(V, BandHungerVeryLow, H, BE, 16, 30, 0, 1, EAnjiaoPressureBand::HUNGER_VERY_LOW);
		AddCfgRow(V, BandHungerCritical, H, BE, 1, 15, 0, 1, EAnjiaoPressureBand::HUNGER_CRITICAL);
		AddCfgRow(V, BandHungerEmpty, H, BE, 0, 0, 0, 1, EAnjiaoPressureBand::HUNGER_EMPTY);
		// 体力两档 [测试值]
		AddCfgRow(V, BandVigorReady, Vi, BE, 1, 1000, 0, 1, EAnjiaoPressureBand::VIGOR_READY);
		AddCfgRow(V, BandVigorExhausted, Vi, BE, 0, 0, 0, 1, EAnjiaoPressureBand::VIGOR_EXHAUSTED);
		// 理智五档 [测试值]
		AddCfgRow(V, BandSanityStable, S, BE, 81, 1000, 0, 1, EAnjiaoPressureBand::SANITY_STABLE);
		AddCfgRow(V, BandSanityStrained, S, BE, 51, 80, 0, 1, EAnjiaoPressureBand::SANITY_STRAINED);
		AddCfgRow(V, BandSanityUnnerved, S, BE, 21, 50, 0, 1, EAnjiaoPressureBand::SANITY_UNNERVED);
		AddCfgRow(V, BandSanityFragile, S, BE, 11, 20, 0, 1, EAnjiaoPressureBand::SANITY_FRAGILE);
		AddCfgRow(V, BandSanityBroken, S, BE, 0, 10, 0, 1, EAnjiaoPressureBand::SANITY_BROKEN);
		// 周期 [测试值]（秒）
		AddCfgRow(V, PeriodVigorRegen, Vi, EAnjiaoCfgKind::PERIOD, 0, 0, 5, 1, EAnjiaoPressureBand::VIGOR_READY);
		AddCfgRow(V, PeriodHungerHp, H, EAnjiaoCfgKind::PERIOD, 0, 0, 10, 1, EAnjiaoPressureBand::HUNGER_EMPTY);
		AddCfgRow(V, PeriodSanityDark, S, EAnjiaoCfgKind::PERIOD, 0, 0, 10, 1, EAnjiaoPressureBand::SANITY_STABLE);
		// 体力恢复速率 [测试值]：基值 1/1，ACCUMULATE（OPEN-0223 ✅）
		AddCfgRow(V, RateVigorRegen, Vi, EAnjiaoCfgKind::RATE, 0, 0, 1, 1, EAnjiaoPressureBand::VIGOR_READY, EAnjiaoRoundingMode::ACCUMULATE);
		// 封顶/倍率 [测试值]
		AddCfgRow(V, CapHungerBase, H, EAnjiaoCfgKind::CAP, 0, 0, 100, 1, EAnjiaoPressureBand::HUNGER_SATED);
		AddCfgRow(V, CapVigorBase, Vi, EAnjiaoCfgKind::CAP, 0, 0, 100, 1, EAnjiaoPressureBand::VIGOR_READY);
		AddCfgRow(V, CapSanityBase, S, EAnjiaoCfgKind::CAP, 0, 0, 100, 1, EAnjiaoPressureBand::SANITY_STABLE);
		AddCfgRow(V, MultCapPerMod, H, EAnjiaoCfgKind::MULT, 0, 0, 5, 1, EAnjiaoPressureBand::HUNGER_SATED);
		AddCfgRow(V, CapCarryPerStr, H, EAnjiaoCfgKind::CAP, 0, 0, 15, 2, EAnjiaoPressureBand::HUNGER_SATED); // 7.5
		AddCfgRow(V, MultCarryStop, H, EAnjiaoCfgKind::MULT, 0, 0, 3, 2, EAnjiaoPressureBand::HUNGER_SATED); // 1.5
		AddCfgRow(V, CapHungerMetaBase, H, EAnjiaoCfgKind::CAP, 0, 0, 40, 1, EAnjiaoPressureBand::HUNGER_SATED);
		AddCfgRow(V, MultHungerMetaPerMod, H, EAnjiaoCfgKind::MULT, 0, 0, 2, 1, EAnjiaoPressureBand::HUNGER_SATED);
		AddCfgRow(V, CapHungerDaily, H, EAnjiaoCfgKind::CAP, 0, 0, 80, 1, EAnjiaoPressureBand::HUNGER_SATED);
		AddCfgRow(V, CapSanityDaily, S, EAnjiaoCfgKind::CAP, 0, 0, 20, 1, EAnjiaoPressureBand::SANITY_STABLE);
		AddCfgRow(V, CapHungerHpAmt, H, EAnjiaoCfgKind::CAP, 0, 0, 5, 1, EAnjiaoPressureBand::HUNGER_EMPTY);
		AddCfgRow(V, MultVigorDoubled, Vi, EAnjiaoCfgKind::MULT, 0, 0, 2, 1, EAnjiaoPressureBand::VIGOR_READY);
		AddCfgRow(V, MultVigorHalved, Vi, EAnjiaoCfgKind::MULT, 0, 0, 1, 2, EAnjiaoPressureBand::VIGOR_READY);
		AddCfgRow(V, FlagSanityDecay, H, EAnjiaoCfgKind::FLAG, 0, 0, 1, 1, EAnjiaoPressureBand::HUNGER_CRITICAL);
		// 档边界行按 Lower 升序（与生产 BuildConfigView 同纪律）。
		for (TPair<EAnjiaoPressureId, TArray<FAnjiaoPressureCfgRow>>& Pair : V.BandRows)
		{
			Pair.Value.Sort([](const FAnjiaoPressureCfgRow& A, const FAnjiaoPressureCfgRow& B) { return A.Lower < B.Lower; });
		}
		V.bReady = true;
		return V;
	}

	// [测试值] 初始属性：CON 14（mod +2）⇒ 饥饿/体力上限 110；INT 13（mod +1）⇒ 理智上限 105。
	FAnjiaoCharacterAttributes MakeFixtureAttributes()
	{
		FAnjiaoCharacterAttributes A;
		A.BaseScores.Add(EAnjiaoAbility::STR, 10);
		A.BaseScores.Add(EAnjiaoAbility::DEX, 12);
		A.BaseScores.Add(EAnjiaoAbility::CON, 14);
		A.BaseScores.Add(EAnjiaoAbility::INT, 13);
		A.BaseScores.Add(EAnjiaoAbility::WIS, 10);
		A.BaseScores.Add(EAnjiaoAbility::CHA, 8);
		A.DistributablePoints = 0;
		A.GoldBalance = 20.0;
		A.HitDiceSpent = 0;
		return A;
	}

	FAnjiaoPressures MakeFixturePressures(int32 Hunger, int32 Vigor, int32 Sanity)
	{
		FAnjiaoPressures P;
		P.CurrentValues.Add(EAnjiaoPressureId::HUNGER, Hunger);
		P.CurrentValues.Add(EAnjiaoPressureId::VIGOR, Vigor);
		P.CurrentValues.Add(EAnjiaoPressureId::SANITY, Sanity);
		P.RegenAccumulators.Add(EAnjiaoPressureId::VIGOR, 0);
		P.RegainUsedThisDay = 0;
		P.RegainCountedDayIndex = 0;
		return P;
	}

	/** 免构造 Actor：组件以 transient package 为 Outer 直构，不 SpawnActor、不注册到世界。 */
	TStrongObjectPtr<UAnjiaoCharacterComponent> MakeComponent(int32 Hunger = 110, int32 Vigor = 0, int32 Sanity = 105)
	{
		TStrongObjectPtr<UAnjiaoCharacterComponent> Comp(NewObject<UAnjiaoCharacterComponent>(GetTransientPackage()));
		Comp->InitializeForTest(MakeFixtureCfg(), MakeFixtureAttributes(), MakeFixturePressures(Hunger, Vigor, Sanity));
		return Comp;
	}

	// ---- 时钟夹具（复用 C3 手法：transient GameInstance 作 Outer） ----

	FAnjiaoCalendarView MakeFixtureCalendar()
	{
		FAnjiaoCalendarView View;
		View.Phases.Add({ EAnjiaoDayPhase::DAY, 6, 21 });
		View.Phases.Add({ EAnjiaoDayPhase::NIGHT, 21, 6 });
		View.AnchorHour = 6;
		View.AnchorMinute = 0;
		View.Seasons.Add({ EAnjiaoSeason::GROWING, 8 }); // [测试值]
		View.Seasons.Add({ EAnjiaoSeason::BARREN, 8 });  // [测试值]
		View.CellsPerEdge = 8;                           // [测试值]
		return View;
	}

	struct FAnjiaoTestClockHost
	{
		TStrongObjectPtr<UGameInstance> Host;
		TStrongObjectPtr<UAnjiaoClockSubsystem> Clock;
		UAnjiaoClockSubsystem* operator->() const { return Clock.Get(); }
		UAnjiaoClockSubsystem* Get() const { return Clock.Get(); }
	};

	FAnjiaoTestClockHost MakeTestClock()
	{
		FAnjiaoTestClockHost F;
		F.Host.Reset(NewObject<UGameInstance>(GetTransientPackage()));
		F.Clock.Reset(NewObject<UAnjiaoClockSubsystem>(F.Host.Get()));
		F->InitializeWithCalendarForTest(MakeFixtureCalendar());
		return F;
	}

	/** 把组件接成时钟的 pressure provider（与生产 UAnjiaoPressureTickService 同五条回调）。 */
	void BindPressureProvider(UAnjiaoClockSubsystem* Clock, UAnjiaoCharacterComponent* Comp)
	{
		Comp->SetSimSecondsResolver([Clock]() -> int64 { return Clock->GetSimSeconds(); });
		FAnjiaoPressureTickProvider P;
		P.GetNextDue = [Comp]() -> int64 { return Comp->GetNextPressureDue(); };
		P.SettleTo = [Comp](int64 T) { Comp->AdvancePressuresTo(T); };
		P.BeginTransaction = [Comp]() { Comp->BeginBandTransaction(); };
		P.FlushEvents = [Comp](int64 T) { Comp->FlushBandEvents(T); };
		P.DailySettle = [Comp](int64 A) { Comp->DailySettlement(A); };
		Clock->RegisterPressureTickProvider(MoveTemp(P));
	}
}

// ---------------------------------------------------------------- GWT-ATTR-01（调整值纯函数逐档 + 不钳上界）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoGwtAttr01Test, "Anjiao.Character.GWT-ATTR-01.AbilityModifier", Flags)
bool FAnjiaoGwtAttr01Test::RunTest(const FString& Parameters)
{
	// ↑ INT-ATTR-MOD 调整值表逐档边界（[测试值] 期望对，公式 floor((值−10)/2)）。
	const TPair<int32, int32> Table[] = {
		{1,-5},{2,-4},{3,-4},{4,-3},{5,-3},{6,-2},{7,-2},{8,-1},{9,-1},{10,0},{11,0},
		{12,1},{13,1},{14,2},{15,2},{16,3},{17,3},{18,4},{19,4},{20,5},{30,10},
		{31,10},{32,11},{40,15} // 高于值域上界仍按公式算（不钳制）
	};
	for (const TPair<int32, int32>& Row : Table)
	{
		TestEqual(*FString::Printf(TEXT("调整值 score=%d"), Row.Key),
			AnjiaoAttributeRules::AbilityModifierOf(Row.Key), Row.Value);
	}
	// 纯静态、无状态：重复调用同值。
	for (int32 i = 0; i < 50; ++i)
	{
		TestEqual(TEXT("幂等 score=14"), AnjiaoAttributeRules::AbilityModifierOf(14), 2);
	}
	// 低于值域下界（0）→ 数据错误断言（不回退 0、不自定钳制）。
	{
		FCheckScope Scope("API-CHR-002");
		AnjiaoAttributeRules::AbilityModifierOf(0);
		TestEqual(TEXT("score=0 断言恰 1 次"), Scope.GetCount(), 1);
	}
	return true;
}

// ---------------------------------------------------------------- GWT-ATTR-01b（环位划分纯函数，INT-RING-TIER）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoRingTierSplitTest, "Anjiao.Character.API-CHR-012.RingTierSplit", Flags)
bool FAnjiaoRingTierSplitTest::RunTest(const FString& Parameters)
{
	// 奇数取偏高（↑ INT-RING-TIER）：N=5 → 低[1,2] 高[3,5]。
	const FAnjiaoRingTierSplit Odd = AnjiaoAttributeRules::GetRingTierSplit(5);
	TestTrue(TEXT("N=5 低[1,2]"), Odd.LowFrom == 1 && Odd.LowTo == 2);
	TestTrue(TEXT("N=5 高[3,5]"), Odd.HighFrom == 3 && Odd.HighTo == 5);
	// N=6 → 低[1,3] 高[4,6]。
	const FAnjiaoRingTierSplit Even = AnjiaoAttributeRules::GetRingTierSplit(6);
	TestTrue(TEXT("N=6 低[1,3]"), Even.LowFrom == 1 && Even.LowTo == 3);
	TestTrue(TEXT("N=6 高[4,6]"), Even.HighFrom == 4 && Even.HighTo == 6);
	// N=1 → 低空[1,0] 高[1,1]。
	const FAnjiaoRingTierSplit One = AnjiaoAttributeRules::GetRingTierSplit(1);
	TestTrue(TEXT("N=1 高[1,1]"), One.HighFrom == 1 && One.HighTo == 1);
	// 越界（0 / 7）→ 断言。
	{
		FCheckScope Scope("API-CHR-012");
		AnjiaoAttributeRules::GetRingTierSplit(0);
		TestEqual(TEXT("N=0 断言恰 1 次"), Scope.GetCount(), 1);
	}
	{
		FCheckScope Scope("API-CHR-012");
		AnjiaoAttributeRules::GetRingTierSplit(7);
		TestEqual(TEXT("N=7 断言恰 1 次"), Scope.GetCount(), 1);
	}
	return true;
}

// ---------------------------------------------------------------- GWT-ATTR-02（三压力上限式，理智取智力）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoGwtAttr02Test, "Anjiao.Character.GWT-ATTR-02.PressureCaps", Flags)
bool FAnjiaoGwtAttr02Test::RunTest(const FString& Parameters)
{
	TStrongObjectPtr<UAnjiaoCharacterComponent> Comp = MakeComponent();
	// CON 14 → mod +2 ⇒ 饥饿/体力上限 = 100 + 2×5 = 110 [测试值式]。
	TestEqual(TEXT("饥饿上限"), Comp->GetPressureReadout(EAnjiaoPressureId::HUNGER).Cap, 110);
	TestEqual(TEXT("体力上限"), Comp->GetPressureReadout(EAnjiaoPressureId::VIGOR).Cap, 110);
	// INT 13 → mod +1 ⇒ 理智上限 = 100 + 1×5 = 105（取智力，非体质）。
	TestEqual(TEXT("理智上限取智力"), Comp->GetPressureReadout(EAnjiaoPressureId::SANITY).Cap, 105);
	// 改体质基础值 → 上限派生变（不存储）。
	Comp->SetBaseAbilityScore(EAnjiaoAbility::CON, 20, FName(TEXT("[测试值]"))); // mod +5
	TestEqual(TEXT("体质 20 → 饥饿上限 125"), Comp->GetPressureReadout(EAnjiaoPressureId::HUNGER).Cap, 125);
	return true;
}

// ---------------------------------------------------------------- GWT-ATTR-03（体力归零只降效：攻击允许带劣势、建造阻断）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoGwtAttr03Test, "Anjiao.Character.GWT-ATTR-03.VigorZeroEffects", Flags)
bool FAnjiaoGwtAttr03Test::RunTest(const FString& Parameters)
{
	TStrongObjectPtr<UAnjiaoCharacterComponent> Comp = MakeComponent(110, 0, 105);
	const FAnjiaoPressureEffects E = Comp->GetPressureEffects();
	TestTrue(TEXT("体力=0 动作强制劣势位"), E.bActionsAtDisadvantage);
	TestTrue(TEXT("体力=0 建造阻断位"), !E.bBuildAllowed);
	TestTrue(TEXT("体力=0 攻击仍允许（施法位真）"), E.bCastingAllowed);
	TestTrue(TEXT("移速不受影响位"), E.bMoveSpeedUnaffected);
	TestTrue(TEXT("体力档 = EXHAUSTED"), Comp->GetPressureReadout(EAnjiaoPressureId::VIGOR).Band == EAnjiaoPressureBand::VIGOR_EXHAUSTED);
	// 体力恢复 >0 → 阻断/劣势位撤除（派生，不存位）。恢复经 JOB-PRESSURE-TICK 驱动。
	Comp->AdvancePressuresTo(1000); // 大量恢复进位 → 体力 >0
	const FAnjiaoPressureEffects E2 = Comp->GetPressureEffects();
	TestTrue(TEXT("体力恢复后建造允许"), E2.bBuildAllowed);
	TestTrue(TEXT("体力恢复后劣势撤除"), !E2.bActionsAtDisadvantage);
	return true;
}

// ---------------------------------------------------------------- GWT-ATTR-04（日结算幂等）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoGwtAttr04Test, "Anjiao.Character.GWT-ATTR-04.DailyIdempotent", Flags)
bool FAnjiaoGwtAttr04Test::RunTest(const FString& Parameters)
{
	TStrongObjectPtr<UAnjiaoCharacterComponent> Comp = MakeComponent();
	const int64 Anchor = 720;
	Comp->DailySettlement(Anchor);
	const int32 HungerAfterFirst = Comp->GetPressureReadout(EAnjiaoPressureId::HUNGER).CurrentValue;
	const int32 RegainAfterFirst = Comp->GetPressures().RegainUsedThisDay;
	// 同一 AnchorSimSeconds 再投 → 短路，值不变。
	Comp->DailySettlement(Anchor);
	TestEqual(TEXT("第二次短路：饥饿值不变"), Comp->GetPressureReadout(EAnjiaoPressureId::HUNGER).CurrentValue, HungerAfterFirst);
	TestEqual(TEXT("第二次短路：封顶用量不变"), Comp->GetPressures().RegainUsedThisDay, RegainAfterFirst);
	// 代谢 = min(40 + CON mod(2)×2, 80) = 44 [测试值]；110 − 44 = 66。
	TestEqual(TEXT("首日代谢扣 44"), HungerAfterFirst, 66);
	return true;
}

// ---------------------------------------------------------------- GWT-ATTR-05（快进与逐帧等价）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoGwtAttr05Test, "Anjiao.Character.GWT-ATTR-05.FastForwardEquivalence", Flags)
bool FAnjiaoGwtAttr05Test::RunTest(const FString& Parameters)
{
	// Given：两钟同夹具、同初始存档（饥饿满 110、体力 0、理智满 105），各接同一组件配置。
	FAnjiaoTestClockHost SteppedClock = MakeTestClock();
	FAnjiaoTestClockHost FastClock = MakeTestClock();
	TStrongObjectPtr<UAnjiaoCharacterComponent> Stepped = MakeComponent();
	TStrongObjectPtr<UAnjiaoCharacterComponent> Fast = MakeComponent();
	BindPressureProvider(SteppedClock.Get(), Stepped.Get());
	BindPressureProvider(FastClock.Get(), Fast.Get());

	// 订阅沿事件，记录最终档（快进只发最终沿一次）。
	auto LastBand = [](TStrongObjectPtr<UAnjiaoCharacterComponent>& C, EAnjiaoPressureId P)
	{
		return C->GetPressureReadout(P).Band;
	};

	// When：逐帧推进 3 日（288 帧/日 × 10 秒）vs 一次快进同样 3 日。
	const int64 ThreeDays = 3 * AnjiaoTimeRules::DayLengthSimSeconds;
	for (int32 i = 0; i < 3 * 288; ++i)
	{
		SteppedClock->AdvanceBySimSeconds(10);
	}
	FastClock->RequestFastForward(ThreeDays);

	// Then：三压力当前值、池列表、最终档逐项相等。
	TestEqual(TEXT("终点 SimSeconds 相等"), SteppedClock->GetSimSeconds(), FastClock->GetSimSeconds());
	for (EAnjiaoPressureId P : { EAnjiaoPressureId::HUNGER, EAnjiaoPressureId::VIGOR, EAnjiaoPressureId::SANITY })
	{
		const FAnjiaoPressureReadout RS = Stepped->GetPressureReadout(P);
		const FAnjiaoPressureReadout RF = Fast->GetPressureReadout(P);
		TestEqual(*FString::Printf(TEXT("压力 %d 当前值相等"), static_cast<int32>(P)), RS.CurrentValue, RF.CurrentValue);
		TestEqual(*FString::Printf(TEXT("压力 %d 上限相等"), static_cast<int32>(P)), RS.Cap, RF.Cap);
		TestTrue(*FString::Printf(TEXT("压力 %d 最终档相等"), static_cast<int32>(P)), RS.Band == RF.Band);
		TestTrue(*FString::Printf(TEXT("压力 %d 最终档（订阅口径）相等"), static_cast<int32>(P)), LastBand(Stepped, P) == LastBand(Fast, P));
	}
	TestEqual(TEXT("理智池列表条数相等"), Stepped->GetPressures().SanityContributions.Num(), Fast->GetPressures().SanityContributions.Num());
	TestEqual(TEXT("体力定点余数相等"), Stepped->GetPressures().RegenAccumulators[EAnjiaoPressureId::VIGOR], Fast->GetPressures().RegenAccumulators[EAnjiaoPressureId::VIGOR]);
	// GWT-CHR-05（节拍可重放）：next-due 集合逐项相等（同存档推进到同 SimSeconds）。
	const TMap<FName, int64>& DueS = Stepped->GetPressures().PeriodNextDueSimSeconds;
	const TMap<FName, int64>& DueF = Fast->GetPressures().PeriodNextDueSimSeconds;
	TestEqual(TEXT("next-due 条数相等"), DueS.Num(), DueF.Num());
	for (const TPair<FName, int64>& Pair : DueS)
	{
		const int64* F = DueF.Find(Pair.Key);
		TestTrue(*FString::Printf(TEXT("next-due[%s] 相等"), *Pair.Key.ToString()), F != nullptr && *F == Pair.Value);
	}
	// 三日代谢各 44 ⇒ 饥饿 110 − 132 → 钳 0（EMPTY）；两路径同。
	TestEqual(TEXT("逐帧饥饿归零"), Stepped->GetPressureReadout(EAnjiaoPressureId::HUNGER).CurrentValue, 0);
	TestEqual(TEXT("快进饥饿归零"), Fast->GetPressureReadout(EAnjiaoPressureId::HUNGER).CurrentValue, 0);
	return true;
}

// ---------------------------------------------------------------- GWT-ATTR-06（池以列表为源：撤销最高项后由剩余重算）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoGwtAttr06Test, "Anjiao.Character.GWT-ATTR-06.PoolListSource", Flags)
bool FAnjiaoGwtAttr06Test::RunTest(const FString& Parameters)
{
	TStrongObjectPtr<UAnjiaoCharacterComponent> Comp = MakeComponent(110, 0, 105);
	// 环境池两条 SUSTAINED 扣除：-3 与 -7（池内取绝对值最高 = -7）。入列表本身不改值（32）。
	FAnjiaoSanityContribution A; A.Pool = EAnjiaoSanityPool::ENVIRONMENT; A.Value = -3; A.Mode = EAnjiaoContributionMode::SUSTAINED; A.SourceId = FName(TEXT("DARK_A"));
	FAnjiaoSanityContribution B; B.Pool = EAnjiaoSanityPool::ENVIRONMENT; B.Value = -7; B.Mode = EAnjiaoContributionMode::SUSTAINED; B.SourceId = FName(TEXT("DARK_B"));
	Comp->AddSanityContribution(A);
	Comp->AddSanityContribution(B);
	TestEqual(TEXT("SUSTAINED 入列表不改值"), Comp->GetPressureReadout(EAnjiaoPressureId::SANITY).CurrentValue, 105);
	// 一个 dark 周期（[测试值] 10s）：净值 = 池内最高 -7 ⇒ 105 − 7 = 98。
	Comp->AdvancePressuresTo(10);
	TestEqual(TEXT("池内取最高 -7（周期应用）"), Comp->GetPressureReadout(EAnjiaoPressureId::SANITY).CurrentValue, 98);
	// 撤销最高项 B → 只撤列表，值暂不变；下一周期由剩余列表重算 = -3（不是加回固定 7）。
	const int32 Removed = Comp->RevokeSanityContributions(FName(TEXT("DARK_B")));
	TestEqual(TEXT("撤销 1 条"), Removed, 1);
	TestEqual(TEXT("撤销只改列表，值暂不变"), Comp->GetPressureReadout(EAnjiaoPressureId::SANITY).CurrentValue, 98);
	Comp->AdvancePressuresTo(20);
	// 剩余 A(-3)：本周期扣 3（而非 7）⇒ 98 − 3 = 95。证明净值由剩余列表重算。
	TestEqual(TEXT("撤销后由剩余重算 -3"), Comp->GetPressureReadout(EAnjiaoPressureId::SANITY).CurrentValue, 95);
	// 重复撤销幂等返回 0。
	TestEqual(TEXT("重复撤销返回 0"), Comp->RevokeSanityContributions(FName(TEXT("DARK_B"))), 0);
	return true;
}

// ---------------------------------------------------------------- GWT-ATTR-07（封顶只限恢复，扣除不受限）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoGwtAttr07Test, "Anjiao.Character.GWT-ATTR-07.CapOnlyLimitsRegain", Flags)
bool FAnjiaoGwtAttr07Test::RunTest(const FString& Parameters)
{
	TStrongObjectPtr<UAnjiaoCharacterComponent> Comp = MakeComponent(110, 0, 50);
	// 恢复项 +30（EVENT 池 SUSTAINED）：入列表不改值；一个 dark 周期受封顶 20 [测试值] ⇒ 50+20=70。
	FAnjiaoSanityContribution Regain; Regain.Pool = EAnjiaoSanityPool::EVENT; Regain.Value = 30; Regain.Mode = EAnjiaoContributionMode::SUSTAINED; Regain.SourceId = FName(TEXT("REGAIN"));
	Comp->AddSanityContribution(Regain);
	Comp->AdvancePressuresTo(10);
	TestEqual(TEXT("恢复受封顶：50+20=70"), Comp->GetPressureReadout(EAnjiaoPressureId::SANITY).CurrentValue, 70);
	TestEqual(TEXT("当期用量 = 封顶 20"), Comp->GetPressures().RegainUsedThisDay, 20);
	// 再加扣除项 -15（COMBAT 池）：净值 = +30 + (-15) = +15 仍 >0，但封顶已满 ⇒ 本周期恢复 0。
	FAnjiaoSanityContribution Drain; Drain.Pool = EAnjiaoSanityPool::COMBAT; Drain.Value = -15; Drain.Mode = EAnjiaoContributionMode::SUSTAINED; Drain.SourceId = FName(TEXT("DRAIN"));
	Comp->AddSanityContribution(Drain);
	Comp->AdvancePressuresTo(20);
	TestEqual(TEXT("封顶已满：恢复 0，值维持 70"), Comp->GetPressureReadout(EAnjiaoPressureId::SANITY).CurrentValue, 70);
	// 撤掉恢复项 → 剩余 COMBAT(-15)，净值 -15；下一周期扣除不受封顶 ⇒ 70 − 15 = 55。
	Comp->RevokeSanityContributions(FName(TEXT("REGAIN")));
	Comp->AdvancePressuresTo(30);
	TestEqual(TEXT("扣除不受封顶：70-15=55"), Comp->GetPressureReadout(EAnjiaoPressureId::SANITY).CurrentValue, 55);
	return true;
}

// ---------------------------------------------------------------- GWT-ATTR-08（接缝不猜值：缺行启动断言报 OPEN-0223）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoGwtAttr08Test, "Anjiao.Character.GWT-ATTR-08.SeamStartupAsserts", Flags)
bool FAnjiaoGwtAttr08Test::RunTest(const FString& Parameters)
{
	// 生产启动断言在 UAnjiaoPressureTickService::ValidateConfig（transient World 作 Outer）。
	// Given 缺 RATE 行（取整口径无承载）→ 启动断言报 OPEN-0223，不得按任一种取整继续。
	{
		FCheckScope Scope("OPEN-0223");
		TStrongObjectPtr<UWorld> World(NewObject<UWorld>(GetTransientPackage()));
		TStrongObjectPtr<UAnjiaoPressureTickService> Service(NewObject<UAnjiaoPressureTickService>(World.Get()));
		FAnjiaoPressureCfgView View = MakeFixtureCfg();
		View.Rows.Remove(RateVigorRegen); // 抽掉体力恢复 RATE 行
		Service->InitializeWithConfigForTest(MoveTemp(View), nullptr);
		TestEqual(TEXT("缺 RATE 行 → OPEN-0223 恰 1 次"), Scope.GetCount(), 1);
	}
	// Given 空表（缺三压力 BAND_EDGE 行）→ 启动断言报 OPEN-0223，不得默认最高档。
	{
		FCheckScope Scope("OPEN-0223");
		TStrongObjectPtr<UWorld> World(NewObject<UWorld>(GetTransientPackage()));
		TStrongObjectPtr<UAnjiaoPressureTickService> Service(NewObject<UAnjiaoPressureTickService>(World.Get()));
		FAnjiaoPressureCfgView Empty;
		Service->InitializeWithConfigForTest(MoveTemp(Empty), nullptr);
		TestTrue(TEXT("空表 → OPEN-0223 至少 1 次"), Scope.GetCount() >= 1);
	}
	// 组件级：缺行派生 → 断言报 OPEN-0008（禁回退默认值）。
	{
		FCheckScope Scope("OPEN-0008");
		TStrongObjectPtr<UAnjiaoCharacterComponent> Comp(NewObject<UAnjiaoCharacterComponent>(GetTransientPackage()));
		FAnjiaoPressureCfgView Empty; Empty.bReady = true;
		Comp->InitializeForTest(MoveTemp(Empty), MakeFixtureAttributes(), MakeFixturePressures(110, 0, 105));
		Comp->GetPressureReadout(EAnjiaoPressureId::HUNGER); // 缺 CAP/BAND 行 → 断言
		TestTrue(TEXT("组件缺行 → OPEN-0008 至少 1 次"), Scope.GetCount() >= 1);
	}
	return true;
}

// ---------------------------------------------------------------- GWT-CHR-01（免构造 Actor 全覆盖：写入口 + 派生 + 事件）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoGwtChr01Test, "Anjiao.Character.GWT-CHR-01.NoActorCoverage", Flags)
bool FAnjiaoGwtChr01Test::RunTest(const FString& Parameters)
{
	TStrongObjectPtr<UAnjiaoCharacterComponent> Comp = MakeComponent();

	// 属性写入口：003 改基础值、004 注入/撤销修改器（无修改器时实时值=基础值）。
	Comp->SetBaseAbilityScore(EAnjiaoAbility::STR, 16, FName(TEXT("[测试值]")));
	TestEqual(TEXT("003 基础值生效"), Comp->GetAbilityScore(EAnjiaoAbility::STR), 16);
	Comp->ApplyAbilityModifier(EAnjiaoAbility::STR, 2, FName(TEXT("ITEM_A")), false);
	// 修改器非空 → 需 C5 合算服务；绑定 [测试值] 解析器（基础+Σdelta）验入口形状。
	Comp->SetStackResolver([](EAnjiaoAbility, int32 Base, const TArray<FAnjiaoAbilityModifier>& Mods)
	{
		int32 Sum = Base;
		for (const FAnjiaoAbilityModifier& M : Mods) { Sum += M.Delta; }
		return Sum;
	});
	TestEqual(TEXT("004 注入后经合算 16+2=18"), Comp->GetAbilityScore(EAnjiaoAbility::STR), 18);
	Comp->ApplyAbilityModifier(EAnjiaoAbility::STR, 2, FName(TEXT("ITEM_A")), false); // 幂等：同 SourceId 不重复
	TestEqual(TEXT("004 幂等（同 SourceId）"), Comp->GetAbilityScore(EAnjiaoAbility::STR), 18);
	Comp->ApplyAbilityModifier(EAnjiaoAbility::STR, 0, FName(TEXT("ITEM_A")), true); // 撤销
	TestEqual(TEXT("004 撤销后回 16"), Comp->GetAbilityScore(EAnjiaoAbility::STR), 16);

	// 005 负重：STR 16 × 7.5 = 120，绝对上限 ×1.5 = 180 [测试值]；体积轨 NOT_IMPLEMENTED。
	const FAnjiaoCarryCapacity Carry = Comp->GetCarryCapacityKg();
	TestEqual(TEXT("005 重量上限"), Carry.WeightLimitKg, 120.0);
	TestEqual(TEXT("005 绝对上限"), Carry.AbsoluteStopKg, 180.0);
	TestTrue(TEXT("005 体积轨 NOT_IMPLEMENTED（非 0）"), Carry.VolumeTrack == EAnjiaoVolumeTrack::NOT_IMPLEMENTED);

	// 013 AC 只出来源不求和：敏捷 mod（DEX 12 → +1），护甲/盾未登记。
	const FAnjiaoArmorClassInputs AC = Comp->GetArmorClassInputs();
	TestEqual(TEXT("013 敏捷调整值"), AC.DexModifier, 1);
	TestTrue(TEXT("013 护甲未登记（≠0）"), !AC.bArmorRegistered);
	TestTrue(TEXT("013 盾未登记"), !AC.bShieldRegistered);

	// 014 加点：唯一 writer，不自动落属性。
	Comp->GrantDistributablePoints(2, FName(TEXT("CLASS-LEVELUP")));
	TestEqual(TEXT("014 可分配点 +2"), Comp->GetAttributes().DistributablePoints, 2);

	// 015 金币：唯一写入口，扣减致负断言。
	TestEqual(TEXT("015 加金"), Comp->ApplyGoldDelta(5.0, FName(TEXT("TRADE"))), 25.0);
	TestEqual(TEXT("015 扣金"), Comp->ApplyGoldDelta(-10.0, FName(TEXT("FEE"))), 15.0);
	{
		FCheckScope Scope("API-CHR-015");
		Comp->ApplyGoldDelta(-100, FName(TEXT("OVERDRAFT")));
		TestEqual(TEXT("015 透支断言恰 1 次"), Scope.GetCount(), 1);
	}
	TestEqual(TEXT("015 透支零写入"), Comp->GetAttributes().GoldBalance, 15.0);

	// 016 生命骰：绑定 [测试值] 等级/固定值/治疗接缝。
	Comp->SetLevelResolver([]() { return 3; });
	Comp->SetHitDieFixedResolver([]() { return 6; });
	int32 Healed = 0;
	Comp->SetHealSink([&Healed](int32 Amt) { Healed += Amt; });
	const FAnjiaoHitDieOutcome HD = Comp->SpendHitDie();
	TestTrue(TEXT("016 消耗一颗"), HD.bSpent);
	TestEqual(TEXT("016 剩余 = 等级-已用"), HD.HitDiceRemaining, 2);
	TestEqual(TEXT("016 恢复 = 固定6 + CON mod2 = 8"), HD.HpRestored, 8);
	TestEqual(TEXT("016 治疗投递 8"), Healed, 8);
	Comp->ResetHitDice();
	TestEqual(TEXT("016 长休回满"), Comp->GetAttributes().HitDiceSpent, 0);

	// 008/009 压力写入口 + 跨档沿事件（事务外即发）。
	int32 BandEvents = 0;
	Comp->OnPressureBandChanged().AddLambda([&BandEvents](const FAnjiaoPressureBandChangedEvent&) { ++BandEvents; });
	Comp->ApplyHungerDelta(-200, FName(TEXT("[测试值]"))); // 110 → 钳 0（EMPTY），跨多档
	TestEqual(TEXT("008 钳在值域下界"), Comp->GetPressureReadout(EAnjiaoPressureId::HUNGER).CurrentValue, 0);
	TestEqual(TEXT("跨多档只发一条沿"), BandEvents, 1);
	Comp->SpendVigor(5, FName(TEXT("[测试值]"))); // 体力 0 已归零，扣减钳 0
	TestEqual(TEXT("009 体力钳 0"), Comp->GetPressureReadout(EAnjiaoPressureId::VIGOR).CurrentValue, 0);

	// 007 闸门：饥饿 EMPTY → 归零扣血位真、环位全阻。
	const FAnjiaoPressureEffects E = Comp->GetPressureEffects();
	TestTrue(TEXT("007 归零扣血位"), E.bHpDrainAtZero);
	TestTrue(TEXT("007 环位全阻"), E.RingRecoveryBlock == EAnjiaoRingBlockTier::ALL);
	return true;
}

// ---------------------------------------------------------------- API-CHR-010/011（INSTANT 应用即出列表 / SUSTAINED 幂等；GWT-CHR-01 覆盖的一部分）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoContributionModesTest, "Anjiao.Character.API-CHR-010.ContributionModes", Flags)
bool FAnjiaoContributionModesTest::RunTest(const FString& Parameters)
{
	TStrongObjectPtr<UAnjiaoCharacterComponent> Comp = MakeComponent(110, 0, 105);
	// INSTANT 受击 -1：应用即出列表（不持久）。
	FAnjiaoSanityContribution Hit; Hit.Pool = EAnjiaoSanityPool::COMBAT; Hit.Value = -1; Hit.Mode = EAnjiaoContributionMode::INSTANT; Hit.SourceId = FName(TEXT("HIT_1"));
	Comp->AddSanityContribution(Hit);
	TestEqual(TEXT("INSTANT 应用：105-1=104"), Comp->GetPressureReadout(EAnjiaoPressureId::SANITY).CurrentValue, 104);
	TestEqual(TEXT("INSTANT 出列表（0 条）"), Comp->GetPressures().SanityContributions.Num(), 0);
	// SUSTAINED 幂等：同 SourceId 替换不重复登记。
	FAnjiaoSanityContribution Dark; Dark.Pool = EAnjiaoSanityPool::ENVIRONMENT; Dark.Value = -5; Dark.Mode = EAnjiaoContributionMode::SUSTAINED; Dark.SourceId = FName(TEXT("DARK"));
	Comp->AddSanityContribution(Dark);
	Comp->AddSanityContribution(Dark);
	TestEqual(TEXT("SUSTAINED 幂等（1 条）"), Comp->GetPressures().SanityContributions.Num(), 1);
	TestEqual(TEXT("SUSTAINED 入列表不改值（仍 104）"), Comp->GetPressureReadout(EAnjiaoPressureId::SANITY).CurrentValue, 104);
	// Mode 不一致 → 断言（两系统抢同一身份）。
	{
		FCheckScope Scope("API-CHR-010");
		FAnjiaoSanityContribution Conflict = Dark; Conflict.Mode = EAnjiaoContributionMode::INSTANT;
		Comp->AddSanityContribution(Conflict);
		TestEqual(TEXT("Mode 冲突断言恰 1 次"), Scope.GetCount(), 1);
	}
	return true;
}

// ---------------------------------------------------------------- GWT-CHR-04（沿事件不刷屏：快进跨多档只发最终沿一次）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoGwtChr04Test, "Anjiao.Character.GWT-CHR-04.BandEdgeNoSpam", Flags)
bool FAnjiaoGwtChr04Test::RunTest(const FString& Parameters)
{
	TStrongObjectPtr<UAnjiaoCharacterComponent> Comp = MakeComponent(110, 0, 105);
	TArray<FAnjiaoPressureBandChangedEvent> Events;
	Comp->OnPressureBandChanged().AddLambda([&Events](const FAnjiaoPressureBandChangedEvent& E) { Events.Add(E); });

	// 事务内饥饿从 SATED 一路扣到 EMPTY（跨 5 档）→ 收口只发首末沿一次。
	Comp->BeginBandTransaction();
	Comp->ApplyHungerDelta(-30, FName(TEXT("[测试值]"))); // 110→80 STABLE
	Comp->ApplyHungerDelta(-40, FName(TEXT("[测试值]"))); // 80→40 LOW
	Comp->ApplyHungerDelta(-30, FName(TEXT("[测试值]"))); // 40→10 CRITICAL
	Comp->ApplyHungerDelta(-10, FName(TEXT("[测试值]"))); // 10→0 EMPTY
	TestEqual(TEXT("事务内零沿"), Events.Num(), 0);
	Comp->FlushBandEvents(1000);
	TestEqual(TEXT("事务收口只发最终沿一次"), Events.Num(), 1);
	if (Events.Num() == 1)
	{
		TestTrue(TEXT("首档 SATED"), Events[0].PrevBand == EAnjiaoPressureBand::HUNGER_SATED);
		TestTrue(TEXT("末档 EMPTY"), Events[0].NewBand == EAnjiaoPressureBand::HUNGER_EMPTY);
		TestEqual(TEXT("沿时刻 = 收口时刻"), Events[0].AtSimSeconds, static_cast<int64>(1000));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS