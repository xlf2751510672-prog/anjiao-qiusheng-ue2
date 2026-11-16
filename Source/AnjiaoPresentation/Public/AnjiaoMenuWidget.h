// Anjiao · UAnjiaoMenuWidget — 存档/读档/设置/死亡三选一/休息/创建/加点菜单控件（C12；模块卡 32 §4 第二行）。
// 表现层控件：零 RUN-*；按钮点击只发布 EVT-UI-002~008 意图（发完即结束，不等待结果、不缓存结论）。
// 纪律：不自算保费/不判死亡/不判难度/不自判能否长休（全读权威读数或交意图回模拟层，GWT-UI-04/05）。
// U 组接缝：各菜单布局 ⛔OPEN-0249、引导 ⛔OPEN-0251 —— 正式布局不建（L3）。
// [玩测脚手架]（第五十九批）：NativeConstruct 代码搭按钮面板（创建/短休/长休/存档/读档），
//   全部经既有 SendXxxIntent 发意图；存档按钮亮灭只读 GetHudReadout().bCanSave（API-SAV-007 转抄）。
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "State/AnjiaoUiState.h"
#include "AnjiaoMenuWidget.generated.h"

class UAnjiaoUiService;
class UButton;
class UTextBlock;

UCLASS()
class ANJIAOPRESENTATION_API UAnjiaoMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 装配根注入 UI 服务（意图发布口）。 */
	void InitWithUiService(UAnjiaoUiService* InService);

	/** [玩测脚手架] 角色就位信号（会话在创建/读档生成角色后置 true）；
	 *  未就位时存档按钮刷新不读权威读数（负重 CapacityResolver 未绑定会断言）。 */
	void SetCharacterReady(bool bReady) { bCharacterReady = bReady; }

	// ---- 按钮→意图（蓝图调用；载荷零秒数零判定结论，发完即结束） ----

	/** 地牢面板：报价/入场/撤离（EVT-UI-002）。 */
	UFUNCTION(BlueprintCallable, Category = "Anjiao|UI")
	void SendDungeonIntent(EAnjiaoUiDungeonKind Kind, const TArray<int64>& InsuredEquipmentIds);

	/** 死亡三选一（EVT-UI-003；UI 不判死亡/不判难度）。 */
	UFUNCTION(BlueprintCallable, Category = "Anjiao|UI")
	void SendDeathChoiceIntent(EAnjiaoDeathChoice Choice);

	/** 手动存档（EVT-UI-004；按钮亮灭只读 API-SAV-007，本控件不自判）。 */
	UFUNCTION(BlueprintCallable, Category = "Anjiao|UI")
	void SendSaveManualIntent(const FString& DisplayName);

	/** 读档（EVT-UI-004）。 */
	UFUNCTION(BlueprintCallable, Category = "Anjiao|UI")
	void SendLoadSlotIntent(int32 SlotId);

	/** 换装（EVT-UI-005；先报价后起锁归 MOD-ITEM）。 */
	UFUNCTION(BlueprintCallable, Category = "Anjiao|UI")
	void SendSwapIntent(EAnjiaoSlot EquipSlot, int64 InstanceId, bool bUnequip);

	/** 新游戏/创建提交（EVT-UI-006；点购校验归创建链，UI 不自算消耗）。 */
	UFUNCTION(BlueprintCallable, Category = "Anjiao|UI")
	void SendCreateIntent(const FAnjiaoUiCreateIntent& Intent);

	/** 短休/长休（EVT-UI-007；UI 不自判能否长休）。 */
	UFUNCTION(BlueprintCallable, Category = "Anjiao|UI")
	void SendRestIntent(EAnjiaoRestKind RestKind, bool bSpendHitDie);

	/** 属性加点（EVT-UI-008；余额校验归 MOD-CHR，UI 不自算调整值）。 */
	UFUNCTION(BlueprintCallable, Category = "Anjiao|UI")
	void SendAllocatePointIntent(EAnjiaoAbility Attr, int32 NewScore);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	// ---- [玩测脚手架] 按钮面板（代码搭建；布局 ⛔OPEN-0249 正式稿不在此） ----
	void BuildPlaytestPanel();
	void RefreshPlaytestButtons();

	// 按钮回调（只调既有 SendXxxIntent；零 RUN-* 写、零反向调用）。
	UFUNCTION()
	void OnPlaytestCreateClicked();
	UFUNCTION()
	void OnPlaytestShortRestClicked();
	UFUNCTION()
	void OnPlaytestLongRestClicked();
	UFUNCTION()
	void OnPlaytestSaveClicked();
	UFUNCTION()
	void OnPlaytestLoadClicked();

	UPROPERTY(Transient)
	TObjectPtr<UAnjiaoUiService> UiService;

	/** [玩测脚手架] 角色就位信号（未就位时存档按钮刷新不读权威读数）。 */
	bool bCharacterReady = false;

	UPROPERTY(Transient)
	TObjectPtr<UButton> PlaytestSaveButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PlaytestStatusText;

	FDelegateHandle PlaytestRefreshHandle;
};
