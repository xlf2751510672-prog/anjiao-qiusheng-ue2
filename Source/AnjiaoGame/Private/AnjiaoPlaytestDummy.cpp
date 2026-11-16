// Anjiao · AAnjiaoPlaytestDummy 实现 — [玩测脚手架] 灰盒假人（第五十九批）。
// 灰盒方块 + 碰撞（ADR-S-0007）；可伤组件身份/HP 由会话脚手架经既有 API 注入（零自创数值）。
#include "AnjiaoPlaytestDummy.h"
#include "AnjiaoHealthBarWidget.h"
#include "Combat/AnjiaoDamageableComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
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
	// [玩测脚手架] 受击动作反馈（表现层蒙太奇）。
	if (MeshComponent)
	{
		if (UAnimInstance* Anim = MeshComponent->GetAnimInstance())
		{
			// FObjectFinder 只准构造期；运行期用 LoadObject。
			if (UAnimMontage* HitMontage = LoadObject<UAnimMontage>(nullptr,
				TEXT("/Game/Characters/Mannequins/Anims/Rifle/HitReact/MM_HitReact_Front_Lgt_01.MM_HitReact_Front_Lgt_01")))
			{
				Anim->Montage_Play(HitMontage);
			}
		}
	}
}