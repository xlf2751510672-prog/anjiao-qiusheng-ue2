// Anjiao · SEC-UNIQUE(#20) + SEC-DUN(#21) 存档面载荷（C7 实装 72-structs-dungeon §2.1~2.3 + 61 §2.13 枚举）。
// #20 一面两 writer（唯一清单 MOD-ITEM / 首通鲸尸 MOD-DUN，ADR-S-0020 D-6）；#21 一面两节点（同 writer MOD-DUN）。
// 三条硬纪律：USTRUCT 不含 AActor/TObjectPtr；逻辑实体只用 FName 行 ID + int64 实例号；派生量不落盘。
// 字段名逐一照 72，不自造。SchemaVersion 三处副本（74 §3.1）。C7 只建形状 + 迁移 + 接缝：
// writer 宿主归 C11（MOD-DUN）/ C6（MOD-ITEM 唯一清单），本批无写入方。零先攻字段（OPEN-0235 ✅）。
#pragma once

#include "CoreMinimal.h"
#include "AnjiaoSaveSectionDungeon.generated.h"

// ============================================================ 61 §2.13 枚举（C7 为存档面落盘提前切符号）

/** TYP-DUN-ROOM-KIND（61 §2.13）。五类房间结构位。持久化 Y（随 RoomAssembly 落 SEC-DUN）。 */
UENUM(BlueprintType)
enum class EAnjiaoDunRoomKind : uint8
{
	ROOM,
	CORRIDOR,
	CHEST,
	ENEMY,
	GATEKEEPER
};

/** TYP-DUN-EXIT-KIND（61 §2.13）。两类撤离点。持久化 Y（随 ExitPoints 落 SEC-DUN）。 */
UENUM(BlueprintType)
enum class EAnjiaoDunExitKind : uint8
{
	ENTRY_RETURN,
	DEEP_ONEWAY
};

// ============================================================ #21 SEC-DUN（RUN-DUN-INSTANCE + RUN-DUN-INSURANCE）

/** TYP-DUN-ROOM（72 §2.1）。逐房间一条；结构 [初值]、拼装算法 [待实装期]。 */
USTRUCT(BlueprintType)
struct FAnjiaoDunRoom
{
	GENERATED_BODY()

	/** 房间行 ID（DT_DunCfg.ROOM-* 行，不建枚举）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Dungeon")
	FName RoomRowId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Dungeon")
	EAnjiaoDunRoomKind RoomKind = EAnjiaoDunRoomKind::ROOM;

	/** 是否已清理（事实）；首通判定输入；迁移补 false。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Dungeon")
	bool bCleared = false;
};

/** TYP-DUN-EXIT（72 §2.1）。撤离点；结构 [初值]。 */
USTRUCT(BlueprintType)
struct FAnjiaoDunExit
{
	GENERATED_BODY()

	/** 撤离点行 ID（DT_DunCfg.EXIT-*）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Dungeon")
	FName ExitRowId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Dungeon")
	EAnjiaoDunExitKind ExitKind = EAnjiaoDunExitKind::ENTRY_RETURN;

	/** 是否开放（事实，开闭规则 [初值] 玩测调）；迁移补 true。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Dungeon")
	bool bOpen = true;
};

/**
 * RUN-DUN-INSTANCE（72 §2.1，[契约已定]）。地牢实例进度唯一事实源，World 级一份。
 * 层序/房间装配/耗尽集是事实、落盘；稀有度梯度/压力阈值/撤离窗口宽度全派生。
 * 单次实例不补刷 ⇒ 耗尽集只增不减、重进新实例才清空。无发号器（实例以种子为身份、战利品复用 SEC-ITEM.NextInstanceId）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoDunInstance
{
	GENERATED_BODY()

	/** 是否处于远征中（事实）；入场置真、撤离/死亡结算后置假；迁移补 false。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Dungeon")
	bool bActive = false;

	/** 本实例程序生成种子（事实，入场经 API-CHT-DIE GENERATION 域掷定）；只存种子不存房间图。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Dungeon")
	int64 InstanceSeed = 0;

	/** 当前层序（1=浅/2=中/3=深，int32 不建枚举）；迁移补 0（无远征）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Dungeon")
	int32 CurrentLayer = 0;

	/** 房间装配状态（逐房间一条）；迁移补空集。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Dungeon")
	TArray<FAnjiaoDunRoom> RoomAssembly;

	/** 已耗尽资源点/敌人点键集（不补刷事实，只增不减）；迁移补空集。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Dungeon")
	TArray<FName> ExhaustedNodes;

	/** 撤离点集（入口原路 + 深层单向各一处）；迁移补空集。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Dungeon")
	TArray<FAnjiaoDunExit> ExitPoints;

	/** 本次远征入场绝对模拟秒（时间压力预算锚点）；−1 = 无远征（哨兵）；迁移补 −1。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Dungeon")
	int64 ExpeditionStartSimSeconds = -1;

	/** 全局版本冗余校验副本。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Dungeon")
	int32 SchemaVersion = 0;
};

/**
 * RUN-DUN-INSURANCE（72 §2.2，[契约已定]）。远征保险事实唯一源。
 * 涨价窗口截止与登记件是事实、落盘；保费金额/收益基数/比例部分全派生（出场按实际带出基准价值现算）。
 * 金币变动一律经 API-CHR-015，本面零金币字段。
 */
USTRUCT(BlueprintType)
struct FAnjiaoDunInsurance
{
	GENERATED_BODY()

	/** 生命险涨价窗口截止绝对模拟秒（地牢死亡后 2 游戏日）；窗口内再死刷新；−1 = 无涨价（哨兵）；迁移补 −1。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Dungeon")
	int64 DeathSurchargeDeadlineSimSeconds = -1;

	/** 装备险登记件实例号（最多 2 件）；入场选定、出场结算后清空；迁移补空集。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Dungeon")
	TArray<int64> InsuredEquipment;

	/** 参保件数（0/1/2，事实；= InsuredEquipment 长度的冗余校验，≠ 即断言）；迁移补 0。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Dungeon")
	int32 InsuredCount = 0;

	/**
	 * 简单模式原地继续的死亡递增计数（事实，只增不减；↑ ADR-S-0020 D-3「递增计数事实落 RUN-DUN-INSURANCE 侧」）。
	 * 惩罚千分比 = 基础 20% + 步长 10% × 本计数（API-DUN-004 CONTINUE_IN_PLACE，经 AnjiaoDunRules::DeathPenaltyPermilleOf）。
	 * C11 补字段（72 §2.2 原漏列，按已决 ADR 补齐）⇒ schema_version 9→10 + Migrate_v9_to_v10 补 0。迁移补 0。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Dungeon")
	int32 SimpleDeathCount = 0;

	/** 全局版本冗余校验副本。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Dungeon")
	int32 SchemaVersion = 0;
};

// ============================================================ #20 SEC-UNIQUE（RUN-UNIQUE-MARKS，一面两 writer）

/**
 * RUN-UNIQUE-MARKS（72 §2.3，[契约已定]）。全存档唯一性事实唯一源，World 级一份。
 * 一面两 writer：AcquiredUniqueRowIds（MOD-ITEM）/ WhaleEventCount + DungeonFirstClearKeys（MOD-DUN）。
 * 三项只增不减、上限派生不落盘。无发号器（行 ID/键寻址）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoUniqueMarks
{
	GENERATED_BODY()

	/** 「唯一」稀有度装备已获取行 ID 集（只增不减，支撑「全存档限 1 件」）；迁移补空集。writer MOD-ITEM。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Dungeon")
	TArray<FName> AcquiredUniqueRowIds;

	/** 鲸尸事件已触发次数（事实，支撑「单存档 2–3 次」）；上限派生；迁移补 0。writer MOD-DUN。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Dungeon")
	int32 WhaleEventCount = 0;

	/** 地牢层首通已授予键集（只增不减；与 RUN-CLS-PROGRESSION.OnceXpKeys 同源对账）；迁移补空集。writer MOD-DUN。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Dungeon")
	TArray<FName> DungeonFirstClearKeys;

	/** 全局版本冗余校验副本。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Dungeon")
	int32 SchemaVersion = 0;
};