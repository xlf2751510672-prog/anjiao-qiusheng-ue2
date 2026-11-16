// Anjiao · DT_EcoCfg 启动期只读视图（C10；同 C9 AnjiaoFoodCfgView 手法）。
// 普通 C++ 结构（非 USTRUCT）：不进 GC/存档；唯一 writer = 启动期加载（生产）或测试夹具注入口。
// 生产路径经共享受检加载器 → BuildEcoConfigView 成型；缺行启动断言报 OPEN 号（GWT-ECO-06）。
// 行 ID 常量集 [技术值]（命名约定，非规则数值）：行值仍 ⛔OPEN-0008 由内容批次落表（THERMAL-* 已决行除外）。
#pragma once

#include "CoreMinimal.h"
#include "Algo/Sort.h"
#include "Data/AnjiaoEcoCfgRow.h"

/** ECO-* 行 ID 常量（结构锚点；改名即断链）。行组域标签见 Subject 列。 */
namespace AnjiaoEcoCfgIds
{
	// 行组域标签（Subject 列取值）
	inline const FName SubjectCorpseSpan = FName(TEXT("CORPSE-SPAN"));
	inline const FName SubjectCorpseStage = FName(TEXT("CORPSE-STAGE"));
	inline const FName SubjectSpawn = FName(TEXT("SPAWN"));
	inline const FName SubjectGather = FName(TEXT("GATHER"));
	inline const FName SubjectRegen = FName(TEXT("REGEN"));
	inline const FName SubjectTrail = FName(TEXT("TRAIL"));
	inline const FName SubjectCorpseRow = FName(TEXT("CORPSE-ROW"));
	inline const FName SubjectThermal = FName(TEXT("THERMAL"));
	inline const FName SubjectSeasonYield = FName(TEXT("SEASON-YIELD"));

	// CORPSE-SPAN 体型档名（Band 列；↑ INT-BODY-SIZE 五档）
	inline const FName SpanTiny = FName(TEXT("TINY"));
	inline const FName SpanSmall = FName(TEXT("SMALL"));
	inline const FName SpanMedium = FName(TEXT("MEDIUM"));
	inline const FName SpanLarge = FName(TEXT("LARGE"));
	inline const FName SpanHuge = FName(TEXT("HUGE"));

	// CORPSE-STAGE 四阶段档名（Band 列；TYP-CARCASS-STAGE）
	inline const FName StageFresh = FName(TEXT("FRESH"));
	inline const FName StagePendingRot = FName(TEXT("PENDING_ROT"));
	inline const FName StageRotten = FName(TEXT("ROTTEN"));
	inline const FName StageBones = FName(TEXT("BONES"));

	// SPAWN 子标签（Band 列）
	inline const FName SpawnCap = FName(TEXT("CAP"));
	inline const FName SpawnPeriod = FName(TEXT("PERIOD"));
	inline const FName SpawnWindow = FName(TEXT("WINDOW"));
	inline const FName SpawnThreshold = FName(TEXT("THRESHOLD"));
	inline const FName SpawnDuration = FName(TEXT("DURATION"));
	inline const FName SpawnMult = FName(TEXT("MULT"));

	// GATHER 子标签（Band 列）
	inline const FName GatherVigor = FName(TEXT("VIGOR"));
	inline const FName GatherSeconds = FName(TEXT("SECONDS"));
	inline const FName GatherUproot = FName(TEXT("UPROOT"));

	// GATHER 参数行 ID（内容导入批已落表；采集执行段消费）
	inline const FName GatherVigorRow = FName(TEXT("ECO-GATHER-VIGOR"));
	inline const FName GatherSecondsRow = FName(TEXT("ECO-GATHER-SECONDS"));

	// TRAIL 子标签（Band 列）
	inline const FName TrailBase = FName(TEXT("BASE"));
	inline const FName TrailCoefficient = FName(TEXT("COEFFICIENT"));
	inline const FName TrailNight = FName(TEXT("NIGHT"));

	// THERMAL 子标签（Band 列；OPEN-0229 已决，ADR-0028 第 9 条）
	inline const FName ThermalDemand = FName(TEXT("DEMAND"));
	inline const FName ThermalBand = FName(TEXT("BAND"));
	inline const FName ThermalVigorPeriod = FName(TEXT("VIGOR-PERIOD"));
	inline const FName ThermalVigorAmount = FName(TEXT("VIGOR-AMOUNT"));
	inline const FName ThermalSanityPeriod = FName(TEXT("SANITY-PERIOD"));
	inline const FName ThermalSanityAmount = FName(TEXT("SANITY-AMOUNT"));
	inline const FName ThermalHpPeriod = FName(TEXT("HP-PERIOD"));
	inline const FName ThermalHpAmount = FName(TEXT("HP-AMOUNT"));
	inline const FName ThermalMoveRatio = FName(TEXT("MOVE-RATIO"));
	inline const FName ThermalRegenRatio = FName(TEXT("REGEN-RATIO"));
	inline const FName ThermalSaveDC = FName(TEXT("SAVE-DC"));
	inline const FName ThermalSaveCooldown = FName(TEXT("SAVE-COOLDOWN"));
	inline const FName ThermalHypothermiaWindow = FName(TEXT("HYPOTHERMIA-WINDOW"));
	inline const FName ThermalMaxHpDelta = FName(TEXT("MAXHP-DELTA"));

	// 群系需求档行 ID（THERMAL-DEMAND-*；Band = 群系行 ID，Numer = 白天 CW 需求，Upper = 夜间 CW 需求）
	inline const FName DemandTemperateComfort = FName(TEXT("THERMAL-DEMAND-TEMPERATE-COMFORT"));
	inline const FName DemandTemperateCool = FName(TEXT("THERMAL-DEMAND-TEMPERATE-COOL"));
	inline const FName DemandSwamp = FName(TEXT("THERMAL-DEMAND-SWAMP"));
	inline const FName DemandDesert = FName(TEXT("THERMAL-DEMAND-DESERT"));
	inline const FName DemandMountain = FName(TEXT("THERMAL-DEMAND-MOUNTAIN"));
	inline const FName DemandFrostplain = FName(TEXT("THERMAL-DEMAND-FROSTPLAIN"));
	inline const FName DemandFroststorm = FName(TEXT("THERMAL-DEMAND-FROSTSTORM"));

	// 失温四档行 ID（THERMAL-BAND-*；Lower/Upper = 缺口区间，↑ 需/24-equip-item §2.2.2）
	inline const FName BandSlight = FName(TEXT("THERMAL-BAND-0"));
	inline const FName BandMild = FName(TEXT("THERMAL-BAND-1"));
	inline const FName BandSevere = FName(TEXT("THERMAL-BAND-2"));
	inline const FName BandFrostbite = FName(TEXT("THERMAL-BAND-3"));
}

/**
 * FAnjiaoEcoCfgView — DT_EcoCfg 值拷贝视图。Rows 全量；FindRow 缺行返回 nullptr。
 * bReady = 已成型；调用方 checkf 报 OPEN 号 + 捕获态守卫。
 */
struct FAnjiaoEcoCfgView
{
	TMap<FName, FAnjiaoEcoCfgRow> Rows;
	bool bReady = false;

	const FAnjiaoEcoCfgRow* FindRow(FName RowId) const
	{
		return Rows.Find(RowId);
	}

	/** 按 Subject 域取行组（CORPSE-SPAN/SPAWN/THERMAL 等）。 */
	TArray<const FAnjiaoEcoCfgRow*> RowsWithSubject(FName Subject) const
	{
		TArray<const FAnjiaoEcoCfgRow*> Out;
		for (const TPair<FName, FAnjiaoEcoCfgRow>& P : Rows)
		{
			if (P.Value.Subject == Subject)
			{
				Out.Add(&P.Value);
			}
		}
		// 指针数组用 Algo::Sort（C5 教训）。
		Algo::Sort(Out, [](const FAnjiaoEcoCfgRow* A, const FAnjiaoEcoCfgRow* B)
		{
			return A->Id.LexicalLess(B->Id);
		});
		return Out;
	}

	/** 按 Subject + Band 取单行（SPAWN-CAP / THERMAL-BAND 等子标签行）。 */
	const FAnjiaoEcoCfgRow* FindSubjectBand(FName Subject, FName Band) const
	{
		for (const TPair<FName, FAnjiaoEcoCfgRow>& P : Rows)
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
ANJIAOSIM_API void BuildEcoConfigView(const TMap<FName, FAnjiaoEcoCfgRow>& Rows, FAnjiaoEcoCfgView& OutView);