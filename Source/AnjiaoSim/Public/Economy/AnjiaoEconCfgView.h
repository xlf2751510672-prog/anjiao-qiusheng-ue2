// Anjiao · DT_EconCfg 启动期只读视图（C11；同 C10 AnjiaoMgcCfgView 手法）。
// 普通 C++ 结构（非 USTRUCT）：不进 GC/存档；唯一 writer = 启动期加载（生产）或测试夹具注入口。
// 生产路径经共享受检加载器 → BuildEconConfigView 成型；缺行触发式断言报 OPEN 号（GWT-ECON-10）。
// 行 ID 常量集 [技术值]（命名约定，非规则数值）：行值仍 ⛔OPEN-0008 由内容批次落表。
// 🧊 冻结组（BILL/RELATION/RAID/QUOTA/QUEST/SCALE）不消费、不建常量（ADR-S-0019 D-1，零代码）。
#pragma once

#include "CoreMinimal.h"
#include "Algo/Sort.h"
#include "Data/AnjiaoEconCfgRow.h"

/** ECON-* 行 ID 常量（结构锚点；改名即断链）。行组域标签见 Subject 列。 */
namespace AnjiaoEconCfgIds
{
	// 行组域标签（Subject 列取值；保留面 FACTION/PRICE）。
	inline const FName SubjectFaction = FName(TEXT("FACTION"));
	inline const FName SubjectPrice = FName(TEXT("PRICE"));

	// PRICE-* 子标签（Band 列；定价保留面六参数）。
	inline const FName PriceBuySlope = FName(TEXT("BUY-SLOPE"));       // 买入斜率分母（÷25，Numer=25 Denum=1）
	inline const FName PriceBuyFloor = FName(TEXT("BUY-FLOOR"));       // 买入下限千分比（6 折=600）
	inline const FName PriceSellRatio = FName(TEXT("SELL-RATIO"));     // 卖出折率千分比（÷2=500）
	inline const FName PriceBlackRatio = FName(TEXT("BLACK-RATIO"));   // 黑市折价千分比（×0.65=650）
	inline const FName PriceBlackScam = FName(TEXT("BLACK-SCAM"));     // 黑市被骗率千分比（8%=80）
	inline const FName PriceCurioMult = FName(TEXT("CURIO-MULT"));     // 奇物三倍价千分比（×3=3000）

	// PRICE-* 行 ID（ECON-PRICE-<子标签>）。
	inline const FName RowBuySlope = FName(TEXT("ECON-PRICE-BUY-SLOPE"));
	inline const FName RowBuyFloor = FName(TEXT("ECON-PRICE-BUY-FLOOR"));
	inline const FName RowSellRatio = FName(TEXT("ECON-PRICE-SELL-RATIO"));
	inline const FName RowBlackRatio = FName(TEXT("ECON-PRICE-BLACK-RATIO"));
	inline const FName RowBlackScam = FName(TEXT("ECON-PRICE-BLACK-SCAM"));
	inline const FName RowCurioMult = FName(TEXT("ECON-PRICE-CURIO-MULT"));

	// 两阵营行 ID（需求层 11-world §1.5.1 已定名：北方灰穗联盟 / 南方炉岭商盟；音译键名同 C7 迁移）。
	inline const FName FactionHuisui = FName(TEXT("FACTION-HUISUI"));
	inline const FName FactionLuling = FName(TEXT("FACTION-LULING"));

	// 交易失败原因行 ID（ReasonRowId；DT_EconCfg 不承载理由文案，行 ID 承载）。
	inline const FName TradeReasonInsufficientGold = FName(TEXT("ECON-TRADE-REASON-INSUFFICIENT-GOLD"));
	inline const FName TradeReasonInsufficientItems = FName(TEXT("ECON-TRADE-REASON-INSUFFICIENT-ITEMS"));
	inline const FName TradeReasonInvalidKind = FName(TEXT("ECON-TRADE-REASON-INVALID-KIND"));
	inline const FName TradeReasonCurioNoDirectBuy = FName(TEXT("ECON-TRADE-REASON-CURIO-NO-DIRECT-BUY"));

	// 奇物标签（内容行 Tags 判定；需求库 gen_tables 奇物 tags=['奇物','T4']）。
	inline const FName CurioTag = FName(TEXT("奇物"));
}

/**
 * FAnjiaoEconCfgView — DT_EconCfg 值拷贝视图。Rows 全量；FindRow 缺行返回 nullptr。
 * bReady = 已成型；调用方 checkf 报 OPEN 号 + 捕获态守卫。
 */
struct FAnjiaoEconCfgView
{
	TMap<FName, FAnjiaoEconCfgRow> Rows;
	bool bReady = false;

	const FAnjiaoEconCfgRow* FindRow(FName RowId) const
	{
		return Rows.Find(RowId);
	}

	/** 按 Subject 域取行组（FACTION/PRICE）。 */
	TArray<const FAnjiaoEconCfgRow*> RowsWithSubject(FName Subject) const
	{
		TArray<const FAnjiaoEconCfgRow*> Out;
		for (const TPair<FName, FAnjiaoEconCfgRow>& P : Rows)
		{
			if (P.Value.Subject == Subject)
			{
				Out.Add(&P.Value);
			}
		}
		// 指针数组用 Algo::Sort（C5 教训）。
		Algo::Sort(Out, [](const FAnjiaoEconCfgRow* A, const FAnjiaoEconCfgRow* B)
		{
			return A->Id.LexicalLess(B->Id);
		});
		return Out;
	}

	/** 按 Subject + Band 取单行（PRICE-BUY-SLOPE 等）。 */
	const FAnjiaoEconCfgRow* FindSubjectBand(FName Subject, FName Band) const
	{
		for (const TPair<FName, FAnjiaoEconCfgRow>& P : Rows)
		{
			if (P.Value.Subject == Subject && P.Value.Band == Band)
			{
				return &P.Value;
			}
		}
		return nullptr;
	}
};

/** 行组成型（生产加载与测试注入共用）：值拷贝 + 启动断言。跨模块测试调用须导出（C7 教训）。 */
ANJIAOSIM_API void BuildEconConfigView(const TMap<FName, FAnjiaoEconCfgRow>& Rows, FAnjiaoEconCfgView& OutView);