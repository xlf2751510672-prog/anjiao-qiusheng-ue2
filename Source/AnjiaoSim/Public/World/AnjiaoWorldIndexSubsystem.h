// Anjiao · UAnjiaoWorldIndexSubsystem — MOD-WRL 空间索引宿主（C3；模块卡 §4 第三行）。
// World 级（UWorldSubsystem）：探索进度按 World 分仓——主世界的已探索区块不因进地牢而丢失
// （↑ 需/11-world 第 6.2.1 节；ARC-OWNERSHIP D-1）。本宿主无 JOB-*（四个 JOB 全在时钟宿主）、
// 无 Actor（SpawnActor/Destroy = 0）、不消费任何 EVT-*/他模块 API（MOD-WRL 自足头）。
// 持有：RUN-CHUNK-KNOWLEDGE 的键面（已探索区块集；「各区块已采集剩余量」值面 ⛔ 归 B9）、
//       区域分区表（几何归 B15 世界生成，本批空表 ⇒ 009 一律 UNDEFINED）。
// 换算纪律（GWT-TS-06）：格边长唯一来自 AnjiaoUnitScaleProvider（API-WRL-012），
//       区块每边格数唯一来自 CAL-SPACE-CHUNK 行——本文件零换算字面量、零边长常量。
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Math/Box.h"
#include "Services/AnjiaoWorldApi.h"
#include "State/AnjiaoWorldState.h"
#include "AnjiaoWorldIndexSubsystem.generated.h"

/**
 * 区域分区（API-WRL-009 的查表行）。C3 工程占位形状：RegionId + 难度档 + 包围盒；
 * 分区几何的最终形状与登记来源归 B15 世界生成（本批空表，RegisterRegion 是其接缝）。
 * 非 USTRUCT：运行期查表数据，不是存档载荷（难度档是位置派生值，持久化 N，61 §2.1）。
 */
struct FAnjiaoRegionPartition
{
	FName RegionId;
	EAnjiaoRegionDifficulty Difficulty = EAnjiaoRegionDifficulty::UNDEFINED;
	FBox Bounds = FBox(ForceInit);
};

UCLASS()
class ANJIAOSIM_API UAnjiaoWorldIndexSubsystem : public UWorldSubsystem, public IAnjiaoWorldIndexApi
{
	GENERATED_BODY()

public:
	// ---- 宿主生命周期 ----
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	/** 只在 Game/PIE 世界创建（编辑器预览世界无 GameInstance，时钟未装配，不在此断言）。 */
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	// ---- IAnjiaoWorldIndexApi（API-WRL-009~011） ----
	virtual EAnjiaoRegionDifficulty GetRegionDifficulty(const FVector& WorldPosition) const override;
	virtual FAnjiaoChunkKey GetChunkKey(const FVector& WorldPosition) const override;
	virtual FAnjiaoCellKey GetCellKey(const FVector& WorldPosition) const override;

	// ---- 纯换算（无 World 依赖，测试直调；API-WRL-010/011 的换算体） ----

	/**
	 * 世界坐标 → 占地格键（API-WRL-011 换算体）：floor(世界坐标 / 格边长)，负向 −∞ 取整
	 * （GWT-TS-04：±1.9 m 落相邻格）。格边长 = MetersPerCell × UnitsPerMeter，取自 012 供给点。
	 */
	static FAnjiaoCellKey CellKeyFromPosition(const FVector& WorldPosition, const FAnjiaoUnitScale& Scale);

	/**
	 * 格坐标 → 区块键（API-WRL-010 换算体）：floor(格坐标 / 每边格数)，负坐标同样向 −∞。
	 * CellsPerEdge 唯一来源 = CAL-SPACE-CHUNK 行（⛔OPEN-0221 值待回填；<=0 即断言，不猜值）。
	 */
	static FAnjiaoChunkKey ChunkKeyFromCell(const FAnjiaoCellKey& Cell, int32 CellsPerEdge);

	// ---- 分区表登记（B15 接缝：世界生成时逐区登记；本批无调用方，空表 ⇒ 009 返回 UNDEFINED） ----
	void RegisterRegion(FName RegionId, EAnjiaoRegionDifficulty Difficulty, const FBox& Bounds);

	// ---- RUN-CHUNK-KNOWLEDGE 键面（62：已探索区块索引；值面「采集剩余量」⛔ 归 B9，不预建） ----

	/** 标记区块已探索（幂等；writer 唯一 = MOD-WRL，调用方 = B15 世界生成/B9 采集，本批无调用方）。 */
	void MarkChunkExplored(const FAnjiaoChunkKey& Chunk);
	bool IsChunkExplored(const FAnjiaoChunkKey& Chunk) const;
	/** 只读键面（C7 存档汇总用；持久化 Y ↑ 需求层世界状态行，字段归 B7/B16）。 */
	const TSet<FAnjiaoChunkKey>& GetExploredChunks() const { return ExploredChunks; }

private:
	/** 尺度系数缓存（启动期从 API-WRL-012 唯一供给点取一次；运行期只读）。 */
	FAnjiaoUnitScale Scale;

	/** 区块每边格数（启动期从时钟宿主的日历视图读 CAL-SPACE-CHUNK 行；C++ 零边长常量）。 */
	int32 CellsPerEdge = 0;

	/** 区域分区表（B15 世界生成登记；空表 ⇒ 009 一律 UNDEFINED，不得默认最低档）。 */
	TArray<FAnjiaoRegionPartition> Regions;

	/** RUN-CHUNK-KNOWLEDGE 键面：已探索区块集（按 World 分仓；值面 ⛔B9）。 */
	TSet<FAnjiaoChunkKey> ExploredChunks;
};