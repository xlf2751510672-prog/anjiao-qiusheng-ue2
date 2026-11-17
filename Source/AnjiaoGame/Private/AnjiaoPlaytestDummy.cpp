// Anjiao · AAnjiaoPlaytestDummy 实现 — [玩测脚手架] 灰盒假人（第五十九批）。
// 灰盒方块 + 碰撞（ADR-S-0007）；可伤组件身份/HP 由会话脚手架经既有 API 注入（零自创数值）。
#include "AnjiaoPlaytestDummy.h"
#include "AnjiaoHealthBarWidget.h"
#include "Combat/AnjiaoDamageableComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Engine/StaticMesh.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AAnjiaoPlaytestDummy::AAnjiaoPlaytestDummy()
{
	PrimaryActorTick.bCanEverTick = false; // 假人零节拍（受击经管线事件驱动）

	// [玩测脚手架] 人形假人（Manny + ABP_Unarmed 待机；受击播蒙太奇）。
	MeshComponent = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	RootComponent = MeshComponent;
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> MannyMesh(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	if (MannyMesh.Succeeded())
	{
		MeshComponent->SetSkeletalMesh(MannyMesh.Object);
	}
	static ConstructorHelpers::FObjectFinder<UClass> UnarmedAbp(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C"));
	if (UnarmedAbp.Succeeded())
	{
		MeshComponent->SetAnimInstanceClass(UnarmedAbp.Object);
	}
	MeshComponent->SetCollisionProfileName(TEXT("BlockAll"));

	// [B69 资产替换] 森林狼静态网格（SM_CRE_3_2_11，玩测视觉通道）：
	// 狼模型在场 ⇒ 隐藏人形 Manny，碰撞/扫描由狼网格承担；受击反馈改位移（非人形无蒙太奇）。
	WolfMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WolfMesh"));
	WolfMeshComponent->SetupAttachment(RootComponent);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> WolfMesh(TEXT("/Game/Art/SM_CRE_3_2_11.SM_CRE_3_2_11"));
	if (WolfMesh.Succeeded())
	{
		WolfMeshComponent->SetStaticMesh(WolfMesh.Object);
		WolfMeshComponent->SetCollisionProfileName(TEXT("BlockAll"));
		WolfMeshComponent->SetRelativeLocation(FVector(0.0f, 0.0f, -96.0f)); // 网格原点脚底，抬到胶囊底
		MeshComponent->SetVisibility(false, true); // 隐藏人形（含子组件）
		MeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	else
	{
		WolfMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		WolfMeshComponent->SetVisibility(false);
	}

	DamageableComponent = CreateDefaultSubobject<UAnjiaoDamageableComponent>(TEXT("Damageable"));

	// [玩测脚手架] 头顶血条（屏幕空间常面向相机；只读 HP）。
	HealthBarComponent = CreateDefaultSubobject<UWidgetComponent>(TEXT("HealthBar"));
	HealthBarComponent->SetupAttachment(RootComponent);
	HealthBarComponent->SetRelativeLocation(FVector(0.0f, 0.0f, 110.0f));
	HealthBarComponent->SetWidgetSpace(EWidgetSpace::Screen);
	HealthBarComponent->SetDrawAtDesiredSize(true);
	HealthBarComponent->SetWidgetClass(UAnjiaoHealthBarWidget::StaticClass());
}

void AAnjiaoPlaytestDummy::BeginPlay()
{
	Super::BeginPlay();
	// 血条接 HP 只读源 + 受击反应订阅（事件驱动，零规则写）。
	if (HealthBarComponent)
	{
		if (UAnjiaoHealthBarWidget* Bar = Cast<UAnjiaoHealthBarWidget>(HealthBarComponent->GetUserWidgetObject()))
		{
			Bar->SetSource(DamageableComponent);
		}
	}
	if (DamageableComponent)
	{
		DamageableComponent->OnDamageResolved().AddUObject(this, &AAnjiaoPlaytestDummy::OnDummyDamaged);
	}
}

void AAnjiaoPlaytestDummy::OnDummyDamaged(const FAnjiaoDamageResolved& /*Resolved*/)
{
	// [B69 资产替换] 狼模型在场 ⇒ 受击反馈改网格位移脉冲（非人形无蒙太奇，ADR-S-0007 D-4）；
	// 狼模型缺失回落人形蒙太奇（灰盒期口径）。
	if (WolfMeshComponent && WolfMeshComponent->GetStaticMesh())
	{
		// 表现层脉冲：沿受击方向微移 + 缩放回弹（零规则写；Tick 不启用，经latent恢复）。
		const FVector Kick = FVector(0.0f, 0.0f, 6.0f);
		WolfMeshComponent->SetRelativeLocation(WolfMeshComponent->GetRelativeLocation() + Kick);
		FTimerHandle Unused;
		GetWorldTimerManager().SetTimer(Unused, [this]()
		{
			if (WolfMeshComponent)
			{
				WolfMeshComponent->SetRelativeLocation(FVector(0.0f, 0.0f, -96.0f));
			}
		}, 0.12f, false);
		return;
	}
	if (MeshComponent)
	{
		if (UAnimInstance* Anim = MeshComponent->GetAnimInstance())
		{
			if (UAnimMontage* HitMontage = LoadObject<UAnimMontage>(nullptr,
				TEXT("/Game/Characters/Mannequins/Anims/Rifle/HitReact/MM_HitReact_Front_Lgt_01.MM_HitReact_Front_Lgt_01")))
			{
				Anim->Montage_Play(HitMontage);
			}
		}
	}
}