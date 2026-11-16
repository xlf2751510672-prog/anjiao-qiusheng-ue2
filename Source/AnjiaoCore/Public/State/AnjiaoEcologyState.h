// Anjiao · 生态侧查询值与事件载荷（C10 实装 68-structs-ecology §2.3；一律不落盘）。
// 纪律：RUN-ECO-POPULATION 事实面已在 AnjiaoSaveSectionWorld.h（C7 建形状，FAnjiaoEcoPopulation）；
// 本文件只放派生读数与事件载荷（持久化 N）。字段名照 68 §2.3 / 30-CONTRACT/37，不自造。
// 派生量零落盘（GWT-ECO-04）：CarcassStage/RemainingRatio/IsDepleted/IsAtCap/PopulationCap/
// RespawnRemaining/IsGatherable/ThermalBand/DeathSimSeconds 不入 RUN-*。
#pragma once

#include "CoreMinimal.h"
#include "Data/AnjiaoEcoEnums.h"
#include "Data/AnjiaoContentEnums.h"
#include "Data/AnjiaoContentRows.h"
#include "State/AnjiaoWorldState.h"
#include "AnjiaoEcologyState.generated.h"

/** TYP-CARCASS-READOUT（68 §2.3，API-ECO-005）。阶段与剩余比例 = f(now, Deadline, span) 纯派生。 */
USTRUCT(BlueprintType)
struct FAnjiaoCarcassReadout
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	int64 InstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	FName RowId;

	/** 四阶段派生（查 CORPSE-STAGE-* 行）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	EAnjiaoCarcassStage Stage = EAnjiaoCarcassStage::FRESH;

	/** 剩余比例千分比（(Deadline − now) ÷ span；白骨件可为负，不钳制）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	int32 RemainingRatioPermille = 0;

	/** 腐坏绑定截止绝对秒（RUN-SPOILAGE 只读转交）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	int64 DeadlineSimSeconds = 0;

	/** 是否取空（骨架仍在，产出已尽；派生）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	bool bEmptied = false;

	/** 肉类标签是否已转污物（腐坏阶段处理时读判定，不是阶段字段）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	bool bMeatTainted = false;
};

/** TYP-CARCASS-SETTLE（68 §2.3，API-ECO-CARCASS 回报）。副作用只有发沿 + 回报。 */
USTRUCT(BlueprintType)
struct FAnjiaoCarcassSettle
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	int64 InstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	FName RowId;

	/** 结算前阶段（到期沿载荷用）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	EAnjiaoCarcassStage StageBefore = EAnjiaoCarcassStage::FRESH;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	int64 AtSimSeconds = 0;
};

/** TYP-TRAIL-EFFECT（68 §2.3，API-ECO-TRAIL）。SC 合计消费 API-ITEM-009，系数走 TRAIL-* 行。 */
USTRUCT(BlueprintType)
struct FAnjiaoTrailEffect
{
	GENERATED_BODY()

	/** 追踪距离（米）= 基准索敌 ×(1 + ScTotal × 系数)。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	double TrailDistanceMeters = 0.0;

	/** 夜间遭遇相对修正（千分比）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	int32 NightEncounterModifierPermille = 0;

	/** 是否掠食者（派生；仅主动/夜行敌对掠食者受 SC 调制；筛选 ⛔INT-HOSTILITY FName 占位）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	bool bPredator = false;
};

/** TYP-THERMAL-DEMAND（68 §2.3，API-ECO-THERMAL）。CW/WP 合计消费 API-ITEM-010；环境需求档走 THERMAL-* 行。 */
USTRUCT(BlueprintType)
struct FAnjiaoThermalDemand
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	int32 CwTotal = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	int32 WpTotal = 0;

	/** 环境 CW 需求档（群系+昼夜+天气合成；天气输入未立项 ⇒ 接缝）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	int32 CwDemand = 0;

	/** 环境 WP 需求档（首版只做「湿透 → CW 归零」形状）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	int32 WpDemand = 0;

	/** 缺口 = CwDemand − CwTotal（派生；失温档判定读 THERMAL-BAND-* 行）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	int32 CwGap = 0;
};

/** TYP-GATHER-RESULT（68 §2.3，API-ECO-GATHER 回报）。 */
USTRUCT(BlueprintType)
struct FAnjiaoGatherResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	bool bSucceeded = false;

	/** 失败原因行 ID（成功 = NAME_None）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	FName FailReasonRowId;

	/** 产出清单（已入库；数量/概率读 TYP-CREATURE-ROW）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	TArray<FAnjiaoItemAmount> Outputs;

	/** 刀具品质档（复用 TYP-QUALITY；DT3 唯一 +1 档）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	EAnjiaoQuality Quality = EAnjiaoQuality::NORMAL;

	/** 体力消耗（经 API-CHR-009 回报）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	int32 VigorCost = 0;

	/** 是否连根（资源消失不再生）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	bool bUprooted = false;
};

/** TYP-GATHER-NODE-READOUT（68 §2.3，API-ECO-009）。可采 = now ≥ RegenDeadline（派生）。 */
USTRUCT(BlueprintType)
struct FAnjiaoGatherNodeReadout
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	FName NodeRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	bool bGatherable = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	int64 RegenDeadlineSimSeconds = 0;

	/** 产出预览（查 TYP-CREATURE-ROW，不定义值）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	TArray<FAnjiaoItemAmount> Preview;
};

/** TYP-POPULATION-READOUT 逐物种条目（68 §2.3，API-ECO-001）。上限/枯竭派生不落盘。 */
USTRUCT(BlueprintType)
struct FAnjiaoSpeciesReadout
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	FName CreatureRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	int32 CurrentCount = 0;

	/** 上限派生（查 SPAWN-* 行）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	int32 Cap = 0;

	/** 枯竭派生（now < DepletionEndSimSeconds）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	bool bDepleted = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	int64 RespawnDeadlineSimSeconds = -1;
};

/** TYP-POPULATION-READOUT（68 §2.3，API-ECO-001）。 */
USTRUCT(BlueprintType)
struct FAnjiaoPopulationReadout
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	FAnjiaoChunkKey ChunkKey;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	TArray<FAnjiaoSpeciesReadout> Species;
};

/** TYP-ECO-DAILY-OUTCOME（68 §2.3，S5 回报）。 */
USTRUCT(BlueprintType)
struct FAnjiaoEcoDailyOutcome
{
	GENERATED_BODY()

	/** 补算项数（经 CARCASS/008 同一入口）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	int32 ResettledCount = 0;

	/** 再生节点推进数。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	int32 RegenAdvancedCount = 0;

	/** 枯竭恢复数。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	int32 DepletionRecoveredCount = 0;

	/** 未完成项数（回报 S8）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	int32 UnsettledCount = 0;
};

/** TYP-CARCASS-SETTLED（37 §3，EVT-ECO-001）。逐项各发一条，快进不合并；中间阶段沿不发。 */
USTRUCT(BlueprintType)
struct FAnjiaoCarcassSettledEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	int64 InstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	FName RowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	EAnjiaoCarcassStage StageBefore = EAnjiaoCarcassStage::FRESH;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	int64 AtSimSeconds = 0;
};

/** TYP-POPULATION-DEPLETED（37 §3，EVT-ECO-002）。同一区块快进中只发最终一条。 */
USTRUCT(BlueprintType)
struct FAnjiaoPopulationDepletedEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	FAnjiaoChunkKey ChunkKey;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	FName CreatureRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	int64 DepletionEndSimSeconds = 0;
};

/** TYP-CREATURE-AGGRO（37 §3，EVT-ECO-003，B14 新增）。只带事实，不带追踪距离/伤害。 */
USTRUCT(BlueprintType)
struct FAnjiaoCreatureAggroEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	int64 CreatureInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	FName CreatureRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	int64 TargetCharacterInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ecology")
	int64 AtSimSeconds = 0;
};