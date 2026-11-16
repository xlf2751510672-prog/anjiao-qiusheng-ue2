// Anjiao · GameMode for M_Principal (C1, ARC-TOPOLOGY D-4/D-7 assembly side).
#include "AnjiaoGameMode.h"
#include "AnjiaoAssemblyRoot.h"
#include "UObject/ConstructorHelpers.h"

AAnjiaoGameMode::AAnjiaoGameMode()
{
	// C1：只做装配接线。角色 Pawn 生成权威归会话编排（SpawnCharacterPawn 单入口，I-C7），
	// DefaultPawnClass 留引擎默认（角色经创建链/读档生成，不猜值 L3）。
	// [R4] PlayerController 用模板蓝图（其 DefaultMappingContexts 已配 IMC_Default/IMC_MouseLook，
	// 移动/视角输入资产侧权威 DR-4）；构造期 FObjectFinder 仅限构造函数（DR-10）。
	static ConstructorHelpers::FObjectFinder<UClass> TemplatePC(
		TEXT("/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController.BP_ThirdPersonPlayerController_C"));
	if (TemplatePC.Succeeded())
	{
		PlayerControllerClass = TemplatePC.Object;
	}
}

void AAnjiaoGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	// World 域装配（D-7 唯一装配根；进程域已在 UAnjiaoGameInstance::Init 装好）。
	AnjiaoAssemblyRoot::AssembleWorld(GetWorld());
}

void AAnjiaoGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// World 域解绑（先于 Super，保证卸载前收回引用；ARC-OWNERSHIP D-6）。
	AnjiaoAssemblyRoot::DisassembleWorld();

	Super::EndPlay(EndPlayReason);
}