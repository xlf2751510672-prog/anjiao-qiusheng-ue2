// Anjiao · UAnjiaoSaveWorldBridge 实现（C7；IAnjiaoSaveBridge 的 Sim 侧）。
// 机械搬运面：零规则/零数值/零派生量计算（D-1/I-5）。收面只读值拷贝；回填各 writer 写自己那份（L8）。
// 发号器/随机流水逐字恢复（D-10）；读档不结算（I-8）。#13~#21 无 writer 宿主的面填声明零值/留接缝（L3）。
#include "Save/AnjiaoSaveWorldBridge.h"
#include "World/AnjiaoClockSubsystem.h"
#include "World/AnjiaoWorldIndexSubsystem.h"
#include "Character/AnjiaoPressureTickService.h"
#include "Character/AnjiaoCharacterComponent.h"
#include "Item/AnjiaoItemSubsystem.h"
#include "Combat/AnjiaoCombatSubsystem.h"
#include "Input/AnjiaoActionGateSubsystem.h"
#include "Progression/AnjiaoProgressionComponent.h"
#include "Facility/AnjiaoFacilitySubsystem.h"
#include "Food/AnjiaoFoodSubsystem.h"
#include "Eco/AnjiaoEcoSubsystem.h"
#include "Magic/AnjiaoMagicSubsystem.h"
#include "Dungeon/AnjiaoDungeonSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

// ============================================================ 宿主生命周期

bool UAnjiaoSaveWorldBridge::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE || WorldType == EWorldType::Editor;
}

void UAnjiaoSaveWorldBridge::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	// 收集本世界各 writer 宿主（时钟是进程级，经 GameInstance 取）。
	if (UGameInstance* GI = World->GetGameInstance())
	{
		Clock = GI->GetSubsystem<UAnjiaoClockSubsystem>();
	}
	Pressure = World->GetSubsystem<UAnjiaoPressureTickService>();
	Item = World->GetSubsystem<UAnjiaoItemSubsystem>();
	Combat = World->GetSubsystem<UAnjiaoCombatSubsystem>();
	WorldIndex = World->GetSubsystem<UAnjiaoWorldIndexSubsystem>();
	ActionGate = World->GetSubsystem<UAnjiaoActionGateSubsystem>(); // C8 #17 SEC-INP
	Facility = World->GetSubsystem<UAnjiaoFacilitySubsystem>(); // C9 #13 SEC-FACILITY
	Food = World->GetSubsystem<UAnjiaoFoodSubsystem>();         // C9 #14 SEC-FOOD
	Eco = World->GetSubsystem<UAnjiaoEcoSubsystem>();           // C10 #15 RUN-ECO-POPULATION
	Magic = World->GetSubsystem<UAnjiaoMagicSubsystem>();       // C10 #18 SEC-MGC
	Dungeon = World->GetSubsystem<UAnjiaoDungeonSubsystem>();   // C11 #20 SEC-UNIQUE 首通鲸尸 / #21 SEC-DUN
	// C8 #16 SEC-CLS：成长组件是 Actor 级，经主角色取（创建链 B15 生成时标记 bPrimary）。
	if (UAnjiaoPressureTickService* P = Pressure.Get())
	{
		if (UAnjiaoCharacterComponent* Char = P->GetPrimaryCharacter())
		{
			Progression = Char->GetOwner()->FindComponentByClass<UAnjiaoProgressionComponent>();
		}
	}
}

void UAnjiaoSaveWorldBridge::Deinitialize()
{
	Clock = nullptr;
	Pressure = nullptr;
	Item = nullptr;
	Combat = nullptr;
	WorldIndex = nullptr;
	ActionGate = nullptr;
	Progression = nullptr;
	Facility = nullptr;
	Food = nullptr;
	Eco = nullptr;
	Magic = nullptr;
	Dungeon = nullptr;
	Super::Deinitialize();
}

// ============================================================ 成长组件懒取（第五十九批读档同路修复）

UAnjiaoProgressionComponent* UAnjiaoSaveWorldBridge::ProgressionNow() const
{
	// Initialize 时角色未就位 ⇒ 缓存为空；收面/回填时经主角色补取。
	// 读档重建新 Pawn 后旧组件失效 ⇒ 缓存失效也重取（不缓死）。
	if (UAnjiaoProgressionComponent* Cached = Progression.Get())
	{
		return Cached;
	}
	if (UAnjiaoPressureTickService* P = Pressure.Get())
	{
		if (UAnjiaoCharacterComponent* Char = P->GetPrimaryCharacter())
		{
			// 测试夹具角色可能 NewObject 直构、无 Actor 宿主 ⇒ GetOwner 空守卫（生产 Pawn 必有宿主）。
			if (AActor* Owner = Char->GetOwner())
			{
				return Owner->FindComponentByClass<UAnjiaoProgressionComponent>();
			}
		}
	}
	return nullptr;
}

// ============================================================ CollectSlot（W5 收面，只读）

void UAnjiaoSaveWorldBridge::CollectSlot(FAnjiaoSaveSlot& OutSlot, bool& bOutHasWorld) const
{
	bOutHasWorld = (GetWorld() != nullptr);

	// #1 SEC-CLOCK + #2 SEC-EXPIRY（进程级时钟；跨 World 不销毁）。
	if (UAnjiaoClockSubsystem* C = Clock.Get())
	{
		OutSlot.Clock = C->GetGameClock();
		OutSlot.ExpiryQueue = C->GetExpiryQueue();
	}

	// #3 SEC-CHR-ATTR + #4 SEC-CHR-PRESSURE（角色面经压力服务取主角色）。
	if (UAnjiaoPressureTickService* P = Pressure.Get())
	{
		if (UAnjiaoCharacterComponent* Char = P->GetPrimaryCharacter())
		{
			OutSlot.CharacterAttributes = Char->GetAttributes();
			OutSlot.Pressures = Char->GetPressures();
		}
	}

	// #5 SEC-RNG + #6 SEC-VITALS + #7 SEC-MITIGATION（战斗子系统）。
	if (UAnjiaoCombatSubsystem* Cbt = Combat.Get())
	{
		OutSlot.RngStreams = Cbt->GetRngStreams();
		Cbt->CollectVitalsAndMitigations(OutSlot.Vitals, OutSlot.Mitigations);
	}

	// #8~#12 SEC-ITEM/INVENTORY/EQUIPPED/SPOILAGE/PRESET（物品子系统五面）。
	if (UAnjiaoItemSubsystem* It = Item.Get())
	{
		It->ExportState(OutSlot.ItemInstances, OutSlot.Inventory, OutSlot.Equipped, OutSlot.Spoilage, OutSlot.ItemPresets);
	}

	// #15 SEC-WORLD 的 RUN-WORLD-STATE（已探索区块，writer MOD-WRL，经世界索引）。
	if (UAnjiaoWorldIndexSubsystem* WI = WorldIndex.Get())
	{
		OutSlot.WorldState.ExploredChunks = WI->GetExploredChunks();
	}

	// #16 SEC-CLS（成长面，C8 MOD-CLS；经主角色成长组件懒取）。
	if (UAnjiaoProgressionComponent* Prog = ProgressionNow())
	{
		OutSlot.ClsProgression = Prog->GetProgression();
	}

	// #17 SEC-INP（门控面，C8 MOD-INP；World 级门控子系统）。
	if (UAnjiaoActionGateSubsystem* G = ActionGate.Get())
	{
		OutSlot.InpActionGate = G->GetGate();
	}

	// #13 SEC-FACILITY（设施四面 + 发号器，C9 MOD-BLD）。
	if (UAnjiaoFacilitySubsystem* Fac = Facility.Get())
	{
		Fac->ExportState(OutSlot.FacilityInstances, OutSlot.FacilitySlots, OutSlot.FacilityWear, OutSlot.FacilityStorage);
	}

	// #14 SEC-FOOD（出锅槽 + 单调计数，C9 MOD-FOOD）。
	if (UAnjiaoFoodSubsystem* Fd = Food.Get())
	{
		Fd->ExportState(OutSlot.CraftSlots, OutSlot.FoodMonotony);
	}

	// #15 RUN-ECO-POPULATION（种群 + 采集节点，C10 MOD-ECO）。
	if (UAnjiaoEcoSubsystem* Ec = Eco.Get())
	{
		Ec->ExportState(OutSlot.EcoPopulation);
	}

	// #18 SEC-MGC（法术位 + 增益位，C10 MOD-MGC；一面两节点）。
	if (UAnjiaoMagicSubsystem* Mg = Magic.Get())
	{
		Mg->ExportState(OutSlot.SpellSlots, OutSlot.BuffSlots);
	}

	// #19 SEC-ECON（🧊 C11 冻结保留）：MOD-ECON 定价/交易全派生零 RUN 态，关系面落盘值中立
	// （好感 2/欠费 0/账单哨兵/各键集空，由 MOD-SAV 迁移盖章）；本桥不采集（冻结面零代码，ADR-S-0019 D-1）。

	// #21 SEC-DUN（实例 + 保险，C11 MOD-DUN）+ #20 SEC-UNIQUE 的 MOD-DUN 份（首通/鲸尸）。
	if (UAnjiaoDungeonSubsystem* Dun = Dungeon.Get())
	{
		Dun->ExportState(OutSlot.DunInstance, OutSlot.DunInsurance,
			OutSlot.UniqueMarks.DungeonFirstClearKeys, OutSlot.UniqueMarks.WhaleEventCount);
	}
	// #20 SEC-UNIQUE 的 MOD-ITEM 份（唯一清单 AcquiredUniqueRowIds，writer MOD-ITEM；一面两 writer 分字段）。
	if (UAnjiaoItemSubsystem* It = Item.Get())
	{
		It->ExportUniqueMarks(OutSlot.UniqueMarks.AcquiredUniqueRowIds);
	}
	// header 由 MOD-SAV 另行盖章（本桥不碰 header）。
}

// ============================================================ RestoreSlot（L8/L9 回填，各 writer 写自己那份）

bool UAnjiaoSaveWorldBridge::RestoreSlot(const FAnjiaoSaveSlot& InSlot)
{
	// #1/#2：时钟与到期队列逐字恢复（读档不结算，I-8）。
	if (UAnjiaoClockSubsystem* C = Clock.Get())
	{
		C->RestoreFromSave(InSlot.Clock.SimSeconds, InSlot.ExpiryQueue);
	}

	// #3/#4：角色面回填（派生量零回填，读档后现算）。
	if (UAnjiaoPressureTickService* P = Pressure.Get())
	{
		if (UAnjiaoCharacterComponent* Char = P->GetPrimaryCharacter())
		{
			Char->RestoreFromSave(InSlot.CharacterAttributes, InSlot.Pressures);
		}
	}

	// #5/#6/#7：随机流逐字恢复 + 逐实体面回填（行 ID 悬空 ⇒ false）。
	if (UAnjiaoCombatSubsystem* Cbt = Combat.Get())
	{
		if (!Cbt->RestoreFromSave(InSlot.RngStreams, InSlot.Vitals, InSlot.Mitigations))
		{
			return false;
		}
	}

	// #8~#12：物品五面回填（发号器逐字恢复，禁重算）。
	if (UAnjiaoItemSubsystem* It = Item.Get())
	{
		FAnjiaoItemInstances Inst = InSlot.ItemInstances;
		FAnjiaoInventory Inv = InSlot.Inventory;
		FAnjiaoEquipped Eq = InSlot.Equipped;
		FAnjiaoSpoilageBindings Sp = InSlot.Spoilage;
		FAnjiaoItemPresets Pr = InSlot.ItemPresets;
		It->ImportState(MoveTemp(Inst), MoveTemp(Inv), MoveTemp(Eq), MoveTemp(Sp), MoveTemp(Pr));
	}

	// #15 RUN-WORLD-STATE：已探索区块回填（writer MOD-WRL）。
	if (UAnjiaoWorldIndexSubsystem* WI = WorldIndex.Get())
	{
		for (const FAnjiaoChunkKey& Chunk : InSlot.WorldState.ExploredChunks)
		{
			WI->MarkChunkExplored(Chunk);
		}
	}

	// #16 SEC-CLS：成长面回填（派生量零回填，读档后现算；OnceXpKeys/FeatureUses 逐字恢复）。
	if (UAnjiaoProgressionComponent* Prog = ProgressionNow())
	{
		Prog->RestoreFromSave(InSlot.ClsProgression);
	}

	// #17 SEC-INP：门控面回填（读档后从 IDLE 起；冷却截止逐字恢复；战斗态由锚点现算）。
	if (UAnjiaoActionGateSubsystem* G = ActionGate.Get())
	{
		G->RestoreFromSave(InSlot.InpActionGate);
	}

	// #13 SEC-FACILITY：设施四面回填（发号器逐字恢复禁重算；派生量零回填，读档后现算）。
	if (UAnjiaoFacilitySubsystem* Fac = Facility.Get())
	{
		FAnjiaoFacilityInstances FacInst = InSlot.FacilityInstances;
		FAnjiaoFacilitySlots FacSlots = InSlot.FacilitySlots;
		FAnjiaoFacilityWear FacWear = InSlot.FacilityWear;
		FAnjiaoFacilityStorage FacStorage = InSlot.FacilityStorage;
		Fac->ImportState(MoveTemp(FacInst), MoveTemp(FacSlots), MoveTemp(FacWear), MoveTemp(FacStorage));
	}

	// #14 SEC-FOOD：出锅槽 + 单调计数回填（派生量零回填；撑胀窗口由单调计数现算重建）。
	if (UAnjiaoFoodSubsystem* Fd = Food.Get())
	{
		FAnjiaoCraftSlots CraftSlots = InSlot.CraftSlots;
		FAnjiaoFoodMonotony FoodMonotony = InSlot.FoodMonotony;
		Fd->ImportState(MoveTemp(CraftSlots), MoveTemp(FoodMonotony));
	}

	// #15 RUN-ECO-POPULATION：种群 + 采集节点回填（派生量零回填，读档后现算）。
	if (UAnjiaoEcoSubsystem* Ec = Eco.Get())
	{
		FAnjiaoEcoPopulation EcoPop = InSlot.EcoPopulation;
		Ec->ImportState(MoveTemp(EcoPop));
	}

	// #18 SEC-MGC：法术位 + 增益位回填（存已用派生剩余；到期项索引由队列重建）。
	if (UAnjiaoMagicSubsystem* Mg = Magic.Get())
	{
		FAnjiaoSpellSlots Slots = InSlot.SpellSlots;
		FAnjiaoBuffSlots Buffs = InSlot.BuffSlots;
		Mg->ImportState(MoveTemp(Slots), MoveTemp(Buffs));
	}

	// #19 SEC-ECON（🧊 C11 冻结保留）：关系面落盘值中立，MOD-ECON 零 RUN 态 ⇒ 无回填（冻结面零代码）。

	// #21 SEC-DUN + #20 SEC-UNIQUE 的 MOD-DUN 份（首通/鲸尸）回填。
	if (UAnjiaoDungeonSubsystem* Dun = Dungeon.Get())
	{
		FAnjiaoDunInstance DunInst = InSlot.DunInstance;
		FAnjiaoDunInsurance DunIns = InSlot.DunInsurance;
		TArray<FName> FirstClearKeys = InSlot.UniqueMarks.DungeonFirstClearKeys;
		Dun->ImportState(MoveTemp(DunInst), MoveTemp(DunIns), MoveTemp(FirstClearKeys), InSlot.UniqueMarks.WhaleEventCount);
	}
	// #20 SEC-UNIQUE 的 MOD-ITEM 份（唯一清单）回填（writer MOD-ITEM，逐字恢复只增不减）。
	if (UAnjiaoItemSubsystem* It = Item.Get())
	{
		TArray<FName> Acquired = InSlot.UniqueMarks.AcquiredUniqueRowIds;
		It->ImportUniqueMarks(MoveTemp(Acquired));
	}
	return true;
}

// ============================================================ ValidateRestored（L10 不变式校验）

bool UAnjiaoSaveWorldBridge::ValidateRestored(const FAnjiaoSaveSlot& InSlot) const
{
	// 行 ID 不悬空：逐实体面的实体必须已登记（RestoreSlot 已校验，此处复核）。
	if (UAnjiaoCombatSubsystem* Cbt = Combat.Get())
	{
		for (const FAnjiaoVitalsEntry& V : InSlot.Vitals)
		{
			if (Cbt->FindDamageable(V.RowId, V.InstanceId) == nullptr)
			{
				UE_LOG(LogTemp, Warning, TEXT("[Anjiao] L10 diag: vitals entity %s#%lld not registered."), *V.RowId.ToString(), V.InstanceId);
				return false;
			}
		}
	}

	// SimSeconds 与到期队列绝对时刻自洽：队列项截止 >= 0（绝对时刻，非负）；
	// CurrentHp 与三压力在域内由各 writer 的 Restore 内含断言（RestoreVitals 越界断言、压力面域校验）。
	for (const FAnjiaoExpiryEntry& Entry : InSlot.ExpiryQueue)
	{
		if (Entry.DeadlineSimSeconds < 0)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Anjiao] L10 diag: expiry deadline negative (%lld)."), Entry.DeadlineSimSeconds);
			return false; // 绝对截止时刻不得为负（哨兵 −1 仅用于面内字段，队列项是真实到期时刻）
		}
	}

	// 发号器自洽：NextInstanceId 必须 > 所有已存实例号（不撞号，D-10）。
	int64 MaxInstance = 0;
	for (const FAnjiaoItemEntry& Entry : InSlot.ItemInstances.Instances)
	{
		MaxInstance = FMath::Max(MaxInstance, Entry.InstanceId);
	}
	if (InSlot.ItemInstances.NextInstanceId <= MaxInstance)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Anjiao] L10 diag: item issuer next=%lld max=%lld."), InSlot.ItemInstances.NextInstanceId, MaxInstance);
		return false; // 发号器未领先最大实例号 ⇒ 读档后会撞号
	}

	// C8 #17 SEC-INP 自洽：读档后无进行中动作（ExecEnd 必为哨兵，战斗中禁止存档）；
	// 冷却截止与锚点是绝对秒（≥ −1 哨兵）；战斗态不落状态位（派生）。
	if (!InSlot.InpActionGate.ActiveActionRowId.IsNone() || InSlot.InpActionGate.ExecEndSimSeconds != -1)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Anjiao] L10 diag: inp gate active=%s execEnd=%lld."),
			*InSlot.InpActionGate.ActiveActionRowId.ToString(), InSlot.InpActionGate.ExecEndSimSeconds);
		return false; // 存档时必为非战斗态 ⇒ 无进行中执行窗口
	}
	for (const TPair<FName, int64>& P : InSlot.InpActionGate.CooldownEndByAction)
	{
		if (P.Value < -1)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Anjiao] L10 diag: cooldown %s end=%lld."), *P.Key.ToString(), P.Value);
			return false; // 冷却截止绝对秒不得越界（−1 = 无限制哨兵）
		}
	}

	// C9 #13 SEC-FACILITY 发号器自洽：NextFacilityInstanceId 必须 > 所有已存设施实例号（不撞号，D-10）。
	int64 MaxFacilityInstance = 0;
	for (const FAnjiaoFacilityEntry& Entry : InSlot.FacilityInstances.Instances)
	{
		MaxFacilityInstance = FMath::Max(MaxFacilityInstance, Entry.FacilityInstanceId);
		if (Entry.BuildDeadlineSimSeconds < -1)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Anjiao] L10 diag: facility build deadline=%lld."), Entry.BuildDeadlineSimSeconds);
			return false; // 在建截止绝对秒不得越界（−1 = 不在建哨兵）
		}
	}
	if (InSlot.FacilityInstances.NextFacilityInstanceId <= MaxFacilityInstance)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Anjiao] L10 diag: facility issuer next=%lld max=%lld."), InSlot.FacilityInstances.NextFacilityInstanceId, MaxFacilityInstance);
		return false; // 发号器未领先最大实例号 ⇒ 读档后会撞号
	}

	// C9 #14 SEC-FOOD 单调计数域校验：次数非负、上次食用时刻非负（绝对秒）。
	for (const TPair<FName, FAnjiaoMonotonyEntry>& Pair : InSlot.FoodMonotony.Entries)
	{
		if (Pair.Value.ConsecutiveCount < 0 || Pair.Value.LastIngestSimSeconds < 0)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Anjiao] L10 diag: monotony %s count=%d last=%lld."),
				*Pair.Key.ToString(), Pair.Value.ConsecutiveCount, Pair.Value.LastIngestSimSeconds);
			return false;
		}
	}

	// C10 #15 RUN-ECO-POPULATION 域校验：种群计数非负、绝对截止秒 ≥ −1 哨兵。
	for (const TPair<FAnjiaoChunkKey, FAnjiaoChunkPopulation>& ChunkPair : InSlot.EcoPopulation.ChunkPopulations)
	{
		for (const TPair<FName, FAnjiaoSpeciesPopulation>& SpeciesPair : ChunkPair.Value.Species)
		{
			const FAnjiaoSpeciesPopulation& Sp = SpeciesPair.Value;
			if (Sp.CurrentCount < 0 || Sp.RespawnDeadlineSimSeconds < -1 || Sp.DepletionEndSimSeconds < -1)
			{
				UE_LOG(LogTemp, Warning, TEXT("[Anjiao] L10 diag: species %s count=%d respawn=%lld depletion=%lld."),
					*SpeciesPair.Key.ToString(), Sp.CurrentCount, Sp.RespawnDeadlineSimSeconds, Sp.DepletionEndSimSeconds);
				return false;
			}
		}
	}

	// C10 #18 SEC-MGC 域校验：已用数非负、增益到期 ≥ −1 哨兵（派生量零入档，GWT-MGC-03）。
	for (const TPair<int32, int32>& SpentPair : InSlot.SpellSlots.SpentSlots)
	{
		if (SpentPair.Key < 1 || SpentPair.Key > 6 || SpentPair.Value < 0)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Anjiao] L10 diag: spell slot circle=%d spent=%d."), SpentPair.Key, SpentPair.Value);
			return false;
		}
	}
	for (const TPair<EAnjiaoBuffSlotKind, FAnjiaoBuffEntry>& BuffPair : InSlot.BuffSlots.SourceSlots)
	{
		if (BuffPair.Value.ExpireSimSeconds < -1)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Anjiao] L10 diag: buff slot expire=%lld."), BuffPair.Value.ExpireSimSeconds);
			return false;
		}
	}
	for (const FAnjiaoBuffEntry& Entry : InSlot.BuffSlots.SpellBuffs)
	{
		if (Entry.ExpireSimSeconds < -1)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Anjiao] L10 diag: spell buff expire=%lld."), Entry.ExpireSimSeconds);
			return false;
		}
	}

	// C11 #21 SEC-DUN 域校验：层序 0–3、入场时刻/涨价窗口 ≥ −1 哨兵、参保件数 0–2 且与登记件长度一致、
	// 死亡递增计数非负（派生量零入档，GWT-DUN-01）。
	if (InSlot.DunInstance.CurrentLayer < 0 || InSlot.DunInstance.CurrentLayer > 3)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Anjiao] L10 diag: dungeon layer=%d."), InSlot.DunInstance.CurrentLayer);
		return false;
	}
	if (InSlot.DunInstance.ExpeditionStartSimSeconds < -1 || InSlot.DunInsurance.DeathSurchargeDeadlineSimSeconds < -1)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Anjiao] L10 diag: dun start=%lld surcharge=%lld."),
			InSlot.DunInstance.ExpeditionStartSimSeconds, InSlot.DunInsurance.DeathSurchargeDeadlineSimSeconds);
		return false;
	}
	if (InSlot.DunInsurance.InsuredCount < 0 || InSlot.DunInsurance.InsuredCount > 2 ||
		InSlot.DunInsurance.InsuredCount != InSlot.DunInsurance.InsuredEquipment.Num())
	{
		UE_LOG(LogTemp, Warning, TEXT("[Anjiao] L10 diag: insured count=%d list=%d."),
			InSlot.DunInsurance.InsuredCount, InSlot.DunInsurance.InsuredEquipment.Num());
		return false; // 参保件数冗余校验（≠ 即断言，72 §2.2）。
	}
	if (InSlot.DunInsurance.SimpleDeathCount < 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Anjiao] L10 diag: simple death count=%d."), InSlot.DunInsurance.SimpleDeathCount);
		return false;
	}
	// C11 #20 SEC-UNIQUE 域校验：鲸尸次数非负（首通键集/唯一清单只增不减，无负值语义）。
	if (InSlot.UniqueMarks.WhaleEventCount < 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Anjiao] L10 diag: whale count=%d."), InSlot.UniqueMarks.WhaleEventCount);
		return false;
	}
	return true;
}

// ============================================================ 测试夹具

#if WITH_DEV_AUTOMATION_TESTS
void UAnjiaoSaveWorldBridge::InitializeForTest(UAnjiaoClockSubsystem* InClock, UAnjiaoPressureTickService* InPressure,
	UAnjiaoItemSubsystem* InItem, UAnjiaoCombatSubsystem* InCombat, UAnjiaoWorldIndexSubsystem* InWorldIndex,
	UAnjiaoActionGateSubsystem* InGate, UAnjiaoProgressionComponent* InProgression,
	UAnjiaoFacilitySubsystem* InFacility, UAnjiaoFoodSubsystem* InFood,
	UAnjiaoEcoSubsystem* InEco, UAnjiaoMagicSubsystem* InMagic, UAnjiaoDungeonSubsystem* InDungeon)
{
	Clock = InClock;
	Pressure = InPressure;
	Item = InItem;
	Combat = InCombat;
	WorldIndex = InWorldIndex;
	ActionGate = InGate;
	Progression = InProgression;
	Facility = InFacility;
	Food = InFood;
	Eco = InEco;
	Magic = InMagic;
	Dungeon = InDungeon;
}
#endif