// Anjiao · UI 意图载荷（C12 实装 73-structs-ui-settings §2.2；定义体在 30-CONTRACT/41）。
// 三条硬纪律（ARC-OWNERSHIP D-3 · ADR-S-0021 D-2）：① 意图是临时 USTRUCT，一律不落盘、不进任何 RUN-*；
// ② 身份只用 FName 行 ID + int64 实例号 + 既有枚举（FString 仅玩家自定义槽名 DisplayName）；
// ③ 载荷只带「要做哪件事 + 目标是谁」，零秒数、零判定结论、零派生数值（保费/惩罚/点购消耗/HP 预览一律权威回流）。
// 发布方恒为 MOD-UI（AnjiaoPresentation）；订阅方是模拟层权威，转调既有写入口/权威时序，本组零新写入口。
#pragma once

#include "CoreMinimal.h"
#include "Data/AnjiaoUiEnums.h"
#include "Data/AnjiaoCharacterEnums.h"
#include "Data/AnjiaoItemEnums.h"
#include "Data/AnjiaoDunEnums.h"
#include "Data/AnjiaoSaveEnums.h"
#include "State/AnjiaoWorldState.h"
#include "AnjiaoUiState.generated.h"

/** TYP-UI-ACTION-INTENT（EVT-UI-001）。形状同 TYP-ACTION-INTENT（69 §2.3），零秒数。→ 采集侧 API-INP-001。 */
USTRUCT(BlueprintType)
struct FAnjiaoUiActionIntent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	FName ActionRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	int64 TargetInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	FAnjiaoCellKey TargetCell;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	int64 HeldItemInstanceId = 0;
};

/** TYP-UI-DUNGEON-INTENT（EVT-UI-002）。零保费。→ MOD-DUN API-DUN-008/001/003。 */
USTRUCT(BlueprintType)
struct FAnjiaoUiDungeonIntent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	EAnjiaoUiDungeonKind Kind = EAnjiaoUiDungeonKind::QUOTE;

	/** 仅 ENTER 用；≤2 件（上限由 MOD-DUN 准入校验，本载荷不预判）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	TArray<int64> InsuredEquipmentIds;
};

/** TYP-UI-DEATH-INTENT（EVT-UI-003）。零惩罚金额。→ MOD-DUN（SEQ-EXTRACT）API-DUN-004。 */
USTRUCT(BlueprintType)
struct FAnjiaoUiDeathIntent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	EAnjiaoDeathChoice Choice = EAnjiaoDeathChoice::LOAD_RECENT;
};

/** TYP-UI-SAVE-INTENT（EVT-UI-004）。→ MOD-SAV API-SAV-003/004。 */
USTRUCT(BlueprintType)
struct FAnjiaoUiSaveIntent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	EAnjiaoUiSaveKind Kind = EAnjiaoUiSaveKind::SAVE_MANUAL;

	/** 仅 SAVE_MANUAL 用（玩家自定义槽名，唯一允许的 FString 身份）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	FString DisplayName;

	/** 仅 LOAD_SLOT 用。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	int32 SlotId = 0;
};

/** TYP-UI-SWAP-INTENT（EVT-UI-005）。→ MOD-ITEM API-ITEM-020 → API-INP-001 → API-ITEM-007/008。 */
USTRUCT(BlueprintType)
struct FAnjiaoUiSwapIntent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	EAnjiaoSlot Slot = EAnjiaoSlot::MAIN;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	int64 InstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	bool bUnequip = false;
};

/** TYP-UI-CREATE-INTENT（EVT-UI-006，B15）。零点购消耗值、零 HP/AC 预览。→ AnjiaoGame SEQ-CHAR-CREATE。 */
USTRUCT(BlueprintType)
struct FAnjiaoUiCreateIntent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	EAnjiaoUiCreateKind Kind = EAnjiaoUiCreateKind::NEW_GAME;

	/** 点购结果（六项基础值）；预算/消耗校验归创建链与 API-CHR-003，本载荷只带玩家选定值。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	TMap<EAnjiaoAbility, int32> BaseScores;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	FName ClassRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	TArray<FName> ProficiencyRowIds;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	FName FightingStyleRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	EAnjiaoDifficulty Difficulty = EAnjiaoDifficulty::HARDCORE;
};

/** TYP-UI-REST-INTENT（EVT-UI-007，B15）。零时长、零恢复量。→ MOD-CHR SEQ-REST。 */
USTRUCT(BlueprintType)
struct FAnjiaoUiRestIntent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	EAnjiaoRestKind RestKind = EAnjiaoRestKind::SHORT;

	/** 仅短休用：是否消耗一颗生命骰（玩家决定）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	bool bSpendHitDie = false;
};

/** TYP-UI-ALLOCATE-INTENT（EVT-UI-008，B15）。零调整值、零剩余点预算。→ MOD-CHR API-CHR-003。 */
USTRUCT(BlueprintType)
struct FAnjiaoUiAllocateIntent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	EAnjiaoAbility Attr = EAnjiaoAbility::STR;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	int32 NewScore = 0;
};
