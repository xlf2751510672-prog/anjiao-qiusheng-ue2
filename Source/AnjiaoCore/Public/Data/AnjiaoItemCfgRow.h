// Anjiao · DT_ItemCfg RowStruct（C6 MOD-ITEM；形状照 60-DATA-MODEL/66 §4，[契约已定]）。
// 本层自有技术配置表（第十二张），不是需求层八类业务表，不参与 TAB-ASSETS 绑定口径。
// 行 ID 命名 ITM-<Kind 简名>-<域>-<档>（例 ITM-BAND-ENCUMBRANCE-OVERLOADED / ITM-WEAR-HIT-DEALT /
// ITM-FLAG-STACK-USE-QUALITY / ITM-CAP-PROJ-STACK）；改名即断链（40-STATE/42、47 守卫与启动断言都用它）。
// 四组空列 = 四个接缝：CW-*/WP-*（OPEN-0229）、TOOL-WEAR-*（OPEN-0230）、MITIG-*（OPEN-0226）、
// PROJ-CAP-* 的值（OPEN-0026）。本批一行都不填；缺行即 SEQ-BOOT 断言报号，禁止回退默认值（L3）。
// 业务列（重量/价格/类别基准耐久/材质系数/品质系数）一律以需求层 30-SCHEMA 列名为准，本表不承载。
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Data/AnjiaoItemEnums.h"
#include "Data/AnjiaoCombatEnums.h"
#include "Data/AnjiaoCharacterEnums.h"
#include "AnjiaoItemCfgRow.generated.h"

/**
 * FAnjiaoItemCfgRow ← DT_ItemCfg（66 §4 十五列）。
 * Numer/Denum = 通用定点标量载体（同 DT_PressureCfg [技术值]：整数行 Denum=1，倍率/千分比行作分子分母）。
 * Lower/Upper 仅 BAND_EDGE 用（区间开闭语义 ↑ 需求层档位表）；Seconds 仅 SWAP/MAINT/PERIOD 行用。
 */
USTRUCT(BlueprintType)
struct FAnjiaoItemCfgRow : public FTableRowBase
{
	GENERATED_BODY()

	/** 行 ID（ITM-* 命名，改名即断链）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ItemCfg")
	FName Id;

	/** 行类别（复用 62 §2.11 TYP-CFG-KIND）：BAND_EDGE/PERIOD/RATE/MULT/FLAG/CAP。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ItemCfg")
	EAnjiaoCfgKind Kind = EAnjiaoCfgKind::BAND_EDGE;

	/** 该行属于哪个域（ENC/WEAR/DURA-BAND/REPAIR/MAINT/STACK/PROJ-CAP/SWAP/SC/CW/WP/TOOL-WEAR/PREREQ）或内容行。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ItemCfg")
	FName Subject;

	/** 仅 WEAR 与 TOOL-WEAR 行用：损耗原因（11+1 成员）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ItemCfg")
	EAnjiaoWearCause Cause = EAnjiaoWearCause::HIT_DEALT;

	/** 仅 WEAR-TYPED-HIT 行用：复用 B4 十四成员查材质×类型抗性倍率，不建第二套类型枚举。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ItemCfg")
	EAnjiaoDamageType DamageType = EAnjiaoDamageType::BLUNT;

	/** BAND_EDGE 行对应的档成员名（TYP-ENCUMBRANCE-BAND 或 TYP-DURA-BAND，两台派生机共用一列）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ItemCfg")
	FName Band;

	/** 定点分子（倍率、系数、千分比；耐久上限四因子/维修三系数/损耗量/叠加上限全走这两列）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ItemCfg")
	int32 Numer = 0;

	/** 定点分母（整数行 = 1）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ItemCfg")
	int32 Denum = 0;

	/** 仅 BAND_EDGE 用：区间下界（开闭语义 ↑ 需求层档位表）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ItemCfg")
	int32 Lower = 0;

	/** 仅 BAND_EDGE 用：区间上界。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ItemCfg")
	int32 Upper = 0;

	/** 仅 SWAP/MAINT/PERIOD 行用：耗时或周期（绝对模拟秒口径 ↑ INT-GAME-DAY）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ItemCfg")
	int32 Seconds = 0;

	/** 仅 FLAG 用（堆叠键是否含品质段/耐久段；战斗内是否允许换装）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ItemCfg")
	bool Flag = false;

	/** 求值舍入口径（维修体力「同制作三成向上取整」即一行 CEIL；复用 62 TYP-ROUNDING-MODE）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ItemCfg")
	EAnjiaoRoundingMode RoundingMode = EAnjiaoRoundingMode::FLOOR;

	/** 逐行写需求层出处（使「表里为什么是这个数」可机械审计）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ItemCfg")
	FString SourceRef;
};