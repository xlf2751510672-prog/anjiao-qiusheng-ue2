// Anjiao · MOD-SAV 文件载体实现（C7；ADR-S-0006 D-1/D-5 / 15 D-11）。
// 序列化走引擎 USaveGame 原生 tagged property（SaveGameToMemory/LoadGameFromMemory），零自定义编码。
// 原子写经 IFileManager：temp → 旧文件转 .bak → temp rename。写失败原槽与 .bak 均不动。
// 本文件零随机、零实时秒、零游戏数值；只搬运字节与文件，不解释任何字段语义（D-1）。
#include "AnjiaoSaveFile.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace AnjiaoSaveFile
{
	namespace
	{
		/** 规范化槽路径：无扩展名则补 .sav（一槽一文件）。 */
		FString NormalizeSlotPath(const FString& SlotFilePath)
		{
			if (FPaths::GetExtension(SlotFilePath).IsEmpty())
			{
				return SlotFilePath + SlotExtension;
			}
			return SlotFilePath;
		}

		FString BackupPathOf(const FString& NormalizedPath)
		{
			return NormalizedPath + BackupSuffix;
		}

		/** 读单个文件并反序列化（损坏返回 false，不抛异常）。 */
		bool ReadOneFile(const FString& FilePath, FAnjiaoSaveSlot& OutSlot)
		{
			TArray<uint8> Bytes;
			if (!FFileHelper::LoadFileToArray(Bytes, *FilePath))
			{
				return false;
			}
			return DeserializeSlotFromBytes(Bytes, OutSlot);
		}
	}

	bool SerializeSlotToBytes(const FAnjiaoSaveSlot& Slot, TArray<uint8>& OutBytes)
	{
		UAnjiaoSaveGame* Carrier = NewObject<UAnjiaoSaveGame>(GetTransientPackage());
		Carrier->Slot = Slot;
		const bool bOk = UGameplayStatics::SaveGameToMemory(Carrier, OutBytes);
		return bOk;
	}

	bool DeserializeSlotFromBytes(const TArray<uint8>& InBytes, FAnjiaoSaveSlot& OutSlot)
	{
		if (InBytes.Num() == 0)
		{
			return false;
		}
		USaveGame* Loaded = UGameplayStatics::LoadGameFromMemory(InBytes);
		UAnjiaoSaveGame* Carrier = Cast<UAnjiaoSaveGame>(Loaded);
		if (Carrier == nullptr)
		{
			return false; // 损坏或类型不符 ⇒ 拒载（不造新档，D-11）
		}
		OutSlot = Carrier->Slot;
		return true;
	}

	bool WriteSlotAtomic(const FString& SlotFilePath, const FAnjiaoSaveSlot& Slot)
	{
		const FString FinalPath = NormalizeSlotPath(SlotFilePath);
		const FString BackupPath = BackupPathOf(FinalPath);
		const FString TempPath = FinalPath + TEXT(".tmp");

		// 1. 序列化到内存（失败 ⇒ 原槽与 .bak 均不动）。
		TArray<uint8> Bytes;
		if (!SerializeSlotToBytes(Slot, Bytes))
		{
			return false;
		}

		// 2. 写 temp（失败 ⇒ 不动原槽）。
		if (!FFileHelper::SaveArrayToFile(Bytes, *TempPath))
		{
			IFileManager::Get().Delete(*TempPath, /*RequireExists*/ false, /*EvenReadOnly*/ true);
			return false;
		}

		// 3. 旧正式文件转 .bak（每槽一份；覆盖旧 .bak）。正式文件不存在则跳过（首写）。
		if (IFileManager::Get().FileExists(*FinalPath))
		{
			// 先删旧 .bak 再移动（Move 不覆盖既有目标）；删 .bak 失败不致命（继续尝试 rename）。
			IFileManager::Get().Delete(*BackupPath, /*RequireExists*/ false, /*EvenReadOnly*/ true);
			if (!IFileManager::Get().Move(*BackupPath, *FinalPath, /*Replace*/ true, /*EvenIfReadOnly*/ true))
			{
				// 转 .bak 失败 ⇒ 放弃本次写（原槽仍在），清 temp。
				IFileManager::Get().Delete(*TempPath, /*RequireExists*/ false, /*EvenReadOnly*/ true);
				return false;
			}
		}

		// 4. temp rename 为正式名（原子落盘）。失败 ⇒ 尝试把 .bak 还原回正式名（保原槽可用）。
		if (!IFileManager::Get().Move(*FinalPath, *TempPath, /*Replace*/ true, /*EvenIfReadOnly*/ true))
		{
			if (IFileManager::Get().FileExists(*BackupPath))
			{
				IFileManager::Get().Move(*FinalPath, *BackupPath, /*Replace*/ true, /*EvenIfReadOnly*/ true);
			}
			IFileManager::Get().Delete(*TempPath, /*RequireExists*/ false, /*EvenReadOnly*/ true);
			return false;
		}
		return true;
	}

	bool ReadSlotWithBackup(const FString& SlotFilePath, FAnjiaoSaveSlot& OutSlot, bool& bOutFromBackup)
	{
		const FString FinalPath = NormalizeSlotPath(SlotFilePath);
		const FString BackupPath = BackupPathOf(FinalPath);
		bOutFromBackup = false;

		// 先读正式文件。
		if (ReadOneFile(FinalPath, OutSlot))
		{
			return true;
		}
		// 损坏 ⇒ 回退 .bak 重试一次（D-11）。
		if (ReadOneFile(BackupPath, OutSlot))
		{
			bOutFromBackup = true;
			return true;
		}
		return false; // 仍失败 ⇒ 拒载（不造新档冒充成功）
	}

	bool SlotFileExists(const FString& SlotFilePath)
	{
		const FString FinalPath = NormalizeSlotPath(SlotFilePath);
		return IFileManager::Get().FileExists(*FinalPath)
			|| IFileManager::Get().FileExists(*BackupPathOf(FinalPath));
	}

	// ---------------------------------------------------------------- 索引/设置（独立文件，无 .bak）

	namespace
	{
		/** 通用原子写（temp→rename，无 .bak）：索引/设置共用（二者是可重建清单/偏好，不是进度）。 */
		bool WriteBytesAtomicNoBackup(const FString& FinalPath, const TArray<uint8>& Bytes)
		{
			const FString TempPath = FinalPath + TEXT(".tmp");
			if (!FFileHelper::SaveArrayToFile(Bytes, *TempPath))
			{
				IFileManager::Get().Delete(*TempPath, false, true);
				return false;
			}
			if (!IFileManager::Get().Move(*FinalPath, *TempPath, /*Replace*/ true, /*EvenIfReadOnly*/ true))
			{
				IFileManager::Get().Delete(*TempPath, false, true);
				return false;
			}
			return true;
		}
	}

	bool WriteIndexAtomic(const FString& IndexFilePath, const FAnjiaoSaveIndex& Index)
	{
		UAnjiaoSaveIndexGame* Carrier = NewObject<UAnjiaoSaveIndexGame>(GetTransientPackage());
		Carrier->Index = Index;
		TArray<uint8> Bytes;
		if (!UGameplayStatics::SaveGameToMemory(Carrier, Bytes))
		{
			return false;
		}
		return WriteBytesAtomicNoBackup(IndexFilePath, Bytes);
	}

	bool ReadIndex(const FString& IndexFilePath, FAnjiaoSaveIndex& OutIndex)
	{
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *IndexFilePath))
		{
			return false;
		}
		USaveGame* Loaded = UGameplayStatics::LoadGameFromMemory(Bytes);
		UAnjiaoSaveIndexGame* Carrier = Cast<UAnjiaoSaveIndexGame>(Loaded);
		if (Carrier == nullptr)
		{
			return false; // 损坏 ⇒ 视为无槽（不扫盘重建，51 §3）
		}
		OutIndex = Carrier->Index;
		return true;
	}

	bool WriteSettingsAtomic(const FString& SettingsFilePath, const FAnjiaoSettings& Settings)
	{
		UAnjiaoSettingsGame* Carrier = NewObject<UAnjiaoSettingsGame>(GetTransientPackage());
		Carrier->Settings = Settings;
		TArray<uint8> Bytes;
		if (!UGameplayStatics::SaveGameToMemory(Carrier, Bytes))
		{
			return false;
		}
		return WriteBytesAtomicNoBackup(SettingsFilePath, Bytes);
	}

	bool ReadSettings(const FString& SettingsFilePath, FAnjiaoSettings& OutSettings)
	{
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *SettingsFilePath))
		{
			return false;
		}
		USaveGame* Loaded = UGameplayStatics::LoadGameFromMemory(Bytes);
		UAnjiaoSettingsGame* Carrier = Cast<UAnjiaoSettingsGame>(Loaded);
		if (Carrier == nullptr)
		{
			return false; // 损坏 ⇒ 重建出厂值（调用方负责，51 B7）
		}
		OutSettings = Carrier->Settings;
		return true;
	}
}