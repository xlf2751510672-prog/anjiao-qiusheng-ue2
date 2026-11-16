// Anjiao · 时间空间枚举子集（C2 实装 61-enums §2.1 的 TYP-REGION-DIFFICULTY；C3 补同节其余三条；B2 契约）。
// 纪律（L1）：本文件只切成员名，语义与加值一律 ↑ 需求层 INT-ZONE-DIFFICULTY / INT-GAME-DAY，不重列。
#pragma once

#include "CoreMinimal.h"

/**
 * TYP-REGION-DIFFICULTY（61 §2.1，[契约已定]）。持久化 N（位置查得的派生档）。
 * UNDEFINED = 位置不在任何分区，不得当作最低档使用（API-WRL-009 失败语义）。
 * 禁止按玩家等级动态升降档（需求层已定"敌人不随玩家等级缩放"）。
 * 与 TYP-DIFFICULTY（游戏模式两档，B10）两轴不得互填（R7）。
 */
UENUM(BlueprintType)
enum class EAnjiaoRegionDifficulty : uint8
{
	ZONE_LV1_4,
	ZONE_LV5_8,
	ZONE_LV9_12,
	UNDEFINED
};

/**
 * TYP-DAY-PHASE（61 §2.1，[契约已定]）。持久化 N（派生，存了就是第二事实源，违 ARC-TICK D-3）。
 * 二值、互斥、完备——任一时刻恰属其一，无"黄昏"第三态（过渡只是呈现层插值，ADR-S-0008 D-4）。
 * 成员名不得增删；若 OPEN-0220 翻案裁 B（季节可变日照），成员不变，只改边界表的行。
 */
UENUM(BlueprintType)
enum class EAnjiaoDayPhase : uint8
{
	DAY,
	NIGHT
};

/**
 * TYP-SEASON（61 §2.1，[设计中]：形状可定、推进 ✅已解除〔ADR-0028〕OPEN-0222）。持久化 N（派生）。
 * 两季制 ↑ 需/23-ecology 第 1.8 节（生长季 / 枯季，E1 [已定]）。
 * 禁止：为绕开 OPEN-0222 加 UNKNOWN/DEFAULT 成员——那会让"永远是生长季"的静默失效合法化
 * （API-WRL-005 失败语义：季列缺失 → 启动断言，不得默认）。
 */
UENUM(BlueprintType)
enum class EAnjiaoSeason : uint8
{
	GROWING,
	BARREN
};

/**
 * TYP-EXPIRY-CATEGORY（61 §2.1，[契约已定]）。持久化 Y（队列项需要它分派，RUN-EXPIRY-ENTRY）。
 * 八成员一一对应 ARC-TICK 第 3.1 节的队列类别；新增类别须同批改 ARC-TICK（本批零新增）。
 * 谁写：各权威模块投递队列项时填；谁读：JOB-EXPIRY-TICK（仅用于分派回调，不含规则）。
 */
UENUM(BlueprintType)
enum class EAnjiaoExpiryCategory : uint8
{
	SPOILAGE,
	COOLDOWN,
	BUFF,
	RESPAWN,
	BILL,
	BUILD,
	PRODUCTION,
	RECOVERY
};