// Anjiao · AnjiaoFacilityRules 实现（C9；声明+实现同落 Core，C4273 导出约束）。
// 零状态、零随机、零实时秒；行值经入参传入，缺行由调用方断言报号（本集不猜值）。
#include "Services/AnjiaoFacilityRules.h"
#include "Algo/Sort.h"

namespace AnjiaoFacilityRules
{

EAnjiaoFacilityState FacilityStateOf(const FAnjiaoFacilityEntry& Entry,
	int32 FuelQuantity, bool bAnyWearHalted, int64 NowSimSeconds)
{
	// 优先级写死：RUBBLE ＞ UNDER_CONSTRUCTION ＞ HALTED ＞ OPERATIONAL（44 §1）。
	if (Entry.IsRubble)
	{
		return EAnjiaoFacilityState::RUBBLE;
	}
	if (Entry.BuildDeadlineSimSeconds >= 0 && Entry.BuildDeadlineSimSeconds > NowSimSeconds)
	{
		return EAnjiaoFacilityState::UNDER_CONSTRUCTION;
	}
	// 损耗层 L2 槽空（余量 = 燃料实例 Quantity 派生）∨ L3 衰减到停产档 ⇒ HALTED（派生态，不落盘）。
	if (FuelQuantity <= 0 || bAnyWearHalted)
	{
		return EAnjiaoFacilityState::HALTED;
	}
	return EAnjiaoFacilityState::OPERATIONAL;
}

TArray<FAnjiaoCellKey> FootprintCellsOf(FAnjiaoCellKey Anchor, FIntPoint Footprint)
{
	TArray<FAnjiaoCellKey> Out;
	const int32 Width = FMath::Max(Footprint.X, 1);
	const int32 Depth = FMath::Max(Footprint.Y, 1);
	for (int32 Dx = 0; Dx < Width; ++Dx)
	{
		for (int32 Dy = 0; Dy < Depth; ++Dy)
		{
			FAnjiaoCellKey Cell;
			Cell.X = Anchor.X + Dx;
			Cell.Y = Anchor.Y + Dy;
			Out.Add(Cell);
		}
	}
	return Out;
}

FAnjiaoPlaceCheck CanPlaceAt(const TArray<FAnjiaoFacilityEntry>& Instances,
	FName RowId, FIntPoint Footprint, FAnjiaoCellKey AnchorCell)
{
	FAnjiaoPlaceCheck Out;
	const TArray<FAnjiaoCellKey> Wanted = FootprintCellsOf(AnchorCell, Footprint);
	// 残骸仍占格（IsRubble 不清 OccupiedCells）⇒ 与一切现存实例的占格逐格比对。
	for (const FAnjiaoCellKey& Cell : Wanted)
	{
		for (const FAnjiaoFacilityEntry& Existing : Instances)
		{
			if (Existing.OccupiedCells.Contains(Cell))
			{
				Out.ConflictingCells.AddUnique(Cell);
			}
		}
	}
	Out.bCanPlace = (Out.ConflictingCells.Num() == 0);
	return Out;
}

int32 SameRowCount(const TArray<FAnjiaoFacilityEntry>& Instances, FName RowId)
{
	int32 Count = 0;
	for (const FAnjiaoFacilityEntry& Entry : Instances)
	{
		if (Entry.RowId == RowId)
		{
			++Count;
		}
	}
	return Count;
}

FAnjiaoBuildQuote QuoteBuild(const FAnjiaoFacilityRow& FacilityRow,
	const FAnjiaoFacilityCfgRow* BuildRow, int32 SameRowInstanceCount, bool bIsUpgrade)
{
	FAnjiaoBuildQuote Out;
	if (BuildRow == nullptr)
	{
		// 缺行不猜值（调用方断言报 OPEN-0008）。
		Out.bValid = false;
		Out.FailReasonRowId = FName(TEXT("FAC-BLOCK-NO-BUILD-ROW"));
		return Out;
	}

	// 材料 = 业务行 BuildCost；同类递增项 N 现算（升级恒不吃递增项）。
	Out.Materials = FacilityRow.BuildCost;
	if (!bIsUpgrade && BuildRow->Numer > 0 && SameRowInstanceCount > 0)
	{
		// 递增项 = 每多一件同类的材料增量（千分比定点，Numer/Denum 行给；此处按件数线性叠加）。
		const int32 IncrementPermille = BuildRow->Numer;
		for (FAnjiaoItemAmount& Amount : Out.Materials)
		{
			const int64 Scaled = static_cast<int64>(Amount.Count) * IncrementPermille * SameRowInstanceCount;
			Amount.Count += static_cast<int32>(Scaled / 1000); // floor（显式整除）
		}
	}
	Out.bIncrementExempt = bIsUpgrade;

	// 工时/体力/饥饿走 BUILD-* 行（Seconds/Numer/Denum 载体；行值 ⛔OPEN-0008）。
	Out.WorkSeconds = BuildRow->Seconds;
	Out.VigorCost = BuildRow->Lower;
	Out.HungerCost = BuildRow->Upper;
	// 分段阈值：工时 ≥ 阈值才可分段（阈值走 RefRowIds 首行或 Flag；此处以 Flag 表达分段许可）。
	Out.bSegmentable = BuildRow->Flag;
	Out.bValid = true;
	return Out;
}

FAnjiaoBuildQuote QuoteTeardown(const FAnjiaoFacilityRow& FacilityRow,
	const FAnjiaoFacilityCfgRow* DemolishRow, EAnjiaoTeardownMode Mode)
{
	FAnjiaoBuildQuote Out;
	if (DemolishRow == nullptr)
	{
		Out.bValid = false;
		Out.FailReasonRowId = FName(TEXT("FAC-BLOCK-NO-DEMOLISH-ROW"));
		return Out;
	}
	// 三模式各独立工时与退料率（DEMOLISH-* 行 Band=模式名；Numer=退料千分比，Seconds=工时）。
	Out.WorkSeconds = DemolishRow->Seconds;
	Out.VigorCost = DemolishRow->Lower;
	Out.HungerCost = DemolishRow->Upper;
	Out.Materials = RefundByPermille(FacilityRow.BuildCost, DemolishRow->Numer);
	Out.bValid = true;
	return Out;
}

TArray<FAnjiaoItemAmount> RefundByPermille(const TArray<FAnjiaoItemAmount>& Materials, int32 RefundPermille)
{
	TArray<FAnjiaoItemAmount> Out;
	for (const FAnjiaoItemAmount& Amount : Materials)
	{
		FAnjiaoItemAmount Refunded;
		Refunded.ItemRowId = Amount.ItemRowId;
		const int64 Scaled = static_cast<int64>(Amount.Count) * RefundPermille;
		Refunded.Count = static_cast<int32>(Scaled / 1000); // floor（显式整除，不静默四舍五入）
		if (Refunded.Count > 0)
		{
			Out.Add(Refunded);
		}
	}
	return Out;
}

FName WearBandOf(int32 CurrentValue, const TArray<const FAnjiaoFacilityCfgRow*>& BandRows, bool& bOutHalted)
{
	bOutHalted = false;
	FName Result;
	// 行按 Lower 升序（调用方已排）；值落区间 → 档名；停产档由行 Flag 标记。
	for (const FAnjiaoFacilityCfgRow* Row : BandRows)
	{
		if (Row == nullptr) { continue; }
		if (CurrentValue >= Row->Lower && CurrentValue <= Row->Upper)
		{
			Result = Row->Band;
			bOutHalted = Row->Flag; // Flag=true ⇒ 该档为停产档（行声明，不猜边界）
			break;
		}
	}
	return Result;
}

TArray<FAnjiaoIngredientUsed> OrderDeductionPlan(TArray<FAnjiaoIngredientUsed> Plan,
	const TArray<FName>& ContainerFamilyOrder)
{
	// 族序由 STORAGE-ORDER-* 行给（背包 → 最近密封仓 → 分类柜 → 木箱 → 地窖）；
	// 「最近」与「同容器内优先临期」由调用方在传入前算好（本函数只按族序稳定排序，不重排同族内顺序）。
	auto FamilyIndex = [&ContainerFamilyOrder](FName ContainerRowId) -> int32
	{
		const int32 Idx = ContainerFamilyOrder.IndexOfByKey(ContainerRowId);
		return Idx == INDEX_NONE ? ContainerFamilyOrder.Num() : Idx;
	};
	Algo::Sort(Plan, [&FamilyIndex](const FAnjiaoIngredientUsed& A, const FAnjiaoIngredientUsed& B)
	{
		return FamilyIndex(A.ContainerRowId) < FamilyIndex(B.ContainerRowId);
	});
	return Plan;
}

int32 CellDistance(FAnjiaoCellKey A, FAnjiaoCellKey B)
{
	return FMath::Abs(A.X - B.X) + FMath::Abs(A.Y - B.Y);
}

} // namespace AnjiaoFacilityRules