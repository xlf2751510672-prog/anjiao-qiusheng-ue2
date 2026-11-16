// Anjiao · DT_ClassCfg RowStruct（C8 实装 69-structs-progression-input §3.1；本层自有技术配置表）。
// 纪律：七类业务表里没有职业表，这是本表存在的唯一理由；字段名照 69 §3.1 列要点，
// 行值一律 ⛔OPEN-0008/OPEN-0019 由内容批次落表，本文件只有「列与类型」，零行值、零 SchemaVersion。
// 行组八类：CLASS-* / CLASS-CAP-* / XP-* / XP-SRC-* / FEATURE-* / STYLE-* / SUBCLASS-* / PROF-*（MASTERY-* 效果侧）。
// 缺被引用行 → SEQ-BOOT 断言报号（GWT-CLS-06）。比率类一律 int32 千分比定点（ADR-S-0012 D-3）。
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Data/AnjiaoCharacterEnums.h"
#include "Data/AnjiaoCombatEnums.h"
#include "Data/AnjiaoProgressionEnums.h"
#include "AnjiaoClsCfgRow.generated.h"

/**
 * DT_ClassCfg（69 §3.1，[契约已定] 形状）。行 ID 命名 CLS-<Kind>-<域>-<档>；改名即断链。
 * 十二职业逐行 + 经验曲线 + 七来源 + 战士能力 + 风格 + 子职 + 熟练 + 武器专精档位。
 * 先攻零行（⛔OPEN-0235 ✅已决）；子职具体分档 [待定] ⇒ 只留列不填档。
 */
USTRUCT(BlueprintType)
struct FAnjiaoClsCfgRow : public FTableRowBase
{
	GENERATED_BODY()

	/** 行 ID（快照索引键；例 CLS-CLASS-FIGHTER / CLS-XP-02 / CLS-FEATURE-SECOND-WIND）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ClsCfg")
	FName Id;

	/** CLASS-*：生命骰固定值（不掷骰，d6→4/d8→5/d10→6/d12→7；值归内容批次）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ClsCfg")
	int32 HpFixedPerLevel = 0;

	/** CLASS-*：施法者类别（行标签，不落盘；TYP-CASTER-KIND 四成员）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ClsCfg")
	EAnjiaoCasterKind CasterKind = EAnjiaoCasterKind::NONE;

	/** CLASS-*：施法属性（无施法属性 = STR 占位由 bHasCastingAbility 区分；值归内容批次）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ClsCfg")
	EAnjiaoAbility CastingAbility = EAnjiaoAbility::STR;

	/** CLASS-*：是否有施法属性（战士/野蛮人/武僧 = false）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ClsCfg")
	bool bHasCastingAbility = false;

	/** CLASS-*：12 级内最高环位（非施法者 = 0；值归内容批次）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ClsCfg")
	int32 MaxRing = 0;

	/** CLASS-*：子职是否授予施法（「否（可选子职获得）」注记落此列；具体分档 [待定]）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ClsCfg")
	bool bSubclassGrantsCasting = false;

	/** CLASS-CAP-*：等级上限（↑ INT-LEVEL-CAP 12；值归内容批次）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ClsCfg")
	int32 LevelCap = 0;

	/** XP-*：该级累计经验阈值（1→12 曲线；值 ⛔OPEN-0008）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ClsCfg")
	int32 XpThreshold = 0;

	/** XP-SRC-*：经验来源授予值（七来源；值 ⛔OPEN-0019 [初值]）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ClsCfg")
	int32 XpGrant = 0;

	/** XP-SRC-*：是否一次性来源（四条一次性走 GrantXpOnce + OnceXpKeys）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ClsCfg")
	bool bOnce = false;

	/** FEATURE-*：解锁等级（战士 1–12 级能力表；值 ⛔OPEN-0008）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ClsCfg")
	int32 UnlockLevel = 0;

	/** FEATURE-*：使用次数上限（回气/动作如潮/不屈 = 1；值 ⛔OPEN-0008）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ClsCfg")
	int32 UsesCap = 0;

	/** FEATURE-*：恢复节拍（长休/短休清零；TYP-REST-KIND B3 已建）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ClsCfg")
	EAnjiaoRestKind ResetOn = EAnjiaoRestKind::LONG;

	/** FEATURE-* / STYLE-*：效果贡献项池名（走 API-CHT-004/003；本表不写合成式）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ClsCfg")
	FName ContributionPool;

	/** FEATURE-* / STYLE-*：贡献项值（加值型整数 / 比率型千分比；值 ⛔OPEN-0008）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ClsCfg")
	int32 ContributionValue = 0;

	/** FEATURE-* / STYLE-*：贡献项类型（ADDITIVE / RATIO）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ClsCfg")
	EAnjiaoStackKind ContributionKind = EAnjiaoStackKind::ADDITIVE;

	/** STYLE-*：战斗风格可选职业（FName 行 ID；空 = 全职业）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ClsCfg")
	FName ClassRowId;

	/** SUBCLASS-*：所属职业行 ID。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ClsCfg")
	FName ParentClassRowId;

	/** SUBCLASS-*：四档解锁位（3/6/9/12；具体分档 [待定] ⇒ 只留列）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ClsCfg")
	int32 SubclassTierLevel = 0;

	/** SUBCLASS-*：能力行 ID 集（FEATURE-* 行）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ClsCfg")
	TArray<FName> FeatureRowIds;

	/** PROF-*：各职业可选集（空 = 全职业可选；技能清单本体需求层未给整表 ⇒ 只留行 ID 形状）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ClsCfg")
	TArray<FName> ProficiencyOptions;

	/** MASTERY-*：武器专精档位序（INT-WEAPON-DICE 八档 1d4→…→3d6；+1 档进一位到顶不再升）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ClsCfg")
	int32 MasteryDiceStep = 0;

	/** 逐行需求层出处（需/15-class 5.1~5.4 / INT-LEVEL-CAP / OPEN-0019），使表值可机械审计。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ClsCfg")
	FString SourceRef;
};