// Anjiao · DT_FoodCfg 启动期只读视图（C9；同 C8 AnjiaoActionCfgView 手法）。
// 普通 C++ 结构（非 USTRUCT）：不进 GC/存档；唯一 writer = 启动期加载（生产）或测试夹具注入口。
// 生产路径经共享受检加载器 → BuildFoodConfigView 成型；缺行启动断言报 OPEN 号（GWT-FOOD-07）。
// 行 ID 常量集 [技术值]（命名约定，非规则数值）：行值仍 ⛔OPEN-0008 由内容批次落表。
#pragma once

#include "CoreMinimal.h"
#include "Algo/Sort.h"
#include "Data/AnjiaoFoodCfgRow.h"

/** FOOD-* 行 ID 常量（结构锚点；改名即断链）。行组域标签见 Subject 列。 */
namespace AnjiaoFoodCfgIds
{
	// 行组域标签（Subject 列取值）
	inline const FName SubjectSpoilBand = FName(TEXT("SPOIL-BAND"));
	inline const FName SubjectSpoilExcept = FName(TEXT("SPOIL-EXCEPT"));
	inline const FName SubjectMonotony = FName(TEXT("MONOTONY"));
	inline const FName SubjectBurnt = FName(TEXT("BURNT"));
	inline const FName SubjectMealCap = FName(TEXT("MEAL-CAP"));
	inline const FName SubjectSatiety = FName(TEXT("SATIETY"));
	inline const FName SubjectPreproc = FName(TEXT("PREPROC"));
	inline const FName SubjectFlavor = FName(TEXT("FLAVOR"));
	inline const FName SubjectRisk = FName(TEXT("RISK"));
	inline const FName SubjectIngest = FName(TEXT("INGEST"));
	inline const FName SubjectIngestInterrupt = FName(TEXT("INGEST-INTERRUPT"));
	inline const FName SubjectHungerEffect = FName(TEXT("HUNGER-EFFECT"));
	inline const FName SubjectMetab = FName(TEXT("METAB"));

	// SPOIL-BAND 三层档名（Band 列）
	inline const FName SpoilBandFresh = FName(TEXT("FRESH"));
	inline const FName SpoilBandNearExpiry = FName(TEXT("NEAR_EXPIRY"));
	inline const FName SpoilBandRotten = FName(TEXT("ROTTEN"));

	// METAB 四参数子标签（Band 列；↑ INT-HUNGER-RATE）
	inline const FName MetabBase = FName(TEXT("BASE"));
	inline const FName MetabDayShare = FName(TEXT("DAY-SHARE"));
	inline const FName MetabLongRest = FName(TEXT("LONGREST"));
	inline const FName MetabCap = FName(TEXT("CAP"));

	// MONOTONY 窗口与不计入 FLAG（Band 列子标签）
	inline const FName MonotonyWindow = FName(TEXT("WINDOW"));
	inline const FName MonotonyExempt = FName(TEXT("EXEMPT"));

	// SATIETY 窗口与次数（Band 列子标签）
	inline const FName SatietyWindow = FName(TEXT("WINDOW"));
	inline const FName SatietyCount = FName(TEXT("COUNT"));

	// BURNT 宽限与修正（Band 列子标签）
	inline const FName BurntGrace = FName(TEXT("GRACE"));
	inline const FName BurntHunger = FName(TEXT("HUNGER"));
	inline const FName BurntSanity = FName(TEXT("SANITY"));

	// MEAL-CAP 单道封顶与三档阈值（Band 列子标签）
	inline const FName MealCapSingle = FName(TEXT("SINGLE"));
	inline const FName MealCapSmall = FName(TEXT("SMALL"));
	inline const FName MealCapFeast = FName(TEXT("FEAST"));

	// SPOIL-EXCEPT 剧毒延迟与冷冻/罐装（Band 列子标签）
	inline const FName SpoilToxicDelay = FName(TEXT("TOXIC-DELAY"));
	inline const FName SpoilFrozen = FName(TEXT("FROZEN"));
	inline const FName SpoilCanned = FName(TEXT("CANNED"));

	// INGEST 三档时长（Band 列子标签）
	inline const FName IngestSmall = FName(TEXT("SMALL"));
	inline const FName IngestNormal = FName(TEXT("NORMAL"));
	inline const FName IngestFeast = FName(TEXT("FEAST"));
}

/**
 * FAnjiaoFoodCfgView — DT_FoodCfg 值拷贝视图。Rows 全量；FindRow 缺行返回 nullptr。
 * bReady = 已成型；调用方 checkf 报 OPEN 号 + 捕获态守卫。
 */
struct FAnjiaoFoodCfgView
{
	TMap<FName, FAnjiaoFoodCfgRow> Rows;
	bool bReady = false;

	const FAnjiaoFoodCfgRow* FindRow(FName RowId) const
	{
		return Rows.Find(RowId);
	}

	/** 按前缀取行组（FOOD-BAND-SPOIL-* / FOOD-MULT-MONOTONY-* 等）。 */
	TArray<const FAnjiaoFoodCfgRow*> RowsWithPrefix(const FString& Prefix) const
	{
		TArray<const FAnjiaoFoodCfgRow*> Out;
		for (const TPair<FName, FAnjiaoFoodCfgRow>& P : Rows)
		{
			if (P.Key.ToString().StartsWith(Prefix))
			{
				Out.Add(&P.Value);
			}
		}
		// 指针数组用 Algo::Sort（C5 教训）。
		Algo::Sort(Out, [](const FAnjiaoFoodCfgRow* A, const FAnjiaoFoodCfgRow* B)
		{
			return A->Id.LexicalLess(B->Id);
		});
		return Out;
	}

	/** 按 Subject 域取行组（SPOIL-BAND/MONOTONY/METAB 等）。 */
	TArray<const FAnjiaoFoodCfgRow*> RowsWithSubject(FName Subject) const
	{
		TArray<const FAnjiaoFoodCfgRow*> Out;
		for (const TPair<FName, FAnjiaoFoodCfgRow>& P : Rows)
		{
			if (P.Value.Subject == Subject)
			{
				Out.Add(&P.Value);
			}
		}
		Algo::Sort(Out, [](const FAnjiaoFoodCfgRow* A, const FAnjiaoFoodCfgRow* B)
		{
			return A->Id.LexicalLess(B->Id);
		});
		return Out;
	}

	/** 按 Subject + Band 取单行（METAB-BASE / MONOTONY-WINDOW 等子标签行）。 */
	const FAnjiaoFoodCfgRow* FindSubjectBand(FName Subject, FName Band) const
	{
		for (const TPair<FName, FAnjiaoFoodCfgRow>& P : Rows)
		{
			if (P.Value.Subject == Subject && P.Value.Band == Band)
			{
				return &P.Value;
			}
		}
		return nullptr;
	}
};

/** 行组成型（生产加载与测试注入共用）：值拷贝 + 启动断言。跨模块测试调用须导出（C7 教训）。 */
ANJIAOSIM_API void BuildFoodConfigView(const TMap<FName, FAnjiaoFoodCfgRow>& Rows, FAnjiaoFoodCfgView& OutView);