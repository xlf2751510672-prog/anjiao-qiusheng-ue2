// Anjiao · AnjiaoGameSession 实现（C12；SEQ-CHAR-CREATE 步序 + 意图路由 + Pawn 生成单入口）。
// 装配侧零业务规则（B-4）：步序编排 + Pawn 生成 + 接缝注入；各面经既有写入口（I-C1）。
// 创建链零字段零随机零 HP 直写（I-C1/C2/C3）；链内零 Flush（I-C8）；派生量零入档（I-C4）。
// Pawn 生成权威唯一（I-C7）：SpawnActor 只在 SpawnCharacterPawn 一处（读档 L7 同入口）。
#include "AnjiaoGameSession.h"
#include "AnjiaoCharacterPawn.h"
#include "AnjiaoUiService.h"
#include "AnjiaoSettingsService.h"
#include "AnjiaoHudWidget.h"
#include "AnjiaoMenuWidget.h"
#include "AnjiaoPlaytestLogWidget.h"
#include "AnjiaoInputCollectorComponent.h"
#include "AnjiaoCharacterMoveComponent.h"
#include "AnjiaoMeleeWindowNotify.h"
#include "AnjiaoMeleeSweepComponent.h"
#include "AnjiaoPlaytestScaffold.h"
#include "AnjiaoPlaytestDummy.h"
#include "Components/CapsuleComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Services/AnjiaoEcoApi.h"
#include "Eco/AnjiaoEcoCfgView.h"
#include "Eco/AnjiaoEcoSubsystem.h"
#include "AnjiaoSaveFile.h"
#include "Misc/Paths.h"
#include "Services/AnjiaoServiceRegistry.h"
#include "Services/AnjiaoAttributeRules.h"
#include "Services/AnjiaoStackRules.h"
#include "Services/AnjiaoTimeRules.h"
#include "Services/AnjiaoCharacterApi.h"
#include "Services/AnjiaoClsApi.h"
#include "Services/AnjiaoItemApi.h"
#include "Services/AnjiaoCombatApi.h"
#include "Services/AnjiaoInputApi.h"
#include "Services/AnjiaoDunApi.h"
#include "Services/AnjiaoSaveApi.h"
#include "Services/AnjiaoWorldApi.h"
#include "Services/AnjiaoContentApi.h"
#include "Character/AnjiaoCharacterComponent.h"
#include "Character/AnjiaoPressureTickService.h"
#include "Progression/AnjiaoProgressionComponent.h"
#include "Combat/AnjiaoDamageableComponent.h"
#include "Combat/AnjiaoCombatSubsystem.h"
#include "Combat/AnjiaoDiceService.h"
#include "Item/AnjiaoItemSubsystem.h"
#include "Input/AnjiaoActionGateSubsystem.h"
#include "Input/AnjiaoActionCfgView.h"
#include "Facility/AnjiaoFacilitySubsystem.h"
#include "Magic/AnjiaoMagicSubsystem.h"
#include "Dungeon/AnjiaoDungeonSubsystem.h"
#include "World/AnjiaoClockSubsystem.h"
#include "AnjiaoSaveSubsystem.h"
#include "Save/AnjiaoSaveWorldBridge.h"
#include "Data/AnjiaoCheckedTableLoad.h"
#include "Data/AnjiaoContentSubsystem.h"
#include "Progression/AnjiaoClsCfgView.h"
#include "Data/AnjiaoClsCfgRow.h"
#include "Blueprint/UserWidget.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	// 会话级临时态（非 RUN-*；单玩家首版一 World 一角色）。
	TWeakObjectPtr<AAnjiaoCharacterPawn> GPrimaryPawn;
	TWeakObjectPtr<UAnjiaoUiService> GUiService;
	TWeakObjectPtr<UAnjiaoHudWidget> GHudWidget;
	TWeakObjectPtr<UAnjiaoMenuWidget> GMenuWidget;
	TWeakObjectPtr<UAnjiaoPlaytestLogWidget> GPlaytestLogWidget;

	// 意图订阅句柄（DisassembleSession 移除）。
	FDelegateHandle GActionIntentHandle;
	FDelegateHandle GDungeonIntentHandle;
	FDelegateHandle GDeathIntentHandle;
	FDelegateHandle GSaveIntentHandle;
	FDelegateHandle GSwapIntentHandle;
	FDelegateHandle GCreateIntentHandle;
	FDelegateHandle GRestIntentHandle;
	FDelegateHandle GAllocateIntentHandle;

	// [玩测脚手架修复] 延迟控件创建句柄（InitGame 时 PlayerController 未就位 ⇒ 挂 PostLogin 后首帧）。
	FDelegateHandle GEnsureWidgetsHandle;
	TWeakObjectPtr<UWorld> GEnsureWidgetsWorld;

	// [玩测脚手架修复] 读档完成事件句柄（桥回填后触发角色就绪信号 + HUD 刷新）。
	FDelegateHandle GLoadDoneHandle;

	// [OPEN-0023 方案B] 挥击窗口订阅句柄 + 起锁成功的待决攻击意图（接触事实到达时消费）。
	FDelegateHandle GMeleeWindowHandle;
	bool bPendingMeleeAttack = false;
	FAnjiaoUiActionIntent GPendingMeleeIntent;

	// [OPEN-0023 方案B] 挥击窗口接线（定义在意图路由段；WireCharacter 先于其定义调用 ⇒ 前置声明）。
	void WireMeleeWindow(UWorld* World, AAnjiaoCharacterPawn* Pawn);

	// ---- 上游取数助手（经注册表 D-7；未绑定返回 nullptr，调用方守卫） ----

	UAnjiaoPressureTickService* PressureOf(UWorld* World)
	{
		return World ? World->GetSubsystem<UAnjiaoPressureTickService>() : nullptr;
	}
	UAnjiaoCharacterComponent* CharOf(UWorld* World)
	{
		UAnjiaoPressureTickService* P = PressureOf(World);
		return P ? P->GetPrimaryCharacter() : nullptr;
	}
	UAnjiaoItemSubsystem* ItemOf(UWorld* World)
	{
		return World ? World->GetSubsystem<UAnjiaoItemSubsystem>() : nullptr;
	}
	UAnjiaoCombatSubsystem* CombatOf(UWorld* World)
	{
		return World ? World->GetSubsystem<UAnjiaoCombatSubsystem>() : nullptr;
	}
	UAnjiaoActionGateSubsystem* GateOf(UWorld* World)
	{
		return World ? World->GetSubsystem<UAnjiaoActionGateSubsystem>() : nullptr;
	}
	UAnjiaoMagicSubsystem* MagicOf(UWorld* World)
	{
		return World ? World->GetSubsystem<UAnjiaoMagicSubsystem>() : nullptr;
	}
	UAnjiaoDungeonSubsystem* DunOf(UWorld* World)
	{
		return World ? World->GetSubsystem<UAnjiaoDungeonSubsystem>() : nullptr;
	}
	UAnjiaoFacilitySubsystem* FacilityOf(UWorld* World)
	{
		return World ? World->GetSubsystem<UAnjiaoFacilitySubsystem>() : nullptr;
	}
	UAnjiaoClockSubsystem* ClockOf(UWorld* World)
	{
		UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
		return GI ? GI->GetSubsystem<UAnjiaoClockSubsystem>() : nullptr;
	}
	UAnjiaoSaveSubsystem* SaveOf(UWorld* World)
	{
		UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
		return GI ? GI->GetSubsystem<UAnjiaoSaveSubsystem>() : nullptr;
	}
	UAnjiaoProgressionComponent* ProgOf(UWorld* World)
	{
		AAnjiaoCharacterPawn* Pawn = GPrimaryPawn.Get();
		return Pawn ? Pawn->ProgressionComponent : nullptr;
	}
	UAnjiaoEcoSubsystem* EcoOf(UWorld* World)
	{
		return World ? World->GetSubsystem<UAnjiaoEcoSubsystem>() : nullptr;
	}
	const IAnjiaoContentApi* ContentOf(UWorld* World)
	{
		UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
		return GI ? GI->GetSubsystem<UAnjiaoContentSubsystem>() : nullptr;
	}

	// ---- [玩测脚手架]（R6 后玩测反馈批）：右下角战斗/采集日志（只转抄事实，零规则写） ----

	void PushPlaytestLog(const FString& Line)
	{
		if (GPlaytestLogWidget.IsValid())
		{
			GPlaytestLogWidget->AppendLine(Line);
		}
	}

	// 骰式展示（NdM[+X]；纯呈现转抄，非规则）。
	FString DiceExprText(const FAnjiaoDiceExpr& E)
	{
		FString S = FString::Printf(TEXT("%dd%d"), E.Count, E.Faces);
		if (E.Modifier > 0) { S += FString::Printf(TEXT("+%d"), E.Modifier); }
		else if (E.Modifier < 0) { S += FString::Printf(TEXT("%d"), E.Modifier); }
		return S;
	}

	FString SignedText(int32 V)
	{
		return V >= 0 ? FString::Printf(TEXT("+%d"), V) : FString::Printf(TEXT("%d"), V);
	}

	// ---- [玩测脚手架]（第五十九批）：攻击/采集执行接线助手（B13/正式装配批落地后替换） ----

	// 成长配置装载（与 RunCreateChain C4 同一受检路径；读档重建后新 Pawn 需补配置）。
	void LoadClsConfigInto(UAnjiaoProgressionComponent* Prog)
	{
		if (!Prog) { return; }
		TMap<FName, FAnjiaoClsCfgRow> ClsRows;
		const TArray<FName> ClsFields = AnjiaoCheckedTableLoad::FieldSet({
			TEXT("Id"), TEXT("HpFixedPerLevel"), TEXT("CasterKind"), TEXT("CastingAbility"),
			TEXT("bHasCastingAbility"), TEXT("MaxRing"), TEXT("bSubclassGrantsCasting"),
			TEXT("LevelCap"), TEXT("XpThreshold"), TEXT("XpGrant"), TEXT("bOnce"),
			TEXT("UnlockLevel"), TEXT("UsesCap"), TEXT("ResetOn"), TEXT("ContributionPool"),
			TEXT("ContributionValue"), TEXT("ContributionKind"), TEXT("ClassRowId"),
			TEXT("ParentClassRowId"), TEXT("SubclassTierLevel"), TEXT("FeatureRowIds"),
			TEXT("ProficiencyOptions"), TEXT("MasteryDiceStep"), TEXT("SourceRef") });
		AnjiaoCheckedTableLoad::LoadTableChecked<FAnjiaoClsCfgRow>(
			TEXT("/Game/Data/DT_ClassCfg.DT_ClassCfg"),
			FAnjiaoClsCfgRow::StaticStruct(), ClsFields, &FAnjiaoClsCfgRow::Id, ClsRows,
			TEXT("Anjiao playtest scaffold (cls config reload)"));
		FAnjiaoClsCfgView ClsView;
		BuildClsConfigView(ClsRows, ClsView);
		Prog->InitializeWithConfig(ClsView);
	}

	// 主手武器行 ID（装备面读口；无武器返回 NAME_None ⇒ 攻击组装按徒手口径）。
	FName MainHandWeaponRow(UWorld* World)
	{
		UAnjiaoItemSubsystem* Item = ItemOf(World);
		if (!Item) { return NAME_None; }
		const int64* MainId = Item->GetEquipped().SlotMap.Find(EAnjiaoSlot::MAIN);
		if (!MainId) { return NAME_None; }
		for (const FAnjiaoItemEntry& E : Item->GetInstances().Instances)
		{
			if (E.InstanceId == *MainId) { return E.RowId; }
		}
		return NAME_None;
	}

	// 攻击组装取数（API-CHT-006 上游接缝的唯一取数路径；解析器与玩测日志转抄共用，纯读不掷骰）。
	FAnjiaoAttackBuild BuildAttackFromWorld(UWorld* W, const FAnjiaoAttackIntent& Intent)
	{
		FAnjiaoAttackBuild B;
		UAnjiaoCharacterComponent* Char = CharOf(W);
		UAnjiaoProgressionComponent* Prog = ProgOf(W);
		if (!Char || !Prog) { return B; }
		const int32 StrMod = AnjiaoAttributeRules::AbilityModifierOf(Char->GetAbilityScore(EAnjiaoAbility::STR));
		B.AttackModifier = StrMod + Prog->GetProficiencyBonus();
		// 武器行：意图指定优先，否则主手装备；都无 ⇒ 徒手 1d4（[玩测脚手架] 占位，正式归内容行）。
		FName WeaponRow = Intent.SourceRowId;
		if (WeaponRow.IsNone()) { WeaponRow = MainHandWeaponRow(W); }
		const IAnjiaoContentApi* Content = ContentOf(W);
		const FAnjiaoEquipmentRow* Equip = (Content && !WeaponRow.IsNone()) ? Content->FindEquipmentRow(WeaponRow) : nullptr;
		if (Equip) { B.DamageExpr = Equip->DamageDice; }
		else { B.DamageExpr.Count = 1; B.DamageExpr.Faces = 4; }
		B.FlatBonus = StrMod;
		return B;
	}

	// 攻击组装/目标 AC 解析器绑定（API-CHT-006 上游接缝；照五链测试同构，生产口径）。
	void WireAttackResolvers(UWorld* World)
	{
		UAnjiaoCombatSubsystem* Combat = CombatOf(World);
		if (!Combat) { return; }
		TWeakObjectPtr<UWorld> WeakWorld(World);
		Combat->SetAttackBuildResolver([WeakWorld](const FAnjiaoAttackIntent& Intent) -> FAnjiaoAttackBuild
		{
			return BuildAttackFromWorld(WeakWorld.Get(), Intent);
		});
		Combat->SetTargetAcResolver([WeakWorld](FName RowId, int64 InstanceId) -> int32
		{
			UWorld* W = WeakWorld.Get();
			const IAnjiaoContentApi* Content = ContentOf(W);
			const FAnjiaoCreatureRow* Cre = Content ? Content->FindCreatureRow(RowId) : nullptr;
			if (Cre) { return Cre->BaseAc; }
			UAnjiaoCharacterComponent* Char = CharOf(W);
			return Char ? AnjiaoStackRules::GetArmorClass(Char->GetArmorClassInputs()) : 0;
		});
	}

	// 输入资产注入（R4：模板 IMC_Default 为权威，DR-4；攻击/采集映射已增补进模板 IMC，占位 ⛔OPEN-0248）。
	// 移动/视角不经采集组件——模板 Character.Move/Look 绑定 + IMC 资产侧修饰器接管（DR-3/DR-4）；
	// 模板 PC（BP_ThirdPersonPlayerController）的 DefaultMappingContexts 亦挂同一 IMC（重复挂载引擎去重）。
	void ConfigurePlaytestInput(AAnjiaoCharacterPawn* Pawn)
	{
		if (!Pawn || !Pawn->InputCollectorComponent) { return; }
		UInputMappingContext* IMC = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/Input/IMC_Default.IMC_Default"));
		UInputAction* Attack = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/IA_Attack.IA_Attack"));
		UInputAction* Gather = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/IA_Gather.IA_Gather"));
		if (!IMC || !Attack)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Anjiao][玩测脚手架] 输入资产缺失（IMC_Default/IA_Attack），输入未配置。"));
			return;
		}
		Pawn->InputCollectorComponent->ConfigureInput(IMC, Attack, Gather);
	}

	// [玩测脚手架修复]（第五十九批）控件创建：InitGame 时 PlayerController 未就位（Login 在其后），
	// 故挂世界 TickEnd 延迟到首个 PC 可用帧创建（幂等；创建后自摘钩子）。零 RUN-* 写。
	void EnsureWidgetsTick(UWorld* InWorld, ELevelTick /*TickType*/, float /*DeltaTime*/)
	{
		UWorld* W = GEnsureWidgetsWorld.Get();
		UAnjiaoUiService* Ui = GUiService.Get();
		if (!W || !Ui || InWorld != W)
		{
			return;
		}
		APlayerController* PC = W->GetFirstPlayerController();
		if (!PC)
		{
			return; // PC 未就位 ⇒ 下一帧再试
		}
		if (!GHudWidget.IsValid())
		{
			UAnjiaoHudWidget* Hud = CreateWidget<UAnjiaoHudWidget>(PC, UAnjiaoHudWidget::StaticClass());
			if (Hud)
			{
				Hud->InitWithUiService(Ui);
				Hud->AddToViewport();
				GHudWidget = Hud;
			}
		}
		if (!GMenuWidget.IsValid())
		{
			UAnjiaoMenuWidget* Menu = CreateWidget<UAnjiaoMenuWidget>(PC, UAnjiaoMenuWidget::StaticClass());
			if (Menu)
			{
				Menu->InitWithUiService(Ui);
				Menu->AddToViewport();
				GMenuWidget = Menu;
			}
		}
		if (!GPlaytestLogWidget.IsValid())
		{
			UAnjiaoPlaytestLogWidget* Log = CreateWidget<UAnjiaoPlaytestLogWidget>(PC, UAnjiaoPlaytestLogWidget::StaticClass());
			if (Log)
			{
				Log->AddToViewport();
				GPlaytestLogWidget = Log;
			}
		}
		// 三控件就位 ⇒ 摘钩子（一次性）。
		if (GHudWidget.IsValid() && GMenuWidget.IsValid() && GPlaytestLogWidget.IsValid())
		{
			if (GEnsureWidgetsHandle.IsValid())
			{
				FWorldDelegates::OnWorldTickEnd.Remove(GEnsureWidgetsHandle);
				GEnsureWidgetsHandle.Reset();
			}
			// HP 读口补注入（角色可能先于控件生成）。
			if (AAnjiaoCharacterPawn* Pawn = GPrimaryPawn.Get())
			{
				if (Pawn->DamageableComponent)
				{
					if (GHudWidget.IsValid()) { GHudWidget->SetHpReadoutSource(Pawn->DamageableComponent); }
					Ui->SetDamageableEventSource(Pawn->DamageableComponent);
				}
				if (GMenuWidget.IsValid()) { GMenuWidget->SetCharacterReady(true); }
				Ui->TriggerHudRefresh();
			}
		}
	}

	// 移速比率接缝（API-CHT-003 合算：装备前置不足贡献项；IMMOBILE 千分比 0 ⇒ 禁移）。
	void WireMoveRatio(UWorld* World, AAnjiaoCharacterPawn* Pawn)
	{
		if (!Pawn || !Pawn->MoveComponent) { return; }
		TWeakObjectPtr<UWorld> WeakWorld(World);
		Pawn->MoveComponent->SetMoveRatioResolver([WeakWorld]() -> int32
		{
			UWorld* W = WeakWorld.Get();
			UAnjiaoItemSubsystem* Item = ItemOf(W);
			if (!Item) { return 1000; }
			TArray<FAnjiaoStackContribution> Contributions;
			for (const TPair<EAnjiaoSlot, int64>& Pair : Item->GetEquipped().SlotMap)
			{
				const FAnjiaoEquipContributions C = Item->GetEquipmentContributions(Pair.Value);
				Contributions.Append(C.MoveRatios);
			}
			return AnjiaoStackRules::EvaluateStacks(Contributions).RatioProductPermille;
		});
	}

	// ---- 角色接线（创建链 C8 / 读档 L7 共用；登记 + 接缝注入，零业务规则） ----

	void WireCharacter(UWorld* World, AAnjiaoCharacterPawn* Pawn)
	{
		UAnjiaoCharacterComponent* Char = Pawn->CharacterComponent;
		UAnjiaoProgressionComponent* Prog = Pawn->ProgressionComponent;
		UAnjiaoDamageableComponent* Dmg = Pawn->DamageableComponent;
		UAnjiaoPressureTickService* Pressure = PressureOf(World);
		UAnjiaoItemSubsystem* Item = ItemOf(World);
		UAnjiaoCombatSubsystem* Combat = CombatOf(World);
		UAnjiaoActionGateSubsystem* Gate = GateOf(World);
		UAnjiaoMagicSubsystem* Magic = MagicOf(World);
		UAnjiaoDungeonSubsystem* Dun = DunOf(World);
		UAnjiaoClockSubsystem* Clock = ClockOf(World);
		UAnjiaoSaveSubsystem* Save = SaveOf(World);

		// 登记压力服务（配置视图 + 时钟/叠加接缝）+ 物品（上限/力量/属性/装备 AC）。
		if (Pressure) { Pressure->RegisterCharacter(Char); }
		if (Item) { Item->RegisterCharacter(Char); }

		// 可伤组件登记（HP 唯一 writer）+ MaxHp 解析器（等级 HP 公式现算，派生不落盘）。
		if (Combat) { Combat->RegisterDamageable(Dmg); }
		Dmg->InitializeIdentity(FName(TEXT("PLAYER")), 1);
		TWeakObjectPtr<UAnjiaoCharacterComponent> WeakChar(Char);
		TWeakObjectPtr<UAnjiaoProgressionComponent> WeakProg(Prog);
		TWeakObjectPtr<UAnjiaoClockSubsystem> WeakClockForHp(Clock);
		Dmg->SetMaxHpResolver([WeakChar, WeakProg, WeakClockForHp]() -> int32
		{
			UAnjiaoCharacterComponent* C = WeakChar.Get();
			UAnjiaoProgressionComponent* P = WeakProg.Get();
			if (!C || !P) { return 0; }
			const FAnjiaoLevelReadout Level = P->GetLevelReadout();
			const int32 Fixed = P->HpFixedPerLevel(Level.ClassRowId);
			const int32 ConMod = AnjiaoAttributeRules::AbilityModifierOf(C->GetAbilityScore(EAnjiaoAbility::CON));
			const int32 StrMod = AnjiaoAttributeRules::AbilityModifierOf(C->GetAbilityScore(EAnjiaoAbility::STR));
			const int64 Now = WeakClockForHp.IsValid() ? WeakClockForHp->GetSimSeconds() : 0;
			return AnjiaoAttributeRules::MaxHpOf(Level.Level, Fixed, ConMod, StrMod) + C->GetMaxHpModifierTotalAt(Now);
		});
		if (Clock)
		{
			Dmg->SetSimSecondsResolver([Clock]() -> int64 { return Clock->GetSimSeconds(); });
		}

		// 角色接缝：等级/生命骰固定值/治疗/归零扣血（C5/C8 接缝兑现）。
		Char->SetLevelResolver([WeakProg]() -> int32
		{
			UAnjiaoProgressionComponent* P = WeakProg.Get();
			return P ? P->GetLevelReadout().Level : 1;
		});
		Char->SetHitDieFixedResolver([WeakProg]() -> int32
		{
			UAnjiaoProgressionComponent* P = WeakProg.Get();
			if (!P) { return 0; }
			return P->HpFixedPerLevel(P->GetLevelReadout().ClassRowId);
		});
		TWeakObjectPtr<UAnjiaoDamageableComponent> WeakDmg(Dmg);
		Char->SetHealSink([WeakDmg](int32 Amount)
		{
			if (UAnjiaoDamageableComponent* D = WeakDmg.Get())
			{
				D->ApplyHpDelta(Amount, FName(TEXT("REST-HEAL")));
			}
		});
		Char->SetDamageSink([WeakDmg](int32 Amount)
		{
			if (UAnjiaoDamageableComponent* D = WeakDmg.Get())
			{
				FAnjiaoDamageRequest Req;
				Req.Expr.Count = 0;
				Req.Type = EAnjiaoDamageType::INTERNAL_FAILURE;
				Req.FlatBonus = Amount;
				Req.SourceRowId = FName(TEXT("HUNGER-STARVATION"));
				D->ApplyDamage(Req);
			}
		});

		// 成长接缝：加点请求（API-CHR-014）+ 升级 HP 回满（API-CHT-005）+ 加点消费（API-CHR-003）。
		if (Prog)
		{
			Prog->SetPointsRequestSink([WeakChar](int32 Delta, FName CauseId)
			{
				if (UAnjiaoCharacterComponent* C = WeakChar.Get()) { C->GrantDistributablePoints(Delta, CauseId); }
			});
			Prog->SetLevelUpHpSink([WeakDmg](int32 /*NewLevel*/)
			{
				if (UAnjiaoDamageableComponent* D = WeakDmg.Get())
				{
					D->ApplyHpDelta(D->GetMaxHp() - D->GetCurrentHp(), FName(TEXT("CLS-LEVELUP-HP")));
				}
			});
			Prog->SetAllocatePointSink([WeakChar](EAnjiaoAbility Attr, int32 NewScore) -> bool
			{
				UAnjiaoCharacterComponent* C = WeakChar.Get();
				return C ? C->ConsumeDistributablePoint(Attr, NewScore) : false;
			});
			if (Clock)
			{
				Prog->SetSimSecondsResolver([Clock]() -> int64 { return Clock->GetSimSeconds(); });
			}
		}

		// 门控上游（角色体力饥饿只读 + 成长攻击间隔比率）。
		if (Gate)
		{
			Gate->SetCharacterApi(Char);
			Gate->SetClsApi(Prog);
		}

		// 法术上游（角色/成长/可伤 + 身份）。
		if (Magic)
		{
			Magic->SetCharacterApi(Char);
			Magic->SetClsApi(Prog);
			Magic->SetDamageableApi(Dmg);
			Magic->SetCharacterIdentity(FName(TEXT("PLAYER")), 1);
		}

		// 地牢上游（角色/可伤/成长 + 身份）。
		if (Dun)
		{
			Dun->SetCharacterApi(Char);
			Dun->SetDamageableApi(Dmg);
			Dun->SetClsApi(Prog);
			Dun->SetCharacterIdentity(FName(TEXT("PLAYER")), 1);
		}

		// 休息链上游接缝（SEQ-REST；MOD-CHR 发起，各权威转调）。
		if (Clock)
		{
			Char->SetFastForwardFn([Clock](int64 Target) -> int64 { return Clock->RequestFastForward(Target); });
			Char->SetSimSecondsResolver([Clock]() -> int64 { return Clock->GetSimSeconds(); });
		}
		if (Gate)
		{
			Char->SetCombatReadoutFn([Gate]() -> bool { return Gate->GetCombatStateReadout().bBlocksSave; });
		}
		Char->SetRestFacilityCheckFn([World]() -> bool { return AnjiaoGameSession::HasRestFacility(World); });
		Char->SetLongRestCarrierFn([World]() -> FName { return AnjiaoGameSession::GetLongRestCarrier(World); });
		if (Prog)
		{
			Char->SetResetFeatureUsesFn([WeakProg](EAnjiaoRestKind Kind)
			{
				if (UAnjiaoProgressionComponent* P = WeakProg.Get()) { P->ResetFeatureUses(Kind); }
			});
		}
		TWeakObjectPtr<UAnjiaoMagicSubsystem> WeakMagic(Magic);
		Char->SetLongRestSlotRecoveryFn([WeakMagic]()
		{
			if (UAnjiaoMagicSubsystem* M = WeakMagic.Get()) { M->RecoverAllSlotsLongRest(); }
		});
		TWeakObjectPtr<UAnjiaoSaveSubsystem> WeakSave(Save);
		Char->SetRestSaveRequestFn([WeakSave](EAnjiaoRestKind Kind, int64 Arrived)
		{
			if (UAnjiaoSaveSubsystem* S = WeakSave.Get())
			{
				// 长休存档时机（INT-SAVE）；短休也请求（链尾帧边界写盘，链内零 Flush）。
				const EAnjiaoSaveTrigger Trigger = (Kind == EAnjiaoRestKind::LONG)
					? EAnjiaoSaveTrigger::LONG_REST : EAnjiaoSaveTrigger::REALTIME_INTERVAL;
				S->RequestSave(Trigger, Arrived);
			}
		});
		Char->SetMaxHpReadoutFn([WeakDmg]() -> int32
		{
			UAnjiaoDamageableComponent* D = WeakDmg.Get();
			return D ? D->GetMaxHp() : 0;
		});
		Char->SetLongRestTargetFn([World](int64 Now) -> int64
		{
			return AnjiaoGameSession::ComputeLongRestTarget(World, Now);
		});

		// 采集/移动组件接口注入（表现层；键位 ⛔OPEN-0248 留接缝，IMC 资产归内容批）。
		if (Pawn->InputCollectorComponent)
		{
			Pawn->InputCollectorComponent->SetInputApi(Gate);
			Pawn->InputCollectorComponent->SetUiService(GUiService.Get());
		}
		if (Pawn->MoveComponent)
		{
			Pawn->MoveComponent->SetInputApi(Gate);
		}

		// [玩测脚手架]（第五十九批）：移速比率接缝 + 攻击解析器 + HP 读口。
		// 注：ConfigurePlaytestInput 不在此处——WireCharacter 先于 Possess，控制器为空绑定会跳过；
		// 改在 SpawnCharacterPawn 的 Possess 之后调用。
		WireMoveRatio(World, Pawn);
		WireAttackResolvers(World);
		WireMeleeWindow(World, Pawn);
		if (GUiService.IsValid() && Pawn->DamageableComponent)
		{
			GUiService->SetDamageableEventSource(Pawn->DamageableComponent);
		}
		// [R4] HUD 角色接口重注入：AssembleSession 时角色未生成（CharOf=null），创建/读档后补注入，
		// 否则饥饿/体力/理智/金币转抄恒 0（既有接线缺口，本批随迁修复；只读消费面，零规则写）。
		if (GUiService.IsValid())
		{
			GUiService->SetCharacterApi(Char);
		}
		if (GHudWidget.IsValid() && Pawn->DamageableComponent)
		{
			GHudWidget->SetHpReadoutSource(Pawn->DamageableComponent);
		}
		// 注：角色就位信号（菜单就绪 + HUD 刷新）不在此处——WireCharacter 先于创建链 C2 写属性，
		// 此时刷新 HUD 会读未初始化属性。改在 RunCreateChain C2 之后 / 读档回填之后触发。

		// 魔法/地牢角色就位后重订阅（LoadConfig 时角色未就位；C12 创建链/读档生成后补订阅）。
		if (Magic) { Magic->ResubscribeCharacterEvents(); }
		if (Dun) { Dun->ResubscribeCharacterEvents(); }

		// 换装意图接缝（EVT-UI-005：先报价→起锁→锁内执行；SWAP-LOCK-* 槽位→动作行映射）。
		if (Item)
		{
			TWeakObjectPtr<UAnjiaoActionGateSubsystem> WeakGateForSwap(Gate);
			Item->SetSwapBeginActionFn([WeakGateForSwap](const FAnjiaoActionIntent& I) -> FAnjiaoActionQuote
			{
				UAnjiaoActionGateSubsystem* G = WeakGateForSwap.Get();
				return G ? G->BeginAction(I) : FAnjiaoActionQuote();
			});
			Item->SetSwapCombatReadoutFn([WeakGateForSwap]() -> bool
			{
				UAnjiaoActionGateSubsystem* G = WeakGateForSwap.Get();
				return G ? G->GetCombatStateReadout().bBlocksSave : false;
			});
			Item->SetSwapActionRowResolver([World](EAnjiaoSlot Slot) -> FName
			{
				// SWAP-LOCK-* 行：槽位→换装动作行映射（DT_ActionCfg；缺行返回 None 不起锁）。
				UAnjiaoActionGateSubsystem* G = GateOf(World);
				if (!G) { return NAME_None; }
				for (const FAnjiaoActionCfgRow* Row : G->GetConfigView().RowsWithPrefix(TEXT("ACT-SWAP-LOCK-")))
				{
					if (Row && Row->Slot == static_cast<int32>(Slot))
					{
						return Row->SwapActionRowId;
					}
				}
				return NAME_None;
			});
		}

		// 门控攻击间隔比率接缝兑现（风格贡献项经 API-CHT-003 合算；C8 接缝）。
		// 注：风格贡献项（GetStyleContributions）经装配根注入战斗 AC 解析器（创建链 C5 风格选定后生效）。

		// 存档桥成长组件标记（读档 L8 经主角色取成长面）。
		GPrimaryPawn = Pawn;
	}

	// ---- 意图路由回调（EVT-UI-001~008 → 既有写入口/权威时序） ----

	// [OPEN-0023 方案B] 攻击结算段（SEQ-ATTACK A1~A8 的装配侧调用；接触事实驱动，需/13-combat 2.3.11）。
	// 目标 = 挥击窗口扫描的首个接触事实（行 ID + 实例号）；全图寻址已退役（FindNearestDummy 不再用于攻击）。
	void ResolvePlaytestAttackContact(UWorld* World, const FAnjiaoUiActionIntent& Intent,
		FName TargetRowId, int64 TargetInstanceId)
	{
		UAnjiaoCombatSubsystem* Combat = CombatOf(World);
		AAnjiaoCharacterPawn* Pawn = GPrimaryPawn.Get();
		if (!Combat || !Pawn) { return; }
		if (TargetRowId.IsNone() || TargetInstanceId == 0) { return; }

		FAnjiaoAttackIntent Attack;
		Attack.AttackerRowId = FName(TEXT("PLAYER"));
		Attack.AttackerInstanceId = 1;
		Attack.TargetRowId = TargetRowId;
		Attack.TargetInstanceId = TargetInstanceId;
		Attack.SourceRowId = MainHandWeaponRow(World);
		// 优劣势来源位（判定归门控 API-INP-004；站定不足 ⇒ 劣势，已定两条之一）。
		UAnjiaoActionGateSubsystem* Gate = GateOf(World);
		if (Gate)
		{
			FAnjiaoActionIntent QuoteIntent;
			QuoteIntent.ActionRowId = Intent.ActionRowId;
			Attack.AdvantageSources = Gate->CollectAdvantageSources(QuoteIntent);
		}
		// [玩测日志] 组装载荷转抄（与解析器同一取数助手；纯读不掷骰不写面）。
		const FAnjiaoAttackBuild LogBuild = BuildAttackFromWorld(World, Attack);
		const FAnjiaoAttackResolution Res = Combat->ResolveAttack(Attack);

		// [玩测日志] 命中/失手事实行（全数转抄解析结果，零自算）：
		// 攻击者→目标、命中骰自然值+加值=总值 vs AC、伤害骰式与最终伤害。
		{
			const FName WeaponRow = Attack.SourceRowId.IsNone() ? FName(TEXT("徒手")) : Attack.SourceRowId;
			FString Line = FString::Printf(TEXT("%s#%lld→%s#%lld [%s] 命中骰 %d%s=%d vs AC%d"),
				*Attack.AttackerRowId.ToString(), Attack.AttackerInstanceId,
				*TargetRowId.ToString(), TargetInstanceId, *WeaponRow.ToString(),
				Res.Roll.NaturalValue, *SignedText(Res.Roll.Total - Res.Roll.NaturalValue),
				Res.Roll.Total, Res.TargetAC);
			if (Res.bHit)
			{
				// 暴击骰数 ×2 固定加值不翻（ADR-0028 第 4 条③；转抄呈现，非二次结算）。
				FAnjiaoDiceExpr ShownExpr = LogBuild.DamageExpr;
				if (Res.bCrit) { ShownExpr.Count *= 2; }
				const int32 FinalDamage = Res.Damage.HpBefore - Res.Damage.HpAfter;
				Line += FString::Printf(TEXT(" ⇒ 命中%s 伤害骰 %s=%d%s ⇒ 伤害%d HP %d→%d"),
					Res.bCrit ? TEXT("(暴击)") : TEXT(""),
					*DiceExprText(ShownExpr), Res.Damage.RolledRaw,
					*SignedText(LogBuild.FlatBonus),
					FinalDamage, Res.Damage.HpBefore, Res.Damage.HpAfter);
			}
			else
			{
				Line += TEXT(" ⇒ 失手");
			}
			PushPlaytestLog(Line);
		}

		// 击杀后果（A6/A7 并列直调；跨零沿只发一次，此处按 HP=0 且本次命中判定）。
		if (Res.bHit && Res.Damage.HpAfter <= 0 && Res.Damage.HpBefore > 0)
		{
			UAnjiaoEcoSubsystem* Eco = EcoOf(World);
			UAnjiaoProgressionComponent* Prog = ProgOf(World);
			FAnjiaoCellKey DeathCell; // 死亡格键按接触目标宿主位置换算（灰盒 200cm 口径；身份反查，非全图寻址）
			if (UAnjiaoDamageableComponent* DeadDmg = Combat->FindDamageable(TargetRowId, TargetInstanceId))
			{
				if (AActor* Host = DeadDmg->GetOwner())
				{
					DeathCell.X = FMath::FloorToInt(Host->GetActorLocation().X / 200.0);
					DeathCell.Y = FMath::FloorToInt(Host->GetActorLocation().Y / 200.0);
				}
			}
			if (Eco)
			{
				Eco->OnCreatureKilled(TargetRowId, DeathCell);
			}
			if (Prog)
			{
				// 击杀经验按危险度档行（CLS-XP-SRC-KILL-*；危险度→行映射 [玩测脚手架] 三档）。
				const IAnjiaoContentApi* Content = ContentOf(World);
				const FAnjiaoCreatureRow* Cre = Content ? Content->FindCreatureRow(TargetRowId) : nullptr;
				FName XpRow(TEXT("CLS-XP-SRC-KILL-I"));
				if (Cre)
				{
					if (Cre->Danger == EAnjiaoRegionDifficulty::ZONE_LV5_8) { XpRow = FName(TEXT("CLS-XP-SRC-KILL-III")); }
					else if (Cre->Danger == EAnjiaoRegionDifficulty::ZONE_LV9_12) { XpRow = FName(TEXT("CLS-XP-SRC-KILL-V")); }
				}
				Prog->GrantXp(XpRow, 1);
			}
		}
	}

	// [OPEN-0023 方案B] 挥击窗口接线（需/13-combat 2.3.11）：
	// 通知状态 Begin/End 沿 → 扫描组件窗口开合；首次接触 → 消费待决意图经既有 API-CHT-006 结算一次；
	// 窗口收尾未接触 ⇒ 挥空零结算（不掷骰不结算；门控冷却/战斗锚点已在起锁时写入，不因挥空退还）。
	void WireMeleeWindow(UWorld* World, AAnjiaoCharacterPawn* Pawn)
	{
		// [B69 修复] 用传入 Pawn（WireCharacter 调用时 GPrimaryPawn 尚未赋值，
		// 旧版经 GPrimaryPawn.Get() 取空 ⇒ 通知订阅/扫描委托从未接上 ⇒ 攻击恒无结算）。
		if (!Pawn || !Pawn->MeleeSweepComponent) { return; }
		UAnjiaoMeleeSweepComponent* Sweep = Pawn->MeleeSweepComponent;
		TWeakObjectPtr<UWorld> WeakWorld(World);
		TWeakObjectPtr<AAnjiaoCharacterPawn> WeakPawn(Pawn);

		// 可伤身份解析器：命中 Actor → 经战斗登记口反查行 ID + 实例号（存活才可伤；禁 Actor 引用进规则账）。
		Sweep->SetIdentityResolver([WeakWorld](AActor* Actor, FName& OutRow, int64& OutInstance) -> bool
		{
			UWorld* W = WeakWorld.Get();
			UAnjiaoCombatSubsystem* Combat = CombatOf(W);
			if (!Combat || !Actor) { return false; }
			if (AAnjiaoPlaytestDummy* Dummy = Cast<AAnjiaoPlaytestDummy>(Actor))
			{
				if (Dummy->DamageableComponent && Dummy->DamageableComponent->GetCurrentHp() > 0)
				{
					OutRow = Dummy->DamageableComponent->GetRowId();
					OutInstance = Dummy->DamageableComponent->GetInstanceId();
					return true;
				}
			}
			return false; // 正式多目标归 B13（本批玩测只有假人一行）
		});

		// 首次接触事实 ⇒ 消费待决攻击意图，经既有 ResolveAttack 结算一次（每次攻击至多一次）。
		Sweep->OnFirstContact.AddLambda([WeakWorld](const FAnjiaoMeleeContact& Contact)
		{
			UWorld* W = WeakWorld.Get();
			if (!W || !bPendingMeleeAttack) { return; }
			bPendingMeleeAttack = false;
			ResolvePlaytestAttackContact(W, GPendingMeleeIntent, Contact.TargetRowId, Contact.TargetInstanceId);
		});

		// 挥空事实 ⇒ 零结算（2.3.11 第 3 条）：只清待决 + 日志留痕，不掷骰不写面。
		Sweep->OnWhiff.AddLambda([WeakWorld]()
		{
			if (!WeakWorld.IsValid() || !bPendingMeleeAttack) { return; }
			bPendingMeleeAttack = false;
			PushPlaytestLog(TEXT("攻击：挥空（窗口内未接触）⇒ 零结算"));
		});

		// 通知状态沿 → 窗口开合（只认玩家 Pawn 网格；编辑器预览/其他宿主忽略）。
		if (GMeleeWindowHandle.IsValid())
		{
			UAnjiaoMeleeWindowNotify::OnMeleeWindow.Remove(GMeleeWindowHandle);
		}
		GMeleeWindowHandle = UAnjiaoMeleeWindowNotify::OnMeleeWindow.AddLambda(
			[WeakPawn](USkeletalMeshComponent* MeshComp, bool bBegin)
		{
			AAnjiaoCharacterPawn* P = WeakPawn.Get();
			if (!P || !P->MeleeSweepComponent || !MeshComp) { return; }
			if (MeshComp->GetOwner() != P) { return; }
			if (bBegin)
			{
				P->MeleeSweepComponent->BeginWindow();
			}
			else
			{
				P->MeleeSweepComponent->EndWindow();
			}
		});
	}

	// [玩测脚手架] 采集执行段（API-ECO-GATHER → API-ITEM-001；起锁复用近战动作锚点行，同五链测试口径）。
	void ExecutePlaytestGather(UWorld* World, const FAnjiaoUiActionIntent& Intent)
	{
		UAnjiaoEcoSubsystem* Eco = EcoOf(World);
		UAnjiaoActionGateSubsystem* Gate = GateOf(World);
		AAnjiaoCharacterPawn* Pawn = GPrimaryPawn.Get();
		if (!Eco || !Gate || !Pawn) { return; }

		// 节点寻址：意图带格键优先；否则玩家当前格（玩测脚手架：走近采集点按 E）。
		FAnjiaoCellKey Cell = Intent.TargetCell;
		if (Cell.X == 0 && Cell.Y == 0)
		{
			const FVector Loc = Pawn->GetActorLocation();
			Cell.X = FMath::FloorToInt(Loc.X / 200.0);
			Cell.Y = FMath::FloorToInt(Loc.Y / 200.0);
		}
		const FAnjiaoGatherNodeReadout Node = Eco->GetGatherNodeReadout(Cell);
		// 无节点格读数 bGatherable=true 是哨兵（NodeRowId 空）；须有真实节点行才可采（不猜节点）。
		if (!Node.bGatherable || Node.NodeRowId.IsNone())
		{
			PushPlaytestLog(FString::Printf(TEXT("PLAYER#1 采集 (%d,%d)：无可采节点"), Cell.X, Cell.Y));
			return; // 无可采节点：不起锁不结算
		}

		// 起锁（采集动作经门控；玩测复用近战攻击行作动作锚点，同 GWT-FIVE-CHAINS-01 口径）。
		FAnjiaoActionIntent GatherIntent;
		GatherIntent.ActionRowId = AnjiaoActionCfgIds::ExecAttackMelee;
		GatherIntent.TargetCell = Cell;
		const FAnjiaoActionQuote Quote = Gate->BeginAction(GatherIntent);
		if (!Quote.bAllowed)
		{
			PushPlaytestLog(FString::Printf(TEXT("PLAYER#1 采集 %s：起锁被拒（门控）"), *Node.NodeRowId.ToString()));
			return; // 准入失败零写入（理由行 ID 归门控）
		}

		// 采集结算（植物路径；产出入包经 API-ITEM-001，再生截止经 REGEN-* 行）。
		const FAnjiaoGatherResult Result = Eco->Gather(FName(TEXT("GATHER-PLANT")), 0, Cell);
		// [玩测日志] 采集事实行（谁采了什么节点、获得什么；全数转抄结算回报）。
		{
			FString Line = FString::Printf(TEXT("PLAYER#1 采集 %s (%d,%d)"), *Node.NodeRowId.ToString(), Cell.X, Cell.Y);
			if (Result.bSucceeded)
			{
				FString Outputs;
				for (const FAnjiaoItemAmount& A : Result.Outputs)
				{
					Outputs += FString::Printf(TEXT("%s×%d "), *A.ItemRowId.ToString(), A.Count);
				}
				if (Outputs.IsEmpty()) { Outputs = TEXT("无产出 "); }
				Line += FString::Printf(TEXT(" ⇒ 成功 获得 %s体力-%d"), *Outputs, Result.VigorCost);
				if (Result.bUprooted) { Line += TEXT("（连根）"); }
			}
			else
			{
				Line += FString::Printf(TEXT(" ⇒ 失败（%s）"), *Result.FailReasonRowId.ToString());
			}
			PushPlaytestLog(Line);
		}
		if (Result.bSucceeded)
		{
			// 体力消耗（ECO-GATHER-VIGOR 行；经 API-CHR-009，计账归 CHR）。
			const FAnjiaoEcoCfgRow* VigorRow = Eco->GetConfigView().FindRow(AnjiaoEcoCfgIds::GatherVigorRow);
			UAnjiaoCharacterComponent* Char = CharOf(World);
			if (VigorRow && Char && VigorRow->Numer > 0)
			{
				Char->SpendVigor(VigorRow->Numer, FName(TEXT("GATHER-VIGOR")));
			}
			// 采集经验（CLS-XP-SRC-GATHER 行；经 API-CLS-002）。
			if (UAnjiaoProgressionComponent* Prog = ProgOf(World))
			{
				Prog->GrantXp(AnjiaoClsCfgIds::XpSrcGather, 1);
			}
		}
	}

	void RouteActionIntent(UWorld* World, const FAnjiaoUiActionIntent& Intent)
	{
		// EVT-UI-001 → 采集侧译 TYP-ACTION-INTENT → 调一次 API-INP-001（准入唯一在门控）。
		UAnjiaoActionGateSubsystem* Gate = GateOf(World);
		if (!Gate) { return; }

		// [玩测脚手架] 采集意图（ACT-GATHER 占位行）：起锁 + 结算归采集执行段。
		if (Intent.ActionRowId == FName(TEXT("ACT-GATHER")))
		{
			ExecutePlaytestGather(World, Intent);
			return;
		}

		FAnjiaoActionIntent ActionIntent;
		ActionIntent.ActionRowId = Intent.ActionRowId;
		ActionIntent.TargetInstanceId = Intent.TargetInstanceId;
		ActionIntent.TargetCell = Intent.TargetCell;
		ActionIntent.HeldItemInstanceId = Intent.HeldItemInstanceId;
		const FAnjiaoActionQuote Quote = Gate->BeginAction(ActionIntent);

		// [OPEN-0023 方案B] 攻击：起锁成功 ⇒ 暂存待决意图，结算延迟到挥击窗口首次接触事实
		// （需/13-combat 2.3.11：碰到才算；挥空零结算）。门控准入/冷却/战斗锚点仍在起锁时写入。
		if (Quote.bAllowed && Intent.ActionRowId == AnjiaoActionCfgIds::ExecAttackMelee)
		{
			bPendingMeleeAttack = true;
			GPendingMeleeIntent = Intent;
		}
		else if (!Quote.bAllowed && Intent.ActionRowId == AnjiaoActionCfgIds::ExecAttackMelee)
		{
			PushPlaytestLog(FString::Printf(TEXT("攻击：起锁被拒（%s）"), *Quote.BlockReasonRowId.ToString()));
		}
	}

	void RouteDungeonIntent(UWorld* World, const FAnjiaoUiDungeonIntent& Intent)
	{
		// EVT-UI-002 → API-DUN-008/001/003（UI 不自算保费）。
		UAnjiaoDungeonSubsystem* Dun = DunOf(World);
		if (!Dun) { return; }
		switch (Intent.Kind)
		{
		case EAnjiaoUiDungeonKind::QUOTE:
			Dun->QuoteInsurance(Intent.InsuredEquipmentIds.Num());
			break;
		case EAnjiaoUiDungeonKind::ENTER:
			Dun->EnterDungeon(Intent.InsuredEquipmentIds);
			break;
		case EAnjiaoUiDungeonKind::EXTRACT:
			Dun->Extract();
			break;
		default: break;
		}
	}

	void RouteDeathIntent(UWorld* World, const FAnjiaoUiDeathIntent& Intent)
	{
		// EVT-UI-003 → API-DUN-004（SEQ-EXTRACT 死亡步；UI 不判死亡/难度）。
		UAnjiaoDungeonSubsystem* Dun = DunOf(World);
		if (Dun) { Dun->ResolveDeath(Intent.Choice); }
	}

	void RouteSaveIntent(UWorld* World, const FAnjiaoUiSaveIntent& Intent)
	{
		// EVT-UI-004 → API-SAV-003/004（战斗中拒绝由 API-SAV-007 决定，UI 不自判）。
		UAnjiaoSaveSubsystem* Save = SaveOf(World);
		if (!Save) { return; }
		if (Intent.Kind == EAnjiaoUiSaveKind::SAVE_MANUAL)
		{
			Save->SaveManual(Intent.DisplayName);
		}
		else
		{
			Save->LoadSlot(Intent.SlotId);
		}
	}

	void RouteSwapIntent(UWorld* World, const FAnjiaoUiSwapIntent& Intent)
	{
		// EVT-UI-005 → MOD-ITEM 先报价→起锁→锁内执行（GWT-UI-06）。
		UAnjiaoItemSubsystem* Item = ItemOf(World);
		if (Item) { Item->HandleSwapIntent(Intent); }
	}

	void RouteCreateIntent(UWorld* World, const FAnjiaoUiCreateIntent& Intent)
	{
		// EVT-UI-006 → SEQ-CHAR-CREATE（NEW_GAME 进创建界面；SUBMIT_CREATE 启动创建链）。
		if (Intent.Kind == EAnjiaoUiCreateKind::SUBMIT_CREATE)
		{
			AnjiaoGameSession::RunCreateChain(World, Intent);
		}
		// NEW_GAME：主菜单→创建界面通路（界面布局 ⛔OPEN-0249，本批只交意图通路）。
	}

	void RouteRestIntent(UWorld* World, const FAnjiaoUiRestIntent& Intent)
	{
		// EVT-UI-007 → MOD-CHR 休息入口（SEQ-REST；UI 不自判能否长休）。
		UAnjiaoCharacterComponent* Char = CharOf(World);
		if (Char) { Char->RequestRest(Intent.RestKind, Intent.bSpendHitDie); }
	}

	void RouteAllocateIntent(UWorld* World, const FAnjiaoUiAllocateIntent& Intent)
	{
		// EVT-UI-008 → MOD-CLS 成长分配 → API-CHR-003（余额校验归 MOD-CHR）。
		UAnjiaoProgressionComponent* Prog = ProgOf(World);
		if (Prog) { Prog->AllocateAbilityPoint(Intent.Attr, Intent.NewScore); }
	}
}

// ============================================================ 会话装配/解绑

namespace AnjiaoGameSession
{
	void AssembleSession(UWorld* World)
	{
		if (!World) { return; }
		UGameInstance* GI = World->GetGameInstance();
		if (!GI) { return; }

		// MOD-UI 服务（World 级）+ 设置服务（进程级）。
		UAnjiaoUiService* Ui = World->GetSubsystem<UAnjiaoUiService>();
		UAnjiaoSettingsService* Settings = GI->GetSubsystem<UAnjiaoSettingsService>();
		GUiService = Ui;

		// UI 服务上游只读接口注入（经注册表 D-7）。
		if (Ui)
		{
			Ui->SetCharacterApi(CharOf(World));
			Ui->SetItemApi(ItemOf(World));
			Ui->SetClockApi(ClockOf(World));
			Ui->SetDunApi(DunOf(World));
			Ui->SetSaveApi(SaveOf(World));
			Ui->SetInputApi(GateOf(World));
		}

		// 设置服务读写接缝（Presentation 不依赖 Save，B-1；经装配根代写）。
		if (Settings)
		{
			TWeakObjectPtr<UAnjiaoSaveSubsystem> WeakSave(SaveOf(World));
			Settings->SetSettingsIo(
				[WeakSave]() -> FAnjiaoSettings
				{
					UAnjiaoSaveSubsystem* S = WeakSave.Get();
					return S ? S->GetSettings() : FAnjiaoSettings();
				},
				[WeakSave](const FAnjiaoSettings& InSettings) -> bool
				{
					UAnjiaoSaveSubsystem* S = WeakSave.Get();
					return S ? S->PersistSettings(InSettings) : false;
				});
		}

		// 意图路由订阅（EVT-UI-001~008 → 既有写入口/权威时序）。
		if (Ui)
		{
			TWeakObjectPtr<UWorld> WeakWorld(World);
			GActionIntentHandle = Ui->OnActionIntent().AddLambda([WeakWorld](const FAnjiaoUiActionIntent& I)
			{ if (UWorld* W = WeakWorld.Get()) { RouteActionIntent(W, I); } });
			GDungeonIntentHandle = Ui->OnDungeonIntent().AddLambda([WeakWorld](const FAnjiaoUiDungeonIntent& I)
			{ if (UWorld* W = WeakWorld.Get()) { RouteDungeonIntent(W, I); } });
			GDeathIntentHandle = Ui->OnDeathChoiceIntent().AddLambda([WeakWorld](const FAnjiaoUiDeathIntent& I)
			{ if (UWorld* W = WeakWorld.Get()) { RouteDeathIntent(W, I); } });
			GSaveIntentHandle = Ui->OnSaveIntent().AddLambda([WeakWorld](const FAnjiaoUiSaveIntent& I)
			{ if (UWorld* W = WeakWorld.Get()) { RouteSaveIntent(W, I); } });
			GSwapIntentHandle = Ui->OnSwapIntent().AddLambda([WeakWorld](const FAnjiaoUiSwapIntent& I)
			{ if (UWorld* W = WeakWorld.Get()) { RouteSwapIntent(W, I); } });
			GCreateIntentHandle = Ui->OnCreateIntent().AddLambda([WeakWorld](const FAnjiaoUiCreateIntent& I)
			{ if (UWorld* W = WeakWorld.Get()) { RouteCreateIntent(W, I); } });
			GRestIntentHandle = Ui->OnRestIntent().AddLambda([WeakWorld](const FAnjiaoUiRestIntent& I)
			{ if (UWorld* W = WeakWorld.Get()) { RouteRestIntent(W, I); } });
			GAllocateIntentHandle = Ui->OnAllocatePointIntent().AddLambda([WeakWorld](const FAnjiaoUiAllocateIntent& I)
			{ if (UWorld* W = WeakWorld.Get()) { RouteAllocateIntent(W, I); } });
		}

		// 昼夜沿转发刷新（Presentation 不依赖 Sim，B-1；装配根订阅 EVT-WRL-002/003）。
		if (UAnjiaoClockSubsystem* Clock = ClockOf(World))
		{
			TWeakObjectPtr<UAnjiaoUiService> WeakUi(Ui);
			Clock->OnDawn().AddLambda([WeakUi](const FAnjiaoPhaseChangedEvent&)
			{ if (UAnjiaoUiService* U = WeakUi.Get()) { U->TriggerHudRefresh(); } });
			Clock->OnDusk().AddLambda([WeakUi](const FAnjiaoPhaseChangedEvent&)
			{ if (UAnjiaoUiService* U = WeakUi.Get()) { U->TriggerHudRefresh(); } });
		}

		// [玩测脚手架修复]（第五十九批）读档完成（EVT-SAV-001 方向 LOAD，桥回填后）⇒ 角色就绪信号 + HUD 刷新。
		if (UAnjiaoSaveSubsystem* SaveForLoad = SaveOf(World))
		{
			TWeakObjectPtr<UAnjiaoUiService> WeakUi(Ui);
			GLoadDoneHandle = SaveForLoad->OnSlotWritten().AddLambda(
				[WeakUi](const FAnjiaoSlotWrittenEvent& Ev)
				{
					if (Ev.Direction != EAnjiaoSaveDirection::LOAD) { return; }
					if (GMenuWidget.IsValid()) { GMenuWidget->SetCharacterReady(true); }
					if (UAnjiaoUiService* U = WeakUi.Get()) { U->TriggerHudRefresh(); }
				});
		}

		// 读档世界切换接缝（SEQ-LOAD L6；首版单主世界，当前世界即目标）。
		if (UAnjiaoSaveSubsystem* Save = SaveOf(World))
		{
			TWeakObjectPtr<UWorld> WeakWorld(World);
			Save->SetWorldSwitchFn([WeakWorld](int32 SlotId) -> bool
			{
				// 首版单主世界（地牢流送同 World，ADR-S-0003 D-4）：当前世界即目标。
				// 读档后角色重建经桥 RestoreSlot → 同入口 SpawnCharacterPawn（bFromSave）。
				UWorld* W = WeakWorld.Get();
				if (!W) { return false; }
				if (GPrimaryPawn.Get() == nullptr)
				{
					AnjiaoGameSession::SpawnCharacterPawn(W, /*bFromSave*/ true);
				}
				// [玩测脚手架]（第五十九批）：读档补载成长配置（新 Pawn 配置为空；派生量读档后现算需要）。
				if (AAnjiaoCharacterPawn* Pawn = GPrimaryPawn.Get())
				{
					LoadClsConfigInto(Pawn->ProgressionComponent);
				}
				// [玩测脚手架] 假人重登记（槽内生命体征面含假人 ⇒ L10 行 ID 不悬空；HP 由桥回填）。
				FAnjiaoSaveSlot Slot;
				bool bFromBackup = false;
				const FString SlotPath = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SaveGames"),
					FString::Printf(TEXT("slot_%d.sav"), SlotId));
				if (AnjiaoSaveFile::ReadSlotWithBackup(SlotPath, Slot, bFromBackup))
				{
					AnjiaoPlaytestScaffold::PrepareForLoad(W, Slot);
				}
				return true;
			});
		}

		// RETURN_MENU 世界切换接缝（简单模式死亡三选一；回主菜单 = 重载主世界）。
		if (UAnjiaoDungeonSubsystem* Dun = DunOf(World))
		{
			Dun->SetReturnMenuFn([]()
			{
				// 回主菜单（重载 M_Principal；存档点一致，世界切换归本接缝）。
				UGameplayStatics::OpenLevel(nullptr, FName(TEXT("M_Principal")));
			});
		}

		// HUD/菜单控件挂视口（布局 ⛔OPEN-0249，本批只交控件壳与通路）。
		// [玩测脚手架修复]（第五十九批）：InitGame 时 PlayerController 未就位（Login 在其后）⇒
		// 即时 CreateWidget 会被静默跳过（C12 遗留时序缺陷）。改挂世界 TickEnd 延迟到首个 PC 可用帧。
		if (Ui)
		{
			GEnsureWidgetsWorld = World;
			if (GEnsureWidgetsHandle.IsValid())
			{
				FWorldDelegates::OnWorldTickEnd.Remove(GEnsureWidgetsHandle);
			}
			GEnsureWidgetsHandle = FWorldDelegates::OnWorldTickEnd.AddStatic(&EnsureWidgetsTick);
			// 若 PC 已就位（读档重载等路径）则立即尝试一次。
			EnsureWidgetsTick(World, LEVELTICK_TimeOnly, 0.0f);
		}
	}

	void DisassembleSession()
	{
		if (UAnjiaoUiService* Ui = GUiService.Get())
		{
			if (GActionIntentHandle.IsValid()) { Ui->OnActionIntent().Remove(GActionIntentHandle); }
			if (GDungeonIntentHandle.IsValid()) { Ui->OnDungeonIntent().Remove(GDungeonIntentHandle); }
			if (GDeathIntentHandle.IsValid()) { Ui->OnDeathChoiceIntent().Remove(GDeathIntentHandle); }
			if (GSaveIntentHandle.IsValid()) { Ui->OnSaveIntent().Remove(GSaveIntentHandle); }
			if (GSwapIntentHandle.IsValid()) { Ui->OnSwapIntent().Remove(GSwapIntentHandle); }
			if (GCreateIntentHandle.IsValid()) { Ui->OnCreateIntent().Remove(GCreateIntentHandle); }
			if (GRestIntentHandle.IsValid()) { Ui->OnRestIntent().Remove(GRestIntentHandle); }
			if (GAllocateIntentHandle.IsValid()) { Ui->OnAllocatePointIntent().Remove(GAllocateIntentHandle); }
		}
		GActionIntentHandle.Reset();
		GDungeonIntentHandle.Reset();
		GDeathIntentHandle.Reset();
		GSaveIntentHandle.Reset();
		GSwapIntentHandle.Reset();
		GCreateIntentHandle.Reset();
		GRestIntentHandle.Reset();
		GAllocateIntentHandle.Reset();

		if (GHudWidget.IsValid()) { GHudWidget->RemoveFromParent(); }
		if (GMenuWidget.IsValid()) { GMenuWidget->RemoveFromParent(); }
		if (GPlaytestLogWidget.IsValid()) { GPlaytestLogWidget->RemoveFromParent(); }
		GHudWidget = nullptr;
		GMenuWidget = nullptr;
		GPlaytestLogWidget = nullptr;
		GPrimaryPawn = nullptr;
		GUiService = nullptr;

		// [OPEN-0023 方案B] 摘挥击窗口订阅 + 清待决态（扫描委托随 Pawn 组件销毁自清）。
		if (GMeleeWindowHandle.IsValid())
		{
			UAnjiaoMeleeWindowNotify::OnMeleeWindow.Remove(GMeleeWindowHandle);
			GMeleeWindowHandle.Reset();
		}
		bPendingMeleeAttack = false;

		// [玩测脚手架修复]（第五十九批）：摘延迟控件创建钩子 + 读档完成事件句柄。
		if (GEnsureWidgetsHandle.IsValid())
		{
			FWorldDelegates::OnWorldTickEnd.Remove(GEnsureWidgetsHandle);
			GEnsureWidgetsHandle.Reset();
		}
		GEnsureWidgetsWorld = nullptr;
		if (GLoadDoneHandle.IsValid())
		{
			// OnSlotWritten 订阅在进程级 Save 子系统；经 GUiService 世界取（解绑时世界仍在）。
			if (UAnjiaoUiService* Ui = GUiService.Get())
			{
				if (UWorld* W = Ui->GetWorld())
				{
					if (UAnjiaoSaveSubsystem* Save = SaveOf(W))
					{
						Save->OnSlotWritten().Remove(GLoadDoneHandle);
					}
				}
			}
			GLoadDoneHandle.Reset();
		}

		// [玩测脚手架]（第五十九批）：清理假人与采集点标记（床铺/备料属正式面，随世界卸载）。
		AnjiaoPlaytestScaffold::Teardown();
	}

	AAnjiaoCharacterPawn* SpawnCharacterPawn(UWorld* World, bool bFromSave)
	{
		if (!World) { return nullptr; }
		// 单玩家首版一 World 一角色：已有则不重复生成（读档同入口幂等）。
		if (GPrimaryPawn.IsValid())
		{
			return GPrimaryPawn.Get();
		}
		// Pawn 生成权威唯一（I-C7）：全工程角色 SpawnActor 只此一处。
		// [R4] 出生点 = 模板关卡 PlayerStart（M_Principal 自带；地面/灯光用模板关卡，不再自搭）。
		// PlayerStart 已含胶囊半高抬升（模板布置）；缺失时回落原点 + 胶囊半高（不猜关卡布置）。
		FVector SpawnLoc = FVector::ZeroVector;
		FRotator SpawnRot = FRotator::ZeroRotator;
		if (AActor* Start = UGameplayStatics::GetActorOfClass(World, APlayerStart::StaticClass()))
		{
			SpawnLoc = Start->GetActorLocation();
			SpawnRot = Start->GetActorRotation();
		}
		// [R4] 生成经蓝图类 BP_AnjiaoCharacter（网格/ABP/四 IA 配置落蓝图，模板口径 DR-10）；
		// 运行期 LoadObject（FObjectFinder 仅构造期）；蓝图缺失回落 C++ 基类（无网格，日志留痕不猜）。
		UClass* PawnClass = AAnjiaoCharacterPawn::StaticClass();
		if (UClass* BpClass = LoadObject<UClass>(nullptr,
			TEXT("/Game/Anjiao/Characters/BP_AnjiaoCharacter.BP_AnjiaoCharacter_C")))
		{
			PawnClass = BpClass;
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[Anjiao][R4] BP_AnjiaoCharacter 缺失，回落 C++ 基类（无网格/IA 配置）。"));
		}
		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		AAnjiaoCharacterPawn* Pawn = World->SpawnActor<AAnjiaoCharacterPawn>(
			PawnClass, SpawnLoc, SpawnRot, SpawnParams);
		if (!Pawn) { return nullptr; }

		// 组件接线 + 登记（创建链 C8 / 读档 L7 共用）。
		WireCharacter(World, Pawn);

		// 读档路径：面回填经桥 RestoreSlot（各 writer 写自己那份）；此处只登记，不写初始面。
		// 创建路径：初始面已由 RunCreateChain 写入，此处只登记与接线。
		(void)bFromSave;

		// 玩家控制器 possessing（移动/输入权威）。
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			PC->Possess(Pawn);
		}
		// [玩测脚手架]（第五十九批）：输入资产注入须在 Possess 之后（控制器就位才有 InputComponent 可绑）。
		ConfigurePlaytestInput(Pawn);
		return Pawn;
	}

	bool RunCreateChain(UWorld* World, const FAnjiaoUiCreateIntent& Intent)
	{
		if (!World) { return false; }
		UAnjiaoSaveSubsystem* Save = SaveOf(World);
		UAnjiaoClockSubsystem* Clock = ClockOf(World);
		UAnjiaoItemSubsystem* Item = ItemOf(World);
		UAnjiaoCombatSubsystem* Combat = CombatOf(World);
		UAnjiaoContentSubsystem* Content = World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UAnjiaoContentSubsystem>() : nullptr;

		// ---- C2 点购校验（超预算/越界 ⇒ 拒绝零写入，GWT-CREATE-03；不静默钳值） ----
		// 预算/初始/上限 ↑ 需/12-character 3.1.2d（27/8/17 [已定]）；经配置行读（⛔OPEN-0008 归内容批，夹具 [测试值]）。
		// 本批用需求层已定值做校验常量（创建链校验是规则执行，非配置行值；记回执）。
		constexpr int32 PointBuyBudget = 27;
		constexpr int32 PointBuyMin = 8;
		constexpr int32 PointBuyMax = 17;
		if (!AnjiaoAttributeRules::ValidatePointBuy(Intent.BaseScores, PointBuyBudget, PointBuyMin, PointBuyMax))
		{
			return false; // 拒绝 + 零写入（UI 停在点购步）
		}

		// ---- C1 时钟归零 + 种子注入（新档与读档互斥；BaseSeed 会话创建期注入，I-C2 零随机） ----
		if (Clock)
		{
			Clock->RestoreFromSave(0, TArray<FAnjiaoExpiryEntry>()); // SimSeconds=0（经唯一赋值点）
		}
		if (Combat)
		{
			// BaseSeed 注入（只准一次；新档创建期注入，非链内掷，INV-01）。
			// 种子来源：会话创建期固定注入（[技术值] 记回执；读档经 RestoreStreams 恢复）。
			// 仅首次注入（BaseSeed==0 哨兵）：骰子服务 World 级，同会话多次创建/PIE 重启复用同一 World，
			// 重复注入会触发断言；已注入则沿用（读档路径经 RestoreStreams 逐字恢复，不经此口）。
			if (Combat->GetDiceService()->GetStreams().BaseSeed == 0)
			{
				Combat->GetDiceService()->InjectBaseSeed(20261115);
			}
		}

		// ---- C8 先生成 Pawn（组件宿主就位），再写各面（C2~C7 经写入口） ----
		// 注：步序上 C2 属性先于 C7 初始面，但 Pawn 宿主须先就位才有组件可写。
		// 生成Pawn 不写面（只登记），各面写入按 C2→C4→C5→C6→C7 顺序经写入口。
		AAnjiaoCharacterPawn* Pawn = SpawnCharacterPawn(World, /*bFromSave*/ false);
		if (!Pawn) { return false; }
		UAnjiaoCharacterComponent* Char = Pawn->CharacterComponent;
		UAnjiaoProgressionComponent* Prog = Pawn->ProgressionComponent;
		UAnjiaoDamageableComponent* Dmg = Pawn->DamageableComponent;

		// ---- C2 属性点购（六项经 API-CHR-003 逐项写入） ----
		for (const TPair<EAnjiaoAbility, int32>& Pair : Intent.BaseScores)
		{
			Char->SetBaseAbilityScore(Pair.Key, Pair.Value, FName(TEXT("CREATE-POINTBUY")));
		}

		// ---- C3 种族（仅人类纯白板，零字段零加值，I-C6 显式空步） ----
		// （无操作：不建 RaceRowId 字段）

		// ---- C4 职业（写 ClassRowId，终身不可改）+ C5 熟练/风格 ----
		if (Prog)
		{
			// 成长配置经 DT_ClassCfg 受检加载 + 成型（与生产同路径；缺行启动断言报号）。
			TMap<FName, FAnjiaoClsCfgRow> ClsRows;
			const TArray<FName> ClsFields = AnjiaoCheckedTableLoad::FieldSet({
				TEXT("Id"), TEXT("HpFixedPerLevel"), TEXT("CasterKind"), TEXT("CastingAbility"),
				TEXT("bHasCastingAbility"), TEXT("MaxRing"), TEXT("bSubclassGrantsCasting"),
				TEXT("LevelCap"), TEXT("XpThreshold"), TEXT("XpGrant"), TEXT("bOnce"),
				TEXT("UnlockLevel"), TEXT("UsesCap"), TEXT("ResetOn"), TEXT("ContributionPool"),
				TEXT("ContributionValue"), TEXT("ContributionKind"), TEXT("ClassRowId"),
				TEXT("ParentClassRowId"), TEXT("SubclassTierLevel"), TEXT("FeatureRowIds"),
				TEXT("ProficiencyOptions"), TEXT("MasteryDiceStep"), TEXT("SourceRef") });
			AnjiaoCheckedTableLoad::LoadTableChecked<FAnjiaoClsCfgRow>(
				TEXT("/Game/Data/DT_ClassCfg.DT_ClassCfg"),
				FAnjiaoClsCfgRow::StaticStruct(), ClsFields, &FAnjiaoClsCfgRow::Id, ClsRows,
				TEXT("Anjiao SEQ-CHAR-CREATE (C12 MOD-CLS class cfg)"));
			FAnjiaoClsCfgView ClsView;
			BuildClsConfigView(ClsRows, ClsView);
			Prog->InitializeWithConfig(ClsView);
			Prog->InitializeClass(Intent.ClassRowId);
			Prog->SetProficiencies(Intent.ProficiencyRowIds);
			Prog->SelectFightingStyle(Intent.FightingStyleRowId);
		}

		// ---- C6 起始装备与资源（API-ITEM-001 入包 + API-CHR-015 初始金币） ----
		// 起始装备清单/初始金币 ↑ 需/12-character 3.1.2d（[初值]，⛔OPEN-0008 归内容批）。
		// 本批经内容快照读起始装备行（DT_Items 标签「起始」）；初始金币 20（需求层已定，记回执）。
		if (Item && Content)
		{
			const FName Backpack(TEXT("BAG-MAIN"));
			for (const TPair<FName, FAnjiaoItemRow>& Pair : Content->GetSnapshot().Items)
			{
				if (Pair.Value.Tags.Contains(FName(TEXT("起始"))))
				{
					Item->AcquireItem(Pair.Key, 1, EAnjiaoQuality::NORMAL, Backpack);
				}
			}
		}
		Char->ApplyGoldDelta(20.0, FName(TEXT("CREATE-GOLD"))); // 初始 20 金（↑ 需/12-character 3.1.2d）

		// ---- C7 初始状态（三压力初值 + HP 初值经 API-CHT-005 + 等级 1/经验 0 + HitDiceSpent=0） ----
		// 起始三压力 ↑ 需/12-character 3.1.2d（饥饿/体力/理智 100，[初值]）。
		// 新建角色 CurrentValues 为空 ⇒ 先播种 0（唯一 writer 组件），再经写入口加初值。
		Char->InitializePressureValues();
		Char->ApplyHungerDelta(100, FName(TEXT("CREATE-HUNGER")));
		Char->ApplyVigorRegen(100, FName(TEXT("CREATE-VIGOR")));
		// 理智初值经贡献项（INSTANT 入账）。
		FAnjiaoSanityContribution SanityInit;
		SanityInit.Pool = EAnjiaoSanityPool::ENVIRONMENT;
		SanityInit.Value = 100;
		SanityInit.Mode = EAnjiaoContributionMode::INSTANT;
		SanityInit.SourceId = FName(TEXT("CREATE-SANITY"));
		Char->AddSanityContribution(SanityInit);
		// HP 初值经治疗侧（API-CHT-005，INV-02；MaxHp 现算依赖 C2 属性 + C4 职业）。
		if (Dmg)
		{
			Dmg->InitializeCurrentHp(0);
			Dmg->ApplyHpDelta(Dmg->GetMaxHp(), FName(TEXT("CREATE-HP")));
		}

		// ---- C8 难度落 header + 链尾写盘请求（链内零 Flush，I-C8） ----
		if (Save)
		{
			Save->SetSessionDifficulty(Intent.Difficulty); // 难度属进度面（I-C5）
			// 首次写盘请求（链尾帧边界 flush，I-C8 链内零 Flush）；自动触发轮转槽（非手动槽）。
			Save->RequestSave(EAnjiaoSaveTrigger::PHASE_CHANGE, 0);
		}

		// [玩测脚手架]（第五十九批）：角色就位后布置玩测世界（假人/武器/采集点/床铺；正式世界生成归 B13）。
		AnjiaoPlaytestScaffold::SetupWorld(World);

		// [玩测脚手架] 角色就绪信号：创建链各面（C2 属性/C4 职业/C7 初始状态）已全部写入 ⇒
		// 菜单存档按钮解禁 + HUD 转正式渲染（零自算；此前刷新会读未初始化派生量）。
		if (GMenuWidget.IsValid())
		{
			GMenuWidget->SetCharacterReady(true);
		}
		if (GUiService.IsValid())
		{
			GUiService->TriggerHudRefresh();
		}
		return true;
	}

	AAnjiaoCharacterPawn* GetPrimaryPawn(UWorld* World)
	{
		return GPrimaryPawn.Get();
	}

	int64 ComputeLongRestTarget(UWorld* World, int64 NowSimSeconds)
	{
		// 长休目标 = 次日拂晓边界（经日历相位行换算，不写死点数，API-WRL-006/007）。
		UAnjiaoClockSubsystem* Clock = ClockOf(World);
		if (!Clock) { return NowSimSeconds; }
		const FAnjiaoCalendarView& Cal = Clock->GetCalendarView();
		// 拂晓 = DAY 相位起始小时（CAL-PHASE-DAY 行 StartHour）。
		int32 DawnHour = 6; // 缺省守卫（实际经相位行读；启动断言保证相位行完备）
		for (const FAnjiaoCalendarView::FPhaseRow& Phase : Cal.Phases)
		{
			if (Phase.Phase == EAnjiaoDayPhase::DAY)
			{
				DawnHour = Phase.StartHour;
				break;
			}
		}
		// 最近下一个拂晓：当日 DawnHour:00 未过则当日，已过则次日（经 API-WRL-007 换算）。
		// 不跳过中间日锚点——从午夜前入睡只跨一个拂晓锚点（GWT-REST-04 单夜代谢口径）。
		const int32 Today = AnjiaoTimeRules::DayIndexOf(NowSimSeconds);
		int64 Target = AnjiaoTimeRules::SimSecondsAt(Today, DawnHour, 0);
		if (Target <= NowSimSeconds)
		{
			Target += AnjiaoTimeRules::DayLengthSimSeconds;
		}
		return Target;
	}

	// 长休载体候选（落成且非残骸；内容导入批：匹配改配置行驱动，真实设施行 ID 为中文，子串猜测作废）。
	// 载体合法性 = 存在档行 PRS-MULT-REST-LONG-HP-<设施行ID> 或等于基础行后缀对应的载体（导入侧登记）。
	bool IsRestCarrierInstance(const FAnjiaoFacilityEntry& Entry, const FAnjiaoPressureCfgView& Cfg)
	{
		if (Entry.IsRubble) { return false; } // 残骸不算长休载体
		if (Entry.BuildDeadlineSimSeconds >= 0) { return false; } // 在建未落成不算
		const FName TierRowId = FName(*(AnjiaoPressureCfgIds::RestLongHpRatio.ToString()
			+ TEXT("-") + Entry.RowId.ToString()));
		return Cfg.FindRow(TierRowId) != nullptr;
	}

	bool HasRestFacility(UWorld* World)
	{
		// 长休设施条件（↑ 需/13-combat 2.3.8 / ADR-0030 D-2）：读 MOD-BLD 设施实例，
		// 按压力配置视图的载体档行匹配（无档行的设施不算载体，禁子串猜测）。
		UAnjiaoFacilitySubsystem* Facility = FacilityOf(World);
		UAnjiaoCharacterComponent* Char = CharOf(World);
		if (!Facility || !Char) { return false; }
		const FAnjiaoPressureCfgView& Cfg = Char->GetPressureCfgViewForCarrier();
		for (const FAnjiaoFacilityEntry& Entry : Facility->GetInstances().Instances)
		{
			if (IsRestCarrierInstance(Entry, Cfg)) { return true; }
		}
		return false;
	}

	FName GetLongRestCarrier(UWorld* World)
	{
		// 最优载体 = HP 档比例最高（同档取先遍历者；设施实例序稳定）。无载体 ⇒ NAME_None（休息链回落基础行下限）。
		UAnjiaoFacilitySubsystem* Facility = FacilityOf(World);
		UAnjiaoCharacterComponent* Char = CharOf(World);
		if (!Facility || !Char) { return NAME_None; }
		const FAnjiaoPressureCfgView& Cfg = Char->GetPressureCfgViewForCarrier();
		FName Best = NAME_None;
		int32 BestNumer = -1;
		for (const FAnjiaoFacilityEntry& Entry : Facility->GetInstances().Instances)
		{
			if (!IsRestCarrierInstance(Entry, Cfg)) { continue; }
			const FName TierRowId = FName(*(AnjiaoPressureCfgIds::RestLongHpRatio.ToString()
				+ TEXT("-") + Entry.RowId.ToString()));
			const FAnjiaoPressureCfgRow* TierRow = Cfg.FindRow(TierRowId);
			if (TierRow && TierRow->Numer > BestNumer)
			{
				BestNumer = TierRow->Numer;
				Best = Entry.RowId;
			}
		}
		return Best;
	}
}
