// Anjiao · MOD-INP 门控契约接口（C8 实装 30-CONTRACT/40；API-INP-001~007 + EVT-INP-001/002）。
// 纯虚接口跨模块不加 ANJIAOCORE_API（同 C7 IAnjiaoSaveBridge 手法，避 dllimport 链接错）。
// 实现唯一在 AnjiaoSim（UAnjiaoActionGateSubsystem）；注入点唯一在装配根 AnjiaoGame（D-7）。
// 采集侧（AnjiaoPresentation）经本接口反向调进来，零 RUN-* 写、零 API 实现（ADR-S-0003 D-1）。
// 纪律：门控只判「能不能／够不够」，零骰子/零 HP 写/零代扣体力（INV-01/02）；
//       执行窗口恒定不接受比率项（加速只缩冷却，OPEN-0237 ✅已决）；战斗态完整判据三锚点 + 脱战（OPEN-0238 ✅）。
#pragma once

#include "CoreMinimal.h"
#include "Data/AnjiaoProgressionEnums.h"
#include "State/AnjiaoInputState.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoActionLockChangedSignature, const FAnjiaoActionLockChangedEvent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoCombatStateChangedSignature, const FAnjiaoCombatStateChangedEvent&);

class IAnjiaoInputApi
{
public:
	virtual ~IAnjiaoInputApi() = default;

	// ---- 动作准入与执行窗口（40 §2.1） ----

	/** API-INP-001：准入 + 写执行窗口（一次写死、中途不改写）。已持锁重复调用一律拒绝（不排队/不覆盖/不延长）。 */
	virtual FAnjiaoActionQuote BeginAction(const FAnjiaoActionIntent& Intent) = 0;

	/** API-INP-002：到点解锁（只由 T1 JOB-ACTION-TICK 调）。幂等（空闲态短路不发沿）。 */
	virtual void EndAction() = 0;

	/** API-INP-002：打断清锁（理由行 ID 进载荷；打断惩罚由权威模块结算，门控不代扣）。幂等。 */
	virtual void CancelAction(FName ReasonRowId) = 0;

	// ---- 只读读数（40 §2.2） ----

	/** API-INP-003：动作锁定读数（态与剩余比例现算，千分比定点；零写入）。 */
	virtual FAnjiaoActionLockReadout GetActionLockReadout() const = 0;

	/** API-INP-004：站定读数（bSatisfied 派生；边界 ⛔OPEN-0024）。 */
	virtual FAnjiaoStandStillReadout GetStandStillReadout() const = 0;

	/** API-INP-004：优劣势来源（只出「站定不足」一条已定理由 STAND_SHORT；门控不掷骰）。 */
	virtual TArray<EAnjiaoAdvantageSource> CollectAdvantageSources(const FAnjiaoActionIntent& Intent) const = 0;

	/** API-INP-006：移动沿回报（任何移动即重写站定起点；不执行移动、不写角色位置）。幂等。 */
	virtual void ReportMovement(bool bMoving, FAnjiaoCellKey TargetCell) = 0;

	// ---- 战斗态（40 §2.3，完整判据 ✅OPEN-0238） ----

	/** API-INP-005：战斗态唯一出口（三锚点进入 + 最后锚点后脱战；API-SAV-007 唯一闸门消费方）。零落盘。 */
	virtual FAnjiaoCombatStateReadout GetCombatStateReadout() const = 0;

	/** API-INP-007：受击/索敌锚点直调（门控零订阅；锚点①攻击由门控自察，不经本入口）。幂等。 */
	virtual void ReportCombatAnchor(EAnjiaoCombatAnchorKind AnchorKind, int64 SourceInstanceId, int64 AtSimSeconds) = 0;

	// ---- 事件订阅口（40 §3；唯一发布点门控侧） ----

	/** EVT-INP-001：每次态变恰一条（IDLE↔LOCKED 跨态沿）。 */
	virtual FAnjiaoActionLockChangedSignature& OnActionLockChanged() = 0;

	/** EVT-INP-002：战斗态跨沿恰一条。 */
	virtual FAnjiaoCombatStateChangedSignature& OnCombatStateChanged() = 0;
};