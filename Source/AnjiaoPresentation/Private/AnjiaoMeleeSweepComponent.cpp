// Anjiao · UAnjiaoMeleeSweepComponent 实现（OPEN-0023 ✅ / 需/13-combat 2.3.11）。
// 窗口内逐帧球体扫描（ECC_Pawn，忽略自身）；首个可解析身份的可伤实体 ⇒ 广播接触事实并停扫；
// 窗口收尾未接触 ⇒ 广播挥空事实。零规则写：不掷骰、不写 HP、不判命中（全归 Sim 权威）。
#include "AnjiaoMeleeSweepComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"

UAnjiaoMeleeSweepComponent::UAnjiaoMeleeSweepComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false; // 只在挥击窗口内节拍
}

float UAnjiaoMeleeSweepComponent::SweepRadiusCm() const
{
	// 2.3.11 第 2 条：尺寸派生自当前资产实际碰撞体。武器网格在场 ⇒ 取其 bounds 球半径；
	// 灰盒期无武器网格 ⇒ 回落攻击者胶囊侧向尺度（灰盒几何即判定几何，换资产自动跟随）。
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn) { return 0.0f; }
	// [B69] 武器专用静态网格经 Tag 识别（AnjiaoWeaponMesh）；取其 bounds 球半径。
	TArray<UActorComponent*> Comps;
	Pawn->GetComponents(Comps);
	for (UActorComponent* C : Comps)
	{
		if (C && C->ComponentHasTag(TEXT("AnjiaoWeaponMesh")))
		{
			if (const UStaticMeshComponent* Weapon = Cast<UStaticMeshComponent>(C))
			{
				if (Weapon->GetStaticMesh())
				{
					return static_cast<float>(Weapon->Bounds.SphereRadius);
				}
			}
		}
	}
	if (const ACharacter* Char = Cast<ACharacter>(Pawn))
	{
		if (const UCapsuleComponent* Cap = Char->GetCapsuleComponent())
		{
			return Cap->GetScaledCapsuleRadius();
		}
	}
	return 0.0f;
}

FVector UAnjiaoMeleeSweepComponent::SweepOrigin() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn) { return FVector::ZeroVector; }
	// [B69] 武器网格中心优先（石斧挂 hand_r，扫描随武器走）；取武器 bounds 中心。
	TArray<UActorComponent*> Comps;
	Pawn->GetComponents(Comps);
	for (UActorComponent* C : Comps)
	{
		if (C && C->ComponentHasTag(TEXT("AnjiaoWeaponMesh")))
		{
			if (const UStaticMeshComponent* Weapon = Cast<UStaticMeshComponent>(C))
			{
				if (Weapon->GetStaticMesh())
				{
					return Weapon->Bounds.Origin;
				}
			}
		}
	}
	// 回落：角色网格 hand_r socket（无武器网格时）。
	if (USkeletalMeshComponent* Mesh = Pawn->FindComponentByClass<USkeletalMeshComponent>())
	{
		if (Mesh->DoesSocketExist(TEXT("hand_r")))
		{
			return Mesh->GetSocketLocation(TEXT("hand_r"));
		}
	}
	// 灰盒回落：胶囊中心 + 朝向前沿（攻击者面向即挥击方向）。
	const FVector Forward = Pawn->GetActorForwardVector();
	float HalfHeight = 0.0f;
	if (const ACharacter* Char = Cast<ACharacter>(Pawn))
	{
		if (const UCapsuleComponent* Cap = Char->GetCapsuleComponent())
		{
			HalfHeight = Cap->GetScaledCapsuleHalfHeight();
		}
	}
	return Pawn->GetActorLocation() + Forward * SweepRadiusCm() + FVector(0.0f, 0.0f, HalfHeight * 0.25);
}

void UAnjiaoMeleeSweepComponent::BeginWindow()
{
	if (bWindowActive)
	{
		return; // 幂等：同窗口重入忽略（每次攻击至多一次结算的第一道守卫）
	}
	bWindowActive = true;
	bContactFired = false;
	SetComponentTickEnabled(true);
}

void UAnjiaoMeleeSweepComponent::EndWindow()
{
	if (!bWindowActive)
	{
		return;
	}
	bWindowActive = false;
	SetComponentTickEnabled(false);
	if (!bContactFired)
	{
		OnWhiff.Broadcast(); // 挥空事实（零结算语义归订阅方）
	}
}

void UAnjiaoMeleeSweepComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!bWindowActive || bContactFired)
	{
		return;
	}
	APawn* Pawn = Cast<APawn>(GetOwner());
	UWorld* World = GetWorld();
	if (!Pawn || !World || !IdentityResolver)
	{
		return;
	}
	const float Radius = SweepRadiusCm();
	if (Radius <= 0.0f)
	{
		return; // 无碰撞几何 ⇒ 无接触事实（不猜半径）
	}
	const FVector Origin = SweepOrigin();
	// 扫描段 = 起点沿朝向前伸一个半径（挥击路径的接触体积；形状追踪官方口径）。
	const FVector End = Origin + Pawn->GetActorForwardVector() * Radius;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(AnjiaoMeleeSweep), /*bTraceComplex*/ false);
	Params.AddIgnoredActor(Pawn);

	TArray<FHitResult> Hits;
	World->SweepMultiByChannel(Hits, Origin, End, FQuat::Identity, ECC_Pawn,
		FCollisionShape::MakeSphere(Radius), Params);

	// 多目标取首个（2.3.11 第 4 条）：按距离排序后取首个可解析身份且存活者。
	Hits.Sort([](const FHitResult& A, const FHitResult& B) { return A.Distance < B.Distance; });
	for (const FHitResult& Hit : Hits)
	{
		AActor* HitActor = Hit.GetActor();
		if (!HitActor)
		{
			continue;
		}
		FName RowId;
		int64 InstanceId = 0;
		if (!IdentityResolver(HitActor, RowId, InstanceId) || RowId.IsNone() || InstanceId == 0)
		{
			continue; // 非可伤登记实体（地面/植被等）⇒ 跳过
		}
		FAnjiaoMeleeContact Contact;
		Contact.TargetRowId = RowId;
		Contact.TargetInstanceId = InstanceId;
		Contact.DistanceCm = Hit.Distance;
		bContactFired = true;
		SetComponentTickEnabled(false); // 首次接触即停扫（每次攻击至多结算一次）
		OnFirstContact.Broadcast(Contact);
		return;
	}
}