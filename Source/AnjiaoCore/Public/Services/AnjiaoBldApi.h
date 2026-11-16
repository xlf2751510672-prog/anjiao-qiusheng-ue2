// Anjiao · IAnjiaoBldApi — MOD-BLD 契约接口（C9；30-CONTRACT/36 BLD 半边 20 条 + 2 日结算 + 4 EVT）。
// 纯虚接口不加 ANJIAOCORE_API（构造/析构内联，避 dllimport 链接错；C7 桥接口同型，C4273 教训）。
// 实现只在 AnjiaoSim（UAnjiaoFacilitySubsystem），注入点唯一在装配根 AnjiaoGame（D-7）。
// 纪律：本模块零新 JOB-*（EXP-BUILD/EXP-PRODUCTION 经 JOB-EXPIRY-TICK）；零随机/零 HP 写（设施没有 HP 条）；
//       损耗层 L3 唯一 writer = API-BLD-014；损耗层 L2 零字段（余量 = 燃料实例 Quantity 派生）；
//       派生量不落盘；一切行值走 DT_FacilityCfg（⛔OPEN-0008），缺行断言报号不猜值。
#pragma once

#include "CoreMinimal.h"
#include "State/AnjiaoFacilityFoodState.h"
#include "State/AnjiaoWorldState.h"
#include "Data/AnjiaoContentEnums.h"
#include "Data/AnjiaoItemEnums.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoFacilityStateChangedSignature, const FAnjiaoFacilityStateChangedEvent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoBuildFinishedSignature, const FAnjiaoBuildFinishedEvent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoProductionCompletedSignature, const FAnjiaoProductionCompletedEvent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoFacilityWearChangedSignature, const FAnjiaoFacilityWearChangedEvent&);

class IAnjiaoBldApi
{
public:
	IAnjiaoBldApi() = default;
	virtual ~IAnjiaoBldApi() = default;

	// ---- 建造面（36 §3.1） ----

	/** API-BLD-001 占地判定唯一入口（纯查询，含残骸占格与多格；判定不在 MOD-WRL）。 */
	virtual FAnjiaoPlaceCheck CanPlaceAt(FName RowId, EAnjiaoFacilityTier TargetTier, FAnjiaoCellKey AnchorCell) const = 0;

	/** API-BLD-002 新建与升级同一报价口（递增项 N 现算；升级不吃递增项）。 */
	virtual FAnjiaoBuildQuote QuoteBuild(FName RowId, EAnjiaoFacilityTier TargetTier, FAnjiaoCellKey AnchorCell) const = 0;

	/** API-BLD-003 原子扣料 + 发号 + 占格 + 写截止 + 投 EXP-BUILD。 */
	virtual FAnjiaoBuildQuote BeginBuild(FName RowId, EAnjiaoFacilityTier TargetTier, FAnjiaoCellKey AnchorCell) = 0;

	/** API-BLD-004 按原因行退料，重写截止时刻（降速）或整条移除（放弃/被砸）。 */
	virtual FAnjiaoBuildQuote InterruptBuild(int64 FacilityInstanceId, FName ReasonRowId) = 0;

	/** API-BLD-005 落成清哨兵 + 此时才扣一次饥饿 + 发 EVT-BLD-002（只准由 EXP-BUILD 回调调用）。 */
	virtual FAnjiaoFacilityReadout FinishBuild(int64 FacilityInstanceId) = 0;

	/** API-BLD-006 拆除/清理残骸/降级三模式报价。 */
	virtual FAnjiaoBuildQuote QuoteTeardown(int64 FacilityInstanceId, EAnjiaoTeardownMode Mode) const = 0;

	/** API-BLD-007 三模式执行（清理残骸后整条实例移除，发号器不回退）。 */
	virtual FAnjiaoFacilityReadout ExecuteTeardown(int64 FacilityInstanceId, EAnjiaoTeardownMode Mode) = 0;

	// ---- 运行面（36 §3.2） ----

	/** API-BLD-008 状态档 + Tier + L3 逐维度 + L2 余量（全派生只读）。 */
	virtual FAnjiaoFacilityReadout GetFacilityReadout(int64 FacilityInstanceId) const = 0;

	/** API-BLD-009 逐槽读数与并行槽数上限。 */
	virtual FAnjiaoProductionReadout GetProductionReadout(int64 FacilityInstanceId) const = 0;

	/** API-BLD-010 损耗层 L2 唯一入口（驱动相容校验在此；换件即换指向，旧件余量不并入）。 */
	virtual FAnjiaoFacilityReadout FeedFuel(int64 FacilityInstanceId, int64 ItemInstanceId, int32 Count) = 0;

	/** API-BLD-011 非料理生产链：原子扣料 + 写 InputPlan + 投 EXP-PRODUCTION。 */
	virtual FAnjiaoProductionReadout CommitProduction(FName RecipeRowId, int64 FacilityInstanceId) = 0;

	/** API-BLD-012 按 InputPlan 原额退还 + 释放槽 + 撤到期项。 */
	virtual FAnjiaoProductionReadout CancelProduction(int64 FacilityInstanceId, int32 SlotIndex) = 0;

	/** API-BLD-013 到期回调产出入库 + 推进 PER_OUTPUT 维度（只准由 EXP-PRODUCTION 回调调用）。 */
	virtual FAnjiaoProductionReadout CollectProduction(int64 FacilityInstanceId, int32 SlotIndex) = 0;

	/** API-BLD-014 损耗层 L3 唯一 writer（调用方只报维度与触发标签，不报数值）。 */
	virtual FAnjiaoFacilityReadout SettleWear(int64 FacilityInstanceId, FName DimensionRowId, EAnjiaoWearTrigger Trigger) = 0;

	// ---- 仓储与产业面（36 §3.3） ----

	/** API-BLD-015 只出来源行 ID 与宿主容器行（倍率值零字段，OPEN-0231/0232）。 */
	virtual FAnjiaoSlowdownReadout GetStorageSlowdown(int64 FacilityInstanceId) const = 0;

	/** API-BLD-016 扣料族序计划（不扣料；执行侧只执行不重排）。 */
	virtual TArray<FAnjiaoIngredientUsed> GetDeductionOrder(const TArray<FAnjiaoItemAmount>& Need, FAnjiaoCellKey FromCell) const = 0;

	/** API-BLD-017 弹药回收产出结算（回收率行值 ⛔OPEN-0008）。 */
	virtual FAnjiaoRecoveryOutcome SettleProjectileRecovery(int64 FacilityInstanceId, const TArray<int64>& SpentInstanceIds) = 0;

	/** API-BLD-018 维修执行（成本取自 API-ITEM-014；回写 RepairCount 只能加一；不写 CurrentDura）。 */
	virtual FAnjiaoFacilityReadout ExecuteRepair(int64 FacilityInstanceId, int64 ItemInstanceId) = 0;

	/** API-BLD-019 保养四动作执行（成本取自 API-ITEM-015）。 */
	virtual FAnjiaoFacilityReadout ExecuteMaintenance(int64 FacilityInstanceId, int64 ItemInstanceId, EAnjiaoMaintAction Action) = 0;

	/** API-BLD-020 医疗防疫四件只读产能（效果侧零字段，OPEN-0233）。 */
	virtual FAnjiaoMedicalReadout GetMedicalReadout(int64 FacilityInstanceId) const = 0;

	// ---- 日结算（36 §3.4；SEQ-DAILY-TICK S3/S6） ----

	/** API-BLD-DAILY（S3）：到期对账补算 + L2 每日税 + PER_PERIOD_DAY 维度推进（幂等键 = 锚点）。 */
	virtual FAnjiaoBldDailyOutcome DailySettlement(int64 AnchorSimSeconds) = 0;

	/** API-BLD-DAILY-ASSESS（S6）：F 档双因子与住所品质输入面读数（结论归 MOD-ECON，B12）。 */
	virtual FAnjiaoAssessOutcome AssessSettlement(int64 AnchorSimSeconds) = 0;

	// ---- 事件订阅口（唯一发布点 MOD-BLD） ----

	virtual FAnjiaoFacilityStateChangedSignature& OnFacilityStateChanged() = 0;   // EVT-BLD-001
	virtual FAnjiaoBuildFinishedSignature& OnBuildFinished() = 0;                 // EVT-BLD-002
	virtual FAnjiaoProductionCompletedSignature& OnProductionCompleted() = 0;     // EVT-BLD-003
	virtual FAnjiaoFacilityWearChangedSignature& OnFacilityWearBandChanged() = 0; // EVT-BLD-004
};