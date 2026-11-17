// Anjiao · AnjiaoPlaytestScaffold 实现 — [玩测脚手架] 世界布置（第五十九批；重建 R4 适配）。
// 假人/采集点标记不入存档面；床铺/备料经既有 API 入正式面（玩测口径，回执注明）。
// 零自创规则数值：HP/AC 读内容行；再生周期读 REGEN-* 行；零 RUN-* 直写（全经既有写入口）。
// [R4] 地面/灯光用模板关卡 M_Principal 自带（不再自搭）；玩测对象相对 PlayerStart 布置
//   （格坐标绝对 floor 口径不变：采集点 = 出生格 + (2,1)，床铺 = 出生格 + (2,-2)，假人 = 出生点 +X 400cm）。
#include "AnjiaoPlaytestScaffold.h"
#include "AnjiaoPlaytestDummy.h"
#include "Combat/AnjiaoDamageableComponent.h"
#include "Combat/AnjiaoCombatSubsystem.h"
#include "Combat/AnjiaoDiceService.h"
#include "Eco/AnjiaoEcoSubsystem.h"
#include "Item/AnjiaoItemSubsystem.h"
#include "Facility/AnjiaoFacilitySubsystem.h"
#include "World/AnjiaoClockSubsystem.h"
#include "Data/AnjiaoContentSubsystem.h"
#include "Services/AnjiaoContentApi.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	// [玩测脚手架] 结构锚点（真实内容行 ID；改名即断链，正式世界生成归 B13/内容批）。
	const FName DummyRowId(TEXT("CRE-3-2-11"));      // 森林狼（HP/AC 读内容行）
	const FName GatherNodeRowId(TEXT("CRE-SP-3"));   // 黑桦灵菌（产出行 IT-灵菌核/IT-桦灵汁）
	const FName BedRowId(TEXT("FAC-简易床"));         // 长休载体（档行 PRS-MULT-REST-LONG-HP-FAC-简易床 已导入）
	const FName WeaponRowId(TEXT("EQ-B-S4"));        // 石斧（1d6；物品表+装备表双登记，起始装备标签未导入的玩测替代）
	constexpr int64 DummyInstanceId = 9001;          // [玩测脚手架] 假人实例号（与玩家 1 隔离；读档按同身份重登记）
	constexpr int32 PlaytestCellSizeCm = 200;        // 灰盒格边长（同 C9 设施灰盒口径：1 格 = 2m）

	// 会话级临时态（非 RUN-*；随世界解绑清理）。
	TWeakObjectPtr<AAnjiaoPlaytestDummy> GDummy;
	TWeakObjectPtr<AStaticMeshActor> GGatherMarker;
	bool bWorldSetupDone = false;

	UAnjiaoCombatSubsystem* CombatOf(UWorld* World)
	{
		return World ? World->GetSubsystem<UAnjiaoCombatSubsystem>() : nullptr;
	}
	UAnjiaoItemSubsystem* ItemOf(UWorld* World)
	{
		return World ? World->GetSubsystem<UAnjiaoItemSubsystem>() : nullptr;
	}
	UAnjiaoEcoSubsystem* EcoOf(UWorld* World)
	{
		return World ? World->GetSubsystem<UAnjiaoEcoSubsystem>() : nullptr;
	}
	UAnjiaoFacilitySubsystem* FacilityOf(UWorld* World)
	{
		return World ? World->GetSubsystem<UAnjiaoFacilitySubsystem>() : nullptr;
	}
	UAnjiaoClockSubsystem* ClockOf(UWorld* World)
	{
		UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
		return GI ? GI->GetSubsystem<UAnjiaoClockSubsystem>() : nullptr;
	}
	const IAnjiaoContentApi* ContentOf(UWorld* World)
	{
		UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
		return GI ? GI->GetSubsystem<UAnjiaoContentSubsystem>() : nullptr;
	}

	// [R4] 玩家出生点 = 模板关卡 PlayerStart（与 SpawnCharacterPawn 同一取法；缺失回落原点）。
	FVector PlayerSpawnLocation(UWorld* World)
	{
		if (World)
		{
			if (AActor* Start = UGameplayStatics::GetActorOfClass(World, APlayerStart::StaticClass()))
			{
				return Start->GetActorLocation();
			}
		}
		return FVector::ZeroVector;
	}

	// [玩测脚手架] 引擎 Cube 网格（采集点灰盒标记）：运行期 LoadObject 实测可加载。
	UStaticMesh* PlaytestCubeMesh()
	{
		return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	}

	// 假人 HP 上限解析器（读内容行 MaxHp；零自创数值）。
	int32 DummyMaxHpFromContent(UWorld* World)
	{
		const IAnjiaoContentApi* Content = ContentOf(World);
		const FAnjiaoCreatureRow* Row = Content ? Content->FindCreatureRow(DummyRowId) : nullptr;
		return Row ? Row->MaxHp : 0;
	}

	// 生成假人并登记（创建链与读档重登记共用；幂等：同身份已登记则跳过）。
	void SpawnAndRegisterDummy(UWorld* World, FVector Location)
	{
		UAnjiaoCombatSubsystem* Combat = CombatOf(World);
		UAnjiaoClockSubsystem* Clock = ClockOf(World);
		if (!Combat || !World)
		{
			return;
		}
		if (Combat->FindDamageable(DummyRowId, DummyInstanceId) != nullptr)
		{
			return; // 已登记（读档重登记幂等）
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		AAnjiaoPlaytestDummy* Dummy = World->SpawnActor<AAnjiaoPlaytestDummy>(
			AAnjiaoPlaytestDummy::StaticClass(), Location, FRotator::ZeroRotator, Params);
		if (!Dummy)
		{
			return;
		}
		Dummy->SetActorLabel(TEXT("PlaytestDummy_Wolf"));
		UAnjiaoDamageableComponent* Dmg = Dummy->DamageableComponent;
		Dmg->InitializeIdentity(DummyRowId, DummyInstanceId);
		TWeakObjectPtr<UWorld> WeakWorld(World);
		Dmg->SetMaxHpResolver([WeakWorld]() -> int32
		{
			return DummyMaxHpFromContent(WeakWorld.Get());
		});
		Dmg->SetDiceService(&Combat->GetDiceService().Get());
		if (Clock)
		{
			Dmg->SetSimSecondsResolver([Clock]() -> int64 { return Clock->GetSimSeconds(); });
		}
		Dmg->InitializeCurrentHp(DummyMaxHpFromContent(World));
		Combat->RegisterDamageable(Dmg);
		GDummy = Dummy;
	}

	// [玩测脚手架] 备料：床铺材料按内容行存在性入包（行 ID 不匹配则跳过，建造侧整单拒绝不崩）。
	void GrantBedMaterials(UWorld* World)
	{
		UAnjiaoItemSubsystem* Item = ItemOf(World);
		const IAnjiaoContentApi* Content = ContentOf(World);
		UAnjiaoFacilitySubsystem* Facility = FacilityOf(World);
		if (!Item || !Content || !Facility)
		{
			return;
		}
		const FAnjiaoFacilityRow* BedRow = Content->FindFacilityRow(BedRowId);
		if (!BedRow)
		{
			return;
		}
		const FName Backpack(TEXT("BAG-MAIN"));
		for (const FAnjiaoItemAmount& Need : BedRow->BuildCost)
		{
			// 行 ID 容错：导入侧材料行可能带 IT- 前缀（内容批报告项）；两种形态都查，缺行跳过。
			FName Resolved = Need.ItemRowId;
			if (Content->FindItemRow(Resolved) == nullptr)
			{
				const FName Prefixed(*(FString(TEXT("IT-")) + Resolved.ToString()));
				if (Content->FindItemRow(Prefixed) != nullptr)
				{
					Resolved = Prefixed;
				}
				else
				{
					UE_LOG(LogTemp, Warning,
						TEXT("[Anjiao][玩测脚手架] 床铺材料行 '%s' 不在物品表（备料跳过；建造将整单拒绝）。"),
						*Need.ItemRowId.ToString());
					continue;
				}
			}
			Item->AcquireItem(Resolved, Need.Count, EAnjiaoQuality::NORMAL, Backpack);
		}
	}

	// [玩测脚手架] 床铺：备料 → 开工 → 直接落成（API-BLD-005；建造工时按正式口径消耗，回执注明）。
	void SetupBed(UWorld* World)
	{
		UAnjiaoFacilitySubsystem* Facility = FacilityOf(World);
		UAnjiaoClockSubsystem* Clock = ClockOf(World);
		if (!Facility || !Clock)
		{
			return;
		}
		// 已有同类床铺则跳过（读档回填的床铺优先）。
		for (const FAnjiaoFacilityEntry& Entry : Facility->GetInstances().Instances)
		{
			if (Entry.RowId == BedRowId && !Entry.IsRubble)
			{
				return;
			}
		}
		GrantBedMaterials(World);
		// [R4] 锚点 = 出生格 + (2,-2)（相对布置；格坐标绝对 floor 口径不变）。
		const FVector Spawn = PlayerSpawnLocation(World);
		FAnjiaoCellKey Anchor;
		Anchor.X = FMath::FloorToInt(Spawn.X / PlaytestCellSizeCm) + 2;
		Anchor.Y = FMath::FloorToInt(Spawn.Y / PlaytestCellSizeCm) - 2;
		const FAnjiaoBuildQuote Quote = Facility->BeginBuild(BedRowId, EAnjiaoFacilityTier::T0, Anchor);
		if (!Quote.bValid)
		{
			UE_LOG(LogTemp, Warning,
				TEXT("[Anjiao][玩测脚手架] 床铺开工被拒（%s）；长休将被 REST-BLOCK-NO-FACILITY 挡。"),
				*Quote.FailReasonRowId.ToString());
			return;
		}
		// 找新建实例（发号器单调，取同格最新一件）。
		int64 NewId = 0;
		for (const FAnjiaoFacilityEntry& Entry : Facility->GetInstances().Instances)
		{
			if (Entry.RowId == BedRowId && Entry.BuildDeadlineSimSeconds >= 0)
			{
				NewId = Entry.FacilityInstanceId;
			}
		}
		if (NewId == 0)
		{
			return;
		}
		Facility->FinishBuild(NewId); // 经既有 API-BLD-005 落成（扣饥饿走 BUILD-* 行，正式口径；建造工时如实消耗）
	}

	// [玩测脚手架] 武器：入包 + 主手穿戴（经 API-ITEM-001/006；起始装备「起始」标签未导入的玩测替代）。
	void SetupWeapon(UWorld* World)
	{
		UAnjiaoItemSubsystem* Item = ItemOf(World);
		const IAnjiaoContentApi* Content = ContentOf(World);
		if (!Item || !Content || Content->FindItemRow(WeaponRowId) == nullptr)
		{
			return;
		}
		// 已有主手武器则跳过（读档回填的装备优先）。
		if (Item->GetEquipped().SlotMap.Contains(EAnjiaoSlot::MAIN))
		{
			return;
		}
		const int64 InstanceId = Item->AcquireItem(WeaponRowId, 1, EAnjiaoQuality::NORMAL, FName(TEXT("BAG-MAIN")));
		if (InstanceId == 0)
		{
			return;
		}
		const FAnjiaoSwapQuote Quote = Item->Equip(EAnjiaoSlot::MAIN, InstanceId);
		if (!Quote.FailReasonRowId.IsNone())
		{
			UE_LOG(LogTemp, Warning,
				TEXT("[Anjiao][玩测脚手架] 武器穿戴被拒（%s）；攻击将按徒手口径。"),
				*Quote.FailReasonRowId.ToString());
		}
	}

	// [玩测脚手架] 采集点：生态节点播种 + 灰盒标记（标记不入存档面）。
	void SetupGatherNode(UWorld* World)
	{
		UAnjiaoEcoSubsystem* Eco = EcoOf(World);
		if (!Eco || !World)
		{
			return;
		}
		// [R4] 节点格 = 出生格 + (2,1)（相对布置；走近按 E 采集，格坐标绝对 floor 口径不变）。
		const FVector Spawn = PlayerSpawnLocation(World);
		FAnjiaoCellKey Cell;
		Cell.X = FMath::FloorToInt(Spawn.X / PlaytestCellSizeCm) + 2;
		Cell.Y = FMath::FloorToInt(Spawn.Y / PlaytestCellSizeCm) + 1;
		Eco->SeedPlaytestGatherNode(Cell, GatherNodeRowId);
		if (GGatherMarker.IsValid())
		{
			return;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		// 标记落节点格中心、贴模板地面（出生点 Z 为胶囊中心 ⇒ 地面约在 Z−半高；灰盒目视占位）。
		const FVector Location(Cell.X * PlaytestCellSizeCm + PlaytestCellSizeCm / 2,
			Cell.Y * PlaytestCellSizeCm + PlaytestCellSizeCm / 2, Spawn.Z - 56.0);
		AStaticMeshActor* Marker = World->SpawnActor<AStaticMeshActor>(
			AStaticMeshActor::StaticClass(), Location, FRotator::ZeroRotator, Params);
		if (Marker)
		{
			if (UStaticMeshComponent* Mesh = Marker->GetStaticMeshComponent())
			{
				// AStaticMeshActor 组件默认 Static：运行时 SetStaticMesh 会被引擎拒绝（实测返回 false）。
				Mesh->SetMobility(EComponentMobility::Movable);
				// [B69 资产替换] 黑桦灵菌模型（SM_CRE_SP_3，玩测视觉通道）；缺失回落灰盒方块。
				UStaticMesh* FungusMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/SM_CRE_SP_3.SM_CRE_SP_3"));
				if (FungusMesh)
				{
					Mesh->SetStaticMesh(FungusMesh);
					Mesh->SetWorldScale3D(FVector(1.0, 1.0, 1.0)); // 模型已厘米口径（高约44cm）
				}
				else
				{
					Mesh->SetStaticMesh(PlaytestCubeMesh());
					Mesh->SetWorldScale3D(FVector(0.5, 0.5, 0.8)); // 灰盒占位（资产替换归 B17）
				}
				Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
			Marker->SetActorLabel(TEXT("PlaytestGatherNode"));
			GGatherMarker = Marker;
		}
	}
}

namespace AnjiaoPlaytestScaffold
{
	void SetupWorld(UWorld* World)
	{
#if !UE_BUILD_SHIPPING
		if (!World || bWorldSetupDone)
		{
			return;
		}
		bWorldSetupDone = true;
		// [R4] 地面/灯光用模板关卡 M_Principal 自带（不再自搭）；只布置玩测对象。
		// 假人：玩家出生点 +X 400cm（近战可及；灰盒占位；Z 同出生点 ⇒ 网格底贴地）。
		SpawnAndRegisterDummy(World, PlayerSpawnLocation(World) + FVector(400.0, 0.0, 0.0));
		SetupWeapon(World);
		SetupGatherNode(World);
		SetupBed(World);
		UE_LOG(LogTemp, Log, TEXT("[Anjiao][玩测脚手架] 世界布置完成：假人 CRE-3-2-11#9001 + 武器 EQ-B-S4 + 采集点 CRE-SP-3（出生格+2,+1）+ 床铺 FAC-简易床（出生格+2,-2）。"));
#endif
	}

	void PrepareForLoad(UWorld* World, const FAnjiaoSaveSlot& Slot)
	{
#if !UE_BUILD_SHIPPING
		if (!World)
		{
			return;
		}
		// 槽内生命体征面含假人 ⇒ 按同身份重生成（L10 行 ID 不悬空；HP 由桥回填）。
		for (const FAnjiaoVitalsEntry& V : Slot.Vitals)
		{
			if (V.RowId == DummyRowId && V.InstanceId == DummyInstanceId)
			{
				SpawnAndRegisterDummy(World, PlayerSpawnLocation(World) + FVector(400.0, 0.0, 0.0));
				break;
			}
		}
#endif
	}

	void Teardown()
	{
#if !UE_BUILD_SHIPPING
		if (GDummy.IsValid())
		{
			GDummy->Destroy();
		}
		if (GGatherMarker.IsValid())
		{
			GGatherMarker->Destroy();
		}
		GDummy = nullptr;
		GGatherMarker = nullptr;
		bWorldSetupDone = false;
#endif
	}

	AAnjiaoPlaytestDummy* FindNearestDummy(UWorld* World, FVector FromLocation)
	{
#if !UE_BUILD_SHIPPING
		if (!World)
		{
			return nullptr;
		}
		TArray<AActor*> Found;
		UGameplayStatics::GetAllActorsOfClass(World, AAnjiaoPlaytestDummy::StaticClass(), Found);
		AAnjiaoPlaytestDummy* Best = nullptr;
		double BestDistSq = TNumericLimits<double>::Max();
		for (AActor* Actor : Found)
		{
			AAnjiaoPlaytestDummy* Dummy = Cast<AAnjiaoPlaytestDummy>(Actor);
			if (!Dummy || !Dummy->DamageableComponent || Dummy->DamageableComponent->GetCurrentHp() <= 0)
			{
				continue;
			}
			const double DistSq = FVector::DistSquared(Actor->GetActorLocation(), FromLocation);
			if (DistSq < BestDistSq)
			{
				BestDistSq = DistSq;
				Best = Dummy;
			}
		}
		return Best;
#else
		return nullptr;
#endif
	}
}