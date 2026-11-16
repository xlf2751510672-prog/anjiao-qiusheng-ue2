// Anjiao · MOD-ECON 纯函数集实现（C11；API-ECON-001 求值体）。
// 全工程定价公式唯一一处（ADR-S-0018 D-1，GWT-ECON-01）；数值一律入参（GWT-ECON-04 零裸系数）。
// 取整口径：单价 floor 到整数金币（买/卖/黑市同口径）；比率千分比定点（ADR-S-0012 D-3）。
#include "Services/AnjiaoEconRules.h"

namespace AnjiaoEconRules
{
	double UnitPriceOf(double BaseValueGold, EAnjiaoPriceKind Kind, int32 CharismaMod,
		int32 BuySlopeDenom, int32 BuyFloorPermille, int32 SellRatioPermille, int32 BlackRatioPermille)
	{
		// 基准价值非负（缺行/非法由调用方断言；本函数守卫零值）。
		if (BaseValueGold <= 0.0)
		{
			return 0.0;
		}

		switch (Kind)
		{
		case EAnjiaoPriceKind::BUY:
		{
			// 买价 = Base × (1 − 魅力调整值/斜率分母)，下限 BuyFloorPermille（魅力再高不再更便宜）。
			// 斜率分母 ≤0 守卫（缺行由调用方断言；此处不除零）。
			int32 RatioPermille = 1000;
			if (BuySlopeDenom > 0)
			{
				// (1 − Cha/Slope) 千分比 = 1000 − Cha×1000/Slope（floor）。
				RatioPermille = 1000 - (CharismaMod * 1000) / BuySlopeDenom;
			}
			// 下限钳制（6 折=600）；上限 1000（魅力负调整值不涨价，clamp 到原价）。
			RatioPermille = FMath::Clamp(RatioPermille, BuyFloorPermille, 1000);
			return FMath::FloorToDouble(BaseValueGold * RatioPermille / 1000.0);
		}
		case EAnjiaoPriceKind::SELL:
			// 卖价 = Base × 卖出折率（÷2=500）；floor。
			return FMath::FloorToDouble(BaseValueGold * SellRatioPermille / 1000.0);
		case EAnjiaoPriceKind::BLACK_MARKET:
			// 黑市卖价 = Base × 黑市折价（×0.65=650）；floor；不受好感约束（冻结期中立）。
			return FMath::FloorToDouble(BaseValueGold * BlackRatioPermille / 1000.0);
		default:
			return 0.0;
		}
	}

	bool IsScammed(int32 ScamChancePermille, int32 RollNatural)
	{
		// 被骗率千分比 → d100 阈值（8%=80‰ → 8/100；向上取整到 d100 刻度，(Permille+9)/10）。
		// 阈值 ≤0 ⇒ 永不骗；≥100 ⇒ 必骗。RollNatural ∈ [1,100]（API-CHT-DIE d100）。
		if (ScamChancePermille <= 0)
		{
			return false;
		}
		const int32 Threshold = (ScamChancePermille + 9) / 10;
		if (Threshold >= 100)
		{
			return true;
		}
		return RollNatural <= Threshold;
	}

	double CurioBlackPriceOf(double BaseValueGold, bool bIsCurio, int32 CurioMultPermille,
		double NormalBlackPrice)
	{
		// 奇物黑市三倍价（OPEN-0171 ✅）；非奇物返回原黑市价。限量额度冻结期不消费。
		if (!bIsCurio || BaseValueGold <= 0.0)
		{
			return NormalBlackPrice;
		}
		return FMath::FloorToDouble(BaseValueGold * CurioMultPermille / 1000.0);
	}
}