// Anjiao · AnjiaoFoodRules 实现（C9；声明+实现同落 Core，C4273 导出约束）。
// 零状态、零随机、零伤害自算、零叠加求值；恢复量单一来源 = TYP-FOOD-ROW 两列（GWT-FOOD-03）。
#include "Services/AnjiaoFoodRules.h"

namespace AnjiaoFoodRules
{

FAnjiaoMealValue EvaluateMeal(const FAnjiaoFoodRow& FoodRow,
	int32 MonotonyFactorPermille, EAnjiaoFoodLayer Layer, bool bBurnt,
	int32 BurntHungerPermille, int32 BurntSanityPermille,
	int32 NearExpiryHungerPermille, int32 MealCap)
{
	FAnjiaoMealValue Out;

	// ★ 基准恢复量与理智修正直接读 TYP-FOOD-ROW 两列（公式不重算、CraftMult 不再乘，GWT-FOOD-03）。
	int64 Hunger = FoodRow.HungerRecover;
	int64 Sanity = FoodRow.SanityRecover;

	// 单调系数（千分比定点；系数由 MONOTONY-* 行查得，调用方传入）。
	Hunger = Hunger * MonotonyFactorPermille / 1000; // floor（显式整除）

	// 腐坏层修正（临期恢复打折；腐败不可入膳由 010 前置拦，此处只处理临期）。
	if (Layer == EAnjiaoFoodLayer::NEAR_EXPIRY)
	{
		Hunger = Hunger * NearExpiryHungerPermille / 1000;
	}

	// 焦糊修正（改走 BURNT-* 行；增益请求返回空集）。
	if (bBurnt)
	{
		Hunger = Hunger * BurntHungerPermille / 1000;
		Sanity = Sanity * BurntSanityPermille / 1000;
	}

	// 单道封顶（MEAL-CAP-* 行；溢出如实报浪费，不设过饱态）。
	if (MealCap > 0 && Hunger > MealCap)
	{
		Out.OverflowWaste = static_cast<int32>(Hunger - MealCap);
		Hunger = MealCap;
	}

	Out.HungerRecover = static_cast<int32>(Hunger);
	Out.SanityRecover = static_cast<int32>(Sanity);
	Out.ShelfLifeDays = FoodRow.ShelfLifeDays;

	// HP 恢复只对表内声明了它的料理非零（本批业务行无 HP 列 ⇒ 恒 0；列归内容批）。
	Out.HpRecover = 0;

	// 增益请求行 ID（空集合法；焦糊返回空集；位面归 B11，本批只出行 ID 转交）。
	if (!bBurnt && !FoodRow.BuffRowId.IsNone())
	{
		Out.BuffRequestRowIds.Add(FoodRow.BuffRowId);
	}
	return Out;
}

FAnjiaoMonotonyReadout MonotonyFactorOf(int64 NowSimSeconds,
	int64 LastIngestSimSeconds, int32 ConsecutiveCount, int64 WindowSimSeconds,
	bool bExempt, const TArray<const FAnjiaoFoodCfgRow*>& TierRows)
{
	FAnjiaoMonotonyReadout Out;

	// 不计入项（纯调味料/饮用水/应急生食）由 FLAG 行表达 ⇒ 系数恒单位元、次数不推进。
	if (bExempt)
	{
		Out.ConsecutiveCount = 0;
		Out.FactorPermille = 1000;
		Out.Tier = EAnjiaoMonotonyTier::N1;
		return Out;
	}

	// 窗口判定：now − LastIngest > 窗口 ⇒ 计数归零（重置条件，↑ 需/22-food 第 1.4 节）。
	int32 EffectiveCount = ConsecutiveCount;
	if (WindowSimSeconds > 0 && (NowSimSeconds - LastIngestSimSeconds) > WindowSimSeconds)
	{
		EffectiveCount = 0;
	}
	Out.ConsecutiveCount = EffectiveCount;

	// 查档（MONOTONY-* BAND_EDGE 行按次数区间；次数落盘、系数不落盘）。
	// 无计数（首次/重置后）⇒ N1 单位元；有计数按区间查档。
	if (EffectiveCount <= 0)
	{
		Out.FactorPermille = 1000;
		Out.Tier = EAnjiaoMonotonyTier::N1;
		return Out;
	}
	for (const FAnjiaoFoodCfgRow* Row : TierRows)
	{
		if (Row == nullptr) { continue; }
		if (EffectiveCount >= Row->Lower && EffectiveCount <= Row->Upper)
		{
			Out.FactorPermille = Row->Numer;
			// 档名由 Band 列承载（N1~N5_FLOOR）；此处按区间下界映射档序。
			Out.Tier = static_cast<EAnjiaoMonotonyTier>(FMath::Clamp(Row->Lower - 1, 0, 4));
			break;
		}
	}
	return Out;
}

FAnjiaoFreshnessReadout FreshnessOf(int64 InstanceId, int64 NowSimSeconds,
	int64 DeadlineSimSeconds, int64 SpanSimSeconds, bool bHasBinding,
	const TArray<const FAnjiaoFoodCfgRow*>& BandRows, bool bSkipNearExpiry,
	int64 ToxicDelaySimSeconds)
{
	FAnjiaoFreshnessReadout Out;
	Out.InstanceId = InstanceId;
	Out.bHasBinding = bHasBinding;
	Out.DeadlineSimSeconds = DeadlineSimSeconds;

	// 不可腐坏清单里的行根本没有绑定（表行差异，不是分支）⇒ 恒新鲜、满比例。
	if (!bHasBinding || SpanSimSeconds <= 0)
	{
		Out.Layer = EAnjiaoFoodLayer::FRESH;
		Out.RemainingRatioPermille = 1000;
		Out.bToxic = false;
		return Out;
	}

	// 剩余比例 = (Deadline − now) ÷ span（千分比定点；可为负 = 已过期）。
	const int64 Remaining = DeadlineSimSeconds - NowSimSeconds;
	const int64 RatioPermille = Remaining * 1000 / SpanSimSeconds; // floor（显式整除）
	Out.RemainingRatioPermille = static_cast<int32>(FMath::Clamp(RatioPermille, static_cast<int64>(-1000), static_cast<int64>(1000)));

	// 层查 SPOIL-BAND-* 行（剩余比例千分比区间；行按 Lower 升序）。
	EAnjiaoFoodLayer Layer = EAnjiaoFoodLayer::FRESH;
	for (const FAnjiaoFoodCfgRow* Row : BandRows)
	{
		if (Row == nullptr) { continue; }
		if (Out.RemainingRatioPermille >= Row->Lower && Out.RemainingRatioPermille <= Row->Upper)
		{
			// Band 列承载层名（FRESH/NEAR_EXPIRY/ROTTEN）；按区间下界映射层序。
			if (Row->Band == FName(TEXT("ROTTEN"))) { Layer = EAnjiaoFoodLayer::ROTTEN; }
			else if (Row->Band == FName(TEXT("NEAR_EXPIRY"))) { Layer = EAnjiaoFoodLayer::NEAR_EXPIRY; }
			else { Layer = EAnjiaoFoodLayer::FRESH; }
			break;
		}
	}
	// 冷冻例外（跳过临期）：临期档升回新鲜（FLAG 行表达，不是代码分支的语义由调用方传 bSkipNearExpiry）。
	if (bSkipNearExpiry && Layer == EAnjiaoFoodLayer::NEAR_EXPIRY)
	{
		Layer = EAnjiaoFoodLayer::FRESH;
	}
	Out.Layer = Layer;

	// 剧毒 = 已过腐败沿 + N 日（派生 bool 不占层位、不占到期项；摄入判定由 010 消费）。
	Out.bToxic = (NowSimSeconds >= DeadlineSimSeconds + ToxicDelaySimSeconds);
	return Out;
}

FAnjiaoHungerBandEffects HungerBandEffectsOf(EAnjiaoPressureBand Band,
	const FAnjiaoFoodCfgRow* EffectRow)
{
	FAnjiaoHungerBandEffects Out;
	// 理智贡献项形状固定：池=生理、模式=SUSTAINED、SourceId=HUNGER-BAND（39 §2.4）。
	Out.SanityContribution.Pool = EAnjiaoSanityPool::PHYSIOLOGICAL;
	Out.SanityContribution.Mode = EAnjiaoContributionMode::SUSTAINED;
	Out.SanityContribution.SourceId = FName(TEXT("HUNGER-BAND"));
	Out.SanityContribution.ExpireSimSeconds = -1;

	if (EffectRow == nullptr)
	{
		// 缺行不猜值（调用方断言报 OPEN-0008）；返回单位元形状由调用方决定是否继续。
		return Out;
	}
	Out.VigorRegenPermille = EffectRow->Numer;
	Out.SanityContribution.Value = EffectRow->Lower;
	Out.bRingGateBlocked = EffectRow->Flag;
	return Out;
}

FAnjiaoMetabolismParams MetabolismParamsOf(const FAnjiaoFoodCfgRow* BaseRow,
	const FAnjiaoFoodCfgRow* DayShareRow, const FAnjiaoFoodCfgRow* LongRestRow, const FAnjiaoFoodCfgRow* CapRow)
{
	FAnjiaoMetabolismParams Out;
	// 四参数纯出口（不计账；计账唯一在 API-CHR-DAILY，I-9）。缺行由调用方断言报 OPEN-0008。
	if (BaseRow != nullptr) { Out.BaseDaily = BaseRow->Numer; }
	if (DayShareRow != nullptr) { Out.DaySharePermille = DayShareRow->Numer; }
	if (LongRestRow != nullptr) { Out.LongRestMultPermille = LongRestRow->Numer; }
	if (CapRow != nullptr) { Out.DailyCap = CapRow->Numer; }
	return Out;
}

EAnjiaoIngestSize IngestSizeOf(int32 HungerRecover, int32 SmallThreshold, int32 FeastThreshold)
{
	// 三档阈值走 MEAL-CAP-* 行（↑ 需/22-food 第 3.2 节；阈值不写死）。
	if (HungerRecover <= SmallThreshold)
	{
		return EAnjiaoIngestSize::SMALL;
	}
	if (HungerRecover >= FeastThreshold)
	{
		return EAnjiaoIngestSize::FEAST;
	}
	return EAnjiaoIngestSize::NORMAL;
}

bool IsBurnt(int64 NowSimSeconds, int64 ReadySimSeconds, int64 BurntGraceSimSeconds)
{
	// 焦糊是派生读数（now ≥ Ready + 宽限）；不删槽、不丢料、不发事件、不投队列。
	return NowSimSeconds >= ReadySimSeconds + BurntGraceSimSeconds;
}

bool SatietyOf(int32 IngestCountInWindow, int32 Threshold)
{
	// 撑胀是派生 bool（窗口内进食次数 ≥ 阈值）；不占增益位、不占本模块字段。
	return Threshold > 0 && IngestCountInWindow >= Threshold;
}

} // namespace AnjiaoFoodRules