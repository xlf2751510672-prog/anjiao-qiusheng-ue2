// Anjiao · 物品与容器枚举子集（C2 实装 61-enums §2.5 中内容表需要的四条；B5 契约）。
// 纪律（L1 / ADR-S-0011 D-1）：只切成员名；系数、档边界、倍率一律 ↑ 需求层或走 DT_ItemCfg，不重列。
#pragma once

#include "CoreMinimal.h"

/**
 * TYP-SLOT（61 §2.5，[契约已定]）。十三槽（颈槽与护符槽分属两槽，不可互替）。
 * 持久化 Y（作 RUN-EQUIPPED 的键）。禁止第 14 槽、FName/int32 裸下标传槽位、
 * 把"内衬/改造位"当槽位成员（那是实例上的计数）。
 */
UENUM(BlueprintType)
enum class EAnjiaoSlot : uint8
{
	HEAD,
	NECK,
	CLOAK,
	BODY,
	HANDS,
	FEET,
	WAIST,
	RING_L,
	RING_R,
	AMULET,
	MAIN,
	OFF,
	RANGED
};

/**
 * TYP-QUALITY（61 §2.5，[契约已定]）。四档（需求层 v2.1 已改四档，ADR-0029 A1）。
 * 持久化 Y（随 RUN-ITEM-INSTANCE 逐件存）。禁止第五档（"破损"是耐久档 TYP-DURA-BAND，不同轴）。
 * ⚠ UNIQUE 在本枚举＝独特品质档；在 TYP-RARITY＝唯一件，引用必须带枚举名前缀（R7）。
 */
UENUM(BlueprintType)
enum class EAnjiaoQuality : uint8
{
	NORMAL,
	FINE,
	REFINED,
	UNIQUE
};

/**
 * TYP-RARITY（61 §2.5，[契约已定]）。五档，内容表行的固定标签（不随机）。
 * 持久化 N（行标签，由 RowId 查得 ⇒ 存了就是第二事实源）。
 * 禁止写进 RUN-ITEM-INSTANCE、禁止参与数值合成（稀有度只影响投放与获取）、禁止第六档。
 */
UENUM(BlueprintType)
enum class EAnjiaoRarity : uint8
{
	COMMON,
	UNCOMMON,
	RARE,
	VERY_RARE,
	UNIQUE
};

/**
 * TYP-MATERIAL-TIER（61 §2.5，[契约已定]）。五档 M0–M4（生料/加工/精炼/特种/奇物）。
 * 持久化 N（行标签）。只给档不给族名（材质族名权威在需求层 21-building §2.2）。
 */
UENUM(BlueprintType)
enum class EAnjiaoMaterialTier : uint8
{
	M0,
	M1,
	M2,
	M3,
	M4
};

// ============================================================ C6 MOD-ITEM 补六组（61 §2.5，B5 契约）

/**
 * TYP-ITEM-KIND（61 §2.5）。十类 = 四类装备 + 五类消耗 + DT1–DT3 取肉剥皮工具。
 * 持久化 Y（随实例；行标签由 RowId 查得）。禁止为材料/食材/杂物增员（那些以 FName 行 ID 承载）；
 * HAND_TOOL_DT 不与 WEAPON 合并（不计入武器本体 85 条）。⛔OPEN-0230：次数轴不因此增员。
 */
UENUM(BlueprintType)
enum class EAnjiaoItemKind : uint8
{
	ARMOR,
	ARMOR_PART,
	TRINKET,
	WEAPON,
	POTION,
	ELIXIR,
	POISON,
	COATING,
	THROWABLE,
	HAND_TOOL_DT
};

/**
 * TYP-WEAR-CAUSE（61 §2.5）。11+1：前 11 与需求层 24-equip-item §3.2 损耗事件表逐行对应、顺序即行序；
 * 另 TOOL_USE（⛔OPEN-0230：规则与 N 无定义体，缺 TOOL-WEAR-* 行即断言报号，不猜 N）。
 * 纪律：调用方只报原因不报数值（GWT-ITEM-02）；TYPED_HIT 复用 TYP-DAMAGE-TYPE 不建第二套。
 * WATER_EXPOSURE/COLD_EXPOSURE 的环境成立判定归 MOD-ECO/MOD-WRL（本模块不判环境，OPEN-0229）。
 */
UENUM(BlueprintType)
enum class EAnjiaoWearCause : uint8
{
	HIT_DEALT,
	CRIT_DEALT,
	CHOP_HARD,
	HIT_TAKEN,
	CRIT_TAKEN,
	TYPED_HIT,
	BLOCK_SUCCESS,
	FALL,
	WATER_EXPOSURE,
	COLD_EXPOSURE,
	UNMAINTAINED,
	TOOL_USE
};

/**
 * TYP-DURA-BAND（61 §2.5）。五档，纯派生不落盘（GWT-ITEM-03）。
 * 边界走 DT_ItemCfg 的 DURA-BAND-* 行；禁止 UNKNOWN（缺行启动断言）、禁止 BROKEN=删实例
 * （损毁不等于消失：仍占重量仍可维修，只停注入贡献项）。不与设施侧 TYP-DURA-LAYER 共用。
 */
UENUM(BlueprintType)
enum class EAnjiaoDuraBand : uint8
{
	GOOD,
	WORN,
	DAMAGED,
	FAILING,
	BROKEN
};

/**
 * TYP-ENCUMBRANCE-BAND（61 §2.5）。三档，纯派生不落盘。
 * 上限唯一出口 API-CHR-005（GWT-ITEM-01 禁复算）；IMMOBILE 只是移速池千分比 0 的一条贡献项，
 * 不是第二套输入闸门；禁止中间档、禁止体积轨字段（TYP-VOLUME-TRACK 恒 NOT_IMPLEMENTED）。
 */
UENUM(BlueprintType)
enum class EAnjiaoEncumbranceBand : uint8
{
	NORMAL,
	OVERLOADED,
	IMMOBILE
};

/**
 * TYP-MAINT-ACTION（61 §2.5）。保养四动作（需求层 §3.4.2）。
 * 禁止把 REPAIR 塞进来（维修独立公式与 RepairCount）；保养不改耐久上限；
 * 「磨料延长间隔」作用轴已决 = 保养间隔（ADR-0028 第 10 条），不作用于耐久上限。
 */
UENUM(BlueprintType)
enum class EAnjiaoMaintAction : uint8
{
	OIL,
	SHARPEN,
	WAX,
	FUMIGATE
};

/**
 * TYP-CONSUMABLE-KIND（61 §2.5）。四成员 = 生效方式（与 TYP-ITEM-KIND 正交）。
 * POTION 与 ELIXIR 同为 DRINK；禁止加 EAT（进食归 MOD-FOOD）；增益位归 B11 RUN-BUFF-SLOTS。
 */
UENUM(BlueprintType)
enum class EAnjiaoConsumableKind : uint8
{
	DRINK,
	APPLY_WEAPON,
	APPLY_EQUIP,
	THROW
};