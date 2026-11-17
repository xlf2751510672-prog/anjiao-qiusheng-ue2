// Anjiao · AAnjiaoCharacterPawn — 角色 Pawn（C12；SEQ-CHAR-CREATE C8 生成权威，ADR-S-0022 D-2）。
// 重建 R4（DR-2/DR-10）：继承模板模块 AAnjiao2Character（表现层权威底子）——
//   胶囊/弹簧臂 CameraBoom/相机 FollowCamera/移动 CharacterMovement/输入绑定全部 inherited，零自搭。
//   网格与动画蓝图引用按模板口径落蓝图资产 BP_AnjiaoCharacter（C++ 不硬引内容，DR-10）。
// 组件挂载（创建链 C8 / 读档 L7 同一入口）：MOD-CHR 角色组件 + MOD-CLS 成长组件 + MOD-CHT 可伤组件
//   + 采集组件 + 移动组件（AnjiaoPresentation）。Pawn 本身零业务规则（装配侧，B-4）。
// 生成权威唯一：只由创建链 C8 经装配根 SpawnActor（读档 L7 走同一入口，GWT-CREATE-05）；
//   MOD-CHR/MOD-CLS 内零 SpawnActor（I-C7）。
// 移动沿桥接（DR-3）：Tick 读 CMC 速度（表现事实）经移动组件喂 API-INP-006 ReportMovement；
//   CMC 非确定性不进规则账（规则格坐标/站定判定仍归 Sim 时钟与门控）。
#pragma once

#include "CoreMinimal.h"
#include "Anjiao2Character.h"
#include "AnjiaoCharacterPawn.generated.h"

class UAnjiaoCharacterComponent;
class UAnjiaoProgressionComponent;
class UAnjiaoDamageableComponent;
class UAnjiaoInputCollectorComponent;
class UAnjiaoCharacterMoveComponent;
class UAnjiaoMeleeSweepComponent;
class UStaticMeshComponent;

UCLASS()
class ANJIAOGAME_API AAnjiaoCharacterPawn : public AAnjiao2Character
{
	GENERATED_BODY()

public:
	AAnjiaoCharacterPawn();

	//~ Begin AActor interface
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	//~ End AActor interface

	/** 角色组件（MOD-CHR；创建链挂，读档同入口）。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Anjiao|Character")
	TObjectPtr<UAnjiaoCharacterComponent> CharacterComponent;

	/** 成长组件（MOD-CLS）。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Anjiao|Character")
	TObjectPtr<UAnjiaoProgressionComponent> ProgressionComponent;

	/** 可伤组件（MOD-CHT；HP 唯一 writer）。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Anjiao|Character")
	TObjectPtr<UAnjiaoDamageableComponent> DamageableComponent;

	/** 采集组件（MOD-INP 采集侧；Enhanced Input → 意图）。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Anjiao|Character")
	TObjectPtr<UAnjiaoInputCollectorComponent> InputCollectorComponent;

	/** 移动组件（MOD-INP 移动权威：持锁禁移/移速比率判定 + 移动沿回报）。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Anjiao|Character")
	TObjectPtr<UAnjiaoCharacterMoveComponent> MoveComponent;

	/** 挥击窗口接触扫描（OPEN-0023 ✅ / 需/13-combat 2.3.11；只产接触事实，结算归装配侧）。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Anjiao|Character")
	TObjectPtr<UAnjiaoMeleeSweepComponent> MeleeSweepComponent;

	/** [B69 资产替换] 主手武器网格（石斧 SM_EQ_B_S4，挂 hand_r socket；玩测视觉通道，正式绑定归 B17）。
	 *  Tag=AnjiaoWeaponMesh 供扫描组件取碰撞 bounds（2.3.11 第 2 条尺寸随资产）。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Anjiao|Character")
	TObjectPtr<UStaticMeshComponent> WeaponMeshComponent;
};