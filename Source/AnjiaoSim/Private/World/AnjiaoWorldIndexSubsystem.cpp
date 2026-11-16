// Anjiao · UAnjiaoWorldIndexSubsystem 实现（C3；MOD-WRL 空间索引宿主）。
// 红线自检：零换算字面量（GWT-TS-06，格边长走 AnjiaoUnitScaleProvider、区块边长走 CAL-SPACE-CHUNK 行）、
// 零随机（INV-01）、零 SpawnActor/Destroy（模块卡 §4）、零规则（难度档不决定刷几只怪，31 §9）。
#include "World/AnjiaoWorldIndexSubsystem.h"
#include "World/AnjiaoClockSubsystem.h"
#include "Services/AnjiaoUnitScaleProvider.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

// ---------------------------------------------------------------- 宿主生命周期

bool UAnjiaoWorldIndexSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	// 只在玩法世界创建：编辑器预览世界没有 GameInstance（时钟未装配），不在此触发启动断言。
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UAnjiaoWorldIndexSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// SEQ-BOOT 顺序：时钟（进程级）先于世界生成装配（模块卡 §3）。同模块直访日历视图，
	// 不经注册表（注册表面向跨模块；MOD-WRL 内部两个宿主同属一个模块）。
	UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	if (!GameInstance)
	{
		// 引擎 standalone 哑世界（GameInstance::InitializeStandalone 的 CreateWorld）在
		// SetGameInstance 之前就初始化世界子系统 ⇒ 此刻无 GameInstance、无时钟可读。
		// 这不是玩法世界，跳过初始化（不猜值、不断言）；真正的玩法世界经 LoadMap 先
		// SetGameInstance 再 InitWorld，必带 GameInstance，下方断言照常生效。
		return;
	}
	const UAnjiaoClockSubsystem* Clock = GameInstance->GetSubsystem<UAnjiaoClockSubsystem>();
	checkf(Clock,
		TEXT("[Anjiao] WorldIndex Initialize: clock subsystem missing — host whitelist broken (ARC-OWNERSHIP D-2)."));

	// API-WRL-010 的边长唯一来源 = CAL-SPACE-CHUNK 行（时钟启动断言已拦缺行，GWT-WRL-07）。
	CellsPerEdge = Clock->GetCalendarView().CellsPerEdge;
	checkf(CellsPerEdge > 0,
		TEXT("[Anjiao] WorldIndex Initialize: CellsPerEdge <= 0 — ⛔OPEN-0221 row not backfilled; ")
		TEXT("no edge-length constant in C++ (API-WRL-010 failure semantics)."));

	// API-WRL-012：全工程唯一换算系数出口（GWT-TS-06），启动期取一次，运行期只读。
	Scale = AnjiaoUnitScaleProvider::GetUnitScale();

	UE_LOG(LogTemp, Log,
		TEXT("[Anjiao] WorldIndex ready (C3, world '%s'): CellsPerEdge=%d (CAL-SPACE-CHUNK); ")
		TEXT("region table empty (B15 seam) => API-WRL-009 returns UNDEFINED until partitions registered."),
		*GetNameSafe(GetWorld()), CellsPerEdge);
}

void UAnjiaoWorldIndexSubsystem::Deinitialize()
{
	// 按 World 分仓的自然销毁：主世界的已探索区块在另一个 World 实例里不受影响。
	Regions.Reset();
	ExploredChunks.Reset();
	Super::Deinitialize();
}

// ---------------------------------------------------------------- IAnjiaoWorldIndexApi（009~011）

EAnjiaoRegionDifficulty UAnjiaoWorldIndexSubsystem::GetRegionDifficulty(const FVector& WorldPosition) const
{
	// API-WRL-009：只按位置查表，不随玩家等级/时间变化（↑ INT-ZONE-DIFFICULTY 固定难度口径）。
	// 分区互不重叠由 B15 世界生成保证；空表（本批）⇒ UNDEFINED，调用方必须显式处理，不得默认最低档。
	for (const FAnjiaoRegionPartition& Region : Regions)
	{
		if (Region.Bounds.IsValid && Region.Bounds.IsInsideOrOn(WorldPosition))
		{
			return Region.Difficulty;
		}
	}
	return EAnjiaoRegionDifficulty::UNDEFINED;
}

FAnjiaoChunkKey UAnjiaoWorldIndexSubsystem::GetChunkKey(const FVector& WorldPosition) const
{
	// API-WRL-010：键 = 格坐标 / 每边格数（换算仍走 011 的格坐标，保证两级键一致，31 §2）。
	return ChunkKeyFromCell(CellKeyFromPosition(WorldPosition, Scale), CellsPerEdge);
}

FAnjiaoCellKey UAnjiaoWorldIndexSubsystem::GetCellKey(const FVector& WorldPosition) const
{
	// API-WRL-011：格边长取自 API-WRL-012（不在本函数内写死）。
	return CellKeyFromPosition(WorldPosition, Scale);
}

// ---------------------------------------------------------------- 纯换算（测试直调）

FAnjiaoCellKey UAnjiaoWorldIndexSubsystem::CellKeyFromPosition(const FVector& WorldPosition, const FAnjiaoUnitScale& Scale)
{
	const double Edge = Scale.MetersPerCell * Scale.UnitsPerMeter;
	checkf(Edge > 0.0,
		TEXT("[Anjiao] API-WRL-011: cell edge <= 0 — unit scale supply broken (API-WRL-012)."));
	FAnjiaoCellKey Key;
	// floor 向 −∞（不用截断取整，否则原点两侧格宽不对称，GWT-TS-04）；占地是平面语义，Z 不进键。
	Key.X = FMath::FloorToInt(WorldPosition.X / Edge);
	Key.Y = FMath::FloorToInt(WorldPosition.Y / Edge);
	return Key;
}

FAnjiaoChunkKey UAnjiaoWorldIndexSubsystem::ChunkKeyFromCell(const FAnjiaoCellKey& Cell, int32 CellsPerEdge)
{
	checkf(CellsPerEdge > 0,
		TEXT("[Anjiao] API-WRL-010: CellsPerEdge <= 0 — ⛔OPEN-0221 row not backfilled; ")
		TEXT("no guessed edge length (GWT-TS-07)."));
	// 整数 floor 除法（向 −∞）：引擎 DivideAndRoundDown 实为截断除法（Dividend/Divisor），
	// 负数向零取整，不合 010 的原点对称语义，故不用（GWT-TS-04 负格判据）。
	auto FloorDiv = [CellsPerEdge](int32 Dividend)
	{
		const int32 Quotient = Dividend / CellsPerEdge;
		const int32 Remainder = Dividend % CellsPerEdge;
		return (Remainder != 0 && Dividend < 0) ? Quotient - 1 : Quotient;
	};
	FAnjiaoChunkKey Key;
	// 负格坐标同样向 −∞ 取整（与 011 的 floor 语义一致，原点两侧区块对称）。
	Key.X = FloorDiv(Cell.X);
	Key.Y = FloorDiv(Cell.Y);
	return Key;
}

// ---------------------------------------------------------------- 分区登记与探索键面

void UAnjiaoWorldIndexSubsystem::RegisterRegion(FName RegionId, EAnjiaoRegionDifficulty Difficulty, const FBox& Bounds)
{
	// B15 接缝：世界生成时逐区登记（本批无调用方）。难度档只出档，不决定刷怪强度（那是 MOD-ECO）。
	checkf(!RegionId.IsNone() && Bounds.IsValid,
		TEXT("[Anjiao] RegisterRegion: invalid region id/bounds (B15 world generation seam)."));
	FAnjiaoRegionPartition Region;
	Region.RegionId = RegionId;
	Region.Difficulty = Difficulty;
	Region.Bounds = Bounds;
	Regions.Add(Region);
}

void UAnjiaoWorldIndexSubsystem::MarkChunkExplored(const FAnjiaoChunkKey& Chunk)
{
	// RUN-CHUNK-KNOWLEDGE 键面（幂等）。「各区块已采集剩余量」值面 ⛔ 归 B9，本批不预建字段。
	ExploredChunks.Add(Chunk);
}

bool UAnjiaoWorldIndexSubsystem::IsChunkExplored(const FAnjiaoChunkKey& Chunk) const
{
	return ExploredChunks.Contains(Chunk);
}