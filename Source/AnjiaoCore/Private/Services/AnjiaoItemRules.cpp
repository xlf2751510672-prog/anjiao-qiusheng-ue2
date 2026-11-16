// Anjiao · MOD-ITEM 纯函数集实现（C6；与声明同落 AnjiaoCore，C4273 导出约束，同 C3/C4/C5 先例）。
// 数值全部由调用方从 DT_ItemCfg/内容表传入；本文件零裸档位/系数常量（GWT-ITEM-03②）。
// 比率一律千分比定点（ADR-S-0010 D-4 同口径）；除法显式 floor（分子非负 ⇒ 截断即 floor，C3 教训）。
#include "Services/AnjiaoItemRules.h"

namespace AnjiaoItemRules
{
	FAnjiaoStackKey MakeStackKey(FName RowId, EAnjiaoQuality Quality, int32 DuraState,
		bool bUseQuality, bool bUseDura)
	{
		FAnjiaoStackKey Key;
		Key.RowId = RowId;
		// ⛔OPEN-0066：三段是否参与由 STACK-KEY-* FLAG 行驱动；不参与的段恒为常量（签名不动）。
		Key.Quality = bUseQuality ? Quality : EAnjiaoQuality::NORMAL;
		Key.DuraState = bUseDura ? DuraState : 0;
		return Key;
	}

	bool CanStack(const FAnjiaoStackKey& A, const FAnjiaoStackKey& B)
	{
		return A == B;
	}

	FAnjiaoSlotCheck CheckSlot(EAnjiaoSlot TargetSlot, const FAnjiaoSlotCandidate& Candidate,
		const TMap<EAnjiaoSlot, FAnjiaoSlotCandidate>& Equipped,
		FName FailOccupied, FName FailShieldSlot, FName FailTwoHandedOff, FName FailDualWield, FName FailRingSame, FName FailAffinity)
	{
		FAnjiaoSlotCheck Out;
		auto Fail = [&Out](FName Reason) { Out.bAllowed = false; Out.FailReasonRowId = Reason; return Out; };

		// 归属校验：戒指可进 RING_L/RING_R 任一；其余件只进其归属槽（远程独立槽）。
		const bool bAffinityOk = Candidate.bRing
			? (TargetSlot == EAnjiaoSlot::RING_L || TargetSlot == EAnjiaoSlot::RING_R)
			: (TargetSlot == Candidate.Affinity);
		if (!bAffinityOk) { return Fail(FailAffinity); }

		// 盾只进 OFF。
		if (Candidate.bShield && TargetSlot != EAnjiaoSlot::OFF) { return Fail(FailShieldSlot); }

		// 戒指双槽不可同件两副本（按 RowId 判同件：同名词缀戒指只能戴一枚）。
		if (Candidate.bRing)
		{
			const EAnjiaoSlot OtherRing = (TargetSlot == EAnjiaoSlot::RING_L) ? EAnjiaoSlot::RING_R : EAnjiaoSlot::RING_L;
			if (const FAnjiaoSlotCandidate* Other = Equipped.Find(OtherRing))
			{
				if (Other->RowId == Candidate.RowId) { return Fail(FailRingSame); }
			}
		}

		// 双手武器占 MAIN+OFF：第二槽必须空闲（不可持盾/不可双持）。
		if (Candidate.bTwoHanded)
		{
			if (TargetSlot != EAnjiaoSlot::MAIN && TargetSlot != EAnjiaoSlot::OFF) { return Fail(FailAffinity); }
			const EAnjiaoSlot Second = (TargetSlot == EAnjiaoSlot::MAIN) ? EAnjiaoSlot::OFF : EAnjiaoSlot::MAIN;
			if (Equipped.Contains(Second)) { return Fail(FailTwoHandedOff); }
			Out.OccupiedExtraSlots.Add(Second);
		}

		// 盾/双手进 OFF 时 MAIN 不得是双手武器；双持（武器进 OFF 非盾）需 MAIN 轻量且本件轻量。
		if (TargetSlot == EAnjiaoSlot::OFF && !Candidate.bTwoHanded)
		{
			if (const FAnjiaoSlotCandidate* Main = Equipped.Find(EAnjiaoSlot::MAIN))
			{
				if (Main->bTwoHanded) { return Fail(FailTwoHandedOff); }
				if (Candidate.bWeapon && (!Candidate.bLight || !Main->bLight)) { return Fail(FailDualWield); }
			}
			else if (Candidate.bWeapon && !Candidate.bLight)
			{
				// MAIN 空时副手武器视为双持预备，仍须轻量（需求层 §1.1 双持规则）。
				return Fail(FailDualWield);
			}
		}

		// 同槽不叠穿：替换允许（调用方先卸后装），此处只禁「第二槽被占用」的双手情形，
		// 普通槽位已有件时由调用方走替换流程；本函数对普通槽返回允许（替换语义，34 §2 006）。
		Out.bAllowed = true;
		return Out;
	}

	int32 MaxDuraOf(int32 BaseDura, int32 MaterialNumer, int32 MaterialDenum,
		int32 QualityNumer, int32 QualityDenum, int32 RepairCount, int32 DecayEvery, int32 DecayAmount)
	{
		// 四因子：类别基准 × 材质系数 × 品质系数 × 维修衰减（每 DecayEvery 次 −DecayAmount，累计制）。
		// 分子非负 ⇒ 截断即 floor（显式，不用 FMath::DivideAndRoundDown，C3 教训）。
		const int64 Scaled = static_cast<int64>(BaseDura) * MaterialNumer * QualityNumer;
		const int64 Den = static_cast<int64>(MaterialDenum) * QualityDenum;
		int32 Max = (Den > 0) ? static_cast<int32>(Scaled / Den) : 0;
		if (DecayEvery > 0 && RepairCount > 0)
		{
			const int32 Decays = RepairCount / DecayEvery;
			Max -= Decays * DecayAmount;
		}
		return FMath::Max(Max, 0);
	}

	EAnjiaoDuraBand DuraBandOf(int32 CurrentDura, int32 MaxDura, TConstArrayView<FAnjiaoItemCfgRow> BandRows)
	{
		// percent = Current×100/Max（Max>0 由调用方保证；无耐久轴不进本机）。
		const int32 Percent = (MaxDura > 0) ? (CurrentDura * 100 / MaxDura) : 0;
		for (const FAnjiaoItemCfgRow& Row : BandRows)
		{
			if (Row.Kind != EAnjiaoCfgKind::BAND_EDGE) { continue; }
			if (Percent >= Row.Lower && Percent <= Row.Upper)
			{
				if (Row.Band == FName(TEXT("GOOD"))) { return EAnjiaoDuraBand::GOOD; }
				if (Row.Band == FName(TEXT("WORN"))) { return EAnjiaoDuraBand::WORN; }
				if (Row.Band == FName(TEXT("DAMAGED"))) { return EAnjiaoDuraBand::DAMAGED; }
				if (Row.Band == FName(TEXT("FAILING"))) { return EAnjiaoDuraBand::FAILING; }
				if (Row.Band == FName(TEXT("BROKEN"))) { return EAnjiaoDuraBand::BROKEN; }
			}
		}
		// 缺行/不连续 = 配置未就绪：调用方启动断言已挡（GWT-ITEM-07）；此处兜底 BROKEN 不静默 GOOD。
		return EAnjiaoDuraBand::BROKEN;
	}

	EAnjiaoEncumbranceBand EncumbranceBandOf(double CarriedKg, const FAnjiaoCarryCapacity& Capacity,
		TConstArrayView<FAnjiaoItemCfgRow> BandRows)
	{
		// 上限原样用 API-CHR-005 返回值（禁复算，GWT-ITEM-01）；BandRows 仅供调用方校验完备性。
		if (CarriedKg >= Capacity.AbsoluteStopKg) { return EAnjiaoEncumbranceBand::IMMOBILE; }
		if (CarriedKg >= Capacity.WeightLimitKg) { return EAnjiaoEncumbranceBand::OVERLOADED; }
		return EAnjiaoEncumbranceBand::NORMAL;
	}

	int32 WearAmountOf(int32 BaseWear, int32 TypedNumer, int32 TypedDenum,
		bool bFailing, int32 FailingNumer, int32 FailingDenum)
	{
		int64 Amount = static_cast<int64>(BaseWear);
		if (TypedDenum > 0)
		{
			Amount = Amount * TypedNumer / TypedDenum;
		}
		if (bFailing && FailingDenum > 0)
		{
			Amount = Amount * FailingNumer / FailingDenum;
		}
		return static_cast<int32>(FMath::Max<int64>(Amount, 0));
	}

	FAnjiaoRepairQuote QuoteRepairOf(int32 CurrentDura, int32 MaxDura, int32 RepairCount,
		const TArray<FName>& RecipeMaterialRowIds, const TArray<int32>& RecipeMaterialAmounts,
		int32 RecipeTimeSeconds, int32 RecipeVigorCost,
		int32 MaterialNumer, int32 MaterialDenum, int32 TimeNumer, int32 TimeDenum,
		int32 VigorNumer, int32 VigorDenum, int32 SurchargeFrom, int32 SurchargeNumer, int32 SurchargeDenum,
		int32 BaseDura, int32 MaterialTierNumer, int32 MaterialTierDenum,
		int32 QualityNumer, int32 QualityDenum, int32 DecayEvery, int32 DecayAmount)
	{
		FAnjiaoRepairQuote Out;
		// 缺损比例 = (100 − Current)/100（百分比轴；Current 钳 [0,Max] 由调用方保证）。
		const int32 MissingPercent = FMath::Clamp(100 - CurrentDura, 0, 100);
		const bool bSurcharge = (SurchargeFrom > 0 && RepairCount + 1 >= SurchargeFrom);

		for (int32 i = 0; i < RecipeMaterialRowIds.Num(); ++i)
		{
			const int32 BaseAmount = (i < RecipeMaterialAmounts.Num()) ? RecipeMaterialAmounts[i] : 0;
			int64 Amount = static_cast<int64>(BaseAmount) * MaterialNumer * MissingPercent;
			if (MaterialDenum > 0) { Amount /= (static_cast<int64>(MaterialDenum) * 100); }
			if (bSurcharge && SurchargeDenum > 0) { Amount = Amount * SurchargeNumer / SurchargeDenum; }
			Out.MaterialRowIds.Add(RecipeMaterialRowIds[i]);
			Out.MaterialAmounts.Add(static_cast<int32>(FMath::Max<int64>(Amount, 0)));
		}

		int64 Time = static_cast<int64>(RecipeTimeSeconds) * TimeNumer * MissingPercent;
		if (TimeDenum > 0) { Time /= (static_cast<int64>(TimeDenum) * 100); }
		Out.TimeSeconds = static_cast<int32>(FMath::Max<int64>(Time, 0));

		// 体力 = 原制作体力 × VigorRatio，向上取整（REPAIR-* 行 RoundingMode=CEIL；显式 ceil）。
		if (VigorDenum > 0)
		{
			const int64 Numer = static_cast<int64>(RecipeVigorCost) * VigorNumer;
			Out.VigorCost = static_cast<int32>((Numer + VigorDenum - 1) / VigorDenum);
		}

		Out.PostRepairMaxDura = MaxDuraOf(BaseDura, MaterialTierNumer, MaterialTierDenum,
			QualityNumer, QualityDenum, RepairCount + 1, DecayEvery, DecayAmount);
		return Out;
	}

	FAnjiaoSwapQuote SwapQuoteOf(EAnjiaoSlot Slot, const FAnjiaoItemCfgRow& SwapRow,
		TConstArrayView<FName> UnmetPrereqIds)
	{
		FAnjiaoSwapQuote Out;
		Out.Slot = Slot;
		Out.SecondsCost = SwapRow.Seconds;
		Out.bAllowedInCombat = SwapRow.Flag;
		for (const FName& Id : UnmetPrereqIds) { Out.UnmetPrereqIds.Add(Id); }
		return Out;
	}

	FAnjiaoEquipContributions ContributionsOf(int64 InstanceId, bool bBroken,
		int32 AcBonus, bool bHasAc, int32 StrRequirement, int32 CurrentStr,
		int32 PrereqAcDelta, int32 PrereqMoveNumer, int32 PrereqMoveDenum, FName PrereqRowId, int64 AtSimSeconds)
	{
		FAnjiaoEquipContributions Out;
		if (bBroken) { return Out; } // 损毁件返回空集（来源项缺席 ≠ 0，ADR-S-0011 D-4）。

		const bool bUnmet = (StrRequirement > 0 && CurrentStr < StrRequirement);
		const FName SourceId = FName(FString::Printf(TEXT("ITEM-%lld"), InstanceId));
		if (bHasAc)
		{
			FAnjiaoAcSource Ac;
			Ac.SourceId = SourceId;
			// 前置不足：AC 额外降额（PREREQ-* 行值；不阻止穿戴，后果归 B10/B14）。
			Ac.Value = AcBonus + (bUnmet ? PrereqAcDelta : 0);
			Ac.bRegistered = true;
			Out.AcSources.Add(Ac);
		}
		// 属性修改器/抗性逐件值归内容批/B8（⛔OPEN-0226）⇒ 首版空集，渠道打通不填值。

		// 穿戴前置不足：产出移速比率贡献项 + 标记位（需求层 §5.1；合算归 API-CHT-003）。
		if (bUnmet)
		{
			Out.UnmetPrereqIds.Add(PrereqRowId);
			FAnjiaoStackContribution Move;
			Move.Pool = FName(TEXT("MOVE_SPEED"));
			Move.Kind = EAnjiaoStackKind::RATIO;
			Move.Value = (PrereqMoveDenum > 0) ? (PrereqMoveNumer * 1000 / PrereqMoveDenum) : 1000;
			Move.SourceId = PrereqRowId;
			Move.RegisteredAtSimSeconds = AtSimSeconds;
			Out.MoveRatios.Add(Move);
		}
		return Out;
	}
}