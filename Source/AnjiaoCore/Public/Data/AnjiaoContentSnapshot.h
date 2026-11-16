// Anjiao · RUN-CONTENT-SNAPSHOT 启动期只读内容快照（C2 实装 63-table-mapping §2.9；ADR-S-0012 D-2/D-3）。
// 普通 C++ 结构（非 USTRUCT）：不进 GC 对象图、不进存档（静态内容零存档列 ⇒ 改值永不迁 schema_version）。
// 值拷贝 TMap<FName, Row>，键 = 行 ID；写入后不可变（唯一 writer = 数据管线，SEQ-BOOT 内一步）。
// 与 RUN-ASSET-LEDGER（64 §2，[设计中]）是两个不同快照：不得互相内嵌（63 §2.9）。
#pragma once

#include "CoreMinimal.h"
#include "Data/AnjiaoContentRows.h"

/**
 * FAnjiaoContentSnapshot — 七表各一格 + MissingRows（63 §2.9，[契约已定]）。
 * MissingRows：被 API-* 请求但表里没有的行 ID（断言与报号用，诊断量、非玩法状态）；
 * 由快照自身记录（FindRow 未命中时 AddUnique），启动期跨表引用检查也写入。
 */
struct FAnjiaoContentSnapshot
{
	TMap<FName, FAnjiaoItemRow> Items;
	TMap<FName, FAnjiaoRecipeRow> Recipes;
	TMap<FName, FAnjiaoFacilityRow> Facilities;
	TMap<FName, FAnjiaoCreatureRow> Creatures;
	TMap<FName, FAnjiaoSpellRow> Spells;
	TMap<FName, FAnjiaoFoodRow> Food;
	TMap<FName, FAnjiaoEquipmentRow> Equipment;

	/** 请求未命中的行 ID 集（mutable：const 访问器记录诊断，不改变任何内容值）。 */
	mutable TArray<FName> MissingRows;
};