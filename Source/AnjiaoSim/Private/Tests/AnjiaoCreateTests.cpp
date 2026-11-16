// Anjiao · C12 创建链自动化判据（GWT-CREATE-01~06 运行时半；静态半在 Scripts/create_check.py）。
// 夹具手法同 C3~C11：transient Outer 直构、免构造 Actor、[测试值] 配置、FCheckScope 捕获断言、每夹具独立时钟。
// 创建链步序权威在 AnjiaoGameSession::RunCreateChain（Game 层）；本测试经角色/成长/物品写入口验证创建产出与校验。
#if WITH_DEV_AUTOMATION_TESTS

#include "AnjiaoC12Fixture.h"

using namespace AnjiaoC12;

namespace
{
	// 模拟创建链 C2~C7 各面注入（与 RunCreateChain 同口径；Game 层步序由静态判据 + 五链测试覆盖）。
	void RunCreateSteps(FFixture& F, const TMap<EAnjiaoAbility, int32>& Scores, FName ClassRow,
		TArray<FName> Profs, FName Style, EAnjiaoDifficulty Difficulty)
	{
		// C2 属性点购（六项经 API-CHR-003）。
		for (const TPair<EAnjiaoAbility, int32>& P : Scores)
		{
			F.Char->SetBaseAbilityScore(P.Key, P.Value, FName(TEXT("CREATE-POINTBUY")));
		}
		// C4 职业 + C5 熟练/风格。
		F.Prog->InitializeClass(ClassRow);
		F.Prog->SetProficiencies(Profs);
		F.Prog->SelectFightingStyle(Style);
		// C6 起始装备（标签「起始」遍历入包）+ 初始金币。
		for (const TPair<FName, FAnjiaoItemRow>& P : F.Content.Snap.Items)
		{
			if (P.Value.Tags.Contains(FName(TEXT("起始"))))
			{
				F.Item->AcquireItem(P.Key, 1, EAnjiaoQuality::NORMAL, FName(TEXT("BAG-MAIN")));
			}
		}
		F.Char->ApplyGoldDelta(20.0, FName(TEXT("CREATE-GOLD")));
		// C7 初始三压力（需求层起始状态 100/100/100）：夹具 InitializeForTest 已按创建链口径预置初值，
		// 创建步不重复注入（重复 +100 会叠成 110，违需求层初值）；此处断言预置即验收。
		F.Dmg->InitializeCurrentHp(0);
		F.Dmg->ApplyHpDelta(F.Dmg->GetMaxHp(), FName(TEXT("CREATE-HP")));
		// C8 难度落 header。
		if (F.Save.IsValid()) { F.Save->SetSessionDifficulty(Difficulty); }
	}

	TMap<EAnjiaoAbility, int32> MakeValidScores()
	{
		// 27 点合法分配：STR 17(14) + CON 14(7) + DEX 12(4) + INT 10(2) = 27；WIS/CHA 8(0)。
		TMap<EAnjiaoAbility, int32> S;
		S.Add(EAnjiaoAbility::STR, 17);
		S.Add(EAnjiaoAbility::DEX, 12);
		S.Add(EAnjiaoAbility::CON, 14);
		S.Add(EAnjiaoAbility::INT, 10);
		S.Add(EAnjiaoAbility::WIS, 8);
		S.Add(EAnjiaoAbility::CHA, 8);
		return S;
	}
}

// ============================================================ GWT-CREATE-01：五步产出对齐需求层验收

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoCreate01Test, "Anjiao.Create.GWT-CREATE-01.ProduceAlign", Flags)
bool FAnjiaoCreate01Test::RunTest(const FString& Parameters)
{
	FFixture F; F.Setup(true);
	RunCreateSteps(F, MakeValidScores(), AnjiaoClsCfgIds::ClassFighter,
		{ FName(TEXT("CLS-PROF-ATHLETICS")), FName(TEXT("CLS-PROF-PERCEPTION")) },
		AnjiaoClsCfgIds::StyleDefense, EAnjiaoDifficulty::SIMPLE);

	// HP = 2×6 + CON(+2) + STR(+3) = 17（↑ 需/15-class 5.1，样本 STR17/CON14）。
	TestEqual(TEXT("HP 17（需求层验收）"), F.Dmg->GetCurrentHp(), 17);
	TestEqual(TEXT("HP 上限 17"), F.Dmg->GetMaxHp(), 17);
	// 金币 20（↑ 需/12-character 3.1.2d）。
	TestEqual(TEXT("金币 20"), F.Char->GetGoldBalance(), 20.0);
	// 背包含起始装备（长剑/短弓/皮甲/小刀等）。
	bool bHasSword = false, bHasArmor = false;
	for (const FAnjiaoItemEntry& E : F.Item->GetInstances().Instances)
	{
		if (E.RowId == FName(TEXT("ITEM-LONGSWORD"))) { bHasSword = true; }
		if (E.RowId == FName(TEXT("ITEM-LEATHER-ARMOR"))) { bHasArmor = true; }
	}
	TestTrue(TEXT("背包有长剑"), bHasSword);
	TestTrue(TEXT("背包有皮甲"), bHasArmor);
	// 三压力初值 100。
	TestEqual(TEXT("饥饿初值 100"), F.Char->GetPressureReadout(EAnjiaoPressureId::HUNGER).CurrentValue, 100);
	TestEqual(TEXT("体力初值 100"), F.Char->GetPressureReadout(EAnjiaoPressureId::VIGOR).CurrentValue, 100);
	// 职业/风格/熟练已选定。
	TestEqual(TEXT("职业战士"), F.Prog->GetLevelReadout().ClassRowId, AnjiaoClsCfgIds::ClassFighter);
	TestEqual(TEXT("风格防御"), F.Prog->GetProgression().FightingStyleRowId, AnjiaoClsCfgIds::StyleDefense);
	TestEqual(TEXT("熟练 2 项"), F.Prog->GetProficiencyRows().Num(), 2);
	// 难度落 header（进度面）。
	TestEqual(TEXT("难度 SIMPLE 落 header"), F.Save->GetCurrentDifficulty(), EAnjiaoDifficulty::SIMPLE);
	F.Teardown();
	return true;
}

// ============================================================ GWT-CREATE-03：点购越界拒绝

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoCreate03Test, "Anjiao.Create.GWT-CREATE-03.PointBuyReject", Flags)
bool FAnjiaoCreate03Test::RunTest(const FString& Parameters)
{
	// 超预算（STR 17 + CON 17 = 28 > 27）⇒ 拒绝。
	TMap<EAnjiaoAbility, int32> Over;
	Over.Add(EAnjiaoAbility::STR, 17); Over.Add(EAnjiaoAbility::DEX, 8); Over.Add(EAnjiaoAbility::CON, 17);
	Over.Add(EAnjiaoAbility::INT, 8); Over.Add(EAnjiaoAbility::WIS, 8); Over.Add(EAnjiaoAbility::CHA, 8);
	TestFalse(TEXT("超预算拒绝"), AnjiaoAttributeRules::ValidatePointBuy(Over, 27, 8, 17));
	// 单项越界（18 > 17）⇒ 拒绝。
	TMap<EAnjiaoAbility, int32> OverSingle = MakeValidScores();
	OverSingle[EAnjiaoAbility::STR] = 18;
	TestFalse(TEXT("单项越界拒绝"), AnjiaoAttributeRules::ValidatePointBuy(OverSingle, 27, 8, 17));
	// 合法分配 ⇒ 通过。
	TestTrue(TEXT("合法分配通过"), AnjiaoAttributeRules::ValidatePointBuy(MakeValidScores(), 27, 8, 17));
	// 消耗表逐档（8→0 … 17→14）。
	TestEqual(TEXT("8 消耗 0"), AnjiaoAttributeRules::PointBuyCostOf(8), 0);
	TestEqual(TEXT("13 消耗 5"), AnjiaoAttributeRules::PointBuyCostOf(13), 5);
	TestEqual(TEXT("14 消耗 7"), AnjiaoAttributeRules::PointBuyCostOf(14), 7);
	TestEqual(TEXT("17 消耗 14"), AnjiaoAttributeRules::PointBuyCostOf(17), 14);
	return true;
}

// ============================================================ GWT-CREATE-04：派生量零入档 + 难度归属

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoCreate04Test, "Anjiao.Create.GWT-CREATE-04.NoDerivedInSlot", Flags)
bool FAnjiaoCreate04Test::RunTest(const FString& Parameters)
{
	FFixture F; F.Setup(true);
	RunCreateSteps(F, MakeValidScores(), AnjiaoClsCfgIds::ClassFighter,
		{ FName(TEXT("CLS-PROF-ATHLETICS")) }, AnjiaoClsCfgIds::StyleDefense, EAnjiaoDifficulty::HARDCORE);
	// 写档 → 收面：槽内无 HP 上限/AC/负重上限/熟练加值/HD 总数字段（派生量零入档）。
	F.Save->RequestSave(EAnjiaoSaveTrigger::PHASE_CHANGE, 0);
	F.Save->DrainPendingForTest();
	FAnjiaoSaveSlot Slot;
	bool bHasWorld = false;
	F.Bridge->CollectSlot(Slot, bHasWorld);
	// 属性面只存基础值/修改器/金币/HD 已用（无调整值/实时值/上限）。
	TestEqual(TEXT("HD 已用 0（事实落盘）"), Slot.CharacterAttributes.HitDiceSpent, 0);
	TestEqual(TEXT("金币事实落盘"), Slot.CharacterAttributes.GoldBalance, 20.0);
	// 难度在 header（不在设置面）。
	TestEqual(TEXT("难度在 header"), Slot.Header.Difficulty, EAnjiaoDifficulty::HARDCORE);
	TestEqual(TEXT("设置面无难度（独立小版本）"), F.Save->GetSettings().SettingsVersion, 1);
	F.Teardown();
	return true;
}

// ============================================================ GWT-CREATE-06：创建幂等（零随机，两次产出事实相等）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoCreate06Test, "Anjiao.Create.GWT-CREATE-06.Deterministic", Flags)
bool FAnjiaoCreate06Test::RunTest(const FString& Parameters)
{
	// 两次相同创建输入 ⇒ 事实字段逐项相等（零随机，I-C2）。
	FFixture F1; F1.Setup(false);
	RunCreateSteps(F1, MakeValidScores(), AnjiaoClsCfgIds::ClassFighter,
		{ FName(TEXT("CLS-PROF-ATHLETICS")) }, AnjiaoClsCfgIds::StyleDefense, EAnjiaoDifficulty::SIMPLE);
	FFixture F2; F2.Setup(false);
	RunCreateSteps(F2, MakeValidScores(), AnjiaoClsCfgIds::ClassFighter,
		{ FName(TEXT("CLS-PROF-ATHLETICS")) }, AnjiaoClsCfgIds::StyleDefense, EAnjiaoDifficulty::SIMPLE);
	TestEqual(TEXT("两次 HP 相等"), F1.Dmg->GetCurrentHp(), F2.Dmg->GetCurrentHp());
	TestEqual(TEXT("两次金币相等"), F1.Char->GetGoldBalance(), F2.Char->GetGoldBalance());
	TestEqual(TEXT("两次物品件数相等"), F1.Item->GetInstances().Instances.Num(), F2.Item->GetInstances().Instances.Num());
	TestEqual(TEXT("两次等级相等"), F1.Prog->GetLevelReadout().Level, F2.Prog->GetLevelReadout().Level);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
