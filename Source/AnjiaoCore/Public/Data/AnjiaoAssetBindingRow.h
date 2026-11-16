// Anjiao · TYP-ASSET-BINDING 资产绑定行（C2 实装 64-asset-binding §2；B1 契约，权威 = 需求层 TAB-ASSETS）。
// 前 6 列 = TAB-ASSETS 原列（改语义必须先回需求层，L1/L4）；后 8 列 = 本层 [技术值] 工程列。
// 全软引用（FSoftObjectPath / TSoftObjectPtr）：换资产 = 纯数据改动，不拉启动加载与 cook 依赖。
// RUN-ASSET-LEDGER 统计快照 [设计中] ⇒ 本批不实装；绑定表与内容快照两格分离，不得互相内嵌（63 §2.9）。
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "UObject/SoftObjectPath.h"
#include "Materials/MaterialInterface.h"
#include "AnjiaoAssetBindingRow.generated.h"

/** TYP-VISUAL-SLOT（64 §2，[已定]）= TAB-ASSETS.kind 四值。空槽永不崩（GWT-ASSET-01/04 回退列）。 */
UENUM(BlueprintType)
enum class EAnjiaoVisualSlot : uint8
{
	Mesh,
	Icon,
	Sound,
	Vfx
};

/** TYP-ASSET-TIER（64 §2，[已定]）灰盒档位 L0–L3（语义与升档条件 ↑ ADR-S-0007 D-3）。 */
UENUM(BlueprintType)
enum class EAnjiaoAssetTier : uint8
{
	Placeholder_Engine,
	Placeholder_Sized,
	Formal_Mesh,
	Formal_Full
};

/** TAB-ASSETS.status 四值一一映射（未绑/灰盒/已替换/退回）。UE 类型名为本层技术命名（64 只给成员）。 */
UENUM(BlueprintType)
enum class EAnjiaoBindingStatus : uint8
{
	Unbound,
	Greybox,
	Replaced,
	Rejected
};

/** 资产来源单值（许可留证侧，ADR-S-0007 D-5）。UE 类型名为本层技术命名（64 只给成员）。 */
UENUM(BlueprintType)
enum class EAnjiaoAssetSourceKind : uint8
{
	EngineDefault,
	Generated,
	Marketplace,
	Handmade
};

/**
 * TYP-ASSET-BINDING（64 §2，[已定]）：一行 = 一个业务行 × 一个呈现槽。
 * 同一 RowRef + SlotKind 只准一行（重复即需求层 R1 违规，加载期断言，GWT-ABIND-05）；
 * 一行业务内容最多四条本表行；行 ID 改名 → 已生成的 AssetId 不复用（R3）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoAssetBindingRow : public FTableRowBase
{
	GENERATED_BODY()

	/** asset_id：= TAB-ASSETS.asset_id，唯一、非空；命名规则 ASSET_<域>_<row_ref>_<槽> 由需求层定。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Asset")
	FName AssetId;

	/** row_ref：七类 TAB-* 的首列值（业务行 ID）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Asset")
	FName RowRef;

	/** kind：呈现槽四值。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Asset")
	EAnjiaoVisualSlot SlotKind = EAnjiaoVisualSlot::Mesh;

	/** placeholder：允许空，空则兜底规则给引擎默认方块（10-ARCH/18 §3）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Asset")
	FSoftObjectPath Placeholder;

	/** final：空 = 仍在用占位。替换一行 = 只改本列 + Status + Tier。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Asset")
	FSoftObjectPath Final;

	/** status：四值（台账流程写）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Asset")
	EAnjiaoBindingStatus Status = EAnjiaoBindingStatus::Unbound;

	/** 母材质 M_AnjiaoStandard 的实例（软引用）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Asset")
	TSoftObjectPtr<UMaterialInterface> MatInstance;

	/** collision_profile：引擎 profile 名，灰盒期即须已配（ADR-S-0007 D-5）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Asset")
	FName CollisionProfile;

	/** socket_hints：交互锚点/挂点名，替换时必须保持同名。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Asset")
	TArray<FName> SocketHints;

	/** tier：L0–L3，由 Status+Final 推导后冗余存放（便于分组统计）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Asset")
	EAnjiaoAssetTier Tier = EAnjiaoAssetTier::Placeholder_Engine;

	/** source_kind：来源单值（许可留证）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Asset")
	EAnjiaoAssetSourceKind SourceKind = EAnjiaoAssetSourceKind::EngineDefault;

	/** source_note：工具/模型/许可一句话。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Asset")
	FString SourceNote;

	/** tris：面数（预算守门，[技术值] 上限 ↑ ADR-S-0007 D-5）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Asset")
	int32 Tris = 0;

	/** tex_size：贴图最长边（预算守门）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Asset")
	int32 TexSize = 0;
};