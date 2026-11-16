// Anjiao · MOD-WRL 契约访问口（C3 实装 30-CONTRACT/31 CG-TIME 的 API-WRL-001~011；B2 契约）。
// 签名在 AnjiaoCore、实现在 AnjiaoSim（B-1）；装配根唯一绑定（D-7）：
//   进程域 id = "WorldClock"（IAnjiaoClockApi，001~008，宿主 UAnjiaoClockSubsystem）
//   World 域 id = "WorldIndex"（IAnjiaoWorldIndexApi，009~011，宿主 UAnjiaoWorldIndexSubsystem）
// API-WRL-012（GetUnitScale）是静态供给点（模块卡 §4「无宿主」），直调 AnjiaoUnitScaleProvider，
// 不经注册表——它不是实现指针，是编译期常量供给（GWT-TS-06 唯一出口）。
// 宿主拆分照模块卡 §4：时钟进程级（跨 World 不销毁）、空间索引 World 级（探索按 World 分仓）。
// 通用约定（31 §1）：时间只接受/返回 int64 SimSeconds 或其派生；除 008 外零副作用纯函数；
// 调用方不得缓存返回值超过一帧；需要"沿"时订阅 EVT-WRL-*（ARC-TICK D-4）。
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "State/AnjiaoWorldState.h"
#include "AnjiaoWorldApi.generated.h"

UINTERFACE(BlueprintType)
class ANJIAOCORE_API UAnjiaoClockApi : public UInterface
{
	GENERATED_BODY()
};

/**
 * IAnjiaoClockApi — API-WRL-001~008（时间真源与日历派生、绝对截止时刻、快进）。
 * 全部 const 纯函数，除 RequestFastForward（模块卡 §5 明示「API-* 全部 const，除 API-WRL-008」；
 * 31 §2 签名行的 const 是模板笔误——008 非幂等、副作用 = 按序补算，本口按模块卡落非 const）。
 * 线程亲和：游戏线程（ARC-RNG 单点纪律同型）。
 */
class IAnjiaoClockApi
{
	GENERATED_BODY()

public:
	/** API-WRL-001：唯一真源。单调不减；暂停不变；跨 World 不重置。无失败分支。 */
	virtual int64 GetSimSeconds() const = 0;

	/** API-WRL-002：日序（派生，从 1 起）= SimSeconds / 日长 + 1（日长 ↑ INT-GAME-DAY）。 */
	virtual int32 GetGameDay() const = 0;

	/** API-WRL-003：当日钟点读数（呈现用，非判定用；判定一律 001/006/007）。 */
	virtual FAnjiaoGameClockReadout GetClockOfDay() const = 0;

	/** API-WRL-004：当前相位（查 DT_GameCalendar 相位行；缺行启动断言，不回落硬编码默认档）。 */
	virtual EAnjiaoDayPhase GetDayPhase() const = 0;

	/** API-WRL-005：当前季（接缝 ✅已解除〔ADR-0028〕OPEN-0222；季列缺失启动断言，不得默认生长季）。 */
	virtual EAnjiaoSeason GetSeason() const = 0;

	/** API-WRL-006：当前相位的完整起止绝对时刻（窗口长度由表决定，本层不写时长数字）。 */
	virtual FAnjiaoPhaseWindow GetPhaseWindow() const = 0;

	/**
	 * API-WRL-007：「第 N 日的 H:M」→ 绝对 SimSeconds（DayOffset 相对当前日序，0 = 今天）。
	 * 失败语义：锚点小时不在表内 → 取该日内最近的已定义边界并记「已吸附」诊断标记，禁止静默
	 * （签名冻结 ⇒ 标记走时钟子系统的诊断读数，不加 out 参）。
	 */
	virtual int64 DeadlineOf(int32 DayOffset, int32 Hour, int32 Minute) const = 0;

	/**
	 * API-WRL-008：快进（休息/过夜），走同一条结算链（ARC-TICK D-6）。返回实际到达的 SimSeconds。
	 * 前置：只准在暂停模拟渲染的结算界面调用；Target >= 当前（倒退直接拒绝且零状态改变）。
	 * 超 512 日补算上限 → 截断返回（ADR-S-0008 D-3 [技术值]），不得部分结算后崩回原时刻。
	 */
	virtual int64 RequestFastForward(int64 TargetSimSeconds) = 0;
};

UINTERFACE(BlueprintType)
class ANJIAOCORE_API UAnjiaoWorldIndexApi : public UInterface
{
	GENERATED_BODY()
};

/**
 * IAnjiaoWorldIndexApi — API-WRL-009~011（位置 → 难度档 / 区块键 / 占地格键）。
 * 全部 const 纯函数：同一位置必得同一输出，不随玩家等级/时间变化（↑ INT-ZONE-DIFFICULTY）。
 * 占地校验不在本组（归 API-BLD-*，B8；31 §9 末条）。
 */
class IAnjiaoWorldIndexApi
{
	GENERATED_BODY()

public:
	/**
	 * API-WRL-009：位置 → 区域难度档。位置在分区表外 → UNDEFINED（调用方必须显式处理，
	 * 不得默认最低档）；禁止按玩家等级动态升降档。分区几何归 B15 世界生成（本批空表）。
	 */
	virtual EAnjiaoRegionDifficulty GetRegionDifficulty(const FVector& WorldPosition) const = 0;

	/**
	 * API-WRL-010：位置 → 区块键（接缝 ✅已解除〔ADR-0028〕OPEN-0221）。
	 * 边长唯一来源 = CAL-SPACE-CHUNK 行；缺行启动断言报 OPEN-0221；C++ 零边长常量。
	 */
	virtual FAnjiaoChunkKey GetChunkKey(const FVector& WorldPosition) const = 0;

	/** API-WRL-011：位置 → 占地格键。floor 向 −∞（不用截断取整）；格边长取自 API-WRL-012。 */
	virtual FAnjiaoCellKey GetCellKey(const FVector& WorldPosition) const = 0;
};