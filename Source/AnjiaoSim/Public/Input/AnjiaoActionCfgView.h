// Anjiao · DT_ActionCfg 启动期只读视图（C8；同 C5 AnjiaoCombatCfgView 手法）。
// 普通 C++ 结构（非 USTRUCT）：不进 GC/存档；唯一 writer = 启动期加载（生产）或测试夹具注入口。
// 生产路径经共享受检加载器 → BuildActionConfigView 成型；缺行启动断言报 OPEN 号（GWT-INP-05）。
// 行 ID 常量集 [技术值]（命名约定，非规则数值）：行值仍 ⛔OPEN-0008/OPEN-0016 由内容批次落表。
#pragma once

#include "CoreMinimal.h"
#include "Algo/Sort.h"
#include "Data/AnjiaoActionCfgRow.h"

/** ACT-* 行 ID 常量（结构锚点；改名即断链）。 */
namespace AnjiaoActionCfgIds
{
	// ACTION-EXEC-*（执行窗口；首发近战/远程攻击 + 反应）
	inline const FName ExecAttackMelee = FName(TEXT("ACT-EXEC-ATTACK-MELEE"));
	inline const FName ExecAttackRanged = FName(TEXT("ACT-EXEC-ATTACK-RANGED"));
	inline const FName ExecReaction = FName(TEXT("ACT-EXEC-REACTION"));

	// ACTION-INTERVAL-*（攻击间隔基准 = 冷却时长；OPEN-0237 ✅已决，C8 写入）
	inline const FName IntervalAttackMelee = FName(TEXT("ACT-INTERVAL-ATTACK-MELEE"));
	inline const FName IntervalAttackRanged = FName(TEXT("ACT-INTERVAL-ATTACK-RANGED"));

	// ACTION-RELOAD-*（远程装填；装填计入冷却）
	inline const FName ReloadRanged = FName(TEXT("ACT-RELOAD-RANGED"));

	// STAND-*（站定阈值 + 豁免位）
	inline const FName StandRanged = FName(TEXT("ACT-STAND-RANGED"));

	// COMBAT-*（战斗态脱战秒数；OPEN-0238 ✅已决，值 ⛔OPEN-0008）
	inline const FName CombatExit = FName(TEXT("ACT-COMBAT-EXIT"));

	// 准入拒绝理由行 ID（BlockReasonRowId；门控只出理由行 ID，不重抄规则）
	inline const FName BlockLocked = FName(TEXT("ACT-BLOCK-LOCKED"));
	inline const FName BlockVigor = FName(TEXT("ACT-BLOCK-VIGOR"));
	inline const FName BlockHunger = FName(TEXT("ACT-BLOCK-HUNGER"));
	inline const FName BlockBroken = FName(TEXT("ACT-BLOCK-BROKEN"));
	inline const FName BlockCooldown = FName(TEXT("ACT-BLOCK-COOLDOWN"));
	inline const FName BlockUnknownRow = FName(TEXT("ACT-BLOCK-UNKNOWN-ROW"));
}

/**
 * FAnjiaoActionCfgView — DT_ActionCfg 值拷贝视图。Rows 全量；FindRow 缺行返回 nullptr。
 * bReady = 已成型；调用方 checkf 报 OPEN 号 + 捕获态守卫。
 */
struct FAnjiaoActionCfgView
{
	TMap<FName, FAnjiaoActionCfgRow> Rows;
	bool bReady = false;

	const FAnjiaoActionCfgRow* FindRow(FName RowId) const
	{
		return Rows.Find(RowId);
	}

	/** 按前缀取行组（ACTION-EXEC-* / SWAP-LOCK-* 等）。 */
	TArray<const FAnjiaoActionCfgRow*> RowsWithPrefix(const FString& Prefix) const
	{
		TArray<const FAnjiaoActionCfgRow*> Out;
		for (const TPair<FName, FAnjiaoActionCfgRow>& P : Rows)
		{
			if (P.Key.ToString().StartsWith(Prefix))
			{
				Out.Add(&P.Value);
			}
		}
		// 指针数组用 Algo::Sort（TArray::Sort 的 TDereferenceWrapper 会解引用指针元素，C5 教训）。
		Algo::Sort(Out, [](const FAnjiaoActionCfgRow* A, const FAnjiaoActionCfgRow* B)
		{
			return A->Id.LexicalLess(B->Id);
		});
		return Out;
	}
};

/** 行组成型（生产加载与测试注入共用）：值拷贝 + 启动断言。跨模块测试调用须导出（C7 教训）。 */
ANJIAOSIM_API void BuildActionConfigView(const TMap<FName, FAnjiaoActionCfgRow>& Rows, FAnjiaoActionCfgView& OutView);