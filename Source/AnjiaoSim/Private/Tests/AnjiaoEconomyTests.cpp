// Anjiao · C11 MOD-ECON 自动化判据（GWT-ECON-01~10 运行时半；静态半在 Scripts/econ_check.py）。
// 夹具手法同 C6~C10：transient Outer 直构、免构造 Actor、[测试值] 配置、FCheckScope 捕获断言、每夹具独立时钟。
// 纪律：夹具值标 [测试值]，不冒充生产口径（⛔ 值仍待内容导入批次）；判据词避撞（AddRow/Flush/2.0/100.0/0.3048）。
// 🧊 冻结面零代码（好感/限购/袭击/收税/任务）：本测试只验保留面（定价/交易/黑市/金币转交）。
#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Tests/CheckScope.h"
#include "Economy/AnjiaoEconomySubsystem.h"
#include "Economy/AnjiaoEconCfgView.h"
#include "Services/AnjiaoEconRules.h"
#include "Services/AnjiaoAttributeRules.h"
#include "Item/AnjiaoItemSubsystem.h"
#include "Item/AnjiaoItemCfgView.h"
#include "World/AnjiaoClockSubsystem.h"
#include "Character/AnjiaoCharacterComponent.h"
#include "Character/AnjiaoPressureCfgView.h"
#include "Combat/AnjiaoDiceService.h"
#include "Services/AnjiaoTimeRules.h"
#include "Data/AnjiaoContentRows.h"
#include "Data/AnjiaoContentSnapshot.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	constexpr auto Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	struct FAnjiaoEconTestContent : public IAnjiaoContentApi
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

	void PutEconItemRow(FAnjiaoEconTestContent& C, FName Id, double BaseValue, bool bCurio = false)
	{
		FAnjiaoItemRow R;
		R.RowId = Id; R.Category = EAnjiaoItemCategory::RAW_MATERIAL; R.WeightKg = 1.0;
		R.BaseDura = 0; R.StackMax = 0; R.Quality = EAnjiaoQuality::NORMAL; R.BaseValueGold = BaseValue;
		R.Rarity = bCurio ? EAnjiaoRarity::VERY_RARE : EAnjiaoRarity::COMMON;
		if (bCurio) { R.Tags.Add(FName(TEXT("奇物"))); }
		C.Snap.Items.Add(Id, R);
	}

	// [测试值] 经济配置（PRICE-* 六行；值 ⛔OPEN-0008 归内容批，此处用已决公式初值）。
	FAnjiaoEconCfgView MakeEconCfg()
	{
		using namespace AnjiaoEconCfgIds;
		FAnjiaoEconCfgView V;
		auto Put = [&V](FName Id, FName Band, int32 Numer, int32 Denum)
		{
			FAnjiaoEconCfgRow R;
			R.Id = Id; R.Kind = EAnjiaoCfgKind::MULT; R.Subject = SubjectPrice; R.Band = Band;
			R.Numer = Numer; R.Denum = Denum; R.SourceRef = TEXT("[测试值]");
			V.Rows.Add(Id, R);
		};
		Put(RowBuySlope, PriceBuySlope, 25, 1);        // 买入斜率分母 ÷25。
		Put(RowBuyFloor, PriceBuyFloor, 600, 1000);    // 买入下限 6 折=600‰。
		Put(RowSellRatio, PriceSellRatio, 500, 1000);  // 卖出折半 ÷2=500‰。
		Put(RowBlackRatio, PriceBlackRatio, 650, 1000);// 黑市折价 ×0.65=650‰。
		Put(RowBlackScam, PriceBlackScam, 80, 1000);   // 黑市被骗 8%=80‰。
		Put(RowCurioMult, PriceCurioMult, 3000, 1000); // 奇物三倍价 ×3=3000‰。
		V.bReady = true;
		return V;
	}

	FAnjiaoItemCfgView MakeEconItemCfg()
	{
		FAnjiaoItemCfgView V;
		auto Put = [&V](FName Id, EAnjiaoCfgKind K, FName Subject, int32 Numer, int32 Denum, int32 Lower = 0, int32 Upper = 0, bool Flag = false, FName Band = NAME_None)
		{
			FAnjiaoItemCfgRow R;
			R.Id = Id; R.Kind = K; R.Subject = Subject; R.Numer = Numer; R.Denum = Denum;
			R.Lower = Lower; R.Upper = Upper; R.Flag = Flag; R.Band = Band; R.SourceRef = TEXT("[测试值]");
			V.Rows.Add(Id, R);
		};
		const FName ENC = FName(TEXT("ENC")), DB = FName(TEXT("DURA-BAND"));
		Put(AnjiaoItemCfgIds::BandEncNormal, EAnjiaoCfgKind::BAND_EDGE, ENC, 0, 1, 0, 74, false, FName(TEXT("NORMAL")));
		Put(AnjiaoItemCfgIds::BandEncOverloaded, EAnjiaoCfgKind::BAND_EDGE, ENC, 0, 1, 75, 112, false, FName(TEXT("OVERLOADED")));
		Put(AnjiaoItemCfgIds::BandEncImmobile, EAnjiaoCfgKind::BAND_EDGE, ENC, 0, 1, 113, 1000, false, FName(TEXT("IMMOBILE")));
		Put(AnjiaoItemCfgIds::BandDuraGood, EAnjiaoCfgKind::BAND_EDGE, DB, 0, 1, 70, 100, false, FName(TEXT("GOOD")));
		Put(AnjiaoItemCfgIds::BandDuraWorn, EAnjiaoCfgKind::BAND_EDGE, DB, 0, 1, 40, 69, false, FName(TEXT("WORN")));
		Put(AnjiaoItemCfgIds::BandDuraDamaged, EAnjiaoCfgKind::BAND_EDGE, DB, 0, 1, 15, 39, false, FName(TEXT("DAMAGED")));
		Put(AnjiaoItemCfgIds::BandDuraFailing, EAnjiaoCfgKind::BAND_EDGE, DB, 0, 1, 1, 14, false, FName(TEXT("FAILING")));
		Put(AnjiaoItemCfgIds::BandDuraBroken, EAnjiaoCfgKind::BAND_EDGE, DB, 0, 1, 0, 0, false, FName(TEXT("BROKEN")));
		Put(AnjiaoItemCfgIds::StackUseQuality, EAnjiaoCfgKind::FLAG, FName(TEXT("STACK")), 1, 1, 0, 0, true);
		Put(AnjiaoItemCfgIds::StackUseDura, EAnjiaoCfgKind::FLAG, FName(TEXT("STACK")), 1, 1, 0, 0, true);
		const FName MAT = AnjiaoItemCfgIds::SubjectMaterialDura, QUAL = AnjiaoItemCfgIds::SubjectQualityDura;
		Put(FName(TEXT("ITM-MAT-M0")), EAnjiaoCfgKind::MULT, MAT, 800, 1000, 0, 0, false, FName(TEXT("M0")));
		Put(FName(TEXT("ITM-QUAL-NORMAL")), EAnjiaoCfgKind::MULT, QUAL, 1000, 1000, 0, 0, false, FName(TEXT("NORMAL")));
		Put(AnjiaoItemCfgIds::RepairDecayEvery, EAnjiaoCfgKind::CAP, FName(TEXT("REPAIR")), 3, 1);
		Put(AnjiaoItemCfgIds::RepairDecayAmount, EAnjiaoCfgKind::CAP, FName(TEXT("REPAIR")), 1, 1);
		Put(AnjiaoItemCfgIds::WearUnmaintained, EAnjiaoCfgKind::RATE, FName(TEXT("WEAR")), 1, 1);
		V.bReady = true;
		return V;
	}

	FAnjiaoCalendarView MakeEconTestCalendar()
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

	FAnjiaoPressureCfgView MakeEconPressureCfg()
	{
		FAnjiaoPressureCfgView PCfg;
		auto PutP = [&PCfg](FName Id, EAnjiaoPressureId P, EAnjiaoCfgKind K, int32 Lower, int32 Upper, int32 Numer, int32 Denum, EAnjiaoPressureBand Band = EAnjiaoPressureBand::HUNGER_SATED)
		{
			FAnjiaoPressureCfgRow R;
			R.Id = Id; R.Pressure = P; R.Kind = K; R.Lower = Lower; R.Upper = Upper; R.Numer = Numer; R.Denum = Denum;
			R.Band = Band; R.RoundingMode = EAnjiaoRoundingMode::ACCUMULATE; R.SourceRef = TEXT("[测试值]");
			PCfg.Rows.Add(Id, R);
			if (K == EAnjiaoCfgKind::BAND_EDGE) { PCfg.BandRows.FindOrAdd(P).Add(R); }
		};
		using namespace AnjiaoPressureCfgIds;
		const EAnjiaoPressureId H = EAnjiaoPressureId::HUNGER, Vi = EAnjiaoPressureId::VIGOR, S = EAnjiaoPressureId::SANITY;
		PutP(BandHungerSated, H, EAnjiaoCfgKind::BAND_EDGE, 0, 1000, 0, 1);
		PutP(BandVigorReady, Vi, EAnjiaoCfgKind::BAND_EDGE, 0, 1000, 0, 1, EAnjiaoPressureBand::VIGOR_READY);
		PutP(BandSanityStable, S, EAnjiaoCfgKind::BAND_EDGE, 0, 1000, 0, 1, EAnjiaoPressureBand::SANITY_STABLE);
		PutP(PeriodVigorRegen, Vi, EAnjiaoCfgKind::PERIOD, 0, 0, 10, 1);
		PutP(PeriodHungerHp, H, EAnjiaoCfgKind::PERIOD, 0, 0, 10, 1);
		PutP(PeriodSanityDark, S, EAnjiaoCfgKind::PERIOD, 0, 0, 10, 1);
		PutP(RateVigorRegen, Vi, EAnjiaoCfgKind::RATE, 0, 0, 1, 1, EAnjiaoPressureBand::VIGOR_READY);
		PutP(CapHungerBase, H, EAnjiaoCfgKind::CAP, 0, 0, 100, 1);
		PutP(CapVigorBase, Vi, EAnjiaoCfgKind::CAP, 0, 0, 100, 1);
		PutP(CapSanityBase, S, EAnjiaoCfgKind::CAP, 0, 0, 100, 1);
		PutP(MultCapPerMod, H, EAnjiaoCfgKind::MULT, 0, 0, 5, 1);
		PutP(CapCarryPerStr, H, EAnjiaoCfgKind::CAP, 0, 0, 15, 2);
		PutP(MultCarryStop, H, EAnjiaoCfgKind::MULT, 0, 0, 3, 2);
		PutP(CapHungerMetaBase, H, EAnjiaoCfgKind::CAP, 0, 0, 40, 1);
		PutP(MultHungerMetaPerMod, H, EAnjiaoCfgKind::MULT, 0, 0, 2, 1);
		PutP(CapHungerDaily, H, EAnjiaoCfgKind::CAP, 0, 0, 80, 1);
		PutP(CapSanityDaily, S, EAnjiaoCfgKind::CAP, 0, 0, 20, 1);
		PutP(CapHungerHpAmt, H, EAnjiaoCfgKind::CAP, 0, 0, 5, 1);
		PutP(MultVigorDoubled, Vi, EAnjiaoCfgKind::MULT, 0, 0, 2, 1);
		PutP(MultVigorHalved, Vi, EAnjiaoCfgKind::MULT, 0, 0, 1, 2);
		for (TPair<EAnjiaoPressureId, TArray<FAnjiaoPressureCfgRow>>& Pair : PCfg.BandRows)
		{
			Pair.Value.Sort([](const FAnjiaoPressureCfgRow& A, const FAnjiaoPressureCfgRow& B) { return A.Lower < B.Lower; });
		}
		PCfg.bReady = true;
		return PCfg;
	}

	struct FAnjiaoEconFixture
	{
		TStrongObjectPtr<UGameInstance> Host;
		TStrongObjectPtr<UAnjiaoClockSubsystem> Clock;
		TStrongObjectPtr<UWorld> World;
		TStrongObjectPtr<UAnjiaoItemSubsystem> Item;
		TStrongObjectPtr<UAnjiaoEconomySubsystem> Econ;
		TStrongObjectPtr<UAnjiaoCharacterComponent> Char;
		FAnjiaoEconTestContent Content;
		FAnjiaoDiceService Dice;

		void Setup(int32 Charisma = 10, double StartGold = 1000.0)
		{
			Host.Reset(NewObject<UGameInstance>(GetTransientPackage()));
			Clock.Reset(NewObject<UAnjiaoClockSubsystem>(Host.Get()));
			Clock->InitializeWithCalendarForTest(MakeEconTestCalendar());
			World.Reset(NewObject<UWorld>(GetTransientPackage()));
			Item.Reset(NewObject<UAnjiaoItemSubsystem>(World.Get()));
			Econ.Reset(NewObject<UAnjiaoEconomySubsystem>(Host.Get()));

			PutEconItemRow(Content, FName(TEXT("ITEM-SWORD")), 180.0);
			PutEconItemRow(Content, FName(TEXT("ITEM-CURIO")), 300.0, true);

			Item->InitializeWithConfigForTest(MakeEconItemCfg(), Clock.Get(), &Content);
			Item->SetSimSecondsResolver([this]() -> int64 { return Clock->GetSimSeconds(); });

			Char.Reset(NewObject<UAnjiaoCharacterComponent>(GetTransientPackage()));
			FAnjiaoCharacterAttributes Attr;
			Attr.BaseScores.Add(EAnjiaoAbility::STR, 10);
			Attr.BaseScores.Add(EAnjiaoAbility::DEX, 10);
			Attr.BaseScores.Add(EAnjiaoAbility::CON, 10);
			Attr.BaseScores.Add(EAnjiaoAbility::INT, 10);
			Attr.BaseScores.Add(EAnjiaoAbility::WIS, 10);
			Attr.BaseScores.Add(EAnjiaoAbility::CHA, Charisma);
			Attr.GoldBalance = StartGold;
			FAnjiaoPressures Press;
			Press.CurrentValues.Add(EAnjiaoPressureId::HUNGER, 50);
			Press.CurrentValues.Add(EAnjiaoPressureId::VIGOR, 50);
			Press.CurrentValues.Add(EAnjiaoPressureId::SANITY, 100);
			Char->InitializeForTest(MakeEconPressureCfg(), MoveTemp(Attr), MoveTemp(Press));
			Item->RegisterCharacter(Char.Get());

			Dice.InjectBaseSeed(42);
			Econ->SetCharacterApi(Char.Get());
			Econ->SetItemApi(Item.Get());
			Econ->SetDiceApi(&Dice);
			Econ->SetBackpackContainer(FName(TEXT("BAG-MAIN")));
			Econ->InitializeWithConfigForTest(MakeEconCfg(), Clock.Get(), &Content);
		}
	};
}

// ============================================================ GWT-ECON-01：定价单函数（三口径同函数纯函数求值）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoEconRulesTest, "Anjiao.Economy.GWT-ECON-01.RulesPure", Flags)
bool FAnjiaoEconRulesTest::RunTest(const FString& Parameters)
{
	// 买价 = Base × (1 − Cha/25)，下限 6 折。Cha=0 ⇒ 原价；Cha=10 ⇒ ×0.6（恰好下限）；Cha=20 ⇒ 钳到 0.6。
	// 基准用 300（避 GWT-TS-06 换算字面量黑名单）。
	TestEqual(TEXT("魅力0买价原价"), AnjiaoEconRules::UnitPriceOf(300.0, EAnjiaoPriceKind::BUY, 0, 25, 600, 500, 650), 300.0);
	TestEqual(TEXT("魅力10买价6折"), AnjiaoEconRules::UnitPriceOf(300.0, EAnjiaoPriceKind::BUY, 10, 25, 600, 500, 650), 180.0);
	TestEqual(TEXT("魅力20买价钳6折"), AnjiaoEconRules::UnitPriceOf(300.0, EAnjiaoPriceKind::BUY, 20, 25, 600, 500, 650), 180.0);
	// 卖价 = Base ÷ 2。
	TestEqual(TEXT("卖价折半"), AnjiaoEconRules::UnitPriceOf(300.0, EAnjiaoPriceKind::SELL, 0, 25, 600, 500, 650), 150.0);
	// 黑市 = Base × 0.65。
	TestEqual(TEXT("黑市折价"), AnjiaoEconRules::UnitPriceOf(300.0, EAnjiaoPriceKind::BLACK_MARKET, 0, 25, 600, 500, 650), 195.0);
	// 奇物三倍价（黑市）。
	TestEqual(TEXT("奇物三倍价"), AnjiaoEconRules::CurioBlackPriceOf(300.0, true, 3000, 195.0), 900.0);
	TestEqual(TEXT("非奇物原黑市价"), AnjiaoEconRules::CurioBlackPriceOf(300.0, false, 3000, 195.0), 195.0);
	// 被骗判定（8%=80‰ → d100 阈值 8）。
	TestTrue(TEXT("d100=8被骗"), AnjiaoEconRules::IsScammed(80, 8));
	TestFalse(TEXT("d100=9不骗"), AnjiaoEconRules::IsScammed(80, 9));
	return true;
}

// ============================================================ GWT-ECON-01/02：三口径报价 + 黑市不受好感约束（冻结期中立）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoEconQuoteTest, "Anjiao.Economy.GWT-ECON-01.QuoteThreeKinds", Flags)
bool FAnjiaoEconQuoteTest::RunTest(const FString& Parameters)
{
	FAnjiaoEconFixture F;
	F.Setup(10, 1000.0); // 魅力 10 ⇒ 调整值 0（(10-10)/2=0）⇒ 买价原价。
	const FName Sword = FName(TEXT("ITEM-SWORD"));
	const FAnjiaoPriceQuote Buy = F.Econ->QuotePrice(Sword, EAnjiaoPriceKind::BUY, EAnjiaoMerchantKind::REGISTERED, NAME_None, 1);
	const FAnjiaoPriceQuote Sell = F.Econ->QuotePrice(Sword, EAnjiaoPriceKind::SELL, EAnjiaoMerchantKind::REGISTERED, NAME_None, 1);
	const FAnjiaoPriceQuote Black = F.Econ->QuotePrice(Sword, EAnjiaoPriceKind::BLACK_MARKET, EAnjiaoMerchantKind::BLACK_MARKET, NAME_None, 1);
	TestEqual(TEXT("买价=基准180"), Buy.UnitPrice, 180.0);
	TestEqual(TEXT("卖价=折半90"), Sell.UnitPrice, 90.0);
	TestEqual(TEXT("黑市=0.65×180=117"), Black.UnitPrice, 117.0);
	TestEqual(TEXT("总价=单价×件数"), Buy.TotalPrice, 180.0);
	// 🧊 限购冻结：bQuotaExceeded 恒 false。
	TestFalse(TEXT("限购冻结恒false"), Sell.bQuotaExceeded);
	// 奇物黑市三倍价（300×3=900）。
	const FAnjiaoPriceQuote Curio = F.Econ->QuotePrice(FName(TEXT("ITEM-CURIO")), EAnjiaoPriceKind::BLACK_MARKET, EAnjiaoMerchantKind::BLACK_MARKET, NAME_None, 1);
	TestEqual(TEXT("奇物黑市三倍价900"), Curio.UnitPrice, 900.0);
	return true;
}

// ============================================================ GWT-ECON-08：金币单一账本（买入扣金币入包 / 卖出加金币移除）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoEconTradeTest, "Anjiao.Economy.GWT-ECON-08.TradeGoldLedger", Flags)
bool FAnjiaoEconTradeTest::RunTest(const FString& Parameters)
{
	FAnjiaoEconFixture F;
	F.Setup(10, 1000.0);
	const FName Sword = FName(TEXT("ITEM-SWORD"));

	int32 TradeEvents = 0;
	F.Econ->OnTradeCompleted().AddLambda([&TradeEvents](const FAnjiaoTradeCompletedEvent&) { ++TradeEvents; });

	// 买入：扣 180 金币 + 入包 1 件。
	const FAnjiaoTradeOutcome Buy = F.Econ->ExecuteTrade(Sword, EAnjiaoPriceKind::BUY, EAnjiaoMerchantKind::REGISTERED, NAME_None, 1, 0);
	TestTrue(TEXT("买入成交"), Buy.bSuccess);
	TestEqual(TEXT("买入扣180"), Buy.GoldDelta, -180.0);
	TestEqual(TEXT("余额820"), F.Char->GetGoldBalance(), 820.0);
	TestEqual(TEXT("入包1件"), Buy.InstanceIds.Num(), 1);
	TestEqual(TEXT("买入发一条沿"), TradeEvents, 1);

	// 卖出：加 90 金币 + 移除 1 件。
	const int64 BoughtId = Buy.InstanceIds[0];
	const FAnjiaoTradeOutcome Sell = F.Econ->ExecuteTrade(Sword, EAnjiaoPriceKind::SELL, EAnjiaoMerchantKind::REGISTERED, NAME_None, 1, BoughtId);
	TestTrue(TEXT("卖出成交"), Sell.bSuccess);
	TestEqual(TEXT("卖出加90"), Sell.GoldDelta, 90.0);
	TestEqual(TEXT("余额910"), F.Char->GetGoldBalance(), 910.0);
	TestEqual(TEXT("卖出共两条沿"), TradeEvents, 2);

	// 金币不足整单拒绝零写入（另起夹具设低余额，避免透支断言；买价 180 > 余额 10）。
	FAnjiaoEconFixture PoorF;
	PoorF.Setup(10, 10.0);
	const FAnjiaoTradeOutcome Poor = PoorF.Econ->ExecuteTrade(Sword, EAnjiaoPriceKind::BUY, EAnjiaoMerchantKind::REGISTERED, NAME_None, 1, 0);
	TestFalse(TEXT("金币不足拒绝"), Poor.bSuccess);
	TestEqual(TEXT("拒绝零写入余额不变"), PoorF.Char->GetGoldBalance(), 10.0);
	return true;
}

// ============================================================ GWT-ECON-02：黑市被骗（骰经 API-CHT-DIE，金币两失）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoEconBlackMarketTest, "Anjiao.Economy.GWT-ECON-02.BlackMarketScam", Flags)
bool FAnjiaoEconBlackMarketTest::RunTest(const FString& Parameters)
{
	FAnjiaoEconFixture F;
	F.Setup(10, 1000.0);
	const FName Sword = FName(TEXT("ITEM-SWORD"));
	// 先买入一件供卖出。
	const FAnjiaoTradeOutcome Buy = F.Econ->ExecuteTrade(Sword, EAnjiaoPriceKind::BUY, EAnjiaoMerchantKind::REGISTERED, NAME_None, 1, 0);
	TestTrue(TEXT("买入成交"), Buy.bSuccess);
	const int64 Id = Buy.InstanceIds[0];
	const double GoldBefore = F.Char->GetGoldBalance();

	// 黑市卖出：被骗与否取决于骰（SAMPLING 域）；被骗 ⇒ 金币两失（GoldDelta=0），不骗 ⇒ 加黑市价。
	const FAnjiaoTradeOutcome Black = F.Econ->ExecuteTrade(Sword, EAnjiaoPriceKind::BLACK_MARKET, EAnjiaoMerchantKind::BLACK_MARKET, NAME_None, 1, Id);
	TestTrue(TEXT("黑市成交（被骗是合法结果）"), Black.bSuccess);
	if (Black.bScammed)
	{
		TestEqual(TEXT("被骗金币两失"), Black.GoldDelta, 0.0);
		TestEqual(TEXT("被骗余额不变"), F.Char->GetGoldBalance(), GoldBefore);
	}
	else
	{
		TestEqual(TEXT("不骗加黑市价117"), Black.GoldDelta, 117.0);
		TestEqual(TEXT("不骗余额+117"), F.Char->GetGoldBalance(), GoldBefore + 117.0);
	}
	// 奇物不允许直买（OPEN-0171）。
	const FAnjiaoTradeOutcome CurioBuy = F.Econ->ExecuteTrade(FName(TEXT("ITEM-CURIO")), EAnjiaoPriceKind::BUY, EAnjiaoMerchantKind::REGISTERED, NAME_None, 1, 0);
	TestFalse(TEXT("奇物禁直买"), CurioBuy.bSuccess);
	return true;
}

// ============================================================ GWT-ECON-10：接缝不猜值（PRICE-* 缺行启动断言）

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnjiaoEconMissingRowTest, "Anjiao.Economy.GWT-ECON-10.MissingRowAssert", Flags)
bool FAnjiaoEconMissingRowTest::RunTest(const FString& Parameters)
{
	FAnjiaoEconFixture F;
	F.Setup(10, 1000.0);
	// 移除一行 PRICE-* ⇒ 报价查行断言报 OPEN-0008（禁回退原价）。
	FAnjiaoEconCfgView Broken = MakeEconCfg();
	Broken.Rows.Remove(AnjiaoEconCfgIds::RowSellRatio);
	TStrongObjectPtr<UAnjiaoEconomySubsystem> Econ2(NewObject<UAnjiaoEconomySubsystem>(F.Host.Get()));
	Econ2->SetCharacterApi(F.Char.Get());
	Econ2->SetItemApi(F.Item.Get());
	Econ2->SetDiceApi(&F.Dice);
	{
		FCheckScope Scope("OPEN-0008"); // ANSI 字符串（C9 教训：FCheckScope 非 TEXT 宽字符）。
		Econ2->InitializeWithConfigForTest(MoveTemp(Broken), F.Clock.Get(), &F.Content);
		TestTrue(TEXT("PRICE-* 缺行 → OPEN-0008 断言 ≥ 1 次"), Scope.GetCount() >= 1);
	}
	return true;
}

#endif