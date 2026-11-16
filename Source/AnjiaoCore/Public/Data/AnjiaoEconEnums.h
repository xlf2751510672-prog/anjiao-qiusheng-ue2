// Anjiao · MOD-ECON 枚举（C11；61 §2.12 保留面两条，照 30-CONTRACT/35 / 60-DATA-MODEL/71 §2.3）。
// 🧊 第三十一批冻结（ADR-S-0019 D-1）：TYP-RAID-TIER 随袭击冻结不切（零代码）；好感档/F 档不建枚举
//（int32 序号事实，ADR-S-0018 D-8）。本批只切定价/交易保留面所需两条。
// 持久化 N（口径/商人类型是调用参数与行标签，由 RowId/入参承载，不进 RUN-*）。
#pragma once

#include "CoreMinimal.h"
#include "AnjiaoEconEnums.generated.h"

/**
 * TYP-PRICE-KIND（61 §2.12，[契约已定]）。三口径同函数（API-ECON-001，ADR-S-0018 D-1）。
 * BUY/SELL 走正规渠道折率；BLACK_MARKET 走黑市折价（不受好感约束，好感冻结期中立 ×1.0）。
 */
UENUM(BlueprintType)
enum class EAnjiaoPriceKind : uint8
{
	BUY,
	SELL,
	BLACK_MARKET
};

/**
 * TYP-MERCHANT-KIND（61 §2.12，[契约已定]）。四类商人（↑ 需/25-economy §4）。
 * REGISTERED 注册行商 / SETTLEMENT 阵营聚落交易点（冻结期中立买卖）/ BLACK_MARKET 黑市 / RESTAURANT 餐馆代加工。
 * 卖价适用范围按「仅注册商人」保守（⛔OPEN-0032）；餐馆溢价 ⛔OPEN-0052 待立项（PREMIUM-* 空列）。
 */
UENUM(BlueprintType)
enum class EAnjiaoMerchantKind : uint8
{
	REGISTERED,
	SETTLEMENT,
	BLACK_MARKET,
	RESTAURANT
};