// Anjiao · MOD-ECON 纯函数集（C11；API-ECON-001 求值体，免构造 World 单测，GWT-ECON-01）。
// C4273 导出约束 ⇒ 声明 + 实现同落 AnjiaoCore（同 AnjiaoStackRules/AnjiaoEcoRules 手法，21/22/23/29 §4 注）。
// 全工程定价公式唯一一处（ADR-S-0018 D-1，GWT-ECON-01 grep = 1）；数值一律入参（查 PRICE-* 行由调用方做），
// 本文件零裸需求层系数（÷25/6 折/÷2/×0.65/8% 等一律经参数传入，GWT-ECON-04）。
// 🧊 好感折扣/限购分支冻结（ADR-S-0019 D-1）：本文件不含好感倍率/限购计数逻辑（中立 ×1.0）。
#pragma once

#include "CoreMinimal.h"
#include "Data/AnjiaoEconEnums.h"

namespace AnjiaoEconRules
{
	/**
	 * API-ECON-001 求值体：三口径同函数（买/卖/黑市）。纯函数、幂等、零副作用。
	 * BaseValueGold = 逐物基准价值（TYP-ITEM-ROW.BaseValueGold，调用方查表传入）。
	 * CharismaMod = 魅力调整值（API-CHR-001/002，调用方传入；只作用买价）。
	 * BuySlopeDenom = 买入斜率分母（↑ INT-PRICE-BUY ÷25，PRICE-* 行）；BuyFloorPermille = 买入下限千分比（6 折=600）。
	 * SellRatioPermille = 卖出折率千分比（÷2=500，PRICE-* 行）；BlackRatioPermille = 黑市折价千分比（×0.65=650）。
	 * 买价 = Base × clamp(1 − Cha/Slope, Floor, 1)（floor 取整到整数金币）；卖价 = Base × SellRatio（floor）；
	 * 黑市卖价 = Base × BlackRatio（floor）。返回逐件单价（double 只进求和）。
	 * 🧊 好感折扣冻结：不乘好感倍率（中立 ×1.0）；限购不参与（bQuotaExceeded 由调用方恒 false）。
	 */
	ANJIAOCORE_API double UnitPriceOf(double BaseValueGold, EAnjiaoPriceKind Kind, int32 CharismaMod,
		int32 BuySlopeDenom, int32 BuyFloorPermille, int32 SellRatioPermille, int32 BlackRatioPermille);

	/**
	 * 黑市被骗判定（API-ECON-002 调用方经 API-CHT-DIE SAMPLING 域掷 d100 后传入自然值）。
	 * ScamChancePermille = 被骗率千分比（8%=80，PRICE-* 行）；RollNatural = d100 自然值（1–100）。
	 * 命中（RollNatural ≤ 阈值，阈值 = ScamChancePermille/10 向上取整到 d100 刻度）⇒ 被骗。
	 * 纯函数：本文件不掷骰（INV-01，骰由调用方经 API-CHT-DIE 产生）。
	 */
	ANJIAOCORE_API bool IsScammed(int32 ScamChancePermille, int32 RollNatural);

	/**
	 * 奇物三倍价判定（API-ECON-001 黑市口径；OPEN-0171 ✅ 奇物只卖不直买、黑市三倍价限量）。
	 * bIsCurio = 是否奇物（调用方按内容行标签判定）；CurioMultPermille = 三倍价千分比（×3=3000，PRICE-* 行）。
	 * 奇物黑市卖价 = Base × CurioMult（floor）；非奇物返回原黑市价。限量额度冻结期不消费（QUOTA-* 冻结）。
	 */
	ANJIAOCORE_API double CurioBlackPriceOf(double BaseValueGold, bool bIsCurio, int32 CurioMultPermille,
		double NormalBlackPrice);
}