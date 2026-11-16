// Anjiao · AnjiaoTimeRules — 日历派生纯函数集（C3；模块卡 §4「无状态纯函数集」；
// 命名用 namespace 而非 U 前缀类——它明确「无 UObject」，纯函数集是忠实形态）。
// 声明与实现同在 AnjiaoCore（ANJIAOCORE_API 导出函数须在导出模块内实现；模块卡原写
// 「Sim 实现」的落点调整记第四十六批回执）。
// 口径唯一来源 = ADR-S-0008 D-1/D-2：日序 = SimSeconds / 日长 + 1；当日秒 = SimSeconds % 日长；
// 一切日历量都是 SimSeconds 的纯函数，禁止任何第二处存储（GWT-TICK-05）。
// 时间常量是 [技术值]（↑ INT-GAME-DAY [已定]：1 游戏日 = 48 min、1 游戏小时 = 2 min；
// 不暂停时 1 模拟秒 = 1 实时秒，ADR-S-0008 D-1）。DT_GameCalendar 无日长行 ⇒ 代码常量是唯一落点；
// 将来若改日长（OPEN-0220 翻案等），只改本供给点 + 表行，派生函数与 JOB-* 签名不变。
#pragma once

#include "CoreMinimal.h"

namespace AnjiaoTimeRules
{
	// ---- 时间常量（[技术值]，↑ INT-GAME-DAY；全工程唯一来源，禁止第二处抄写） ----

	/** 1 游戏日 = 48 min × 60 = 2880 模拟秒（↑ INT-GAME-DAY [已定]）。 */
	inline constexpr int64 DayLengthSimSeconds = 2880;

	/** 1 游戏小时 = 2 min = 120 模拟秒（↑ INT-GAME-DAY [已定]）。 */
	inline constexpr int64 SimSecondsPerGameHour = 120;

	/** 1 游戏分钟 = 2 模拟秒（由上两条派生：120 / 60）。 */
	inline constexpr int64 SimSecondsPerGameMinute = 2;

	/** 1 游戏日 = 24 游戏小时（↑ INT-GAME-DAY 的固定昼夜口径）。 */
	inline constexpr int32 GameHoursPerDay = 24;

	/** 1 游戏小时 = 60 游戏分钟（呈现读数口径，ADR-S-0008 D-4）。 */
	inline constexpr int32 GameMinutesPerHour = 60;

	/** 单次快进补算步数上限（日，[技术值]，ADR-S-0008 D-3；超限截断并提示，防自锁）。 */
	inline constexpr int64 FastForwardMaxDays = 512;

	// ---- 纯函数（同一 SimSeconds 输入必得同一输出，零随机零副作用） ----

	/** 日序（1 起）= SimSeconds / 日长 + 1。纪元 SimSeconds=0 ≡ 第 1 日 00:00（ADR-S-0008 D-4）。 */
	ANJIAOCORE_API int32 DayIndexOf(int64 SimSeconds);

	/** 当日秒 = SimSeconds % 日长（0 ≤ 结果 < 日长）。 */
	ANJIAOCORE_API int64 SecOfDay(int64 SimSeconds);

	/** 日内时（0–23）= 当日秒 / 120。呈现用读数，非判定依据（API-WRL-003）。 */
	ANJIAOCORE_API int32 HourOfDay(int64 SecOfDay);

	/** 小时内分（0–59）= (当日秒 % 120) / 2。 */
	ANJIAOCORE_API int32 MinuteOfHour(int64 SecOfDay);

	/** 「第 DayIndex 日（1 起）的 Hour:Minute」→ 绝对 SimSeconds（API-WRL-007 的换算体）。 */
	ANJIAOCORE_API int64 SimSecondsAt(int32 DayIndex, int32 Hour, int32 Minute);

	/** 第 DayIndex 日（1 起）00:00 的绝对 SimSeconds。 */
	ANJIAOCORE_API int64 StartOfDay(int32 DayIndex);
}