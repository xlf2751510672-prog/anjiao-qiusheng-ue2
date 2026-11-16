// Anjiao · GameInstance (C1, ARC-TOPOLOGY D-7 process-scope assembly host).
#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "AnjiaoGameInstance.generated.h"

/**
 * UAnjiaoGameInstance — 进程级宿主（DefaultEngine.ini GameInstance 接线）。
 * C1：只在 Init/Shutdown 调用唯一装配根的进程域。
 *
 * 本体零 RUN-* 状态：ARC-OWNERSHIP D-2 白名单三件（时间基准/存档会话/内容快照）
 * 是 GameInstance 级 Subsystem，分落 AnjiaoSim/AnjiaoSave/AnjiaoCore，归 C3/C7/C2，
 * 不在本类新增字段（超出白名单须走新 ADR-S）。
 */
UCLASS()
class ANJIAOGAME_API UAnjiaoGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	//~ Begin UGameInstance interface
	virtual void Init() override;
	virtual void Shutdown() override;
	//~ End UGameInstance interface
};