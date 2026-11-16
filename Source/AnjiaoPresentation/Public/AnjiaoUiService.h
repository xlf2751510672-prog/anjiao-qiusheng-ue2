// Anjiao · UAnjiaoUiService — MOD-UI 主体（C12；模块卡 32 §4，ADR-S-0003 D-2 / ADR-S-0021 D-1/D-2）。
// World 级（UWorldSubsystem，AnjiaoPresentation）：全工程唯一「把模拟层事实呈现给玩家、把玩家意图递回模拟层」的表现层服务。
// 纪律（四条禁止，GWT-UI-01）：零 RUN-* 写（除设置面归 UAnjiaoSettingsService）、零写入口（API-UI-*）、
//   零 SpawnActor/DestroyActor、零战斗态自判（存档按钮只读 API-SAV-007，撤离/换装战斗准入只读 API-INP-005）。
// 只读消费面：订阅各权威 EVT-* 触发刷新 + 调只读读数渲染（HUD 四项/地牢面板/存档按钮态）；事件只触发刷新，
//   渲染一律以权威读数为准，不攒第二事实源（模块卡 §3）。不订阅 EVT-ECON-001~003（阵营冻结，GWT-UI-08）。
// 意图通路：发布 EVT-UI-001~008（唯一发布点），订阅方是模拟层权威，转调既有写入口/权威时序；UI 发完即结束，
//   不等待结果、不缓存结论（结果经各权威 EVT-* 回流）。零新 JOB-*/EXP-*（事件驱动刷新，GWT-UI-M3）。
// U 组接缝：HUD 布局/界面清单 ⛔OPEN-0249、镜头 ⛔OPEN-0250、引导 ⛔OPEN-0251、键位 ⛔OPEN-0248、设置项 ⛔OPEN-0253。
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Services/AnjiaoUiApi.h"
#include "AnjiaoUiService.generated.h"

class IAnjiaoCharacterApi;
class IAnjiaoItemApi;
class IAnjiaoClockApi;
class IAnjiaoDunApi;
class IAnjiaoSaveApi;
class IAnjiaoInputApi;
class IAnjiaoDamageableApi;

UCLASS()
class ANJIAOPRESENTATION_API UAnjiaoUiService : public UWorldSubsystem, public IAnjiaoUiIntentApi
{
	GENERATED_BODY()

public:
	// ---- UWorldSubsystem ----
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	// ---- IAnjiaoUiIntentApi：八条意图事件订阅口（发布方恒 MOD-UI） ----
	virtual FAnjiaoUiActionIntentSignature& OnActionIntent() override { return ActionIntentSubscribers; }
	virtual FAnjiaoUiDungeonIntentSignature& OnDungeonIntent() override { return DungeonIntentSubscribers; }
	virtual FAnjiaoUiDeathIntentSignature& OnDeathChoiceIntent() override { return DeathIntentSubscribers; }
	virtual FAnjiaoUiSaveIntentSignature& OnSaveIntent() override { return SaveIntentSubscribers; }
	virtual FAnjiaoUiSwapIntentSignature& OnSwapIntent() override { return SwapIntentSubscribers; }
	virtual FAnjiaoUiCreateIntentSignature& OnCreateIntent() override { return CreateIntentSubscribers; }
	virtual FAnjiaoUiRestIntentSignature& OnRestIntent() override { return RestIntentSubscribers; }
	virtual FAnjiaoUiAllocateIntentSignature& OnAllocatePointIntent() override { return AllocateIntentSubscribers; }

	// ---- IAnjiaoUiIntentApi：只读消费面 ----
	virtual FAnjiaoUiHudReadout GetHudReadout() const override;
	virtual const TArray<FAnjiaoDamageResolved>& GetRecentDamageEvents() const override { return RecentDamageEvents; }
	virtual FAnjiaoUiHudRefreshSignature& OnHudRefresh() override { return HudRefreshSubscribers; }

	/** [玩测脚手架] 最近自动档槽 ID（转抄 API-SAV-005 读口；无 ⇒ 0；读档按钮消费，零自算）。 */
	int32 GetMostRecentAutoSlotId() const;

	// ---- 上游只读接口注入（装配根 D-7；未绑定 ⇒ 对应读数缺省，不猜值） ----
	void SetCharacterApi(IAnjiaoCharacterApi* InApi) { CharacterApi = InApi; SubscribeAuthorityEvents(); }
	void SetItemApi(IAnjiaoItemApi* InApi) { ItemApi = InApi; SubscribeAuthorityEvents(); }
	void SetClockApi(IAnjiaoClockApi* InApi) { ClockApi = InApi; }
	void SetDunApi(IAnjiaoDunApi* InApi) { DunApi = InApi; SubscribeAuthorityEvents(); }
	void SetSaveApi(IAnjiaoSaveApi* InApi) { SaveApi = InApi; SubscribeAuthorityEvents(); }
	void SetInputApi(IAnjiaoInputApi* InApi) { InputApi = InApi; SubscribeAuthorityEvents(); }
	/** 伤害飘字事件源（EVT-CHT-001；玩家可伤组件，装配根经主角色注入；Core 接口，B-1）。 */
	void SetDamageableEventSource(IAnjiaoDamageableApi* InSource);
	/** 外部刷新触发（装配根订阅昼夜沿 EVT-WRL-002/003 后转发；Presentation 不依赖 Sim，B-1）。 */
	void TriggerHudRefresh() { NotifyHudRefresh(); }

	// ---- 意图发布口（UMG 控件/采集侧调用；载荷零秒数零判定结论，发完即结束） ----
	void PublishActionIntent(const FAnjiaoUiActionIntent& Intent) { ActionIntentSubscribers.Broadcast(Intent); }
	void PublishDungeonIntent(const FAnjiaoUiDungeonIntent& Intent) { DungeonIntentSubscribers.Broadcast(Intent); }
	void PublishDeathChoiceIntent(const FAnjiaoUiDeathIntent& Intent) { DeathIntentSubscribers.Broadcast(Intent); }
	void PublishSaveIntent(const FAnjiaoUiSaveIntent& Intent) { SaveIntentSubscribers.Broadcast(Intent); }
	void PublishSwapIntent(const FAnjiaoUiSwapIntent& Intent) { SwapIntentSubscribers.Broadcast(Intent); }
	void PublishCreateIntent(const FAnjiaoUiCreateIntent& Intent) { CreateIntentSubscribers.Broadcast(Intent); }
	void PublishRestIntent(const FAnjiaoUiRestIntent& Intent) { RestIntentSubscribers.Broadcast(Intent); }
	void PublishAllocatePointIntent(const FAnjiaoUiAllocateIntent& Intent) { AllocateIntentSubscribers.Broadcast(Intent); }

private:
	/** 订阅各权威 EVT-*（只触发刷新，不攒状态）；装配根注入上游后调用。 */
	void SubscribeAuthorityEvents();
	void UnsubscribeAuthorityEvents();
	/** 刷新通知（呈现侧临时态；渲染时再读权威读数）。 */
	void NotifyHudRefresh() { HudRefreshSubscribers.Broadcast(); }
	/** 伤害飘字回调（EVT-CHT-001 转抄入临时环；零自算）。 */
	void OnDamageResolved(const FAnjiaoDamageResolved& Event);

	// ---- 上游只读接口（装配根注入；零写入） ----
	IAnjiaoCharacterApi* CharacterApi = nullptr;
	IAnjiaoItemApi* ItemApi = nullptr;
	IAnjiaoClockApi* ClockApi = nullptr;
	IAnjiaoDunApi* DunApi = nullptr;
	IAnjiaoSaveApi* SaveApi = nullptr;
	IAnjiaoInputApi* InputApi = nullptr;
	IAnjiaoDamageableApi* DamageableSource = nullptr;

	// ---- 八条意图事件订阅口（唯一发布点本服务） ----
	FAnjiaoUiActionIntentSignature ActionIntentSubscribers;
	FAnjiaoUiDungeonIntentSignature DungeonIntentSubscribers;
	FAnjiaoUiDeathIntentSignature DeathIntentSubscribers;
	FAnjiaoUiSaveIntentSignature SaveIntentSubscribers;
	FAnjiaoUiSwapIntentSignature SwapIntentSubscribers;
	FAnjiaoUiCreateIntentSignature CreateIntentSubscribers;
	FAnjiaoUiRestIntentSignature RestIntentSubscribers;
	FAnjiaoUiAllocateIntentSignature AllocateIntentSubscribers;

	/** HUD 刷新通知（呈现侧临时态，非 RUN-*）。 */
	FAnjiaoUiHudRefreshSignature HudRefreshSubscribers;

	/** 伤害飘字临时环（EVT-CHT-001 转抄；呈现侧临时态，非 RUN-*，不落盘）。 */
	TArray<FAnjiaoDamageResolved> RecentDamageEvents;
	static constexpr int32 MaxRecentDamageEvents = 16; // [技术值] 飘字环容量（呈现侧，非规则）

	/** 订阅句柄（Deinitialize 移除；昼夜沿由装配根转发 TriggerHudRefresh，不在此订阅）。 */
	FDelegateHandle PressureBandHandle;
	FDelegateHandle EncBandHandle;
	FDelegateHandle DunEnteredHandle;
	FDelegateHandle DunExtractedHandle;
	FDelegateHandle DunDeathHandle;
	FDelegateHandle SlotWrittenHandle;
	FDelegateHandle SaveFaultHandle;
	FDelegateHandle ActionLockHandle;
	FDelegateHandle CombatStateHandle;
	FDelegateHandle DamageResolvedHandle;
};
