// Anjiao · UAnjiaoDungeonSubsystem — MOD-DUN 宿主（C11；模块卡 31 §4 第一行）。
// World 级（UWorldSubsystem，单实例随 World 生死）：实例随 World；唯一性标记面跨地牢连续（存档桥采集回填）。
// 持有：RUN-DUN-INSTANCE + RUN-DUN-INSURANCE（唯一 writer MOD-DUN）+ RUN-UNIQUE-MARKS 的首通/鲸尸字段
//   （唯一清单 AcquiredUniqueRowIds writer MOD-ITEM，本宿主只读它做掉落去重；一面两 writer，ADR-S-0020 D-6）。
// 口径：ADR-S-0020（D-1 实例 World 级 / D-2 四路只组合 / D-3 撤离权威与死亡三层容错 / D-4 保险按实际带出 /
//   D-5 掉落消费唯一源 / D-6 两面三件套 / D-7 行 ID 不冻结枚举）；30-CONTRACT/38 DUN 半边；50-SEQ/56 SEQ-EXTRACT。
// 纪律：零新 JOB-*/EXP-*（入场/掉落/死亡全事件驱动）；零自掷骰（GENERATION/LOOT/SAMPLING 经 API-CHT-DIE，INV-01）；
//   零金币字段（经 API-CHR-015）；零 HP 直写（治疗 API-CHT-005，INV-02）；零 RUN-ITEM-* 赋值（API-ITEM-001/002）；
//   零 AcquiredUniqueRowIds 赋值（writer MOD-ITEM）；零 SpawnActor（袭击队已移除）；零 EVT-ECON-003 消费；
//   零战斗态自持（只读 API-INP-005）；零四路压力单路数值（只组合）；零写盘（API-SAV-001 请求）；先攻零节点。
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Services/AnjiaoDunApi.h"
#include "Services/AnjiaoContentApi.h"
#include "State/AnjiaoSaveSectionDungeon.h"
#include "State/AnjiaoCombatState.h" // FAnjiaoHpZeroCrossEvent（死亡沿回调参数，头文件自足，C10 教训⑤）。
#include "Dungeon/AnjiaoDunCfgView.h"
#include "AnjiaoDungeonSubsystem.generated.h"

class UAnjiaoClockSubsystem;
class IAnjiaoCharacterApi;
class IAnjiaoItemApi;
class IAnjiaoDiceApi;
class IAnjiaoDamageableApi;
class IAnjiaoClsApi;
class IAnjiaoInputApi;
class IAnjiaoSaveApi;

UCLASS()
class ANJIAOSIM_API UAnjiaoDungeonSubsystem : public UWorldSubsystem, public IAnjiaoDunApi
{
	GENERATED_BODY()

public:
	// ---- UWorldSubsystem ----
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	/** 生产路径：受检加载 DT_DunCfg（第十二张技术配置表，归 C11）→ 建视图（INS-* 启动断言）→ 订阅 EVT-CHT-002。 */
	void LoadDunConfig();

	const FAnjiaoDunCfgView& GetConfigView() const { return Cfg; }

	// ---- IAnjiaoDunApi（38 §4） ----
	virtual FAnjiaoDunEnterOutcome EnterDungeon(TConstArrayView<int64> InsuredEquipmentIds) override;
	virtual FAnjiaoDunReadout GetDungeonReadout() const override;
	virtual FAnjiaoDunExtractOutcome Extract() override;
	virtual FAnjiaoDeathOutcome ResolveDeath(EAnjiaoDeathChoice Choice) override;
	virtual FAnjiaoInsuranceSettleOutcome SettleInsurance() override;
	virtual FAnjiaoLootOutcome ConsumeLoot(FName CreatureRowId, FName NodeKey) override;
	virtual bool RegisterFirstClear(FName LayerKey) override;
	virtual FAnjiaoInsuranceQuote QuoteInsurance(int32 InsuredCount) const override;

	// ---- 事件订阅口（唯一发布点本子系统） ----
	virtual FAnjiaoDunEnteredSignature& OnDungeonEntered() override { return EnteredSubscribers; }
	virtual FAnjiaoDunExtractedSignature& OnDungeonExtracted() override { return ExtractedSubscribers; }
	virtual FAnjiaoDunDeathSignature& OnDungeonDeath() override { return DeathSubscribers; }

	// ---- 上游接缝（装配根 D-7 注入；未绑定即断言报号） ----
	void SetClock(UAnjiaoClockSubsystem* InClock) { Clock = InClock; }
	void SetContentApi(const IAnjiaoContentApi* InContent) { Content = InContent; }
	void SetCharacterApi(IAnjiaoCharacterApi* InChar) { Character = InChar; }
	void SetItemApi(IAnjiaoItemApi* InItem) { Item = InItem; }
	void SetDiceApi(IAnjiaoDiceApi* InDice) { Dice = InDice; }
	void SetDamageableApi(IAnjiaoDamageableApi* InDamageable) { Damageable = InDamageable; }
	void SetClsApi(IAnjiaoClsApi* InCls) { Cls = InCls; }
	void SetInputApi(IAnjiaoInputApi* InInput) { Input = InInput; }
	void SetSaveApi(IAnjiaoSaveApi* InSave) { Save = InSave; }
	/** 背包容器行 ID（战利品入包目标；创建链 B15 约定，测试夹具直注）。 */
	void SetBackpackContainer(FName InContainer) { BackpackContainer = InContainer; }
	/** 角色实例号接缝（死亡沿目标判定；装配根经主角色注入）。 */
	void SetCharacterIdentity(FName InRowId, int64 InInstanceId) { CharacterRowId = InRowId; CharacterInstanceId = InInstanceId; }
	/**
	 * C12 RETURN_MENU 世界切换接缝（简单模式死亡三选一；装配根 D-7 注入 OpenLevel 回主菜单）。
	 * 未绑定 ⇒ 只发沿 + 存档请求（C11 行为，世界切换留接缝）；绑定后 ResolveDeath RETURN_MENU 调用它。
	 */
	void SetReturnMenuFn(TFunction<void()> Fn) { ReturnMenuFn = MoveTemp(Fn); }

	/**
	 * C12 角色就位后重订阅死亡沿（创建链/读档生成角色后由装配根调用；LoadDunConfig 时角色未就位）。
	 * 幂等：先撤旧句柄再订阅 EVT-CHT-002（与生产 LoadDunConfig 同路径）。
	 */
	void ResubscribeCharacterEvents();

	// ---- RUN-* 只读面（C7 存档汇总 / 判据用） ----
	const FAnjiaoDunInstance& GetDunInstance() const { return Instance; }
	const FAnjiaoDunInsurance& GetDunInsurance() const { return Insurance; }
	/** 首通键集只读（RUN-UNIQUE-MARKS.DungeonFirstClearKeys，writer MOD-DUN）。 */
	const TArray<FName>& GetDungeonFirstClearKeys() const { return DungeonFirstClearKeys; }
	/** 鲸尸次数只读（RUN-UNIQUE-MARKS.WhaleEventCount，writer MOD-DUN）。 */
	int32 GetWhaleEventCount() const { return WhaleEventCount; }

	// ---- C7 存档采集/恢复口（生产路径；MOD-SAV 经桥调用） ----
	/**
	 * 实例/保险两面 + 唯一性面的 MOD-DUN 份（首通/鲸尸）取出（W5 收面）。
	 * 唯一清单 AcquiredUniqueRowIds writer MOD-ITEM，由桥另从物品侧取（一面两 writer 分字段，ADR-S-0020 D-6）。
	 */
	void ExportState(FAnjiaoDunInstance& OutInstance, FAnjiaoDunInsurance& OutInsurance,
		TArray<FName>& OutFirstClearKeys, int32& OutWhaleCount) const;
	/** 实例/保险两面 + 首通/鲸尸回填（SEQ-LOAD L8 的 MOD-DUN 份；派生量零回填，读档不结算 I-8）。 */
	void ImportState(FAnjiaoDunInstance&& InInstance, FAnjiaoDunInsurance&& InInsurance,
		TArray<FName>&& InFirstClearKeys, int32 InWhaleCount);

#if WITH_DEV_AUTOMATION_TESTS
	/** 测试夹具注入口：直构配置视图 + 指定上游，绕过资产加载（与生产 LoadDunConfig 同成型/订阅路径）。 */
	void InitializeWithConfigForTest(FAnjiaoDunCfgView&& View, UAnjiaoClockSubsystem* InClock, const IAnjiaoContentApi* InContent);
#endif

private:
	// ---- 内部助手 ----
	int64 Now() const;
	const FAnjiaoDunCfgRow* RequireCfgRow(FName RowId) const;
	int32 CfgScalar(FName RowId) const;
	const FAnjiaoCreatureRow* RequireCreatureRow(FName RowId) const;
	const FAnjiaoItemRow* RequireItemRow(FName RowId) const;

	/** 金币余额读数（经 API-CHR-015 余额读口；本模块零金币字段）。 */
	double GoldBalanceOf() const;
	/** 战斗态读数（经 API-INP-005 bBlocksSave；未绑定保守视为非战斗 + 断言）。 */
	bool IsInCombat() const;
	/** 涨价窗口是否激活（派生 = now < DeathSurchargeDeadlineSimSeconds）。 */
	bool IsSurchargeActive() const;
	/** 收益基数现算（实际带出战利品 BaseValueGold 之和 + 金币；死亡未带出=0）。 */
	double CarriedBaseValueOf(bool bDeathNotCarried) const;
	/** 开放撤离点筛选（ExitPoints.bOpen）。 */
	TArray<FName> OpenExitRowIds() const;
	/** 当前层房间是否全清（首通判定输入）。 */
	bool IsLayerCleared(int32 Layer) const;

	/** 生成实例结构（种子已掷定；按 GEN / ROOM / EXIT 行组装配房间/撤离点；缺行断言报 OPEN-0008）。 */
	void BuildInstance(int64 Seed);
	/** 清实例（撤离/死亡结算后；bActive=false + 三集空 + 哨兵）。 */
	void ClearInstance();

	/** 死亡沿回调（EVT-CHT-002：只处理本角色 TO_ZERO；硬核自动复活/终结，简单待 ResolveDeath 选择）。 */
	void OnHpZeroCrossed(const FAnjiaoHpZeroCrossEvent& Event);
	/** 硬核死亡处置（生命险已买⇒复活+涨价+丢未参保；耗尽/未买⇒终结）。 */
	void ResolveHardcoreDeath(FAnjiaoDeathOutcome& Out);
	/** 丢失未带出/未参保战利品（经 API-ITEM-002；参保装备保留）。 */
	void DropUninsuredLoot(FAnjiaoDeathOutcome& Out);

	// ---- 状态（RUN-DUN-INSTANCE / RUN-DUN-INSURANCE 唯一 writer = 本子系统） ----
	FAnjiaoDunInstance Instance;
	FAnjiaoDunInsurance Insurance;
	// RUN-UNIQUE-MARKS 的 MOD-DUN 份（首通/鲸尸，writer MOD-DUN）；唯一清单 AcquiredUniqueRowIds writer MOD-ITEM
	// （经物品侧 GetAcquiredUniqueRowIds 只读去重，一面两 writer 分字段，ADR-S-0020 D-6）。
	TArray<FName> DungeonFirstClearKeys;
	int32 WhaleEventCount = 0;

	FAnjiaoDunCfgView Cfg;

	/** 死亡沿幂等守卫（同一死亡沿只调一次 ResolveDeath；SEQ-EXTRACT I-5）。 */
	bool bDeathPending = false;

	/** 事件订阅口（唯一发布点本子系统）。 */
	FAnjiaoDunEnteredSignature EnteredSubscribers;
	FAnjiaoDunExtractedSignature ExtractedSubscribers;
	FAnjiaoDunDeathSignature DeathSubscribers;

	/** 上游接缝（装配根 D-7 注入）。 */
	UAnjiaoClockSubsystem* Clock = nullptr;
	const IAnjiaoContentApi* Content = nullptr;
	IAnjiaoCharacterApi* Character = nullptr;
	IAnjiaoItemApi* Item = nullptr;
	IAnjiaoDiceApi* Dice = nullptr;
	IAnjiaoDamageableApi* Damageable = nullptr;
	IAnjiaoClsApi* Cls = nullptr;
	IAnjiaoInputApi* Input = nullptr;
	IAnjiaoSaveApi* Save = nullptr;
	FName BackpackContainer;
	FName CharacterRowId;
	int64 CharacterInstanceId = 0;

	/** 订阅句柄（Deinitialize 移除）。 */
	FDelegateHandle HpZeroCrossedHandle;

	/** C12 RETURN_MENU 世界切换接缝（装配根注入；未绑定 ⇒ 只发沿 + 存档请求）。 */
	TFunction<void()> ReturnMenuFn;
};