// Anjiao · SEC-CLS(#16) + SEC-INP(#17) 存档面载荷（C7 实装 69-structs-progression-input §2.1~2.2）。
// 两面 writer 分家（MOD-CLS / MOD-INP 门控侧），同批交、共用一次版本递增（ADR-S-0016 D-6）。
// 三条硬纪律：USTRUCT 不含 AActor/TObjectPtr；逻辑实体只用 FName 行 ID；派生量不落盘。
// 字段名逐一照 69，不自造。SchemaVersion 两处副本（74 §3.1）。C7 只建形状 + 迁移 + 接缝：
// writer 宿主归 C8（MOD-CLS/MOD-INP），本批无写入方。零先攻字段（OPEN-0235 ✅用户裁定取消）。
#pragma once

#include "CoreMinimal.h"
#include "AnjiaoSaveSectionProgression.generated.h"

// ============================================================ #16 SEC-CLS（RUN-CLS-PROGRESSION，逐角色一份）

/**
 * RUN-CLS-PROGRESSION（69 §2.1，[契约已定]）。角色成长面唯一事实源。
 * 职业/子职/风格/能力/经验来源一律 FName 行 ID 指向 DT_ClassCfg（不建 TYP-CLASS 等枚举，ADR-S-0016 D-8）。
 * 不落盘：等级上限/距下一级 XP/熟练加值/施法者类别/最高环位/各能力剩余次数/可分配属性点余额（在 SEC-CHR-ATTR）。
 * 无发号器（逐角色一份以角色身份寻址）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoClsProgression
{
	GENERATED_BODY()

	/** 职业行 ID（CLASS-* 行）；空 = 尚未创建（SEQ-CHAR-CREATE B15）。终身不可改。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Progression")
	FName ClassRowId;

	/** 当前职业等级（事实）；上限派生（查 CLASS-CAP-* 行）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Progression")
	int32 Level = 1;

	/** 累计经验（事实，只增不减）；距下一级还需 = 阈值 − 本值（派生，查 XP-* 行）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Progression")
	int32 XpTotal = 0;

	/** 子职行 ID（SUBCLASS-* 行）；空 = 未选（Lv3 起可选，选定不可改）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Progression")
	FName SubclassRowId;

	/** 战斗风格行 ID（STYLE-* 行）；空 = 未选（Lv1 三选一，创建时选定不可更改）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Progression")
	FName FightingStyleRowId;

	/** 武器专精档位行 ID（MASTERY-* 行）；空 = 未选（Lv12）。只存选择，效果侧不实现（OPEN-0236 ✅）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Progression")
	FName WeaponMasteryRowId;

	/** 技能熟练行 ID 集（PROF-* 行，只存选择）；熟练加值派生（转调 API-CHT-002）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Progression")
	TArray<FName> ProficiencyRowIds;

	/** 键 = 职业能力行 ID（FEATURE-* 行）、值 = 本休息周期内已用次数（事实）；上限/恢复派生。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Progression")
	TMap<FName, int32> FeatureUses;

	/** 一次性经验来源已授予键集（只增不减；集中本字段而不是四家调用方各存一份，ADR-S-0016 D-8 推论五）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Progression")
	TArray<FName> OnceXpKeys;

	/** 全局版本冗余校验副本。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Progression")
	int32 SchemaVersion = 0;
};

// ============================================================ #17 SEC-INP（RUN-INP-ACTION-GATE，World 级一份）

/**
 * RUN-INP-ACTION-GATE（69 §2.2，[契约已定]）。动作锁定与站定唯一事实源，World 级一份。
 * SM-ACTION-LOCK 两态由 ActiveActionRowId 派生（不另存状态位）。零倒计时字段（一律绝对 SimSeconds）。
 * 战斗态不落盘状态位、锚点事实落盘（B14 两锚点；完整判据三锚点进入 + 脱战，ADR-S-0021 D-4）。
 * CooldownEndByAction 形状先交、本批永不写入（冷却段实现归 C8，OPEN-0237 ✅）。无发号器。
 */
USTRUCT(BlueprintType)
struct FAnjiaoInpActionGate
{
	GENERATED_BODY()

	/** 当前持锁动作行 ID（ACTION-EXEC-* 行）；空 = 空闲。态由它派生。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Input")
	FName ActiveActionRowId;

	/** 执行窗口截止绝对模拟秒（起锁时一次写死，中途不改写；恒定不接受比率项）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Input")
	int64 ExecEndSimSeconds = -1;

	/** 站定起点绝对秒（任何移动即重写为哨兵重新起算）；够不够阈值是派生。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Input")
	int64 StandStillSinceSimSeconds = -1;

	/** 键 = 动作行 ID、值 = 冷却截止绝对秒；哨兵 = 无冷却限制。本批永不写入（OPEN-0237 ✅，C8 才写）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Input")
	TMap<FName, int64> CooldownEndByAction;

	/** 反应类动作冷却截止绝对秒（哨兵 = 无限制）；与 CooldownEndByAction 分开存（全角色一份）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Input")
	int64 ReactionCooldownEndSimSeconds = -1;

	/** 最后战斗态锚点绝对秒（B14 新增）；三锚点任一刷新；−1 = 无锚点（读档后态派生 OUT_OF_COMBAT）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Input")
	int64 LastCombatAnchorSimSeconds = -1;

	/** 本次战斗进入锚点绝对秒（B14 新增）；OUT_OF_COMBAT→IN_COMBAT 时写入；−1 = 无进入锚点。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Input")
	int64 CombatEntryAnchorSimSeconds = -1;

	/** 全局版本冗余校验副本。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Input")
	int32 SchemaVersion = 0;
};