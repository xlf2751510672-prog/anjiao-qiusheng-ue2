// Anjiao · UAnjiaoSettingsService 实现（C12；RUN-SETTINGS 唯一 writer，ADR-S-0021 D-6）。
// 红线自检：难度零字段（属进度面，GWT-UI-07）；设置不进迁移链（独立小版本 SettingsVersion 自管）；
//   具体设置项/键位/偏好项 ⛔OPEN-0253/0248/0249 不填值（本批只三组容器形状）。
// 落盘经装配根注入的 Writer 接缝（Save PersistSettings 代写；Presentation 不依赖 Save，B-1）。
#include "AnjiaoSettingsService.h"

void UAnjiaoSettingsService::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// 启动读设置缓存（Reader 由装配根注入后才有值；未注入 ⇒ 出厂值，SEQ-BOOT B7 已由 Save 侧重建）。
	if (SettingsReader.IsSet())
	{
		Settings = SettingsReader();
	}
}

void UAnjiaoSettingsService::Deinitialize()
{
	SettingsReader = nullptr;
	SettingsWriter = nullptr;
	Super::Deinitialize();
}

void UAnjiaoSettingsService::SetSettingsIo(TFunction<FAnjiaoSettings()> Reader, TFunction<bool(const FAnjiaoSettings&)> Writer)
{
	SettingsReader = MoveTemp(Reader);
	SettingsWriter = MoveTemp(Writer);
	if (SettingsReader.IsSet())
	{
		Settings = SettingsReader();
	}
}

void UAnjiaoSettingsService::SetMasterVolume(int32 VolumePermille)
{
	// 主音量千分比定点（0–1000，ADR-S-0012 D-3）；值域钳制（具体分项 ⛔OPEN-0253）。
	Settings.MasterVolume = FMath::Clamp(VolumePermille, 0, 1000);
	Persist();
}

void UAnjiaoSettingsService::SetKeyOverride(FName ActionRowId, FName KeyBinding)
{
	// 键位覆盖（玩家改键事实）；同 ActionRowId 取代（默认键位表 ⛔OPEN-0248，空集 = 全用默认）。
	if (ActionRowId.IsNone())
	{
		return;
	}
	Settings.KeyOverrides.RemoveAll([&](const FAnjiaoSettingsKeyOverride& K) { return K.ActionRowId == ActionRowId; });
	FAnjiaoSettingsKeyOverride Override;
	Override.ActionRowId = ActionRowId;
	Override.KeyBinding = KeyBinding;
	Settings.KeyOverrides.Add(Override);
	Persist();
}

void UAnjiaoSettingsService::ClearKeyOverrides()
{
	Settings.KeyOverrides.Reset();
	Persist();
}

void UAnjiaoSettingsService::SetUiPref(FName PrefRowId, int32 Value)
{
	// UI 偏好键值（具体偏好项 ⛔OPEN-0249/0253，空集 = 全用默认）。
	if (PrefRowId.IsNone())
	{
		return;
	}
	Settings.UiPrefs.Add(PrefRowId, Value);
	Persist();
}

void UAnjiaoSettingsService::Persist()
{
	// 独立小版本自管（字段面变更时递增；本批形状未变，保持 SettingsVersion）。
	// 落盘经 Writer 接缝（Save PersistSettings 代写）；未注入 ⇒ 不落盘（接缝，不猜值）。
	if (SettingsWriter.IsSet())
	{
		SettingsWriter(Settings);
	}
}
