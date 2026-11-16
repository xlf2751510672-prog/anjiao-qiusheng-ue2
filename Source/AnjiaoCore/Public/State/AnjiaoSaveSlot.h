// Anjiao · RUN-SAVE-SLOT 槽聚合（C7 实装 74-schema-derivation §1~2；第四层唯一落点）。
// 槽内顺序锁死：RUN-SAVE-HEADER 永远第一个（ADR-S-0006 D-3），其后 21 面按面 ID #1~#21 升序
// （稳定序便于二进制比对与迁移单测，ADR-S-0023 D-2）。面与节点是一对多（#13 四节点 / #14·#15·#18·#21 各两节点 /
// #20 一面两 writer）——面按 writer 分册、不按 RUN-* 分册，第四层照此布局、不拆面。
// 载荷纯数据：零 AActor 派生类型、零 TObjectPtr<AActor>（GWT-OWN-03）；身份一律 FName 行 ID + int64 实例号 + 格键/区块键。
// 序列化：UE 原生 USTRUCT tagged property，零自定义编码、零第三方库（ADR-S-0005）；JSON 只作单向调试导出（API-SAV-010）。
#pragma once

#include "CoreMinimal.h"
#include "State/AnjiaoSaveState.h"
#include "State/AnjiaoWorldState.h"
#include "State/AnjiaoCharacterState.h"
#include "State/AnjiaoCombatState.h"
#include "State/AnjiaoSaveEntityEntries.h"
#include "State/AnjiaoItemState.h"
#include "State/AnjiaoSaveSectionFacility.h"
#include "State/AnjiaoSaveSectionWorld.h"
#include "State/AnjiaoSaveSectionProgression.h"
#include "State/AnjiaoSaveSectionMagic.h"
#include "State/AnjiaoSaveSectionEconomy.h"
#include "State/AnjiaoSaveSectionDungeon.h"
#include "AnjiaoSaveSlot.generated.h"

/**
 * FAnjiaoSaveSlot — 一个存档槽 = header + 21 面（74 §2）。
 * 面 #1~#12 复用 C3~C6 已建的 RUN-* 结构（字段权威在 62/65/66）；#13~#21 为本批新建（67~72）。
 * 逐实体面（#6 VITALS / #7 MITIGATIONS）以「行 ID + 实例号」寻址的数组承载（65 §2.3/2.4 逐实体一份，
 * 所属实体由组件宿主表达；存档侧需自带身份，故用带寻址键的条目数组，[技术值] 记回执）。
 * header/索引/设置不在 21 面内（各有载体，74 §1）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoSaveSlot
{
	GENERATED_BODY()

	/** 槽首控制块（永远第一个）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FAnjiaoSaveHeader Header;

	// ---- #1 SEC-CLOCK（RUN-GAME-CLOCK，writer MOD-WRL） ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FAnjiaoGameClock Clock;

	// ---- #2 SEC-EXPIRY（RUN-EXPIRY-QUEUE，writer MOD-WRL；条目由各权威投递） ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	TArray<FAnjiaoExpiryEntry> ExpiryQueue;

	// ---- #3 SEC-CHR-ATTR（RUN-CHR-ATTRIBUTES，writer MOD-CHR） ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FAnjiaoCharacterAttributes CharacterAttributes;

	// ---- #4 SEC-CHR-PRESSURE（RUN-CHR-PRESSURES，writer MOD-CHR） ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FAnjiaoPressures Pressures;

	// ---- #5 SEC-RNG（RUN-RNG-STREAMS，writer MOD-CHT） ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FAnjiaoRngStreams RngStreams;

	// ---- #6 SEC-VITALS（RUN-CHT-VITALS 逐实体一份，writer MOD-CHT） ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	TArray<FAnjiaoVitalsEntry> Vitals;

	// ---- #7 SEC-MITIGATION（RUN-CHT-MITIGATIONS 逐实体，writer MOD-CHT） ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	TArray<FAnjiaoMitigationsEntry> Mitigations;

	// ---- #8 SEC-ITEM（RUN-ITEM-INSTANCE 含发号器，writer MOD-ITEM） ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FAnjiaoItemInstances ItemInstances;

	// ---- #9 SEC-INVENTORY（RUN-INVENTORY，writer MOD-ITEM） ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FAnjiaoInventory Inventory;

	// ---- #10 SEC-EQUIPPED（RUN-EQUIPPED，writer MOD-ITEM） ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FAnjiaoEquipped Equipped;

	// ---- #11 SEC-SPOILAGE（RUN-SPOILAGE，writer MOD-ITEM 持数据 / 结算方 FOOD·ECO） ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FAnjiaoSpoilageBindings Spoilage;

	// ---- #12 SEC-PRESET（RUN-ITEM-PRESET，writer MOD-ITEM） ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FAnjiaoItemPresets ItemPresets;

	// ---- #13 SEC-FACILITY（一面四节点 + 设施发号器，writer MOD-BLD） ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FAnjiaoFacilityInstances FacilityInstances;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FAnjiaoFacilitySlots FacilitySlots;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FAnjiaoFacilityWear FacilityWear;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FAnjiaoFacilityStorage FacilityStorage;

	// ---- #14 SEC-FOOD（一面两节点，writer MOD-FOOD） ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FAnjiaoCraftSlots CraftSlots;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FAnjiaoFoodMonotony FoodMonotony;

	// ---- #15 SEC-WORLD（一面两节点两 writer：MOD-WRL 已探索 / MOD-ECO 种群） ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FAnjiaoWorldState WorldState;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FAnjiaoEcoPopulation EcoPopulation;

	// ---- #16 SEC-CLS（RUN-CLS-PROGRESSION 逐角色一份，writer MOD-CLS） ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FAnjiaoClsProgression ClsProgression;

	// ---- #17 SEC-INP（RUN-INP-ACTION-GATE World 级一份，writer MOD-INP 门控侧） ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FAnjiaoInpActionGate InpActionGate;

	// ---- #18 SEC-MGC（一面两节点，writer MOD-MGC） ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FAnjiaoSpellSlots SpellSlots;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FAnjiaoBuffSlots BuffSlots;

	// ---- #19 SEC-ECON（🧊冻结保留，writer MOD-ECON） ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FAnjiaoEconRelation EconRelation;

	// ---- #20 SEC-UNIQUE（一面两 writer：MOD-ITEM 唯一清单 / MOD-DUN 首通鲸尸） ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FAnjiaoUniqueMarks UniqueMarks;

	// ---- #21 SEC-DUN（一面两节点，writer MOD-DUN） ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FAnjiaoDunInstance DunInstance;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FAnjiaoDunInsurance DunInsurance;
};