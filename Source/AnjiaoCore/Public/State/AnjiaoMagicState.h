// Anjiao · 法术侧查询值与事件载荷（C10 实装 70-structs-magic §2.3；一律不落盘）。
// 纪律：RUN-SPELL-SLOTS / RUN-BUFF-SLOTS 事实面已在 AnjiaoSaveSectionMagic.h（C7 建形状）；
// 本文件只放派生读数与事件载荷（持久化 N）。字段名照 70 §2.3 / 30-CONTRACT/36，不自造。
// 派生量零落盘（GWT-MGC-03）：CapByRing/RemainingByRing/MemorizeCap/ConcentrationState/
// CooldownRemaining/BuffRemaining 不入 RUN-*。
#pragma once

#include "CoreMinimal.h"
#include "Data/AnjiaoCharacterEnums.h"
#include "Data/AnjiaoProgressionEnums.h"
#include "State/AnjiaoCombatState.h"
#include "State/AnjiaoSaveSectionMagic.h"
#include "AnjiaoMagicState.generated.h"

/**
 * TYP-CONCENTRATION-STATE（61 §2.11，[契约已定]）。两态：NONE／CONCENTRATING。
 * 持久化 N——态 = f(ConcentrationSpellRowId) 纯派生（空 ⇒ NONE，ADR-S-0017 D-3），零落盘状态位。
 * 禁止：加 BROKEN/PENDING 第三态（中断是迁移不是态）；把态落盘成字段；自定窗口 N 秒（OPEN-0241 已决单次 20%）。
 * 注：C7 存档头只切了 TYP-BUFF-SLOT-KIND/TYP-BUFF-SOURCE 两条（落盘键用）；本条派生枚举归 C10 切。
 */
UENUM(BlueprintType)
enum class EAnjiaoConcentrationState : uint8
{
	NONE,
	CONCENTRATING
};

/** TYP-SPELL-SLOT-READOUT（70 §2.3，API-MGC-003）。上限/剩余/记忆容量全派生。 */
USTRUCT(BlueprintType)
struct FAnjiaoSpellSlotReadout
{
	GENERATED_BODY()

	/** 每环上限派生（查 SLOT-CAP-* 行按等级 + 施法者类别；HALF 逐环减半四舍五入、最高 3 环）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	TMap<int32, int32> CapByRing;

	/** 每环剩余派生（上限 − SpentSlots[环]）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	TMap<int32, int32> RemainingByRing;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	EAnjiaoCasterKind Kind = EAnjiaoCasterKind::NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	int32 MaxRing = 0;

	/** 记忆容量派生（等级 + 施法调整值 + 4，取整下限）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	int32 MemorizeCap = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	TArray<FName> Memorized;
};

/** TYP-CAST-QUOTE（70 §2.3，API-MGC-009）。纯报价零副作用。 */
USTRUCT(BlueprintType)
struct FAnjiaoCastQuote
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	bool bAllowed = false;

	/** 失败原因行 ID（成功 = NAME_None）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	FName BlockReasonRowId;

	/** 环位消耗（戏法 = 0）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	int32 SlotCost = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	int32 VigorCost = 0;

	/** 动作速度执行窗口截止（恒定不接受比率）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	int64 ExecEndSimSeconds = -1;

	/** 冷却截止派生（基础冷却 × API-CHT-003 比率；施放时定值）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	int64 CooldownEndSimSeconds = -1;
};

/** TYP-CAST-OUTCOME（API-MGC-010 回报）。 */
USTRUCT(BlueprintType)
struct FAnjiaoCastOutcome
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	bool bCast = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	FName BlockReasonRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	FName SpellRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	int64 AtSimSeconds = 0;
};

/** TYP-CONCENTRATION-READOUT（70 §2.3，API-MGC-008）。态由 ConcentrationSpellRowId 派生。 */
USTRUCT(BlueprintType)
struct FAnjiaoConcentrationReadout
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	EAnjiaoConcentrationState State = EAnjiaoConcentrationState::NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	FName ConcentrationSpellRowId;

	/** 该法术增益到期绝对秒（−1 = 无到期）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	int64 ExpireSimSeconds = -1;
};

/** TYP-SLOT-RECOVERY-OUTCOME（API-MGC-005/006 回报）。 */
USTRUCT(BlueprintType)
struct FAnjiaoSlotRecoveryOutcome
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	bool bRecovered = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	int32 Ring = 0;

	/** 恢复后剩余派生读数。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	int32 RemainingAfter = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	int64 AtSimSeconds = 0;
};

/** TYP-BUFF-READOUT（70 §2.3，API-MGC-014）。逐条剩余时长派生。 */
USTRUCT(BlueprintType)
struct FAnjiaoBuffReadout
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	TMap<EAnjiaoBuffSlotKind, FAnjiaoBuffEntry> SourceSlots;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	TArray<FAnjiaoBuffEntry> SpellBuffs;

	/** 逐条剩余秒（与 SourceSlots/SpellBuffs 条目一一对应的派生读数；−1 = 无到期）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	TArray<int64> RemainingSeconds;
};

/** TYP-DISEASE-DISPEL（API-MGC-011 回报）。疾病态本体归 B8/内容批次，本组只调解除。 */
USTRUCT(BlueprintType)
struct FAnjiaoDiseaseDispel
{
	GENERATED_BODY()

	/** 目标无病 = false 且零副作用。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	bool bDispelled = false;

	/** 疫病术专属豁免计数推进（三次成功才解）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	int32 SaveSuccessCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	FName SpellRowId;
};

/** TYP-SPELL-CAST（36 §4，EVT-MGC-001）。不带结算结果（伤害是 EVT-CHT-001 的事实）。 */
USTRUCT(BlueprintType)
struct FAnjiaoSpellCastEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	FName SpellRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	int32 Ring = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	int64 TargetInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	int64 AtSimSeconds = 0;
};

/** TYP-CONCENTRATION-CHANGED（36 §4，EVT-MGC-002）。替换/中断/清空沿。 */
USTRUCT(BlueprintType)
struct FAnjiaoConcentrationChangedEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	FName OldSpellRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	FName NewSpellRowId;

	/** 中断原因行 ID（替换/受击豁免失败/死亡/到期/长休/撤销）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	FName ReasonRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	int64 AtSimSeconds = 0;
};

/** TYP-BUFF-CHANGED（36 §4，EVT-MGC-003）。注入/撤销/到期沿。 */
USTRUCT(BlueprintType)
struct FAnjiaoBuffChangedEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	FName SourceId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	FName BuffRowId;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	EAnjiaoBuffSource SourceKind = EAnjiaoBuffSource::MEAL;

	/** 变化类别行 ID（INJECT/REVOKE/EXPIRE/CLEAR）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	FName ChangeKind;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	int64 AtSimSeconds = 0;
};

/** TYP-SLOT-RECOVERED（36 §4，EVT-MGC-004）。恢复完成沿（API-MGC-005 唯一发布点）。 */
USTRUCT(BlueprintType)
struct FAnjiaoSlotRecoveredEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	int32 Ring = 0;

	/** 恢复后剩余派生读数。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	int32 RemainingAfter = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Magic")
	int64 AtSimSeconds = 0;
};