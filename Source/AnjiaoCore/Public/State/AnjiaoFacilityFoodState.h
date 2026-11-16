// Anjiao · 设施与食物查询读数 / 事件载荷（C9；67-structs-facility §2.7，一律不落盘）。
// 三条硬纪律：USTRUCT 不含 AActor/TObjectPtr；逻辑实体只用 FName 行 ID + int64 实例号；派生量不落盘。
// 持久化事实只在 AnjiaoSaveSectionFacility.h（#13/#14 面，C7 已建形状）；本文件全部是临时读数。
// 事件载荷只带身份 + 数值 + 绝对时刻，不带「该怎么反应」与派生上限（36 §5 / 39 §3 发布纪律）。
#pragma once

#include "CoreMinimal.h"
#include "State/AnjiaoWorldState.h"
#include "State/AnjiaoCharacterState.h"
#include "State/AnjiaoCombatState.h"
#include "Data/AnjiaoContentRows.h"
#include "Data/AnjiaoContentEnums.h"
#include "Data/AnjiaoFacilityFoodEnums.h"
#include "AnjiaoFacilityFoodState.generated.h"

// ============================================================ 设施侧读数（MOD-BLD）

/** TYP-PLACE-CHECK（API-BLD-001）。逐格冲突清单 + 可放判定；预览零扣料零占用。 */
USTRUCT(BlueprintType)
struct FAnjiaoPlaceCheck
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	bool bCanPlace = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	TArray<FAnjiaoCellKey> ConflictingCells;
};

/** TYP-BUILD-QUOTE（API-BLD-002/003/004/006）。新建与升级同一报价口；拆除三模式同形。 */
USTRUCT(BlueprintType)
struct FAnjiaoBuildQuote
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	TArray<FAnjiaoItemAmount> Materials;

	/** 工时（绝对模拟秒口径；经 API-WRL-007 换算）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int32 WorkSeconds = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int32 VigorCost = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int32 HungerCost = 0;

	/** 工时 ≥ 阈值才可分段（↑ 需/21-building 第 3.4 节）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	bool bSegmentable = false;

	/** 升级时同类递增项恒不生效（↑ 需/21-building 第 3.3 节）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	bool bIncrementExempt = false;

	/** 报价是否成立（缺行/不可放/前置不足 = false + 理由行 ID）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	bool bValid = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	FName FailReasonRowId;
};

/** 损耗层 L3 逐维度读数（当前值 + 档 + 触发标签；上限与档边界派生）。 */
USTRUCT(BlueprintType)
struct FAnjiaoFacilityWearReadout
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	FName DimensionRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int32 CurrentValue = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int32 CycleCount = 0;

	/** 档名（查 WEAR-L3-* 行；派生不落盘）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	FName Band;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	EAnjiaoWearTrigger Trigger = EAnjiaoWearTrigger::PER_PERIOD_DAY;

	/** 是否已衰减到行声明的停产档（HALTED 守卫输入）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	bool bHaltedBand = false;
};

/** TYP-FACILITY-READOUT（API-BLD-008）。状态档派生；L2 余量 = 燃料实例 Quantity 派生。 */
USTRUCT(BlueprintType)
struct FAnjiaoFacilityReadout
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int64 FacilityInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	FName RowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	EAnjiaoFacilityState State = EAnjiaoFacilityState::UNDER_CONSTRUCTION;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	EAnjiaoFacilityTier Tier = EAnjiaoFacilityTier::T0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	TArray<FAnjiaoFacilityWearReadout> WearDimensions;

	/** 损耗层 L2 槽余量（派生：燃料实例 Quantity；空槽 = 0 ⇒ 停产守卫）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int32 FuelRemaining = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int64 FuelSlotItemInstanceId = 0;

	/** 在建剩余秒（派生：BuildDeadline − now；不在建 = 0）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int64 BuildRemainingSeconds = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	bool bIsRubble = false;
};

/** 生产槽读数（逐槽：配方行 + 完成绝对秒 + 剩余派生 + 投入清单）。 */
USTRUCT(BlueprintType)
struct FAnjiaoProductionSlotReadout
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int32 SlotIndex = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	FName RecipeRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int64 CompleteSimSeconds = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int64 RemainingSeconds = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	TArray<FAnjiaoItemAmount> InputPlan;
};

/** TYP-PRODUCTION-READOUT（API-BLD-009/011/012/013）。逐槽读数 + 并行槽数上限。 */
USTRUCT(BlueprintType)
struct FAnjiaoProductionReadout
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int64 FacilityInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	TArray<FAnjiaoProductionSlotReadout> Slots;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int32 ParallelSlotCap = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	bool bSuccess = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	FName FailReasonRowId;
};

/** TYP-SLOWDOWN-READOUT（API-BLD-015）。只出来源行 ID 与宿主容器行清单；倍率值零字段（OPEN-0231/0232）。 */
USTRUCT(BlueprintType)
struct FAnjiaoSlowdownReadout
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int64 FacilityInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	FName SlowdownSourceRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	TArray<FName> ContainerRowIds;
};

/** TYP-INGREDIENT-USED（扣料计划的一项：容器行 + 物品实例号 + 数量）。 */
USTRUCT(BlueprintType)
struct FAnjiaoIngredientUsed
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	FName ContainerRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int64 ItemInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int32 Count = 0;

	/** 物料行 ID（对账与退还用；与实例 RowId 同值冗余，载荷自带身份）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	FName ItemRowId;
};

/** TYP-RECOVERY-OUTCOME（API-BLD-017）。回收产出清单（行值 ⛔OPEN-0008）。 */
USTRUCT(BlueprintType)
struct FAnjiaoRecoveryOutcome
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	TArray<FAnjiaoItemAmount> Recovered;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	bool bSuccess = false;
};

/** TYP-MEDICAL-READOUT（API-BLD-020）。只读产能；效果侧零字段（OPEN-0233）。 */
USTRUCT(BlueprintType)
struct FAnjiaoMedicalReadout
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int64 FacilityInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	TArray<FName> CraftableRecipeRowIds;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int32 CycleSeconds = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int32 ParallelSlotCap = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	EAnjiaoDrive Drive = EAnjiaoDrive::MANPOWER;
};

/** TYP-BLD-DAILY-OUTCOME（S3）。补算项数 + L3 推进维度数 + 未完成项数。 */
USTRUCT(BlueprintType)
struct FAnjiaoBldDailyOutcome
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int32 SettledExpiryCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int32 WearDimensionsAdvanced = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int32 UnsettledCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int32 FuelTaxDeducted = 0;
};

/** TYP-ASSESS-OUTCOME（S6）。F 档双因子与住所品质的输入面读数（结论归 MOD-ECON，B12）。 */
USTRUCT(BlueprintType)
struct FAnjiaoAssessOutcome
{
	GENERATED_BODY()

	/** 第一因子：占地格合计（↑ INT-FOOTPRINT）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int32 TotalOccupiedCells = 0;

	/** 第二因子：设施 Tier 等级总和。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int32 TotalTierSum = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int32 FacilityCount = 0;

	/** 住所品质输入（LIVING 类件数；结论归 B12）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int32 LivingQualityInput = 0;
};

// ============================================================ 食物侧读数（MOD-FOOD）

/** TYP-MONOTONY（单调读数：连续次数 + 千分比系数 + 档；系数派生不落盘）。 */
USTRUCT(BlueprintType)
struct FAnjiaoMonotonyReadout
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int32 ConsecutiveCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int32 FactorPermille = 1000;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	EAnjiaoMonotonyTier Tier = EAnjiaoMonotonyTier::N1;
};

/** TYP-MEAL-VALUE（API-FOOD-006 一餐求值；基准直接读 TYP-FOOD-ROW 两列，公式不重算）。 */
USTRUCT(BlueprintType)
struct FAnjiaoMealValue
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int32 HungerRecover = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int32 SanityRecover = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int32 HpRecover = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	FAnjiaoMonotonyReadout Monotony;

	/** 增益请求行 ID 清单（空集合法；增益位面归 B11，本批只出行 ID 转交）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	TArray<FName> BuffRequestRowIds;

	/** 溢出浪费量（如实报数，不设过饱态）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int32 OverflowWaste = 0;

	/** 保质期基准（游戏日；经 API-WRL-007 换算绝对秒）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int32 ShelfLifeDays = 0;
};

/** TYP-CRAFT-SCAN（API-FOOD-001）。逐食谱 (行 ID, 高亮档, 缺项清单)。 */
USTRUCT(BlueprintType)
struct FAnjiaoCraftScanEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	FName RecipeRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	EAnjiaoCraftHighlight Highlight = EAnjiaoCraftHighlight::BLOCKED;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	TArray<FName> MissingItemRowIds;
};

USTRUCT(BlueprintType)
struct FAnjiaoCraftScan
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int64 FacilityInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	TArray<FAnjiaoCraftScanEntry> Entries;
};

/** TYP-CRAFT-QUOTE（API-FOOD-002）。逐料需求 + 扣料来源计划（一次算出）+ 节拍时长 + 预计恢复。 */
USTRUCT(BlueprintType)
struct FAnjiaoCraftQuote
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	TArray<FAnjiaoItemAmount> Requirements;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	TArray<FAnjiaoIngredientUsed> DeductionPlan;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int64 CycleSeconds = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	FAnjiaoMealValue EstimatedMeal;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	bool bValid = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	FName FailReasonRowId;
};

/** TYP-CRAFT-COMMIT-REPORT（API-FOOD-003 回报；与事件载荷刻意不同名）。 */
USTRUCT(BlueprintType)
struct FAnjiaoCraftCommitReport
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int64 FacilityInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int32 SlotIndex = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	TArray<FAnjiaoItemAmount> Deducted;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	bool bSuccess = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	FName FailReasonRowId;
};

/** TYP-CRAFT-CANCEL-REPORT（API-FOOD-004 回报）。 */
USTRUCT(BlueprintType)
struct FAnjiaoCraftCancelReport
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int64 FacilityInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int32 SlotIndex = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	TArray<FAnjiaoItemAmount> Refunded;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	bool bSuccess = false;
};

/** TYP-CRAFT-COLLECT-REPORT（API-FOOD-005 回报）。 */
USTRUCT(BlueprintType)
struct FAnjiaoCraftCollectReport
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int64 FacilityInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int32 SlotIndex = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	TArray<int64> ProductInstanceIds;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	bool bBurnt = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	FAnjiaoMealValue Meal;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	bool bSuccess = false;
};

/** TYP-PREPROCESS-READINESS（API-FOOD-008）。零新增持久化字段（已做 = 实例 RowId 比对）。 */
USTRUCT(BlueprintType)
struct FAnjiaoPreprocessItem
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int64 InstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	EAnjiaoPreprocessKind Kind = EAnjiaoPreprocessKind::RINSE;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	bool bDone = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	FName ConsequenceRowId;
};

USTRUCT(BlueprintType)
struct FAnjiaoPreprocessReadiness
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	TArray<FAnjiaoPreprocessItem> Items;
};

/** TYP-INGEST-QUOTE（API-FOOD-009）。时长档 + 预计恢复 + 风险档 + 是否撑胀。 */
USTRUCT(BlueprintType)
struct FAnjiaoIngestQuote
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	EAnjiaoIngestSize Size = EAnjiaoIngestSize::NORMAL;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int64 ActionSeconds = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	FAnjiaoMealValue EstimatedMeal;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	EAnjiaoRiskTier RiskTier = EAnjiaoRiskTier::SAFE;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	bool bWouldSatiety = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	bool bValid = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	FName FailReasonRowId;
};

/** TYP-INGEST-OUTCOME（API-FOOD-010 六件事逐项回报）。 */
USTRUCT(BlueprintType)
struct FAnjiaoIngestOutcome
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int32 ConsumedCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int32 HungerAfter = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int32 SanityDelta = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	FAnjiaoDiceResult RiskRoll;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	bool bRiskHit = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int32 PoisonDamage = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	bool bSatiety = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int64 SatietyExpireSimSeconds = -1;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	bool bSuccess = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	FName FailReasonRowId;
};

/** TYP-INGEST-INTERRUPT（API-FOOD-011）。打断的食物损失与理智惩罚。 */
USTRUCT(BlueprintType)
struct FAnjiaoIngestInterrupt
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int32 FoodLost = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int32 SanityPenalty = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	bool bSuccess = false;
};

/** 饱腹面板的逐道单调读数（行 ID + 次数 + 派生系数；不引 RUN 面结构）。 */
USTRUCT(BlueprintType)
struct FAnjiaoMonotonyPanelEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	FName RecipeRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int32 ConsecutiveCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int32 FactorPermille = 1000;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	EAnjiaoMonotonyTier Tier = EAnjiaoMonotonyTier::N1;
};

/** TYP-SATIETY-READOUT（API-FOOD-012）。全派生；撑胀不占本模块字段。 */
USTRUCT(BlueprintType)
struct FAnjiaoSatietyReadout
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int32 CurrentHunger = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	EAnjiaoIngestSize SuggestedSize = EAnjiaoIngestSize::NORMAL;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	bool bSatiety = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int64 SatietyExpireSimSeconds = -1;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	TArray<FAnjiaoMonotonyPanelEntry> MonotonyEntries;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int32 LastOverflowWaste = 0;
};

/** TYP-FRESHNESS-READOUT（API-FOOD-014）。层与剩余比例现算；剧毒是派生 bool 不占层位。 */
USTRUCT(BlueprintType)
struct FAnjiaoFreshnessReadout
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int64 InstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	EAnjiaoFoodLayer Layer = EAnjiaoFoodLayer::FRESH;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int32 RemainingRatioPermille = 1000;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int64 DeadlineSimSeconds = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	bool bToxic = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	bool bHasBinding = false;
};

/** TYP-SPOILAGE-SETTLE（API-FOOD-013）。结算事实回报。 */
USTRUCT(BlueprintType)
struct FAnjiaoSpoilageSettle
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int64 InstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	EAnjiaoFoodLayer LayerBefore = EAnjiaoFoodLayer::FRESH;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	bool bSettled = false;
};

/** TYP-DAILY-OUTCOME（S2）。补算项数 + 未完成项数 + 库存只减不增断言结果。 */
USTRUCT(BlueprintType)
struct FAnjiaoFoodDailyOutcome
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int32 SettledCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int32 UnsettledCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	bool bInventoryNonIncreasing = true;
};

/** TYP-HUNGER-BAND-EFFECTS（API-FOOD-015）。三类贡献项（不含扣血；归零扣 HP 归 MOD-CHR→MOD-CHT）。 */
USTRUCT(BlueprintType)
struct FAnjiaoHungerBandEffects
{
	GENERATED_BODY()

	/** ① 体力恢复倍率（千分比定点 → API-CHR-009）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int32 VigorRegenPermille = 1000;

	/** ② 理智连锁（池=生理、模式=SUSTAINED、SourceId=HUNGER-BAND → API-CHR-010）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	FAnjiaoSanityContribution SanityContribution;

	/** ③ 环位闸门位（→ MOD-MGC，B11 消费）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	bool bRingGateBlocked = false;
};

/** TYP-METABOLISM-PARAMS（API-FOOD-016）。四参数纯出口（不计账；计账唯一在 API-CHR-DAILY）。 */
USTRUCT(BlueprintType)
struct FAnjiaoMetabolismParams
{
	GENERATED_BODY()

	/** 基础日代谢量（点/游戏日；↑ INT-HUNGER-RATE）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int32 BaseDaily = 0;

	/** 昼夜分账比（千分比定点：昼占比；夜 = 1000 − 昼）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int32 DaySharePermille = 1000;

	/** 长休倍率（千分比定点；长休期间代谢 × 此值）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int32 LongRestMultPermille = 1000;

	/** 单日总消耗封顶（点）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int32 DailyCap = 0;
};

// ============================================================ 事件载荷（八条，一律不落盘）

/** EVT-BLD-001 OnFacilityStateChanged（SM-FACILITY-STATE 跨档沿，唯一发布点）。 */
USTRUCT(BlueprintType)
struct FAnjiaoFacilityStateChangedEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int64 FacilityInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	FName RowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	EAnjiaoFacilityState PrevState = EAnjiaoFacilityState::UNDER_CONSTRUCTION;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	EAnjiaoFacilityState NewState = EAnjiaoFacilityState::UNDER_CONSTRUCTION;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int64 AtSimSeconds = 0;
};

/** EVT-BLD-002 OnBuildFinished（落成事实）。 */
USTRUCT(BlueprintType)
struct FAnjiaoBuildFinishedEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int64 FacilityInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	FName RowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	EAnjiaoFacilityTier Tier = EAnjiaoFacilityTier::T0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int64 AtSimSeconds = 0;
};

/** EVT-BLD-003 OnProductionCompleted（产出事实，逐项各发一条，快进不合并）。 */
USTRUCT(BlueprintType)
struct FAnjiaoProductionCompletedEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int64 FacilityInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	FName RecipeRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	TArray<int64> ProductInstanceIds;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int64 AtSimSeconds = 0;
};

/** EVT-BLD-004 OnFacilityWearBandChanged（损耗层 L3 跨档沿，只发沿不发每次推进）。 */
USTRUCT(BlueprintType)
struct FAnjiaoFacilityWearChangedEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int64 FacilityInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	FName DimensionRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	FName PrevBand;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	FName NewBand;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Facility")
	int64 AtSimSeconds = 0;
};

/** EVT-FOOD-001 OnCraftCollected（取菜事实，发在取菜那一次调用，不发在出菜时刻）。 */
USTRUCT(BlueprintType)
struct FAnjiaoCraftCollectedEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int64 FacilityInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	FName RecipeRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	TArray<int64> ProductInstanceIds;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	bool bBurnt = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int64 AtSimSeconds = 0;
};

/** EVT-FOOD-002 OnFoodSpoiled（腐坏到期沿，逐项各发一条；临期沿不发）。 */
USTRUCT(BlueprintType)
struct FAnjiaoFoodSpoiledEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int64 InstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	FName RowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	EAnjiaoFoodLayer LayerBefore = EAnjiaoFoodLayer::FRESH;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int64 AtSimSeconds = 0;
};

/** EVT-FOOD-003 OnMealIngested（进食事实，不带结算结果——恢复量是 API-CHR-008 的返回值）。 */
USTRUCT(BlueprintType)
struct FAnjiaoMealIngestedEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int64 InstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	FName RecipeRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	EAnjiaoRiskTier RiskTier = EAnjiaoRiskTier::SAFE;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	bool bSatiety = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int64 AtSimSeconds = 0;
};

/** EVT-FOOD-004 OnMonotonyTierChanged（单调计数跨档沿）。 */
USTRUCT(BlueprintType)
struct FAnjiaoMonotonyChangedEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	FName RecipeRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int32 PrevCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int32 NewCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Food")
	int64 AtSimSeconds = 0;
};