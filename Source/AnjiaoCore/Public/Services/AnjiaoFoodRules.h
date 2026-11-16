// Anjiao · AnjiaoFoodRules — MOD-FOOD 求值纯函数集（C9；模块卡 27 §4 第二行）。
// 负责 API-FOOD-001/002/006/007/008/009/012/014/015/016 的求值侧（十条皆可静态单测）。
// C4273 导出约束：ANJIAOCORE_API 声明须本模块实现 ⇒ 声明+实现同落 AnjiaoCore（同 21/22/23/29 §4 修正手法）。
// 纪律：零状态、零随机、零伤害自算、零叠加求值；恢复量单一来源 = TYP-FOOD-ROW 两列（公式不重算、CraftMult 不再乘）；
//       一切行值经入参传入（调用方查 DT_FoodCfg），本集不持表不猜值。
#pragma once

#include "CoreMinimal.h"
#include "State/AnjiaoFacilityFoodState.h"
#include "Data/AnjiaoFoodCfgRow.h"
#include "Data/AnjiaoContentRows.h"
#include "Data/AnjiaoCharacterEnums.h"

namespace AnjiaoFoodRules
{
	/**
	 * API-FOOD-006 一餐求值（纯函数）。基准恢复量与理智修正直接读 TYP-FOOD-ROW 两列
	 * （↑ 需/22-food 第 1.2 节公式是该两列的生成口径，不是运行时求值式；GWT-FOOD-03）。
	 * 单调系数/腐坏层修正/焦糊修正/封顶走传入的行值；增益请求只出行 ID（位面归 B11）。
	 * MonotonyFactorPermille = 单调千分比系数；bBurnt = 焦糊（改走 BURNT-* 行、增益请求空集）。
	 */
	ANJIAOCORE_API FAnjiaoMealValue EvaluateMeal(const FAnjiaoFoodRow& FoodRow,
		int32 MonotonyFactorPermille, EAnjiaoFoodLayer Layer, bool bBurnt,
		int32 BurntHungerPermille, int32 BurntSanityPermille,
		int32 NearExpiryHungerPermille, int32 MealCap);

	/**
	 * API-FOOD-007 单调窗口与五档系数现算（纯函数）。
	 * now − LastIngest > 窗口 ⇒ 计数归零；否则读 ConsecutiveCount 查档。
	 * 窗口长度已换算绝对模拟秒（调用方经 API-WRL-007）；次数落盘、系数不落盘。
	 * bExempt = 不计入项（MONOTONY-* FLAG 行表达，不是代码分支）。
	 */
	ANJIAOCORE_API FAnjiaoMonotonyReadout MonotonyFactorOf(int64 NowSimSeconds,
		int64 LastIngestSimSeconds, int32 ConsecutiveCount, int64 WindowSimSeconds,
		bool bExempt, const TArray<const FAnjiaoFoodCfgRow*>& TierRows);

	/**
	 * API-FOOD-014 鲜度现算（纯函数）。层 = f(now, Deadline, span)；剩余比例 = (Deadline − now) ÷ span。
	 * span 已换算绝对模拟秒（调用方合成：ShelfLifeDays × 例外倍率 × 减缓倍率）。
	 * 剧毒 = 已过腐败沿 + ToxicDelayDays（派生 bool 不占层位）；冷冻例外跳过临期由 bSkipNearExpiry 表达。
	 * SPOIL-BAND-* 行按 Lower 升序（剩余比例千分比区间）。
	 */
	ANJIAOCORE_API FAnjiaoFreshnessReadout FreshnessOf(int64 InstanceId, int64 NowSimSeconds,
		int64 DeadlineSimSeconds, int64 SpanSimSeconds, bool bHasBinding,
		const TArray<const FAnjiaoFoodCfgRow*>& BandRows, bool bSkipNearExpiry,
		int64 ToxicDelaySimSeconds);

	/**
	 * API-FOOD-015 缺粮档三类贡献项（纯函数；档成员用 TYP-PRESSURE-BAND，不建第二套）。
	 * HUNGER-EFFECT-* 行 Band=档名：Numer=体力恢复千分比、Lower=理智 SUSTAINED 值、Flag=环位闸门位。
	 * 归零扣 HP 不在本集（归 MOD-CHR→MOD-CHT，OPEN-0228）。缺行 ⇒ 调用方断言报 OPEN-0008。
	 */
	ANJIAOCORE_API FAnjiaoHungerBandEffects HungerBandEffectsOf(EAnjiaoPressureBand Band,
		const FAnjiaoFoodCfgRow* EffectRow);

	/**
	 * API-FOOD-016 日代谢四参数（纯函数；只出参数不计账，I-9）。
	 * METAB-* 行 Band=参数名（BASE/DAY-SHARE/LONGREST/CAP）；缺行 ⇒ 调用方断言报 OPEN-0008。
	 */
	ANJIAOCORE_API FAnjiaoMetabolismParams MetabolismParamsOf(const FAnjiaoFoodCfgRow* BaseRow,
		const FAnjiaoFoodCfgRow* DayShareRow, const FAnjiaoFoodCfgRow* LongRestRow, const FAnjiaoFoodCfgRow* CapRow);

	/** 进食档判定（MEAL-CAP-* 阈值行：恢复量 → SMALL/NORMAL/FEAST；阈值走表不写死）。 */
	ANJIAOCORE_API EAnjiaoIngestSize IngestSizeOf(int32 HungerRecover, int32 SmallThreshold, int32 FeastThreshold);

	/** 焦糊判定（派生 bool：now ≥ Ready + 宽限；宽限行值 ⛔OPEN-0008）。 */
	ANJIAOCORE_API bool IsBurnt(int64 NowSimSeconds, int64 ReadySimSeconds, int64 BurntGraceSimSeconds);

	/** 撑胀判定（派生 bool：窗口内进食次数 ≥ 阈值；SATIETY-* 行给窗口与次数）。 */
	ANJIAOCORE_API bool SatietyOf(int32 IngestCountInWindow, int32 Threshold);
}