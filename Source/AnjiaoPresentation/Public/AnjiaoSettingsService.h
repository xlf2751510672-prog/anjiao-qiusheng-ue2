// Anjiao · UAnjiaoSettingsService — RUN-SETTINGS 唯一 writer（C12；模块卡 32 §4 第三行，ADR-S-0021 D-6）。
// 进程级（UGameInstanceSubsystem，设置跨存档共用）：机器本地偏好唯一事实源。
// 纪律：独立文件 + 独立小版本号 SettingsVersion，不参与进度槽迁移链（ADR-S-0003 D-5 / ARC-SAVEPIPELINE D-4）；
//   难度不在此（属进度面 header.Difficulty，GWT-UI-07）；键位/音量不进进度槽。
//   具体设置项 ⛔OPEN-0253、默认键位表 ⛔OPEN-0248、UI 偏好项 ⛔OPEN-0249 —— 本批只定三组容器形状，不填具体项。
// 落盘经 MOD-SAV 的 PersistSettings 代写（Save 不依赖 Presentation；writer 语义仍归 MOD-UI）。
// 损坏 ⇒ 重建出厂值（SEQ-BOOT B7 已由 Save 侧处理；本服务启动读 GetSettings 缓存）。
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "State/AnjiaoSaveState.h"
#include "AnjiaoSettingsService.generated.h"

UCLASS()
class ANJIAOPRESENTATION_API UAnjiaoSettingsService : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	// ---- UGameInstanceSubsystem ----
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/**
	 * 装配根注入设置读写接缝（Presentation 不依赖 Save，B-1）：
	 * Reader = 启动读设置缓存（Save GetSettings）；Writer = 落盘代写（Save PersistSettings）。
	 * 未注入 ⇒ 读写出厂值/不落盘（接缝，不猜值）。
	 */
	void SetSettingsIo(TFunction<FAnjiaoSettings()> Reader, TFunction<bool(const FAnjiaoSettings&)> Writer);

	/** 设置只读面（MOD-INP 采集侧读键位覆盖、MOD-UI 读音量/偏好）。 */
	const FAnjiaoSettings& GetSettings() const { return Settings; }

	// ---- 写入口（唯一 writer = MOD-UI；改完即落盘，独立小版本自管） ----

	/** 主音量千分比（0–1000）；具体音量分项 ⛔OPEN-0253。 */
	void SetMasterVolume(int32 VolumePermille);
	/** 键位覆盖（玩家改键事实；默认键位表 ⛔OPEN-0248，空集 = 全用默认）。 */
	void SetKeyOverride(FName ActionRowId, FName KeyBinding);
	void ClearKeyOverrides();
	/** UI 偏好键值（具体偏好项 ⛔OPEN-0249/0253，空集 = 全用默认）。 */
	void SetUiPref(FName PrefRowId, int32 Value);

private:
	/** 落盘（经 Save 代写口；独立小版本递增由本服务自管）。 */
	void Persist();

	/** 设置缓存（启动经 Reader 读；独立文件，不进迁移链）。 */
	FAnjiaoSettings Settings;

	/** 设置读写接缝（装配根注入；Presentation 不依赖 Save，B-1）。 */
	TFunction<FAnjiaoSettings()> SettingsReader;
	TFunction<bool(const FAnjiaoSettings&)> SettingsWriter;
};
