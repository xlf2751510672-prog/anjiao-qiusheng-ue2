// Anjiao · 内容快照只读访问口（C2，ARC-DATAPIPELINE D-6：模块只经契约入口或 const 行引用取读数）。
// 签名在 AnjiaoCore、实现在 AnjiaoSim（B-1）；装配根唯一绑定（D-7，绑定 id = "ContentSnapshot"）。
// 不是编号 API-*（契约组未给内容管线编号，不预占号段 L10）；只读：返回 const 行指针，零可写入口。
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Data/AnjiaoContentRows.h"
#include "Data/AnjiaoAssetBindingRow.h"
#include "AnjiaoContentApi.generated.h"

UINTERFACE(BlueprintType)
class ANJIAOCORE_API UAnjiaoContentApi : public UInterface
{
	GENERATED_BODY()
};

/**
 * IAnjiaoContentApi — RUN-CONTENT-SNAPSHOT + DT_AssetBinding 的唯一只读访问面。
 * Find* 未命中返回 nullptr 并把行 ID 记入 MissingRows（63 §2.9）；调用方按各自契约
 * 断言报号（⛔OPEN-*），本口不猜值、不回落默认行（L3 / ADR-S-0012 D-1）。
 * 线程亲和：游戏线程（ARC-RNG 单点纪律同型）。
 */
class IAnjiaoContentApi
{
	GENERATED_BODY()

public:
	// ---- 七类业务表（键 = 行 ID；返回 const 行指针，快照内值拷贝） ----
	virtual const FAnjiaoItemRow* FindItemRow(FName RowId) const = 0;
	virtual const FAnjiaoRecipeRow* FindRecipeRow(FName RowId) const = 0;
	virtual const FAnjiaoFacilityRow* FindFacilityRow(FName RowId) const = 0;
	virtual const FAnjiaoCreatureRow* FindCreatureRow(FName RowId) const = 0;
	virtual const FAnjiaoSpellRow* FindSpellRow(FName RowId) const = 0;
	virtual const FAnjiaoFoodRow* FindFoodRow(FName RowId) const = 0;
	virtual const FAnjiaoEquipmentRow* FindEquipmentRow(FName RowId) const = 0;

	// ---- 资产绑定（键 = AssetId；与内容快照两格分离，64 / 63 §2.9） ----
	virtual const FAnjiaoAssetBindingRow* FindAssetBinding(FName AssetId) const = 0;

	// ---- 诊断：请求未命中 / 启动期跨表引用缺失的行 ID 集（只读） ----
	virtual const TArray<FName>& GetMissingRows() const = 0;
};