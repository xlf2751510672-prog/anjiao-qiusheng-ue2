// Anjiao · DT_DunCfg 启动期只读视图（C11；同 C10 AnjiaoMgcCfgView 手法）。
// 普通 C++ 结构（非 USTRUCT）：不进 GC/存档；唯一 writer = 启动期加载（生产）或测试夹具注入口。
// 生产路径经共享受检加载器 → BuildDunConfigView 成型；INS-* 已决行启动断言（OPEN-0203 ✅），
// GEN-*/ROOM-*/EXIT-*/PRESS-* 缺行触发式断言报 OPEN-0008（GWT-DUN-01，禁回退默认值）。
// 行 ID 常量集 [技术值]（命名约定，非规则数值）；保险定价已决写实、生成规模行值 ⛔OPEN-0008。
#pragma once

#include "CoreMinimal.h"
#include "Algo/Sort.h"
#include "Data/AnjiaoDunCfgRow.h"

/** DUN-* 行 ID 常量（结构锚点；改名即断链）。行组域标签见 Subject 列。 */
namespace AnjiaoDunCfgIds
{
	// 行组域标签（Subject 列取值）。
	inline const FName SubjectInsLife = FName(TEXT("INS-LIFE"));
	inline const FName SubjectInsEquip = FName(TEXT("INS-EQUIP"));
	inline const FName SubjectGen = FName(TEXT("GEN"));
	inline const FName SubjectRoom = FName(TEXT("ROOM"));
	inline const FName SubjectExit = FName(TEXT("EXIT"));
	inline const FName SubjectPress = FName(TEXT("PRESS"));

	// INS-LIFE-* 子标签（Band 列；OPEN-0203 ✅ 已决）。
	inline const FName InsLifeFixed = FName(TEXT("FIXED"));         // 常态固定 200
	inline const FName InsLifeSurcharge = FName(TEXT("SURCHARGE")); // 涨价固定 300
	inline const FName InsLifeRatio = FName(TEXT("RATIO"));         // 生命险比例 13%=130
	inline const FName InsLifeWindow = FName(TEXT("WINDOW"));       // 涨价窗口 2 游戏日

	// INS-EQUIP-* 子标签（Band 列；OPEN-0203 ✅ 已决）。
	inline const FName InsEquipRatio1 = FName(TEXT("RATIO-1"));     // 1 件 8%=80
	inline const FName InsEquipRatio2 = FName(TEXT("RATIO-2"));     // 2 件 15%=150
	inline const FName InsEquipCountCap = FName(TEXT("COUNT-CAP")); // 件数上限 2

	// DEATH-* 子标签（Band 列；简单模式原地继续惩罚，↑ 需/11-world §6.2.3 已决 20% + 递增 10%）。
	inline const FName SubjectDeath = FName(TEXT("DEATH"));
	inline const FName DeathPenaltyBase = FName(TEXT("PENALTY-BASE")); // 基础惩罚 20%=200
	inline const FName DeathPenaltyStep = FName(TEXT("PENALTY-STEP")); // 递增步长 10%=100

	// INS-* 行 ID（DUN-INS-<域>-<子标签>）。
	inline const FName RowLifeFixed = FName(TEXT("DUN-INS-LIFE-FIXED"));
	inline const FName RowLifeSurcharge = FName(TEXT("DUN-INS-LIFE-SURCHARGE"));
	inline const FName RowLifeRatio = FName(TEXT("DUN-INS-LIFE-RATIO"));
	inline const FName RowLifeWindow = FName(TEXT("DUN-INS-LIFE-WINDOW"));
	inline const FName RowEquipRatio1 = FName(TEXT("DUN-INS-EQUIP-RATIO-1"));
	inline const FName RowEquipRatio2 = FName(TEXT("DUN-INS-EQUIP-RATIO-2"));
	inline const FName RowEquipCountCap = FName(TEXT("DUN-INS-EQUIP-COUNT-CAP"));
	inline const FName RowDeathPenaltyBase = FName(TEXT("DUN-DEATH-PENALTY-BASE"));
	inline const FName RowDeathPenaltyStep = FName(TEXT("DUN-DEATH-PENALTY-STEP"));

	// GEN-*/ROOM-*/EXIT-*/PRESS-* 行 ID（生成规模 ⛔OPEN-0008；结构锚点）。
	inline const FName RowGenRooms = FName(TEXT("DUN-GEN-ROOMS"));       // 每层房间数区间（Lower/Upper）
	inline const FName RowRoomPool = FName(TEXT("DUN-ROOM-POOL"));       // 房间模板池（RefRowIds）
	inline const FName RowExitEntry = FName(TEXT("DUN-EXIT-ENTRY"));     // 入口原路撤离点
	inline const FName RowExitDeep = FName(TEXT("DUN-EXIT-DEEP"));       // 深层单向撤离点
	inline const FName RowPressBudget = FName(TEXT("DUN-PRESS-BUDGET")); // 一次远征游戏日预算

	// 撤离/死亡/交易原因行 ID（ReasonRowId；行 ID 承载不建枚举）。
	inline const FName DunReasonAlreadyActive = FName(TEXT("DUN-REASON-ALREADY-ACTIVE"));
	inline const FName DunReasonInsufficientGold = FName(TEXT("DUN-REASON-INSUFFICIENT-GOLD"));
	inline const FName DunReasonTooManyInsured = FName(TEXT("DUN-REASON-TOO-MANY-INSURED"));
	inline const FName DunReasonNoOpenExit = FName(TEXT("DUN-REASON-NO-OPEN-EXIT"));
	inline const FName DunReasonInCombat = FName(TEXT("DUN-REASON-IN-COMBAT"));
	inline const FName DunReasonNotActive = FName(TEXT("DUN-REASON-NOT-ACTIVE"));

	// 层首通 XP 来源行 ID（API-CLS-002 GrantXpOnce；DT_ClassCfg.XP-SRC-*，⛔OPEN-0019）。
	inline const FName XpSrcLayerFirst = FName(TEXT("CLS-XP-SRC-DUNGEON-LAYER-FIRST"));

	// 撤离点/房间结构标签（RoomKind/ExitKind 枚举短名承载；不建层序枚举）。
	inline const FName ExitKindEntry = FName(TEXT("ENTRY_RETURN"));
	inline const FName ExitKindDeep = FName(TEXT("DEEP_ONEWAY"));
}

/**
 * FAnjiaoDunCfgView — DT_DunCfg 值拷贝视图。Rows 全量；FindRow 缺行返回 nullptr。
 * bReady = 已成型；调用方 checkf 报 OPEN 号 + 捕获态守卫。
 */
struct FAnjiaoDunCfgView
{
	TMap<FName, FAnjiaoDunCfgRow> Rows;
	bool bReady = false;

	const FAnjiaoDunCfgRow* FindRow(FName RowId) const
	{
		return Rows.Find(RowId);
	}

	/** 按 Subject 域取行组（INS-LIFE/INS-EQUIP/GEN/ROOM/EXIT/PRESS）。 */
	TArray<const FAnjiaoDunCfgRow*> RowsWithSubject(FName Subject) const
	{
		TArray<const FAnjiaoDunCfgRow*> Out;
		for (const TPair<FName, FAnjiaoDunCfgRow>& P : Rows)
		{
			if (P.Value.Subject == Subject)
			{
				Out.Add(&P.Value);
			}
		}
		Algo::Sort(Out, [](const FAnjiaoDunCfgRow* A, const FAnjiaoDunCfgRow* B)
		{
			return A->Id.LexicalLess(B->Id);
		});
		return Out;
	}

	/** 按 Subject + Band 取单行（INS-LIFE-FIXED 等）。 */
	const FAnjiaoDunCfgRow* FindSubjectBand(FName Subject, FName Band) const
	{
		for (const TPair<FName, FAnjiaoDunCfgRow>& P : Rows)
		{
			if (P.Value.Subject == Subject && P.Value.Band == Band)
			{
				return &P.Value;
			}
		}
		return nullptr;
	}
};

/** 行组成型（生产加载与测试注入共用）：值拷贝 + INS-* 启动断言。跨模块测试调用须导出（C7 教训）。 */
ANJIAOSIM_API void BuildDunConfigView(const TMap<FName, FAnjiaoDunCfgRow>& Rows, FAnjiaoDunCfgView& OutView);