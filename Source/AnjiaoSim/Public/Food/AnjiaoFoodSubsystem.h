// Anjiao · UAnjiaoFoodSubsystem — MOD-FOOD 宿主（C9；模块卡 27 §4 第一行）。
// World 级（UWorldSubsystem）：出锅槽按 FacilityInstanceId 寻址（不是按厨师），单调计数全局一份。
// 持有：RUN-CRAFT-SLOTS（料理出锅槽）+ RUN-FOOD-MONOTONY（单调计数）；与 MOD-BLD 槽表按 writer 分家。
// 口径：ADR-S-0014（D-2 腐坏/出菜/焦糊/单调/撑胀全派生 / D-3 只投 EXP-SPOILAGE 一类）；
//       30-CONTRACT/39（16 条 + 日结算 + 4 EVT）。
// 纪律：零新 JOB-*；腐坏结算订阅 EVT-ITEM-004 按 Settler=MOD-FOOD 过滤（不重复注册 SPOILAGE，一类一权威）；
//       出菜/焦糊/单调/撑胀全派生（不投到期项、不发沿、不开节拍）；零随机/零伤害自算/零叠加求值；
//       恢复量单一来源 = TYP-FOOD-ROW 两列；增益位零字段（归 B11，只转交 BuffRowId）；链内零 Flush（I-7）。
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Services/AnjiaoFoodApi.h"
#include "Services/AnjiaoContentApi.h"
#include "State/AnjiaoSaveSectionFacility.h"
#include "State/AnjiaoItemState.h"
#include "Food/AnjiaoFoodCfgView.h"
#include "AnjiaoFoodSubsystem.generated.h"

class UAnjiaoClockSubsystem;
class UAnjiaoItemSubsystem;
class UAnjiaoFacilitySubsystem;
class UAnjiaoCharacterComponent;
class IAnjiaoCharacterApi;
class IAnjiaoDiceApi;
class IAnjiaoDamageableApi;

UCLASS()
class ANJIAOSIM_API UAnjiaoFoodSubsystem : public UWorldSubsystem, public IAnjiaoFoodApi
{
	GENERATED_BODY()

public:
	// ---- UWorldSubsystem ----
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	/** 生产路径：受检加载 DT_FoodCfg（第十五张技术配置表，归 C9）→ 建视图 → 订阅 EVT-ITEM-004 + EVT-CHR-001。 */
	void LoadFoodConfig();

	const FAnjiaoFoodCfgView& GetConfigView() const { return Cfg; }

	// ---- IAnjiaoFoodApi（39 §2） ----
	virtual FAnjiaoCraftScan ScanCraftableRecipes(int64 FacilityInstanceId) const override;
	virtual FAnjiaoCraftQuote QuoteRecipe(FName RecipeRowId, int64 FacilityInstanceId) const override;
	virtual FAnjiaoCraftCommitReport CommitCraft(FName RecipeRowId, int64 FacilityInstanceId) override;
	virtual FAnjiaoCraftCancelReport CancelCraft(int64 FacilityInstanceId, int32 SlotIndex) override;
	virtual FAnjiaoCraftCollectReport CollectCraft(int64 FacilityInstanceId, int32 SlotIndex) override;
	virtual FAnjiaoMealValue EvaluateMeal(FName RecipeRowId, const TArray<FAnjiaoIngredientUsed>& ActualIngredients) const override;
	virtual FAnjiaoMonotonyReadout GetMonotonyFactor(FName RecipeRowId) const override;
	virtual FAnjiaoPreprocessReadiness GetPreprocessReadiness(int64 InstanceId) const override;
	virtual FAnjiaoIngestQuote QuoteIngest(int64 InstanceId) const override;
	virtual FAnjiaoIngestOutcome IngestItem(int64 InstanceId) override;
	virtual FAnjiaoIngestInterrupt InterruptIngest() override;
	virtual FAnjiaoSatietyReadout GetSatietyReadout() const override;
	virtual FAnjiaoSpoilageSettle SettleSpoilage(int64 InstanceId) override;
	virtual FAnjiaoFreshnessReadout GetFreshnessReadout(int64 InstanceId) const override;
	virtual FAnjiaoFoodDailyOutcome DailySettlement(int64 AnchorSimSeconds) override;
	virtual FAnjiaoHungerBandEffects GetHungerBandContributions(EAnjiaoPressureBand Band) const override;
	virtual FAnjiaoMetabolismParams GetDailyMetabolism() const override;

	// ---- 事件订阅口（唯一发布点本子系统） ----
	virtual FAnjiaoCraftCollectedSignature& OnCraftCollected() override { return CraftCollectedSubscribers; }
	virtual FAnjiaoFoodSpoiledSignature& OnFoodSpoiled() override { return FoodSpoiledSubscribers; }
	virtual FAnjiaoMealIngestedSignature& OnMealIngested() override { return MealIngestedSubscribers; }
	virtual FAnjiaoMonotonyChangedSignature& OnMonotonyTierChanged() override { return MonotonyChangedSubscribers; }

	// ---- 上游接缝（装配根 D-7 注入） ----
	void SetClock(UAnjiaoClockSubsystem* InClock) { Clock = InClock; }
	void SetItemApi(UAnjiaoItemSubsystem* InItem) { Item = InItem; }
	void SetFacilityApi(UAnjiaoFacilitySubsystem* InFacility) { Facility = InFacility; }
	void SetContentApi(const IAnjiaoContentApi* InContent) { Content = InContent; }
	void SetCharacterApi(IAnjiaoCharacterApi* InChar) { Character = InChar; }
	void SetDiceApi(IAnjiaoDiceApi* InDice) { Dice = InDice; }
	void SetDamageableApi(IAnjiaoDamageableApi* InDamageable) { Damageable = InDamageable; }
	/** 撑胀移速贡献项投递口（→ API-CHT-003 合算；本模块只出贡献项不求值）。 */
	void SetSatietyMoveSink(TFunction<void(int32, int64)> Fn) { SatietyMoveSink = MoveTemp(Fn); }
	/** 撑胀体力恢复修正投递口（→ API-CHR-009；千分比贡献项）。 */
	void SetSatietyVigorSink(TFunction<void(int32, int64)> Fn) { SatietyVigorSink = MoveTemp(Fn); }
	/** 料理增益请求转交口（→ API-MGC-012 唯一入料口，C10；SourceKind=MEAL；未绑定则只记请求不投递）。 */
	void SetBuffRequestSink(TFunction<void(FName, FName, int64)> Fn) { BuffRequestSink = MoveTemp(Fn); }

	// ---- RUN-* 只读面（C7 存档汇总 / 判据用） ----
	const FAnjiaoCraftSlots& GetCraftSlots() const { return CraftSlots; }
	const FAnjiaoFoodMonotony& GetMonotony() const { return MonotonyState; }

	/** 撑胀贡献项读数（供装配根 MoveRatioResolver 合算；派生，窗口内有效）。 */
	int32 GetSatietyMoveRatioPermille() const;

	// ---- C7 存档采集/恢复口 ----
	void ExportState(FAnjiaoCraftSlots& OutSlots, FAnjiaoFoodMonotony& OutMonotony) const;
	void ImportState(FAnjiaoCraftSlots&& InSlots, FAnjiaoFoodMonotony&& InMonotony);

#if WITH_DEV_AUTOMATION_TESTS
	void InitializeWithConfigForTest(FAnjiaoFoodCfgView&& View, UAnjiaoClockSubsystem* InClock,
		const IAnjiaoContentApi* InContent, UAnjiaoItemSubsystem* InItem, UAnjiaoFacilitySubsystem* InFacility);
#endif

private:
	int64 Now() const;
	const FAnjiaoFoodRow* RequireFoodRow(FName RowId) const;
	const FAnjiaoRecipeRow* RequireRecipeRow(FName RowId) const;

	/** 腐坏 span 合成（ShelfLifeDays × 例外倍率 × 减缓倍率；经 API-WRL-007 换算绝对秒）。 */
	int64 SpoilageSpanOf(FName FoodRowId, FName SlowdownSourceRowId) const;
	/** 鲜度内部求值（供 014/006/010 共用）。 */
	FAnjiaoFreshnessReadout FreshnessInternal(int64 InstanceId) const;

	/** EVT-ITEM-004 订阅回调（按 Settler=MOD-FOOD 过滤 → SettleSpoilage；② 层唯一结算）。 */
	void OnItemExpired(const FAnjiaoItemExpiredEvent& Event);
	/** EVT-CHR-001 订阅回调（饥饿档沿重注入/撤销 015 三类贡献项，不得轮询）。 */
	void OnPressureBandChanged(const FAnjiaoPressureBandChangedEvent& Event);

	/** 原子扣料（先全量校验再逐条；任一失败整单回滚，GWT-CRAFT-03）。 */
	bool DeductPlanAtomic(const TArray<FAnjiaoIngredientUsed>& Plan, FName ReasonRowId, TArray<FAnjiaoItemAmount>& OutDeducted);

	/** 单调计数推进（010 调用；跨档发 EVT-FOOD-004）。 */
	void AdvanceMonotony(FName RecipeRowId, int64 AtSimSeconds);

	/** 撑胀窗口内进食次数（派生；SATIETY-* 行给窗口）。 */
	int32 IngestCountInWindow() const;

	// ---- 状态（RUN-CRAFT-SLOTS / RUN-FOOD-MONOTONY 唯一 writer = 本子系统） ----
	FAnjiaoCraftSlots CraftSlots;
	FAnjiaoFoodMonotony MonotonyState;

	FAnjiaoFoodCfgView Cfg;

	/** S2 幂等锚点（-1 = 尚未结算）。 */
	int64 LastDailyAnchor = -1;

	/** 撑胀到期时刻（派生读数的缓存；由注入方持有到期，本模块只记最近一次撑胀到期供读数）。 */
	int64 LastSatietyExpireSimSeconds = -1;
	/** 最近一餐溢出浪费量（派生读数缓存）。 */
	int32 LastOverflowWaste = 0;
	/** 窗口内进食时刻清单（派生撑胀用；不落盘，读档后由单调计数现算重建）。 */
	TArray<int64> RecentIngestTimes;

	/** 事件订阅口（唯一发布点本子系统）。 */
	FAnjiaoCraftCollectedSignature CraftCollectedSubscribers;
	FAnjiaoFoodSpoiledSignature FoodSpoiledSubscribers;
	FAnjiaoMealIngestedSignature MealIngestedSubscribers;
	FAnjiaoMonotonyChangedSignature MonotonyChangedSubscribers;

	/** 上游接缝（装配根 D-7 注入）。 */
	UAnjiaoClockSubsystem* Clock = nullptr;
	UAnjiaoItemSubsystem* Item = nullptr;
	UAnjiaoFacilitySubsystem* Facility = nullptr;
	const IAnjiaoContentApi* Content = nullptr;
	IAnjiaoCharacterApi* Character = nullptr;
	IAnjiaoDiceApi* Dice = nullptr;
	IAnjiaoDamageableApi* Damageable = nullptr;
	TFunction<void(int32, int64)> SatietyMoveSink;
	TFunction<void(int32, int64)> SatietyVigorSink;
	TFunction<void(FName, FName, int64)> BuffRequestSink;

	/** 订阅句柄（Deinitialize 移除）。 */
	FDelegateHandle ItemExpiredHandle;
	FDelegateHandle BandChangedHandle;
};