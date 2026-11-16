// Anjiao · AnjiaoFacilityRules — MOD-BLD 求值纯函数集（C9；模块卡 26 §4 第二行）。
// 负责 API-BLD-001/002/006/008/009/015/016 的求值侧 + SM-FACILITY-STATE 守卫（四条皆可静态单测）。
// C4273 导出约束：ANJIAOCORE_API 声明须本模块实现 ⇒ 声明+实现同落 AnjiaoCore（同 21/22/23/29 §4 修正手法）。
// 纪律：零状态、零随机、零实时秒；一切行值经入参传入（调用方查 DT_FacilityCfg），本集不持表不猜值。
// 记号纪律：一律写「损耗层 L2／L3」，禁止裸写 L1/L2/L3。
#pragma once

#include "CoreMinimal.h"
#include "State/AnjiaoFacilityFoodState.h"
#include "State/AnjiaoSaveSectionFacility.h"
#include "Data/AnjiaoFacilityCfgRow.h"
#include "Data/AnjiaoContentRows.h"

namespace AnjiaoFacilityRules
{
	/**
	 * SM-FACILITY-STATE 守卫（40-STATE/44 派生态机）。
	 * 判定优先级 RUBBLE ＞ UNDER_CONSTRUCTION ＞ HALTED ＞ OPERATIONAL（写死、不落盘不入表）。
	 * FuelQuantity = 燃料实例 Quantity（派生传入；空槽/不存在 = 0）；bAnyWearHalted = 任一 L3 维度到停产档。
	 */
	ANJIAOCORE_API EAnjiaoFacilityState FacilityStateOf(const FAnjiaoFacilityEntry& Entry,
		int32 FuelQuantity, bool bAnyWearHalted, int64 NowSimSeconds);

	/** 占地格展开（锚点 + FootprintCells 宽深；多格占地）。 */
	ANJIAOCORE_API TArray<FAnjiaoCellKey> FootprintCellsOf(FAnjiaoCellKey Anchor, FIntPoint Footprint);

	/** API-BLD-001 占地判定（逐格冲突清单；含残骸占格——残骸不删 OccupiedCells）。 */
	ANJIAOCORE_API FAnjiaoPlaceCheck CanPlaceAt(const TArray<FAnjiaoFacilityEntry>& Instances,
		FName RowId, FIntPoint Footprint, FAnjiaoCellKey AnchorCell);

	/** 同类递增项 N（同 RowId 现存实例数现算；升级不吃递增项由调用方置 bIncrementExempt）。 */
	ANJIAOCORE_API int32 SameRowCount(const TArray<FAnjiaoFacilityEntry>& Instances, FName RowId);

	/**
	 * API-BLD-002 报价求值（材料 = 业务行 BuildCost × 递增项；工时/体力/饥饿走 BUILD-* 行）。
	 * BuildRow 缺行 ⇒ bValid=false + 理由（调用方断言报 OPEN-0008）；本函数不猜值。
	 * bIsUpgrade = TargetTier 高于现存 ⇒ 递增项恒不生效（bIncrementExempt=true）。
	 */
	ANJIAOCORE_API FAnjiaoBuildQuote QuoteBuild(const FAnjiaoFacilityRow& FacilityRow,
		const FAnjiaoFacilityCfgRow* BuildRow, int32 SameRowInstanceCount, bool bIsUpgrade);

	/**
	 * API-BLD-006 拆除报价（三模式各独立工时与退料率；DEMOLISH-* 行 Band=模式名）。
	 * 降级只退该级升级所用材料的一部分（UpgradeRefundRow），不是退回上一档全部建价。
	 */
	ANJIAOCORE_API FAnjiaoBuildQuote QuoteTeardown(const FAnjiaoFacilityRow& FacilityRow,
		const FAnjiaoFacilityCfgRow* DemolishRow, EAnjiaoTeardownMode Mode);

	/** 按率退料（千分比定点；floor；退料清单 = 材料 × 率）。 */
	ANJIAOCORE_API TArray<FAnjiaoItemAmount> RefundByPermille(const TArray<FAnjiaoItemAmount>& Materials, int32 RefundPermille);

	/**
	 * 损耗层 L3 档查表（WEAR-L3-* BAND_EDGE 行按 Lower 升序；值落区间 → 档名）。
	 * 返回档名 + 是否停产档（Band == HaltBandName，行声明）。缺行 ⇒ 调用方断言。
	 */
	ANJIAOCORE_API FName WearBandOf(int32 CurrentValue, const TArray<const FAnjiaoFacilityCfgRow*>& BandRows, bool& bOutHalted);

	/** API-BLD-016 扣料族序排序（STORAGE-ORDER-* 行给族序；同容器内优先临期由调用方传鲜度序）。 */
	ANJIAOCORE_API TArray<FAnjiaoIngredientUsed> OrderDeductionPlan(TArray<FAnjiaoIngredientUsed> Plan,
		const TArray<FName>& ContainerFamilyOrder);

	/** 格键曼哈顿距离（「最近」现算用；占地格平面语义）。 */
	ANJIAOCORE_API int32 CellDistance(FAnjiaoCellKey A, FAnjiaoCellKey B);
}