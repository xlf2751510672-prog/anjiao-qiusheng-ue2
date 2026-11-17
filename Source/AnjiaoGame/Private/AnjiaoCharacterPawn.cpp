// Anjiao · AAnjiaoCharacterPawn 实现（C12；SEQ-CHAR-CREATE C8 生成权威，ADR-S-0022 D-2）。
// 重建 R4（DR-2/DR-3/DR-10）：表现层全交模板基类 AAnjiao2Character——
//   胶囊 42/96、CameraBoom 400（bUsePawnControlRotation）、FollowCamera、CMC（bOrientRotationToMovement/
//   RotationRate 500/MaxWalkSpeed 500）、Move/Look/Jump 输入绑定全部 inherited，本类零自搭。
//   网格 SKM_Manny_Simple + ABP_Unarmed 引用在蓝图资产 BP_AnjiaoCharacter 设置（模板口径，DR-10）。
// 本类只做两件事：挂五业务组件 + Tick 桥接 CMC 速度喂移动沿（表现事实，不进规则账）。
#include "AnjiaoCharacterPawn.h"
#include "Character/AnjiaoCharacterComponent.h"
#include "Progression/AnjiaoProgressionComponent.h"
#include "Combat/AnjiaoDamageableComponent.h"
#include "AnjiaoInputCollectorComponent.h"
#include "AnjiaoCharacterMoveComponent.h"
#include "AnjiaoMeleeSweepComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "State/AnjiaoWorldState.h"

AAnjiaoCharacterPawn::AAnjiaoCharacterPawn()
{
	// 移动沿桥接节拍（DR-3）：只读 CMC 速度产表现事实，零规则写（规则在 Sim 时钟/门控）。
	PrimaryActorTick.bCanEverTick = true;

	// 模拟层组件（MOD-CHR/MOD-CLS/MOD-CHT；创建链 C8 初始化面，读档 L7 同入口回填）。
	CharacterComponent = CreateDefaultSubobject<UAnjiaoCharacterComponent>(TEXT("Character"));
	ProgressionComponent = CreateDefaultSubobject<UAnjiaoProgressionComponent>(TEXT("Progression"));
	DamageableComponent = CreateDefaultSubobject<UAnjiaoDamageableComponent>(TEXT("Damageable"));

	// 表现层组件（MOD-INP 采集侧 + 移动权威；装配根注入接口）。
	InputCollectorComponent = CreateDefaultSubobject<UAnjiaoInputCollectorComponent>(TEXT("InputCollector"));
	MoveComponent = CreateDefaultSubobject<UAnjiaoCharacterMoveComponent>(TEXT("Move"));
	MeleeSweepComponent = CreateDefaultSubobject<UAnjiaoMeleeSweepComponent>(TEXT("MeleeSweep"));

	// [B69 资产替换] 主手武器网格（石斧）：构造期建组件，BeginPlay 挂 hand_r socket（网格就位后）。
	WeaponMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeaponMesh"));
	WeaponMeshComponent->ComponentTags.Add(TEXT("AnjiaoWeaponMesh")); // 扫描组件取 bounds 用
	WeaponMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision); // 武器不阻挡移动
	static ConstructorHelpers::FObjectFinder<UStaticMesh> AxeMesh(TEXT("/Game/Art/SM_EQ_B_S4.SM_EQ_B_S4"));
	if (AxeMesh.Succeeded())
	{
		WeaponMeshComponent->SetStaticMesh(AxeMesh.Object);
	}
}

void AAnjiaoCharacterPawn::BeginPlay()
{
	Super::BeginPlay();
	// [B69 资产替换] 武器挂右手 socket（网格就位后）；石斧模型原点近斧柄底，
	// 相对旋转/位移按目视校准（玩测视觉通道，正式挂点归 B17）。
	if (WeaponMeshComponent && WeaponMeshComponent->GetStaticMesh())
	{
		if (USkeletalMeshComponent* SkelMesh = GetMesh())
		{
			WeaponMeshComponent->AttachToComponent(SkelMesh,
				FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("hand_r"));
			// 石斧沿手掌握持：斧柄朝掌心，斧头朝前（目视校准值，呈现侧）。
			WeaponMeshComponent->SetRelativeRotation(FRotator(0.0f, 0.0f, 90.0f));
			WeaponMeshComponent->SetRelativeLocation(FVector(0.0f, 0.0f, 0.0f));
		}
	}
}

void AAnjiaoCharacterPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// [R4 移动沿桥接]（DR-3）：CMC 速度 = 表现层移动事实（非确定性，不进规则账）。
	// 经移动组件 RequestMove 判持锁/移速比率后回报 API-INP-006（门控重写站定起点）；
	// 持锁/零比率 ⇒ 不回报移动沿（禁移语义由门控读数权威，本桥不自建布尔）。
	if (MoveComponent == nullptr)
	{
		return;
	}
	const UCharacterMovementComponent* CMC = GetCharacterMovement();
	if (CMC == nullptr)
	{
		return;
	}
	const FVector Velocity = CMC->Velocity;
	const bool bMoving = !Velocity.IsNearlyZero() && CMC->IsMovingOnGround();
	// 目标格键按当前位置换算（灰盒 1 格 = 2m 口径，同脚手架/门控消费侧；floor 向 −∞）。
	const FVector Loc = GetActorLocation();
	FAnjiaoCellKey Cell;
	Cell.X = FMath::FloorToInt(Loc.X / 200.0);
	Cell.Y = FMath::FloorToInt(Loc.Y / 200.0);
	MoveComponent->RequestMove(bMoving, Cell);
}