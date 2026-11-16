// Anjiao · UAnjiaoInputCollectorComponent 实现（C8；MOD-INP 采集侧）。
// 读键 → 译意图 → 调一次 API-INP-001（经 Core 接口）；零 RUN-* 写、零持锁、载荷零秒数。
// 红线自检：本文件不出现 RUN-INP-ACTION-GATE 赋值（GWT-INP-08②）；不自建「是否可行动」布尔。
// [玩测脚手架]（第五十九批）：采集键 → EVT-UI-001；移动轴驱动 Pawn 位移（经移动组件判持锁/比率）；
//   IMC 挂载改经 Pawn 控制器取 LocalPlayer（组件挂 Pawn 非 PC，C8 原 Cast 恒空 ⇒ 修正）；键位占位 ⛔OPEN-0248。
#include "AnjiaoInputCollectorComponent.h"
#include "AnjiaoUiService.h"
#include "AnjiaoCharacterMoveComponent.h"
#include "Services/AnjiaoInputApi.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputActionValue.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "UObject/ConstructorHelpers.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"

namespace
{
	// [玩测脚手架] 移动速度占位（厘米/秒；正式移速归需求层校准，⛔OPEN-0248 键位/手感不代决）。
	constexpr float PlaytestMoveSpeedCmPerSec = 400.0f;
	// [玩测脚手架] 格边长（厘米；与设施灰盒 1 格 = 2m 同口径，C9 灰盒手法）。
	constexpr float PlaytestCellSizeCm = 200.0f;
}

UAnjiaoInputCollectorComponent::UAnjiaoInputCollectorComponent()
{
	PrimaryComponentTick.bCanEverTick = false; // 采集侧无规则节拍（事件驱动）
}

void UAnjiaoInputCollectorComponent::BeginPlay()
{
	Super::BeginPlay();
	// IMC 上下文挂载（键位 ⛔OPEN-0248 留接缝；资产由装配根 ConfigureInput 注入）。
	EnsureMappingContextAdded();
}

void UAnjiaoInputCollectorComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (MappingContext != nullptr && bMappingContextAdded)
	{
		if (const APawn* Pawn = Cast<APawn>(GetOwner()))
		{
			if (const APlayerController* PC = Cast<APlayerController>(Pawn->GetController()))
			{
				if (ULocalPlayer* LP = PC->GetLocalPlayer())
				{
					if (UEnhancedInputLocalPlayerSubsystem* Subsys = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
					{
						Subsys->RemoveMappingContext(MappingContext);
					}
				}
			}
		}
		bMappingContextAdded = false;
	}
	Super::EndPlay(EndPlayReason);
}

void UAnjiaoInputCollectorComponent::EnsureMappingContextAdded()
{
	// [玩测脚手架] 组件挂 Pawn（非 PC）：经 Pawn 控制器取 LocalPlayer；未配置/未 possess ⇒ 不挂载（不猜键位）。
	if (MappingContext == nullptr || bMappingContextAdded)
	{
		return;
	}
	if (const APawn* Pawn = Cast<APawn>(GetOwner()))
	{
		if (const APlayerController* PC = Cast<APlayerController>(Pawn->GetController()))
		{
			if (ULocalPlayer* LP = PC->GetLocalPlayer())
			{
				if (UEnhancedInputLocalPlayerSubsystem* Subsys = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
				{
					Subsys->AddMappingContext(MappingContext, 0);
					bMappingContextAdded = true;
				}
			}
		}
	}
}

void UAnjiaoInputCollectorComponent::ConfigureInput(UInputMappingContext* InContext,
	UInputAction* InAttackAction, UInputAction* InMoveAction, UInputAction* InGatherAction,
	UInputAction* InLookAction)
{
	MappingContext = InContext;
	AttackAction = InAttackAction;
	MoveAction = InMoveAction;
	GatherAction = InGatherAction;
	LookAction = InLookAction;

	// 绑定 Enhanced Input 动作（读键 → 译意图；时长一律由门控查表，载荷零秒数）。
	// [玩测脚手架] 组件挂 Pawn：输入组件经 Pawn 控制器取（C8 原 Cast<APlayerController>(GetOwner()) 恒空 ⇒ 修正）。
	if (const APawn* Pawn = Cast<APawn>(GetOwner()))
	{
		if (APlayerController* PC = Cast<APlayerController>(Pawn->GetController()))
		{
			if (UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PC->InputComponent))
			{
				if (AttackAction != nullptr)
				{
					EIC->BindAction(AttackAction, ETriggerEvent::Started, this, &UAnjiaoInputCollectorComponent::OnAttackTriggered);
				}
				if (MoveAction != nullptr)
				{
					EIC->BindAction(MoveAction, ETriggerEvent::Triggered, this, &UAnjiaoInputCollectorComponent::OnMoveTriggered);
					// [玩测脚手架] 移动轴同时驱动 Pawn 位移（Triggered 每帧；持锁/比率由移动组件判）。
					// 注：同一函数只绑一个事件（EnhancedInput 按函数去重，多事件绑定会冲突致不触发）。
					EIC->BindAction(MoveAction, ETriggerEvent::Triggered, this, &UAnjiaoInputCollectorComponent::DrivePlaytestMovement);
				}
				if (GatherAction != nullptr)
				{
					EIC->BindAction(GatherAction, ETriggerEvent::Started, this, &UAnjiaoInputCollectorComponent::OnGatherTriggered);
				}
				if (LookAction != nullptr)
				{
					EIC->BindAction(LookAction, ETriggerEvent::Triggered, this, &UAnjiaoInputCollectorComponent::OnLookTriggered);
				}
			}
		}
	}
	// 挂载 IMC（possess 先于 ConfigureInput 时此处即挂；否则 BeginPlay 兜底）。
	EnsureMappingContextAdded();
}

void UAnjiaoInputCollectorComponent::OnAttackTriggered(const FInputActionValue& Value)
{
	// [玩测脚手架] 攻击动作反馈：播模板攻击蒙太奇（表现层；规则判定仍归门控/伤害管线）。
	if (APawn* Pawn = Cast<APawn>(GetOwner()))
	{
		if (USkeletalMeshComponent* Mesh = Pawn->FindComponentByClass<USkeletalMeshComponent>())
		{
			if (UAnimInstance* Anim = Mesh->GetAnimInstance())
			{
				// FObjectFinder 只准构造期；运行期用 LoadObject。
				// 模板 MM_Attack_01 是 AnimSequence（无独立蒙太奇资产）⇒ 槽蒙太奇播放。
				if (UAnimSequence* AtkSeq = LoadObject<UAnimSequence>(nullptr,
					TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01")))
				{
					Anim->PlaySlotAnimationAsDynamicMontage(AtkSeq, FName(TEXT("DefaultSlot")));
				}
			}
		}
	}
	// 译成意图（零秒数、零判定结论）：动作行 ID 由键位映射决定（⛔OPEN-0248 具体键值归内容批）。
	// 本批默认近战攻击行（结构锚点）；目标寻址由调用方填（采集侧只发起，不判射程）。
	// C12：经 EVT-UI-001 意图回模拟层（契约 41：采集侧译意图 → 发布 → MOD-INP 订阅转调 API-INP-001）。
	if (UiService != nullptr)
	{
		FAnjiaoUiActionIntent UiIntent;
		UiIntent.ActionRowId = FName(TEXT("ACT-EXEC-ATTACK-MELEE"));
		UiService->PublishActionIntent(UiIntent);
		return;
	}
	// 回退（UI 服务未注入，兼容 C8 测试）：直调门控一次。
	if (InputApi == nullptr)
	{
		return; // 门控未注入 ⇒ 无副作用（不猜）
	}
	FAnjiaoActionIntent Intent;
	Intent.ActionRowId = FName(TEXT("ACT-EXEC-ATTACK-MELEE"));
	InputApi->BeginAction(Intent); // 调一次 API-INP-001（准入唯一在门控）
}

void UAnjiaoInputCollectorComponent::OnMoveTriggered(const FInputActionValue& Value)
{
	if (InputApi == nullptr)
	{
		return;
	}
	// 移动轴 → 移动沿回报（移动权威在移动组件；本组件只通知门控站定起点重写）。
	// [玩测脚手架] IA_Move 为 Axis2D（WASD 前后左右）；读 FVector2D。
	const FVector2D Axis = Value.Get<FVector2D>();
	const bool bMoving = !Axis.IsNearlyZero();
	if (bMoving == bLastReportedMoving)
	{
		return; // 幂等沿
	}
	bLastReportedMoving = bMoving;
	FAnjiaoCellKey Cell; // 目标格键由移动权威填（本组件只回报移动事实）
	InputApi->ReportMovement(bMoving, Cell);
}

void UAnjiaoInputCollectorComponent::OnGatherTriggered(const FInputActionValue& Value)
{
	// [玩测脚手架] 采集键 → EVT-UI-001 意图（ACT-GATHER 占位行；执行段归会话脚手架，
	// 起锁成功后经 API-ECO-GATHER 结算；载荷零秒数零判定）。
	if (UiService == nullptr)
	{
		return; // UI 服务未注入 ⇒ 无副作用（不猜）
	}
	FAnjiaoUiActionIntent UiIntent;
	UiIntent.ActionRowId = FName(TEXT("ACT-GATHER"));
	UiService->PublishActionIntent(UiIntent);
}

void UAnjiaoInputCollectorComponent::DrivePlaytestMovement(const FInputActionValue& Value)
{
	// [玩测脚手架] 移动轴持续驱动 Pawn 位移：经移动组件 RequestMove 判持锁/移速比率（零自建准入布尔），
	// 通过后按占位移速写 Pawn 位置（位置权威归 Pawn，移动组件只判与回报，C8 契约）。
	// [玩测脚手架] 方向由代码读物理键状态合成（W=+Y 前 / S=-Y / D=+X 右 / A=-X；
	// 资产修饰器序列化曾失效致四键同向，改代码侧确定口径；IMC 四键直映 IA_Move 仅作触发）。
	APawn* Pawn = Cast<APawn>(GetOwner());
	if (Pawn == nullptr)
	{
		return;
	}
	float Forward = 0.0f;
	float Right = 0.0f;
	if (const APlayerController* PC = Cast<APlayerController>(Pawn->GetController()))
	{
		if (const UEnhancedPlayerInput* EPI = Cast<UEnhancedPlayerInput>(PC->PlayerInput))
		{
			if (EPI->IsPressed(EKeys::W)) { Forward += 1.0f; }
			if (EPI->IsPressed(EKeys::S)) { Forward -= 1.0f; }
			if (EPI->IsPressed(EKeys::D)) { Right += 1.0f; }
			if (EPI->IsPressed(EKeys::A)) { Right -= 1.0f; }
		}
	}
	if (FMath::IsNearlyZero(Forward) && FMath::IsNearlyZero(Right))
	{
		return;
	}
	UAnjiaoCharacterMoveComponent* Move = Pawn->FindComponentByClass<UAnjiaoCharacterMoveComponent>();
	if (Move == nullptr)
	{
		return;
	}
	// 目标格键按 Pawn 当前位置换算（格边长 200cm 灰盒口径；移动组件只消费沿事实）。
	const FVector Loc = Pawn->GetActorLocation();
	FAnjiaoCellKey Cell;
	Cell.X = FMath::FloorToInt(Loc.X / PlaytestCellSizeCm);
	Cell.Y = FMath::FloorToInt(Loc.Y / PlaytestCellSizeCm);
	if (!Move->RequestMove(/*bMoving*/ true, Cell))
	{
		return; // 持锁/零比率 ⇒ 禁移（移动组件判定，本组件不自建布尔）
	}
	const UWorld* World = GetWorld();
	const float Delta = World ? World->GetDeltaSeconds() : 0.0f;
	if (Delta <= 0.0f)
	{
		return;
	}
	// [玩测脚手架] 相机相对移动（demo001 模板 DoMove 口径：按控制器 Yaw 投影）。
	FVector Dir = FVector::ZeroVector;
	if (const AController* Ctrl = Pawn->GetController())
	{
		const FRotator YawRot(0.0f, Ctrl->GetControlRotation().Yaw, 0.0f);
		Dir = FRotationMatrix(YawRot).GetUnitAxis(EAxis::X) * Forward
			+ FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y) * Right;
	}
	else
	{
		Dir = FVector(Forward, Right, 0.0f);
	}
	// [玩测脚手架] 模板移动管线：AddMovementInput 经 CharacterMovement 执行（速度驱动动画蓝图，
	//   转身由 bOrientRotationToMovement；不再直改坐标，2026-11-16 修滑动根因）。
	if (!Dir.IsNearlyZero())
	{
		Pawn->AddMovementInput(Dir.GetSafeNormal(), 1.0f);
	}
}

void UAnjiaoInputCollectorComponent::OnLookTriggered(const FInputActionValue& Value)
{
	// [玩测脚手架] 鼠标视角（demo001 模板 DoLook 口径）：X→Yaw / Y→Pitch，只转控制器（相机随动）。
	const FVector2D Look = Value.Get<FVector2D>();
	APawn* Pawn = Cast<APawn>(GetOwner());
	if (Pawn == nullptr)
	{
		return;
	}
	Pawn->AddControllerYawInput(Look.X);
	Pawn->AddControllerPitchInput(Look.Y);
}