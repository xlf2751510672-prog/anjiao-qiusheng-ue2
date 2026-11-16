// Anjiao · DT_FacilityCfg 视图成型（C9；生产加载与测试注入共用同一条路径）。
// 启动断言只查「结构在位」（行组成型），不查 ⛔ 空列组的值（SLOWDOWN/MEDICAL/RECOVERY 触发式断言，GWT-BLD-07）。
#include "Facility/AnjiaoFacilityCfgView.h"

void BuildFacilityConfigView(const TMap<FName, FAnjiaoFacilityCfgRow>& Rows, FAnjiaoFacilityCfgView& OutView)
{
	OutView.Rows = Rows; // 值拷贝（表对象不出函数，ARC-DATAPIPELINE）

	// 启动断言：扣料族序行必须在位（API-BLD-016 / API-FOOD-002 的族序唯一来源）。
	// 缺行即断言报 OPEN-0008（不猜族序）；三组 ⛔ 空列不在此断言（触发式，被请求时才报号）。
	const FAnjiaoFacilityCfgRow* OrderRow = OutView.FindRow(AnjiaoFacilityCfgIds::StorageOrderDefault);
	checkf(OrderRow != nullptr,
		TEXT("[Anjiao] DT_FacilityCfg: FAC-STORAGE-ORDER-DEFAULT row missing — OPEN-0008 (GWT-BLD-07)."));

	OutView.bReady = true;
}