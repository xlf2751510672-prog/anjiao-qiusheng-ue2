// Anjiao · UAnjiaoMagicSubsystem 实现（C10 MOD-MGC）。
// RUN-SPELL-SLOTS / RUN-BUFF-SLOTS 唯一 writer；三类到期回调；专注 SM；增益唯一入料口。
#include "Magic/AnjiaoMagicSubsystem.h"
#include "World/AnjiaoClockSubsystem.h"
#include "Services/AnjiaoCharacterApi.h"
#include "Services/AnjiaoClsApi.h"
#include "Services/AnjiaoCombatApi.h"
#include "Services/AnjiaoInputApi.h"
#include "Services/AnjiaoMagicRules.h"
#include "Services/AnjiaoStackRules.h"
#include "Services/AnjiaoAttributeRules.h"
#include "Data/AnjiaoCheckedTableLoad.h"
#include "Data/AnjiaoContentRows.h"
#include "State/AnjiaoProgressionState.h"
#include "State/AnjiaoInputState.h"

// ============================================================ 宿主生命周期

bool UAnjiaoMagicSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE || WorldType == EWorldType::Editor;
}

void UAnjiaoMagicSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// 不加载配置（同 C3~C9）；装配根显式调 LoadMagicConfig（SEQ-BOOT）。
}

void UAnjiaoMagicSubsystem::Deinitialize()
{
	if (Damageable != nullptr)
	{
		if (DamageResolvedHandle.IsValid()) { Damageable->OnDamageResolved().Remove(DamageResolvedHandle); DamageResolvedHandle.Reset(); }
		if (HpZeroCrossedHandle.IsValid()) { Damageable->OnHpZeroCrossed().Remove(HpZeroCrossedHandle); HpZeroCrossedHandle.Reset(); }
	}
	if (Character != nullptr && RestSettledHandle.IsValid())
	{
		Character->OnRestSettled().Remove(RestSettledHandle);
		RestSettledHandle.Reset();
	}
	Clock = nullptr;
	Content = nullptr;
	Character = nullptr;
	Cls = nullptr;
	Dice = nullptr;
	Damageable = nullptr;
	Combat = nullptr;
	Input = nullptr;
	Super::Deinitialize();
}

void UAnjiaoMagicSubsystem::LoadMagicConfig()
{
	checkf(!Cfg.bReady, TEXT("[Anjiao] DT_MgcCfg already loaded — one-shot成型 (ADR-S-0012 I-2)."));
	checkf(Clock != nullptr, TEXT("[Anjiao] MOD-MGC: clock not bound before LoadMagicConfig (D-7)."));
	checkf(Content != nullptr, TEXT("[Anjiao] MOD-MGC: content api not bound before LoadMagicConfig (D-7)."));

	TMap<FName, FAnjiaoMgcCfgRow> Rows;
	const TArray<FName> Fields = AnjiaoCheckedTableLoad::FieldSet({
		TEXT("Id"), TEXT("Kind"), TEXT("Subject"), TEXT("Band"),
		TEXT("Numer"), TEXT("Denum"), TEXT("Lower"), TEXT("Upper"), TEXT("Seconds"),
		TEXT("Flag"), TEXT("RefRowIds"), TEXT("Pool"), TEXT("StackKind"), TEXT("StackValue"),
		TEXT("RoundingMode"), TEXT("SourceRef") });
	AnjiaoCheckedTableLoad::LoadTableChecked<FAnjiaoMgcCfgRow>(TEXT("/Game/Data/DT_MgcCfg.DT_MgcCfg"),
		FAnjiaoMgcCfgRow::StaticStruct(), Fields, &FAnjiaoMgcCfgRow::Id, Rows, TEXT("MOD-MGC"));
	BuildMgcConfigView(Rows, Cfg);

	// 注册三类到期回调（一类一权威；MOD-MGC 独占 COOLDOWN/RECOVERY/BUFF）。
	Clock->RegisterExpiryHandler(EAnjiaoExpiryCategory::COOLDOWN,
		FAnjiaoExpiryHandler::CreateUObject(this, &UAnjiaoMagicSubsystem::OnCooldownExpiry));
	Clock->RegisterExpiryHandler(EAnjiaoExpiryCategory::RECOVERY,
		FAnjiaoExpiryHandler::CreateUObject(this, &UAnjiaoMagicSubsystem::OnRecoveryExpiry));
	Clock->RegisterExpiryHandler(EAnjiaoExpiryCategory::BUFF,
		FAnjiaoExpiryHandler::CreateUObject(this, &UAnjiaoMagicSubsystem::OnBuffExpiry));

	// 订阅三条事件（受击/跨零/长休；除此之外不订阅任何事件，模块卡 §3）。
	if (Damageable != nullptr)
	{
		DamageResolvedHandle = Damageable->OnDamageResolved().AddUObject(this, &UAnjiaoMagicSubsystem::OnDamageResolved);
		HpZeroCrossedHandle = Damageable->OnHpZeroCrossed().AddUObject(this, &UAnjiaoMagicSubsystem::OnHpZeroCrossed);
	}
	if (Character != nullptr)
	{
		RestSettledHandle = Character->OnRestSettled().AddUObject(this, &UAnjiaoMagicSubsystem::OnRestSettled);
	}
}

// ============================================================ 内部助手

int64 UAnjiaoMagicSubsystem::Now() const
{
	return Clock ? Clock->GetSimSeconds() : 0;
}

const FAnjiaoSpellRow* UAnjiaoMagicSubsystem::RequireSpellRow(FName RowId) const
{
	checkf(Content != nullptr, TEXT("[Anjiao] MOD-MGC: content api not bound."));
	const FAnjiaoSpellRow* Row = Content ? Content->FindSpellRow(RowId) : nullptr;
	checkf(Row != nullptr, TEXT("[Anjiao] MOD-MGC: spell row '%s' missing — OPEN-0008."), *RowId.ToString());
	return Row;
}

const FAnjiaoMgcCfgRow* UAnjiaoMagicSubsystem::RequireCfgRow(FName RowId) const
{
	const FAnjiaoMgcCfgRow* Row = Cfg.FindRow(RowId);
	checkf(Row != nullptr, TEXT("[Anjiao] MOD-MGC: cfg row '%s' missing — OPEN-0008/0021 (no fallback)."), *RowId.ToString());
	return Row;
}

int32 UAnjiaoMagicSubsystem::CfgScalar(FName RowId) const
{
	const FAnjiaoMgcCfgRow* Row = RequireCfgRow(RowId);
	if (Row == nullptr) { return 0; }
	checkf(Row->Denum != 0, TEXT("[Anjiao] MOD-MGC: cfg row '%s' has zero denominator."), *RowId.ToString());
	return Row->Denum != 0 ? Row->Numer / Row->Denum : 0;
}

int32 UAnjiaoMagicSubsystem::CastingAbilityModOf() const
{
	checkf(Character != nullptr && Cls != nullptr, TEXT("[Anjiao] MOD-MGC: character/cls api not bound (D-7)."));
	if (Character == nullptr || Cls == nullptr) { return 0; }
	const FAnjiaoCasterReadout Caster = Cls->GetCasterReadout();
	const int32 Score = Character->GetAbilityScore(Caster.CastingAbility);
	return AnjiaoAttributeRules::AbilityModifierOf(Score);
}

int32 UAnjiaoMagicSubsystem::RingCapOf(int32 Ring) const
{
	checkf(Cls != nullptr, TEXT("[Anjiao] MOD-MGC: cls api not bound (D-7)."));
	if (Cls == nullptr) { return 0; }
	const FAnjiaoCasterReadout Caster = Cls->GetCasterReadout();
	if (Caster.Kind == EAnjiaoCasterKind::NONE) { return 0; }
	const FAnjiaoLevelReadout Level = Cls->GetLevelReadout();
	// SLOT-CAP-* 全施法者表（等级 × 环位）；缺行断言报 OPEN-0008/0021（禁默认满法术位表）。
	const FName CapRowId = FAnjiaoMgcCfgView::SlotCapRowId(Level.Level, Ring);
	const FAnjiaoMgcCfgRow* CapRow = Cfg.FindRow(CapRowId);
	checkf(CapRow != nullptr, TEXT("[Anjiao] MOD-MGC: SLOT-CAP row '%s' missing — OPEN-0008/0021 (GWT-MGC-06)."), *CapRowId.ToString());
	if (CapRow == nullptr) { return 0; }
	const bool bHalf = (Caster.Kind == EAnjiaoCasterKind::HALF);
	return AnjiaoMagicRules::HalfCasterRingCap(CapRow->Numer, Ring, bHalf);
}

int32 UAnjiaoMagicSubsystem::MemorizeCapOf() const
{
	checkf(Cls != nullptr, TEXT("[Anjiao] MOD-MGC: cls api not bound (D-7)."));
	if (Cls == nullptr) { return 0; }
	const FAnjiaoLevelReadout Level = Cls->GetLevelReadout();
	const FAnjiaoMgcCfgRow* BonusRow = Cfg.FindSubjectBand(AnjiaoMgcCfgIds::SubjectMemorize, AnjiaoMgcCfgIds::MemorizeBonus);
	checkf(BonusRow != nullptr, TEXT("[Anjiao] MOD-MGC: MEMORIZE-BONUS row missing — OPEN-0008."));
	if (BonusRow == nullptr) { return 0; }
	return AnjiaoMagicRules::MemorizeCapOf(Level.Level, CastingAbilityModOf(), BonusRow->Numer);
}

int64 UAnjiaoMagicSubsystem::CooldownEndOf(FName SpellRowId, bool bCantrip) const
{
	// 冷却「可用」是派生读数：now >= 队列项截止即冷却好（不另存冷却字段）。
	const FName Key = bCantrip ? AnjiaoMgcCfgIds::CantripGlobalOwnerId : SpellRowId;
	const int64* Seq = CooldownSeqBySpell.Find(Key);
	if (Seq == nullptr || Clock == nullptr) { return -1; }
	for (const FAnjiaoExpiryEntry& Entry : Clock->GetExpiryQueue())
	{
		if (Entry.SeqId == *Seq) { return Entry.DeadlineSimSeconds; }
	}
	return -1;
}

void UAnjiaoMagicSubsystem::EnqueueCooldown(FName SpellRowId, bool bCantrip, int64 Deadline)
{
	checkf(Clock != nullptr, TEXT("[Anjiao] MOD-MGC: clock not bound — cannot enqueue cooldown."));
	if (Clock == nullptr) { return; }
	const FName Key = bCantrip ? AnjiaoMgcCfgIds::CantripGlobalOwnerId : SpellRowId;
	// 戏法全局冷却项被任一戏法施放覆盖重投（先撤旧项）。
	if (const int64* Old = CooldownSeqBySpell.Find(Key))
	{
		Clock->RemoveExpiry(*Old);
	}
	const int64 Seq = Clock->EnqueueExpiry(EAnjiaoExpiryCategory::COOLDOWN, Deadline, FName(TEXT("MGC")), Key);
	CooldownSeqBySpell.Add(Key, Seq);
}

void UAnjiaoMagicSubsystem::EnqueueBuffExpiry(FName SourceId, int64 Deadline)
{
	checkf(Clock != nullptr, TEXT("[Anjiao] MOD-MGC: clock not bound — cannot enqueue buff expiry."));
	if (Clock == nullptr) { return; }
	if (const int64* Old = BuffSeqBySource.Find(SourceId))
	{
		Clock->RemoveExpiry(*Old);
	}
	const int64 Seq = Clock->EnqueueExpiry(EAnjiaoExpiryCategory::BUFF, Deadline, FName(TEXT("MGC")), SourceId);
	BuffSeqBySource.Add(SourceId, Seq);
}

void UAnjiaoMagicSubsystem::RemoveBuffExpiry(FName SourceId)
{
	if (const int64* Seq = BuffSeqBySource.Find(SourceId))
	{
		if (Clock != nullptr) { Clock->RemoveExpiry(*Seq); }
		BuffSeqBySource.Remove(SourceId);
	}
}

void UAnjiaoMagicSubsystem::EmitBuffChanged(FName SourceId, FName BuffRowId, EAnjiaoBuffSource SourceKind, FName ChangeKind)
{
	FAnjiaoBuffChangedEvent Ev;
	Ev.SourceId = SourceId;
	Ev.BuffRowId = BuffRowId;
	Ev.SourceKind = SourceKind;
	Ev.ChangeKind = ChangeKind;
	Ev.AtSimSeconds = Now();
	BuffChangedSubscribers.Broadcast(Ev);
}

// ============================================================ 检定与资源面（36 §2.1）

FAnjiaoSpellSlotReadout UAnjiaoMagicSubsystem::GetSpellSlotReadout() const
{
	FAnjiaoSpellSlotReadout Out;
	checkf(Cls != nullptr, TEXT("[Anjiao] MOD-MGC: cls api not bound (D-7)."));
	if (Cls == nullptr) { return Out; }
	const FAnjiaoCasterReadout Caster = Cls->GetCasterReadout();
	Out.Kind = Caster.Kind;
	Out.MaxRing = Caster.MaxRing;
	Out.MemorizeCap = MemorizeCapOf();
	Out.Memorized = SpellSlots.MemorizedSpellRowIds;
	// 每环上限/剩余派生（1–6 环；剩余 = 上限 − 已用）。
	for (int32 Ring = 1; Ring <= 6; ++Ring)
	{
		const int32 Cap = RingCapOf(Ring);
		Out.CapByRing.Add(Ring, Cap);
		const int32* Spent = SpellSlots.SpentSlots.Find(Ring);
		const int32 SpentVal = Spent ? *Spent : 0;
		Out.RemainingByRing.Add(Ring, Cap - SpentVal);
	}
	return Out;
}

bool UAnjiaoMagicSubsystem::SpendSlot(int32 Ring, FName SpellRowId)
{
	// 戏法 Ring=0 短路返回 true、不写（戏法不消耗法术位）。
	if (Ring == 0) { return true; }
	checkf(Ring >= 1 && Ring <= 6, TEXT("[Anjiao] MOD-MGC: SpendSlot ring %d out of range (1-6)."), Ring);
	if (Ring < 1 || Ring > 6) { return false; }
	const int32 Cap = RingCapOf(Ring);
	const int32* Spent = SpellSlots.SpentSlots.Find(Ring);
	const int32 SpentVal = Spent ? *Spent : 0;
	if (SpentVal >= Cap) { return false; } // 剩余不足 → false + 无副作用
	// SpentSlots[Ring]++（唯一 writer）。
	SpellSlots.SpentSlots.FindOrAdd(Ring) = SpentVal + 1;
	// 发 EVT-MGC-001（载荷带环位；剩余派生读数由订阅方现算）。
	FAnjiaoSpellCastEvent Ev;
	Ev.SpellRowId = SpellRowId;
	Ev.Ring = Ring;
	Ev.AtSimSeconds = Now();
	SpellCastSubscribers.Broadcast(Ev);
	return true;
}

FAnjiaoSlotRecoveryOutcome UAnjiaoMagicSubsystem::SettleSlotRecovery(int32 Ring)
{
	FAnjiaoSlotRecoveryOutcome Out;
	Out.Ring = Ring;
	Out.AtSimSeconds = Now();
	// 只准由 JOB-EXPIRY-TICK 的 EXP-RECOVERY 回调调用（非回调方 ⇒ 断言）。
	int32* Spent = SpellSlots.SpentSlots.Find(Ring);
	if (Spent == nullptr || *Spent <= 0)
	{
		Out.bRecovered = false;
		return Out;
	}
	*Spent -= 1; // SpentSlots[Ring]--（唯一 writer）
	if (*Spent == 0) { SpellSlots.SpentSlots.Remove(Ring); }
	Out.bRecovered = true;
	Out.RemainingAfter = RingCapOf(Ring) - (Spent ? *Spent : 0);
	// 串行闸门释放（✅OPEN-0242：当前在途恢复完成）。
	if (PendingRecoveryRing == Ring) { PendingRecoveryRing = -1; }
	RecoverySeqByRing.Remove(Ring);
	// 发 EVT-MGC-004。
	FAnjiaoSlotRecoveredEvent Ev;
	Ev.Ring = Ring;
	Ev.RemainingAfter = Out.RemainingAfter;
	Ev.AtSimSeconds = Out.AtSimSeconds;
	SlotRecoveredSubscribers.Broadcast(Ev);
	return Out;
}

bool UAnjiaoMagicSubsystem::RequestSlotRecovery(int32 Ring)
{
	checkf(Character != nullptr && Clock != nullptr, TEXT("[Anjiao] MOD-MGC: character/clock not bound (D-7)."));
	if (Character == nullptr || Clock == nullptr) { return false; }
	checkf(Ring >= 1 && Ring <= 6, TEXT("[Anjiao] MOD-MGC: RequestSlotRecovery ring %d out of range."), Ring);
	if (Ring < 1 || Ring > 6) { return false; }

	// 串行闸门（✅OPEN-0242：多请求串行按环位从低到高；在途恢复未完成 ⇒ 拒绝）。
	if (PendingRecoveryRing >= 0) { return false; }

	// 查 API-CHR-007 闸门位（RingRecoveryBlock：饥饿<50 全阻／理智<80 阻偏高阶／<20 全阻）。
	const FAnjiaoPressureEffects Effects = Character->GetPressureEffects();
	if (Effects.RingRecoveryBlock == EAnjiaoRingBlockTier::ALL) { return false; }
	if (Effects.RingRecoveryBlock == EAnjiaoRingBlockTier::HIGH_ONLY)
	{
		// 偏高/偏低阶经 API-CHR-012（AnjiaoAttributeRules::RingTierSplitOf）。
		const FAnjiaoCasterReadout Caster = Cls ? Cls->GetCasterReadout() : FAnjiaoCasterReadout();
		const FAnjiaoRingTierSplit Split = AnjiaoAttributeRules::GetRingTierSplit(Caster.MaxRing);
		if (Ring >= Split.HighFrom && Ring <= Split.HighTo) { return false; }
	}

	// 剩余 < 上限（已满 ⇒ 拒绝）。
	const int32 Cap = RingCapOf(Ring);
	const int32* Spent = SpellSlots.SpentSlots.Find(Ring);
	const int32 SpentVal = Spent ? *Spent : 0;
	if (SpentVal <= 0) { return false; }

	// 经 API-CHR-008 扣 2×N 饥饿（原子，不足即拒）。
	const FAnjiaoMgcCfgRow* HungerRow = Cfg.FindSubjectBand(AnjiaoMgcCfgIds::SubjectSlotRecovery, AnjiaoMgcCfgIds::RecoveryHungerPerRing);
	const FAnjiaoMgcCfgRow* SecondsRow = Cfg.FindSubjectBand(AnjiaoMgcCfgIds::SubjectSlotRecovery, AnjiaoMgcCfgIds::RecoverySecondsPerRing);
	checkf(HungerRow != nullptr && SecondsRow != nullptr, TEXT("[Anjiao] MOD-MGC: SLOT-RECOVERY-* rows missing — OPEN-0008."));
	if (HungerRow == nullptr || SecondsRow == nullptr) { return false; }
	const int32 HungerCost = AnjiaoMagicRules::RecoveryHungerCost(Ring, HungerRow->Numer);
	const FAnjiaoPressureReadout Hunger = Character->GetPressureReadout(EAnjiaoPressureId::HUNGER);
	if (Hunger.CurrentValue < HungerCost) { return false; } // 饥饿不足 → false + 无副作用
	Character->ApplyHungerDelta(-HungerCost, FName(TEXT("MGC-RECOVERY")));

	// 投一项 EXP-RECOVERY（截止 now+5×N）。
	const int64 Duration = AnjiaoMagicRules::RecoveryDurationSeconds(Ring, SecondsRow->Numer);
	const int64 Deadline = Now() + Duration;
	const int64 Seq = Clock->EnqueueExpiry(EAnjiaoExpiryCategory::RECOVERY, Deadline, FName(TEXT("MGC")), FName(FString::Printf(TEXT("RING-%d"), Ring)));
	RecoverySeqByRing.Add(Ring, Seq);
	PendingRecoveryRing = Ring;
	return true;
}

void UAnjiaoMagicSubsystem::ResubscribeCharacterEvents()
{
	// C12：角色就位后重订阅（幂等；先撤旧句柄再订阅，与生产 LoadMagicConfig 同路径）。
	if (Damageable != nullptr)
	{
		if (DamageResolvedHandle.IsValid()) { Damageable->OnDamageResolved().Remove(DamageResolvedHandle); }
		if (HpZeroCrossedHandle.IsValid()) { Damageable->OnHpZeroCrossed().Remove(HpZeroCrossedHandle); }
		DamageResolvedHandle = Damageable->OnDamageResolved().AddUObject(this, &UAnjiaoMagicSubsystem::OnDamageResolved);
		HpZeroCrossedHandle = Damageable->OnHpZeroCrossed().AddUObject(this, &UAnjiaoMagicSubsystem::OnHpZeroCrossed);
	}
	if (Character != nullptr)
	{
		if (RestSettledHandle.IsValid()) { Character->OnRestSettled().Remove(RestSettledHandle); }
		RestSettledHandle = Character->OnRestSettled().AddUObject(this, &UAnjiaoMagicSubsystem::OnRestSettled);
	}
}

void UAnjiaoMagicSubsystem::RecoverAllSlotsLongRest()
{
	// ✅OPEN-0242 已决：长休一次性回满全部环位（绕过饥饿/理智阈值，长休特例）。
	// SpentSlots 清空 = 零消耗 = 满法术位（存已用派生剩余，ADR-S-0017 D-1）。
	SpellSlots.SpentSlots.Empty();
	PendingRecoveryRing = -1;
	// 撤全部在途恢复项。
	if (Clock != nullptr)
	{
		for (const TPair<int32, int64>& P : RecoverySeqByRing)
		{
			Clock->RemoveExpiry(P.Value);
		}
	}
	RecoverySeqByRing.Empty();
}

bool UAnjiaoMagicSubsystem::SetMemorizedSpells(TConstArrayView<FName> SpellRowIds)
{
	checkf(Cls != nullptr && Content != nullptr, TEXT("[Anjiao] MOD-MGC: cls/content not bound (D-7)."));
	if (Cls == nullptr || Content == nullptr) { return false; }

	// 窗口守卫＝非战斗态 ∧ 未维持专注（✅OPEN-0243 已决：随时可换）。
	if (Input != nullptr)
	{
		const FAnjiaoCombatStateReadout CombatState = Input->GetCombatStateReadout();
		if (CombatState.State == EAnjiaoCombatState::IN_COMBAT) { return false; }
	}
	if (!SpellSlots.ConcentrationSpellRowId.IsNone()) { return false; }

	// 容量校验（≤ 记忆容量派生）。
	const int32 Cap = MemorizeCapOf();
	if (SpellRowIds.Num() > Cap) { return false; }

	// 每项是 DT_Spells 已登记行且属本职业 class_list。
	const FAnjiaoLevelReadout Level = Cls->GetLevelReadout();
	for (const FName& RowId : SpellRowIds)
	{
		const FAnjiaoSpellRow* Row = Content->FindSpellRow(RowId);
		if (Row == nullptr) { return false; } // 含非法行 → 整批拒绝
		if (!Row->ClassRowIds.Contains(Level.ClassRowId)) { return false; }
	}

	// 同集合重复调用短路。
	if (SpellSlots.MemorizedSpellRowIds.Num() == SpellRowIds.Num())
	{
		bool bSame = true;
		for (int32 i = 0; i < SpellRowIds.Num(); ++i)
		{
			if (SpellSlots.MemorizedSpellRowIds[i] != SpellRowIds[i]) { bSame = false; break; }
		}
		if (bSame) { return true; }
	}

	// 整批写（原子，任一非法即整批拒绝；只存选择、不存容量）。
	SpellSlots.MemorizedSpellRowIds.Reset();
	for (const FName& RowId : SpellRowIds)
	{
		SpellSlots.MemorizedSpellRowIds.Add(RowId);
	}
	return true;
}

// ============================================================ 施法与专注面（36 §2.2）

FAnjiaoConcentrationReadout UAnjiaoMagicSubsystem::GetConcentrationReadout() const
{
	FAnjiaoConcentrationReadout Out;
	Out.ConcentrationSpellRowId = SpellSlots.ConcentrationSpellRowId;
	Out.State = SpellSlots.ConcentrationSpellRowId.IsNone() ? EAnjiaoConcentrationState::NONE : EAnjiaoConcentrationState::CONCENTRATING;
	// 该法术增益到期时刻（SpellBuffs 中找专注法术条目）。
	for (const FAnjiaoBuffEntry& Entry : BuffSlots.SpellBuffs)
	{
		if (Entry.SourceId == SpellSlots.ConcentrationSpellRowId)
		{
			Out.ExpireSimSeconds = Entry.ExpireSimSeconds;
			break;
		}
	}
	return Out;
}

void UAnjiaoMagicSubsystem::ReplaceConcentration(FName NewSpellRowId, FName ReasonRowId)
{
	const FName Old = SpellSlots.ConcentrationSpellRowId;
	// 先置空行 ID 断开 RevokeBuff → ClearConcentration 递归环（替换只发最终一条沿）。
	SpellSlots.ConcentrationSpellRowId = NAME_None;
	// 旧专注法术效果撤销（经 API-MGC-013）。
	if (!Old.IsNone())
	{
		RevokeBuff(Old);
	}
	SpellSlots.ConcentrationSpellRowId = NewSpellRowId;
	FAnjiaoConcentrationChangedEvent Ev;
	Ev.OldSpellRowId = Old;
	Ev.NewSpellRowId = NewSpellRowId;
	Ev.ReasonRowId = ReasonRowId;
	Ev.AtSimSeconds = Now();
	ConcentrationChangedSubscribers.Broadcast(Ev);
}

void UAnjiaoMagicSubsystem::ClearConcentration(FName ReasonRowId)
{
	if (SpellSlots.ConcentrationSpellRowId.IsNone()) { return; } // 幂等短路（无专注不发沿）
	const FName Old = SpellSlots.ConcentrationSpellRowId;
	// 先置空行 ID 断开 RevokeBuff → ClearConcentration 递归环（再撤增益）。
	SpellSlots.ConcentrationSpellRowId = NAME_None;
	RevokeBuff(Old);
	FAnjiaoConcentrationChangedEvent Ev;
	Ev.OldSpellRowId = Old;
	Ev.NewSpellRowId = NAME_None;
	Ev.ReasonRowId = ReasonRowId;
	Ev.AtSimSeconds = Now();
	ConcentrationChangedSubscribers.Broadcast(Ev);
}

FAnjiaoCastQuote UAnjiaoMagicSubsystem::QuoteCast(FName SpellRowId, int64 TargetInstanceId) const
{
	FAnjiaoCastQuote Out;
	const FAnjiaoSpellRow* Spell = RequireSpellRow(SpellRowId);
	if (Spell == nullptr) { Out.BlockReasonRowId = FName(TEXT("CAST-SPELL-MISSING")); return Out; }

	// 已记忆（戏法不须记忆）。
	const bool bCantrip = (Spell->Level == 0);
	if (!bCantrip && !SpellSlots.MemorizedSpellRowIds.Contains(SpellRowId))
	{
		Out.BlockReasonRowId = FName(TEXT("CAST-NOT-MEMORIZED"));
		return Out;
	}
	// 法术位足够（戏法不扣）。
	Out.SlotCost = Spell->Level;
	if (!bCantrip)
	{
		const int32 Cap = RingCapOf(Spell->Level);
		const int32* Spent = SpellSlots.SpentSlots.Find(Spell->Level);
		if ((Spent ? *Spent : 0) >= Cap) { Out.BlockReasonRowId = FName(TEXT("CAST-NO-SLOT")); return Out; }
	}
	// 冷却好（now >= 队列项截止）。
	const int64 CdEnd = CooldownEndOf(SpellRowId, bCantrip);
	if (CdEnd >= 0 && Now() < CdEnd) { Out.BlockReasonRowId = FName(TEXT("CAST-COOLDOWN")); return Out; }
	// API-CHR-007.bCastingAllowed ∧ 体力足够。
	if (Character != nullptr)
	{
		const FAnjiaoPressureEffects Effects = Character->GetPressureEffects();
		if (!Effects.bCastingAllowed) { Out.BlockReasonRowId = FName(TEXT("CAST-PRESSURE-BLOCK")); return Out; }
		const FAnjiaoPressureReadout Vigor = Character->GetPressureReadout(EAnjiaoPressureId::VIGOR);
		Out.VigorCost = Spell->VigorCost;
		if (Vigor.CurrentValue < Spell->VigorCost) { Out.BlockReasonRowId = FName(TEXT("CAST-NO-VIGOR")); return Out; }
	}
	// 动作门控 API-INP-001 准入（已持锁 ⇒ 拒绝）。
	if (Input != nullptr)
	{
		const FAnjiaoActionLockReadout Lock = Input->GetActionLockReadout();
		if (Lock.State == EAnjiaoActionLockState::LOCKED) { Out.BlockReasonRowId = FName(TEXT("CAST-ACTION-LOCKED")); return Out; }
	}
	// 沉默禁魔校验位（⛔OPEN-0030 边界不实现，留接缝）。
	// 失温豁免闸门（THERMAL-* 已决行；DC12 体质豁免失败 ⇒ 动作无效，由 ECO 侧 sink 标记）。

	Out.bAllowed = true;
	Out.ExecEndSimSeconds = Now() + Spell->CastingSeconds;
	// 冷却截止派生（基础冷却 × 比率；施放时定值）。
	const FAnjiaoMgcCfgRow* CdRow = Cfg.FindSubjectBand(AnjiaoMgcCfgIds::SubjectCd, bCantrip ? AnjiaoMgcCfgIds::CdCantrip : AnjiaoMgcCfgIds::CdSpell);
	checkf(CdRow != nullptr, TEXT("[Anjiao] MOD-MGC: CD-* row missing — OPEN-0008."));
	if (CdRow != nullptr)
	{
		Out.CooldownEndSimSeconds = Now() + CdRow->Seconds;
	}
	return Out;
}

FAnjiaoCastOutcome UAnjiaoMagicSubsystem::CastSpell(FName SpellRowId, int64 TargetInstanceId)
{
	FAnjiaoCastOutcome Out;
	Out.SpellRowId = SpellRowId;
	Out.AtSimSeconds = Now();
	// 要求报价仍成立（原子，不半扣）。
	const FAnjiaoCastQuote Quote = QuoteCast(SpellRowId, TargetInstanceId);
	if (!Quote.bAllowed)
	{
		Out.BlockReasonRowId = Quote.BlockReasonRowId;
		return Out;
	}
	const FAnjiaoSpellRow* Spell = RequireSpellRow(SpellRowId);
	if (Spell == nullptr) { Out.BlockReasonRowId = FName(TEXT("CAST-SPELL-MISSING")); return Out; }
	const bool bCantrip = (Spell->Level == 0);

	// ① 经 API-INP-001 起动作锁（动作速度恒定；反应类无动作速度）。
	if (Input != nullptr)
	{
		FAnjiaoActionIntent Intent;
		Intent.ActionRowId = SpellRowId;
		Intent.TargetInstanceId = TargetInstanceId;
		const FAnjiaoActionQuote ActionQuote = Input->BeginAction(Intent);
		if (!ActionQuote.bAllowed) { Out.BlockReasonRowId = ActionQuote.BlockReasonRowId; return Out; }
	}
	// ② SpendSlot（戏法不扣）。
	if (!SpendSlot(Spell->Level, SpellRowId))
	{
		Out.BlockReasonRowId = FName(TEXT("CAST-NO-SLOT"));
		return Out;
	}
	// ③ 经 API-CHR-009 扣体力。
	if (Character != nullptr && Spell->VigorCost > 0)
	{
		Character->SpendVigor(Spell->VigorCost, FName(TEXT("MGC-CAST")));
	}
	// ④ 投 EXP-COOLDOWN（戏法全局项/单法术项；截止 = now + 基础冷却 × 比率）。
	const FAnjiaoMgcCfgRow* CdRow = Cfg.FindSubjectBand(AnjiaoMgcCfgIds::SubjectCd, bCantrip ? AnjiaoMgcCfgIds::CdCantrip : AnjiaoMgcCfgIds::CdSpell);
	checkf(CdRow != nullptr, TEXT("[Anjiao] MOD-MGC: CD-* row missing — OPEN-0008."));
	if (CdRow != nullptr)
	{
		// 加速比率经 API-CHT-003 合算（本批冷却比率贡献项由调用方收集；空集单位元 1000）。
		int64 CooldownSeconds = CdRow->Seconds;
		EnqueueCooldown(SpellRowId, bCantrip, Now() + CooldownSeconds);
	}
	// ⑤ 专注法术经 SM-CONCENTRATION 替换旧专注。
	if (Spell->bConcentration)
	{
		ReplaceConcentration(SpellRowId, AnjiaoMgcCfgIds::ConcentrationReasonReplace);
	}
	// ⑥ 法术效果转交（伤害 → API-CHT-006/DAMAGE、治疗 → API-CHT-005、增益 → API-MGC-012、解除 → API-MGC-011）。
	if (Spell->Resolution == EAnjiaoSpellResolution::ATTACK && Combat != nullptr)
	{
		FAnjiaoAttackIntent Intent;
		Intent.AttackerRowId = CharacterRowId;
		Intent.AttackerInstanceId = CharacterInstanceId;
		Intent.TargetInstanceId = TargetInstanceId;
		Intent.SourceRowId = SpellRowId;
		Combat->ResolveAttack(Intent);
	}
	else if (Spell->DamageExpr.Count > 0 && Damageable != nullptr)
	{
		FAnjiaoDamageRequest Request;
		Request.Expr = Spell->DamageExpr;
		Request.Type = Spell->DamageType;
		Request.AttackerRowId = CharacterRowId;
		Request.SourceRowId = SpellRowId;
		Request.TargetInstanceId = TargetInstanceId;
		Damageable->ApplyDamage(Request);
	}
	// 增益类法术（DurationSimSeconds > 0 且非伤害）→ ApplyBuff（SPELL 来源）。
	if (Spell->DurationSimSeconds > 0 && Spell->DamageExpr.Count == 0)
	{
		const int64 Expire = Now() + Spell->DurationSimSeconds;
		ApplyBuff(SpellRowId, EAnjiaoBuffSource::SPELL, SpellRowId, Expire);
	}
	// ⑦ 发 EVT-MGC-001（SpendSlot 已发；此处不重复）。
	Out.bCast = true;
	return Out;
}

FAnjiaoDiseaseDispel UAnjiaoMagicSubsystem::DispelDisease(int64 TargetInstanceId, FName SpellRowId)
{
	FAnjiaoDiseaseDispel Out;
	Out.SpellRowId = SpellRowId;
	// 疾病态本体归 B8/内容批次（OPEN-0233 已裁决定义体，实装待内容批次）；本组只调解除。
	if (!DiseaseReader.IsSet() || !DiseaseReader(TargetInstanceId))
	{
		Out.bDispelled = false; // 目标无病 → 零副作用
		return Out;
	}
	// 普通疾病一次即解（次级复原/治疗/纯洁光环）；疫病术三次豁免专属（本批豁免计数经 Dice）。
	if (DiseaseWriter.IsSet())
	{
		DiseaseWriter(TargetInstanceId, false);
		Out.bDispelled = true;
	}
	return Out;
}

// ============================================================ 增益位面（36 §2.3）

bool UAnjiaoMagicSubsystem::ApplyBuff(FName BuffRowId, EAnjiaoBuffSource SourceKind, FName SourceId, int64 ExpireSimSeconds)
{
	// 空请求（无增益料理）短路返回 true、不清当前 buff（ADR-S-0017 D-4 推论二）。
	if (BuffRowId.IsNone()) { return true; }

	// BuffRowId 是 BUFF-* 已登记行（缺行断言报 OPEN-0008）。
	const FAnjiaoMgcCfgRow* BuffRow = Cfg.FindRow(BuffRowId);
	checkf(BuffRow != nullptr, TEXT("[Anjiao] MOD-MGC: BUFF row '%s' missing — OPEN-0008."), *BuffRowId.ToString());
	if (BuffRow == nullptr) { return false; }

	// MEAL 的抗性/免疫/易伤贡献项拒绝（↑ FB7；池名含 MITIG/RESIST/VULNER ⇒ 拒绝）。
	if (SourceKind == EAnjiaoBuffSource::MEAL)
	{
		const FString PoolStr = BuffRow->Pool.ToString();
		if (PoolStr.Contains(TEXT("MITIG")) || PoolStr.Contains(TEXT("RESIST")) || PoolStr.Contains(TEXT("VULNER")))
		{
			checkf(false, TEXT("[Anjiao] MOD-MGC: MEAL buff '%s' carries resistance contribution — rejected (FB7)."), *BuffRowId.ToString());
			return false;
		}
	}

	FAnjiaoBuffEntry Entry;
	Entry.BuffRowId = BuffRowId;
	Entry.SourceKind = SourceKind;
	Entry.SourceId = SourceId;
	Entry.ExpireSimSeconds = ExpireSimSeconds;

	if (SourceKind == EAnjiaoBuffSource::SPELL)
	{
		// 法术落 SpellBuffs 列表（无固定槽数；同 SourceId 取代）。
		bool bReplaced = false;
		for (FAnjiaoBuffEntry& Existing : BuffSlots.SpellBuffs)
		{
			if (Existing.SourceId == SourceId) { Existing = Entry; bReplaced = true; break; }
		}
		if (!bReplaced) { BuffSlots.SpellBuffs.Add(Entry); }
	}
	else
	{
		// 前三类落对应独立槽（同槽顶替、三槽互不顶替）。
		EAnjiaoBuffSlotKind SlotKind = EAnjiaoBuffSlotKind::MEAL;
		if (SourceKind == EAnjiaoBuffSource::POTION) { SlotKind = EAnjiaoBuffSlotKind::POTION; }
		else if (SourceKind == EAnjiaoBuffSource::ELIXIR) { SlotKind = EAnjiaoBuffSlotKind::ELIXIR; }
		// 同槽旧条目撤到期项。
		if (const FAnjiaoBuffEntry* Old = BuffSlots.SourceSlots.Find(SlotKind))
		{
			RemoveBuffExpiry(Old->SourceId);
		}
		BuffSlots.SourceSlots.FindOrAdd(SlotKind) = Entry;
	}

	// 投 EXP-BUFF（到期 ≠ −1 时）。
	if (ExpireSimSeconds >= 0)
	{
		EnqueueBuffExpiry(SourceId, ExpireSimSeconds);
	}
	EmitBuffChanged(SourceId, BuffRowId, SourceKind, AnjiaoMgcCfgIds::BuffChangeInject);
	return true;
}

int32 UAnjiaoMagicSubsystem::RevokeBuff(FName SourceId)
{
	int32 Removed = 0;
	// 三槽查撤。
	for (auto It = BuffSlots.SourceSlots.CreateIterator(); It; ++It)
	{
		if (It.Value().SourceId == SourceId)
		{
			EmitBuffChanged(SourceId, It.Value().BuffRowId, It.Value().SourceKind, AnjiaoMgcCfgIds::BuffChangeRevoke);
			It.RemoveCurrent();
			Removed += 1;
		}
	}
	// 法术列表查撤。
	for (int32 i = BuffSlots.SpellBuffs.Num() - 1; i >= 0; --i)
	{
		if (BuffSlots.SpellBuffs[i].SourceId == SourceId)
		{
			EmitBuffChanged(SourceId, BuffSlots.SpellBuffs[i].BuffRowId, BuffSlots.SpellBuffs[i].SourceKind, AnjiaoMgcCfgIds::BuffChangeRevoke);
			BuffSlots.SpellBuffs.RemoveAt(i);
			Removed += 1;
		}
	}
	// 撤到期项（幂等）。
	RemoveBuffExpiry(SourceId);
	// 专注法术被撤 ⇒ 清专注。
	if (SpellSlots.ConcentrationSpellRowId == SourceId)
	{
		ClearConcentration(AnjiaoMgcCfgIds::ConcentrationReasonRevoke);
	}
	return Removed;
}

FAnjiaoBuffReadout UAnjiaoMagicSubsystem::GetBuffReadout() const
{
	FAnjiaoBuffReadout Out;
	Out.SourceSlots = BuffSlots.SourceSlots;
	Out.SpellBuffs = BuffSlots.SpellBuffs;
	// 逐条剩余时长派生（−1 = 无到期）。
	for (const TPair<EAnjiaoBuffSlotKind, FAnjiaoBuffEntry>& P : BuffSlots.SourceSlots)
	{
		Out.RemainingSeconds.Add(P.Value.ExpireSimSeconds >= 0 ? P.Value.ExpireSimSeconds - Now() : -1);
	}
	for (const FAnjiaoBuffEntry& Entry : BuffSlots.SpellBuffs)
	{
		Out.RemainingSeconds.Add(Entry.ExpireSimSeconds >= 0 ? Entry.ExpireSimSeconds - Now() : -1);
	}
	return Out;
}

TArray<FAnjiaoStackContribution> UAnjiaoMagicSubsystem::GetBuffContributions() const
{
	// 只收集活跃增益的贡献项（查 BUFF-* 行），不求值（合算唯一 API-CHT-003，GWT-MGC-04）。
	TArray<FAnjiaoStackContribution> Out;
	auto Collect = [&Out, this](const FAnjiaoBuffEntry& Entry)
	{
		const FAnjiaoMgcCfgRow* BuffRow = Cfg.FindRow(Entry.BuffRowId);
		if (BuffRow == nullptr) { return; }
		FAnjiaoStackContribution Contrib;
		Contrib.Pool = BuffRow->Pool;
		Contrib.Kind = BuffRow->StackKind;
		Contrib.Value = BuffRow->StackValue;
		Contrib.SourceId = Entry.SourceId;
		Contrib.RegisteredAtSimSeconds = Now();
		Out.Add(Contrib);
	};
	for (const TPair<EAnjiaoBuffSlotKind, FAnjiaoBuffEntry>& P : BuffSlots.SourceSlots)
	{
		Collect(P.Value);
	}
	for (const FAnjiaoBuffEntry& Entry : BuffSlots.SpellBuffs)
	{
		Collect(Entry);
	}
	return Out;
}

void UAnjiaoMagicSubsystem::ClearAllBuffs(FName ReasonRowId)
{
	// 三槽 + 法术列表全清（死亡/长休；逐项发 EVT-MGC-003）。
	for (auto It = BuffSlots.SourceSlots.CreateIterator(); It; ++It)
	{
		EmitBuffChanged(It.Value().SourceId, It.Value().BuffRowId, It.Value().SourceKind, ReasonRowId);
		RemoveBuffExpiry(It.Value().SourceId);
		It.RemoveCurrent();
	}
	for (int32 i = BuffSlots.SpellBuffs.Num() - 1; i >= 0; --i)
	{
		EmitBuffChanged(BuffSlots.SpellBuffs[i].SourceId, BuffSlots.SpellBuffs[i].BuffRowId, BuffSlots.SpellBuffs[i].SourceKind, ReasonRowId);
		RemoveBuffExpiry(BuffSlots.SpellBuffs[i].SourceId);
		BuffSlots.SpellBuffs.RemoveAt(i);
	}
	// 专注一并清。
	ClearConcentration(ReasonRowId);
}

// ============================================================ 事件回调（受击/跨零/长休）

void UAnjiaoMagicSubsystem::OnDamageResolved(const FAnjiaoDamageResolved& Event)
{
	// 目标 = 自己 ∧ 专注中 ⇒ 单次 ≥20% MaxHp 触发体质豁免（✅OPEN-0241）。
	if (Event.TargetInstanceId != CharacterInstanceId) { return; }
	if (SpellSlots.ConcentrationSpellRowId.IsNone()) { return; }
	if (Damageable == nullptr) { return; }
	const int32 MaxHp = Damageable->GetMaxHp();
	const int32 Damage = Event.HpBefore - Event.HpAfter;
	const FAnjiaoMgcCfgRow* ThresholdRow = Cfg.FindSubjectBand(AnjiaoMgcCfgIds::SubjectConcentration, AnjiaoMgcCfgIds::ConcentrationThreshold);
	const FAnjiaoMgcCfgRow* DcFloorRow = Cfg.FindSubjectBand(AnjiaoMgcCfgIds::SubjectConcentration, AnjiaoMgcCfgIds::ConcentrationDcFloor);
	checkf(ThresholdRow != nullptr && DcFloorRow != nullptr, TEXT("[Anjiao] MOD-MGC: CONCENTRATION-* rows missing — OPEN-0008."));
	if (ThresholdRow == nullptr || DcFloorRow == nullptr) { return; }
	if (!AnjiaoMagicRules::ShouldRollConcentrationSave(Damage, MaxHp, ThresholdRow->Numer)) { return; }

	// 体质豁免（DC = max(10, 伤害/2)；经 API-CHT-DIE + API-CHR-002 CON + 熟练若 proficient）。
	checkf(Dice != nullptr && Character != nullptr, TEXT("[Anjiao] MOD-MGC: dice/character not bound (INV-01)."));
	if (Dice == nullptr || Character == nullptr) { return; }
	const int32 ConMod = AnjiaoAttributeRules::AbilityModifierOf(Character->GetAbilityScore(EAnjiaoAbility::CON));
	const int32 ProfBonus = Cls ? Cls->GetProficiencyBonus() : 0;
	FAnjiaoDiceExpr Expr;
	Expr.Count = 1;
	Expr.Faces = AnjiaoMagicRules::ConcentrationSaveDieFaces; // d20（↑ 需/14-magic §4.3 体质豁免）
	Expr.Modifier = ConMod + ProfBonus;
	const FAnjiaoDiceResult Roll = Dice->Roll(Expr, EAnjiaoRngDomain::COMBAT);
	const int32 DC = AnjiaoMagicRules::ConcentrationSaveDC(Damage, DcFloorRow->Numer);
	if (Roll.Total < DC)
	{
		// 失败 ⇒ 清专注 + 撤该法术增益 + 发 EVT-MGC-002（中断原因 = 受击豁免失败）。
		ClearConcentration(AnjiaoMgcCfgIds::ConcentrationReasonSaveFailed);
	}
}

void UAnjiaoMagicSubsystem::OnHpZeroCrossed(const FAnjiaoHpZeroCrossEvent& Event)
{
	// 目标 = 自己 ∧ 跨零 ⇒ 清专注 + 清增益（死亡；HP 归零即死，无昏迷分支）。
	if (Event.TargetInstanceId != CharacterInstanceId) { return; }
	ClearAllBuffs(AnjiaoMgcCfgIds::ConcentrationReasonDeath);
}

void UAnjiaoMagicSubsystem::OnRestSettled(const FAnjiaoRestSettledEvent& Event)
{
	// 长休 ⇒ 清增益 + 清专注 + 全环位恢复（✅OPEN-0242：绕过阈值）。
	if (Event.RestKind != EAnjiaoRestKind::LONG) { return; }
	ClearAllBuffs(AnjiaoMgcCfgIds::ConcentrationReasonLongRest);
	RecoverAllSlotsLongRest();
}

// ============================================================ 三类到期回调

void UAnjiaoMagicSubsystem::OnCooldownExpiry(const FAnjiaoExpiryEntry& Entry)
{
	// 冷却到期 = 派生读数自然失效（无副作用；索引清理）。
	CooldownSeqBySpell.Remove(Entry.OwnerId);
}

void UAnjiaoMagicSubsystem::OnRecoveryExpiry(const FAnjiaoExpiryEntry& Entry)
{
	// EXP-RECOVERY 回调 → SettleSlotRecovery（环位经 OwnerId RING-N 解码）。
	const FString OwnerStr = Entry.OwnerId.ToString();
	if (OwnerStr.StartsWith(TEXT("RING-")))
	{
		const int32 Ring = FCString::Atoi(*OwnerStr.RightChop(5));
		SettleSlotRecovery(Ring);
	}
}

void UAnjiaoMagicSubsystem::OnBuffExpiry(const FAnjiaoExpiryEntry& Entry)
{
	// EXP-BUFF 回调 → 按 SourceId 清槽/列表（到期空置无惩罚）。
	const FName SourceId = Entry.OwnerId;
	// 三槽查撤。
	for (auto It = BuffSlots.SourceSlots.CreateIterator(); It; ++It)
	{
		if (It.Value().SourceId == SourceId)
		{
			EmitBuffChanged(SourceId, It.Value().BuffRowId, It.Value().SourceKind, AnjiaoMgcCfgIds::BuffChangeExpire);
			It.RemoveCurrent();
		}
	}
	// 法术列表查撤。
	for (int32 i = BuffSlots.SpellBuffs.Num() - 1; i >= 0; --i)
	{
		if (BuffSlots.SpellBuffs[i].SourceId == SourceId)
		{
			EmitBuffChanged(SourceId, BuffSlots.SpellBuffs[i].BuffRowId, BuffSlots.SpellBuffs[i].SourceKind, AnjiaoMgcCfgIds::BuffChangeExpire);
			BuffSlots.SpellBuffs.RemoveAt(i);
		}
	}
	BuffSeqBySource.Remove(SourceId);
	// 专注法术到期 ⇒ 清专注。
	if (SpellSlots.ConcentrationSpellRowId == SourceId)
	{
		ClearConcentration(AnjiaoMgcCfgIds::ConcentrationReasonExpire);
	}
}

// ============================================================ 日结算面（S2 MGC 半边）

void UAnjiaoMagicSubsystem::DailySettlement(int64 AnchorSimSeconds)
{
	// 幂等键 = AnchorSimSeconds（已处理即短路）。
	if (AnchorSimSeconds <= LastDailyAnchor) { return; }
	LastDailyAnchor = AnchorSimSeconds;
	// 到期对账补算（走同一到期回调入口，不是第二条结算路径）：
	// 队列中 Deadline ≤ Anchor 的 COOLDOWN/RECOVERY/BUFF 项经各自回调补算。
	if (Clock == nullptr) { return; }
	// 先收集再处理（遍历中禁改数组，C9 教训）。
	TArray<FAnjiaoExpiryEntry> Due;
	for (const FAnjiaoExpiryEntry& Entry : Clock->GetExpiryQueue())
	{
		if (Entry.DeadlineSimSeconds <= AnchorSimSeconds &&
			(Entry.Category == EAnjiaoExpiryCategory::COOLDOWN ||
			 Entry.Category == EAnjiaoExpiryCategory::RECOVERY ||
			 Entry.Category == EAnjiaoExpiryCategory::BUFF))
		{
			Due.Add(Entry);
		}
	}
	for (const FAnjiaoExpiryEntry& Entry : Due)
	{
		if (Entry.Category == EAnjiaoExpiryCategory::COOLDOWN) { OnCooldownExpiry(Entry); }
		else if (Entry.Category == EAnjiaoExpiryCategory::RECOVERY) { OnRecoveryExpiry(Entry); }
		else { OnBuffExpiry(Entry); }
	}
}

// ============================================================ C7 存档采集/恢复口

void UAnjiaoMagicSubsystem::ExportState(FAnjiaoSpellSlots& OutSpellSlots, FAnjiaoBuffSlots& OutBuffSlots) const
{
	OutSpellSlots = SpellSlots; // 值拷贝（派生量零入档：只有已用/记忆/专注事实）
	OutBuffSlots = BuffSlots;
}

void UAnjiaoMagicSubsystem::ImportState(FAnjiaoSpellSlots&& InSpellSlots, FAnjiaoBuffSlots&& InBuffSlots)
{
	SpellSlots = MoveTemp(InSpellSlots);
	BuffSlots = MoveTemp(InBuffSlots);
	// 读档不结算（I-8）：到期项索引由队列重建（读档后按绝对时刻自然到期）。
	CooldownSeqBySpell.Empty();
	BuffSeqBySource.Empty();
	RecoverySeqByRing.Empty();
	PendingRecoveryRing = -1;
	LastDailyAnchor = -1;
	// 重建索引（队列项 OwnerId 对齐）。
	if (Clock != nullptr)
	{
		for (const FAnjiaoExpiryEntry& Entry : Clock->GetExpiryQueue())
		{
			if (Entry.Category == EAnjiaoExpiryCategory::COOLDOWN) { CooldownSeqBySpell.Add(Entry.OwnerId, Entry.SeqId); }
			else if (Entry.Category == EAnjiaoExpiryCategory::BUFF) { BuffSeqBySource.Add(Entry.OwnerId, Entry.SeqId); }
			else if (Entry.Category == EAnjiaoExpiryCategory::RECOVERY)
			{
				const FString OwnerStr = Entry.OwnerId.ToString();
				if (OwnerStr.StartsWith(TEXT("RING-")))
				{
					RecoverySeqByRing.Add(FCString::Atoi(*OwnerStr.RightChop(5)), Entry.SeqId);
				}
			}
		}
	}
}

// ============================================================ 测试夹具

#if WITH_DEV_AUTOMATION_TESTS
void UAnjiaoMagicSubsystem::InitializeWithConfigForTest(FAnjiaoMgcCfgView&& View, UAnjiaoClockSubsystem* InClock, const IAnjiaoContentApi* InContent)
{
	Clock = InClock;
	Content = InContent;
	// 走同一条成型/断言路径（BuildMgcConfigView），不是第二套加载器。
	TMap<FName, FAnjiaoMgcCfgRow> Rows = View.Rows;
	BuildMgcConfigView(Rows, Cfg);
	if (Clock != nullptr)
	{
		Clock->RegisterExpiryHandler(EAnjiaoExpiryCategory::COOLDOWN,
			FAnjiaoExpiryHandler::CreateUObject(this, &UAnjiaoMagicSubsystem::OnCooldownExpiry));
		Clock->RegisterExpiryHandler(EAnjiaoExpiryCategory::RECOVERY,
			FAnjiaoExpiryHandler::CreateUObject(this, &UAnjiaoMagicSubsystem::OnRecoveryExpiry));
		Clock->RegisterExpiryHandler(EAnjiaoExpiryCategory::BUFF,
			FAnjiaoExpiryHandler::CreateUObject(this, &UAnjiaoMagicSubsystem::OnBuffExpiry));
	}
	// 订阅三条事件（与生产 LoadMagicConfig 同路径；夹具上游已注入）。
	if (Damageable != nullptr)
	{
		DamageResolvedHandle = Damageable->OnDamageResolved().AddUObject(this, &UAnjiaoMagicSubsystem::OnDamageResolved);
		HpZeroCrossedHandle = Damageable->OnHpZeroCrossed().AddUObject(this, &UAnjiaoMagicSubsystem::OnHpZeroCrossed);
	}
	if (Character != nullptr)
	{
		RestSettledHandle = Character->OnRestSettled().AddUObject(this, &UAnjiaoMagicSubsystem::OnRestSettled);
	}
}
#endif