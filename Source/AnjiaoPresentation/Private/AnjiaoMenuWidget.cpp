// Anjiao · UAnjiaoMenuWidget 实现（C12；按钮→意图薄壳，布局 ⛔OPEN-0249）。
// 只发布 EVT-UI-002~008 意图（发完即结束）；零 RUN-* 写、零自算保费/死亡/难度/长休判定。
// [玩测脚手架]（第五十九批）：代码搭按钮面板（创建/短休/长休/存档/读档），全部经既有 SendXxxIntent；
//   存档按钮亮灭只读 GetHudReadout().bCanSave（API-SAV-007 转抄，GWT-UI-05）；布局为玩测占位。
#include "AnjiaoMenuWidget.h"
#include "AnjiaoUiService.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Styling/SlateColor.h"

void UAnjiaoMenuWidget::InitWithUiService(UAnjiaoUiService* InService)
{
	UiService = InService;
}

void UAnjiaoMenuWidget::SendDungeonIntent(EAnjiaoUiDungeonKind Kind, const TArray<int64>& InsuredEquipmentIds)
{
	if (UiService == nullptr) { return; }
	FAnjiaoUiDungeonIntent Intent;
	Intent.Kind = Kind;
	Intent.InsuredEquipmentIds = InsuredEquipmentIds;
	UiService->PublishDungeonIntent(Intent);
}

void UAnjiaoMenuWidget::SendDeathChoiceIntent(EAnjiaoDeathChoice Choice)
{
	if (UiService == nullptr) { return; }
	FAnjiaoUiDeathIntent Intent;
	Intent.Choice = Choice;
	UiService->PublishDeathChoiceIntent(Intent);
}

void UAnjiaoMenuWidget::SendSaveManualIntent(const FString& DisplayName)
{
	if (UiService == nullptr) { return; }
	FAnjiaoUiSaveIntent Intent;
	Intent.Kind = EAnjiaoUiSaveKind::SAVE_MANUAL;
	Intent.DisplayName = DisplayName;
	UiService->PublishSaveIntent(Intent);
}

void UAnjiaoMenuWidget::SendLoadSlotIntent(int32 SlotId)
{
	if (UiService == nullptr) { return; }
	FAnjiaoUiSaveIntent Intent;
	Intent.Kind = EAnjiaoUiSaveKind::LOAD_SLOT;
	Intent.SlotId = SlotId;
	UiService->PublishSaveIntent(Intent);
}

void UAnjiaoMenuWidget::SendSwapIntent(EAnjiaoSlot EquipSlot, int64 InstanceId, bool bUnequip)
{
	if (UiService == nullptr) { return; }
	FAnjiaoUiSwapIntent Intent;
	Intent.Slot = EquipSlot;
	Intent.InstanceId = InstanceId;
	Intent.bUnequip = bUnequip;
	UiService->PublishSwapIntent(Intent);
}

void UAnjiaoMenuWidget::SendCreateIntent(const FAnjiaoUiCreateIntent& Intent)
{
	if (UiService == nullptr) { return; }
	UiService->PublishCreateIntent(Intent);
}

void UAnjiaoMenuWidget::SendRestIntent(EAnjiaoRestKind RestKind, bool bSpendHitDie)
{
	if (UiService == nullptr) { return; }
	FAnjiaoUiRestIntent Intent;
	Intent.RestKind = RestKind;
	Intent.bSpendHitDie = bSpendHitDie;
	UiService->PublishRestIntent(Intent);
}

void UAnjiaoMenuWidget::SendAllocatePointIntent(EAnjiaoAbility Attr, int32 NewScore)
{
	if (UiService == nullptr) { return; }
	FAnjiaoUiAllocateIntent Intent;
	Intent.Attr = Attr;
	Intent.NewScore = NewScore;
	UiService->PublishAllocatePointIntent(Intent);
}

// ============================================================ [玩测脚手架] 按钮面板

void UAnjiaoMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	// [玩测脚手架修复] 面板须在 NativeOnInitialized 构建（Initialize 内、TakeWidget 之前）。
	// 根因：NativeConstruct 晚于 TakeWidget，SWidget 已缓存空树 ⇒ 按钮永不进 Slate 布局（实测几何空、树无文本）。
	BuildPlaytestPanel();
}

void UAnjiaoMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (UiService != nullptr)
	{
		PlaytestRefreshHandle = UiService->OnHudRefresh().AddUObject(this, &UAnjiaoMenuWidget::RefreshPlaytestButtons);
	}
	RefreshPlaytestButtons();
}

void UAnjiaoMenuWidget::NativeDestruct()
{
	if (UiService != nullptr && PlaytestRefreshHandle.IsValid())
	{
		UiService->OnHudRefresh().Remove(PlaytestRefreshHandle);
		PlaytestRefreshHandle.Reset();
	}
	Super::NativeDestruct();
}

void UAnjiaoMenuWidget::BuildPlaytestPanel()
{
	// [玩测脚手架] 右上角竖排按钮（无正式布局；⛔OPEN-0249 留接缝）。按钮只发意图，不等待结果。
	if (WidgetTree == nullptr || PlaytestSaveButton != nullptr)
	{
		return;
	}
	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("PlaytestMenuCanvas"));
	if (Canvas == nullptr)
	{
		return;
	}
	WidgetTree->RootWidget = Canvas;

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PlaytestMenuBox"));
	if (Box == nullptr)
	{
		return;
	}
	UCanvasPanelSlot* BoxSlot = Canvas->AddChildToCanvas(Box);
	if (BoxSlot != nullptr)
	{
		BoxSlot->SetAnchors(FAnchors(1.0f, 0.0f, 1.0f, 0.0f));
		BoxSlot->SetAlignment(FVector2D(1.0f, 0.0f));
		BoxSlot->SetPosition(FVector2D(-16.0f, 16.0f));
		BoxSlot->SetAutoSize(true);
	}

	// 标题行（玩测脚手架标注）。
	UTextBlock* Title = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PlaytestMenuTitle"));
	if (Title != nullptr)
	{
		Title->SetText(FText::FromString(TEXT("[玩测脚手架] 意图按钮")));
		Title->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.9f, 0.5f, 1.0f)));
		Box->AddChildToVerticalBox(Title);
	}

	// 按钮工厂：文本 + 回调（回调只调既有 SendXxxIntent）。
	auto MakeButton = [&](const TCHAR* Label, FName SlotName) -> UButton*
	{
		UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), SlotName);
		if (Button == nullptr)
		{
			return nullptr;
		}
		UTextBlock* ButtonText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), FName(FString(SlotName.ToString()) + TEXT("Text")));
		if (ButtonText != nullptr)
		{
			ButtonText->SetText(FText::FromString(Label));
			Button->AddChild(ButtonText);
		}
		UVerticalBoxSlot* BtnSlot = Box->AddChildToVerticalBox(Button);
		if (BtnSlot != nullptr)
		{
			BtnSlot->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 0.0f));
		}
		return Button;
	};

	if (UButton* CreateBtn = MakeButton(TEXT("创建角色（默认点购）"), TEXT("PlaytestCreateBtn")))
	{
		CreateBtn->OnClicked.AddDynamic(this, &UAnjiaoMenuWidget::OnPlaytestCreateClicked);
	}
	if (UButton* ShortBtn = MakeButton(TEXT("短休（消耗生命骰）"), TEXT("PlaytestShortRestBtn")))
	{
		ShortBtn->OnClicked.AddDynamic(this, &UAnjiaoMenuWidget::OnPlaytestShortRestClicked);
	}
	if (UButton* LongBtn = MakeButton(TEXT("长休（需床铺载体）"), TEXT("PlaytestLongRestBtn")))
	{
		LongBtn->OnClicked.AddDynamic(this, &UAnjiaoMenuWidget::OnPlaytestLongRestClicked);
	}
	PlaytestSaveButton = MakeButton(TEXT("手动存档"), TEXT("PlaytestSaveBtn"));
	if (PlaytestSaveButton != nullptr)
	{
		PlaytestSaveButton->OnClicked.AddDynamic(this, &UAnjiaoMenuWidget::OnPlaytestSaveClicked);
	}
	if (UButton* LoadBtn = MakeButton(TEXT("读档（最近槽）"), TEXT("PlaytestLoadBtn")))
	{
		LoadBtn->OnClicked.AddDynamic(this, &UAnjiaoMenuWidget::OnPlaytestLoadClicked);
	}

	// 状态行（只读转抄存档闸门；零自判）。
	PlaytestStatusText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PlaytestMenuStatus"));
	if (PlaytestStatusText != nullptr)
	{
		PlaytestStatusText->SetColorAndOpacity(FSlateColor(FLinearColor(0.7f, 0.8f, 0.9f, 1.0f)));
		Box->AddChildToVerticalBox(PlaytestStatusText);
	}
}

void UAnjiaoMenuWidget::RefreshPlaytestButtons()
{
	// [玩测脚手架] 存档按钮亮灭只读 GetHudReadout().bCanSave（API-SAV-007 转抄；UI 不自造脱战计时）。
	if (UiService == nullptr)
	{
		return;
	}
	// 角色就位守卫：未就位时权威读数（负重 CapacityResolver 等）未绑定，读 GetHudReadout 会断言。
	if (!bCharacterReady)
	{
		if (PlaytestSaveButton != nullptr)
		{
			PlaytestSaveButton->SetIsEnabled(false);
		}
		if (PlaytestStatusText != nullptr)
		{
			PlaytestStatusText->SetText(FText::FromString(TEXT("存档闸门：角色未创建")));
		}
		return;
	}
	const FAnjiaoUiHudReadout R = UiService->GetHudReadout();
	if (PlaytestSaveButton != nullptr)
	{
		PlaytestSaveButton->SetIsEnabled(R.bCanSave);
	}
	if (PlaytestStatusText != nullptr)
	{
		PlaytestStatusText->SetText(FText::FromString(
			R.bCanSave ? TEXT("存档闸门：可存") : TEXT("存档闸门：拒绝（权威 API-SAV-007）")));
	}
}

void UAnjiaoMenuWidget::OnPlaytestCreateClicked()
{
	// [玩测脚手架] 一键提交默认角色创建意图（EVT-UI-006 SUBMIT_CREATE → RunCreateChain → Pawn 生成）。
	// 默认点购 17/12/14/10/8/8 = 27 点（预算校验归创建链，UI 不自算消耗）；战士/防御风格/标准难度。
	FAnjiaoUiCreateIntent Intent;
	Intent.Kind = EAnjiaoUiCreateKind::SUBMIT_CREATE;
	Intent.BaseScores.Add(EAnjiaoAbility::STR, 17);
	Intent.BaseScores.Add(EAnjiaoAbility::DEX, 12);
	Intent.BaseScores.Add(EAnjiaoAbility::CON, 14);
	Intent.BaseScores.Add(EAnjiaoAbility::INT, 10);
	Intent.BaseScores.Add(EAnjiaoAbility::WIS, 8);
	Intent.BaseScores.Add(EAnjiaoAbility::CHA, 8);
	Intent.ClassRowId = FName(TEXT("CLS-CLASS-FIGHTER"));
	Intent.ProficiencyRowIds.Add(FName(TEXT("CLS-PROF-ATHLETICS")));
	Intent.FightingStyleRowId = FName(TEXT("CLS-STYLE-DEFENSE"));
	Intent.Difficulty = EAnjiaoDifficulty::SIMPLE;
	SendCreateIntent(Intent);
}

void UAnjiaoMenuWidget::OnPlaytestShortRestClicked()
{
	// [玩测脚手架] 短休意图（EVT-UI-007；消耗一颗生命骰由玩家决定，此处默认消耗）。
	SendRestIntent(EAnjiaoRestKind::SHORT, /*bSpendHitDie*/ true);
}

void UAnjiaoMenuWidget::OnPlaytestLongRestClicked()
{
	// [玩测脚手架] 长休意图（EVT-UI-007；能否长休归 MOD-CHR 判定，UI 不自判）。
	SendRestIntent(EAnjiaoRestKind::LONG, /*bSpendHitDie*/ false);
}

void UAnjiaoMenuWidget::OnPlaytestSaveClicked()
{
	// [玩测脚手架] 手动存档意图（EVT-UI-004；槽名玩测占位）。
	SendSaveManualIntent(TEXT("玩测手动档"));
}

void UAnjiaoMenuWidget::OnPlaytestLoadClicked()
{
	// [玩测脚手架] 读档意图（EVT-UI-004；最近自动档槽，经 API-SAV-005 读口转抄；无槽 ⇒ 0 权威拒载发故障事件）。
	const int32 SlotId = UiService != nullptr ? UiService->GetMostRecentAutoSlotId() : 0;
	SendLoadSlotIntent(SlotId);
}