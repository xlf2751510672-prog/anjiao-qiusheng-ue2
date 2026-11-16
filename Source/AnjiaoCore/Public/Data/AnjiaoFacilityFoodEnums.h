// Anjiao · 设施与食物枚举子集（C9 实装 61-enums §2.8 十条；B8 契约）。
// 纪律（L1）：成员名只切符号，语义与数值一律 ↑ 需求层原节；全部派生读数或调用参数，无一落盘。
// 三处消歧（R7）：TYP-FOOD-LAYER（食材三层）≠ 尸体四阶段（B9）≠ TYP-DURA-BAND（装备五档）；
// TYP-CRAFT-TIER（工艺四档）≠ TYP-FACILITY-TIER（科技六档）≠ TYP-MONOTONY-TIER（单调五档）；
// TYP-WEAR-TRIGGER（损耗层 L3 的节拍）≠ TYP-DURA-LAYER（损耗的层）≠ TYP-WEAR-CAUSE（装备侧原因）。
// 记号纪律：一律写「损耗层 L2／L3」，禁止裸写 L1/L2/L3（与升级线 L1~L23 是两套记号）。
#pragma once

#include "CoreMinimal.h"

/** TYP-FOOD-LAYER（3）。层 = f(now, Deadline, span) 派生；不建 NORMAL、不建 TOXIC（剧毒是派生 bool 不占层位）。 */
UENUM(BlueprintType)
enum class EAnjiaoFoodLayer : uint8
{
	FRESH,
	NEAR_EXPIRY,
	ROTTEN
};

/** TYP-RISK-TIER（6）。六档生食风险；饮水风险不是第七成员（独立 RISK-* 行，后果 ⛔OPEN-0233 只掷骰不投递）。 */
UENUM(BlueprintType)
enum class EAnjiaoRiskTier : uint8
{
	SAFE,
	LOW,
	MEDIUM,
	HIGH,
	EXTREME,
	FORBIDDEN_RAW
};

/** TYP-INGEST-SIZE（3）。三档进食动作时长（值归 INGEST-* 行）；撑胀不是成员（派生 bool）。 */
UENUM(BlueprintType)
enum class EAnjiaoIngestSize : uint8
{
	SMALL,
	NORMAL,
	FEAST
};

/** TYP-FLAVOR-TAG（6）。六风味标签只改文案与去腥需求，不改系统（行标签，由 RowId 查得）。 */
UENUM(BlueprintType)
enum class EAnjiaoFlavorTag : uint8
{
	MUTTONY,
	GAMEY,
	HEAVY_CRAFT,
	EARTHY,
	PSYCHOACTIVE,
	RICH
};

/** TYP-PREPROCESS-KIND（7）。七项预处理；「已做」不是实例标志位（处理后产物是另一个行 ID）。 */
UENUM(BlueprintType)
enum class EAnjiaoPreprocessKind : uint8
{
	RINSE,
	PEEL,
	FLUSH,
	DESCALE,
	TENDERIZE,
	BLEED,
	DETANNIN
};

/** TYP-CRAFT-HIGHLIGHT（3）。扫描结果三分划（互斥且完备，本层工程面自决，不承载游戏数值）。 */
UENUM(BlueprintType)
enum class EAnjiaoCraftHighlight : uint8
{
	READY,
	MISSING,
	BLOCKED
};

/** TYP-MONOTONY-TIER（5）。单调五档（系数与下限归 MONOTONY-* 行）；不建 EXEMPT（不计入项由 FLAG 行表达）。 */
UENUM(BlueprintType)
enum class EAnjiaoMonotonyTier : uint8
{
	N1,
	N2,
	N3,
	N4,
	N5_FLOOR
};

/** TYP-TEARDOWN-MODE（3）。拆除/清理残骸/降级；搬迁不是第四成员（拆+建两次调用）。 */
UENUM(BlueprintType)
enum class EAnjiaoTeardownMode : uint8
{
	DEMOLISH,
	CLEAR_RUBBLE,
	DOWNGRADE
};

/**
 * TYP-FACILITY-STATE（4）。派生态机（SM-FACILITY-STATE）：只有 RUBBLE 由落盘事实 IsRubble 直接给，
 * 其余三态现算；判定优先级 RUBBLE ＞ UNDER_CONSTRUCTION ＞ HALTED ＞ OPERATIONAL（写死守卫、不落盘不入表）。
 * 不建 DAMAGED/DISREPAIR/DEACTIVATED（损耗层 L1 已取消，设施没有 HP 条）。
 */
UENUM(BlueprintType)
enum class EAnjiaoFacilityState : uint8
{
	UNDER_CONSTRUCTION,
	OPERATIONAL,
	HALTED,
	RUBBLE
};

/**
 * TYP-WEAR-TRIGGER（4）。损耗层 L3 的推进节拍按维度分行（不是每日一次）：
 * PER_PERIOD_DAY → S3；PER_OUTPUT/PER_USE → 对应入口；PER_SEASON → 订阅 EVT-WRL-004。
 * NextDueSimSeconds 只对 PER_PERIOD_DAY 有效，另三类一律哨兵、不投到期项。
 */
UENUM(BlueprintType)
enum class EAnjiaoWearTrigger : uint8
{
	PER_PERIOD_DAY,
	PER_OUTPUT,
	PER_USE,
	PER_SEASON
};