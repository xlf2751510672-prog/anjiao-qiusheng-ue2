// Anjiao · MOD-WRL 自动化判据（C3；全部复用既有 GWT，不新编——ADR-S-0026 D-1.4）。
// 覆盖：GWT-TICK-02（C3 收工判据）/ GWT-DAILY-01/02 / GWT-TICK-04 / GWT-WRL-05 /
//       GWT-TS-02/04/07 + API-WRL-005/007/008 失败语义 + RUN-EXPIRY-QUEUE 顺序与预算（62 §2.6）。
// 静态半判据（GWT-WRL-02/TS-06/TICK-03/05、I-7、D-2）在 Scripts/wrl_check.py 与 topo_check.py。
// 夹具纪律：相位/锚点用正式口径（ADR-S-0008 D-4：DAY 6→21、NIGHT 21→6、锚点 06:00）；
//       季长与区块每边格数是 [测试值]（生产值 ⛔OPEN-0221/0222 待内容导入，不冒充口径）。
// 测试直构日历视图（InitializeWithCalendarForTest），不写 UDataTable（GWT-DATA-02 全 Source 零写表）。
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "World/AnjiaoClockSubsystem.h"
#include "World/AnjiaoWorldIndexSubsystem.h"
#include "Services/AnjiaoUnitScaleProvider.h"
#include "Services/AnjiaoTimeRules.h"
#include "Engine/GameInstance.h"
#include "Tests/CheckScope.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	constexpr auto Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	/** 夹具日历：相位/锚点 = 正式口径；季长/区块边长 = [测试值]（只为让形状可测，不是生产值）。 */
	FAnjiaoCalendarView MakeFixtureCalendar()
	{
		FAnjiaoCalendarView View;
		View.Phases.Add({ EAnjiaoDayPhase::DAY, 6, 21 });   // ADR-S-0008 D-4 [技术值]
		View.Phases.Add({ EAnjiaoDayPhase::NIGHT, 21, 6 }); // 跨日界
		View.AnchorHour = 6;
		View.AnchorMinute = 0;
		View.Seasons.Add({ EAnjiaoSeason::GROWING, 8 }); // [测试值] 生产季长 ⛔OPEN-0222 待回填
		View.Seasons.Add({ EAnjiaoSeason::BARREN, 8 });  // [测试值]
		View.CellsPerEdge = 8;                           // [测试值] 生产边长 ⛔OPEN-0221 待回填
		return View;
	}

	/**
	 * 测试夹具宿主：UGameInstanceSubsystem 的 ClassWithin = GameInstance，
	 * NewObject 必须挂在 GameInstance 外否则触发 UObjectGlobals 的 invalid-Outer ensure。
	 * 瞬态 GameInstance 只作外壳（不 Initialize、不进世界），与时钟同生命周期。
	 */
	struct FAnjiaoTestClockHost
	{
		TStrongObjectPtr<UGameInstance> Host;
		TStrongObjectPtr<UAnjiaoClockSubsystem> Clock;

		UAnjiaoClockSubsystem* operator->() const { return Clock.Get(); }
		UAnjiaoClockSubsystem* Get() const { return Clock.Get(); }
	};

	FAnjiaoTestClockHost MakeTestClockHost()
	{
		FAnjiaoTestClockHost Fixture;
		Fixture.Host.Reset(NewObject<UGameInstance>(GetTransientPackage()));
		Fixture.Clock.Reset(NewObject<UAnjiaoClockSubsystem>(Fixture.Host.Get()));
		return Fixture;
	}

	FAnjiaoTestClockHost MakeTestClock()
	{
		FAnjiaoTestClockHost Fixture = MakeTestClockHost();
		Fixture->InitializeWithCalendarForTest(MakeFixtureCalendar());
		return Fixture;
	}

	int32 CountEvent(const TArray<FAnjiaoWorldEventRecord>& Log, const TCHAR* EventId)
	{
		int32 Count = 0;
		for (const FAnjiaoWorldEventRecord& R : Log)
		{
			if (R.EventId == FName(EventId))
			{
				++Count;
			}
		}
		return Count;
	}

	int32 IndexOfEvent(const TArray<FAnjiaoWorldEventRecord>& Log, const TCHAR* EventId)
	{
		for (int32 i = 0; i < Log.Num(); ++i)
		{
			if (Log[i].EventId == FName(EventId))
			{
				return i;
			}
		}
		return INDEX_NONE;
	}
}

// ---------------------------------------------------------------- GWT-TICK-02（C3 收工判据）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoGwtTick02Test, "Anjiao.World.GWT-TICK-02.DayCycle", Flags)
bool FAnjiaoGwtTick02Test::RunTest(const FString& Parameters)
{
	FAnjiaoTestClockHost Clock = MakeTestClock();

	// Given：SimSeconds = 0（纪元 ≡ 第 1 日 00:00）且 GetGameDay() == 1。
	TestEqual(TEXT("Given SimSeconds=0"), Clock->GetSimSeconds(), static_cast<int64>(0));
	TestEqual(TEXT("Given Day 1"), Clock->GetGameDay(), 1);

	// When：推进一日之长（↑ INT-GAME-DAY [技术值]，经 DayLengthSimSeconds 引用），288 帧 × 10 秒。
	constexpr int32 FrameCount = 288;
	for (int32 i = 0; i < FrameCount; ++i)
	{
		Clock->AdvanceBySimSeconds(10);
	}

	// Then ①：JOB-CLOCK-ADVANCE 触发次数 = 帧数。
	TestEqual(TEXT("① T0 触发次数 = 帧数"), Clock->GetClockAdvanceCount(), static_cast<int64>(FrameCount));

	// Then ②：EVT-WRL-002（拂晓 06:00）与 EVT-WRL-003（黄昏 21:00）各恰 1 次，先拂晓后黄昏。
	const TArray<FAnjiaoWorldEventRecord>& Log = Clock->GetEventLog();
	TestEqual(TEXT("② 拂晓恰 1 次"), CountEvent(Log, TEXT("EVT-WRL-002")), 1);
	TestEqual(TEXT("② 黄昏恰 1 次"), CountEvent(Log, TEXT("EVT-WRL-003")), 1);
	const int32 DawnIdx = IndexOfEvent(Log, TEXT("EVT-WRL-002"));
	const int32 DuskIdx = IndexOfEvent(Log, TEXT("EVT-WRL-003"));
	TestTrue(TEXT("② 先拂晓后黄昏"), DawnIdx >= 0 && DuskIdx > DawnIdx);
	TestEqual(TEXT("② 拂晓在 06:00（720）"), Log[DawnIdx].AtSimSeconds, static_cast<int64>(720));
	TestEqual(TEXT("② 黄昏在 21:00（2520）"), Log[DuskIdx].AtSimSeconds, static_cast<int64>(2520));

	// Then ③：JOB-DAILY-TICK 恰 1 次、EVT-WRL-001 恰 1 次、幂等键唯一；与拂晓同刻 → 相位在前。
	TestEqual(TEXT("③ 日结算恰 1 次"), Clock->GetDailyTickRunCount(), static_cast<int64>(1));
	TestEqual(TEXT("③ EVT-WRL-001 恰 1 次"), CountEvent(Log, TEXT("EVT-WRL-001")), 1);
	const int32 DailyIdx = IndexOfEvent(Log, TEXT("EVT-WRL-001"));
	TestEqual(TEXT("③ 幂等键 = 首日 06:00 锚点"), Log[DailyIdx].AnchorSimSeconds, static_cast<int64>(720));
	TestTrue(TEXT("③ 同刻相位事件在日账之前"), DawnIdx < DailyIdx);

	// Then ④：终点 GetGameDay() == 2 且 GetDayPhase() == NIGHT（00:00 属夜）。
	TestEqual(TEXT("④ 终点日序 = 2"), Clock->GetGameDay(), 2);
	TestTrue(TEXT("④ 终点相位 = NIGHT"), Clock->GetDayPhase() == EAnjiaoDayPhase::NIGHT);
	TestEqual(TEXT("④ 终点 SimSeconds = 一日之长"), Clock->GetSimSeconds(), AnjiaoTimeRules::DayLengthSimSeconds);
	return true;
}

// ---------------------------------------------------------------- GWT-DAILY-01（链序）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoGwtDaily01Test, "Anjiao.World.GWT-DAILY-01.ChainOrder", Flags)
bool FAnjiaoGwtDaily01Test::RunTest(const FString& Parameters)
{
	FAnjiaoTestClockHost Clock = MakeTestClock();
	Clock->AdvanceBySimSeconds(720); // 首日 06:00 锚点（与拂晓同刻）

	TestEqual(TEXT("EVT-WRL-001 恰发 1 次"), CountEvent(Clock->GetEventLog(), TEXT("EVT-WRL-001")), 1);

	// S2~S6、S8 桩步按 50-SEQ/53 第 2 节编号顺序记「未结算」（S7 🧊冻结零计数，S0/S1 非桩）。
	const TArray<FString> Expected = {
		TEXT("S2/API-FOOD-DAILY"), TEXT("S2/API-MGC-DAILY"), TEXT("S3/API-BLD-DAILY"),
		TEXT("S4/API-CHR-DAILY"), TEXT("S5/API-ECO-DAILY"), TEXT("S6/API-BLD-DAILY-ASSESS"),
		TEXT("S8/API-SAV-DAILY") };
	const TArray<FString>& Unsettled = Clock->GetUnsettledDailySteps();
	TestEqual(TEXT("桩步数 = 7（S7 冻结不计）"), Unsettled.Num(), Expected.Num());
	for (int32 i = 0; i < Expected.Num() && i < Unsettled.Num(); ++i)
	{
		TestEqual(*FString::Printf(TEXT("步序[%d]"), i), Unsettled[i], Expected[i]);
	}

	// 存档请求：相位切换与日结算锚点各投递一次（写盘归 C7，链内零 Flush，I-7）。
	const TArray<TPair<FName, int64>>& Saves = Clock->GetPendingSaveRequests();
	TestEqual(TEXT("存档请求恰 2 条"), Saves.Num(), 2);
	TestTrue(TEXT("相位请求在前"), Saves.Num() > 0 && Saves[0].Key == FName(TEXT("PHASE_CHANGE")));
	TestTrue(TEXT("日账请求在后"), Saves.Num() > 1 && Saves[1].Key == FName(TEXT("DAILY_ANCHOR")));
	TestEqual(TEXT("日账请求键 = 锚点"), Saves.Num() > 1 ? Saves[1].Value : -1, static_cast<int64>(720));
	return true;
}

// ---------------------------------------------------------------- GWT-DAILY-02（幂等）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoGwtDaily02Test, "Anjiao.World.GWT-DAILY-02.IdempotentReplay", Flags)
bool FAnjiaoGwtDaily02Test::RunTest(const FString& Parameters)
{
	FAnjiaoTestClockHost Clock = MakeTestClock();
	Clock->AdvanceBySimSeconds(720);

	const int32 EventsBefore = Clock->GetEventLog().Num();
	const int32 StepsBefore = Clock->GetUnsettledDailySteps().Num();
	const int32 SavesBefore = Clock->GetPendingSaveRequests().Num();

	// When：同一 AnchorSimSeconds 再投一次（模拟重放/读档重叠）。
	Clock->ReplayDailyTickForTest(720);

	// Then：第二次在 S0 短路——链内各步零调用、零新事件、零新存档请求，且不产生错误。
	TestEqual(TEXT("执行计数含 S0 短路 = 2"), Clock->GetDailyTickRunCount(), static_cast<int64>(2));
	TestEqual(TEXT("事件日志无新增"), Clock->GetEventLog().Num(), EventsBefore);
	TestEqual(TEXT("桩步清单不变（链内零调用）"), Clock->GetUnsettledDailySteps().Num(), StepsBefore);
	TestEqual(TEXT("存档请求无新增"), Clock->GetPendingSaveRequests().Num(), SavesBefore);
	TestEqual(TEXT("SimSeconds 不变"), Clock->GetSimSeconds(), static_cast<int64>(720));
	return true;
}

// ---------------------------------------------------------------- GWT-TICK-04（快进等价）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoGwtTick04Test, "Anjiao.World.GWT-TICK-04.FastForwardEquivalence", Flags)
bool FAnjiaoGwtTick04Test::RunTest(const FString& Parameters)
{
	// Given：同一初始状态处于 22:00（夜）= 2640；两钟同夹具、同到期项投递。
	FAnjiaoTestClockHost Stepped = MakeTestClock();
	FAnjiaoTestClockHost Fast = MakeTestClock();
	Stepped->AdvanceBySimSeconds(2640);
	Fast->AdvanceBySimSeconds(2640);
	const int32 BaselineEvents = Stepped->GetEventLog().Num();

	TArray<FName> SteppedDispatch, FastDispatch;
	Stepped->RegisterExpiryHandler(EAnjiaoExpiryCategory::SPOILAGE,
		FAnjiaoExpiryHandler::CreateLambda([&SteppedDispatch](const FAnjiaoExpiryEntry& E) { SteppedDispatch.Add(E.OwnerId); }));
	Fast->RegisterExpiryHandler(EAnjiaoExpiryCategory::SPOILAGE,
		FAnjiaoExpiryHandler::CreateLambda([&FastDispatch](const FAnjiaoExpiryEntry& E) { FastDispatch.Add(E.OwnerId); }));
	for (UAnjiaoClockSubsystem* C : { Stepped.Get(), Fast.Get() })
	{
		C->EnqueueExpiry(EAnjiaoExpiryCategory::SPOILAGE, 2700, FName(TEXT("DT_Items")), FName(TEXT("ITEM_A")));
		C->EnqueueExpiry(EAnjiaoExpiryCategory::SPOILAGE, 2800, FName(TEXT("DT_Items")), FName(TEXT("ITEM_B")));
		C->EnqueueExpiry(EAnjiaoExpiryCategory::SPOILAGE, 2800, FName(TEXT("DT_Items")), FName(TEXT("ITEM_C"))); // 同刻按 SeqId
		C->EnqueueExpiry(EAnjiaoExpiryCategory::SPOILAGE, 3000, FName(TEXT("DT_Items")), FName(TEXT("ITEM_D")));
		C->EnqueueExpiry(EAnjiaoExpiryCategory::SPOILAGE, 3720, FName(TEXT("DT_Items")), FName(TEXT("ITEM_E")));
	}

	// When：逐帧自然推进到次日 07:00（3720） vs 一次快进到 3720。
	for (int32 i = 0; i < 108; ++i)
	{
		Stepped->AdvanceBySimSeconds(10);
	}
	Fast->RequestFastForward(3720);

	// Then：(日序, 事件序列, 日结算次数, 到期项结算结果) 逐项相等。
	TestEqual(TEXT("终点 SimSeconds 相等"), Stepped->GetSimSeconds(), Fast->GetSimSeconds());
	TestEqual(TEXT("日序相等"), Stepped->GetGameDay(), Fast->GetGameDay());
	TestEqual(TEXT("日结算次数相等"), Stepped->GetDailyTickRunCount(), Fast->GetDailyTickRunCount());
	const TArray<FAnjiaoWorldEventRecord>& LogA = Stepped->GetEventLog();
	const TArray<FAnjiaoWorldEventRecord>& LogB = Fast->GetEventLog();
	TestEqual(TEXT("事件总数相等"), LogA.Num(), LogB.Num());
	for (int32 i = BaselineEvents; i < LogA.Num() && i < LogB.Num(); ++i)
	{
		TestTrue(*FString::Printf(TEXT("事件[%d] id 相等"), i), LogA[i].EventId == LogB[i].EventId);
		TestEqual(*FString::Printf(TEXT("事件[%d] 时刻相等"), i), LogA[i].AtSimSeconds, LogB[i].AtSimSeconds);
	}
	TestEqual(TEXT("到期结算数相等"), SteppedDispatch.Num(), FastDispatch.Num());
	for (int32 i = 0; i < SteppedDispatch.Num() && i < FastDispatch.Num(); ++i)
	{
		TestTrue(*FString::Printf(TEXT("到期顺序[%d] 相等"), i), SteppedDispatch[i] == FastDispatch[i]);
	}
	TestEqual(TEXT("到期项全部结算（5 项）"), FastDispatch.Num(), 5);
	TestTrue(TEXT("同刻按 SeqId：B 先于 C"),
		FastDispatch.Num() >= 3 && FastDispatch[1] == FName(TEXT("ITEM_B")) && FastDispatch[2] == FName(TEXT("ITEM_C")));
	return true;
}

// ---------------------------------------------------------------- GWT-WRL-05（倒退拒绝）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoGwtWrl05Test, "Anjiao.World.GWT-WRL-05.BackwardsReject", Flags)
bool FAnjiaoGwtWrl05Test::RunTest(const FString& Parameters)
{
	SuppressLogWarnings(); // 拒绝日志是 Warning 级（预期行为，非错误）。
	FAnjiaoTestClockHost Clock = MakeTestClock();
	Clock->AdvanceBySimSeconds(1000);
	const int64 Before = Clock->GetSimSeconds();
	const int32 EventsBefore = Clock->GetEventLog().Num();
	const int64 DailyBefore = Clock->GetDailyTickRunCount();

	// API-WRL-008 补充断言：目标早于当前 → 直接拒绝且不改变任何状态。
	const int64 Returned = Clock->RequestFastForward(500);
	TestEqual(TEXT("返回当前值"), Returned, Before);
	TestEqual(TEXT("SimSeconds 不变"), Clock->GetSimSeconds(), Before);
	TestEqual(TEXT("事件零新增"), Clock->GetEventLog().Num(), EventsBefore);
	TestEqual(TEXT("日结算零新增"), Clock->GetDailyTickRunCount(), DailyBefore);
	return true;
}

// ---------------------------------------------------------------- API-WRL-008 失败语义（512 日截断）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoFastForwardCapTest, "Anjiao.World.API-WRL-008.CapTruncate", Flags)
bool FAnjiaoFastForwardCapTest::RunTest(const FString& Parameters)
{
	FAnjiaoTestClockHost Clock = MakeTestClock();
	// 目标 600 日 > 上限 512 日（ADR-S-0008 D-3 [技术值]）→ 截断返回，不得崩回原时刻。
	const int64 Target = 600 * AnjiaoTimeRules::DayLengthSimSeconds;
	const int64 Cap = AnjiaoTimeRules::FastForwardMaxDays * AnjiaoTimeRules::DayLengthSimSeconds;
	const int64 Reached = Clock->RequestFastForward(Target);
	TestEqual(TEXT("截断到 512 日"), Reached, Cap);
	TestEqual(TEXT("日序 = 513"), Clock->GetGameDay(), 513);
	TestEqual(TEXT("512 个日结算锚点各结算一次"), Clock->GetDailyTickRunCount(), AnjiaoTimeRules::FastForwardMaxDays);
	return true;
}

// ---------------------------------------------------------------- GWT-TS-02（纯函数）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoGwtTs02Test, "Anjiao.World.GWT-TS-02.PureQueries", Flags)
bool FAnjiaoGwtTs02Test::RunTest(const FString& Parameters)
{
	FAnjiaoTestClockHost Clock = MakeTestClock();
	Clock->AdvanceBySimSeconds(12345);
	const int64 T = Clock->GetSimSeconds();
	const int32 EventsBefore = Clock->GetEventLog().Num();

	const int32 Day = Clock->GetGameDay();
	const FAnjiaoGameClockReadout Readout = Clock->GetClockOfDay();
	const EAnjiaoDayPhase Phase = Clock->GetDayPhase();
	const EAnjiaoSeason Season = Clock->GetSeason();
	const FAnjiaoPhaseWindow Window = Clock->GetPhaseWindow();
	const int64 Deadline = Clock->DeadlineOf(2, 18, 30);
	const FAnjiaoUnitScale Scale = AnjiaoUnitScaleProvider::GetUnitScale();
	const FAnjiaoCellKey Cell = UAnjiaoWorldIndexSubsystem::CellKeyFromPosition(FVector(123.0, -456.0, 789.0), Scale);

	// 重复调用各 100 次：全部返回同一值且无副作用。
	for (int32 i = 0; i < 100; ++i)
	{
		TestEqual(TEXT("001 幂等"), Clock->GetSimSeconds(), T);
		TestEqual(TEXT("002 幂等"), Clock->GetGameDay(), Day);
		const FAnjiaoGameClockReadout R = Clock->GetClockOfDay();
		TestTrue(TEXT("003 幂等"), R.Hour == Readout.Hour && R.Minute == Readout.Minute
			&& R.Phase == Readout.Phase && R.DayIndex == Readout.DayIndex);
		TestTrue(TEXT("004 幂等"), Clock->GetDayPhase() == Phase);
		TestTrue(TEXT("005 幂等"), Clock->GetSeason() == Season);
		const FAnjiaoPhaseWindow W = Clock->GetPhaseWindow();
		TestTrue(TEXT("006 幂等"), W.Phase == Window.Phase
			&& W.StartSimSeconds == Window.StartSimSeconds && W.EndSimSeconds == Window.EndSimSeconds);
		TestEqual(TEXT("007 幂等"), Clock->DeadlineOf(2, 18, 30), Deadline);
		const FAnjiaoUnitScale S = AnjiaoUnitScaleProvider::GetUnitScale();
		TestTrue(TEXT("012 幂等"), S.UnitsPerMeter == Scale.UnitsPerMeter
			&& S.MetersPerChi == Scale.MetersPerChi && S.MetersPerCell == Scale.MetersPerCell);
		const FAnjiaoCellKey C = UAnjiaoWorldIndexSubsystem::CellKeyFromPosition(FVector(123.0, -456.0, 789.0), Scale);
		TestTrue(TEXT("011 幂等"), C == Cell);
	}
	TestEqual(TEXT("无副作用：时刻不变"), Clock->GetSimSeconds(), T);
	TestEqual(TEXT("无副作用：事件零新增"), Clock->GetEventLog().Num(), EventsBefore);
	return true;
}

// ---------------------------------------------------------------- GWT-TS-04（负坐标格对称 + 区块键）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoGwtTs04Test, "Anjiao.World.GWT-TS-04.NegativeCellSymmetry", Flags)
bool FAnjiaoGwtTs04Test::RunTest(const FString& Parameters)
{
	const FAnjiaoUnitScale Scale = AnjiaoUnitScaleProvider::GetUnitScale();
	// ±1.9 m（= ±190 UE 单位）各一点 → 相邻而非同一格（floor 向 −∞）。
	const double Pos = 1.9 * Scale.UnitsPerMeter;
	const FAnjiaoCellKey A = UAnjiaoWorldIndexSubsystem::CellKeyFromPosition(FVector(Pos, Pos, 0.0), Scale);
	const FAnjiaoCellKey B = UAnjiaoWorldIndexSubsystem::CellKeyFromPosition(FVector(-Pos, -Pos, 0.0), Scale);
	TestTrue(TEXT("+1.9m 落 (0,0)"), A.X == 0 && A.Y == 0);
	TestTrue(TEXT("-1.9m 落 (-1,-1)"), B.X == -1 && B.Y == -1);
	TestTrue(TEXT("两点相邻"), A.X - B.X == 1 && A.Y - B.Y == 1);

	// 区块键 = 格坐标 / 每边格数（[测试值] 8），负坐标同样向 −∞。
	constexpr int32 Edge = 8; // [测试值] 与夹具 CAL-SPACE-CHUNK 同值
	const FAnjiaoCellKey CellPP{ 8, 8 }, CellNN{ -1, -1 }, CellEE{ -8, -8 }, CellFF{ -9, -9 };
	const FAnjiaoChunkKey C1 = UAnjiaoWorldIndexSubsystem::ChunkKeyFromCell(CellPP, Edge);
	const FAnjiaoChunkKey C2 = UAnjiaoWorldIndexSubsystem::ChunkKeyFromCell(CellNN, Edge);
	const FAnjiaoChunkKey C3 = UAnjiaoWorldIndexSubsystem::ChunkKeyFromCell(CellEE, Edge);
	const FAnjiaoChunkKey C4 = UAnjiaoWorldIndexSubsystem::ChunkKeyFromCell(CellFF, Edge);
	TestTrue(TEXT("(8,8)→(1,1)"), C1.X == 1 && C1.Y == 1);
	TestTrue(TEXT("(-1,-1)→(-1,-1)"), C2.X == -1 && C2.Y == -1);
	TestTrue(TEXT("(-8,-8)→(-1,-1)"), C3.X == -1 && C3.Y == -1);
	TestTrue(TEXT("(-9,-9)→(-2,-2)"), C4.X == -2 && C4.Y == -2);
	return true;
}

// ---------------------------------------------------------------- GWT-TS-07（接缝不猜值，启动断言报 OPEN 号）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoGwtTs07Test, "Anjiao.World.GWT-TS-07.SeamStartupAsserts", Flags)
bool FAnjiaoGwtTs07Test::RunTest(const FString& Parameters)
{
	// FCheckScope（引擎 Core 测试设施，Tests/CheckScope.h）：把 GError 换成计数设备，
	// checkf 失败被捕获计数而非终止进程——生产路径仍走 FWindowsErrorOutputDevice → 进程退出，
	// 「不得继续运行」由生产 GError 保证；此处只验「断言失败且指名 OPEN 号、恰一次」。
	// Given CAL-SPACE-CHUNK 边长为空 → 启动断言失败并报 OPEN-0221，不得以默认边长继续。
	{
		FCheckScope Scope("OPEN-0221");
		FAnjiaoTestClockHost Clock = MakeTestClockHost();
		FAnjiaoCalendarView View = MakeFixtureCalendar();
		View.CellsPerEdge = 0;
		Clock->InitializeWithCalendarForTest(MoveTemp(View));
		TestEqual(TEXT("OPEN-0221 启动断言恰触发 1 次"), Scope.GetCount(), 1);
	}
	// Given 季列为空 → 启动断言失败并报 OPEN-0222，不得默认「永远生长季」。
	{
		FCheckScope Scope("OPEN-0222");
		FAnjiaoTestClockHost Clock = MakeTestClockHost();
		FAnjiaoCalendarView View = MakeFixtureCalendar();
		View.Seasons.Reset();
		Clock->InitializeWithCalendarForTest(MoveTemp(View));
		TestEqual(TEXT("OPEN-0222 启动断言恰触发 1 次"), Scope.GetCount(), 1);
	}
	return true;
}

// ---------------------------------------------------------------- API-WRL-005 / EVT-WRL-004（季形状）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoSeasonChangeTest, "Anjiao.World.API-WRL-005.SeasonChange", Flags)
bool FAnjiaoSeasonChangeTest::RunTest(const FString& Parameters)
{
	FAnjiaoTestClockHost Clock = MakeTestClock();
	TestTrue(TEXT("首日 = 生长季（夹具 [测试值] 季长 8）"), Clock->GetSeason() == EAnjiaoSeason::GROWING);

	FAnjiaoSeasonChangedEvent Captured;
	int32 CaptureCount = 0;
	Clock->OnSeasonChanged().AddLambda([&Captured, &CaptureCount](const FAnjiaoSeasonChangedEvent& E)
	{
		Captured = E;
		++CaptureCount;
	});

	// 快进到第 9 日锚点（8×日长+720）：跨过季界（夹具 8 日一季）。
	const int64 Day9Anchor = 8 * AnjiaoTimeRules::DayLengthSimSeconds + 720;
	Clock->RequestFastForward(Day9Anchor);

	TestTrue(TEXT("第 9 日 = 枯季"), Clock->GetSeason() == EAnjiaoSeason::BARREN);
	TestEqual(TEXT("EVT-WRL-004 恰 1 次"), CountEvent(Clock->GetEventLog(), TEXT("EVT-WRL-004")), 1);
	TestEqual(TEXT("订阅方收到 1 次"), CaptureCount, 1);
	TestTrue(TEXT("载荷：枯季、8→9 日"), Captured.Season == EAnjiaoSeason::BARREN
		&& Captured.FromDayIndex == 8 && Captured.ToDayIndex == 9);

	// EVT-WRL-004 在 EVT-WRL-001 之后（S1 步序）：取各自最后一次出现比较。
	int32 DailyIdx = INDEX_NONE, SeasonIdx = INDEX_NONE;
	for (int32 i = 0; i < Clock->GetEventLog().Num(); ++i)
	{
		if (Clock->GetEventLog()[i].EventId == FName(TEXT("EVT-WRL-001"))) { DailyIdx = i; }
		if (Clock->GetEventLog()[i].EventId == FName(TEXT("EVT-WRL-004"))) { SeasonIdx = i; }
	}
	TestTrue(TEXT("季事件在日账事件之后"), DailyIdx >= 0 && SeasonIdx > DailyIdx);
	return true;
}

// ---------------------------------------------------------------- API-WRL-007 失败语义（吸附标记不静默）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoDeadlineSnapTest, "Anjiao.World.API-WRL-007.SnapMark", Flags)
bool FAnjiaoDeadlineSnapTest::RunTest(const FString& Parameters)
{
	SuppressLogWarnings(); // 吸附日志是 Warning 级（预期行为，非错误）。
	FAnjiaoTestClockHost Clock = MakeTestClock();

	// 正常换算：今天 06:00 = 720；明天 06:00 = 3600。
	TestEqual(TEXT("今天 06:00"), Clock->DeadlineOf(0, 6, 0), static_cast<int64>(720));
	TestFalse(TEXT("正常请求无吸附"), Clock->WasLastDeadlineSnapped());
	TestEqual(TEXT("明天 06:00"), Clock->DeadlineOf(1, 6, 0), static_cast<int64>(3600));

	// 越界钟点 → 吸附到最近已定义边界 + 标记（禁止静默）。
	const int64 Snapped = Clock->DeadlineOf(0, 25, 0);
	TestEqual(TEXT("25 时吸附到 23:00"), Snapped, static_cast<int64>(23 * 120));
	TestTrue(TEXT("已吸附标记置位"), Clock->WasLastDeadlineSnapped());
	TestEqual(TEXT("吸附计数 = 1"), Clock->GetDeadlineSnapCount(), 1);

	Clock->DeadlineOf(0, 6, 0);
	TestFalse(TEXT("后续正常请求清除标记"), Clock->WasLastDeadlineSnapped());
	TestEqual(TEXT("吸附计数不增"), Clock->GetDeadlineSnapCount(), 1);
	return true;
}

// ---------------------------------------------------------------- RUN-EXPIRY-QUEUE（62 §2.6 顺序与预算）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoExpiryQueueTest, "Anjiao.World.ExpiryQueue.OrderAndBudget", Flags)
bool FAnjiaoExpiryQueueTest::RunTest(const FString& Parameters)
{
	FAnjiaoTestClockHost Clock = MakeTestClock();
	TArray<FName> Dispatched;
	Clock->RegisterExpiryHandler(EAnjiaoExpiryCategory::SPOILAGE,
		FAnjiaoExpiryHandler::CreateLambda([&Dispatched](const FAnjiaoExpiryEntry& E) { Dispatched.Add(E.OwnerId); }));

	// 70 项同刻到期（> 单帧预算 64 [技术值]）：SeqId 升序出队，超出部分下一帧分摊。
	for (int32 i = 0; i < 70; ++i)
	{
		Clock->EnqueueExpiry(EAnjiaoExpiryCategory::SPOILAGE, 5, FName(TEXT("DT_Items")),
			FName(*FString::Printf(TEXT("I%02d"), i)));
	}
	Clock->AdvanceBySimSeconds(5);
	TestEqual(TEXT("首帧至多 64 项"), Dispatched.Num(), 64);
	TestEqual(TEXT("余 6 项在队"), Clock->GetExpiryQueue().Num(), 6);

	Clock->AdvanceBySimSeconds(1);
	TestEqual(TEXT("次帧清完 70 项"), Dispatched.Num(), 70);
	TestEqual(TEXT("队列清空"), Clock->GetExpiryQueue().Num(), 0);

	bool bOrdered = true;
	for (int32 i = 0; i < Dispatched.Num(); ++i)
	{
		if (Dispatched[i] != FName(*FString::Printf(TEXT("I%02d"), i)))
		{
			bOrdered = false;
			break;
		}
	}
	TestTrue(TEXT("同刻按 SeqId 升序（确定性，ARC-TICK D-4）"), bOrdered);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS