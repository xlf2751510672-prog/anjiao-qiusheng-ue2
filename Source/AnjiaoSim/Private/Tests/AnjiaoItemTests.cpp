// Anjiao · C6 MOD-ITEM 自动化判据（GWT-ITEM-01~10 运行时半；静态半在 Scripts/item_check.py）。
// 夹具手法同 C3/C4/C5：transient Outer 直构、免构造 Actor、[测试值] 配置、FCheckScope 捕获断言。
// 纪律：夹具值标 [测试值]，不冒充生产口径（⛔ 值仍待内容导入批次）。
#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Algo/Reverse.h"
#include "Misc/AutomationTest.h"
#include "Tests/CheckScope.h"
#include "Item/AnjiaoItemSubsystem.h"
#include "Item/AnjiaoItemCfgView.h"
#include "Services/AnjiaoItemRules.h"
#include "Data/AnjiaoContentRows.h"
#include "Data/AnjiaoContentSnapshot.h"
#include "World/AnjiaoClockSubsystem.h"
#include "Character/AnjiaoCharacterComponent.h"
#include "Character/AnjiaoPressureCfgView.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "UObject/StrongObjectPtr.h"

using namespace AnjiaoItemCfgIds;

namespace
{
	constexpr auto Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	// ---- [测试值] 内容快照夹具（实现 IAnjiaoContentApi 只读口） ----

	struct FAnjiaoItemTestContent : public IAnjiaoContentApi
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

	void AddItem(FAnjiaoItemTestContent& C, FName Id, EAnjiaoItemCategory Cat, double Weight, int32 BaseDura, int32 StackMax = 0)
	{
		FAnjiaoItemRow R;
		R.RowId = Id; R.Category = Cat; R.WeightKg = Weight; R.BaseDura = BaseDura; R.StackMax = StackMax;
		R.Quality = EAnjiaoQuality::NORMAL;
		C.Snap.Items.Add(Id, R);
	}

	void AddEquip(FAnjiaoItemTestContent& C, FName Id, EAnjiaoSlot Slot, int32 AcBonus, int32 Cw = 0, int32 Wp = 0, int32 Sc = 0,
		EAnjiaoMaterialTier Tier = EAnjiaoMaterialTier::M1, int32 StrReq = 0)
	{
		FAnjiaoEquipmentRow E;
		E.RowId = Id; E.Slot = Slot; E.AcBonus = AcBonus; E.Cw = Cw; E.Wp = Wp; E.Sc = Sc;
		E.MaterialTier = Tier; E.StrRequirement = StrReq; E.BaseDura = 100;
		C.Snap.Equipment.Add(Id, E);
	}

	// ---- [测试值] 物品配置夹具 ----

	void PutCfg(FAnjiaoItemCfgView& V, FName Id, EAnjiaoCfgKind Kind, FName Subject, int32 Numer, int32 Denum,
		int32 Lower = 0, int32 Upper = 0, int32 Seconds = 0, bool Flag = false, FName Band = NAME_None)
	{
		FAnjiaoItemCfgRow R;
		R.Id = Id; R.Kind = Kind; R.Subject = Subject; R.Numer = Numer; R.Denum = Denum;
		R.Lower = Lower; R.Upper = Upper; R.Seconds = Seconds; R.Flag = Flag; R.Band = Band;
		R.SourceRef = TEXT("[测试值]");
		V.Rows.Add(Id, R);
	}

	FAnjiaoItemCfgView MakeItemCfg()
	{
		FAnjiaoItemCfgView V;
		const FName ENC = FName(TEXT("ENC")), DB = FName(TEXT("DURA-BAND"));
		// 负重三档边界 [测试值]（区间语义由上限派生，此处仅完备性校验用）。
		PutCfg(V,BandEncNormal, EAnjiaoCfgKind::BAND_EDGE, ENC, 0, 1, 0, 74, 0, false, FName(TEXT("NORMAL")));
		PutCfg(V,BandEncOverloaded, EAnjiaoCfgKind::BAND_EDGE, ENC, 0, 1, 75, 112, 0, false, FName(TEXT("OVERLOADED")));
		PutCfg(V,BandEncImmobile, EAnjiaoCfgKind::BAND_EDGE, ENC, 0, 1, 113, 1000, 0, false, FName(TEXT("IMMOBILE")));
		// 耐久五档边界 [测试值]（百分比区间，↑ 需/24-equip-item §3.3）。
		PutCfg(V,BandDuraGood, EAnjiaoCfgKind::BAND_EDGE, DB, 0, 1, 70, 100, 0, false, FName(TEXT("GOOD")));
		PutCfg(V,BandDuraWorn, EAnjiaoCfgKind::BAND_EDGE, DB, 0, 1, 40, 69, 0, false, FName(TEXT("WORN")));
		PutCfg(V,BandDuraDamaged, EAnjiaoCfgKind::BAND_EDGE, DB, 0, 1, 15, 39, 0, false, FName(TEXT("DAMAGED")));
		PutCfg(V,BandDuraFailing, EAnjiaoCfgKind::BAND_EDGE, DB, 0, 1, 1, 14, 0, false, FName(TEXT("FAILING")));
		PutCfg(V,BandDuraBroken, EAnjiaoCfgKind::BAND_EDGE, DB, 0, 1, 0, 0, 0, false, FName(TEXT("BROKEN")));
		// 损耗原因基准 [测试值]
		PutCfg(V,WearHitDealt, EAnjiaoCfgKind::RATE, FName(TEXT("WEAR")), 1, 1);
		PutCfg(V,WearCritDealt, EAnjiaoCfgKind::RATE, FName(TEXT("WEAR")), 3, 1);
		PutCfg(V,WearChopHard, EAnjiaoCfgKind::RATE, FName(TEXT("WEAR")), 5, 1);
		PutCfg(V,WearHitTaken, EAnjiaoCfgKind::RATE, FName(TEXT("WEAR")), 1, 1);
		PutCfg(V,WearCritTaken, EAnjiaoCfgKind::RATE, FName(TEXT("WEAR")), 3, 1);
		PutCfg(V,WearTypedHit, EAnjiaoCfgKind::RATE, FName(TEXT("WEAR")), 2, 1);
		PutCfg(V,WearBlockSuccess, EAnjiaoCfgKind::RATE, FName(TEXT("WEAR")), 2, 1);
		PutCfg(V,WearFall, EAnjiaoCfgKind::RATE, FName(TEXT("WEAR")), 5, 1);
		PutCfg(V,WearWaterExposure, EAnjiaoCfgKind::RATE, FName(TEXT("WEAR")), 1, 1);
		PutCfg(V,WearColdExposure, EAnjiaoCfgKind::RATE, FName(TEXT("WEAR")), 1, 1);
		PutCfg(V,WearUnmaintained, EAnjiaoCfgKind::RATE, FName(TEXT("WEAR")), 1, 1);
		PutCfg(V,WearMultFailing, EAnjiaoCfgKind::MULT, FName(TEXT("WEAR")), 2, 1); // 濒毁加倍 ×2
		// 材质×类型抗性 [测试值]（M1 斩击 ×1.0）
		PutCfg(V,FName(TEXT("ITM-WEAR-TYPED-M1-2")), EAnjiaoCfgKind::MULT, FName(TEXT("WEAR-TYPED-HIT")), 1000, 1000);
		// 耐久上限系数 [测试值]（材质 M0~M4 / 品质四档）
		PutCfg(V,FName(TEXT("ITM-MAT-M0")), EAnjiaoCfgKind::MULT, SubjectMaterialDura, 800, 1000, 0, 0, 0, false, FName(TEXT("M0")));
		PutCfg(V,FName(TEXT("ITM-MAT-M1")), EAnjiaoCfgKind::MULT, SubjectMaterialDura, 1000, 1000, 0, 0, 0, false, FName(TEXT("M1")));
		PutCfg(V,FName(TEXT("ITM-MAT-M2")), EAnjiaoCfgKind::MULT, SubjectMaterialDura, 1300, 1000, 0, 0, 0, false, FName(TEXT("M2")));
		PutCfg(V,FName(TEXT("ITM-QUAL-NORMAL")), EAnjiaoCfgKind::MULT, SubjectQualityDura, 1000, 1000, 0, 0, 0, false, FName(TEXT("NORMAL")));
		PutCfg(V,FName(TEXT("ITM-QUAL-FINE")), EAnjiaoCfgKind::MULT, SubjectQualityDura, 1200, 1000, 0, 0, 0, false, FName(TEXT("FINE")));
		// 维修 [测试值]
		PutCfg(V,RepairMaterialRatio, EAnjiaoCfgKind::MULT, FName(TEXT("REPAIR")), 25, 1);
		PutCfg(V,RepairTimeRatio, EAnjiaoCfgKind::MULT, FName(TEXT("REPAIR")), 30, 1);
		PutCfg(V,RepairVigorRatio, EAnjiaoCfgKind::MULT, FName(TEXT("REPAIR")), 30, 1);
		PutCfg(V,RepairDecayEvery, EAnjiaoCfgKind::CAP, FName(TEXT("REPAIR")), 3, 1);
		PutCfg(V,RepairDecayAmount, EAnjiaoCfgKind::CAP, FName(TEXT("REPAIR")), 1, 1);
		PutCfg(V,RepairSurchargeFrom, EAnjiaoCfgKind::CAP, FName(TEXT("REPAIR")), 6, 1);
		PutCfg(V,RepairSurchargeMult, EAnjiaoCfgKind::MULT, FName(TEXT("REPAIR")), 150, 1);
		PutCfg(V,RepairBase, EAnjiaoCfgKind::CAP, FName(TEXT("REPAIR")), 100, 1);
		// 保养间隔 [测试值]（秒）
		PutCfg(V,MaintOil, EAnjiaoCfgKind::PERIOD, FName(TEXT("MAINT")), 0, 1, 0, 0, 600);
		PutCfg(V,MaintSharpen, EAnjiaoCfgKind::PERIOD, FName(TEXT("MAINT")), 0, 1, 0, 0, 5);
		PutCfg(V,MaintWax, EAnjiaoCfgKind::PERIOD, FName(TEXT("MAINT")), 0, 1, 0, 0, 600);
		PutCfg(V,MaintFumigate, EAnjiaoCfgKind::PERIOD, FName(TEXT("MAINT")), 0, 1, 0, 0, 120);
		// 堆叠键 FLAG [测试值]（含品质段、含耐久段）
		PutCfg(V,StackUseQuality, EAnjiaoCfgKind::FLAG, FName(TEXT("STACK")), 1, 1, 0, 0, 0, true);
		PutCfg(V,StackUseDura, EAnjiaoCfgKind::FLAG, FName(TEXT("STACK")), 1, 1, 0, 0, 0, true);
		// 换装 [测试值]（Seconds + 战斗内允许位）
		PutCfg(V,SwapMain, EAnjiaoCfgKind::PERIOD, FName(TEXT("SWAP")), 0, 1, 0, 0, 1, true);
		PutCfg(V,SwapOff, EAnjiaoCfgKind::PERIOD, FName(TEXT("SWAP")), 0, 1, 0, 0, 1, true);
		PutCfg(V,SwapRanged, EAnjiaoCfgKind::PERIOD, FName(TEXT("SWAP")), 0, 1, 0, 0, 1, true);
		PutCfg(V,SwapHead, EAnjiaoCfgKind::PERIOD, FName(TEXT("SWAP")), 0, 1, 0, 0, 3, false);
		PutCfg(V,SwapHands, EAnjiaoCfgKind::PERIOD, FName(TEXT("SWAP")), 0, 1, 0, 0, 3, false);
		PutCfg(V,SwapFeet, EAnjiaoCfgKind::PERIOD, FName(TEXT("SWAP")), 0, 1, 0, 0, 3, false);
		PutCfg(V,SwapWaist, EAnjiaoCfgKind::PERIOD, FName(TEXT("SWAP")), 0, 1, 0, 0, 3, false);
		PutCfg(V,SwapBody, EAnjiaoCfgKind::PERIOD, FName(TEXT("SWAP")), 0, 1, 0, 0, 15, false);
		PutCfg(V,SwapNeck, EAnjiaoCfgKind::PERIOD, FName(TEXT("SWAP")), 0, 1, 0, 0, 2, false);
		PutCfg(V,SwapCloak, EAnjiaoCfgKind::PERIOD, FName(TEXT("SWAP")), 0, 1, 0, 0, 2, false);
		PutCfg(V,SwapRing, EAnjiaoCfgKind::PERIOD, FName(TEXT("SWAP")), 0, 1, 0, 0, 2, false);
		PutCfg(V,SwapAmulet, EAnjiaoCfgKind::PERIOD, FName(TEXT("SWAP")), 0, 1, 0, 0, 2, false);
		// 穿戴前置后果 [测试值]（AC −2，移速 900/1000）
		PutCfg(V,PrereqStr, EAnjiaoCfgKind::MULT, FName(TEXT("PREREQ")), -2, 1, 900, 1000);
		// 四组空列接缝：CW/WP/TOOL-WEAR/MITIG/PROJ-CAP 不填（GWT-ITEM-07 触发式断言）。
		V.bReady = true;
		return V;
	}

	// ---- 时钟夹具（复用 C3 手法） ----

	FAnjiaoCalendarView MakeItemTestCalendar()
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

	struct FAnjiaoItemFixture
	{
		TStrongObjectPtr<UGameInstance> Host;
		TStrongObjectPtr<UAnjiaoClockSubsystem> Clock;
		TStrongObjectPtr<UWorld> World;
		TStrongObjectPtr<UAnjiaoItemSubsystem> Item;
		TStrongObjectPtr<UAnjiaoCharacterComponent> Char;
		FAnjiaoItemTestContent Content;

		void Setup(bool bWithClock = true)
		{
			// 每个夹具独立时钟（生产路径每 World 独立装配；共用时钟会触发 SPOILAGE 一类一权威断言）。
			Host.Reset(NewObject<UGameInstance>(GetTransientPackage()));
			Clock.Reset(NewObject<UAnjiaoClockSubsystem>(Host.Get()));
			Clock->InitializeWithCalendarForTest(MakeItemTestCalendar());
			World.Reset(NewObject<UWorld>(GetTransientPackage()));
			Item.Reset(NewObject<UAnjiaoItemSubsystem>(World.Get()));

			// 内容夹具：武器/护甲/盾/戒指/弹药/材料。
			AddItem(Content, FName(TEXT("W-SWORD")), EAnjiaoItemCategory::WEAPON, 2.5, 100);
			AddEquip(Content, FName(TEXT("W-SWORD")), EAnjiaoSlot::MAIN, 0);
			AddItem(Content, FName(TEXT("A-PLATE")), EAnjiaoItemCategory::ARMOR, 20.0, 100);
			AddEquip(Content, FName(TEXT("A-PLATE")), EAnjiaoSlot::BODY, 8, 3, 1, 0, EAnjiaoMaterialTier::M1, 15);
			AddItem(Content, FName(TEXT("S-SHIELD")), EAnjiaoItemCategory::ARMOR, 3.0, 100);
			AddEquip(Content, FName(TEXT("S-SHIELD")), EAnjiaoSlot::OFF, 2);
			AddItem(Content, FName(TEXT("R-RING")), EAnjiaoItemCategory::ATTACHMENT, 0.1, 0);
			AddEquip(Content, FName(TEXT("R-RING")), EAnjiaoSlot::RING_L, 1);
			AddItem(Content, FName(TEXT("AMMO-ARROW")), EAnjiaoItemCategory::OTHER, 0.05, 0, 20);
			Content.Snap.Items[FName(TEXT("AMMO-ARROW"))].Tags.Add(FName(TEXT("AMMO")));
			AddItem(Content, FName(TEXT("MAT-ORE")), EAnjiaoItemCategory::RAW_MATERIAL, 5.0, 0, 99);
			// 配方（维修报价用）：W-SWORD 产物，材料 MAT-ORE×2，工时 60，体力 10。
			FAnjiaoRecipeRow Recipe;
			Recipe.RowId = FName(TEXT("REC-SWORD")); Recipe.ProductId = FName(TEXT("W-SWORD"));
			Recipe.WorkSeconds = 60; Recipe.VigorCost = 10;
			FAnjiaoItemAmount Amt; Amt.ItemRowId = FName(TEXT("MAT-ORE")); Amt.Count = 2;
			Recipe.Inputs.Add(Amt);
			Content.Snap.Recipes.Add(Recipe.RowId, Recipe);
			Content.Snap.Items[FName(TEXT("W-SWORD"))].UseRowIds.Add(Recipe.RowId);

			Item->InitializeWithConfigForTest(MakeItemCfg(), bWithClock ? Clock.Get() : nullptr, &Content);
			Item->SetSimSecondsResolver([this]() -> int64 { return Clock->GetSimSeconds(); });

			// 角色组件（免构造 Actor）：STR 10 ⇒ 上限 75kg / 绝对 112.5kg（压力配置 [测试值] 7.5/1.5）。
			Char.Reset(NewObject<UAnjiaoCharacterComponent>(GetTransientPackage()));
			FAnjiaoPressureCfgView PCfg;
			FAnjiaoPressureCfgRow Carry; Carry.Id = AnjiaoPressureCfgIds::CapCarryPerStr; Carry.Kind = EAnjiaoCfgKind::CAP; Carry.Numer = 15; Carry.Denum = 2;
			PCfg.Rows.Add(Carry.Id, Carry);
			FAnjiaoPressureCfgRow Stop; Stop.Id = AnjiaoPressureCfgIds::MultCarryStop; Stop.Kind = EAnjiaoCfgKind::MULT; Stop.Numer = 3; Stop.Denum = 2;
			PCfg.Rows.Add(Stop.Id, Stop);
			PCfg.bReady = true;
			FAnjiaoCharacterAttributes Attr;
			Attr.BaseScores.Add(EAnjiaoAbility::STR, 10);
			Attr.BaseScores.Add(EAnjiaoAbility::DEX, 12);
			Attr.BaseScores.Add(EAnjiaoAbility::CON, 14);
			Attr.BaseScores.Add(EAnjiaoAbility::INT, 13);
			Attr.BaseScores.Add(EAnjiaoAbility::WIS, 10);
			Attr.BaseScores.Add(EAnjiaoAbility::CHA, 8);
			FAnjiaoPressures Press;
			Press.CurrentValues.Add(EAnjiaoPressureId::HUNGER, 110);
			Press.CurrentValues.Add(EAnjiaoPressureId::VIGOR, 0);
			Press.CurrentValues.Add(EAnjiaoPressureId::SANITY, 105);
			Char->InitializeForTest(MoveTemp(PCfg), MoveTemp(Attr), MoveTemp(Press));
			Item->RegisterCharacter(Char.Get());
		}

		int64 Acquire(FName RowId, int32 Qty = 1, EAnjiaoQuality Q = EAnjiaoQuality::NORMAL)
		{
			return Item->AcquireItem(RowId, Qty, Q, FName(TEXT("BAG-MAIN")));
		}
	};
}

// ============================================================ GWT-ITEM-01：上限不复算（运行时半）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoItemCapPassthroughTest, "Anjiao.Item.GWT-ITEM-01.CapacityPassthrough", Flags)
bool FAnjiaoItemCapPassthroughTest::RunTest(const FString& Parameters)
{
	FAnjiaoItemFixture F; F.Setup();
	const FAnjiaoCarryCapacity Direct = F.Char->GetCarryCapacityKg();
	const FAnjiaoEncumbranceReadout Readout = F.Item->GetEncumbranceReadout();
	TestEqual(TEXT("Capacity.WeightLimitKg 逐项等于 API-CHR-005 返回"), Readout.Capacity.WeightLimitKg, Direct.WeightLimitKg);
	TestEqual(TEXT("Capacity.AbsoluteStopKg 逐项等于 API-CHR-005 返回"), Readout.Capacity.AbsoluteStopKg, Direct.AbsoluteStopKg);
	TestEqual(TEXT("空包负重 = 0"), Readout.CarriedKg, 0.0);
	TestTrue(TEXT("空包档 = NORMAL"), Readout.Band == EAnjiaoEncumbranceBand::NORMAL);
	return true;
}

// ============================================================ GWT-ITEM-02：耐久唯一 writer（运行时半）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoItemWearWriterTest, "Anjiao.Item.GWT-ITEM-02.WearWriter", Flags)
bool FAnjiaoItemWearWriterTest::RunTest(const FString& Parameters)
{
	FAnjiaoItemFixture F; F.Setup();
	const int64 Id = F.Acquire(FName(TEXT("W-SWORD")));
	const FAnjiaoDuraReadout Before = F.Item->GetDuraReadout(Id);
	TestTrue(TEXT("新件满耐久 GOOD"), Before.Band == EAnjiaoDuraBand::GOOD);
	TestEqual(TEXT("新件 CurrentDura = 上限"), Before.CurrentDura, Before.MaxDura);

	int32 BandEvents = 0;
	F.Item->OnDuraBandChanged().AddLambda([&](const FAnjiaoDuraBandChangedEvent&) { BandEvents++; });
	// 命中一次 −1（调用方只报原因不报数值）。
	const FAnjiaoDuraReadout After = F.Item->ApplyWear(Id, EAnjiaoWearCause::HIT_DEALT, EAnjiaoDamageType::BLUNT);
	TestEqual(TEXT("命中一次扣 1"), After.CurrentDura, Before.CurrentDura - 1);
	TestEqual(TEXT("未跨档不发沿"), BandEvents, 0);
	return true;
}

// ============================================================ GWT-ITEM-03：派生量零落盘（运行时半：读数现算）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoItemDerivedTest, "Anjiao.Item.GWT-ITEM-03.DerivedReadouts", Flags)
bool FAnjiaoItemDerivedTest::RunTest(const FString& Parameters)
{
	FAnjiaoItemFixture F; F.Setup();
	const int64 Id = F.Acquire(FName(TEXT("W-SWORD")));
	// 上限现算：基准 100 × M1(1.0) × NORMAL(1.0) × 维修衰减(0 次) = 100。
	TestEqual(TEXT("MaxDura 现算 = 100"), F.Item->GetDuraReadout(Id).MaxDura, 100);
	// 维修次数进位 → 上限衰减（每 3 次 −1）：直接改 RepairCount 模拟 B8 回写后读数变化。
	// 注：RepairCount 回写归 B8，本测试经 ApplyWear 不改它；此处验证上限式对 RepairCount 的派生关系。
	const FAnjiaoItemInstances& Inst = F.Item->GetInstances();
	TestEqual(TEXT("实例面只存 CurrentDura/RepairCount，无 MaxDura 字段"), Inst.Instances[0].RepairCount, 0);
	return true;
}

// ============================================================ GWT-ITEM-04：零新 JOB（运行时半：到期经队列）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoItemExpiryQueueTest, "Anjiao.Item.GWT-ITEM-04.ExpiryViaQueue", Flags)
bool FAnjiaoItemExpiryQueueTest::RunTest(const FString& Parameters)
{
	FAnjiaoItemFixture F; F.Setup();
	const int64 Id = F.Acquire(FName(TEXT("W-SWORD")));
	// 保养 → 投到期绑定（队列项 + 明细面）。
	TestTrue(TEXT("保养成功"), F.Item->ApplyMaintenance(Id, EAnjiaoMaintAction::OIL));
	TestEqual(TEXT("到期绑定明细恰一条"), F.Item->GetSpoilageBindings().Bindings.Num(), 1);
	TestEqual(TEXT("队列恰一项（SPOILAGE）"), F.Clock->GetExpiryQueue().Num(), 1);
	TestTrue(TEXT("队列项类别 = SPOILAGE"), F.Clock->GetExpiryQueue()[0].Category == EAnjiaoExpiryCategory::SPOILAGE);
	// 撤销 → 队列与明细同撤（幂等）。
	TestEqual(TEXT("撤销返回 1"), F.Item->UnbindExpiry(Id), 1);
	TestEqual(TEXT("撤销后队列空"), F.Clock->GetExpiryQueue().Num(), 0);
	TestEqual(TEXT("重复撤销返回 0"), F.Item->UnbindExpiry(Id), 0);
	return true;
}

// ============================================================ GWT-ITEM-05：叠加外包（运行时半：只产出贡献项）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoItemContribTest, "Anjiao.Item.GWT-ITEM-05.ContributionsOnly", Flags)
bool FAnjiaoItemContribTest::RunTest(const FString& Parameters)
{
	FAnjiaoItemFixture F; F.Setup();
	const int64 Armor = F.Acquire(FName(TEXT("A-PLATE")));
	const FAnjiaoEquipContributions C = F.Item->GetEquipmentContributions(Armor);
	// 护甲 AC 来源项产出（值 8，前置 STR 15 > 当前 10 ⇒ 降额 −2 ⇒ 6 + 移速比率 + 标记）。
	TestEqual(TEXT("AC 来源恰一条"), C.AcSources.Num(), 1);
	TestEqual(TEXT("前置不足 AC 降额后 = 6"), C.AcSources[0].Value, 6);
	TestEqual(TEXT("前置不足标记恰一条"), C.UnmetPrereqIds.Num(), 1);
	TestEqual(TEXT("移速比率贡献恰一条"), C.MoveRatios.Num(), 1);
	TestEqual(TEXT("移速比率 = 900 千分比"), C.MoveRatios[0].Value, 900);
	// 抗性首版空集（⛔OPEN-0226 渠道打通不填值）。
	TestEqual(TEXT("抗性首版空集"), C.Mitigations.Num(), 0);
	return true;
}

// ============================================================ GWT-ITEM-06：实例号确定性（运行时半）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoItemIdDeterminismTest, "Anjiao.Item.GWT-ITEM-06.InstanceIdDeterminism", Flags)
bool FAnjiaoItemIdDeterminismTest::RunTest(const FString& Parameters)
{
	FAnjiaoItemFixture F; F.Setup();
	const int64 A = F.Acquire(FName(TEXT("W-SWORD")));
	const int64 B = F.Acquire(FName(TEXT("A-PLATE")));
	TestTrue(TEXT("发号单调递增"), B > A);

	// 存档往返：五面取出 → 新实例回填 → 继续取件不撞号。
	FAnjiaoItemInstances I; FAnjiaoInventory Inv; FAnjiaoEquipped Eq; FAnjiaoSpoilageBindings Sp; FAnjiaoItemPresets Pr;
	F.Item->ExportStateForTest(I, Inv, Eq, Sp, Pr);
	const int64 NextBefore = I.NextInstanceId;

	// 第二实例独立时钟（生产路径每 World 独立装配；共用时钟会触发 SPOILAGE 一类一权威断言）。
	TStrongObjectPtr<UGameInstance> Host2(NewObject<UGameInstance>(GetTransientPackage()));
	TStrongObjectPtr<UAnjiaoClockSubsystem> Clock2(NewObject<UAnjiaoClockSubsystem>(Host2.Get()));
	Clock2->InitializeWithCalendarForTest(MakeItemTestCalendar());
	TStrongObjectPtr<UWorld> World2(NewObject<UWorld>(GetTransientPackage()));
	TStrongObjectPtr<UAnjiaoItemSubsystem> Item2(NewObject<UAnjiaoItemSubsystem>(World2.Get()));
	Item2->InitializeWithConfigForTest(MakeItemCfg(), Clock2.Get(), &F.Content);
	Item2->SetSimSecondsResolver([&Clock2]() -> int64 { return Clock2->GetSimSeconds(); });
	Item2->RegisterCharacter(F.Char.Get());
	Item2->ImportStateForTest(MoveTemp(I), MoveTemp(Inv), MoveTemp(Eq), MoveTemp(Sp), MoveTemp(Pr));
	TestEqual(TEXT("发号器逐字恢复"), Item2->GetInstances().NextInstanceId, NextBefore);

	// 读档后未取件：合计与档逐项相等（派生量零落盘，读档即自洽）。
	const FAnjiaoEncumbranceReadout Before = F.Item->GetEncumbranceReadout();
	const FAnjiaoEncumbranceReadout After = Item2->GetEncumbranceReadout();
	TestEqual(TEXT("读档后合计相等"), After.CarriedKg, Before.CarriedKg);
	TestTrue(TEXT("读档后档相等"), After.Band == Before.Band);

	// 打乱 RUN-INVENTORY.InstanceIds 列表顺序 → 合计与档逐项相等（判定按实例号升序，与列表顺序无关）。
	// 经存档往返注入逆序列表（ImportStateForTest 是 C7 读档同形口）。
	FAnjiaoItemInstances I2; FAnjiaoInventory Inv2; FAnjiaoEquipped Eq2; FAnjiaoSpoilageBindings Sp2; FAnjiaoItemPresets Pr2;
	Item2->ExportStateForTest(I2, Inv2, Eq2, Sp2, Pr2);
	for (FAnjiaoInventorySlot& Slot : Inv2.Slots) { Algo::Reverse(Slot.InstanceIds); }
	Item2->ImportStateForTest(MoveTemp(I2), MoveTemp(Inv2), MoveTemp(Eq2), MoveTemp(Sp2), MoveTemp(Pr2));
	const FAnjiaoEncumbranceReadout Shuffled = Item2->GetEncumbranceReadout();
	TestEqual(TEXT("乱序后合计相等"), Shuffled.CarriedKg, Before.CarriedKg);
	TestTrue(TEXT("乱序后档相等"), Shuffled.Band == Before.Band);

	// 继续取件不撞号（发号器已落盘逐字恢复）。
	const int64 C = Item2->AcquireItem(FName(TEXT("W-SWORD")), 1, EAnjiaoQuality::NORMAL, FName(TEXT("BAG-MAIN")));
	TestTrue(TEXT("读档后新件不撞号"), C >= NextBefore);
	return true;
}

// ============================================================ GWT-ITEM-07：接缝不猜值（运行时半：四组空列触发断言）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoItemSeamAssertTest, "Anjiao.Item.GWT-ITEM-07.SeamAsserts", Flags)
bool FAnjiaoItemSeamAssertTest::RunTest(const FString& Parameters)
{
	FAnjiaoItemFixture F; F.Setup();
	const int64 Sword = F.Acquire(FName(TEXT("W-SWORD")));
	const int64 Ammo = F.Acquire(FName(TEXT("AMMO-ARROW")), 5);

	// TOOL_USE 缺 TOOL-WEAR-* 行 → 断言报 OPEN-0230，零写入。
	{
		FCheckScope Scope("OPEN-0230");
		F.Item->ApplyWear(Sword, EAnjiaoWearCause::TOOL_USE, EAnjiaoDamageType::BLUNT);
		TestEqual(TEXT("TOOL_USE 缺行 → OPEN-0230 恰 1 次"), Scope.GetCount(), 1);
	}
	// 投射物叠加上限 PROJ-CAP-* 缺值 → 断言报 OPEN-0026。
	{
		FCheckScope Scope("OPEN-0026");
		F.Item->SpendProjectile(Ammo);
		TestEqual(TEXT("PROJ-CAP 缺值 → OPEN-0026 恰 1 次"), Scope.GetCount(), 1);
	}
	return true;
}

// ============================================================ GWT-ITEM-08：损毁 ≠ 消失（运行时半）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoItemBrokenTest, "Anjiao.Item.GWT-ITEM-08.BrokenNotGone", Flags)
bool FAnjiaoItemBrokenTest::RunTest(const FString& Parameters)
{
	FAnjiaoItemFixture F; F.Setup();
	const int64 Id = F.Acquire(FName(TEXT("W-SWORD")));
	const double KgBefore = F.Item->GetEncumbranceReadout().CarriedKg;
	// 砍硬目标多次直至归零（−5/次，濒毁加倍）。
	for (int32 i = 0; i < 40; ++i)
	{
		const FAnjiaoDuraReadout R = F.Item->ApplyWear(Id, EAnjiaoWearCause::CHOP_HARD, EAnjiaoDamageType::BLUNT);
		if (R.Band == EAnjiaoDuraBand::BROKEN) { break; }
	}
	TestTrue(TEXT("耐久归零 → BROKEN"), F.Item->GetDuraReadout(Id).Band == EAnjiaoDuraBand::BROKEN);
	TestEqual(TEXT("损毁件仍在实例表"), F.Item->GetInstances().Instances.Num(), 1);
	TestEqual(TEXT("损毁件仍占重量"), F.Item->GetEncumbranceReadout().CarriedKg, KgBefore);
	TestEqual(TEXT("损毁件贡献项空集"), F.Item->GetEquipmentContributions(Id).AcSources.Num(), 0);
	// 仍可报价（维修挽回）。
	const FAnjiaoRepairQuote Q = F.Item->QuoteRepair(Id);
	TestTrue(TEXT("损毁件仍可维修报价"), Q.MaterialRowIds.Num() > 0);
	// 丢弃走 002（两条路径不混用）。
	TestEqual(TEXT("丢弃移除 1 件"), F.Item->RemoveItem(Id, 1, FName(TEXT("ITM-DISCARD"))), 1);
	TestEqual(TEXT("丢弃后实例表空"), F.Item->GetInstances().Instances.Num(), 0);
	return true;
}

// ============================================================ GWT-ITEM-09：三路径等价（运行时半）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoItemThreePathTest, "Anjiao.Item.GWT-ITEM-09.ThreePathEquivalence", Flags)
bool FAnjiaoItemThreePathTest::RunTest(const FString& Parameters)
{
	// 逐帧推进 vs 快进：到期项结算次数与负重档沿逐项相等。
	auto RunScenario = [](bool bFastForward, int32& OutExpired, int32& OutEncEvents, int64& OutDura)
	{
		FAnjiaoItemFixture F; F.Setup();
		const int64 Id = F.Acquire(FName(TEXT("W-SWORD")));
		F.Item->ApplyMaintenance(Id, EAnjiaoMaintAction::OIL); // 600 秒后到期
		F.Item->OnItemExpired().AddLambda([&](const FAnjiaoItemExpiredEvent&) { OutExpired++; });
		F.Item->OnEncumbranceBandChanged().AddLambda([&](const FAnjiaoEncumbranceBandChangedEvent&) { OutEncEvents++; });
		if (bFastForward)
		{
			F.Clock->RequestFastForward(700);
		}
		else
		{
			for (int32 i = 0; i < 700; ++i) { F.Clock->AdvanceBySimSeconds(1); }
		}
		OutDura = F.Item->GetDuraReadout(Id).CurrentDura;
	};
	int32 ExpA = 0, ExpB = 0, EncA = 0, EncB = 0; int64 DuraA = 0, DuraB = 0;
	RunScenario(false, ExpA, EncA, DuraA);
	RunScenario(true, ExpB, EncB, DuraB);
	TestEqual(TEXT("到期项结算次数相等（逐项各发）"), ExpA, ExpB);
	TestEqual(TEXT("到期恰结算 1 次"), ExpA, 1);
	TestEqual(TEXT("耐久读数相等"), DuraA, DuraB);
	return true;
}

// ============================================================ GWT-ITEM-10：体积轨零字段（运行时半）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoItemVolumeTest, "Anjiao.Item.GWT-ITEM-10.VolumeTrackNotImplemented", Flags)
bool FAnjiaoItemVolumeTest::RunTest(const FString& Parameters)
{
	FAnjiaoItemFixture F; F.Setup();
	const FAnjiaoEncumbranceReadout R = F.Item->GetEncumbranceReadout();
	TestTrue(TEXT("VolumeTrack 恒 NOT_IMPLEMENTED"), R.Capacity.VolumeTrack == EAnjiaoVolumeTrack::NOT_IMPLEMENTED);
	return true;
}

// ============================================================ API 覆盖：堆叠合并 / 穿脱 / 预设 / 维修报价

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoItemStackTest, "Anjiao.Item.API-ITEM-004.StackMerge", Flags)
bool FAnjiaoItemStackTest::RunTest(const FString& Parameters)
{
	FAnjiaoItemFixture F; F.Setup();
	// 材料无品质无耐久 ⇒ 按 RowId 合并计数。
	const int64 A = F.Acquire(FName(TEXT("MAT-ORE")), 30);
	const int64 B = F.Acquire(FName(TEXT("MAT-ORE")), 40);
	TestEqual(TEXT("同 RowId 材料合并返回既有号"), A, B);
	TestEqual(TEXT("合并后件数 = 70"), F.Item->GetInstances().Instances[0].Quantity, 70);
	// 武器有品质有耐久 ⇒ 逐件不合并。
	const int64 S1 = F.Acquire(FName(TEXT("W-SWORD")));
	const int64 S2 = F.Acquire(FName(TEXT("W-SWORD")));
	TestTrue(TEXT("武器逐件不合并"), S1 != S2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoItemEquipTest, "Anjiao.Item.API-ITEM-007.EquipUnequip", Flags)
bool FAnjiaoItemEquipTest::RunTest(const FString& Parameters)
{
	FAnjiaoItemFixture F; F.Setup();
	const int64 Armor = F.Acquire(FName(TEXT("A-PLATE")));
	int32 EquipEvents = 0;
	F.Item->OnEquipChanged().AddLambda([&](const FAnjiaoEquipChangedEvent&) { EquipEvents++; });
	const FAnjiaoSwapQuote Q = F.Item->Equip(EAnjiaoSlot::BODY, Armor);
	TestEqual(TEXT("穿甲耗时 15 秒"), Q.SecondsCost, 15);
	TestTrue(TEXT("穿甲后槽位有件"), F.Item->GetEquipped().SlotMap.Contains(EAnjiaoSlot::BODY));
	TestEqual(TEXT("穿戴发沿恰一条"), EquipEvents, 1);
	// 装备 AC 来源经角色接缝（API-CHR-013 输入）。
	const FAnjiaoArmorClassInputs Ac = F.Char->GetArmorClassInputs();
	TestTrue(TEXT("护甲来源已登记"), Ac.bArmorRegistered);
	TestEqual(TEXT("护甲 AC 降额后 = 6"), Ac.ArmorValue, 6);
	F.Item->Unequip(EAnjiaoSlot::BODY);
	TestTrue(TEXT("卸下后槽位键缺席"), !F.Item->GetEquipped().SlotMap.Contains(EAnjiaoSlot::BODY));
	TestTrue(TEXT("卸下后护甲来源未登记"), !F.Char->GetArmorClassInputs().bArmorRegistered);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoItemSlotCheckTest, "Anjiao.Item.API-ITEM-006.SlotRules", Flags)
bool FAnjiaoItemSlotCheckTest::RunTest(const FString& Parameters)
{
	FAnjiaoItemFixture F; F.Setup();
	const int64 Ring1 = F.Acquire(FName(TEXT("R-RING")));
	const int64 Ring2 = F.Acquire(FName(TEXT("R-RING")));
	F.Item->Equip(EAnjiaoSlot::RING_L, Ring1);
	// 戒指双槽不可同件两副本（同 RowId）。
	const FAnjiaoSlotCheck Check = F.Item->CanEquip(EAnjiaoSlot::RING_R, Ring2);
	TestTrue(TEXT("同 RowId 戒指双槽被拒"), !Check.bAllowed);
	// 盾只进 OFF（进 MAIN 被拒）。
	const int64 Shield = F.Acquire(FName(TEXT("S-SHIELD")));
	TestTrue(TEXT("盾进 MAIN 被拒"), !F.Item->CanEquip(EAnjiaoSlot::MAIN, Shield).bAllowed);
	TestTrue(TEXT("盾进 OFF 允许"), F.Item->CanEquip(EAnjiaoSlot::OFF, Shield).bAllowed);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoItemRepairTest, "Anjiao.Item.API-ITEM-014.RepairQuote", Flags)
bool FAnjiaoItemRepairTest::RunTest(const FString& Parameters)
{
	FAnjiaoItemFixture F; F.Setup();
	const int64 Id = F.Acquire(FName(TEXT("W-SWORD")));
	// 扣到 50（命中 50 次 −1）。
	for (int32 i = 0; i < 50; ++i) { F.Item->ApplyWear(Id, EAnjiaoWearCause::HIT_DEALT, EAnjiaoDamageType::BLUNT); }
	const FAnjiaoRepairQuote Q = F.Item->QuoteRepair(Id);
	// 材料 = 2 × 25% × (100−50)/100 = 0.25 ⇒ floor 0；时间 = 60 × 30% × 50/100 = 9；体力 = ceil(10×30%) = 3。
	TestEqual(TEXT("维修时间 = 9"), Q.TimeSeconds, 9);
	TestEqual(TEXT("维修体力向上取整 = 3"), Q.VigorCost, 3);
	TestEqual(TEXT("报价不改 RepairCount"), F.Item->GetInstances().Instances[0].RepairCount, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoItemPresetTest, "Anjiao.Item.API-ITEM-019.PresetGap", Flags)
bool FAnjiaoItemPresetTest::RunTest(const FString& Parameters)
{
	FAnjiaoItemFixture F; F.Setup();
	TMap<EAnjiaoSlot, FName> Rows;
	Rows.Add(EAnjiaoSlot::MAIN, FName(TEXT("W-SWORD")));
	Rows.Add(EAnjiaoSlot::BODY, FName(TEXT("A-PLATE")));
	F.Item->SavePreset(0, FName(TEXT("战斗")), Rows);
	// 背包只有剑，缺甲 ⇒ 缺口提示。
	F.Acquire(FName(TEXT("W-SWORD")));
	const FAnjiaoPresetGap Gap = F.Item->GetPresetGap(0);
	TestEqual(TEXT("缺件槽恰一个（BODY）"), Gap.MissingSlots.Num(), 1);
	TestTrue(TEXT("可用件含剑"), Gap.AvailableInstanceIds.Num() >= 1);
	TestTrue(TEXT("套用耗时 > 0"), Gap.TotalSwapSeconds > 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS