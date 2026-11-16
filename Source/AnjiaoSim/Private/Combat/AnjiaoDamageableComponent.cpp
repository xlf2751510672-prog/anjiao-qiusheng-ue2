// Anjiao · UAnjiaoDamageableComponent 实现（C5；API-CHT-004/005/DAMAGE + EVT-CHT-001/002）。
// 伤害六步管线（↑ INT-DAMAGE-PIPELINE / 需/13-combat 2.3.7，同步纯链 ADR-S-0010 D-2）：
//   ① 伤害骰（经骰子服务）→ ② 暴击倍率（API-CHT-006 已置 Expr.Count×2，本入口不重判）→
//   ③ 类型判定（免疫终止 → 抗性/易伤互斥取较新 → 同向倍率相乘）→ ④ 固定减伤（首版空集）→
//   ⑤ 扣 HP（经 API-CHT-005）→ ⑥ 广播 EVT-CHT-001。
// INTERNAL_FAILURE 例外（OPEN-0228 ✅）：③④ 一律不适用（防火护甲不减免饿死）。
#include "Combat/AnjiaoDamageableComponent.h"
#include "Combat/AnjiaoDiceService.h"
#include "Combat/AnjiaoCombatCfgView.h"

UAnjiaoDamageableComponent::UAnjiaoDamageableComponent()
{
	PrimaryComponentTick.bCanEverTick = false; // 管线同步纯链，零 JOB-*（ADR-S-0010 D-2）
}

void UAnjiaoDamageableComponent::InitializeIdentity(FName InRowId, int64 InInstanceId)
{
	checkf(!InRowId.IsNone(), TEXT("API-CHT: 行 ID 必填（行 ID 寻址，禁 Actor 引用）"));
	RowId = InRowId;
	InstanceId = InInstanceId;
}

void UAnjiaoDamageableComponent::InitializeCurrentHp(int32 Hp)
{
	// 初始化注入（创建链 B15 / 内容行）：不是结算路径，唯一例外的 CurrentHp 直写（记 C5 回执）。
	checkf(Hp >= 0, TEXT("API-CHT: 初始 HP=%d < 0"), Hp);
	Vitals.CurrentHp = Hp;
}

void UAnjiaoDamageableComponent::RestoreVitals(const FAnjiaoVitals& InVitals)
{
	Vitals = InVitals;
	// 读档不变式校验（C7 同口径）：越界断言报号，不静默截断（OPEN-0227）。
	if (MaxHpResolver.IsSet())
	{
		const int32 MaxHp = MaxHpResolver();
		checkf(Vitals.CurrentHp >= 0 && Vitals.CurrentHp <= MaxHp,
			TEXT("API-CHT 读档: CurrentHp=%d 越界 [0,%d]（OPEN-0227 不自动截断，断言报号）"),
			Vitals.CurrentHp, MaxHp);
	}
}

void UAnjiaoDamageableComponent::RestoreMitigations(const FAnjiaoMitigations& InMitigations)
{
	Mitigations = InMitigations;
}

int64 UAnjiaoDamageableComponent::CurrentSimSeconds() const
{
	return SimSecondsResolver.IsSet() ? SimSecondsResolver() : 0;
}

int32 UAnjiaoDamageableComponent::GetMaxHp() const
{
	// ⛔ OPEN-0225：上限式力量加成项走 DT_CombatCfg.HP-TERM-STR；解析器未绑定 → 断言报号（不猜公式）。
	checkf(MaxHpResolver.IsSet(),
		TEXT("API-CHT-005: MaxHp 上限解析器未绑定（⛔OPEN-0225，DT_CombatCfg.HP-TERM-STR 缺值禁回退）"));
	return MaxHpResolver();
}

// ============================================================ API-CHT-004（注入/撤销）

void UAnjiaoDamageableComponent::InjectMitigation(const FAnjiaoMitigationEntry& Entry)
{
	checkf(!Entry.SourceId.IsNone(), TEXT("API-CHT-004: SourceId 必填（审计与撤销键）"));
	// INTERNAL_FAILURE 不可注入（61 §2.4：四步减免不适用，注入即断言）。
	checkf(Entry.Type != EAnjiaoDamageType::INTERNAL_FAILURE,
		TEXT("API-CHT-004: INTERNAL_FAILURE 不可注入抗性/易伤/减免（OPEN-0228 ✅，61 §2.4）"));
	// FLAT_REDUCE 首版空集（OPEN-0226 ✅）：注入即断言报号（不是删掉这一步）。
	checkf(Entry.Category != EAnjiaoMitigationKind::FLAT_REDUCE,
		TEXT("API-CHT-004: FLAT_REDUCE 首版无来源（⛔OPEN-0226，禁自造减免来源表）"));
	// 渠道枚举只有 EQUIP/SPELL/CLASS_FEATURE 三成员（食物/种族无成员即拒绝，61 §2.4）。
	checkf(Entry.Channel == EAnjiaoMitigationChannel::EQUIP
		|| Entry.Channel == EAnjiaoMitigationChannel::SPELL
		|| Entry.Channel == EAnjiaoMitigationChannel::CLASS_FEATURE,
		TEXT("API-CHT-004: 渠道非法（食物/种族不给抗性，OPEN-0115 作废口径）"));

	// 同 (Type, Category) 至多一条有效：注入即取代（移除既有条目）。
	Mitigations.Entries.RemoveAll([&](const FAnjiaoMitigationEntry& E)
	{
		return E.Type == Entry.Type && E.Category == Entry.Category;
	});

	FAnjiaoMitigationEntry NewEntry = Entry;
	NewEntry.InjectedAtSimSeconds = CurrentSimSeconds();
	NewEntry.InjectionSeq = Mitigations.NextInjectionSeq++;
	Mitigations.Entries.Add(MoveTemp(NewEntry));
}

int32 UAnjiaoDamageableComponent::RevokeMitigation(FName SourceId)
{
	// 幂等：不存在返回 0 不报错（装备卸下前可能已被清）。
	return Mitigations.Entries.RemoveAll([&](const FAnjiaoMitigationEntry& E) { return E.SourceId == SourceId; });
}

// ============================================================ 管线第 4 步：类型判定

int32 UAnjiaoDamageableComponent::ResolveTypeMultiplier(EAnjiaoDamageType Type, bool& bOutImmuned) const
{
	bOutImmuned = false;

	// INTERNAL_FAILURE：③④ 一律不适用（OPEN-0228 ✅），倍率恒 1000。
	if (Type == EAnjiaoDamageType::INTERNAL_FAILURE)
	{
		return 1000;
	}

	// 收集该类型的有效条目；同 (Type,Category) 已保证至多一条（注入即取代）。
	// 免疫优先（终止）；抗性与易伤互斥取较新（决胜键 InjectedAtSimSeconds → InjectionSeq，ADR-S-0010 D-5）。
	const FAnjiaoMitigationEntry* Immune = nullptr;
	const FAnjiaoMitigationEntry* Resist = nullptr;
	const FAnjiaoMitigationEntry* Vulner = nullptr;
	for (const FAnjiaoMitigationEntry& E : Mitigations.Entries)
	{
		if (E.Type != Type)
		{
			continue;
		}
		const FAnjiaoMitigationEntry** Slot = nullptr;
		switch (E.Category)
		{
		case EAnjiaoMitigationKind::IMMUNE: Slot = &Immune; break;
		case EAnjiaoMitigationKind::RESIST: Slot = &Resist; break;
		case EAnjiaoMitigationKind::VULNER: Slot = &Vulner; break;
		default: break; // FLAT_REDUCE 不在此步（第 5 步处理，首版空集）
		}
		if (Slot == nullptr)
		{
			continue;
		}
		// 同类型同类别多条（理论上注入已取代；防御性取较新，决胜键可重放 GWT-CHT-05）。
		if (*Slot == nullptr
			|| E.InjectedAtSimSeconds > (*Slot)->InjectedAtSimSeconds
			|| (E.InjectedAtSimSeconds == (*Slot)->InjectedAtSimSeconds && E.InjectionSeq > (*Slot)->InjectionSeq))
		{
			*Slot = &E;
		}
	}

	if (Immune != nullptr)
	{
		bOutImmuned = true;
		return -1; // 免疫哨兵：管线终止
	}

	// 抗性与易伤互斥：取较新注入的一条（不做 0.5×2 乘除互抵，需/13-combat 3.4.2）。
	const FAnjiaoMitigationEntry* Winner = nullptr;
	if (Resist != nullptr && Vulner != nullptr)
	{
		if (Resist->InjectedAtSimSeconds > Vulner->InjectedAtSimSeconds
			|| (Resist->InjectedAtSimSeconds == Vulner->InjectedAtSimSeconds && Resist->InjectionSeq > Vulner->InjectionSeq))
		{
			Winner = Resist;
		}
		else
		{
			Winner = Vulner;
		}
	}
	else
	{
		Winner = (Resist != nullptr) ? Resist : Vulner;
	}

	if (Winner == nullptr)
	{
		return 1000; // 无减免：原倍率
	}
	// Value 千分比：RESIST 500 = ×0.5；VULNER 2000 = ×2（档位值归内容表，本层不重列）。
	return Winner->Value;
}

// ============================================================ API-CHT-005（HP 唯一写入口）

int32 UAnjiaoDamageableComponent::ApplyHpDelta(int32 Delta, FName CauseId)
{
	checkf(!CauseId.IsNone(), TEXT("API-CHT-005: CauseId 必填（无法解释的血量变化＝玩家看不懂的掉血）"));
	if (CauseId.IsNone()) { return Vitals.CurrentHp; } // 测试捕获态守卫（生产已终止）

	const int32 HpBefore = Vitals.CurrentHp;
	const int32 MaxHp = GetMaxHp();

	// 上限下调致当前值越界 → 断言报 OPEN-0227，不静默截断（截断＝替需求层拍规则）。
	checkf(HpBefore <= MaxHp,
		TEXT("API-CHT-005: 当前 HP=%d 超上限 %d（⛔OPEN-0227 上限下调越界，断言报号不自动截断）"),
		HpBefore, MaxHp);

	int32 NewHp = HpBefore + Delta;
	// 结果钳 [0, MaxHp]（值域本身定死，与 B3 API-CHR-008 同口径；这是值域钳制不是上限下调截断）。
	NewHp = FMath::Clamp(NewHp, 0, MaxHp);

	Vitals.CurrentHp = NewHp; // 唯一写入口（GWT-CHT-02）
	MaybeEmitZeroCross(HpBefore, NewHp);
	return NewHp;
}

void UAnjiaoDamageableComponent::MaybeEmitZeroCross(int32 HpBefore, int32 HpAfter)
{
	// 只发沿不发每帧、不发死亡结论（需/11-world 6.1 归零即死是世界层规则，消费方判定 B13）。
	if (HpBefore > 0 && HpAfter == 0)
	{
		FAnjiaoHpZeroCrossEvent Evt;
		Evt.TargetRowId = RowId;
		Evt.TargetInstanceId = InstanceId;
		Evt.Direction = EAnjiaoHpCrossDirection::TO_ZERO;
		Evt.AtSimSeconds = CurrentSimSeconds();
		HpZeroCrossedSubscribers.Broadcast(Evt);
	}
	else if (HpBefore == 0 && HpAfter > 0)
	{
		FAnjiaoHpZeroCrossEvent Evt;
		Evt.TargetRowId = RowId;
		Evt.TargetInstanceId = InstanceId;
		Evt.Direction = EAnjiaoHpCrossDirection::FROM_ZERO;
		Evt.AtSimSeconds = CurrentSimSeconds();
		HpZeroCrossedSubscribers.Broadcast(Evt);
	}
}

// ============================================================ API-CHT-DAMAGE（六步管线）

FAnjiaoDamageResolved UAnjiaoDamageableComponent::ApplyDamage(const FAnjiaoDamageRequest& Request)
{
	FAnjiaoDamageResolved Out;
	Out.AttackerRowId = Request.AttackerRowId;
	Out.SourceRowId = Request.SourceRowId;
	Out.SourceKind = Request.SourceKind;
	Out.TargetRowId = RowId;
	Out.TargetInstanceId = InstanceId;
	Out.Type = Request.Type;
	Out.AtSimSeconds = CurrentSimSeconds();
	Out.HpBefore = Vitals.CurrentHp;
	Out.HpAfter = Vitals.CurrentHp;

	// 对已归零目标结算 → 记警告返回零结果，不崩溃、不判死亡（33 §2 失败语义）。
	if (Vitals.CurrentHp == 0)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("API-CHT-DAMAGE: 目标 %s 已归零，返回零结果（不判死亡，后果归 B13）"), *RowId.ToString());
		Out.Result = EAnjiaoDamageResultKind::MITIGATED_TO_ZERO;
		return Out;
	}

	// 骰池为空却带非零伤害 → 断言（禁来源不明的固定伤害绕过骰池，INT-DAMAGE-PIPELINE 第④条）。
	checkf(Request.Expr.Count >= 1 && Request.Expr.Faces >= 2,
		TEXT("API-CHT-DAMAGE: 骰池为空（Count=%d Faces=%d）却带伤害——禁绕过骰池"),
		Request.Expr.Count, Request.Expr.Faces);

	// 第①步：伤害骰（经骰子服务唯一入口，INV-01；暴击倍率已由 API-CHT-006 置 Expr.Count×2）。
	checkf(DiceService != nullptr, TEXT("API-CHT-DAMAGE: 骰子服务未绑定（禁自掷，INV-01）"));
	const FAnjiaoDiceResult Dice = DiceService->Roll(Request.Expr, EAnjiaoRngDomain::COMBAT);
	Out.RolledRaw = Dice.NaturalValue;

	// 第③步：类型判定（免疫终止 → 抗性/易伤互斥取较新 → 同向倍率相乘）。
	bool bImmuned = false;
	const int32 Multiplier = ResolveTypeMultiplier(Request.Type, bImmuned);
	if (bImmuned)
	{
		Out.Result = EAnjiaoDamageResultKind::IMMUNED;
		Out.AppliedMultiplierPermille = 0;
		// 免疫终止：不扣 HP、不掷减免；仍发 EVT-CHT-001（每次结算恰发一条）。
		DamageResolvedSubscribers.Broadcast(Out);
		return Out;
	}
	Out.AppliedMultiplierPermille = Multiplier;

	// 伤害 = 伤害骰 × 倍率 + 固定加值（FlatBonus 已经 API-CHT-003 求值，不二次合算）。
	int64 Raw = static_cast<int64>(Dice.NaturalValue) * Multiplier / 1000;
	Raw += Request.FlatBonus;

	// 第④步：固定减伤（首版空集，OPEN-0226 ✅；INTERNAL_FAILURE 不适用）。
	int32 FlatReduced = 0;
	if (Request.Type != EAnjiaoDamageType::INTERNAL_FAILURE)
	{
		for (const FAnjiaoMitigationEntry& E : Mitigations.Entries)
		{
			if (E.Type == Request.Type && E.Category == EAnjiaoMitigationKind::FLAT_REDUCE)
			{
				FlatReduced += E.Value; // 首版无人注入（注入即断言），此循环恒空——保留步位（GWT-CHT-09）
			}
		}
	}
	Out.FlatReduced = FlatReduced;
	Raw -= FlatReduced;
	if (Raw < 0) { Raw = 0; } // 减免后不为负（值域）

	const int32 FinalDamage = static_cast<int32>(FMath::Min<int64>(Raw, MAX_int32));

	// 第⑤步：扣 HP（经 API-CHT-005 唯一写入口，INV-02）。
	const int32 HpAfter = ApplyHpDelta(-FinalDamage, Request.SourceRowId);
	Out.HpAfter = HpAfter;
	Out.Result = (HpAfter == Vitals.CurrentHp && FinalDamage == 0)
		? EAnjiaoDamageResultKind::MITIGATED_TO_ZERO
		: EAnjiaoDamageResultKind::DAMAGED;

	// 第⑥步：广播 EVT-CHT-001（唯一发布点；每次结算恰发一条，含快进，ADR-S-0010 D-2）。
	DamageResolvedSubscribers.Broadcast(Out);
	return Out;
}

#if WITH_DEV_AUTOMATION_TESTS
void UAnjiaoDamageableComponent::InitializeForTest(FName InRowId, int64 InInstanceId, int32 Hp, TFunction<int32()> InMaxHp)
{
	InitializeIdentity(InRowId, InInstanceId);
	InitializeCurrentHp(Hp);
	SetMaxHpResolver(MoveTemp(InMaxHp));
}
#endif