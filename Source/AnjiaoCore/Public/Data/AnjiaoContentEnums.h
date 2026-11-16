// Anjiao · 内容表派生枚举子集（C2 实装 61-enums §2.6 十条；B6 契约 + 第二十八批 TYP-OBTAIN）。
// 纪律（L1）：成员名只切符号，语义与数值一律 ↑ 需求层原节；持久化一律 N（行标签，由 RowId 查得）。
// ⛔ TYP-HOSTILITY 不建枚举（零成员接缝）：INT-HOSTILITY 需求层 [待立项]，取值域待重列；
//    63 §2.4 的 hostility 字段以 FName 行 ID 占位，立项后照需求层新建成员、字段类型随之改。
#pragma once

#include "CoreMinimal.h"

/** TYP-ITEM-CATEGORY（8）。总表检索档；与 B5 TYP-ITEM-KIND（装备/消耗品十类）两轴不同名不同用（R7）。 */
UENUM(BlueprintType)
enum class EAnjiaoItemCategory : uint8
{
	RAW_MATERIAL,
	SEMI_FINISHED,
	TOOL,
	WEAPON,
	ARMOR,
	ATTACHMENT,
	FOOD,
	OTHER
};

/** TYP-FACILITY-CATEGORY（6）。六类完备；示例项（陷阱/箭塔、农场/矿井）不是成员。 */
UENUM(BlueprintType)
enum class EAnjiaoFacilityCategory : uint8
{
	STRUCTURE,
	WORKBENCH,
	STORAGE,
	DEFENSE,
	PRODUCTION,
	LIVING
};

/** TYP-FACILITY-TIER（6）。科技档；与 TYP-DURA-LAYER（L2/L3）、TYP-CRAFT-TIER（工艺档）两轴不得互填。 */
UENUM(BlueprintType)
enum class EAnjiaoFacilityTier : uint8
{
	T0,
	T1,
	T2,
	T3,
	T4,
	T5
};

/** TYP-CRAFT-TIER（4）。工艺档（TAB-FOOD.tier）；只作分类与过滤标签，不参与乘法（ADR-S-0014 备选 D）。 */
UENUM(BlueprintType)
enum class EAnjiaoCraftTier : uint8
{
	RAW,
	SIMPLE,
	COMPLEX,
	PRESERVED
};

/** TYP-DRIVE（5）。全库 drive 列的唯一取值域（需求层明令禁止各表自造）；加第六类须先回需求层。 */
UENUM(BlueprintType)
enum class EAnjiaoDrive : uint8
{
	MANPOWER,
	FUEL,
	CONSUMABLE,
	SELF_RUN,
	SPELL_SLOT
};

/** TYP-BODY-SIZE（5）。五档基准数值 ↑ INT-BODY-SIZE，本层不重列、不实现乘法。 */
UENUM(BlueprintType)
enum class EAnjiaoBodySize : uint8
{
	TINY,
	SMALL,
	MEDIUM,
	LARGE,
	HUGE
};

/**
 * TYP-DURA-LAYER（2）。设施损耗两层：L2 耗材税 / L3 状态衰减。
 * 不建 L1 成员（结构耐久已由需求层 ADR-0006 取消 ⇒ 建了就是给永不填的值留路径）。
 * 不与装备侧 TYP-DURA-BAND（五档派生）混用（ADR-S-0011 D-3）。
 */
UENUM(BlueprintType)
enum class EAnjiaoDuraLayer : uint8
{
	L2_CONSUMABLE,
	L3_DECAY
};

/** TYP-SPELL-RESOLUTION（2）。二值即列名 save or attack；禁止在枚举里携带 DC 数值（DC 是纯函数）。 */
UENUM(BlueprintType)
enum class EAnjiaoSpellResolution : uint8
{
	SAVE,
	ATTACK
};

/** TYP-IP-STATUS（3）。内容表标签，不替代任何法务结论；不建 UNKNOWN（缺值即 SEQ-BOOT 断言）。 */
UENUM(BlueprintType)
enum class EAnjiaoIpStatus : uint8
{
	SRD,
	NEEDS_RENAME,
	RENAMED
};

/** TYP-OBTAIN（2，第二十八批因需求层 v2.1 补列 obtain 而切）。只答"这一件从哪来"，不答"能不能做"。 */
UENUM(BlueprintType)
enum class EAnjiaoObtain : uint8
{
	CRAFT,
	LOOT_SHOP
};