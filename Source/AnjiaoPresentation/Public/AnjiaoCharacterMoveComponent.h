// Anjiao · UAnjiaoCharacterMoveComponent — MOD-INP 移动权威（C8；模块卡 33 §4 第四行，B14 契约 ADR-S-0021 D-3）。
// Actor 级（AnjiaoPresentation）。零 RUN-*（位置权威归 MOD-WRL）；执行移动 + 经 API-INP-006 回报移动沿。
// 移速比率应用点：读 API-CHT-003 合算结果（含 IMMOBILE 千分比 0 贡献项）应用到移速，不自实现叠加；
// 「持锁即禁移」读 API-INP-003（门控只出读数、不执行移动，ADR-S-0003 D-3）。
// 纪律：零 RUN-INP-ACTION-GATE 写、零自建「是否可行动」布尔、零叠加规则（FORM-STACK-01 外包）。
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "State/AnjiaoWorldState.h"
#include "AnjiaoCharacterMoveComponent.generated.h"

class IAnjiaoInputApi;

UCLASS(ClassGroup = (Anjiao), meta = (BlueprintSpawnableComponent))
class ANJIAOPRESENTATION_API UAnjiaoCharacterMoveComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UAnjiaoCharacterMoveComponent();

	/** 注入门控接口（装配根 D-7；移动组件不依赖 Sim）。 */
	void SetInputApi(IAnjiaoInputApi* InApi) { InputApi = InApi; }

	/**
	 * 移速比率接缝（API-CHT-003 合算结果，千分比；含 IMMOBILE 千分比 0 贡献项）。
	 * 由装配根注入读叠加结果的 lambda；未绑定 = 1000（无修正，不猜）。
	 */
	void SetMoveRatioResolver(TFunction<int32()> Fn) { MoveRatioResolver = MoveTemp(Fn); }

	/**
	 * 请求移动（表现层驱动）：持锁即禁移（读 API-INP-003）；否则按移速比率执行移动 + 回报移动沿。
	 * 返回实际是否移动（持锁/零比率 ⇒ false）。位置写入由调用方（角色 Pawn）做，本组件只判与回报。
	 */
	bool RequestMove(bool bMoving, FAnjiaoCellKey TargetCell);

private:
	/** 门控接口（装配根注入）。 */
	IAnjiaoInputApi* InputApi = nullptr;

	/** 移速比率解析器（API-CHT-003 合算结果，千分比）。 */
	TFunction<int32()> MoveRatioResolver;
};