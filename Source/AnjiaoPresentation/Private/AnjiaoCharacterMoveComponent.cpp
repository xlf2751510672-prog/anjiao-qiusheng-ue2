// Anjiao · UAnjiaoCharacterMoveComponent 实现（C8；MOD-INP 移动权威）。
// 持锁即禁移（读 API-INP-003）；移速比率应用点（读 API-CHT-003 合算结果，不自实现叠加）；
// 经 API-INP-006 回报移动沿。红线自检：零 RUN-INP-ACTION-GATE 写、零自建「是否可行动」布尔。
#include "AnjiaoCharacterMoveComponent.h"
#include "Services/AnjiaoInputApi.h"

UAnjiaoCharacterMoveComponent::UAnjiaoCharacterMoveComponent()
{
	PrimaryComponentTick.bCanEverTick = false; // 移动由表现层驱动，本组件无规则节拍
}

bool UAnjiaoCharacterMoveComponent::RequestMove(bool bMoving, FAnjiaoCellKey TargetCell)
{
	if (InputApi == nullptr)
	{
		return false; // 门控未注入 ⇒ 不移动（不猜）
	}
	// 持锁即禁移（读 API-INP-003 读数；门控只出读数、不执行移动）。
	const FAnjiaoActionLockReadout Lock = InputApi->GetActionLockReadout();
	if (Lock.State == EAnjiaoActionLockState::LOCKED)
	{
		return false; // 持锁禁移（攻击动作一律锁移动）
	}
	// 移速比率应用点（API-CHT-003 合算结果，千分比；IMMOBILE = 0 ⇒ 禁移）。
	const int32 RatioPermille = MoveRatioResolver.IsSet() ? MoveRatioResolver() : 1000;
	if (RatioPermille <= 0)
	{
		return false; // IMMOBILE 贡献项（千分比 0）⇒ 不可移动
	}
	// 回报移动沿（门控重写站定起点；本组件不写角色位置，位置权威归 MOD-WRL/Pawn）。
	InputApi->ReportMovement(bMoving, TargetCell);
	return bMoving;
}