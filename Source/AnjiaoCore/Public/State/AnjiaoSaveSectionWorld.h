// Anjiao · SEC-WORLD(#15) 存档面载荷（C7 实装 68-structs-ecology §2.1~2.2）。
// 一面两节点两 writer：RUN-WORLD-STATE（已探索区块，writer MOD-WRL）/ RUN-ECO-POPULATION（种群，writer MOD-ECO）。
// 三条硬纪律：USTRUCT 不含 AActor/TObjectPtr；逻辑实体只用 FName 行 ID + 格键/区块键；派生量不落盘。
// 字段名逐一照 68，不自造。SchemaVersion 两处副本（74 §3.1）。C7 只建形状 + 迁移 + 接缝：
// 已探索面 writer 宿主 = C3 WorldIndex（本批接采集/恢复口）；种群面 writer 归 C10（MOD-ECO），本批无写入方。
#pragma once

#include "CoreMinimal.h"
#include "State/AnjiaoWorldState.h"
#include "AnjiaoSaveSectionWorld.generated.h"

// ============================================================ RUN-WORLD-STATE（68 §2.1，writer MOD-WRL）

/**
 * RUN-WORLD-STATE（68 §2.1，[契约已定]）。世界探索面唯一事实源。
 * 不落盘：区块难度档（位置派生）、当前区块坐标（现算）。无发号器（区块键是坐标派生，不是实例身份）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoWorldState
{
	GENERATED_BODY()

	/** 已探索区块集（键形状来自 62 §2.4；边长唯一来源 CAL-SPACE-CHUNK.CellsPerEdge）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|World")
	TSet<FAnjiaoChunkKey> ExploredChunks;

	/** 全局版本冗余校验副本。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|World")
	int32 SchemaVersion = 0;
};

// ============================================================ RUN-ECO-POPULATION（68 §2.2，writer MOD-ECO）

/** TYP-SPECIES-POPULATION（68 §2.2）。逐物种一条；上限/枯竭/补刷剩余全派生不落盘。 */
USTRUCT(BlueprintType)
struct FAnjiaoSpeciesPopulation
{
	GENERATED_BODY()

	/** 与键同值冗余存身份。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Ecology")
	FName CreatureRowId;

	/** 当前野生种群数（事实）；上限派生（查 SPAWN-* 行）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Ecology")
	int32 CurrentCount = 0;

	/** 下次补刷绝对模拟秒；哨兵 = 无待补刷（同刻投 EXP-RESPAWN）；枯竭时按倍率重写。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Ecology")
	int64 RespawnDeadlineSimSeconds = -1;

	/** 枯竭窗口内击杀累计（事实）；窗口长度走 SPAWN-* 行。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Ecology")
	int32 WindowKillCount = 0;

	/** 枯竭窗口起点绝对秒（事实）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Ecology")
	int64 WindowAnchorSimSeconds = 0;

	/** 枯竭到期绝对秒（事实）；哨兵 = 未枯竭；是否枯竭 = now < 本字段（派生）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Ecology")
	int64 DepletionEndSimSeconds = -1;
};

/** TYP-CHUNK-POPULATION（68 §2.2）。逐区块一条；只有有野生种群的区块才有条目。 */
USTRUCT(BlueprintType)
struct FAnjiaoChunkPopulation
{
	GENERATED_BODY()

	/** 与键同值冗余存身份。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Ecology")
	FAnjiaoChunkKey ChunkKey;

	/** 键 = 生物内容行 ID；逐物种一条。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Ecology")
	TMap<FName, FAnjiaoSpeciesPopulation> Species;
};

/** TYP-GATHER-NODE（68 §2.2）。只存被采摘过的植物节点（连根 → 移除整条）；可采/再生中是派生。 */
USTRUCT(BlueprintType)
struct FAnjiaoGatherNode
{
	GENERATED_BODY()

	/** 与键同值冗余存身份。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Ecology")
	FAnjiaoCellKey CellKey;

	/** 采集点内容行 ID（产出数量/概率/单件重/鲜度/标签/品质一律查 TYP-CREATURE-ROW）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Ecology")
	FName NodeRowId;

	/** 再生绝对秒（采摘后写，周期走 REGEN-* 行）；可采 = now ≥ 本字段（派生）；连根 → 移除整条。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Ecology")
	int64 RegenDeadlineSimSeconds = 0;
};

/**
 * RUN-ECO-POPULATION（68 §2.2，[契约已定]）。种群/补刷/枯竭/采集节点面。
 * 无发号器（种群是计数、采集节点以格键为身份）。尸体腐化进度不在此（在 SEC-SPOILAGE，writer MOD-ITEM）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoEcoPopulation
{
	GENERATED_BODY()

	/** 键 = 区块键；只有有野生种群的区块才有条目。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Ecology")
	TMap<FAnjiaoChunkKey, FAnjiaoChunkPopulation> ChunkPopulations;

	/** 键 = 格键；只存被采摘过的植物节点。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Ecology")
	TMap<FAnjiaoCellKey, FAnjiaoGatherNode> GatherNodes;

	/** 全局版本冗余校验副本。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Ecology")
	int32 SchemaVersion = 0;
};