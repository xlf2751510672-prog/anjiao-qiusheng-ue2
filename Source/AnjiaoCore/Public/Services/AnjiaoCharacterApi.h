// Anjiao · IAnjiaoCharacterApi — MOD-CHR 契约接口（C4；30-CONTRACT/32 CG-ATTR 唯一落点的代码侧）。
// 接口在 AnjiaoCore（UINTERFACE），实现在 AnjiaoSim（UAnjiaoCharacterComponent）。
// 纪律：签名逐一照 32 §2；数值/阈值一律 ↑ INT-*，本接口零数值零规则。
// API-CHR-002 / 012 是纯静态函数，落 AnjiaoAttributeRules（便于免构造 Actor 单测全覆盖，GWT-CHR-01），
// 不在本实例接口内重复声明。002/012 之外的写入口副作用只有一项：改本模块 RUN-CHR-*（ARC-OWNERSHIP D-5）。
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Data/AnjiaoCharacterEnums.h"
#include "State/AnjiaoCharacterState.h"
#include "AnjiaoCharacterApi.generated.h"

/** EVT-CHR-001：压力跨档沿（唯一发布点 MOD-CHR；只发沿不发每帧，快进只发最终沿）。 */
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoPressureBandChangedSignature, const FAnjiaoPressureBandChangedEvent&);
/** EVT-CHR-002：休息结算完成（拿到 API-WRL-008 返回值之后发）。 */
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoRestSettledSignature, const FAnjiaoRestSettledEvent&);

UINTERFACE(BlueprintType)
class ANJIAOCORE_API UAnjiaoCharacterApi : public UInterface
{
	GENERATED_BODY()
};

class ANJIAOCORE_API IAnjiaoCharacterApi
{
	GENERATED_BODY()

public:
	// ---- 属性面 ----

	/** API-CHR-001：实时值 = 基础值经 FORM-STACK-01 求值（求值外包 MOD-CHT/API-CHT-003，C5 接缝）。 */
	virtual int32 GetAbilityScore(EAnjiaoAbility Attr) const = 0;

	/** API-CHR-003：改基础值（全工程唯一）；仅创建链 B15 与 MOD-CLS 成长分配可调。 */
	virtual void SetBaseAbilityScore(EAnjiaoAbility Attr, int32 Score, FName Reason) = 0;

	/** API-CHR-004：注入/撤销修改器（bRemove 撤销同 SourceId）；只入列表不判叠加（求值归 MOD-CHT）。 */
	virtual void ApplyAbilityModifier(EAnjiaoAbility Attr, int32 Delta, FName SourceId, bool bRemove) = 0;

	/** API-CHR-005：负重上限（只重量轨；VolumeTrack 恒 NOT_IMPLEMENTED，⛔OPEN-0133 体积轨）。 */
	virtual FAnjiaoCarryCapacity GetCarryCapacityKg() const = 0;

	/** API-CHR-013：AC 加值来源（只出来源不求和；合计归 MOD-CHT；未登记≠0）。 */
	virtual FAnjiaoArmorClassInputs GetArmorClassInputs() const = 0;

	/** API-CHR-014：成长可分配点 += Delta（唯一 writer MOD-CHR；不自动落到属性；量走 DT_ClassCfg ⛔OPEN-0008）。 */
	virtual void GrantDistributablePoints(int32 Delta, FName CauseId) = 0;

	/** API-CHR-015：金币 += Delta（唯一写入口；钳≥0；扣减致负断言不静默钳 0）。 */
	virtual double ApplyGoldDelta(double Delta, FName CauseId) = 0;

	/** API-CHR-015 余额读数（只读；交易/保费前置验足额用，C11 兑现「读 API-CHR-015 余额读数」）。 */
	virtual double GetGoldBalance() const = 0;

	/** API-CHR-016：短休消耗一颗生命骰（剩余=等级−已用 现算；不足→失败零副作用；恢复经 API-CHT-005 C5 接缝）。 */
	virtual FAnjiaoHitDieOutcome SpendHitDie() = 0;

	/** API-CHR-016：长休回满生命骰（HitDiceSpent=0，幂等）。 */
	virtual void ResetHitDice() = 0;

	// ---- 三大压力面 ----

	/** API-CHR-006：压力读数（当前值/派生上限/派生档；越界断言不自动钳制）。 */
	virtual FAnjiaoPressureReadout GetPressureReadout(EAnjiaoPressureId PressureId) const = 0;

	/** API-CHR-007：全工程唯一压力闸门出口（效果位；缺行启动断言报行 ID，不回退全不阻断）。 */
	virtual FAnjiaoPressureEffects GetPressureEffects() const = 0;

	/** API-CHR-008：饥饿增减（钳 [0,上限] 唯一允许钳制；CauseId 空断言；日封顶/长休倍率归 DAILY 不在此重复）。 */
	virtual int32 ApplyHungerDelta(int32 Delta, FName CauseId) = 0;

	/** API-CHR-009：体力扣减（Delta≤0 断言；恢复不经函数，由 JOB-PRESSURE-TICK 驱动）。 */
	virtual int32 SpendVigor(int32 Delta, FName CauseId) = 0;

	/** API-CHR-010：理智贡献入池（只入列表不直改理智值；同 SourceId 的 SUSTAINED 幂等；Mode 不一致断言）。 */
	virtual void AddSanityContribution(const FAnjiaoSanityContribution& Contribution) = 0;

	/** API-CHR-011：按 SourceId 撤销理智贡献，返回移除条数（幂等，重复撤销返回 0 不报错）。 */
	virtual int32 RevokeSanityContributions(FName SourceId) = 0;

	/** API-CHR-DAILY：日结算（SEQ-DAILY-TICK S4 唯一调用；AnchorSimSeconds 幂等；扣代谢+清当期理智日增用量）。 */
	virtual void DailySettlement(int64 AnchorSimSeconds) = 0;

	/**
	 * SEQ-REST 休息入口（C12；50-SEQ/57 唯一权威步序，MOD-CHR 是发起方与 EVT-CHR-002 唯一发布点）。
	 * 短休 S1~S6 / 长休 L1~L9：前置校验（战斗态/设施）→ API-WRL-008 快进 → 恢复 → 生命骰 →
	 * 直调 API-CLS-011 + API-MGC-005 长休批量 → EVT-CHR-002 恰一次（增益/专注清空沿用 MGC 既有订阅）→ RequestSave。
	 * 准入失败零副作用（不静默降级为短休，GWT-REST-05）；链内零 Flush（I-R7）。
	 */
	virtual FAnjiaoRestOutcome RequestRest(EAnjiaoRestKind RestKind, bool bSpendHitDie) = 0;

	// ---- 事件订阅口（订阅方不得用查询做沿检测，ARC-TICK GWT-TICK-03 同类违例） ----
	virtual FAnjiaoPressureBandChangedSignature& OnPressureBandChanged() = 0;
	virtual FAnjiaoRestSettledSignature& OnRestSettled() = 0;
};