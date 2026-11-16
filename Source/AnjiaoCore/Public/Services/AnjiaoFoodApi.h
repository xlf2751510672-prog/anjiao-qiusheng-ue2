// Anjiao · IAnjiaoFoodApi — MOD-FOOD 契约接口（C9；30-CONTRACT/39 十六条 + 日结算 + 4 EVT）。
// 纯虚接口不加 ANJIAOCORE_API（构造/析构内联，避 dllimport 链接错；C7 桥接口同型，C4273 教训）。
// 实现只在 AnjiaoSim（UAnjiaoFoodSubsystem），注入点唯一在装配根 AnjiaoGame（D-7）。
// 纪律：本模块零新 JOB-*、只投 EXP-SPOILAGE 一类（经 MOD-ITEM 绑定，订阅 EVT-ITEM-004 按 Settler 结算）；
//       出菜/焦糊/单调/撑胀全派生（不投到期项、不发沿、不开节拍）；零随机/零伤害自算/零叠加求值；
//       恢复量单一来源 = TYP-FOOD-ROW 两列（公式不重算、CraftMult 不再乘）；增益位零字段（归 B11，只转交 BuffRowId）；
//       一切行值走 DT_FoodCfg（⛔OPEN-0008），缺行断言报号不猜值。
#pragma once

#include "CoreMinimal.h"
#include "State/AnjiaoFacilityFoodState.h"
#include "Data/AnjiaoCharacterEnums.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoCraftCollectedSignature, const FAnjiaoCraftCollectedEvent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoFoodSpoiledSignature, const FAnjiaoFoodSpoiledEvent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoMealIngestedSignature, const FAnjiaoMealIngestedEvent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoMonotonyChangedSignature, const FAnjiaoMonotonyChangedEvent&);

class IAnjiaoFoodApi
{
public:
	IAnjiaoFoodApi() = default;
	virtual ~IAnjiaoFoodApi() = default;

	// ---- 制作面（39 §2.1） ----

	/** API-FOOD-001 扫描半径内可做食谱 + 三档高亮 + 缺项清单（纯查询；过滤规则走 SCAN-* 行）。 */
	virtual FAnjiaoCraftScan ScanCraftableRecipes(int64 FacilityInstanceId) const = 0;

	/** API-FOOD-002 逐料需求 + 扣料来源计划（一次算出）+ 节拍时长（纯查询）。 */
	virtual FAnjiaoCraftQuote QuoteRecipe(FName RecipeRowId, int64 FacilityInstanceId) const = 0;

	/** API-FOOD-003 原子扣料 + 占出锅槽 + 写绝对出菜秒 + 记退还计划（耗材税转 API-BLD-010）。 */
	virtual FAnjiaoCraftCommitReport CommitCraft(FName RecipeRowId, int64 FacilityInstanceId) = 0;

	/** API-FOOD-004 按 RefundPlan 原额退还 + 释放槽（无到期项可撤）。 */
	virtual FAnjiaoCraftCancelReport CancelCraft(int64 FacilityInstanceId, int32 SlotIndex) = 0;

	/** API-FOOD-005 出菜入库 + 求值 + 投腐坏绑定 + 发 EVT-FOOD-001（焦糊派生，不删槽不丢料）。 */
	virtual FAnjiaoCraftCollectReport CollectCraft(int64 FacilityInstanceId, int32 SlotIndex) = 0;

	/** API-FOOD-006 一餐求值唯一权威（纯函数；基准直接读 TYP-FOOD-ROW 两列）。 */
	virtual FAnjiaoMealValue EvaluateMeal(FName RecipeRowId, const TArray<FAnjiaoIngredientUsed>& ActualIngredients) const = 0;

	/** API-FOOD-007 单调窗口与五档系数现算（纯函数；次数落盘、系数不落盘）。 */
	virtual FAnjiaoMonotonyReadout GetMonotonyFactor(FName RecipeRowId) const = 0;

	/** API-FOOD-008 七项预处理就绪度（零新增持久化字段；已做 = 实例 RowId 比对）。 */
	virtual FAnjiaoPreprocessReadiness GetPreprocessReadiness(int64 InstanceId) const = 0;

	// ---- 进食面（39 §2.2） ----

	/** API-FOOD-009 进食报价（时长档/预计恢复/风险档/是否撑胀；动作锁定归 B10）。 */
	virtual FAnjiaoIngestQuote QuoteIngest(int64 InstanceId) const = 0;

	/** API-FOOD-010 六件事唯一编排口（饮水风险→患病分支只掷骰不投递，OPEN-0233）。 */
	virtual FAnjiaoIngestOutcome IngestItem(int64 InstanceId) = 0;

	/** API-FOOD-011 打断的食物损失与理智惩罚（损失量走 INGEST-INTERRUPT-* 行）。 */
	virtual FAnjiaoIngestInterrupt InterruptIngest() = 0;

	/** API-FOOD-012 撑胀/单调/溢出浪费只读面板出口（全派生）。 */
	virtual FAnjiaoSatietyReadout GetSatietyReadout() const = 0;

	// ---- 腐坏结算面（39 §2.3） ----

	/** API-FOOD-013 ② 层腐坏唯一结算入口（Settler=MOD-FOOD；由 EVT-ITEM-004 驱动，零新 JOB）。 */
	virtual FAnjiaoSpoilageSettle SettleSpoilage(int64 InstanceId) = 0;

	/** API-FOOD-014 层与剩余比例现算（剧毒是派生 bool 不占层位；允许查已腐败件）。 */
	virtual FAnjiaoFreshnessReadout GetFreshnessReadout(int64 InstanceId) const = 0;

	// ---- 日结算与档值面（39 §2.4） ----

	/** API-FOOD-DAILY（S2）：腐坏到期对账补算（走 013 同一入口）+ 库存只减不增断言（幂等键 = 锚点）。 */
	virtual FAnjiaoFoodDailyOutcome DailySettlement(int64 AnchorSimSeconds) = 0;

	/** API-FOOD-015 缺粮档三类贡献项（不含扣血；档成员用 TYP-PRESSURE-BAND，不建第二套）。 */
	virtual FAnjiaoHungerBandEffects GetHungerBandContributions(EAnjiaoPressureBand Band) const = 0;

	/** API-FOOD-016 日代谢四参数纯出口（不计账；计账唯一在 API-CHR-DAILY）。 */
	virtual FAnjiaoMetabolismParams GetDailyMetabolism() const = 0;

	// ---- 事件订阅口（唯一发布点 MOD-FOOD） ----

	virtual FAnjiaoCraftCollectedSignature& OnCraftCollected() = 0;     // EVT-FOOD-001
	virtual FAnjiaoFoodSpoiledSignature& OnFoodSpoiled() = 0;           // EVT-FOOD-002
	virtual FAnjiaoMealIngestedSignature& OnMealIngested() = 0;         // EVT-FOOD-003
	virtual FAnjiaoMonotonyChangedSignature& OnMonotonyTierChanged() = 0; // EVT-FOOD-004
};