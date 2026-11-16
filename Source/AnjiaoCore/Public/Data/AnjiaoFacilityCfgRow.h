// Anjiao · DT_FacilityCfg RowStruct（C9 MOD-BLD；形状照 60-DATA-MODEL/67 §3，[契约已定]）。
// 本层自有技术配置表（第十四张），不是需求层八类业务表，不参与 TAB-ASSETS 绑定口径。
// 行 ID 命名 FAC-<Kind>-<域>-<档>（例 FAC-BUILD-POT / FAC-WEAR-L3-KILN-WALL / FAC-SCAN-POT）；改名即断链。
// 八组行：SCAN-*／BUILD-*·UPGRADE-*·DEMOLISH-*／PRODUCTION-*／WEAR-L3-*／STORAGE-ORDER-*／ASSESS-*
// + 三组 ⛔ 空列：SLOWDOWN-*（OPEN-0231/0232 ✅已决只填表）／MEDICAL-*（OPEN-0233 ✅已决）／RECOVERY-*（OPEN-0008）。
// 本批一行都不填；缺行即断言报号，禁止回退默认值（L3 / ADR-S-0012 D-1）。
// 业务列（占地/建造成本/驱动/周期投入产出）在 DT_Facilities 业务表（FAnjiaoFacilityRow），本表不承载。
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Data/AnjiaoCharacterEnums.h"
#include "Data/AnjiaoFacilityFoodEnums.h"
#include "AnjiaoFacilityCfgRow.generated.h"

/**
 * FAnjiaoFacilityCfgRow ← DT_FacilityCfg（67 §3）。
 * Numer/Denum = 通用定点标量载体（同 DT_ItemCfg [技术值]：整数行 Denum=1，倍率/千分比行作分子分母）。
 * Lower/Upper 仅 BAND_EDGE 用（档区间）；Seconds 仅工时/周期/宽限行用（绝对模拟秒口径 ↑ INT-GAME-DAY）。
 * Band = 档成员名或行组子标签（如 DEMOLISH 三模式、WEAR-L3 停产档名）。
 * Subject = 行组域标签（SCAN/BUILD/UPGRADE/DEMOLISH/PRODUCTION/WEAR-L3/STORAGE-ORDER/ASSESS/SLOWDOWN/MEDICAL/RECOVERY）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoFacilityCfgRow : public FTableRowBase
{
	GENERATED_BODY()

	/** 行 ID（FAC-* 命名，改名即断链）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|FacilityCfg")
	FName Id;

	/** 行类别（复用 62 §2.11 TYP-CFG-KIND）：BAND_EDGE/PERIOD/RATE/MULT/FLAG/CAP。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|FacilityCfg")
	EAnjiaoCfgKind Kind = EAnjiaoCfgKind::BAND_EDGE;

	/** 该行属于哪个域（SCAN/BUILD/UPGRADE/DEMOLISH/PRODUCTION/WEAR-L3/STORAGE-ORDER/ASSESS/SLOWDOWN/MEDICAL/RECOVERY）或设施行。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|FacilityCfg")
	FName Subject;

	/** BAND_EDGE 行对应的档成员名（WEAR-L3 档 / ASSESS F 档 / DEMOLISH 模式子标签）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|FacilityCfg")
	FName Band;

	/** 仅 WEAR-L3-* 行用：触发标签（四成员；S3 只推进 PER_PERIOD_DAY 一类）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|FacilityCfg")
	EAnjiaoWearTrigger WearTrigger = EAnjiaoWearTrigger::PER_PERIOD_DAY;

	/** 定点分子（工时系数/退料率/倍率/系数/档边界/每步量全走这两列）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|FacilityCfg")
	int32 Numer = 0;

	/** 定点分母（整数行 = 1）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|FacilityCfg")
	int32 Denum = 0;

	/** 仅 BAND_EDGE 用：区间下界（开闭语义 ↑ 需求层档位表）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|FacilityCfg")
	int32 Lower = 0;

	/** 仅 BAND_EDGE 用：区间上界。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|FacilityCfg")
	int32 Upper = 0;

	/** 工时/周期/宽限（绝对模拟秒口径 ↑ INT-GAME-DAY；游戏内刻度经 API-WRL-007 换算）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|FacilityCfg")
	int32 Seconds = 0;

	/** 仅 FLAG 用（升级不吃递增项 / 分段许可 / 仓储宿主标记等）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|FacilityCfg")
	bool Flag = false;

	/** 通用行引用清单（BUILD/UPGRADE 退料行 / STORAGE 容器行 / PRODUCTION 维度行等；结构列，值 ⛔OPEN-0008）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|FacilityCfg")
	TArray<FName> RefRowIds;

	/** 求值舍入口径（复用 62 TYP-ROUNDING-MODE；体力结算口径归 MOD-CHR，本表只承载设施侧取整）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|FacilityCfg")
	EAnjiaoRoundingMode RoundingMode = EAnjiaoRoundingMode::FLOOR;

	/** 逐行写需求层出处（使「表里为什么是这个数」可机械审计）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|FacilityCfg")
	FString SourceRef;
};