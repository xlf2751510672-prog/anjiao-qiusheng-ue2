// Anjiao · SEC-FACILITY(#13) + SEC-FOOD(#14) 存档面载荷（C7 实装 67-structs-facility §2.1~2.6）。
// 面按 writer 分册（#13 四节点 writer MOD-BLD / #14 两节点 writer MOD-FOOD，ADR-S-0014 D-5）。
// 三条硬纪律：USTRUCT 不含 AActor/TObjectPtr；逻辑实体只用 FName 行 ID + int64 实例号；派生量不落盘。
// 字段名逐一照 67，不自造。SchemaVersion 是全局版本冗余校验副本（MOD-SAV 盖章/自检，不参与迁移分派）。
// C7 只建形状 + 迁移 + 接缝：writer 宿主归 C9（MOD-BLD/MOD-FOOD），本批无写入方。
#pragma once

#include "CoreMinimal.h"
#include "State/AnjiaoWorldState.h"
#include "Data/AnjiaoContentRows.h"
#include "AnjiaoSaveSectionFacility.generated.h"

// ============================================================ #13 SEC-FACILITY（一面四节点 + 设施发号器）

/** TYP-FACILITY-ENTRY（67 §2.1）。逐件一条；残骸不删（清理后才移除整条）。 */
USTRUCT(BlueprintType)
struct FAnjiaoFacilityEntry
{
	GENERATED_BODY()

	/** 唯一身份（不是数组下标、不是格键——格键无法表达同一件的两个生命周期阶段）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Facility")
	int64 FacilityInstanceId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Facility")
	FName RowId;

	/** 占地格键（键形状来自 API-WRL-011；判定不在 MOD-WRL）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Facility")
	TArray<FAnjiaoCellKey> OccupiedCells;

	/** 升级线内档位（升级是事实、落盘；同类递增项 N 由现存实例数现算）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Facility")
	EAnjiaoFacilityTier Tier = EAnjiaoFacilityTier::T0;

	/** 在建截止绝对模拟秒；哨兵 = 不在建（已落成）。不存累计工时/剩余量。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Facility")
	int64 BuildDeadlineSimSeconds = -1;

	/** 是否已被砸为残骸（事实不是派生；落成且非残骸 = 运行态守卫前提）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Facility")
	bool IsRubble = false;

	/** 损耗层 L2 燃料/耗材槽指向的物品实例号；哨兵 = 空槽 ⇒ 停产派生态。槽内余量 = 该实例 Quantity（派生）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Facility")
	int64 FuelSlotItemInstanceId = 0;
};

/** RUN-FACILITY-INSTANCE（67 §2.1）。设施身份唯一事实源 + 设施发号器（与 SEC-ITEM.NextInstanceId 两台互不共用）。 */
USTRUCT(BlueprintType)
struct FAnjiaoFacilityInstances
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Facility")
	TArray<FAnjiaoFacilityEntry> Instances;

	/** World 级单调发号器；必须落盘、读档逐字恢复，MOD-SAV 禁重算（D-10）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Facility")
	int64 NextFacilityInstanceId = 1;

	/** 全局版本冗余校验副本（一面四节点只此一处，随实例面盖章，74 §3.1）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Facility")
	int32 SchemaVersion = 0;
};

/** TYP-PRODUCTION-SLOT（67 §2.2）。非料理生产链槽。 */
USTRUCT(BlueprintType)
struct FAnjiaoProductionSlot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Facility")
	int32 SlotIndex = 0;

	/** 在做的配方/产业行 ID；哨兵 = 空槽。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Facility")
	FName RecipeRowId;

	/** 周期完成绝对模拟秒（同刻向 RUN-EXPIRY-QUEUE 投 EXP-PRODUCTION）；进度/剩余派生。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Facility")
	int64 CompleteSimSeconds = 0;

	/** 已扣投入清单（取消退还 + INV-04 净产出等式左端）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Facility")
	TArray<FAnjiaoItemAmount> InputPlan;
};

/**
 * [技术值] TMap 值包装（UHT 限制：TMap 值不能直接是 TArray，须 USTRUCT）。
 * 字段名 SlotSets/Entries 照 67 不变，值类型加一层包装（内含 Slots 数组）；记 C7 回执。
 */
USTRUCT(BlueprintType)
struct FAnjiaoProductionSlotSet
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Facility")
	TArray<FAnjiaoProductionSlot> Slots;
};

/** RUN-FACILITY-SLOTS（67 §2.2）。键 = FacilityInstanceId；空槽 = 键缺席或条目缺席。 */
USTRUCT(BlueprintType)
struct FAnjiaoFacilitySlots
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Facility")
	TMap<int64, FAnjiaoProductionSlotSet> SlotSets;
};

/** TYP-FACILITY-DECAY（67 §2.4）。损耗层 L3 逐维度一条；维度集合随设施条目增删（不硬编码）。 */
USTRUCT(BlueprintType)
struct FAnjiaoFacilityDecay
{
	GENERATED_BODY()

	/** WEAR-L3-* 行 ID（成员名不是枚举）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Facility")
	FName DimensionRowId;

	/** 该维度当前值；上限与档位边界一律派生（查 WEAR-L3-* 行）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Facility")
	int32 CurrentValue = 0;

	/** 已推进次数（按次失效/按批重养的维度靠它判；事实不是派生）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Facility")
	int32 CycleCount = 0;

	/** 仅 PER_PERIOD_DAY 一类维度使用；哨兵 = 其余三类（一律不投到期项）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Facility")
	int64 NextDueSimSeconds = -1;
};

/** [技术值] TMap 值包装（UHT 限制；同 FAnjiaoProductionSlotSet，记 C7 回执）。 */
USTRUCT(BlueprintType)
struct FAnjiaoFacilityDecaySet
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Facility")
	TArray<FAnjiaoFacilityDecay> Decays;
};

/** RUN-FACILITY-WEAR（67 §2.4）。键 = FacilityInstanceId；每件有哪些维度由行决定。 */
USTRUCT(BlueprintType)
struct FAnjiaoFacilityWear
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Facility")
	TMap<int64, FAnjiaoFacilityDecaySet> Entries;
};

/** TYP-STORAGE-HOST（67 §2.5）。只答「哪件设施是哪几个容器的宿主」；内容在 RUN-INVENTORY（writer MOD-ITEM）。 */
USTRUCT(BlueprintType)
struct FAnjiaoStorageHost
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Facility")
	int64 FacilityInstanceId = 0;

	/** 该设施提供的容器行 ID（扣料族序由 STORAGE-ORDER-* 行给，「最近」现算，不落盘位次）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Facility")
	TArray<FName> ContainerRowIds;

	/** 腐坏减缓来源行 ID（空 = 无减缓；非空而倍率缺行 → 断言报 OPEN-0231/0232，本层不存倍率值）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Facility")
	FName SlowdownSourceRowId;
};

/** RUN-FACILITY-STORAGE（67 §2.5）。逐仓储设施一条。 */
USTRUCT(BlueprintType)
struct FAnjiaoFacilityStorage
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Facility")
	TArray<FAnjiaoStorageHost> Hosts;
};

// ============================================================ #14 SEC-FOOD（一面两节点，writer MOD-FOOD）

/** TYP-CRAFT-SLOT（67 §2.3）。料理出锅槽；与生产槽形状同族但互不共用（writer 分家）。 */
USTRUCT(BlueprintType)
struct FAnjiaoCraftSlot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Food")
	int32 SlotIndex = 0;

	/** 在做的食谱行 ID；哨兵 = 空槽。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Food")
	FName RecipeRowId;

	/** 出菜绝对模拟秒（「可取」与「焦糊」都是派生读数 ⇒ 本节点不投到期项、不发沿事件）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Food")
	int64 ReadySimSeconds = 0;

	/** 取消时原额退还的依据（扣料来源容器序不在此存）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Food")
	TArray<FAnjiaoItemAmount> RefundPlan;
};

/** [技术值] TMap 值包装（UHT 限制；同 FAnjiaoProductionSlotSet，记 C7 回执）。 */
USTRUCT(BlueprintType)
struct FAnjiaoCraftSlotSet
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Food")
	TArray<FAnjiaoCraftSlot> Slots;
};

/** RUN-CRAFT-SLOTS（67 §2.3）。键 = FacilityInstanceId。 */
USTRUCT(BlueprintType)
struct FAnjiaoCraftSlots
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Food")
	TMap<int64, FAnjiaoCraftSlotSet> SlotSets;
};

/** TYP-MONOTONY-ENTRY（67 §2.6）。只有吃过的料理才有条目；条目永不因归零而删除。 */
USTRUCT(BlueprintType)
struct FAnjiaoMonotonyEntry
{
	GENERATED_BODY()

	/** 与键同值冗余存一份（TMap 遍历顺序不保证，载荷需自带身份）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Food")
	FName RecipeRowId;

	/** 上次食用绝对模拟秒（窗口判定 = now − 本字段 与 MONOTONY-* 行窗口值比较）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Food")
	int64 LastIngestSimSeconds = 0;

	/** 连续食用次数（系数与档一律派生；不计入项由 MONOTONY-* FLAG 行表达，不是代码分支）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Food")
	int32 ConsecutiveCount = 0;
};

/** RUN-FOOD-MONOTONY（67 §2.6）。键 = 食谱行 ID。 */
USTRUCT(BlueprintType)
struct FAnjiaoFoodMonotony
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Food")
	TMap<FName, FAnjiaoMonotonyEntry> Entries;
};