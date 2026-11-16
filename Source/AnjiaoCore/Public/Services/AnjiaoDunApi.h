// Anjiao · MOD-DUN 契约接口（C11；定义体唯一落点 30-CONTRACT/38 DUN 半边，本头只切签名）。
// 接口声明只在 AnjiaoCore、实现只在 AnjiaoSim（UAnjiaoDungeonSubsystem，World 级）、注入点唯一装配根（D-7）。
// 纯虚接口跨模块不加 ANJIAOCORE_API（同 C7/C10 手法，避 dllimport 链接错）。
// 纪律（ADR-S-0020）：零新 JOB-*/EXP-*（实例入场事件驱动、四路随各权威 tick、掉落击杀驱动、死亡 EVT-CHT-002 驱动）；
//   零自掷骰（种子 GENERATION / 掉落 LOOT / 死亡丢物 SAMPLING，均经 API-CHT-DIE，INV-01）；
//   零金币字段（经 API-CHR-015）；零 HP 直写（扣减 API-CHT-DAMAGE / 治疗 API-CHT-005，INV-02）；
//   零 RUN-ITEM-* 赋值（战利品经 API-ITEM-001/002）；零 AcquiredUniqueRowIds 赋值（writer MOD-ITEM）；
//   零 SpawnActor（袭击队已移除 ADR-S-0019 D-4）；零 EVT-ECON-003 消费；零战斗态自持（只读 API-INP-005）；
//   零四路压力单路数值（只组合 API-WRL-001/API-CHR-006/API-ITEM-005/MOD-FOOD 读数）；零写盘（MOD-SAV）；
//   掉落唯一数值源 TYP-CREATURE-ROW.Drops（不建第二份概率/件数，R1）；先攻零节点（OPEN-0235）。
#pragma once

#include "CoreMinimal.h"
#include "State/AnjiaoDungeonState.h"

// ---- 三条 EVT-DUN-* 订阅口（发布点唯一 UAnjiaoDungeonSubsystem；只发事实沿，载荷不落盘） ----
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoDunEnteredSignature, const FAnjiaoDunEnteredEvent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoDunExtractedSignature, const FAnjiaoDunExtractedEvent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoDunDeathSignature, const FAnjiaoDunDeathEvent&);

/**
 * IAnjiaoDunApi — API-DUN-001~008（38 §4）。
 * 失败语义统一：缺行/非法参数 → Development 断言报号（禁回退默认，L3）；
 * 前置不成立 → 返回失败 + 零副作用（原子）。保险定价已决写实（OPEN-0203 ✅）；生成规模 ⛔OPEN-0008。
 */
class IAnjiaoDunApi
{
public:
	virtual ~IAnjiaoDunApi() = default;

	/**
	 * API-DUN-001：进入地牢（掷种子/生成实例/收固定保费/登记装备险）。非幂等。
	 * 经 API-CHT-DIE GENERATION 域掷 InstanceSeed → 写实例（bActive/CurrentLayer=1/房间/撤离点/入场时刻）→
	 * 经 API-CHR-015 扣生命险固定部分（200/涨价 300，查 API-DUN-008）→ 写保险（登记件≤2）→ 发 EVT-DUN-001 →
	 * 经 API-SAV-001 RequestSave（进出地牢自动存档②）。远征中再入/金币不足/登记件>2 → 拒绝零副作用。
	 * GEN / ROOM / EXIT 行组缺行 → SEQ-BOOT 断言报 OPEN-0008。
	 */
	virtual FAnjiaoDunEnterOutcome EnterDungeon(TConstArrayView<int64> InsuredEquipmentIds) = 0;

	/** API-DUN-002：实例读数（层序/四路压力派生/可否撤离）。幂等无副作用；四路只组合不造数值。 */
	virtual FAnjiaoDunReadout GetDungeonReadout() const = 0;

	/**
	 * API-DUN-003：主动撤离判定（保留全部已带出/无额外损失）。非幂等。
	 * 守卫 bActive ∧ 存在开放撤离点 ∧ 非战斗态（API-INP-005）→ 调 API-DUN-005 结算比例 →
	 * 写 bActive=false/清实例 → 发 EVT-DUN-002 → 经 API-SAV-001 RequestSave。
	 * 无开放撤离点/战斗态 → 失败零副作用（远征继续）。
	 */
	virtual FAnjiaoDunExtractOutcome Extract() = 0;

	/**
	 * API-DUN-004：死亡结算（三层容错 + 简单三选一，全转交）。非幂等；同一死亡沿只调一次（SEQ-EXTRACT 守卫）。
	 * 硬核：生命险已买 ⇒ API-CHT-005 回满 + API-DUN-005（未带出=0/固定不退）+ 写涨价窗口（API-WRL-007，2 游戏日）+
	 *   未参保战利品经 API-ITEM-002 丢失；耗尽/未买 ⇒ API-SAV-009 MarkTerminated。
	 * 简单：LOAD_RECENT⇒API-SAV-004 / CONTINUE_IN_PLACE⇒API-CHT-005 回满 + API-CHR-015 扣递增%金币 +
	 *   API-ITEM-002 随机丢 1 件（API-CHT-DIE SAMPLING）/ RETURN_MENU⇒回主菜单。发 EVT-DUN-003。
	 */
	virtual FAnjiaoDeathOutcome ResolveDeath(EAnjiaoDeathChoice Choice) = 0;

	/**
	 * API-DUN-005：保险结算（按实际带出基准价值补收比例）。非幂等；同一远征只结算一次。
	 * 现算收益基数（实际带出 BaseValueGold 之和，非卖价；含金币；死亡未带出=0）→ 生命险 round(×13%) +
	 * 装备险 round(×8%/15% 按件数) → 经 API-CHR-015 扣比例 → 参保装备保留/清登记。
	 * 金币不足 → 失败报号（不静默欠费，固定入场已收）；非远征态 → 断言。
	 */
	virtual FAnjiaoInsuranceSettleOutcome SettleInsurance() = 0;

	/**
	 * API-DUN-006：掉落消费（兑现占位名 API-DUN-LOOT，经 API-CHT-DIE LOOT 域）。非幂等。
	 * 读 TYP-CREATURE-ROW.Drops（唯一数值源）→ 逐条经 API-CHT-DIE LOOT 掷骰（d100≤N，100% 必掉）→
	 * 命中经 API-ITEM-001 入包（唯一装备经 AcquiredUniqueRowIds 去重，MOD-ITEM writer）→ 推进 ExhaustedNodes（只增不减）。
	 * NodeKey 已耗尽 → 短路返回空（不补刷）；Drops 缺行 → 断言报号。不建第二份概率/件数（R1）。
	 */
	virtual FAnjiaoLootOutcome ConsumeLoot(FName CreatureRowId, FName NodeKey) = 0;

	/**
	 * API-DUN-007：层首通登记（一次性 XP 经 API-CLS-002 GrantXpOnce）。幂等。
	 * 守卫 bActive ∧ 该层房间全 bCleared → GrantXpOnce(SourceRowId, LayerKey) → 追加 DungeonFirstClearKeys。
	 * 键已在集内 ⇒ 零授予零写入返回 false；该层未全清 ⇒ false 零副作用；LayerKey 空 ⇒ 断言。
	 */
	virtual bool RegisterFirstClear(FName LayerKey) = 0;

	/**
	 * API-DUN-008：保险报价（固定 200/300 + 比例派生）。幂等无副作用；任意时刻可报价。
	 * 固定部分查 DeathSurchargeDeadlineSimSeconds（窗口内 300 否则 200）；比例按预估基数（入场前基数=0 只报固定）。
	 */
	virtual FAnjiaoInsuranceQuote QuoteInsurance(int32 InsuredCount) const = 0;

	// ---- 事件订阅口（订阅方禁止轮询自己做沿检测） ----

	/** EVT-DUN-001：进入地牢沿（每次入场恰一次）。 */
	virtual FAnjiaoDunEnteredSignature& OnDungeonEntered() = 0;

	/** EVT-DUN-002：撤离完成沿（每次撤离恰一次）。 */
	virtual FAnjiaoDunExtractedSignature& OnDungeonExtracted() = 0;

	/** EVT-DUN-003：地牢死亡沿（每次死亡恰一次）。 */
	virtual FAnjiaoDunDeathSignature& OnDungeonDeath() = 0;
};