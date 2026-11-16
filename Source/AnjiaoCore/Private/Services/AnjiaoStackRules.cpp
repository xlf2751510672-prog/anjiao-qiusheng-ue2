// Anjiao · MOD-CHT 叠加与查表纯函数集实现（C5；API-CHT-001 / 002 / 003）。
// 全库唯一「池内取最高」实现点（GWT-CHT-06）；零随机、零副作用、零状态。
#include "Services/AnjiaoStackRules.h"
#include "Algo/Sort.h"

namespace AnjiaoStackRules
{
	FAnjiaoStackOutcome EvaluateStacks(TConstArrayView<FAnjiaoStackContribution> Items)
	{
		FAnjiaoStackOutcome Out;

		// 失败语义：同 SourceId 两项 / 池名为空 / 比率越出千分比域 → 断言（33 §2 API-CHT-003）。
		TSet<FName> SeenSources;
		for (const FAnjiaoStackContribution& Item : Items)
		{
			checkf(!Item.Pool.IsNone(), TEXT("API-CHT-003: 池名为空（FORM-STACK-01 池名必填）"));
			checkf(!Item.SourceId.IsNone(), TEXT("API-CHT-003: SourceId 为空（审计与决胜键必填）"));
			checkf(!SeenSources.Contains(Item.SourceId),
				TEXT("API-CHT-003: 同 SourceId '%s' 出现两项（调用方收集错误）"), *Item.SourceId.ToString());
			SeenSources.Add(Item.SourceId);
			if (Item.Kind == EAnjiaoStackKind::RATIO)
			{
				checkf(Item.Value >= 0,
					TEXT("API-CHT-003: 比率型越出千分比域（SourceId=%s, Value=%d < 0）"),
					*Item.SourceId.ToString(), Item.Value);
			}
		}

		// 按池分组（加值型与比率型分池合算；同池内 Kind 必须一致——混型即调用方错误）。
		TMap<FName, TArray<const FAnjiaoStackContribution*>> AdditivePools;
		TArray<const FAnjiaoStackContribution*> RatioItems;
		for (const FAnjiaoStackContribution& Item : Items)
		{
			if (Item.Kind == EAnjiaoStackKind::ADDITIVE)
			{
				AdditivePools.FindOrAdd(Item.Pool).Add(&Item);
			}
			else
			{
				RatioItems.Add(&Item);
			}
		}

		// 加值型：池内取最高（同值决胜 [技术值]：时刻较新 → SourceId 字典序大），池间相加。
		TArray<FName> PoolNames;
		AdditivePools.GetKeys(PoolNames);
		PoolNames.Sort([](const FName& A, const FName& B) { return A.LexicalLess(B); }); // 明细序确定（可重放）
		for (const FName& PoolName : PoolNames)
		{
			const TArray<const FAnjiaoStackContribution*>& Pool = AdditivePools[PoolName];
			const FAnjiaoStackContribution* Winner = Pool[0];
			for (const FAnjiaoStackContribution* Candidate : Pool)
			{
				if (Candidate->Value > Winner->Value
					|| (Candidate->Value == Winner->Value
						&& (Candidate->RegisteredAtSimSeconds > Winner->RegisteredAtSimSeconds
							|| (Candidate->RegisteredAtSimSeconds == Winner->RegisteredAtSimSeconds
								&& Winner->SourceId.LexicalLess(Candidate->SourceId)))))
				{
					Winner = Candidate;
				}
			}
			FAnjiaoStackDetail Detail;
			Detail.Pool = PoolName;
			Detail.WinnerId = Winner->SourceId;
			Detail.PoolTotal = Winner->Value;
			for (const FAnjiaoStackContribution* Suppressed : Pool)
			{
				if (Suppressed != Winner)
				{
					Detail.SuppressedIds.Add(Suppressed->SourceId);
				}
			}
			Detail.SuppressedIds.Sort([](const FName& A, const FName& B) { return A.LexicalLess(B); });
			Out.PerPool.Add(MoveTemp(Detail));
			Out.Total += Winner->Value;
		}

		// 比率型：千分比定点连乘，乘法链按 SourceId 字典序枚举（ADR-S-0010 D-4：整型除法有舍入，序须确定）。
		// Algo::Sort 不解引用指针元素（TArray::Sort 的 TDereferenceWrapper 会对指针解包，此处元素即指针）。
		Algo::Sort(RatioItems, [](const FAnjiaoStackContribution* A, const FAnjiaoStackContribution* B)
		{
			return A->SourceId.LexicalLess(B->SourceId);
		});
		int64 Product = 1000; // 乘法单位元（千分比）
		for (const FAnjiaoStackContribution* Item : RatioItems)
		{
			Product = (Product * Item->Value) / 1000; // 逐步定点（floor；与逐帧/快进同链，GWT-CHT-04）
		}
		checkf(Product >= 0 && Product <= MAX_int32, TEXT("API-CHT-003: 比率连乘越出 int32 千分比域"));
		Out.RatioProductPermille = static_cast<int32>(Product);

		return Out;
	}

	int32 GetArmorClass(const FAnjiaoArmorClassInputs& Inputs)
	{
		// ↑ INT-AC：AC = 护甲AC + 敏捷调整值(如适用) + 盾牌加值 + 其他加值。
		// 未登记（bRegistered=false）= 不计入（≠0，B3 语义）；本函数不读角色、不回退默认值。
		int32 Total = 0;
		if (Inputs.bArmorRegistered)
		{
			Total += Inputs.ArmorValue;
		}
		if (Inputs.bShieldRegistered)
		{
			Total += Inputs.ShieldValue;
		}
		if (Inputs.bApplyDexModifier)
		{
			Total += Inputs.DexModifier;
		}

		// 其他加值经 API-CHT-003 合算（同类取最高，FORM-STACK-01）；未登记项不参与。
		TArray<FAnjiaoStackContribution> BonusItems;
		TSet<FName> Seen;
		for (const FAnjiaoBonusEntry& Bonus : Inputs.OtherBonuses)
		{
			if (!Bonus.bRegistered)
			{
				continue; // 未登记 ≠ 0：不计入，也不报错（B3 语义）
			}
			checkf(!Bonus.SourceId.IsNone(), TEXT("API-CHT-001: 已登记加值 SourceId 为空"));
			checkf(!Seen.Contains(Bonus.SourceId),
				TEXT("API-CHT-001: 重复来源 ID '%s'（不回退无护甲默认值）"), *Bonus.SourceId.ToString());
			Seen.Add(Bonus.SourceId);
			FAnjiaoStackContribution Item;
			Item.Pool = FName(TEXT("AC_OTHER")); // 池名 [技术值]：AC 其他加值同池取最高（记回执）
			Item.Kind = EAnjiaoStackKind::ADDITIVE;
			Item.Value = Bonus.Value;
			Item.SourceId = Bonus.SourceId;
			BonusItems.Add(MoveTemp(Item));
		}
		if (BonusItems.Num() > 0)
		{
			Total += EvaluateStacks(BonusItems).Total;
		}
		return Total;
	}

	int32 ProficiencyBonusOf(int32 Level)
	{
		// ↑ INT-PROFICIENCY 四阶（ADR-0030 D-4）：1–4 +1 / 5–8 +2 / 9–11 +3 / 12 +4。
		// 上界 ↑ INT-LEVEL-CAP（12）；越界断言，禁钳到最高档继续算（33 §2 API-CHT-002）。
		checkf(Level >= 1 && Level <= 12,
			TEXT("API-CHT-002: Level=%d 越界（合法域 1..12，↑ INT-LEVEL-CAP；禁钳档）"), Level);
		if (Level < 1) { return 0; } // 测试捕获态守卫（生产已终止）
		if (Level >= 12) { return 4; }
		if (Level >= 9) { return 3; }
		if (Level >= 5) { return 2; }
		return 1;
	}
}