// Anjiao · UAnjiaoMeleeWindowNotify 实现（OPEN-0023 ✅ / 需/13-combat 2.3.11）。
// 只广播窗口沿事实（带网格宿主供装配侧取武器挂点/攻击者身份）；零规则写。
#include "AnjiaoMeleeWindowNotify.h"
#include "Components/SkeletalMeshComponent.h"

FAnjiaoMeleeWindowSignature UAnjiaoMeleeWindowNotify::OnMeleeWindow;

void UAnjiaoMeleeWindowNotify::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* /*Animation*/,
	float /*TotalDuration*/, const FAnimNotifyEventReference& /*EventReference*/)
{
	OnMeleeWindow.Broadcast(MeshComp, true);
}

void UAnjiaoMeleeWindowNotify::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* /*Animation*/,
	const FAnimNotifyEventReference& /*EventReference*/)
{
	OnMeleeWindow.Broadcast(MeshComp, false);
}

FString UAnjiaoMeleeWindowNotify::GetNotifyName_Implementation() const
{
	return TEXT("Anjiao 挥击窗口");
}