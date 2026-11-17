// Anjiao · UAnjiaoMeleeWindowNotify — 近战挥击有效窗口通知状态（OPEN-0023 ✅ / 需/13-combat 2.3.11）。
// 表现层 AnimNotifyState：挂在攻击蒙太奇的挥击窗口段；Begin/End 只广播事实委托，
// 扫描判定与结算接线归装配侧（Game 会话）；本类零规则写、零自算、零 RUN-*。
// 引擎依据：Animation Notifies 官方文档（AnimNotifyState 在动画一段时间内运行 Begin/Tick/End）。
#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "AnjiaoMeleeWindowNotify.generated.h"

class USkeletalMeshComponent;
class UAnimSequenceBase;

DECLARE_MULTICAST_DELEGATE_TwoParams(FAnjiaoMeleeWindowSignature, USkeletalMeshComponent*, bool /*bBegin*/);

UCLASS()
class ANJIAOPRESENTATION_API UAnjiaoMeleeWindowNotify : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	/** 挥击窗口沿（Begin=true / End=false）；装配侧订阅后做扫描/收尾（每次攻击至多结算一次归订阅方守卫）。 */
	static FAnjiaoMeleeWindowSignature OnMeleeWindow;

	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
		float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& EventReference) override;

	virtual FString GetNotifyName_Implementation() const override;
};