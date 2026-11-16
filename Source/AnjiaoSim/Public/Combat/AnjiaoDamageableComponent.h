// Anjiao · UAnjiaoDamageableComponent — MOD-CHT 可伤宿主（C5；模块卡 23 §4 第三行）。
// Actor 级（UActorComponent，AnjiaoSim；接口 IAnjiaoDamageableApi 在 AnjiaoCore）。
// 持有：RUN-CHT-VITALS + RUN-CHT-MITIGATIONS（唯一 writer = 本组件，ARC-OWNERSHIP D-5）。
// 口径：ADR-S-0010（D-2 同步纯链 / D-3 HP 面 / D-5 决胜键 / D-7 存储面）；30-CONTRACT/33（004/005/DAMAGE + 2 EVT）。
// 纪律：零 SpawnActor/Destroy、零随机（INV-01：伤害骰经骰子服务接缝）、零实时秒、零 JOB-*（管线同步纯链）、
//       MaxHp/合成倍率/免疫缓存全派生不落盘（GWT-CHT-08）、死亡结论不发布（只发跨零沿）。
// 接缝：MaxHp 上限解析器（OPEN-0225，未绑定断言）/ 骰子服务（伤害骰）/ 时钟读数（盖戳）。
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Services/AnjiaoCombatApi.h"
#include "State/AnjiaoCombatState.h"
#include "AnjiaoDamageableComponent.generated.h"

class FAnjiaoDiceService;

UCLASS(ClassGroup = (Anjiao), meta = (BlueprintSpawnableComponent))
class ANJIAOSIM_API UAnjiaoDamageableComponent : public UActorComponent, public IAnjiaoDamageableApi
{
	GENERATED_BODY()

public:
	UAnjiaoDamageableComponent();

	// ---- IAnjiaoDamageableApi（33 §2） ----
	virtual void InjectMitigation(const FAnjiaoMitigationEntry& Entry) override;
	virtual int32 RevokeMitigation(FName SourceId) override;
	virtual int32 ApplyHpDelta(int32 Delta, FName CauseId) override;
	virtual FAnjiaoDamageResolved ApplyDamage(const FAnjiaoDamageRequest& Request) override;
	virtual const FAnjiaoVitals& GetVitals() const override { return Vitals; }
	virtual const FAnjiaoMitigations& GetMitigations() const override { return Mitigations; }
	virtual int32 GetCurrentHp() const override { return Vitals.CurrentHp; }
	virtual int32 GetMaxHp() const override;
	virtual FAnjiaoDamageResolvedSignature& OnDamageResolved() override { return DamageResolvedSubscribers; }
	virtual FAnjiaoHpZeroCrossedSignature& OnHpZeroCrossed() override { return HpZeroCrossedSubscribers; }

	// ---- 身份与初始化 ----

	/** 行 ID + 实例号（创建链 B15 / 怪物生成 B13 注入；行 ID 寻址，禁 Actor 引用）。 */
	void InitializeIdentity(FName InRowId, int64 InInstanceId);
	FName GetRowId() const { return RowId; }
	int64 GetInstanceId() const { return InstanceId; }

	/** 初始当前 HP 注入（创建链 B15 / 内容行；唯一例外的 CurrentHp 直写——初始化不是结算，记回执）。 */
	void InitializeCurrentHp(int32 Hp);

	/** [玩测脚手架] 当前 HP 只读反射口（供 PIE 冒烟经 Python 读权威状态；零规则零写）。 */
	UFUNCTION(BlueprintPure, Category = "Anjiao|Playtest")
	int32 PlaytestReadHp() const { return Vitals.CurrentHp; }

	/** RUN-CHT-* 读档恢复（C7：整体恢复，不走结算；恢复后校验越界断言不截断）。 */
	void RestoreVitals(const FAnjiaoVitals& InVitals);
	void RestoreMitigations(const FAnjiaoMitigations& InMitigations);

	// ---- 接缝解析器（未绑定即断言报号） ----

	/** ⛔ OPEN-0225：MaxHp 上限解析器（需求层公式经 API-CHT-003 现算；未绑定 → GetMaxHp 断言）。 */
	void SetMaxHpResolver(TFunction<int32()> Fn) { MaxHpResolver = MoveTemp(Fn); }
	/** 骰子服务（伤害骰唯一入口；未绑定 → ApplyDamage 断言，禁自掷）。 */
	void SetDiceService(FAnjiaoDiceService* InDice) { DiceService = InDice; }
	/** 时钟读数（事件载荷盖戳；未绑定 = 0，测试不校验时刻）。 */
	void SetSimSecondsResolver(TFunction<int64()> Fn) { SimSecondsResolver = MoveTemp(Fn); }

#if WITH_DEV_AUTOMATION_TESTS
	/** 测试夹具注入口（仅测试编译期可见）：直构身份 + 初始 HP + 上限解析器，绕过创建链。 */
	void InitializeForTest(FName InRowId, int64 InInstanceId, int32 Hp, TFunction<int32()> InMaxHp);
#endif

private:
	/** 当前绝对模拟秒（时钟读数接缝）。 */
	int64 CurrentSimSeconds() const;

	/** 管线第 4 步：类型判定（免疫终止 → 抗性/易伤互斥取较新 → 同向倍率相乘）；返回千分比倍率，免疫返回 -1 哨兵。 */
	int32 ResolveTypeMultiplier(EAnjiaoDamageType Type, bool& bOutImmuned) const;

	/** 跨零沿检测（API-CHT-005 内；只发沿不发死亡结论）。 */
	void MaybeEmitZeroCross(int32 HpBefore, int32 HpAfter);

	// ---- 身份（行 ID + 实例号，不作 Actor 引用） ----
	FName RowId;
	int64 InstanceId = 0;

	// ---- 状态（RUN-CHT-* 唯一 writer = 本组件） ----
	FAnjiaoVitals Vitals;
	FAnjiaoMitigations Mitigations;

	// ---- 事件订阅口（唯一发布点本组件） ----
	FAnjiaoDamageResolvedSignature DamageResolvedSubscribers;
	FAnjiaoHpZeroCrossedSignature HpZeroCrossedSubscribers;

	// ---- 接缝解析器 ----
	TFunction<int32()> MaxHpResolver;
	FAnjiaoDiceService* DiceService = nullptr; // 非 UObject 服务，宿主子系统持生命周期（弱观察不需要）
	TFunction<int64()> SimSecondsResolver;
};