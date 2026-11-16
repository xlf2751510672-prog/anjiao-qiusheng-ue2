// Anjiao · DT_MgcCfg 视图成型（C10；生产加载与测试注入共用同一条路径）。
// 启动断言只查「结构在位」，不查 ⛔ 行值（SLOT-CAP-*/CD-*/BUFF-* 触发式断言，GWT-MGC-06）。
#include "Magic/AnjiaoMgcCfgView.h"

void BuildMgcConfigView(const TMap<FName, FAnjiaoMgcCfgRow>& Rows, FAnjiaoMgcCfgView& OutView)
{
	OutView.Rows = Rows; // 值拷贝（表对象不出函数，ARC-DATAPIPELINE）

	// 启动断言：冷却三类行必须完备（CD-CANTRIP/CD-SPELL/CD-REACTION；缺行即断言报 OPEN-0008）。
	const bool bHasCantrip = OutView.FindSubjectBand(AnjiaoMgcCfgIds::SubjectCd, AnjiaoMgcCfgIds::CdCantrip) != nullptr;
	const bool bHasSpell = OutView.FindSubjectBand(AnjiaoMgcCfgIds::SubjectCd, AnjiaoMgcCfgIds::CdSpell) != nullptr;
	const bool bHasReaction = OutView.FindSubjectBand(AnjiaoMgcCfgIds::SubjectCd, AnjiaoMgcCfgIds::CdReaction) != nullptr;
	checkf(bHasCantrip && bHasSpell && bHasReaction,
		TEXT("[Anjiao] DT_MgcCfg: CD-* rows incomplete (need CANTRIP/SPELL/REACTION) — OPEN-0008 (GWT-MGC-06)."));

	// 启动断言：专注阈值与 DC 下限行必须在位（✅OPEN-0241 已决：单次 20%、DC=max(10,伤害/2)）。
	const bool bHasThreshold = OutView.FindSubjectBand(AnjiaoMgcCfgIds::SubjectConcentration, AnjiaoMgcCfgIds::ConcentrationThreshold) != nullptr;
	const bool bHasDcFloor = OutView.FindSubjectBand(AnjiaoMgcCfgIds::SubjectConcentration, AnjiaoMgcCfgIds::ConcentrationDcFloor) != nullptr;
	checkf(bHasThreshold && bHasDcFloor,
		TEXT("[Anjiao] DT_MgcCfg: CONCENTRATION-* rows incomplete (need THRESHOLD/DC-FLOOR) — OPEN-0008 (GWT-MGC-06)."));

	OutView.bReady = true;
}