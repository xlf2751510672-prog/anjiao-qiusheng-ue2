// Anjiao · MOD-CHT 契约访问口（C5 实装 30-CONTRACT/33 CG-DICE 的 API-CHT-* 与 EVT-CHT-*）。
// 接口在 AnjiaoCore、实现在 AnjiaoSim（B-1）；装配根唯一绑定（D-7）：
//   World 域 id = "CombatDice"（骰子服务，非 UObject，ARC-RNG 1.1；经 ResolveWorldApiShared 取）
//   World 域 id = "CombatService"（战斗子系统，持可伤组件登记与攻击解析）
// API-CHT-001/002/003 是静态纯函数，落 AnjiaoStackRules（免构造 Actor 单测全覆盖，GWT-CHT-01），
// 不在本实例接口内重复声明。004/005/DAMAGE 在 Actor 级 UAnjiaoDamageableComponent（IAnjiaoDamageableApi）。
// 纪律：数值/阈值一律 ↑ INT-* 或走 DT_CombatCfg；本接口零数值零规则。
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "State/AnjiaoCombatState.h"
#include "AnjiaoCombatApi.generated.h"

/** EVT-CHT-001：伤害结算完成（唯一发布点 MOD-CHT 管线末步；每次结算恰发一条，含快进）。 */
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoDamageResolvedSignature, const FAnjiaoDamageResolved&);
/** EVT-CHT-002：HP 跨零沿（唯一发布点 API-CHT-005；只发沿不发死亡结论）。 */
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoHpZeroCrossedSignature, const FAnjiaoHpZeroCrossEvent&);

// ============================================================ API-CHT-DIE（非 UObject 服务接口）

/**
 * IAnjiaoDiceApi — API-CHT-DIE 唯一随机入口（INV-01；ARC-RNG）。
 * 非 UObject（服务对象不进 GC/不出现在 .uasset）；宿主 UAnjiaoCombatSubsystem 持 TSharedRef。
 * 线程亲和：游戏逻辑线程（ARC-RNG 1.4，非游戏线程调用断言）；零锁。
 */
class ANJIAOCORE_API IAnjiaoDiceApi
{
public:
	virtual ~IAnjiaoDiceApi() = default;

	/**
	 * API-CHT-DIE：Roll(Expr, Domain)。非幂等（消耗该域流水一步 = 实际掷出颗数）。
	 * 前置：Expr 由调用方从内容表读出（服务不查表）；Count≥1、Faces≥2、Domain 成员，否则断言。
	 * BaseSeed 未注入 → 断言（禁引擎默认种子，SEQ-BOOT 责任）。
	 * 优劣势 = 双骰取高/取低（全工程仅此一处）；载荷回传自然值与逐骰明细。
	 */
	virtual FAnjiaoDiceResult Roll(const FAnjiaoDiceExpr& Expr, EAnjiaoRngDomain Domain) = 0;

	/** RUN-RNG-STREAMS 只读面（C7 存档汇总 / 判据用；唯一 writer 仍是 Roll 内部进位）。 */
	virtual const FAnjiaoRngStreams& GetStreams() const = 0;

	/** 注入 BaseSeed（新档创建 B15 / 读档恢复 C7 / 单测显式传入；只准一次，重复注入断言）。 */
	virtual void InjectBaseSeed(int64 Seed) = 0;

	/** 读档恢复流水（C7：BaseSeed + DrawsUsed 整体恢复；禁止重放历史抽取）。 */
	virtual void RestoreStreams(const FAnjiaoRngStreams& Streams) = 0;
};

// ============================================================ API-CHT-004/005/DAMAGE（Actor 级）

UINTERFACE(BlueprintType)
class ANJIAOCORE_API UAnjiaoDamageableApi : public UInterface
{
	GENERATED_BODY()
};

/**
 * IAnjiaoDamageableApi — 可伤组件契约（玩家/随从/怪物/可破坏设施各一份，UAnjiaoDamageableComponent 实现）。
 * RUN-CHT-VITALS / RUN-CHT-MITIGATIONS 唯一 writer（ARC-OWNERSHIP D-5）。
 */
class ANJIAOCORE_API IAnjiaoDamageableApi
{
	GENERATED_BODY()

public:
	/**
	 * API-CHT-004：注入减免（同 (Type,Category) 取代并换新决胜键；食物/种族渠道拒绝——枚举无成员即断言）。
	 * INTERNAL_FAILURE 不可注入（61 §2.4：注入即断言）；FLAT_REDUCE 首版空集（注入即断言报 OPEN-0226）。
	 * 只写注入集合，不改 HP、不判倍率。
	 */
	virtual void InjectMitigation(const FAnjiaoMitigationEntry& Entry) = 0;

	/** API-CHT-004：按 SourceId 撤销，返回移除条数（幂等，不存在返回 0 不报错）。 */
	virtual int32 RevokeMitigation(FName SourceId) = 0;

	/**
	 * API-CHT-005：HP 有符号 apply（扣减侧唯一合法调用方 = API-CHT-DAMAGE；治疗侧 B5/B8/B11/B13/休息）。
	 * MaxHp 每次现算（经上限解析器 + API-CHT-003）；结果钳 [0, MaxHp]；跨零发 EVT-CHT-002。
	 * CauseId 空 → 断言；上限下调致越界 → 断言报 OPEN-0227，不静默截断。
	 */
	virtual int32 ApplyHpDelta(int32 Delta, FName CauseId) = 0;

	/**
	 * API-CHT-DAMAGE：唯一伤害管线（六步同步纯链，INV-02）。命中判定已由 API-CHT-006 为真（不重掷不复判）；
	 * 多目标由发起方逐个调用（入口内不扇出）。对已归零目标 → 记警告返回零结果，不判死亡。
	 */
	virtual FAnjiaoDamageResolved ApplyDamage(const FAnjiaoDamageRequest& Request) = 0;

	/** RUN-CHT-VITALS 只读面（C7 存档汇总 / 判据用）。 */
	virtual const FAnjiaoVitals& GetVitals() const = 0;

	/** RUN-CHT-MITIGATIONS 只读面。 */
	virtual const FAnjiaoMitigations& GetMitigations() const = 0;

	/** 当前 HP 读数（派生查询，不落盘第二份）。 */
	virtual int32 GetCurrentHp() const = 0;

	/** MaxHp 现算（上限解析器未绑定 → 断言报 OPEN-0225；不落盘）。 */
	virtual int32 GetMaxHp() const = 0;

	// ---- 事件订阅口（订阅方禁止轮询 HP 做沿检测） ----
	virtual FAnjiaoDamageResolvedSignature& OnDamageResolved() = 0;
	virtual FAnjiaoHpZeroCrossedSignature& OnHpZeroCrossed() = 0;
};

// ============================================================ API-CHT-006（World 级战斗服务）

UINTERFACE(BlueprintType)
class ANJIAOCORE_API UAnjiaoCombatApi : public UInterface
{
	GENERATED_BODY()
};

/**
 * IAnjiaoCombatApi — 战斗服务契约（UAnjiaoCombatSubsystem 实现，World 级）。
 * API-CHT-006 攻击骰解析：命中 + 暴击档 + 伤害骰转交管线（本函数不写 HP）。
 */
class ANJIAOCORE_API IAnjiaoCombatApi
{
	GENERATED_BODY()

public:
	/**
	 * API-CHT-006：ResolveAttack(Intent)。非幂等（消耗 COMBAT 域流水）。
	 * 按需求层已决五条（ADR-0028 第 4 条）：nat20 自动命中且暴击 / 暴击范围查 CRIT-* 行 /
	 * 暴击伤害骰数 ×2 固定加值不翻 / bForcedCritSource 仍过命中 / nat1 仅失手（大失误已作废）。
	 * CRIT-* 缺行 → 断言报 OPEN-0008，禁按任何默认口径继续跑（GWT-CHT-07）。
	 * 攻击者/目标按行 ID + 实例号定位（注册表）；未登记 → 断言（不猜）。
	 */
	virtual FAnjiaoAttackResolution ResolveAttack(const FAnjiaoAttackIntent& Intent) = 0;
};