// Anjiao · MOD-ECO 纯函数集实现（C10；声明与实现同落 AnjiaoCore，C4273 导出约束）。
// 纪律：零裸数值（千分比单位元 1000 是 [技术值] 豁免）；零随机；零副作用；缺行/非法入参断言报号。
#include "Services/AnjiaoEcoRules.h"

namespace AnjiaoEcoRules
{
	EAnjiaoCarcassStage CarcassStageOf(int32 RemainingRatioPermille, TConstArrayView<FStageBand> Bands)
	{
		// 阶段 = f(剩余比例, 阈值行) 纯派生（ADR-S-0015 D-1）；区间完备 ⇒ 必命中一行。
		for (const FStageBand& Band : Bands)
		{
			if (RemainingRatioPermille >= Band.LowerPermille && RemainingRatioPermille <= Band.UpperPermille)
			{
				return Band.Stage;
			}
		}
		// 未命中 = 阈值行区间不连续/缺失 ⇒ 断言（禁默认阶段，GWT-ECO-06）。
		checkf(false, TEXT("[Anjiao] MOD-ECO: carcass stage bands do not cover ratio %d — CORPSE-STAGE-* rows incomplete (OPEN-0008)."), RemainingRatioPermille);
		return EAnjiaoCarcassStage::FRESH;
	}

	int32 RemainingRatioPermilleOf(int64 NowSimSeconds, int64 DeadlineSimSeconds, int64 SpanSimSeconds)
	{
		checkf(SpanSimSeconds > 0, TEXT("[Anjiao] MOD-ECO: carcass span must be positive (CORPSE-SPAN-* row; OPEN-0008)."));
		if (SpanSimSeconds <= 0) { return 0; }
		// 千分比定点（不钳制：白骨件剩余为负是合法派生读数）。
		const int64 Ratio = (DeadlineSimSeconds - NowSimSeconds) * 1000 / SpanSimSeconds;
		return static_cast<int32>(Ratio);
	}

	double TrailDistanceOf(double BaseDistanceMeters, int32 ScTotal, int32 CoefficientPermille, bool bPredator)
	{
		// 仅主动/夜行敌对掠食者受 SC 调制（↑ 需/23-ecology §1.4.1）；温顺/中立等返回基准。
		if (!bPredator)
		{
			return BaseDistanceMeters;
		}
		// 追踪距离 = 基准 × (1 + SC × 系数)；系数千分比定点。
		const double Factor = 1.0 + static_cast<double>(ScTotal) * static_cast<double>(CoefficientPermille) / 1000.0;
		return BaseDistanceMeters * Factor;
	}

	int32 ThermalBandIndexOf(int32 CwGap, TConstArrayView<FThermalBand> Bands)
	{
		// 缺口 > 0（需求 > 实际不成立 ⇒ 充足）：无失温（−1）。
		if (CwGap > 0)
		{
			return -1;
		}
		// 档序 = 行序（调用方按 LowerGap 降序传入：0~−1 / −2~−3 / −4~−5 / ≤−6）。
		for (int32 i = 0; i < Bands.Num(); ++i)
		{
			if (CwGap >= Bands[i].LowerGap && CwGap <= Bands[i].UpperGap)
			{
				return i;
			}
		}
		checkf(false, TEXT("[Anjiao] MOD-ECO: thermal bands do not cover gap %d — THERMAL-BAND-* rows incomplete (OPEN-0229)."), CwGap);
		return -1;
	}

	bool IsAtCap(int32 CurrentCount, int32 Cap)
	{
		return CurrentCount >= Cap;
	}

	bool IsDepleted(int64 NowSimSeconds, int64 DepletionEndSimSeconds)
	{
		// 哨兵 −1 = 未枯竭；是否枯竭 = now < DepletionEnd（派生，ADR-S-0015 D-1 推论四）。
		return DepletionEndSimSeconds >= 0 && NowSimSeconds < DepletionEndSimSeconds;
	}

	bool IsGatherable(int64 NowSimSeconds, int64 RegenDeadlineSimSeconds)
	{
		// 可采 = now ≥ RegenDeadline（派生；哨兵 0 = 从未采摘 ⇒ 可采）。
		return NowSimSeconds >= RegenDeadlineSimSeconds;
	}

	EAnjiaoQuality KnifeQualityOf(bool bIsDt3)
	{
		// 徒手/DT1/DT2 = 普通、DT3 = 优良（+1 档，唯一提档；↑ 需/23-ecology §1.4.2）。
		return bIsDt3 ? EAnjiaoQuality::FINE : EAnjiaoQuality::NORMAL;
	}
}