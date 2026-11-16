// Anjiao · UAnjiaoSaveWorldBridge — MOD-SAV 面采集/回写桥的 Sim 侧实现（C7；IAnjiaoSaveBridge）。
// World 级（UWorldSubsystem）：聚合本世界各 writer 宿主（时钟经 GameInstance / 角色经压力服务 / 物品 / 战斗 / 世界索引），
// 实现 Core 桥接口（CollectSlot/RestoreSlot/ValidateRestored）。装配根 D-7 单点把本桥注入进程级 Save 会话。
// 纪律：桥是机械搬运面，零规则/零数值/零派生量计算（D-1/I-5）；派生量重算由各 writer 回填后自行完成（D-9/L8）。
// #13~#21 面无 writer 宿主（归 C9~C11）：采集填声明零值、回填留接缝（本批不造写入方，L3）。
// Save 模块不依赖 Sim（B-3）：本桥在 Sim，经 Core 接口与 Save 通信。
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Services/AnjiaoSaveBridge.h"
#include "AnjiaoSaveWorldBridge.generated.h"

class UAnjiaoClockSubsystem;
class UAnjiaoPressureTickService;
class UAnjiaoItemSubsystem;
class UAnjiaoCombatSubsystem;
class UAnjiaoWorldIndexSubsystem;
class UAnjiaoActionGateSubsystem;
class UAnjiaoProgressionComponent;
class UAnjiaoFacilitySubsystem;
class UAnjiaoFoodSubsystem;
class UAnjiaoEcoSubsystem;
class UAnjiaoMagicSubsystem;
class UAnjiaoDungeonSubsystem;

UCLASS()
class ANJIAOSIM_API UAnjiaoSaveWorldBridge : public UWorldSubsystem, public IAnjiaoSaveBridge
{
	GENERATED_BODY()

public:
	// ---- UWorldSubsystem ----
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	// ---- IAnjiaoSaveBridge ----
	virtual void CollectSlot(FAnjiaoSaveSlot& OutSlot, bool& bOutHasWorld) const override;
	virtual bool RestoreSlot(const FAnjiaoSaveSlot& InSlot) override;
	virtual bool ValidateRestored(const FAnjiaoSaveSlot& InSlot) const override;

#if WITH_DEV_AUTOMATION_TESTS
	/** 测试夹具注入口：直注各 writer 宿主（绕过世界子系统自动收集）。 */
	void InitializeForTest(UAnjiaoClockSubsystem* InClock, UAnjiaoPressureTickService* InPressure,
		UAnjiaoItemSubsystem* InItem, UAnjiaoCombatSubsystem* InCombat, UAnjiaoWorldIndexSubsystem* InWorldIndex,
		UAnjiaoActionGateSubsystem* InGate = nullptr, UAnjiaoProgressionComponent* InProgression = nullptr,
		UAnjiaoFacilitySubsystem* InFacility = nullptr, UAnjiaoFoodSubsystem* InFood = nullptr,
		UAnjiaoEcoSubsystem* InEco = nullptr, UAnjiaoMagicSubsystem* InMagic = nullptr,
		UAnjiaoDungeonSubsystem* InDungeon = nullptr);
#endif

private:
	/** 成长组件懒取（Initialize 时角色未就位则缓存为空；收面/回填时经主角色补取）。
	 *  读档重建新 Pawn 后旧组件失效 ⇒ 每次现取不缓死（第五十九批读档同路修复）。 */
	UAnjiaoProgressionComponent* ProgressionNow() const;

	/** 各 writer 宿主弱引用（Initialize 时收集；组件/子系统销毁自动失效）。 */
	TWeakObjectPtr<UAnjiaoClockSubsystem> Clock;          // 进程级（经 GameInstance）
	TWeakObjectPtr<UAnjiaoPressureTickService> Pressure;  // World 级（角色面经它取主角色）
	TWeakObjectPtr<UAnjiaoItemSubsystem> Item;            // World 级
	TWeakObjectPtr<UAnjiaoCombatSubsystem> Combat;        // World 级
	TWeakObjectPtr<UAnjiaoWorldIndexSubsystem> WorldIndex;// World 级（已探索区块面）
	TWeakObjectPtr<UAnjiaoActionGateSubsystem> ActionGate; // World 级（C8 #17 SEC-INP）
	TWeakObjectPtr<UAnjiaoProgressionComponent> Progression; // Actor 级（C8 #16 SEC-CLS，经主角色取）
	TWeakObjectPtr<UAnjiaoFacilitySubsystem> Facility; // World 级（C9 #13 SEC-FACILITY）
	TWeakObjectPtr<UAnjiaoFoodSubsystem> Food;         // World 级（C9 #14 SEC-FOOD）
	TWeakObjectPtr<UAnjiaoEcoSubsystem> Eco;           // World 级（C10 #15 RUN-ECO-POPULATION）
	TWeakObjectPtr<UAnjiaoMagicSubsystem> Magic;       // World 级（C10 #18 SEC-MGC）
	TWeakObjectPtr<UAnjiaoDungeonSubsystem> Dungeon;   // World 级（C11 #20 SEC-UNIQUE 首通鲸尸 / #21 SEC-DUN）
};