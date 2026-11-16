// Anjiao · MOD-SAV 文件载体与原子读写（C7 实装 ADR-S-0006 D-1/D-5；15 D-11）。
// 载体 = USaveGame 子类 → 二进制槽，一槽一文件（无数据库、零第三方序列化库、零自定义编码）。
// 原子写：temp → rename；旧文件转该槽 .bak（每槽一份）；写失败 ⇒ 原槽与 .bak 均不动（绝不先清空再写）。
// 读失败 ⇒ 回退 .bak 再试一次，仍失败拒载报号（禁用默认值造新档冒充读档成功）。
// JSON 只作单向调试导出（API-SAV-010），不作读入源。
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "State/AnjiaoSaveSlot.h"
#include "AnjiaoSaveFile.generated.h"

/**
 * UAnjiaoSaveGame — 存档槽的 USaveGame 载体（74 §1）。
 * 只含一个 FAnjiaoSaveSlot（header + 21 面）；序列化走 UE 原生 tagged property（零自定义编码）。
 * 索引与设置各有独立载体（不经本类，避免「有哪些槽」第二事实源，GWT-SAV-04）。
 */
UCLASS()
class ANJIAOSAVE_API UAnjiaoSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	/** 槽载荷（header + 21 面，按面 ID 升序）。 */
	UPROPERTY()
	FAnjiaoSaveSlot Slot;
};

/**
 * UAnjiaoSaveIndexGame — 索引独立载体（RUN-SAVE-INDEX，独立小文件，74 §1/§5）。
 * 「有哪些槽」的唯一事实源（GWT-SAV-04）；不在迁移链上。损坏 ⇒ 视为无槽、不扫盘重建（51 §3）。
 */
UCLASS()
class ANJIAOSAVE_API UAnjiaoSaveIndexGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	FAnjiaoSaveIndex Index;
};

/**
 * UAnjiaoSettingsGame — 设置独立载体（RUN-SETTINGS，独立文件 + 独立小版本号，73 §2.1）。
 * 不参与进度槽迁移链（ADR-S-0003 D-5）；损坏 ⇒ 重建出厂值 + 记日志（51 B7）。
 */
UCLASS()
class ANJIAOSAVE_API UAnjiaoSettingsGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	FAnjiaoSettings Settings;
};

namespace AnjiaoSaveFile
{
	/** 槽文件扩展名与 .bak 后缀（一槽一文件，ADR-S-0006 D-1/D-5）。 */
	inline const TCHAR* SlotExtension = TEXT(".sav");
	inline const TCHAR* BackupSuffix = TEXT(".bak");

	/**
	 * 原子写一个槽：序列化 → 写 temp → 旧文件转 .bak → temp rename 为正式名。
	 * 任一步失败 ⇒ 原槽与 .bak 均保持可用，返回 false（绝不先清空再写，D-11）。
	 * SlotFilePath = 槽正式文件绝对路径（不含扩展名时由本函数补 .sav）。
	 */
	ANJIAOSAVE_API bool WriteSlotAtomic(const FString& SlotFilePath, const FAnjiaoSaveSlot& Slot);

	/**
	 * 读一个槽：先读正式文件，损坏 ⇒ 回退 .bak 重试一次；仍失败返回 false（不造新档）。
	 * OutSlot = 反序列化结果（仅成功时有效）。bOutFromBackup = 是否经 .bak 回退成功（诊断用）。
	 */
	ANJIAOSAVE_API bool ReadSlotWithBackup(const FString& SlotFilePath, FAnjiaoSaveSlot& OutSlot, bool& bOutFromBackup);

	/** 槽文件是否存在（正式名或 .bak 任一在盘即 true；列槽可用性判定用）。 */
	bool SlotFileExists(const FString& SlotFilePath);

	/** 把 FAnjiaoSaveSlot 序列化为内存字节（UE 原生 tagged property；调试导出与原子写共用）。 */
	bool SerializeSlotToBytes(const FAnjiaoSaveSlot& Slot, TArray<uint8>& OutBytes);

	/** 从内存字节反序列化 FAnjiaoSaveSlot（损坏返回 false；不抛异常）。 */
	bool DeserializeSlotFromBytes(const TArray<uint8>& InBytes, FAnjiaoSaveSlot& OutSlot);

	// ---- 索引（独立小文件；原子写同槽，损坏视为无槽） ----

	/** 原子写索引（temp→rename；索引无 .bak——它是可重建的派生清单，不是进度）。 */
	bool WriteIndexAtomic(const FString& IndexFilePath, const FAnjiaoSaveIndex& Index);

	/** 读索引；损坏/缺失 ⇒ 返回 false（调用方视为无槽、不扫盘重建，51 §3）。 */
	bool ReadIndex(const FString& IndexFilePath, FAnjiaoSaveIndex& OutIndex);

	// ---- 设置（独立文件；损坏重建出厂值） ----

	/** 原子写设置（temp→rename；设置无 .bak——可重建的本地偏好，不是进度）。 */
	bool WriteSettingsAtomic(const FString& SettingsFilePath, const FAnjiaoSettings& Settings);

	/** 读设置；损坏/缺失 ⇒ 返回 false（调用方重建出厂值 + 记日志，51 B7）。 */
	bool ReadSettings(const FString& SettingsFilePath, FAnjiaoSettings& OutSettings);
}