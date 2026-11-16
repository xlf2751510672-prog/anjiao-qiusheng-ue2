// Anjiao · DT_DunCfg RowStruct（C11 MOD-DUN；形状照 60-DATA-MODEL/72 §3，[契约已定]）。
// 本层自有技术配置表（第十二张），不是需求层八类业务表，不参与 TAB-ASSETS 绑定口径。
// 行 ID 命名 DUN-<Kind>-<域>-<档>（例 DUN-INS-LIFE-FIXED / DUN-INS-EQUIP-RATIO-2）；改名即断链。
// 行组：INS-LIFE-*（生命险固定 200/300 + 比例 13% + 涨价窗口 2 游戏日）/INS-EQUIP-*（装备险 8%/15% + 上限 2 件）
//       ——OPEN-0203 ✅ 用户拍板已决写实（改固定部分须用户同意，ADR-S-0020 D-4）；
//       GEN-*/ROOM-*/EXIT-*/PRESS-*（生成规模/房间/撤离点/压力组合阈值）值 [初值] 留空 ⛔OPEN-0008。
// 掉落数值不在本表（唯一源 TYP-CREATURE-ROW.Drops，24-equip-item §4.6；R1 不建第二份概率/件数）。
// 缺行即触发式断言报号，禁止回退默认值（L3 / ADR-S-0012 D-1）。
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Data/AnjiaoCharacterEnums.h"
#include "AnjiaoDunCfgRow.generated.h"

/**
 * FAnjiaoDunCfgRow ← DT_DunCfg（72 §3）。
 * Numer/Denum = 通用定点标量载体（同 DT_EcoCfg [技术值]：整数行 Denum=1，比率/千分比行作分子分母）。
 * Lower/Upper 仅 BAND_EDGE 用（GEN 房间数区间等；保留面暂无档区间行，留列）。
 * Seconds 仅周期/时长行用（涨价窗口游戏日经 API-WRL-007 换算绝对秒；本列存游戏日数，Denum=1）。
 * Band = 参数子标签（FIXED/SURCHARGE/RATIO/WINDOW/COUNT-CAP/ROOMS/EXIT 等）。
 * Subject = 行组域标签（INS-LIFE/INS-EQUIP/GEN/ROOM/EXIT/PRESS）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoDunCfgRow : public FTableRowBase
{
	GENERATED_BODY()

	/** 行 ID（DUN-* 命名，改名即断链）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|DunCfg")
	FName Id;

	/** 行类别（复用 62 §2.11 TYP-CFG-KIND）：BAND_EDGE/PERIOD/RATE/MULT/FLAG/CAP。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|DunCfg")
	EAnjiaoCfgKind Kind = EAnjiaoCfgKind::CAP;

	/** 该行属于哪个域（INS-LIFE/INS-EQUIP/GEN/ROOM/EXIT/PRESS）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|DunCfg")
	FName Subject;

	/** 参数子标签（FIXED/SURCHARGE/RATIO/WINDOW/COUNT-CAP/ROOMS/EXIT 等）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|DunCfg")
	FName Band;

	/** 定点分子（固定金币/比例千分比/件数上限/房间数全走这两列）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|DunCfg")
	int32 Numer = 0;

	/** 定点分母（整数行 = 1）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|DunCfg")
	int32 Denum = 0;

	/** 仅 BAND_EDGE 用：区间下界（GEN 房间数区间等）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|DunCfg")
	int32 Lower = 0;

	/** 仅 BAND_EDGE 用：区间上界。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|DunCfg")
	int32 Upper = 0;

	/** 时长/窗口/周期（涨价窗口存游戏日数；绝对秒经 API-WRL-007 换算）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|DunCfg")
	int32 Seconds = 0;

	/** 仅 FLAG 用（保留面暂无，留列）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|DunCfg")
	bool Flag = false;

	/** 通用行引用清单（ROOM 模板池/EXIT 撤离点结构映射等；结构列）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|DunCfg")
	TArray<FName> RefRowIds;

	/** 求值舍入口径（复用 62 TYP-ROUNDING-MODE；保险比例 round 四舍五入）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|DunCfg")
	EAnjiaoRoundingMode RoundingMode = EAnjiaoRoundingMode::FLOOR;

	/** 逐行写需求层出处（使「表里为什么是这个数」可机械审计）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|DunCfg")
	FString SourceRef;
};