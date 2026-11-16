// Anjiao · MOD-CLS 成长纯函数集（C8；API-CLS-001/003/004/006/007/008/009/013 求值半边）。
// 落点说明（同 AnjiaoStackRules / 25-class §4 修正注）：ANJIAOCORE_API 导出的自由函数必须在导出模块内实现
// （跨模块定义触发 MSVC C4273）；本函数集无状态、零 Sim 依赖，声明与实现同落 AnjiaoCore。
// 纪律：以入参接事实（FAnjiaoClsProgression + 配置行），不持 World/Actor 引用；
//       加值转调 AnjiaoStackRules::ProficiencyBonusOf（零第二处实现，GWT-CLS-03）；
//       只出贡献项不出最终值（GWT-CLS-08）；零随机/零 HP 写/零先攻（⛔OPEN-0235）。
// 行值经入参传入（DT_ClassCfg 行），本函数集不读表资产、不填 ⛔ 值。
#pragma once

#include "CoreMinimal.h"
#include "Data/AnjiaoClsCfgRow.h"
#include "State/AnjiaoSaveSectionProgression.h"
#include "State/AnjiaoProgressionState.h"
#include "State/AnjiaoCombatState.h"

namespace AnjiaoClsRules
{
	/**
	 * API-CLS-001：等级读数（LevelCap 查 CLASS-CAP-* 行、XpToNext = 下一级阈值 − XpTotal，均现算）。
	 * ClassRowId 空（未创建）⇒ 断言；CapRow/XpNextRow 缺行 ⇒ 断言报 OPEN-0008。封顶时 XpToNext = 0。
	 */
	ANJIAOCORE_API FAnjiaoLevelReadout GetLevelReadout(const FAnjiaoClsProgression& Prog,
		const FAnjiaoClsCfgRow* CapRow, const FAnjiaoClsCfgRow* XpNextRow);

	/**
	 * API-CLS-002 求值半边：给定当前 XpTotal 与授予量，算新等级与连升级数（查 XP-* 阈值行集）。
	 * XpRows 按级升序（CLS-XP-01..12）；封顶后不再涨（bCapReached）。零写入（写入在组件）。
	 */
	ANJIAOCORE_API void EvaluateLevelUp(int32 XpTotal, int32 LevelCap,
		TConstArrayView<const FAnjiaoClsCfgRow*> XpRows, int32& OutNewLevel, int32& OutLevelsGained, bool& OutbCapReached);

	/** API-CLS-003：每级 HP 固定值纯查表（生命骰不掷骰）；ClassRow 缺行 ⇒ 断言报 OPEN-0008。 */
	ANJIAOCORE_API int32 HpFixedPerLevel(const FAnjiaoClsCfgRow* ClassRow);

	/** API-CLS-004：熟练加值（转调 API-CHT-002，零第二处实现）。 */
	ANJIAOCORE_API int32 GetProficiencyBonus(int32 Level);

	/**
	 * API-CLS-009：施法者类别读数（Kind/MaxRing/CastingAbility 查 CLASS-* 行；行标签不落盘）。
	 * ClassRow 缺行 ⇒ 断言报 OPEN-0008。
	 */
	ANJIAOCORE_API FAnjiaoCasterReadout GetCasterReadout(const FAnjiaoClsCfgRow* ClassRow);

	/**
	 * API-CLS-009：半施法者取整规则形状（↑ INT-HALF-CASTER：减半后四舍五入、至少 0、12 级内最高 3 环）。
	 * 入参 = 全施法者同等级数量（由 B11 MOD-MGC 提供，本组不反向依赖）；入参负 ⇒ 断言 + 返回 0。
	 */
	ANJIAOCORE_API int32 HalfCasterRings(int32 FullCasterEquivalentLevel);

	/**
	 * API-CLS-006：单能力读数（UsesCap 查 FEATURE-* 行、UsesRemaining = Cap − Spent 现算）。
	 * FeatureRow 缺行 ⇒ 断言报 OPEN-0008；未解锁（UnlockLevel > Level）⇒ 断言。
	 */
	ANJIAOCORE_API FAnjiaoFeatureReadout GetFeatureReadout(const FAnjiaoClsProgression& Prog,
		const FAnjiaoClsCfgRow* FeatureRow);

	/**
	 * API-CLS-007：战斗风格贡献项（只出 TYP-STACK-CONTRIBUTION，不注入；未选风格返回空集）。
	 * StyleRow 缺行 ⇒ 断言报 OPEN-0008。防御→AC 池 / 攻击→攻击骰池 / 双武器→副手池（池名 [技术值]）。
	 */
	ANJIAOCORE_API TArray<FAnjiaoStackContribution> GetStyleContributions(const FAnjiaoClsProgression& Prog,
		const FAnjiaoClsCfgRow* StyleRow);

	/**
	 * API-CLS-013：攻击间隔 RATIO 型一项（5 级 −30% / 11 级替换 −50%，↑ 需/13-combat 2.3.4）。
	 * 未达替换档 ⇒ 返回空贡献（Value=0 哨兵，调用方判 SourceId 空）；比率值走 FEATURE-* 行（千分比）。
	 * 只出贡献项，最终间隔由 API-INP-001 经 API-CHT-003 合成（OPEN-0237 ✅）。
	 */
	ANJIAOCORE_API FAnjiaoStackContribution GetAttackIntervalContribution(const FAnjiaoClsProgression& Prog,
		const FAnjiaoClsCfgRow* ExtraAttackRow, const FAnjiaoClsCfgRow* ImprovedRow);

	/**
	 * 武器专精 +1 档求值（✅OPEN-0236，INT-WEAPON-DICE 八档 1d4→1d6→1d8→1d10→1d12→2d6→2d8→3d6）。
	 * 入参当前档序（0 基）⇒ 进一位，到顶（7 = 3d6）不再升。MasteryRow 缺行 ⇒ 断言报 OPEN-0236/0008。
	 * 不得借用生物体型骰梯（ADR-S-0016 否决项 F）。返回新档序。
	 */
	ANJIAOCORE_API int32 EvaluateMasteryStep(int32 CurrentStep, const FAnjiaoClsCfgRow* MasteryRow);
}