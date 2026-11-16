// Anjiao · UAnjiaoItemSubsystem — MOD-ITEM 宿主（C6；模块卡 29 §4 第一行）。
// World 级（UWorldSubsystem，单实例随 World 生死）：物品宿主是容器不是持物者（地面堆/箱子/腰带挂载
// 三类容器都要安放；发号器 World 级一份，读档逐字恢复不撞号，ADR-S-0011 D-7）。
// 持有：五个 RUN-ITEM-*（实例/容器/穿戴/到期绑定/预设）+ int64 发号器。
// 纪律：零 JOB-*（全部同步纯链，定时项投 MOD-WRL 到期队列）；零随机（INV-01）；零 SpawnActor（掉落物归 B13）；
//       零环境判定（锈蚀/冻裂成立归 MOD-ECO/MOD-WRL）；耐久唯一 writer = API-ITEM-011（GWT-ITEM-02）；
//       上限只经 API-CHR-005 原样转交（GWT-ITEM-01）；合算全外包（013 只产出贡献项）。
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Services/AnjiaoItemApi.h"
#include "Services/AnjiaoCharacterApi.h"
#include "Services/AnjiaoContentApi.h"
#include "State/AnjiaoInputState.h"
#include "State/AnjiaoUiState.h"
#include "Item/AnjiaoItemCfgView.h"
#include "AnjiaoItemSubsystem.generated.h"

class UAnjiaoClockSubsystem;
class UAnjiaoCharacterComponent;
namespace AnjiaoItemRules { struct FAnjiaoSlotCandidate; }

/**
 * UAnjiaoItemSubsystem — API-ITEM-001~020 + 五条 EVT-ITEM-* 的唯一发布点。
 * Initialize 不加载配置（同 C3/C4/C5）；装配根显式调 LoadItemConfig（SEQ-BOOT）。
 * 上游经 TFunction 接缝注入（未绑定即断言报号，同 C4/C5 手法）：
 *   CapacityResolver = API-CHR-005（负重上限唯一来源，禁复算）；
 *   StrengthResolver = API-CHR-001 STR（穿戴前置判定）；
 *   AbilitySink = API-CHR-004（属性修改器注入/撤销）；
 *   SimSecondsResolver = API-WRL-001（绝对时刻唯一来源，禁实时秒）。
 */
UCLASS()
class ANJIAOSIM_API UAnjiaoItemSubsystem : public UWorldSubsystem, public IAnjiaoItemApi
{
	GENERATED_BODY()

public:
	// ---- UWorldSubsystem ----
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	/** 生产路径：受检加载 DT_ItemCfg（第十二张技术配置表，归 C6）→ 建视图 → 注册 SPOILAGE 到期回调。 */
	void LoadItemConfig();

	/** 配置只读视图（同模块直访）。 */
	const FAnjiaoItemCfgView& GetConfigView() const { return Cfg; }

	// ---- IAnjiaoItemApi（API-ITEM-001~020） ----
	virtual int64 AcquireItem(FName RowId, int32 Quantity, EAnjiaoQuality Quality, FName ContainerRowId) override;
	virtual int32 RemoveItem(int64 InstanceId, int32 Count, FName ReasonRowId) override;
	virtual bool MoveItem(int64 InstanceId, FName FromContainer, FName ToContainer, int32 Count) override;
	virtual FAnjiaoStackKey GetStackKey(int64 InstanceId) const override;
	virtual bool CanStackWith(int64 A, int64 B) const override;
	virtual FAnjiaoEncumbranceReadout GetEncumbranceReadout() const override;
	virtual FAnjiaoSlotCheck CanEquip(EAnjiaoSlot Slot, int64 InstanceId) const override;
	virtual FAnjiaoSwapQuote Equip(EAnjiaoSlot Slot, int64 InstanceId) override;
	virtual FAnjiaoSwapQuote Unequip(EAnjiaoSlot Slot) override;
	virtual FAnjiaoSwapQuote QuoteSwap(EAnjiaoSlot Slot, int64 InstanceId) const override;
	virtual FAnjiaoTrailReadout GetTrailReadout() const override;
	virtual FAnjiaoThermalReadout GetThermalReadout() const override;
	virtual FAnjiaoDuraReadout ApplyWear(int64 InstanceId, EAnjiaoWearCause Cause, EAnjiaoDamageType DamageType) override;
	virtual FAnjiaoDuraReadout GetDuraReadout(int64 InstanceId) const override;
	virtual FAnjiaoEquipContributions GetEquipmentContributions(int64 InstanceId) const override;
	virtual FAnjiaoRepairQuote QuoteRepair(int64 InstanceId) const override;
	virtual bool ApplyMaintenance(int64 InstanceId, EAnjiaoMaintAction Action) override;
	virtual bool ApplyConsumable(int64 InstanceId, EAnjiaoConsumableKind Kind) override;
	virtual FAnjiaoProjectileSpentEvent SpendProjectile(int64 InstanceId) override;
	virtual void BindExpiry(int64 InstanceId, EAnjiaoWearCause CauseOnExpire, FName SlowdownSourceRowId) override;
	virtual int32 UnbindExpiry(int64 InstanceId) override;
	virtual void SavePreset(int32 Index, FName Name, const TMap<EAnjiaoSlot, FName>& SlotRows) override;
	virtual FAnjiaoPresetGap GetPresetGap(int32 Index) const override;

	// ---- 事件订阅口（唯一发布点本子系统） ----
	virtual FAnjiaoDuraBandChangedSignature& OnDuraBandChanged() override { return DuraBandSubscribers; }
	virtual FAnjiaoEncumbranceBandChangedSignature& OnEncumbranceBandChanged() override { return EncBandSubscribers; }
	virtual FAnjiaoEquipChangedSignature& OnEquipChanged() override { return EquipSubscribers; }
	virtual FAnjiaoItemExpiredSignature& OnItemExpired() override { return ExpiredSubscribers; }
	virtual FAnjiaoProjectileSpentSignature& OnProjectileSpent() override { return ProjectileSubscribers; }

	// ---- 上游接缝（装配根/创建链 B15 注入；未绑定即断言报号） ----

	/** API-CHR-005：负重上限唯一来源（原样转交，禁复算，GWT-ITEM-01）。 */
	void SetCapacityResolver(TFunction<FAnjiaoCarryCapacity()> Fn) { CapacityResolver = MoveTemp(Fn); }
	/** API-CHR-001 STR：穿戴前置判定（力量要求）。 */
	void SetStrengthResolver(TFunction<int32()> Fn) { StrengthResolver = MoveTemp(Fn); }
	/** API-CHR-004：属性修改器注入/撤销（SourceId = 实例号 FName）。 */
	void SetAbilitySink(TFunction<void(EAnjiaoAbility, int32, FName, bool)> Fn) { AbilitySink = MoveTemp(Fn); }
	/** API-WRL-001：绝对模拟秒（沿事件盖戳；禁实时秒/帧计数）。 */
	void SetSimSecondsResolver(TFunction<int64()> Fn) { SimSecondsResolver = MoveTemp(Fn); }
	/** 内容快照访问口（C2；行值只读，缺行报号不猜值）。 */
	void SetContentApi(const IAnjiaoContentApi* InContent) { Content = InContent; }
	/** 时钟宿主（到期队列投递/撤销 + DeadlineOf 换算；C3）。 */
	void SetClock(UAnjiaoClockSubsystem* InClock) { Clock = InClock; }

	/**
	 * 登记角色组件（创建链 B15 生产调用；C6 测试调用）：接 API-CHR-005 上限/001 力量/004 属性接缝，
	 * 并把装备 AC 来源经 SetEquipAcProvider 注入角色（C6 兑现 C4 装备面接缝）。
	 * 单玩家首版：一个 World 一个角色（多人预留不在此批，ADR-S-0025）。
	 */
	void RegisterCharacter(UAnjiaoCharacterComponent* Comp);

	// ---- C12 换装意图消费（EVT-UI-005；先报价 → 起锁 → 锁内执行，ADR-S-0021 D-5） ----

	/** ⛔ API-INP-001：起锁接缝（换装动作行经 SWAP-LOCK-* 映射；装配根注入）。 */
	void SetSwapBeginActionFn(TFunction<FAnjiaoActionQuote(const FAnjiaoActionIntent&)> Fn) { SwapBeginActionFn = MoveTemp(Fn); }
	/** ⛔ API-INP-005：战斗态读数接缝（护甲饰品非战斗才可换；装配根注入）。 */
	void SetSwapCombatReadoutFn(TFunction<bool()> Fn) { SwapCombatReadoutFn = MoveTemp(Fn); }
	/** ⛔ SWAP-LOCK-* 槽位→动作行映射接缝（装配根从 DT_ActionCfg 注入；未绑定 ⇒ 不起锁直接执行）。 */
	void SetSwapActionRowResolver(TFunction<FName(EAnjiaoSlot)> Fn) { SwapActionRowResolver = MoveTemp(Fn); }

	/**
	 * C12 换装意图入口（MOD-ITEM 消费 EVT-UI-005）：先 API-ITEM-020 报价（只读）→ 战斗准入校验
	 * （bAllowedInCombat=false 且战斗态 ⇒ 拒绝零写表）→ 经 API-INP-001 起锁（SWAP-LOCK-* 行）→ 锁内 Equip/Unequip。
	 * 返回报价（含 FailReasonRowId）；结构性校验不过/战斗态拒绝 ⇒ 零写表（GWT-UI-06）。
	 */
	FAnjiaoSwapQuote HandleSwapIntent(const FAnjiaoUiSwapIntent& Intent);

	// ---- RUN-* 只读面（C7 存档汇总 / 判据用；唯一 writer 仍是本子系统写入口） ----
	const FAnjiaoItemInstances& GetInstances() const { return Instances; }
	const FAnjiaoInventory& GetInventory() const { return Inventory; }
	const FAnjiaoEquipped& GetEquipped() const { return Equipped; }
	const FAnjiaoSpoilageBindings& GetSpoilageBindings() const { return Spoilage; }
	const FAnjiaoItemPresets& GetPresets() const { return Presets; }

	/** [玩测脚手架] 物品实例数只读反射口（R5 全链冒烟经 Python 读权威状态；零规则零写）。 */
	UFUNCTION(BlueprintPure, Category = "Anjiao|Playtest")
	int32 PlaytestReadItemCount() const { return Instances.Instances.Num(); }

	/**
	 * 唯一清单只读口（C11 兑现 C6/C7 接缝；RUN-UNIQUE-MARKS.AcquiredUniqueRowIds，writer MOD-ITEM，
	 * ADR-S-0020 D-6 一面两 writer）。MOD-DUN 掉落去重只读它；全存档限 1 件由 AcquireItem 入包守卫。
	 */
	virtual const TArray<FName>& GetAcquiredUniqueRowIds() const override { return AcquiredUniqueRowIds; }

	/** 实例清单接口读口（C11；经济卖出验件 / 地牢收益基数与死亡丢物只读）。 */
	virtual const FAnjiaoItemInstances& GetItemInstances() const override { return Instances; }

	/** 唯一清单存档采集/回填（#20 SEC-UNIQUE 的 MOD-ITEM 份；存档桥调用，只增不减逐字恢复）。 */
	void ExportUniqueMarks(TArray<FName>& OutAcquired) const { OutAcquired = AcquiredUniqueRowIds; }
	void ImportUniqueMarks(TArray<FName>&& InAcquired) { AcquiredUniqueRowIds = MoveTemp(InAcquired); }

	/** 超重扣体力标记位（供 JOB-PRESSURE-TICK 经 API-CHR-009 读；本模块不自起周期，SM-ENCUMBRANCE）。 */
	bool IsOverloadVigorDrainActive() const { return bOverloadDrain; }

	/**
	 * C9 API-BLD-018 维修执行侧专用：RepairCount 递增（只能加一）。
	 * 这是 MOD-ITEM 之外唯一被允许改的装备侧字段（GWT-ITEM-02 / GWT-BLD-06 唯一例外）；
	 * 耐久当前值的实际恢复仍归 API-ITEM-011 之外的维修路径，本口不写 CurrentDura。
	 */
	void IncrementRepairCount(int64 InstanceId);

	// ---- C7 存档采集/恢复口（生产路径；MOD-SAV 经桥调用，唯一 writer 仍是本子系统） ----

	/** 五面整体取出（W5 收面的 MOD-ITEM 份；只读值拷贝，发号器随面取出）。 */
	void ExportState(FAnjiaoItemInstances& OutInstances, FAnjiaoInventory& OutInventory,
		FAnjiaoEquipped& OutEquipped, FAnjiaoSpoilageBindings& OutSpoilage, FAnjiaoItemPresets& OutPresets) const;

	/**
	 * 五面整体回填（SEQ-LOAD L8/L9 的 MOD-ITEM 份）：发号器 NextInstanceId 逐字恢复、禁重算（GWT-ITEM-06/D-10）。
	 * 派生量零回填（负重档读档后首次查询即正确，bEncBandInitialized 重置）；读档不结算（I-8）。
	 */
	void ImportState(FAnjiaoItemInstances&& InInstances, FAnjiaoInventory&& InInventory,
		FAnjiaoEquipped&& InEquipped, FAnjiaoSpoilageBindings&& InSpoilage, FAnjiaoItemPresets&& InPresets);

#if WITH_DEV_AUTOMATION_TESTS
	/**
	 * 测试夹具注入口（仅测试编译期可见）：直构配置视图 + 指定时钟/内容口，绕过资产加载。
	 * 不是生产路径、不是第二套加载器；夹具值标 [测试值]。启动断言仍走同一条 ValidateConfig。
	 */
	void InitializeWithConfigForTest(FAnjiaoItemCfgView&& View, UAnjiaoClockSubsystem* InClock, const IAnjiaoContentApi* InContent);

	/** 测试别名（C6 既有测试用；生产路径同形，转发到 ExportState/ImportState）。 */
	void ExportStateForTest(FAnjiaoItemInstances& OutInstances, FAnjiaoInventory& OutInventory,
		FAnjiaoEquipped& OutEquipped, FAnjiaoSpoilageBindings& OutSpoilage, FAnjiaoItemPresets& OutPresets) const
	{ ExportState(OutInstances, OutInventory, OutEquipped, OutSpoilage, OutPresets); }
	void ImportStateForTest(FAnjiaoItemInstances&& InInstances, FAnjiaoInventory&& InInventory,
		FAnjiaoEquipped&& InEquipped, FAnjiaoSpoilageBindings&& InSpoilage, FAnjiaoItemPresets&& InPresets)
	{ ImportState(MoveTemp(InInstances), MoveTemp(InInventory), MoveTemp(InEquipped), MoveTemp(InSpoilage), MoveTemp(InPresets)); }
#endif

private:
	// ---- 内部求值/写入助手 ----

	/** 配置视图成型 + 启动断言（ENC/DURA 档行完备、STACK FLAG 在位；四组空列接缝不在此断言）。 */
	void BuildConfigView(const TMap<FName, FAnjiaoItemCfgRow>& Rows);
	void ValidateConfig() const;

	/** 实例查找（不存在断言报号；返回可空指针供捕获态守卫）。 */
	FAnjiaoItemEntry* FindInstance(int64 InstanceId);
	const FAnjiaoItemEntry* FindInstance(int64 InstanceId) const;

	/** 内容行查找（缺行断言报号，不猜值）。 */
	const FAnjiaoItemRow* RequireItemRow(FName RowId) const;
	const FAnjiaoEquipmentRow* FindEquipRow(FName RowId) const;

	/** 该件是否有耐久轴（类别基准 >0 且非无耐久槽位类别；↑ 需/24-equip-item §3.1）。 */
	bool HasDuraAxis(const FAnjiaoItemEntry& Entry) const;
	/** 该件是否有品质轴（装备/工具类有；材料/消耗品无 ⇒ 堆叠按 RowId 合并）。 */
	bool HasQualityAxis(FName RowId) const;

	/** 耐久上限现算（四因子：类别基准×材质×品质×维修衰减；读视图 + 内容行）。 */
	int32 MaxDuraOf(const FAnjiaoItemEntry& Entry) const;
	/** 当前耐久档（查 DURA-BAND-* 行）。 */
	EAnjiaoDuraBand DuraBandOf(const FAnjiaoItemEntry& Entry) const;

	/** 堆叠键 FLAG（STACK-KEY-* 行；缺行断言报 OPEN-0066）。 */
	bool StackFlag(FName RowId) const;

	/** 容器槽查找/创建（ContainerRowId 寻址；随身容器 CellKey 哨兵）。 */
	FAnjiaoInventorySlot* FindContainer(FName ContainerRowId);
	FAnjiaoInventorySlot& FindOrAddContainer(FName ContainerRowId);

	/** 负重合计（背包+穿戴+腰带挂载逐件重量求和；损毁件仍计入）。 */
	double CarriedKg() const;
	/** 负重档沿检测（首末档比较；事务内延迟到 Flush，快进只发最终一条）。 */
	void MaybeEmitEncBandChange();
	void BeginEncTransaction();
	void FlushEncEvents(int64 AtSimSeconds);

	/** 穿戴贡献项注入/撤销（经 013 求值 → AbilitySink；AC 来源经角色组件接缝）。 */
	void InjectContributions(int64 InstanceId);
	void RevokeContributions(int64 InstanceId);

	/** 装备 AC 来源组装（API-CHR-013 输入：护甲/盾/其他加值；损毁件来源缺席；合算归 API-CHT-001）。 */
	FAnjiaoArmorClassInputs BuildEquipAcInputs() const;

	/** 槽位候选属性（从内容行/装备行切出；特性行值归内容批）。 */
	AnjiaoItemRules::FAnjiaoSlotCandidate CandidateOf(const FAnjiaoItemEntry& Entry) const;
	/** 当前各槽候选（结构性校验用）。 */
	TMap<EAnjiaoSlot, AnjiaoItemRules::FAnjiaoSlotCandidate> EquippedCandidates() const;

	/** SWAP-* 行查找（按槽；缺行断言报 OPEN-0008）。 */
	const FAnjiaoItemCfgRow* RequireSwapRow(EAnjiaoSlot Slot) const;

	/** C12 只读卸装报价（换装意图先报价用；零写入，出耗时/战斗准入位）。 */
	FAnjiaoSwapQuote UnequipQuoteOnly(EAnjiaoSlot Slot) const;

	/** 到期回调（JOB-EXPIRY-TICK 分派；按 Settler 分派，装备时间型走 011）。 */
	void OnExpiry(const FAnjiaoExpiryEntry& Entry);
	/** 腐坏/锈蚀等到期绑定投递（经 API-WRL-007 换算绝对秒；同实例再投取代）。 */
	void EnqueueBinding(FAnjiaoSpoilageBinding& Binding);
	/** 结算方标签推导（分派标签不含规则：食材→MOD-FOOD、尸体→MOD-ECO、装备时间型→MOD-ITEM）。 */
	FName SettlerOf(FName RowId) const;
	/** 保养到期后的损耗原因（SM-EQUIP-DURA：长期不维护；保养只推迟到期不改上限）。 */
	static EAnjiaoWearCause MaintExpireCause() { return EAnjiaoWearCause::UNMAINTAINED; }

	/** 当前绝对模拟秒（时钟接缝；未绑定 = 0，测试即时写沿不校验时刻）。 */
	int64 CurrentSimSeconds() const;
	/** 读标量/比率行值（缺行断言报 OPEN-0008/行 ID）。 */
	int32 CfgScalar(FName RowId) const;
	double CfgRatio(FName RowId) const;

	// ---- 状态（五个 RUN 面唯一 writer = 本子系统） ----
	FAnjiaoItemInstances Instances;
	FAnjiaoInventory Inventory;
	FAnjiaoEquipped Equipped;
	FAnjiaoSpoilageBindings Spoilage;
	FAnjiaoItemPresets Presets;

	/**
	 * 唯一清单（C11；RUN-UNIQUE-MARKS.AcquiredUniqueRowIds，writer MOD-ITEM，ADR-S-0020 D-6）。
	 * 「唯一」稀有度装备已获取行 ID 集（只增不减，支撑全存档限 1 件）；入包时登记，存档桥采集回填。
	 * 与 MOD-DUN 的首通/鲸尸字段同属 #20 SEC-UNIQUE 一面（一面两 writer 分字段）。
	 */
	TArray<FName> AcquiredUniqueRowIds;

	/** 配置视图（启动期一次成型）。 */
	FAnjiaoItemCfgView Cfg;

	/** 上游接缝（⛔ 未绑定即断言报号）。 */
	TFunction<FAnjiaoCarryCapacity()> CapacityResolver;
	TFunction<int32()> StrengthResolver;
	TFunction<void(EAnjiaoAbility, int32, FName, bool)> AbilitySink;
	TFunction<int64()> SimSecondsResolver;
	const IAnjiaoContentApi* Content = nullptr;
	TWeakObjectPtr<UAnjiaoClockSubsystem> Clock;

	/** C12 换装意图接缝（⛔ 未绑定即断言报号/保守拒绝）。 */
	TFunction<FAnjiaoActionQuote(const FAnjiaoActionIntent&)> SwapBeginActionFn;
	TFunction<bool()> SwapCombatReadoutFn;
	TFunction<FName(EAnjiaoSlot)> SwapActionRowResolver;

	/** 超重扣体力标记位（SM-ENCUMBRANCE 置/清；JOB-PRESSURE-TICK 读）。 */
	bool bOverloadDrain = false;

	/** 负重档事务（首末沿；快进只发最终一条，同 C4 设计点③）。 */
	bool bInEncTransaction = false;
	EAnjiaoEncumbranceBand EncTransactionFirstBand = EAnjiaoEncumbranceBand::NORMAL;
	EAnjiaoEncumbranceBand LastEncBand = EAnjiaoEncumbranceBand::NORMAL;
	bool bEncBandInitialized = false;

	/** 事件订阅口（唯一发布点本子系统）。 */
	FAnjiaoDuraBandChangedSignature DuraBandSubscribers;
	FAnjiaoEncumbranceBandChangedSignature EncBandSubscribers;
	FAnjiaoEquipChangedSignature EquipSubscribers;
	FAnjiaoItemExpiredSignature ExpiredSubscribers;
	FAnjiaoProjectileSpentSignature ProjectileSubscribers;
};