// Anjiao · 战斗与随机枚举子集（C2 实装 61-enums §2.4 的 TYP-DAMAGE-TYPE / TYP-ADVANTAGE；B4 契约）。
// 纪律（L1）：只切成员名，语义一律 ↑ INT-DAMAGE-TYPE / INT-DIE-ROLL，不重列数值。
#pragma once

#include "CoreMinimal.h"

/**
 * TYP-DAMAGE-TYPE（61 §2.4，[契约已定]）。14 成员与需求层 14 类一一对应、顺序即口径。
 * INTERNAL_FAILURE（第 14 类，✅OPEN-0228 已决补入）：只为周期性状态扣血而设；
 * 免疫/抗性/易伤/固定减伤四步对其一律不适用，不可被 API-CHT-004 注入（注入即断言）。
 * 禁止：第 15 种类型；FName/FString 传伤害类型（GWT-CHT-08）；NONE 成员。
 */
UENUM(BlueprintType)
enum class EAnjiaoDamageType : uint8
{
	BLUNT,
	PIERCE,
	SLASH,
	FIRE,
	COLD,
	LIGHTNING,
	ACID,
	POISON,
	FORCE,
	PSYCHIC,
	RADIANT,
	NECROTIC,
	THUNDER,
	INTERNAL_FAILURE
};

/**
 * TYP-ADVANTAGE（61 §2.4，[契约已定]）。三值互斥完备，同时存在按抵消处理（结果 NONE）。
 * 双骰取高/取低全工程仅 API-CHT-DIE 一处实现（INV-01）；禁止第四值、禁止消费方自掷两次再挑。
 * 持久化 N（结算链内瞬时存在）。
 */
UENUM(BlueprintType)
enum class EAnjiaoAdvantage : uint8
{
	NONE,
	ADVANTAGE,
	DISADVANTAGE
};

// ============================================================ C5 补全（61 §2.4 其余八组）

/**
 * TYP-RNG-DOMAIN（61 §2.4，[契约已定]）。五域逐一覆盖 INT-DIE-ROLL 用途分类；
 * 序数即 StreamSeed 派生输入（ARC-RNG 1.2：用序数不用 FName 哈希，跨会话稳定）。
 * 持久化 Y（RUN-RNG-STREAMS.DrawsUsed 的键）；新增域 = 存档迁移补 DrawsUsed=0（INV-07）。
 * 禁止：域名字符串 / int32 裸下标代替本枚举。
 */
UENUM(BlueprintType)
enum class EAnjiaoRngDomain : uint8
{
	COMBAT,
	LOOT,
	SPAWN,
	GENERATION,
	SAMPLING
};

/**
 * TYP-ADVANTAGE-SOURCE（61 §2.4，[契约已定]）。需求层已定来源逐个挂上游：
 * STAND_SHORT（站定不足，INT-STAND-STILL，判定归 B10 ⛔OPEN-0024）/ VIGOR_ZERO（体力归零，API-CHR-007 位）/
 * COVER（掩护，需/13-combat 2.3.6）/ SPELL_EFFECT（法术优劣势，需/14-magic）。
 * 解释与叠加用途，不携带倍率；极性由 API-CHT-006 按 ↑ 需求层组装（STAND_SHORT/VIGOR_ZERO 恒劣势位）。
 * 持久化 N；成员增加须先在需求层找到来源（L3）。
 */
UENUM(BlueprintType)
enum class EAnjiaoAdvantageSource : uint8
{
	STAND_SHORT,
	VIGOR_ZERO,
	COVER,
	SPELL_EFFECT
};

/**
 * TYP-MITIGATION-KIND（61 §2.4，[契约已定]）。四类；档位不进枚举（25/50/75/100 是 DT_CombatCfg 表列取值）。
 * FLAT_REDUCE 首版无人注入（OPEN-0226 ✅ 首版空集）：成员保留因管线有这一步，空集是"无来源"的忠实表达。
 * 持久化 Y（随 TYP-MITIGATION-ENTRY）。
 */
UENUM(BlueprintType)
enum class EAnjiaoMitigationKind : uint8
{
	RESIST,
	IMMUNE,
	VULNER,
	FLAT_REDUCE
};

/**
 * TYP-MITIGATION-CHANNEL（61 §2.4，[契约已定]）。三渠道（需/13-combat 3.4.3）；
 * CLASS_FEATURE = "非装备非法术"唯一例外（野蛮人狂暴一系）。
 * 禁止：FOOD / RACE 成为成员（食物不给抗性也不给易伤，OPEN-0115 作废口径）。
 * "装备最多 2 种类型抗性 / 不得堆全类型 50%+" 平衡红线的校验 owner 在 B8，本枚举不含校验逻辑。
 */
UENUM(BlueprintType)
enum class EAnjiaoMitigationChannel : uint8
{
	EQUIP,
	SPELL,
	CLASS_FEATURE
};

/**
 * TYP-DAMAGE-SOURCE-KIND（61 §2.4，[契约已定]）。解释用分类 [技术值]（ADR-S-0010 D-7）：
 * 战报/飘字需要知道"这滴血谁扣的"；不携带规则、禁止用它区分能不能减免（减免只看抗性集合）。
 * PRESSURE 不是伤害类型（对应档 = TYP-DAMAGE-TYPE.INTERNAL_FAILURE，OPEN-0228 ✅）。持久化 N。
 */
UENUM(BlueprintType)
enum class EAnjiaoDamageSourceKind : uint8
{
	WEAPON,
	SPELL,
	ENVIRONMENT,
	PRESSURE
};

/**
 * TYP-STACK-KIND（61 §2.4，[契约已定]）。两类（FORM-STACK-01 第③条）：
 * ADDITIVE 池内取最高 / RATIO 千分比定点连乘。禁止第三种合算方式；池名用 FName 不建枚举。
 */
UENUM(BlueprintType)
enum class EAnjiaoStackKind : uint8
{
	ADDITIVE,
	RATIO
};

/**
 * TYP-DAMAGE-RESULT-KIND（61 §2.4，[契约已定]）。结算结果分类 [技术值]，供事件与面板解释。
 * 禁止加 MISS：失手在 API-CHT-006 命中判定已终止，不进管线。持久化 N。
 */
UENUM(BlueprintType)
enum class EAnjiaoDamageResultKind : uint8
{
	DAMAGED,
	IMMUNED,
	MITIGATED_TO_ZERO
};

/**
 * TYP-HP-CROSS-DIRECTION（61 §2.4，[契约已定]）。只给沿，不给死亡结论
 * （归零即死是需/11-world 6.1 世界层规则，由消费方判定，B13 流程）。
 * 禁止 DOWNED/DEAD 成员。持久化 N。
 */
UENUM(BlueprintType)
enum class EAnjiaoHpCrossDirection : uint8
{
	TO_ZERO,
	FROM_ZERO
};