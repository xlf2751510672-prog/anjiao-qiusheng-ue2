// Anjiao · DT_EconCfg RowStruct（C11 MOD-ECON；形状照 60-DATA-MODEL/71 §3，[契约已定]）。
// 本层自有技术配置表（第十一张），不是需求层八类业务表，不参与 TAB-ASSETS 绑定口径。
// 行 ID 命名 ECON-<Kind>-<域>-<档>（例 ECON-PRICE-BUY-SLOPE / ECON-PRICE-BLACK-SCAM）；改名即断链。
// 🧊 第三十一批冻结（ADR-S-0019 D-1）：BILL-*/RELATION-*/RAID-*/QUOTA-*/QUEST-*/SCALE-* 行组冻结不消费（零代码）；
//   保留 FACTION-*（势力范围群系清单）/PRICE-*（定价）；DRIFT-*/PREMIUM-* 仍待立项（⛔OPEN-0071/0052 空列）。
// 全部行值留空（⛔OPEN-0008）；缺行即触发式断言报号，禁止回退默认值（L3 / ADR-S-0012 D-1）。
// 逐物基准价值不在本表（在 TYP-ITEM-ROW.BaseValueGold，63 §2.1）；本表只承载定价/商人规则参数。
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Data/AnjiaoCharacterEnums.h"
#include "AnjiaoEconCfgRow.generated.h"

/**
 * FAnjiaoEconCfgRow ← DT_EconCfg（71 §3）。
 * Numer/Denum = 通用定点标量载体（同 DT_EcoCfg [技术值]：整数行 Denum=1，比率/千分比行作分子分母）。
 * Lower/Upper 仅 BAND_EDGE 用（本表保留面暂无档区间行，留列）。
 * Seconds 仅周期/时长行用（绝对模拟秒口径 ↑ INT-GAME-DAY；游戏日经 API-WRL-007 换算）。
 * Band = 参数子标签（BUY-SLOPE/BUY-FLOOR/SELL-RATIO/BLACK-RATIO/BLACK-SCAM/CURIO-MULT 等）。
 * Subject = 行组域标签（FACTION/PRICE；冻结组 BILL/RELATION/RAID/QUOTA/QUEST/SCALE 与待立项 DRIFT/PREMIUM 不消费）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoEconCfgRow : public FTableRowBase
{
	GENERATED_BODY()

	/** 行 ID（ECON-* 命名，改名即断链）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|EconCfg")
	FName Id;

	/** 行类别（复用 62 §2.11 TYP-CFG-KIND）：BAND_EDGE/PERIOD/RATE/MULT/FLAG/CAP。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|EconCfg")
	EAnjiaoCfgKind Kind = EAnjiaoCfgKind::MULT;

	/** 该行属于哪个域（FACTION/PRICE；冻结组与待立项组不消费）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|EconCfg")
	FName Subject;

	/** 参数子标签（BUY-SLOPE/BUY-FLOOR/SELL-RATIO/BLACK-RATIO/BLACK-SCAM/CURIO-MULT 等）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|EconCfg")
	FName Band;

	/** 定点分子（系数/概率千分比/斜率分母/倍率全走这两列）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|EconCfg")
	int32 Numer = 0;

	/** 定点分母（整数行 = 1）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|EconCfg")
	int32 Denum = 0;

	/** 仅 BAND_EDGE 用：区间下界（保留面暂无，留列）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|EconCfg")
	int32 Lower = 0;

	/** 仅 BAND_EDGE 用：区间上界。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|EconCfg")
	int32 Upper = 0;

	/** 时长/窗口/周期（绝对模拟秒口径 ↑ INT-GAME-DAY；游戏日经 API-WRL-007 换算）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|EconCfg")
	int32 Seconds = 0;

	/** 仅 FLAG 用（保留面暂无，留列）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|EconCfg")
	bool Flag = false;

	/** 通用行引用清单（FACTION 群系清单等；结构列）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|EconCfg")
	TArray<FName> RefRowIds;

	/** 求值舍入口径（复用 62 TYP-ROUNDING-MODE）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|EconCfg")
	EAnjiaoRoundingMode RoundingMode = EAnjiaoRoundingMode::FLOOR;

	/** 逐行写需求层出处（使「表里为什么是这个数」可机械审计）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|EconCfg")
	FString SourceRef;
};