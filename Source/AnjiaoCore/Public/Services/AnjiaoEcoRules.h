// Anjiao · MOD-ECO 纯函数集（C10；API-ECO-001/005/009/TRAIL/THERMAL 的求值侧）。
// 落点说明（同 AnjiaoStackRules / 21-world §4 修正注）：模块卡 28 §4 原写「AnjiaoCore 声明 + AnjiaoSim 实现」。
// ANJIAOCORE_API 导出的自由函数必须在导出模块内实现——跨模块定义触发 MSVC C4273 dll 链接不一致；
// 本函数集无状态、零 Sim 依赖，故声明与实现同落 AnjiaoCore（契约签名零改动，落点调整记 C10 回执）。
// 纪律：数值一律 ↑ INT-* 或走 DT_EcoCfg 行（入参由调用方备齐），本函数集零裸数值（GWT-ECO-02）；
//       零随机（INV-01）、零副作用、免构造 World 全覆盖单测；派生量不落盘（GWT-ECO-04）。
#pragma once

#include "CoreMinimal.h"
#include "Data/AnjiaoEcoEnums.h"
#include "Data/AnjiaoContentEnums.h"
#include "Data/AnjiaoItemEnums.h"

namespace AnjiaoEcoRules
{
	/**
	 * API-ECO-005 求值侧：尸体阶段 = f(剩余比例千分比, 阶段阈值行)。
	 * 阈值行按 RemainingRatioPermille 落区间 → 阶段（四档完备；区间不连续 ⇒ 调用方启动断言）。
	 * StageThresholds 按区间下界升序传入（调用方排序）；未命中任何区间 → 断言（禁默认阶段）。
	 */
	struct FStageBand
	{
		EAnjiaoCarcassStage Stage = EAnjiaoCarcassStage::FRESH;
		int32 LowerPermille = 0;
		int32 UpperPermille = 0;
	};
	ANJIAOCORE_API EAnjiaoCarcassStage CarcassStageOf(int32 RemainingRatioPermille, TConstArrayView<FStageBand> Bands);

	/** 剩余比例千分比 = (Deadline − now) × 1000 ÷ span（span ≤ 0 ⇒ 调用方断言；本函数不钳制，白骨可为负）。 */
	ANJIAOCORE_API int32 RemainingRatioPermilleOf(int64 NowSimSeconds, int64 DeadlineSimSeconds, int64 SpanSimSeconds);

	/**
	 * API-ECO-TRAIL 求值侧：追踪距离（米）= 基准索敌 × (1 + ScTotal × 系数)。
	 * 系数千分比定点（CoefficientPermille = 系数 × 1000）；仅掠食者受调制（bPredator=false ⇒ 返回基准）。
	 * 数值 owner 在装备侧（SC 合计经 API-ITEM-009），本函数只消费入参（GWT-ECO-09）。
	 */
	ANJIAOCORE_API double TrailDistanceOf(double BaseDistanceMeters, int32 ScTotal, int32 CoefficientPermille, bool bPredator);

	/**
	 * API-ECO-THERMAL 求值侧：失温档序号 = f(缺口, THERMAL-BAND-* 行)。
	 * 缺口 = 需求 − 实际 CW；BandLower 升序（「0~−1 / −2~−3 / −4~−5 / ≥−6」四档，↑ 需/24-equip-item §2.2.2）。
	 * 返回档序（0 = 略不足档 … 3 = 冻伤档）；缺口 > 0（充足）返回 −1 = 无失温。
	 * 不建 TYP-CW-BAND 枚举（61 §2.9 纪律）——档是读表派生的 int32 序号。
	 */
	struct FThermalBand
	{
		int32 LowerGap = 0;
		int32 UpperGap = 0;
	};
	ANJIAOCORE_API int32 ThermalBandIndexOf(int32 CwGap, TConstArrayView<FThermalBand> Bands);

	/**
	 * API-ECO-001 求值侧：种群上限（查 SPAWN-CAP-* 行按物种）；枯竭判定 = now < DepletionEnd（派生）。
	 * 本函数只做「计数 vs 上限」比较，不写任何字段（writer 唯一在子系统）。
	 */
	ANJIAOCORE_API bool IsAtCap(int32 CurrentCount, int32 Cap);
	ANJIAOCORE_API bool IsDepleted(int64 NowSimSeconds, int64 DepletionEndSimSeconds);

	/** API-ECO-009 求值侧：可采 = now ≥ RegenDeadline（派生；哨兵 0 = 从未采摘 ⇒ 可采）。 */
	ANJIAOCORE_API bool IsGatherable(int64 NowSimSeconds, int64 RegenDeadlineSimSeconds);

	/**
	 * API-ECO-GATHER 求值侧：刀具品质档（复用 TYP-QUALITY + TAB-WEAPONS.DT1~DT3）。
	 * 徒手/DT1/DT2 = 普通、DT3 = 优良（+1 档，唯一提档，↑ 需/23-ecology §1.4.2 OPEN-0041/0195 ✅）。
	 * bIsDt3 由调用方按手持刀具行 ID 查表得出；本函数不定义刀具行（GWT-ECO-09）。
	 */
	ANJIAOCORE_API EAnjiaoQuality KnifeQualityOf(bool bIsDt3);
}