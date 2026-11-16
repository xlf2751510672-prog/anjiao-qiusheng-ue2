// Anjiao · UAnjiaoEcoSubsystem — MOD-ECO 宿主（C10；模块卡 28 §4 第一行）。
// World 级（UWorldSubsystem，单实例随 World 生死）：种群按区块键、采集节点按格键、尸体按物品实例号寻址。
// 持有：RUN-ECO-POPULATION（区块种群 + 采集节点；C7 已建形状，本批接 writer）。
// 口径：ADR-S-0015（D-1 派生全算 / D-2 到期队列兑现 / D-3 不另立发号器 / D-4 只消费不定义 / D-5 一面两节点）；
//       30-CONTRACT/37（10 条 + 日结算 + 3 EVT）。
// 纪律：零新 JOB-*（EXP-SPOILAGE/EXP-RESPAWN 均既有类别）；尸体结算订阅 EVT-ITEM-004 按 Settler=MOD-ECO
//       过滤（不重复注册 SPOILAGE，一类一权威，同 C9 MOD-FOOD 手法）；零随机自掷（INV-01，概率经 API-CHT-DIE）；
//       零 HP 写（INV-02，本模块无扣血）；零 SpawnActor（生物 Actor 归表现层）；
//       RUN-SPOILAGE/RUN-WORLD-STATE/RUN-ITEM-INSTANCE 零写入；派生量不落盘；链内零 Flush（I-7）；
//       基地卫生零实装（OPEN-0234 已取消）；失温后果经 THERMAL-* 已决行（OPEN-0229，ADR-0028 第 9 条）。
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Services/AnjiaoEcoApi.h"
#include "Services/AnjiaoContentApi.h"
#include "State/AnjiaoSaveSectionWorld.h"
#include "State/AnjiaoItemState.h"
#include "Eco/AnjiaoEcoCfgView.h"
#include "AnjiaoEcoSubsystem.generated.h"

class UAnjiaoClockSubsystem;
class UAnjiaoItemSubsystem;
class IAnjiaoCharacterApi;
class IAnjiaoDiceApi;
class IAnjiaoDamageableApi;

UCLASS()
class ANJIAOSIM_API UAnjiaoEcoSubsystem : public UWorldSubsystem, public IAnjiaoEcoApi
{
	GENERATED_BODY()

public:
	// ---- UWorldSubsystem ----
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	/** 生产路径：受检加载 DT_EcoCfg（第十六张技术配置表，归 C10）→ 建视图 → 注册 RESPAWN 到期回调 + 订阅 EVT-ITEM-004。 */
	void LoadEcoConfig();

	const FAnjiaoEcoCfgView& GetConfigView() const { return Cfg; }

	// ---- IAnjiaoEcoApi（37 §2） ----
	virtual FAnjiaoPopulationReadout GetChunkPopulation(FAnjiaoChunkKey ChunkKey) const override;
	virtual int64 OnCreatureKilled(FName CreatureRowId, FAnjiaoCellKey DeathCell) override;
	virtual void RespawnSettle(FAnjiaoChunkKey ChunkKey, FName CreatureRowId) override;
	virtual FAnjiaoGatherNodeReadout GetGatherNodeReadout(FAnjiaoCellKey NodeCell) const override;
	virtual FAnjiaoGatherResult Gather(FName GatherPath, int64 TargetInstanceId, FAnjiaoCellKey NodeCell) override;
	virtual FAnjiaoCarcassReadout GetCarcassReadout(int64 InstanceId) const override;
	virtual FAnjiaoCarcassSettle SettleCarcass(int64 InstanceId) override;
	virtual FAnjiaoTrailEffect GetTrailEffect(int64 CharacterInstanceId, FName CreatureRowId) const override;
	virtual FAnjiaoThermalDemand GetThermalDemand(int64 CharacterInstanceId) const override;
	virtual FAnjiaoEcoDailyOutcome DailySettlement(int64 AnchorSimSeconds) override;

	/** [玩测脚手架] 采集节点行 ID 只读反射口（R5 全链冒烟经 Python 读权威状态；经既有读口转抄，零规则零写）。 */
	UFUNCTION(BlueprintPure, Category = "Anjiao|Playtest")
	FName PlaytestReadNodeRow(int32 CellX, int32 CellY) const
	{
		FAnjiaoCellKey Cell; Cell.X = CellX; Cell.Y = CellY;
		return GetGatherNodeReadout(Cell).NodeRowId;
	}

	/** [玩测脚手架] 采集节点可采位只读反射口（同上；哨兵格 bGatherable=true 但行 ID 空）。 */
	UFUNCTION(BlueprintPure, Category = "Anjiao|Playtest")
	bool PlaytestReadNodeGatherable(int32 CellX, int32 CellY) const
	{
		FAnjiaoCellKey Cell; Cell.X = CellX; Cell.Y = CellY;
		return GetGatherNodeReadout(Cell).bGatherable;
	}

	/** [玩测脚手架] 采集节点再生截止只读反射口（同上；采集后 >0 = 枯竭入再生）。 */
	UFUNCTION(BlueprintPure, Category = "Anjiao|Playtest")
	int64 PlaytestReadNodeRegenDeadline(int32 CellX, int32 CellY) const
	{
		FAnjiaoCellKey Cell; Cell.X = CellX; Cell.Y = CellY;
		return GetGatherNodeReadout(Cell).RegenDeadlineSimSeconds;
	}

	// ---- 事件订阅口（唯一发布点本子系统） ----
	virtual FAnjiaoCarcassSettledSignature& OnCarcassSettled() override { return CarcassSettledSubscribers; }
	virtual FAnjiaoPopulationDepletedSignature& OnPopulationDepleted() override { return PopulationDepletedSubscribers; }
	virtual FAnjiaoCreatureAggroSignature& OnCreatureAggro() override { return CreatureAggroSubscribers; }

	// ---- 上游接缝（装配根 D-7 注入；未绑定即断言报号） ----
	void SetClock(UAnjiaoClockSubsystem* InClock) { Clock = InClock; }
	void SetItemApi(UAnjiaoItemSubsystem* InItem) { Item = InItem; }
	void SetContentApi(const IAnjiaoContentApi* InContent) { Content = InContent; }
	void SetCharacterApi(IAnjiaoCharacterApi* InChar) { Character = InChar; }
	void SetDiceApi(IAnjiaoDiceApi* InDice) { Dice = InDice; }
	void SetDamageableApi(IAnjiaoDamageableApi* InDamageable) { Damageable = InDamageable; }
	/** 区块键换算接缝（WorldIndex 静态助手经装配根注入；CellsPerEdge 走 CAL-SPACE-CHUNK 行）。 */
	void SetChunkKeyResolver(TFunction<FAnjiaoChunkKey(FAnjiaoCellKey)> Fn) { ChunkKeyResolver = MoveTemp(Fn); }
	/** 失温后果转交口（装配根注入：HP 扣减经伤害管线 INTERNAL_FAILURE / 移速比率经叠加贡献项）。 */
	void SetThermalHpSink(TFunction<void(int32)> Fn) { ThermalHpSink = MoveTemp(Fn); }
	void SetThermalMoveSink(TFunction<void(int32, int64)> Fn) { ThermalMoveSink = MoveTemp(Fn); }
	void SetThermalMaxHpSink(TFunction<void(int32, int64)> Fn) { ThermalMaxHpSink = MoveTemp(Fn); }
	/** 失温豁免闸门转交口（DC12 体质豁免失败 → 动作无效 + 2 秒冷却；门控侧消费）。 */
	void SetThermalSaveGateSink(TFunction<void(bool, int64)> Fn) { ThermalSaveGateSink = MoveTemp(Fn); }

	// ---- RUN-ECO-POPULATION 只读面（C7 存档汇总 / 判据用） ----
	const FAnjiaoEcoPopulation& GetPopulation() const { return Population; }

	// ---- C7 存档采集/恢复口（生产路径；MOD-SAV 经桥调用） ----
	void ExportState(FAnjiaoEcoPopulation& OutPopulation) const;
	void ImportState(FAnjiaoEcoPopulation&& InPopulation);

	// ---- 失温周期结算（时钟 provider 钩子驱动；零新 JOB，同 C4 压力 provider 手法） ----

	/** 失温周期 next-due（无活跃失温档 = MAX_int64；供时钟边界集排序）。 */
	int64 GetNextThermalDue() const;
	/** 批量补算失温周期后果到 SimSeconds（扣体力/理智/HP + 移速/上限贡献项；档由缺口现算）。 */
	void SettleThermalTo(int64 SimSeconds);

#if WITH_DEV_AUTOMATION_TESTS
	void InitializeWithConfigForTest(FAnjiaoEcoCfgView&& View, UAnjiaoClockSubsystem* InClock,
		const IAnjiaoContentApi* InContent, UAnjiaoItemSubsystem* InItem);
	/** 测试夹具种群直注口（仅测试编译期可见；生产 writer 仍是本子系统 API）。 */
	FAnjiaoEcoPopulation& GetPopulationForTest() { return Population; }
#endif

#if !UE_BUILD_SHIPPING
	/** [玩测脚手架]（第五十九批）采集节点播种口（仅非 Shipping 构建；writer 仍是本子系统）。
	 *  正式世界生成归 B13/内容批；本口只供玩测灰盒采集点，幂等（已有同格节点不覆盖）。 */
	void SeedPlaytestGatherNode(FAnjiaoCellKey Cell, FName NodeRowId);
#endif

private:
	// ---- 内部助手 ----
	int64 Now() const;
	const FAnjiaoCreatureRow* RequireCreatureRow(FName RowId) const;
	const FAnjiaoEcoCfgRow* RequireCfgRow(FName RowId) const;
	int32 CfgScalar(FName RowId) const;

	/** 尸体 span（CORPSE-SPAN-* by 体型 × 减缓倍率；野外空减缓即基准；经 API-WRL-007 换算绝对秒）。 */
	int64 CarcassSpanOf(FName CreatureRowId, FName SlowdownSourceRowId) const;
	/** 尸体阶段现算（剩余比例 → CORPSE-STAGE-* 行）。 */
	FAnjiaoCarcassReadout CarcassReadoutInternal(int64 InstanceId) const;

	/** 种群上限（SPAWN-CAP-* by 物种；缺行断言报 OPEN-0008）。 */
	int32 PopulationCapOf(FName CreatureRowId) const;
	/** 补刷周期绝对秒（SPAWN-PERIOD-*；枯竭期按倍率延长）。 */
	int64 RespawnPeriodOf(FName CreatureRowId, bool bDepleted) const;

	/** 投/重写 EXP-RESPAWN（OwnerKind=ECO，OwnerId=物种行 ID；区块键经载荷键还原）。 */
	void EnqueueRespawn(FAnjiaoChunkKey ChunkKey, FName CreatureRowId, int64 Deadline);

	/** 发 EVT-ECO-002 枯竭沿（同一区块快进中只发最终一条：事务内延迟）。 */
	void MaybeEmitDepleted(FAnjiaoChunkKey ChunkKey, FName CreatureRowId, int64 DepletionEnd);

	/** EVT-ITEM-004 订阅回调（按 Settler=MOD-ECO 过滤 → SettleCarcass；① 层唯一结算）。 */
	void OnItemExpired(const FAnjiaoItemExpiredEvent& Event);
	/** EXP-RESPAWN 到期回调（唯一补刷入口）。 */
	void OnRespawnExpiry(const FAnjiaoExpiryEntry& Entry);

	/** 采集产出（数量/概率读 TYP-CREATURE-ROW；概率经 API-CHT-DIE；产出入库经 API-ITEM-001）。 */
	void AcquireGatherOutputs(const FAnjiaoCreatureRow& CreatureRow, EAnjiaoQuality Quality, TArray<FAnjiaoItemAmount>& OutOutputs);

	/** 失温档现算（缺口 → THERMAL-BAND-* 行；−1 = 无失温）。 */
	int32 ThermalBandIndexNow() const;
	/** 失温周期规则批量补算（n=floor((now−nextdue)/Period)+1；档内周期恒定 ⇒ 批量与逐帧等价）。 */
	void SettleThermalRule(int64 SimSeconds);

	// ---- 状态（RUN-ECO-POPULATION 唯一 writer = 本子系统） ----
	FAnjiaoEcoPopulation Population;

	FAnjiaoEcoCfgView Cfg;

	/** S5 幂等锚点（-1 = 尚未结算）。 */
	int64 LastDailyAnchor = -1;

	/** 枯竭沿检测缓存（上次发布的枯竭截止；快进首末比较）。 */
	TMap<FAnjiaoChunkKey, TMap<FName, int64>> LastPublishedDepletion;

	/** 失温周期 next-due（绝对秒；非持久化，读档后由档现算重建）。 */
	int64 ThermalNextDueSimSeconds = -1;
	/** 失温持续窗口起点（≥−6 档连续 60 秒未改善 → 失温态 HP 上限 −20；派生缓存）。 */
	int64 FrostbiteSinceSimSeconds = -1;
	/** 失温态是否已激活（HP 上限贡献项已注入；派生缓存，读档后重建）。 */
	bool bHypothermiaActive = false;

	/** 事件订阅口（唯一发布点本子系统）。 */
	FAnjiaoCarcassSettledSignature CarcassSettledSubscribers;
	FAnjiaoPopulationDepletedSignature PopulationDepletedSubscribers;
	FAnjiaoCreatureAggroSignature CreatureAggroSubscribers;

	/** 上游接缝（装配根 D-7 注入）。 */
	UAnjiaoClockSubsystem* Clock = nullptr;
	UAnjiaoItemSubsystem* Item = nullptr;
	const IAnjiaoContentApi* Content = nullptr;
	IAnjiaoCharacterApi* Character = nullptr;
	IAnjiaoDiceApi* Dice = nullptr;
	IAnjiaoDamageableApi* Damageable = nullptr;
	TFunction<FAnjiaoChunkKey(FAnjiaoCellKey)> ChunkKeyResolver;
	TFunction<void(int32)> ThermalHpSink;
	TFunction<void(int32, int64)> ThermalMoveSink;
	TFunction<void(int32, int64)> ThermalMaxHpSink;
	TFunction<void(bool, int64)> ThermalSaveGateSink;

	/** 订阅句柄（Deinitialize 移除）。 */
	FDelegateHandle ItemExpiredHandle;
};