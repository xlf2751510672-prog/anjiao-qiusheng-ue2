// Anjiao · UAnjiaoPlaytestLogWidget — [玩测脚手架] 右下角战斗/采集日志（R6 后玩测反馈批）。
// 表现层控件（装配根挂视口）：只转抄装配侧已格式化的事件行（攻击解析/采集结果），零 RUN-* 写、零自算。
// 布局为玩测临时占位（正式 HUD 布局仍 ⛔OPEN-0249，不代决）；条目环形缓冲，旧条目自动淘汰。
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AnjiaoPlaytestLogWidget.generated.h"

class UTextBlock;

UCLASS()
class ANJIAOPRESENTATION_API UAnjiaoPlaytestLogWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 追加一行日志（装配侧格式化好的事实行；自动换行渲染，超限淘汰最旧）。 */
	void AppendLine(const FString& Line);

protected:
	virtual void NativeOnInitialized() override;

private:
	void RefreshText();

	/** [玩测脚手架] 显示行数上限（呈现侧参数，非规则数值）。 */
	static constexpr int32 MaxLines = 14;

	TArray<FString> Lines;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LogText;
};