// Anjiao · DT_CombatCfg RowStruct（C5 实装 65-structs-combat §4；本层自有技术配置表，非需求层业务表）。
// 纪律：字段名/类型逐一照 65 §4（首列名是 Id）；行值一律 ⛔OPEN-0008 由内容批次落表，
// 本文件只有「列与类型」，零行值、零 SchemaVersion（GWT-DATA-06）。
// 四组空列 = 四个接缝：CRIT-*（OPEN-0224 判据已决值待填）/ HP-TERM-STR（OPEN-0225）/
// MITIG-*（OPEN-0226 首版空集）/ TRUNC-*（OPEN-0227）。缺被引用行 → SEQ-BOOT 断言报号（GWT-CHT-07/09）。
// OPEN-0228 不落本表（缺的是类型成员不是数值）：INTERNAL_FAILURE 已在 EAnjiaoDamageType（C2）。
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Data/AnjiaoCharacterEnums.h"
#include "AnjiaoCombatCfgRow.generated.h"

/**
 * DT_CombatCfg（65 §4，[契约已定] 形状）。暴击档/抗性档位/上限项三处若各自硬编码，
 * API-CHT-006/005/004 就要各写一遍阈值（L1）⇒ 集中一张表，裁决后只填表不改代码。
 * 行 ID 命名 CMB-<Kind 简名>-<域>-<档>；改名即断链（启动断言与接缝都读它）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoCombatCfgRow : public FTableRowBase
{
	GENERATED_BODY()

	/** 行 ID（快照索引键；例 CMB-CRIT-RANGE-BASE / CMB-HP-TERM-STR / CMB-FLAG-CRIT-DOUBLES-DICE）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|CombatCfg")
	FName Id;

	/** 行种类（复用 62 §2.11 枚举）：BAND_EDGE / PERIOD / RATE / MULT / FLAG / CAP。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|CombatCfg")
	EAnjiaoCfgKind Kind = EAnjiaoCfgKind::MULT;

	/** 该行属于哪个骰池/抗性类别/上限项（内容行 ID 或本表类别名）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|CombatCfg")
	FName Subject;

	/** 定点分子（倍率、千分比、上限项系数）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|CombatCfg")
	int32 Numer = 0;

	/** 定点分母。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|CombatCfg")
	int32 Denum = 0;

	/** 仅 FLAG 用（例：固定加值是否随暴击翻倍——已决不翻，ADR-0028 第 4 条③）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|CombatCfg")
	bool Flag = false;

	/** 仅暴击档用：自然值区间下界（基础档 20–20、勇士 19–20，值归内容批次）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|CombatCfg")
	int32 RangeFrom = 0;

	/** 仅暴击档用：自然值区间上界。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|CombatCfg")
	int32 RangeTo = 0;

	/** 求值舍入口径（复用 62；战斗侧首版无 RATE 行）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|CombatCfg")
	EAnjiaoRoundingMode RoundingMode = EAnjiaoRoundingMode::FLOOR;

	/** 逐行需求层出处（需/13-combat 3.4.2 / INT-DAMAGE-TYPE / OPEN-0224），使表值可机械审计。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|CombatCfg")
	FString SourceRef;
};