// Anjiao · 内容管线宿主（C2，ARC-OWNERSHIP D-2 白名单③：内容+资产绑定快照，GameInstance 级）。
// 实现在 AnjiaoSim（B-1）；由唯一装配根调 LoadContent 一次并绑定（D-7）。
// 快照不进 GC 对象图的 UPROPERTY 图（普通 C++ 成员，值拷贝）、不进存档（ADR-S-0012 D-2/D-4）。
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Services/AnjiaoContentApi.h"
#include "Data/AnjiaoContentSnapshot.h"
#include "Data/AnjiaoAssetBindingRow.h"
#include "AnjiaoContentSubsystem.generated.h"

/**
 * UAnjiaoContentSubsystem — SEQ-BOOT B2~B5 的数据管线路段宿主。
 * LoadContent() 只准由装配根调用一次（SEQ-BOOT I-2：快照永不重建，二次加载即违例断言）。
 * 加载八张表（七类业务 + DT_AssetBinding）；十三张本层技术配置表归各自 owning 批次（C3+）。
 * 失败语义（ADR-S-0012 D-1）：缺表/字段集不符/行 ID 违规 = 断言；跨表缺行 = 报 ⛔OPEN-* 不回落。
 */
UCLASS()
class ANJIAOSIM_API UAnjiaoContentSubsystem : public UGameInstanceSubsystem, public IAnjiaoContentApi
{
	GENERATED_BODY()

public:
	/** 启动期一次成型（装配根唯一调用点）。加载 + 三条断言 + 跨表引用报号。 */
	void LoadContent();

	// ---- IAnjiaoContentApi（只读；未命中记 MissingRows，返回 nullptr 不猜值） ----
	virtual const FAnjiaoItemRow* FindItemRow(FName RowId) const override;
	virtual const FAnjiaoRecipeRow* FindRecipeRow(FName RowId) const override;
	virtual const FAnjiaoFacilityRow* FindFacilityRow(FName RowId) const override;
	virtual const FAnjiaoCreatureRow* FindCreatureRow(FName RowId) const override;
	virtual const FAnjiaoSpellRow* FindSpellRow(FName RowId) const override;
	virtual const FAnjiaoFoodRow* FindFoodRow(FName RowId) const override;
	virtual const FAnjiaoEquipmentRow* FindEquipmentRow(FName RowId) const override;
	virtual const FAnjiaoAssetBindingRow* FindAssetBinding(FName AssetId) const override;
	virtual const TArray<FName>& GetMissingRows() const override;

	/** C12 只读快照访问（创建链起始装备遍历用；只读，快照永不重建 ADR-S-0012 D-2）。 */
	const FAnjiaoContentSnapshot& GetSnapshot() const { return Snapshot; }

private:
	/** 内容快照（63 §2.9）：普通成员，非 UPROPERTY ⇒ 不参与 GC/序列化。 */
	FAnjiaoContentSnapshot Snapshot;

	/** 资产绑定单独一格（64）：与内容快照不得互相内嵌。 */
	TMap<FName, FAnjiaoAssetBindingRow> AssetBindings;

	bool bLoaded = false;
};