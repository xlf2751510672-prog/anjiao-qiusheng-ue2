// Anjiao · MOD-SAV 逐级迁移纯函数（C7 实装 15-save-pipeline §2.4；ADR-S-0013 D-2~D-5）。
// 每级 Migrate_vN_to_vN+1 只做字段级增删改（缺字段补声明零值/空集/哨兵、多字段忽略、改类型写转换），
// 不得跑任何游戏结算（不掷骰、不算腐坏、不补日结算、不发 EVT-*、不读内容表反推进度，GWT-SAV-09/I-3）。
// 默认值只来自各分册声明的零值/空集（ADR-S-0013 D-5）；禁从 DT_* 行数据反推任何进度面（凭空造基地/生态/职业）。
// 版本键唯一 = header.SchemaVersion（D-2）；各面 SchemaVersion 是冗余副本，每级末由本函数盖章（不参与分派）。
#pragma once

#include "CoreMinimal.h"
#include "State/AnjiaoSaveSlot.h"

namespace AnjiaoSaveMigration
{
	/** 当前构建版本（C11 起 = 10；只进不退，ADR-S-0013 D-1）。 */
	inline constexpr int32 CurrentSchemaVersion = 10;

	/**
	 * 逐级迁移入口（API-SAV-008 的实现体）：从 FromVersion 顺序升到 CurrentSchemaVersion。
	 * 每级调对应 Migrate_vN_to_vN+1；任一级缺失 ⇒ 返回 FAILED（调用方断言报面名与版本号）。
	 * 对同一输入幂等；就地改 InOutSlot + 把 header 与各面冗余副本写成当前版本。
	 * FromVersion > 当前 ⇒ VERSION_TOO_NEW（只进不退）；FromVersion == 当前 ⇒ OK（无需迁移）。
	 */
	ANJIAOSAVE_API EAnjiaoMigrateOutcome MigrateToCurrent(FAnjiaoSaveSlot& InOutSlot, int32 FromVersion);

	// ---- 九级纯函数（15 §2.4 逐字；每级末盖 header + 该级新增面的冗余副本） ----

	/** v1→v2（B8）：补 #13 SEC-FACILITY（四节点空集 + 设施发号器声明初值）/ #14 SEC-FOOD（两节点空集）。 */
	EAnjiaoMigrateOutcome Migrate_v1_to_v2(FAnjiaoSaveSlot& Slot);

	/** v2→v3（B9）：补 #15 SEC-WORLD（已探索空集 + 种群两 TMap 空集）；无新发号器。 */
	EAnjiaoMigrateOutcome Migrate_v2_to_v3(FAnjiaoSaveSlot& Slot);

	/** v3→v4（B10）：补 #16 SEC-CLS（Level=1/XpTotal=0/四 FName 空/两数组空/FeatureUses 空）/ #17 SEC-INP（空闲 + 三哨兵）。 */
	EAnjiaoMigrateOutcome Migrate_v3_to_v4(FAnjiaoSaveSlot& Slot);

	/** v4→v5（B11）：补 #18 SEC-MGC（SpentSlots 空 = 满法术位 / 记忆空 / 专注空 / 增益两容器空）。 */
	EAnjiaoMigrateOutcome Migrate_v4_to_v5(FAnjiaoSaveSlot& Slot);

	/** v5→v6（B12）：补 #19 SEC-ECON（两阵营中立档 2/欠费 0/账单哨兵/各键集空）+ #3 GoldBalance=0。 */
	EAnjiaoMigrateOutcome Migrate_v5_to_v6(FAnjiaoSaveSlot& Slot);

	/** v6→v7（B13）：补 #21 SEC-DUN（无远征/保险哨兵/空集）/ #20 SEC-UNIQUE（三键集空/鲸尸 0）。 */
	EAnjiaoMigrateOutcome Migrate_v6_to_v7(FAnjiaoSaveSlot& Slot);

	/** v7→v8（B14）：补 #17 SEC-INP 两战斗态锚点（各 −1 哨兵 ⇒ 读档后非战斗）。 */
	EAnjiaoMigrateOutcome Migrate_v7_to_v8(FAnjiaoSaveSlot& Slot);

	/** v8→v9（B15）：补 #3 SEC-CHR-ATTR 的 HitDiceSpent=0（一颗没用过；#3 无版本副本，只盖 header）。 */
	EAnjiaoMigrateOutcome Migrate_v8_to_v9(FAnjiaoSaveSlot& Slot);

	/** v9→v10（C11）：补 #21 SEC-DUN 保险的 SimpleDeathCount=0（简单模式死亡递增计数，ADR-S-0020 D-3 已决字段补齐）。 */
	EAnjiaoMigrateOutcome Migrate_v9_to_v10(FAnjiaoSaveSlot& Slot);
}