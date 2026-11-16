// Anjiao · MOD-CLS 成长契约接口（C8 实装 30-CONTRACT/38 CLS 半边；API-CLS-001~013 + EVT-CLS-001/002）。
// 纯虚接口跨模块不加 ANJIAOCORE_API（构造/析构内联，避 dllimport 链接错；同 C7 IAnjiaoSaveBridge 手法）。
// 实现唯一在 AnjiaoSim（UAnjiaoProgressionComponent + AnjiaoClsRules）；注入点唯一在装配根 AnjiaoGame（D-7）。
// 纪律：成长面只存事实（RUN-CLS-PROGRESSION），派生量零落盘；加值转调 API-CHT-002，本接口零第二处实现；
//       可分配点只经 API-CHR-014 请求（writer MOD-CHR）；零随机/零 HP 写/零先攻（⛔OPEN-0235）。
#pragma once

#include "CoreMinimal.h"
#include "Data/AnjiaoCharacterEnums.h"
#include "State/AnjiaoProgressionState.h"
#include "State/AnjiaoCombatState.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoLevelChangedSignature, const FAnjiaoLevelChangedEvent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoFeatureResetSignature, const FAnjiaoFeatureResetEvent&);

class IAnjiaoClsApi
{
public:
	virtual ~IAnjiaoClsApi() = default;

	// ---- 等级与经验（38 §2.1） ----

	/** API-CLS-001：等级读数（LevelCap/XpToNext 现算）。幂等无副作用。 */
	virtual FAnjiaoLevelReadout GetLevelReadout() const = 0;

	/** API-CLS-002：可重复来源授予 XP（非幂等；同一击杀沿只准调一次）。跨阈值连升多级，每级一条沿 + 请求加点。 */
	virtual FAnjiaoXpGrantOutcome GrantXp(FName SourceRowId, int32 Times) = 0;

	/** API-CLS-002：一次性来源授予 XP（幂等；键已在 OnceXpKeys ⇒ 零授予零写入零沿）。 */
	virtual FAnjiaoXpGrantOutcome GrantXpOnce(FName SourceRowId, FName OnceKey) = 0;

	/** API-CLS-003：每级 HP 固定值纯查表（生命骰不掷骰）。静态语义，经实例转发 AnjiaoClsRules。 */
	virtual int32 HpFixedPerLevel(FName ClassRowId) const = 0;

	// ---- 熟练与施法者类别（38 §2.2） ----

	/** API-CLS-004：熟练加值（转调 API-CHT-002 ProficiencyBonusOf(Level)，零第二处实现）。 */
	virtual int32 GetProficiencyBonus() const = 0;

	/** API-CLS-004：是否熟练某行。 */
	virtual bool IsProficient(FName ProficiencyRowId) const = 0;

	/** API-CLS-009：施法者类别读数（Kind 行标签查表 + MaxRing 派生）。 */
	virtual FAnjiaoCasterReadout GetCasterReadout() const = 0;

	/** API-CLS-010：写熟练选择集（创建时与升级窗口可调；含未登记行整批拒绝；同集合短路）。 */
	virtual bool SetProficiencies(TConstArrayView<FName> RowIds) = 0;

	/** API-CLS-010：读熟练选择集。 */
	virtual TArray<FName> GetProficiencyRows() const = 0;

	// ---- 一次性选定（38 §2.3） ----

	/** API-CLS-005：选子职（Lv3；选定终身不可改，第二次短路 false）。 */
	virtual bool SelectSubclass(FName SubclassRowId) = 0;

	/** API-CLS-005：选战斗风格（Lv1；选定终身不可改）。 */
	virtual bool SelectFightingStyle(FName StyleRowId) = 0;

	/** API-CLS-005：选武器专精（Lv12；只写选择，效果侧经 API-CLS-008 求值）。 */
	virtual bool SelectWeaponMastery(FName MasteryRowId) = 0;

	/** API-CLS-008：武器专精选择（只回选了哪一行；空选择合法）。 */
	virtual FName GetWeaponMasterySelection() const = 0;

	// ---- 职业能力与次数（38 §2.4） ----

	/** API-CLS-006：单能力读数（UsesCap/UsesRemaining 现算）。 */
	virtual FAnjiaoFeatureReadout GetFeatureReadout(FName FeatureRowId) const = 0;

	/** API-CLS-006：已解锁能力集（解锁等级 ≤ Level）。 */
	virtual TArray<FAnjiaoFeatureReadout> GetUnlockedFeatures() const = 0;

	/** API-CLS-012：消耗一次能力（已用次数 ++；效果本体不在本模块）。未解锁/次数耗尽 ⇒ false。 */
	virtual bool SpendFeatureUse(FName FeatureRowId) = 0;

	/** API-CLS-011：按恢复节拍清零能力次数（幂等；每次休息恰一条沿）。触发点归 B15 休息链。 */
	virtual void ResetFeatureUses(EAnjiaoRestKind RestKind) = 0;

	// ---- 贡献项出口（38 §2.5，只出贡献项不出最终值） ----

	/** API-CLS-007：战斗风格三类贡献项（防御 AC / 攻击骰 / 双武器；未选风格返回空集）。 */
	virtual TArray<FAnjiaoStackContribution> GetStyleContributions() const = 0;

	/** API-CLS-013：攻击间隔 RATIO 型一项（5 级 −30% / 11 级替换 −50%；不出最终间隔）。 */
	virtual FAnjiaoStackContribution GetAttackIntervalContribution() const = 0;

	// ---- 事件订阅口（38 §3；唯一发布点 MOD-CLS） ----

	/** EVT-CLS-001：每升一级恰一条（可分配点不走本沿，直接调 API-CHR-014）。 */
	virtual FAnjiaoLevelChangedSignature& OnLevelChanged() = 0;

	/** EVT-CLS-002：每次休息恰一条。 */
	virtual FAnjiaoFeatureResetSignature& OnFeatureUsesReset() = 0;
};