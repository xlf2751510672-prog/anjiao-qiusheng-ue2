// Anjiao · MOD-DUN 纯函数集实现（C11；API-DUN-002/005/008 求值体）。
// 保险比例四舍五入到整数金币（↑ 需/26-dungeon §6.1 round，OPEN-0203 ✅）；数值一律入参（GWT-DUN-05）。
// 金币变动一律经 API-CHR-015（本文件只算金额，不持金币字段）。
#include "Services/AnjiaoDunRules.h"

namespace AnjiaoDunRules
{
	double FixedPremiumOf(double NormalFixed, double SurchargeFixed, bool bSurchargeActive)
	{
		// 涨价窗口内 300 否则 200（查 INS-LIFE-* 行由调用方传入）。
		return bSurchargeActive ? SurchargeFixed : NormalFixed;
	}

	double RatioPremiumOf(double CarriedBaseValue, int32 RatioPermille)
	{
		// 死亡未带出（基数 ≤0）⇒ 比例部分 0（固定部分入场已收不退）。
		if (CarriedBaseValue <= 0.0 || RatioPermille <= 0)
		{
			return 0.0;
		}
		// round(基数 × 比例千分比 / 1000)：四舍五入到整数金币（FMath::RoundToDouble）。
		return FMath::RoundToDouble(CarriedBaseValue * RatioPermille / 1000.0);
	}

	int32 EquipRatioPermilleOf(int32 InsuredCount, int32 Ratio1, int32 Ratio2)
	{
		// 0 件无装备险；1 件 8%；2 件 15%（件数 >2 由调用方断言，此处守卫钳到 2 件档）。
		if (InsuredCount <= 0)
		{
			return 0;
		}
		if (InsuredCount == 1)
		{
			return Ratio1;
		}
		return Ratio2;
	}

	bool CanExtractOf(bool bActive, bool bHasOpenExit, bool bInCombat)
	{
		// 可撤离 = 远征中 ∧ 存在开放撤离点 ∧ 非战斗态（战斗中不可撤离）。
		return bActive && bHasOpenExit && !bInCombat;
	}

	int32 DeathPenaltyPermilleOf(int32 BasePermille, int32 StepPermille, int32 DeathCount)
	{
		// 惩罚千分比 = 基础 + 步长 × 已死亡次数（首次 20%，每次递增 10%）；钳 [0,1000] 不超扣。
		const int32 Count = FMath::Max(DeathCount, 0);
		const int32 Permille = BasePermille + StepPermille * Count;
		return FMath::Clamp(Permille, 0, 1000);
	}
}