// Anjiao · 存档管线枚举子集（C7 实装 61-enums §2.7 的三条 + §2.10 难度 + 15 §3 事件载荷轴）。
// 纪律（L1）：只切成员名，语义一律 ↑ INT-SAVE / ADR-S-0006 / ADR-S-0013，不重列数值。
// 本文件是 Data/ 内容头：零版本字段（GWT-DATA-06，静态配置不进存档、填值不迁版本键）。
#pragma once

#include "CoreMinimal.h"

/**
 * TYP-SAVE-SLOT-KIND（61 §2.7，[契约已定]）。5 成员：滚动三自动档 + 手动无限 + 硬核终结只读纪念。
 * 持久化 Y（RUN-SAVE-HEADER.SlotKind 与 RUN-SAVE-INDEX 两处，以 header 为准，索引是冗余）。
 * 禁止：第六种槽（先回需求层 L3）；把轮转指针做成成员（它是索引里的整数）；FString 承载槽身份。
 */
UENUM(BlueprintType)
enum class EAnjiaoSaveSlotKind : uint8
{
	AUTO_1,
	AUTO_2,
	AUTO_3,
	MANUAL,
	TERMINATED_READ_ONLY
};

/**
 * TYP-SAVE-TRIGGER（61 §2.7，[契约已定]）。8 成员：四自动点 + 长休 + 实时 + 手动 + 退出。
 * 持久化 N（一次请求的参数，请求队列不入档，重启即清空）。
 * PHASE_CHANGE 与 DAILY_ANCHOR 首版同刻（锚点 06:00 = 拂晓）⇒ 靠幂等键相等去重，不得合并成员。
 * REALTIME_INTERVAL 是唯一跑在实时时钟上的成员，其计时器不是 JOB-*（10-ARCH/13 例外登记）。
 */
UENUM(BlueprintType)
enum class EAnjiaoSaveTrigger : uint8
{
	PHASE_CHANGE,
	DAILY_ANCHOR,
	DUNGEON_ENTER,
	DUNGEON_LEAVE,
	LONG_REST,
	REALTIME_INTERVAL,
	MANUAL,
	ON_EXIT
};

/**
 * TYP-MIGRATE-OUTCOME（61 §2.7，[契约已定]）。4 成员：迁移/读档/写盘的结果码。
 * 持久化 N（调用出参，不是状态；写进档就成了「上次读档结果」第二真相）。
 * 禁止：PARTIAL 成员（「跳过该面继续读」被明令否决，ADR-S-0013 备选 D）。
 */
UENUM(BlueprintType)
enum class EAnjiaoMigrateOutcome : uint8
{
	OK,
	FAILED,
	VERSION_TOO_NEW,
	CORRUPT
};

/**
 * TYP-DIFFICULTY（61 §2.10，[契约已定]；B10 切符号，C7 为 header 落盘提前引用）。
 * 两档：硬核（死亡即终结）/ 简单（死亡三选一）。持久化 Y（RUN-SAVE-HEADER.Difficulty，属进度面）。
 * ≠ TYP-REGION-DIFFICULTY（区域危险档，位置派生，不落盘），禁止互填（R7）。
 * 禁止：NORMAL/CUSTOM/UNKNOWN 第三档；FString/int32 序数直传。
 */
UENUM(BlueprintType)
enum class EAnjiaoDifficulty : uint8
{
	HARDCORE,
	SIMPLE
};

/**
 * EVT-SAV-002 故障种类（15 §3）。存档故障不是游戏事件，禁止任何模块据此改游戏状态。
 * 持久化 N（事件载荷轴）。UNKNOWN_SECTION = 文件出现清单未登记的面（D-3 反向断言）。
 */
UENUM(BlueprintType)
enum class EAnjiaoSaveFaultKind : uint8
{
	WRITE_FAILED,
	READ_FAILED,
	MIGRATE_MISSING,
	INVARIANT_VIOLATION,
	UNKNOWN_SECTION
};

/** EVT-SAV-001 方向（15 §3）：写盘 / 载入完成共用同一事件，载荷区分方向。持久化 N。 */
UENUM(BlueprintType)
enum class EAnjiaoSaveDirection : uint8
{
	WRITE,
	LOAD
};