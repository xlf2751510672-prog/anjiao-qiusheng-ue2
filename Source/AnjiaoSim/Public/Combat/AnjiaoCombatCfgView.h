// Anjiao · DT_CombatCfg 启动期只读视图（C5；仿 FAnjiaoPressureCfgView 手法）。
// 普通 C++ 结构（非 USTRUCT）：不进 GC/存档；唯一 writer = 启动期受检加载（生产）或测试夹具注入口。
// 纪律：本视图只装「行值拷贝 + 索引」，零规则零派生；暴击/上限/减免判定在组件与服务（读视图）。
// 生产路径经共享受检加载器 AnjiaoCheckedTableLoad；缺被引用行 → 启动断言报 OPEN-0008/0225/0226/0227（GWT-CHT-07/09）。
#pragma once

#include "CoreMinimal.h"
#include "Data/AnjiaoCombatCfgRow.h"

struct FAnjiaoCombatCfgView
{
	/** 全部行按 Id 索引（值拷贝；改名即断链，65 §4）。 */
	TMap<FName, FAnjiaoCombatCfgRow> Rows;

	/** 视图成型标记（启动断言通过后才 true；未就绪不得用于派生）。 */
	bool bReady = false;

	const FAnjiaoCombatCfgRow* FindRow(FName Id) const { return Rows.Find(Id); }
};

/**
 * DT_CombatCfg 行 ID 常量（结构，非数值；65 §4 命名规则 CMB-<Kind 简名>-<域>-<档>）。
 * 行 ID 是「读哪一行」的键，值本身 ⛔OPEN-0008 由内容批次落表。本命名集是 C5 [技术值] 选择（记回执）；
 * 改名即断链。裸字面量暴击档/倍率/上限项禁止出现在实现代码（GWT-CHT-08）。
 * 四组接缝：CRIT-*（判据已决值待填）/ HP-TERM-STR（OPEN-0225）/ MITIG-*（OPEN-0226 首版空集）/ TRUNC-*（OPEN-0227）。
 */
namespace AnjiaoCombatCfgIds
{
	// 暴击档（BAND_EDGE 简写 CRIT；RangeFrom/RangeTo = 自然值区间）
	inline const FName CritRangeBase = FName(TEXT("CMB-CRIT-RANGE-BASE"));

	// 暴击倍率开关（FLAG：固定加值是否随暴击翻倍——已决不翻，ADR-0028 第 4 条③；行值仍 ⛔OPEN-0008）
	inline const FName FlagCritDoublesDice = FName(TEXT("CMB-FLAG-CRIT-DOUBLES-DICE"));

	// HP 上限项（CAP：力量加成项，OPEN-0225 ✅ 公式已给、值待内容批次）
	inline const FName HpTermStr = FName(TEXT("CMB-HP-TERM-STR"));

	// 固定减伤来源组（MITIG-*，OPEN-0226 ✅ 首版空集——本组无行即忠实表达，不预建行 ID）
	// 截断开关组（TRUNC-*，OPEN-0227 ✅ 不静默截断——本组无行即忠实表达，不预建行 ID）
}