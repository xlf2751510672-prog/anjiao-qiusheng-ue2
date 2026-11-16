// Anjiao · AnjiaoTimeRules 实现（C3；纯函数集，声明与实现同在 AnjiaoCore）。
// 落点说明：模块卡 §4 原写「AnjiaoCore 头、AnjiaoSim 实现」——ANJIAOCORE_API 导出函数
// 必须在导出模块内实现（跨模块定义触发 C4273 dll 链接不一致），且本函数集无状态、
// 零 Sim 依赖，故实现落 Core（与 AnjiaoUnitScaleProvider 同型）。契约签名零改动，
// 落点调整记第四十六批回执，模块卡该行同批修正。
// 全部是 SimSeconds 的纯函数（ADR-S-0008 D-2）：无状态、无缓存、零随机、零副作用。
#include "Services/AnjiaoTimeRules.h"

namespace AnjiaoTimeRules
{
	int32 DayIndexOf(int64 SimSeconds)
	{
		// 单调不减的 SimSeconds ⇒ 日序天然从 1 起；负值不是合法游戏时刻（纪元从 0 起）。
		return static_cast<int32>(SimSeconds / DayLengthSimSeconds) + 1;
	}

	int64 SecOfDay(int64 SimSeconds)
	{
		return SimSeconds % DayLengthSimSeconds;
	}

	int32 HourOfDay(int64 SecOfDay)
	{
		return static_cast<int32>(SecOfDay / SimSecondsPerGameHour);
	}

	int32 MinuteOfHour(int64 SecOfDay)
	{
		return static_cast<int32>((SecOfDay % SimSecondsPerGameHour) / SimSecondsPerGameMinute);
	}

	int64 SimSecondsAt(int32 DayIndex, int32 Hour, int32 Minute)
	{
		return StartOfDay(DayIndex)
			+ static_cast<int64>(Hour) * SimSecondsPerGameHour
			+ static_cast<int64>(Minute) * SimSecondsPerGameMinute;
	}

	int64 StartOfDay(int32 DayIndex)
	{
		return static_cast<int64>(DayIndex - 1) * DayLengthSimSeconds;
	}
}