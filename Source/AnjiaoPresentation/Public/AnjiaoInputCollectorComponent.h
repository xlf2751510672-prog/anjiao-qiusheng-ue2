// Anjiao · UAnjiaoInputCollectorComponent — MOD-INP 采集侧（C8；模块卡 33 §4 第三行，B14 契约）。
// Actor 级（挂玩家 Pawn，AnjiaoPresentation）。零 RUN-*、零 API-* 实现——它不是被调方，只是调用方：
// 读键 → 译成 TYP-ACTION-INTENT → 调一次 API-INP-001（经 Core 接口反向调进 Sim，依赖方向合法 B-1）。
// IMC 上下文切换只读 API-INP-003 / EVT-INP-001/002（零规则）；键位读 RUN-SETTINGS.KeyOverrides（⛔OPEN-0248）。
// 纪律：零持锁、零 RUN-INP-ACTION-GATE 写、载荷零秒数（时长一律由门控查表，ADR-S-0003 D-1）；
//       不自建「是否可行动」布尔（准入唯一在 API-INP-001，GWT-INP-01）。
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AnjiaoInputCollectorComponent.generated.h"

class UInputAction;
class UInputMappingContext;
class IAnjiaoInputApi;
class UAnjiaoUiService;
struct FInputActionValue;

UCLASS(ClassGroup = (Anjiao), meta = (BlueprintSpawnableComponent))
class ANJIAOPRESENTATION_API UAnjiaoInputCollectorComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UAnjiaoInputCollectorComponent();

	// ---- UActorComponent ----
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** 注入门控接口（装配根 D-7 经注册表取 IAnjiaoInputApi；采集侧不依赖 Sim）。 */
	void SetInputApi(IAnjiaoInputApi* InApi) { InputApi = InApi; }

	/** 注入 UI 服务（C12：攻击键经 EVT-UI-001 意图回模拟层，采集侧译意图后发布，契约 41）。 */
	void SetUiService(UAnjiaoUiService* InService) { UiService = InService; }

	/** 配置 Enhanced Input 资产（键位 ⛔OPEN-0248 留接缝；本批只接绑定形状，具体键值归内容批）。
	 *  [玩测脚手架]（第五十九批）：InGatherAction 可选（默认 nullptr 兼容 C8 调用）；
	 *  采集键 → EVT-UI-001 意图（ACT-GATHER 占位行，执行段归会话脚手架）；幂等可重入。 */
	void ConfigureInput(UInputMappingContext* InContext, UInputAction* InAttackAction, UInputAction* InMoveAction,
		UInputAction* InGatherAction = nullptr, UInputAction* InLookAction = nullptr);

private:
	/** 攻击键 → 意图 → 调一次 API-INP-001（零秒数、零判定结论）。 */
	void OnAttackTriggered(const FInputActionValue& Value);

	/** 移动轴 → 移动意图 → API-INP-006 ReportMovement（移动权威在移动组件，本组件只回报沿）。 */
	void OnMoveTriggered(const FInputActionValue& Value);

	/** [玩测脚手架] 采集键 → EVT-UI-001 意图（零秒数、零判定结论；执行段归会话）。 */
	void OnGatherTriggered(const FInputActionValue& Value);

	/** [玩测脚手架] 移动轴持续驱动 Pawn 位移（经移动组件判持锁/比率；位置权威归 Pawn）。 */
	void DrivePlaytestMovement(const FInputActionValue& Value);

	/** [玩测脚手架] 鼠标视角 → 控制器旋转（demo001 模板 Look 口径；相机随控制器）。 */
	void OnLookTriggered(const FInputActionValue& Value);

	/** [玩测脚手架] IMC 挂载（经 Pawn 的控制器取 LocalPlayer；幂等）。 */
	void EnsureMappingContextAdded();

	/** 门控接口（装配根注入；未注入则按键无副作用，不猜）。 */
	IAnjiaoInputApi* InputApi = nullptr;

	/** UI 服务（C12：攻击意图经 EVT-UI-001 发布；未注入则回退直调门控，兼容 C8 测试）。 */
	TObjectPtr<UAnjiaoUiService> UiService;

	/** Enhanced Input 绑定句柄（零 RUN-*）。 */
	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> MappingContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> AttackAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MoveAction;

	/** [玩测脚手架] 采集动作（可选；未配置则采集键无绑定）。 */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> GatherAction;

	/** [玩测脚手架] 鼠标视角动作（可选；未配置则视角键无绑定）。 */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> LookAction;

	/** 上次回报的移动状态（幂等沿，同门控 bLastMoving 口径）。 */
	bool bLastReportedMoving = false;

	/** [玩测脚手架] IMC 是否已挂载（幂等重挂守卫）。 */
	bool bMappingContextAdded = false;
};