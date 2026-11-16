// Anjiao · MOD-DUN 枚举（C11；61 §2.13 保留面，照 30-CONTRACT/38 / 60-DATA-MODEL/72 §2.5）。
// TYP-DUN-ROOM-KIND / TYP-DUN-EXIT-KIND 已由 C7 切于 AnjiaoSaveSectionDungeon.h（落盘提前切符号），本头不重复。
// 层序 = int32 1–3 不建枚举（ADR-S-0020 D-7）；TYP-INSURANCE-KIND / TYP-UNIQUE-ID 不建（规则/行 ID 承载）。
// 先攻零枚举（⛔OPEN-0235 ✅）。持久化 N（死亡选择是调用参数，不进 RUN-*）。
#pragma once

#include "CoreMinimal.h"
#include "AnjiaoDunEnums.generated.h"

/**
 * TYP-DEATH-CHOICE（61 §2.13，[契约已定]）。简单模式死亡三选一（↑ 需/11-world §6.2.3）。
 * LOAD_RECENT 读最近自动档（API-SAV-004）/ CONTINUE_IN_PLACE 原地继续（HP 回满 + 扣递增金币 + 随机丢 1 件）/
 * RETURN_MENU 回主菜单（存档点一致）。硬核忽略 Choice（走生命险复活或终结链，ADR-S-0020 D-3）。
 */
UENUM(BlueprintType)
enum class EAnjiaoDeathChoice : uint8
{
	LOAD_RECENT,
	CONTINUE_IN_PLACE,
	RETURN_MENU
};