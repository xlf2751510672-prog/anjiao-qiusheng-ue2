// Anjiao · DT_FoodCfg RowStruct（C9 MOD-FOOD；形状照 60-DATA-MODEL/67 §3，[契约已定]）。
// 本层自有技术配置表（第十五张），不是需求层八类业务表，不参与 TAB-ASSETS 绑定口径。
// 行 ID 命名 FOOD-<Kind>-<域>-<档>（例 FOOD-BAND-SPOIL-NEAR / FOOD-MULT-MONOTONY-N2 / FOOD-METAB-BASE）；改名即断链。
// 行组：SPOIL-BAND-*／SPOIL-EXCEPT-*／MONOTONY-*／BURNT-*／MEAL-CAP-*／SATIETY-*／PREPROC-*／FLAVOR-*／
// RISK-*／INGEST-*·INGEST-INTERRUPT-*／HUNGER-EFFECT-*／METAB-*。
// 本批一行都不填；缺行即断言报号，禁止回退默认值（L3 / ADR-S-0012 D-1）。
// 业务列（恢复量/保质期/工艺档/增益请求）在 DT_Food 业务表（FAnjiaoFoodRow），本表不承载。
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Data/AnjiaoCharacterEnums.h"
#include "Data/AnjiaoFacilityFoodEnums.h"
#include "AnjiaoFoodCfgRow.generated.h"

/**
 * FAnjiaoFoodCfgRow ← DT_FoodCfg（67 §3）。
 * Numer/Denum = 通用定点标量载体（同 DT_ItemCfg [技术值]：整数行 Denum=1，倍率/千分比行作分子分母）。
 * Lower/Upper 仅 BAND_EDGE 用（SPOIL-BAND 剩余比例千分比区间 / MONOTONY 次数区间 / MEAL-CAP 阈值）。
 * Seconds 仅 INGEST/BURNT/PREPROC/SATIETY 窗口行用（绝对模拟秒口径 ↑ INT-GAME-DAY）。
 * Band = 档成员名或子标签（层名/单调档/风险档/进食档/代谢参数名）。
 * Subject = 行组域标签（SPOIL-BAND/SPOIL-EXCEPT/MONOTONY/BURNT/MEAL-CAP/SATIETY/PREPROC/FLAVOR/RISK/INGEST/INGEST-INTERRUPT/HUNGER-EFFECT/METAB）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoFoodCfgRow : public FTableRowBase
{
	GENERATED_BODY()

	/** 行 ID（FOOD-* 命名，改名即断链）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|FoodCfg")
	FName Id;

	/** 行类别（复用 62 §2.11 TYP-CFG-KIND）：BAND_EDGE/PERIOD/RATE/MULT/FLAG/CAP。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|FoodCfg")
	EAnjiaoCfgKind Kind = EAnjiaoCfgKind::BAND_EDGE;

	/** 该行属于哪个域（SPOIL-BAND/SPOIL-EXCEPT/MONOTONY/BURNT/MEAL-CAP/SATIETY/PREPROC/FLAVOR/RISK/INGEST/INGEST-INTERRUPT/HUNGER-EFFECT/METAB）或食物行。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|FoodCfg")
	FName Subject;

	/** BAND_EDGE 行对应的档成员名（层/单调档/风险档/进食档）或 METAB 参数名子标签。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|FoodCfg")
	FName Band;

	/** 仅 PREPROC-* 行用：预处理类别（七成员）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|FoodCfg")
	EAnjiaoPreprocessKind PreprocessKind = EAnjiaoPreprocessKind::RINSE;

	/** 定点分子（系数/概率千分比/恢复修正/代谢参数全走这两列）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|FoodCfg")
	int32 Numer = 0;

	/** 定点分母（整数行 = 1）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|FoodCfg")
	int32 Denum = 0;

	/** 仅 BAND_EDGE 用：区间下界（开闭语义 ↑ 需求层档位表）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|FoodCfg")
	int32 Lower = 0;

	/** 仅 BAND_EDGE 用：区间上界。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|FoodCfg")
	int32 Upper = 0;

	/** 时长/窗口/宽限（绝对模拟秒口径 ↑ INT-GAME-DAY；游戏内刻度经 API-WRL-007 换算）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|FoodCfg")
	int32 Seconds = 0;

	/** 仅 FLAG 用（不计入单调项 / 冷冻例外 / 罐装例外 / 不可腐坏清单 / 净水产物等）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|FoodCfg")
	bool Flag = false;

	/** 通用行引用清单（PREPROC 对象行 / FLAVOR 组合行 / RISK 毒素骰式行等；结构列，值 ⛔OPEN-0008）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|FoodCfg")
	TArray<FName> RefRowIds;

	/** 求值舍入口径（复用 62 TYP-ROUNDING-MODE；体力恢复取整归 MOD-CHR，本表只承载食物侧取整）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|FoodCfg")
	EAnjiaoRoundingMode RoundingMode = EAnjiaoRoundingMode::FLOOR;

	/** 逐行写需求层出处（使「表里为什么是这个数」可机械审计）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|FoodCfg")
	FString SourceRef;
};