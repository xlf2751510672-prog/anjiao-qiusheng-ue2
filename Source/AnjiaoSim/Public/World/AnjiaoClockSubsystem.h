// Anjiao · UAnjiaoClockSubsystem — MOD-WRL 时钟宿主（C3；模块卡 §4 第一行）。
// 进程级（UGameInstanceSubsystem，ARC-OWNERSHIP D-2 白名单第①件：跨 World 不销毁）。
// 持有：RUN-GAME-CLOCK、RUN-EXPIRY-QUEUE、四个 JOB-*（CLOCK-ADVANCE/PHASE-TICK/DAILY-TICK/
// EXPIRY-TICK，本模块不得新增第五个）、SEQ-DAILY-TICK S0 的幂等锚点。
// 口径：ADR-S-0008（唯一 int64 SimSeconds、日历纯派生、绝对截止时刻、快进同链）；
//       ARC-TICK D-1~D-9（四档、宿主限制、边界唯一检测、先相位后日账）；
//       SEQ-DAILY-TICK（S0~S8 步序权威在 50-SEQ/53，本宿主只是执行体）。
// 纪律：本模块零规则零数值（I-10）、零随机（INV-01）、零 Actor（SpawnActor/Destroy = 0）、
//       链内零 Flush（I-7）、SimSeconds 赋值点全工程 = 1（GWT-WRL-02）。
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "Services/AnjiaoWorldApi.h"
#include "State/AnjiaoWorldState.h"
#include "Data/AnjiaoCalendarRow.h"
#include "AnjiaoClockSubsystem.generated.h"

/** 到期项回调（权威模块注册；JOB-EXPIRY-TICK 只分派不含规则，ARC-TICK §3.1）。 */
DECLARE_DELEGATE_OneParam(FAnjiaoExpiryHandler, const FAnjiaoExpiryEntry&);

/** 四个 EVT-WRL-* 的订阅口（发布点唯一：001 归 JOB-DAILY-TICK，002/003 归 JOB-CLOCK-ADVANCE）。 */
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoDayAdvancedSignature, const FAnjiaoDayAdvancedEvent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoPhaseChangedSignature, const FAnjiaoPhaseChangedEvent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoSeasonChangedSignature, const FAnjiaoSeasonChangedEvent&);

/**
 * FAnjiaoCalendarView — DT_GameCalendar 的启动期只读视图（62 §2.7 四类行的值拷贝）。
 * 普通 C++ 结构（非 USTRUCT）：不进 GC/存档；唯一 writer = 启动期加载（生产）或测试夹具注入口。
 * 生产路径经共享受检加载器（AnjiaoCheckedTableLoad.h）；缺行启动断言报 OPEN 号（GWT-WRL-07）。
 */
struct FAnjiaoCalendarView
{
	struct FPhaseRow
	{
		EAnjiaoDayPhase Phase = EAnjiaoDayPhase::DAY;
		int32 StartHour = 0;
		int32 EndHour = 0;
	};

	struct FSeasonRow
	{
		EAnjiaoSeason Season = EAnjiaoSeason::GROWING;
		int32 LengthDays = 0;
	};

	/** CAL-PHASE-*：恰两行（DAY/NIGHT），互斥且完备（任一时刻恰属其一）。 */
	TArray<FPhaseRow> Phases;

	/** CAL-ANCHOR-DAILY：日结算锚点（↑ 需/21-building 第 3.6.2 节；首版 06:00）。 */
	int32 AnchorHour = -1;
	int32 AnchorMinute = -1;

	/** CAL-SEASON-*：两季各一行（⛔OPEN-0222 值待回填；缺行启动断言，不得默认生长季）。 */
	TArray<FSeasonRow> Seasons;

	/** CAL-SPACE-CHUNK：区块每边格数（⛔OPEN-0221 值待回填；缺行启动断言；C++ 零边长常量）。 */
	int32 CellsPerEdge = 0;
};

/** 事件日志条目（诊断/判据计数用，非玩法状态；GWT-TICK-02 的事件序列断言读它）。 */
struct FAnjiaoWorldEventRecord
{
	FName EventId;                 // EVT-WRL-001~004
	int64 AtSimSeconds = 0;        // 发布时的绝对时刻
	int32 DayIndex = 0;            // 001：新日序
	EAnjiaoDayPhase Phase = EAnjiaoDayPhase::DAY; // 002/003：切换后相位
	int64 AnchorSimSeconds = 0;    // 001：幂等键
	EAnjiaoSeason Season = EAnjiaoSeason::GROWING; // 004：切换后季
};

/**
 * FAnjiaoPressureTickProvider — C4 MOD-CHR 向时钟登记的节拍提供者（MOD-CHR 压力结算；JOB 归 CHR 持有）。
 * 时钟只调这五个函数、不含任何压力规则（I-10：MOD-WRL 零规则零数值）；SimSeconds 唯一赋值点不变。
 * 由 UAnjiaoPressureTickService 在 Initialize 时注册、Deinitialize 时清除（World 级宿主，进程级时钟跨 World）。
 * GetNextDue 回最近压力周期 next-due（无角色 = MAX_int64）；SettleTo 批量补算到绝对时刻；
 * BeginTransaction/FlushEvents 实现「首末沿」事务（设计点③，快进只发一条沿）；DailySettle = S4 日结算。
 */
struct FAnjiaoPressureTickProvider
{
	TFunction<int64()> GetNextDue;
	TFunction<void(int64)> SettleTo;
	TFunction<void()> BeginTransaction;
	TFunction<void(int64)> FlushEvents;
	TFunction<void(int64)> DailySettle;

	bool IsBound() const { return GetNextDue.IsSet(); }
};

/**
 * FAnjiaoActionTickProvider — C8 MOD-INP 向时钟登记的 T1 节拍提供者（JOB-ACTION-TICK 归 INP 持有）。
 * 时钟只调这两个函数、不含任何门控规则（I-10）；SimSeconds 唯一赋值点不变。
 * 由 UAnjiaoActionGateSubsystem 在装配根注册、Deinitialize 清除（World 级宿主，进程级时钟跨 World）。
 * GetNextDue 回执行窗口截止（无进行中动作 = MAX_int64）；SettleTo 到点解锁 + 发沿（一帧至多一次）。
 * 档位 T1 10Hz（ADR-S-0016 D-5）：边界集含动作截止 ⇒ 快进与逐帧同链解锁（GWT-INP-04/09）。
 */
struct FAnjiaoActionTickProvider
{
	TFunction<int64()> GetNextDue;
	TFunction<void(int64)> SettleTo;

	bool IsBound() const { return GetNextDue.IsSet(); }
};

/**
 * FAnjiaoDailySettleProvider — C9 MOD-FOOD/MOD-BLD + C10 MOD-ECO/MOD-MGC 向日链登记的日结算提供者（S2/S3/S5/S6）。
 * 时钟只调这些函数、不含任何食物/设施/生态/法术规则（I-10：MOD-WRL 零规则零数值）；不新增 JOB-*（日链仍是 JOB-DAILY-TICK）。
 * 由 World 级宿主在 LoadXxxConfig 时注册（弱引用捕获）、Deinitialize 清除；进程级时钟跨 World。
 * FoodDaily = S2（API-FOOD-DAILY）；MgcDaily = S2 MGC 半边（API-MGC-DAILY，冷却/增益到期对账）；
 * BldDaily = S3（API-BLD-DAILY）；EcoDaily = S5（API-ECO-DAILY）；BldAssess = S6（API-BLD-DAILY-ASSESS）。
 * 未绑定 = 桩步（RunStubStep 记未结算，不静默返回成功，SEQ §3）。
 */
struct FAnjiaoDailySettleProvider
{
	TFunction<void(int64)> FoodDaily;
	TFunction<void(int64)> MgcDaily;
	TFunction<void(int64)> BldDaily;
	TFunction<void(int64)> EcoDaily;
	TFunction<void(int64)> BldAssess;

	bool IsFoodBound() const { return FoodDaily.IsSet(); }
	bool IsMgcBound() const { return MgcDaily.IsSet(); }
	bool IsBldBound() const { return BldDaily.IsSet(); }
	bool IsEcoBound() const { return EcoDaily.IsSet(); }
	bool IsAssessBound() const { return BldAssess.IsSet(); }
};

UCLASS()
class ANJIAOSIM_API UAnjiaoClockSubsystem : public UGameInstanceSubsystem, public IAnjiaoClockApi, public FTickableGameObject
{
	GENERATED_BODY()

public:
	// ---- 启动（装配根唯一调用点，SEQ-BOOT；二次装载即断言） ----

	/** 生产路径：加载 DT_GameCalendar（第九张表，技术配置表归 C3）→ 建视图 → 四条启动断言。 */
	void LoadCalendar();

	/** 日历只读视图（MOD-WRL 内部：WorldIndex 读 CellsPerEdge；同模块直访，不跨模块）。 */
	const FAnjiaoCalendarView& GetCalendarView() const { return Calendar; }

	// ---- IAnjiaoClockApi（API-WRL-001~008） ----
	virtual int64 GetSimSeconds() const override;
	virtual int32 GetGameDay() const override;
	virtual FAnjiaoGameClockReadout GetClockOfDay() const override;
	virtual EAnjiaoDayPhase GetDayPhase() const override;
	virtual EAnjiaoSeason GetSeason() const override;
	virtual FAnjiaoPhaseWindow GetPhaseWindow() const override;
	virtual int64 DeadlineOf(int32 DayOffset, int32 Hour, int32 Minute) const override;
	virtual int64 RequestFastForward(int64 TargetSimSeconds) override;

	/** [玩测脚手架] 模拟秒只读反射口（R5 全链冒烟经 Python 读权威状态；零规则零写，同 PlaytestReadHp 先例）。 */
	UFUNCTION(BlueprintPure, Category = "Anjiao|Playtest")
	int64 PlaytestReadSimSeconds() const { return Clock.SimSeconds; }

	// ---- T0 帧内推进（JOB-CLOCK-ADVANCE；FTickableGameObject，宿主限制 ARC-TICK D-2） ----
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override;

	/**
	 * 确定性推进入口（测试/快进内部共用）：一次调用 = 一次 JOB-CLOCK-ADVANCE 触发。
	 * 生产 Tick 把整数秒交给它；GWT-TICK-02 用它逐帧推进（触发次数 = 调用次数）。
	 */
	void AdvanceBySimSeconds(int64 DeltaSimSeconds);

	/** 暂停 = 停止累加（T0 不跑，ARC-TICK D-3）。调用方 = C8+ 结算界面（本组无编号 API，接缝）。 */
	void SetPaused(bool bInPaused) { bPaused = bInPaused; }
	bool IsPaused() const { return bPaused; }

	// ---- RUN-EXPIRY-QUEUE（62 §2.6；宿主进程级，唯一 writer MOD-WRL） ----

	/** 投递到期项（权威模块经此入队；SeqId 由本宿主发号，同刻稳定排序）。 */
	int64 EnqueueExpiry(EAnjiaoExpiryCategory Category, int64 DeadlineSimSeconds, FName OwnerKind, FName OwnerId);

	/** 注册类别回调（owning 批次 B5/B8/B9/B11/B12；一类一权威，重复注册即断言）。 */
	void RegisterExpiryHandler(EAnjiaoExpiryCategory Category, FAnjiaoExpiryHandler Handler);

	/** 撤销到期项（C6 API-ITEM-018 UnbindExpiry 用；按 SeqId 移除，不存在返回 0 幂等）。 */
	int32 RemoveExpiry(int64 SeqId);

	/**
	 * 到期事务钩子（C6 MOD-ITEM；同 C4 压力 provider 手法，时钟不含规则 I-10）。
	 * AdvanceTo 入口 Begin、出口 Flush：快进跨多个到期时刻时负重档沿只发最终一条（GWT-ITEM-09），
	 * 到期项本身仍逐项各发一条 EVT-ITEM-004（腐坏是玩家要逐件看见的事实）。未绑定 = C3 行为。
	 */
	void SetExpiryTransactionHooks(TFunction<void()> BeginFn, TFunction<void(int64)> FlushFn);

	// ---- C4 压力节拍提供者（MOD-CHR 经此接入 AdvanceTo 边界集，时钟不含规则 I-10） ----

	/** 注册压力 provider（UAnjiaoPressureTickService 唯一调用；重复注册即断言，防第二事实源）。 */
	void RegisterPressureTickProvider(FAnjiaoPressureTickProvider Provider);
	/** 清除压力 provider（服务 Deinitialize 调用；清除后 AdvanceTo 退回 C3 四边界行为）。 */
	void ClearPressureTickProvider();

	// ---- C8 T1 动作节拍提供者（MOD-INP 经此接入 AdvanceTo 边界集，时钟不含规则 I-10） ----

	/** 注册动作 provider（UAnjiaoActionGateSubsystem 唯一调用；重复注册即断言）。 */
	void RegisterActionTickProvider(FAnjiaoActionTickProvider Provider);
	/** 清除动作 provider（门控 Deinitialize 调用；清除后 AdvanceTo 不含动作边界）。 */
	void ClearActionTickProvider();

	// ---- C9 日结算提供者（MOD-FOOD/MOD-BLD 经此接入 S2/S3/S6，时钟不含规则 I-10；零新 JOB） ----

	/** 注册日结算 provider（食物/设施宿主装配根注册；按函数粒度合并，重复绑定同一函数即断言）。 */
	void RegisterDailySettleProvider(FAnjiaoDailySettleProvider Provider);
	/** 清除日结算 provider（宿主 Deinitialize 调用；清除后对应步退回桩）。 */
	void ClearDailySettleProvider();

	/** 队列只读面（诊断/存档汇总用；C7 存档接线时取整队）。 */
	const TArray<FAnjiaoExpiryEntry>& GetExpiryQueue() const { return ExpiryQueue; }

	// ---- 事件订阅口（发布纪律见 31 §3；订阅方不得用查询做沿检测，GWT-TS-03） ----
	FAnjiaoDayAdvancedSignature& OnDayAdvanced() { return DayAdvancedSubscribers; }
	FAnjiaoPhaseChangedSignature& OnDawn() { return DawnSubscribers; }
	FAnjiaoPhaseChangedSignature& OnDusk() { return DuskSubscribers; }
	FAnjiaoSeasonChangedSignature& OnSeasonChanged() { return SeasonChangedSubscribers; }

	// ---- 诊断读数（非编号 API，不预占号段 L10；判据与 Development 面板用） ----

	/** JOB-CLOCK-ADVANCE 触发计数（GWT-TICK-02 ①）。 */
	int64 GetClockAdvanceCount() const { return ClockAdvanceCount; }
	/** JOB-DAILY-TICK 执行计数（含 S0 短路；GWT-TICK-02 ③）。 */
	int64 GetDailyTickRunCount() const { return DailyTickRunCount; }
	/** 事件日志（GWT-TICK-02 ②③ 的序列与计数断言）。 */
	const TArray<FAnjiaoWorldEventRecord>& GetEventLog() const { return EventLog; }
	/** 上次链的「未结算」桩步清单（SEQ §3：桩不得静默返回成功）。 */
	const TArray<FString>& GetUnsettledDailySteps() const { return UnsettledSteps; }
	/** 存档请求投递队列（S8/相位档 → MOD-SAV；C7 接缝：本批只记录，写盘归 C7）。 */
	const TArray<TPair<FName, int64>>& GetPendingSaveRequests() const { return PendingSaveRequests; }
	/** API-WRL-007 的「已吸附」诊断标记（签名冻结 ⇒ 标记走这里，禁止静默）。 */
	bool WasLastDeadlineSnapped() const { return bLastDeadlineSnapped; }
	int32 GetDeadlineSnapCount() const { return DeadlineSnapCount; }
	/** RUN-GAME-CLOCK 只读面（C7 存档汇总用；SchemaVersion 盖章归 C7）。 */
	const FAnjiaoGameClock& GetGameClock() const { return Clock; }

	// ---- C7 读档恢复口（MOD-SAV 经桥调用；读档不结算 I-8，零 JOB/零事件/零口粮扣减） ----

	/**
	 * 读档恢复时钟与到期队列（SEQ-LOAD L8/L9 的 MOD-WRL 份）：
	 * SimSeconds 逐字恢复（经全工程唯一赋值点助手，GWT-WRL-02 仍 = 1）；到期队列整队恢复（按绝对时刻自然到期）；
	 * 发号器 NextExpirySeqId 恢复到队列最大 SeqId 之后（不重算、不撞号）；扫描锚点重置（读档后首帧按绝对时刻扫描）。
	 * 不推进时间、不跑日结算、不发任何 EVT-WRL-*（读一次档不扣一天口粮，I-8/GWT-LOAD-04）。
	 * S0 幂等锚点 LastSettledAnchorSimSeconds 恢复到「不大于 SimSeconds 的最近锚点」（读档后重叠日账短路）。
	 */
	void RestoreFromSave(int64 InSimSeconds, const TArray<FAnjiaoExpiryEntry>& InExpiryQueue);

	/** 存档请求队列消费口（C7：MOD-SAV 取走已投递请求后清空；写盘归 MOD-SAV，链内零 Flush）。 */
	void DrainPendingSaveRequests(TArray<TPair<FName, int64>>& OutRequests);

#if WITH_DEV_AUTOMATION_TESTS
	/**
	 * 测试夹具注入口（仅测试编译期可见）：直构日历视图，绕过资产加载。
	 * 不是生产路径、不是第二套加载器——生产唯一路径仍是 LoadCalendar（共享受检模板）。
	 * 夹具值标注 [测试值]，不冒充生产口径（⛔ 值仍待内容导入批次）。
	 */
	void InitializeWithCalendarForTest(FAnjiaoCalendarView&& View);

	/** GWT-DAILY-02 重放入口：直投同一锚点（生产路径单调时钟不会二次跨越同一锚点，重放模拟读档）。 */
	void ReplayDailyTickForTest(int64 AnchorSimSeconds) { RunDailyTick(AnchorSimSeconds); }
#endif

private:
	// ---- 边界检测与结算（JOB-CLOCK-ADVANCE 是唯一边界检测者，ARC-TICK D-4） ----

	/** 逐边界补齐到 Target（快进与正常推进同一条链，D-6）；经 AssignSimSeconds 单点助手写时刻。 */
	void AdvanceTo(int64 TargetSimSeconds);
	/**
	 * 全工程 SimSeconds 的唯一赋值点（GWT-WRL-02：赋值点 = 1，MOD-WRL 唯一 writer）。
	 * AdvanceTo（推进）与 RestoreFromSave（读档恢复）都经此助手——两条路径共用一个赋值点，判据仍 = 1。
	 */
	void AssignSimSeconds(int64 NewSimSeconds);
	/** 下一个相位边界（严格 > T；从日历行算，不写死小时）。 */
	int64 NextPhaseBoundaryAfter(int64 T) const;
	/** 下一个日结算锚点（严格 > T；CAL-ANCHOR-DAILY 行换算）。 */
	int64 NextDailyAnchorAfter(int64 T) const;
	/** 队列最近到期时刻（无项 = MAX_int64；到期边界参与 AdvanceTo 排序，GWT-TICK-04 等价）。 */
	int64 NextExpiryDeadline() const;
	/** T 所属相位行（互斥完备 ⇒ 恰一行；查表派生，不硬编码）。 */
	const FAnjiaoCalendarView::FPhaseRow* PhaseRowAt(int64 T) const;
	/** 相位窗口（当前实例的起止绝对时刻；夜跨日界由行时长派生）。 */
	FAnjiaoPhaseWindow PhaseWindowAt(int64 T) const;

	/** JOB-PHASE-TICK（T4 事件驱动）：发 EVT-WRL-002/003 + 分发订阅方 + 投递存档请求。 */
	void PublishPhaseEvent(int64 BoundarySimSeconds);
	/** JOB-DAILY-TICK（T3 游戏节拍）：SEQ-DAILY-TICK S0~S8 执行体（步序权威在 50-SEQ/53）。 */
	void RunDailyTick(int64 AnchorSimSeconds);
	/** S1 的季界检查（EVT-WRL-004 在 EVT-WRL-001 之后；季值缺失报接缝不静默）。 */
	void MaybePublishSeasonChanged(int32 NewDayIndex, int64 AnchorSimSeconds);
	/** 桩步（SEQ §3）：记「未结算」+ 日志，不静默返回成功。 */
	void RunStubStep(const TCHAR* StepId, const TCHAR* ApiId);
	/** 季查表（日序 → 季；两季循环，长度走表）。 */
	EAnjiaoSeason SeasonAtDay(int32 DayIndex) const;

	/** JOB-EXPIRY-TICK（T2 1Hz）：每模拟秒扫一次；同刻按 SeqId 升序、同项每帧至多一次。 */
	void MaybeScanExpiry();
	void ScanExpiryQueue();

	/** 日历视图成型（生产加载与测试注入共用；四条启动断言报 OPEN 号）。 */
	void BuildCalendarView(const TMap<FName, FAnjiaoCalendarRow>& Rows);
	void ValidateCalendarView() const;

	// ---- 状态（RUN-GAME-CLOCK 唯一 writer = 本宿主；派生量不落存储） ----

	/** RUN-GAME-CLOCK（62 §2.1）：整个游戏的时间真相只有这一个字段。 */
	FAnjiaoGameClock Clock;

	/** T0 整数进位的余数（微秒；不是时刻、是帧 delta 的累加器，ADR-S-0008 D-1）。 */
	int64 RemainderMicroseconds = 0;

	/** 日历视图（启动期一次成型）。 */
	FAnjiaoCalendarView Calendar;
	bool bCalendarReady = false;

	/** S0 幂等锚点：上次完成的 AnchorSimSeconds（-1 = 尚未结算；持久化 Y → C7 接线）。 */
	int64 LastSettledAnchorSimSeconds = -1;

	/** RUN-EXPIRY-QUEUE（62 §2.6）：TArray + 按 (Deadline, SeqId) 排序扫描。 */
	TArray<FAnjiaoExpiryEntry> ExpiryQueue;
	int64 NextExpirySeqId = 1;
	TMap<EAnjiaoExpiryCategory, FAnjiaoExpiryHandler> ExpiryHandlers;
	int64 LastExpiryScanSecond = -1;

	/** C4 压力节拍提供者（MOD-CHR 注册；未绑定 = C3 行为，AdvanceTo 不含压力边界）。 */
	FAnjiaoPressureTickProvider PressureProvider;

	/** C8 T1 动作节拍提供者（MOD-INP 注册；未绑定 = C3 行为，AdvanceTo 不含动作边界）。 */
	FAnjiaoActionTickProvider ActionProvider;

	/** C9 日结算提供者（MOD-FOOD/MOD-BLD 注册；未绑定 = 桩步，S2/S3/S6 记未结算）。 */
	FAnjiaoDailySettleProvider DailySettleProvider;

	/** C6 到期事务钩子（MOD-ITEM 注册；未绑定 = C3 行为，AdvanceTo 不包事务）。 */
	TFunction<void()> ExpiryBeginTransaction;
	TFunction<void(int64)> ExpiryFlushEvents;

	/** 订阅方（C3 尚无其他模块；owning 批次经此订阅，不另造事件总线）。 */
	FAnjiaoDayAdvancedSignature DayAdvancedSubscribers;
	FAnjiaoPhaseChangedSignature DawnSubscribers;
	FAnjiaoPhaseChangedSignature DuskSubscribers;
	FAnjiaoSeasonChangedSignature SeasonChangedSubscribers;

	/** 诊断（非玩法状态，不入存档）。 */
	TArray<FAnjiaoWorldEventRecord> EventLog;
	TArray<FString> UnsettledSteps;
	TArray<TPair<FName, int64>> PendingSaveRequests;
	int64 ClockAdvanceCount = 0;
	int64 DailyTickRunCount = 0;
	mutable bool bLastDeadlineSnapped = false;
	mutable int32 DeadlineSnapCount = 0;

	bool bPaused = false;
	bool bTestMode = false;
};