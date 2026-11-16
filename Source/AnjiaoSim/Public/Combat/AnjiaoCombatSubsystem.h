// Anjiao · UAnjiaoCombatSubsystem — MOD-CHT World 级宿主（C5；模块卡 23 §4）。
// World 级（UWorldSubsystem）：持骰子服务（TSharedRef，非 UObject）+ 战斗配置视图 + 可伤组件登记 + 攻击解析。
// 装配根唯一绑定（D-7）：id="CombatDice"（骰子服务共享指针）+ id="CombatService"（本子系统）。
// 口径：API-CHT-006 攻击骰解析（命中 + 暴击档 + 伤害骰转交管线）；随机流 World 级（ARC-RNG 备选否决）。
// 纪律：零 SpawnActor（Actor 由表现层装配根生成 B15/B13）、零 JOB-*、零自算伤害（转交组件管线）。
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Services/AnjiaoCombatApi.h"
#include "State/AnjiaoSaveEntityEntries.h"
#include "Combat/AnjiaoCombatCfgView.h"
#include "AnjiaoCombatSubsystem.generated.h"

class FAnjiaoDiceService;
class UAnjiaoDamageableComponent;

/**
 * [技术值] C5 攻击组装载荷（API-CHT-006 的上游输入，记 C5 回执）。
 * 攻击者总加值与伤害骰表达式依赖 C8 成长（熟练加值需等级）/ B15 创建链 / 内容武器法术行，
 * 故经接缝解析器组装（同 C4 LevelResolver 手法）；C5 只负责掷骰/暴击判定/转交管线。
 */
struct FAnjiaoAttackBuild
{
	/** 攻击总加值 = 属性调整值 + 熟练加值 + 其他加值（调用方经 API-CHT-002 / API-CHT-003 组装）。 */
	int32 AttackModifier = 0;
	/** 武器/法术行伤害骰（基础式；暴击 ×2 由 C5 按规则③施加，固定加值不翻）。 */
	FAnjiaoDiceExpr DamageExpr;
	/** 固定加值（经 API-CHT-003 求值；暴击不翻倍，ADR-0028 第 4 条③）。 */
	int32 FlatBonus = 0;
};

UCLASS()
class ANJIAOSIM_API UAnjiaoCombatSubsystem : public UWorldSubsystem, public IAnjiaoCombatApi
{
	GENERATED_BODY()

public:
	// ---- UWorldSubsystem ----
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	// ---- IAnjiaoCombatApi ----
	virtual FAnjiaoAttackResolution ResolveAttack(const FAnjiaoAttackIntent& Intent) override;

	/** 生产路径：受检加载 DT_CombatCfg（第十一张技术配置表，归 C5）→ 建视图 → 启动断言。 */
	void LoadCombatConfig();

	/** 骰子服务（装配根取共享指针绑定；宿主是本子系统）。 */
	TSharedRef<FAnjiaoDiceService> GetDiceService() const { return DiceService.ToSharedRef(); }

	/** 配置只读视图（组件初始化时取拷贝）。 */
	const FAnjiaoCombatCfgView& GetConfigView() const { return Cfg; }

	/** 登记/注销可伤组件（创建链 B15 / 怪物生成 B13 生产调用；C5 测试调用）。 */
	void RegisterDamageable(UAnjiaoDamageableComponent* Comp);
	void UnregisterDamageable(UAnjiaoDamageableComponent* Comp);

	/** 按行 ID + 实例号定位可伤组件（行 ID 寻址，禁 Actor 引用；未登记返回 nullptr 由调用方断言）。 */
	UAnjiaoDamageableComponent* FindDamageable(FName RowId, int64 InstanceId) const;

	// ---- C7 存档采集/恢复口（MOD-SAV 经桥调用；随机流恢复经骰子服务 RestoreStreams） ----

	/** 收随机流面（#5 SEC-RNG；只读，BaseSeed + 各域 DrawsUsed）。 */
	const FAnjiaoRngStreams& GetRngStreams() const;

	/** 收逐实体生命体征/减伤面（#6/#7；按行 ID + 实例号寻址，遍历已登记可伤组件）。 */
	void CollectVitalsAndMitigations(TArray<FAnjiaoVitalsEntry>& OutVitals, TArray<FAnjiaoMitigationsEntry>& OutMitigations) const;

	/**
	 * 恢复随机流 + 逐实体面（SEQ-LOAD L8/L9 的 MOD-CHT 份）：随机流逐字恢复（禁重放历史，D-10）；
	 * 逐实体面按行 ID + 实例号定位组件回填（RestoreVitals/RestoreMitigations，越界断言不截断）。
	 * 未登记的实体 ⇒ 返回 false（行 ID 悬空，由 MOD-SAV 断言报号，不静默跳过）。读档不结算（I-8）。
	 */
	bool RestoreFromSave(const FAnjiaoRngStreams& InStreams, const TArray<FAnjiaoVitalsEntry>& InVitals,
		const TArray<FAnjiaoMitigationsEntry>& InMitigations);

	// ---- 上游接缝解析器（C8/B15/内容依赖；未绑定即断言报号，同 C4 LevelResolver 手法） ----

	/** ⛔ C8/B15：攻击组装（攻击者总加值 + 伤害骰 + 固定加值，经 API-CHT-002/003 与内容行）。 */
	void SetAttackBuildResolver(TFunction<FAnjiaoAttackBuild(const FAnjiaoAttackIntent&)> Fn) { AttackBuildResolver = MoveTemp(Fn); }
	/** ⛔ B15/内容：目标 AC 读数（经 API-CHR-013 + API-CHT-001，怪物侧内容行）。 */
	void SetTargetAcResolver(TFunction<int32(FName, int64)> Fn) { TargetAcResolver = MoveTemp(Fn); }

#if WITH_DEV_AUTOMATION_TESTS
	/** 测试夹具注入口（仅测试编译期可见）：直构配置视图 + 指定种子，绕过资产加载。 */
	void InitializeWithConfigForTest(FAnjiaoCombatCfgView&& View, int64 BaseSeed);
#endif

private:
	/** 视图成型 + 启动断言（生产加载与测试注入共用；缺 CRIT-* 行 → 报 OPEN-0008，GWT-CHT-07）。 */
	void BuildConfigView(const TMap<FName, FAnjiaoCombatCfgRow>& Rows);
	void ValidateConfig() const;

	/** 暴击档判定（查 CRIT-* 行；nat20 恒暴击，范围扩展只放宽档位）。 */
	bool IsCriticalRoll(int32 NaturalValue) const;

	/** 骰子服务（非 UObject；本子系统持 TSharedRef，装配根弱观察共享指针）。 */
	TSharedPtr<FAnjiaoDiceService> DiceService;

	/** 配置视图（启动期一次成型）。 */
	FAnjiaoCombatCfgView Cfg;

	/** 已登记可伤组件（弱引用，组件销毁自动失效）。 */
	TArray<TWeakObjectPtr<UAnjiaoDamageableComponent>> Damageables;

	/** 上游接缝解析器（⛔ 未绑定即断言报号；C8/B15/内容依赖）。 */
	TFunction<FAnjiaoAttackBuild(const FAnjiaoAttackIntent&)> AttackBuildResolver;
	TFunction<int32(FName, int64)> TargetAcResolver;
};