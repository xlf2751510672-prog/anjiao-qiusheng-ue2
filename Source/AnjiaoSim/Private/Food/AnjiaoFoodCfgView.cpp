// Anjiao · DT_FoodCfg 视图成型（C9；生产加载与测试注入共用同一条路径）。
// 启动断言只查「结构在位」，不查 ⛔ 行值（SPOIL-EXCEPT/HUNGER-EFFECT/METAB 触发式断言，GWT-FOOD-07）。
#include "Food/AnjiaoFoodCfgView.h"

void BuildFoodConfigView(const TMap<FName, FAnjiaoFoodCfgRow>& Rows, FAnjiaoFoodCfgView& OutView)
{
	OutView.Rows = Rows; // 值拷贝（表对象不出函数，ARC-DATAPIPELINE）

	// 启动断言：腐坏三层档行必须完备（SPOIL-BAND-* 三层；缺层即断言报 OPEN-0008，不猜档边界）。
	// 三层档名 FRESH/NEAR_EXPIRY/ROTTEN 各须至少一行 BAND_EDGE（区间连续由调用方求值时校验）。
	const TArray<const FAnjiaoFoodCfgRow*> BandRows = OutView.RowsWithSubject(AnjiaoFoodCfgIds::SubjectSpoilBand);
	bool bHasFresh = false, bHasNear = false, bHasRotten = false;
	for (const FAnjiaoFoodCfgRow* Row : BandRows)
	{
		if (Row->Band == AnjiaoFoodCfgIds::SpoilBandFresh) { bHasFresh = true; }
		else if (Row->Band == AnjiaoFoodCfgIds::SpoilBandNearExpiry) { bHasNear = true; }
		else if (Row->Band == AnjiaoFoodCfgIds::SpoilBandRotten) { bHasRotten = true; }
	}
	checkf(bHasFresh && bHasNear && bHasRotten,
		TEXT("[Anjiao] DT_FoodCfg: SPOIL-BAND-* rows incomplete (need FRESH/NEAR_EXPIRY/ROTTEN) — OPEN-0008 (GWT-FOOD-07)."));

	OutView.bReady = true;
}