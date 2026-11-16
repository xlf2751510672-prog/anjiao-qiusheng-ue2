// Anjiao · DT_EcoCfg RowStruct（C10 MOD-ECO；形状照 60-DATA-MODEL/68 §3，[契约已定]）。
// 本层自有技术配置表（第十六张），不是需求层八类业务表，不参与 TAB-ASSETS 绑定口径。
// 行 ID 命名 ECO-<Kind>-<域>-<档>（例 ECO-SPAN-CORPSE-MEDIUM / ECO-SPAWN-CAP-WOLF / ECO-THERMAL-BAND-3）；改名即断链。
// 行组：CORPSE-SPAN-*／CORPSE-STAGE-*／SPAWN-*／GATHER-*／REGEN-*／TRAIL-*／CORPSE-ROW-*（尸体映射）；
//       THERMAL-*（OPEN-0229 已决后果，本批按 ADR-0028 第 9 条填行）；SEASON-YIELD-*（⛔OPEN-0222 空列）。
// 除 THERMAL-* 已决行外，其余行值一律留空（⛔OPEN-0008）；缺行即断言报号，禁止回退默认值（L3 / ADR-S-0012 D-1）。
// 产出物七字段（数量/概率/单件重/鲜度/标签/品质）不在本表——它们是 TYP-CREATURE-ROW 的列（63）。
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Data/AnjiaoCharacterEnums.h"
#include "Data/AnjiaoContentEnums.h"
#include "AnjiaoEcoCfgRow.generated.h"

/**
 * FAnjiaoEcoCfgRow ← DT_EcoCfg（68 §3）。
 * Numer/Denum = 通用定点标量载体（同 DT_FoodCfg [技术值]：整数行 Denum=1，倍率/千分比行作分子分母）。
 * Lower/Upper 仅 BAND_EDGE 用（CORPSE-STAGE 剩余比例千分比区间 / THERMAL-BAND 缺口区间）。
 * Seconds 仅周期/时长行用（绝对模拟秒口径 ↑ INT-GAME-DAY；游戏日经 API-WRL-007 换算）。
 * Band = 档成员名或子标签（尸体阶段名/失温档序号/参数子标签）。
 * Subject = 行组域标签（CORPSE-SPAN/CORPSE-STAGE/SPAWN/GATHER/REGEN/TRAIL/CORPSE-ROW/THERMAL/SEASON-YIELD）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoEcoCfgRow : public FTableRowBase
{
	GENERATED_BODY()

	/** 行 ID（ECO-* 命名，改名即断链）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|EcoCfg")
	FName Id;

	/** 行类别（复用 62 §2.11 TYP-CFG-KIND）：BAND_EDGE/PERIOD/RATE/MULT/FLAG/CAP。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|EcoCfg")
	EAnjiaoCfgKind Kind = EAnjiaoCfgKind::BAND_EDGE;

	/** 该行属于哪个域（CORPSE-SPAN/CORPSE-STAGE/SPAWN/GATHER/REGEN/TRAIL/CORPSE-ROW/THERMAL/SEASON-YIELD）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|EcoCfg")
	FName Subject;

	/** BAND_EDGE 行对应的档成员名（尸体阶段/失温档）或参数子标签；CORPSE-SPAN 行 = 体型档名。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|EcoCfg")
	FName Band;

	/** 定点分子（系数/概率千分比/周期/阈值全走这两列）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|EcoCfg")
	int32 Numer = 0;

	/** 定点分母（整数行 = 1）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|EcoCfg")
	int32 Denum = 0;

	/** 仅 BAND_EDGE 用：区间下界（开闭语义 ↑ 需求层档位表）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|EcoCfg")
	int32 Lower = 0;

	/** 仅 BAND_EDGE 用：区间上界。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|EcoCfg")
	int32 Upper = 0;

	/** 时长/窗口/周期（绝对模拟秒口径 ↑ INT-GAME-DAY；游戏日经 API-WRL-007 换算）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|EcoCfg")
	int32 Seconds = 0;

	/** 仅 FLAG 用（连根采集标记 / 不可腐坏例外等）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|EcoCfg")
	bool Flag = false;

	/** 通用行引用清单（CORPSE-ROW 尸体行映射 / GATHER 刀具行 / THERMAL 后果参数行等；结构列）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|EcoCfg")
	TArray<FName> RefRowIds;

	/** 求值舍入口径（复用 62 TYP-ROUNDING-MODE）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|EcoCfg")
	EAnjiaoRoundingMode RoundingMode = EAnjiaoRoundingMode::FLOOR;

	/** 逐行写需求层出处（使「表里为什么是这个数」可机械审计）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|EcoCfg")
	FString SourceRef;
};