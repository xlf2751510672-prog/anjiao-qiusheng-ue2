// Anjiao · 成长侧查询值与事件载荷（C8 实装 69-structs-progression-input §2.3；一律不落盘）。
// 纪律：RUN-CLS-PROGRESSION 事实面已在 AnjiaoSaveSectionProgression.h（C7 建形状，FAnjiaoClsProgression）；
// 本文件只放派生读数与事件载荷（持久化 N）。字段名照 69 §2.3 / 30-CONTRACT/38 §3，不自造。
// 派生量零落盘（GWT-CLS-01）：LevelCap/XpToNext/ProficiencyBonus/CasterKind/MaxRing/FeatureUsesRemaining 不入 RUN-*。
#pragma once

#include "CoreMinimal.h"
#include "Data/AnjiaoCharacterEnums.h"
#include "Data/AnjiaoProgressionEnums.h"
#include "State/AnjiaoCombatState.h"
#include "AnjiaoProgressionState.generated.h"

/** TYP-LEVEL-READOUT（69 §2.3，API-CLS-001）。LevelCap/XpToNext 派生现算。 */
USTRUCT(BlueprintType)
struct FAnjiaoLevelReadout
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Progression")
	FName ClassRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Progression")
	int32 Level = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Progression")
	int32 LevelCap = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Progression")
	int32 XpTotal = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Progression")
	int32 XpToNext = 0;
};

/** TYP-CASTER-READOUT（69 §2.3，API-CLS-009）。Kind 行标签查表；MaxRing 派生；半施法者取整只出规则形状。 */
USTRUCT(BlueprintType)
struct FAnjiaoCasterReadout
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Progression")
	EAnjiaoCasterKind Kind = EAnjiaoCasterKind::NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Progression")
	int32 MaxRing = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Progression")
	EAnjiaoAbility CastingAbility = EAnjiaoAbility::STR;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Progression")
	bool bSubclassGrantsCasting = false;
};

/** TYP-FEATURE-READOUT（69 §2.3，API-CLS-006）。UsesCap/UsesRemaining 派生现算。 */
USTRUCT(BlueprintType)
struct FAnjiaoFeatureReadout
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Progression")
	FName FeatureRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Progression")
	int32 UsesSpent = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Progression")
	int32 UsesCap = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Progression")
	int32 UsesRemaining = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Progression")
	EAnjiaoRestKind ResetOn = EAnjiaoRestKind::LONG;
};

/** TYP-XP-GRANT-OUTCOME（69 §2.3，API-CLS-002）。bAlreadyGranted 为 GrantXpOnce 幂等短路标志。 */
USTRUCT(BlueprintType)
struct FAnjiaoXpGrantOutcome
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Progression")
	int32 XpGranted = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Progression")
	FName SourceRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Progression")
	int32 LevelsGained = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Progression")
	bool bCapReached = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Progression")
	bool bAlreadyGranted = false;
};

/** TYP-LEVEL-CHANGED（38 §3，EVT-CLS-001）。只带事实 + 绝对时刻，不带派生上限；每升一级恰一条。 */
USTRUCT(BlueprintType)
struct FAnjiaoLevelChangedEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Progression")
	int32 OldLevel = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Progression")
	int32 NewLevel = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Progression")
	int32 XpTotal = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Progression")
	int64 AtSimSeconds = 0;
};

/** TYP-FEATURE-RESET（38 §3，EVT-CLS-002）。休息种类 + 被清零行 ID 集 + 绝对时刻；每次休息恰一条。 */
USTRUCT(BlueprintType)
struct FAnjiaoFeatureResetEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Progression")
	EAnjiaoRestKind RestKind = EAnjiaoRestKind::LONG;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Progression")
	TArray<FName> ResetFeatureRowIds;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Progression")
	int64 AtSimSeconds = 0;
};