// Anjiao · UI 意图分类枚举（C12 实装 73-structs-ui-settings §2.3；MOD-UI 契约）。
// 纪律（L1）：只切成员名，语义一律 ↑ 30-CONTRACT/41 与需求层对应节，不重列、不填 ⛔ 值。
// 本批只切三条意图分类枚举（73 §2.3）；复用既有 TYP-DEATH-CHOICE / TYP-SLOT / TYP-REST-KIND /
// TYP-ABILITY / TYP-DIFFICULTY（只引用不新建）。不建 TYP-UI-PANEL / TYP-SETTING-ITEM（⛔OPEN-0249/0253）。
// 先攻零枚举（⛔OPEN-0235 ✅）。全库禁设 UNKNOWN 档。
#pragma once

#include "CoreMinimal.h"

/**
 * TYP-UI-DUNGEON-KIND（73 §2.3，[契约已定]）。地牢面板三类按钮意图，恰 3 成员、无 UNKNOWN。
 * 转调 API-DUN-008/001/003（30-CONTRACT/38）。保险种类/层序是 MOD-DUN 规则轴，不入本枚举。
 */
UENUM(BlueprintType)
enum class EAnjiaoUiDungeonKind : uint8
{
	QUOTE,
	ENTER,
	EXTRACT
};

/**
 * TYP-UI-SAVE-KIND（73 §2.3，[契约已定]）。存档菜单两类意图，恰 2 成员。
 * 转调 API-SAV-003/004。AUTO 不入本枚举（自动存档由 MOD-SAV 触发点驱动，不经 UI 意图）；
 * TYP-SAVE-TRIGGER 是存档触发种类，轴不同，不混入（R7）。
 */
UENUM(BlueprintType)
enum class EAnjiaoUiSaveKind : uint8
{
	SAVE_MANUAL,
	LOAD_SLOT
};

/**
 * TYP-UI-CREATE-KIND（73 §2.3，[契约已定]，B15）。创建界面两类意图，恰 2 成员。
 * 转调 AnjiaoGame → SEQ-CHAR-CREATE（50-SEQ/52）。REROLL/RANDOM 不入本枚举（创建期零随机，I-C2）；
 * 种族不切成员（仅人类纯白板、零字段，I-C6）。
 */
UENUM(BlueprintType)
enum class EAnjiaoUiCreateKind : uint8
{
	NEW_GAME,
	SUBMIT_CREATE
};
