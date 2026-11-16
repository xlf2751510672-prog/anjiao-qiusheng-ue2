// Anjiao · MOD-ECON 查询读数与事件载荷（C11；照 60-DATA-MODEL/71 §2.2，全不落盘）。
// 🧊 第三十一批冻结（ADR-S-0019 D-1）：关系读数 TYP-RELATION-READOUT / 袭击读数 TYP-RAID-READOUT /
//   缴费回报 TYP-BILL-OUTCOME / S7 回报 TYP-ECON-DAILY-OUTCOME / 事件 TYP-RELATION-CHANGED /
//   TYP-BILL-GENERATED / TYP-RAID-ROLLED 随阵营机制冻结不切（零代码）。本批只切保留面：
//   TYP-PRICE-QUOTE（报价）/ TYP-TRADE-OUTCOME（交易回报）/ TYP-TRADE-COMPLETED（EVT-ECON-004 载荷）。
// 三条硬纪律：USTRUCT 不含 AActor/TObjectPtr；身份只用 FName 行 ID + int64 实例号；派生量不落盘。
// 金币余额不在本文件（在 RUN-CHR-ATTRIBUTES.GoldBalance，writer MOD-CHR，API-CHR-015）。
#pragma once

#include "CoreMinimal.h"
#include "Data/AnjiaoEconEnums.h"
#include "AnjiaoEconomyState.generated.h"

/**
 * TYP-PRICE-QUOTE（71 §2.2，[契约已定]）。定价报价（三口径同函数 API-ECON-001）。
 * 纯查询临时值，禁止进任何 RUN-*。UnitPrice 逐件单价 / TotalPrice 总价（= UnitPrice × Quantity）。
 * bQuotaExceeded 卖出超限标记——🧊 限购冻结期恒 false（ADR-S-0019 D-1，QUOTA-* 不消费）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoPriceQuote
{
	GENERATED_BODY()

	/** 逐件单价（金币；double 只进求和，ADR-S-0012 D-3）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Economy")
	double UnitPrice = 0.0;

	/** 总价（= UnitPrice × Quantity）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Economy")
	double TotalPrice = 0.0;

	/** 定价口径（BUY/SELL/BLACK_MARKET）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Economy")
	EAnjiaoPriceKind Kind = EAnjiaoPriceKind::BUY;

	/** 商人类别行标签（四类商人；载荷只带身份不带派生倍率）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Economy")
	EAnjiaoMerchantKind MerchantKind = EAnjiaoMerchantKind::REGISTERED;

	/** 卖出超限转黑市标记（🧊 限购冻结期恒 false）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Economy")
	bool bQuotaExceeded = false;
};

/**
 * TYP-TRADE-OUTCOME（71 §2.2，[契约已定]）。交易执行回报（API-ECON-002）。
 * 非幂等副作用回报：改库存（经 ITEM）+ 改金币（经 CHR）+ 发 EVT-ECON-004。
 * bScammed 黑市被骗（经 API-CHT-DIE SAMPLING 域；命中则金币两失，是合法结果非失败）。
 * 失败（金币不足/件数不足/缺行）⇒ bSuccess=false + ReasonRowId，零写入。
 */
USTRUCT(BlueprintType)
struct FAnjiaoTradeOutcome
{
	GENERATED_BODY()

	/** 是否成交（被骗是合法结果，bSuccess=true + bScammed=true）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Economy")
	bool bSuccess = false;

	/** 金币增量（买入负/卖出正；被骗时卖出金币两失 ⇒ 0）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Economy")
	double GoldDelta = 0.0;

	/** 买入新件 / 卖出移除件实例号（经 API-ITEM-001/002）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Economy")
	TArray<int64> InstanceIds;

	/** 黑市被骗标记（经 API-CHT-DIE，INV-01）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Economy")
	bool bScammed = false;

	/** 失败原因行 ID（成功为空；缺行/不足报号不猜值）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Economy")
	FName ReasonRowId;
};

/**
 * TYP-TRADE-COMPLETED（71 §2.2 / 35 §4，EVT-ECON-004 载荷）。交易完成沿。
 * 只带身份 + 绝对时刻 + 事实（金币增量/被骗布尔），不带派生倍率/结算后果。一律不落盘。
 * 快进期间多次交易 ⇒ 逐项各发一条（发布纪律③）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoTradeCompletedEvent
{
	GENERATED_BODY()

	/** 物品行 ID。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Economy")
	FName ItemRowId;

	/** 定价口径。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Economy")
	EAnjiaoPriceKind Kind = EAnjiaoPriceKind::BUY;

	/** 金币增量（事实）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Economy")
	double GoldDelta = 0.0;

	/** 黑市被骗布尔（事实）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Economy")
	bool bScammed = false;

	/** 交易完成绝对模拟秒。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Economy")
	int64 AtSimSeconds = 0;
};