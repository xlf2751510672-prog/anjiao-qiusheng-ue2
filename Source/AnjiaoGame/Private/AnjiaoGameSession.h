// Anjiao · AnjiaoGameSession — 游戏会话编排（C12；SEQ-CHAR-CREATE 步序 + 意图路由 + Pawn 生成单入口）。
// 装配侧（AnjiaoGame，B-4 零业务规则）：只做步序编排与 Pawn 生成，各面经既有写入口（I-C1）。
// 创建链 C1~C8（50-SEQ/52）：点购校验 → 职业/熟练/风格 → 起始装备/金币 → 初始面 → 难度落 header → Pawn 生成 → 链尾写盘。
// Pawn 生成权威唯一（ADR-S-0022 D-2 / I-C7）：SpawnActor 只在本编排器 SpawnCharacterPawn 一处（读档 L7 同入口）。
// 意图路由：订阅 EVT-UI-001~008，转调既有写入口/权威时序（006→创建链、007→休息入口、008→加点）。
// 纪律：创建链零字段零随机零 HP 直写（I-C1/C2/C3）；链内零 Flush（I-C8）；派生量零入档（I-C4）。
#pragma once

#include "CoreMinimal.h"
#include "State/AnjiaoUiState.h"

class UWorld;
class UGameInstance;
class AAnjiaoCharacterPawn;
class UAnjiaoUiService;
class UAnjiaoSettingsService;

namespace AnjiaoGameSession
{
	/**
	 * 装配会话（装配根 AssembleWorld 末尾调用）：注入上游、订阅意图、挂 HUD/菜单控件。
	 * 不自动生成角色（新档经 EVT-UI-006 创建链；读档经 EVT-UI-004 → LoadSlot → 同入口重建）。
	 */
	void AssembleSession(UWorld* World);

	/** 解绑会话（装配根 DisassembleWorld 调用）：撤意图订阅、清控件。 */
	void DisassembleSession();

	/**
	 * 角色 Pawn 生成单入口（SEQ-CHAR-CREATE C8 / SEQ-LOAD L7 共用，GWT-CREATE-05）。
	 * 挂组件 + 登记压力/物品/战斗 + 注入接缝；返回生成的 Pawn（失败 nullptr）。
	 * bFromSave=true 时不写初始面（读档回填经桥）；false 时创建链已写面，此处只登记与接线。
	 */
	AAnjiaoCharacterPawn* SpawnCharacterPawn(UWorld* World, bool bFromSave);

	/**
	 * 创建链 C1~C8（EVT-UI-006 SUBMIT_CREATE 触发；50-SEQ/52）。
	 * 点购校验 → 职业/熟练/风格 → 起始装备/金币 → 初始面注入 → 难度落 header → Pawn 生成 → 链尾写盘请求。
	 * 返回 true=创建成功；校验失败零写入（GWT-CREATE-03）。
	 */
	bool RunCreateChain(UWorld* World, const FAnjiaoUiCreateIntent& Intent);

	/** 当前主角色 Pawn（无则 nullptr；单玩家首版一 World 一角色）。 */
	AAnjiaoCharacterPawn* GetPrimaryPawn(UWorld* World);

	/** 长休目标时刻（次日拂晓边界，经日历相位行换算；装配根注入角色组件接缝）。 */
	int64 ComputeLongRestTarget(UWorld* World, int64 NowSimSeconds);

	/** 长休设施条件（载体存在性，按 PRS-MULT-REST-LONG-HP-* 档行匹配；装配根注入角色组件接缝）。 */
	bool HasRestFacility(UWorld* World);

	/** 最优长休载体行 ID（HP 档最高；无载体返回 NAME_None；内容导入批，装配根注入角色组件接缝）。 */
	FName GetLongRestCarrier(UWorld* World);
}
