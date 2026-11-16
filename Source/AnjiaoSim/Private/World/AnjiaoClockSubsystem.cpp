// Anjiao · UAnjiaoClockSubsystem 实现（C3；MOD-WRL 时钟宿主）。
// 本文件是 SimSeconds 的全工程唯一赋值点（GWT-WRL-02）、边界穿越的唯一检测者（ARC-TICK D-4）、
// SEQ-DAILY-TICK 的执行体（步序权威在 50-SEQ/53，本文件不含规则与数值，I-10）。
// 红线自检：零随机调用（INV-01）、零实时秒读取（D-3）、
// 零 Flush（I-7，写盘归 C7 的 SEQ-SAVE-WRITE）、零 SpawnActor/Destroy（模块卡 §4）、
// 零换算字面量（GWT-TS-06，尺度走 AnjiaoUnitScaleProvider）。
#include "World/AnjiaoClockSubsystem.h"
#include "Data/AnjiaoCheckedTableLoad.h"
#include "Services/AnjiaoTimeRules.h"
#include "Stats/Stats.h"

namespace
{
	/** T2 单帧处理项数预算 [技术值]（ADR-S-0004 D-1 的 T2 ≤3ms 份额；超预算下一帧分摊）。 */
	constexpr int32 ExpiryPerFrameBudget = 64;

	/** 小时是否落在相位行区间内（NIGHT 21→6 跨日界；互斥完备由启动断言保证）。 */
	bool HourInPhase(int32 Hour, const FAnjiaoCalendarView::FPhaseRow& Row)
	{
		if (Row.StartHour < Row.EndHour)
		{
			return Hour >= Row.StartHour && Hour < Row.EndHour;
		}
		return Hour >= Row.StartHour || Hour < Row.EndHour;
	}

	/** 相位行时长（游戏小时；跨日界取模）。 */
	int32 PhaseLengthHours(const FAnjiaoCalendarView::FPhaseRow& Row)
	{
		return (Row.EndHour - Row.StartHour + AnjiaoTimeRules::GameHoursPerDay) % AnjiaoTimeRules::GameHoursPerDay;
	}
}

// ---------------------------------------------------------------- 启动

void UAnjiaoClockSubsystem::LoadCalendar()
{
	// SEQ-BOOT I-2 同型：日历启动期一次成型，二次装载即违例。
	checkf(!bCalendarReady,
		TEXT("[Anjiao] SEQ-BOOT: calendar must form exactly once — second LoadCalendar is a violation."));

	TMap<FName, FAnjiaoCalendarRow> Rows;
	const TArray<FName> CalendarFields = AnjiaoCheckedTableLoad::FieldSet({
		TEXT("RowId"), TEXT("Phase"), TEXT("StartHour"), TEXT("EndHour"), TEXT("Hour"),
		TEXT("Minute"), TEXT("Season"), TEXT("LengthDays"), TEXT("CellsPerEdge"), TEXT("Note") });
	AnjiaoCheckedTableLoad::LoadTableChecked<FAnjiaoCalendarRow>(
		TEXT("/Game/Data/DT_GameCalendar.DT_GameCalendar"),
		FAnjiaoCalendarRow::StaticStruct(), CalendarFields, &FAnjiaoCalendarRow::RowId, Rows,
		TEXT("Anjiao SEQ-BOOT (C3 MOD-WRL calendar)"));

	BuildCalendarView(Rows);
	bCalendarReady = true;
	UE_LOG(LogTemp, Log,
		TEXT("[Anjiao] Calendar formed (SEQ-BOOT, C3): phases=%d anchor=%02d:%02d seasons=%d CellsPerEdge=%d. ")
		TEXT("Row values ⛔OPEN-0008 belong to content-import batch; missing rows assert with OPEN number (GWT-WRL-07)."),
		Calendar.Phases.Num(), Calendar.AnchorHour, Calendar.AnchorMinute,
		Calendar.Seasons.Num(), Calendar.CellsPerEdge);
}

void UAnjiaoClockSubsystem::BuildCalendarView(const TMap<FName, FAnjiaoCalendarRow>& Rows)
{
	Calendar = FAnjiaoCalendarView();
	for (const TPair<FName, FAnjiaoCalendarRow>& P : Rows)
	{
		const FAnjiaoCalendarRow& R = P.Value;
		const FString Id = R.RowId.ToString();
		if (Id.StartsWith(TEXT("CAL-PHASE-")))
		{
			Calendar.Phases.Add({ R.Phase, R.StartHour, R.EndHour });
		}
		else if (R.RowId == FName(TEXT("CAL-ANCHOR-DAILY")))
		{
			Calendar.AnchorHour = R.Hour;
			Calendar.AnchorMinute = R.Minute;
		}
		else if (Id.StartsWith(TEXT("CAL-SEASON-")))
		{
			Calendar.Seasons.Add({ R.Season, R.LengthDays });
		}
		else if (R.RowId == FName(TEXT("CAL-SPACE-CHUNK")))
		{
			Calendar.CellsPerEdge = R.CellsPerEdge;
		}
		else
		{
			checkf(false,
				TEXT("[Anjiao] SEQ-BOOT B4: ghost calendar row '%s' — row id must be CAL-PHASE-* / ")
				TEXT("CAL-ANCHOR-DAILY / CAL-SEASON-* / CAL-SPACE-CHUNK (62 §2.7)."), *Id);
		}
	}
	// 季行排序按枚举值（GROWING 先于 BARREN）：季循环语义与表行录入顺序无关（确定性，ARC-RNG 同型纪律）。
	Calendar.Seasons.Sort([](const FAnjiaoCalendarView::FSeasonRow& A, const FAnjiaoCalendarView::FSeasonRow& B)
	{
		return static_cast<uint8>(A.Season) < static_cast<uint8>(B.Season);
	});
	ValidateCalendarView();
}

void UAnjiaoClockSubsystem::ValidateCalendarView() const
{
	// 相位行：恰两行（DAY/NIGHT），互斥且完备（API-WRL-004：任一时刻恰属其一）。
	checkf(Calendar.Phases.Num() == 2,
		TEXT("[Anjiao] SEQ-BOOT: DT_GameCalendar CAL-PHASE-* rows must be exactly 2 (DAY/NIGHT) — ")
		TEXT("missing rows = data error, no hardcoded default phase (API-WRL-004 failure semantics)."));
	bool bHasDay = false, bHasNight = false;
	for (const FAnjiaoCalendarView::FPhaseRow& Row : Calendar.Phases)
	{
		checkf(Row.StartHour >= 0 && Row.StartHour < AnjiaoTimeRules::GameHoursPerDay
			&& Row.EndHour >= 0 && Row.EndHour < AnjiaoTimeRules::GameHoursPerDay,
			TEXT("[Anjiao] SEQ-BOOT: phase hour out of range (0–23)."));
		checkf(PhaseLengthHours(Row) > 0,
			TEXT("[Anjiao] SEQ-BOOT: zero-length phase row (StartHour == EndHour)."));
		bHasDay |= (Row.Phase == EAnjiaoDayPhase::DAY);
		bHasNight |= (Row.Phase == EAnjiaoDayPhase::NIGHT);
	}
	checkf(bHasDay && bHasNight,
		TEXT("[Anjiao] SEQ-BOOT: phase rows must cover both DAY and NIGHT (61 §2.1 two-value complete)."));
	for (int32 H = 0; H < AnjiaoTimeRules::GameHoursPerDay; ++H)
	{
		int32 Cover = 0;
		for (const FAnjiaoCalendarView::FPhaseRow& Row : Calendar.Phases)
		{
			Cover += HourInPhase(H, Row) ? 1 : 0;
		}
		checkf(Cover == 1,
			TEXT("[Anjiao] SEQ-BOOT: hour %d covered by %d phase rows — must be exactly 1 (mutually exclusive complete)."),
			H, Cover);
	}

	// 日结算锚点行（JOB-DAILY-TICK 的触发定义）。
	checkf(Calendar.AnchorHour >= 0 && Calendar.AnchorHour < AnjiaoTimeRules::GameHoursPerDay
		&& Calendar.AnchorMinute >= 0 && Calendar.AnchorMinute < AnjiaoTimeRules::GameMinutesPerHour,
		TEXT("[Anjiao] SEQ-BOOT: CAL-ANCHOR-DAILY missing/invalid — JOB-DAILY-TICK trigger undefined ")
		TEXT("(↑ 需/21-building 第 3.6.2 节)."));

	// 季行（⛔OPEN-0222 ✅已解除〔ADR-0028〕，值待需求库回填；缺行启动断言，不得默认生长季）。
	bool bHasGrowing = false, bHasBarren = false;
	for (const FAnjiaoCalendarView::FSeasonRow& Row : Calendar.Seasons)
	{
		checkf(Row.LengthDays > 0,
			TEXT("[Anjiao] SEQ-BOOT: CAL-SEASON-* LengthDays must be > 0 — ⛔OPEN-0222 ")
			TEXT("(✅已解除〔ADR-0028〕, value awaits content-import); GWT-WRL-07: no guessed season length."));
		bHasGrowing |= (Row.Season == EAnjiaoSeason::GROWING);
		bHasBarren |= (Row.Season == EAnjiaoSeason::BARREN);
	}
	checkf(bHasGrowing && bHasBarren && Calendar.Seasons.Num() == 2,
		TEXT("[Anjiao] SEQ-BOOT: CAL-SEASON-* rows missing/duplicate (need exactly GROWING + BARREN) — ⛔OPEN-0222 ")
		TEXT("(✅已解除〔ADR-0028〕, value awaits content-import); GWT-WRL-07: startup fails, ")
		TEXT("no default 'always growing season' (API-WRL-005 failure semantics)."));

	// 区块边长行（⛔OPEN-0221 ✅已解除〔ADR-0028〕，值待需求库回填；C++ 零边长常量）。
	checkf(Calendar.CellsPerEdge > 0,
		TEXT("[Anjiao] SEQ-BOOT: CAL-SPACE-CHUNK.CellsPerEdge missing — ⛔OPEN-0221 ")
		TEXT("(✅已解除〔ADR-0028〕, value awaits content-import); GWT-TS-07: startup fails, ")
		TEXT("no edge-length constant in C++ (API-WRL-010 failure semantics)."));
}

#if WITH_DEV_AUTOMATION_TESTS
void UAnjiaoClockSubsystem::InitializeWithCalendarForTest(FAnjiaoCalendarView&& View)
{
	checkf(!bCalendarReady,
		TEXT("[Anjiao] test calendar injection must happen exactly once (before any advance)."));
	Calendar = MoveTemp(View);
	ValidateCalendarView();
	bCalendarReady = true;
	bTestMode = true; // 测试模式：引擎 T0 不跑，推进完全由 AdvanceBySimSeconds 驱动（确定性）。
}
#endif

// ---------------------------------------------------------------- IAnjiaoClockApi（001~008）

int64 UAnjiaoClockSubsystem::GetSimSeconds() const
{
	return Clock.SimSeconds;
}

int32 UAnjiaoClockSubsystem::GetGameDay() const
{
	return AnjiaoTimeRules::DayIndexOf(Clock.SimSeconds);
}

FAnjiaoGameClockReadout UAnjiaoClockSubsystem::GetClockOfDay() const
{
	// 呈现用读数（API-WRL-003）：判定一律走 001/006/007 的绝对时刻，不得从这里取时间。
	const int64 Sec = AnjiaoTimeRules::SecOfDay(Clock.SimSeconds);
	FAnjiaoGameClockReadout Readout;
	Readout.Hour = AnjiaoTimeRules::HourOfDay(Sec);
	Readout.Minute = AnjiaoTimeRules::MinuteOfHour(Sec);
	Readout.Phase = GetDayPhase();
	Readout.DayIndex = GetGameDay();
	return Readout;
}

EAnjiaoDayPhase UAnjiaoClockSubsystem::GetDayPhase() const
{
	checkf(bCalendarReady, TEXT("[Anjiao] GetDayPhase before calendar ready — assembly order error (SEQ-BOOT)."));
	return PhaseRowAt(Clock.SimSeconds)->Phase;
}

EAnjiaoSeason UAnjiaoClockSubsystem::GetSeason() const
{
	checkf(bCalendarReady, TEXT("[Anjiao] GetSeason before calendar ready — assembly order error (SEQ-BOOT)."));
	return SeasonAtDay(GetGameDay());
}

FAnjiaoPhaseWindow UAnjiaoClockSubsystem::GetPhaseWindow() const
{
	checkf(bCalendarReady, TEXT("[Anjiao] GetPhaseWindow before calendar ready — assembly order error (SEQ-BOOT)."));
	return PhaseWindowAt(Clock.SimSeconds);
}

int64 UAnjiaoClockSubsystem::DeadlineOf(int32 DayOffset, int32 Hour, int32 Minute) const
{
	// API-WRL-007：「第 N 日的 H:M」→ 绝对 SimSeconds（调用方存它而不是存倒计时，INV-07）。
	const int32 Day = GetGameDay() + DayOffset;
	int32 H = Hour;
	int32 M = Minute;
	bool bSnapped = false;
	if (H < 0 || H >= AnjiaoTimeRules::GameHoursPerDay)
	{
		H = FMath::Clamp(H, 0, AnjiaoTimeRules::GameHoursPerDay - 1);
		bSnapped = true;
	}
	if (M < 0 || M >= AnjiaoTimeRules::GameMinutesPerHour)
	{
		M = FMath::Clamp(M, 0, AnjiaoTimeRules::GameMinutesPerHour - 1);
		bSnapped = true;
	}
	bLastDeadlineSnapped = bSnapped;
	if (bSnapped)
	{
		// 失败语义：取最近的已定义边界 + 「已吸附」标记，禁止静默（签名冻结 ⇒ 标记走诊断读数）。
		++DeadlineSnapCount;
		UE_LOG(LogTemp, Warning,
			TEXT("[Anjiao] API-WRL-007: hour/minute (%d:%d) outside defined range — snapped to %02d:%02d ")
			TEXT("(marked, not silent)."), Hour, Minute, H, M);
	}
	return AnjiaoTimeRules::SimSecondsAt(Day, H, M);
}

int64 UAnjiaoClockSubsystem::RequestFastForward(int64 TargetSimSeconds)
{
	// API-WRL-008：快进走同一条结算链（ARC-TICK D-6）；前置「只准在暂停模拟渲染的结算界面调用」
	// 由调用方纪律保证（C8+ 休息/扎营入口），本宿主不反向查 UI（UI 零反向调用）。
	if (TargetSimSeconds < Clock.SimSeconds)
	{
		// 倒退请求直接拒绝且零状态改变（GWT-WRL-05）。
		UE_LOG(LogTemp, Warning,
			TEXT("[Anjiao] API-WRL-008: backwards fast-forward rejected (target %lld < now %lld) — no state change."),
			TargetSimSeconds, Clock.SimSeconds);
		return Clock.SimSeconds;
	}
	const int64 Cap = Clock.SimSeconds + AnjiaoTimeRules::FastForwardMaxDays * AnjiaoTimeRules::DayLengthSimSeconds;
	const int64 Effective = FMath::Min(TargetSimSeconds, Cap);
	if (Effective < TargetSimSeconds)
	{
		// 超 512 日上限 → 截断到实际可算到的时刻并返回（ADR-S-0008 D-3 [技术值]），
		// 由 MOD-UI 提示「还需继续休息」；不得部分结算后崩回原时刻。
		UE_LOG(LogTemp, Log,
			TEXT("[Anjiao] API-WRL-008: fast-forward truncated at %lld-day cap (target %lld → %lld)."),
			AnjiaoTimeRules::FastForwardMaxDays, TargetSimSeconds, Effective);
	}
	AdvanceTo(Effective);
	MaybeScanExpiry(); // 与 AdvanceBySimSeconds 同口径：快进收尾也走一次 T2 扫描。
	return Clock.SimSeconds;
}

// ---------------------------------------------------------------- T0 帧内（JOB-CLOCK-ADVANCE）

void UAnjiaoClockSubsystem::Tick(float DeltaTime)
{
	if (!bCalendarReady || bPaused || bTestMode || DeltaTime < 0.0f)
	{
		return; // 暂停 = 停止累加（T0 不跑，ARC-TICK D-3）；测试模式由 AdvanceBySimSeconds 驱动。
	}
	++ClockAdvanceCount; // 每帧一次 T0 触发（GWT-TICK-02 ①：触发次数 = 帧数）。

	// 整数进位保留余数（ADR-S-0008 D-1）：微秒累加 → floor 进位，帧率无关、无 double 时刻字段。
	RemainderMicroseconds += static_cast<int64>(DeltaTime * 1000000.0f);
	const int64 WholeSeconds = RemainderMicroseconds / 1000000;
	RemainderMicroseconds %= 1000000;
	if (WholeSeconds > 0)
	{
		AdvanceTo(Clock.SimSeconds + WholeSeconds);
	}
	MaybeScanExpiry(); // T2 1Hz（每模拟秒一次；不暂停时 1 模拟秒 = 1 实时秒）。
}

TStatId UAnjiaoClockSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UAnjiaoClockSubsystem, STATGROUP_Tickables);
}

bool UAnjiaoClockSubsystem::IsTickable() const
{
	return bCalendarReady && !bPaused && !bTestMode;
}

void UAnjiaoClockSubsystem::AdvanceBySimSeconds(int64 DeltaSimSeconds)
{
	checkf(DeltaSimSeconds >= 0,
		TEXT("[Anjiao] JOB-CLOCK-ADVANCE: negative delta %lld — clock is monotonic (ADR-S-0008 D-1)."),
		DeltaSimSeconds);
	++ClockAdvanceCount; // 一次调用 = 一次 T0 触发（测试逐帧推进的计数口径）。
	AdvanceTo(Clock.SimSeconds + DeltaSimSeconds);
	MaybeScanExpiry();
}

void UAnjiaoClockSubsystem::AdvanceTo(int64 TargetSimSeconds)
{
	// 逐边界补齐（ARC-TICK D-4/D-6）：正常推进与快进同一条链，每补一个边界就跑一次对应结算。
	// 边界集 = 相位边界 ∪ 日结算锚点 ∪ 最近到期时刻 ∪ 压力周期 next-due（C4 MOD-CHR provider）。
	// 压力边界参与排序保证 GWT-ATTR-05：每段内饥饿档恒定 ⇒ 体力恢复倍率恒定 ⇒ 批量补算与逐帧逐项相等。
	// 同一刻相位与日账重合时（首版 06:00）先发相位、后发日账（D-4）；日界 00:00 不发事件。
	// 首末沿事务（设计点③）：整段 AdvanceTo 只发「首档→末档」一条沿，快进睡一觉不产生十条理智事件。
	const bool bPressureBound = PressureProvider.IsBound();
	if (bPressureBound)
	{
		PressureProvider.BeginTransaction();
	}
	// C8 T1 动作节拍（MOD-INP provider）：执行窗口截止参与边界集 ⇒ 快进与逐帧同链解锁（GWT-INP-04/09）。
	const bool bActionBound = ActionProvider.IsBound();
	// C6 到期事务括号（MOD-ITEM 负重档沿：快进只发最终一条，GWT-ITEM-09；到期项仍逐项各发）。
	const bool bExpiryHookBound = ExpiryBeginTransaction.IsSet() && ExpiryFlushEvents.IsSet();
	if (bExpiryHookBound)
	{
		ExpiryBeginTransaction();
	}
	while (Clock.SimSeconds < TargetSimSeconds)
	{
		const int64 NextPhase = NextPhaseBoundaryAfter(Clock.SimSeconds);
		const int64 NextAnchor = NextDailyAnchorAfter(Clock.SimSeconds);
		const int64 NextExpiry = NextExpiryDeadline();
		// 压力 next-due 单调钳制（≥ 当前 SimSeconds）：逾期项不令时钟回退，按零推进结算（同到期项手法）。
		const int64 NextPressure = bPressureBound
			? FMath::Max(PressureProvider.GetNextDue(), Clock.SimSeconds)
			: MAX_int64;
		const int64 NextAction = bActionBound
			? FMath::Max(ActionProvider.GetNextDue(), Clock.SimSeconds)
			: MAX_int64;
		const int64 Next = FMath::Min(FMath::Min(TargetSimSeconds, NextPhase),
			FMath::Min(FMath::Min(NextAnchor, NextExpiry), FMath::Min(NextPressure, NextAction)));
		const bool bPhaseAtNext = (Next == NextPhase);
		const bool bAnchorAtNext = (Next == NextAnchor);
		const bool bExpiryAtNext = (Next == NextExpiry);
		const bool bPressureAtNext = (Next == NextPressure);
		const bool bActionAtNext = (Next == NextAction);

		// ★ 全工程 SimSeconds 的唯一赋值点经 AssignSimSeconds 助手（GWT-WRL-02：赋值点 = 1，MOD-WRL 唯一 writer）。
		AssignSimSeconds(Next);

		if (bPhaseAtNext)
		{
			PublishPhaseEvent(Next); // JOB-CLOCK-ADVANCE → JOB-PHASE-TICK 分发
		}
		if (bAnchorAtNext)
		{
			RunDailyTick(Next); // JOB-DAILY-TICK（S0~S8 同帧完成，I-1）
		}
		if (bExpiryAtNext)
		{
			// 到期边界：可能零推进（逾期项/预算未清），循环继续直到队列清完或到达 Target。
			ScanExpiryQueue(); // JOB-EXPIRY-TICK（单帧预算 64 项，超出下一轮分摊）
		}
		if (bPressureAtNext)
		{
			PressureProvider.SettleTo(Next); // MOD-CHR 压力结算（批量补算，ADR-S-0009 D-1）
		}
		if (bActionAtNext)
		{
			ActionProvider.SettleTo(Next); // MOD-INP T1 到点解锁（一帧至多一次解锁沿，ADR-S-0016 D-5）
		}
	}
	if (bPressureBound)
	{
		PressureProvider.FlushEvents(Clock.SimSeconds);
	}
	if (bExpiryHookBound)
	{
		ExpiryFlushEvents(Clock.SimSeconds);
	}
}

void UAnjiaoClockSubsystem::AssignSimSeconds(int64 NewSimSeconds)
{
	// ★ 全工程 SimSeconds 的唯一赋值点（GWT-WRL-02：赋值点 = 1，MOD-WRL 唯一 writer）。
	// 推进（AdvanceTo）与读档恢复（RestoreFromSave）共用此助手——两条路径一个赋值点。
	Clock.SimSeconds = NewSimSeconds;
}

// ---------------------------------------------------------------- C7 读档恢复（MOD-SAV 经桥调用）

void UAnjiaoClockSubsystem::RestoreFromSave(int64 InSimSeconds, const TArray<FAnjiaoExpiryEntry>& InExpiryQueue)
{
	// SEQ-LOAD L8/L9 的 MOD-WRL 份：逐字恢复，读档不结算（I-8）——不推进时间、不跑日结算、不发 EVT-WRL-*。
	checkf(InSimSeconds >= 0,
		TEXT("[Anjiao] RestoreFromSave: SimSeconds=%lld < 0 (save corrupt; clock starts at 0, ADR-S-0008 D-1)."),
		InSimSeconds);
	AssignSimSeconds(InSimSeconds); // 经唯一赋值点（GWT-WRL-02 仍 = 1）

	// 到期队列整队恢复（按绝对时刻自然到期，无需重算剩余，62 §2.6）。
	ExpiryQueue = InExpiryQueue;
	// 发号器恢复到队列最大 SeqId 之后（不重算、不撞号，D-10 同型）。
	int64 MaxSeq = 0;
	for (const FAnjiaoExpiryEntry& Entry : ExpiryQueue)
	{
		MaxSeq = FMath::Max(MaxSeq, Entry.SeqId);
	}
	NextExpirySeqId = MaxSeq + 1;

	// 扫描锚点重置：读档后首帧按绝对时刻扫描（LastExpiryScanSecond < SimSeconds ⇒ MaybeScanExpiry 触发）。
	LastExpiryScanSecond = InSimSeconds - 1;
	RemainderMicroseconds = 0; // 帧 delta 累加器清零（读档不携带旧帧余数）

	// S0 幂等锚点恢复到「不大于 SimSeconds 的最近日结算锚点」（读档后重叠日账短路，不重扣口粮）。
	// 由 NextDailyAnchorAfter 的反向推算：最近锚点 = 严格 > SimSeconds 的下一锚点 − 一日之长（锚点周期 = 日长）。
	const int64 NextAnchor = NextDailyAnchorAfter(InSimSeconds);
	LastSettledAnchorSimSeconds = NextAnchor - AnjiaoTimeRules::DayLengthSimSeconds;

	UE_LOG(LogTemp, Log,
		TEXT("[Anjiao] Clock restored from save (C7, SEQ-LOAD L8/L9): SimSeconds=%lld expiry=%d nextSeq=%lld ")
		TEXT("lastAnchor=%lld — no settlement, no events (I-8: loading does not advance a day)."),
		InSimSeconds, ExpiryQueue.Num(), NextExpirySeqId, LastSettledAnchorSimSeconds);
}

void UAnjiaoClockSubsystem::DrainPendingSaveRequests(TArray<TPair<FName, int64>>& OutRequests)
{
	// C7：MOD-SAV 取走已投递的存档请求（trigger, key）后清空；写盘归 MOD-SAV（链内零 Flush，I-7）。
	OutRequests = MoveTemp(PendingSaveRequests);
	PendingSaveRequests.Reset();
}

int64 UAnjiaoClockSubsystem::NextExpiryDeadline() const
{
	// 队列未排序也成立：线性取最近截止（C3 队列规模小；排序只在出队扫描时做）。
	int64 Best = MAX_int64;
	for (const FAnjiaoExpiryEntry& Entry : ExpiryQueue)
	{
		if (Entry.DeadlineSimSeconds < Best)
		{
			Best = Entry.DeadlineSimSeconds;
		}
	}
	return Best;
}

int64 UAnjiaoClockSubsystem::NextPhaseBoundaryAfter(int64 T) const
{
	// 相位边界从日历行算（不写死小时）：每日每行一个 StartHour 边界，取严格 > T 的最近者。
	const int32 Day = AnjiaoTimeRules::DayIndexOf(T);
	int64 Best = MAX_int64;
	for (int32 D = Day; D <= Day + 1; ++D)
	{
		for (const FAnjiaoCalendarView::FPhaseRow& Row : Calendar.Phases)
		{
			const int64 B = AnjiaoTimeRules::StartOfDay(D)
				+ static_cast<int64>(Row.StartHour) * AnjiaoTimeRules::SimSecondsPerGameHour;
			if (B > T && B < Best)
			{
				Best = B;
			}
		}
	}
	return Best;
}

int64 UAnjiaoClockSubsystem::NextDailyAnchorAfter(int64 T) const
{
	const int32 Day = AnjiaoTimeRules::DayIndexOf(T);
	int64 A = AnjiaoTimeRules::SimSecondsAt(Day, Calendar.AnchorHour, Calendar.AnchorMinute);
	if (A <= T)
	{
		A = AnjiaoTimeRules::SimSecondsAt(Day + 1, Calendar.AnchorHour, Calendar.AnchorMinute);
	}
	return A;
}

const FAnjiaoCalendarView::FPhaseRow* UAnjiaoClockSubsystem::PhaseRowAt(int64 T) const
{
	const int32 H = AnjiaoTimeRules::HourOfDay(AnjiaoTimeRules::SecOfDay(T));
	for (const FAnjiaoCalendarView::FPhaseRow& Row : Calendar.Phases)
	{
		if (HourInPhase(H, Row))
		{
			return &Row;
		}
	}
	// 启动断言已保证互斥完备 ⇒ 不可达；到达即日历被运行期篡改（零写表路径，GWT-DATA-02）。
	checkf(false, TEXT("[Anjiao] hour %d belongs to no phase row — calendar corrupted (impossible after SEQ-BOOT)."), H);
	return nullptr;
}

FAnjiaoPhaseWindow UAnjiaoClockSubsystem::PhaseWindowAt(int64 T) const
{
	const FAnjiaoCalendarView::FPhaseRow* Row = PhaseRowAt(T);
	const int32 Day = AnjiaoTimeRules::DayIndexOf(T);
	int64 Start = AnjiaoTimeRules::SimSecondsAt(Day, Row->StartHour, 0);
	if (Start > T)
	{
		Start -= AnjiaoTimeRules::DayLengthSimSeconds; // 夜跨日界：当前实例始于昨日（纪元前边缘可为负）。
	}
	FAnjiaoPhaseWindow Window;
	Window.Phase = Row->Phase;
	Window.StartSimSeconds = Start;
	Window.EndSimSeconds = Start
		+ static_cast<int64>(PhaseLengthHours(*Row)) * AnjiaoTimeRules::SimSecondsPerGameHour;
	return Window;
}

// ---------------------------------------------------------------- T4 事件驱动（JOB-PHASE-TICK）

void UAnjiaoClockSubsystem::PublishPhaseEvent(int64 BoundarySimSeconds)
{
	// 发布点唯一：EVT-WRL-002/003 只由 JOB-CLOCK-ADVANCE 发（ARC-TICK D-4 / 31 §3 纪律 2）。
	const FAnjiaoCalendarView::FPhaseRow* Row = PhaseRowAt(BoundarySimSeconds);
	FAnjiaoPhaseChangedEvent Payload;
	Payload.Phase = Row->Phase;
	Payload.BoundarySimSeconds = BoundarySimSeconds;
	Payload.Window = PhaseWindowAt(BoundarySimSeconds);

	FAnjiaoWorldEventRecord Record;
	Record.EventId = FName(Row->Phase == EAnjiaoDayPhase::DAY ? TEXT("EVT-WRL-002") : TEXT("EVT-WRL-003"));
	Record.AtSimSeconds = BoundarySimSeconds;
	Record.Phase = Row->Phase;
	EventLog.Add(Record);

	// JOB-PHASE-TICK：分发给已登记订阅方（C3 尚无其他模块；owning 批次经 OnDawn/OnDusk 订阅）。
	if (Row->Phase == EAnjiaoDayPhase::DAY)
	{
		DawnSubscribers.Broadcast(Payload);
	}
	else
	{
		DuskSubscribers.Broadcast(Payload);
	}

	// JOB-PHASE-TICK 的另一职责：向 MOD-SAV 投递存档请求（↑ 需/11-world 第 6.2.2 节相位切换自动存档）。
	// C7 接缝：本批只记录请求（trigger, key），写盘统一归 C7 的 SEQ-SAVE-WRITE（链外帧边界，I-7）。
	PendingSaveRequests.Add(TPair<FName, int64>(FName(TEXT("PHASE_CHANGE")), BoundarySimSeconds));
}

// ---------------------------------------------------------------- T3 游戏节拍（JOB-DAILY-TICK）

void UAnjiaoClockSubsystem::RunDailyTick(int64 AnchorSimSeconds)
{
	++DailyTickRunCount;

	// S0 幂等守卫：同一 AnchorSimSeconds 至多结算一次；已处理 → 整链跳过并返回（不报错，重放安全）。
	// 幂等键 = 目标 SimSeconds（不是「今天跑过了吗」的布尔位，读档后不可靠；ARC-TICK D-5）。
	if (AnchorSimSeconds <= LastSettledAnchorSimSeconds)
	{
		return;
	}

	UnsettledSteps.Reset();
	const int32 NewDayIndex = AnjiaoTimeRules::DayIndexOf(AnchorSimSeconds);

	// S1 广播「新的一天」并锁定当期日序（日序在日界 00:00 已由派生自动 +1，本步不递增任何东西）。
	FAnjiaoDayAdvancedEvent Payload;
	Payload.NewDayIndex = NewDayIndex;
	Payload.AnchorSimSeconds = AnchorSimSeconds;
	FAnjiaoWorldEventRecord Record;
	Record.EventId = FName(TEXT("EVT-WRL-001"));
	Record.AtSimSeconds = AnchorSimSeconds;
	Record.DayIndex = NewDayIndex;
	Record.AnchorSimSeconds = AnchorSimSeconds;
	EventLog.Add(Record);
	DayAdvancedSubscribers.Broadcast(Payload);
	MaybePublishSeasonChanged(NewDayIndex, AnchorSimSeconds); // EVT-WRL-004 在 EVT-WRL-001 之后（S1）

	// S2~S6、S8：各模块权威入口尚未实装（B3~B12 / C4~C11）→ 按 SEQ §3 注册为桩并显式记「未结算」，
	// 桩不得静默返回成功。S7 🧊冻结（第三十一批 ADR-0030 D-8 / ADR-S-0019）：零副作用、不计未结算。
	// S2 = API-FOOD-DAILY（C9 MOD-FOOD）：日结算 provider 已绑定 → 真结算（腐坏对账补算）；
	// 未绑定 → 仍记桩，不静默返回成功（SEQ §3）。API-MGC-DAILY 归 C10，仍桩。
	if (DailySettleProvider.IsFoodBound())
	{
		DailySettleProvider.FoodDaily(AnchorSimSeconds);
	}
	else
	{
		RunStubStep(TEXT("S2"), TEXT("API-FOOD-DAILY"));
	}
	// S2 MGC 半边 = API-MGC-DAILY（C10 MOD-MGC）：冷却/增益到期对账；未绑定 → 仍记桩。
	if (DailySettleProvider.IsMgcBound())
	{
		DailySettleProvider.MgcDaily(AnchorSimSeconds);
	}
	else
	{
		RunStubStep(TEXT("S2"), TEXT("API-MGC-DAILY"));
	}
	// S3 = API-BLD-DAILY（C9 MOD-BLD）：日结算 provider 已绑定 → 真结算（L2 每日税 + PER_PERIOD_DAY 推进）。
	if (DailySettleProvider.IsBldBound())
	{
		DailySettleProvider.BldDaily(AnchorSimSeconds);
	}
	else
	{
		RunStubStep(TEXT("S3"), TEXT("API-BLD-DAILY"));
	}
	// S4 = API-CHR-DAILY（C4 MOD-CHR）：pressure provider 已绑定 → 真结算（日代谢 + 理智日增封顶清零）；
	// 未绑定（C3 单独运行/无角色）→ 仍记桩，不静默返回成功（SEQ §3）。
	if (PressureProvider.IsBound())
	{
		PressureProvider.DailySettle(AnchorSimSeconds);
	}
	else
	{
		RunStubStep(TEXT("S4"), TEXT("API-CHR-DAILY"));
	}
	// S5 = API-ECO-DAILY（C10 MOD-ECO）：对账补算 + 再生推进 + 枯竭恢复；未绑定 → 仍记桩。
	if (DailySettleProvider.IsEcoBound())
	{
		DailySettleProvider.EcoDaily(AnchorSimSeconds);
	}
	else
	{
		RunStubStep(TEXT("S5"), TEXT("API-ECO-DAILY"));
	}
	// S6 = API-BLD-DAILY-ASSESS（C9 MOD-BLD）：只出 F 档输入面读数（结论归 MOD-ECON，B12）。
	if (DailySettleProvider.IsAssessBound())
	{
		DailySettleProvider.BldAssess(AnchorSimSeconds);
	}
	else
	{
		RunStubStep(TEXT("S6"), TEXT("API-BLD-DAILY-ASSESS"));
	}
	// S7：API-ECON-DAILY 🧊冻结停跑（收税/好感/限购/任务全面取消）——本行零代码零计数，原文留痕。
	RunStubStep(TEXT("S8"), TEXT("API-SAV-DAILY"));

	// S8 的另一半：结算面板汇总只读 → 投递 RequestSave(DAILY_ANCHOR, Anchor)。
	// 写盘不在链内（I-7）：C7 的 SEQ-SAVE-WRITE 在链尾之后的帧边界执行；本批只记录请求。
	PendingSaveRequests.Add(TPair<FName, int64>(FName(TEXT("DAILY_ANCHOR")), AnchorSimSeconds));

	// 幂等键只在整链成功后写入（§3 崩溃路径：链内崩溃 → 不写键 → 下次读档从上一存档点重跑整链）。
	LastSettledAnchorSimSeconds = AnchorSimSeconds;

	UE_LOG(LogTemp, Log,
		TEXT("[Anjiao] SEQ-DAILY-TICK anchor=%lld day=%d: %d stub steps unsettled (S4 settled when pressure provider bound); ")
		TEXT("S7 frozen (zero side effects); save request queued (C7 seam). Stubs never silently succeed (SEQ §3)."),
		AnchorSimSeconds, NewDayIndex, UnsettledSteps.Num());
}

void UAnjiaoClockSubsystem::MaybePublishSeasonChanged(int32 NewDayIndex, int64 AnchorSimSeconds)
{
	if (Calendar.Seasons.Num() == 0)
	{
		// 接缝不静默（GWT-DAILY-06）：季值未回填 ⇒ 季推进不可算，报号而非默认「永远生长季」。
		// （生产路径启动断言已拦缺行；本分支是防御性留痕。）
		UnsettledSteps.Add(TEXT("S1/EVT-WRL-004 seam OPEN-0222 (season length awaits backfill)"));
		UE_LOG(LogTemp, Warning,
			TEXT("[Anjiao] SEQ-DAILY-TICK S1: season rows absent — ⛔OPEN-0222 seam not backfilled, ")
			TEXT("season advance not computed (no default season)."));
		return;
	}
	if (NewDayIndex <= 1)
	{
		return; // 首日无前一日，无季界可跨。
	}
	const EAnjiaoSeason Prev = SeasonAtDay(NewDayIndex - 1);
	const EAnjiaoSeason Now = SeasonAtDay(NewDayIndex);
	if (Prev == Now)
	{
		return; // 仅当日序跨过季边界才发（31 §3）。
	}
	FAnjiaoSeasonChangedEvent Payload;
	Payload.Season = Now;
	Payload.FromDayIndex = NewDayIndex - 1;
	Payload.ToDayIndex = NewDayIndex;
	FAnjiaoWorldEventRecord Record;
	Record.EventId = FName(TEXT("EVT-WRL-004"));
	Record.AtSimSeconds = AnchorSimSeconds;
	Record.DayIndex = NewDayIndex;
	Record.Season = Now;
	EventLog.Add(Record);
	SeasonChangedSubscribers.Broadcast(Payload);
}

void UAnjiaoClockSubsystem::RunStubStep(const TCHAR* StepId, const TCHAR* ApiId)
{
	// SEQ §3：未实装入口注册为桩 + 显式「未结算」计数；Development 下面板可见（诊断读数）。
	UnsettledSteps.Add(FString::Printf(TEXT("%s/%s"), StepId, ApiId));
	UE_LOG(LogTemp, Verbose,
		TEXT("[Anjiao] SEQ-DAILY-TICK %s: %s not implemented (owning batch pending) — unsettled, not silent."),
		StepId, ApiId);
}

EAnjiaoSeason UAnjiaoClockSubsystem::SeasonAtDay(int32 DayIndex) const
{
	// 季 = 由日序查季表（ADR-S-0008 D-2）；两季循环，长度走表（不写死季长）。
	int64 Total = 0;
	for (const FAnjiaoCalendarView::FSeasonRow& Row : Calendar.Seasons)
	{
		Total += Row.LengthDays;
	}
	checkf(Total > 0, TEXT("[Anjiao] season table empty at runtime — impossible after SEQ-BOOT (GWT-WRL-07)."));
	int64 Pos = static_cast<int64>(DayIndex - 1) % Total;
	for (const FAnjiaoCalendarView::FSeasonRow& Row : Calendar.Seasons)
	{
		if (Pos < Row.LengthDays)
		{
			return Row.Season;
		}
		Pos -= Row.LengthDays;
	}
	checkf(false, TEXT("[Anjiao] season lookup fell through — impossible (modulo total)."));
	return EAnjiaoSeason::GROWING;
}

// ---------------------------------------------------------------- T2 1Hz（JOB-EXPIRY-TICK）

int64 UAnjiaoClockSubsystem::EnqueueExpiry(EAnjiaoExpiryCategory Category, int64 DeadlineSimSeconds,
	FName OwnerKind, FName OwnerId)
{
	// 投递方 = 各权威模块（B5/B8/B9/B11/B12）；本宿主只维护容器与发号，不含规则（ARC-TICK §3.1）。
	FAnjiaoExpiryEntry Entry;
	Entry.Category = Category;
	Entry.DeadlineSimSeconds = DeadlineSimSeconds;
	Entry.OwnerKind = OwnerKind;
	Entry.OwnerId = OwnerId;
	Entry.SeqId = NextExpirySeqId++;
	ExpiryQueue.Add(Entry);
	return Entry.SeqId;
}

void UAnjiaoClockSubsystem::RegisterExpiryHandler(EAnjiaoExpiryCategory Category, FAnjiaoExpiryHandler Handler)
{
	checkf(!ExpiryHandlers.Contains(Category),
		TEXT("[Anjiao] expiry category %d already has an authoritative handler — one category one owner ")
		TEXT("(ARC-TICK §3.1); duplicate registration is an assembly error."), static_cast<int32>(Category));
	ExpiryHandlers.Add(Category, Handler);
}

int32 UAnjiaoClockSubsystem::RemoveExpiry(int64 SeqId)
{
	// C6 API-ITEM-018 UnbindExpiry：按 SeqId 移除（不存在返回 0，幂等；不静默丢到期）。
	return ExpiryQueue.RemoveAll([SeqId](const FAnjiaoExpiryEntry& E) { return E.SeqId == SeqId; });
}

void UAnjiaoClockSubsystem::SetExpiryTransactionHooks(TFunction<void()> BeginFn, TFunction<void(int64)> FlushFn)
{
	ExpiryBeginTransaction = MoveTemp(BeginFn);
	ExpiryFlushEvents = MoveTemp(FlushFn);
}

void UAnjiaoClockSubsystem::RegisterPressureTickProvider(FAnjiaoPressureTickProvider Provider)
{
	checkf(!PressureProvider.IsBound(),
		TEXT("[Anjiao] pressure tick provider already registered — one authoritative MOD-CHR host ")
		TEXT("(C4; duplicate registration is an assembly error / second source of truth)."));
	checkf(Provider.IsBound(),
		TEXT("[Anjiao] pressure tick provider must bind GetNextDue (C4 MOD-CHR)."));
	PressureProvider = MoveTemp(Provider);
}

void UAnjiaoClockSubsystem::ClearPressureTickProvider()
{
	PressureProvider = FAnjiaoPressureTickProvider();
}

void UAnjiaoClockSubsystem::RegisterActionTickProvider(FAnjiaoActionTickProvider Provider)
{
	checkf(!ActionProvider.IsBound(),
		TEXT("[Anjiao] action tick provider already registered — one authoritative MOD-INP host ")
		TEXT("(C8; duplicate registration is an assembly error / second source of truth)."));
	checkf(Provider.IsBound(),
		TEXT("[Anjiao] action tick provider must bind GetNextDue (C8 MOD-INP)."));
	ActionProvider = MoveTemp(Provider);
}

void UAnjiaoClockSubsystem::ClearActionTickProvider()
{
	ActionProvider = FAnjiaoActionTickProvider();
}

void UAnjiaoClockSubsystem::RegisterDailySettleProvider(FAnjiaoDailySettleProvider Provider)
{
	// 按函数粒度合并（食物宿主绑 FoodDaily、设施宿主绑 BldDaily/BldAssess，分两次注册）。
	// 同一函数重复绑定即断言（防第二事实源）；不同函数互不覆盖。
	if (Provider.FoodDaily.IsSet())
	{
		checkf(!DailySettleProvider.FoodDaily.IsSet(),
			TEXT("[Anjiao] S2 food daily provider already registered — one authoritative MOD-FOOD host (C9)."));
		DailySettleProvider.FoodDaily = MoveTemp(Provider.FoodDaily);
	}
	if (Provider.MgcDaily.IsSet())
	{
		checkf(!DailySettleProvider.MgcDaily.IsSet(),
			TEXT("[Anjiao] S2 mgc daily provider already registered — one authoritative MOD-MGC host (C10)."));
		DailySettleProvider.MgcDaily = MoveTemp(Provider.MgcDaily);
	}
	if (Provider.EcoDaily.IsSet())
	{
		checkf(!DailySettleProvider.EcoDaily.IsSet(),
			TEXT("[Anjiao] S5 eco daily provider already registered — one authoritative MOD-ECO host (C10)."));
		DailySettleProvider.EcoDaily = MoveTemp(Provider.EcoDaily);
	}
	if (Provider.BldDaily.IsSet())
	{
		checkf(!DailySettleProvider.BldDaily.IsSet(),
			TEXT("[Anjiao] S3 bld daily provider already registered — one authoritative MOD-BLD host (C9)."));
		DailySettleProvider.BldDaily = MoveTemp(Provider.BldDaily);
	}
	if (Provider.BldAssess.IsSet())
	{
		checkf(!DailySettleProvider.BldAssess.IsSet(),
			TEXT("[Anjiao] S6 bld assess provider already registered — one authoritative MOD-BLD host (C9)."));
		DailySettleProvider.BldAssess = MoveTemp(Provider.BldAssess);
	}
}

void UAnjiaoClockSubsystem::ClearDailySettleProvider()
{
	DailySettleProvider = FAnjiaoDailySettleProvider();
}

void UAnjiaoClockSubsystem::MaybeScanExpiry()
{
	// T2 1Hz：每模拟秒扫一次（不暂停时 1 模拟秒 = 1 实时秒）；扫描在日结算链之外（不跨结算边界）。
	if (Clock.SimSeconds > LastExpiryScanSecond)
	{
		ScanExpiryQueue();
	}
}

void UAnjiaoClockSubsystem::ScanExpiryQueue()
{
	// 1Hz 闸：同一模拟秒至多一次扫描（AdvanceTo 内的到期边界扫描与帧尾扫描共用此闸，
	// 保证「单帧预算 64 项」不被同秒双扫击穿）。
	LastExpiryScanSecond = Clock.SimSeconds;

	// 顺序保证：同一 DeadlineSimSeconds 按 SeqId 升序（ARC-TICK D-4 确定性）；
	// 分摊：单帧至多 ExpiryPerFrameBudget 项，同一项每帧至多一次（出队即处理，不重入）。
	ExpiryQueue.Sort([](const FAnjiaoExpiryEntry& A, const FAnjiaoExpiryEntry& B)
	{
		return A.DeadlineSimSeconds != B.DeadlineSimSeconds
			? A.DeadlineSimSeconds < B.DeadlineSimSeconds
			: A.SeqId < B.SeqId;
	});
	int32 Processed = 0;
	while (Processed < ExpiryPerFrameBudget && ExpiryQueue.Num() > 0
		&& ExpiryQueue[0].DeadlineSimSeconds <= Clock.SimSeconds)
	{
		const FAnjiaoExpiryEntry Entry = ExpiryQueue[0];
		ExpiryQueue.RemoveAt(0);
		const FAnjiaoExpiryHandler* Handler = ExpiryHandlers.Find(Entry.Category);
		checkf(Handler != nullptr,
			TEXT("[Anjiao] JOB-EXPIRY-TICK: category %d due (owner '%s'/'%s') but no authoritative handler ")
			TEXT("registered — owning batch not delivered; no silent drop (L3)."),
			static_cast<int32>(Entry.Category), *Entry.OwnerKind.ToString(), *Entry.OwnerId.ToString());
		Handler->Execute(Entry);
		++Processed;
	}
}