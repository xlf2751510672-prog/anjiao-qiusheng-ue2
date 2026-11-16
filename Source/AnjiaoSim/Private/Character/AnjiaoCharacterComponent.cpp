// Anjiao · UAnjiaoCharacterComponent 实现（C4；MOD-CHR）。
// 口径：ADR-S-0009 D-1~D-7 / 40-STATE/41 / 30-CONTRACT/32。数值一律读 DT_PressureCfg 行（⛔OPEN-0008），
// 结构（档→效果映射、池内取最高池间相加、定点累加）↑ 需求层；零裸字面量阈值（GWT-ATTR-09）。
// C5/C8 依赖经 TFunction 接缝解析器，未绑定即断言报号；本模块零自研叠加/伤害/治疗/随机。
#include "Character/AnjiaoCharacterComponent.h"
#include "Services/AnjiaoAttributeRules.h"
#include "Services/AnjiaoTimeRules.h"

using namespace AnjiaoPressureCfgIds;

UAnjiaoCharacterComponent::UAnjiaoCharacterComponent()
{
	// 禁 Actor Tick 承载规则节拍（ARC-TICK D-2）；压力推进由 JOB-PRESSURE-TICK 经时钟边界驱动。
	PrimaryComponentTick.bCanEverTick = false;
}

// ============================================================ 配置注入

void UAnjiaoCharacterComponent::InitializeWithConfig(const FAnjiaoPressureCfgView& InCfg)
{
	Cfg = InCfg;
	SeedPeriodDueIfEmpty();
	// 新建角色幂等锚点 = 创建时刻的最近过去日锚点（同时钟 RestoreFromSave S0 口径）：
	// 创建前的日账不补扣（代谢自创建后的首个日锚点起算）。读档路径随后经 RestoreFromSave 同式覆盖。
	const int64 Now = CurrentSimSeconds();
	const int64 TodayAnchor = AnjiaoTimeRules::SimSecondsAt(AnjiaoTimeRules::DayIndexOf(Now), 6, 0);
	LastSettledAnchorSimSeconds = (TodayAnchor > Now) ? TodayAnchor - AnjiaoTimeRules::DayLengthSimSeconds : TodayAnchor;
}

void UAnjiaoCharacterComponent::InitializePressureValues()
{
	// 创建期三压力当前值播种（SEQ-CHAR-CREATE C7）：新建角色 CurrentValues 为空，
	// 写入口读 prev 档需键在位 ⇒ 先播种 0，再由创建链经写入口加初值（100）。
	// 幂等：已有键不覆盖（读档经 RestoreFromSave 逐字回填，不经此口）。
	for (EAnjiaoPressureId P : { EAnjiaoPressureId::HUNGER, EAnjiaoPressureId::VIGOR, EAnjiaoPressureId::SANITY })
	{
		if (!Pressures.CurrentValues.Contains(P))
		{
			Pressures.CurrentValues.Add(P, 0);
		}
	}
}

void UAnjiaoCharacterComponent::SeedPeriodDueIfEmpty()
{
	// 新游戏起点 SimSeconds=0：各周期 next-due = Period（绝对时刻，ADR-S-0009 D-1）。
	// 读档路径 Pressures.PeriodNextDueSimSeconds 已有值 ⇒ 不覆盖（INV-07 绝对截止时刻自然补算）。
	if (!Cfg.bReady || Pressures.PeriodNextDueSimSeconds.Num() > 0)
	{
		return;
	}
	for (FName RowId : { PeriodVigorRegen, PeriodHungerHp, PeriodSanityDark })
	{
		const FAnjiaoPressureCfgRow* Row = Cfg.FindRow(RowId);
		if (Row != nullptr && Row->Kind == EAnjiaoCfgKind::PERIOD && Row->Numer > 0)
		{
			Pressures.PeriodNextDueSimSeconds.Add(RowId, static_cast<int64>(Row->Numer));
		}
	}
}

void UAnjiaoCharacterComponent::RestoreFromSave(const FAnjiaoCharacterAttributes& InAttr, const FAnjiaoPressures& InPressures)
{
	// C7 读档恢复（SEQ-LOAD L8 的 MOD-CHR 份）：整体回填，唯一 writer 仍是本组件（GWT-CHR-02）。
	Attributes = InAttr;
	Pressures = InPressures;
	// 派生量零回填（档/效果位/上限/调整值/理智净值读档后现算，ADR-S-0009 D-2/D-7）。
	// 周期 next-due 已随 Pressures 逐字恢复 ⇒ 不重播种（SeedPeriodDueIfEmpty 见非空即跳过，INV-07）。
	// DAILY 幂等锚点 = 读档时刻的最近过去日锚点（同时钟 RestoreFromSave S0 口径：下一锚点 − 一日之长）：
	// 存档内已结算的日账不重扣，读档后的首个日锚点正常结算（读档不结算 I-8，此处只播种不扣值）。
	{
		const int64 Now = CurrentSimSeconds();
		const int64 TodayAnchor = AnjiaoTimeRules::SimSecondsAt(AnjiaoTimeRules::DayIndexOf(Now), 6, 0);
		LastSettledAnchorSimSeconds = (TodayAnchor > Now) ? TodayAnchor - AnjiaoTimeRules::DayLengthSimSeconds : TodayAnchor;
	}
	bInBandTransaction = false;
	TransactionFirstBands.Reset();
	// 读档不结算（I-8）：不 AdvancePressuresTo、不扣代谢。派生量首次查询即正确（同 C6 读档后 bEncBandInitialized 重置手法）。
}

#if WITH_DEV_AUTOMATION_TESTS
void UAnjiaoCharacterComponent::InitializeForTest(FAnjiaoPressureCfgView&& InCfg, FAnjiaoCharacterAttributes&& InAttr, FAnjiaoPressures&& InPressures)
{
	Cfg = MoveTemp(InCfg);
	Attributes = MoveTemp(InAttr);
	Pressures = MoveTemp(InPressures);
	// 新建角色幂等锚点 = 创建时刻的最近过去日锚点（同时钟 RestoreFromSave S0 口径：下一锚点 − 一日之长）：
	// 创建前的日账不补扣（代谢自创建后的首个日锚点起算）；读档路径由 RestoreFromSave 同式播种。
	{
		const int64 Now = CurrentSimSeconds();
		const int64 TodayAnchor = AnjiaoTimeRules::SimSecondsAt(AnjiaoTimeRules::DayIndexOf(Now), 6, 0);
		LastSettledAnchorSimSeconds = (TodayAnchor > Now) ? TodayAnchor - AnjiaoTimeRules::DayLengthSimSeconds : TodayAnchor;
	}
	bInBandTransaction = false;
	TransactionFirstBands.Reset();
	SeedPeriodDueIfEmpty();
}
#endif

// ============================================================ 派生纯函数

int32 UAnjiaoCharacterComponent::AbilityModOf(EAnjiaoAbility Attr) const
{
	return AnjiaoAttributeRules::AbilityModifierOf(GetAbilityScore(Attr));
}

int32 UAnjiaoCharacterComponent::CfgScalar(FName RowId) const
{
	const FAnjiaoPressureCfgRow* Row = Cfg.FindRow(RowId);
	checkf(Row != nullptr, TEXT("DT_PressureCfg 缺行 %s（⛔OPEN-0008，GWT-ATTR-08 禁回退默认值）"), *RowId.ToString());
	if (Row == nullptr) { return 0; } // FCheckScope 计数并继续：守卫只为测试捕获态安全，生产 checkf 已终止
	return Row->Numer; // 标量载体 Denum=1（设计点①）
}

double UAnjiaoCharacterComponent::CfgRatio(FName RowId) const
{
	const FAnjiaoPressureCfgRow* Row = Cfg.FindRow(RowId);
	checkf(Row != nullptr, TEXT("DT_PressureCfg 缺行 %s（⛔OPEN-0008）"), *RowId.ToString());
	if (Row == nullptr) { return 0.0; } // 测试捕获态守卫（生产已终止）
	checkf(Row->Denum != 0, TEXT("DT_PressureCfg 行 %s Denum=0（比率分母不得为零）"), *RowId.ToString());
	if (Row->Denum == 0) { return 0.0; } // 测试捕获态守卫（生产已终止）
	return static_cast<double>(Row->Numer) / static_cast<double>(Row->Denum);
}

bool UAnjiaoCharacterComponent::CfgFlag(FName RowId) const
{
	const FAnjiaoPressureCfgRow* Row = Cfg.FindRow(RowId);
	checkf(Row != nullptr, TEXT("DT_PressureCfg 缺行 %s（⛔OPEN-0008）"), *RowId.ToString());
	if (Row == nullptr) { return false; } // 测试捕获态守卫（生产已终止）
	return Row->Numer != 0;
}

int32 UAnjiaoCharacterComponent::PressureCapOf(EAnjiaoPressureId Pressure) const
{
	// ↑ INT-HUNGER/INT-VIGOR：100 + CON 调整值×5；↑ INT-SANITY：100 + INT 调整值×5。
	// base（100）与 per-mod（5）读 CAP/MULT 行（⛔OPEN-0008），不在代码裸写。
	FName BaseRow;
	EAnjiaoAbility ModAttr;
	switch (Pressure)
	{
	case EAnjiaoPressureId::HUNGER: BaseRow = CapHungerBase; ModAttr = EAnjiaoAbility::CON; break;
	case EAnjiaoPressureId::VIGOR:  BaseRow = CapVigorBase;  ModAttr = EAnjiaoAbility::CON; break;
	case EAnjiaoPressureId::SANITY: BaseRow = CapSanityBase; ModAttr = EAnjiaoAbility::INT; break;
	default: checkf(false, TEXT("PressureCapOf: 非法压力 ID")); return 0;
	}
	const int32 Base = CfgScalar(BaseRow);
	const int32 PerMod = CfgScalar(MultCapPerMod);
	return Base + AbilityModOf(ModAttr) * PerMod;
}

EAnjiaoPressureBand UAnjiaoCharacterComponent::BandOf(EAnjiaoPressureId Pressure, int32 Value) const
{
	const TArray<FAnjiaoPressureCfgRow>* Bands = Cfg.FindBandRows(Pressure);
	checkf(Bands != nullptr && Bands->Num() > 0,
		TEXT("DT_PressureCfg 缺压力 %d 的 BAND_EDGE 行（⛔OPEN-0008，GWT-ATTR-08 禁默认最高档）"), static_cast<int32>(Pressure));
	if (Bands == nullptr || Bands->Num() == 0) { return EAnjiaoPressureBand::HUNGER_SATED; } // 测试捕获态守卫（生产已终止）
	// 档边界行覆盖整个值域、互斥完备（41 §1）；值落 [Lower,Upper] 即该档。开闭语义由行表达（↑ 需求层）。
	for (const FAnjiaoPressureCfgRow& Row : *Bands)
	{
		if (Value >= Row.Lower && Value <= Row.Upper)
		{
			return Row.Band;
		}
	}
	checkf(false, TEXT("压力 %d 值 %d 未落任何 BAND_EDGE 区间（配置不完备，⛔OPEN-0008）"), static_cast<int32>(Pressure), Value);
	return EAnjiaoPressureBand::HUNGER_SATED;
}

int32 UAnjiaoCharacterComponent::ComputeSanityNet() const
{
	// ↑ FORM-STACK-01 第①条 / INT-SANITY-POOL：池内取绝对值最高的一条（带符号）、池间相加。
	// 事实源 = 贡献列表（GWT-ATTR-06：撤销后由剩余列表重算，不是加减固定数）。
	TMap<EAnjiaoSanityPool, int32> PoolBest;
	for (const FAnjiaoSanityContribution& C : Pressures.SanityContributions)
	{
		const int32* Cur = PoolBest.Find(C.Pool);
		if (Cur == nullptr || FMath::Abs(C.Value) > FMath::Abs(*Cur))
		{
			PoolBest.Add(C.Pool, C.Value);
		}
	}
	int32 Net = 0;
	for (const TPair<EAnjiaoSanityPool, int32>& Pair : PoolBest)
	{
		Net += Pair.Value;
	}
	return Net;
}

EAnjiaoRegenRateTier UAnjiaoCharacterComponent::VigorRegenTier() const
{
	// ↑ INT-HUNGER 阈值：饥饿 >90 翻倍、<30 减半（档由 BAND_EDGE 行派生，映射结构 ↑ 需求层）。
	const int32 Hunger = Pressures.CurrentValues.Contains(EAnjiaoPressureId::HUNGER)
		? Pressures.CurrentValues[EAnjiaoPressureId::HUNGER] : 0;
	const EAnjiaoPressureBand HB = BandOf(EAnjiaoPressureId::HUNGER, Hunger);
	switch (HB)
	{
	case EAnjiaoPressureBand::HUNGER_SATED: return EAnjiaoRegenRateTier::DOUBLED;
	case EAnjiaoPressureBand::HUNGER_VERY_LOW:
	case EAnjiaoPressureBand::HUNGER_CRITICAL:
	case EAnjiaoPressureBand::HUNGER_EMPTY: return EAnjiaoRegenRateTier::HALVED;
	default: return EAnjiaoRegenRateTier::NORMAL;
	}
}

// ============================================================ 属性面 API

int32 UAnjiaoCharacterComponent::GetAbilityScore(EAnjiaoAbility Attr) const
{
	const int32* Base = Attributes.BaseScores.Find(Attr);
	checkf(Base != nullptr, TEXT("API-CHR-001: 属性 %d 未初始化（BaseScores 须恰满六项）"), static_cast<int32>(Attr));
	if (Base == nullptr) { return 0; } // 测试捕获态守卫（生产已终止）
	if (Attributes.Modifiers.Num() == 0)
	{
		return *Base; // 无修改器 ⇒ 实时值 = 基础值（无需合算）
	}
	// ⛔ C5 API-CHT-003：多来源合算外包 MOD-CHT（FORM-STACK-01），本模块零叠加规则。
	checkf(StackResolver.IsSet(), TEXT("API-CHR-001: 修改器非空但 API-CHT-003 合算服务未绑定（⛔ C5 接缝，禁自研叠加）"));
	return StackResolver(Attr, *Base, Attributes.Modifiers);
}

void UAnjiaoCharacterComponent::SetBaseAbilityScore(EAnjiaoAbility Attr, int32 Score, FName Reason)
{
	checkf(!Reason.IsNone(), TEXT("API-CHR-003: Reason 必填（审计）"));
	Attributes.BaseScores.Add(Attr, Score);
	// 基础值改 → 上限派生变；档阈值是绝对值（非上限相对）⇒ 当前值不变则档不变（OPEN-0227 不自动截断）。
}

void UAnjiaoCharacterComponent::ApplyAbilityModifier(EAnjiaoAbility Attr, int32 Delta, FName SourceId, bool bRemove)
{
	checkf(!SourceId.IsNone(), TEXT("API-CHR-004: SourceId 必填（行 ID，禁 Actor 引用）"));
	if (bRemove)
	{
		const int32 Removed = Attributes.Modifiers.RemoveAll([&](const FAnjiaoAbilityModifier& M) { return M.SourceId == SourceId; });
		if (Removed == 0)
		{
			UE_LOG(LogTemp, Warning, TEXT("API-CHR-004: 撤销 SourceId=%s 不存在（记警告不报错，撤销可重放）"), *SourceId.ToString());
		}
		return;
	}
	// 幂等：同 SourceId 不产生第二条（替换既有条目）。只入列表，不判叠加（求值归 MOD-CHT）。
	if (FAnjiaoAbilityModifier* Existing = Attributes.Modifiers.FindByPredicate([&](const FAnjiaoAbilityModifier& M) { return M.SourceId == SourceId; }))
	{
		Existing->Attr = Attr;
		Existing->Delta = Delta;
		return;
	}
	FAnjiaoAbilityModifier M;
	M.Attr = Attr;
	M.Delta = Delta;
	M.SourceId = SourceId;
	Attributes.Modifiers.Add(M);
}

FAnjiaoCarryCapacity UAnjiaoCharacterComponent::GetCarryCapacityKg() const
{
	// ↑ INT-WEIGHT-CAP：重量上限 = 力量×7.5kg，绝对上限 ×1.5（值读 CAP/MULT 行，⛔OPEN-0008）。
	const int32 Str = GetAbilityScore(EAnjiaoAbility::STR);
	FAnjiaoCarryCapacity Cap;
	Cap.WeightLimitKg = static_cast<double>(Str) * CfgRatio(CapCarryPerStr);
	Cap.AbsoluteStopKg = Cap.WeightLimitKg * CfgRatio(MultCarryStop);
	Cap.VolumeTrack = EAnjiaoVolumeTrack::NOT_IMPLEMENTED; // 首版只重量轨（⛔OPEN-0133，不是 0）
	return Cap;
}

FAnjiaoArmorClassInputs UAnjiaoCharacterComponent::GetArmorClassInputs() const
{
	// ↑ INT-AC：只出加值来源，不求和（合计归 MOD-CHT）。未登记≠0。
	FAnjiaoArmorClassInputs In;
	In.DexModifier = AbilityModOf(EAnjiaoAbility::DEX);
	// C6 装备面（MOD-ITEM API-ITEM-013）：护甲/盾来源值与「敏捷是否适用」经接缝取装备读数。
	// 未绑定 = C4 行为（装备来源未登记，bArmorRegistered=false ≠ 0）。
	if (EquipAcProvider.IsSet())
	{
		const FAnjiaoArmorClassInputs Equip = EquipAcProvider();
		In.ArmorValue = Equip.ArmorValue;
		In.bArmorRegistered = Equip.bArmorRegistered;
		In.ShieldValue = Equip.ShieldValue;
		In.bShieldRegistered = Equip.bShieldRegistered;
		In.bApplyDexModifier = Equip.bApplyDexModifier;
		In.OtherBonuses = Equip.OtherBonuses;
	}
	else
	{
		In.bArmorRegistered = false;
		In.bShieldRegistered = false;
		In.bApplyDexModifier = false; // 装备类型决定（C6 接缝未绑定）
	}
	return In;
}

void UAnjiaoCharacterComponent::GrantDistributablePoints(int32 Delta, FName CauseId)
{
	checkf(Delta > 0, TEXT("API-CHR-014: Delta 须 >0（got %d）"), Delta);
	checkf(!CauseId.IsNone(), TEXT("API-CHR-014: CauseId 须为已登记成长来源行 ID（⛔OPEN-0008 加点量走 DT_ClassCfg）"));
	Attributes.DistributablePoints += Delta; // 唯一 writer；不自动落到属性（分配走 003）
}

double UAnjiaoCharacterComponent::ApplyGoldDelta(double Delta, FName CauseId)
{
	checkf(!CauseId.IsNone(), TEXT("API-CHR-015: CauseId 必填"));
	if (CauseId.IsNone()) { return Attributes.GoldBalance; } // 测试捕获态守卫：未登记零写入（生产已终止）
	const double NewBalance = Attributes.GoldBalance + Delta;
	checkf(NewBalance >= 0.0, TEXT("API-CHR-015: 扣减致负（余额 %.2f + %.2f），调用方须先验余额，不静默钳 0"), Attributes.GoldBalance, Delta);
	if (NewBalance < 0.0) { return Attributes.GoldBalance; } // 测试捕获态守卫：透支零写入、不掩盖（生产已终止）
	Attributes.GoldBalance = NewBalance; // 唯一写入口（GWT-ECON-08）
	return NewBalance;
}

double UAnjiaoCharacterComponent::GetGoldBalance() const
{
	// API-CHR-015 余额读数（只读；C11 交易/保费前置验足额用）。金币唯一 writer 仍是 ApplyGoldDelta。
	return Attributes.GoldBalance;
}

FAnjiaoHitDieOutcome UAnjiaoCharacterComponent::SpendHitDie()
{
	FAnjiaoHitDieOutcome Out;
	// ⛔ C8 API-CLS-001：HD 总数 = 等级（现算，不落盘）。
	checkf(LevelResolver.IsSet(), TEXT("API-CHR-016: 等级解析器未绑定（⛔ C8 API-CLS-001 接缝）"));
	const int32 Level = LevelResolver();
	const int32 Remaining = Level - Attributes.HitDiceSpent;
	if (Remaining <= 0)
	{
		Out.bSpent = false;
		Out.HitDiceRemaining = Remaining;
		Out.HpRestored = 0;
		return Out; // 不足 → 失败 + 零副作用
	}
	// ⛔ C8 API-CLS-003：每级固定值（不掷骰）；缺行断言报 OPEN-0008。
	checkf(HitDieFixedResolver.IsSet(), TEXT("API-CHR-016: 每级固定值解析器未绑定（⛔OPEN-0008，DT_ClassCfg 行缺失禁回退）"));
	const int32 Fixed = HitDieFixedResolver();
	const int32 Restored = Fixed + AbilityModOf(EAnjiaoAbility::CON);

	Attributes.HitDiceSpent += 1; // 唯一写入口
	Out.bSpent = true;
	Out.HitDiceRemaining = Level - Attributes.HitDiceSpent;
	Out.HpRestored = Restored;
	// ⛔ C5 API-CHT-005：治疗侧投递（不经伤害管线）。未绑定则只记账不投递（C4 接缝，C5 接线）。
	if (HealSink.IsSet())
	{
		HealSink(Restored);
	}
	return Out;
}

void UAnjiaoCharacterComponent::ResetHitDice()
{
	Attributes.HitDiceSpent = 0; // 幂等（长休回满）
}

// ============================================================ 三大压力面 API

FAnjiaoPressureReadout UAnjiaoCharacterComponent::GetPressureReadout(EAnjiaoPressureId PressureId) const
{
	const int32* Cur = Pressures.CurrentValues.Find(PressureId);
	checkf(Cur != nullptr, TEXT("API-CHR-006: 压力 %d 未初始化"), static_cast<int32>(PressureId));
	if (Cur == nullptr) { FAnjiaoPressureReadout R0; R0.Pressure = PressureId; return R0; } // 测试捕获态守卫（生产已终止）
	checkf(*Cur >= 0, TEXT("API-CHR-006: 压力 %d 当前值 %d <0（数据错误，不自动钳制）"), static_cast<int32>(PressureId), *Cur);
	// OPEN-0227 ✅：上限下调时当前值可暂超上限，下次结算钳回 ⇒ 此处不钳上界、不报错（读档校验同口径）。
	FAnjiaoPressureReadout R;
	R.Pressure = PressureId;
	R.CurrentValue = *Cur;
	R.Cap = PressureCapOf(PressureId);
	R.Band = BandOf(PressureId, *Cur);
	return R;
}

FAnjiaoPressureEffects UAnjiaoCharacterComponent::GetPressureEffects() const
{
	// 全工程唯一压力闸门出口（ADR-S-0009 D-2）。位含义 ↑ INT-HUNGER/VIGOR/SANITY；档由行派生，映射结构 ↑ 需求层。
	const int32 Hunger = Pressures.CurrentValues.Contains(EAnjiaoPressureId::HUNGER) ? Pressures.CurrentValues[EAnjiaoPressureId::HUNGER] : 0;
	const int32 Vigor = Pressures.CurrentValues.Contains(EAnjiaoPressureId::VIGOR) ? Pressures.CurrentValues[EAnjiaoPressureId::VIGOR] : 0;
	const int32 Sanity = Pressures.CurrentValues.Contains(EAnjiaoPressureId::SANITY) ? Pressures.CurrentValues[EAnjiaoPressureId::SANITY] : 0;
	const EAnjiaoPressureBand HB = BandOf(EAnjiaoPressureId::HUNGER, Hunger);
	const EAnjiaoPressureBand VB = BandOf(EAnjiaoPressureId::VIGOR, Vigor);
	const EAnjiaoPressureBand SB = BandOf(EAnjiaoPressureId::SANITY, Sanity);

	FAnjiaoPressureEffects E;

	// 环位恢复阻断：饥饿 <50（LOW 及以下）全阻；理智 <80（STRAINED）阻偏高、<20（UNNERVED 及以下）全阻。取最严。
	EAnjiaoRingBlockTier Block = EAnjiaoRingBlockTier::NONE;
	if (HB == EAnjiaoPressureBand::HUNGER_LOW || HB == EAnjiaoPressureBand::HUNGER_VERY_LOW
		|| HB == EAnjiaoPressureBand::HUNGER_CRITICAL || HB == EAnjiaoPressureBand::HUNGER_EMPTY)
	{
		Block = EAnjiaoRingBlockTier::ALL;
	}
	if (SB == EAnjiaoPressureBand::SANITY_UNNERVED || SB == EAnjiaoPressureBand::SANITY_FRAGILE || SB == EAnjiaoPressureBand::SANITY_BROKEN)
	{
		Block = EAnjiaoRingBlockTier::ALL;
	}
	else if (SB == EAnjiaoPressureBand::SANITY_STRAINED && Block == EAnjiaoRingBlockTier::NONE)
	{
		Block = EAnjiaoRingBlockTier::HIGH_ONLY;
	}
	E.RingRecoveryBlock = Block;

	E.VigorRegenRate = VigorRegenTier();
	// 饥饿 <15（CRITICAL 及以下）连锁降理智（FLAG 行守卫）。
	E.bSanityDecayFromHunger = (HB == EAnjiaoPressureBand::HUNGER_CRITICAL || HB == EAnjiaoPressureBand::HUNGER_EMPTY) && CfgFlag(FlagSanityDecay);
	E.bHpDrainAtZero = (HB == EAnjiaoPressureBand::HUNGER_EMPTY);
	E.bCastingAllowed = (SB != EAnjiaoPressureBand::SANITY_BROKEN); // 理智 <10 无法施法（含戏法）
	E.bBuildAllowed = (VB != EAnjiaoPressureBand::VIGOR_EXHAUSTED); // 体力=0 阻断建造
	E.bActionsAtDisadvantage = (VB == EAnjiaoPressureBand::VIGOR_EXHAUSTED); // 体力=0 动作强制劣势
	E.bMoveSpeedUnaffected = true; // 移动不受体力影响（↑ INT-VIGOR）
	return E;
}

int64 UAnjiaoCharacterComponent::CurrentSimSeconds() const
{
	return SimSecondsResolver.IsSet() ? SimSecondsResolver() : 0;
}

void UAnjiaoCharacterComponent::MaybeEmitBandChange(EAnjiaoPressureId Pressure, EAnjiaoPressureBand PrevBand)
{
	const int32 Cur = Pressures.CurrentValues.Contains(Pressure) ? Pressures.CurrentValues[Pressure] : 0;
	const EAnjiaoPressureBand NewBand = BandOf(Pressure, Cur);
	if (NewBand == PrevBand)
	{
		return; // 档未变不发（只发沿）
	}
	if (bInBandTransaction)
	{
		return; // 事务内延迟到 Flush（首末档比较，设计点③）
	}
	FAnjiaoPressureBandChangedEvent Evt;
	Evt.Pressure = Pressure;
	Evt.PrevBand = PrevBand;
	Evt.NewBand = NewBand;
	Evt.AtSimSeconds = CurrentSimSeconds();
	BandChangedSubscribers.Broadcast(Evt);
}

int32 UAnjiaoCharacterComponent::ApplyHungerDelta(int32 Delta, FName CauseId)
{
	checkf(!CauseId.IsNone(), TEXT("API-CHR-008: CauseId 必填（无法解释的掉值=玩家看不懂的扣减）"));
	const EAnjiaoPressureBand Prev = BandOf(EAnjiaoPressureId::HUNGER, Pressures.CurrentValues[EAnjiaoPressureId::HUNGER]);
	const int32 Cap = PressureCapOf(EAnjiaoPressureId::HUNGER);
	int32 Cur = Pressures.CurrentValues[EAnjiaoPressureId::HUNGER] + Delta;
	Cur = FMath::Clamp(Cur, 0, Cap); // 唯一允许的钳制（值域本身定死；OPEN-0227 上限下调越界不在此截断）
	Pressures.CurrentValues.Add(EAnjiaoPressureId::HUNGER, Cur);
	MaybeEmitBandChange(EAnjiaoPressureId::HUNGER, Prev);
	return Cur;
}

int32 UAnjiaoCharacterComponent::SpendVigor(int32 Delta, FName CauseId)
{
	checkf(Delta > 0, TEXT("API-CHR-009: Delta 须 >0（got %d；恢复不经函数，由 JOB 驱动）"), Delta);
	checkf(!CauseId.IsNone(), TEXT("API-CHR-009: CauseId 必填"));
	const EAnjiaoPressureBand Prev = BandOf(EAnjiaoPressureId::VIGOR, Pressures.CurrentValues[EAnjiaoPressureId::VIGOR]);
	const int32 Cap = PressureCapOf(EAnjiaoPressureId::VIGOR);
	int32 Cur = Pressures.CurrentValues[EAnjiaoPressureId::VIGOR] - Delta;
	Cur = FMath::Clamp(Cur, 0, Cap);
	Pressures.CurrentValues.Add(EAnjiaoPressureId::VIGOR, Cur);
	MaybeEmitBandChange(EAnjiaoPressureId::VIGOR, Prev);
	return Cur;
}

void UAnjiaoCharacterComponent::ApplySanityChange(int32 Net)
{
	// 净变化由调用方给定（周期 tick = 列表重算净值；INSTANT = 贡献项自身值）。
	// 恢复受日增封顶（INV-05），扣除不受限。SUSTAINED 入列表本身不改值（32「只入列表，绝不直接改理智值」）。
	const EAnjiaoPressureBand Prev = BandOf(EAnjiaoPressureId::SANITY, Pressures.CurrentValues[EAnjiaoPressureId::SANITY]);
	const int32 Cap = PressureCapOf(EAnjiaoPressureId::SANITY);
	int32 Cur = Pressures.CurrentValues[EAnjiaoPressureId::SANITY];

	if (Net > 0)
	{
		const int32 DailyCap = CfgScalar(CapSanityDaily);
		const int32 Remaining = FMath::Max(0, DailyCap - Pressures.RegainUsedThisDay);
		const int32 Applied = FMath::Min(Net, Remaining);
		Cur += Applied;
		Pressures.RegainUsedThisDay += Applied;
	}
	else if (Net < 0)
	{
		Cur += Net; // 扣除不受封顶
	}
	Cur = FMath::Clamp(Cur, 0, Cap);
	Pressures.CurrentValues.Add(EAnjiaoPressureId::SANITY, Cur);
	MaybeEmitBandChange(EAnjiaoPressureId::SANITY, Prev);
}

void UAnjiaoCharacterComponent::AddSanityContribution(const FAnjiaoSanityContribution& Contribution)
{
	checkf(!Contribution.SourceId.IsNone(), TEXT("API-CHR-010: SourceId 必填（全局唯一身份）"));
	// Mode 一致性：同 SourceId 的 Mode 不一致 → 断言（两系统抢同一身份）。
	if (const FAnjiaoSanityContribution* Existing = Pressures.SanityContributions.FindByPredicate(
		[&](const FAnjiaoSanityContribution& C) { return C.SourceId == Contribution.SourceId; }))
	{
		checkf(Existing->Mode == Contribution.Mode, TEXT("API-CHR-010: SourceId=%s 的 Mode 不一致"), *Contribution.SourceId.ToString());
		if (Existing->Mode != Contribution.Mode) { return; } // 测试捕获态守卫：身份冲突零写入（生产已终止）
	}

	if (Contribution.Mode == EAnjiaoContributionMode::INSTANT)
	{
		// 受击类：入池即应用并出列表（41 Row 1）——应用贡献项自身值一次，不持久、不重算 SUSTAINED 池
		// （避免与周期 dark tick 双算）。战斗池多条 INSTANT 按到达顺序逐条入账。
		ApplySanityChange(Contribution.Value);
		return;
	}
	// SUSTAINED：幂等（同 SourceId 替换不重复登记），只入列表绝不直接改理智值（32）；
	// 净值由 JOB-PRESSURE-TICK 的 dark 周期按「池内取最高、池间相加」重算并应用。
	Pressures.SanityContributions.RemoveAll([&](const FAnjiaoSanityContribution& C) { return C.SourceId == Contribution.SourceId; });
	Pressures.SanityContributions.Add(Contribution);
}

int32 UAnjiaoCharacterComponent::RevokeSanityContributions(FName SourceId)
{
	// 只撤列表项，不直接改理智值（32）；净值变化在下一个 dark 周期由剩余列表重算（GWT-ATTR-06）。
	const int32 Removed = Pressures.SanityContributions.RemoveAll([&](const FAnjiaoSanityContribution& C) { return C.SourceId == SourceId; });
	return Removed; // 幂等：重复撤销返回 0 不报错
}

void UAnjiaoCharacterComponent::DailySettlement(int64 AnchorSimSeconds)
{
	// 幂等键 = AnchorSimSeconds（不用布尔位，读档可靠）。
	if (AnchorSimSeconds <= LastSettledAnchorSimSeconds)
	{
		return;
	}
	// 补算周期规则到当期（与快进同链；幂等，next-due 已过则 n=0）。
	AdvancePressuresTo(AnchorSimSeconds);

	// 扣当日代谢（↑ INT-HUNGER-RATE：40 + CON×2，单日封顶 80）。
	// C9：数值 owner 归 MOD-FOOD（API-FOOD-016 四参数）；resolver 已绑定 → 用其基础量/封顶，
	//     体质调整值增量仍由本组件计账（I-9：计账唯一在此，MOD-FOOD 只出参数不算总量）。
	//     未绑定 = C4 行为（读 DT_PressureCfg 三行）。长休倍率由 SEQ-REST 置窗口（C12），本步在窗口内按倍率计账。
	int32 MetaBase = CfgScalar(CapHungerMetaBase);
	int32 DailyCap = CfgScalar(CapHungerDaily);
	if (MetabolismResolver.IsSet())
	{
		const FAnjiaoMetabolismParams Params = MetabolismResolver();
		MetaBase = Params.BaseDaily;
		DailyCap = Params.DailyCap;
	}
	const int32 MetaPerMod = CfgScalar(MultHungerMetaPerMod);
	int32 Metabolism = FMath::Min(MetaBase + AbilityModOf(EAnjiaoAbility::CON) * MetaPerMod, DailyCap);
	// C12 L3 睡眠期代谢减半：锚点落在长休窗口 [Start,End] 内 ⇒ 按 LongRestMultPermille 计账（定点 floor）。
	// 醒来锚点（End=拂晓）属睡眠期消耗（GWT-REST-04：醒来饥饿 = 睡前 − 该时段正常消耗×系数），故含 End。
	// 与逐帧等价（同一日锚点同一倍率，GWT-REST-03/04）；窗口外按正常代谢。倍率行值 ⛔OPEN-0008（夹具 [测试值]）。
	if (LongRestWindowStart >= 0 && AnchorSimSeconds >= LongRestWindowStart && AnchorSimSeconds <= LongRestWindowEnd
		&& LongRestMultPermille != 1000)
	{
		Metabolism = static_cast<int32>(static_cast<int64>(Metabolism) * LongRestMultPermille / 1000);
	}
	ApplyHungerDelta(-Metabolism, FName(TEXT("API-CHR-DAILY")));

	// 理智日增封顶当期已用量清零（↑ INV-05），记所属日序。
	Pressures.RegainUsedThisDay = 0;
	Pressures.RegainCountedDayIndex = AnjiaoTimeRules::DayIndexOf(AnchorSimSeconds);

	LastSettledAnchorSimSeconds = AnchorSimSeconds;
}

// ============================================================ JOB-PRESSURE-TICK 执行体

void UAnjiaoCharacterComponent::ApplyVigorRegenTick()
{
	// 定点累加（ADR-S-0009 D-5，OPEN-0223 ✅ ACCUMULATE）：分子 = (RATE 基值 + CON 调整值) × 速率档倍率。
	const FAnjiaoPressureCfgRow* Rate = Cfg.FindRow(RateVigorRegen);
	checkf(Rate != nullptr, TEXT("DT_PressureCfg 缺 PRS-RATE-VIGOR-REGEN 行（⛔OPEN-0223，GWT-ATTR-08）"));
	if (Rate == nullptr) { return; } // 测试捕获态守卫（生产已终止）
	checkf(Rate->Denum != 0, TEXT("PRS-RATE-VIGOR-REGEN Denum=0"));
	if (Rate->Denum == 0) { return; } // 测试捕获态守卫（生产已终止）
	const int32 BaseNum = Rate->Numer + AbilityModOf(EAnjiaoAbility::CON);

	// 速率档倍率（DOUBLED/HALVED/NORMAL）读 MULT 行（分子/分母）。
	int32 MultNum = 1, MultDen = 1;
	const EAnjiaoRegenRateTier Tier = VigorRegenTier();
	if (Tier == EAnjiaoRegenRateTier::DOUBLED)
	{
		const FAnjiaoPressureCfgRow* M = Cfg.FindRow(MultVigorDoubled);
		checkf(M != nullptr, TEXT("缺 PRS-MULT-VIGOR-DOUBLED 行（⛔OPEN-0008）"));
		if (M != nullptr) { MultNum = M->Numer; MultDen = M->Denum; } // 测试捕获态守卫（生产已终止）
	}
	else if (Tier == EAnjiaoRegenRateTier::HALVED)
	{
		const FAnjiaoPressureCfgRow* M = Cfg.FindRow(MultVigorHalved);
		checkf(M != nullptr, TEXT("缺 PRS-MULT-VIGOR-HALVED 行（⛔OPEN-0008）"));
		if (M != nullptr) { MultNum = M->Numer; MultDen = M->Denum; } // 测试捕获态守卫（生产已终止）
	}
	else if (Tier == EAnjiaoRegenRateTier::STOPPED)
	{
		return; // 全阻：不恢复
	}

	const int32 Cap = PressureCapOf(EAnjiaoPressureId::VIGOR);
	int32 Cur = Pressures.CurrentValues[EAnjiaoPressureId::VIGOR];
	if (Cur >= Cap)
	{
		return; // 满值停止恢复（41 SM-VIGOR）
	}

	// C9 体力恢复修正贡献项（缺粮档/撑胀；千分比连乘，取整口径仍归本组件 OPEN-0223）。
	// 过期项先清理（绝对到期时刻；常驻项 Expire<0 不清）。
	const int64 NowSeconds = CurrentSimSeconds();
	VigorRegenModifiers.RemoveAll([NowSeconds](const FVigorRegenModifier& M)
	{
		return M.ExpireSimSeconds >= 0 && NowSeconds >= M.ExpireSimSeconds;
	});
	int64 ExternalPermille = 1000;
	for (const FVigorRegenModifier& M : VigorRegenModifiers)
	{
		ExternalPermille = ExternalPermille * M.RatioPermille / 1000; // floor（千分比连乘）
	}

	const int32 Numer = static_cast<int32>(static_cast<int64>(BaseNum) * MultNum * ExternalPermille / 1000);
	const int32 Denum = Rate->Denum * MultDen;
	int32 Acc = Pressures.RegenAccumulators.Contains(EAnjiaoPressureId::VIGOR) ? Pressures.RegenAccumulators[EAnjiaoPressureId::VIGOR] : 0;

	if (Rate->RoundingMode == EAnjiaoRoundingMode::ACCUMULATE)
	{
		Acc += Numer;
		const int32 Carry = Acc / Denum; // 分子非负 ⇒ 截断即 floor
		Acc %= Denum;
		Cur = FMath::Clamp(Cur + Carry, 0, Cap);
	}
	else if (Rate->RoundingMode == EAnjiaoRoundingMode::FLOOR)
	{
		Cur = FMath::Clamp(Cur + Numer / Denum, 0, Cap);
	}
	else // CEIL
	{
		Cur = FMath::Clamp(Cur + (Numer + Denum - 1) / Denum, 0, Cap);
	}
	Pressures.CurrentValues.Add(EAnjiaoPressureId::VIGOR, Cur);
	Pressures.RegenAccumulators.Add(EAnjiaoPressureId::VIGOR, Acc);
}

void UAnjiaoCharacterComponent::SettlePeriodicRule(FName RowId, int64 SimSeconds)
{
	const FAnjiaoPressureCfgRow* Row = Cfg.FindRow(RowId);
	if (Row == nullptr || Row->Kind != EAnjiaoCfgKind::PERIOD)
	{
		return; // 缺行由启动断言负责；此处防御
	}
	const int64 Period = Row->Numer; // PERIOD 载体（Denum=1，设计点①）
	if (Period <= 0)
	{
		return;
	}
	int64* NextDue = Pressures.PeriodNextDueSimSeconds.Find(RowId);
	if (NextDue == nullptr)
	{
		Pressures.PeriodNextDueSimSeconds.Add(RowId, SimSeconds + Period);
		return;
	}
	if (SimSeconds < *NextDue)
	{
		return;
	}
	// n = floor((now − nextdue)/Period) + 1（批量补算，ADR-S-0009 D-1；边界分段后通常 n=1）。
	const int64 N = (SimSeconds - *NextDue) / Period + 1;

	if (RowId == PeriodVigorRegen)
	{
		const EAnjiaoPressureBand Prev = BandOf(EAnjiaoPressureId::VIGOR, Pressures.CurrentValues[EAnjiaoPressureId::VIGOR]);
		for (int64 i = 0; i < N; ++i)
		{
			ApplyVigorRegenTick();
		}
		MaybeEmitBandChange(EAnjiaoPressureId::VIGOR, Prev);
	}
	else if (RowId == PeriodHungerHp)
	{
		// 饥饿归零档：只转投 API-CHT-DAMAGE（本机不扣 HP，INV-02）；类型 INTERNAL_FAILURE（OPEN-0228 ✅）。
		if (BandOf(EAnjiaoPressureId::HUNGER, Pressures.CurrentValues[EAnjiaoPressureId::HUNGER]) == EAnjiaoPressureBand::HUNGER_EMPTY)
		{
			const int32 Amt = CfgScalar(CapHungerHpAmt);
			// ⛔ C5 API-CHT-DAMAGE：未绑定则只出位不扣血（C4 接缝，GWT-CHT-09 在 C5 侧）。
			if (DamageSink.IsSet())
			{
				DamageSink(Amt * static_cast<int32>(N));
			}
		}
	}
	else if (RowId == PeriodSanityDark)
	{
		// 黑暗扣理智：环境池 SUSTAINED 项照常重算并扣（条件由 MOD-ECO 经 010 投递，本机不判环境）。
		for (int64 i = 0; i < N; ++i)
		{
			ApplySanityChange(ComputeSanityNet());
		}
	}
	// PRS-PERIOD-HUNGER-METABOLISM 的均摊扣值由 API-CHR-DAILY 在日锚点一日一次结算（避免 I-9 双算），此处不另扣。

	*NextDue += N * Period;
}

void UAnjiaoCharacterComponent::AdvancePressuresTo(int64 SimSeconds)
{
	if (!Cfg.bReady)
	{
		return; // 配置未就绪（启动断言已报号）；防御
	}
	// 固定顺序（确定性，ARC-TICK D-4）：体力恢复 → 归零扣血 → 黑暗扣理智。
	SettlePeriodicRule(PeriodVigorRegen, SimSeconds);
	SettlePeriodicRule(PeriodHungerHp, SimSeconds);
	SettlePeriodicRule(PeriodSanityDark, SimSeconds);
}

int64 UAnjiaoCharacterComponent::GetNextPressureDue() const
{
	int64 Earliest = MAX_int64;
	for (const TPair<FName, int64>& Pair : Pressures.PeriodNextDueSimSeconds)
	{
		Earliest = FMath::Min(Earliest, Pair.Value);
	}
	return Earliest;
}

void UAnjiaoCharacterComponent::BeginBandTransaction()
{
	bInBandTransaction = true;
	TransactionFirstBands.Reset();
	for (EAnjiaoPressureId P : { EAnjiaoPressureId::HUNGER, EAnjiaoPressureId::VIGOR, EAnjiaoPressureId::SANITY })
	{
		if (Pressures.CurrentValues.Contains(P))
		{
			TransactionFirstBands.Add(P, BandOf(P, Pressures.CurrentValues[P]));
		}
	}
}

void UAnjiaoCharacterComponent::FlushBandEvents(int64 AtSimSeconds)
{
	if (!bInBandTransaction)
	{
		return;
	}
	// 首末档比较：跨多档只发最终沿一次（41 禁区② / 32 §3 纪律③，设计点③）。
	for (EAnjiaoPressureId P : { EAnjiaoPressureId::HUNGER, EAnjiaoPressureId::VIGOR, EAnjiaoPressureId::SANITY })
	{
		const EAnjiaoPressureBand* First = TransactionFirstBands.Find(P);
		if (First == nullptr || !Pressures.CurrentValues.Contains(P))
		{
			continue;
		}
		const EAnjiaoPressureBand Last = BandOf(P, Pressures.CurrentValues[P]);
		if (Last != *First)
		{
			FAnjiaoPressureBandChangedEvent Evt;
			Evt.Pressure = P;
			Evt.PrevBand = *First;
			Evt.NewBand = Last;
			Evt.AtSimSeconds = AtSimSeconds;
			BandChangedSubscribers.Broadcast(Evt);
		}
	}
	bInBandTransaction = false;
	TransactionFirstBands.Reset();
}

// ============================================================ C9 体力恢复修正贡献项（API-FOOD-015/010）

void UAnjiaoCharacterComponent::InjectVigorRegenModifier(int32 RatioPermille, FName SourceId, int64 ExpireSimSeconds)
{
	// 同 SourceId 幂等替换（缺粮档沿重注入/撑胀覆盖）；取整口径归本组件（OPEN-0223）。
	checkf(!SourceId.IsNone(), TEXT("[Anjiao] InjectVigorRegenModifier: SourceId required."));
	if (SourceId.IsNone()) { return; }
	VigorRegenModifiers.RemoveAll([&SourceId](const FVigorRegenModifier& M) { return M.SourceId == SourceId; });
	FVigorRegenModifier Modifier;
	Modifier.RatioPermille = RatioPermille;
	Modifier.SourceId = SourceId;
	Modifier.ExpireSimSeconds = ExpireSimSeconds;
	VigorRegenModifiers.Add(Modifier);
}

void UAnjiaoCharacterComponent::RevokeVigorRegenModifier(FName SourceId)
{
	// 幂等撤销（不存在返回不报错）。
	VigorRegenModifiers.RemoveAll([&SourceId](const FVigorRegenModifier& M) { return M.SourceId == SourceId; });
}

// ============================================================ C10 HP 上限调整贡献项（失温态，OPEN-0229）

void UAnjiaoCharacterComponent::InjectMaxHpModifier(int32 Delta, FName SourceId, int64 ExpireSimSeconds)
{
	// 同 SourceId 幂等替换；Delta=0 撤销（失温解除）。不自动截断当前 HP（OPEN-0227）。
	checkf(!SourceId.IsNone(), TEXT("[Anjiao] InjectMaxHpModifier: SourceId required."));
	if (SourceId.IsNone()) { return; }
	MaxHpModifiers.RemoveAll([&SourceId](const FMaxHpModifier& M) { return M.SourceId == SourceId; });
	if (Delta == 0) { return; }
	FMaxHpModifier Modifier;
	Modifier.Delta = Delta;
	Modifier.SourceId = SourceId;
	Modifier.ExpireSimSeconds = ExpireSimSeconds;
	MaxHpModifiers.Add(Modifier);
}

void UAnjiaoCharacterComponent::RevokeMaxHpModifier(FName SourceId)
{
	MaxHpModifiers.RemoveAll([&SourceId](const FMaxHpModifier& M) { return M.SourceId == SourceId; });
}

int32 UAnjiaoCharacterComponent::GetMaxHpModifierTotal() const
{
	// 派生读数：调整量求和（失温态 −20；到期项由调用方按 now 清理）。
	int32 Total = 0;
	for (const FMaxHpModifier& M : MaxHpModifiers)
	{
		Total += M.Delta;
	}
	return Total;
}

int32 UAnjiaoCharacterComponent::GetMaxHpModifierTotalAt(int64 NowSimSeconds) const
{
	// 按当前时刻清理到期项后求和（常驻项 Expire<0 不清；MaxHp 解析器消费）。
	int32 Total = 0;
	for (const FMaxHpModifier& M : MaxHpModifiers)
	{
		if (M.ExpireSimSeconds >= 0 && NowSimSeconds >= M.ExpireSimSeconds)
		{
			continue;
		}
		Total += M.Delta;
	}
	return Total;
}

// ============================================================ C12 体力恢复写入口（SEQ-REST S3/L4）

int32 UAnjiaoCharacterComponent::ApplyVigorRegen(int32 Delta, FName CauseId)
{
	checkf(Delta > 0, TEXT("ApplyVigorRegen: Delta 须 >0（got %d；扣减走 SpendVigor）"), Delta);
	checkf(!CauseId.IsNone(), TEXT("ApplyVigorRegen: CauseId 必填"));
	const EAnjiaoPressureBand Prev = BandOf(EAnjiaoPressureId::VIGOR, Pressures.CurrentValues[EAnjiaoPressureId::VIGOR]);
	const int32 Cap = PressureCapOf(EAnjiaoPressureId::VIGOR);
	int32 Cur = Pressures.CurrentValues[EAnjiaoPressureId::VIGOR] + Delta;
	Cur = FMath::Clamp(Cur, 0, Cap); // 值域钳制（与 SpendVigor 对称）
	Pressures.CurrentValues.Add(EAnjiaoPressureId::VIGOR, Cur);
	MaybeEmitBandChange(EAnjiaoPressureId::VIGOR, Prev);
	return Cur;
}

// ============================================================ C12 长休睡眠期代谢减半窗口（SEQ-REST L3）

void UAnjiaoCharacterComponent::SetLongRestMetabolismWindow(int64 StartSimSeconds, int64 EndSimSeconds, int32 MultPermille)
{
	LongRestWindowStart = StartSimSeconds;
	LongRestWindowEnd = EndSimSeconds;
	LongRestMultPermille = MultPermille;
}

void UAnjiaoCharacterComponent::ClearLongRestMetabolismWindow()
{
	LongRestWindowStart = -1;
	LongRestWindowEnd = -1;
	LongRestMultPermille = 1000;
}

// ============================================================ C12 SEQ-REST 休息入口（50-SEQ/57 唯一权威步序）

FAnjiaoRestOutcome UAnjiaoCharacterComponent::RequestRest(EAnjiaoRestKind RestKind, bool bSpendHitDie)
{
	FAnjiaoRestOutcome Out;
	Out.RestKind = RestKind;

	// ---- S1/L1 前置校验（战斗态/设施；准入失败零副作用，不静默降级，GWT-REST-05） ----
	checkf(CombatReadoutFn.IsSet(), TEXT("SEQ-REST: 战斗态读数接缝未绑定（API-INP-005，装配根 D-7）"));
	if (CombatReadoutFn.IsSet() && CombatReadoutFn())
	{
		Out.BlockReasonRowId = FName(TEXT("REST-BLOCK-COMBAT"));
		return Out; // 战斗态 ⇒ 拒绝（不快进、不恢复、不发沿）
	}
	if (RestKind == EAnjiaoRestKind::LONG)
	{
		// 长休设施条件（帐篷/睡袋，↑ 需/13-combat 2.3.8 / ADR-0030 D-2）；未绑定接缝 ⇒ 保守视为无设施。
		const bool bHasFacility = RestFacilityCheckFn.IsSet() && RestFacilityCheckFn();
		if (!bHasFacility)
		{
			Out.BlockReasonRowId = FName(TEXT("REST-BLOCK-NO-FACILITY"));
			return Out; // 无设施 ⇒ 拒绝（不降级为短休）
		}
	}

	// ---- S2/L2 快进（API-WRL-008；恢复依赖实际到达时刻，先快进后恢复） ----
	checkf(FastForwardFn.IsSet(), TEXT("SEQ-REST: 快进接缝未绑定（API-WRL-008，装配根 D-7）"));
	const int64 Start = CurrentSimSeconds();
	int64 Target = Start;
	if (RestKind == EAnjiaoRestKind::SHORT)
	{
		Target = Start + CfgScalar(AnjiaoPressureCfgIds::RestShortDuration);
	}
	else
	{
		checkf(LongRestTargetFn.IsSet(), TEXT("SEQ-REST: 长休目标时刻接缝未绑定（API-WRL-006/007，装配根 D-7）"));
		Target = LongRestTargetFn.IsSet() ? LongRestTargetFn(Start) : Start;
	}

	// L3 睡眠期代谢减半：快进前置窗口，使补算内的日锚点按倍率计账（与逐帧等价，GWT-REST-03/04）。
	if (RestKind == EAnjiaoRestKind::LONG)
	{
		int32 MultPermille = 1000;
		if (MetabolismResolver.IsSet())
		{
			MultPermille = MetabolismResolver().LongRestMultPermille;
		}
		else
		{
			const FAnjiaoPressureCfgRow* MultRow = Cfg.FindRow(AnjiaoPressureCfgIds::MultLongRestMetabolism);
			if (MultRow != nullptr && MultRow->Denum > 0)
			{
				MultPermille = MultRow->Numer * 1000 / MultRow->Denum;
			}
		}
		SetLongRestMetabolismWindow(Start, Target, MultPermille);
	}

	const int64 Arrived = FastForwardFn.IsSet() ? FastForwardFn(Target) : Start;
	Out.ArrivedSimSeconds = Arrived;

	// ---- S3/L4 恢复（体力/HP/理智；量与比例 ↑ 配置行，本链零自算） ----
	if (RestKind == EAnjiaoRestKind::SHORT)
	{
		// S3 半量体力恢复（比例读 MULT 行）。
		const FAnjiaoPressureCfgRow* RatioRow = Cfg.FindRow(AnjiaoPressureCfgIds::RestShortVigorRatio);
		checkf(RatioRow != nullptr && RatioRow->Denum > 0,
			TEXT("SEQ-REST OPEN-0008: 缺短休体力恢复比例行 PRS-MULT-REST-SHORT-VIGOR（禁猜值）"));
		if (RatioRow != nullptr && RatioRow->Denum > 0)
		{
			const int32 Cap = PressureCapOf(EAnjiaoPressureId::VIGOR);
			const int32 Regen = static_cast<int32>(static_cast<int64>(Cap) * RatioRow->Numer / RatioRow->Denum);
			if (Regen > 0)
			{
				ApplyVigorRegen(Regen, FName(TEXT("REST-SHORT-VIGOR")));
			}
		}
		// S4 可选生命骰回 HP（每次一颗，玩家决定；剩余不足拒绝零副作用，API-CHR-016）。
		if (bSpendHitDie)
		{
			Out.HitDie = SpendHitDie();
		}
	}
	else
	{
		// L4 HP 恢复（MaxHp×比例，治疗侧 API-CHT-005，INV-02）+ 理智恢复（受日增封顶 INV-05）+ 体力全恢复。
		if (MaxHpReadoutFn.IsSet() && HealSink.IsSet())
		{
			// 载体分档（内容导入批；↑ 需/13-combat 2.3.8：地铺 50/简易床 65/木床+床垫 75、帐篷 65、睡袋 50[初值]）：
			// 载体行 ID 经接缝取（最优载体），查 PRS-MULT-REST-LONG-HP-<载体行ID> 档行；
			// 无载体/无档行 ⇒ 回落基础行下限（不猜值；基础行缺失仍断言报 OPEN-0008）。
			const FAnjiaoPressureCfgRow* HpRatioRow = nullptr;
			if (LongRestCarrierFn.IsSet())
			{
				const FName CarrierRowId = LongRestCarrierFn();
				if (!CarrierRowId.IsNone())
				{
					const FName TierRowId = FName(*(AnjiaoPressureCfgIds::RestLongHpRatio.ToString()
						+ TEXT("-") + CarrierRowId.ToString()));
					const FAnjiaoPressureCfgRow* TierRow = Cfg.FindRow(TierRowId);
					if (TierRow != nullptr && TierRow->Denum > 0)
					{
						HpRatioRow = TierRow;
					}
				}
			}
			if (HpRatioRow == nullptr)
			{
				HpRatioRow = Cfg.FindRow(AnjiaoPressureCfgIds::RestLongHpRatio);
			}
			checkf(HpRatioRow != nullptr && HpRatioRow->Denum > 0,
				TEXT("SEQ-REST OPEN-0008: 缺长休 HP 恢复比例行 PRS-MULT-REST-LONG-HP（禁猜值）"));
			if (HpRatioRow != nullptr && HpRatioRow->Denum > 0)
			{
				const int32 MaxHp = MaxHpReadoutFn();
				const int32 HpRegen = static_cast<int32>(static_cast<int64>(MaxHp) * HpRatioRow->Numer / HpRatioRow->Denum);
				if (HpRegen > 0)
				{
					HealSink(HpRegen);
				}
			}
		}
		const int32 SanityAmount = CfgScalar(AnjiaoPressureCfgIds::RestLongSanityAmount);
		if (SanityAmount > 0)
		{
			ApplySanityChange(SanityAmount); // 受日增封顶（INV-05），钳在域内
		}
		const int32 VigorCap = PressureCapOf(EAnjiaoPressureId::VIGOR);
		const int32 VigorCur = Pressures.CurrentValues[EAnjiaoPressureId::VIGOR];
		if (VigorCap > VigorCur)
		{
			ApplyVigorRegen(VigorCap - VigorCur, FName(TEXT("REST-LONG-VIGOR")));
		}
		// L5 生命骰全回满（HitDiceSpent=0，幂等）。
		ResetHitDice();
	}

	// ---- S5/L6 能力次数清零（API-CLS-011 直调；幂等） ----
	checkf(ResetFeatureUsesFn.IsSet(), TEXT("SEQ-REST: 能力次数清零接缝未绑定（API-CLS-011，装配根 D-7）"));
	if (ResetFeatureUsesFn.IsSet())
	{
		ResetFeatureUsesFn(RestKind);
	}

	// ---- L7 长休批量环位回满（API-MGC-005 直调，绕阈值；增益/专注清空沿用 MGC 对 EVT-CHR-002 的订阅，不在此直调） ----
	if (RestKind == EAnjiaoRestKind::LONG)
	{
		checkf(LongRestSlotRecoveryFn.IsSet(), TEXT("SEQ-REST: 长休批量环位接缝未绑定（API-MGC-005，装配根 D-7）"));
		if (LongRestSlotRecoveryFn.IsSet())
		{
			LongRestSlotRecoveryFn();
		}
	}

	// ---- S6/L8 发 EVT-CHR-002 恰一次（增益/专注清空的唯一触发；MGC 既有订阅消费） ----
	FAnjiaoRestSettledEvent RestEvent;
	RestEvent.RestKind = RestKind;
	RestEvent.ArrivedSimSeconds = Arrived;
	RestSettledSubscribers.Broadcast(RestEvent);

	// ---- S6/L9 存档请求（链内零 Flush，写盘在链尾帧边界） ----
	if (RestSaveRequestFn.IsSet())
	{
		RestSaveRequestFn(RestKind, Arrived);
	}

	// 长休代谢窗口在结算后清除（读档后无活跃长休；下一轮休息重新置窗口）。
	if (RestKind == EAnjiaoRestKind::LONG)
	{
		ClearLongRestMetabolismWindow();
	}

	Out.bSettled = true;
	return Out;
}

// ============================================================ C12 成长加点消费（EVT-UI-008 → API-CHR-003）

bool UAnjiaoCharacterComponent::ConsumeDistributablePoint(EAnjiaoAbility Attr, int32 NewScore)
{
	// 当前基础值（未初始化即数据错误）；增量 = 新值 − 当前值（须 >0，加点只升不降）。
	const int32* CurBase = Attributes.BaseScores.Find(Attr);
	checkf(CurBase != nullptr, TEXT("ConsumeDistributablePoint: 属性 %d 未初始化"), static_cast<int32>(Attr));
	if (CurBase == nullptr) { return false; } // 捕获态守卫
	const int32 Delta = NewScore - *CurBase;
	if (Delta <= 0)
	{
		return false; // 增量≤0 ⇒ 拒绝（加点只升；降值不是成长分配）
	}
	if (Attributes.DistributablePoints < Delta)
	{
		return false; // 余额不足 ⇒ 拒绝 + 零写入（不静默钳值，GWT-CREATE-03 同口径）
	}
	// 写基础值（API-CHR-003 唯一写入口）+ 消费余额（同一原子写，writer MOD-CHR）。
	SetBaseAbilityScore(Attr, NewScore, FName(TEXT("CLS-ALLOCATE")));
	Attributes.DistributablePoints -= Delta;
	return true;
}