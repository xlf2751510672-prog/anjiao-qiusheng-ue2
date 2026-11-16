// Anjiao · 逐实体存档面的寻址条目（C7；65 §2.3/2.4 的存档侧包装，[技术值] 记回执）。
// 65 的 RUN-CHT-VITALS / RUN-CHT-MITIGATIONS 是「每实体一份、所属实体由组件宿主表达、不作字段」；
// 存档侧把多实体收进一个数组，必须自带寻址键（行 ID + int64 实例号，ARC-OWNERSHIP D-3 / ADR-S-0011 D-7），
// 否则读档无法定位回填到哪个组件。包装只加寻址键、不改 RUN-* 本体字段（字段权威仍在 65）。
// 三条硬纪律：USTRUCT 不含 AActor/TObjectPtr；身份只用 FName 行 ID + int64 实例号；派生量不落盘。
#pragma once

#include "CoreMinimal.h"
#include "State/AnjiaoCombatState.h"
#include "AnjiaoSaveEntityEntries.generated.h"

/** SEC-VITALS(#6) 逐实体条目：寻址键 + RUN-CHT-VITALS（只存 CurrentHp，MaxHp 现算）。 */
USTRUCT(BlueprintType)
struct FAnjiaoVitalsEntry
{
	GENERATED_BODY()

	/** 实体内容行 ID（生物/角色行）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FName RowId;

	/** 实体实例号（0 = 未指定哨兵，与 65 §2.6 同口径）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	int64 InstanceId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FAnjiaoVitals Vitals;
};

/** SEC-MITIGATION(#7) 逐实体条目：寻址键 + RUN-CHT-MITIGATIONS（含 NextInjectionSeq 决胜序号）。 */
USTRUCT(BlueprintType)
struct FAnjiaoMitigationsEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FName RowId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	int64 InstanceId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FAnjiaoMitigations Mitigations;
};