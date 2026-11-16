// Anjiao · MOD-SAV 控制块与独立文件载荷（C7 实装 15-save-pipeline §2.3 + 73 §2.1 + 15 §3 事件）。
// 三条硬纪律（ARC-OWNERSHIP D-3/D-7 · ADR-S-0006 D-2）：① 存档载荷 USTRUCT 不含 AActor/TObjectPtr；
// ② 逻辑实体只用 FName 行 ID + int64 实例号；③ 派生量不落盘。字段名逐一照 15 §2.3 / 73 §2.1，不自造。
// header 与索引不在 21 面内（74 §2）：header 是槽首控制块、索引在独立文件、设置另独立文件（不进迁移链）。
#pragma once

#include "CoreMinimal.h"
#include "Data/AnjiaoSaveEnums.h"
#include "AnjiaoSaveState.generated.h"

// ============================================================ RUN-SAVE-HEADER（槽首控制块，15 §2.3）

/**
 * RUN-SAVE-HEADER（15 §2.3，[契约已定]）。7 字段；SchemaVersion 是全工程唯一迁移键（D-2）。
 * 槽内永远第一个（ADR-S-0006 D-3），其后 21 面按面 ID 升序（74 §1）。
 * Difficulty 属进度面（死亡后果随难度不同，D-8）；bTerminated 由 API-SAV-009 写（硬核终结）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoSaveHeader
{
	GENERATED_BODY()

	/** 唯一迁移键（int32；只进不退，ADR-S-0013 D-1/D-2）。当前构建版本 = 9（B15 起）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	int32 SchemaVersion = 0;

	/** 文档基线标记（审计用，不进任何规则判定）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FString DocsBaseline;

	/** 创建时刻 UTC 秒（int64；不进任何规则判定，ADR-S-0006 D-3）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	int64 CreatedUtcSeconds = 0;

	/** 引擎版本串（审计用）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FString EngineVersion;

	/** 难度（玩家选的游戏模式，落盘；≠ 区域危险档，R7）。创建时选定（SEQ-CHAR-CREATE B15）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	EAnjiaoDifficulty Difficulty = EAnjiaoDifficulty::HARDCORE;

	/** 硬核终结标记（API-SAV-009 唯一 writer；终结档可列可读 header、拒载，D-8）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	bool bTerminated = false;

	/** 槽种类（也在索引里，以 header 为准，D-4）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	EAnjiaoSaveSlotKind SlotKind = EAnjiaoSaveSlotKind::AUTO_1;
};

// ============================================================ RUN-SAVE-INDEX（独立小文件，15 §2.3）

/** 索引行（逐槽一条）。DayIndex 是读档时派生后抄入的显示副本，与槽内 SEC-CLOCK 不一致时以槽内为准（GWT-SAV-08）。 */
USTRUCT(BlueprintType)
struct FAnjiaoSaveIndexEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	int32 SlotId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	EAnjiaoSaveSlotKind Kind = EAnjiaoSaveSlotKind::AUTO_1;

	/** 槽名只进索引、不进 header（改槽名不该递增版本，D-4）；手动档玩家命名。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	FString DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	int32 SchemaVersion = 0;

	/** 概要日序（显示副本，真源在槽内 SEC-CLOCK）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	int32 DayIndex = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	bool bTerminated = false;

	/** 索引行可用性（槽文件缺失但索引有行 ⇒ 标不可用，不静默删行，API-SAV-005/006 失败语义）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	bool bAvailable = true;
};

/**
 * RUN-SAVE-INDEX（15 §2.3，[契约已定]）。「有哪些槽」的唯一事实源（GWT-SAV-04）；
 * 轮转指针落本结构、不在任何 RUN-* 游戏状态里（D-4）。索引损坏 ⇒ 视为无槽、不扫盘重建（51 §3）。
 */
USTRUCT(BlueprintType)
struct FAnjiaoSaveIndex
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	TArray<FAnjiaoSaveIndexEntry> Slots;

	/** 自动槽轮转指针（AUTO_1→AUTO_2→AUTO_3→AUTO_1，D-4）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Save")
	int32 NextAutoRotation = 0;
};

// ============================================================ RUN-SETTINGS（独立文件，73 §2.1）

/** TYP-SETTINGS-KEY-OVERRIDE（73 §2.1）。键位覆盖集成员；默认键位表 ⛔OPEN-0248，空集 = 全用默认。 */
USTRUCT(BlueprintType)
struct FAnjiaoSettingsKeyOverride
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Settings")
	FName ActionRowId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Settings")
	FName KeyBinding;
};

/**
 * RUN-SETTINGS（73 §2.1，[契约已定]）。机器本地偏好，独立文件 + 独立小版本号 SettingsVersion，
 * 不参与进度槽迁移链（ADR-S-0003 D-5 / ARC-SAVEPIPELINE D-4）；损坏 ⇒ 重建出厂值 + 记日志（51 B7）。
 * 难度不在此（属进度面 header.Difficulty）；画质不在此（走引擎 GameUserSettings.ini，ADR-S-0023 D-3）。
 * 具体设置项 ⛔OPEN-0253/OPEN-0248/OPEN-0249，本批只定容器形状。
 */
USTRUCT(BlueprintType)
struct FAnjiaoSettings
{
	GENERATED_BODY()

	/** 独立小版本号（≠ 进度槽版本键，字段面变更时由 MOD-UI 自管递增）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Settings")
	int32 SettingsVersion = 1;

	/** 主音量千分比定点（0–1000，ADR-S-0012 D-3）；分项清单 ⛔OPEN-0253。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Settings")
	int32 MasterVolume = 1000;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Settings")
	TArray<FAnjiaoSettingsKeyOverride> KeyOverrides;

	/** UI 偏好键值集（键 = 偏好行 ID；具体项 ⛔OPEN-0249/OPEN-0253，空集 = 全用默认）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Settings")
	TMap<FName, int32> UiPrefs;
};

// ============================================================ 事件载荷（15 §3，只带身份与时刻，不带反应）

/** EVT-SAV-001 OnSlotWritten（写盘/载入完成共用，载荷区分方向）。订阅方 MOD-UI 提示。 */
USTRUCT(BlueprintType)
struct FAnjiaoSlotWrittenEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Save")
	int32 SlotId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Save")
	EAnjiaoSaveSlotKind SlotKind = EAnjiaoSaveSlotKind::AUTO_1;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Save")
	EAnjiaoSaveDirection Direction = EAnjiaoSaveDirection::WRITE;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Save")
	int32 SchemaVersion = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Save")
	int64 AtSimSeconds = 0;
};

/** EVT-SAV-002 OnSaveFault。禁止任何模块据此改游戏状态（存档故障不是游戏事件）。 */
USTRUCT(BlueprintType)
struct FAnjiaoSaveFaultEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Save")
	int32 SlotId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Save")
	EAnjiaoSaveFaultKind FaultKind = EAnjiaoSaveFaultKind::WRITE_FAILED;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Save")
	FName ReasonRowId;
};