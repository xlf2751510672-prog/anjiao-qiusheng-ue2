// Anjiao · 成长与输入枚举子集（C8 实装 61-enums §2.10；B10 契约）。
// 纪律（L1）：只切成员名，语义一律 ↑ INT-PROFICIENCY / INT-HALF-CASTER / INT-COMBAT-STATE / INT-ACTION-SPEED，
// 不重列数值。TYP-DIFFICULTY 已在 AnjiaoSaveEnums.h（C7），本文件不重复定义。
// 不建 TYP-CLASS / TYP-SUBCLASS / TYP-XP-SOURCE / TYP-LEVEL（需求层未立项取值域，ADR-S-0016 D-8）；
// 先攻零枚举（⛔OPEN-0235 ✅已决，用户裁定取消）。
#pragma once

#include "CoreMinimal.h"

/**
 * TYP-CASTER-KIND（61 §2.10，[契约已定]）。四成员 ↑ 需/15-class 第 5.1 节「是否施法者」列。
 * 「否（可选子职获得）」等三种括注是 NONE 的逐职业注记，落点是 DT_ClassCfg.CLASS-* 行的
 * bSubclassGrantsCasting 列与环位列，不切成三个成员（R7）。
 * 行标签：由 ClassRowId 查快照得，持久化 N（改职业施法者类别不产生存档迁移，INV-07）。
 * 禁止：UNKNOWN 成员；在本枚举里承载环位数值（那是表列）。
 */
UENUM(BlueprintType)
enum class EAnjiaoCasterKind : uint8
{
	NONE,
	HALF,
	FULL,
	PACT
};

/**
 * TYP-COMBAT-STATE（61 §2.10，[契约已定]；完整判据 B14 已交 ✅OPEN-0238）。只两成员。
 * ↑ INT-COMBAT-STATE（ADR-0028 第 16 条）：三锚点进入（攻击/受击/索敌）+ 最后锚点后脱战秒数（值走 COMBAT-* 行）。
 * 纯派生：MOD-INP 门控侧现算（API-INP-005 全工程唯一出口），持久化 N；
 * 锚点事实字段落盘在 RUN-INP-ACTION-GATE，但态本身不存（落盘即第二事实源）。
 * 禁止：第三成员（UNKNOWN/PENDING/POST_COMBAT）；MOD-UI 自造脱战计时器；把本枚举落盘成状态位。
 */
UENUM(BlueprintType)
enum class EAnjiaoCombatState : uint8
{
	OUT_OF_COMBAT,
	IN_COMBAT
};

/**
 * TYP-ACTION-LOCK-STATE（61 §2.10，[契约已定]）。两态 ↑ INT-ACTION-SPEED。
 * 态 = f(ActiveActionRowId, now, ExecEndSimSeconds) 纯派生（SM-ACTION-LOCK 零持久化字段）。
 * 禁止：COOLDOWN/RECOVERY 态（⛔OPEN-0205 未裁；冷却是独立计时不是锁定态）；把态落盘成字段。
 */
UENUM(BlueprintType)
enum class EAnjiaoActionLockState : uint8
{
	IDLE,
	LOCKED
};

/**
 * TYP-COMBAT-ANCHOR-KIND（API-INP-007 入参，30-CONTRACT/40 §2.3）。两成员：
 * DAMAGE_TAKEN（受击，锚点②）/ ENEMY_AGGRO（索敌，锚点③）；锚点①攻击由门控自察 BeginAction，不经本枚举。
 * 「敌对」筛选 ⛔INT-HOSTILITY 占位（调用方按 FName Hostility 判定，本入口只收事实锚点）。
 */
UENUM(BlueprintType)
enum class EAnjiaoCombatAnchorKind : uint8
{
	DAMAGE_TAKEN,
	ENEMY_AGGRO
};