// Anjiao · MOD-ITEM 运行时状态与查询/事件载荷（C6；字段名照 60-DATA-MODEL/66 §2，不得自造）。
// 三条硬纪律（同 62/65）：① 存档载荷 USTRUCT 不含 AActor/TObjectPtr；② 逻辑实体与内容行只用 FName 行 ID
// （实例身份 = int64 InstanceId，禁数组下标）；③ 派生量不落盘（ADR-S-0011 D-7）。
// 五个 RUN 面持久化 Y（C7 汇总）；查询值与事件载荷一律 N。SchemaVersion 是全局版本冗余校验副本
// （MOD-SAV 写入盖章/读档自检，不参与迁移分派，ADR-S-0013 D-1）。
#pragma once

#include "CoreMinimal.h"
#include "Data/AnjiaoItemEnums.h"
#include "Data/AnjiaoCharacterEnums.h"
#include "State/AnjiaoCharacterState.h"
#include "State/AnjiaoCombatState.h"
#include "State/AnjiaoWorldState.h"
#include "AnjiaoItemState.generated.h"

// ============================================================ §2.1 RUN-ITEM-INSTANCE（持久化 Y）

/** TYP-ITEM-ENTRY：逐件一条；损毁件不删（损毁不等于消失）。有品质或耐久的类别 Quantity 恒 1。 */
USTRUCT(BlueprintType)
struct FAnjiaoItemEntry
{
	GENERATED_BODY()

	/** 唯一身份（不是数组下标）。发号器 World 级单调递增。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	int64 InstanceId = 0;

	/** 内容行 ID（业务表行）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	FName RowId;

	/** 件数（堆叠计数）；有品质或耐久的类别恒为 1（逐件不合并）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	int32 Quantity = 1;

	/** 四档品质；无品质类别填该内容行的常量档。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	EAnjiaoQuality Quality = EAnjiaoQuality::NORMAL;

	/** 百分比轴当前值；上限不落盘（类别基准×材质系数×品质系数×维修衰减，四项全现算）。唯一 writer API-ITEM-011。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	int32 CurrentDura = 0;

	/** 已维修次数；上限衰减档由它查 REPAIR-* 行（只落「修过几次」）。B8 执行侧回写。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	int32 RepairCount = 0;

	/** 次数轴计数（⛔OPEN-0230：规则与 N 无定义体 ⇒ 只留字段，缺 TOOL-WEAR-* 行即断言报号，不猜 N）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	int32 ToolUseCount = 0;

	/** 保养到期绝对模拟秒；-1 = 无绑定（[技术值]，不用 0——0 是合法时刻）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	int64 MaintNextDueSimSeconds = -1;

	/** 涂层/毒/油生效期到期绝对模拟秒；-1 = 无绑定（同上）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	int64 CoatingNextDueSimSeconds = -1;
};

/** RUN-ITEM-INSTANCE：逐件身份唯一事实源。NextInstanceId 必须落盘、读档逐字恢复（禁重算，GWT-ITEM-06）。 */
USTRUCT(BlueprintType)
struct FAnjiaoItemInstances
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	TArray<FAnjiaoItemEntry> Instances;

	/** World 级单调发号器（MOD-ITEM 发号处唯一 writer；MOD-SAV 读档逐字回填不重算）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	int64 NextInstanceId = 1;

	/** 全局版本冗余校验副本（MOD-SAV 盖章/自检）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	int32 SchemaVersion = 0;
};

// ============================================================ §2.2 RUN-INVENTORY（持久化 Y；零容积字段 ⛔OPEN-0133）

/** TYP-INVENTORY-SLOT：逐容器一条。判定一律按实例号升序，列表顺序不参与任何结算。 */
USTRUCT(BlueprintType)
struct FAnjiaoInventorySlot
{
	GENERATED_BODY()

	/** 容器内容行 ID（背包/腰带/箱柜/仓储设施行）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	FName ContainerRowId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	TArray<int64> InstanceIds;

	/** 世界容器的空间定位（复用 62 §2.4）；随身容器哨兵值归 B15 放置链定义（本批默认值，不猜哨兵）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	FAnjiaoCellKey CellKey;
};

/** RUN-INVENTORY：只存「哪个容器装着哪些实例号」，无容积无重量结论。 */
USTRUCT(BlueprintType)
struct FAnjiaoInventory
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	TArray<FAnjiaoInventorySlot> Slots;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	int32 SchemaVersion = 0;
};

// ============================================================ §2.3 RUN-EQUIPPED（持久化 Y）

/** RUN-EQUIPPED：十三槽→实例号。空槽 = 键缺席（不填 0/-1）。结构性校验结果不落盘（每次 API-ITEM-006 现算）。 */
USTRUCT(BlueprintType)
struct FAnjiaoEquipped
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	TMap<EAnjiaoSlot, int64> SlotMap;

	/** 当前提示用预设序（三套之一）；只提示不自动换。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	int32 ActivePresetIndex = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	int32 SchemaVersion = 0;
};

// ============================================================ §2.4 RUN-SPOILAGE（持久化 Y）

/** TYP-SPOILAGE-BINDING：逐实例至多一条有效绑定（同实例再投即取代）。四类共用一条到期队列（D-5）。 */
USTRUCT(BlueprintType)
struct FAnjiaoSpoilageBinding
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	int64 InstanceId = 0;

	/** 内容行（生皮会坏、鞣革不坏 = 表行差异，不是代码分支）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	FName RowId;

	/** 绝对截止时刻（不是剩余量）；与队列项同值（经 API-WRL-007 换算）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	int64 DeadlineSimSeconds = 0;

	/** 减缓倍率来源行 ID（空 = 无减缓）；倍率值与作用轴本层零字段（值归 DT_FacilityCfg，OPEN-0231/0232）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	FName SlowdownSourceRowId;

	/** 到期后走哪条损耗原因（装备时间型）；腐坏另走 MOD-FOOD/MOD-ECO 结算。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	EAnjiaoWearCause CauseOnExpire = EAnjiaoWearCause::UNMAINTAINED;

	/** 结算方模块名（MOD-FOOD/MOD-ECO/MOD-ITEM）；分派标签不含规则。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	FName Settler;

	/** 队列项对齐键（MOD-WRL 发号的 SeqId；撤销用，[技术值]）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	int64 QueueSeqId = 0;
};

/** RUN-SPOILAGE：队列项的实例级明细面（队列项在 MOD-WRL 侧，两侧以 SeqId 对齐）。 */
USTRUCT(BlueprintType)
struct FAnjiaoSpoilageBindings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	TArray<FAnjiaoSpoilageBinding> Bindings;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	int32 SchemaVersion = 0;
};

// ============================================================ §2.5 RUN-ITEM-PRESET（持久化 Y，玩家输入非派生）

/** TYP-PRESET-ENTRY：存内容行 ID 而非实例号（换一件同型武器不该让整套失效）。 */
USTRUCT(BlueprintType)
struct FAnjiaoPresetEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	FName Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	TMap<EAnjiaoSlot, FName> SlotRows;
};

/** RUN-ITEM-PRESET：三套（↑ 需/24-equip-item §5.3）。 */
USTRUCT(BlueprintType)
struct FAnjiaoItemPresets
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	TArray<FAnjiaoPresetEntry> Presets;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Item")
	int32 SchemaVersion = 0;
};

// ============================================================ §2.6 查询值与事件载荷（全部派生/临时，一律不落盘）

/** TYP-STACK-KEY：三段键（⛔OPEN-0066 关闭只改 STACK-KEY-* FLAG 行，签名不动）。键不落盘每次现算。 */
USTRUCT(BlueprintType)
struct FAnjiaoStackKey
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	FName RowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	EAnjiaoQuality Quality = EAnjiaoQuality::NORMAL;

	/** 耐久档序数（无耐久类别恒为常量段）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	int32 DuraState = 0;

	bool operator==(const FAnjiaoStackKey& Other) const
	{
		return RowId == Other.RowId && Quality == Other.Quality && DuraState == Other.DuraState;
	}
};

/** TYP-ENCUMBRANCE-READOUT：Capacity 原样转交 API-CHR-005 返回值，禁止复算（GWT-ITEM-01）。 */
USTRUCT(BlueprintType)
struct FAnjiaoEncumbranceReadout
{
	GENERATED_BODY()

	/** 背包 + 穿戴 + 腰带挂载逐件重量求和（损毁件仍计入）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	double CarriedKg = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	FAnjiaoCarryCapacity Capacity;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	EAnjiaoEncumbranceBand Band = EAnjiaoEncumbranceBand::NORMAL;
};

/** TYP-DURA-READOUT：MaxDura 现算；bHasDuraAxis=false = 无耐久轴类别（不断言）。 */
USTRUCT(BlueprintType)
struct FAnjiaoDuraReadout
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	int64 InstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	bool bHasDuraAxis = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	int32 CurrentDura = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	int32 MaxDura = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	EAnjiaoDuraBand Band = EAnjiaoDuraBand::GOOD;

	/** ⛔OPEN-0230 期间只作显示读数、不参与任何判定。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	int32 ToolUseCount = 0;
};

/** 逐槽明细条目（FName 槽名 + int32 值；009/010 共用，[技术值] 载荷形状）。 */
USTRUCT(BlueprintType)
struct FAnjiaoSlotValue
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	FName Slot;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	int32 Value = 0;
};

/** TYP-TRAIL-READOUT：只读合计不求阈值；索敌结算归 B9 API-ECO-TRAIL。 */
USTRUCT(BlueprintType)
struct FAnjiaoTrailReadout
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	int32 ScTotal = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	TArray<FAnjiaoSlotValue> PerSlot;
};

/** TYP-THERMAL-READOUT：只读合计；失温判定与后果一律不实现（OPEN-0229 owner=B9）。 */
USTRUCT(BlueprintType)
struct FAnjiaoThermalReadout
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	int32 CwTotal = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	int32 WpTotal = 0;

	/** 潮湿状态行 ID（首版无合法消费方，形状保留）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	FName WetState;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	TArray<FAnjiaoSlotValue> PerSlot;
};

/** AC 来源项（→ API-CHR-013；bRegistered=false = 缺席 ≠ 0，损毁件来源项缺席）。 */
USTRUCT(BlueprintType)
struct FAnjiaoAcSource
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	FName SourceId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	int32 Value = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	bool bRegistered = false;
};

/** TYP-EQUIP-CONTRIBUTIONS：本模块只产出、不求和、不比阈值（合算点 CHR-013/004、CHT-004/003）。 */
USTRUCT(BlueprintType)
struct FAnjiaoEquipContributions
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	TArray<FAnjiaoAcSource> AcSources;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	TArray<FAnjiaoAbilityModifier> AbilityModifiers;

	/** 渠道 EQUIP → API-CHT-004；逐件档位值 ⛔OPEN-0226 归 B8，首版空集。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	TArray<FAnjiaoMitigationEntry> Mitigations;

	/** 比率型（千分比）→ API-CHT-003。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	TArray<FAnjiaoStackContribution> MoveRatios;

	/** 穿戴前置不足标记（后果归 B10/B14；不阻止穿戴）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	TArray<FName> UnmetPrereqIds;
};

/** TYP-REPAIR-QUOTE：纯函数求值归本模块，执行归 B8（不改 RepairCount）。 */
USTRUCT(BlueprintType)
struct FAnjiaoRepairQuote
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	TArray<FName> MaterialRowIds;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	TArray<int32> MaterialAmounts;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	int32 TimeSeconds = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	int32 VigorCost = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	int32 PostRepairMaxDura = 0;
};

/** TYP-SLOT-CHECK：结构性校验结果不落盘，每次现算。 */
USTRUCT(BlueprintType)
struct FAnjiaoSlotCheck
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	bool bAllowed = false;

	/** 失败原因行 ID（SWAP 与 PREREQ 行）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	FName FailReasonRowId;

	/** 双手武器占两槽时的第二槽。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	TArray<EAnjiaoSlot> OccupiedExtraSlots;
};

/** TYP-SWAP-QUOTE：007/008/020 共用报价形状。 */
USTRUCT(BlueprintType)
struct FAnjiaoSwapQuote
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	EAnjiaoSlot Slot = EAnjiaoSlot::MAIN;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	int32 SecondsCost = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	bool bAllowedInCombat = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	TArray<FName> UnmetPrereqIds;

	/** 结构性校验不过时的失败原因（成功 = NAME_None，[技术值] 与 006 同形复用）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	FName FailReasonRowId;
};

/** TYP-PRESET-GAP：只提示不自动换。 */
USTRUCT(BlueprintType)
struct FAnjiaoPresetGap
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	TArray<EAnjiaoSlot> MissingSlots;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	TArray<int64> AvailableInstanceIds;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	int32 TotalSwapSeconds = 0;
};

/** TYP-PROJECTILE-SPENT：017 返回与 EVT-ITEM-005 载荷同形（66 §2.6）。 */
USTRUCT(BlueprintType)
struct FAnjiaoProjectileSpentEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	int64 InstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	FName RowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	int32 Remaining = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	int64 AtSimSeconds = 0;
};

/** TYP-DURA-BAND-CHANGED（EVT-ITEM-001）：只发跨档沿，不发每次扣耐久。 */
USTRUCT(BlueprintType)
struct FAnjiaoDuraBandChangedEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	int64 InstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	FName RowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	EAnjiaoDuraBand PrevBand = EAnjiaoDuraBand::GOOD;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	EAnjiaoDuraBand NewBand = EAnjiaoDuraBand::GOOD;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	int64 AtSimSeconds = 0;
};

/** TYP-ENCUMBRANCE-BAND-CHANGED（EVT-ITEM-002）。 */
USTRUCT(BlueprintType)
struct FAnjiaoEncumbranceBandChangedEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	EAnjiaoEncumbranceBand PrevBand = EAnjiaoEncumbranceBand::NORMAL;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	EAnjiaoEncumbranceBand NewBand = EAnjiaoEncumbranceBand::NORMAL;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	double CarriedKg = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	int64 AtSimSeconds = 0;
};

/** TYP-EQUIP-CHANGED（EVT-ITEM-003）：空槽 = 实例号 0 表示键缺席（载荷临时值，非存储）。 */
USTRUCT(BlueprintType)
struct FAnjiaoEquipChangedEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	EAnjiaoSlot Slot = EAnjiaoSlot::MAIN;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	int64 OldInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	int64 NewInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	FName RowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	int64 AtSimSeconds = 0;
};

/** TYP-ITEM-EXPIRED（EVT-ITEM-004）：逐项各发一条，快进不合并。 */
USTRUCT(BlueprintType)
struct FAnjiaoItemExpiredEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	int64 InstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	FName RowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	EAnjiaoWearCause Cause = EAnjiaoWearCause::UNMAINTAINED;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	FName Settler;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Item")
	int64 AtSimSeconds = 0;
};