// Anjiao · UAnjiaoUiService 实现（C12；MOD-UI 主体，ADR-S-0003 D-2 / ADR-S-0021 D-1/D-2）。
// 红线自检：零 RUN-* 写（GWT-UI-01）、零 SpawnActor/DestroyActor、零战斗态自判（存档按钮只读 API-SAV-007）、
//   零自算保费/死亡/惩罚（地牢面板只读 API-DUN-002）、零叠加求值、零 JOB-*/EXP-*（事件驱动刷新）。
// 只读消费面：GetHudReadout 全数转抄权威读数；订阅 EVT-* 只触发刷新，不攒第二事实源（模块卡 §3）。
// 不订阅 EVT-ECON-001~003（阵营冻结，GWT-UI-08）；定价/交易/金币显示保留（金币经 API-CHR-015 读口）。
#include "AnjiaoUiService.h"
#include "Services/AnjiaoCharacterApi.h"
#include "Services/AnjiaoItemApi.h"
#include "Services/AnjiaoWorldApi.h"
#include "Services/AnjiaoDunApi.h"
#include "Services/AnjiaoSaveApi.h"
#include "Services/AnjiaoInputApi.h"
#include "Services/AnjiaoCombatApi.h"
#include "Engine/World.h"

// ============================================================ 宿主生命周期

void UAnjiaoUiService::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// 上游接口由装配根 D-7 注入后再订阅（同 C3~C11 模式：Initialize 不自动接线）。
}

void UAnjiaoUiService::Deinitialize()
{
	UnsubscribeAuthorityEvents();
	CharacterApi = nullptr;
	ItemApi = nullptr;
	ClockApi = nullptr;
	DunApi = nullptr;
	SaveApi = nullptr;
	InputApi = nullptr;
	DamageableSource = nullptr;
	RecentDamageEvents.Reset();
	Super::Deinitialize();
}

bool UAnjiaoUiService::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE || WorldType == EWorldType::Editor;
}

// ============================================================ 上游注入与事件订阅

void UAnjiaoUiService::SetDamageableEventSource(IAnjiaoDamageableApi* InSource)
{
	// 换源先撤旧订阅（幂等）。
	if (DamageResolvedHandle.IsValid() && DamageableSource != nullptr)
	{
		DamageableSource->OnDamageResolved().Remove(DamageResolvedHandle);
		DamageResolvedHandle.Reset();
	}
	DamageableSource = InSource;
	if (InSource != nullptr)
	{
		DamageResolvedHandle = InSource->OnDamageResolved().AddUObject(this, &UAnjiaoUiService::OnDamageResolved);
	}
}

void UAnjiaoUiService::SubscribeAuthorityEvents()
{
	// 只订阅渲染用 EVT-*（事件只触发刷新，渲染以权威读数为准）；不订阅 EVT-ECON-001~003（冻结）。
	if (CharacterApi != nullptr && !PressureBandHandle.IsValid())
	{
		PressureBandHandle = CharacterApi->OnPressureBandChanged().AddLambda(
			[this](const FAnjiaoPressureBandChangedEvent&) { NotifyHudRefresh(); });
	}
	if (ItemApi != nullptr && !EncBandHandle.IsValid())
	{
		EncBandHandle = ItemApi->OnEncumbranceBandChanged().AddLambda(
			[this](const FAnjiaoEncumbranceBandChangedEvent&) { NotifyHudRefresh(); });
	}
	if (DunApi != nullptr)
	{
		if (!DunEnteredHandle.IsValid())
		{
			DunEnteredHandle = DunApi->OnDungeonEntered().AddLambda(
				[this](const FAnjiaoDunEnteredEvent&) { NotifyHudRefresh(); });
		}
		if (!DunExtractedHandle.IsValid())
		{
			DunExtractedHandle = DunApi->OnDungeonExtracted().AddLambda(
				[this](const FAnjiaoDunExtractedEvent&) { NotifyHudRefresh(); });
		}
		if (!DunDeathHandle.IsValid())
		{
			DunDeathHandle = DunApi->OnDungeonDeath().AddLambda(
				[this](const FAnjiaoDunDeathEvent&) { NotifyHudRefresh(); });
		}
	}
	if (SaveApi != nullptr)
	{
		if (!SlotWrittenHandle.IsValid())
		{
			SlotWrittenHandle = SaveApi->OnSlotWritten().AddLambda(
				[this](const FAnjiaoSlotWrittenEvent&) { NotifyHudRefresh(); });
		}
		if (!SaveFaultHandle.IsValid())
		{
			SaveFaultHandle = SaveApi->OnSaveFault().AddLambda(
				[this](const FAnjiaoSaveFaultEvent&) { NotifyHudRefresh(); });
		}
	}
	if (InputApi != nullptr)
	{
		if (!ActionLockHandle.IsValid())
		{
			ActionLockHandle = InputApi->OnActionLockChanged().AddLambda(
				[this](const FAnjiaoActionLockChangedEvent&) { NotifyHudRefresh(); });
		}
		if (!CombatStateHandle.IsValid())
		{
			CombatStateHandle = InputApi->OnCombatStateChanged().AddLambda(
				[this](const FAnjiaoCombatStateChangedEvent&) { NotifyHudRefresh(); });
		}
	}
}

void UAnjiaoUiService::UnsubscribeAuthorityEvents()
{
	if (CharacterApi != nullptr && PressureBandHandle.IsValid())
	{
		CharacterApi->OnPressureBandChanged().Remove(PressureBandHandle);
	}
	if (ItemApi != nullptr && EncBandHandle.IsValid())
	{
		ItemApi->OnEncumbranceBandChanged().Remove(EncBandHandle);
	}
	if (DunApi != nullptr)
	{
		if (DunEnteredHandle.IsValid()) { DunApi->OnDungeonEntered().Remove(DunEnteredHandle); }
		if (DunExtractedHandle.IsValid()) { DunApi->OnDungeonExtracted().Remove(DunExtractedHandle); }
		if (DunDeathHandle.IsValid()) { DunApi->OnDungeonDeath().Remove(DunDeathHandle); }
	}
	if (SaveApi != nullptr)
	{
		if (SlotWrittenHandle.IsValid()) { SaveApi->OnSlotWritten().Remove(SlotWrittenHandle); }
		if (SaveFaultHandle.IsValid()) { SaveApi->OnSaveFault().Remove(SaveFaultHandle); }
	}
	if (InputApi != nullptr)
	{
		if (ActionLockHandle.IsValid()) { InputApi->OnActionLockChanged().Remove(ActionLockHandle); }
		if (CombatStateHandle.IsValid()) { InputApi->OnCombatStateChanged().Remove(CombatStateHandle); }
	}
	if (DamageResolvedHandle.IsValid() && DamageableSource != nullptr)
	{
		DamageableSource->OnDamageResolved().Remove(DamageResolvedHandle);
	}
	PressureBandHandle.Reset();
	EncBandHandle.Reset();
	DunEnteredHandle.Reset();
	DunExtractedHandle.Reset();
	DunDeathHandle.Reset();
	SlotWrittenHandle.Reset();
	SaveFaultHandle.Reset();
	ActionLockHandle.Reset();
	CombatStateHandle.Reset();
	DamageResolvedHandle.Reset();
}

// ============================================================ 只读消费面（全数转抄权威读数，零自算）

FAnjiaoUiHudReadout UAnjiaoUiService::GetHudReadout() const
{
	FAnjiaoUiHudReadout Out;
	// HUD 四项之三压力（API-CHR-006）+ 负重（API-ITEM-005）+ 时间（API-WRL-001/003）；伤害飘字走事件流。
	if (CharacterApi != nullptr)
	{
		Out.Hunger = CharacterApi->GetPressureReadout(EAnjiaoPressureId::HUNGER);
		Out.Vigor = CharacterApi->GetPressureReadout(EAnjiaoPressureId::VIGOR);
		Out.Sanity = CharacterApi->GetPressureReadout(EAnjiaoPressureId::SANITY);
		Out.DisplayGold = CharacterApi->GetGoldBalance(); // 金币显示保留（API-CHR-015 读口）
	}
	if (ItemApi != nullptr)
	{
		Out.Encumbrance = ItemApi->GetEncumbranceReadout();
	}
	if (ClockApi != nullptr)
	{
		Out.DisplaySimSeconds = ClockApi->GetSimSeconds();
		Out.GameDay = ClockApi->GetGameDay();
		Out.ClockOfDay = ClockApi->GetClockOfDay();
	}
	// 地牢面板只读（API-DUN-002；零战斗态自判、零保费自算）。
	if (DunApi != nullptr)
	{
		Out.Dungeon = DunApi->GetDungeonReadout();
	}
	// 存档按钮亮灭只取决于 API-SAV-007 CanSaveNow()（GWT-UI-05；UI 不自造脱战计时器）。
	if (SaveApi != nullptr)
	{
		Out.bCanSave = SaveApi->CanSaveNow().bAllowed;
	}
	return Out;
}

int32 UAnjiaoUiService::GetMostRecentAutoSlotId() const
{
	// [玩测脚手架] 转抄 API-SAV-005 读口（零自算；未绑定 ⇒ 0）。
	return SaveApi != nullptr ? SaveApi->GetMostRecentAutoSlotId() : 0;
}

void UAnjiaoUiService::OnDamageResolved(const FAnjiaoDamageResolved& Event)
{
	// 伤害飘字（EVT-CHT-001 转抄入临时环；零自算，呈现侧临时态非 RUN-*）。
	RecentDamageEvents.Add(Event);
	if (RecentDamageEvents.Num() > MaxRecentDamageEvents)
	{
		RecentDamageEvents.RemoveAt(0);
	}
	NotifyHudRefresh();
}
