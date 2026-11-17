// Anjiao · UAnjiaoActionGateSubsystem 实现（C8；MOD-INP 门控宿主）。
// RUN-INP-ACTION-GATE 唯一 writer（GWT-INP-01）；T1 JOB-ACTION-TICK 到点解锁（GWT-INP-04）。
// 红线自检：零随机/零 HP 写/零代扣体力（INV-01/02，GWT-INP-07）、零 SpawnActor、零订阅、
// 零 RUN-EXPIRY-QUEUE 投递、零新 EXP-*、零实时秒（GWT-INP-M4）；执行窗口恒定（GWT-INP-02）。
#include "Input/AnjiaoActionGateSubsystem.h"
#include "World/AnjiaoClockSubsystem.h"
#include "Data/AnjiaoCheckedTableLoad.h"
#include "Services/AnjiaoCharacterApi.h"
#include "Services/AnjiaoItemApi.h"
#include "Services/AnjiaoClsApi.h"
#include "Services/AnjiaoStackRules.h"
#include "Engine/World.h"

// ============================================================ 宿主生命周期

bool UAnjiaoActionGateSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE || WorldType == EWorldType::Editor;
}

void UAnjiaoActionGateSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// 门控初始空闲（ActiveActionRowId 空、各截止哨兵 −1）；配置由装配根 LoadActionConfig 注入。
	Gate = FAnjiaoInpActionGate();
	NextActionDue = MAX_int64;
	LastPublishedCombatState = EAnjiaoCombatState::OUT_OF_COMBAT;
}

void UAnjiaoActionGateSubsystem::Deinitialize()
{
	Clock = nullptr;
	CharacterApi = nullptr;
	ItemApi = nullptr;
	ClsApi = nullptr;
	Super::Deinitialize();
}

void UAnjiaoActionGateSubsystem::LoadActionConfig()
{
	checkf(!Cfg.bReady,
		TEXT("[Anjiao] SEQ-BOOT: DT_ActionCfg must form exactly once — second LoadActionConfig is a violation."));
	TMap<FName, FAnjiaoActionCfgRow> Rows;
	const TArray<FName> Fields = AnjiaoCheckedTableLoad::FieldSet({
		TEXT("Id"), TEXT("ExecSeconds"), TEXT("bIsAttack"), TEXT("bLocksMovement"), TEXT("bIsReaction"),
		TEXT("IntervalMillis"), TEXT("ReloadSeconds"), TEXT("StandThresholdMillis"), TEXT("bExempt"),
		TEXT("Slot"), TEXT("SwapActionRowId"), TEXT("SwapRowId"), TEXT("CombatExitSeconds"), TEXT("SourceRef") });
	AnjiaoCheckedTableLoad::LoadTableChecked<FAnjiaoActionCfgRow>(
		TEXT("/Game/Data/DT_ActionCfg.DT_ActionCfg"),
		FAnjiaoActionCfgRow::StaticStruct(), Fields, &FAnjiaoActionCfgRow::Id, Rows,
		TEXT("Anjiao SEQ-BOOT (C8 MOD-INP action config)"));
	BuildActionConfigView(Rows, Cfg);
	UE_LOG(LogTemp, Log,
		TEXT("[Anjiao] Action config formed (SEQ-BOOT, C8): rows=%d. Row values ⛔OPEN-0008/0016 belong to content-import batch."),
		Cfg.Rows.Num());
}

// ============================================================ T1 节拍（JOB-ACTION-TICK）

void UAnjiaoActionGateSubsystem::Tick(float DeltaTime)
{
	// T1 10Hz：到点解锁由绝对截止时刻驱动（不读实时秒做规则，DeltaTime 只用于节拍统计）。
	SettleActionTo(Now());
}

TStatId UAnjiaoActionGateSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UAnjiaoActionGateSubsystem, STATGROUP_Tickables);
}

bool UAnjiaoActionGateSubsystem::IsTickable() const
{
	return Cfg.bReady;
}

int64 UAnjiaoActionGateSubsystem::GetNextActionDue() const
{
	return NextActionDue;
}

void UAnjiaoActionGateSubsystem::SettleActionTo(int64 SimSeconds)
{
	// 到点解锁（now ≥ ExecEndSimSeconds）：清锁 + 发沿，一帧至多一次解锁沿（快进批量补算同链）。
	if (!Gate.ActiveActionRowId.IsNone() && Gate.ExecEndSimSeconds >= 0 && SimSeconds >= Gate.ExecEndSimSeconds)
	{
		EndAction();
	}
	// 战斗态跨沿检测（脱战是派生读数，到点无副作用但态变要发沿）。
	MaybeEmitCombatChanged(SimSeconds);
}

// ============================================================ 时刻与派生态

int64 UAnjiaoActionGateSubsystem::Now() const
{
	return Clock ? Clock->GetSimSeconds() : 0;
}

EAnjiaoActionLockState UAnjiaoActionGateSubsystem::LockStateAt(int64 SimSeconds) const
{
	// SM-ACTION-LOCK：ActiveActionRowId 空 ⇒ IDLE，非空 ⇒ LOCKED（now vs ExecEnd 只决定何时迁移）。
	return Gate.ActiveActionRowId.IsNone() ? EAnjiaoActionLockState::IDLE : EAnjiaoActionLockState::LOCKED;
}

int32 UAnjiaoActionGateSubsystem::CombatExitSeconds() const
{
	const FAnjiaoActionCfgRow* Row = Cfg.FindRow(AnjiaoActionCfgIds::CombatExit);
	checkf(Row != nullptr,
		TEXT("[Anjiao] API-INP-005 OPEN-0008: DT_ActionCfg 缺 COMBAT-* 脱战秒数行（值待校准，判据本身已交）"));
	if (Row == nullptr) { return 0; } // 捕获态守卫
	return Row->CombatExitSeconds;
}

EAnjiaoCombatState UAnjiaoActionGateSubsystem::CombatStateAt(int64 SimSeconds) const
{
	// 完整判据（✅OPEN-0238）：最后锚点后脱战秒数内无新锚点 ⇒ OUT_OF_COMBAT。
	if (Gate.LastCombatAnchorSimSeconds < 0)
	{
		return EAnjiaoCombatState::OUT_OF_COMBAT; // 无锚点
	}
	const int32 Exit = CombatExitSeconds();
	return (SimSeconds - Gate.LastCombatAnchorSimSeconds < Exit)
		? EAnjiaoCombatState::IN_COMBAT
		: EAnjiaoCombatState::OUT_OF_COMBAT;
}

// ============================================================ 动作准入与执行窗口（API-INP-001/002）

bool UAnjiaoActionGateSubsystem::CheckAdmission(const FAnjiaoActionIntent& Intent,
	const FAnjiaoActionCfgRow* ExecRow, FName& OutBlockReason) const
{
	// 已持锁 ⇒ 拒绝（不排队/不覆盖/不延长）。
	if (!Gate.ActiveActionRowId.IsNone())
	{
		OutBlockReason = AnjiaoActionCfgIds::BlockLocked;
		return false;
	}
	// 体力非零且饥饿达标（只读 API-CHR-006，不代扣）。
	if (CharacterApi != nullptr)
	{
		const FAnjiaoPressureReadout Vigor = CharacterApi->GetPressureReadout(EAnjiaoPressureId::VIGOR);
		if (Vigor.CurrentValue <= 0)
		{
			OutBlockReason = AnjiaoActionCfgIds::BlockVigor;
			return false;
		}
		const FAnjiaoPressureReadout Hunger = CharacterApi->GetPressureReadout(EAnjiaoPressureId::HUNGER);
		if (Hunger.CurrentValue <= 0)
		{
			OutBlockReason = AnjiaoActionCfgIds::BlockHunger;
			return false;
		}
	}
	// 手持武器损毁 ⇒ 拒绝（只读 API-ITEM-012，不写耐久；↑ 需/24-equip-item:557）。
	if (ItemApi != nullptr && Intent.HeldItemInstanceId > 0 && ExecRow != nullptr && ExecRow->bIsAttack)
	{
		const FAnjiaoDuraReadout Dura = ItemApi->GetDuraReadout(Intent.HeldItemInstanceId);
		if (Dura.bHasDuraAxis && Dura.Band == EAnjiaoDuraBand::BROKEN)
		{
			OutBlockReason = AnjiaoActionCfgIds::BlockBroken;
			return false;
		}
	}
	// 冷却准入（now < CooldownEnd ⇒ 拒绝；OPEN-0237 ✅已决，C8 写入）。
	const int64* CooldownEnd = Gate.CooldownEndByAction.Find(Intent.ActionRowId);
	if (CooldownEnd != nullptr && Now() < *CooldownEnd)
	{
		OutBlockReason = AnjiaoActionCfgIds::BlockCooldown;
		return false;
	}
	return true;
}

int64 UAnjiaoActionGateSubsystem::EvaluateCooldownEnd(FName ActionRowId, int64 StartSimSeconds) const
{
	// 冷却 = 间隔基准 × 比率合算（OPEN-0237 ✅：间隔=冷却、执行独立、乘法式成立）。
	// 间隔基准查 ACTION-INTERVAL-* 行（行 ID 约定：把 EXEC 替换为 INTERVAL [技术值]）。
	const FString IntervalId = ActionRowId.ToString().Replace(TEXT("ACT-EXEC-"), TEXT("ACT-INTERVAL-"));
	const FAnjiaoActionCfgRow* IntervalRow = Cfg.FindRow(FName(*IntervalId));
	checkf(IntervalRow != nullptr,
		TEXT("[Anjiao] API-INP-001 OPEN-0237/OPEN-0008: DT_ActionCfg 缺 ACTION-INTERVAL-* 行 '%s'（冷却基准禁猜值）"),
		*IntervalId);
	if (IntervalRow == nullptr) { return -1; } // 捕获态守卫

	// 比率合算唯一经 API-CHT-003（本模块永不自实现叠加）；收集攻击间隔 RATIO 贡献项（API-CLS-013）。
	TArray<FAnjiaoStackContribution> Items;
	if (ClsApi != nullptr)
	{
		const FAnjiaoStackContribution ClsRatio = ClsApi->GetAttackIntervalContribution();
		if (!ClsRatio.SourceId.IsNone())
		{
			Items.Add(ClsRatio);
		}
	}
	const int32 RatioPermille = AnjiaoStackRules::EvaluateStacks(Items).RatioProductPermille;
	// 冷却时长 = 基准 × 比率（千分比定点 floor）；装填计入冷却（ACTION-RELOAD-* 行）。
	// 间隔基准列 = 千分之一秒（内容导入批 [技术值]，承载 0.8–2.5s 小数）⇒ 先乘比率再除 1000 回模拟秒。
	int64 CooldownSeconds = (static_cast<int64>(IntervalRow->IntervalMillis) * RatioPermille) / 1000000;
	const FAnjiaoActionCfgRow* ExecRow = Cfg.FindRow(ActionRowId);
	if (ExecRow != nullptr && ExecRow->bIsAttack)
	{
		// 远程装填时长并入冷却（↑ 需/36b-weapons:220；装填与执行并行计时）。
		const FString ReloadId = ActionRowId.ToString().Replace(TEXT("ACT-EXEC-"), TEXT("ACT-RELOAD-"));
		const FAnjiaoActionCfgRow* ReloadRow = Cfg.FindRow(FName(*ReloadId));
		if (ReloadRow != nullptr)
		{
			CooldownSeconds += ReloadRow->ReloadSeconds;
		}
	}
	return StartSimSeconds + CooldownSeconds;
}

FAnjiaoActionQuote UAnjiaoActionGateSubsystem::BeginAction(const FAnjiaoActionIntent& Intent)
{
	FAnjiaoActionQuote Quote;
	const FAnjiaoActionCfgRow* ExecRow = Cfg.FindRow(Intent.ActionRowId);
	checkf(ExecRow != nullptr,
		TEXT("[Anjiao] API-INP-001 OPEN-0008/OPEN-0016: DT_ActionCfg 缺 ACTION-EXEC-* 行 '%s'（执行时长禁猜值）"),
		*Intent.ActionRowId.ToString());
	if (ExecRow == nullptr)
	{
		Quote.BlockReasonRowId = AnjiaoActionCfgIds::BlockUnknownRow;
		return Quote; // 捕获态守卫
	}

	FName BlockReason;
	if (!CheckAdmission(Intent, ExecRow, BlockReason))
	{
		Quote.bAllowed = false;
		Quote.BlockReasonRowId = BlockReason;
		return Quote; // 准入失败零写入
	}

	const int64 Start = Now();
	const EAnjiaoActionLockState OldState = LockStateAt(Start);

	// 写执行窗口（一次写死、中途不改写、不接受任何比率项）。
	Gate.ActiveActionRowId = Intent.ActionRowId;
	Gate.ExecEndSimSeconds = Start + ExecRow->ExecSeconds;
	Quote.ExecEndSimSeconds = Gate.ExecEndSimSeconds;

	// 冷却截止写入（OPEN-0237 ✅已决，C8）：攻击类动作写 CooldownEndByAction；反应类写 ReactionCooldownEnd。
	if (ExecRow->bIsReaction)
	{
		Gate.ReactionCooldownEndSimSeconds = EvaluateCooldownEnd(Intent.ActionRowId, Start);
		Quote.CooldownEndSimSeconds = Gate.ReactionCooldownEndSimSeconds;
	}
	else if (ExecRow->bIsAttack)
	{
		const int64 CooldownEnd = EvaluateCooldownEnd(Intent.ActionRowId, Start);
		Gate.CooldownEndByAction.FindOrAdd(Intent.ActionRowId) = CooldownEnd;
		Quote.CooldownEndSimSeconds = CooldownEnd;
	}

	// 站定需求位（远程攻击需站定；STAND-* 行豁免位）。
	Quote.bStandStillRequired = ExecRow->bIsAttack;

	// T1 next-due 重建（不落盘）。
	NextActionDue = Gate.ExecEndSimSeconds;

	// 锚点①：玩家发起攻击动作 ⇒ 进入战斗（门控自察，不经 API-INP-007）。
	if (ExecRow->bIsAttack)
	{
		RefreshCombatAnchor(Start);
	}

	Quote.bAllowed = true;
	EmitLockChanged(Intent.ActionRowId, OldState, EAnjiaoActionLockState::LOCKED, FName());
	return Quote;
}

void UAnjiaoActionGateSubsystem::EndAction()
{
	// 幂等：空闲态短路不发沿。
	if (Gate.ActiveActionRowId.IsNone())
	{
		return;
	}
	const FName ActionRowId = Gate.ActiveActionRowId;
	const int64 At = Now();
	Gate.ActiveActionRowId = FName();
	Gate.ExecEndSimSeconds = -1;
	NextActionDue = MAX_int64;
	EmitLockChanged(ActionRowId, EAnjiaoActionLockState::LOCKED, EAnjiaoActionLockState::IDLE, FName());
}

void UAnjiaoActionGateSubsystem::CancelAction(FName ReasonRowId)
{
	if (Gate.ActiveActionRowId.IsNone())
	{
		return; // 幂等短路
	}
	const FName ActionRowId = Gate.ActiveActionRowId;
	Gate.ActiveActionRowId = FName();
	Gate.ExecEndSimSeconds = -1;
	NextActionDue = MAX_int64;
	// 打断惩罚由动作的权威模块结算，门控不代扣（只清锁 + 发沿带理由）。
	EmitLockChanged(ActionRowId, EAnjiaoActionLockState::LOCKED, EAnjiaoActionLockState::IDLE, ReasonRowId);
}

// ============================================================ 只读读数（API-INP-003/004）

FAnjiaoActionLockReadout UAnjiaoActionGateSubsystem::GetActionLockReadout() const
{
	const int64 At = Now();
	FAnjiaoActionLockReadout Out;
	Out.State = LockStateAt(At);
	Out.ActiveActionRowId = Gate.ActiveActionRowId;
	Out.ExecEndSimSeconds = Gate.ExecEndSimSeconds;
	// 剩余比例千分比定点（派生现算；空闲 = 0）。
	if (Out.State == EAnjiaoActionLockState::LOCKED && Gate.ExecEndSimSeconds >= 0)
	{
		const FAnjiaoActionCfgRow* ExecRow = Cfg.FindRow(Gate.ActiveActionRowId);
		if (ExecRow != nullptr && ExecRow->ExecSeconds > 0)
		{
			const int64 Remaining = FMath::Max<int64>(0, Gate.ExecEndSimSeconds - At);
			Out.RemainingRatioPermille = static_cast<int32>((Remaining * 1000) / ExecRow->ExecSeconds);
		}
	}
	return Out;
}

FAnjiaoStandStillReadout UAnjiaoActionGateSubsystem::GetStandStillReadout() const
{
	const int64 At = Now();
	FAnjiaoStandStillReadout Out;
	Out.StandStillSinceSimSeconds = Gate.StandStillSinceSimSeconds;
	Out.bStandingStill = (Gate.StandStillSinceSimSeconds >= 0);
	const FAnjiaoActionCfgRow* StandRow = Cfg.FindRow(AnjiaoActionCfgIds::StandRanged);
	checkf(StandRow != nullptr,
		TEXT("[Anjiao] API-INP-004 OPEN-0008: DT_ActionCfg 缺 STAND-* 行（站定阈值禁猜值）"));
	if (StandRow != nullptr)
	{
		// 站定阈值列 = 千分之一秒（内容导入批 [技术值]，0.5s=500）⇒ 换算模拟秒比较。
		const int64 RequiredSeconds = static_cast<int64>(StandRow->StandThresholdMillis) / 1000;
		Out.RequiredDurationSimSeconds = RequiredSeconds;
		Out.bSatisfied = Out.bStandingStill && (At - Gate.StandStillSinceSimSeconds >= RequiredSeconds);
	}
	return Out;
}

TArray<EAnjiaoAdvantageSource> UAnjiaoActionGateSubsystem::CollectAdvantageSources(const FAnjiaoActionIntent& Intent) const
{
	TArray<EAnjiaoAdvantageSource> Out;
	// 只出「站定不足」一条已定理由（⛔OPEN-0024 其余来源留接缝不新造）；门控不掷骰。
	const FAnjiaoActionCfgRow* ExecRow = Cfg.FindRow(Intent.ActionRowId);
	if (ExecRow == nullptr || !ExecRow->bIsAttack)
	{
		return Out; // 非攻击动作不出站定理由
	}
	const FAnjiaoActionCfgRow* StandRow = Cfg.FindRow(AnjiaoActionCfgIds::StandRanged);
	if (StandRow != nullptr && StandRow->bExempt)
	{
		return Out; // 弩免站定（↑ OPEN-0191 ✅）
	}
	const FAnjiaoStandStillReadout Stand = GetStandStillReadout();
	if (!Stand.bSatisfied)
	{
		Out.Add(EAnjiaoAdvantageSource::STAND_SHORT);
	}
	return Out;
}

// ============================================================ 移动沿（API-INP-006）

void UAnjiaoActionGateSubsystem::ReportMovement(bool bMoving, FAnjiaoCellKey TargetCell)
{
	// 幂等：同一 bMoving 状态重复调用短路（不重写起点）。
	if (bMoving == bLastMoving)
	{
		return;
	}
	bLastMoving = bMoving;
	// 任何移动即重写站定起点为哨兵（重新起算）；停止则写当前绝对秒。门控不执行移动。
	Gate.StandStillSinceSimSeconds = bMoving ? -1 : Now();
}

// ============================================================ 战斗态（API-INP-005/007）

FAnjiaoCombatStateReadout UAnjiaoActionGateSubsystem::GetCombatStateReadout() const
{
	const int64 At = Now();
	FAnjiaoCombatStateReadout Out;
	Out.State = CombatStateAt(At);
	Out.SinceSimSeconds = Gate.CombatEntryAnchorSimSeconds;
	Out.bBlocksSave = (Out.State == EAnjiaoCombatState::IN_COMBAT);
	return Out;
}

void UAnjiaoActionGateSubsystem::ReportCombatAnchor(EAnjiaoCombatAnchorKind AnchorKind, int64 SourceInstanceId, int64 AtSimSeconds)
{
	// 锚点②③直调（门控零订阅）；幂等（同一 AtSimSeconds 重复调用短路）。
	if (AtSimSeconds == Gate.LastCombatAnchorSimSeconds)
	{
		return;
	}
	RefreshCombatAnchor(AtSimSeconds);
}

void UAnjiaoActionGateSubsystem::RefreshCombatAnchor(int64 AtSimSeconds)
{
	const EAnjiaoCombatState PrevState = CombatStateAt(AtSimSeconds);
	Gate.LastCombatAnchorSimSeconds = AtSimSeconds;
	if (PrevState == EAnjiaoCombatState::OUT_OF_COMBAT)
	{
		// 进入锚点（重甲持续战斗时长起算点）。
		Gate.CombatEntryAnchorSimSeconds = AtSimSeconds;
	}
	MaybeEmitCombatChanged(AtSimSeconds);
}

void UAnjiaoActionGateSubsystem::MaybeEmitCombatChanged(int64 AtSimSeconds)
{
	const EAnjiaoCombatState Current = CombatStateAt(AtSimSeconds);
	if (Current == LastPublishedCombatState)
	{
		return; // 态未变不发沿
	}
	FAnjiaoCombatStateChangedEvent Evt;
	Evt.OldState = LastPublishedCombatState;
	Evt.NewState = Current;
	Evt.AtSimSeconds = AtSimSeconds;
	LastPublishedCombatState = Current;
	CombatStateChangedSubscribers.Broadcast(Evt);
}

// ============================================================ [玩测脚手架] 诊断只读口（B69）

FString UAnjiaoActionGateSubsystem::PlaytestReadGateDiag() const
{
	// 转抄 Gate 面 + now + 近战冷却截止（零规则零写；定位起锁被拒理由用）。
	const int64 NowSec = Now();
	const int64* MeleeCooldown = Gate.CooldownEndByAction.Find(FName(TEXT("ACT-EXEC-ATTACK-MELEE")));
	return FString::Printf(
		TEXT("now=%lld active=%s execEnd=%lld meleeCooldownEnd=%lld standSince=%lld lastAnchor=%lld nextDue=%lld"),
		NowSec,
		Gate.ActiveActionRowId.IsNone() ? TEXT("(none)") : *Gate.ActiveActionRowId.ToString(),
		Gate.ExecEndSimSeconds,
		MeleeCooldown ? *MeleeCooldown : -999,
		Gate.StandStillSinceSimSeconds,
		Gate.LastCombatAnchorSimSeconds,
		NextActionDue);
}

// ============================================================ 事件与读档

void UAnjiaoActionGateSubsystem::EmitLockChanged(FName ActionRowId,
	EAnjiaoActionLockState OldState, EAnjiaoActionLockState NewState, FName ReasonRowId)
{
	FAnjiaoActionLockChangedEvent Evt;
	Evt.ActionRowId = ActionRowId;
	Evt.OldState = OldState;
	Evt.NewState = NewState;
	Evt.AtSimSeconds = Now();
	Evt.ReasonRowId = ReasonRowId;
	ActionLockChangedSubscribers.Broadcast(Evt);
}

void UAnjiaoActionGateSubsystem::RestoreFromSave(const FAnjiaoInpActionGate& InGate)
{
	// SEQ-LOAD L8 的 MOD-INP 份：整体回填；读档后无进行中动作（ExecEnd 存档时必为哨兵）。
	Gate = InGate;
	// next-due 现算重建（不落盘）；读档后从 IDLE 起。
	NextActionDue = Gate.ActiveActionRowId.IsNone() ? MAX_int64 : Gate.ExecEndSimSeconds;
	bLastMoving = (Gate.StandStillSinceSimSeconds < 0);
	LastPublishedCombatState = CombatStateAt(Now());
}

// ============================================================ 测试夹具

#if WITH_DEV_AUTOMATION_TESTS
void UAnjiaoActionGateSubsystem::InitializeForTest(FAnjiaoActionCfgView&& InCfg, UAnjiaoClockSubsystem* InClock)
{
	Cfg = MoveTemp(InCfg);
	Clock = InClock;
	Gate = FAnjiaoInpActionGate();
	NextActionDue = MAX_int64;
	LastPublishedCombatState = EAnjiaoCombatState::OUT_OF_COMBAT;
}
#endif