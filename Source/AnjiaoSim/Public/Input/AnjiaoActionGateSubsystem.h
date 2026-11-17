// Anjiao · UAnjiaoActionGateSubsystem — MOD-INP 门控宿主（C8；模块卡 33 §4 第一行）。
// World 级（UTickableWorldSubsystem，AnjiaoSim；接口 IAnjiaoInputApi 在 AnjiaoCore）。全工程只有一份
// （地牢与地表同一 World，进地牢不重建不清零，ADR-S-0003 D-4）；承载 T1 JOB-ACTION-TICK（ARC-TICK D-2）。
// 持有：RUN-INP-ACTION-GATE（唯一 writer = 本子系统，ARC-OWNERSHIP D-5）+ 自持 next-due（不落盘）。
// 口径：ADR-S-0016（D-1 两个互不合成的绝对截止 / D-2 战斗态单点 / D-5 T1）；ADR-S-0021（D-4 完整判据）；
//       30-CONTRACT/40（001~007 + 2 EVT）；40-STATE/43（派生态机零状态位）。
// 纪律：零订阅（移动/锚点直调）、零 RUN-EXPIRY-QUEUE 投递、零新 EXP-*、零随机/零 HP 写/零代扣体力（INV-01/02）、
//       零 SpawnActor、零实时秒；执行窗口恒定不接受比率项（加速只缩冷却，OPEN-0237 ✅）；
//       战斗态完整判据三锚点 + 脱战（OPEN-0238 ✅）；冷却截止写入归 C8（OPEN-0237 ✅已决）。
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Tickable.h"
#include "Services/AnjiaoInputApi.h"
#include "State/AnjiaoSaveSectionProgression.h"
#include "Input/AnjiaoActionCfgView.h"
#include "AnjiaoActionGateSubsystem.generated.h"

class UAnjiaoClockSubsystem;
class IAnjiaoCharacterApi;
class IAnjiaoItemApi;
class IAnjiaoClsApi;

UCLASS()
class ANJIAOSIM_API UAnjiaoActionGateSubsystem : public UTickableWorldSubsystem, public IAnjiaoInputApi
{
	GENERATED_BODY()

public:
	// ---- UWorldSubsystem / UTickableWorldSubsystem ----
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override;

	// ---- IAnjiaoInputApi（40 §2） ----
	virtual FAnjiaoActionQuote BeginAction(const FAnjiaoActionIntent& Intent) override;
	virtual void EndAction() override;
	virtual void CancelAction(FName ReasonRowId) override;
	virtual FAnjiaoActionLockReadout GetActionLockReadout() const override;
	virtual FAnjiaoStandStillReadout GetStandStillReadout() const override;
	virtual TArray<EAnjiaoAdvantageSource> CollectAdvantageSources(const FAnjiaoActionIntent& Intent) const override;
	virtual void ReportMovement(bool bMoving, FAnjiaoCellKey TargetCell) override;
	virtual FAnjiaoCombatStateReadout GetCombatStateReadout() const override;
	virtual void ReportCombatAnchor(EAnjiaoCombatAnchorKind AnchorKind, int64 SourceInstanceId, int64 AtSimSeconds) override;
	virtual FAnjiaoActionLockChangedSignature& OnActionLockChanged() override { return ActionLockChangedSubscribers; }
	virtual FAnjiaoCombatStateChangedSignature& OnCombatStateChanged() override { return CombatStateChangedSubscribers; }

	// ---- 配置与上游注入（装配根 D-7 单点） ----

	/** 生产路径：加载 DT_ActionCfg（受检）→ 建视图 → 启动断言。 */
	void LoadActionConfig();

	/** 上游接缝：时钟（SimSeconds 唯一来源）/ 角色（体力饥饿只读）/ 物品（耐久只读）/ 成长（攻击间隔比率）。 */
	void SetClock(UAnjiaoClockSubsystem* InClock) { Clock = InClock; }
	void SetCharacterApi(IAnjiaoCharacterApi* InChar) { CharacterApi = InChar; }
	void SetItemApi(IAnjiaoItemApi* InItem) { ItemApi = InItem; }
	void SetClsApi(IAnjiaoClsApi* InCls) { ClsApi = InCls; }

	/** RUN-INP-ACTION-GATE 只读面（C7 存档汇总 / 判据用）。 */
	const FAnjiaoInpActionGate& GetGate() const { return Gate; }

	/** [玩测脚手架] 战斗态禁存位只读反射口（R5 全链冒烟经 Python 读权威状态；经 API-INP-005 读口转抄，零规则零写）。 */
	UFUNCTION(BlueprintPure, Category = "Anjiao|Playtest")
	bool PlaytestReadBlocksSave() const { return GetCombatStateReadout().bBlocksSave; }

	/** [玩测脚手架] 门控诊断只读反射口（B69 起锁被拒定位；转抄 Gate 面 + now，零规则零写）。 */
	UFUNCTION(BlueprintPure, Category = "Anjiao|Playtest")
	FString PlaytestReadGateDiag() const;

	/** C12 配置视图只读口（换装意图 SWAP-LOCK-* 槽位→动作行映射用）。 */
	const FAnjiaoActionCfgView& GetConfigView() const { return Cfg; }

	/**
	 * C7 读档恢复口（SEQ-LOAD L8 的 MOD-INP 份）：门控面整体回填。
	 * 读档后无进行中动作（ExecEndSimSeconds 存档时必为哨兵，SM-ACTION-LOCK 从 IDLE 起）；
	 * 冷却截止逐字恢复（跨战斗存活）；战斗态由锚点字段 + now 现算（不另存状态位）；next-due 现算重建。
	 */
	void RestoreFromSave(const FAnjiaoInpActionGate& InGate);

	/** T1 next-due（供时钟边界集排序；无进行中动作 = MAX_int64）。 */
	int64 GetNextActionDue() const;

	/** T1 结算到绝对时刻（时钟 provider 调用；到点解锁 + 发沿，一帧至多一次解锁沿）。 */
	void SettleActionTo(int64 SimSeconds);

#if WITH_DEV_AUTOMATION_TESTS
	/** 测试夹具注入口：直构配置视图 + 初始门控面，绕过资产加载。 */
	void InitializeForTest(FAnjiaoActionCfgView&& InCfg, UAnjiaoClockSubsystem* InClock);
#endif

private:
	/** 当前绝对模拟秒（时钟唯一来源；未绑定 = 0）。 */
	int64 Now() const;

	/** 派生动作锁定态（ActiveActionRowId 空 ⇒ IDLE，非空 ⇒ LOCKED；SM-ACTION-LOCK 零状态位）。 */
	EAnjiaoActionLockState LockStateAt(int64 SimSeconds) const;

	/** 派生战斗态（三锚点 + 脱战秒数；COMBAT-* 缺行断言报 OPEN-0008）。 */
	EAnjiaoCombatState CombatStateAt(int64 SimSeconds) const;

	/** 脱战秒数（查 COMBAT-* 行；缺行断言报 OPEN-0008）。 */
	int32 CombatExitSeconds() const;

	/** 准入检查（锁/体力/饥饿/耐久/冷却）；通过返回 true，否则出理由行 ID。 */
	bool CheckAdmission(const FAnjiaoActionIntent& Intent, const FAnjiaoActionCfgRow* ExecRow, FName& OutBlockReason) const;

	/** 冷却截止求值（间隔基准 × API-CHT-003 比率合算；OPEN-0237 ✅已决）。 */
	int64 EvaluateCooldownEnd(FName ActionRowId, int64 StartSimSeconds) const;

	/** 发 EVT-INP-001 跨态沿（每次态变恰一次）。 */
	void EmitLockChanged(FName ActionRowId, EAnjiaoActionLockState OldState, EAnjiaoActionLockState NewState, FName ReasonRowId);

	/** 发 EVT-INP-002 战斗态跨沿（态未变不发）。 */
	void MaybeEmitCombatChanged(int64 AtSimSeconds);

	/** 刷新战斗锚点（攻击锚点①自察 / 受击索敌②③直调共用）。 */
	void RefreshCombatAnchor(int64 AtSimSeconds);

	// ---- 状态（RUN-INP-ACTION-GATE 唯一 writer = 本子系统） ----
	FAnjiaoInpActionGate Gate;

	/** 配置视图拷贝（启动期一次成型）。 */
	FAnjiaoActionCfgView Cfg;

	/** T1 自持 next-due（不落盘；读档后由 ExecEndSimSeconds 现算重建）。 */
	int64 NextActionDue = MAX_int64;

	/** 上次回报的移动状态（ReportMovement 幂等短路用）。 */
	bool bLastMoving = false;

	/** 战斗态沿检测缓存（上次发布的态；态未变不发沿）。 */
	EAnjiaoCombatState LastPublishedCombatState = EAnjiaoCombatState::OUT_OF_COMBAT;

	/** 事件订阅口（唯一发布点本子系统）。 */
	FAnjiaoActionLockChangedSignature ActionLockChangedSubscribers;
	FAnjiaoCombatStateChangedSignature CombatStateChangedSubscribers;

	/** 上游接缝（装配根 D-7 注入；只读不扣）。 */
	UAnjiaoClockSubsystem* Clock = nullptr;
	IAnjiaoCharacterApi* CharacterApi = nullptr;
	IAnjiaoItemApi* ItemApi = nullptr;
	IAnjiaoClsApi* ClsApi = nullptr;
};