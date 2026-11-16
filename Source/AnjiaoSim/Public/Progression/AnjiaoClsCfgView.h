// Anjiao · DT_ClassCfg 启动期只读视图（C8；同 C5 AnjiaoCombatCfgView / C6 AnjiaoItemCfgView 手法）。
// 普通 C++ 结构（非 USTRUCT）：不进 GC/存档；唯一 writer = 启动期加载（生产）或测试夹具注入口。
// 生产路径经共享受检加载器（AnjiaoCheckedTableLoad.h）→ BuildConfigView 成型；缺行启动断言报 OPEN 号。
// 行 ID 常量集 [技术值]（命名约定，非规则数值）：行值仍 ⛔OPEN-0008/OPEN-0019 由内容批次落表。
#pragma once

#include "CoreMinimal.h"
#include "Algo/Sort.h"
#include "Data/AnjiaoClsCfgRow.h"

/** CLS-* 行 ID 常量（结构锚点；改名即断链，启动断言与接缝都读它）。 */
namespace AnjiaoClsCfgIds
{
	// CLASS-* / CLASS-CAP-*（十二职业；首发只战士行被引用，其余归内容批）
	inline const FName ClassFighter = FName(TEXT("CLS-CLASS-FIGHTER"));
	inline const FName ClassCapFighter = FName(TEXT("CLS-CLASS-CAP-FIGHTER"));

	// XP-*（1→12 级累计阈值曲线；CLS-XP-01 阈值 0）
	inline const FName XpLevelPrefix = FName(TEXT("CLS-XP-"));

	// XP-SRC-*（七来源；击杀可重复，四条一次性；阵营任务冻结零行）
	inline const FName XpSrcKill = FName(TEXT("CLS-XP-SRC-KILL"));
	inline const FName XpSrcGather = FName(TEXT("CLS-XP-SRC-GATHER"));
	inline const FName XpSrcCraftFirst = FName(TEXT("CLS-XP-SRC-CRAFT-FIRST"));
	inline const FName XpSrcBuildFirst = FName(TEXT("CLS-XP-SRC-BUILD-FIRST"));
	inline const FName XpSrcDungeonRoomFirst = FName(TEXT("CLS-XP-SRC-DUNGEON-ROOM-FIRST"));
	inline const FName XpSrcDungeonLayerFirst = FName(TEXT("CLS-XP-SRC-DUNGEON-LAYER-FIRST"));
	inline const FName XpSrcBiomeFirst = FName(TEXT("CLS-XP-SRC-BIOME-FIRST"));

	// FEATURE-*（战士 1–12 级能力；先攻零行 ⛔OPEN-0235）
	inline const FName FeatureSecondWind = FName(TEXT("CLS-FEATURE-SECOND-WIND"));       // Lv1 回气
	inline const FName FeatureActionSurge = FName(TEXT("CLS-FEATURE-ACTION-SURGE"));     // Lv2 动作如潮
	inline const FName FeatureExtraAttack = FName(TEXT("CLS-FEATURE-EXTRA-ATTACK"));     // Lv5 额外攻击 −30%
	inline const FName FeatureCombatIntuition = FName(TEXT("CLS-FEATURE-COMBAT-INTUITION")); // Lv7 被偷袭 AC+2
	inline const FName FeatureIndomitable = FName(TEXT("CLS-FEATURE-INDOMITABLE"));      // Lv9 不屈
	inline const FName FeatureExtraAttackImproved = FName(TEXT("CLS-FEATURE-EXTRA-ATTACK-IMPROVED")); // Lv11 −50% 替换

	// STYLE-*（Lv1 三选一）
	inline const FName StyleDefense = FName(TEXT("CLS-STYLE-DEFENSE"));
	inline const FName StyleAttack = FName(TEXT("CLS-STYLE-ATTACK"));
	inline const FName StyleDualWield = FName(TEXT("CLS-STYLE-DUAL-WIELD"));

	// SUBCLASS-*（Lv3 三选一；首发勇士，另两个占位）
	inline const FName SubclassChampion = FName(TEXT("CLS-SUBCLASS-CHAMPION"));

	// MASTERY-*（武器专精档位；INT-WEAPON-DICE 八档，效果侧 ✅OPEN-0236）
	inline const FName MasteryPrefix = FName(TEXT("CLS-MASTERY-"));

	// PROF-*（技能熟练行清单；技能清单本体需求层未给整表 ⇒ 只留行 ID 形状）
	inline const FName ProfPrefix = FName(TEXT("CLS-PROF-"));
}

/**
 * FAnjiaoClsCfgView — DT_ClassCfg 值拷贝视图。Rows 全量；派生索引按行组前缀分桶（现算只读）。
 * bReady = 已成型；FindRow 缺行返回 nullptr（调用方 checkf 报 OPEN 号 + 捕获态守卫）。
 */
struct FAnjiaoClsCfgView
{
	TMap<FName, FAnjiaoClsCfgRow> Rows;
	bool bReady = false;

	const FAnjiaoClsCfgRow* FindRow(FName RowId) const
	{
		return Rows.Find(RowId);
	}

	/** 按前缀取行组（XP-* / FEATURE-* / STYLE-* / SUBCLASS-* / PROF-* / MASTERY-*）。 */
	TArray<const FAnjiaoClsCfgRow*> RowsWithPrefix(const FString& Prefix) const
	{
		TArray<const FAnjiaoClsCfgRow*> Out;
		for (const TPair<FName, FAnjiaoClsCfgRow>& P : Rows)
		{
			if (P.Key.ToString().StartsWith(Prefix))
			{
				Out.Add(&P.Value);
			}
		}
		// 行 ID 字典序确定（可重放；同 C5 明细序纪律）。
		// 指针数组用 Algo::Sort（TArray::Sort 的 TDereferenceWrapper 会解引用指针元素，C5 教训）。
		Algo::Sort(Out, [](const FAnjiaoClsCfgRow* A, const FAnjiaoClsCfgRow* B)
		{
			return A->Id.LexicalLess(B->Id);
		});
		return Out;
	}

	/** XP 阈值行（CLS-XP-<级>，两位补零）；缺行返回 nullptr。 */
	const FAnjiaoClsCfgRow* XpRowForLevel(int32 Level) const
	{
		const FString Id = FString::Printf(TEXT("CLS-XP-%02d"), Level);
		return Rows.Find(FName(*Id));
	}
};

/** 行组成型（生产加载与测试注入共用）：值拷贝 + 启动断言（缺被引用行报 OPEN 号）。
 *  跨模块测试调用须导出（C7 教训：命名空间自由函数加模块导出宏）。 */
ANJIAOSIM_API void BuildClsConfigView(const TMap<FName, FAnjiaoClsCfgRow>& Rows, FAnjiaoClsCfgView& OutView);