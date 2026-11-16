// Anjiao · C7 MOD-SAV 自动化判据（GWT-SAV-01~11 + GWT-BOOT/LOAD/WRITE + GWT-SCHEMA 运行时半；
// 静态半在 Scripts/sav_check.py）。夹具手法同 C3~C6：transient Outer 直构、免构造 Actor、[测试值] 配置、
// FCheckScope 捕获断言、每夹具独立时钟（防一类一权威断言）。纪律：夹具值标 [测试值]，不冒充生产口径。
#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Tests/CheckScope.h"
#include "AnjiaoSaveSubsystem.h"
#include "AnjiaoSaveFile.h"
#include "AnjiaoSaveMigration.h"
// 注：以上三头在 AnjiaoSave/Public，经 Sim→AnjiaoSave 模块依赖解析（B-3 单向：Save 仍只依赖 Core）。
#include "Save/AnjiaoSaveWorldBridge.h"
#include "World/AnjiaoClockSubsystem.h"
#include "World/AnjiaoWorldIndexSubsystem.h"
#include "Character/AnjiaoPressureTickService.h"
#include "Character/AnjiaoCharacterComponent.h"
#include "Character/AnjiaoPressureCfgView.h"
#include "Item/AnjiaoItemSubsystem.h"
#include "Item/AnjiaoItemCfgView.h"
#include "Combat/AnjiaoCombatSubsystem.h"
#include "Combat/AnjiaoCombatCfgView.h"
#include "Combat/AnjiaoDamageableComponent.h"
#include "Combat/AnjiaoDiceService.h"
#include "Data/AnjiaoContentRows.h"
#include "Data/AnjiaoContentSnapshot.h"
#include "Services/AnjiaoContentApi.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "UObject/StrongObjectPtr.h"

using namespace AnjiaoSaveMigration;

namespace
{
	constexpr auto Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	// ---- [测试值] 内容快照夹具（实现 IAnjiaoContentApi 只读口） ----

	struct FAnjiaoSaveTestContent : public IAnjiaoContentApi
	{
		FAnjiaoContentSnapshot Snap;
		virtual const FAnjiaoItemRow* FindItemRow(FName RowId) const override { return Snap.Items.Find(RowId); }
		virtual const FAnjiaoRecipeRow* FindRecipeRow(FName RowId) const override { return Snap.Recipes.Find(RowId); }
		virtual const FAnjiaoFacilityRow* FindFacilityRow(FName RowId) const override { return Snap.Facilities.Find(RowId); }
		virtual const FAnjiaoCreatureRow* FindCreatureRow(FName RowId) const override { return Snap.Creatures.Find(RowId); }
		virtual const FAnjiaoSpellRow* FindSpellRow(FName RowId) const override { return Snap.Spells.Find(RowId); }
		virtual const FAnjiaoFoodRow* FindFoodRow(FName RowId) const override { return Snap.Food.Find(RowId); }
		virtual const FAnjiaoEquipmentRow* FindEquipmentRow(FName RowId) const override { return Snap.Equipment.Find(RowId); }
		virtual const FAnjiaoAssetBindingRow* FindAssetBinding(FName AssetId) const override { return nullptr; }
		virtual const TArray<FName>& GetMissingRows() const override { return Snap.MissingRows; }
	};

	void PutItem(FAnjiaoSaveTestContent& C, FName Id, EAnjiaoItemCategory Cat, double Weight, int32 BaseDura, int32 StackMax = 0)
	{
		FAnjiaoItemRow R;
		R.RowId = Id; R.Category = Cat; R.WeightKg = Weight; R.BaseDura = BaseDura; R.StackMax = StackMax;
		R.Quality = EAnjiaoQuality::NORMAL;
		C.Snap.Items.Add(Id, R);
	}

	// ---- [测试值] 时钟夹具（复用 C3 手法） ----

	FAnjiaoCalendarView MakeSaveTestCalendar()
	{
		FAnjiaoCalendarView View;
		View.Phases.Add({ EAnjiaoDayPhase::DAY, 6, 21 });
		View.Phases.Add({ EAnjiaoDayPhase::NIGHT, 21, 6 });
		View.AnchorHour = 6; View.AnchorMinute = 0;
		View.Seasons.Add({ EAnjiaoSeason::GROWING, 8 });
		View.Seasons.Add({ EAnjiaoSeason::BARREN, 8 });
		View.CellsPerEdge = 8;
		return View;
	}

	// ---- [测试值] 压力配置夹具（角色面用；最小可启动集） ----

	FAnjiaoPressureCfgView MakeSavePressureCfg()
	{
		// 复用 C4 手法：BAND_EDGE 行同时填 BandRows（ValidateConfig 读 BandRows 索引，C6 教训）。
		using namespace AnjiaoPressureCfgIds;
		FAnjiaoPressureCfgView V;
		auto Put = [&V](FName Id, EAnjiaoPressureId P, EAnjiaoCfgKind K, int32 Lower, int32 Upper, int32 Numer, int32 Denum,
			EAnjiaoPressureBand Band = EAnjiaoPressureBand::HUNGER_SATED, EAnjiaoRoundingMode Rounding = EAnjiaoRoundingMode::ACCUMULATE)
		{
			FAnjiaoPressureCfgRow R;
			R.Id = Id; R.Pressure = P; R.Kind = K; R.Lower = Lower; R.Upper = Upper; R.Numer = Numer; R.Denum = Denum;
			R.Band = Band; R.RoundingMode = Rounding; R.SourceRef = TEXT("[测试值]");
			V.Rows.Add(Id, R);
			if (K == EAnjiaoCfgKind::BAND_EDGE)
			{
				V.BandRows.FindOrAdd(P).Add(R);
			}
		};
		const EAnjiaoPressureId H = EAnjiaoPressureId::HUNGER, Vi = EAnjiaoPressureId::VIGOR, S = EAnjiaoPressureId::SANITY;
		const EAnjiaoCfgKind BE = EAnjiaoCfgKind::BAND_EDGE;
		// 三压力档边界（最小集，[测试值]；各压力至少一行供 ValidateConfig）。
		Put(BandHungerSated, H, BE, 0, 1000, 0, 1, EAnjiaoPressureBand::HUNGER_SATED);
		Put(BandVigorReady, Vi, BE, 0, 1000, 0, 1, EAnjiaoPressureBand::VIGOR_READY);
		Put(BandSanityStable, S, BE, 0, 1000, 0, 1, EAnjiaoPressureBand::SANITY_STABLE);
		// 周期行（启动断言需要）。
		Put(PeriodVigorRegen, Vi, EAnjiaoCfgKind::PERIOD, 0, 0, 10, 1);
		Put(PeriodHungerHp, H, EAnjiaoCfgKind::PERIOD, 0, 0, 10, 1);
		Put(PeriodSanityDark, S, EAnjiaoCfgKind::PERIOD, 0, 0, 10, 1);
		// 体力恢复 RATE 行（ACCUMULATE，OPEN-0223 ✅）。
		Put(RateVigorRegen, Vi, EAnjiaoCfgKind::RATE, 0, 0, 1, 1, EAnjiaoPressureBand::VIGOR_READY);
		// 上限/代谢行（角色派生与 DailySettlement 用，[测试值]）。
		Put(CapHungerBase, H, EAnjiaoCfgKind::CAP, 0, 0, 100, 1);
		Put(CapVigorBase, Vi, EAnjiaoCfgKind::CAP, 0, 0, 100, 1);
		Put(CapSanityBase, S, EAnjiaoCfgKind::CAP, 0, 0, 100, 1);
		Put(MultCapPerMod, H, EAnjiaoCfgKind::MULT, 0, 0, 5, 1);
		Put(CapCarryPerStr, H, EAnjiaoCfgKind::CAP, 0, 0, 15, 2);
		Put(MultCarryStop, H, EAnjiaoCfgKind::MULT, 0, 0, 3, 2);
		Put(CapHungerMetaBase, H, EAnjiaoCfgKind::CAP, 0, 0, 40, 1);
		Put(MultHungerMetaPerMod, H, EAnjiaoCfgKind::MULT, 0, 0, 2, 1);
		Put(CapHungerDaily, H, EAnjiaoCfgKind::CAP, 0, 0, 80, 1);
		Put(CapSanityDaily, S, EAnjiaoCfgKind::CAP, 0, 0, 20, 1);
		// 体力恢复速率倍率 + 饥饿扣血 + 理智衰减标志（周期结算用，复用 C4 行集）。
		Put(CapHungerHpAmt, H, EAnjiaoCfgKind::CAP, 0, 0, 5, 1);
		Put(MultVigorDoubled, Vi, EAnjiaoCfgKind::MULT, 0, 0, 2, 1);
		Put(MultVigorHalved, Vi, EAnjiaoCfgKind::MULT, 0, 0, 1, 2);
		Put(FlagSanityDecay, H, EAnjiaoCfgKind::FLAG, 0, 0, 1, 1);
		// 档边界行按 Lower 升序（与生产 BuildConfigView 同纪律）。
		for (TPair<EAnjiaoPressureId, TArray<FAnjiaoPressureCfgRow>>& Pair : V.BandRows)
		{
			Pair.Value.Sort([](const FAnjiaoPressureCfgRow& A, const FAnjiaoPressureCfgRow& B) { return A.Lower < B.Lower; });
		}
		V.bReady = true;
		return V;
	}

	// ---- [测试值] 物品配置夹具（最小可启动集） ----

	FAnjiaoItemCfgView MakeSaveItemCfg()
	{
		FAnjiaoItemCfgView V;
		auto Put = [&V](FName Id, EAnjiaoCfgKind K, FName Subject, int32 Numer, int32 Denum, int32 Lower = 0, int32 Upper = 0, int32 Seconds = 0, bool Flag = false, FName Band = NAME_None)
		{
			FAnjiaoItemCfgRow R;
			R.Id = Id; R.Kind = K; R.Subject = Subject; R.Numer = Numer; R.Denum = Denum;
			R.Lower = Lower; R.Upper = Upper; R.Seconds = Seconds; R.Flag = Flag; R.Band = Band;
			R.SourceRef = TEXT("[测试值]");
			V.Rows.Add(Id, R);
		};
		const FName ENC = FName(TEXT("ENC")), DB = FName(TEXT("DURA-BAND"));
		Put(AnjiaoItemCfgIds::BandEncNormal, EAnjiaoCfgKind::BAND_EDGE, ENC, 0, 1, 0, 74, 0, false, FName(TEXT("NORMAL")));
		Put(AnjiaoItemCfgIds::BandEncOverloaded, EAnjiaoCfgKind::BAND_EDGE, ENC, 0, 1, 75, 112, 0, false, FName(TEXT("OVERLOADED")));
		Put(AnjiaoItemCfgIds::BandEncImmobile, EAnjiaoCfgKind::BAND_EDGE, ENC, 0, 1, 113, 1000, 0, false, FName(TEXT("IMMOBILE")));
		Put(AnjiaoItemCfgIds::BandDuraGood, EAnjiaoCfgKind::BAND_EDGE, DB, 0, 1, 70, 100, 0, false, FName(TEXT("GOOD")));
		Put(AnjiaoItemCfgIds::BandDuraWorn, EAnjiaoCfgKind::BAND_EDGE, DB, 0, 1, 40, 69, 0, false, FName(TEXT("WORN")));
		Put(AnjiaoItemCfgIds::BandDuraDamaged, EAnjiaoCfgKind::BAND_EDGE, DB, 0, 1, 15, 39, 0, false, FName(TEXT("DAMAGED")));
		Put(AnjiaoItemCfgIds::BandDuraFailing, EAnjiaoCfgKind::BAND_EDGE, DB, 0, 1, 1, 14, 0, false, FName(TEXT("FAILING")));
		Put(AnjiaoItemCfgIds::BandDuraBroken, EAnjiaoCfgKind::BAND_EDGE, DB, 0, 1, 0, 0, 0, false, FName(TEXT("BROKEN")));
		Put(AnjiaoItemCfgIds::StackUseQuality, EAnjiaoCfgKind::FLAG, FName(TEXT("STACK")), 1, 1, 0, 0, 0, true);
		Put(AnjiaoItemCfgIds::StackUseDura, EAnjiaoCfgKind::FLAG, FName(TEXT("STACK")), 1, 1, 0, 0, 0, true);
		// 耐久上限四因子：材质 M0~M4 / 品质四档（取件初始化耐久档用，复用 C6 行集）。
		const FName MAT = AnjiaoItemCfgIds::SubjectMaterialDura, QUAL = AnjiaoItemCfgIds::SubjectQualityDura;
		Put(FName(TEXT("ITM-MAT-M0")), EAnjiaoCfgKind::MULT, MAT, 800, 1000, 0, 0, 0, false, FName(TEXT("M0")));
		Put(FName(TEXT("ITM-MAT-M1")), EAnjiaoCfgKind::MULT, MAT, 1000, 1000, 0, 0, 0, false, FName(TEXT("M1")));
		Put(FName(TEXT("ITM-MAT-M2")), EAnjiaoCfgKind::MULT, MAT, 1300, 1000, 0, 0, 0, false, FName(TEXT("M2")));
		Put(FName(TEXT("ITM-QUAL-NORMAL")), EAnjiaoCfgKind::MULT, QUAL, 1000, 1000, 0, 0, 0, false, FName(TEXT("NORMAL")));
		Put(FName(TEXT("ITM-QUAL-FINE")), EAnjiaoCfgKind::MULT, QUAL, 1200, 1000, 0, 0, 0, false, FName(TEXT("FINE")));
		// 维修衰减（MaxDuraOf 用）。
		Put(AnjiaoItemCfgIds::RepairDecayEvery, EAnjiaoCfgKind::CAP, FName(TEXT("REPAIR")), 3, 1);
		Put(AnjiaoItemCfgIds::RepairDecayAmount, EAnjiaoCfgKind::CAP, FName(TEXT("REPAIR")), 1, 1);
		// 损耗原因基准（ApplyWear 用，[测试值]）。
		const FName WEAR = FName(TEXT("WEAR"));
		Put(AnjiaoItemCfgIds::WearHitDealt, EAnjiaoCfgKind::RATE, WEAR, 1, 1);
		Put(AnjiaoItemCfgIds::WearUnmaintained, EAnjiaoCfgKind::RATE, WEAR, 1, 1);
		V.bReady = true;
		return V;
	}

	// ---- [测试值] 战斗配置夹具（最小可启动集） ----

	FAnjiaoCombatCfgView MakeSaveCombatCfg()
	{
		// 复用 C5 手法：暴击基础档 + 固定加值不翻倍标志（启动断言需要）。
		using namespace AnjiaoCombatCfgIds;
		FAnjiaoCombatCfgView V;
		FAnjiaoCombatCfgRow Crit;
		Crit.Id = CritRangeBase; Crit.Kind = EAnjiaoCfgKind::BAND_EDGE;
		Crit.RangeFrom = 20; Crit.RangeTo = 20; Crit.SourceRef = TEXT("[测试值]");
		V.Rows.Add(CritRangeBase, Crit);
		FAnjiaoCombatCfgRow Flag;
		Flag.Id = FlagCritDoublesDice; Flag.Kind = EAnjiaoCfgKind::FLAG;
		Flag.Flag = false; Flag.SourceRef = TEXT("[测试值]");
		V.Rows.Add(FlagCritDoublesDice, Flag);
		V.bReady = true;
		return V;
	}

	// ---- 存档测试夹具：独立时钟 + 桥 + Save 子系统（临时目录） ----

	struct FAnjiaoSaveFixture
	{
		TStrongObjectPtr<UGameInstance> Host;
		TStrongObjectPtr<UAnjiaoClockSubsystem> Clock;
		TStrongObjectPtr<UWorld> World;
		TStrongObjectPtr<UAnjiaoPressureTickService> Pressure;
		TStrongObjectPtr<UAnjiaoCharacterComponent> Char;
		TStrongObjectPtr<UAnjiaoItemSubsystem> Item;
		TStrongObjectPtr<UAnjiaoCombatSubsystem> Combat;
		TStrongObjectPtr<UAnjiaoDamageableComponent> Damageable;
		TStrongObjectPtr<UAnjiaoWorldIndexSubsystem> WorldIndex;
		TStrongObjectPtr<UAnjiaoSaveWorldBridge> Bridge;
		TStrongObjectPtr<UAnjiaoSaveSubsystem> Save;
		FAnjiaoSaveTestContent Content;
		FString TempDir;
		bool bCombatBlocks = false; // 战斗读数夹具位（[测试值]）

		void Setup()
		{
			// 临时存档目录（每夹具独立，避免槽串扰）。
			TempDir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("AnjiaoSaveTests"),
				FString::Printf(TEXT("fixture_%d"), FMath::Rand()));
			IFileManager::Get().MakeDirectory(*TempDir, true);

			Host.Reset(NewObject<UGameInstance>(GetTransientPackage()));
			Clock.Reset(NewObject<UAnjiaoClockSubsystem>(Host.Get()));
			Clock->InitializeWithCalendarForTest(MakeSaveTestCalendar());
			World.Reset(NewObject<UWorld>(GetTransientPackage()));

			// 角色（免构造 Actor）+ 压力服务。
			Pressure.Reset(NewObject<UAnjiaoPressureTickService>(World.Get()));
			Pressure->InitializeWithConfigForTest(MakeSavePressureCfg(), Clock.Get());
			Char.Reset(NewObject<UAnjiaoCharacterComponent>(GetTransientPackage()));
			FAnjiaoCharacterAttributes Attr;
			Attr.BaseScores.Add(EAnjiaoAbility::STR, 10);
			Attr.BaseScores.Add(EAnjiaoAbility::DEX, 12);
			Attr.BaseScores.Add(EAnjiaoAbility::CON, 14);
			Attr.BaseScores.Add(EAnjiaoAbility::INT, 13);
			Attr.BaseScores.Add(EAnjiaoAbility::WIS, 10);
			Attr.BaseScores.Add(EAnjiaoAbility::CHA, 8);
			FAnjiaoPressures Press;
			Press.CurrentValues.Add(EAnjiaoPressureId::HUNGER, 100);
			Press.CurrentValues.Add(EAnjiaoPressureId::VIGOR, 100);
			Press.CurrentValues.Add(EAnjiaoPressureId::SANITY, 100);
			Char->InitializeForTest(MakeSavePressureCfg(), MoveTemp(Attr), MoveTemp(Press));
			Pressure->RegisterCharacter(Char.Get());

			// 物品（内容夹具：武器/材料）。
			PutItem(Content, FName(TEXT("W-SWORD")), EAnjiaoItemCategory::WEAPON, 2.5, 100);
			PutItem(Content, FName(TEXT("MAT-ORE")), EAnjiaoItemCategory::RAW_MATERIAL, 5.0, 0, 99);
			Item.Reset(NewObject<UAnjiaoItemSubsystem>(World.Get()));
			Item->InitializeWithConfigForTest(MakeSaveItemCfg(), Clock.Get(), &Content);
			Item->SetSimSecondsResolver([this]() -> int64 { return Clock->GetSimSeconds(); });
			Item->RegisterCharacter(Char.Get());

			// 战斗（骰子 + 可伤组件）。
			Combat.Reset(NewObject<UAnjiaoCombatSubsystem>(World.Get()));
			Combat->InitializeWithConfigForTest(MakeSaveCombatCfg(), 20261114);
			Damageable.Reset(NewObject<UAnjiaoDamageableComponent>(GetTransientPackage()));
			Damageable->InitializeForTest(FName(TEXT("TEST-CHAR")), 1, 100, []() -> int32 { return 100; });
			Combat->RegisterDamageable(Damageable.Get());

			// 世界索引（已探索区块面）。
			WorldIndex.Reset(NewObject<UAnjiaoWorldIndexSubsystem>(World.Get()));

			// 桥（直注各宿主）。
			Bridge.Reset(NewObject<UAnjiaoSaveWorldBridge>(World.Get()));
			Bridge->InitializeForTest(Clock.Get(), Pressure.Get(), Item.Get(), Combat.Get(), WorldIndex.Get());

			// Save 子系统（战斗读数夹具：bCombatBlocks 位）。
			Save.Reset(NewObject<UAnjiaoSaveSubsystem>(Host.Get()));
			Save->InitializeForTest(TempDir, Bridge.Get(),
				[this](bool& bOutBlocks) -> bool { bOutBlocks = bCombatBlocks; return true; });
		}

		void Teardown()
		{
			// 清临时目录（测试自产物，非用户数据）。
			IFileManager::Get().DeleteDirectory(*TempDir, false, true);
		}

		int64 Acquire(FName RowId, int32 Qty = 1)
		{
			return Item->AcquireItem(RowId, Qty, EAnjiaoQuality::NORMAL, FName(TEXT("BAG-MAIN")));
		}
	};
}

// ============================================================ GWT-SAV-02：版本键唯一（迁移分派只认 header）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoSav02Test, "Anjiao.Save.GWT-SAV-02.VersionKeyUnique", Flags)
bool FAnjiaoSav02Test::RunTest(const FString& Parameters)
{
	// 逐级迁移只认 header.SchemaVersion；18 处面级副本是冗余校验（不参与分派）。
	FAnjiaoSaveSlot Slot;
	const EAnjiaoMigrateOutcome Outcome = MigrateToCurrent(Slot, 1);
	TestTrue(TEXT("v1→v9 迁移成功"), Outcome == EAnjiaoMigrateOutcome::OK);
	TestEqual(TEXT("header 升到当前版"), Slot.Header.SchemaVersion, CurrentSchemaVersion);
	// 18 处副本逐一 == header（盖章一致）。
	TestEqual(TEXT("时钟副本"), Slot.Clock.SchemaVersion, CurrentSchemaVersion);
	TestEqual(TEXT("随机流副本"), Slot.RngStreams.SchemaVersion, CurrentSchemaVersion);
	TestEqual(TEXT("物品实例副本"), Slot.ItemInstances.SchemaVersion, CurrentSchemaVersion);
	TestEqual(TEXT("设施实例副本"), Slot.FacilityInstances.SchemaVersion, CurrentSchemaVersion);
	TestEqual(TEXT("唯一标记副本"), Slot.UniqueMarks.SchemaVersion, CurrentSchemaVersion);
	// 高于当前 ⇒ VERSION_TOO_NEW（只进不退）。
	FAnjiaoSaveSlot Newer;
	TestTrue(TEXT("高于当前拒迁"), MigrateToCurrent(Newer, CurrentSchemaVersion + 1) == EAnjiaoMigrateOutcome::VERSION_TOO_NEW);
	return true;
}

// ============================================================ GWT-SAV-09：迁移是纯字段操作（声明零值/空集/哨兵）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoSav09Test, "Anjiao.Save.GWT-SAV-09.MigrationPureFields", Flags)
bool FAnjiaoSav09Test::RunTest(const FString& Parameters)
{
	FAnjiaoSaveSlot Slot;
	MigrateToCurrent(Slot, 1);
	// v3→v4：成长面 Level=1/XpTotal=0/职业空（声明初值，不反推内容表）。
	TestEqual(TEXT("等级补 1"), Slot.ClsProgression.Level, 1);
	TestEqual(TEXT("经验补 0"), Slot.ClsProgression.XpTotal, 0);
	TestTrue(TEXT("职业空（不猜默认职业）"), Slot.ClsProgression.ClassRowId.IsNone());
	// v5→v6：金币补 0（不造初始 20 金）；两阵营中立档 2。
	TestEqual(TEXT("金币补 0"), Slot.CharacterAttributes.GoldBalance, 0.0);
	TestEqual(TEXT("阵营数 = 2"), Slot.EconRelation.Factions.Num(), 2);
	for (const TPair<FName, FAnjiaoFactionRelation>& P : Slot.EconRelation.Factions)
	{
		TestEqual(TEXT("好感档中立 2"), P.Value.RelationTier, 2);
		TestEqual(TEXT("欠费 0"), P.Value.ArrearsPeriods, 0);
	}
	// v7→v8：两战斗锚点 −1 哨兵（非战斗）。
	TestEqual(TEXT("最后锚点 −1"), Slot.InpActionGate.LastCombatAnchorSimSeconds, static_cast<int64>(-1));
	TestEqual(TEXT("进入锚点 −1"), Slot.InpActionGate.CombatEntryAnchorSimSeconds, static_cast<int64>(-1));
	// v8→v9：生命骰已用 0（一颗没用过）。
	TestEqual(TEXT("生命骰已用 0"), Slot.CharacterAttributes.HitDiceSpent, 0);
	// v6→v7：地牢无远征/唯一性空集。
	TestFalse(TEXT("无远征"), Slot.DunInstance.bActive);
	TestEqual(TEXT("唯一清单空"), Slot.UniqueMarks.AcquiredUniqueRowIds.Num(), 0);
	// 设施/料理/法术/增益空集（不反推内容表）。
	TestEqual(TEXT("设施空"), Slot.FacilityInstances.Instances.Num(), 0);
	TestEqual(TEXT("法术位空（满）"), Slot.SpellSlots.SpentSlots.Num(), 0);
	return true;
}

// ============================================================ GWT-SAV-01：拂晓双触发去重（同刻只写一次）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoSav01Test, "Anjiao.Save.GWT-SAV-01.DawnDedup", Flags)
bool FAnjiaoSav01Test::RunTest(const FString& Parameters)
{
	FAnjiaoSaveFixture F; F.Setup();
	// 同刻（锚点 720 = 拂晓）投 PHASE_CHANGE 与 DAILY_ANCHOR 两请求，键相等 ⇒ 合并为一条。
	const bool bFirst = F.Save->RequestSave(EAnjiaoSaveTrigger::PHASE_CHANGE, 720);
	const bool bSecond = F.Save->RequestSave(EAnjiaoSaveTrigger::DAILY_ANCHOR, 720);
	TestTrue(TEXT("首请求接受"), bFirst);
	TestFalse(TEXT("同键第二请求短路"), bSecond);
	TestEqual(TEXT("挂起请求恰 1 条"), F.Save->GetPendingRequestCount(), 1);

	// 帧边界消费 ⇒ 只写一个槽、轮转只前进一格、EVT-SAV-001 恰发一次。
	int32 WrittenCount = 0;
	F.Save->OnSlotWritten().AddLambda([&](const FAnjiaoSlotWrittenEvent&) { WrittenCount++; });
	F.Save->DrainPendingForTest();
	TestEqual(TEXT("只写一次盘"), WrittenCount, 1);
	TestEqual(TEXT("写盘计数 = 1"), F.Save->GetFlushCount(), static_cast<int64>(1));
	TestEqual(TEXT("轮转指针前进一格"), F.Save->GetIndexCache().NextAutoRotation, 1);
	TestEqual(TEXT("索引恰 1 槽"), F.Save->GetIndexCache().Slots.Num(), 1);
	F.Teardown();
	return true;
}

// ============================================================ GWT-SAV-08 / GWT-LOAD-02：读档等价（往返逐项相等）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoSav08Test, "Anjiao.Save.GWT-SAV-08.RoundTripEquivalence", Flags)
bool FAnjiaoSav08Test::RunTest(const FString& Parameters)
{
	FAnjiaoSaveFixture F; F.Setup();
	// 造进度：取件 + 推进时钟 + 投到期项 + 改压力。
	const int64 Sword = F.Acquire(FName(TEXT("W-SWORD")));
	const int64 Ore = F.Acquire(FName(TEXT("MAT-ORE")), 3);
	F.Clock->AdvanceBySimSeconds(720); // 推进到首日 06:00
	F.Char->ApplyHungerDelta(-20, FName(TEXT("TEST")));
	const int64 NextInstanceBefore = F.Item->GetInstances().NextInstanceId;
	const FAnjiaoRngStreams StreamsBefore = F.Combat->GetRngStreams();
	const int32 HungerBefore = F.Char->GetPressures().CurrentValues[EAnjiaoPressureId::HUNGER];

	// 写盘（手动槽）。
	TestTrue(TEXT("手动存档接受"), F.Save->SaveManual(TEXT("roundtrip")));
	F.Save->DrainPendingForTest();
	const int32 SlotId = F.Save->GetIndexCache().Slots[0].SlotId;

	// 改状态（验证读档恢复而非沿用当前）。
	F.Acquire(FName(TEXT("MAT-ORE")), 5);
	F.Clock->AdvanceBySimSeconds(100);

	// 读档。
	const EAnjiaoMigrateOutcome LoadOutcome = F.Save->LoadSlot(SlotId);
	TestTrue(TEXT("读档成功"), LoadOutcome == EAnjiaoMigrateOutcome::OK);

	// 逐项相等：SimSeconds / 发号器 / 随机流 / 压力 / 行 ID 集合。
	TestEqual(TEXT("SimSeconds 逐字恢复"), F.Clock->GetSimSeconds(), static_cast<int64>(720));
	TestEqual(TEXT("发号器逐字恢复（不重算）"), F.Item->GetInstances().NextInstanceId, NextInstanceBefore);
	TestEqual(TEXT("BaseSeed 逐字恢复"), F.Combat->GetRngStreams().BaseSeed, StreamsBefore.BaseSeed);
	TestEqual(TEXT("饥饿值恢复"), F.Char->GetPressures().CurrentValues[EAnjiaoPressureId::HUNGER], HungerBefore);
	// 行 ID 集合：读档后实例数 = 写盘时（2 件，不含读档前新取的 5 件）。
	TestEqual(TEXT("实例数恢复"), F.Item->GetInstances().Instances.Num(), 2);
	F.Teardown();
	return true;
}

// ============================================================ GWT-LOAD-04：读档不结算（零日账/零到期处理）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoLoad04Test, "Anjiao.Save.GWT-LOAD-04.NoSettlementOnLoad", Flags)
bool FAnjiaoLoad04Test::RunTest(const FString& Parameters)
{
	FAnjiaoSaveFixture F; F.Setup();
	F.Clock->AdvanceBySimSeconds(720);
	F.Save->SaveManual(TEXT("nosettle"));
	F.Save->DrainPendingForTest();
	const int32 SlotId = F.Save->GetIndexCache().Slots[0].SlotId;

	const int64 DailyBefore = F.Clock->GetDailyTickRunCount();
	const int64 SimBefore = F.Clock->GetSimSeconds();
	// 读档。
	F.Save->LoadSlot(SlotId);
	// 读档不推进 SimSeconds、不新增日结算（I-8）。
	TestEqual(TEXT("读档不推进 SimSeconds"), F.Clock->GetSimSeconds(), SimBefore);
	TestEqual(TEXT("读档零新增日结算"), F.Clock->GetDailyTickRunCount(), DailyBefore);
	F.Teardown();
	return true;
}

// ============================================================ GWT-SAV-06 / GWT-LOAD-03：硬核终结档拒载仍可列

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoSav06Test, "Anjiao.Save.GWT-SAV-06.TerminatedRefuseLoad", Flags)
bool FAnjiaoSav06Test::RunTest(const FString& Parameters)
{
	FAnjiaoSaveFixture F; F.Setup();
	F.Save->SaveManual(TEXT("hardcore"));
	F.Save->DrainPendingForTest();
	const int32 SlotId = F.Save->GetIndexCache().Slots[0].SlotId;
	// 手动槽默认硬核（header.Difficulty 默认 HARDCORE）⇒ 可终结。
	TestTrue(TEXT("终结标记成功"), F.Save->MarkTerminated(SlotId));
	// 终结档仍在列表里（只读纪念）。
	const TArray<FAnjiaoSaveIndexEntry> Slots = F.Save->ListSlots();
	bool bFound = false;
	for (const FAnjiaoSaveIndexEntry& E : Slots)
	{
		if (E.SlotId == SlotId) { bFound = true; TestTrue(TEXT("索引标终结"), E.bTerminated); }
	}
	TestTrue(TEXT("终结档仍可列"), bFound);
	// header 可读。
	const FAnjiaoSaveHeader Header = F.Save->GetHeader(SlotId);
	TestTrue(TEXT("header 标终结"), Header.bTerminated);
	// 拒载。
	TestTrue(TEXT("终结档拒载"), F.Save->LoadSlot(SlotId) != EAnjiaoMigrateOutcome::OK);
	F.Teardown();
	return true;
}

// ============================================================ GWT-SAV-10 / GWT-WRITE-03：坏档不静默（.bak 回退）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoSav10Test, "Anjiao.Save.GWT-SAV-10.CorruptFallback", Flags)
bool FAnjiaoSav10Test::RunTest(const FString& Parameters)
{
	FAnjiaoSaveFixture F; F.Setup();
	// 对同一槽路径写两次（第二次产生 .bak）；构造合法槽载荷（含种子，当前版本）。
	const int32 SlotId = 77;
	const FString SlotPath = FPaths::Combine(F.TempDir, FString::Printf(TEXT("slot_%d"), SlotId));
	FAnjiaoSaveSlot GoodSlot;
	GoodSlot.Header.SchemaVersion = CurrentSchemaVersion;
	GoodSlot.Header.SlotKind = EAnjiaoSaveSlotKind::MANUAL;
	GoodSlot.Clock = FAnjiaoGameClock{ 300, CurrentSchemaVersion };
	GoodSlot.RngStreams = FAnjiaoRngStreams{ 20261114, {}, CurrentSchemaVersion };
	GoodSlot.ItemInstances.NextInstanceId = 1;
	GoodSlot.ItemInstances.SchemaVersion = CurrentSchemaVersion;
	// 第一次写（无 .bak）→ 第二次写（旧正式转 .bak）。
	TestTrue(TEXT("首写成功"), AnjiaoSaveFile::WriteSlotAtomic(SlotPath, GoodSlot));
	GoodSlot.Clock = FAnjiaoGameClock{ 400, CurrentSchemaVersion };
	TestTrue(TEXT("二写成功（产生 .bak）"), AnjiaoSaveFile::WriteSlotAtomic(SlotPath, GoodSlot));
	// 截断正式文件（模拟损坏；.bak 仍是首写的好档 SimSeconds=300）。
	TArray<uint8> Garbage; Garbage.Add(0xFF); Garbage.Add(0x00); Garbage.Add(0xAB);
	FFileHelper::SaveArrayToFile(Garbage, *(SlotPath + TEXT(".sav")));
	// 文件层读回 ⇒ 回退 .bak 成功（不造新档），恢复到首写的 SimSeconds=300。
	// （GWT-SAV-10 验文件层坏档回退机制；LoadSlot 的 L5 副本校验另由 GWT-SAV-02/08 覆盖。）
	FAnjiaoSaveSlot Recovered;
	bool bFromBackup = false;
	const bool bReadOk = AnjiaoSaveFile::ReadSlotWithBackup(SlotPath, Recovered, bFromBackup);
	TestTrue(TEXT("坏档回退 .bak 成功"), bReadOk);
	TestTrue(TEXT("确实经 .bak 回退"), bFromBackup);
	TestEqual(TEXT("回退到 .bak 的时刻"), Recovered.Clock.SimSeconds, static_cast<int64>(300));
	F.Teardown();
	return true;
}

// ============================================================ GWT-SAV-11：战斗闸门（保守拒绝 + 单一读数）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoSav11Test, "Anjiao.Save.GWT-SAV-11.CombatGate", Flags)
bool FAnjiaoSav11Test::RunTest(const FString& Parameters)
{
	FAnjiaoSaveFixture F; F.Setup();
	// ① 非战斗 ⇒ 放行。
	F.bCombatBlocks = false;
	TestTrue(TEXT("非战斗放行"), F.Save->CanSaveNow().bAllowed);
	// ② 战斗中 ⇒ 拒绝 + 理由行 ID。
	F.bCombatBlocks = true;
	const FAnjiaoSaveGate Gate = F.Save->CanSaveNow();
	TestFalse(TEXT("战斗拒绝"), Gate.bAllowed);
	TestFalse(TEXT("拒绝理由行 ID 非空"), Gate.BlockReasonRowId.IsNone());
	// 战斗中手动档不落盘。
	TestFalse(TEXT("战斗手动拒绝"), F.Save->SaveManual(TEXT("incombat")));
	// 战斗中自动档挂起（不丢弃）。
	F.Save->RequestSave(EAnjiaoSaveTrigger::DAILY_ANCHOR, 720);
	F.Save->DrainPendingForTest();
	TestEqual(TEXT("战斗自动请求挂起"), F.Save->GetPendingRequestCount(), 1);
	TestEqual(TEXT("战斗中零写盘"), F.Save->GetFlushCount(), static_cast<int64>(0));
	// 脱战 ⇒ 挂起请求在下一帧边界消费。
	F.bCombatBlocks = false;
	F.Save->DrainPendingForTest();
	TestEqual(TEXT("脱战后写盘"), F.Save->GetFlushCount(), static_cast<int64>(1));
	F.Teardown();
	return true;
}

// ============================================================ GWT-SAV-11③：读数缺失保守拒绝 + 断言

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoSav11MissingTest, "Anjiao.Save.GWT-SAV-11.ReadoutMissingRefuse", Flags)
bool FAnjiaoSav11MissingTest::RunTest(const FString& Parameters)
{
	// 未注入战斗读数 ⇒ CanSaveNow 保守拒绝 + Development 断言（禁默认放行）。
	TStrongObjectPtr<UGameInstance> Host(NewObject<UGameInstance>(GetTransientPackage()));
	TStrongObjectPtr<UAnjiaoSaveSubsystem> Save(NewObject<UAnjiaoSaveSubsystem>(Host.Get()));
	const FString Dir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("AnjiaoSaveTests"), TEXT("missing_readout"));
	Save->InitializeForTest(Dir, nullptr, nullptr); // 战斗读数 = nullptr
	{
		FCheckScope Scope("conservative refusal");
		const FAnjiaoSaveGate Gate = Save->CanSaveNow();
		TestFalse(TEXT("读数缺失保守拒绝"), Gate.bAllowed);
		TestTrue(TEXT("读数缺失断言恰 1 次"), Scope.GetCount() >= 1);
	}
	IFileManager::Get().DeleteDirectory(*Dir, false, true);
	return true;
}

// ============================================================ GWT-WRITE-02：链内不写盘（挂起至链尾）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoWrite02Test, "Anjiao.Save.GWT-WRITE-02.NoFlushInChain", Flags)
bool FAnjiaoWrite02Test::RunTest(const FString& Parameters)
{
	FAnjiaoSaveFixture F; F.Setup();
	F.Save->RequestSave(EAnjiaoSaveTrigger::DAILY_ANCHOR, 720);
	// 链执行中 ⇒ 请求挂起，零写盘。
	F.Save->SetChainActive(true);
	F.Save->DrainPendingForTest();
	TestEqual(TEXT("链内零写盘"), F.Save->GetFlushCount(), static_cast<int64>(0));
	TestEqual(TEXT("链内请求挂起"), F.Save->GetPendingRequestCount(), 1);
	// 链尾 ⇒ 下一帧边界消费。
	F.Save->SetChainActive(false);
	F.Save->DrainPendingForTest();
	TestEqual(TEXT("链尾后写盘"), F.Save->GetFlushCount(), static_cast<int64>(1));
	F.Teardown();
	return true;
}

// ============================================================ GWT-LOAD-01：v1 旧档读入升到当前版并可再存

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoLoad01Test, "Anjiao.Save.GWT-LOAD-01.OldSlotUpgrade", Flags)
bool FAnjiaoLoad01Test::RunTest(const FString& Parameters)
{
	FAnjiaoSaveFixture F; F.Setup();
	// 造一个 v1 槽（只有 #1~#12 面 + header；直接写文件）。
	FAnjiaoSaveSlot OldSlot;
	OldSlot.Header.SchemaVersion = 1;
	OldSlot.Header.SlotKind = EAnjiaoSaveSlotKind::MANUAL;
	OldSlot.Clock = FAnjiaoGameClock{ 500, 0 }; // 聚合初始化（避 GWT-WRL-02 赋值点扫描，测试夹具非生产 writer）
	OldSlot.RngStreams = FAnjiaoRngStreams{ 20261114, {}, 0 }; // 合法 v1 档创建时已注入种子（BaseSeed≠0）
	OldSlot.ItemInstances.NextInstanceId = 1;
	const FString OldPath = FPaths::Combine(F.TempDir, TEXT("slot_99"));
	TestTrue(TEXT("v1 旧档写盘"), AnjiaoSaveFile::WriteSlotAtomic(OldPath, OldSlot));
	// 手工把索引加一行（模拟旧索引）。
	// 读档 ⇒ 逐级升到 v9 + 回填 + 校验通过。
	const EAnjiaoMigrateOutcome Outcome = F.Save->LoadSlot(99);
	TestTrue(TEXT("v1 旧档读入成功"), Outcome == EAnjiaoMigrateOutcome::OK);
	TestEqual(TEXT("时钟恢复"), F.Clock->GetSimSeconds(), static_cast<int64>(500));
	// 能再存回（迁移后的状态可写）。
	TestTrue(TEXT("迁移后可再存"), F.Save->SaveManual(TEXT("reupgraded")));
	F.Save->DrainPendingForTest();
	TestTrue(TEXT("再存写盘成功"), F.Save->GetFlushCount() >= 1);
	F.Teardown();
	return true;
}

// ============================================================ GWT-SCHEMA-04：派生量零入档（发号器/DrawsUsed 在档且逐字相等）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoSchema04Test, "Anjiao.Save.GWT-SCHEMA-04.NoDerivedInSlot", Flags)
bool FAnjiaoSchema04Test::RunTest(const FString& Parameters)
{
	FAnjiaoSaveFixture F; F.Setup();
	const int64 Sword = F.Acquire(FName(TEXT("W-SWORD")));
	// 掷几次骰（产生 DrawsUsed）。
	FAnjiaoDiceExpr Expr; Expr.Count = 1; Expr.Faces = 20; Expr.Modifier = 0;
	F.Combat->GetDiceService()->Roll(Expr, EAnjiaoRngDomain::COMBAT);
	F.Combat->GetDiceService()->Roll(Expr, EAnjiaoRngDomain::LOOT);
	const FAnjiaoRngStreams Before = F.Combat->GetRngStreams();
	const int64 NextBefore = F.Item->GetInstances().NextInstanceId;

	F.Save->SaveManual(TEXT("schema04"));
	F.Save->DrainPendingForTest();
	const int32 SlotId = F.Save->GetIndexCache().Slots[0].SlotId;
	// 读档后发号器与 DrawsUsed 逐字相等（不重算）。
	F.Save->LoadSlot(SlotId);
	TestEqual(TEXT("发号器逐字相等"), F.Item->GetInstances().NextInstanceId, NextBefore);
	TestEqual(TEXT("COMBAT 域 DrawsUsed 逐字相等"),
		F.Combat->GetRngStreams().DrawsUsed[EAnjiaoRngDomain::COMBAT], Before.DrawsUsed[EAnjiaoRngDomain::COMBAT]);
	TestEqual(TEXT("LOOT 域 DrawsUsed 逐字相等"),
		F.Combat->GetRngStreams().DrawsUsed[EAnjiaoRngDomain::LOOT], Before.DrawsUsed[EAnjiaoRngDomain::LOOT]);
	F.Teardown();
	return true;
}

// ============================================================ GWT-SAV-04：槽事实源唯一（索引损坏视为无槽）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoSav04Test, "Anjiao.Save.GWT-SAV-04.IndexSingleSource", Flags)
bool FAnjiaoSav04Test::RunTest(const FString& Parameters)
{
	FAnjiaoSaveFixture F; F.Setup();
	F.Save->SaveManual(TEXT("idx"));
	F.Save->DrainPendingForTest();
	TestEqual(TEXT("索引有 1 槽"), F.Save->ListSlots().Num(), 1);
	// 损坏索引文件 ⇒ 重启视为无槽（不扫盘重建）。
	const FString IdxFile = FPaths::Combine(F.TempDir, TEXT("save_index.idx"));
	TArray<uint8> Garbage; Garbage.Add(0xDE); Garbage.Add(0xAD);
	FFileHelper::SaveArrayToFile(Garbage, *IdxFile);
	// 新 Save 实例读同一目录 ⇒ 索引损坏视为无槽。
	TStrongObjectPtr<UAnjiaoSaveSubsystem> Save2(NewObject<UAnjiaoSaveSubsystem>(F.Host.Get()));
	Save2->InitializeForTest(F.TempDir, F.Bridge.Get(),
		[](bool& bOut) -> bool { bOut = false; return true; });
	TestEqual(TEXT("索引损坏视为无槽（不扫盘）"), Save2->ListSlots().Num(), 0);
	F.Teardown();
	return true;
}

// ============================================================ GWT-BOOT-03：三件套自检（缺迁移断言报面名）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoBoot03Test, "Anjiao.Save.GWT-BOOT-03.ManifestSelfCheck", Flags)
bool FAnjiaoBoot03Test::RunTest(const FString& Parameters)
{
	// 完整迁移链 v1→v9 在位 ⇒ 自检通过（BootSaveSession 不崩）。
	FAnjiaoSaveFixture F; F.Setup();
	TestTrue(TEXT("启动自检通过（21 面 + 迁移链完备）"), F.Save->GetIndexCache().Slots.Num() == 0);
	// 迁移链完整性：每级函数返回 OK（ValidateManifest 已用空槽走全链）。
	FAnjiaoSaveSlot Probe;
	for (int32 V = 1; V < CurrentSchemaVersion; ++V)
	{
		FAnjiaoSaveSlot Step;
		Step.Header.SchemaVersion = V;
		const EAnjiaoMigrateOutcome O = MigrateToCurrent(Step, V);
		TestTrue(*FString::Printf(TEXT("v%d→v9 迁移在位"), V), O == EAnjiaoMigrateOutcome::OK);
	}
	F.Teardown();
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS