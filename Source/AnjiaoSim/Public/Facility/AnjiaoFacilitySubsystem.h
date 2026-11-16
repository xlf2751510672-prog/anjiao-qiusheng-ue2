// Anjiao · UAnjiaoFacilitySubsystem — MOD-BLD 宿主（C9；模块卡 26 §4 第一行）。
// World 级（UWorldSubsystem，单实例随 World 生死）：设施身份是实例号+行 ID 不是 Actor（残骸无处安放/发号器撞号）。
// 持有：四个 RUN-FACILITY-*（实例/生产槽/损耗层 L3/仓储宿主）+ 设施发号器 NextFacilityInstanceId。
// 口径：ADR-S-0014（D-1 时间单位读法 / D-2 派生全算 / D-3 零新 JOB / D-4 身份与生成权 / D-5 存档面）；
//       40-STATE/44（SM-FACILITY-STATE 派生态机）；30-CONTRACT/36（20 条 + 2 日结算 + 4 EVT）。
// 纪律：零新 JOB-*（EXP-BUILD/EXP-PRODUCTION 经 JOB-EXPIRY-TICK）；零随机/零 HP 写（设施没有 HP 条）；
//       零 SpawnActor（设施 Actor 归 AnjiaoPresentation）；损耗层 L3 唯一 writer = API-BLD-014；
//       损耗层 L2 零字段（余量 = 燃料实例 Quantity 派生）；派生量不落盘；链内零 Flush（I-7）。
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Services/AnjiaoBldApi.h"
#include "Services/AnjiaoContentApi.h"
#include "State/AnjiaoSaveSectionFacility.h"
#include "Facility/AnjiaoFacilityCfgView.h"
#include "AnjiaoFacilitySubsystem.generated.h"

class UAnjiaoClockSubsystem;
class UAnjiaoItemSubsystem;
class IAnjiaoCharacterApi;
class IAnjiaoDiceApi;
class IAnjiaoDamageableApi;

UCLASS()
class ANJIAOSIM_API UAnjiaoFacilitySubsystem : public UWorldSubsystem, public IAnjiaoBldApi
{
	GENERATED_BODY()

public:
	// ---- UWorldSubsystem ----
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	/** 生产路径：受检加载 DT_FacilityCfg（第十四张技术配置表，归 C9）→ 建视图 → 注册 BUILD/PRODUCTION 到期回调 + 季沿订阅。 */
	void LoadFacilityConfig();

	const FAnjiaoFacilityCfgView& GetConfigView() const { return Cfg; }

	// ---- IAnjiaoBldApi（36 §3） ----
	virtual FAnjiaoPlaceCheck CanPlaceAt(FName RowId, EAnjiaoFacilityTier TargetTier, FAnjiaoCellKey AnchorCell) const override;
	virtual FAnjiaoBuildQuote QuoteBuild(FName RowId, EAnjiaoFacilityTier TargetTier, FAnjiaoCellKey AnchorCell) const override;
	virtual FAnjiaoBuildQuote BeginBuild(FName RowId, EAnjiaoFacilityTier TargetTier, FAnjiaoCellKey AnchorCell) override;
	virtual FAnjiaoBuildQuote InterruptBuild(int64 FacilityInstanceId, FName ReasonRowId) override;
	virtual FAnjiaoFacilityReadout FinishBuild(int64 FacilityInstanceId) override;
	virtual FAnjiaoBuildQuote QuoteTeardown(int64 FacilityInstanceId, EAnjiaoTeardownMode Mode) const override;
	virtual FAnjiaoFacilityReadout ExecuteTeardown(int64 FacilityInstanceId, EAnjiaoTeardownMode Mode) override;
	virtual FAnjiaoFacilityReadout GetFacilityReadout(int64 FacilityInstanceId) const override;
	virtual FAnjiaoProductionReadout GetProductionReadout(int64 FacilityInstanceId) const override;
	virtual FAnjiaoFacilityReadout FeedFuel(int64 FacilityInstanceId, int64 ItemInstanceId, int32 Count) override;
	virtual FAnjiaoProductionReadout CommitProduction(FName RecipeRowId, int64 FacilityInstanceId) override;
	virtual FAnjiaoProductionReadout CancelProduction(int64 FacilityInstanceId, int32 SlotIndex) override;
	virtual FAnjiaoProductionReadout CollectProduction(int64 FacilityInstanceId, int32 SlotIndex) override;
	virtual FAnjiaoFacilityReadout SettleWear(int64 FacilityInstanceId, FName DimensionRowId, EAnjiaoWearTrigger Trigger) override;
	virtual FAnjiaoSlowdownReadout GetStorageSlowdown(int64 FacilityInstanceId) const override;
	virtual TArray<FAnjiaoIngredientUsed> GetDeductionOrder(const TArray<FAnjiaoItemAmount>& Need, FAnjiaoCellKey FromCell) const override;
	virtual FAnjiaoRecoveryOutcome SettleProjectileRecovery(int64 FacilityInstanceId, const TArray<int64>& SpentInstanceIds) override;
	virtual FAnjiaoFacilityReadout ExecuteRepair(int64 FacilityInstanceId, int64 ItemInstanceId) override;
	virtual FAnjiaoFacilityReadout ExecuteMaintenance(int64 FacilityInstanceId, int64 ItemInstanceId, EAnjiaoMaintAction Action) override;
	virtual FAnjiaoMedicalReadout GetMedicalReadout(int64 FacilityInstanceId) const override;
	virtual FAnjiaoBldDailyOutcome DailySettlement(int64 AnchorSimSeconds) override;
	virtual FAnjiaoAssessOutcome AssessSettlement(int64 AnchorSimSeconds) override;

	// ---- 事件订阅口（唯一发布点本子系统） ----
	virtual FAnjiaoFacilityStateChangedSignature& OnFacilityStateChanged() override { return StateChangedSubscribers; }
	virtual FAnjiaoBuildFinishedSignature& OnBuildFinished() override { return BuildFinishedSubscribers; }
	virtual FAnjiaoProductionCompletedSignature& OnProductionCompleted() override { return ProductionCompletedSubscribers; }
	virtual FAnjiaoFacilityWearChangedSignature& OnFacilityWearBandChanged() override { return WearChangedSubscribers; }

	// ---- 上游接缝（装配根 D-7 注入；未绑定即断言报号） ----
	void SetClock(UAnjiaoClockSubsystem* InClock) { Clock = InClock; }
	void SetItemApi(UAnjiaoItemSubsystem* InItem) { Item = InItem; }
	void SetContentApi(const IAnjiaoContentApi* InContent) { Content = InContent; }
	void SetCharacterApi(IAnjiaoCharacterApi* InChar) { Character = InChar; }
	/** 维修执行侧：耐久恢复经 MOD-ITEM 自己的路径（本模块不写 CurrentDura）；未绑定则只回写 RepairCount。 */
	void SetRepairSink(TFunction<void(int64)> Fn) { RepairSink = MoveTemp(Fn); }

	// ---- RUN-FACILITY-* 只读面（C7 存档汇总 / 判据用） ----
	const FAnjiaoFacilityInstances& GetInstances() const { return Instances; }
	const FAnjiaoFacilitySlots& GetSlots() const { return Slots; }
	const FAnjiaoFacilityWear& GetWear() const { return Wear; }
	const FAnjiaoFacilityStorage& GetStorage() const { return Storage; }

	/** [玩测脚手架] 设施实例数只读反射口（R5 全链冒烟经 Python 读权威状态；零规则零写）。 */
	UFUNCTION(BlueprintPure, Category = "Anjiao|Playtest")
	int32 PlaytestReadFacilityCount() const { return Instances.Instances.Num(); }

	// ---- C7 存档采集/恢复口（生产路径；MOD-SAV 经桥调用） ----
	void ExportState(FAnjiaoFacilityInstances& OutInstances, FAnjiaoFacilitySlots& OutSlots,
		FAnjiaoFacilityWear& OutWear, FAnjiaoFacilityStorage& OutStorage) const;
	void ImportState(FAnjiaoFacilityInstances&& InInstances, FAnjiaoFacilitySlots&& InSlots,
		FAnjiaoFacilityWear&& InWear, FAnjiaoFacilityStorage&& InStorage);

#if WITH_DEV_AUTOMATION_TESTS
	void InitializeWithConfigForTest(FAnjiaoFacilityCfgView&& View, UAnjiaoClockSubsystem* InClock,
		const IAnjiaoContentApi* InContent, UAnjiaoItemSubsystem* InItem);
#endif

private:
	// ---- 内部助手 ----
	int64 Now() const;
	FAnjiaoFacilityEntry* FindInstance(int64 FacilityInstanceId);
	const FAnjiaoFacilityEntry* FindInstance(int64 FacilityInstanceId) const;
	const FAnjiaoFacilityRow* RequireFacilityRow(FName RowId) const;

	/** 派生状态档（SM-FACILITY-STATE 守卫；燃料余量经物品面现算）。 */
	EAnjiaoFacilityState StateOf(const FAnjiaoFacilityEntry& Entry) const;
	/** 燃料实例余量（派生：Quantity；空槽/不存在 = 0）。 */
	int32 FuelQuantityOf(const FAnjiaoFacilityEntry& Entry) const;
	/** 任一 L3 维度到停产档（守卫输入）。 */
	bool AnyWearHalted(int64 FacilityInstanceId) const;

	/** 发 EVT-BLD-001 跨档沿（首末态比较，快进只发最终一条）。 */
	void MaybeEmitStateChanged(int64 FacilityInstanceId, EAnjiaoFacilityState PrevState);
	/** 发 EVT-BLD-004 损耗层 L3 跨档沿（只发沿）。 */
	void MaybeEmitWearChanged(int64 FacilityInstanceId, FName DimensionRowId, FName PrevBand, FName NewBand);

	/** 原子扣料（先全量校验再逐条 RemoveItem；任一失败整单回滚，GWT-BLD-09/CRAFT-03）。 */
	bool DeductMaterialsAtomic(const TArray<FAnjiaoIngredientUsed>& Plan, FName ReasonRowId, TArray<FAnjiaoItemAmount>& OutDeducted);
	/** 产出入库（经 API-ITEM-001；禁止在 013 之外产出入库）。 */
	void AcquireOutputs(const FAnjiaoFacilityRow& FacilityRow, int64 FacilityInstanceId, TArray<int64>& OutProductIds);

	/** 投/撤到期项（EXP-BUILD/EXP-PRODUCTION；OwnerKind=FACILITY，OwnerId=实例号 FName）。 */
	int64 EnqueueFacilityExpiry(EAnjiaoExpiryCategory Category, int64 Deadline, int64 FacilityInstanceId, int32 SlotIndex);
	void RemoveFacilityExpiry(int64 FacilityInstanceId, int32 SlotIndex);

	/** 到期回调（BUILD → FinishBuild；PRODUCTION → CollectProduction；唯一合法驱动方）。 */
	void OnBuildExpiry(const FAnjiaoExpiryEntry& Entry);
	void OnProductionExpiry(const FAnjiaoExpiryEntry& Entry);
	/** 季沿订阅（PER_SEASON 维度推进；EVT-WRL-004）。 */
	void OnSeasonChanged(const FAnjiaoSeasonChangedEvent& Event);

	/** 仓储宿主同步（落成/拆除时；只存宿主与减缓来源，不存内容）。 */
	void SyncStorageHost(int64 FacilityInstanceId, const FAnjiaoFacilityRow& FacilityRow, bool bRemove);

	/** 损耗层 L3 维度初始化（落成时按 WEAR-L3-* 行建维度；维度集合随设施条目增删）。 */
	void InitWearDimensions(int64 FacilityInstanceId, FName FacilityRowId);

	// ---- 状态（RUN-FACILITY-* 唯一 writer = 本子系统） ----
	FAnjiaoFacilityInstances Instances;
	FAnjiaoFacilitySlots Slots;
	FAnjiaoFacilityWear Wear;
	FAnjiaoFacilityStorage Storage;

	FAnjiaoFacilityCfgView Cfg;

	/** S3 幂等锚点（-1 = 尚未结算）。 */
	int64 LastDailyAnchor = -1;

	/** 到期项索引（实例号×槽序 → SeqId；撤项用；非持久化，读档后由队列重建）。 */
	TMap<int64, int64> BuildExpirySeqByInstance;                 // 建造到期（每实例一项）
	TMap<TPair<int64, int32>, int64> ProductionExpirySeqBySlot;  // 生产到期（每槽一项）

	/** 状态沿检测缓存（上次发布的态；快进首末比较）。 */
	TMap<int64, EAnjiaoFacilityState> LastPublishedState;

	/** 事件订阅口（唯一发布点本子系统）。 */
	FAnjiaoFacilityStateChangedSignature StateChangedSubscribers;
	FAnjiaoBuildFinishedSignature BuildFinishedSubscribers;
	FAnjiaoProductionCompletedSignature ProductionCompletedSubscribers;
	FAnjiaoFacilityWearChangedSignature WearChangedSubscribers;

	/** 上游接缝（装配根 D-7 注入）。 */
	UAnjiaoClockSubsystem* Clock = nullptr;
	UAnjiaoItemSubsystem* Item = nullptr;
	const IAnjiaoContentApi* Content = nullptr;
	IAnjiaoCharacterApi* Character = nullptr;
	TFunction<void(int64)> RepairSink;

	/** 季沿订阅句柄（Deinitialize 移除）。 */
	FDelegateHandle SeasonChangedHandle;
};