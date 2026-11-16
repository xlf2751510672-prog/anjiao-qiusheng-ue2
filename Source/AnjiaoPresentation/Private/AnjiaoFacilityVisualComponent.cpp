// Anjiao · UAnjiaoFacilityVisualComponent 实现（C9 MOD-BLD 表现物）。
// 设施 Actor 唯一 Spawn/Destroy 落点（AnjiaoPresentation）；灰盒方块 + 正确尺寸碰撞（ADR-S-0007）。
#include "AnjiaoFacilityVisualComponent.h"
#include "Engine/World.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

UAnjiaoFacilityVisualComponent::UAnjiaoFacilityVisualComponent()
{
	PrimaryComponentTick.bCanEverTick = false; // 表现物零节拍（状态由事件驱动）
}

void UAnjiaoFacilityVisualComponent::SetBldApi(IAnjiaoBldApi* InApi)
{
	BldApi = InApi;
	if (BldApi != nullptr)
	{
		BuildFinishedHandle = BldApi->OnBuildFinished().AddUObject(this, &UAnjiaoFacilityVisualComponent::OnBuildFinished);
		StateChangedHandle = BldApi->OnFacilityStateChanged().AddUObject(this, &UAnjiaoFacilityVisualComponent::OnFacilityStateChanged);
	}
}

void UAnjiaoFacilityVisualComponent::BeginPlay()
{
	Super::BeginPlay();
}

void UAnjiaoFacilityVisualComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (BldApi != nullptr)
	{
		if (BuildFinishedHandle.IsValid()) { BldApi->OnBuildFinished().Remove(BuildFinishedHandle); }
		if (StateChangedHandle.IsValid()) { BldApi->OnFacilityStateChanged().Remove(StateChangedHandle); }
	}
	// 清理全部设施 Actor（表现物随组件销毁）。
	for (const TPair<int64, TObjectPtr<AActor>>& Pair : FacilityActors)
	{
		if (AActor* Actor = Pair.Value.Get())
		{
			Actor->Destroy();
		}
	}
	FacilityActors.Reset();
	Super::EndPlay(EndPlayReason);
}

AActor* UAnjiaoFacilityVisualComponent::SpawnFacilityActor(const FAnjiaoFacilityEntry& Entry)
{
	UWorld* World = GetWorld();
	if (World == nullptr) { return nullptr; }

	// 灰盒：引擎默认方块 + 正确尺寸碰撞（占地格 × 2m；资产经 TAB-ASSETS 后期替换，代码数值不动）。
	// 唯一 SpawnActor 落点（设施 Actor；角色 Pawn/怪物/地牢物件各自归 B15/B13，不经本组件）。
	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = GetOwner();
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector Location = FVector(Entry.OccupiedCells.Num() > 0 ? Entry.OccupiedCells[0].X * 200.0 : 0.0,
		Entry.OccupiedCells.Num() > 0 ? Entry.OccupiedCells[0].Y * 200.0 : 0.0, 0.0);
	AStaticMeshActor* MeshActor = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Location, FRotator::ZeroRotator, SpawnParams);
	if (MeshActor != nullptr)
	{
		// 引擎默认方块（灰盒 L1）；尺寸按占地格缩放（1 格 = 2m = 200cm）。
		if (UStaticMeshComponent* MeshComp = MeshActor->GetStaticMeshComponent())
		{
			static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
			if (CubeMesh.Succeeded())
			{
				MeshComp->SetStaticMesh(CubeMesh.Object);
			}
			MeshComp->SetWorldScale3D(FVector(2, 2, 2)); // 灰盒占位尺寸（资产替换时改 final，不动代码）
		}
		MeshActor->SetActorLabel(FString::Printf(TEXT("Facility_%lld"), Entry.FacilityInstanceId));
	}
	return MeshActor;
}

void UAnjiaoFacilityVisualComponent::DestroyFacilityActor(int64 FacilityInstanceId)
{
	if (TObjectPtr<AActor>* Found = FacilityActors.Find(FacilityInstanceId))
	{
		if (AActor* Actor = Found->Get())
		{
			Actor->Destroy(); // 唯一 DestroyActor 落点
		}
		FacilityActors.Remove(FacilityInstanceId);
	}
}

void UAnjiaoFacilityVisualComponent::RebuildFromInstances(const TArray<FAnjiaoFacilityEntry>& Instances)
{
	// 读档后重建：先清旧 Actor，再按实例表生成（映射非持久化，ADR-S-0014 D-4）。
	for (const TPair<int64, TObjectPtr<AActor>>& Pair : FacilityActors)
	{
		if (AActor* Actor = Pair.Value.Get()) { Actor->Destroy(); }
	}
	FacilityActors.Reset();
	for (const FAnjiaoFacilityEntry& Entry : Instances)
	{
		if (AActor* Actor = SpawnFacilityActor(Entry))
		{
			FacilityActors.Add(Entry.FacilityInstanceId, Actor);
		}
	}
}

AActor* UAnjiaoFacilityVisualComponent::FindFacilityActor(int64 FacilityInstanceId) const
{
	const TObjectPtr<AActor>* Found = FacilityActors.Find(FacilityInstanceId);
	return Found ? Found->Get() : nullptr;
}

void UAnjiaoFacilityVisualComponent::OnBuildFinished(const FAnjiaoBuildFinishedEvent& Event)
{
	// 落成 → 生成 Actor（若已存在则跳过）。
	if (FacilityActors.Contains(Event.FacilityInstanceId)) { return; }
	FAnjiaoFacilityEntry Entry;
	Entry.FacilityInstanceId = Event.FacilityInstanceId;
	Entry.RowId = Event.RowId;
	Entry.Tier = Event.Tier;
	if (AActor* Actor = SpawnFacilityActor(Entry))
	{
		FacilityActors.Add(Event.FacilityInstanceId, Actor);
	}
}

void UAnjiaoFacilityVisualComponent::OnFacilityStateChanged(const FAnjiaoFacilityStateChangedEvent& Event)
{
	// 残骸/移除 → 销毁 Actor（残骸仍占格但表现物可换灰盒残骸；本批直接销毁，资产替换时改残骸网格）。
	if (Event.NewState == EAnjiaoFacilityState::RUBBLE)
	{
		DestroyFacilityActor(Event.FacilityInstanceId);
	}
}