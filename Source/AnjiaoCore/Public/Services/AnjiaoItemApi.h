// Anjiao · MOD-ITEM 契约接口（C6；定义体唯一落点 30-CONTRACT/34，本头只切签名）。
// 接口声明只在 AnjiaoCore、实现只在 AnjiaoSim（UAnjiaoItemSubsystem，World 级）、注入点唯一装配根（D-7）。
// 纪律：零 JOB-*（全部同步纯链，定时项投 MOD-WRL 到期队列）；调用方只报原因不报数值（011 唯一耐久 writer）；
// 上限只经 API-CHR-005 原样转交（005 禁复算）；合算全外包（013 只产出贡献项，不求和不比阈值）。
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Data/AnjiaoItemEnums.h"
#include "Data/AnjiaoCombatEnums.h"
#include "State/AnjiaoItemState.h"
#include "AnjiaoItemApi.generated.h"

// ---- 五条 EVT-ITEM-* 订阅口（发布点唯一 UAnjiaoItemSubsystem；只发沿，载荷不落盘） ----
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoDuraBandChangedSignature, const FAnjiaoDuraBandChangedEvent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoEncumbranceBandChangedSignature, const FAnjiaoEncumbranceBandChangedEvent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoEquipChangedSignature, const FAnjiaoEquipChangedEvent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoItemExpiredSignature, const FAnjiaoItemExpiredEvent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoProjectileSpentSignature, const FAnjiaoProjectileSpentEvent&);

UINTERFACE()
class UAnjiaoItemApi : public UInterface
{
	GENERATED_BODY()
};

/**
 * IAnjiaoItemApi — API-ITEM-001~020（34 §2）。
 * 失败语义统一：缺行/非法参数 → Development 断言报号（禁止静默截断/回退默认）；
 * 结构性校验不过 → 返回失败原因 ID 不写表（006/007/008/020）。
 */
class IAnjiaoItemApi
{
	GENERATED_BODY()

public:
	// ---- 容器三入口（001~003） ----

	/** API-ITEM-001：建实例、发号、入容器；可合并时返回既有实例号。RowId/容器缺行、Quantity<1 断言。 */
	virtual int64 AcquireItem(FName RowId, int32 Quantity, EAnjiaoQuality Quality, FName ContainerRowId) = 0;

	/** API-ITEM-002：按件数扣减（丢弃/消耗路径，与损毁不同路）；返回实际移除数。 */
	virtual int32 RemoveItem(int64 InstanceId, int32 Count, FName ReasonRowId) = 0;

	/** API-ITEM-003：容器间搬移（含腰带挂载位）。 */
	virtual bool MoveItem(int64 InstanceId, FName FromContainer, FName ToContainer, int32 Count) = 0;

	// ---- 堆叠键（004，全库唯一实现；纯查询） ----

	/** API-ITEM-004：键 = (RowId, Quality, DuraState)；三段组成从 STACK-KEY-* FLAG 行读入。 */
	virtual FAnjiaoStackKey GetStackKey(int64 InstanceId) const = 0;

	/** API-ITEM-004：可否同堆（不同 RowId 返回假即可，不断言）。 */
	virtual bool CanStackWith(int64 A, int64 B) const = 0;

	// ---- 负重读数（005；上限原样转交 API-CHR-005，禁复算） ----

	virtual FAnjiaoEncumbranceReadout GetEncumbranceReadout() const = 0;

	/**
	 * 唯一清单只读口（C11；RUN-UNIQUE-MARKS.AcquiredUniqueRowIds，writer MOD-ITEM，ADR-S-0020 D-6）。
	 * MOD-DUN 掉落去重只读它（全存档限 1 件）；入包登记/守卫唯一在 API-ITEM-001。
	 */
	virtual const TArray<FName>& GetAcquiredUniqueRowIds() const = 0;

	/**
	 * 实例清单只读口（C11；RUN-ITEM-INSTANCE 逐件事实，writer MOD-ITEM）。
	 * MOD-ECON 卖出验件 / MOD-DUN 收益基数与死亡丢物只读它；返回 const 引用零可写入口。
	 */
	virtual const FAnjiaoItemInstances& GetItemInstances() const = 0;

	// ---- 槽位与穿脱（006~008、020） ----

	/** API-ITEM-006：结构性校验（同槽不叠穿/双手占两槽/双持需轻量/盾只进副手/远程独立/戒指不可同件两副本）。 */
	virtual FAnjiaoSlotCheck CanEquip(EAnjiaoSlot Slot, int64 InstanceId) const = 0;

	/** API-ITEM-007：写 RUN-EQUIPPED + 同步注入贡献项 + 发 EVT-ITEM-003；出换装耗时读数。 */
	virtual FAnjiaoSwapQuote Equip(EAnjiaoSlot Slot, int64 InstanceId) = 0;

	/** API-ITEM-008：撤贡献项与注入，返回耗时读数。 */
	virtual FAnjiaoSwapQuote Unequip(EAnjiaoSlot Slot) = 0;

	/** API-ITEM-020：只读报价（B14 先报价后起锁）；零写入零注入零发沿。 */
	virtual FAnjiaoSwapQuote QuoteSwap(EAnjiaoSlot Slot, int64 InstanceId) const = 0;

	// ---- 只读合计（009/010；不判档不比阈值不产后果） ----

	/** API-ITEM-009：SC 全身合计 + 逐槽明细（索敌结算归 B9）。 */
	virtual FAnjiaoTrailReadout GetTrailReadout() const = 0;

	/** API-ITEM-010：CW/WP 合计（首版无合法消费方；失温判定一律不实现，OPEN-0229 owner=B9）。 */
	virtual FAnjiaoThermalReadout GetThermalReadout() const = 0;

	// ---- 耐久（011 全工程唯一 writer / 012 读数） ----

	/**
	 * API-ITEM-011：按原因扣耐久（调用方只报原因不报数值）。DamageType 仅 TYPED_HIT 用，其余传哨兵。
	 * 濒毁档加倍由内部读 WEAR-MULT-* 行；跨档发 EVT-ITEM-001；归零 BROKEN 且实例不删。
	 * TOOL_USE 缺 TOOL-WEAR-* 行 → 断言报 OPEN-0230，不猜 N。
	 */
	virtual FAnjiaoDuraReadout ApplyWear(int64 InstanceId, EAnjiaoWearCause Cause, EAnjiaoDamageType DamageType) = 0;

	/** API-ITEM-012：上限现算 + 五档查表；无耐久轴类别返回标记不断言；允许查损毁件。 */
	virtual FAnjiaoDuraReadout GetDuraReadout(int64 InstanceId) const = 0;

	// ---- 贡献项（013；只产出单件，不求全身和；注入动作在 Equip/Unequip） ----

	virtual FAnjiaoEquipContributions GetEquipmentContributions(int64 InstanceId) const = 0;

	// ---- 维修报价与保养（014/015） ----

	/** API-ITEM-014：纯函数（不改 RepairCount）；执行归 B8。 */
	virtual FAnjiaoRepairQuote QuoteRepair(int64 InstanceId) const = 0;

	/** API-ITEM-015：写 MaintNextDueSimSeconds 并投到期绑定；不改耐久上限。无耐久轴返回假记警告。 */
	virtual bool ApplyMaintenance(int64 InstanceId, EAnjiaoMaintAction Action) = 0;

	// ---- 消耗品与投射物（016/017） ----

	/** API-ITEM-016：使用判定（五类生效方式）；效果一律以贡献项交出，本组不持有增益位。THROW 转 017。 */
	virtual bool ApplyConsumable(int64 InstanceId, EAnjiaoConsumableKind Kind) = 0;

	/** API-ITEM-017：消耗判定入口唯一（远程攻击不得自己减件数）；件数归零即移除实例。 */
	virtual FAnjiaoProjectileSpentEvent SpendProjectile(int64 InstanceId) = 0;

	// ---- 到期绑定（018；投 MOD-WRL 统一队列，Category=SPOILAGE） ----

	/** API-ITEM-018：绑定（同实例再投即取代）；截止经 API-WRL-007 换算绝对秒；只传来源行 ID 不传倍率值。 */
	virtual void BindExpiry(int64 InstanceId, EAnjiaoWearCause CauseOnExpire, FName SlowdownSourceRowId) = 0;

	/** API-ITEM-018：撤销（不存在返回 0，幂等）。 */
	virtual int32 UnbindExpiry(int64 InstanceId) = 0;

	// ---- 装束预设（019；存行 ID 非实例号；只提示不自动换） ----

	virtual void SavePreset(int32 Index, FName Name, const TMap<EAnjiaoSlot, FName>& SlotRows) = 0;

	virtual FAnjiaoPresetGap GetPresetGap(int32 Index) const = 0;

	// ---- 事件订阅口（订阅方禁止轮询 CurrentDura/CarriedKg 自己做沿检测） ----

	virtual FAnjiaoDuraBandChangedSignature& OnDuraBandChanged() = 0;
	virtual FAnjiaoEncumbranceBandChangedSignature& OnEncumbranceBandChanged() = 0;
	virtual FAnjiaoEquipChangedSignature& OnEquipChanged() = 0;
	virtual FAnjiaoItemExpiredSignature& OnItemExpired() = 0;
	virtual FAnjiaoProjectileSpentSignature& OnProjectileSpent() = 0;
};