// Anjiao · UAnjiaoFacilityVisualComponent — MOD-BLD 设施表现物（C9；模块卡 26 §4 第三行）。
// Actor 级（AnjiaoPresentation，不是 AnjiaoSim）：设施 Actor 的唯一 SpawnActor/DestroyActor 落点（B10 收窄，非全工程）。
// 持有一张非持久化的「实例号 ↔ Actor」映射表（ADR-S-0014 D-4）；读档后按实例表重建，映射不落盘。
// 纪律：零 RUN-* 写（表现物非模拟事实）；只经 Core 接口 IAnjiaoBldApi 订阅 EVT-BLD-*，不 include Sim 内部头。
// 灰盒先行（ADR-S-0007）：引擎默认方块 + 正确尺寸碰撞，资产经 TAB-ASSETS 后期替换。
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Services/AnjiaoBldApi.h"
#include "State/AnjiaoSaveSectionFacility.h"
#include "AnjiaoFacilityVisualComponent.generated.h"

class AActor;

UCLASS(ClassGroup = (Anjiao), meta = (BlueprintSpawnableComponent))
class ANJIAOPRESENTATION_API UAnjiaoFacilityVisualComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UAnjiaoFacilityVisualComponent();

	/** 注入设施接口（装配根 D-7；表现层不依赖 Sim）。 */
	void SetBldApi(IAnjiaoBldApi* InApi);

	/** 按实例表重建映射（读档后调用；先清旧 Actor 再按实例生成）。 */
	void RebuildFromInstances(const TArray<FAnjiaoFacilityEntry>& Instances);

	/** 实例号 → Actor 查询（非持久化映射）。 */
	AActor* FindFacilityActor(int64 FacilityInstanceId) const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** 生成单件设施 Actor（灰盒方块；唯一 SpawnActor 落点）。 */
	AActor* SpawnFacilityActor(const FAnjiaoFacilityEntry& Entry);
	/** 销毁单件设施 Actor（唯一 DestroyActor 落点）。 */
	void DestroyFacilityActor(int64 FacilityInstanceId);

	/** EVT-BLD-002 落成 → 生成 Actor。 */
	void OnBuildFinished(const FAnjiaoBuildFinishedEvent& Event);
	/** EVT-BLD-001 状态沿 → 残骸/移除时销毁 Actor。 */
	void OnFacilityStateChanged(const FAnjiaoFacilityStateChangedEvent& Event);

	/** 设施接口（装配根注入）。 */
	IAnjiaoBldApi* BldApi = nullptr;

	/** 非持久化映射（实例号 ↔ Actor；读档后重建，不落盘）。 */
	UPROPERTY(Transient)
	TMap<int64, TObjectPtr<AActor>> FacilityActors;

	/** 订阅句柄。 */
	FDelegateHandle BuildFinishedHandle;
	FDelegateHandle StateChangedHandle;
};