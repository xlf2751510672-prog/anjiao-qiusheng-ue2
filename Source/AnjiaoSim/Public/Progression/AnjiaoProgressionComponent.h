// Anjiao · UAnjiaoProgressionComponent — MOD-CLS 成长宿主（C8；模块卡 25 §4 第一行）。
// Actor 级（UActorComponent，AnjiaoSim；接口 IAnjiaoClsApi 在 AnjiaoCore），与 UAnjiaoCharacterComponent 并列。
// 持有：RUN-CLS-PROGRESSION（唯一 writer = 本组件，ARC-OWNERSHIP D-5）。
// 口径：ADR-S-0016（D-1 派生零落盘 / D-4 可分配点只请求 / D-7 先攻取消 / D-8 行 ID 不冻结枚举 + OnceXpKeys 单点）；
//       30-CONTRACT/38（13 签名 + 2 EVT）。求值半边在 AnjiaoClsRules（Core 纯函数）。
// 纪律：零 SpawnActor/Destroy、零随机（INV-01）、零 HP 写（INV-02）、零 JOB-*/零 EXP-*（成长无周期节拍）、
//       零事件订阅（调用驱动）、零先攻（⛔OPEN-0235）；对 RUN-CHR-ATTRIBUTES/RUN-INP-ACTION-GATE 赋值点 = 0。
// 接缝：可分配点请求（API-CHR-014）/ 时钟读数 / 升级 HP 回满转交（MOD-CHT，✅OPEN-0225）—— TFunction 未绑定即断言报号。
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Services/AnjiaoClsApi.h"
#include "State/AnjiaoSaveSectionProgression.h"
#include "Progression/AnjiaoClsCfgView.h"
#include "AnjiaoProgressionComponent.generated.h"

UCLASS(ClassGroup = (Anjiao), meta = (BlueprintSpawnableComponent))
class ANJIAOSIM_API UAnjiaoProgressionComponent : public UActorComponent, public IAnjiaoClsApi
{
	GENERATED_BODY()

public:
	UAnjiaoProgressionComponent();

	// ---- IAnjiaoClsApi（38 §2；求值半边转调 AnjiaoClsRules） ----
	virtual FAnjiaoLevelReadout GetLevelReadout() const override;
	virtual FAnjiaoXpGrantOutcome GrantXp(FName SourceRowId, int32 Times) override;
	virtual FAnjiaoXpGrantOutcome GrantXpOnce(FName SourceRowId, FName OnceKey) override;
	virtual int32 HpFixedPerLevel(FName ClassRowId) const override;
	virtual int32 GetProficiencyBonus() const override;
	virtual bool IsProficient(FName ProficiencyRowId) const override;
	virtual FAnjiaoCasterReadout GetCasterReadout() const override;
	virtual bool SetProficiencies(TConstArrayView<FName> RowIds) override;
	virtual TArray<FName> GetProficiencyRows() const override;
	virtual bool SelectSubclass(FName SubclassRowId) override;
	virtual bool SelectFightingStyle(FName StyleRowId) override;
	virtual bool SelectWeaponMastery(FName MasteryRowId) override;
	virtual FName GetWeaponMasterySelection() const override;
	virtual FAnjiaoFeatureReadout GetFeatureReadout(FName FeatureRowId) const override;
	virtual TArray<FAnjiaoFeatureReadout> GetUnlockedFeatures() const override;
	virtual bool SpendFeatureUse(FName FeatureRowId) override;
	virtual void ResetFeatureUses(EAnjiaoRestKind RestKind) override;
	virtual TArray<FAnjiaoStackContribution> GetStyleContributions() const override;
	virtual FAnjiaoStackContribution GetAttackIntervalContribution() const override;
	virtual FAnjiaoLevelChangedSignature& OnLevelChanged() override { return LevelChangedSubscribers; }
	virtual FAnjiaoFeatureResetSignature& OnFeatureUsesReset() override { return FeatureResetSubscribers; }

	// ---- 配置与状态注入 ----

	/** 生产路径：传入已受检加载并启动断言通过的配置视图（拷贝）。 */
	void InitializeWithConfig(const FAnjiaoClsCfgView& InCfg);

	/** 创建时选定职业（SEQ-CHAR-CREATE 归 B15；终身不可改，第二次短路）。 */
	void InitializeClass(FName InClassRowId);

	/** RUN-CLS-PROGRESSION 只读面（C7 存档汇总 / 判据用；唯一 writer 仍是本组件写入口）。 */
	const FAnjiaoClsProgression& GetProgression() const { return Progression; }

	/**
	 * C7 读档恢复口（SEQ-LOAD L8 的 MOD-CLS 份；MOD-SAV 经桥调用）：成长面整体回填。
	 * 唯一 writer 仍是本组件；派生量零回填、读档后现算；OnceXpKeys/FeatureUses 逐字恢复（不重算）。
	 * 读档不结算（I-8）：不授予 XP、不发沿。
	 */
	void RestoreFromSave(const FAnjiaoClsProgression& InProgression);

	// ---- 接缝解析器（未绑定即断言报号；本模块零自研加点/HP/随机） ----

	/** ⛔ API-CHR-014：升级请求加可分配点（writer MOD-CHR；同一升级沿只准调一次，幂等键 = 新等级）。 */
	void SetPointsRequestSink(TFunction<void(int32, FName)> Fn) { PointsRequestSink = MoveTemp(Fn); }
	/** 时钟读数接缝：事件载荷盖戳取当前绝对 SimSeconds（未绑定 = 0，测试不校验时刻）。 */
	void SetSimSecondsResolver(TFunction<int64()> Fn) { SimSecondsResolver = MoveTemp(Fn); }
	/** ⛔ MOD-CHT（✅OPEN-0225）：升级 HP 回满转交（每升一级调一次；未绑定则只记账不回满，接缝）。 */
	void SetLevelUpHpSink(TFunction<void(int32)> Fn) { LevelUpHpSink = MoveTemp(Fn); }
	/**
	 * ⛔ C12 API-CHR-003 加点消费转交（EVT-UI-008 → MOD-CHR）：把玩家选定的基础值与增量交给角色组件，
	 * 由 MOD-CHR 校验可分配余额并消费（writer 唯一 MOD-CHR，GWT-CLS-02）。返回 true=已分配。
	 * 未绑定 ⇒ AllocateAbilityPoint 返回 false（接缝，不静默改属性）。
	 */
	void SetAllocatePointSink(TFunction<bool(EAnjiaoAbility, int32)> Fn) { AllocatePointSink = MoveTemp(Fn); }

	/**
	 * C12 成长节点自由分配（EVT-UI-008 → API-CHR-003；↑ 需/12-character 3.1.2b）。
	 * 只发起请求：经 AllocatePointSink 转交 MOD-CHR 校验余额并写基础值 + 消费 DistributablePoints。
	 * 本组件零 RUN-CHR-ATTRIBUTES 赋值（GWT-CLS-02）；余额不足/越界由 MOD-CHR 拒绝。
	 */
	bool AllocateAbilityPoint(EAnjiaoAbility Attr, int32 NewScore);

#if WITH_DEV_AUTOMATION_TESTS
	/** 测试夹具注入口（仅测试编译期可见）：直构配置视图 + 初始成长面，绕过资产加载与创建链 B15。 */
	void InitializeForTest(FAnjiaoClsCfgView&& InCfg, FAnjiaoClsProgression&& InProgression);
#endif

private:
	/** 当前绝对模拟秒（时钟读数接缝）。 */
	int64 CurrentSimSeconds() const;

	/** XP 授予共同内部实现（GrantXp/GrantXpOnce 共用；写 XpTotal/Level + 连升沿 + 请求加点）。 */
	FAnjiaoXpGrantOutcome GrantXpInternal(FName SourceRowId, int32 XpAmount);

	/** 升级沿发布 + 请求加点 + HP 回满转交（每升一级恰一次）。 */
	void EmitLevelUps(int32 OldLevel, int32 NewLevel);

	/** 一次性选定共同守卫（等级已达 + 行属可选集 + 当前字段为空）。 */
	bool CanSelectOnce(FName RowId, int32 RequiredLevel, FName CurrentSelection) const;

	// ---- 状态（RUN-CLS-PROGRESSION 唯一 writer = 本组件） ----
	FAnjiaoClsProgression Progression;

	/** 配置视图拷贝（启动期一次注入；派生只读它）。 */
	FAnjiaoClsCfgView Cfg;

	/** 休息幂等锚点：上次清零的休息周期标识（同一周期重复调用短路；以 RestKind + 周期序号为键）。 */
	int64 LastResetCycleKey = -1;

	/** 事件订阅口（唯一发布点本组件）。 */
	FAnjiaoLevelChangedSignature LevelChangedSubscribers;
	FAnjiaoFeatureResetSignature FeatureResetSubscribers;

	/** 接缝解析器（⛔ 未绑定即断言报号）。 */
	TFunction<void(int32, FName)> PointsRequestSink;
	TFunction<int64()> SimSecondsResolver;
	TFunction<void(int32)> LevelUpHpSink;
	TFunction<bool(EAnjiaoAbility, int32)> AllocatePointSink;
};