// Anjiao · AnjiaoAttributeRules 实现（C4；纯函数集，声明与实现同在 AnjiaoCore，C4273 约束）。
// 全部无状态、零随机、零副作用；公式 ↑ INT-ATTR-MOD / INT-RING-TIER，不重抄阈值。
#include "Services/AnjiaoAttributeRules.h"

namespace AnjiaoAttributeRules
{
	int32 AbilityModifierOf(int32 Score)
	{
		// 域下越界（<1）是数据错误；不设硬顶 ⇒ Score>30 不拦截、照常计算（↑ INT-ATTR-MOD）。
		checkf(Score >= 1, TEXT("API-CHR-002 AbilityModifierOf: Score=%d 低于值域下界 1（INT-ATTR-MOD）"), Score);

		const int32 Diff = Score - 10;
		int32 Quot = Diff / 2; // C++ 整数除法向零截断
		// 显式 floor：负奇数须再减 1（−9/2 截断 −4 → floor −5）。不用 FMath::DivideAndRoundDown（向零）。
		if (Diff < 0 && (Diff % 2) != 0)
		{
			--Quot;
		}
		return Quot;
	}

	FAnjiaoRingTierSplit GetRingTierSplit(int32 MaxSlotLevel)
	{
		// 本作最高 6 环；N≥1（无环位不是合法输入）。越界断言，不静默钳制。
		checkf(MaxSlotLevel >= 1 && MaxSlotLevel <= 6,
			TEXT("API-CHR-012 GetRingTierSplit: MaxSlotLevel=%d 越界 [1,6]（INT-RING-TIER）"), MaxSlotLevel);

		FAnjiaoRingTierSplit Split;
		Split.MaxSlotLevel = MaxSlotLevel;
		const int32 Half = MaxSlotLevel / 2; // ⌊N/2⌋（N≥1 ⇒ 非负，截断即 floor）
		Split.LowFrom = 1;
		Split.LowTo = Half;            // N=1 时 Half=0 ⇒ 偏低为空（LowTo<LowFrom）
		Split.HighFrom = Half + 1;     // 奇数多出的那一档归偏高（OPEN-0025 ✅）
		Split.HighTo = MaxSlotLevel;
		return Split;
	}

	int32 PointBuyCostOf(int32 Score)
	{
		// ↑ 需/12-character 3.1.2d 第 1 步累计消耗表 [已定]：8→0 … 13→5、14→7、15→9、16→11、17→14。
		// 8–13 每点 1；14–16 每点 2；17 一点 3（表尾跳档，逐字照表不推公式）。越界返回 −1（调用方拒绝）。
		if (Score < 8 || Score > 17)
		{
			return -1;
		}
		if (Score <= 13)
		{
			return Score - 8;
		}
		if (Score == 17)
		{
			return 14;
		}
		return 5 + (Score - 13) * 2;
	}

	bool ValidatePointBuy(const TMap<EAnjiaoAbility, int32>& Scores, int32 Budget, int32 MinScore, int32 MaxScore)
	{
		// 六项恰满（缺项即数据错误）；各项 ∈[MinScore,MaxScore]；累计消耗 ≤ 预算。
		if (Scores.Num() != 6)
		{
			return false;
		}
		int32 TotalCost = 0;
		for (EAnjiaoAbility Attr : { EAnjiaoAbility::STR, EAnjiaoAbility::DEX, EAnjiaoAbility::CON,
			EAnjiaoAbility::INT, EAnjiaoAbility::WIS, EAnjiaoAbility::CHA })
		{
			const int32* Score = Scores.Find(Attr);
			if (Score == nullptr || *Score < MinScore || *Score > MaxScore)
			{
				return false;
			}
			const int32 Cost = PointBuyCostOf(*Score);
			if (Cost < 0)
			{
				return false;
			}
			TotalCost += Cost;
		}
		return TotalCost <= Budget;
	}

	int32 MaxHpOf(int32 Level, int32 HpFixedPerLevel, int32 ConModifier, int32 StrModifier)
	{
		// ↑ 需/15-class 5.1 [已定]：1 级 = 2×固定值 + 体质调整值 + 力量调整值；
		// 2 级起每级增量 = 固定值 + 体质调整值 + 力量加成（力量加成 = max(0, floor(力量调整值/2))）。
		checkf(Level >= 1, TEXT("MaxHpOf: Level=%d < 1（等级合法域 ≥1）"), Level);
		if (Level < 1) { return 0; } // 测试捕获态守卫（生产已终止）
		const int32 StrBonusHalf = FMath::Max(0, StrModifier / 2); // 2 级起力量半值（负记 0）
		int32 Hp = 2 * HpFixedPerLevel + ConModifier + StrModifier; // 1 级
		for (int32 Lv = 2; Lv <= Level; ++Lv)
		{
			Hp += HpFixedPerLevel + ConModifier + StrBonusHalf;
		}
		return Hp;
	}
}