// Anjiao · MOD-MGC 纯函数集（C10；API-MGC-001/002 + 003/008/014/015 的求值侧）。
// 落点说明（同 AnjiaoStackRules / 23-combat §4 修正注）：模块卡 24 §4 原写「AnjiaoCore 声明 + AnjiaoSim 实现」。
// ANJIAOCORE_API 导出的自由函数必须在导出模块内实现（C4273）；本函数集无状态、零 Sim 依赖，
// 声明与实现同落 AnjiaoCore（契约签名零改动，落点调整记 C10 回执）。
// 纪律：DC/攻击修正各在此一处合成（GWT-MGC-09）；熟练转调 API-CHT-002（AnjiaoStackRules::ProficiencyBonusOf，
//       零第二处实现）；数值一律 ↑ INT-SPELL-DC / INT-HALF-CASTER 或走 DT_MgcCfg 行，零裸数值（GWT-MGC-05）；
//       零随机、零副作用、免构造 World 全覆盖单测；不钳上界（需求层「属性不设硬顶」）。
#pragma once

#include "CoreMinimal.h"

namespace AnjiaoMagicRules
{
	/** 专注豁免骰面数（d20；↑ 需/14-magic §4.3 体质豁免，结构常量非配置行值）。 */
	inline constexpr int32 ConcentrationSaveDieFaces = 20;

	/**
	 * API-MGC-001：SpellSaveDC = 8 + 熟练 + 施法调整值（↑ INT-SPELL-DC / 需/14-magic §4.2）。
	 * 纯静态，不读角色（入参由调用方备齐）；玩家与施法型怪物同一实现；不钳上界。
	 * 入参非法（熟练为负等）→ Development 断言，不回退默认 DC。
	 */
	ANJIAOCORE_API int32 SpellSaveDC(int32 ProficiencyBonus, int32 AbilityMod);

	/** API-MGC-002：SpellAttackBonus = 熟练 + 施法调整值（↑ INT-SPELL-DC）。 */
	ANJIAOCORE_API int32 SpellAttackBonus(int32 ProficiencyBonus, int32 AbilityMod);

	/**
	 * API-MGC-003 求值侧：半施法者逐环上限（↑ INT-HALF-CASTER：减半四舍五入、至少 0、12 级内最高 3 环）。
	 * FullCasterCap = 全施法者同等级该环数量（由调用方从 SLOT-CAP-* 表提供）；
	 * bHalfCaster ⇒ (FullCasterCap + 1) / 2 整型四舍五入；Ring > 3 ⇒ 0（半施法者最高 3 环）。
	 */
	ANJIAOCORE_API int32 HalfCasterRingCap(int32 FullCasterCap, int32 Ring, bool bHalfCaster);

	/**
	 * API-MGC-007 求值侧：记忆容量 = 等级 + 施法调整值 + 4（取整下限，↑ 需/14-magic §4.1）。
	 * 常数 4 与取整口径走 MEMORIZE-* 行（入参 MemorizeBonus / bFloor），本函数不硬编。
	 */
	ANJIAOCORE_API int32 MemorizeCapOf(int32 Level, int32 CastingAbilityMod, int32 MemorizeBonus);

	/**
	 * API-MGC-006 求值侧：单环恢复成本（↑ 需/12-character §3.5.1：每 N 环耗 2×N 饥饿、5×N 秒）。
	 * 系数走 SLOT-RECOVERY-* 行（入参 HungerPerRing / SecondsPerRing），本函数不硬编。
	 */
	ANJIAOCORE_API int32 RecoveryHungerCost(int32 Ring, int32 HungerPerRing);
	ANJIAOCORE_API int64 RecoveryDurationSeconds(int32 Ring, int32 SecondsPerRing);

	/**
	 * SM-CONCENTRATION 求值侧：受击中断阈值判定（✅OPEN-0241 已决：单次 ≥20% MaxHp 即触发，不累计、无窗口）。
	 * 阈值千分比走 CONCENTRATION-* 行（入参 ThresholdPermille = 200）；DC = max(10, 伤害/2)（↑ 需/14-magic §4.3）。
	 */
	ANJIAOCORE_API bool ShouldRollConcentrationSave(int32 DamageAmount, int32 MaxHp, int32 ThresholdPermille);
	ANJIAOCORE_API int32 ConcentrationSaveDC(int32 DamageAmount, int32 DcFloor);
}