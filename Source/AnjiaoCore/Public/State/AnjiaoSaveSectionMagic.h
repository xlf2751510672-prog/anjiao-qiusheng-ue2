// Anjiao · SEC-MGC(#18) 存档面载荷（C7 实装 70-structs-magic §2.1~2.2 + 61 §2.11 枚举）。
// 一面两节点（同 writer MOD-MGC，同 SEC-WORLD 手法，ADR-S-0017 D-6）。
// 三条硬纪律：USTRUCT 不含 AActor/TObjectPtr；逻辑实体只用 FName 行 ID；派生量不落盘。
// 字段名逐一照 70，不自造。SchemaVersion 两处副本（74 §3.1）。C7 只建形状 + 迁移 + 接缝：
// writer 宿主归 C10（MOD-MGC），本批无写入方。零先攻字段（OPEN-0235 ✅）。
#pragma once

#include "CoreMinimal.h"
#include "AnjiaoSaveSectionMagic.generated.h"

// ============================================================ 61 §2.11 枚举（C7 为存档面落盘提前切符号）

/** TYP-BUFF-SLOT-KIND（61 §2.11）。三独立槽（料理/药剂/灵药，各 0 或 1，互不顶替、同类顶替）。持久化 Y（SourceSlots 键）。 */
UENUM(BlueprintType)
enum class EAnjiaoBuffSlotKind : uint8
{
	MEAL,
	POTION,
	ELIXIR
};

/** TYP-BUFF-SOURCE（61 §2.11）。四来源；前三落对应独立槽、SPELL 落列表。MEAL 不给抗性/免疫/易伤（FB7）。持久化 Y。 */
UENUM(BlueprintType)
enum class EAnjiaoBuffSource : uint8
{
	MEAL,
	POTION,
	ELIXIR,
	SPELL
};

// ============================================================ RUN-SPELL-SLOTS（70 §2.1）

/**
 * RUN-SPELL-SLOTS（70 §2.1，[契约已定]）。法术资源面唯一事实源。存「已用」不存「剩余」（ADR-S-0017 D-1）：
 * 每环上限派生、剩余 = 上限 − 已用，迁移补空集即满法术位、零反推配置表。
 * 冷却/恢复不在本结构持字段（在 RUN-EXPIRY-QUEUE 的 EXP-COOLDOWN/EXP-RECOVERY，随 SEC-EXPIRY 落盘）。
 * 无发号器（逐角色一份以身份寻址）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoSpellSlots
{
	GENERATED_BODY()

	/** 键 = 环位（1–6，int32 不建枚举）、值 = 该环已用数（事实，≥0）；空 TMap = 零消耗 = 满。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Magic")
	TMap<int32, int32> SpentSlots;

	/** 记忆法术行 ID 集（→ DT_Spells 行，只存选择）；容量派生；选取/更换窗口 ⛔OPEN-0243（本批零调用方）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Magic")
	TArray<FName> MemorizedSpellRowIds;

	/** 当前专注法术行 ID；空 = 无专注。专注态由它派生（零落盘状态位）；同时仅一个。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Magic")
	FName ConcentrationSpellRowId;

	/** 全局版本冗余校验副本。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Magic")
	int32 SchemaVersion = 0;
};

// ============================================================ RUN-BUFF-SLOTS（70 §2.2）

/** TYP-BUFF-ENTRY（70 §2.2）。增益条目；贡献项与数值由 BuffRowId 行派生、不落盘。 */
USTRUCT(BlueprintType)
struct FAnjiaoBuffEntry
{
	GENERATED_BODY()

	/** 增益定义行 ID（→ DT_MgcCfg.BUFF-*）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Magic")
	FName BuffRowId;

	/** 来源四类（决定落哪个槽或列表）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Magic")
	EAnjiaoBuffSource SourceKind = EAnjiaoBuffSource::MEAL;

	/** 全局唯一身份（料理/消耗品/法术施放身份）；API-MGC-013 按它撤销、幂等。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Magic")
	FName SourceId;

	/** 绝对到期模拟秒；−1 = 至长休/死亡/显式撤销（灵药用 −1 不用 0）；到期投 EXP-BUFF 项。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Magic")
	int64 ExpireSimSeconds = -1;
};

/**
 * RUN-BUFF-SLOTS（70 §2.2，[契约已定]）。增益位面唯一事实源，法术与料理/消耗品共用（ADR-S-0017 D-4）。
 * 三独立来源槽（各 0 或 1）+ 法术增益列表（无固定槽数）。MOD-FOOD/MOD-ITEM 零槽字段，只经 API-MGC-012 转交。
 * 无发号器（增益以 SourceId 寻址）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoBuffSlots
{
	GENERATED_BODY()

	/** 键 = 三独立槽、值 = 该槽当前增益（0 或 1）；同槽顶替、三槽互不顶替；空槽无条目。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Magic")
	TMap<EAnjiaoBuffSlotKind, FAnjiaoBuffEntry> SourceSlots;

	/** 法术增益列表（无固定槽数）；专注法术另受「同时仅一个」约束；同维度跨来源由 API-CHT-003 取最高/连乘。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Magic")
	TArray<FAnjiaoBuffEntry> SpellBuffs;

	/** 全局版本冗余校验副本。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Magic")
	int32 SchemaVersion = 0;
};