// Anjiao · MOD-CLS 成长纯函数集实现（C8；API-CLS-001/003/004/006/007/009/013 求值半边）。
// 全库唯一成长求值点；零随机、零副作用、零状态、零 HP 写（INV-01/02）。
// 加值转调 AnjiaoStackRules::ProficiencyBonusOf（GWT-CLS-03）；只出贡献项不出最终值（GWT-CLS-08）。
#include "Services/AnjiaoClsRules.h"
#include "Services/AnjiaoStackRules.h"
#include "Algo/Sort.h"

namespace AnjiaoClsRules
{
	FAnjiaoLevelReadout GetLevelReadout(const FAnjiaoClsProgression& Prog,
		const FAnjiaoClsCfgRow* CapRow, const FAnjiaoClsCfgRow* XpNextRow)
	{
		checkf(!Prog.ClassRowId.IsNone(),
			TEXT("[Anjiao] API-CLS-001: ClassRowId 为空（角色未创建，SEQ-CHAR-CREATE 归 B15）"));
		checkf(CapRow != nullptr,
			TEXT("[Anjiao] API-CLS-001 OPEN-0008: DT_ClassCfg 缺 CLASS-CAP-* 行（等级上限禁猜值）"));
		FAnjiaoLevelReadout Out;
		Out.ClassRowId = Prog.ClassRowId;
		Out.Level = Prog.Level;
		Out.XpTotal = Prog.XpTotal;
		if (CapRow != nullptr)
		{
			Out.LevelCap = CapRow->LevelCap;
		}
		// 封顶 ⇒ XpToNext = 0；否则 = 下一级阈值 − 当前累计（派生现算，不落盘）。
		if (CapRow != nullptr && Prog.Level >= CapRow->LevelCap)
		{
			Out.XpToNext = 0;
		}
		else if (XpNextRow != nullptr)
		{
			Out.XpToNext = FMath::Max(0, XpNextRow->XpThreshold - Prog.XpTotal);
		}
		else
		{
			checkf(false,
				TEXT("[Anjiao] API-CLS-001 OPEN-0008: DT_ClassCfg 缺 XP-* 阈值行（距下一级还需禁猜值）"));
		}
		return Out;
	}

	void EvaluateLevelUp(int32 XpTotal, int32 LevelCap,
		TConstArrayView<const FAnjiaoClsCfgRow*> XpRows, int32& OutNewLevel, int32& OutLevelsGained, bool& OutbCapReached)
	{
		// XpRows 须按级升序（CLS-XP-01..12）；阈值单调递增。封顶后不再涨。
		OutNewLevel = 1;
		OutLevelsGained = 0;
		OutbCapReached = false;
		for (const FAnjiaoClsCfgRow* Row : XpRows)
		{
			if (Row == nullptr)
			{
				continue; // 捕获态守卫
			}
			// 行 ID 末两位 = 级（CLS-XP-<级>）；阈值达成 ⇒ 该级已到。
			const FString Id = Row->Id.ToString();
			const int32 RowLevel = FCString::Atoi(*Id.Right(2));
			if (RowLevel <= 1)
			{
				continue; // 1 级阈值 0，起点
			}
			if (XpTotal >= Row->XpThreshold && RowLevel <= LevelCap)
			{
				if (RowLevel > OutNewLevel)
				{
					OutLevelsGained += RowLevel - OutNewLevel;
					OutNewLevel = RowLevel;
				}
			}
		}
		OutbCapReached = (OutNewLevel >= LevelCap);
	}

	int32 HpFixedPerLevel(const FAnjiaoClsCfgRow* ClassRow)
	{
		checkf(ClassRow != nullptr,
			TEXT("[Anjiao] API-CLS-003 OPEN-0008: DT_ClassCfg 缺 CLASS-* 行（每级 HP 固定值禁猜值）"));
		if (ClassRow == nullptr) { return 0; } // 捕获态守卫
		return ClassRow->HpFixedPerLevel;
	}

	int32 GetProficiencyBonus(int32 Level)
	{
		// 转调 API-CHT-002（全库唯一加值实现，GWT-CLS-03）；本函数零第二处公式。
		return AnjiaoStackRules::ProficiencyBonusOf(Level);
	}

	FAnjiaoCasterReadout GetCasterReadout(const FAnjiaoClsCfgRow* ClassRow)
	{
		checkf(ClassRow != nullptr,
			TEXT("[Anjiao] API-CLS-009 OPEN-0008: DT_ClassCfg 缺 CLASS-* 行（施法者类别禁猜值）"));
		FAnjiaoCasterReadout Out;
		if (ClassRow != nullptr)
		{
			Out.Kind = ClassRow->CasterKind;
			Out.MaxRing = ClassRow->MaxRing;
			Out.CastingAbility = ClassRow->CastingAbility;
			Out.bSubclassGrantsCasting = ClassRow->bSubclassGrantsCasting;
		}
		return Out;
	}

	int32 HalfCasterRings(int32 FullCasterEquivalentLevel)
	{
		// ↑ INT-HALF-CASTER：减半后四舍五入、至少 0、12 级内最高 3 环。
		checkf(FullCasterEquivalentLevel >= 0,
			TEXT("[Anjiao] API-CLS-009: 全施法者同等级数量 %d < 0（入参由 B11 提供）"), FullCasterEquivalentLevel);
		if (FullCasterEquivalentLevel < 0) { return 0; } // 捕获态守卫
		// 四舍五入 = floor(x/2 + 0.5) = (x + 1) / 2（整型，x ≥ 0）。
		const int32 Rings = (FullCasterEquivalentLevel + 1) / 2;
		return FMath::Clamp(Rings, 0, 3);
	}

	FAnjiaoFeatureReadout GetFeatureReadout(const FAnjiaoClsProgression& Prog,
		const FAnjiaoClsCfgRow* FeatureRow)
	{
		checkf(FeatureRow != nullptr,
			TEXT("[Anjiao] API-CLS-006 OPEN-0008: DT_ClassCfg 缺 FEATURE-* 行（能力次数禁猜值）"));
		FAnjiaoFeatureReadout Out;
		if (FeatureRow == nullptr) { return Out; } // 捕获态守卫
		checkf(FeatureRow->UnlockLevel <= Prog.Level,
			TEXT("[Anjiao] API-CLS-006: 能力 '%s' 未解锁（UnlockLevel=%d > Level=%d）"),
			*FeatureRow->Id.ToString(), FeatureRow->UnlockLevel, Prog.Level);
		Out.FeatureRowId = FeatureRow->Id;
		const int32* Spent = Prog.FeatureUses.Find(FeatureRow->Id);
		Out.UsesSpent = Spent ? *Spent : 0;
		Out.UsesCap = FeatureRow->UsesCap;
		Out.UsesRemaining = FMath::Max(0, FeatureRow->UsesCap - Out.UsesSpent);
		Out.ResetOn = FeatureRow->ResetOn;
		return Out;
	}

	TArray<FAnjiaoStackContribution> GetStyleContributions(const FAnjiaoClsProgression& Prog,
		const FAnjiaoClsCfgRow* StyleRow)
	{
		TArray<FAnjiaoStackContribution> Out;
		if (Prog.FightingStyleRowId.IsNone())
		{
			return Out; // 未选风格 ⇒ 空集（合法，38 §2.5 失败语义）
		}
		checkf(StyleRow != nullptr,
			TEXT("[Anjiao] API-CLS-007 OPEN-0008: DT_ClassCfg 缺 STYLE-* 行 '%s'（风格贡献项禁猜值）"),
			*Prog.FightingStyleRowId.ToString());
		if (StyleRow == nullptr) { return Out; } // 捕获态守卫
		FAnjiaoStackContribution Item;
		Item.Pool = StyleRow->ContributionPool;
		Item.Kind = StyleRow->ContributionKind;
		Item.Value = StyleRow->ContributionValue;
		Item.SourceId = StyleRow->Id;
		Out.Add(MoveTemp(Item));
		return Out;
	}

	FAnjiaoStackContribution GetAttackIntervalContribution(const FAnjiaoClsProgression& Prog,
		const FAnjiaoClsCfgRow* ExtraAttackRow, const FAnjiaoClsCfgRow* ImprovedRow)
	{
		// 11 级替换 5 级（不叠加，↑ 需/15-class 5.4）；取已达档的较高者。
		const FAnjiaoClsCfgRow* Active = nullptr;
		if (ImprovedRow != nullptr && Prog.Level >= ImprovedRow->UnlockLevel)
		{
			Active = ImprovedRow;
		}
		else if (ExtraAttackRow != nullptr && Prog.Level >= ExtraAttackRow->UnlockLevel)
		{
			Active = ExtraAttackRow;
		}
		FAnjiaoStackContribution Out;
		if (Active == nullptr)
		{
			return Out; // 未达替换档 ⇒ 空贡献（SourceId 空，调用方判）
		}
		Out.Pool = FName(TEXT("ATTACK_INTERVAL")); // 池名 [技术值]：攻击间隔比率同池（记回执）
		Out.Kind = EAnjiaoStackKind::RATIO;
		Out.Value = Active->ContributionValue; // 千分比（−30% ⇒ 700；值走表 ⛔OPEN-0008）
		Out.SourceId = Active->Id;
		return Out;
	}

	int32 EvaluateMasteryStep(int32 CurrentStep, const FAnjiaoClsCfgRow* MasteryRow)
	{
		// INT-WEAPON-DICE 八档（0 基 0..7）；+1 档进一位，到顶（7 = 3d6）不再升。
		checkf(MasteryRow != nullptr,
			TEXT("[Anjiao] API-CLS-008 OPEN-0236/OPEN-0008: DT_ClassCfg 缺 MASTERY-* 行（武器专精档位禁猜值）"));
		if (MasteryRow == nullptr) { return CurrentStep; } // 捕获态守卫
		constexpr int32 MaxStep = 7; // 3d6 封顶（八档 0..7）
		checkf(CurrentStep >= 0 && CurrentStep <= MaxStep,
			TEXT("[Anjiao] API-CLS-008: 武器专精档序 %d 越界（合法域 0..7，INT-WEAPON-DICE）"), CurrentStep);
		if (CurrentStep < 0 || CurrentStep > MaxStep) { return CurrentStep; }
		return FMath::Min(CurrentStep + MasteryRow->MasteryDiceStep, MaxStep);
	}
}