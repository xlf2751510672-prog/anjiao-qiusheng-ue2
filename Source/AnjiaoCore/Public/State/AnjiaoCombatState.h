// Anjiao · MOD-CHT 运行时状态与查询/事件载荷（C5 实装 65-structs-combat §2.1~2.6）。
// 三条硬纪律（ARC-OWNERSHIP D-3/D-7 · ADR-S-0006 D-2）：① 存档载荷是 USTRUCT，不含 AActor/TObjectPtr；
// ② 引用逻辑实体只用 FName 行 ID（+ int64 实例号，ADR-S-0011 D-7）；③ 派生量不落盘（ADR-S-0010 D-7）。
// 字段名逐一照 65（第四层 B16 唯一输入面），不自造、不补列。
// SchemaVersion：65 唯一副本在 RUN-RNG-STREAMS（§2.1）；RUN-CHT-VITALS / RUN-CHT-MITIGATIONS 无副本
// （§2.3 明列；36 批校正口径），写档时由 MOD-SAV 从 RUN-SAVE-HEADER 盖章（C7）。
#pragma once

#include "CoreMinimal.h"
#include "Data/AnjiaoCombatEnums.h"
#include "Data/AnjiaoDiceExpr.h"
#include "AnjiaoCombatState.generated.h"

// ============================================================ §2.1 RUN-RNG-STREAMS（持久化）

/**
 * RUN-RNG-STREAMS（65 §2.1，[契约已定]）。随机性唯一持久面：只存"能重放出序列"的最少信息（ARC-RNG 1.5）。
 * 不存各域派生种子（BaseSeed+域序数现算）、不存历史点数、不存引擎 FRandom 内部状态。
 * 唯一 writer = MOD-CHT（API-CHT-DIE 内部进位）；MOD-SAV 恢复/盖章（C7）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoRngStreams
{
	GENERATED_BODY()

	/** 会话创建时注入（新档，B15）或读档恢复；0 = 未注入哨兵（[技术值]：Roll 时断言，禁引擎默认种子）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	int64 BaseSeed = 0;

	/** 每域一个非负计数；键集 = EAnjiaoRngDomain 五成员（新增域 = 迁移补 0，INV-07）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	TMap<EAnjiaoRngDomain, int64> DrawsUsed;

	/** 全局版本冗余校验副本（不是独立版本号；MOD-SAV 写档盖章/读档自检，不参与迁移分派，ADR-S-0013 D-1）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	int32 SchemaVersion = 0;
};

// ============================================================ §2.2 TYP-DICE-RESULT（临时，EXPR 在 AnjiaoDiceExpr.h）

/**
 * TYP-DICE-RESULT（65 §2.2，[契约已定]）。一次投掷的临时值，禁止进任何 RUN-*。
 * NaturalValue 是暴击档判定的唯一输入（未加调整值）；NaturalDice 长度 = 实际掷出颗数。
 */
USTRUCT(BlueprintType)
struct FAnjiaoDiceResult
{
	GENERATED_BODY()

	/** 逐颗原始点数（优势/劣势为 2 颗；N dM 为 N 颗）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	TArray<int32> NaturalDice;

	/** 优劣势时采用哪一颗的记录位（面板解释与单测断言用；true = 取高）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	bool bHighDieUsed = false;

	/** 未加调整值的采用点数（暴击档判定唯一输入）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	int32 NaturalValue = 0;

	/** NaturalValue + Modifier。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	int32 Total = 0;
};

// ============================================================ §2.3 RUN-CHT-VITALS（持久化，Actor 级）

/**
 * RUN-CHT-VITALS（65 §2.3，[契约已定]）。每实体一份，挂 UAnjiaoDamageableComponent；
 * 所属实体由组件宿主表达、不作字段。只有当前值是真源，MaxHp 永远现算（ADR-S-0010 D-3）。
 * 唯一 writer = API-CHT-005（扣减侧仅 API-CHT-DAMAGE）。无 SchemaVersion 副本（65 §2.3）。
 * 不存：MaxHp / 等级职业快照 / 倒下死亡标记（派生沿）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoVitals
{
	GENERATED_BODY()

	/** [0, MaxHp]（MaxHp 现算）；初始值由创建链 B15 / 内容行注入（InitializeCurrentHp）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	int32 CurrentHp = 0;
};

// ============================================================ §2.4 RUN-CHT-MITIGATIONS（持久化，Actor 级）

/** TYP-MITIGATION-ENTRY（65 §2.4）。管线"类型判定 + 固定减伤"两步的事实源成员。 */
USTRUCT(BlueprintType)
struct FAnjiaoMitigationEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	EAnjiaoDamageType Type = EAnjiaoDamageType::BLUNT;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	EAnjiaoMitigationKind Category = EAnjiaoMitigationKind::RESIST;

	/** 千分比定点（RESIST/VULNER/FLAT_REDUCE 的域由需求层档位表界定，本层不重列取值）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	int32 Value = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	EAnjiaoMitigationChannel Channel = EAnjiaoMitigationChannel::EQUIP;

	/** 全局唯一身份（装备行/法术行 ID）；撤销按它。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	FName SourceId;

	/** 绝对模拟秒（一级决胜键，ADR-S-0010 D-5）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	int64 InjectedAtSimSeconds = 0;

	/** 同刻二级决胜键（取 NextInjectionSeq 分配）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	int64 InjectionSeq = 0;
};

/**
 * RUN-CHT-MITIGATIONS（65 §2.4，[契约已定]）。同 (Type, Category) 至多一条有效（注入即取代）。
 * 唯一 writer = API-CHT-004。不存合成倍率/免疫缓存/"上次用了哪条"（全部每次现算，GWT-CHT-08）。
 * FLAT_REDUCE 首版空集（OPEN-0226 ✅）：注入该类别 ⇒ 断言报号（不是删掉这一步）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoMitigations
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	TArray<FAnjiaoMitigationEntry> Entries;

	/** 单调递增决胜序号；组件级。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	int64 NextInjectionSeq = 0;
};

// ============================================================ §2.5 叠加求值载荷（临时）

/** TYP-STACK-CONTRIBUTION（65 §2.5）。API-CHT-003 入参；收集哪些项由调用方负责。 */
USTRUCT(BlueprintType)
struct FAnjiaoStackContribution
{
	GENERATED_BODY()

	/** 池名（FName 承载，本层不建池枚举）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	FName Pool;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	EAnjiaoStackKind Kind = EAnjiaoStackKind::ADDITIVE;

	/** 加值型 = 有符号整数；比率型 = 千分比。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	int32 Value = 0;

	/** 唯一身份；也是乘法链的枚举序依据（ADR-S-0010 D-4）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	FName SourceId;

	/** 绝对时刻；池内同值时的次级排序。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	int64 RegisteredAtSimSeconds = 0;
};

/** TYP-STACK-DETAIL（65 §2.5）。逐池明细（玩家可解释哪条被压制，GWT-CHT-06）。 */
USTRUCT(BlueprintType)
struct FAnjiaoStackDetail
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	FName Pool;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	FName WinnerId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	TArray<FName> SuppressedIds;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	int32 PoolTotal = 0;
};

/**
 * TYP-STACK-OUTCOME（65 §2.5，[契约已定]）。API-CHT-003 出参；不得进任何 RUN-*。
 * Total = 加值型池间相加（调用方自己决定怎么用）；RatioProductPermille = 比率型连乘（千分比）。
 * [技术值] 空输入：Total=0、RatioProductPermille=1000（乘法单位元；记 C5 回执）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoStackOutcome
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	int32 Total = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	TArray<FAnjiaoStackDetail> PerPool;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	int32 RatioProductPermille = 1000;
};

// ============================================================ §2.6 攻击与伤害载荷（全部临时，不落盘）

/** TYP-ATTACK-INTENT（65 §2.6，B15 已加实例号两列）。API-CHT-006 入参。 */
USTRUCT(BlueprintType)
struct FAnjiaoAttackIntent
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	FName AttackerRowId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	FName TargetRowId;

	/** int64 实例号（ADR-S-0011 D-7；0 = 未指定哨兵 [技术值]）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	int64 AttackerInstanceId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	int64 TargetInstanceId = 0;

	/** 武器或法术行 ID。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	FName SourceRowId;

	/** 优劣势来源位（判定归调用方：STAND_SHORT 归 B10 API-INP-004，VIGOR_ZERO 归 MOD-CHR）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	TArray<EAnjiaoAdvantageSource> AdvantageSources;

	/** "必定暴击"类来源标记（仍须过命中判定，ADR-0028 第 4 条④）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	bool bForcedCritSource = false;
};

/** TYP-DAMAGE-REQUEST（65 §2.6）。API-CHT-DAMAGE 入参。 */
USTRUCT(BlueprintType)
struct FAnjiaoDamageRequest
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	FAnjiaoDiceExpr Expr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	EAnjiaoDamageType Type = EAnjiaoDamageType::BLUNT;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	FName AttackerRowId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	FName SourceRowId;

	/** 解释分类（不参与减免判定）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	EAnjiaoDamageSourceKind SourceKind = EAnjiaoDamageSourceKind::WEAPON;

	/** 经 API-CHT-003 求值后传入的固定加值（管线不再二次合算）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	int32 FlatBonus = 0;

	/**
	 * [技术值] 目标实例号（65 §2.6 字段表未列；管线需定位目标组件，按 ADR-S-0011 D-7 实例寻址补本列，
	 * 不改既有字段与签名语义；记 C5 回执。0 = 未指定，由调用上下文解析）。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	int64 TargetInstanceId = 0;

	/** [技术值] 目标行 ID（同上；与 TargetInstanceId 联合定位，行 ID 寻址不存 Actor 引用）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Combat")
	FName TargetRowId;
};

/** TYP-DAMAGE-RESOLVED（65 §2.6）。API-CHT-DAMAGE 出参 = EVT-CHT-001 载荷。 */
USTRUCT(BlueprintType)
struct FAnjiaoDamageResolved
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	FName AttackerRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	FName SourceRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	EAnjiaoDamageSourceKind SourceKind = EAnjiaoDamageSourceKind::WEAPON;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	FName TargetRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	int64 TargetInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	EAnjiaoDamageType Type = EAnjiaoDamageType::BLUNT;

	/** 伤害骰原始合计（未乘倍率、未减固定）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	int32 RolledRaw = 0;

	/** 派生即时倍率（千分比；不落盘）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	int32 AppliedMultiplierPermille = 1000;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	int32 FlatReduced = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	int32 HpBefore = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	int32 HpAfter = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	EAnjiaoDamageResultKind Result = EAnjiaoDamageResultKind::DAMAGED;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	int64 AtSimSeconds = 0;
};

/** TYP-ATTACK-RESOLUTION（65 §2.6）。API-CHT-006 出参（B15 转正）。 */
USTRUCT(BlueprintType)
struct FAnjiaoAttackResolution
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	bool bHit = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	FAnjiaoDiceResult Roll;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	int32 TargetAC = 0;

	/** 按 DT_CombatCfg.CRIT-* 行判定（判据已决、行值 ⛔OPEN-0008）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	bool bCrit = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	FAnjiaoDamageResolved Damage;
};

/** TYP-HP-ZERO-CROSS（65 §2.6）。EVT-CHT-002 载荷：只发沿不发死亡结论。 */
USTRUCT(BlueprintType)
struct FAnjiaoHpZeroCrossEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	FName TargetRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	int64 TargetInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	EAnjiaoHpCrossDirection Direction = EAnjiaoHpCrossDirection::TO_ZERO;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Combat")
	int64 AtSimSeconds = 0;
};