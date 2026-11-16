// Anjiao · MOD-WRL 运行时状态与查询值（C3 实装 62-structs §2.1~2.6；B2 契约）。
// 放 State/ 不放 Data/：本文件是存档载荷与派生读数，不是静态内容表形状——
// GWT-DATA-06「内容头零 SchemaVersion」只约束 Data/（RUN-GAME-CLOCK.SchemaVersion 是
// MOD-SAV 写档时盖章的冗余校验副本，62 §2.1，归 C7 接线，本批只建形状）。
// 三条硬纪律（ARC-OWNERSHIP D-3/D-7 / ADR-S-0006 D-2）：存档载荷是 USTRUCT、不含 AActor/TObjectPtr；
// 引用逻辑实体只用 FName 行 ID；派生量不落盘。字段名在本文件定死（62 是唯一权威，代码不得自造）。
#pragma once

#include "CoreMinimal.h"
#include "Data/AnjiaoWorldEnums.h"
#include "AnjiaoWorldState.generated.h"

/**
 * RUN-GAME-CLOCK（62 §2.1，[契约已定]）。整个游戏的时间真相只有 SimSeconds 这一个字段，
 * 其余日历量全部由它派生（ADR-S-0008 D-1/D-2）。不存日序/当日秒/相位/季/任何倒计时。
 * 唯一 writer = MOD-WRL（JOB-CLOCK-ADVANCE）；持久化 Y（B7 汇总，B16 落表）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoGameClock
{
	GENERATED_BODY()

	/** 模拟秒（不暂停时 1:1 实时秒 [技术值]，ADR-S-0008 D-1）；单调不减；新游戏从 0 起。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|World")
	int64 SimSeconds = 0;

	/**
	 * 全局版本的冗余校验副本（不是本结构的独立版本号）：写档时由 MOD-SAV 从
	 * RUN-SAVE-HEADER.schema_version 盖章（C7 接缝；读档自检 ≠ header 即断言报号，不参与迁移分派）。
	 * 内存初始 0 = 尚未盖章（新档未写盘）；本批不硬编码任何版本号（L3）。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|World")
	int32 SchemaVersion = 0;
};

/**
 * TYP-GAME-CLOCK（62 §2.2，[契约已定]）。呈现与调试用的日历读数，派生不落盘。
 * 任何判定逻辑不得从这里取时间（必须取 API-WRL-001/006/007 的绝对时刻）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoGameClockReadout
{
	GENERATED_BODY()

	/** 0–23（日内时，口径 ADR-S-0008 D-4）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|World")
	int32 Hour = 0;

	/** 0–59。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|World")
	int32 Minute = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|World")
	EAnjiaoDayPhase Phase = EAnjiaoDayPhase::NIGHT;

	/** 日序，1 起。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|World")
	int32 DayIndex = 1;
};

/** TYP-PHASE-WINDOW（62 §2.2，[契约已定]）。当前相位的起止绝对时刻；派生不落盘。 */
USTRUCT(BlueprintType)
struct FAnjiaoPhaseWindow
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|World")
	EAnjiaoDayPhase Phase = EAnjiaoDayPhase::NIGHT;

	/** 绝对模拟秒（纪元前边缘可为负：首日夜半的夜窗起点在 SimSeconds=0 之前，纯派生不钳制）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|World")
	int64 StartSimSeconds = 0;

	/** 绝对模拟秒（不含端点）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|World")
	int64 EndSimSeconds = 0;
};

/**
 * TYP-UNIT-SCALE（62 §2.3，[契约已定]）。全工程唯一的尺度系数宿主（ADR-S-0008 D-6）；
 * 值不写在本层文档（L1），实装由 AnjiaoCore 的 AnjiaoUnitScaleProvider 一次性供给，运行期只读。
 * 判定 = GWT-TS-06：其余文件出现换算字面量即违规。
 */
USTRUCT(BlueprintType)
struct FAnjiaoUnitScale
{
	GENERATED_BODY()

	/** UE 单位/米（引擎 1 单位 = 1 cm 的换算），↑ INT-UNIT-SCALE。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|World")
	double UnitsPerMeter = 0.0;

	/** 尺 ↔ 米，↑ INT-UNIT-SCALE。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|World")
	double MetersPerChi = 0.0;

	/** 占地格边长 ↔ 米，↑ INT-FOOTPRINT。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|World")
	double MetersPerCell = 0.0;
};

/**
 * TYP-CELL-KEY（62 §2.4，[契约已定]）。占地格坐标 = floor(世界坐标 / MetersPerCell)，负向 −∞ 取整。
 * 只有 X/Y：占地是平面语义（↑ INT-FOOTPRINT）；竖直分层由 World/分区身份承担，不进键。
 * 持久化 Y（作主键）；必须可哈希；禁止字符串拼键。
 */
USTRUCT(BlueprintType)
struct FAnjiaoCellKey
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|World")
	int32 X = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|World")
	int32 Y = 0;

	bool operator==(const FAnjiaoCellKey& Other) const { return X == Other.X && Y == Other.Y; }
	bool operator!=(const FAnjiaoCellKey& Other) const { return !(*this == Other); }
};

/**
 * TYP-CHUNK-KEY（62 §2.4，[契约已定]；边长 ✅已解除〔ADR-0028〕OPEN-0221，值走 CAL-SPACE-CHUNK 行）。
 * 区块坐标 = 格坐标 / 每边格数。与 UE World Partition cell 无关（ADR-S-0002 不启用 WP）；
 * 命名上禁止叫"cell"（91-GLOSSARY 三义区分）。持久化 Y（作主键）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoChunkKey
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|World")
	int32 X = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|World")
	int32 Y = 0;

	bool operator==(const FAnjiaoChunkKey& Other) const { return X == Other.X && Y == Other.Y; }
	bool operator!=(const FAnjiaoChunkKey& Other) const { return !(*this == Other); }
};

/** TYP-DAY-ADVANCED（62 §2.5，[契约已定]）。EVT-WRL-001 载荷：只带身份与绝对时刻。 */
USTRUCT(BlueprintType)
struct FAnjiaoDayAdvancedEvent
{
	GENERATED_BODY()

	/** 新日序，1 起。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|World")
	int32 NewDayIndex = 1;

	/** 本次日结算的锚点绝对时刻（幂等键）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|World")
	int64 AnchorSimSeconds = 0;
};

/** TYP-PHASE-CHANGED（62 §2.5，[契约已定]）。EVT-WRL-002/003 载荷。 */
USTRUCT(BlueprintType)
struct FAnjiaoPhaseChangedEvent
{
	GENERATED_BODY()

	/** 切换后的相位。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|World")
	EAnjiaoDayPhase Phase = EAnjiaoDayPhase::DAY;

	/** 边界绝对时刻。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|World")
	int64 BoundarySimSeconds = 0;

	/** 新相位的起止。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|World")
	FAnjiaoPhaseWindow Window;
};

/** TYP-SEASON-CHANGED（62 §2.5，接缝 ✅已解除〔ADR-0028〕OPEN-0222）。EVT-WRL-004 载荷。 */
USTRUCT(BlueprintType)
struct FAnjiaoSeasonChangedEvent
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|World")
	EAnjiaoSeason Season = EAnjiaoSeason::GROWING;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|World")
	int32 FromDayIndex = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|World")
	int32 ToDayIndex = 1;
};

/**
 * RUN-EXPIRY-ENTRY（62 §2.6，[契约已定]）。统一到期队列项：绝对时刻，不是剩余量。
 * OwnerId 是行 ID（禁止 Actor 引用，ARC-OWNERSHIP D-3）；SeqId 队列内单调（同刻稳定排序）。
 * 持久化 Y（整队随存档；读档后按绝对时刻自然到期）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoExpiryEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|World")
	EAnjiaoExpiryCategory Category = EAnjiaoExpiryCategory::SPOILAGE;

	/** 绝对模拟秒（经 API-WRL-007 换算，INV-07 迁移面的前提）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|World")
	int64 DeadlineSimSeconds = 0;

	/** 内容表名（如设施/物品行所属表）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|World")
	FName OwnerKind;

	/** 行 ID（禁止 Actor 引用）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|World")
	FName OwnerId;

	/** 队列内单调序号（MOD-WRL 发号；同 DeadlineSimSeconds 按它升序，ARC-TICK D-4 确定性）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|World")
	int64 SeqId = 0;
};

// ---- 可哈希键（62 §2.4「必须提供 GetTypeHash」；TSet/TMap 主键面） ----

inline uint32 GetTypeHash(const FAnjiaoCellKey& Key)
{
	return HashCombine(::GetTypeHash(Key.X), ::GetTypeHash(Key.Y));
}

inline uint32 GetTypeHash(const FAnjiaoChunkKey& Key)
{
	return HashCombine(::GetTypeHash(Key.X), ::GetTypeHash(Key.Y));
}