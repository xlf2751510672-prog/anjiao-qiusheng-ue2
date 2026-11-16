// Anjiao · MOD-CHT 叠加与查表纯函数集（C5；API-CHT-001 / 002 / 003）。
// 落点说明（同 AnjiaoAttributeRules / 21-world §4 修正注）：模块卡 23 §4 原写「AnjiaoCore 声明 + AnjiaoSim 实现」。
// ANJIAOCORE_API 导出的自由函数必须在导出模块内实现——跨模块定义触发 MSVC C4273 dll 链接不一致；
// 本函数集无状态、零 Sim 依赖，故声明与实现同落 AnjiaoCore（契约签名零改动，落点调整记 C5 回执）。
// 纪律：全库唯一「池内取最高」实现点（GWT-CHT-06）；数值一律 ↑ INT-AC / INT-PROFICIENCY / FORM-STACK-01，
// 不重抄阈值、不填 ⛔ 值；零随机、零副作用、免构造 Actor 全覆盖单测（GWT-CHT-01）。
#pragma once

#include "CoreMinimal.h"
#include "State/AnjiaoCharacterState.h"
#include "State/AnjiaoCombatState.h"

namespace AnjiaoStackRules
{
	/**
	 * API-CHT-003：叠加求值（FORM-STACK-01 全库唯一实现，无状态纯函数）。
	 * 池内取最高、池间相加（第①条）；同类跨系统不叠加（第②条，同池即同维度）；
	 * 比率型走乘法（第③条，千分比定点），乘法链按 SourceId 字典序枚举（ADR-S-0010 D-4）。
	 * 失败语义：同 SourceId 两项 / 池名为空 / 比率越出千分比域 → Development 断言。
	 * 加值型同值决胜 [技术值]：RegisteredAtSimSeconds 较新者胜，再同则 SourceId 字典序大者胜（记回执）。
	 */
	ANJIAOCORE_API FAnjiaoStackOutcome EvaluateStacks(TConstArrayView<FAnjiaoStackContribution> Items);

	/**
	 * API-CHT-001：AC 合计（↑ INT-AC：护甲AC + 敏捷调整值(如适用) + 盾牌加值 + 其他加值）。
	 * 载荷由 API-CHR-013 出，本函数不读角色；其他加值经 API-CHT-003 合算（同类取最高）。
	 * 未登记来源（bRegistered=false）= 不计入（≠0，B3 语义）；重复 SourceId → 断言，不回退无护甲默认值。
	 */
	ANJIAOCORE_API int32 GetArmorClass(const FAnjiaoArmorClassInputs& Inputs);

	/**
	 * API-CHT-002：熟练加值四阶查表（↑ INT-PROFICIENCY：1–4 级 +1 / 5–8 级 +2 / 9–11 级 +3 / 12 级 +4，
	 * ADR-0030 D-4；玩家与怪物同一实现）。Level 越界（<1 或 >12，↑ INT-LEVEL-CAP）→ 断言，禁钳到最高档。
	 */
	ANJIAOCORE_API int32 ProficiencyBonusOf(int32 Level);
}