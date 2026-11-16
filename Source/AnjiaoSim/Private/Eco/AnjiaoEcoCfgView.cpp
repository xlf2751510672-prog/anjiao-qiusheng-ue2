// Anjiao · DT_EcoCfg 视图成型（C10；生产加载与测试注入共用同一条路径）。
// 启动断言只查「结构在位」，不查 ⛔ 行值（SPAWN-*/GATHER-*/REGEN-*/TRAIL-* 触发式断言，GWT-ECO-06）。
// THERMAL-* 已决行（OPEN-0229，ADR-0028 第 9 条）：四档区间完备性在成型时校验。
#include "Eco/AnjiaoEcoCfgView.h"

void BuildEcoConfigView(const TMap<FName, FAnjiaoEcoCfgRow>& Rows, FAnjiaoEcoCfgView& OutView)
{
	OutView.Rows = Rows; // 值拷贝（表对象不出函数，ARC-DATAPIPELINE）

	// 启动断言：尸体四阶段档行必须完备（CORPSE-STAGE-* 四档；缺档即断言报 OPEN-0008，不猜阶段边界）。
	const TArray<const FAnjiaoEcoCfgRow*> StageRows = OutView.RowsWithSubject(AnjiaoEcoCfgIds::SubjectCorpseStage);
	bool bHasFresh = false, bHasPending = false, bHasRotten = false, bHasBones = false;
	for (const FAnjiaoEcoCfgRow* Row : StageRows)
	{
		if (Row->Band == AnjiaoEcoCfgIds::StageFresh) { bHasFresh = true; }
		else if (Row->Band == AnjiaoEcoCfgIds::StagePendingRot) { bHasPending = true; }
		else if (Row->Band == AnjiaoEcoCfgIds::StageRotten) { bHasRotten = true; }
		else if (Row->Band == AnjiaoEcoCfgIds::StageBones) { bHasBones = true; }
	}
	checkf(bHasFresh && bHasPending && bHasRotten && bHasBones,
		TEXT("[Anjiao] DT_EcoCfg: CORPSE-STAGE-* rows incomplete (need FRESH/PENDING_ROT/ROTTEN/BONES) — OPEN-0008 (GWT-ECO-06)."));

	// 启动断言：失温四档行必须完备（THERMAL-BAND-* 四档；OPEN-0229 已决，缺档即断言报号）。
	const TArray<const FAnjiaoEcoCfgRow*> ThermalRows = OutView.RowsWithSubject(AnjiaoEcoCfgIds::SubjectThermal);
	bool bHasBand0 = false, bHasBand1 = false, bHasBand2 = false, bHasBand3 = false;
	for (const FAnjiaoEcoCfgRow* Row : ThermalRows)
	{
		if (Row->Id == AnjiaoEcoCfgIds::BandSlight) { bHasBand0 = true; }
		else if (Row->Id == AnjiaoEcoCfgIds::BandMild) { bHasBand1 = true; }
		else if (Row->Id == AnjiaoEcoCfgIds::BandSevere) { bHasBand2 = true; }
		else if (Row->Id == AnjiaoEcoCfgIds::BandFrostbite) { bHasBand3 = true; }
	}
	checkf(bHasBand0 && bHasBand1 && bHasBand2 && bHasBand3,
		TEXT("[Anjiao] DT_EcoCfg: THERMAL-BAND-* rows incomplete (need four bands) — OPEN-0229 (GWT-ECO-06)."));

	OutView.bReady = true;
}