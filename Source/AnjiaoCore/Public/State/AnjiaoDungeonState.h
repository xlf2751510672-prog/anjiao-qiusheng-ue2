// Anjiao · MOD-DUN 查询读数与事件载荷（C11；照 60-DATA-MODEL/72 §2.4，全不落盘）。
// 三条硬纪律：USTRUCT 不含 AActor/TObjectPtr；身份只用 FName 行 ID + int64 实例号；派生量不落盘。
// 持久化事实（实例/保险/唯一性）在 AnjiaoSaveSectionDungeon.h（C7 已建，本批接 writer）；
// 本文件只切临时读数与事件载荷：TYP-DUN-READOUT / TYP-INSURANCE-QUOTE / TYP-INSURANCE-SETTLE-OUTCOME /
//   TYP-DEATH-OUTCOME / TYP-LOOT-OUTCOME / TYP-DUN-ENTERED / TYP-DUN-EXTRACTED / TYP-DUN-DEATH。
// 金币余额不在本文件（RUN-CHR-ATTRIBUTES.GoldBalance，API-CHR-015）；战利品本体在 RUN-ITEM-*（API-ITEM-001/002）；
// HP/理智/饥饿当前值在 RUN-CHT-VITALS/RUN-CHR-PRESSURES；四路压力数值各单路权威（本文件只存组合事实）。
#pragma once

#include "CoreMinimal.h"
#include "Data/AnjiaoDunEnums.h"
#include "Data/AnjiaoContentRows.h"
#include "State/AnjiaoSaveSectionDungeon.h"
#include "AnjiaoDungeonState.generated.h"

/**
 * TYP-DUN-ENTER-OUTCOME（38 §4.1，[契约已定]）。进入地牢回报（API-DUN-001）。
 * 成功 ⇒ bSuccess=true + InstanceSeed（经 API-CHT-DIE GENERATION 域掷定）+ 扣固定保费。
 * 失败（远征中再入/金币不足/登记件>2/实例号不存在）⇒ bSuccess=false + ReasonRowId，零副作用（不静默免票）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoDunEnterOutcome
{
	GENERATED_BODY()

	/** 是否成功入场。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	bool bSuccess = false;

	/** 本实例程序生成种子（成功时经 API-CHT-DIE GENERATION 域掷定）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	int64 InstanceSeed = 0;

	/** 实扣固定保费（金币；经 API-CHR-015；失败=0）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	double FixedPremiumPaid = 0.0;

	/** 失败原因行 ID（成功为空）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	FName ReasonRowId;
};

/**
 * TYP-DUN-READOUT（72 §2.4，[契约已定]）。实例读数（API-DUN-002）。
 * 层序/入场时刻是事实回读；四路压力当前值与 bCanExtract 全派生（查各单路读数现算，零落盘）。
 * 四路只组合不造数值（ADR-S-0020 D-2）：时间 API-WRL-001 / 理智 API-CHR-006 / 负重 API-ITEM-005 / 口粮 MOD-FOOD。
 */
USTRUCT(BlueprintType)
struct FAnjiaoDunReadout
{
	GENERATED_BODY()

	/** 是否处于远征中（事实回读）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	bool bActive = false;

	/** 当前层序（1=浅/2=中/3=深；事实回读）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	int32 CurrentLayer = 0;

	/** 本次远征入场绝对模拟秒（事实回读；−1 = 无远征）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	int64 ExpeditionStartSimSeconds = -1;

	/** 时间路：已耗游戏日（派生 = (now − 入场时刻) / 日长；单路数值权威 INT-GAME-DAY）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	int32 ElapsedGameDays = 0;

	/** 理智路：当前理智值（派生回读 API-CHR-006；单路数值权威 INT-SANITY）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	int32 SanityCurrent = 0;

	/** 负重路：当前 carried kg（派生回读 API-ITEM-005；单路数值权威 INT-WEIGHT-CAP）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	double CarriedKg = 0.0;

	/** 口粮路：当前饥饿值（派生回读 API-CHR-006；单路数值权威 22-food）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	int32 HungerCurrent = 0;

	/** 是否可撤离（派生 = 存在开放撤离点 ∧ 非战斗态；零落盘）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	bool bCanExtract = false;

	/** 开放撤离点行 ID 集（派生筛选 ExitPoints.bOpen）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	TArray<FName> OpenExitRowIds;
};

/**
 * TYP-INSURANCE-QUOTE（72 §2.4，[契约已定]）。保险报价（API-DUN-008）。
 * 固定部分 200/300 派生（查 INS-LIFE-* 行 + 涨价窗口判定）；比例部分按预估基数派生（入场前基数=0 只报固定）。
 * 保费金额全派生零落盘（ADR-S-0020 D-4）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoInsuranceQuote
{
	GENERATED_BODY()

	/** 固定部分（常态 200 / 涨价窗口内 300；派生）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	double FixedPart = 0.0;

	/** 比例部分（按预估基数 × 13%/8%/15% 派生；入场前基数=0 ⇒ 0）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	double RatioPart = 0.0;

	/** 总保费（= FixedPart + RatioPart）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	double TotalPremium = 0.0;

	/** 参保件数（0/1/2）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	int32 InsuredCount = 0;

	/** 是否处于涨价窗口（派生 = now < DeathSurchargeDeadlineSimSeconds）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	bool bSurchargeActive = false;
};

/**
 * TYP-INSURANCE-SETTLE-OUTCOME（72 §2.4，[契约已定]）。保险结算回报（API-DUN-005）。
 * 收益基数 = 实际带出战利品基准价值之和（BaseValueGold，非卖价；含金币直接计入；死亡未带出=0）。
 * 生命险比例 round(基数×13%) / 装备险比例 round(基数×8%/15% 按件数)；金币经 API-CHR-015 扣。
 * 参保装备保留（InsuredEquipment 不丢失）；固定部分入场已收不退。
 */
USTRUCT(BlueprintType)
struct FAnjiaoInsuranceSettleOutcome
{
	GENERATED_BODY()

	/** 实际带出基准价值（收益基数；死亡未带出=0）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	double CarriedBaseValue = 0.0;

	/** 生命险比例部分（round(基数×13%)）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	double LifePremium = 0.0;

	/** 装备险比例部分（round(基数×8%/15%)）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	double EquipPremium = 0.0;

	/** 金币增量（负 = 扣比例部分；经 API-CHR-015）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	double GoldDelta = 0.0;

	/** 参保保留件实例号（死亡不丢失）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	TArray<int64> KeptEquipment;

	/** 是否结算成功（金币不足扣比例 ⇒ false + 报号，不静默欠费）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	bool bSuccess = false;
};

/**
 * TYP-DUN-EXTRACT-OUTCOME（38 §4.2，[契约已定]）。主动撤离回报（API-DUN-003）。
 * 成功 ⇒ bSuccess=true + 保留全部已带出（无额外损失）+ 保险结算回报。
 * 失败（无开放撤离点/战斗态/非远征态）⇒ bSuccess=false + ReasonRowId，零副作用（远征继续）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoDunExtractOutcome
{
	GENERATED_BODY()

	/** 是否成功撤离。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	bool bSuccess = false;

	/** 使用的撤离点行 ID（成功时）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	FName ExitRowId;

	/** 保留件数事实（已带出战利品全保留）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	int32 KeptCount = 0;

	/** 保险结算回报（API-DUN-005；撤离时按实际带出补收比例）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	FAnjiaoInsuranceSettleOutcome Insurance;

	/** 失败原因行 ID（成功为空）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	FName ReasonRowId;
};

/**
 * TYP-DEATH-OUTCOME（72 §2.4，[契约已定]）。死亡结算回报（API-DUN-004）。
 * 硬核：生命险已买 ⇒ 魔法矩阵复活（bRevived）+ 涨价窗口 + 未参保战利品丢失；耗尽/未买 ⇒ 终结（bTerminated）。
 * 简单：三选一（Choice）；CONTINUE_IN_PLACE 扣递增金币 + 随机丢 1 件。金币经 API-CHR-015、HP 经 API-CHT-005、物品经 API-ITEM-002。
 */
USTRUCT(BlueprintType)
struct FAnjiaoDeathOutcome
{
	GENERATED_BODY()

	/** 死亡选择（简单模式有效；硬核忽略）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	EAnjiaoDeathChoice Choice = EAnjiaoDeathChoice::LOAD_RECENT;

	/** 是否魔法矩阵复活（硬核生命险已买）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	bool bRevived = false;

	/** 是否硬核终结（API-SAV-009 MarkTerminated）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	bool bTerminated = false;

	/** 金币惩罚（简单原地继续扣递增 %；经 API-CHR-015）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	double GoldPenalty = 0.0;

	/** 未带出/未参保丢失件实例号（经 API-ITEM-002）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	TArray<int64> LostItems;
};

/**
 * TYP-LOOT-OUTCOME（72 §2.4，[契约已定]）。掉落消费回报（API-DUN-006）。
 * 读 TYP-CREATURE-ROW.Drops（唯一数值源 24-equip-item §4.6）→ 经 API-CHT-DIE LOOT 域掷骰 → 命中经 API-ITEM-001 入包。
 * ExhaustedNodes 只增不减（不补刷）；同一 NodeKey 重复调用短路返回空。
 */
USTRUCT(BlueprintType)
struct FAnjiaoLootOutcome
{
	GENERATED_BODY()

	/** 入包件清单（行 ID + 数量；经 API-ITEM-001）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	TArray<FAnjiaoItemAmount> Granted;

	/** 本次耗尽点键集（推进 ExhaustedNodes）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	TArray<FName> ExhaustedNodes;
};

/**
 * TYP-DUN-ENTERED（72 §2.4 / 38 §5，EVT-DUN-001 载荷）。进入地牢沿。
 * 只带身份 + 时刻 + 事实（种子/入场时刻/登记件数），不带派生保费/压力阈值。一律不落盘。
 */
USTRUCT(BlueprintType)
struct FAnjiaoDunEnteredEvent
{
	GENERATED_BODY()

	/** 本实例程序生成种子（事实）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	int64 InstanceSeed = 0;

	/** 入场绝对模拟秒。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	int64 AtSimSeconds = 0;

	/** 装备险登记件数（事实）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	int32 InsuredCount = 0;
};

/**
 * TYP-DUN-EXTRACTED（72 §2.4 / 38 §5，EVT-DUN-002 载荷）。撤离完成沿。
 * 只带身份 + 时刻 + 保留件数事实，不带派生保费。一律不落盘。
 */
USTRUCT(BlueprintType)
struct FAnjiaoDunExtractedEvent
{
	GENERATED_BODY()

	/** 撤离点行 ID。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	FName ExitRowId;

	/** 撤离绝对模拟秒。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	int64 AtSimSeconds = 0;

	/** 保留件数事实（已带出战利品全保留）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	int32 KeptCount = 0;
};

/**
 * TYP-DUN-DEATH（72 §2.4 / 38 §5，EVT-DUN-003 载荷）。地牢死亡沿。
 * 只带选择 + 是否复活 + 是否终结 + 死亡时刻，不带派生保费/惩罚金额。一律不落盘。
 */
USTRUCT(BlueprintType)
struct FAnjiaoDunDeathEvent
{
	GENERATED_BODY()

	/** 死亡选择。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	EAnjiaoDeathChoice Choice = EAnjiaoDeathChoice::LOAD_RECENT;

	/** 是否复活。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	bool bRevived = false;

	/** 是否终结。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	bool bTerminated = false;

	/** 死亡绝对模拟秒。 */
	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Dungeon")
	int64 AtSimSeconds = 0;
};