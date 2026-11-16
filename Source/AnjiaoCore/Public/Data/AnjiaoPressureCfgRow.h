// Anjiao · DT_PressureCfg RowStruct（C4 实装 62-structs §2.11；本层自有技术配置表，非需求层业务表）。
// 纪律：十列字段名/类型/列序逐一照 62（首列名是 Id，不是 RowId）；行值一律 ⛔OPEN-0008 由内容批次落表，
// 本文件只有「列与类型」，零行值、零 SchemaVersion（GWT-DATA-06：Data/ 不得出现 SchemaVersion）。
// 启动期纪律（GWT-ATTR-08）：任一被引用行缺失 → SEQ-BOOT 断言失败报 OPEN-0223 + 行 ID，禁回退默认值。
// RoundingMode 无 NONE/UNKNOWN 成员（61 禁设）；「为空」守卫以「被引用行缺失」为主判据（空表必触发）。
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Data/AnjiaoCharacterEnums.h"
#include "AnjiaoPressureCfgRow.generated.h"

/**
 * DT_PressureCfg（62 §2.11，[契约已定] 形状）。40-STATE/41 守卫、API-CHR-007 效果位、
 * JOB-PRESSURE-TICK 周期必须读同一批行（否则阈值三地各写一遍，违 L1）。
 * 行 ID 命名 PRS-<Kind 简名>-<域>-<档>（BAND_EDGE 简写 BAND）；改名即断链。
 */
USTRUCT(BlueprintType)
struct FAnjiaoPressureCfgRow : public FTableRowBase
{
	GENERATED_BODY()

	/** 行 ID（快照索引键；PeriodNextDueSimSeconds 的键、41 守卫都读它）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|PressureCfg")
	FName Id;

	/** 归属哪条压力。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|PressureCfg")
	EAnjiaoPressureId Pressure = EAnjiaoPressureId::HUNGER;

	/** 行种类：BAND_EDGE / PERIOD / RATE / MULT / FLAG / CAP。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|PressureCfg")
	EAnjiaoCfgKind Kind = EAnjiaoCfgKind::BAND_EDGE;

	/** 仅 BAND_EDGE 用：区间下界（开闭语义 ↑ 需求层阈值表）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|PressureCfg")
	int32 Lower = 0;

	/** 仅 BAND_EDGE 用：区间上界。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|PressureCfg")
	int32 Upper = 0;

	/**
	 * 定点分子。RATE 行＝RegenAccumulators 进位分子（如体力恢复 5+CON 调整值）；
	 * PERIOD/CAP/MULT/FLAG 行复用本列作通用标量载体（[技术值]，设计点①：Denum=1 表整数）。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|PressureCfg")
	int32 Numer = 0;

	/** 定点分母（RATE 进位阈值，如 5）；非 RATE 行恒 1（[技术值] 设计点①）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|PressureCfg")
	int32 Denum = 0;

	/** 仅 RATE 用：取整口径（OPEN-0223 ✅ 裁决后只填本列；空值/缺行 → 启动断言）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|PressureCfg")
	EAnjiaoRoundingMode RoundingMode = EAnjiaoRoundingMode::ACCUMULATE;

	/** BAND_EDGE 行对应的档成员（40-STATE/41 守卫读这一列）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|PressureCfg")
	EAnjiaoPressureBand Band = EAnjiaoPressureBand::HUNGER_SATED;

	/** 逐行需求层出处（需/12-character 第 3.5.x 节 / INT-* / INV-05），使表值可机械审计。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|PressureCfg")
	FString SourceRef;
};