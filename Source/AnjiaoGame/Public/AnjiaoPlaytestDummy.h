// Anjiao · AAnjiaoPlaytestDummy — [玩测脚手架] 灰盒假人（第五十九批；验收走查的攻击目标）。
// 非正式怪物生成（B13 归正式批）：真实生物行 ID + 实例号寻址，可伤组件经既有 API-CHT 登记口注册；
// HP/AC 全读内容行（零自创数值）；不入存档面（玩测临时物，读档校验只覆盖已登记面）。
// 灰盒先行（ADR-S-0007）：引擎默认方块 + 碰撞，资产经 TAB-ASSETS 后期替换。
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AnjiaoPlaytestDummy.generated.h"

class UAnjiaoDamageableComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class UWidgetComponent;

UCLASS()
class ANJIAOGAME_API AAnjiaoPlaytestDummy : public AActor
{
	GENERATED_BODY()

public:
	AAnjiaoPlaytestDummy();

	virtual void BeginPlay() override;

	/** [玩测脚手架] 受击动作反馈（播蒙太奇；表现层）。 */
	void OnDummyDamaged(const struct FAnjiaoDamageResolved& Resolved);

	/** 可伤组件（HP 唯一 writer 仍是组件自身；本 Actor 只挂宿主）。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Anjiao|Playtest")
	TObjectPtr<UAnjiaoDamageableComponent> DamageableComponent;

	/** [玩测脚手架] 人形网格（Manny；受击播蒙太奇；正式怪物资产归 B13/B17）。
	 *  [B69 资产替换] 狼模型入库后隐藏人形，改用 WolfMeshComponent（静态网格，受击改位移反馈）。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Anjiao|Playtest")
	TObjectPtr<USkeletalMeshComponent> MeshComponent;

	/** [B69 资产替换] 森林狼静态网格（SM_CRE_3_2_11；玩测视觉通道，正式绑定归 B17）。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Anjiao|Playtest")
	TObjectPtr<UStaticMeshComponent> WolfMeshComponent;

	/** [玩测脚手架] 头顶血条（只读转抄可伤组件 HP；UMG 原生）。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Anjiao|Playtest")
	TObjectPtr<UWidgetComponent> HealthBarComponent;
};