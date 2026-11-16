// Anjiao · DT_ActionCfg RowStruct（C8 实装 69-structs-progression-input §3.2；本层自有技术配置表）。
// 纪律：字段名照 69 §3.2 列要点；行值一律 ⛔OPEN-0008/OPEN-0016 由内容批次落表，
// 本文件只有「列与类型」，零行值、零 SchemaVersion。缺被引用行 → SEQ-BOOT 断言报号（GWT-INP-05）。
// 行组六类：ACTION-EXEC-* / ACTION-INTERVAL-* / ACTION-RELOAD-* / STAND-* / SWAP-LOCK-* / COMBAT-*。
// 冷却段（OPEN-0237 ✅已决：间隔=冷却、执行独立、乘法式成立）写入归 C8；行值仍 ⛔OPEN-0008/0016。
// 执行窗口三段拆分 ⛔OPEN-0205（系统层契约 40/69 仍停单段；需求层 ADR-0030 D-5 已决拆三段 ⇒ 报告项，本批按 C8 行基线单段）。
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "AnjiaoActionCfgRow.generated.h"

/**
 * DT_ActionCfg（69 §3.2，[契约已定] 形状）。行 ID 命名 ACT-<Kind>-<域>-<档>；改名即断链。
 * 换装耗时与「战斗内是否允许」的唯一真源在 MOD-ITEM 的 DT_ItemCfg.SWAP-* 行（ADR-S-0011），
 * SWAP-LOCK-* 只存槽位→动作行 ID 映射 + 指向 SWAP-* 行的引用列，不复制秒数、不复制准入位。
 */
USTRUCT(BlueprintType)
struct FAnjiaoActionCfgRow : public FTableRowBase
{
	GENERATED_BODY()

	/** 行 ID（快照索引键；例 ACT-EXEC-ATTACK-MELEE / ACT-COMBAT-EXIT / ACT-STAND-RANGED）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ActionCfg")
	FName Id;

	/** ACTION-EXEC-*：执行时长（秒，恒定、不接受任何比率项；值 ⛔OPEN-0008/0016）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ActionCfg")
	int32 ExecSeconds = 0;

	/** ACTION-EXEC-*：是否攻击类（供 API-INP-005 锚点①自察）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ActionCfg")
	bool bIsAttack = false;

	/** ACTION-EXEC-*：是否锁移动（攻击动作一律锁移动，↑ 需/13-combat 2.3.4）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ActionCfg")
	bool bLocksMovement = false;

	/** ACTION-EXEC-*：是否反应类（反应冷却全角色一份，不按动作行分键）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ActionCfg")
	bool bIsReaction = false;

	/** ACTION-INTERVAL-*：攻击间隔基准值（= 该动作冷却时长，**千分之一秒**；↑ ADR-0028 第 15 条）。
	 * 内容导入批 [技术值]：需求层逐武器间隔 0.8–2.5s 含小数（需/13-combat §3.2.6），int32 秒列无法承载 ⇒ 毫秒定点。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ActionCfg")
	int32 IntervalMillis = 0;

	/** ACTION-RELOAD-*：远程装填时长（秒；装填计入冷却，与执行窗口并行计时；值 ⛔OPEN-0008）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ActionCfg")
	int32 ReloadSeconds = 0;

	/** STAND-*：站定时长阈值（**千分之一秒**；↑ INT-STAND-STILL 0.5s [已定]）。
	 * 内容导入批 [技术值]：0.5s 小数 ⇒ 毫秒定点（500）；成立边界 ⛔OPEN-0024 仍留接缝。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ActionCfg")
	int32 StandThresholdMillis = 0;

	/** STAND-*：豁免位（弩免站定 ↑ OPEN-0191 ✅；成立边界 ⛔OPEN-0024 只留列）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ActionCfg")
	bool bExempt = false;

	/** SWAP-LOCK-*：槽位→换装动作行 ID 映射的槽位键（EAnjiaoSlot 序数；值 ⛔OPEN-0008）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ActionCfg")
	int32 Slot = 0;

	/** SWAP-LOCK-*：换装动作行 ID（ACTION-EXEC-* 行）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ActionCfg")
	FName SwapActionRowId;

	/** SWAP-LOCK-*：指向 DT_ItemCfg.SWAP-* 行的引用列（耗时与准入位唯一真源在那边）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ActionCfg")
	FName SwapRowId;

	/** COMBAT-*：战斗态脱战秒数（最后锚点后 N 秒无新锚点即脱战；↑ INT-COMBAT-STATE 5s [初值] ⛔OPEN-0008）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ActionCfg")
	int32 CombatExitSeconds = 0;

	/** 逐行需求层出处（需/13-combat 2.3.1~2.3.4 / INT-ACTION-SPEED / OPEN-0016），使表值可机械审计。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|ActionCfg")
	FString SourceRef;
};