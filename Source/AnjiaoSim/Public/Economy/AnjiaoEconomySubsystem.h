// Anjiao · UAnjiaoEconomySubsystem — MOD-ECON 宿主（C11；模块卡 30 §4 第一行）。
// 进程级（UGameInstanceSubsystem，照模块卡 §4：跨 World 不销毁以保跨地牢连续）。
// 🧊 第三十一批冻结（ADR-S-0019 D-1）：关系面 RUN-ECON-RELATION / JOB-RAID-ROLL / S7 冻结零代码 ⇒
//   本批不持任何 RUN-* 态（定价/交易全派生即算即返，无持久化状态）；SEC-ECON #19 冻结保留由 MOD-SAV 迁移盖章。
// 持有：DT_EconCfg 配置视图（启动期一次成型）。保留面 API-ECON-001/002 + EVT-ECON-004 + 黑市 + 金币转交。
// 口径：ADR-S-0018（D-1 定价单函数 / D-6 金币归 CHR / D-7 黑市与缺口）；30-CONTRACT/35 保留面。
// 纪律：零金币字段（经 API-CHR-015）；零自掷骰（黑市被骗经 API-CHT-DIE SAMPLING，INV-01）；
//   零 RUN-FACILITY-*/RUN-ITEM-*/RUN-CHT-VITALS 赋值（后果转交）；零 SpawnActor；零写盘；零战斗态自持；
//   零增益槽/零叠加合算；定价公式唯一在 AnjiaoEconRules（GWT-ECON-01）。
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Services/AnjiaoEconApi.h"
#include "Services/AnjiaoContentApi.h"
#include "Economy/AnjiaoEconCfgView.h"
#include "AnjiaoEconomySubsystem.generated.h"

class UAnjiaoClockSubsystem;
class IAnjiaoCharacterApi;
class IAnjiaoItemApi;
class IAnjiaoDiceApi;

UCLASS()
class ANJIAOSIM_API UAnjiaoEconomySubsystem : public UGameInstanceSubsystem, public IAnjiaoEconApi
{
	GENERATED_BODY()

public:
	// ---- UGameInstanceSubsystem ----
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** 生产路径：受检加载 DT_EconCfg（第十一张技术配置表，归 C11）→ 建视图（PRICE-* 启动断言）。 */
	void LoadEconConfig();

	const FAnjiaoEconCfgView& GetConfigView() const { return Cfg; }

	// ---- IAnjiaoEconApi（35 §2 保留面） ----
	virtual FAnjiaoPriceQuote QuotePrice(FName ItemRowId, EAnjiaoPriceKind Kind,
		EAnjiaoMerchantKind MerchantKind, FName FactionRowId, int32 Quantity) const override;
	virtual FAnjiaoTradeOutcome ExecuteTrade(FName ItemRowId, EAnjiaoPriceKind Kind,
		EAnjiaoMerchantKind MerchantKind, FName FactionRowId, int32 Quantity, int64 InstanceId) override;
	virtual FAnjiaoTradeCompletedSignature& OnTradeCompleted() override { return TradeCompletedSubscribers; }

	// ---- 上游接缝（装配根 D-7 注入；未绑定即断言报号） ----
	void SetClock(UAnjiaoClockSubsystem* InClock) { Clock = InClock; }
	void SetContentApi(const IAnjiaoContentApi* InContent) { Content = InContent; }
	void SetCharacterApi(IAnjiaoCharacterApi* InChar) { Character = InChar; }
	void SetItemApi(IAnjiaoItemApi* InItem) { Item = InItem; }
	void SetDiceApi(IAnjiaoDiceApi* InDice) { Dice = InDice; }
	/** 背包容器行 ID（买入入包目标；创建链 B15 约定，测试夹具直注）。 */
	void SetBackpackContainer(FName InContainer) { BackpackContainer = InContainer; }

#if WITH_DEV_AUTOMATION_TESTS
	/** 测试夹具注入口：直构配置视图 + 指定上游，绕过资产加载（与生产 LoadEconConfig 同成型路径）。 */
	void InitializeWithConfigForTest(FAnjiaoEconCfgView&& View, UAnjiaoClockSubsystem* InClock, const IAnjiaoContentApi* InContent);
#endif

private:
	// ---- 内部助手 ----
	int64 Now() const;
	const FAnjiaoItemRow* RequireItemRow(FName RowId) const;
	const FAnjiaoEconCfgRow* RequireCfgRow(FName RowId) const;
	int32 CfgScalar(FName RowId) const;

	/** 魅力调整值（API-CHR-001 实时值 → AnjiaoAttributeRules::AbilityModifierOf；只作用买价）。 */
	int32 CharismaModOf() const;
	/** 金币余额读数（经角色 GetAttributes().GoldBalance；本模块零金币字段）。 */
	double GoldBalanceOf() const;
	/** 奇物判定（内容行 Tags 含「奇物」标签；OPEN-0171 黑市三倍价限量）。 */
	bool IsCurio(const FAnjiaoItemRow* Row) const;
	/** 定价求值（查 PRICE-* 行 → AnjiaoEconRules::UnitPriceOf；三口径同函数唯一一处）。 */
	double UnitPriceOf(const FAnjiaoItemRow* Row, EAnjiaoPriceKind Kind) const;

	// ---- 配置视图（启动期一次成型；本批零 RUN-* 态，冻结面不持） ----
	FAnjiaoEconCfgView Cfg;

	/** 事件订阅口（唯一发布点本子系统）。 */
	FAnjiaoTradeCompletedSignature TradeCompletedSubscribers;

	/** 上游接缝（装配根 D-7 注入）。 */
	UAnjiaoClockSubsystem* Clock = nullptr;
	const IAnjiaoContentApi* Content = nullptr;
	IAnjiaoCharacterApi* Character = nullptr;
	IAnjiaoItemApi* Item = nullptr;
	IAnjiaoDiceApi* Dice = nullptr;
	FName BackpackContainer;
};