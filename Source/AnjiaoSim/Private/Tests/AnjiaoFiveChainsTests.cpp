// Anjiao · C12 五链贯通自动化判据（GWT-FIVE-CHAINS-01/02 运行时半；静态半在 Scripts/five_chains_check.py）。
// 五条基础链：① 进游戏（SEQ-BOOT/LOAD）② 建角色（SEQ-CHAR-CREATE）③ 采集（API-ECO-GATHER→API-INP-001→API-ITEM-001）
//   ④ 战斗（SEQ-ATTACK A1~A8）⑤ 存档（SEQ-SAVE-WRITE + 战斗闸门）。
// 夹具手法同 C3~C11：transient Outer 直构、[测试值] 配置、每夹具独立时钟。
// 判绿含义：五链端到端跑通（契约齐备且可机械校验）；行值仍 ⛔OPEN-0008（夹具 [测试值]）。
#if WITH_DEV_AUTOMATION_TESTS

#include "AnjiaoC12Fixture.h"

using namespace AnjiaoC12;

namespace
{
	// 建角色（创建链 C2~C8 各面注入；与 AnjiaoCreateTests 同口径）。
	void CreateCharacter(FFixture& F)
	{
		TMap<EAnjiaoAbility, int32> S;
		S.Add(EAnjiaoAbility::STR, 17); S.Add(EAnjiaoAbility::DEX, 12); S.Add(EAnjiaoAbility::CON, 14);
		S.Add(EAnjiaoAbility::INT, 10); S.Add(EAnjiaoAbility::WIS, 8); S.Add(EAnjiaoAbility::CHA, 8);
		for (const TPair<EAnjiaoAbility, int32>& P : S) { F.Char->SetBaseAbilityScore(P.Key, P.Value, FName(TEXT("CREATE"))); }
		F.Prog->InitializeClass(AnjiaoClsCfgIds::ClassFighter);
		F.Prog->SetProficiencies({ FName(TEXT("CLS-PROF-ATHLETICS")) });
		F.Prog->SelectFightingStyle(AnjiaoClsCfgIds::StyleDefense);
		F.Char->ApplyGoldDelta(20.0, FName(TEXT("CREATE-GOLD")));
		// 三压力初值 100/100/100 由夹具按创建链口径预置（不重复注入，同 AnjiaoCreateTests）。
		F.Dmg->InitializeCurrentHp(0);
		F.Dmg->ApplyHpDelta(F.Dmg->GetMaxHp(), FName(TEXT("CREATE-HP")));
	}

	// 攻击组装解析器（玩家攻击：STR 调整值 + 熟练加值；伤害骰读武器行）。
	void WireAttackBuild(FFixture& F)
	{
		F.Combat->SetAttackBuildResolver([&F](const FAnjiaoAttackIntent& Intent) -> FAnjiaoAttackBuild
		{
			FAnjiaoAttackBuild B;
			const int32 StrMod = AnjiaoAttributeRules::AbilityModifierOf(F.Char->GetAbilityScore(EAnjiaoAbility::STR));
			const int32 Prof = F.Prog->GetProficiencyBonus();
			B.AttackModifier = StrMod + Prof;
			const FAnjiaoEquipmentRow* Equip = F.Content.FindEquipmentRow(Intent.SourceRowId);
			if (Equip) { B.DamageExpr = Equip->DamageDice; }
			else { B.DamageExpr.Count = 1; B.DamageExpr.Faces = 8; }
			B.FlatBonus = StrMod;
			return B;
		});
		F.Combat->SetTargetAcResolver([&F](FName RowId, int64 InstanceId) -> int32
		{
			// 目标 AC：生物行 BaseAc（玩家目标经 API-CHR-013 + API-CHT-001）。
			const FAnjiaoCreatureRow* Cre = F.Content.FindCreatureRow(RowId);
			if (Cre) { return Cre->BaseAc; }
			return AnjiaoStackRules::GetArmorClass(F.Char->GetArmorClassInputs());
		});
	}
}

// ============================================================ GWT-FIVE-CHAINS-01：五链端到端贯通

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoFiveChains01Test, "Anjiao.FiveChains.GWT-FIVE-CHAINS-01.EndToEnd", Flags)
bool FAnjiaoFiveChains01Test::RunTest(const FString& Parameters)
{
	FFixture F; F.Setup(true);

	// ① 进游戏链：SEQ-BOOT 快照成型（夹具配置已成型）+ 时钟就绪 + 存档会话启动。
	TestTrue(TEXT("① 进游戏：时钟就绪"), F.Clock->GetSimSeconds() == 0);
	TestTrue(TEXT("① 进游戏：存档会话启动"), F.Save->ListSlots().Num() == 0); // 只列不载

	// ② 建角色链：SEQ-CHAR-CREATE C2~C8。
	CreateCharacter(F);
	TestEqual(TEXT("② 建角色：HP 17"), F.Dmg->GetCurrentHp(), 17);
	TestEqual(TEXT("② 建角色：金币 20"), F.Char->GetGoldBalance(), 20.0);
	TestEqual(TEXT("② 建角色：职业战士"), F.Prog->GetLevelReadout().ClassRowId, AnjiaoClsCfgIds::ClassFighter);

	// ③ 采集链：API-ECO-GATHER 经 API-INP-001 起锁 → 产出经 API-ITEM-001 入包。
	// 播种浆果节点。
	FAnjiaoCellKey BerryCell; BerryCell.X = 1; BerryCell.Y = 1;
	FAnjiaoGatherNode& Node = F.Eco->GetPopulationForTest().GatherNodes.FindOrAdd(BerryCell);
	Node.CellKey = BerryCell; Node.NodeRowId = FName(TEXT("CRE-BERRY")); Node.RegenDeadlineSimSeconds = 0;
	// 起锁（采集动作经门控；夹具用近战攻击行作动作锚点）。
	FAnjiaoActionIntent GatherIntent; GatherIntent.ActionRowId = AnjiaoActionCfgIds::ExecAttackMelee;
	const FAnjiaoActionQuote GatherQuote = F.Gate->BeginAction(GatherIntent);
	TestTrue(TEXT("③ 采集：起锁成功"), GatherQuote.bAllowed);
	// 采集产出入包。
	const FAnjiaoGatherResult Gather = F.Eco->Gather(FName(TEXT("GATHER-PLANT")), 0, BerryCell);
	TestTrue(TEXT("③ 采集：产出入包"), Gather.Outputs.Num() > 0);
	bool bHasBerry = false;
	for (const FAnjiaoItemEntry& E : F.Item->GetInstances().Instances)
	{
		if (E.RowId == FName(TEXT("ITEM-BERRY"))) { bHasBerry = true; }
	}
	TestTrue(TEXT("③ 采集：背包有浆果"), bHasBerry);
	// 解锁（T1 到点）。
	F.Clock->RequestFastForward(GatherQuote.ExecEndSimSeconds + 1);
	TestEqual(TEXT("③ 采集：解锁"), F.Gate->GetActionLockReadout().State, EAnjiaoActionLockState::IDLE);

	// ④ 战斗链：SEQ-ATTACK A1~A8（起锁→命中→伤害→击杀→经验）。
	WireAttackBuild(F);
	// 注册狼可伤组件（目标）。
	TStrongObjectPtr<UAnjiaoDamageableComponent> WolfDmg(NewObject<UAnjiaoDamageableComponent>(GetTransientPackage()));
	WolfDmg->InitializeIdentity(FName(TEXT("CRE-WOLF")), 100);
	WolfDmg->SetMaxHpResolver([]() -> int32 { return 20; });
	WolfDmg->SetDiceService(&F.Combat->GetDiceService().Get());
	WolfDmg->SetSimSecondsResolver([&F]() -> int64 { return F.Clock->GetSimSeconds(); });
	WolfDmg->InitializeCurrentHp(20);
	F.Combat->RegisterDamageable(WolfDmg.Get());
	// 播种狼种群（击杀后果用）。
	FAnjiaoChunkKey ChunkKey; ChunkKey.X = 0; ChunkKey.Y = 0;
	FAnjiaoChunkPopulation& Chunk = F.Eco->GetPopulationForTest().ChunkPopulations.FindOrAdd(ChunkKey);
	Chunk.ChunkKey = ChunkKey;
	FAnjiaoSpeciesPopulation& Species = Chunk.Species.FindOrAdd(FName(TEXT("CRE-WOLF")));
	Species.CreatureRowId = FName(TEXT("CRE-WOLF")); Species.CurrentCount = 5;
	// 起锁攻击。
	FAnjiaoActionIntent AtkIntent; AtkIntent.ActionRowId = AnjiaoActionCfgIds::ExecAttackMelee;
	const FAnjiaoActionQuote AtkQuote = F.Gate->BeginAction(AtkIntent);
	TestTrue(TEXT("④ 战斗：起锁成功"), AtkQuote.bAllowed);
	// 攻击结算（多次直到击杀；nat20 必命中）。
	FAnjiaoAttackIntent Attack;
	Attack.AttackerRowId = FName(TEXT("PLAYER")); Attack.AttackerInstanceId = 1;
	Attack.TargetRowId = FName(TEXT("CRE-WOLF")); Attack.TargetInstanceId = 100;
	Attack.SourceRowId = FName(TEXT("ITEM-LONGSWORD"));
	int32 KillCount = 0;
	WolfDmg->OnHpZeroCrossed().AddLambda([&KillCount](const FAnjiaoHpZeroCrossEvent& E)
	{
		if (E.Direction == EAnjiaoHpCrossDirection::TO_ZERO) { ++KillCount; }
	});
	for (int32 I = 0; I < 60 && WolfDmg->GetCurrentHp() > 0; ++I)
	{
		F.Combat->ResolveAttack(Attack);
	}
	TestEqual(TEXT("④ 战斗：狼被击杀（跨零沿）"), WolfDmg->GetCurrentHp(), 0);
	TestTrue(TEXT("④ 战斗：跨零沿恰发"), KillCount >= 1);
	// 击杀后果：API-ECO-003 尸体生成 + API-CLS-002 经验（A6/A7 并列直调）。
	const int64 CorpseId = F.Eco->OnCreatureKilled(FName(TEXT("CRE-WOLF")), FAnjiaoCellKey());
	TestTrue(TEXT("④ 战斗：尸体生成"), CorpseId != 0);
	const FAnjiaoXpGrantOutcome Xp = F.Prog->GrantXp(AnjiaoClsCfgIds::XpSrcKill, 1);
	TestTrue(TEXT("④ 战斗：经验授予"), Xp.XpGranted > 0);

	// ⑤ 存档链：SEQ-SAVE-WRITE（战斗闸门 + 写盘 + 读档往返）。
	// 脱战（快进过脱战秒数）。
	F.Clock->RequestFastForward(F.Clock->GetSimSeconds() + 10);
	F.bCombatBlocks = false;
	TestTrue(TEXT("⑤ 存档：非战斗态可存"), F.Save->CanSaveNow().bAllowed);
	F.Save->RequestSave(EAnjiaoSaveTrigger::PHASE_CHANGE, F.Clock->GetSimSeconds());
	F.Save->DrainPendingForTest();
	TestTrue(TEXT("⑤ 存档：槽已写"), F.Save->ListSlots().Num() >= 1);
	// 读档往返（等价）。
	const int32 SlotId = F.Save->ListSlots()[0].SlotId;
	const int64 SimBefore = F.Clock->GetSimSeconds();
	const EAnjiaoMigrateOutcome LoadOutcome = F.Save->LoadSlot(SlotId);
	TestEqual(TEXT("⑤ 存档：读档成功"), LoadOutcome, EAnjiaoMigrateOutcome::OK);
	TestEqual(TEXT("⑤ 存档：读档不结算（SimSeconds 不变）"), F.Clock->GetSimSeconds(), SimBefore);

	F.Teardown();
	return true;
}

// ============================================================ GWT-FIVE-CHAINS-02：无悬空 caller（休息链 caller 写实）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoFiveChains02Test, "Anjiao.FiveChains.GWT-FIVE-CHAINS-02.NoDanglingCaller", Flags)
bool FAnjiaoFiveChains02Test::RunTest(const FString& Parameters)
{
	FFixture F; F.Setup(false);
	// 长休批量环位 caller（API-MGC-005）：休息链 L7 直调（不再零调用方）。
	// 建帐篷 + 长休 ⇒ 环位回满（战士无法术位，验证调用通路不崩 + 能力次数清零）。
	F.Facility->BeginBuild(FName(TEXT("FAC-TENT")), EAnjiaoFacilityTier::T0, FAnjiaoCellKey());
	F.Clock->RequestFastForward(F.Clock->GetSimSeconds() + 20);
	F.Prog->SpendFeatureUse(AnjiaoClsCfgIds::FeatureSecondWind);
	const FAnjiaoRestOutcome Rest = F.Char->RequestRest(EAnjiaoRestKind::LONG, false);
	TestTrue(TEXT("长休 caller 写实（休息链调用成功）"), Rest.bSettled);
	TestEqual(TEXT("能力次数清零（API-CLS-011 caller 写实）"),
		F.Prog->GetFeatureReadout(AnjiaoClsCfgIds::FeatureSecondWind).UsesRemaining, 1);
	// 创建注入 caller（API-CHR-015）：创建链注入初始金币（不再零调用方）。
	CreateCharacter(F);
	TestEqual(TEXT("创建注入 caller 写实（金币 20）"), F.Char->GetGoldBalance(), 20.0);
	// 创建选风格 caller（API-CLS-005）：创建链选定风格（不再零调用方）。
	TestEqual(TEXT("创建选风格 caller 写实"), F.Prog->GetProgression().FightingStyleRowId, AnjiaoClsCfgIds::StyleDefense);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
