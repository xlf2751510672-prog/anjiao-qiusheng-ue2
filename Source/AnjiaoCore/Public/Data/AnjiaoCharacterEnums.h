// Anjiao · 角色与三压力枚举子集（C4 实装 61-enums §2.2 / §2.3；MOD-CHR 契约）。
// 纪律（L1）：只切成员名，语义/阈值/数值一律 ↑ INT-ATTR-MOD / INT-HUNGER / INT-VIGOR /
// INT-SANITY / INT-SANITY-POOL / INT-RING-TIER / INT-CARRY-VOLUME，不重列、不填 ⛔ 值。
// 全库禁设 UNKNOWN 档（61 §2.2）；档位/速率/封锁档枚举本身零持久化（派生量，ADR-S-0009 D-2）。
#pragma once

#include "CoreMinimal.h"

/**
 * TYP-ABILITY（61 §2.2，[契约已定]）。六大属性，恰 6 成员、无 NONE。
 * 调整值公式与值域 ↑ INT-ATTR-MOD（floor((值−10)/2)，1–30，不设硬顶）。
 */
UENUM(BlueprintType)
enum class EAnjiaoAbility : uint8
{
	STR,
	DEX,
	CON,
	INT,
	WIS,
	CHA
};

/** TYP-PRESSURE-ID（61 §2.2）。三大次生属性，恰 3 成员、无 NONE。 */
UENUM(BlueprintType)
enum class EAnjiaoPressureId : uint8
{
	HUNGER,
	VIGOR,
	SANITY
};

/**
 * TYP-PRESSURE-BAND（61 §2.2，[已定] OPEN-0220 ✅）。饥饿 6 / 体力 2 / 理智 5，共 13 成员。
 * 区间开闭与效果一律 ↑ INT-HUNGER / INT-VIGOR / INT-SANITY；理智无归零档（0 落 SANITY_BROKEN）。
 * 本枚举是派生读数的值域，禁持久化（GWT-ATTR-09）。
 */
UENUM(BlueprintType)
enum class EAnjiaoPressureBand : uint8
{
	HUNGER_SATED,
	HUNGER_STABLE,
	HUNGER_LOW,
	HUNGER_VERY_LOW,
	HUNGER_CRITICAL,
	HUNGER_EMPTY,
	VIGOR_READY,
	VIGOR_EXHAUSTED,
	SANITY_STABLE,
	SANITY_STRAINED,
	SANITY_UNNERVED,
	SANITY_FRAGILE,
	SANITY_BROKEN
};

/** TYP-SANITY-POOL（61 §2.2）。理智四来源池；池内取绝对值最高、池间相加（↑ INT-SANITY-POOL）。 */
UENUM(BlueprintType)
enum class EAnjiaoSanityPool : uint8
{
	ENVIRONMENT,
	COMBAT,
	EVENT,
	PHYSIOLOGICAL
};

/**
 * TYP-CONTRIBUTION-MODE（61 §2.2，[技术值] ADR-S-0009 D-3）。
 * INSTANT=一次性入账后即移除清单项；SUSTAINED=常驻池内参与取最高，直到撤销/到期。
 * 本枚举只定「表示」，不定任何池值/周期（⛔OPEN-0008）。
 */
UENUM(BlueprintType)
enum class EAnjiaoContributionMode : uint8
{
	INSTANT,
	SUSTAINED
};

/** TYP-REST-KIND（61 §2.2）。休息两种；长休代谢倍率 ↑ INT-HUNGER，不在此写值。 */
UENUM(BlueprintType)
enum class EAnjiaoRestKind : uint8
{
	SHORT,
	LONG
};

/** TYP-RING-BLOCK-TIER（61 §2.3，[已定]）。法术位恢复封锁三档；偏高/偏低划分 ↑ INT-RING-TIER。 */
UENUM(BlueprintType)
enum class EAnjiaoRingBlockTier : uint8
{
	NONE,
	HIGH_ONLY,
	ALL
};

/** TYP-REGEN-RATE-TIER（61 §2.3，[已定]）。体力恢复速率四档；倍率数值 ↑ INT-VIGOR / DT_PressureCfg。 */
UENUM(BlueprintType)
enum class EAnjiaoRegenRateTier : uint8
{
	DOUBLED,
	NORMAL,
	HALVED,
	STOPPED
};

/** TYP-VOLUME-TRACK（61 §2.3，[已定] OPEN-0005 二版）。首版体积轨唯一成员 NOT_IMPLEMENTED。 */
UENUM(BlueprintType)
enum class EAnjiaoVolumeTrack : uint8
{
	NOT_IMPLEMENTED
};

/**
 * TYP-CFG-KIND（61 §2.3，[契约已定]）。DT_PressureCfg 行种类六类。
 * 列语义见 62 §2.11；本枚举只定种类，行值 ⛔OPEN-0008。
 */
UENUM(BlueprintType)
enum class EAnjiaoCfgKind : uint8
{
	BAND_EDGE,
	PERIOD,
	RATE,
	MULT,
	FLAG,
	CAP
};

/**
 * TYP-ROUNDING-MODE（61 §2.3，[已定] OPEN-0223 ✅ ADR-0028 第3条）。
 * FLOOR / CEIL / ACCUMULATE（定点分子累加）。空值 → 启动断言报 OPEN-0223（GWT-ATTR-08）。
 */
UENUM(BlueprintType)
enum class EAnjiaoRoundingMode : uint8
{
	FLOOR,
	CEIL,
	ACCUMULATE
};