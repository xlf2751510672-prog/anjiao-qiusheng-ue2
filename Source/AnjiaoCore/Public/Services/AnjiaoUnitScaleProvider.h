// Anjiao · API-WRL-012 尺度换算系数唯一供给点（C3；模块卡 §4「静态供给点，无宿主」）。
// 全工程唯一的换算系数出口（ADR-S-0008 D-6 / GWT-TS-06）：0.3048 / 格边长等字面量只准出现在
// 本供给点的实现文件一处；AnjiaoSim 内 grep 命中 = 0。值一律 ↑ 需求层，不重述语义（L1）。
#pragma once

#include "CoreMinimal.h"
#include "State/AnjiaoWorldState.h"

namespace AnjiaoUnitScaleProvider
{
	/**
	 * API-WRL-012 GetUnitScale()：TYP-UNIT-SCALE 唯一出口（62 §2.3）。
	 * 启动期供给一次、运行期只读（函数内静态常量，无第二处存储）。
	 * 调用方：API-WRL-010/011、MOD-BLD（占地校验）、MOD-CHT（射程/移动换算）、MOD-UI（尺度显示）。
	 */
	ANJIAOCORE_API FAnjiaoUnitScale GetUnitScale();
}