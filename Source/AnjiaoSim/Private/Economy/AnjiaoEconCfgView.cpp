// Anjiao · DT_EconCfg 视图成型（C11；生产加载与测试注入共用同一条断言路径）。
// 启动断言：PRICE-* 定价六行完备（缺行即断言报 OPEN-0008，GWT-ECON-10，禁回退默认值）。
// 🧊 冻结组（BILL/RELATION/RAID/QUOTA/QUEST/SCALE）不消费、不断言（ADR-S-0019 D-1，零代码）。
#include "Economy/AnjiaoEconCfgView.h"

void BuildEconConfigView(const TMap<FName, FAnjiaoEconCfgRow>& Rows, FAnjiaoEconCfgView& OutView)
{
	OutView.Rows = Rows; // 值拷贝（表对象不出函数，ARC-DATAPIPELINE）

	// 启动断言：定价保留面六行必须完备（BUY-SLOPE/BUY-FLOOR/SELL-RATIO/BLACK-RATIO/BLACK-SCAM/CURIO-MULT）。
	const bool bHasBuySlope = OutView.FindRow(AnjiaoEconCfgIds::RowBuySlope) != nullptr;
	const bool bHasBuyFloor = OutView.FindRow(AnjiaoEconCfgIds::RowBuyFloor) != nullptr;
	const bool bHasSellRatio = OutView.FindRow(AnjiaoEconCfgIds::RowSellRatio) != nullptr;
	const bool bHasBlackRatio = OutView.FindRow(AnjiaoEconCfgIds::RowBlackRatio) != nullptr;
	const bool bHasBlackScam = OutView.FindRow(AnjiaoEconCfgIds::RowBlackScam) != nullptr;
	const bool bHasCurioMult = OutView.FindRow(AnjiaoEconCfgIds::RowCurioMult) != nullptr;
	checkf(bHasBuySlope && bHasBuyFloor && bHasSellRatio && bHasBlackRatio && bHasBlackScam && bHasCurioMult,
		TEXT("[Anjiao] DT_EconCfg: PRICE-* rows incomplete (need BUY-SLOPE/BUY-FLOOR/SELL-RATIO/BLACK-RATIO/BLACK-SCAM/CURIO-MULT) — OPEN-0008 (GWT-ECON-10)."));

	OutView.bReady = true;
}