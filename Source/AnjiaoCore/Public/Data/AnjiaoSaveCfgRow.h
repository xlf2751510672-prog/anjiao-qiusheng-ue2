// Anjiao · DT_SaveCfg RowStruct（C7 实装 74-schema-derivation §4.1；本层自有技术配置表第十三张）。
// 性质：静态内容、不进存档 ⇒ 不递增版本键（ADR-S-0023 D-4）。只承载「闸门拒绝理由的行 ID 与文案键」，
// 不承载判定逻辑（判定唯一在 API-INP-005，15 D-7）。行值一律 ⛔OPEN-0008 由内容批次落表，
// 缺行即 SEQ-BOOT 断言报号、禁回退默认理由（ADR-S-0012 D-1）。
// 纪律：Data/ 内容头零版本字段（GWT-DATA-06）；不建 SAVE-TRIGGER-*/SAVE-SLOT-* 行组（那是枚举，不入表）。
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "AnjiaoSaveCfgRow.generated.h"

/**
 * TYP-SAVE-CFG-ROW（74 §4.1，[契约已定] 形状）。行 ID 命名 SAVE-<Kind>-<域>，本批只有 SAVE-GATE-* 行组。
 * ReasonText 是本地化文案键（本层不定义文案）；SourceRef 审计列指向需求层小节（ADR-S-0012 D-2）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoSaveCfgRow : public FTableRowBase
{
	GENERATED_BODY()

	/** 行 ID（首列；SAVE-GATE-* 理由行自身，API-SAV-007 的 BlockReasonRowId 引用它）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|SaveCfg")
	FName ReasonRowId;

	/** 本地化文案键（本层不定义文案内容；具体项 ⛔OPEN-0008 归内容批次）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|SaveCfg")
	FText ReasonText;

	/** 逐行需求层出处（↑ INT-SAVE 硬规则① / ARC-SAVEPIPELINE D-7），使表值可机械审计。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|SaveCfg")
	FString SourceRef;
};