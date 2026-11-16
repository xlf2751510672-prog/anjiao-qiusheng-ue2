// Anjiao · MOD-CHR 运行时状态与查询/事件载荷（C4 实装 62-structs §2.8~2.10）。
// 三条硬纪律（ARC-OWNERSHIP D-3/D7 · ADR-S-0006 D-2）：① 存档载荷是 USTRUCT，不含 AActor/TObjectPtr；
// ② 引用逻辑实体只用 FName 行 ID；③ 派生量（调整值/实时值/上限/档位/效果位/AC 合计/HD 总数剩余/理智净值）不落盘。
// 字段名逐一照 62（第四层 B16 唯一输入面），不自造、不补列。SchemaVersion 全局唯一键在 RUN-SAVE-HEADER
// （B7/B16），62 §2.8/2.9 未给本二结构列冗余副本 ⇒ 此处不加（与 RUN-GAME-CLOCK §2.1 明列者不同）。
#pragma once

#include "CoreMinimal.h"
#include "Data/AnjiaoCharacterEnums.h"
#include "AnjiaoCharacterState.generated.h"

// ============================================================ §2.8 属性面（持久化）

/** TYP-ABILITY-MODIFIER（62 §2.8）。注入式修改器；本结构不含叠加规则（FORM-STACK-01 归 MOD-CHT）。 */
USTRUCT(BlueprintType)
struct FAnjiaoAbilityModifier
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Character")
	EAnjiaoAbility Attr = EAnjiaoAbility::STR;

	/** 有符号加值；数值 owner 在投递方批次（B8 装备 / B11 法术），本层不填。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Character")
	int32 Delta = 0;

	/** 内容表名（设施/物品/法术行所属表），撤销与审计用。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Character")
	FName SourceKind;

	/** 行 ID（禁 Actor 引用）；同 SourceId 不产生第二条（API-CHR-004 幂等）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Character")
	FName SourceId;
};

/**
 * RUN-CHR-ATTRIBUTES（62 §2.8，[契约已定]）。只存基础值 + 修改器，不存调整值/实时值。
 * 唯一 writer = MOD-CHR。金币唯一写入口 API-CHR-015；生命骰唯一写入口 API-CHR-016。
 */
USTRUCT(BlueprintType)
struct FAnjiaoCharacterAttributes
{
	GENERATED_BODY()

	/** 六项必须恰满，缺项即数据错误（API-CHR-003 唯一写）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Character")
	TMap<EAnjiaoAbility, int32> BaseScores;

	/** 成长节点可分配余额（未落到某项前的存量）；API-CHR-014 请求加点、003 消费。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Character")
	int32 DistributablePoints = 0;

	/** 注入式修改器集合（本结构不含叠加规则）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Character")
	TArray<FAnjiaoAbilityModifier> Modifiers;

	/** 金币余额（≥0，只进求和）；初始 20 金由创建链 B15 注入，迁移补 0。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Character")
	double GoldBalance = 0.0;

	/** 生命骰已用颗数（≥0，事实落盘）；HD 总数=等级、剩余=总数−已用 全派生。迁移补 0。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Character")
	int32 HitDiceSpent = 0;
};

// ============================================================ §2.9 三大压力面（持久化）

/** TYP-SANITY-CONTRIBUTION（62 §2.9）。理智事实源 = 贡献清单；池内取最高只是可重算缓存。 */
USTRUCT(BlueprintType)
struct FAnjiaoSanityContribution
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Character")
	EAnjiaoSanityPool Pool = EAnjiaoSanityPool::ENVIRONMENT;

	/** 有符号：正=恢复、负=扣除；各池数值需求层未定（⛔INT-SANITY-POOL），本层不填。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Character")
	int32 Value = 0;

	/** INSTANT 一次性入账后移除；SUSTAINED 常驻池内取最高直到撤销/到期（[技术值] D-3）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Character")
	EAnjiaoContributionMode Mode = EAnjiaoContributionMode::SUSTAINED;

	/** 全局唯一身份；API-CHR-011 按它撤销（幂等）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Character")
	FName SourceId;

	/** 绝对到期时刻；−1=无到期（用 −1 不用 0：SimSeconds 从 0 起，0 是合法时刻）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Character")
	int64 ExpireSimSeconds = -1;
};

/**
 * RUN-CHR-PRESSURES（62 §2.9，[契约已定]）。唯一 writer = MOD-CHR（008/009/010/011/DAILY/JOB 五路径）。
 * 不存档位/效果位/上限/调整值/理智净值；无倒计时字段（周期用绝对时刻 PeriodNextDueSimSeconds）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoPressures
{
	GENERATED_BODY()

	/** 恰三项；域 [0,上限]，上限派生不落盘。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Character")
	TMap<EAnjiaoPressureId, int32> CurrentValues;

	/** 定点分子累加（ADR-S-0009 D-5）；进位阈值=PRS-RATE-* 行（分母是表值，不在载荷）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Character")
	TMap<EAnjiaoPressureId, int32> RegenAccumulators;

	/** 理智事实源 = 这个列表（D-3）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Character")
	TArray<FAnjiaoSanityContribution> SanityContributions;

	/** 键=DT_PressureCfg 的 PRS-PERIOD、PRS-FLAG 行 ID；值=绝对模拟秒。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Character")
	TMap<FName, int64> PeriodNextDueSimSeconds;

	/** 当期理智净恢复已用量（↑INV-05 封顶计数）；API-CHR-010 累加、DAILY 清零。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Character")
	int32 RegainUsedThisDay = 0;

	/** 上述用量属于哪一游戏日（防读档后串日）；API-CHR-DAILY 写。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Character")
	int32 RegainCountedDayIndex = 0;
};

// ============================================================ §2.10 查询值 / 事件载荷（派生，一律不落盘）

/** TYP-BONUS-ENTRY（62 §2.10）。AC 其他加值明细；bRegistered=false 表示来源未登记（≠0）。 */
USTRUCT(BlueprintType)
struct FAnjiaoBonusEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	FName SourceId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	int32 Value = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	bool bRegistered = false;
};

/** TYP-PRESSURE-READOUT（62 §2.10，API-CHR-006）。Cap/Band 均派生。 */
USTRUCT(BlueprintType)
struct FAnjiaoPressureReadout
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	EAnjiaoPressureId Pressure = EAnjiaoPressureId::HUNGER;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	int32 CurrentValue = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	int32 Cap = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	EAnjiaoPressureBand Band = EAnjiaoPressureBand::HUNGER_SATED;
};

/** TYP-PRESSURE-EFFECTS（62 §2.10，API-CHR-007 全工程唯一压力闸门出口）。 */
USTRUCT(BlueprintType)
struct FAnjiaoPressureEffects
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	EAnjiaoRingBlockTier RingRecoveryBlock = EAnjiaoRingBlockTier::NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	EAnjiaoRegenRateTier VigorRegenRate = EAnjiaoRegenRateTier::NORMAL;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	bool bSanityDecayFromHunger = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	bool bHpDrainAtZero = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	bool bCastingAllowed = true;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	bool bBuildAllowed = true;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	bool bActionsAtDisadvantage = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	bool bMoveSpeedUnaffected = true;
};

/** TYP-AC-INPUTS（62 §2.10，API-CHR-013 只出来源不求和；合计归 MOD-CHT）。未登记≠0。 */
USTRUCT(BlueprintType)
struct FAnjiaoArmorClassInputs
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	int32 ArmorValue = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	bool bArmorRegistered = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	int32 ShieldValue = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	bool bShieldRegistered = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	bool bApplyDexModifier = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	int32 DexModifier = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	TArray<FAnjiaoBonusEntry> OtherBonuses;
};

/** TYP-CARRY-CAPACITY（62 §2.10，API-CHR-005）。体积轨首版恒 NOT_IMPLEMENTED（不是 0/false）。 */
USTRUCT(BlueprintType)
struct FAnjiaoCarryCapacity
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	double WeightLimitKg = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	double AbsoluteStopKg = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	EAnjiaoVolumeTrack VolumeTrack = EAnjiaoVolumeTrack::NOT_IMPLEMENTED;
};

/** TYP-RING-TIER-SPLIT（62 §2.10，API-CHR-012）。由 ↑INT-RING-TIER 式子算出，奇数归偏高。 */
USTRUCT(BlueprintType)
struct FAnjiaoRingTierSplit
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	int32 MaxSlotLevel = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	int32 HighFrom = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	int32 HighTo = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	int32 LowFrom = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	int32 LowTo = 0;
};

/** TYP-PRESSURE-BAND-CHANGED（62 §2.10，EVT-CHR-001）。只带身份+绝对时刻，不带反应。 */
USTRUCT(BlueprintType)
struct FAnjiaoPressureBandChangedEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	EAnjiaoPressureId Pressure = EAnjiaoPressureId::HUNGER;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	EAnjiaoPressureBand PrevBand = EAnjiaoPressureBand::HUNGER_SATED;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	EAnjiaoPressureBand NewBand = EAnjiaoPressureBand::HUNGER_SATED;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	int64 AtSimSeconds = 0;
};

/** TYP-REST-SETTLED（62 §2.10，EVT-CHR-002）。ArrivedSimSeconds = API-WRL-008 返回值。 */
USTRUCT(BlueprintType)
struct FAnjiaoRestSettledEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	EAnjiaoRestKind RestKind = EAnjiaoRestKind::SHORT;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	int64 ArrivedSimSeconds = 0;
};

/** TYP-HIT-DIE-OUTCOME（62 §2.10，API-CHR-016）。HpRestored=固定值+体质调整值，不掷骰。 */
USTRUCT(BlueprintType)
struct FAnjiaoHitDieOutcome
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	bool bSpent = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	int32 HitDiceRemaining = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	int32 HpRestored = 0;
};

/**
 * TYP-REST-OUTCOME（C12，SEQ-REST 休息入口回报；派生临时载荷，一律不落盘）。
 * 只带「休息是否做成 + 实际到达时刻 + 生命骰结果」事实；恢复量/时长一律 ↑ 需求层与配置行，本结构不承载规则。
 * bSettled=false 时其余字段为零值（准入失败零副作用，GWT-REST-05）；BlockReasonRowId 出拒绝理由行 ID。
 */
USTRUCT(BlueprintType)
struct FAnjiaoRestOutcome
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	bool bSettled = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	EAnjiaoRestKind RestKind = EAnjiaoRestKind::SHORT;

	/** API-WRL-008 返回的实际到达绝对秒（超上限截断时 < 目标，UI 提示「还需继续休息」）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	int64 ArrivedSimSeconds = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	FName BlockReasonRowId;

	/** 短休生命骰消耗结果（bSpendHitDie=false 时 bSpent=false）；长休恒 bSpent=false（长休走 ResetHitDice）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Character")
	FAnjiaoHitDieOutcome HitDie;
};