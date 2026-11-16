// Anjiao · 七类业务表 RowStruct + 两个内联小结构（C2 实装 63-table-mapping §2.1~2.8；B6 契约）。
// 纪律：字段名/类型/列序逐一照 63（D-1 单向派生，不改名不合并不补列）；本文件只有「列与类型」，
// 行值一律归内容导入批次（D-2，⛔OPEN-0008 等）；取值域语义一律 ↑ 需求层，不重列（L1）。
// 接缝处置（D-4/D-5）：TAB-ITEMS.slots / TAB-FOOD.slots 不建字段（⛔OPEN-0133）；
// TAB-FACILITIES.exposure_delta 作废列永不派生（INV-09）；hostility 以 FName 占位（⛔INT-HOSTILITY 零成员）。
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Data/AnjiaoWorldEnums.h"
#include "Data/AnjiaoCombatEnums.h"
#include "Data/AnjiaoItemEnums.h"
#include "Data/AnjiaoContentEnums.h"
#include "Data/AnjiaoDiceExpr.h"
#include "AnjiaoContentRows.generated.h"

/**
 * TYP-ITEM-AMOUNT（63 §2.8）：{行 ID, 数量}。出现于 recipes.inputs / facilities.build_cost·inputs·outputs /
 * food.ingredients。元素用 FName 行 ID，不得用 TObjectPtr/数组下标（ARC-OWNERSHIP D-3）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoItemAmount
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	FName ItemRowId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	int32 Count = 0;
};

/**
 * TYP-DROP-ENTRY（63 §2.8）：{行 ID, 数量, 概率}。概率段是骰子表达式，不写百分数
 * （OPEN-0139 ✅已转骰式）；随机数只能由 API-CHT-DIE 产生（INV-01）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoDropEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	FName ItemRowId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	int32 Count = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	FAnjiaoDiceExpr Chance;
};

/** TYP-ITEM-ROW ← TAB-ITEMS（63 §2.1，14 列；slots 不建字段 ⛔OPEN-0133；spoils 一列两值拆两字段）。 */
USTRUCT(BlueprintType)
struct FAnjiaoItemRow : public FTableRowBase
{
	GENERATED_BODY()

	/** item_id：行 ID，唯一、改名不复用（快照索引键）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	FName RowId;

	/** name：本地化文案（本层不定义文案，64 §5）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	FText DisplayName;

	/** category：TYP-ITEM-CATEGORY（61 §2.6）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	EAnjiaoItemCategory Category = EAnjiaoItemCategory::RAW_MATERIAL;

	/** weight_kg：重量列一律 kg（↑ 需求层通用约定）；合计归 API-ITEM-005。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	double WeightKg = 0.0;

	// slots：不建字段（⛔OPEN-0133，体积轨零字段令；关闭后只加字段）。

	/** stack_max：件数堆叠上限；0 = 不可堆叠（↑ INT-STACK）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	int32 StackMax = 0;

	/** rarity：TYP-RARITY 五档，行标签不落盘（↑ INT-RARITY-LADDER）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	EAnjiaoRarity Rarity = EAnjiaoRarity::COMMON;

	/** quality_tier：TYP-QUALITY 四档（↑ INT-QUALITY-TIER；v2.1 已改四档）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	EAnjiaoQuality Quality = EAnjiaoQuality::NORMAL;

	/** base_value_gold：基准价值；交易价由 MOD-ECON 算，本层不预判（↑ INT-PRICE）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	double BaseValueGold = 0.0;

	/** spoils（一列两值之一）：是否腐坏（↑ INT-SPOILAGE-MODEL）。食物行是 shelf_life 的派生镜像（v2.1 驱动列声明）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	bool bSpoils = false;

	/** spoils（一列两值之二）：腐坏周期，游戏日（↑ INT-GAME-DAY）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	int32 SpoilPeriodDays = 0;

	/** source_refs：其他表行 ID（图鉴来源页），不填名称。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	TArray<FName> SourceRowIds;

	/** use_refs：配方/锻造/料理输入的行 ID。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	TArray<FName> UseRowIds;

	/** durability：类别基准耐久（上限四项现算不落盘，↑ INT-DURA-MODEL / ADR-S-0011 D-4）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	int32 BaseDura = 0;

	/** tags：检索标签，不参与任何结算。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	TArray<FName> Tags;
};

/** TYP-RECIPE-ROW ← TAB-RECIPES（63 §2.2，12 列）。 */
USTRUCT(BlueprintType)
struct FAnjiaoRecipeRow : public FTableRowBase
{
	GENERATED_BODY()

	/** recipe_id。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	FName RowId;

	/** product_item_id → TAB-ITEMS 行 ID。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	FName ProductId;

	/** inputs[]：{行 ID, 数量}；材料族名互换口径归需求层（M-3）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	TArray<FAnjiaoItemAmount> Inputs;

	/** facility_id → TAB-FACILITIES 行 ID。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	FName FacilityRowId;

	/** drive：TYP-DRIVE 五类（↑ INT-DRIVE）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	EAnjiaoDrive Drive = EAnjiaoDrive::MANPOWER;

	/** work_s：绝对模拟秒口径（↑ INT-GAME-DAY）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	int32 WorkSeconds = 0;

	/** vigor_cost：体力；闸门唯一出口 API-CHR-007（↑ INT-VIGOR）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	int32 VigorCost = 0;

	/** hunger_cost：额外饥饿（↑ INT-HUNGER；依赖未闭合项 ↑ OPEN-0108）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	int32 HungerCost = 0;

	/** craft_mult：千分比定点（比率不走浮点，ADR-S-0010 D-4 同口径；↑ INT-CRAFT-MULT）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	int32 CraftMult = 0;

	/** tier：TYP-FACILITY-TIER 六档科技档（↑ INT-TIER）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	EAnjiaoFacilityTier Tier = EAnjiaoFacilityTier::T0;

	/** unlock_req：前置行 ID（科技/图纸），不填自然语言。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	FName UnlockReqRowId;

	/** output_per_cycle：每周期产出件数。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	int32 OutputPerCycle = 0;
};

/**
 * TYP-FACILITY-ROW ← TAB-FACILITIES（63 §2.3，11 列含 1 作废列）。
 * exposure_delta：作废留痕列，永不派生为字段（OPEN-0219 已闭；INV-09/R10）。
 * FootprintCells 取 FIntPoint（63 明许 TArray<int32> 或 FIntPoint 两型之一；X=宽 Y=深，格数 ↑ INT-FOOTPRINT）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoFacilityRow : public FTableRowBase
{
	GENERATED_BODY()

	/** facility_id（MOD-BLD 生成权唯一）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	FName RowId;

	/** footprint：占地格数（取值域 ↑ INT-FOOTPRINT；占地判定归 API-BLD-*）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	FIntPoint FootprintCells = FIntPoint::ZeroValue;

	/** build_cost[]：{行 ID, 数量}。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	TArray<FAnjiaoItemAmount> BuildCost;

	/** work_s：建造工时（↑ INT-GAME-DAY）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	int32 BuildWorkSeconds = 0;

	/** drive：TYP-DRIVE 五类。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	EAnjiaoDrive Drive = EAnjiaoDrive::MANPOWER;

	/** inputs[]：每周期消耗（L2 耗材税侧）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	TArray<FAnjiaoItemAmount> CycleInputs;

	/** cycle_s：每周期秒数（↑ INT-GAME-DAY）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	int32 CycleSeconds = 0;

	/** outputs[]：每周期产出。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	TArray<FAnjiaoItemAmount> CycleOutputs;

	/** wear_layer：只允许 L2/L3 两档（L1 结构耐久已取消，永不填、永不建成员；↑ ADR-0006）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	EAnjiaoDuraLayer WearLayer = EAnjiaoDuraLayer::L2_CONSUMABLE;

	/** category：TYP-FACILITY-CATEGORY（61 §2.6）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	EAnjiaoFacilityCategory FacilityCategory = EAnjiaoFacilityCategory::STRUCTURE;

	// exposure_delta：不派生（作废列，本层不建字段、不建枚举、不留默认值）。
};

/** TYP-CREATURE-ROW ← TAB-CREATURES（63 §2.4，13 列）。 */
USTRUCT(BlueprintType)
struct FAnjiaoCreatureRow : public FTableRowBase
{
	GENERATED_BODY()

	/** creature_id。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	FName RowId;

	/** name。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	FText DisplayName;

	/** biome：群系行 ID（不填自然语言）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	FName BiomeRowId;

	/** danger：复用 TYP-REGION-DIFFICULTY，不新建第二套档位枚举（↑ INT-ZONE-DIFFICULTY）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	EAnjiaoRegionDifficulty Danger = EAnjiaoRegionDifficulty::UNDEFINED;

	/** size：TYP-BODY-SIZE（↑ INT-BODY-SIZE）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	EAnjiaoBodySize BodySize = EAnjiaoBodySize::MEDIUM;

	/** hp：生物侧 HP；玩家侧走 RUN-CHT-VITALS（↑ INT-DAMAGE-PIPELINE）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	int32 MaxHp = 0;

	/** ac：来源项，合计只求一次（API-CHT-001；↑ INT-AC）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	int32 BaseAc = 0;

	/** damage_dice：复用 TYP-DICE-EXPR，不自写随机（↑ INT-DIE-ROLL）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	FAnjiaoDiceExpr DamageDice;

	/** hostility：FName 行 ID 占位；枚举成员零建（⛔INT-HOSTILITY 需求层 [待立项]，本层不裁取值域）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	FName Hostility;

	/** yield_total_kg：尸体产出 kg（↑ INT-WEIGHT-CAP）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	double YieldTotalKg = 0.0;

	/** drops[]：{行 ID, 数量, 概率骰式}；唯一数值源 24-equip-item §4.6（↑ INT-DIE-ROLL）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	TArray<FAnjiaoDropEntry> Drops;

	/** respawn_days：游戏日；换算只经 API-WRL-002/012 出口。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	int32 RespawnPeriodDays = 0;

	/** notes：不参与任何结算（呈现或调试用）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	FString Notes;
};

/** TYP-SPELL-ROW ← TAB-SPELLS（63 §2.5，15 列）。 */
USTRUCT(BlueprintType)
struct FAnjiaoSpellRow : public FTableRowBase
{
	GENERATED_BODY()

	/** spell_id。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	FName RowId;

	/** name。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	FText DisplayName;

	/** level：位阶；法术位侧规则不在本层（↑ INT-SPELL-SLOT）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	int32 Level = 0;

	/** casting_time_s：绝对秒口径（↑ INT-ACTION-SPEED；动作锁定 B10 已交）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	int32 CastingSeconds = 0;

	/** range：以格计（↑ INT-FOOTPRINT 格键）；单位换算不写在字段名里。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	int32 RangeCells = 0;

	/** duration：换算成绝对截止模拟秒后投递到期队列（↑ ARC-TICK D-4）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	int32 DurationSimSeconds = 0;

	/** concentration：同时仅一条（↑ INT-CONCENTRATION）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	bool bConcentration = false;

	/** save_or_attack：豁免 or 攻击骰；DC 纯函数在 30-CONTRACT/36（↑ INT-SPELL-DC）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	EAnjiaoSpellResolution Resolution = EAnjiaoSpellResolution::SAVE;

	/** damage：表达式，只能交唯一管线 API-CHT-DAMAGE（INV-02）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	FAnjiaoDiceExpr DamageExpr;

	/** damage_type：TYP-DAMAGE-TYPE 14 成员（B4 已定，不建第二套）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	EAnjiaoDamageType DamageType = EAnjiaoDamageType::BLUNT;

	/** vigor_cost：闸门 API-CHR-007（↑ INT-VIGOR）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	int32 VigorCost = 0;

	/** cooldown_s：非全局 CD（↑ INT-SPELL-COOLDOWN；EXP-COOLDOWN）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	int32 CooldownSeconds = 0;

	/** upcast_note：升环说明，不参与结算；283 行恒空 ⇒ 导入空串（⛔OPEN-0240，删列与否等需求层裁决）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	FText UpcastNote;

	/** class_list[]：职业行 ID 列表（表驱动不 switch；落 DT_ClassCfg.CLASS-*，B10）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	TArray<FName> ClassRowIds;

	/** ip_status：三值标签（↑ OPEN-0017；不替代法务结论）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	EAnjiaoIpStatus IpStatus = EAnjiaoIpStatus::SRD;

	/**
	 * release_first：首发实装标记（内容导入批补列；↑ 需/30-DATA/31-spells-README「首发实装清单」，
	 * ADR-0030 D-6：283 条 SRD 全量保留、首发 50 条高频核心 true，其余 false 后期补）。
	 * 门控消费归 B11 法术批次；本列只承载事实，不参与结算。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	bool bReleaseFirst = false;
};

/** TYP-FOOD-ROW ← TAB-FOOD（63 §2.6，13 列；slots 不建字段 ⛔OPEN-0133）。 */
USTRUCT(BlueprintType)
struct FAnjiaoFoodRow : public FTableRowBase
{
	GENERATED_BODY()

	/** food_id。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	FName RowId;

	/** name。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	FText DisplayName;

	/** tier：TYP-CRAFT-TIER 工艺四档；与科技档两轴不得互填；只作分类标签不参与乘法。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	EAnjiaoCraftTier Tier = EAnjiaoCraftTier::RAW;

	/** hunger_recover：档位效果经 API-CHR-007，本层不判档（表值按源稿实点，⛔OPEN-0239）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	int32 HungerRecover = 0;

	/** sanity_recover：各池贡献值需求层未给 ⇒ 只落字段不解读（⛔INT-SANITY-POOL [待立项]）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	int32 SanityRecover = 0;

	/** buff_id → buff 定义行；增益位三槽归 B11（↑ INT-BUFF-SLOT）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	FName BuffRowId;

	// slots：不建字段（⛔OPEN-0133，与 TAB-ITEMS 同一令）。

	/** weight_kg：与 TAB-ITEMS 同列同名同类型。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	double WeightKg = 0.0;

	/** shelf_life：食物腐坏周期唯一权威列（游戏日；v2.1 驱动列声明，spoils 周期段是其派生镜像）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	int32 ShelfLifeDays = 0;

	/** raw_risk：生食风险开关；后果规则不在本层。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	bool bRawRisk = false;

	/** ingredients[]：{行 ID, 数量}。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	TArray<FAnjiaoItemAmount> Ingredients;

	/** facility_id → TAB-FACILITIES。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	FName FacilityRowId;

	/** price_gold：本层不预判；一律经 API-ECON-PRICE 三口径（↑ INT-PRICE）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	double PriceGold = 0.0;
};

/** TYP-EQUIP-ROW ← TAB-EQUIPMENT（63 §2.7，16 列；v2.1 补列五件；spoils 一列两值拆两字段）。 */
USTRUCT(BlueprintType)
struct FAnjiaoEquipmentRow : public FTableRowBase
{
	GENERATED_BODY()

	/** equip_id（实例化时写进 TYP-ITEM-ENTRY.RowId）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	FName RowId;

	/** slot：TYP-SLOT 十三成员（颈槽与护符槽分属两槽）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	EAnjiaoSlot Slot = EAnjiaoSlot::HEAD;

	/** ac_bonus：来源项不求和；合算点唯一 API-CHT-001（↑ INT-AC）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	int32 AcBonus = 0;

	/** damage_dice：复用 TYP-DICE-EXPR；随机只能走 API-CHT-DIE。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	FAnjiaoDiceExpr DamageDice;

	/** properties[]：武器/护甲属性行 ID（术语 ↑ 需/13-combat）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	TArray<FName> PropertyRowIds;

	/** str_req：力量门槛；不足后果以贡献项+标记位交出，本层不判。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	int32 StrRequirement = 0;

	/** stealth_disadv：隐匿劣势标记（来源位 B10 已交；细则 ⛔OPEN-0024）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	bool bStealthDisadvantage = false;

	/** weight_kg：实重直接进负重；与 TAB-ITEMS 同列同名同类型。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	double WeightKg = 0.0;

	/** rarity：TYP-RARITY 五档（独特装备一律唯一档）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	EAnjiaoRarity Rarity = EAnjiaoRarity::COMMON;

	/** durability：类别基准耐久（装备本体自成一层，不复用设施 L1）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	int32 BaseDura = 0;

	/** spoils（一列两值之一）：是否腐坏（↑ INT-SPOILAGE-MODEL）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	bool bSpoils = false;

	/** spoils（一列两值之二）：腐坏周期，游戏日。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	int32 SpoilPeriodDays = 0;

	/** material_tier：TYP-MATERIAL-TIER 五档（复用 B5 既有枚举，不建第二套）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	EAnjiaoMaterialTier MaterialTier = EAnjiaoMaterialTier::M0;

	/** cw：逐件保暖值（整数；"—"导入为 0）；合计走 API-ITEM-010 只读读数，本字段不求和。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	int32 Cw = 0;

	/** wp：逐件防水值（整数；"—"导入为 0）；合计同上。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	int32 Wp = 0;

	/** sc：逐件气息索敌参数（整数；鞣制后归 0 的口径在需求层，本层只搬值）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	int32 Sc = 0;

	/** obtain：TYP-OBTAIN 两成员（制作 / 战利品·商店；v2.1 补列）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Content")
	EAnjiaoObtain Obtain = EAnjiaoObtain::CRAFT;
};