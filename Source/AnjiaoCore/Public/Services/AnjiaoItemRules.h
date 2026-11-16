// Anjiao · MOD-ITEM 纯函数集（C6；API-ITEM-004/006/012/013/014 + 011 求值侧）。
// 落点修正（同 C3/C4/C5 先例）：模块卡 29 §4 原写「Core 声明 + Sim 实现」，但 ANJIAOCORE_API 导出
// 自由函数跨模块定义触发 MSVC C4273 ⇒ 声明 + 实现同落 AnjiaoCore（见 21/22/23 §4 注）。
// 纪律：无状态、零随机、零实时秒；数值一律由调用方从 DT_ItemCfg/内容表传入（本层不重抄不猜值，L1/L3）。
// 与写入侧（UAnjiaoItemSubsystem）分离 ⇒ 不构造 World 即可单测（B5 判据①，同 C5 AnjiaoStackRules 手法）。
#pragma once

#include "CoreMinimal.h"
#include "Data/AnjiaoItemEnums.h"
#include "Data/AnjiaoItemCfgRow.h"
#include "State/AnjiaoItemState.h"

namespace AnjiaoItemRules
{
	// ---- API-ITEM-004：堆叠键（三段组成由 FLAG 行驱动，⛔OPEN-0066 关闭只改 FLAG） ----

	/** 无品质/无耐久类别的后两段恒为常量（Quality=NORMAL、DuraState=0）⇒ 实际按 RowId 合并。 */
	ANJIAOCORE_API FAnjiaoStackKey MakeStackKey(FName RowId, EAnjiaoQuality Quality, int32 DuraState,
		bool bUseQuality, bool bUseDura);

	/** 可否同堆 = 键相等（不同 RowId 必不等，返回假即可不断言）。 */
	ANJIAOCORE_API bool CanStack(const FAnjiaoStackKey& A, const FAnjiaoStackKey& B);

	// ---- API-ITEM-006：槽位结构性校验（结果不落盘，每次现算） ----

	/** 候选件的槽位属性（由调用方从内容行/特性行切出；本函数不查表）。 */
	struct FAnjiaoSlotCandidate
	{
		FName RowId;
		int64 InstanceId = 0;
		EAnjiaoSlot Affinity = EAnjiaoSlot::MAIN; // 该件归属槽（戒指可在 RING_L/RING_R 互换）
		bool bWeapon = false;
		bool bTwoHanded = false;
		bool bLight = false;
		bool bShield = false;
		bool bRanged = false;
		bool bRing = false;
	};

	/**
	 * 结构性校验：同槽不叠穿（替换允许，叠穿禁止）/双手占 MAIN+OFF/双持需轻量/盾只进 OFF/
	 * 远程独立/戒指双槽不可同件两副本。Equipped 传当前各槽候选属性（空槽缺席）。
	 * 失败返回 bAllowed=false + FailReasonRowId（SWAP-* 行 ID，由调用方传入常量）。
	 */
	ANJIAOCORE_API FAnjiaoSlotCheck CheckSlot(EAnjiaoSlot TargetSlot, const FAnjiaoSlotCandidate& Candidate,
		const TMap<EAnjiaoSlot, FAnjiaoSlotCandidate>& Equipped,
		FName FailOccupied, FName FailShieldSlot, FName FailTwoHandedOff, FName FailDualWield, FName FailRingSame, FName FailAffinity);

	// ---- API-ITEM-012：耐久上限（四因子全现算，不落盘）与五档查表 ----

	/**
	 * MaxDura = 类别基准 × 材质系数 × 品质系数 × 维修衰减。
	 * 材质/品质系数走千分比定点（Numer/Denum）；维修衰减 = 每 DecayEvery 次 −DecayAmount（累计制）。
	 * 显式 floor（同 C3 教训：FMath::DivideAndRoundDown 对负数向零，不合口径；此处分子非负 ⇒ 截断即 floor）。
	 */
	ANJIAOCORE_API int32 MaxDuraOf(int32 BaseDura, int32 MaterialNumer, int32 MaterialDenum,
		int32 QualityNumer, int32 QualityDenum, int32 RepairCount, int32 DecayEvery, int32 DecayAmount);

	/** 五档查表：percent = Current×100/Max 落 DURA-BAND-* 行 [Lower,Upper] → 档。缺行/不连续由调用方启动断言。 */
	ANJIAOCORE_API EAnjiaoDuraBand DuraBandOf(int32 CurrentDura, int32 MaxDura,
		TConstArrayView<FAnjiaoItemCfgRow> BandRows);

	// ---- API-ITEM-005：负重档（上限原样用 API-CHR-005 返回值，禁复算） ----

	/** 三档：Carried ≥ AbsoluteStop → IMMOBILE；≥ WeightLimit → OVERLOADED；否则 NORMAL。BandRows 仅校验完备。 */
	ANJIAOCORE_API EAnjiaoEncumbranceBand EncumbranceBandOf(double CarriedKg, const FAnjiaoCarryCapacity& Capacity,
		TConstArrayView<FAnjiaoItemCfgRow> BandRows);

	// ---- API-ITEM-011 求值侧：损耗量（调用方只报原因，量由表得出） ----

	/**
	 * 损耗 = 原因基准 × 材质×类型抗性倍率（仅 TYPED_HIT）× 濒毁加倍（FAILING 档，WEAR-MULT-* 行）。
	 * 各倍率千分比定点；非 TYPED_HIT 时 TypedNumer/Denum 传单位元（1000/1000）。结果显式 floor、≥0。
	 */
	ANJIAOCORE_API int32 WearAmountOf(int32 BaseWear, int32 TypedNumer, int32 TypedDenum,
		bool bFailing, int32 FailingNumer, int32 FailingDenum);

	// ---- API-ITEM-014：维修报价（纯函数，不改 RepairCount；执行归 B8） ----

	/**
	 * 材料 = 原配方材料 × MaterialRatio × (100−Current)/100；时间 = 原制作时间 × TimeRatio × (100−Current)/100；
	 * 体力 = ceil(原制作体力 × VigorRatio)（RoundingMode=CEIL 行）；第 SurchargeFrom 次起材料 ×SurchargeMult。
	 * PostRepairMaxDura = 以 RepairCount+1 重算上限（维修衰减）。M4 需同种奇物（材料行 ID 由调用方给）。
	 * 各系数/阈值由调用方从 REPAIR-* 行传入；本函数不查表不猜值。
	 */
	ANJIAOCORE_API FAnjiaoRepairQuote QuoteRepairOf(int32 CurrentDura, int32 MaxDura, int32 RepairCount,
		const TArray<FName>& RecipeMaterialRowIds, const TArray<int32>& RecipeMaterialAmounts,
		int32 RecipeTimeSeconds, int32 RecipeVigorCost,
		int32 MaterialNumer, int32 MaterialDenum, int32 TimeNumer, int32 TimeDenum,
		int32 VigorNumer, int32 VigorDenum, int32 SurchargeFrom, int32 SurchargeNumer, int32 SurchargeDenum,
		int32 BaseDura, int32 MaterialTierNumer, int32 MaterialTierDenum,
		int32 QualityNumer, int32 QualityDenum, int32 DecayEvery, int32 DecayAmount);

	// ---- API-ITEM-007/008/020：换装耗时报价（SWAP-* 行；零写入） ----

	/** 耗时 = SWAP-* 行 Seconds；战斗内允许位 = Flag；前置不足清单由调用方从 013 求值传入。 */
	ANJIAOCORE_API FAnjiaoSwapQuote SwapQuoteOf(EAnjiaoSlot Slot, const FAnjiaoItemCfgRow& SwapRow,
		TConstArrayView<FName> UnmetPrereqIds);

	// ---- API-ITEM-013：单件贡献项（只产出，不求和不比阈值；损毁件返回空集） ----

	/**
	 * AC 来源 = AcBonus（护甲/盾）；属性修改器/抗性逐件值归内容批/B8（⛔OPEN-0226）⇒ 首版空集；
	 * 移速比率 = 前置不足惩罚（PREREQ-* 行，千分比）；前置不足标记 = StrRequirement 未达。
	 * 损毁件（bBroken）→ 全空集（ADR-S-0011 D-4）。来源标识 SourceId = 实例号 FName。
	 */
	ANJIAOCORE_API FAnjiaoEquipContributions ContributionsOf(int64 InstanceId, bool bBroken,
		int32 AcBonus, bool bHasAc, int32 StrRequirement, int32 CurrentStr,
		int32 PrereqAcDelta, int32 PrereqMoveNumer, int32 PrereqMoveDenum, FName PrereqRowId, int64 AtSimSeconds);
}