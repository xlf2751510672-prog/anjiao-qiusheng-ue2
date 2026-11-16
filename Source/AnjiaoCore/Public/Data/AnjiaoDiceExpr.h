// Anjiao · TYP-DICE-EXPR 骰子表达式（C2 实装 65-structs-combat §2.2；B4 契约）。
// 入参由调用方从内容表读出后构造（服务不查表，ARC-RNG 1.1）；不落盘、不进 RUN-*。
// C2 建 EXPR；TYP-DICE-RESULT 已由 C5 落 State/AnjiaoCombatState.h（FAnjiaoDiceResult）。
#pragma once

#include "CoreMinimal.h"
#include "Data/AnjiaoCombatEnums.h"
#include "AnjiaoDiceExpr.generated.h"

/**
 * TYP-DICE-EXPR（65 §2.2，[契约已定]）。N dM + 调整值 + 优劣势。
 * 默认值 = 未设置（0/0/0/NONE）：合法性（Count≥1、Faces≥2）由唯一入口 API-CHT-DIE（C5）
 * 断言把关，本层不预填任何 gameplay 值（L3）。调整值从哪来不在此解释（合计归 API-CHT-003）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoDiceExpr
{
	GENERATED_BODY()

	/** 骰数（↑ INT-DIE-ROLL 的 N；合法域 ≥1 由 API-CHT-DIE 把关）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Dice")
	int32 Count = 0;

	/** 面数（↑ INT-DIE-ROLL 的 dM；合法域 ≥2 由 API-CHT-DIE 把关）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Dice")
	int32 Faces = 0;

	/** 有符号调整值（本结构只求值，不解释它从哪来）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Dice")
	int32 Modifier = 0;

	/** 优劣势三值（双骰取高/取低全工程仅 API-CHT-DIE 一处实现，INV-01）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Dice")
	EAnjiaoAdvantage Advantage = EAnjiaoAdvantage::NONE;
};