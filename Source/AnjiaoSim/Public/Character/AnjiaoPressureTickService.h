// Anjiao · UAnjiaoPressureTickService — JOB-PRESSURE-TICK 宿主（C4；模块卡 22 §4 第三行）。
// World 级（UWorldSubsystem，ARC-TICK §3.2：T2 1Hz，玩家角色组件挂载）。本服务只「加载配置 + 注册节拍 + 驱动组件」，
// 不持任何压力值（值在 UAnjiaoCharacterComponent 的 RUN-CHR-PRESSURES）。零规则零数值（判定在组件）。
// 启动期：受检加载 DT_PressureCfg → 建视图 → 启动断言（缺被引用行 / RATE 行 RoundingMode 缺 → 报 OPEN-0223，GWT-ATTR-08）。
// 节拍接线：向进程级时钟注册 pressure provider（GetNextDue/SettleTo/Begin/Flush/DailySettle），
//           使 JOB-PRESSURE-TICK 进入时钟 AdvanceTo 边界集做分段补算（设计点②，GWT-ATTR-05 快进等价）。
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Character/AnjiaoPressureCfgView.h"
#include "AnjiaoPressureTickService.generated.h"

class UAnjiaoCharacterComponent;
class UAnjiaoClockSubsystem;

UCLASS()
class ANJIAOSIM_API UAnjiaoPressureTickService : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// ---- UWorldSubsystem ----
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	/** 生产路径：受检加载 DT_PressureCfg（第十张技术配置表，归 C4）→ 建视图 → 启动断言 → 注册节拍。 */
	void LoadPressureConfig();

	/** 配置只读视图（组件初始化时取拷贝；同模块直访）。 */
	const FAnjiaoPressureCfgView& GetConfigView() const { return Cfg; }

	/** 登记/注销角色组件（创建链 B15 生产调用；C4 测试调用）。登记时把配置视图传给组件。 */
	void RegisterCharacter(UAnjiaoCharacterComponent* Comp);
	void UnregisterCharacter(UAnjiaoCharacterComponent* Comp);

	/** 主角色取数口（C7 桥采集/恢复用；单玩家首版一 World 一角色，ADR-S-0025；无角色返回 nullptr）。 */
	UAnjiaoCharacterComponent* GetPrimaryCharacter() const;

#if WITH_DEV_AUTOMATION_TESTS
	/**
	 * 测试夹具注入口（仅测试编译期可见）：直构配置视图 + 指定时钟，绕过资产加载。
	 * 不是生产路径、不是第二套加载器；夹具值标 [测试值]。启动断言仍走同一条 ValidateConfig。
	 */
	void InitializeWithConfigForTest(FAnjiaoPressureCfgView&& View, UAnjiaoClockSubsystem* Clock);
#endif

private:
	/** 视图成型 + 启动断言（生产加载与测试注入共用；缺行/RoundingMode 缺 → 报 OPEN-0223 + 行 ID）。 */
	void BuildConfigView(const TMap<FName, FAnjiaoPressureCfgRow>& Rows);
	void ValidateConfig() const;

	/** 向时钟注册/注销 pressure provider（JOB-PRESSURE-TICK 进 AdvanceTo 边界集）。 */
	void RegisterClockProvider(UAnjiaoClockSubsystem* Clock);
	void ClearClockProvider();

	/** provider 回调体（遍历已登记组件；时钟只调函数不含规则，I-10）。 */
	int64 ProviderNextDue() const;
	void ProviderSettleTo(int64 SimSeconds);
	void ProviderBeginTransaction();
	void ProviderFlushEvents(int64 SimSeconds);
	void ProviderDailySettle(int64 AnchorSimSeconds);

	/** 配置视图（启动期一次成型；本服务不持压力值）。 */
	FAnjiaoPressureCfgView Cfg;

	/** 已登记角色组件（弱引用，组件销毁自动失效；C4 无创建链，生产登记归 B15）。 */
	TArray<TWeakObjectPtr<UAnjiaoCharacterComponent>> Characters;

	/** 已注册节拍的时钟（注销用；进程级，跨 World 不销毁）。 */
	TWeakObjectPtr<UAnjiaoClockSubsystem> BoundClock;
};