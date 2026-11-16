// Anjiao · GameInstance (C1, ARC-TOPOLOGY D-7 process-scope assembly host).
#include "AnjiaoGameInstance.h"
#include "AnjiaoAssemblyRoot.h"

void UAnjiaoGameInstance::Init()
{
	Super::Init();

	// 进程域装配（D-7 唯一装配根）。跨 World 不重置的三件白名单 Subsystem 归 C2/C3/C7。
	// C2：传宿主 this —— 装配根经 GetSubsystem 取内容快照 Subsystem 并装载（SEQ-BOOT）。
	AnjiaoAssemblyRoot::AssembleProcess(this);
}

void UAnjiaoGameInstance::Shutdown()
{
	// 进程域解绑（先于 Super）。
	AnjiaoAssemblyRoot::DisassembleProcess();

	Super::Shutdown();
}