// Anjiao · UAnjiaoHealthBarWidget 实现 — [玩测脚手架] 头顶血条（只读 HP）。
#include "AnjiaoHealthBarWidget.h"
#include "Services/AnjiaoCombatApi.h"
#include "Blueprint/WidgetTree.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Styling/SlateColor.h"

void UAnjiaoHealthBarWidget::SetSource(IAnjiaoDamageableApi* InSource)
{
	Source = InSource;
}

void UAnjiaoHealthBarWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	// 面板须在 TakeWidget 之前构建（同 Menu/HUD 根因）。
	if (WidgetTree == nullptr || Bar != nullptr)
	{
		return;
	}
	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("HealthBarBox"));
	if (Box == nullptr)
	{
		return;
	}
	WidgetTree->RootWidget = Box;

	Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("HealthBarLabel"));
	if (Label != nullptr)
	{
		Label->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.85f, 0.85f, 1.0f)));
		FSlateFontInfo Font = Label->GetFont();
		Font.Size = 12;
		Label->SetFont(Font);
		Box->AddChildToVerticalBox(Label);
	}
	Bar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("HealthBar"));
	if (Bar != nullptr)
	{
		Bar->SetFillColorAndOpacity(FLinearColor(0.8f, 0.15f, 0.15f, 1.0f));
		UVerticalBoxSlot* BarSlot = Box->AddChildToVerticalBox(Bar);
		if (BarSlot != nullptr)
		{
			BarSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}
		Bar->SetPercent(1.0f);
	}
}

void UAnjiaoHealthBarWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (Source == nullptr)
	{
		return;
	}
	const int32 Hp = Source->GetCurrentHp();
	const int32 Max = Source->GetMaxHp();
	if (Bar != nullptr)
	{
		Bar->SetPercent(Max > 0 ? FMath::Clamp(static_cast<float>(Hp) / static_cast<float>(Max), 0.0f, 1.0f) : 0.0f);
	}
	if (Label != nullptr)
	{
		Label->SetText(FText::FromString(FString::Printf(TEXT("%d / %d"), Hp, Max)));
	}
}