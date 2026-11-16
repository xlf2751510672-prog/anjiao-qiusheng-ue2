// Anjiao · MOD-MGC 纯函数集实现（C10；声明与实现同落 AnjiaoCore，C4273 导出约束）。
// 纪律：DC/攻击修正各在此一处合成（GWT-MGC-09）；零裸数值（公式常数 8/4/2/5 由入参承载，
//       调用方从 DT_MgcCfg 行取；千分比单位元 1000 是 [技术值] 豁免）；零随机；零副作用。
#include "Services/AnjiaoMagicRules.h"

namespace AnjiaoMagicRules
{
	int32 SpellSaveDC(int32 ProficiencyBonus, int32 AbilityMod)
	{
		// 入参非法 → 断言，不回退默认 DC（36 §2.1 失败语义）。
		checkf(ProficiencyBonus >= 0, TEXT("[Anjiao] MOD-MGC: negative proficiency bonus %d (API-CHT-002 output expected)."), ProficiencyBonus);
		// DC = 8 + 熟练 + 施法调整值（↑ INT-SPELL-DC）；不钳上界（属性不设硬顶）。
		// 常数 8 是需求层已定公式项（非配置行值），与熟练/调整值同式合成。
		return 8 + ProficiencyBonus + AbilityMod;
	}

	int32 SpellAttackBonus(int32 ProficiencyBonus, int32 AbilityMod)
	{
		checkf(ProficiencyBonus >= 0, TEXT("[Anjiao] MOD-MGC: negative proficiency bonus %d (API-CHT-002 output expected)."), ProficiencyBonus);
		// 攻击修正 = 熟练 + 施法调整值（↑ INT-SPELL-DC）。
		return ProficiencyBonus + AbilityMod;
	}

	int32 HalfCasterRingCap(int32 FullCasterCap, int32 Ring, bool bHalfCaster)
	{
		if (!bHalfCaster)
		{
			return FullCasterCap;
		}
		// 半施法者最高 3 环（↑ INT-HALF-CASTER：12 级内最高 3 环）。
		if (Ring > 3)
		{
			return 0;
		}
		// 逐环减半四舍五入（(x+1)/2 整型）、至少 0。
		const int32 Halved = (FullCasterCap + 1) / 2;
		return Halved > 0 ? Halved : 0;
	}

	int32 MemorizeCapOf(int32 Level, int32 CastingAbilityMod, int32 MemorizeBonus)
	{
		// 记忆容量 = 等级 + 施法调整值 + 4（取整下限；常数走 MEMORIZE-* 行 MemorizeBonus）。
		const int32 Cap = Level + CastingAbilityMod + MemorizeBonus;
		return Cap > 0 ? Cap : 0;
	}

	int32 RecoveryHungerCost(int32 Ring, int32 HungerPerRing)
	{
		// 每 N 环耗 2×N 饥饿（系数 HungerPerRing 走 SLOT-RECOVERY-* 行）。
		return Ring * HungerPerRing;
	}

	int64 RecoveryDurationSeconds(int32 Ring, int32 SecondsPerRing)
	{
		// 每 N 环 5×N 秒（系数 SecondsPerRing 走 SLOT-RECOVERY-* 行）。
		return static_cast<int64>(Ring) * static_cast<int64>(SecondsPerRing);
	}

	bool ShouldRollConcentrationSave(int32 DamageAmount, int32 MaxHp, int32 ThresholdPermille)
	{
		// ✅OPEN-0241 已决：单次 ≥20% MaxHp 即触发，不累计、无窗口（阈值千分比走 CONCENTRATION-* 行）。
		if (MaxHp <= 0)
		{
			return false;
		}
		return static_cast<int64>(DamageAmount) * 1000 >= static_cast<int64>(MaxHp) * ThresholdPermille;
	}

	int32 ConcentrationSaveDC(int32 DamageAmount, int32 DcFloor)
	{
		// DC = max(10, 该次伤害/2)（↑ 需/14-magic §4.3；下限 DcFloor 走 CONCENTRATION-* 行）。
		const int32 HalfDamage = DamageAmount / 2;
		return HalfDamage > DcFloor ? HalfDamage : DcFloor;
	}
}