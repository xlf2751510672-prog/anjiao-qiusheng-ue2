// Anjiao · UAnjiaoHudWidget — HUD 主控件（C12；模块卡 32 §4 第一行，UMG 原生不用 CommonUI）。
// 表现层控件（随玩家 Pawn 视口，装配根挂视口）：零 RUN-*（只持控件绑定与刷新缓存）。
// 纪律：只绑 UAnjiaoUiService 只读快照渲染四项可读 + 地牢面板；不自算任何读数（GWT-UI-03/04）。
// U 组接缝：HUD 布局/信息层级/界面清单 ⛔OPEN-0249 —— 正式布局不建（L3）。
// [玩测脚手架]（第五十九批）：NativeConstruct 代码搭数字读数面板（全数转抄 GetHudReadout 实际字段
//   + HP 经注入的 IAnjiaoDamageableApi 只读口）；布局为玩测临时占位，正式布局仍归 ⛔OPEN-0249。
// 刷新由事件驱动（订阅 UiService OnHudRefresh）；逐帧插值属呈现侧动画，不读规则、不写 RUN-*（模块卡 §6）。
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Services/AnjiaoUiApi.h"
#include "AnjiaoHudWidget.generated.h"

class UAnjiaoUiService;
class IAnjiaoDamageableApi;
class UTextBlock;

UCLASS()
class ANJIAOPRESENTATION_API UAnjiaoHudWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 装配根注入 UI 服务（只读消费面 + 刷新通知）。 */
	void InitWithUiService(UAnjiaoUiService* InService);

	/** [玩测脚手架] HP 只读源（玩家可伤组件经装配根注入；Core 接口，B-1；未注入则 HP 行显示缺省）。 */
	void SetHpReadoutSource(IAnjiaoDamageableApi* InSource) { HpSource = InSource; }

	/** 当前只读快照（控件绑定用；全数转抄权威读数，零自算）。 */
	UFUNCTION(BlueprintPure, Category = "Anjiao|UI")
	FAnjiaoUiHudReadout GetHudReadout() const;

	/** 伤害飘字事件流（EVT-CHT-001 转抄；只读）。 */
	UFUNCTION(BlueprintPure, Category = "Anjiao|UI")
	const TArray<FAnjiaoDamageResolved>& GetRecentDamageEvents() const;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	/** 刷新回调（事件驱动；蓝图可实现具体渲染，布局 ⛔OPEN-0249）。 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Anjiao|UI")
	void OnHudRefreshed();

private:
	void HandleHudRefresh();

	// ---- [玩测脚手架] 数字读数面板（代码搭建；布局 ⛔OPEN-0249 正式稿不在此） ----
	void BuildPlaytestPanel();
	void RefreshPlaytestText();

	UPROPERTY(Transient)
	TObjectPtr<UAnjiaoUiService> UiService;

	/** [玩测脚手架] HP 只读源（装配根注入；零自算）。 */
	IAnjiaoDamageableApi* HpSource = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PlaytestReadoutText;

	FDelegateHandle RefreshHandle;
};
