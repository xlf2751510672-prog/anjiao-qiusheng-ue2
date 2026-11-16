// Anjiao · API-WRL-012 实现（C3）。本文件是全工程换算字面量的唯一宿主（GWT-TS-06）。
// 三个系数均为需求层 [已定] 口径的实装落点（62 §2.3「实装时由 AnjiaoCore 的常量供给点
// 从 ↑ 口径一次性写入」）——代码常量带出处注释即该纪律的实装形态，不是重抄（L1 约束的是文档）。
#include "Services/AnjiaoUnitScaleProvider.h"

namespace AnjiaoUnitScaleProvider
{
	FAnjiaoUnitScale GetUnitScale()
	{
		// 启动期供给一次（函数内静态，运行期只读；无第二处存储，ADR-S-0008 D-6）。
		static const FAnjiaoUnitScale Scale = []
		{
			FAnjiaoUnitScale S;
			// ↑ INT-UNIT-SCALE：引擎 1 单位 = 1 cm ⇒ 1 米 = 100 UE 单位 [已定]。
			S.UnitsPerMeter = 100.0;
			// ↑ INT-UNIT-SCALE：1 尺 = 0.3048 米 [已定]（检定用尺、距离用米）。
			S.MetersPerChi = 0.3048;
			// ↑ INT-FOOTPRINT：1 占地格 = 2 m × 2 m [已定]（平面语义，竖直分层不进键）。
			S.MetersPerCell = 2.0;
			return S;
		}();
		return Scale;
	}
}