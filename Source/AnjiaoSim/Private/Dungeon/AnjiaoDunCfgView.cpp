// Anjiao · DT_DunCfg 视图成型（C11；生产加载与测试注入共用同一条断言路径）。
// 启动断言：INS-* 保险定价七行完备（OPEN-0203 ✅ 已决写实，缺行即断言报号）。
// GEN-*/ROOM-*/EXIT-*/PRESS-* 生成规模行 ⛔OPEN-0008 留空，触发式断言（EnterDungeon/GetDungeonReadout 查行时报号）。
#include "Dungeon/AnjiaoDunCfgView.h"

void BuildDunConfigView(const TMap<FName, FAnjiaoDunCfgRow>& Rows, FAnjiaoDunCfgView& OutView)
{
	OutView.Rows = Rows; // 值拷贝（表对象不出函数，ARC-DATAPIPELINE）

	// 启动断言：生命险四行 + 装备险三行必须完备（OPEN-0203 ✅ 用户拍板已决）。
	const bool bHasLifeFixed = OutView.FindRow(AnjiaoDunCfgIds::RowLifeFixed) != nullptr;
	const bool bHasLifeSurcharge = OutView.FindRow(AnjiaoDunCfgIds::RowLifeSurcharge) != nullptr;
	const bool bHasLifeRatio = OutView.FindRow(AnjiaoDunCfgIds::RowLifeRatio) != nullptr;
	const bool bHasLifeWindow = OutView.FindRow(AnjiaoDunCfgIds::RowLifeWindow) != nullptr;
	const bool bHasEquipRatio1 = OutView.FindRow(AnjiaoDunCfgIds::RowEquipRatio1) != nullptr;
	const bool bHasEquipRatio2 = OutView.FindRow(AnjiaoDunCfgIds::RowEquipRatio2) != nullptr;
	const bool bHasEquipCountCap = OutView.FindRow(AnjiaoDunCfgIds::RowEquipCountCap) != nullptr;
	const bool bHasDeathBase = OutView.FindRow(AnjiaoDunCfgIds::RowDeathPenaltyBase) != nullptr;
	const bool bHasDeathStep = OutView.FindRow(AnjiaoDunCfgIds::RowDeathPenaltyStep) != nullptr;
	checkf(bHasLifeFixed && bHasLifeSurcharge && bHasLifeRatio && bHasLifeWindow &&
		bHasEquipRatio1 && bHasEquipRatio2 && bHasEquipCountCap && bHasDeathBase && bHasDeathStep,
		TEXT("[Anjiao] DT_DunCfg: INS-*/DEATH-* rows incomplete (need LIFE FIXED/SURCHARGE/RATIO/WINDOW + EQUIP RATIO-1/RATIO-2/COUNT-CAP + DEATH PENALTY-BASE/STEP) — OPEN-0203 (GWT-DUN-05)."));

	OutView.bReady = true;
}