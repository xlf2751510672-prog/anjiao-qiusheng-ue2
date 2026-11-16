// Anjiao · UAnjiaoDungeonSubsystem 实现（C11 MOD-DUN）。
// RUN-DUN-INSTANCE / RUN-DUN-INSURANCE 唯一 writer；唯一清单 AcquiredUniqueRowIds writer MOD-ITEM（本宿主只读去重）。
// 入场/掉落/死亡全事件驱动（零新 JOB/EXP）；骰经 API-CHT-DIE（GENERATION/LOOT/SAMPLING）；金币经 API-CHR-015；
// HP 治疗经 API-CHT-005；物品经 API-ITEM-001/002；存档经 API-SAV-001 请求（零写盘）；战斗态只读 API-INP-005。
#include "Dungeon/AnjiaoDungeonSubsystem.h"
#include "World/AnjiaoClockSubsystem.h"
#include "Services/AnjiaoCharacterApi.h"
#include "Services/AnjiaoItemApi.h"
#include "Services/AnjiaoCombatApi.h"
#include "Services/AnjiaoClsApi.h"
#include "Services/AnjiaoInputApi.h"
#include "Services/AnjiaoSaveApi.h"
#include "Services/AnjiaoDunRules.h"
#include "Services/AnjiaoTimeRules.h"
#include "Data/AnjiaoCheckedTableLoad.h"
#include "Data/AnjiaoContentRows.h"
#include "State/AnjiaoCharacterState.h"
#include "State/AnjiaoItemState.h"
#include "State/AnjiaoInputState.h"
#include "State/AnjiaoProgressionState.h"

// ============================================================ 宿主生命周期

bool UAnjiaoDungeonSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE || WorldType == EWorldType::Editor;
}

void UAnjiaoDungeonSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// 不加载配置（同 C3~C10）；装配根显式调 LoadDunConfig（SEQ-BOOT）。
}

void UAnjiaoDungeonSubsystem::Deinitialize()
{
	if (Damageable != nullptr && HpZeroCrossedHandle.IsValid())
	{
		Damageable->OnHpZeroCrossed().Remove(HpZeroCrossedHandle);
		HpZeroCrossedHandle.Reset();
	}
	Clock = nullptr;
	Content = nullptr;
	Character = nullptr;
	Item = nullptr;
	Dice = nullptr;
	Damageable = nullptr;
	Cls = nullptr;
	Input = nullptr;
	Save = nullptr;
	Super::Deinitialize();
}

void UAnjiaoDungeonSubsystem::LoadDunConfig()
{
	checkf(!Cfg.bReady, TEXT("[Anjiao] DT_DunCfg already loaded — one-shot成型 (ADR-S-0012 I-2)."));
	checkf(Clock != nullptr, TEXT("[Anjiao] MOD-DUN: clock not bound before LoadDunConfig (D-7)."));
	checkf(Content != nullptr, TEXT("[Anjiao] MOD-DUN: content api not bound before LoadDunConfig (D-7)."));

	TMap<FName, FAnjiaoDunCfgRow> Rows;
	const TArray<FName> Fields = AnjiaoCheckedTableLoad::FieldSet({
		TEXT("Id"), TEXT("Kind"), TEXT("Subject"), TEXT("Band"),
		TEXT("Numer"), TEXT("Denum"), TEXT("Lower"), TEXT("Upper"), TEXT("Seconds"),
		TEXT("Flag"), TEXT("RefRowIds"), TEXT("RoundingMode"), TEXT("SourceRef") });
	AnjiaoCheckedTableLoad::LoadTableChecked<FAnjiaoDunCfgRow>(TEXT("/Game/Data/DT_DunCfg.DT_DunCfg"),
		FAnjiaoDunCfgRow::StaticStruct(), Fields, &FAnjiaoDunCfgRow::Id, Rows, TEXT("MOD-DUN"));
	BuildDunConfigView(Rows, Cfg);

	// 订阅 HP 跨零沿（死亡流程唯一触发沿，SEQ-EXTRACT E7'；禁止轮询 HP 做沿检测）。
	if (Damageable != nullptr)
	{
		HpZeroCrossedHandle = Damageable->OnHpZeroCrossed().AddUObject(this, &UAnjiaoDungeonSubsystem::OnHpZeroCrossed);
	}
}

// ============================================================ 内部助手

int64 UAnjiaoDungeonSubsystem::Now() const
{
	return Clock ? Clock->GetSimSeconds() : 0;
}

const FAnjiaoDunCfgRow* UAnjiaoDungeonSubsystem::RequireCfgRow(FName RowId) const
{
	const FAnjiaoDunCfgRow* Row = Cfg.FindRow(RowId);
	checkf(Row != nullptr, TEXT("[Anjiao] MOD-DUN: cfg row '%s' missing — OPEN-0008/0203 (no fallback)."), *RowId.ToString());
	return Row;
}

int32 UAnjiaoDungeonSubsystem::CfgScalar(FName RowId) const
{
	const FAnjiaoDunCfgRow* Row = RequireCfgRow(RowId);
	if (Row == nullptr) { return 0; }
	checkf(Row->Denum != 0, TEXT("[Anjiao] MOD-DUN: cfg row '%s' has zero denominator."), *RowId.ToString());
	// 千分比行（Denum=1000）：Numer 即千分比值（130=130‰），原样返回供 Rules 内 /1000；
	// 整数行（Denum=1，如固定保费 200/件数上限 2/窗口 2 日）：Numer/Denum 整除。比率单位元 1000 是约定。
	if (Row->Denum == 1000) { return Row->Numer; }
	return Row->Numer / Row->Denum;
}

const FAnjiaoCreatureRow* UAnjiaoDungeonSubsystem::RequireCreatureRow(FName RowId) const
{
	checkf(Content != nullptr, TEXT("[Anjiao] MOD-DUN: content api not bound."));
	const FAnjiaoCreatureRow* Row = Content ? Content->FindCreatureRow(RowId) : nullptr;
	checkf(Row != nullptr, TEXT("[Anjiao] MOD-DUN: creature row '%s' missing — OPEN-0008."), *RowId.ToString());
	return Row;
}

const FAnjiaoItemRow* UAnjiaoDungeonSubsystem::RequireItemRow(FName RowId) const
{
	checkf(Content != nullptr, TEXT("[Anjiao] MOD-DUN: content api not bound."));
	const FAnjiaoItemRow* Row = Content ? Content->FindItemRow(RowId) : nullptr;
	checkf(Row != nullptr, TEXT("[Anjiao] MOD-DUN: item row '%s' missing — OPEN-0008."), *RowId.ToString());
	return Row;
}

double UAnjiaoDungeonSubsystem::GoldBalanceOf() const
{
	checkf(Character != nullptr, TEXT("[Anjiao] MOD-DUN: character api not bound (D-7)."));
	return Character ? Character->GetGoldBalance() : 0.0;
}

bool UAnjiaoDungeonSubsystem::IsInCombat() const
{
	// 战斗态只读 API-INP-005（不自持）；未绑定保守视为非战斗 + 断言（D-7 禁默认放行存档同精神）。
	checkf(Input != nullptr, TEXT("[Anjiao] MOD-DUN: input api not bound for combat readout (D-7)."));
	if (Input == nullptr) { return false; }
	return Input->GetCombatStateReadout().bBlocksSave;
}

bool UAnjiaoDungeonSubsystem::IsSurchargeActive() const
{
	// 涨价窗口 = now < DeathSurchargeDeadlineSimSeconds（−1 哨兵 ⇒ 无涨价）。
	return Insurance.DeathSurchargeDeadlineSimSeconds >= 0 && Now() < Insurance.DeathSurchargeDeadlineSimSeconds;
}

TArray<FName> UAnjiaoDungeonSubsystem::OpenExitRowIds() const
{
	TArray<FName> Out;
	for (const FAnjiaoDunExit& Exit : Instance.ExitPoints)
	{
		if (Exit.bOpen) { Out.Add(Exit.ExitRowId); }
	}
	return Out;
}

bool UAnjiaoDungeonSubsystem::IsLayerCleared(int32 Layer) const
{
	// 当前层房间全 bCleared（含层底守门人）；首通判定输入。层序由房间装配承载（本批单层装配，CurrentLayer 标记）。
	for (const FAnjiaoDunRoom& Room : Instance.RoomAssembly)
	{
		if (!Room.bCleared) { return false; }
	}
	return Instance.RoomAssembly.Num() > 0;
}

double UAnjiaoDungeonSubsystem::CarriedBaseValueOf(bool bDeathNotCarried) const
{
	// 收益基数 = 实际带出战利品基准价值之和（BaseValueGold，非卖价）+ 金币直接计入（↑ 需/26-dungeon §6.1）。
	// 死亡未带出 ⇒ 0（贪婪代价；固定部分入场已收不退）。
	if (bDeathNotCarried)
	{
		return 0.0;
	}
	double Total = GoldBalanceOf(); // 金币直接计入。
	if (Item != nullptr && Content != nullptr)
	{
		for (const FAnjiaoItemEntry& Entry : Item->GetItemInstances().Instances)
		{
			const FAnjiaoItemRow* Row = Content->FindItemRow(Entry.RowId);
			if (Row != nullptr)
			{
				Total += Row->BaseValueGold * Entry.Quantity;
			}
		}
	}
	return Total;
}

void UAnjiaoDungeonSubsystem::BuildInstance(int64 Seed)
{
	using namespace AnjiaoDunCfgIds;
	// 生成规模/房间/撤离点行 ⛔OPEN-0008（缺行断言报号，禁回退默认；生成算法 [待实装期]，本批只存种子 + 结构事实）。
	const FAnjiaoDunCfgRow* GenRow = RequireCfgRow(RowGenRooms);
	const FAnjiaoDunCfgRow* RoomRow = RequireCfgRow(RowRoomPool);
	const FAnjiaoDunCfgRow* ExitEntryRow = RequireCfgRow(RowExitEntry);
	const FAnjiaoDunCfgRow* ExitDeepRow = RequireCfgRow(RowExitDeep);
	if (GenRow == nullptr || RoomRow == nullptr || ExitEntryRow == nullptr || ExitDeepRow == nullptr)
	{
		return; // 捕获态守卫：零写入（生产已终止）
	}

	Instance.bActive = true;
	Instance.InstanceSeed = Seed;
	Instance.CurrentLayer = 1; // 浅层起（层序 int32 1–3，不建枚举）。
	Instance.ExpeditionStartSimSeconds = Now();
	Instance.RoomAssembly.Empty();
	Instance.ExhaustedNodes.Empty();
	Instance.ExitPoints.Empty();

	// 房间装配：按 GEN 房间数区间下界生成结构位（拼装算法 [待实装期]，本批只存房间行 ID + 类型 + 清理位）。
	// 房间模板池 RefRowIds 承载结构映射；类型按序循环（ROOM/CORRIDOR/CHEST/ENEMY/GATEKEEPER 五类）。
	const int32 RoomCount = FMath::Max(GenRow->Lower, 1);
	static const EAnjiaoDunRoomKind KindCycle[] = {
		EAnjiaoDunRoomKind::ROOM, EAnjiaoDunRoomKind::CORRIDOR, EAnjiaoDunRoomKind::CHEST,
		EAnjiaoDunRoomKind::ENEMY, EAnjiaoDunRoomKind::GATEKEEPER };
	constexpr int32 KindCycleLen = 5;
	for (int32 I = 0; I < RoomCount; ++I)
	{
		FAnjiaoDunRoom Room;
		// 房间行 ID：模板池行 + 序号后缀（结构锚点；具体模板内容 ⛔OPEN-0008）。
		Room.RoomRowId = FName(*FString::Printf(TEXT("%s-%d"), *RoomRow->Id.ToString(), I));
		Room.RoomKind = KindCycle[I % KindCycleLen];
		Room.bCleared = false;
		Instance.RoomAssembly.Add(Room);
	}

	// 撤离点：入口原路 + 深层单向各一处（结构 [初值]，开闭规则玩测调；本批默认开放）。
	FAnjiaoDunExit EntryExit;
	EntryExit.ExitRowId = ExitEntryRow->Id;
	EntryExit.ExitKind = EAnjiaoDunExitKind::ENTRY_RETURN;
	EntryExit.bOpen = true;
	Instance.ExitPoints.Add(EntryExit);
	FAnjiaoDunExit DeepExit;
	DeepExit.ExitRowId = ExitDeepRow->Id;
	DeepExit.ExitKind = EAnjiaoDunExitKind::DEEP_ONEWAY;
	DeepExit.bOpen = true;
	Instance.ExitPoints.Add(DeepExit);
}

void UAnjiaoDungeonSubsystem::ClearInstance()
{
	Instance.bActive = false;
	Instance.InstanceSeed = 0;
	Instance.CurrentLayer = 0;
	Instance.RoomAssembly.Empty();
	Instance.ExhaustedNodes.Empty();
	Instance.ExitPoints.Empty();
	Instance.ExpeditionStartSimSeconds = -1;
}

// ============================================================ API-DUN-001 EnterDungeon

FAnjiaoDunEnterOutcome UAnjiaoDungeonSubsystem::EnterDungeon(TConstArrayView<int64> InsuredEquipmentIds)
{
	checkf(Cfg.bReady, TEXT("[Anjiao] MOD-DUN: config not loaded (LoadDunConfig)."));
	checkf(Character != nullptr && Item != nullptr && Dice != nullptr,
		TEXT("[Anjiao] MOD-DUN: character/item/dice api not bound (D-7)."));

	FAnjiaoDunEnterOutcome Out;
	// 远征中再入 ⇒ 拒绝零副作用。
	if (Instance.bActive)
	{
		Out.ReasonRowId = AnjiaoDunCfgIds::DunReasonAlreadyActive;
		return Out;
	}
	// 登记件 >2 ⇒ 断言整批拒绝（装备险上限 2，OPEN-0203 ✅）。
	const int32 CountCap = CfgScalar(AnjiaoDunCfgIds::RowEquipCountCap);
	checkf(InsuredEquipmentIds.Num() <= CountCap,
		TEXT("[Anjiao] API-DUN-001: insured count %d exceeds cap %d."), InsuredEquipmentIds.Num(), CountCap);
	if (InsuredEquipmentIds.Num() > CountCap)
	{
		Out.ReasonRowId = AnjiaoDunCfgIds::DunReasonTooManyInsured;
		return Out;
	}
	// 登记件须实存装备实例号（不存在 ⇒ 断言整批拒绝）。
	for (int64 Id : InsuredEquipmentIds)
	{
		const bool bExists = Item->GetItemInstances().Instances.ContainsByPredicate(
			[Id](const FAnjiaoItemEntry& E) { return E.InstanceId == Id; });
		checkf(bExists, TEXT("[Anjiao] API-DUN-001: insured instance %lld not found."), Id);
		if (!bExists)
		{
			Out.ReasonRowId = AnjiaoDunCfgIds::DunReasonTooManyInsured;
			return Out;
		}
	}

	// 固定保费报价（窗口内 300 否则 200）；金币不足 ⇒ 拒绝零副作用（不静默免票）。
	const FAnjiaoInsuranceQuote Quote = QuoteInsurance(InsuredEquipmentIds.Num());
	if (GoldBalanceOf() < Quote.FixedPart)
	{
		Out.ReasonRowId = AnjiaoDunCfgIds::DunReasonInsufficientGold;
		return Out;
	}

	// 掷种子（GENERATION 域，INV-01）→ 写实例 → 扣固定保费 → 登记装备险 → 发沿 → 存档请求。
	FAnjiaoDiceExpr SeedExpr;
	SeedExpr.Count = 1;
	SeedExpr.Faces = 1000000; // 种子骰面数 [技术值]（结构常量非配置行值；大面数降碰撞）。
	const FAnjiaoDiceResult SeedRoll = Dice->Roll(SeedExpr, EAnjiaoRngDomain::GENERATION);
	const int64 Seed = static_cast<int64>(SeedRoll.NaturalValue);

	BuildInstance(Seed);
	if (!Instance.bActive)
	{
		Out.ReasonRowId = AnjiaoDunCfgIds::DunReasonNotActive;
		return Out; // 生成行缺（捕获态）零副作用
	}

	Character->ApplyGoldDelta(-Quote.FixedPart, FName(TEXT("DUN-INSURANCE-FIXED")));
	Insurance.InsuredEquipment.Empty();
	for (int64 Id : InsuredEquipmentIds) { Insurance.InsuredEquipment.Add(Id); }
	Insurance.InsuredCount = InsuredEquipmentIds.Num();

	Out.bSuccess = true;
	Out.InstanceSeed = Seed;
	Out.FixedPremiumPaid = Quote.FixedPart;

	FAnjiaoDunEnteredEvent Event;
	Event.InstanceSeed = Seed;
	Event.AtSimSeconds = Now();
	Event.InsuredCount = Insurance.InsuredCount;
	EnteredSubscribers.Broadcast(Event);

	if (Save != nullptr)
	{
		Save->RequestSave(EAnjiaoSaveTrigger::DUNGEON_ENTER, Now()); // 进出地牢自动存档②（INT-SAVE）。
	}
	return Out;
}

// ============================================================ API-DUN-002 GetDungeonReadout

FAnjiaoDunReadout UAnjiaoDungeonSubsystem::GetDungeonReadout() const
{
	FAnjiaoDunReadout Out;
	Out.bActive = Instance.bActive;
	Out.CurrentLayer = Instance.CurrentLayer;
	Out.ExpeditionStartSimSeconds = Instance.ExpeditionStartSimSeconds;
	if (!Instance.bActive)
	{
		return Out;
	}
	// 四路只组合不造数值（ADR-S-0020 D-2）：各单路读数经权威 API 回读。
	if (Instance.ExpeditionStartSimSeconds >= 0)
	{
		Out.ElapsedGameDays = static_cast<int32>((Now() - Instance.ExpeditionStartSimSeconds) / AnjiaoTimeRules::DayLengthSimSeconds);
	}
	if (Character != nullptr)
	{
		Out.SanityCurrent = Character->GetPressureReadout(EAnjiaoPressureId::SANITY).CurrentValue;
		Out.HungerCurrent = Character->GetPressureReadout(EAnjiaoPressureId::HUNGER).CurrentValue;
	}
	if (Item != nullptr)
	{
		Out.CarriedKg = Item->GetEncumbranceReadout().CarriedKg;
	}
	Out.OpenExitRowIds = OpenExitRowIds();
	Out.bCanExtract = AnjiaoDunRules::CanExtractOf(Instance.bActive, Out.OpenExitRowIds.Num() > 0, IsInCombat());
	return Out;
}

// ============================================================ API-DUN-008 QuoteInsurance

FAnjiaoInsuranceQuote UAnjiaoDungeonSubsystem::QuoteInsurance(int32 InsuredCount) const
{
	checkf(Cfg.bReady, TEXT("[Anjiao] MOD-DUN: config not loaded (LoadDunConfig)."));
	using namespace AnjiaoDunCfgIds;
	FAnjiaoInsuranceQuote Out;
	Out.InsuredCount = InsuredCount;
	Out.bSurchargeActive = IsSurchargeActive();
	Out.FixedPart = AnjiaoDunRules::FixedPremiumOf(
		CfgScalar(RowLifeFixed), CfgScalar(RowLifeSurcharge), Out.bSurchargeActive);
	// 比例部分按预估基数（入场前/报价时基数=0 ⇒ 只报固定；出场结算才按实际带出补收）。
	const double EstBase = 0.0;
	const int32 LifeRatio = CfgScalar(RowLifeRatio);
	const int32 EquipRatio = AnjiaoDunRules::EquipRatioPermilleOf(InsuredCount, CfgScalar(RowEquipRatio1), CfgScalar(RowEquipRatio2));
	Out.RatioPart = AnjiaoDunRules::RatioPremiumOf(EstBase, LifeRatio) + AnjiaoDunRules::RatioPremiumOf(EstBase, EquipRatio);
	Out.TotalPremium = Out.FixedPart + Out.RatioPart;
	return Out;
}

// ============================================================ API-DUN-005 SettleInsurance

FAnjiaoInsuranceSettleOutcome UAnjiaoDungeonSubsystem::SettleInsurance()
{
	checkf(Cfg.bReady, TEXT("[Anjiao] MOD-DUN: config not loaded (LoadDunConfig)."));
	checkf(Character != nullptr, TEXT("[Anjiao] MOD-DUN: character api not bound (D-7)."));
	// 非远征态调 005 ⇒ 断言（撤离/死亡复活时调用，bActive=true）。
	checkf(Instance.bActive, TEXT("[Anjiao] API-DUN-005: SettleInsurance called while not active."));

	FAnjiaoInsuranceSettleOutcome Out;
	if (!Instance.bActive || Character == nullptr) { return Out; } // 捕获态守卫

	using namespace AnjiaoDunCfgIds;
	// 收益基数 = 实际带出基准价值（撤离时 bDeathNotCarried=false；死亡复活由 ResolveDeath 传 true 另算）。
	Out.CarriedBaseValue = CarriedBaseValueOf(false);
	const int32 LifeRatio = CfgScalar(RowLifeRatio);
	const int32 EquipRatio = AnjiaoDunRules::EquipRatioPermilleOf(Insurance.InsuredCount, CfgScalar(RowEquipRatio1), CfgScalar(RowEquipRatio2));
	Out.LifePremium = AnjiaoDunRules::RatioPremiumOf(Out.CarriedBaseValue, LifeRatio);
	Out.EquipPremium = AnjiaoDunRules::RatioPremiumOf(Out.CarriedBaseValue, EquipRatio);
	const double TotalRatio = Out.LifePremium + Out.EquipPremium;

	// 金币不足扣比例 ⇒ 失败报号（不静默欠费；固定部分入场已收）。
	if (GoldBalanceOf() < TotalRatio)
	{
		Out.bSuccess = false;
		return Out;
	}
	if (TotalRatio > 0.0)
	{
		Character->ApplyGoldDelta(-TotalRatio, FName(TEXT("DUN-INSURANCE-RATIO")));
	}
	Out.GoldDelta = -TotalRatio;
	Out.KeptEquipment = Insurance.InsuredEquipment; // 参保装备保留。
	Out.bSuccess = true;
	// 清登记（出场结算后；同一远征只结算一次由 SEQ-EXTRACT 守卫）。
	Insurance.InsuredEquipment.Empty();
	Insurance.InsuredCount = 0;
	return Out;
}

// ============================================================ API-DUN-003 Extract

FAnjiaoDunExtractOutcome UAnjiaoDungeonSubsystem::Extract()
{
	checkf(Cfg.bReady, TEXT("[Anjiao] MOD-DUN: config not loaded (LoadDunConfig)."));
	FAnjiaoDunExtractOutcome Out;
	if (!Instance.bActive)
	{
		Out.ReasonRowId = AnjiaoDunCfgIds::DunReasonNotActive;
		return Out;
	}
	const TArray<FName> OpenExits = OpenExitRowIds();
	if (OpenExits.Num() == 0)
	{
		Out.ReasonRowId = AnjiaoDunCfgIds::DunReasonNoOpenExit;
		return Out; // 无开放撤离点 ⇒ 失败零副作用（远征继续）
	}
	if (IsInCombat())
	{
		Out.ReasonRowId = AnjiaoDunCfgIds::DunReasonInCombat;
		return Out; // 战斗态 ⇒ 失败零副作用
	}

	// 保留全部已带出（已在 RUN-INVENTORY，无需移动）→ 结算保险比例 → 清实例 → 发沿 → 存档请求。
	Out.ExitRowId = OpenExits[0];
	Out.Insurance = SettleInsurance();
	// 保险结算失败 ⇒ 链不回滚、报号（存档点唯一一致点，SEQ-EXTRACT §3）；仍清实例撤离。
	Out.KeptCount = Item ? Item->GetItemInstances().Instances.Num() : 0;
	ClearInstance();
	Out.bSuccess = true;

	FAnjiaoDunExtractedEvent Event;
	Event.ExitRowId = Out.ExitRowId;
	Event.AtSimSeconds = Now();
	Event.KeptCount = Out.KeptCount;
	ExtractedSubscribers.Broadcast(Event);

	if (Save != nullptr)
	{
		Save->RequestSave(EAnjiaoSaveTrigger::DUNGEON_LEAVE, Now());
	}
	return Out;
}

// ============================================================ API-DUN-006 ConsumeLoot

FAnjiaoLootOutcome UAnjiaoDungeonSubsystem::ConsumeLoot(FName CreatureRowId, FName NodeKey)
{
	checkf(Cfg.bReady, TEXT("[Anjiao] MOD-DUN: config not loaded (LoadDunConfig)."));
	checkf(Item != nullptr && Dice != nullptr && Content != nullptr,
		TEXT("[Anjiao] MOD-DUN: item/dice/content api not bound (D-7)."));
	FAnjiaoLootOutcome Out;
	if (!Instance.bActive)
	{
		return Out; // 非远征态 ⇒ 空集（合法）
	}
	// NodeKey 已耗尽 ⇒ 短路返回空（不补刷，ExhaustedNodes 只增不减）。
	if (Instance.ExhaustedNodes.Contains(NodeKey))
	{
		return Out;
	}
	const FAnjiaoCreatureRow* Creature = RequireCreatureRow(CreatureRowId);
	if (Creature == nullptr || Item == nullptr || Dice == nullptr) { return Out; } // 捕获态守卫

	// 读 Drops（唯一数值源 24-equip-item §4.6）→ 逐条经 API-CHT-DIE LOOT 域掷骰 → 命中入包。
	for (const FAnjiaoDropEntry& Drop : Creature->Drops)
	{
		// 概率段是骰子表达式（d100≤N，100% 必掉）；Chance.Count=0 ⇒ 必掉（无骰）。
		bool bHit = true;
		if (Drop.Chance.Count > 0 && Drop.Chance.Faces >= 2)
		{
			const FAnjiaoDiceResult Roll = Dice->Roll(Drop.Chance, EAnjiaoRngDomain::LOOT);
			// d100≤N：NaturalValue ≤ 阈值（Modifier 承载阈值 N，负值表示 ≤）；必掉面数=100 且阈值≥100。
			// 约定：Chance.Modifier = 阈值 N（d100≤N）；NaturalValue ≤ N 命中。
			bHit = Roll.NaturalValue <= Drop.Chance.Modifier;
		}
		if (!bHit || Drop.Count < 1)
		{
			continue;
		}
		const FAnjiaoItemRow* ItemRow = Content->FindItemRow(Drop.ItemRowId);
		if (ItemRow == nullptr)
		{
			continue; // 缺行跳过（内容批 ⛔OPEN-0008；不猜值）
		}
		// 唯一装备去重（AcquiredUniqueRowIds writer MOD-ITEM；本宿主经物品接口只读守卫，全存档限 1 件）。
		if (ItemRow->Rarity == EAnjiaoRarity::UNIQUE && Item->GetAcquiredUniqueRowIds().Contains(Drop.ItemRowId))
		{
			continue;
		}
		checkf(!BackpackContainer.IsNone(), TEXT("[Anjiao] API-DUN-006: backpack container not set (D-7)."));
		const int64 NewId = Item->AcquireItem(Drop.ItemRowId, Drop.Count, ItemRow->Quality, BackpackContainer);
		if (NewId != 0)
		{
			FAnjiaoItemAmount Amount;
			Amount.ItemRowId = Drop.ItemRowId;
			Amount.Count = Drop.Count;
			Out.Granted.Add(Amount);
		}
	}
	// 推进耗尽集（只增不减；不补刷）。
	Instance.ExhaustedNodes.Add(NodeKey);
	Out.ExhaustedNodes.Add(NodeKey);
	// 房间清理推进（搜刮点所在房间标记已清；首通判定输入）。
	for (FAnjiaoDunRoom& Room : Instance.RoomAssembly)
	{
		if (Room.RoomRowId == NodeKey)
		{
			Room.bCleared = true;
		}
	}
	return Out;
}

// ============================================================ API-DUN-007 RegisterFirstClear

bool UAnjiaoDungeonSubsystem::RegisterFirstClear(FName LayerKey)
{
	checkf(Cfg.bReady, TEXT("[Anjiao] MOD-DUN: config not loaded (LoadDunConfig)."));
	checkf(!LayerKey.IsNone(), TEXT("[Anjiao] API-DUN-007: LayerKey required."));
	if (!Instance.bActive || LayerKey.IsNone())
	{
		return false;
	}
	// 幂等：键已在集内 ⇒ 零授予零写入返回 false。
	if (DungeonFirstClearKeys.Contains(LayerKey))
	{
		return false;
	}
	// 该层房间全清（含层底守门人）才授。
	if (!IsLayerCleared(Instance.CurrentLayer))
	{
		return false;
	}
	checkf(Cls != nullptr, TEXT("[Anjiao] MOD-DUN: cls api not bound for first clear XP (D-7)."));
	if (Cls == nullptr) { return false; }
	// 一次性 XP 经 API-CLS-002 GrantXpOnce（幂等；OnceXpKeys 同源对账）。
	const FAnjiaoXpGrantOutcome XpOut = Cls->GrantXpOnce(AnjiaoDunCfgIds::XpSrcLayerFirst, LayerKey);
	DungeonFirstClearKeys.Add(LayerKey);
	return !XpOut.bAlreadyGranted;
}

// ============================================================ API-DUN-004 ResolveDeath

void UAnjiaoDungeonSubsystem::OnHpZeroCrossed(const FAnjiaoHpZeroCrossEvent& Event)
{
	// 只处理本角色 TO_ZERO 沿（第一层防死结界已由法术侧在归零瞬间拦截，本宿主只处理「已确认死亡」）。
	if (Event.Direction != EAnjiaoHpCrossDirection::TO_ZERO)
	{
		return;
	}
	if (Event.TargetRowId != CharacterRowId || Event.TargetInstanceId != CharacterInstanceId)
	{
		return;
	}
	if (!Instance.bActive || bDeathPending)
	{
		return; // 非远征态死亡不归本模块；同一沿只处理一次（I-5）。
	}
	bDeathPending = true;

	// 硬核：自动处置（复活/终结，无选择）；简单：待 ResolveDeath(Choice) 由 UI 意图递入（SEQ-EXTRACT E9）。
	const bool bHardcore = (Save != nullptr)
		? (Save->GetCurrentDifficulty() == EAnjiaoDifficulty::HARDCORE)
		: true; // 存档会话未绑定保守硬核。
	if (bHardcore)
	{
		FAnjiaoDeathOutcome Out;
		ResolveHardcoreDeath(Out);
		bDeathPending = false;
	}
	// 简单模式：bDeathPending 保持 true，等 ResolveDeath(Choice) 消费（UI 三选一意图）。
}

void UAnjiaoDungeonSubsystem::DropUninsuredLoot(FAnjiaoDeathOutcome& Out)
{
	// 丢失未带出/未参保战利品（经 API-ITEM-002）；参保装备保留（InsuredEquipment）。
	if (Item == nullptr) { return; }
	TArray<int64> ToDrop;
	for (const FAnjiaoItemEntry& Entry : Item->GetItemInstances().Instances)
	{
		if (!Insurance.InsuredEquipment.Contains(Entry.InstanceId))
		{
			ToDrop.Add(Entry.InstanceId);
		}
	}
	// 遍历中禁改数组（先收集再移除，C9 教训）。
	for (int64 Id : ToDrop)
	{
		const FAnjiaoItemEntry* Entry = Item->GetItemInstances().Instances.FindByPredicate(
			[Id](const FAnjiaoItemEntry& E) { return E.InstanceId == Id; });
		if (Entry != nullptr)
		{
			Item->RemoveItem(Id, Entry->Quantity, FName(TEXT("DUN-DEATH-DROP")));
			Out.LostItems.Add(Id);
		}
	}
}

void UAnjiaoDungeonSubsystem::ResolveHardcoreDeath(FAnjiaoDeathOutcome& Out)
{
	checkf(Character != nullptr && Damageable != nullptr,
		TEXT("[Anjiao] MOD-DUN: character/damageable api not bound (D-7)."));
	// 生命险已买（本次远征入场即买，bActive=true 蕴含已买）⇒ 魔法矩阵复活。
	// 复活：HP 回满（API-CHT-005 治疗侧，INV-02）+ 保险结算（未带出=0/固定不退）+ 涨价窗口 + 丢未参保。
	const int32 MaxHp = Damageable->GetMaxHp();
	const int32 CurHp = Damageable->GetCurrentHp();
	Damageable->ApplyHpDelta(MaxHp - CurHp, FName(TEXT("DUN-REVIVE")));
	Out.bRevived = true;

	// 保险结算（死亡未带出=0 ⇒ 比例部分 0；固定不退）。
	FAnjiaoInsuranceSettleOutcome Ins;
	Ins.CarriedBaseValue = 0.0; // 死亡未带出。
	Ins.LifePremium = 0.0;
	Ins.EquipPremium = 0.0;
	Ins.KeptEquipment = Insurance.InsuredEquipment;
	Ins.bSuccess = true;
	Insurance.InsuredEquipment.Empty();
	Insurance.InsuredCount = 0;

	// 涨价窗口（now + 2 游戏日，经 API-WRL-007 换算；窗口内再死刷新）。
	const int32 WindowDays = CfgScalar(AnjiaoDunCfgIds::RowLifeWindow);
	Insurance.DeathSurchargeDeadlineSimSeconds = Now() + static_cast<int64>(WindowDays) * AnjiaoTimeRules::DayLengthSimSeconds;

	// 丢未参保战利品（参保保留）。
	DropUninsuredLoot(Out);
	ClearInstance();

	FAnjiaoDunDeathEvent Event;
	Event.Choice = EAnjiaoDeathChoice::LOAD_RECENT; // 硬核忽略 Choice。
	Event.bRevived = true;
	Event.bTerminated = false;
	Event.AtSimSeconds = Now();
	DeathSubscribers.Broadcast(Event);
}

void UAnjiaoDungeonSubsystem::ResubscribeCharacterEvents()
{
	// C12：角色就位后重订阅死亡沿（幂等；先撤旧句柄再订阅，与生产 LoadDunConfig 同路径）。
	if (Damageable != nullptr)
	{
		if (HpZeroCrossedHandle.IsValid()) { Damageable->OnHpZeroCrossed().Remove(HpZeroCrossedHandle); }
		HpZeroCrossedHandle = Damageable->OnHpZeroCrossed().AddUObject(this, &UAnjiaoDungeonSubsystem::OnHpZeroCrossed);
	}
}

FAnjiaoDeathOutcome UAnjiaoDungeonSubsystem::ResolveDeath(EAnjiaoDeathChoice Choice)
{
	checkf(Cfg.bReady, TEXT("[Anjiao] MOD-DUN: config not loaded (LoadDunConfig)."));
	checkf(Character != nullptr && Damageable != nullptr,
		TEXT("[Anjiao] MOD-DUN: character/damageable api not bound (D-7)."));
	FAnjiaoDeathOutcome Out;
	Out.Choice = Choice;

	const bool bHardcore = (Save != nullptr)
		? (Save->GetCurrentDifficulty() == EAnjiaoDifficulty::HARDCORE)
		: true;

	if (bHardcore)
	{
		// 硬核忽略 Choice：生命险已买⇒复活；耗尽/未买⇒终结（第三层硬核禁用，OPEN-0015 ✅）。
		// 本批入场即买生命险（bActive 蕴含已买）⇒ 复活链；「耗尽」语义归内容批（生命险次数轴未立项）。
		ResolveHardcoreDeath(Out);
		bDeathPending = false;
		return Out;
	}

	// 简单模式三选一（↑ 需/11-world §6.2.3）。
	if (Choice == EAnjiaoDeathChoice::LOAD_RECENT)
	{
		// 读最近自动档（API-SAV-004；失败回退 .bak 再试，仍失败拒载报号）。
		if (Save != nullptr)
		{
			const int32 RecentSlot = Save->GetMostRecentAutoSlotId();
			if (RecentSlot > 0)
			{
				Save->LoadSlot(RecentSlot);
			}
		}
		Out.bRevived = true; // 读档回到上次自动存档点。
	}
	else if (Choice == EAnjiaoDeathChoice::CONTINUE_IN_PLACE)
	{
		// HP 回满（API-CHT-005）+ 扣递增%金币（API-CHR-015）+ 随机丢 1 件背包物品（API-CHT-DIE SAMPLING + API-ITEM-002）。
		const int32 MaxHp = Damageable->GetMaxHp();
		const int32 CurHp = Damageable->GetCurrentHp();
		Damageable->ApplyHpDelta(MaxHp - CurHp, FName(TEXT("DUN-CONTINUE")));

		// 递增惩罚（基础 20% + 步长 10% × 已死亡次数；计数事实落 RUN-DUN-INSURANCE）。
		const int32 BasePermille = CfgScalar(AnjiaoDunCfgIds::RowDeathPenaltyBase);
		const int32 StepPermille = CfgScalar(AnjiaoDunCfgIds::RowDeathPenaltyStep);
		const int32 PenaltyPermille = AnjiaoDunRules::DeathPenaltyPermilleOf(BasePermille, StepPermille, Insurance.SimpleDeathCount);
		const double Penalty = FMath::FloorToDouble(GoldBalanceOf() * PenaltyPermille / 1000.0);
		if (Penalty > 0.0)
		{
			Character->ApplyGoldDelta(-Penalty, FName(TEXT("DUN-DEATH-PENALTY")));
		}
		Out.GoldPenalty = Penalty;
		Insurance.SimpleDeathCount++; // 递增计数事实（只增不减）。

		// 随机丢 1 件背包物品（SAMPLING 域；无物品则跳过）。
		if (Item != nullptr && Dice != nullptr && Item->GetItemInstances().Instances.Num() > 0)
		{
			const int32 Num = Item->GetItemInstances().Instances.Num();
			FAnjiaoDiceExpr PickExpr;
			PickExpr.Count = 1;
			PickExpr.Faces = Num; // dN 选一件（面数=物品件数，结构常量）。
			const FAnjiaoDiceResult Pick = Dice->Roll(PickExpr, EAnjiaoRngDomain::SAMPLING);
			const int32 Index = FMath::Clamp(Pick.NaturalValue - 1, 0, Num - 1);
			const FAnjiaoItemEntry& Entry = Item->GetItemInstances().Instances[Index];
			const int64 DropId = Entry.InstanceId;
			const int32 DropQty = Entry.Quantity;
			Item->RemoveItem(DropId, DropQty, FName(TEXT("DUN-DEATH-RANDOM-DROP")));
			Out.LostItems.Add(DropId);
		}
		Out.bRevived = true;
		// 原地继续不清实例（远征继续；四路压力照常推进）。
	}
	else // RETURN_MENU
	{
		// 回主菜单（存档点一致；C12 世界切换接缝：装配根注入 OpenLevel；未绑定则只发沿 + 存档请求）。
		Out.bRevived = false;
		if (Save != nullptr)
		{
			Save->RequestSave(EAnjiaoSaveTrigger::DUNGEON_LEAVE, Now());
		}
		if (ReturnMenuFn.IsSet())
		{
			ReturnMenuFn();
		}
	}

	bDeathPending = false;
	FAnjiaoDunDeathEvent Event;
	Event.Choice = Choice;
	Event.bRevived = Out.bRevived;
	Event.bTerminated = Out.bTerminated;
	Event.AtSimSeconds = Now();
	DeathSubscribers.Broadcast(Event);
	return Out;
}

// ============================================================ C7 存档采集/恢复

void UAnjiaoDungeonSubsystem::ExportState(FAnjiaoDunInstance& OutInstance,
	FAnjiaoDunInsurance& OutInsurance, TArray<FName>& OutFirstClearKeys, int32& OutWhaleCount) const
{
	OutInstance = Instance;       // 值拷贝（派生量零入档：只有层序/房间/耗尽集/撤离点/入场时刻事实）。
	OutInsurance = Insurance;
	OutFirstClearKeys = DungeonFirstClearKeys; // 唯一性面的 MOD-DUN 份（首通/鲸尸）。
	OutWhaleCount = WhaleEventCount;
}

void UAnjiaoDungeonSubsystem::ImportState(FAnjiaoDunInstance&& InInstance,
	FAnjiaoDunInsurance&& InInsurance, TArray<FName>&& InFirstClearKeys, int32 InWhaleCount)
{
	Instance = MoveTemp(InInstance);
	Insurance = MoveTemp(InInsurance);
	DungeonFirstClearKeys = MoveTemp(InFirstClearKeys);
	WhaleEventCount = InWhaleCount;
	// 读档不结算（I-8）：死亡沿幂等守卫重置；派生量（四路压力/保费/可否撤离）读档后现算。
	bDeathPending = false;
}

// ============================================================ 测试夹具

#if WITH_DEV_AUTOMATION_TESTS
void UAnjiaoDungeonSubsystem::InitializeWithConfigForTest(FAnjiaoDunCfgView&& View,
	UAnjiaoClockSubsystem* InClock, const IAnjiaoContentApi* InContent)
{
	Clock = InClock;
	Content = InContent;
	// 走同一条成型/断言路径（BuildDunConfigView），不是第二套加载器。
	TMap<FName, FAnjiaoDunCfgRow> Rows = View.Rows;
	BuildDunConfigView(Rows, Cfg);
	// 订阅死亡沿（与生产 LoadDunConfig 同路径；夹具上游已注入）。
	if (Damageable != nullptr)
	{
		HpZeroCrossedHandle = Damageable->OnHpZeroCrossed().AddUObject(this, &UAnjiaoDungeonSubsystem::OnHpZeroCrossed);
	}
}
#endif