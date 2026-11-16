// Anjiao · 输入侧查询值与事件载荷（C8 实装 69-structs-progression-input §2.3；一律不落盘）。
// 纪律：RUN-INP-ACTION-GATE 事实面已在 AnjiaoSaveSectionProgression.h（C7 建形状，FAnjiaoInpActionGate）；
// 本文件只放派生读数与事件载荷（持久化 N）。字段名照 69 §2.3 / 30-CONTRACT/40 §3，不自造。
// 派生量零落盘（GWT-INP-03）：ActionLockState/CombatState/bStandStillSatisfied/CooldownRemaining/RemainingRatio 不入 RUN-*。
// 意图载荷零秒数、零判定结论（ADR-S-0003 D-1）：时长一律由门控查表。
#pragma once

#include "CoreMinimal.h"
#include "Data/AnjiaoProgressionEnums.h"
#include "Data/AnjiaoCombatEnums.h"
#include "State/AnjiaoWorldState.h"
#include "AnjiaoInputState.generated.h"

/** TYP-ACTION-INTENT（69 §2.3，采集侧→门控侧唯一入参）。零秒数、零判定结论。 */
USTRUCT(BlueprintType)
struct FAnjiaoActionIntent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Input")
	FName ActionRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Input")
	int64 TargetInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Input")
	FAnjiaoCellKey TargetCell;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Input")
	int64 HeldItemInstanceId = 0;
};

/** TYP-ACTION-QUOTE（69 §2.3，API-INP-001 准入报价）。CooldownEndSimSeconds 冷却截止绝对秒（OPEN-0237 ✅已决，C8 写入）。 */
USTRUCT(BlueprintType)
struct FAnjiaoActionQuote
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Input")
	bool bAllowed = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Input")
	FName BlockReasonRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Input")
	int64 ExecEndSimSeconds = -1;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Input")
	int64 CooldownEndSimSeconds = -1;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Input")
	bool bStandStillRequired = false;
};

/** TYP-ACTION-LOCK-READOUT（69 §2.3，API-INP-003）。State 派生；RemainingRatioPermille 千分比定点。 */
USTRUCT(BlueprintType)
struct FAnjiaoActionLockReadout
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Input")
	EAnjiaoActionLockState State = EAnjiaoActionLockState::IDLE;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Input")
	FName ActiveActionRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Input")
	int64 ExecEndSimSeconds = -1;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Input")
	int32 RemainingRatioPermille = 0;
};

/** TYP-STAND-STILL-READOUT（69 §2.3，API-INP-004）。bSatisfied 派生；边界 ⛔OPEN-0024。 */
USTRUCT(BlueprintType)
struct FAnjiaoStandStillReadout
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Input")
	bool bStandingStill = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Input")
	int64 StandStillSinceSimSeconds = -1;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Input")
	int32 RequiredDurationSimSeconds = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Input")
	bool bSatisfied = false;
};

/** TYP-COMBAT-STATE-READOUT（69 §2.3，API-INP-005 完整判据）。State 派生；SinceSimSeconds = 进入锚点；bBlocksSave 派生。 */
USTRUCT(BlueprintType)
struct FAnjiaoCombatStateReadout
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Input")
	EAnjiaoCombatState State = EAnjiaoCombatState::OUT_OF_COMBAT;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Input")
	int64 SinceSimSeconds = -1;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Input")
	bool bBlocksSave = false;
};

/** TYP-ACTION-LOCK-CHANGED（40 §3，EVT-INP-001）。只带身份 + 态 + 绝对时刻 + 理由行 ID，不带判定过程。 */
USTRUCT(BlueprintType)
struct FAnjiaoActionLockChangedEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Input")
	FName ActionRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Input")
	EAnjiaoActionLockState OldState = EAnjiaoActionLockState::IDLE;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Input")
	EAnjiaoActionLockState NewState = EAnjiaoActionLockState::IDLE;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Input")
	int64 AtSimSeconds = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Input")
	FName ReasonRowId;
};

/** TYP-COMBAT-STATE-CHANGED（40 §3，EVT-INP-002）。新旧态 + 绝对时刻；完整判据三锚点 + 脱战。 */
USTRUCT(BlueprintType)
struct FAnjiaoCombatStateChangedEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Input")
	EAnjiaoCombatState OldState = EAnjiaoCombatState::OUT_OF_COMBAT;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Input")
	EAnjiaoCombatState NewState = EAnjiaoCombatState::OUT_OF_COMBAT;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Input")
	int64 AtSimSeconds = 0;
};