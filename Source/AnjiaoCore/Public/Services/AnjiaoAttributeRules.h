// Anjiao · MOD-CHR 属性纯函数集（C4；API-CHR-002 / API-CHR-012）。
// 落点说明（同 AnjiaoTimeRules / 21-world §4 修正注）：模块卡 22 §4 原写「AnjiaoCore 头、AnjiaoSim 实现」。
// ANJIAOCORE_API 导出的自由函数必须在导出模块内实现——跨模块定义触发 MSVC C4273 dll 链接不一致；
// 本函数集无状态、零 Sim 依赖，故声明与实现同落 AnjiaoCore。契约签名零改动，落点调整记第四十七批回执。
// 纪律：数值/公式一律 ↑ INT-ATTR-MOD / INT-RING-TIER，不重抄阈值、不填 ⛔ 值；零随机、零副作用。
#pragma once

#include "CoreMinimal.h"
#include "State/AnjiaoCharacterState.h"

namespace AnjiaoAttributeRules
{
	/**
	 * API-CHR-002：属性调整值 = floor((Score − 10) / 2)（↑ INT-ATTR-MOD）。
	 * 不设硬顶：Score>30 照常计算（mod/作弊推到 30 以上不拦截）；Score<1 为域下越界 → 断言。
	 * 显式 floor（引擎 FMath::DivideAndRoundDown 对负数向零截断，会算错 Score=1 → −4.5 须 −5）。
	 */
	ANJIAOCORE_API int32 AbilityModifierOf(int32 Score);

	/**
	 * API-CHR-012：偏高/偏低阶环位划分（↑ INT-RING-TIER，OPEN-0025 ✅ 奇数归偏高）。
	 * 偏高 = ⌊N/2⌋+1 … N（共 ⌈N/2⌉ 档）；偏低 = 1 … ⌊N/2⌋。N∈[1,6]，越界断言。
	 * N=1 时偏低为空（LowTo=0 < LowFrom=1），偏高=1…1。
	 */
	ANJIAOCORE_API FAnjiaoRingTierSplit GetRingTierSplit(int32 MaxSlotLevel);

	// ---- C12 创建链与 HP 现算（SEQ-CHAR-CREATE / API-CHT-005 上限解析；↑ 需/12-character 3.1.2d / 需/15-class 5.1） ----

	/**
	 * 点购单项累计消耗（↑ 需/12-character 3.1.2d 第 1 步消耗表 [已定]）。
	 * Score∈[8,17]；8→0 … 13→5、14→7、15→9、16→11、17→14。越界返回 −1（调用方拒绝，不静默钳值）。
	 * 本函数是消耗表唯一落点（创建链校验与 UI 余额预览共用，禁第二处抄表）。
	 */
	ANJIAOCORE_API int32 PointBuyCostOf(int32 Score);

	/**
	 * 点购整组校验（↑ 需/12-character 3.1.2d / 3.1.3 [已定]：27 点预算、六项初始 8、单项上限 17）。
	 * 六项恰满、各项 ∈[8,17]、累计消耗 ≤ 预算 ⇒ true；否则 false（调用方拒绝 + 零写入，GWT-CREATE-03）。
	 * 预算/初始/上限经参数传入（创建链从配置行读，本函数不裸写阈值）。
	 */
	ANJIAOCORE_API bool ValidatePointBuy(const TMap<EAnjiaoAbility, int32>& Scores,
		int32 Budget, int32 MinScore, int32 MaxScore);

	/**
	 * 等级 HP 上限现算（↑ 需/15-class 5.1「每级 HP 固定值」[已定]，派生不落盘 GWT-SAV-07）。
	 * 1 级 = 2×固定值 + 体质调整值 + 力量调整值；2 级起每级增量 = 固定值 + 体质调整值 + 力量加成，
	 * 力量加成 = max(0, floor(力量调整值/2))（2 级起改用半值）。固定值经 API-CLS-003 查表传入。
	 * Level≥1；体质/力量调整值经 API-CHR-002 传入。本函数是 HP 上限式唯一落点（MaxHp 解析器消费）。
	 */
	ANJIAOCORE_API int32 MaxHpOf(int32 Level, int32 HpFixedPerLevel, int32 ConModifier, int32 StrModifier);
}