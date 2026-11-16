// Anjiao · UAnjiaoPlaytestLogWidget 实现（[玩测脚手架] 右下角战斗/采集日志）。
// 手法同 UAnjiaoHudWidget 玩测面板：NativeOnInitialized 代码搭控件（早于 TakeWidget 缓存）；
// 只渲染装配侧推送的事实行，零规则读写；锚点右下，文本向上增长不越屏。
#include "AnjiaoPlaytestLogWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Styling/SlateColor.h"

void UAnjiaoPlaytestLogWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (WidgetTree == nullptr || LogText != nullptr)
	{
		return;
	}
	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("PlaytestLogCanvas"));
	if (Canvas == nullptr)
	{
		return;
	}
	WidgetTree->RootWidget = Canvas;
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PlaytestLogText"));
	if (Text == nullptr)
	{
		return;
	}
	Text->SetText(FText::FromString(TEXT("[玩测日志] 就绪（攻击/采集事实行）")));
	Text->SetColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.9f, 0.6f, 1.0f)));
	FSlateFontInfo Font = Text->GetFont();
	Font.Size = 14;
	Text->SetFont(Font);
	Text->SetAutoWrapText(true);
	UCanvasPanelSlot* CanvasSlot = Canvas->AddChildToCanvas(Text);
	if (CanvasSlot != nullptr)
	{
		// 右下角锚点：槽位相对锚点定位，文本向左上增长（AutoSize 随内容撑开）。
		CanvasSlot->SetAnchors(FAnchors(1.0f, 1.0f, 1.0f, 1.0f));
		CanvasSlot->SetAlignment(FVector2D(1.0f, 1.0f));
		CanvasSlot->SetPosition(FVector2D(-16.0f, -16.0f));
		CanvasSlot->SetAutoSize(true);
		CanvasSlot->SetZOrder(10);
	}
	LogText = Text;
}

void UAnjiaoPlaytestLogWidget::AppendLine(const FString& Line)
{
	Lines.Add(Line);
	while (Lines.Num() > MaxLines)
	{
		Lines.RemoveAt(0);
	}
	RefreshText();
}

void UAnjiaoPlaytestLogWidget::RefreshText()
{
	if (LogText == nullptr)
	{
		return;
	}
	FString Out = TEXT("[玩测日志] 攻击/采集\n");
	for (const FString& L : Lines)
	{
		Out += L;
		Out += TEXT("\n");
	}
	LogText->SetText(FText::FromString(Out));
}