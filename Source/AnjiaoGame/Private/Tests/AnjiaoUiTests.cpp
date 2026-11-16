// Anjiao · C12 MOD-UI 自动化判据（GWT-UI-03/04/05/07 运行时半 + 意图通路；静态半在 Scripts/ui_check.py）。
// 本测试在 AnjiaoGame 模块（依赖 Presentation，可含 UiService；Sim 不得依赖 Presentation，B-1）。
// 夹具复用 AnjiaoSim 的 C12 共享夹具（经相对路径包含；Game 依赖 Sim，头文件可达）。
// UI 纯只读（GWT-UI-01）：GetHudReadout 全数转抄权威读数；意图发布后由模拟层权威消费（零反向调用）。
#if WITH_DEV_AUTOMATION_TESTS

#include "../../AnjiaoSim/Private/Tests/AnjiaoC12Fixture.h"
#include "AnjiaoUiService.h"
#include "AnjiaoSettingsService.h"

using namespace AnjiaoC12;

namespace
{
	// 构造 UiService 并注入上游（夹具直构，免世界子系统自动收集）。
	UAnjiaoUiService* MakeUi(FFixture& F, TStrongObjectPtr<UAnjiaoUiService>& Holder)
	{
		Holder.Reset(NewObject<UAnjiaoUiService>(F.World.Get()));
		Holder->SetCharacterApi(F.Char.Get());
		Holder->SetItemApi(F.Item.Get());
		Holder->SetClockApi(F.Clock.Get());
		Holder->SetDunApi(F.Dun.Get());
		Holder->SetInputApi(F.Gate.Get());
		Holder->SetDamageableEventSource(F.Dmg.Get());
		return Holder.Get();
	}
}

// ============================================================ GWT-UI-03：HUD 四项可读（转抄权威读数）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoUi03Test, "Anjiao.Ui.GWT-UI-03.HudFourReadouts", Flags)
bool FAnjiaoUi03Test::RunTest(const FString& Parameters)
{
	FFixture F; F.Setup(false);
	TStrongObjectPtr<UAnjiaoUiService> UiHolder;
	UAnjiaoUiService* Ui = MakeUi(F, UiHolder);
	F.Char->SpendVigor(30, FName(TEXT("TEST-DRAIN")));
	F.Char->ApplyHungerDelta(-20, FName(TEXT("TEST-HUNGER")));
	const FAnjiaoUiHudReadout Hud = Ui->GetHudReadout();
	TestEqual(TEXT("HUD 体力转抄"), Hud.Vigor.CurrentValue, F.Char->GetPressureReadout(EAnjiaoPressureId::VIGOR).CurrentValue);
	TestEqual(TEXT("HUD 饥饿转抄"), Hud.Hunger.CurrentValue, F.Char->GetPressureReadout(EAnjiaoPressureId::HUNGER).CurrentValue);
	TestEqual(TEXT("HUD 理智转抄"), Hud.Sanity.CurrentValue, F.Char->GetPressureReadout(EAnjiaoPressureId::SANITY).CurrentValue);
	TestEqual(TEXT("HUD 负重转抄"), Hud.Encumbrance.CarriedKg, F.Item->GetEncumbranceReadout().CarriedKg);
	TestEqual(TEXT("HUD 时间转抄"), Hud.DisplaySimSeconds, F.Clock->GetSimSeconds());
	TestEqual(TEXT("HUD 日序转抄"), Hud.GameDay, F.Clock->GetGameDay());
	TestEqual(TEXT("HUD 金币转抄"), Hud.DisplayGold, F.Char->GetGoldBalance());
	return true;
}

// ============================================================ GWT-UI-04：地牢面板只读 + 伤害飘字事件流

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoUi04Test, "Anjiao.Ui.GWT-UI-04.DungeonPanelAndDamage", Flags)
bool FAnjiaoUi04Test::RunTest(const FString& Parameters)
{
	FFixture F; F.Setup(false);
	TStrongObjectPtr<UAnjiaoUiService> UiHolder;
	UAnjiaoUiService* Ui = MakeUi(F, UiHolder);
	const FAnjiaoUiHudReadout Hud = Ui->GetHudReadout();
	TestEqual(TEXT("地牢面板转抄（非远征）"), Hud.Dungeon.bActive, F.Dun->GetDungeonReadout().bActive);
	FAnjiaoDamageRequest Req;
	Req.Expr.Count = 1; Req.Expr.Faces = 4; Req.Type = EAnjiaoDamageType::SLASH;
	Req.SourceRowId = FName(TEXT("TEST-WPN"));
	F.Dmg->ApplyDamage(Req);
	TestTrue(TEXT("伤害飘字入环"), Ui->GetRecentDamageEvents().Num() >= 1);
	const FAnjiaoDamageResolved& Last = Ui->GetRecentDamageEvents().Last();
	TestEqual(TEXT("飘字转抄事件（目标行 ID）"), Last.TargetRowId, FName(TEXT("PLAYER")));
	return true;
}

// ============================================================ GWT-UI-05：存档按钮单来源（只读 API-SAV-007）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoUi05Test, "Anjiao.Ui.GWT-UI-05.SaveButtonSingleSource", Flags)
bool FAnjiaoUi05Test::RunTest(const FString& Parameters)
{
	FFixture F; F.Setup(true);
	TStrongObjectPtr<UAnjiaoUiService> UiHolder;
	UAnjiaoUiService* Ui = MakeUi(F, UiHolder);
	Ui->SetSaveApi(F.Save.Get());
	F.bCombatBlocks = false;
	TestTrue(TEXT("非战斗态存档按钮亮"), Ui->GetHudReadout().bCanSave);
	F.bCombatBlocks = true;
	TestFalse(TEXT("战斗态存档按钮灭"), Ui->GetHudReadout().bCanSave);
	F.Teardown();
	return true;
}

// ============================================================ 意图通路：EVT-UI-001~008 发布（零反向调用）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoUiIntentTest, "Anjiao.Ui.Intent.PublishOnly", Flags)
bool FAnjiaoUiIntentTest::RunTest(const FString& Parameters)
{
	FFixture F; F.Setup(false);
	TStrongObjectPtr<UAnjiaoUiService> UiHolder;
	UAnjiaoUiService* Ui = MakeUi(F, UiHolder);
	int32 ActionCount = 0, DungeonCount = 0, DeathCount = 0, SaveCount = 0;
	int32 SwapCount = 0, CreateCount = 0, RestCount = 0, AllocateCount = 0;
	Ui->OnActionIntent().AddLambda([&](const FAnjiaoUiActionIntent&) { ++ActionCount; });
	Ui->OnDungeonIntent().AddLambda([&](const FAnjiaoUiDungeonIntent&) { ++DungeonCount; });
	Ui->OnDeathChoiceIntent().AddLambda([&](const FAnjiaoUiDeathIntent&) { ++DeathCount; });
	Ui->OnSaveIntent().AddLambda([&](const FAnjiaoUiSaveIntent&) { ++SaveCount; });
	Ui->OnSwapIntent().AddLambda([&](const FAnjiaoUiSwapIntent&) { ++SwapCount; });
	Ui->OnCreateIntent().AddLambda([&](const FAnjiaoUiCreateIntent&) { ++CreateCount; });
	Ui->OnRestIntent().AddLambda([&](const FAnjiaoUiRestIntent&) { ++RestCount; });
	Ui->OnAllocatePointIntent().AddLambda([&](const FAnjiaoUiAllocateIntent&) { ++AllocateCount; });

	FAnjiaoUiActionIntent A; A.ActionRowId = FName(TEXT("ACT-EXEC-ATTACK-MELEE")); Ui->PublishActionIntent(A);
	FAnjiaoUiDungeonIntent D; D.Kind = EAnjiaoUiDungeonKind::QUOTE; Ui->PublishDungeonIntent(D);
	FAnjiaoUiDeathIntent De; De.Choice = EAnjiaoDeathChoice::LOAD_RECENT; Ui->PublishDeathChoiceIntent(De);
	FAnjiaoUiSaveIntent S; S.Kind = EAnjiaoUiSaveKind::SAVE_MANUAL; Ui->PublishSaveIntent(S);
	FAnjiaoUiSwapIntent Sw; Sw.Slot = EAnjiaoSlot::MAIN; Ui->PublishSwapIntent(Sw);
	FAnjiaoUiCreateIntent C; C.Kind = EAnjiaoUiCreateKind::NEW_GAME; Ui->PublishCreateIntent(C);
	FAnjiaoUiRestIntent R; R.RestKind = EAnjiaoRestKind::SHORT; Ui->PublishRestIntent(R);
	FAnjiaoUiAllocateIntent Al; Al.Attr = EAnjiaoAbility::STR; Al.NewScore = 12; Ui->PublishAllocatePointIntent(Al);

	TestEqual(TEXT("动作意图恰一条"), ActionCount, 1);
	TestEqual(TEXT("地牢意图恰一条"), DungeonCount, 1);
	TestEqual(TEXT("死亡意图恰一条"), DeathCount, 1);
	TestEqual(TEXT("存档意图恰一条"), SaveCount, 1);
	TestEqual(TEXT("换装意图恰一条"), SwapCount, 1);
	TestEqual(TEXT("创建意图恰一条"), CreateCount, 1);
	TestEqual(TEXT("休息意图恰一条"), RestCount, 1);
	TestEqual(TEXT("加点意图恰一条"), AllocateCount, 1);
	return true;
}

// ============================================================ GWT-UI-07：设置与进度分离（运行时半）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoUi07Test, "Anjiao.Ui.GWT-UI-07.SettingsSeparate", Flags)
bool FAnjiaoUi07Test::RunTest(const FString& Parameters)
{
	FFixture F; F.Setup(true);
	TStrongObjectPtr<UAnjiaoSettingsService> SettingsHolder;
	SettingsHolder.Reset(NewObject<UAnjiaoSettingsService>(F.Host.Get()));
	TWeakObjectPtr<UAnjiaoSaveSubsystem> WeakSave(F.Save.Get());
	SettingsHolder->SetSettingsIo(
		[WeakSave]() -> FAnjiaoSettings { UAnjiaoSaveSubsystem* S = WeakSave.Get(); return S ? S->GetSettings() : FAnjiaoSettings(); },
		[WeakSave](const FAnjiaoSettings& In) -> bool { UAnjiaoSaveSubsystem* S = WeakSave.Get(); return S ? S->PersistSettings(In) : false; });
	SettingsHolder->SetMasterVolume(500);
	SettingsHolder->SetKeyOverride(FName(TEXT("ACT-EXEC-ATTACK-MELEE")), FName(TEXT("LeftMouseButton")));
	SettingsHolder->SetUiPref(FName(TEXT("PREF-SHOW-DAMAGE")), 1);
	TestEqual(TEXT("音量落盘"), F.Save->GetSettings().MasterVolume, 500);
	TestEqual(TEXT("键位覆盖落盘"), F.Save->GetSettings().KeyOverrides.Num(), 1);
	TestEqual(TEXT("偏好落盘"), F.Save->GetSettings().UiPrefs.Num(), 1);
	TestEqual(TEXT("设置独立小版本 1"), F.Save->GetSettings().SettingsVersion, 1);
	F.Save->RequestSave(EAnjiaoSaveTrigger::PHASE_CHANGE, 0);
	F.Save->DrainPendingForTest();
	// 进度槽版本读已写槽 header（CollectSlot 只收面、header 由 MOD-SAV 写盘时盖章，GWT-UI-07）。
	TestTrue(TEXT("进度槽已写"), F.Save->ListSlots().Num() >= 1);
	const int32 SlotId = F.Save->ListSlots()[0].SlotId;
	TestEqual(TEXT("进度槽版本 10（与设置无关）"), F.Save->GetHeader(SlotId).SchemaVersion, 10);
	F.Teardown();
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
