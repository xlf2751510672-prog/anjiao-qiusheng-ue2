// Anjiao · UAnjiaoCharacterComponent — MOD-CHR 角色宿主（C4；模块卡 22 §4 第一行）。
// Actor 级（UActorComponent，AnjiaoSim；接口 IAnjiaoCharacterApi 在 AnjiaoCore）。
// 持有：RUN-CHR-ATTRIBUTES + RUN-CHR-PRESSURES（唯一 writer = 本组件，ARC-OWNERSHIP D-5）。
// 口径：ADR-S-0009（next-due 批量补算 D-1 / 档位派生 D-2 / 池项为源 D-3 / 求值外包 D-4 / 定点累加 D-5 / 值走表 D-6 / 存档面 D-7）；
//       40-STATE/41（三条派生档位机，沿=首末档比较）；30-CONTRACT/32（16 签名 + DAILY + 2 EVT）。
// 纪律：零 SpawnActor/Destroy、零随机（INV-01）、零实时秒、链内零 Flush（I-7）、零自算 AC 合计/伤害（INV-02）、
//       零叠加规则（FORM-STACK-01 外包 API-CHT-003）、档/效果位/上限/调整值/理智净值全派生不落盘。
// C5/C8 依赖留 ⛔ 接缝（TFunction 解析器，未绑定即断言报号）：实时值合算 / 治疗 / 等级 / 每级固定值 / 归零扣血。
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Services/AnjiaoCharacterApi.h"
#include "State/AnjiaoCharacterState.h"
#include "State/AnjiaoFacilityFoodState.h"
#include "Character/AnjiaoPressureCfgView.h"
#include "AnjiaoCharacterComponent.generated.h"

UCLASS(ClassGroup = (Anjiao), meta = (BlueprintSpawnableComponent))
class ANJIAOSIM_API UAnjiaoCharacterComponent : public UActorComponent, public IAnjiaoCharacterApi
{
	GENERATED_BODY()

public:
	UAnjiaoCharacterComponent();

	// ---- IAnjiaoCharacterApi（32 §2；002/012 静态纯函数在 AnjiaoAttributeRules） ----
	virtual int32 GetAbilityScore(EAnjiaoAbility Attr) const override;
	virtual void SetBaseAbilityScore(EAnjiaoAbility Attr, int32 Score, FName Reason) override;
	virtual void ApplyAbilityModifier(EAnjiaoAbility Attr, int32 Delta, FName SourceId, bool bRemove) override;
	virtual FAnjiaoCarryCapacity GetCarryCapacityKg() const override;
	virtual FAnjiaoArmorClassInputs GetArmorClassInputs() const override;
	virtual void GrantDistributablePoints(int32 Delta, FName CauseId) override;
	virtual double ApplyGoldDelta(double Delta, FName CauseId) override;
	virtual double GetGoldBalance() const override;
	virtual FAnjiaoHitDieOutcome SpendHitDie() override;
	virtual void ResetHitDice() override;
	virtual FAnjiaoPressureReadout GetPressureReadout(EAnjiaoPressureId PressureId) const override;
	virtual FAnjiaoPressureEffects GetPressureEffects() const override;
	virtual int32 ApplyHungerDelta(int32 Delta, FName CauseId) override;
	virtual int32 SpendVigor(int32 Delta, FName CauseId) override;
	virtual void AddSanityContribution(const FAnjiaoSanityContribution& Contribution) override;
	virtual int32 RevokeSanityContributions(FName SourceId) override;
	virtual void DailySettlement(int64 AnchorSimSeconds) override;
	virtual FAnjiaoRestOutcome RequestRest(EAnjiaoRestKind RestKind, bool bSpendHitDie) override;
	virtual FAnjiaoPressureBandChangedSignature& OnPressureBandChanged() override { return BandChangedSubscribers; }
	virtual FAnjiaoRestSettledSignature& OnRestSettled() override { return RestSettledSubscribers; }

	// ---- JOB-PRESSURE-TICK 执行体（由 UAnjiaoPressureTickService 经时钟边界驱动；T2，ADR-S-0009 D-1） ----

	/**
	 * 批量补算三压力周期规则到 SimSeconds（next-due 绝对时刻 + n=floor((now−last)/Period) 一次应用 n 次）。
	 * 每段内饥饿档恒定 ⇒ 体力恢复速率恒定 ⇒ 批量与逐帧精确等价（GWT-ATTR-05，设计点②）。
	 * 只改 RUN-CHR-PRESSURES；带事件在事务内延迟到 FlushBandEvents（设计点③）。零随机/零实时/零 Flush。
	 */
	void AdvancePressuresTo(int64 SimSeconds);

	/** 最早的压力周期 next-due（无周期行/未就绪 = MAX_int64；供时钟边界集排序）。 */
	int64 GetNextPressureDue() const;

	/** 带事务括号（设计点③）：Begin 快照首档；Flush 比末档发最终沿一次。时钟 AdvanceTo 入口/出口调。 */
	void BeginBandTransaction();
	void FlushBandEvents(int64 AtSimSeconds);

	// ---- 配置与状态注入 ----

	/** 生产路径：由 PressureTickService 传入已受检加载并启动断言通过的配置视图（拷贝）。 */
	void InitializeWithConfig(const FAnjiaoPressureCfgView& InCfg);

	/** 创建期三压力当前值播种（SEQ-CHAR-CREATE C7；唯一 writer 仍是本组件，GWT-CHR-02）。
	 *  新建角色 CurrentValues 为空，写入口（ApplyHungerDelta 等）读 prev 档需键在位 ⇒ 先播种 0 再经写入口加初值。
	 *  幂等：已有键不覆盖（读档路径经 RestoreFromSave 逐字回填，不经此口）。类比 InitializeCurrentHp 先例。 */
	void InitializePressureValues();

	/** RUN-CHR-* 只读面（C7 存档汇总 / 判据用；唯一 writer 仍是本组件写入口）。 */
	const FAnjiaoCharacterAttributes& GetAttributes() const { return Attributes; }
	const FAnjiaoPressures& GetPressures() const { return Pressures; }

	/** [玩测脚手架] 生命骰已用只读反射口（R5 全链冒烟经 Python 读权威状态；零规则零写）。 */
	UFUNCTION(BlueprintPure, Category = "Anjiao|Playtest")
	int32 PlaytestReadHitDiceSpent() const { return Attributes.HitDiceSpent; }

	/** [玩测脚手架] 体力当前值只读反射口（经既有 API-CHR-006 读口转抄；零规则零写）。 */
	UFUNCTION(BlueprintPure, Category = "Anjiao|Playtest")
	int32 PlaytestReadVigor() const { return GetPressureReadout(EAnjiaoPressureId::VIGOR).CurrentValue; }

	/**
	 * C7 读档恢复口（SEQ-LOAD L8 的 MOD-CHR 份；MOD-SAV 经桥调用）：属性/压力面整体回填。
	 * 唯一 writer 仍是本组件（恢复也是写入口，GWT-CHR-02）；派生量（档/效果位/上限/调整值/理智净值）零回填、读档后现算。
	 * 周期 next-due 逐字恢复（不覆盖、不重播种，INV-07 绝对截止自然补算）；事务态清零；DAILY 幂等锚点重置。
	 * 读档不结算（I-8）：不推进压力、不扣代谢。
	 */
	void RestoreFromSave(const FAnjiaoCharacterAttributes& InAttr, const FAnjiaoPressures& InPressures);

	// ---- C5/C8 接缝解析器（未绑定即断言报号；本模块零自研叠加/伤害/治疗） ----

	/** ⛔ C5 API-CHT-003：实时值合算（基础值 + 修改器列表 → 实时值）。修改器非空且未绑定 → 断言。 */
	void SetStackResolver(TFunction<int32(EAnjiaoAbility, int32, const TArray<FAnjiaoAbilityModifier>&)> Fn) { StackResolver = MoveTemp(Fn); }
	/** ⛔ C5 API-CHT-005：治疗侧投递（生命骰恢复量 → HP）。未绑定则 SpendHitDie 只记账不投递（接缝）。 */
	void SetHealSink(TFunction<void(int32)> Fn) { HealSink = MoveTemp(Fn); }
	/** ⛔ C5 API-CHT-DAMAGE：归零扣血转交（类型 INTERNAL_FAILURE，OPEN-0228 ✅）。未绑定则只出位不扣血（接缝）。 */
	void SetDamageSink(TFunction<void(int32)> Fn) { DamageSink = MoveTemp(Fn); }
	/** ⛔ C8 API-CLS-001：等级（HD 总数 = 等级，现算）。未绑定 → SpendHitDie 断言。 */
	void SetLevelResolver(TFunction<int32()> Fn) { LevelResolver = MoveTemp(Fn); }
	/** ⛔ C8 API-CLS-003：每级生命骰固定值（不掷骰）。未绑定 → SpendHitDie 断言报 OPEN-0008。 */
	void SetHitDieFixedResolver(TFunction<int32()> Fn) { HitDieFixedResolver = MoveTemp(Fn); }
	/** 时钟读数接缝（C4 内部）：即时写入口发沿时取当前绝对 SimSeconds 盖戳（载荷带绝对时刻，32 §3）。 */
	void SetSimSecondsResolver(TFunction<int64()> Fn) { SimSecondsResolver = MoveTemp(Fn); }
	/** ⛔ C6 装备面（MOD-ITEM API-ITEM-013）：护甲/盾 AC 来源 + 敏捷适用位。未绑定 = C4 行为（装备来源未登记）。 */
	void SetEquipAcProvider(TFunction<FAnjiaoArmorClassInputs()> Fn) { EquipAcProvider = MoveTemp(Fn); }
	/**
	 * ⛔ C9 API-FOOD-016：日代谢四参数 resolver（MOD-FOOD 数值 owner）。
	 * S4 计账仍唯一在本组件 DailySettlement（I-9）；本接缝只取参数，未绑定 = C4 行为（读 DT_PressureCfg 三行）。
	 */
	void SetMetabolismResolver(TFunction<FAnjiaoMetabolismParams()> Fn) { MetabolismResolver = MoveTemp(Fn); }

	// ---- C12 SEQ-REST 休息链上游接缝（装配根 D-7 注入；未绑定即断言报号，本模块零自研快进/恢复/清零） ----

	/** ⛔ API-WRL-008：快进（返回实际到达绝对秒；超上限截断）。休息链 S2/L2 唯一推进口。 */
	void SetFastForwardFn(TFunction<int64(int64)> Fn) { FastForwardFn = MoveTemp(Fn); }
	/** ⛔ API-INP-005：战斗态读数（bBlocksSave 一位）。休息链 S1/L1 前置校验，不自持战斗态。 */
	void SetCombatReadoutFn(TFunction<bool()> Fn) { CombatReadoutFn = MoveTemp(Fn); }
	/** ⛔ MOD-BLD：长休设施条件（帐篷/睡袋存在性）。L1 前置校验；未绑定 ⇒ 视为无设施（保守拒绝）。 */
	void SetRestFacilityCheckFn(TFunction<bool()> Fn) { RestFacilityCheckFn = MoveTemp(Fn); }
	/**
	 * ⛔ MOD-BLD：长休载体行 ID（最优载体 = HP 档最高；内容导入批）。L4 按载体查档：
	 * PRS-MULT-REST-LONG-HP-<载体行ID> 行存在则用其比例，无则回落基础行下限（↑ 需/13-combat 2.3.8 床档 50/65/75）。
	 * 未绑定 ⇒ 基础行下限（C12 行为，接缝不猜值）。
	 */
	void SetLongRestCarrierFn(TFunction<FName()> Fn) { LongRestCarrierFn = MoveTemp(Fn); }
	/** ⛔ API-CHT-005：治疗侧投递（长休 HP 恢复量 → HP）。未绑定则只记账不投递（接缝）。 */
	// 复用既有 SetHealSink（C5）；长休 HP/理智恢复经 HealSink + ApplySanityChange。
	/** ⛔ API-CLS-011：能力次数清零（短休/长休按恢复节拍列）。休息链 S5/L6 直调。 */
	void SetResetFeatureUsesFn(TFunction<void(EAnjiaoRestKind)> Fn) { ResetFeatureUsesFn = MoveTemp(Fn); }
	/** ⛔ API-MGC-005 长休批量：全环位回满（绕阈值）。休息链 L7 直调（增益/专注清空沿用 MGC 订阅，不在此直调）。 */
	void SetLongRestSlotRecoveryFn(TFunction<void()> Fn) { LongRestSlotRecoveryFn = MoveTemp(Fn); }
	/** ⛔ API-SAV-001：存档请求（休息结算后投递；链内零 Flush）。 */
	void SetRestSaveRequestFn(TFunction<void(EAnjiaoRestKind, int64)> Fn) { RestSaveRequestFn = MoveTemp(Fn); }
	/** ⛔ API-CHT-005：MaxHp 读口（长休 HP 恢复量 = MaxHp×比例；现算不落盘）。未绑定 ⇒ 长休 HP 恢复零（接缝）。 */
	void SetMaxHpReadoutFn(TFunction<int32()> Fn) { MaxHpReadoutFn = MoveTemp(Fn); }
	/** ⛔ API-WRL-006/007：长休目标时刻（次日拂晓边界，经日历相位行换算，不写死点数）。L2 快进目标。 */
	void SetLongRestTargetFn(TFunction<int64(int64)> Fn) { LongRestTargetFn = MoveTemp(Fn); }
	/**
	 * ⛔ 长休睡眠期代谢减半窗口（L3）：休息链在快进前置 [Start,End] 窗口（含醒来拂晓锚点），DailySettlement 在窗口内
	 * 按 LongRestMultPermille 计账（与逐帧等价，定点累加）。窗口外按正常代谢。非持久化（读档后无活跃长休）。
	 */
	void SetLongRestMetabolismWindow(int64 StartSimSeconds, int64 EndSimSeconds, int32 MultPermille);
	void ClearLongRestMetabolismWindow();

	/** 压力配置视图只读口（内容导入批：装配根长休载体档行匹配消费；视图本身启动期一次成型）。 */
	const FAnjiaoPressureCfgView& GetPressureCfgViewForCarrier() const { return Cfg; }

	/**
	 * C12 体力恢复写入口（SEQ-REST S3 短休半量体力 / L4 长休全恢复；MOD-CHR 唯一 writer）。
	 * Delta>0 恢复（钳 [0,上限]）；与 SpendVigor 扣减对称。周期恢复仍由 JOB-PRESSURE-TICK 驱动，本口只供休息链。
	 */
	int32 ApplyVigorRegen(int32 Delta, FName CauseId);

	/**
	 * C12 成长加点消费（EVT-UI-008 → API-CHR-003；↑ 需/12-character 3.1.2b，MOD-CHR 唯一 writer）。
	 * 校验可分配余额 ≥ 增量（NewScore−当前基础值）且 NewScore 合法 ⇒ 写基础值 + 消费 DistributablePoints。
	 * 余额不足/越界/增量≤0 ⇒ 拒绝 + 零写入（GWT-CREATE-03 同口径，不静默钳值）。返回 true=已分配。
	 */
	bool ConsumeDistributablePoint(EAnjiaoAbility Attr, int32 NewScore);
	/**
	 * ⛔ C9 API-FOOD-015/010：体力恢复修正贡献项注入（千分比；缺粮档/撑胀）。
	 * 取整口径仍归本组件（OPEN-0223）；SourceId 撤销幂等。ExpireSimSeconds<0 = 常驻直到撤销。
	 */
	void InjectVigorRegenModifier(int32 RatioPermille, FName SourceId, int64 ExpireSimSeconds);
	/** 撤销体力恢复修正贡献项（按 SourceId，幂等）。 */
	void RevokeVigorRegenModifier(FName SourceId);
	/**
	 * ⛔ C10 失温态 HP 上限临时调整（OPEN-0229 已决：失温态 HP 上限 −20）。
	 * 按 SourceId 幂等替换；Delta=0 撤销。不自动截断当前 HP（OPEN-0227：超出部分下次结算钳回）。
	 * 本清单只承载调整量，MaxHp 现算在可伤组件经上限解析器消费（装配根注入）。
	 */
	void InjectMaxHpModifier(int32 Delta, FName SourceId, int64 ExpireSimSeconds);
	/** 撤销 HP 上限调整贡献项（按 SourceId，幂等）。 */
	void RevokeMaxHpModifier(FName SourceId);
	/** HP 上限调整净量（派生读数；供装配根 MaxHp 解析器消费）。 */
	int32 GetMaxHpModifierTotal() const;
	/** HP 上限调整净量（按当前时刻清理到期项后求和；MaxHp 解析器消费，失温态 −20 兑现）。 */
	int32 GetMaxHpModifierTotalAt(int64 NowSimSeconds) const;

#if WITH_DEV_AUTOMATION_TESTS
	/**
	 * 测试夹具注入口（仅测试编译期可见）：直构配置视图 + 初始 RUN 状态，绕过资产加载与创建链 B15。
	 * 不是生产路径、不是第二套加载器；夹具值标 [测试值]，不冒充生产口径（⛔ 值仍待内容导入）。
	 */
	void InitializeForTest(FAnjiaoPressureCfgView&& InCfg, FAnjiaoCharacterAttributes&& InAttr, FAnjiaoPressures&& InPressures);
#endif

private:
	// ---- 派生纯函数（读配置视图 + 当前值；零存储，ADR-S-0009 D-2） ----

	/** 实时调整值（经 001 实时值 → AnjiaoAttributeRules::AbilityModifierOf）。 */
	int32 AbilityModOf(EAnjiaoAbility Attr) const;
	/** 压力上限（↑ 对应式：饥饿/体力 100+CON×5，理智 100+INT×5；base/×5 读 CAP/MULT 行）。 */
	int32 PressureCapOf(EAnjiaoPressureId Pressure) const;
	/** 当前档（查 BAND_EDGE 行，值落区间 → 档；缺行断言）。 */
	EAnjiaoPressureBand BandOf(EAnjiaoPressureId Pressure, int32 Value) const;
	/** 理智净值（池内取绝对值最高、池间相加；由贡献列表重算，GWT-ATTR-06）。 */
	int32 ComputeSanityNet() const;
	/** 体力恢复速率档（随饥饿档变：>90 DOUBLED / <30 HALVED / 否则 NORMAL；读 MULT 行倍率）。 */
	EAnjiaoRegenRateTier VigorRegenTier() const;
	/** 应用一次理智净变化（受日增封顶 INV-05 约束：恢复计量、扣除不限）。
	 *  周期 tick 传 ComputeSanityNet()；INSTANT 传贡献项自身值（入池即应用并出列表，41 Row 1）。 */
	void ApplySanityChange(int32 Net);
	/** 跨档沿（事务内延迟；事务外即发，时刻取 CurrentSimSeconds）。 */
	void MaybeEmitBandChange(EAnjiaoPressureId Pressure, EAnjiaoPressureBand PrevBand);
	/** 当前绝对模拟秒（时钟读数接缝；未绑定 = 0，测试即时写沿不校验时刻）。 */
	int64 CurrentSimSeconds() const;
	/** 单条周期规则批量补算（n=floor((now−nextdue)/Period)+1，应用 n 次，nextdue += n×Period）。 */
	void SettlePeriodicRule(FName RowId, int64 SimSeconds);
	/** 体力恢复一次进位（定点累加器，RoundingMode 读表；速率档随饥饿）。 */
	void ApplyVigorRegenTick();
	/** 读标量行值（Numer/Denum 通用载体，设计点①；缺行断言报 OPEN-0008/行 ID）。 */
	int32 CfgScalar(FName RowId) const;
	double CfgRatio(FName RowId) const;
	bool CfgFlag(FName RowId) const;
	/** 新游戏播种周期 next-due（起点 SimSeconds=0 ⇒ next-due=Period）；仅当为空时填（读档不覆盖）。 */
	void SeedPeriodDueIfEmpty();

	// ---- 状态（RUN-CHR-* 唯一 writer = 本组件） ----
	FAnjiaoCharacterAttributes Attributes;
	FAnjiaoPressures Pressures;

	/** 配置视图拷贝（启动期一次注入；派生只读它）。 */
	FAnjiaoPressureCfgView Cfg;

	/** DAILY 幂等锚点（-1 = 尚未结算；以 AnchorSimSeconds 为键，不用布尔位）。 */
	int64 LastSettledAnchorSimSeconds = -1;

	/** 带事务（设计点③）：事务内只改值不发沿，Flush 比首末档发最终沿一次。 */
	bool bInBandTransaction = false;
	TMap<EAnjiaoPressureId, EAnjiaoPressureBand> TransactionFirstBands;

	/** 事件订阅口（唯一发布点本组件）。 */
	FAnjiaoPressureBandChangedSignature BandChangedSubscribers;
	FAnjiaoRestSettledSignature RestSettledSubscribers;

	/** C5/C8 接缝解析器（⛔ 未绑定即断言报号）。 */
	TFunction<int32(EAnjiaoAbility, int32, const TArray<FAnjiaoAbilityModifier>&)> StackResolver;
	TFunction<void(int32)> HealSink;
	TFunction<void(int32)> DamageSink;
	TFunction<int32()> LevelResolver;
	TFunction<int32()> HitDieFixedResolver;
	TFunction<int64()> SimSecondsResolver;
	TFunction<FAnjiaoArmorClassInputs()> EquipAcProvider;
	/** ⛔ C9 日代谢四参数 resolver（MOD-FOOD 数值 owner；未绑定 = C4 行为读 DT_PressureCfg）。 */
	TFunction<FAnjiaoMetabolismParams()> MetabolismResolver;

	/** C12 SEQ-REST 上游接缝（⛔ 未绑定即断言报号）。 */
	TFunction<int64(int64)> FastForwardFn;
	TFunction<bool()> CombatReadoutFn;
	TFunction<bool()> RestFacilityCheckFn;
	TFunction<FName()> LongRestCarrierFn;
	TFunction<void(EAnjiaoRestKind)> ResetFeatureUsesFn;
	TFunction<void()> LongRestSlotRecoveryFn;
	TFunction<void(EAnjiaoRestKind, int64)> RestSaveRequestFn;
	TFunction<int32()> MaxHpReadoutFn;
	TFunction<int64(int64)> LongRestTargetFn;

	/** C12 长休睡眠期代谢减半窗口（非持久化；MultPermille=1000 即无修正）。 */
	int64 LongRestWindowStart = -1;
	int64 LongRestWindowEnd = -1;
	int32 LongRestMultPermille = 1000;

	/**
	 * C9 体力恢复修正贡献项（千分比；缺粮档/撑胀注入）。非持久化（读档后由 MOD-FOOD 经档沿重注入）。
	 * 取整口径归本组件（OPEN-0223）；本清单只承载比率，合算在 ApplyVigorRegenTick 一处。
	 */
	struct FVigorRegenModifier
	{
		int32 RatioPermille = 1000;
		FName SourceId;
		int64 ExpireSimSeconds = -1;
	};
	TArray<FVigorRegenModifier> VigorRegenModifiers;

	/**
	 * C10 HP 上限调整贡献项（失温态 −20；非持久化，读档后由 MOD-ECO 经档现算重注入）。
	 * 不自动截断当前 HP（OPEN-0227）；本清单只承载调整量，合算在 GetMaxHpModifierTotal 一处。
	 */
	struct FMaxHpModifier
	{
		int32 Delta = 0;
		FName SourceId;
		int64 ExpireSimSeconds = -1;
	};
	TArray<FMaxHpModifier> MaxHpModifiers;
};