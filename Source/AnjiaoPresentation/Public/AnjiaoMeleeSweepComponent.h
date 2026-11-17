// Anjiao · UAnjiaoMeleeSweepComponent — 近战挥击窗口接触扫描（OPEN-0023 ✅ / 需/13-combat 2.3.11）。
// 表现层组件（挂玩家 Pawn）：窗口 Begin 起逐帧形状扫描，只产「接触事实」（行 ID + 实例号 + 距离），
// 经委托交装配侧接线既有 API-CHT-006 结算；本组件零规则写、零掷骰、零 HP 写、零 RUN-*。
// 判定尺寸来源（2.3.11 第 2 条）：扫描球半径派生自攻击者武器/手部网格实际碰撞 bounds，
// 无武器网格时回落手部骨骼位置 + 胶囊侧向尺度（灰盒期口径）；不设固定距离数值表。
// 引擎依据：Traces 官方文档（SphereTraceSingleByChannel，HitResult 含 Actor/组件/距离）。
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AnjiaoMeleeSweepComponent.generated.h"

/** 接触事实（表现层产物；非规则判定结论——命中骰/伤害仍归 Sim 权威）。 */
struct FAnjiaoMeleeContact
{
	FName TargetRowId;
	int64 TargetInstanceId = 0;
	float DistanceCm = 0.0f;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoMeleeContactSignature, const FAnjiaoMeleeContact&);
DECLARE_MULTICAST_DELEGATE(FAnjiaoMeleeWhiffSignature);

UCLASS(ClassGroup = (Anjiao), meta = (BlueprintSpawnableComponent))
class ANJIAOPRESENTATION_API UAnjiaoMeleeSweepComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UAnjiaoMeleeSweepComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

	/** 首次接触事实（每次挥击窗口至多广播一次；结算归订阅方）。 */
	FAnjiaoMeleeContactSignature OnFirstContact;

	/** 窗口收尾仍未接触 ⇒ 挥空事实（零结算语义归订阅方，2.3.11 第 3 条）。 */
	FAnjiaoMeleeWhiffSignature OnWhiff;

	/** 窗口开始（通知状态 Begin 沿经装配侧转调；幂等：已在窗口内则忽略）。 */
	void BeginWindow();

	/** 窗口结束（通知状态 End 沿；未接触则广播挥空）。 */
	void EndWindow();

	/** 注入可伤身份解析器（装配侧经战斗登记口反查；未注入 ⇒ 扫描无目标事实）。 */
	void SetIdentityResolver(TFunction<bool(AActor*, FName&, int64&)> InResolver) { IdentityResolver = MoveTemp(InResolver); }

private:
	/** 当前扫描球半径（派生自武器/手部网格 bounds；灰盒回落胶囊侧向尺度）。 */
	float SweepRadiusCm() const;

	/** 扫描起点（武器 socket 优先；无武器网格回落手部骨骼；再回落胶囊前沿）。 */
	FVector SweepOrigin() const;

	bool bWindowActive = false;
	bool bContactFired = false;
	TFunction<bool(AActor*, FName&, int64&)> IdentityResolver;
};