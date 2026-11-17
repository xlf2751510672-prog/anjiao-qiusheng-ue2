// Anjiao · UAnjiaoInputCollectorComponent 实现（C8；MOD-INP 采集侧）。
// 读键 → 译意图 → 调一次 API-INP-001（经 Core 接口）；零 RUN-* 写、零持锁、载荷零秒数。
// 红线自检：本文件不出现 RUN-INP-ACTION-GATE 赋值（GWT-INP-08②）；不自建「是否可行动」布尔。
// [玩测脚手架]（第五十九批）：采集键 → EVT-UI-001；IMC 挂载经 Pawn 控制器取 LocalPlayer；键位占位 ⛔OPEN-0248。
// 重建 R4（DR-3/DR-4）：删 DrivePlaytestMovement/OnMoveTriggered/OnLookTriggered 移动段——
//   移动全交模板 Character.Move（CMC 执行）+ IMC 资产侧修饰器合成 Axis2D，代码零物理键读取；
//   视角交模板 Character.Look；移动沿由新 Pawn Tick 桥接 CMC 速度经移动组件回报（不进规则账）。
#include "AnjiaoInputCollectorComponent.h"
#include "AnjiaoUiService.h"
#include "Services/AnjiaoInputApi.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputActionValue.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"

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
	UInputAction* InAttackAction, UInputAction* InGatherAction)
{
	MappingContext = InContext;
	AttackAction = InAttackAction;
	GatherAction = InGatherAction;

	// 绑定 Enhanced Input 动作（读键 → 译意图；时长一律由门控查表，载荷零秒数）。
	// [玩测脚手架] 组件挂 Pawn：输入组件经 Pawn 控制器取（C8 原 Cast<APlayerController>(GetOwner()) 恒空 ⇒ 修正）。
	// [R4] 只绑攻击/采集两意图；移动/视角由模板 Character 的 SetupPlayerInputComponent 绑定（DR-3/DR-4）。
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
				if (GatherAction != nullptr)
				{
					EIC->BindAction(GatherAction, ETriggerEvent::Started, this, &UAnjiaoInputCollectorComponent::OnGatherTriggered);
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
				// [OPEN-0023 方案B] 专用攻击蒙太奇 AM_AnjiaoMeleeAttack（模板 MM_Attack_01 + 挥击窗口通知状态）；
				// 缺失回落模板序列槽蒙太奇（无窗口 ⇒ 不产接触事实，攻击零结算，不猜）。
				if (UAnimMontage* AtkMontage = LoadObject<UAnimMontage>(nullptr,
					TEXT("/Game/Anjiao/Anims/AM_AnjiaoMeleeAttack.AM_AnjiaoMeleeAttack")))
				{
					Anim->Montage_Play(AtkMontage);
				}
				else if (UAnimSequence* AtkSeq = LoadObject<UAnimSequence>(nullptr,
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