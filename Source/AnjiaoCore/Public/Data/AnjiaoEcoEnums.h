// Anjiao · 生态枚举子集（C10 实装 61-enums §2.9；B9 契约）。
// 纪律（L1）：只切成员名，语义/阈值/数值一律 ↑ INT-SPOILAGE-MODEL ① 层，不重列、不填 ⛔ 值。
// 本批只切一条新枚举 TYP-CARCASS-STAGE；其余三项需求层未立项 ⇒ 只留接缝、不建成员（L3/L4）：
//   TYP-HOSTILITY 零成员（⛔INT-HOSTILITY [待立项]，Hostility 以 FName 占位）；
//   采集六路径不冻结枚举（⛔INT-GATHER-METHOD [待立项]，GatherPath 以 FName 占位）；
//   失温后果不建枚举（TYP-CW-BAND/TYP-WETNESS 不建；档位判定是读 THERMAL-* 行的纯函数）。
// 基地卫生已取消（⛔OPEN-0234 用户裁定）：零每游戏夜相位档、零卫生订阅。
#pragma once

#include "CoreMinimal.h"

/**
 * TYP-CARCASS-STAGE（61 §2.9，[契约已定]）。四阶段：新鲜／待腐／腐坏／白骨。
 * 持久化 N——阶段 = f(now, Deadline, span) 纯派生（ADR-S-0015 D-1/D-2），落盘即第二事实源。
 * 阶段与阈值行的对应只写在 DT_EcoCfg 的 CORPSE-STAGE-* 行（值 ⛔OPEN-0008）。
 * 禁止：① 与 TYP-FOOD-LAYER 共用枚举（两套东西，R7）；② 把「肉类转污物」实现为第五阶段
 * （那是 GATHER 处理时的读判定）；③ 把 BONES 实现为删除实例（白骨仍持久，取空判定需骨架仍在）；
 * ④ 加 UNKNOWN（缺行是配置未就绪 ⇒ 断言）。
 */
UENUM(BlueprintType)
enum class EAnjiaoCarcassStage : uint8
{
	FRESH,
	PENDING_ROT,
	ROTTEN,
	BONES
};