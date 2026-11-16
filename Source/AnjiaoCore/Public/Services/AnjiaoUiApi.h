// Anjiao · IAnjiaoUiIntentApi — MOD-UI 契约接口（C12；30-CONTRACT/41 CG-UI 唯一落点的代码侧）。
// 接口在 AnjiaoCore（UINTERFACE），实现在 AnjiaoPresentation（UAnjiaoUiService）。
// 纪律：本组零 API-UI-* 写入口（MOD-UI 纯只读，ADR-S-0003 D-2）——provides 只有八条意图事件 EVT-UI-001~008
//       + 设置面 RUN-SETTINGS（writer 归 UAnjiaoSettingsService，不在本接口）。
// 意图 ≠ 状态变更：载荷只带「要做哪件事 + 目标是谁」，零秒数/零判定结论/零派生数值（ADR-S-0021 D-2）；
//       UI 发完意图即结束，不等待结果、不缓存结论；结果经各权威 EVT-* 回流渲染。
// 只读消费面：HUD 四项（三压力/负重/时间/伤害飘字）+ 地牢面板 + 存档按钮态，全读权威 API，UI 不自算（GWT-UI-03/04/05）。
// 反向调用禁令：模拟层任何模块不得调用 MOD-UI（ARC-TOPOLOGY B-2）；意图是表现层→模拟层单向通路。
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "State/AnjiaoUiState.h"
#include "State/AnjiaoCharacterState.h"
#include "State/AnjiaoItemState.h"
#include "State/AnjiaoWorldState.h"
#include "State/AnjiaoCombatState.h"
#include "State/AnjiaoDungeonState.h"
#include "State/AnjiaoSaveState.h"
#include "AnjiaoUiApi.generated.h"

// ---- EVT-UI-001~008：玩家意图（唯一发布点 MOD-UI；订阅方是模拟层权威，转调既有写入口/权威时序） ----
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoUiActionIntentSignature, const FAnjiaoUiActionIntent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoUiDungeonIntentSignature, const FAnjiaoUiDungeonIntent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoUiDeathIntentSignature, const FAnjiaoUiDeathIntent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoUiSaveIntentSignature, const FAnjiaoUiSaveIntent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoUiSwapIntentSignature, const FAnjiaoUiSwapIntent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoUiCreateIntentSignature, const FAnjiaoUiCreateIntent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoUiRestIntentSignature, const FAnjiaoUiRestIntent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoUiAllocateIntentSignature, const FAnjiaoUiAllocateIntent&);

/** HUD 刷新通知（呈现侧临时态，非 RUN-*；事件只触发刷新，渲染一律以权威读数为准）。 */
DECLARE_MULTICAST_DELEGATE(FAnjiaoUiHudRefreshSignature);

/**
 * TYP-UI-HUD-READOUT（呈现侧只读快照，一律不落盘）。四项可读 + 地牢面板 + 存档按钮态。
 * 每个字段都直接转抄权威读数（API-CHR-006 / API-ITEM-005 / API-WRL-001/003 / API-DUN-002 / API-SAV-007），
 * UI 不自算任一项（GWT-UI-03/04/05）；伤害飘字是事件流（EVT-CHT-001），不入快照。
 */
USTRUCT(BlueprintType)
struct FAnjiaoUiHudReadout
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	FAnjiaoPressureReadout Hunger;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	FAnjiaoPressureReadout Vigor;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	FAnjiaoPressureReadout Sanity;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	FAnjiaoEncumbranceReadout Encumbrance;

	/** 时间显示快照（转抄 API-WRL-001；显示语义名，避免与 RUN-GAME-CLOCK.SimSeconds 撞名）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	int64 DisplaySimSeconds = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	int32 GameDay = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	FAnjiaoGameClockReadout ClockOfDay;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	FAnjiaoDunReadout Dungeon;

	/** 存档按钮亮灭只取决于 API-SAV-007 CanSaveNow()（GWT-UI-05；UI 不自造脱战计时器）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	bool bCanSave = false;

	/** 金币显示快照（转抄 API-CHR-015 读口；显示语义名，避免与 RUN-CHR-ATTRIBUTES.GoldBalance 撞名）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Ui")
	double DisplayGold = 0.0;
};

UINTERFACE(BlueprintType)
class ANJIAOCORE_API UAnjiaoUiIntentApi : public UInterface
{
	GENERATED_BODY()
};

class ANJIAOCORE_API IAnjiaoUiIntentApi
{
	GENERATED_BODY()

public:
	// ---- 八条意图事件订阅口（发布方恒 MOD-UI；订阅方转调既有写入口，本组零新写入口） ----
	virtual FAnjiaoUiActionIntentSignature& OnActionIntent() = 0;     // EVT-UI-001 → 采集侧 API-INP-001
	virtual FAnjiaoUiDungeonIntentSignature& OnDungeonIntent() = 0;   // EVT-UI-002 → API-DUN-008/001/003
	virtual FAnjiaoUiDeathIntentSignature& OnDeathChoiceIntent() = 0; // EVT-UI-003 → API-DUN-004
	virtual FAnjiaoUiSaveIntentSignature& OnSaveIntent() = 0;         // EVT-UI-004 → API-SAV-003/004
	virtual FAnjiaoUiSwapIntentSignature& OnSwapIntent() = 0;         // EVT-UI-005 → API-ITEM-020→INP-001→007/008
	virtual FAnjiaoUiCreateIntentSignature& OnCreateIntent() = 0;     // EVT-UI-006 → AnjiaoGame SEQ-CHAR-CREATE
	virtual FAnjiaoUiRestIntentSignature& OnRestIntent() = 0;         // EVT-UI-007 → MOD-CHR SEQ-REST
	virtual FAnjiaoUiAllocateIntentSignature& OnAllocatePointIntent() = 0; // EVT-UI-008 → API-CHR-003

	// ---- 只读消费面（全读权威 API，零写入、零自算） ----

	/** HUD 四项 + 地牢面板 + 存档按钮态只读快照（GWT-UI-03/04/05）。 */
	virtual FAnjiaoUiHudReadout GetHudReadout() const = 0;

	/** 伤害飘字事件流（EVT-CHT-001 转抄；只读，UI 不自算伤害）。 */
	virtual const TArray<FAnjiaoDamageResolved>& GetRecentDamageEvents() const = 0;

	/** HUD 刷新通知（订阅 EVT-* 触发；呈现侧临时态，非 RUN-*）。 */
	virtual FAnjiaoUiHudRefreshSignature& OnHudRefresh() = 0;
};
