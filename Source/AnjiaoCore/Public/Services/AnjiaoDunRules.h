// Anjiao · MOD-DUN 纯函数集（C11；API-DUN-002/005/008 求值体，免构造 World 单测，GWT-DUN-05）。
// C4273 导出约束 ⇒ 声明 + 实现同落 AnjiaoCore（同 AnjiaoEcoRules/AnjiaoMagicRules 手法）。
// 保险定价已决写实（OPEN-0203 ✅，ADR-S-0020 D-4）：固定 200/300 + 比例 13%/8%/15% 按实际带出基准价值。
// 数值一律入参（查 INS-* 行由调用方做）；本文件零裸需求层系数（GWT-DUN-05 金币经 API-CHR-015）。
// 四路压力只组合不造数值（ADR-S-0020 D-2）：单路读数由调用方经各权威 API 传入。
#pragma once

#include "CoreMinimal.h"

namespace AnjiaoDunRules
{
	/**
	 * API-DUN-008 求值体：保险固定部分（常态/涨价）。纯函数、幂等。
	 * NormalFixed = 常态固定（200，INS-LIFE-FIXED 行）；SurchargeFixed = 涨价固定（300，INS-LIFE-SURCHARGE 行）。
	 * bSurchargeActive = 是否涨价窗口内（调用方判 now < DeathSurchargeDeadlineSimSeconds）。
	 */
	ANJIAOCORE_API double FixedPremiumOf(double NormalFixed, double SurchargeFixed, bool bSurchargeActive);

	/**
	 * API-DUN-005 求值体：保险比例部分（四舍五入到整数金币，↑ 需/26-dungeon §6.1 round）。
	 * CarriedBaseValue = 实际带出基准价值（收益基数；死亡未带出=0）；RatioPermille = 比例千分比（13%=130/8%=80/15%=150）。
	 * round(基数 × 比例)；基数 ≤0 ⇒ 0（死亡未带出比例部分=0，固定不退）。
	 */
	ANJIAOCORE_API double RatioPremiumOf(double CarriedBaseValue, int32 RatioPermille);

	/**
	 * API-DUN-005 求值体：装备险比例千分比按件数选档（1 件 8%=80 / 2 件 15%=150，INS-EQUIP-* 行）。
	 * InsuredCount = 参保件数（0/1/2）；Ratio1 = 1 件档；Ratio2 = 2 件档。0 件 ⇒ 0（无装备险）。
	 * 件数 >2 由调用方断言（入场登记上限 2，本函数守卫钳到 2 件档）。
	 */
	ANJIAOCORE_API int32 EquipRatioPermilleOf(int32 InsuredCount, int32 Ratio1, int32 Ratio2);

	/**
	 * API-DUN-002 求值体：可否撤离（派生）。纯函数。
	 * bActive = 远征中；bHasOpenExit = 存在开放撤离点；bInCombat = 战斗态（API-INP-005 读数）。
	 * 可撤离 = bActive ∧ bHasOpenExit ∧ ¬bInCombat（战斗中不可撤离，同 INT-SAVE 硬规则①精神）。
	 */
	ANJIAOCORE_API bool CanExtractOf(bool bActive, bool bHasOpenExit, bool bInCombat);

	/**
	 * API-DUN-004 求值体：简单模式原地继续金币惩罚千分比（每次死亡递增 10%，↑ 需/11-world §6.2.3）。
	 * BasePermille = 基础惩罚（20%=200）；StepPermille = 递增步长（10%=100）；DeathCount = 已死亡次数（事实计数）。
	 * 惩罚千分比 = Base + Step × DeathCount（首次死亡 DeathCount=0 ⇒ 20%；递增计数落 RUN-DUN-INSURANCE）。
	 * 上限钳 1000（扣满 100%；不超扣，API-CHR-015 钳≥0）。
	 */
	ANJIAOCORE_API int32 DeathPenaltyPermilleOf(int32 BasePermille, int32 StepPermille, int32 DeathCount);
}