// Anjiao · DT_MgcCfg RowStruct（C10 MOD-MGC；形状照 60-DATA-MODEL/70 §3，[契约已定]）。
// 本层自有技术配置表（第十张，63:30），不是需求层八类业务表，不参与 TAB-ASSETS 绑定口径。
// 行 ID 命名 MGC-<Kind>-<域>-<档>（例 MGC-CAP-SLOT-L1R3 / MGC-CD-CANTRIP / MGC-BUFF-MEAL-A5）；改名即断链。
// 行组：SLOT-CAP-*／SLOT-RECOVERY-*／CONCENTRATION-*／BUFF-*／MEMORIZE-*／CD-*／SPELL-FLAG-*。
// 本批一行都不填；缺行即断言报号，禁止回退默认值（L3 / ADR-S-0012 D-1，⛔OPEN-0008/0021）。
// 法术内容行（逐法术数值）在 DT_Spells 业务表（FAnjiaoSpellRow），本表不承载。
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Data/AnjiaoCharacterEnums.h"
#include "Data/AnjiaoCombatEnums.h"
#include "AnjiaoMgcCfgRow.generated.h"

/**
 * FAnjiaoMgcCfgRow ← DT_MgcCfg（70 §3）。
 * Numer/Denum = 通用定点标量载体（整数行 Denum=1，倍率/千分比行作分子分母）。
 * Lower/Upper 仅 BAND_EDGE 用（SLOT-CAP 等级区间 / CONCENTRATION 阈值）。
 * Seconds 仅时长行用（CD/SLOT-RECOVERY 时长；绝对模拟秒口径 ↑ INT-GAME-DAY）。
 * Band = 档成员名或子标签（环位/参数子标签/增益池名）。
 * Subject = 行组域标签（SLOT-CAP/SLOT-RECOVERY/CONCENTRATION/BUFF/MEMORIZE/CD/SPELL-FLAG）。
 * Pool/Kind/Value 三列仅 BUFF-* 行用：贡献项形状（TYP-STACK-CONTRIBUTION：池/类型/值/来源），
 * 来源 = 行 ID 自身；合算唯一在 API-CHT-003，本表只承载定义。
 */
USTRUCT(BlueprintType)
struct FAnjiaoMgcCfgRow : public FTableRowBase
{
	GENERATED_BODY()

	/** 行 ID（MGC-* 命名，改名即断链）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|MgcCfg")
	FName Id;

	/** 行类别（复用 62 §2.11 TYP-CFG-KIND）：BAND_EDGE/PERIOD/RATE/MULT/FLAG/CAP。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|MgcCfg")
	EAnjiaoCfgKind Kind = EAnjiaoCfgKind::BAND_EDGE;

	/** 该行属于哪个域（SLOT-CAP/SLOT-RECOVERY/CONCENTRATION/BUFF/MEMORIZE/CD/SPELL-FLAG）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|MgcCfg")
	FName Subject;

	/** BAND_EDGE 行对应的档成员名或参数子标签（环位/冷却类别/记忆参数名）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|MgcCfg")
	FName Band;

	/** 定点分子（法术位数量/成本/阈值/千分比全走这两列）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|MgcCfg")
	int32 Numer = 0;

	/** 定点分母（整数行 = 1）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|MgcCfg")
	int32 Denum = 0;

	/** 仅 BAND_EDGE 用：区间下界（SLOT-CAP 等级区间）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|MgcCfg")
	int32 Lower = 0;

	/** 仅 BAND_EDGE 用：区间上界。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|MgcCfg")
	int32 Upper = 0;

	/** 时长（冷却/恢复时长；绝对模拟秒口径 ↑ INT-GAME-DAY）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|MgcCfg")
	int32 Seconds = 0;

	/** 仅 FLAG 用（SPELL-FLAG 反应类/仪式类标记等）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|MgcCfg")
	bool Flag = false;

	/** 通用行引用清单（BUFF 贡献项多池行 / SPELL-FLAG 对应法术行等；结构列）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|MgcCfg")
	TArray<FName> RefRowIds;

	/** 仅 BUFF-* 行用：贡献项池名（FName 承载，不建池枚举；AC_OTHER/ABILITY_%d/ATTACK_INTERVAL/MOVE 等）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|MgcCfg")
	FName Pool;

	/** 仅 BUFF-* 行用：贡献项类型（加值型/比率型）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|MgcCfg")
	EAnjiaoStackKind StackKind = EAnjiaoStackKind::ADDITIVE;

	/** 仅 BUFF-* 行用：贡献项值（加值型有符号整数；比率型千分比）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|MgcCfg")
	int32 StackValue = 0;

	/** 求值舍入口径（复用 62 TYP-ROUNDING-MODE）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|MgcCfg")
	EAnjiaoRoundingMode RoundingMode = EAnjiaoRoundingMode::FLOOR;

	/** 逐行写需求层出处（使「表里为什么是这个数」可机械审计）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|MgcCfg")
	FString SourceRef;
};