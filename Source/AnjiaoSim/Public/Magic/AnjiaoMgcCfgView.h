// Anjiao · DT_MgcCfg 启动期只读视图（C10；同 C9 AnjiaoFoodCfgView 手法）。
// 普通 C++ 结构（非 USTRUCT）：不进 GC/存档；唯一 writer = 启动期加载（生产）或测试夹具注入口。
// 生产路径经共享受检加载器 → BuildMgcConfigView 成型；缺行启动断言报 OPEN 号（GWT-MGC-06）。
// 行 ID 常量集 [技术值]（命名约定，非规则数值）：行值仍 ⛔OPEN-0008/0021 由内容批次落表。
#pragma once

#include "CoreMinimal.h"
#include "Algo/Sort.h"
#include "Data/AnjiaoMgcCfgRow.h"

/** MGC-* 行 ID 常量（结构锚点；改名即断链）。行组域标签见 Subject 列。 */
namespace AnjiaoMgcCfgIds
{
	// 行组域标签（Subject 列取值）
	inline const FName SubjectSlotCap = FName(TEXT("SLOT-CAP"));
	inline const FName SubjectSlotRecovery = FName(TEXT("SLOT-RECOVERY"));
	inline const FName SubjectConcentration = FName(TEXT("CONCENTRATION"));
	inline const FName SubjectBuff = FName(TEXT("BUFF"));
	inline const FName SubjectMemorize = FName(TEXT("MEMORIZE"));
	inline const FName SubjectCd = FName(TEXT("CD"));
	inline const FName SubjectSpellFlag = FName(TEXT("SPELL-FLAG"));

	// SLOT-CAP 行 ID 模式：MGC-CAP-SLOT-L<等级>R<环位>（1–12 级 × 1–6 环，全施法者表）。
	// 行 ID 由等级/环位现拼（结构锚点，非数值）；前缀常量：
	inline const FString SlotCapPrefix = TEXT("MGC-CAP-SLOT-");

	// SLOT-RECOVERY 子标签（Band 列）
	inline const FName RecoveryHungerPerRing = FName(TEXT("HUNGER-PER-RING"));
	inline const FName RecoverySecondsPerRing = FName(TEXT("SECONDS-PER-RING"));

	// CONCENTRATION 子标签（Band 列；✅OPEN-0241 已决：单次 20%、无窗口）
	inline const FName ConcentrationThreshold = FName(TEXT("THRESHOLD"));
	inline const FName ConcentrationDcFloor = FName(TEXT("DC-FLOOR"));

	// MEMORIZE 子标签（Band 列）
	inline const FName MemorizeBonus = FName(TEXT("BONUS"));

	// CD 子标签（Band 列；戏法全局/单法术/反应类）
	inline const FName CdCantrip = FName(TEXT("CANTRIP"));
	inline const FName CdSpell = FName(TEXT("SPELL"));
	inline const FName CdReaction = FName(TEXT("REACTION"));

	// SPELL-FLAG 子标签（Band 列）
	inline const FName FlagReaction = FName(TEXT("REACTION"));
	inline const FName FlagRitual = FName(TEXT("RITUAL"));

	// 戏法全局冷却到期项 OwnerId（ADR-S-0017 D-2 推论一：一条全局项，施放任一戏法覆盖重投）。
	inline const FName CantripGlobalOwnerId = FName(TEXT("CANTRIP-GLOBAL"));

	// 增益变化类别行 ID（EVT-MGC-003 载荷 ChangeKind）
	inline const FName BuffChangeInject = FName(TEXT("INJECT"));
	inline const FName BuffChangeRevoke = FName(TEXT("REVOKE"));
	inline const FName BuffChangeExpire = FName(TEXT("EXPIRE"));
	inline const FName BuffChangeClear = FName(TEXT("CLEAR"));

	// 专注中断原因行 ID（EVT-MGC-002 载荷 ReasonRowId）
	inline const FName ConcentrationReasonReplace = FName(TEXT("REPLACE"));
	inline const FName ConcentrationReasonSaveFailed = FName(TEXT("SAVE_FAILED"));
	inline const FName ConcentrationReasonDeath = FName(TEXT("DEATH"));
	inline const FName ConcentrationReasonExpire = FName(TEXT("EXPIRE"));
	inline const FName ConcentrationReasonLongRest = FName(TEXT("LONG_REST"));
	inline const FName ConcentrationReasonRevoke = FName(TEXT("REVOKE"));
}

/**
 * FAnjiaoMgcCfgView — DT_MgcCfg 值拷贝视图。Rows 全量；FindRow 缺行返回 nullptr。
 * bReady = 已成型；调用方 checkf 报 OPEN 号 + 捕获态守卫。
 */
struct FAnjiaoMgcCfgView
{
	TMap<FName, FAnjiaoMgcCfgRow> Rows;
	bool bReady = false;

	const FAnjiaoMgcCfgRow* FindRow(FName RowId) const
	{
		return Rows.Find(RowId);
	}

	/** 按 Subject 域取行组（SLOT-CAP/BUFF/CD 等）。 */
	TArray<const FAnjiaoMgcCfgRow*> RowsWithSubject(FName Subject) const
	{
		TArray<const FAnjiaoMgcCfgRow*> Out;
		for (const TPair<FName, FAnjiaoMgcCfgRow>& P : Rows)
		{
			if (P.Value.Subject == Subject)
			{
				Out.Add(&P.Value);
			}
		}
		// 指针数组用 Algo::Sort（C5 教训）。
		Algo::Sort(Out, [](const FAnjiaoMgcCfgRow* A, const FAnjiaoMgcCfgRow* B)
		{
			return A->Id.LexicalLess(B->Id);
		});
		return Out;
	}

	/** 按 Subject + Band 取单行（SLOT-RECOVERY-HUNGER-PER-RING / CD-CANTRIP 等）。 */
	const FAnjiaoMgcCfgRow* FindSubjectBand(FName Subject, FName Band) const
	{
		for (const TPair<FName, FAnjiaoMgcCfgRow>& P : Rows)
		{
			if (P.Value.Subject == Subject && P.Value.Band == Band)
			{
				return &P.Value;
			}
		}
		return nullptr;
	}

	/** SLOT-CAP 行 ID 现拼（等级 × 环位；结构锚点）。 */
	static FName SlotCapRowId(int32 Level, int32 Ring)
	{
		return FName(FString::Printf(TEXT("MGC-CAP-SLOT-L%dR%d"), Level, Ring));
	}
};

/** 行组成型（生产加载与测试注入共用）：值拷贝 + 启动断言。跨模块测试调用须导出（C7 教训）。 */
ANJIAOSIM_API void BuildMgcConfigView(const TMap<FName, FAnjiaoMgcCfgRow>& Rows, FAnjiaoMgcCfgView& OutView);