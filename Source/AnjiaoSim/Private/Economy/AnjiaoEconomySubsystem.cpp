// Anjiao · UAnjiaoEconomySubsystem 实现（C11 MOD-ECON 保留面）。
// 定价三口径同函数（AnjiaoEconRules 唯一一处）；交易金币经 API-CHR-015、库存经 API-ITEM-001/002；
// 黑市被骗经 API-CHT-DIE SAMPLING 域。🧊 好感折扣/限购冻结（中立 ×1.0，bQuotaExceeded 恒 false）。
#include "Economy/AnjiaoEconomySubsystem.h"
#include "World/AnjiaoClockSubsystem.h"
#include "Services/AnjiaoCharacterApi.h"
#include "Services/AnjiaoItemApi.h"
#include "Services/AnjiaoCombatApi.h"
#include "Services/AnjiaoEconRules.h"
#include "Services/AnjiaoAttributeRules.h"
#include "Data/AnjiaoCheckedTableLoad.h"
#include "Data/AnjiaoContentRows.h"
#include "State/AnjiaoCharacterState.h"

// ============================================================ 宿主生命周期

void UAnjiaoEconomySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// 不加载配置（同 C3~C10）；装配根显式调 LoadEconConfig（SEQ-BOOT）。
}

void UAnjiaoEconomySubsystem::Deinitialize()
{
	Clock = nullptr;
	Content = nullptr;
	Character = nullptr;
	Item = nullptr;
	Dice = nullptr;
	Super::Deinitialize();
}

void UAnjiaoEconomySubsystem::LoadEconConfig()
{
	checkf(!Cfg.bReady, TEXT("[Anjiao] DT_EconCfg already loaded — one-shot成型 (ADR-S-0012 I-2)."));
	checkf(Content != nullptr, TEXT("[Anjiao] MOD-ECON: content api not bound before LoadEconConfig (D-7)."));

	TMap<FName, FAnjiaoEconCfgRow> Rows;
	const TArray<FName> Fields = AnjiaoCheckedTableLoad::FieldSet({
		TEXT("Id"), TEXT("Kind"), TEXT("Subject"), TEXT("Band"),
		TEXT("Numer"), TEXT("Denum"), TEXT("Lower"), TEXT("Upper"), TEXT("Seconds"),
		TEXT("Flag"), TEXT("RefRowIds"), TEXT("RoundingMode"), TEXT("SourceRef") });
	AnjiaoCheckedTableLoad::LoadTableChecked<FAnjiaoEconCfgRow>(TEXT("/Game/Data/DT_EconCfg.DT_EconCfg"),
		FAnjiaoEconCfgRow::StaticStruct(), Fields, &FAnjiaoEconCfgRow::Id, Rows, TEXT("MOD-ECON"));
	BuildEconConfigView(Rows, Cfg);
}

// ============================================================ 内部助手

int64 UAnjiaoEconomySubsystem::Now() const
{
	return Clock ? Clock->GetSimSeconds() : 0;
}

const FAnjiaoItemRow* UAnjiaoEconomySubsystem::RequireItemRow(FName RowId) const
{
	checkf(Content != nullptr, TEXT("[Anjiao] MOD-ECON: content api not bound."));
	const FAnjiaoItemRow* Row = Content ? Content->FindItemRow(RowId) : nullptr;
	checkf(Row != nullptr, TEXT("[Anjiao] MOD-ECON: item row '%s' missing — OPEN-0008."), *RowId.ToString());
	return Row;
}

const FAnjiaoEconCfgRow* UAnjiaoEconomySubsystem::RequireCfgRow(FName RowId) const
{
	const FAnjiaoEconCfgRow* Row = Cfg.FindRow(RowId);
	checkf(Row != nullptr, TEXT("[Anjiao] MOD-ECON: cfg row '%s' missing — OPEN-0008 (no fallback)."), *RowId.ToString());
	return Row;
}

int32 UAnjiaoEconomySubsystem::CfgScalar(FName RowId) const
{
	const FAnjiaoEconCfgRow* Row = RequireCfgRow(RowId);
	if (Row == nullptr) { return 0; }
	checkf(Row->Denum != 0, TEXT("[Anjiao] MOD-ECON: cfg row '%s' has zero denominator."), *RowId.ToString());
	// 千分比行（Denum=1000）：Numer 即千分比值（500=500‰），原样返回供 Rules 内 /1000；
	// 整数行（Denum=1，如买入斜率分母 25）：Numer/Denum 整除。比率单位元 1000 是约定（同 StackRules）。
	if (Row->Denum == 1000) { return Row->Numer; }
	return Row->Numer / Row->Denum;
}

int32 UAnjiaoEconomySubsystem::CharismaModOf() const
{
	checkf(Character != nullptr, TEXT("[Anjiao] MOD-ECON: character api not bound (D-7)."));
	if (Character == nullptr) { return 0; }
	const int32 Score = Character->GetAbilityScore(EAnjiaoAbility::CHA);
	return AnjiaoAttributeRules::AbilityModifierOf(Score);
}

double UAnjiaoEconomySubsystem::GoldBalanceOf() const
{
	checkf(Character != nullptr, TEXT("[Anjiao] MOD-ECON: character api not bound (D-7)."));
	if (Character == nullptr) { return 0.0; }
	return Character->GetGoldBalance(); // API-CHR-015 余额读数（接口读口，本模块零金币字段）。
}

bool UAnjiaoEconomySubsystem::IsCurio(const FAnjiaoItemRow* Row) const
{
	if (Row == nullptr) { return false; }
	return Row->Tags.Contains(AnjiaoEconCfgIds::CurioTag);
}

double UAnjiaoEconomySubsystem::UnitPriceOf(const FAnjiaoItemRow* Row, EAnjiaoPriceKind Kind) const
{
	using namespace AnjiaoEconCfgIds;
	const int32 BuySlope = CfgScalar(RowBuySlope);
	const int32 BuyFloor = CfgScalar(RowBuyFloor);
	const int32 SellRatio = CfgScalar(RowSellRatio);
	const int32 BlackRatio = CfgScalar(RowBlackRatio);
	const int32 CurioMult = CfgScalar(RowCurioMult);

	double Price = AnjiaoEconRules::UnitPriceOf(Row->BaseValueGold, Kind, CharismaModOf(),
		BuySlope, BuyFloor, SellRatio, BlackRatio);
	// 奇物黑市三倍价（OPEN-0171 ✅；只卖不直买，限量额度冻结期不消费）。
	if (Kind == EAnjiaoPriceKind::BLACK_MARKET)
	{
		Price = AnjiaoEconRules::CurioBlackPriceOf(Row->BaseValueGold, IsCurio(Row), CurioMult, Price);
	}
	return Price;
}

// ============================================================ API-ECON-001 QuotePrice（纯查询）

FAnjiaoPriceQuote UAnjiaoEconomySubsystem::QuotePrice(FName ItemRowId, EAnjiaoPriceKind Kind,
	EAnjiaoMerchantKind MerchantKind, FName FactionRowId, int32 Quantity) const
{
	checkf(Cfg.bReady, TEXT("[Anjiao] MOD-ECON: config not loaded (LoadEconConfig)."));
	checkf(Quantity >= 1, TEXT("[Anjiao] API-ECON-001: Quantity must be >= 1 (got %d)."), Quantity);
	// 黑市口径只配 BLACK_MARKET 商人（合法组合校验）。
	checkf(Kind != EAnjiaoPriceKind::BLACK_MARKET || MerchantKind == EAnjiaoMerchantKind::BLACK_MARKET,
		TEXT("[Anjiao] API-ECON-001: BLACK_MARKET kind requires BLACK_MARKET merchant."));

	FAnjiaoPriceQuote Quote;
	Quote.Kind = Kind;
	Quote.MerchantKind = MerchantKind;
	Quote.bQuotaExceeded = false; // 🧊 限购冻结恒 false（ADR-S-0019 D-1）。

	const FAnjiaoItemRow* Row = RequireItemRow(ItemRowId);
	if (Row == nullptr || Quantity < 1) { return Quote; } // 捕获态守卫：零值返回（生产已终止）

	Quote.UnitPrice = UnitPriceOf(Row, Kind);
	Quote.TotalPrice = Quote.UnitPrice * Quantity;
	return Quote;
}

// ============================================================ API-ECON-002 ExecuteTrade（原子）

FAnjiaoTradeOutcome UAnjiaoEconomySubsystem::ExecuteTrade(FName ItemRowId, EAnjiaoPriceKind Kind,
	EAnjiaoMerchantKind MerchantKind, FName FactionRowId, int32 Quantity, int64 InstanceId)
{
	checkf(Cfg.bReady, TEXT("[Anjiao] MOD-ECON: config not loaded (LoadEconConfig)."));
	checkf(Character != nullptr && Item != nullptr, TEXT("[Anjiao] MOD-ECON: character/item api not bound (D-7)."));
	checkf(Quantity >= 1, TEXT("[Anjiao] API-ECON-002: Quantity must be >= 1 (got %d)."), Quantity);
	checkf(Kind != EAnjiaoPriceKind::BLACK_MARKET || MerchantKind == EAnjiaoMerchantKind::BLACK_MARKET,
		TEXT("[Anjiao] API-ECON-002: BLACK_MARKET kind requires BLACK_MARKET merchant."));

	FAnjiaoTradeOutcome Out;
	const FAnjiaoItemRow* Row = RequireItemRow(ItemRowId);
	if (Row == nullptr || Quantity < 1 || Character == nullptr || Item == nullptr)
	{
		Out.ReasonRowId = AnjiaoEconCfgIds::TradeReasonInvalidKind;
		return Out; // 捕获态守卫：零写入（生产已终止）
	}

	// 黑市奇物只卖不直买（OPEN-0171 ✅）。
	if (Kind == EAnjiaoPriceKind::BUY && IsCurio(Row))
	{
		Out.ReasonRowId = AnjiaoEconCfgIds::TradeReasonCurioNoDirectBuy;
		return Out;
	}

	const double UnitPrice = UnitPriceOf(Row, Kind);
	const double TotalPrice = UnitPrice * Quantity;

	if (Kind == EAnjiaoPriceKind::BUY)
	{
		// 买入：先验金币足额（不足整单拒绝零写入）→ 扣金币 → 入包。
		if (GoldBalanceOf() < TotalPrice)
		{
			Out.ReasonRowId = AnjiaoEconCfgIds::TradeReasonInsufficientGold;
			return Out;
		}
		checkf(!BackpackContainer.IsNone(), TEXT("[Anjiao] API-ECON-002: backpack container not set (D-7)."));
		const int64 NewId = Item->AcquireItem(ItemRowId, Quantity, Row->Quality, BackpackContainer);
		if (NewId == 0)
		{
			Out.ReasonRowId = AnjiaoEconCfgIds::TradeReasonInvalidKind;
			return Out;
		}
		Character->ApplyGoldDelta(-TotalPrice, FName(TEXT("ECON-TRADE-BUY")));
		Out.bSuccess = true;
		Out.GoldDelta = -TotalPrice;
		Out.InstanceIds.Add(NewId);
	}
	else
	{
		// 卖出（SELL/BLACK_MARKET）：先验实例实存且件数足 → 移除 → 加金币（黑市被骗则金币两失）。
		const FAnjiaoItemEntry* Entry = Item->GetItemInstances().Instances.FindByPredicate(
			[InstanceId](const FAnjiaoItemEntry& E) { return E.InstanceId == InstanceId; });
		if (Entry == nullptr || Entry->Quantity < Quantity)
		{
			Out.ReasonRowId = AnjiaoEconCfgIds::TradeReasonInsufficientItems;
			return Out;
		}

		// 黑市被骗骰（SAMPLING 域，INV-01；概率查 PRICE-* 行）。命中则金币两失（bScammed=true，合法结果）。
		bool bScammed = false;
		if (Kind == EAnjiaoPriceKind::BLACK_MARKET)
		{
			checkf(Dice != nullptr, TEXT("[Anjiao] API-ECON-002: dice api not bound for black market scam (D-7)."));
			if (Dice != nullptr)
			{
				FAnjiaoDiceExpr Expr;
				Expr.Count = 1;
				Expr.Faces = 100; // d100（被骗率刻度）。
				const FAnjiaoDiceResult Roll = Dice->Roll(Expr, EAnjiaoRngDomain::SAMPLING);
				bScammed = AnjiaoEconRules::IsScammed(CfgScalar(AnjiaoEconCfgIds::RowBlackScam), Roll.NaturalValue);
			}
		}

		Item->RemoveItem(InstanceId, Quantity, FName(TEXT("ECON-TRADE-SELL")));
		Out.InstanceIds.Add(InstanceId);
		if (bScammed)
		{
			// 被骗：物品已移除、金币不加（两失）。
			Out.bSuccess = true;
			Out.bScammed = true;
			Out.GoldDelta = 0.0;
		}
		else
		{
			Character->ApplyGoldDelta(TotalPrice, FName(TEXT("ECON-TRADE-SELL")));
			Out.bSuccess = true;
			Out.GoldDelta = TotalPrice;
		}
	}

	// 发 EVT-ECON-004（每次成交恰一条，含被骗；只带身份 + 时刻 + 事实）。
	FAnjiaoTradeCompletedEvent Event;
	Event.ItemRowId = ItemRowId;
	Event.Kind = Kind;
	Event.GoldDelta = Out.GoldDelta;
	Event.bScammed = Out.bScammed;
	Event.AtSimSeconds = Now();
	TradeCompletedSubscribers.Broadcast(Event);
	return Out;
}

// ============================================================ 测试夹具

#if WITH_DEV_AUTOMATION_TESTS
void UAnjiaoEconomySubsystem::InitializeWithConfigForTest(FAnjiaoEconCfgView&& View,
	UAnjiaoClockSubsystem* InClock, const IAnjiaoContentApi* InContent)
{
	Clock = InClock;
	Content = InContent;
	// 走同一条成型/断言路径（BuildEconConfigView），不是第二套加载器。
	TMap<FName, FAnjiaoEconCfgRow> Rows = View.Rows;
	BuildEconConfigView(Rows, Cfg);
}
#endif