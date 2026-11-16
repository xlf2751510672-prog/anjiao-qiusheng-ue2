// Anjiao · MOD-MGC 契约接口（C10；定义体唯一落点 30-CONTRACT/36 MGC 半边，本头只切签名）。
// 接口声明只在 AnjiaoCore、实现只在 AnjiaoSim（UAnjiaoMagicSubsystem，World 级）、注入点唯一装配根（D-7）。
// 纯虚接口跨模块不加 ANJIAOCORE_API（同 C7 IAnjiaoSaveBridge 手法，避 dllimport 链接错）。
// API-MGC-001/002 是静态纯函数，落 AnjiaoMagicRules（免构造 World 单测，GWT-MGC-09），不在本接口重复声明。
// 纪律：零新 JOB-*（冷却/恢复/增益到期走 EXP-COOLDOWN/EXP-RECOVERY/EXP-BUFF 三类）；
//       零随机自掷/零 HP 写（INV-01/02）；零叠加求值（唯一 API-CHT-003，GWT-MGC-04）；
//       压力闸门唯一 API-CHR-007、压力写唯一 API-CHR-008/009/010；战斗态只读 API-INP-005（不自持）；
//       RUN-CHR-*/RUN-CHT-*/RUN-CLS-* 零赋值；MOD-CLS 不反向依赖（ADR-S-0016 D-8）；
//       存「已用」不存「剩余」（ADR-S-0017 D-1）；零先攻节点（OPEN-0235）；升环零入口（OPEN-0240）。
#pragma once

#include "CoreMinimal.h"
#include "State/AnjiaoMagicState.h"

// ---- 四条 EVT-MGC-* 订阅口（发布点唯一 UAnjiaoMagicSubsystem；只发事实沿，载荷不落盘） ----
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoSpellCastSignature, const FAnjiaoSpellCastEvent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoConcentrationChangedSignature, const FAnjiaoConcentrationChangedEvent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoBuffChangedSignature, const FAnjiaoBuffChangedEvent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoSlotRecoveredSignature, const FAnjiaoSlotRecoveredEvent&);

/**
 * IAnjiaoMgcApi — API-MGC-003~015（36 §2；001/002 静态纯函数在 AnjiaoMagicRules）。
 * 失败语义统一：缺行/非法参数 → Development 断言报号（禁止回退默认法术位表，L3）；
 * 前置不成立 → 返回 false/拒绝 + 零副作用（原子，不半扣）。
 */
class IAnjiaoMgcApi
{
public:
	virtual ~IAnjiaoMgcApi() = default;

	// ---- 检定与资源面（36 §2.1） ----

	/** API-MGC-003：法术位/记忆/类别只读读数（全派生；SLOT-CAP-* 缺行断言报 OPEN-0008/0021）。 */
	virtual FAnjiaoSpellSlotReadout GetSpellSlotReadout() const = 0;

	/** API-MGC-004：法术位消耗唯一写入口（SpentSlots[环]++；戏法 Ring=0 短路 true 不写）。 */
	virtual bool SpendSlot(int32 Ring, FName SpellRowId) = 0;

	/** API-MGC-005：恢复完成唯一入口（EXP-RECOVERY 回调；SpentSlots[环]-- + 发 EVT-MGC-004）。 */
	virtual FAnjiaoSlotRecoveryOutcome SettleSlotRecovery(int32 Ring) = 0;

	/** API-MGC-006：显式恢复请求（查闸门 + 扣饥饿 + 投 EXP-RECOVERY；串行低→高，OPEN-0242 已决）。 */
	virtual bool RequestSlotRecovery(int32 Ring) = 0;

	/** API-MGC-007：记忆法术整批写（容量校验 + 窗口守卫＝非战斗 ∧ 未专注，OPEN-0243 已决；原子）。 */
	virtual bool SetMemorizedSpells(TConstArrayView<FName> SpellRowIds) = 0;

	// ---- 施法与专注面（36 §2.2） ----

	/** API-MGC-008：专注只读读数（态由 ConcentrationSpellRowId 派生，零落盘状态位）。 */
	virtual FAnjiaoConcentrationReadout GetConcentrationReadout() const = 0;

	/** API-MGC-009：施法准入纯报价（已记忆 ∧ 法术位 ∧ 冷却 ∧ 闸门 ∧ 体力 ∧ 门控；零副作用）。 */
	virtual FAnjiaoCastQuote QuoteCast(FName SpellRowId, int64 TargetInstanceId) const = 0;

	/** API-MGC-010：施法编排唯一入口（起锁 → 扣位 → 扣体力 → 投冷却 → 替换专注 → 转交效果 → 发沿；原子）。 */
	virtual FAnjiaoCastOutcome CastSpell(FName SpellRowId, int64 TargetInstanceId) = 0;

	/** API-MGC-011：解除类法术入口（疾病态本体归 B8/内容批次，本组只调解除；无病返回零副作用）。 */
	virtual FAnjiaoDiseaseDispel DispelDisease(int64 TargetInstanceId, FName SpellRowId) = 0;

	// ---- 增益位面（36 §2.3；法术与料理/消耗品共用） ----

	/** API-MGC-012：增益唯一入料口（三独立槽同槽顶替 + 法术列表；MEAL 抗性拒绝；空请求短路不清 buff）。 */
	virtual bool ApplyBuff(FName BuffRowId, EAnjiaoBuffSource SourceKind, FName SourceId, int64 ExpireSimSeconds) = 0;

	/** API-MGC-013：按 SourceId 撤销（幂等，不存在返回 0；撤到期项）。 */
	virtual int32 RevokeBuff(FName SourceId) = 0;

	/** API-MGC-014：增益位只读读数（三槽 + 法术列表 + 逐条剩余派生）。 */
	virtual FAnjiaoBuffReadout GetBuffReadout() const = 0;

	/** API-MGC-015：活跃增益贡献项收集（只收集不求值；合算唯一 API-CHT-003，GWT-MGC-04）。 */
	virtual TArray<FAnjiaoStackContribution> GetBuffContributions() const = 0;

	// ---- 日结算面（50-SEQ/53 S2 的 MGC 半边：冷却/增益到期对账） ----

	/** API-MGC-DAILY：到期对账补算（走同一到期回调入口，不是第二条结算路径）。Anchor 幂等。 */
	virtual void DailySettlement(int64 AnchorSimSeconds) = 0;

	// ---- 事件订阅口（订阅方禁止轮询 SpentSlots/ExpireSimSeconds 自己做沿检测） ----

	/** EVT-MGC-001：施放沿（不带结算结果）。 */
	virtual FAnjiaoSpellCastSignature& OnSpellCast() = 0;

	/** EVT-MGC-002：专注变化沿（替换/中断/清空；替换只发最终一条）。 */
	virtual FAnjiaoConcentrationChangedSignature& OnConcentrationChanged() = 0;

	/** EVT-MGC-003：增益变化沿（注入/撤销/到期逐项各发一条）。 */
	virtual FAnjiaoBuffChangedSignature& OnBuffChanged() = 0;

	/** EVT-MGC-004：恢复完成沿（逐项各发一条）。 */
	virtual FAnjiaoSlotRecoveredSignature& OnSlotRecovered() = 0;
};