// Anjiao · UAnjiaoHudWidget 实现（C12；HUD 主控件薄壳，布局 ⛔OPEN-0249）。
// 只绑 UiService 只读快照 + 订阅刷新通知；零 RUN-* 写、零自算读数（GWT-UI-03）。
// [玩测脚手架]（第五十九批）：代码搭数字读数面板，全数转抄 GetHudReadout 实际字段 + HP 只读口；
//   布局为玩测临时占位（正式布局 ⛔OPEN-0249 不代决）；面板只读渲染，按钮在 Menu 控件。
#include "AnjiaoHudWidget.h"
#include "AnjiaoUiService.h"
#include "Services/AnjiaoCombatApi.h"
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Styling/SlateColor.h"

void UAnjiaoHudWidget::InitWithUiService(UAnjiaoUiService* InService)
{
	UiService = InService;
}

FAnjiaoUiHudReadout UAnjiaoHudWidget::GetHudReadout() const
{
	return UiService ? UiService->GetHudReadout() : FAnjiaoUiHudReadout();
}

const TArray<FAnjiaoDamageResolved>& UAnjiaoHudWidget::GetRecentDamageEvents() const
{
	static const TArray<FAnjiaoDamageResolved> Empty;
	return UiService ? UiService->GetRecentDamageEvents() : Empty;
}

void UAnjiaoHudWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	// [玩测脚手架修复] 面板须在 TakeWidget 之前构建（同 Menu 根因：NativeConstruct 晚于 SWidget 缓存）。
	BuildPlaytestPanel();
}

void UAnjiaoHudWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (UiService != nullptr)
	{
		RefreshHandle = UiService->OnHudRefresh().AddUObject(this, &UAnjiaoHudWidget::HandleHudRefresh);
	}
	RefreshPlaytestText();
}

void UAnjiaoHudWidget::NativeDestruct()
{
	if (UiService != nullptr && RefreshHandle.IsValid())
	{
		UiService->OnHudRefresh().Remove(RefreshHandle);
		RefreshHandle.Reset();
	}
	Super::NativeDestruct();
}

void UAnjiaoHudWidget::HandleHudRefresh()
{
	// 事件驱动刷新（蓝图实现具体渲染；布局 ⛔OPEN-0249，本批只交通路）。
	RefreshPlaytestText();
	OnHudRefreshed();
}

// ============================================================ [玩测脚手架] 数字读数面板

void UAnjiaoHudWidget::BuildPlaytestPanel()
{
	// [玩测脚手架] 代码搭一块左上角数字读数文本（无正式布局；⛔OPEN-0249 留接缝）。
	if (WidgetTree == nullptr || PlaytestReadoutText != nullptr)
	{
		return;
	}
	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("PlaytestCanvas"));
	if (Canvas == nullptr)
	{
		return;
	}
	WidgetTree->RootWidget = Canvas;
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PlaytestReadout"));
	if (Text == nullptr)
	{
		return;
	}
	Text->SetText(FText::FromString(TEXT("[玩测脚手架] HUD 就绪")));
	Text->SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.95f, 1.0f, 1.0f)));
	FSlateFontInfo Font = Text->GetFont();
	Font.Size = 16;
	Text->SetFont(Font);
	UCanvasPanelSlot* CanvasSlot = Canvas->AddChildToCanvas(Text);
	if (CanvasSlot != nullptr)
	{
		CanvasSlot->SetPosition(FVector2D(16.0f, 16.0f));
		CanvasSlot->SetAutoSize(true);
	}
	PlaytestReadoutText = Text;
}

void UAnjiaoHudWidget::RefreshPlaytestText()
{
	// [玩测脚手架] 全数转抄权威读数（零自算）：GetHudReadout 实际字段 + HP 只读口 + 最近伤害飘字。
	if (PlaytestReadoutText == nullptr)
	{
		return;
	}
	// 角色就位守卫：HP 源未注入 = 角色未创建 ⇒ 权威读数（负重 CapacityResolver 等）未绑定，
	// 此时读 GetHudReadout 会触发断言（C12 遗留"创建前 UI 渲染"缺口）。显示占位，待创建后刷新事件驱动。
	if (HpSource == nullptr)
	{
		PlaytestReadoutText->SetText(FText::FromString(
			TEXT("[玩测脚手架] HUD（布局 ⛔OPEN-0249 占位）\n角色未创建 —— 点右上「创建角色」开始")));
		return;
	}
	const FAnjiaoUiHudReadout R = GetHudReadout();

	// HP（IAnjiaoDamageableApi 只读口；未注入显示 --）。
	FString HpLine = TEXT("HP --/--");
	if (HpSource != nullptr)
	{
		HpLine = FString::Printf(TEXT("HP %d/%d"), HpSource->GetCurrentHp(), HpSource->GetMaxHp());
	}

	// 时间（GameDay + ClockOfDay 转抄；相位显示语义名）。
	const TCHAR* PhaseName = (R.ClockOfDay.Phase == EAnjiaoDayPhase::DAY) ? TEXT("昼") : TEXT("夜");

	FString Out;
	Out += TEXT("[玩测脚手架] HUD（布局 ⛔OPEN-0249 占位）\n");
	Out += HpLine + TEXT("\n");
	Out += FString::Printf(TEXT("饥饿 %d/%d  体力 %d/%d  理智 %d/%d\n"),
		R.Hunger.CurrentValue, R.Hunger.Cap, R.Vigor.CurrentValue, R.Vigor.Cap, R.Sanity.CurrentValue, R.Sanity.Cap);
	Out += FString::Printf(TEXT("金币 %.0f  负重 %.1f kg\n"), R.DisplayGold, R.Encumbrance.CarriedKg);
	Out += FString::Printf(TEXT("第 %d 日 %02d:%02d（%s）  模拟秒 %lld\n"),
		R.GameDay, R.ClockOfDay.Hour, R.ClockOfDay.Minute, PhaseName, R.DisplaySimSeconds);
	Out += FString::Printf(TEXT("存档可用：%s\n"), R.bCanSave ? TEXT("是") : TEXT("否（战斗中等，权威 API-SAV-007）"));

	// 最近伤害飘字（事件流转抄，取末三条）。
	const TArray<FAnjiaoDamageResolved>& Events = GetRecentDamageEvents();
	if (Events.Num() > 0)
	{
		Out += TEXT("伤害飘字：");
		const int32 First = FMath::Max(0, Events.Num() - 3);
		for (int32 I = First; I < Events.Num(); ++I)
		{
			const FAnjiaoDamageResolved& E = Events[I];
			Out += FString::Printf(TEXT("[%s#%lld %d→%d] "), *E.TargetRowId.ToString(), E.TargetInstanceId, E.HpBefore, E.HpAfter);
		}
		Out += TEXT("\n");
	}
	PlaytestReadoutText->SetText(FText::FromString(Out));
}