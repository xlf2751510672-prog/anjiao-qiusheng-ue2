// Anjiao · DT_FacilityCfg 启动期只读视图（C9；同 C8 AnjiaoActionCfgView 手法）。
// 普通 C++ 结构（非 USTRUCT）：不进 GC/存档；唯一 writer = 启动期加载（生产）或测试夹具注入口。
// 生产路径经共享受检加载器 → BuildFacilityConfigView 成型；缺行启动断言报 OPEN 号（GWT-BLD-07）。
// 行 ID 常量集 [技术值]（命名约定，非规则数值）：行值仍 ⛔OPEN-0008 由内容批次落表。
// 三组 ⛔ 空列（SLOWDOWN/MEDICAL/RECOVERY）触发式断言报号，不在启动期整体断言。
#pragma once

#include "CoreMinimal.h"
#include "Algo/Sort.h"
#include "Data/AnjiaoFacilityCfgRow.h"

/** FAC-* 行 ID 常量（结构锚点；改名即断链）。行组域标签见 Subject 列。 */
namespace AnjiaoFacilityCfgIds
{
	// 行组域标签（Subject 列取值）
	inline const FName SubjectScan = FName(TEXT("SCAN"));
	inline const FName SubjectBuild = FName(TEXT("BUILD"));
	inline const FName SubjectUpgrade = FName(TEXT("UPGRADE"));
	inline const FName SubjectDemolish = FName(TEXT("DEMOLISH"));
	inline const FName SubjectProduction = FName(TEXT("PRODUCTION"));
	inline const FName SubjectWearL3 = FName(TEXT("WEAR-L3"));
	inline const FName SubjectStorageOrder = FName(TEXT("STORAGE-ORDER"));
	inline const FName SubjectAssess = FName(TEXT("ASSESS"));
	inline const FName SubjectSlowdown = FName(TEXT("SLOWDOWN"));   // ⛔OPEN-0231/0232 空列
	inline const FName SubjectMedical = FName(TEXT("MEDICAL"));     // ⛔OPEN-0233 空列
	inline const FName SubjectRecovery = FName(TEXT("RECOVERY"));   // ⛔OPEN-0008 空列

	// DEMOLISH 三模式子标签（Band 列）
	inline const FName DemolishModeDemolish = FName(TEXT("DEMOLISH"));
	inline const FName DemolishModeClearRubble = FName(TEXT("CLEAR_RUBBLE"));
	inline const FName DemolishModeDowngrade = FName(TEXT("DOWNGRADE"));

	// ASSESS F 档双因子边界（Band 列；值 ⛔OPEN-0008）
	inline const FName AssessCellFactor = FName(TEXT("CELL-FACTOR"));
	inline const FName AssessTierFactor = FName(TEXT("TIER-FACTOR"));

	// 扣料族序（STORAGE-ORDER-* 行的 RefRowIds 给容器族序；「最近」现算不入表）
	inline const FName StorageOrderDefault = FName(TEXT("FAC-STORAGE-ORDER-DEFAULT"));

	// 打断原因行（InterruptBuild ReasonRowId；玩家放弃 vs 被砸两条退料率不同）
	inline const FName InterruptAbandon = FName(TEXT("FAC-INTERRUPT-ABANDON"));
	inline const FName InterruptSmashed = FName(TEXT("FAC-INTERRUPT-SMASHED"));
	inline const FName InterruptSlowdown = FName(TEXT("FAC-INTERRUPT-SLOWDOWN"));
}

/**
 * FAnjiaoFacilityCfgView — DT_FacilityCfg 值拷贝视图。Rows 全量；FindRow 缺行返回 nullptr。
 * bReady = 已成型；调用方 checkf 报 OPEN 号 + 捕获态守卫。
 */
struct FAnjiaoFacilityCfgView
{
	TMap<FName, FAnjiaoFacilityCfgRow> Rows;
	bool bReady = false;

	const FAnjiaoFacilityCfgRow* FindRow(FName RowId) const
	{
		return Rows.Find(RowId);
	}

	/** 按前缀取行组（FAC-BUILD-* / FAC-WEAR-L3-* 等）。 */
	TArray<const FAnjiaoFacilityCfgRow*> RowsWithPrefix(const FString& Prefix) const
	{
		TArray<const FAnjiaoFacilityCfgRow*> Out;
		for (const TPair<FName, FAnjiaoFacilityCfgRow>& P : Rows)
		{
			if (P.Key.ToString().StartsWith(Prefix))
			{
				Out.Add(&P.Value);
			}
		}
		// 指针数组用 Algo::Sort（TArray::Sort 的 TDereferenceWrapper 会解引用指针元素，C5 教训）。
		Algo::Sort(Out, [](const FAnjiaoFacilityCfgRow* A, const FAnjiaoFacilityCfgRow* B)
		{
			return A->Id.LexicalLess(B->Id);
		});
		return Out;
	}

	/** 按 Subject 域取行组（BUILD/DEMOLISH/WEAR-L3 等）。 */
	TArray<const FAnjiaoFacilityCfgRow*> RowsWithSubject(FName Subject) const
	{
		TArray<const FAnjiaoFacilityCfgRow*> Out;
		for (const TPair<FName, FAnjiaoFacilityCfgRow>& P : Rows)
		{
			if (P.Value.Subject == Subject)
			{
				Out.Add(&P.Value);
			}
		}
		Algo::Sort(Out, [](const FAnjiaoFacilityCfgRow* A, const FAnjiaoFacilityCfgRow* B)
		{
			return A->Id.LexicalLess(B->Id);
		});
		return Out;
	}
};

/** 行组成型（生产加载与测试注入共用）：值拷贝 + 启动断言。跨模块测试调用须导出（C7 教训）。 */
ANJIAOSIM_API void BuildFacilityConfigView(const TMap<FName, FAnjiaoFacilityCfgRow>& Rows, FAnjiaoFacilityCfgView& OutView);