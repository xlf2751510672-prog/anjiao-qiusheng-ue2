// Anjiao · UAnjiaoItemSubsystem 实现（C6 MOD-ITEM；契约定义体 30-CONTRACT/34，字段 66 §2）。
// 纪律：耐久唯一 writer = ApplyWear（WriteCurrentDura 单点，GWT-ITEM-02）；上限只经 CapacityResolver
// 原样转交（GWT-ITEM-01）；合算全外包（013 只产出贡献项）；零 JOB/零随机/零 SpawnActor/零环境判定。
// 数值一律读 DT_ItemCfg/内容表（GWT-ITEM-03②）；缺行断言报号不猜值（L3）。
#include "Item/AnjiaoItemSubsystem.h"
#include "Item/AnjiaoItemCfgView.h"
#include "Services/AnjiaoItemRules.h"
#include "Data/AnjiaoCheckedTableLoad.h"
#include "Data/AnjiaoContentRows.h"
#include "Character/AnjiaoCharacterComponent.h"
#include "World/AnjiaoClockSubsystem.h"
#include "Engine/World.h"

using namespace AnjiaoItemCfgIds;

namespace
{
	// 枚举 → 档名/槽名（与 DT_ItemCfg 的 Band 列、逐槽明细 FName 约定一致；零反射依赖）。
	FName QualityShortName(EAnjiaoQuality Q)
	{
		switch (Q)
		{
		case EAnjiaoQuality::NORMAL: return FName(TEXT("NORMAL"));
		case EAnjiaoQuality::FINE: return FName(TEXT("FINE"));
		case EAnjiaoQuality::REFINED: return FName(TEXT("REFINED"));
		case EAnjiaoQuality::UNIQUE: return FName(TEXT("UNIQUE"));
		default: return FName(TEXT("NORMAL"));
		}
	}
	FName SlotShortName(EAnjiaoSlot S)
	{
		switch (S)
		{
		case EAnjiaoSlot::HEAD: return FName(TEXT("HEAD"));
		case EAnjiaoSlot::NECK: return FName(TEXT("NECK"));
		case EAnjiaoSlot::CLOAK: return FName(TEXT("CLOAK"));
		case EAnjiaoSlot::BODY: return FName(TEXT("BODY"));
		case EAnjiaoSlot::HANDS: return FName(TEXT("HANDS"));
		case EAnjiaoSlot::FEET: return FName(TEXT("FEET"));
		case EAnjiaoSlot::WAIST: return FName(TEXT("WAIST"));
		case EAnjiaoSlot::RING_L: return FName(TEXT("RING_L"));
		case EAnjiaoSlot::RING_R: return FName(TEXT("RING_R"));
		case EAnjiaoSlot::AMULET: return FName(TEXT("AMULET"));
		case EAnjiaoSlot::MAIN: return FName(TEXT("MAIN"));
		case EAnjiaoSlot::OFF: return FName(TEXT("OFF"));
		case EAnjiaoSlot::RANGED: return FName(TEXT("RANGED"));
		default: return NAME_None;
		}
	}
}

// ============================================================ 生命周期

void UAnjiaoItemSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// 不在此加载配置（同 C3/C4/C5）：装配根显式调 LoadItemConfig（SEQ-BOOT）。
}

void UAnjiaoItemSubsystem::Deinitialize()
{
	// 到期回调注册在时钟（进程级）；World 销毁时清除本 World 的绑定标记由 C7 存档汇总负责。
	Super::Deinitialize();
}

bool UAnjiaoItemSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE || WorldType == EWorldType::Editor;
}

void UAnjiaoItemSubsystem::LoadItemConfig()
{
	checkf(!Cfg.bReady, TEXT("[Anjiao] SEQ-BOOT: DT_ItemCfg must form exactly once (C6 MOD-ITEM)."));

	TMap<FName, FAnjiaoItemCfgRow> Rows;
	const TArray<FName> Fields = AnjiaoCheckedTableLoad::FieldSet({
		TEXT("Id"), TEXT("Kind"), TEXT("Subject"), TEXT("Cause"), TEXT("DamageType"), TEXT("Band"),
		TEXT("Numer"), TEXT("Denum"), TEXT("Lower"), TEXT("Upper"), TEXT("Seconds"), TEXT("Flag"),
		TEXT("RoundingMode"), TEXT("SourceRef") });
	AnjiaoCheckedTableLoad::LoadTableChecked<FAnjiaoItemCfgRow>(
		TEXT("/Game/Data/DT_ItemCfg.DT_ItemCfg"),
		FAnjiaoItemCfgRow::StaticStruct(), Fields, &FAnjiaoItemCfgRow::Id, Rows,
		TEXT("Anjiao SEQ-BOOT (C6 MOD-ITEM item cfg)"));

	BuildConfigView(Rows);
	ValidateConfig();
	Cfg.bReady = true;

	// SPOILAGE 到期回调（一类一权威；本模块是装备时间型的结算方，食材/尸体由 Settler 标签转交）。
	if (Clock.IsValid())
	{
		Clock->RegisterExpiryHandler(EAnjiaoExpiryCategory::SPOILAGE,
			FAnjiaoExpiryHandler::CreateUObject(this, &UAnjiaoItemSubsystem::OnExpiry));
	}
}

void UAnjiaoItemSubsystem::BuildConfigView(const TMap<FName, FAnjiaoItemCfgRow>& Rows)
{
	Cfg.Rows = Rows;
	Cfg.EncBandRows.Empty();
	Cfg.DuraBandRows.Empty();
	for (const TPair<FName, FAnjiaoItemCfgRow>& Pair : Rows)
	{
		const FAnjiaoItemCfgRow& Row = Pair.Value;
		if (Row.Kind == EAnjiaoCfgKind::BAND_EDGE)
		{
			if (Row.Subject == FName(TEXT("ENC"))) { Cfg.EncBandRows.Add(Row); }
			else if (Row.Subject == FName(TEXT("DURA-BAND"))) { Cfg.DuraBandRows.Add(Row); }
		}
	}
	Cfg.DuraBandRows.Sort([](const FAnjiaoItemCfgRow& A, const FAnjiaoItemCfgRow& B) { return A.Lower < B.Lower; });
}

void UAnjiaoItemSubsystem::ValidateConfig() const
{
	// 负重三档边界完备（缺行/不连续 → 断言报号，禁回退永远 NORMAL，GWT-ITEM-07）。
	checkf(Cfg.EncBandRows.Num() == 3,
		TEXT("[Anjiao] SEQ-BOOT: DT_ItemCfg ENC-BAND-* rows incomplete (got %d, need 3) — OPEN-0008, no fallback."),
		Cfg.EncBandRows.Num());
	// 耐久五档边界完备。
	checkf(Cfg.DuraBandRows.Num() == 5,
		TEXT("[Anjiao] SEQ-BOOT: DT_ItemCfg DURA-BAND-* rows incomplete (got %d, need 5) — OPEN-0008, no fallback."),
		Cfg.DuraBandRows.Num());
	// 堆叠键 FLAG 在位（⛔OPEN-0066 关闭只改这两行的值，行本身必须在）。
	checkf(Cfg.FindRow(StackUseQuality) != nullptr && Cfg.FindRow(StackUseDura) != nullptr,
		TEXT("[Anjiao] SEQ-BOOT: DT_ItemCfg STACK-KEY-* FLAG rows missing — OPEN-0066, no fallback."));
	// 四组空列接缝（CW/WP/TOOL-WEAR/MITIG/PROJ-CAP）不在此断言：被请求时各自报号（GWT-ITEM-07 触发式）。
}

// ============================================================ 内部助手

FAnjiaoItemEntry* UAnjiaoItemSubsystem::FindInstance(int64 InstanceId)
{
	return Instances.Instances.FindByPredicate([InstanceId](const FAnjiaoItemEntry& E) { return E.InstanceId == InstanceId; });
}

const FAnjiaoItemEntry* UAnjiaoItemSubsystem::FindInstance(int64 InstanceId) const
{
	return Instances.Instances.FindByPredicate([InstanceId](const FAnjiaoItemEntry& E) { return E.InstanceId == InstanceId; });
}

const FAnjiaoItemRow* UAnjiaoItemSubsystem::RequireItemRow(FName RowId) const
{
	checkf(Content != nullptr, TEXT("[Anjiao] API-ITEM: content api not bound (C2 seam)."));
	const FAnjiaoItemRow* Row = Content ? Content->FindItemRow(RowId) : nullptr;
	checkf(Row != nullptr, TEXT("[Anjiao] API-ITEM: item row '%s' missing — OPEN-0008, no guessed value."), *RowId.ToString());
	return Row;
}

const FAnjiaoEquipmentRow* UAnjiaoItemSubsystem::FindEquipRow(FName RowId) const
{
	return Content ? Content->FindEquipmentRow(RowId) : nullptr;
}

bool UAnjiaoItemSubsystem::HasQualityAxis(FName RowId) const
{
	const FAnjiaoItemRow* Row = Content ? Content->FindItemRow(RowId) : nullptr;
	if (Row == nullptr) { return false; }
	// 装备/工具域有品质轴；材料/食材/杂物（RAW_MATERIAL/SEMI_FINISHED/FOOD/OTHER）无 ⇒ 按 RowId 合并。
	using C = EAnjiaoItemCategory;
	return Row->Category == C::WEAPON || Row->Category == C::ARMOR || Row->Category == C::ATTACHMENT || Row->Category == C::TOOL;
}

bool UAnjiaoItemSubsystem::HasDuraAxis(const FAnjiaoItemEntry& Entry) const
{
	const FAnjiaoItemRow* Row = Content ? Content->FindItemRow(Entry.RowId) : nullptr;
	if (Row == nullptr || Row->BaseDura <= 0) { return false; }
	// 无耐久槽位类别（颈/披风/腰带/戒指/护符）即使表给了基准也不建耐久轴（↑ 需/24-equip-item §3.1）。
	const FAnjiaoEquipmentRow* Equip = FindEquipRow(Entry.RowId);
	if (Equip != nullptr)
	{
		using S = EAnjiaoSlot;
		if (Equip->Slot == S::NECK || Equip->Slot == S::CLOAK || Equip->Slot == S::WAIST
			|| Equip->Slot == S::RING_L || Equip->Slot == S::RING_R || Equip->Slot == S::AMULET)
		{
			return false;
		}
		return true;
	}
	// 无装备行的武器/工具（DT1–DT3 等）：类别基准 >0 即有耐久轴；材料/食材/杂物无。
	using C = EAnjiaoItemCategory;
	return Row->Category == C::WEAPON || Row->Category == C::ARMOR || Row->Category == C::ATTACHMENT || Row->Category == C::TOOL;
}

int32 UAnjiaoItemSubsystem::MaxDuraOf(const FAnjiaoItemEntry& Entry) const
{
	const FAnjiaoItemRow* Row = RequireItemRow(Entry.RowId);
	if (Row == nullptr) { return 0; }
	const FAnjiaoEquipmentRow* Equip = FindEquipRow(Entry.RowId);
	const EAnjiaoMaterialTier Tier = Equip ? Equip->MaterialTier : EAnjiaoMaterialTier::M0;

	// 材质系数（Subject=MATERIAL-DURA，Band=档名）与品质系数（Subject=QUALITY-DURA，Band=档名）。
	auto FindFactor = [this](FName Subject, FName BandName) -> TPair<int32, int32>
	{
		for (const TPair<FName, FAnjiaoItemCfgRow>& Pair : Cfg.Rows)
		{
			const FAnjiaoItemCfgRow& R = Pair.Value;
			if (R.Subject == Subject && R.Band == BandName && R.Denum > 0)
			{
				return TPair<int32, int32>(R.Numer, R.Denum);
			}
		}
		return TPair<int32, int32>(0, 0);
	};
	const FName TierName = FName(FString::Printf(TEXT("M%d"), static_cast<int32>(Tier)));
	const FName QualityName = QualityShortName(Entry.Quality);
	const TPair<int32, int32> Mat = FindFactor(SubjectMaterialDura, TierName);
	const TPair<int32, int32> Qual = FindFactor(SubjectQualityDura, QualityName);
	checkf(Mat.Value > 0 && Qual.Value > 0,
		TEXT("[Anjiao] API-ITEM-012: durability factor rows missing for '%s' (tier=%s quality=%s) — OPEN-0008."),
		*Entry.RowId.ToString(), *TierName.ToString(), *QualityName.ToString());
	if (Mat.Value <= 0 || Qual.Value <= 0) { return 0; }

	return AnjiaoItemRules::MaxDuraOf(Row->BaseDura, Mat.Key, Mat.Value, Qual.Key, Qual.Value,
		Entry.RepairCount, CfgScalar(RepairDecayEvery), CfgScalar(RepairDecayAmount));
}

EAnjiaoDuraBand UAnjiaoItemSubsystem::DuraBandOf(const FAnjiaoItemEntry& Entry) const
{
	return AnjiaoItemRules::DuraBandOf(Entry.CurrentDura, MaxDuraOf(Entry), Cfg.DuraBandRows);
}

bool UAnjiaoItemSubsystem::StackFlag(FName RowId) const
{
	const FAnjiaoItemCfgRow* Row = Cfg.FindRow(RowId);
	checkf(Row != nullptr, TEXT("[Anjiao] API-ITEM-004: STACK-KEY FLAG row '%s' missing — OPEN-0066."), *RowId.ToString());
	return Row ? Row->Flag : false;
}

FAnjiaoInventorySlot* UAnjiaoItemSubsystem::FindContainer(FName ContainerRowId)
{
	return Inventory.Slots.FindByPredicate([ContainerRowId](const FAnjiaoInventorySlot& S) { return S.ContainerRowId == ContainerRowId; });
}

FAnjiaoInventorySlot& UAnjiaoItemSubsystem::FindOrAddContainer(FName ContainerRowId)
{
	if (FAnjiaoInventorySlot* Existing = FindContainer(ContainerRowId)) { return *Existing; }
	FAnjiaoInventorySlot Slot;
	Slot.ContainerRowId = ContainerRowId;
	// 随身容器 CellKey 默认值（哨兵归 B15 放置链定义，本批不猜）。
	return Inventory.Slots[Inventory.Slots.Add(Slot)];
}

double UAnjiaoItemSubsystem::CarriedKg() const
{
	// 背包 + 穿戴 + 腰带挂载逐件重量求和（损毁件仍计入，↑ 需/24-equip-item §3.3）。
	// 判定按实例号升序（与列表顺序无关，GWT-ITEM-06）；此处求和满足交换律，顺序不影响结果。
	double Total = 0.0;
	for (const FAnjiaoItemEntry& Entry : Instances.Instances)
	{
		const FAnjiaoItemRow* Row = Content ? Content->FindItemRow(Entry.RowId) : nullptr;
		if (Row != nullptr)
		{
			Total += Row->WeightKg * static_cast<double>(Entry.Quantity);
		}
	}
	return Total;
}

int64 UAnjiaoItemSubsystem::CurrentSimSeconds() const
{
	return SimSecondsResolver.IsSet() ? SimSecondsResolver() : 0;
}

int32 UAnjiaoItemSubsystem::CfgScalar(FName RowId) const
{
	const FAnjiaoItemCfgRow* Row = Cfg.FindRow(RowId);
	checkf(Row != nullptr, TEXT("[Anjiao] API-ITEM: cfg row '%s' missing — OPEN-0008, no guessed value."), *RowId.ToString());
	return Row ? Row->Numer : 0;
}

double UAnjiaoItemSubsystem::CfgRatio(FName RowId) const
{
	const FAnjiaoItemCfgRow* Row = Cfg.FindRow(RowId);
	checkf(Row != nullptr && Row->Denum > 0, TEXT("[Anjiao] API-ITEM: cfg ratio row '%s' missing/invalid — OPEN-0008."), *RowId.ToString());
	return (Row && Row->Denum > 0) ? static_cast<double>(Row->Numer) / Row->Denum : 0.0;
}

// ============================================================ 角色登记（创建链 B15 / C6 测试）

void UAnjiaoItemSubsystem::RegisterCharacter(UAnjiaoCharacterComponent* Comp)
{
	checkf(Comp != nullptr, TEXT("[Anjiao] API-ITEM: RegisterCharacter null component."));
	if (Comp == nullptr) { return; }
	TWeakObjectPtr<UAnjiaoCharacterComponent> WeakComp(Comp);
	// API-CHR-005 上限唯一来源（原样转交，禁复算，GWT-ITEM-01）。
	SetCapacityResolver([WeakComp]() -> FAnjiaoCarryCapacity
	{
		return WeakComp.IsValid() ? WeakComp->GetCarryCapacityKg() : FAnjiaoCarryCapacity();
	});
	// API-CHR-001 STR（穿戴前置判定）。
	SetStrengthResolver([WeakComp]() -> int32
	{
		return WeakComp.IsValid() ? WeakComp->GetAbilityScore(EAnjiaoAbility::STR) : 0;
	});
	// API-CHR-004 属性修改器注入/撤销。
	SetAbilitySink([WeakComp](EAnjiaoAbility Attr, int32 Delta, FName SourceId, bool bRemove)
	{
		if (WeakComp.IsValid()) { WeakComp->ApplyAbilityModifier(Attr, Delta, SourceId, bRemove); }
	});
	// C6 兑现 C4 装备面接缝：装备 AC 来源注入角色（API-CHR-013 输入）。
	Comp->SetEquipAcProvider([this]() -> FAnjiaoArmorClassInputs { return BuildEquipAcInputs(); });
}

FAnjiaoArmorClassInputs UAnjiaoItemSubsystem::BuildEquipAcInputs() const
{
	FAnjiaoArmorClassInputs In;
	for (const TPair<EAnjiaoSlot, int64>& Pair : Equipped.SlotMap)
	{
		const FAnjiaoItemEntry* Entry = FindInstance(Pair.Value);
		if (Entry == nullptr) { continue; }
		const FAnjiaoEquipContributions Contrib = GetEquipmentContributions(Pair.Value);
		for (const FAnjiaoAcSource& Src : Contrib.AcSources)
		{
			if (!Src.bRegistered) { continue; } // 损毁件来源缺席 ≠ 0
			if (Pair.Key == EAnjiaoSlot::BODY)
			{
				In.ArmorValue = Src.Value;
				In.bArmorRegistered = true;
				// 敏捷适用位由护甲类型决定（轻/中/重）；类型行值 ⛔ 归内容批，本批默认适用（不猜类型）。
				In.bApplyDexModifier = true;
			}
			else if (Pair.Key == EAnjiaoSlot::OFF)
			{
				In.ShieldValue = Src.Value;
				In.bShieldRegistered = true;
			}
			else
			{
				FAnjiaoBonusEntry Bonus;
				Bonus.SourceId = Src.SourceId;
				Bonus.Value = Src.Value;
				Bonus.bRegistered = true;
				In.OtherBonuses.Add(Bonus);
			}
		}
	}
	return In;
}

// ============================================================ 容器三入口（001~003）

int64 UAnjiaoItemSubsystem::AcquireItem(FName RowId, int32 Quantity, EAnjiaoQuality Quality, FName ContainerRowId)
{
	const FAnjiaoItemRow* Row = RequireItemRow(RowId);
	checkf(Quantity >= 1, TEXT("[Anjiao] API-ITEM-001: Quantity must be >= 1 (got %d)."), Quantity);
	checkf(!ContainerRowId.IsNone(), TEXT("[Anjiao] API-ITEM-001: ContainerRowId required (no silent default backpack)."));
	if (Row == nullptr || Quantity < 1 || ContainerRowId.IsNone()) { return 0; } // 捕获态守卫：零写入

	// 唯一件去重守卫（C11；全存档限 1 件，↑ 需/11-world §6.2.1；writer MOD-ITEM，ADR-S-0020 D-6）。
	// 已获取的唯一行再入包 ⇒ 拒绝（返回 0，不新建实例）；MOD-DUN 掉落侧亦只读此清单去重。
	if (Row->Rarity == EAnjiaoRarity::UNIQUE && AcquiredUniqueRowIds.Contains(RowId))
	{
		return 0;
	}

	const bool bQualityAxis = HasQualityAxis(RowId);
	const bool bDuraAxis = Row->BaseDura > 0;

	// 可合并判定：无品质无耐久类别才合并（有品质或耐久逐件不合并，合并即丢逐件信息）。
	if (!bQualityAxis && !bDuraAxis && Row->StackMax > 0)
	{
		const FAnjiaoStackKey NewKey = AnjiaoItemRules::MakeStackKey(RowId, Quality, 0,
			StackFlag(StackUseQuality), StackFlag(StackUseDura));
		FAnjiaoInventorySlot& Slot = FindOrAddContainer(ContainerRowId);
		// 按实例号升序找可并入的既有实例（判定与列表顺序无关）。
		TArray<int64> Sorted = Slot.InstanceIds;
		Sorted.Sort();
		for (int64 Id : Sorted)
		{
			FAnjiaoItemEntry* Existing = FindInstance(Id);
			if (Existing == nullptr || Existing->RowId != RowId) { continue; }
			const FAnjiaoStackKey ExistingKey = GetStackKey(Id);
			if (AnjiaoItemRules::CanStack(NewKey, ExistingKey) && Existing->Quantity < Row->StackMax)
			{
				const int32 Space = Row->StackMax - Existing->Quantity;
				const int32 Add = FMath::Min(Space, Quantity);
				Existing->Quantity += Add;
				// 溢出部分递归入包（同容器新建实例）。
				if (Quantity > Add) { return AcquireItem(RowId, Quantity - Add, Quality, ContainerRowId); }
				MaybeEmitEncBandChange();
				return Id;
			}
		}
	}

	// 发号新建（World 级单调递增；发号器落盘，读档逐字恢复不撞号）。
	FAnjiaoItemEntry Entry;
	Entry.InstanceId = Instances.NextInstanceId++;
	Entry.RowId = RowId;
	Entry.Quantity = (!bQualityAxis && !bDuraAxis) ? Quantity : 1; // 有品质/耐久恒 1
	Entry.Quality = bQualityAxis ? Quality : Row->Quality;
	Entry.CurrentDura = bDuraAxis ? MaxDuraOf(Entry) : 0; // 新件满耐久（上限现算）
	Entry.RepairCount = 0;
	Entry.ToolUseCount = 0;
	Entry.MaintNextDueSimSeconds = -1;
	Entry.CoatingNextDueSimSeconds = -1;
	Instances.Instances.Add(Entry);

	// 唯一件获取登记（C11；只增不减，支撑全存档限 1 件；writer MOD-ITEM）。
	if (Row->Rarity == EAnjiaoRarity::UNIQUE && !AcquiredUniqueRowIds.Contains(RowId))
	{
		AcquiredUniqueRowIds.Add(RowId);
	}

	FAnjiaoInventorySlot& Slot = FindOrAddContainer(ContainerRowId);
	Slot.InstanceIds.Add(Entry.InstanceId);

	// 腐坏行存在则投到期绑定（生皮会坏、鞣革不坏 = 表行差异，不是代码分支）。
	if (Row->bSpoils && Row->SpoilPeriodDays > 0)
	{
		BindExpiry(Entry.InstanceId, EAnjiaoWearCause::UNMAINTAINED, NAME_None);
	}

	MaybeEmitEncBandChange();
	return Entry.InstanceId;
}

int32 UAnjiaoItemSubsystem::RemoveItem(int64 InstanceId, int32 Count, FName ReasonRowId)
{
	FAnjiaoItemEntry* Entry = FindInstance(InstanceId);
	checkf(Entry != nullptr, TEXT("[Anjiao] API-ITEM-002: instance %lld not found."), InstanceId);
	checkf(Count >= 1, TEXT("[Anjiao] API-ITEM-002: Count must be >= 1 (got %d)."), Count);
	checkf(!ReasonRowId.IsNone(), TEXT("[Anjiao] API-ITEM-002: ReasonRowId required (audit)."));
	if (Entry == nullptr || Count < 1 || ReasonRowId.IsNone()) { return 0; }
	checkf(Count <= Entry->Quantity, TEXT("[Anjiao] API-ITEM-002: Count %d exceeds instance quantity %d — no silent truncation."), Count, Entry->Quantity);
	if (Count > Entry->Quantity) { return 0; }

	const int32 Removed = Count;
	Entry->Quantity -= Count;
	if (Entry->Quantity <= 0)
	{
		// 件数归零即移除实例（丢弃/消耗路径；与损毁不删实例完全不同）。
		UnbindExpiry(InstanceId);
		RevokeContributions(InstanceId);
		for (FAnjiaoInventorySlot& Slot : Inventory.Slots)
		{
			Slot.InstanceIds.Remove(InstanceId);
		}
		for (TPair<EAnjiaoSlot, int64>& Pair : Equipped.SlotMap)
		{
			if (Pair.Value == InstanceId) { Equipped.SlotMap.Remove(Pair.Key); break; }
		}
		Instances.Instances.RemoveAll([InstanceId](const FAnjiaoItemEntry& E) { return E.InstanceId == InstanceId; });
	}
	MaybeEmitEncBandChange();
	return Removed;
}

bool UAnjiaoItemSubsystem::MoveItem(int64 InstanceId, FName FromContainer, FName ToContainer, int32 Count)
{
	FAnjiaoItemEntry* Entry = FindInstance(InstanceId);
	checkf(Entry != nullptr, TEXT("[Anjiao] API-ITEM-003: instance %lld not found."), InstanceId);
	checkf(Count >= 1 && Count <= Entry->Quantity, TEXT("[Anjiao] API-ITEM-003: Count out of range."));
	if (Entry == nullptr || Count < 1 || Count > Entry->Quantity) { return false; }

	FAnjiaoInventorySlot* From = FindContainer(FromContainer);
	checkf(From != nullptr && From->InstanceIds.Contains(InstanceId),
		TEXT("[Anjiao] API-ITEM-003: instance %lld not in container '%s'."), InstanceId, *FromContainer.ToString());
	if (From == nullptr || !From->InstanceIds.Contains(InstanceId)) { return false; }

	if (Count == Entry->Quantity)
	{
		From->InstanceIds.Remove(InstanceId);
		FAnjiaoInventorySlot& To = FindOrAddContainer(ToContainer);
		To.InstanceIds.Add(InstanceId);
	}
	else
	{
		// 部分搬移：拆出新实例（同属性），原实例减件数。
		FAnjiaoItemEntry Split = *Entry;
		Split.InstanceId = Instances.NextInstanceId++;
		Split.Quantity = Count;
		Entry->Quantity -= Count;
		Instances.Instances.Add(Split);
		FAnjiaoInventorySlot& To = FindOrAddContainer(ToContainer);
		To.InstanceIds.Add(Split.InstanceId);
	}
	MaybeEmitEncBandChange();
	return true;
}

// ============================================================ 堆叠键（004）

FAnjiaoStackKey UAnjiaoItemSubsystem::GetStackKey(int64 InstanceId) const
{
	const FAnjiaoItemEntry* Entry = FindInstance(InstanceId);
	checkf(Entry != nullptr, TEXT("[Anjiao] API-ITEM-004: instance %lld not found."), InstanceId);
	if (Entry == nullptr) { return FAnjiaoStackKey(); }
	const int32 DuraState = HasDuraAxis(*Entry) ? static_cast<int32>(DuraBandOf(*Entry)) : 0;
	return AnjiaoItemRules::MakeStackKey(Entry->RowId, Entry->Quality, DuraState,
		StackFlag(StackUseQuality), StackFlag(StackUseDura));
}

bool UAnjiaoItemSubsystem::CanStackWith(int64 A, int64 B) const
{
	const FAnjiaoItemEntry* Ea = FindInstance(A);
	const FAnjiaoItemEntry* Eb = FindInstance(B);
	if (Ea == nullptr || Eb == nullptr) { return false; }
	if (Ea->RowId != Eb->RowId) { return false; } // 不同 RowId 返回假即可，不断言
	return AnjiaoItemRules::CanStack(GetStackKey(A), GetStackKey(B));
}

// ============================================================ 负重读数（005）

FAnjiaoEncumbranceReadout UAnjiaoItemSubsystem::GetEncumbranceReadout() const
{
	checkf(CapacityResolver.IsSet(), TEXT("[Anjiao] API-ITEM-005: capacity resolver (API-CHR-005) not bound — no recompute allowed (GWT-ITEM-01)."));
	FAnjiaoEncumbranceReadout Out;
	Out.CarriedKg = CarriedKg();
	if (CapacityResolver.IsSet())
	{
		Out.Capacity = CapacityResolver(); // 原样转交，禁复算（GWT-ITEM-01）
	}
	Out.Band = AnjiaoItemRules::EncumbranceBandOf(Out.CarriedKg, Out.Capacity, Cfg.EncBandRows);
	return Out;
}

void UAnjiaoItemSubsystem::BeginEncTransaction()
{
	bInEncTransaction = true;
	EncTransactionFirstBand = LastEncBand;
}

void UAnjiaoItemSubsystem::FlushEncEvents(int64 AtSimSeconds)
{
	bInEncTransaction = false;
	const FAnjiaoEncumbranceReadout Now = GetEncumbranceReadout();
	if (bEncBandInitialized && Now.Band != EncTransactionFirstBand)
	{
		FAnjiaoEncumbranceBandChangedEvent Ev;
		Ev.PrevBand = EncTransactionFirstBand;
		Ev.NewBand = Now.Band;
		Ev.CarriedKg = Now.CarriedKg;
		Ev.AtSimSeconds = AtSimSeconds;
		EncBandSubscribers.Broadcast(Ev);
	}
	LastEncBand = Now.Band;
	bEncBandInitialized = true;
}

void UAnjiaoItemSubsystem::MaybeEmitEncBandChange()
{
	const FAnjiaoEncumbranceReadout Now = GetEncumbranceReadout();
	// 超重扣体力标记位（SM-ENCUMBRANCE：供 JOB-PRESSURE-TICK 经 API-CHR-009 读；本模块不自起周期）。
	bOverloadDrain = (Now.Band != EAnjiaoEncumbranceBand::NORMAL);
	if (bInEncTransaction) { return; } // 事务内延迟到 Flush（快进只发最终一条）
	if (bEncBandInitialized && Now.Band != LastEncBand)
	{
		FAnjiaoEncumbranceBandChangedEvent Ev;
		Ev.PrevBand = LastEncBand;
		Ev.NewBand = Now.Band;
		Ev.CarriedKg = Now.CarriedKg;
		Ev.AtSimSeconds = CurrentSimSeconds();
		EncBandSubscribers.Broadcast(Ev);
	}
	LastEncBand = Now.Band;
	bEncBandInitialized = true;
}

// ============================================================ 槽位与穿脱（006~008、020）

AnjiaoItemRules::FAnjiaoSlotCandidate UAnjiaoItemSubsystem::CandidateOf(const FAnjiaoItemEntry& Entry) const
{
	AnjiaoItemRules::FAnjiaoSlotCandidate C;
	C.RowId = Entry.RowId;
	C.InstanceId = Entry.InstanceId;
	const FAnjiaoEquipmentRow* Equip = FindEquipRow(Entry.RowId);
	if (Equip != nullptr)
	{
		C.Affinity = Equip->Slot;
		C.bRing = (Equip->Slot == EAnjiaoSlot::RING_L || Equip->Slot == EAnjiaoSlot::RING_R);
	}
	// 武器/双手/轻量/盾/远程特性：行值归内容批（特性行），本批从装备行槽位与类别推导基础形态。
	const FAnjiaoItemRow* Item = Content ? Content->FindItemRow(Entry.RowId) : nullptr;
	if (Item != nullptr)
	{
		C.bWeapon = (Item->Category == EAnjiaoItemCategory::WEAPON);
		C.bShield = (Equip != nullptr && Equip->Slot == EAnjiaoSlot::OFF && Item->Category == EAnjiaoItemCategory::ARMOR);
		C.bRanged = (Equip != nullptr && Equip->Slot == EAnjiaoSlot::RANGED);
	}
	// 双手/轻量特性行值 ⛔ 归内容批（TAB-WEAPONS 特性列）；本批默认单手非轻量，不猜特性值。
	return C;
}

TMap<EAnjiaoSlot, AnjiaoItemRules::FAnjiaoSlotCandidate> UAnjiaoItemSubsystem::EquippedCandidates() const
{
	TMap<EAnjiaoSlot, AnjiaoItemRules::FAnjiaoSlotCandidate> Out;
	for (const TPair<EAnjiaoSlot, int64>& Pair : Equipped.SlotMap)
	{
		if (const FAnjiaoItemEntry* Entry = FindInstance(Pair.Value))
		{
			Out.Add(Pair.Key, CandidateOf(*Entry));
		}
	}
	return Out;
}

const FAnjiaoItemCfgRow* UAnjiaoItemSubsystem::RequireSwapRow(EAnjiaoSlot Slot) const
{
	FName RowId;
	switch (Slot)
	{
	case EAnjiaoSlot::MAIN: RowId = SwapMain; break;
	case EAnjiaoSlot::OFF: RowId = SwapOff; break;
	case EAnjiaoSlot::RANGED: RowId = SwapRanged; break;
	case EAnjiaoSlot::HEAD: RowId = SwapHead; break;
	case EAnjiaoSlot::HANDS: RowId = SwapHands; break;
	case EAnjiaoSlot::FEET: RowId = SwapFeet; break;
	case EAnjiaoSlot::WAIST: RowId = SwapWaist; break;
	case EAnjiaoSlot::BODY: RowId = SwapBody; break;
	case EAnjiaoSlot::NECK: RowId = SwapNeck; break;
	case EAnjiaoSlot::CLOAK: RowId = SwapCloak; break;
	case EAnjiaoSlot::RING_L: case EAnjiaoSlot::RING_R: RowId = SwapRing; break;
	case EAnjiaoSlot::AMULET: RowId = SwapAmulet; break;
	default: break;
	}
	const FAnjiaoItemCfgRow* Row = Cfg.FindRow(RowId);
	checkf(Row != nullptr, TEXT("[Anjiao] API-ITEM: SWAP-* row '%s' missing — OPEN-0008."), *RowId.ToString());
	return Row;
}

FAnjiaoSlotCheck UAnjiaoItemSubsystem::CanEquip(EAnjiaoSlot Slot, int64 InstanceId) const
{
	const FAnjiaoItemEntry* Entry = FindInstance(InstanceId);
	checkf(Entry != nullptr, TEXT("[Anjiao] API-ITEM-006: instance %lld not found."), InstanceId);
	if (Entry == nullptr) { FAnjiaoSlotCheck F; F.bAllowed = false; return F; }
	return AnjiaoItemRules::CheckSlot(Slot, CandidateOf(*Entry), EquippedCandidates(),
		SwapFailOccupied, SwapFailShieldSlot, SwapFailTwoHandedOff, SwapFailDualWield, SwapFailRingSame, SwapFailAffinity);
}

FAnjiaoSwapQuote UAnjiaoItemSubsystem::QuoteSwap(EAnjiaoSlot Slot, int64 InstanceId) const
{
	const FAnjiaoItemEntry* Entry = FindInstance(InstanceId);
	checkf(Entry != nullptr, TEXT("[Anjiao] API-ITEM-020: instance %lld not found."), InstanceId);
	const FAnjiaoItemCfgRow* SwapRow = RequireSwapRow(Slot);
	FAnjiaoSwapQuote Out;
	if (Entry == nullptr || SwapRow == nullptr) { return Out; }
	const FAnjiaoSlotCheck Check = CanEquip(Slot, InstanceId);
	const FAnjiaoEquipContributions Contrib = GetEquipmentContributions(InstanceId);
	Out = AnjiaoItemRules::SwapQuoteOf(Slot, *SwapRow, Contrib.UnmetPrereqIds);
	if (!Check.bAllowed) { Out.FailReasonRowId = Check.FailReasonRowId; }
	return Out;
}

void UAnjiaoItemSubsystem::InjectContributions(int64 InstanceId)
{
	const FAnjiaoEquipContributions Contrib = GetEquipmentContributions(InstanceId);
	if (AbilitySink.IsSet())
	{
		for (const FAnjiaoAbilityModifier& M : Contrib.AbilityModifiers)
		{
			AbilitySink(M.Attr, M.Delta, M.SourceId, false);
		}
	}
	// AC 来源经角色组件装备接缝（C6 补）；抗性注入 ⛔OPEN-0226 首版空集（渠道打通不填值）。
}

void UAnjiaoItemSubsystem::RevokeContributions(int64 InstanceId)
{
	if (AbilitySink.IsSet())
	{
		const FName SourceId = FName(FString::Printf(TEXT("ITEM-%lld"), InstanceId));
		// 撤销该实例全部属性修改器（六属性各撤一次，幂等）。
		for (EAnjiaoAbility Attr : { EAnjiaoAbility::STR, EAnjiaoAbility::DEX, EAnjiaoAbility::CON,
			EAnjiaoAbility::INT, EAnjiaoAbility::WIS, EAnjiaoAbility::CHA })
		{
			AbilitySink(Attr, 0, SourceId, true);
		}
	}
}

FAnjiaoSwapQuote UAnjiaoItemSubsystem::Equip(EAnjiaoSlot Slot, int64 InstanceId)
{
	const FAnjiaoSlotCheck Check = CanEquip(Slot, InstanceId);
	FAnjiaoSwapQuote Quote = QuoteSwap(Slot, InstanceId);
	if (!Check.bAllowed)
	{
		Quote.FailReasonRowId = Check.FailReasonRowId;
		return Quote; // 结构性校验不过：不写表
	}
	const FAnjiaoItemEntry* Entry = FindInstance(InstanceId);
	if (Entry == nullptr) { return Quote; }

	// 双手武器占两槽：第二槽若有件先卸（替换语义）。
	for (EAnjiaoSlot Extra : Check.OccupiedExtraSlots)
	{
		if (Equipped.SlotMap.Contains(Extra)) { Unequip(Extra); }
	}
	// 同槽替换：先卸旧件。
	if (Equipped.SlotMap.Contains(Slot)) { Unequip(Slot); }

	const int64 OldId = Equipped.SlotMap.Contains(Slot) ? Equipped.SlotMap[Slot] : 0;
	Equipped.SlotMap.Add(Slot, InstanceId);
	InjectContributions(InstanceId);

	FAnjiaoEquipChangedEvent Ev;
	Ev.Slot = Slot;
	Ev.OldInstanceId = OldId;
	Ev.NewInstanceId = InstanceId;
	Ev.RowId = Entry->RowId;
	Ev.AtSimSeconds = CurrentSimSeconds();
	EquipSubscribers.Broadcast(Ev);

	MaybeEmitEncBandChange();
	return Quote;
}

FAnjiaoSwapQuote UAnjiaoItemSubsystem::Unequip(EAnjiaoSlot Slot)
{
	const FAnjiaoItemCfgRow* SwapRow = RequireSwapRow(Slot);
	FAnjiaoSwapQuote Quote;
	Quote.Slot = Slot;
	if (SwapRow != nullptr) { Quote.SecondsCost = SwapRow->Seconds; Quote.bAllowedInCombat = SwapRow->Flag; }

	const int64* IdPtr = Equipped.SlotMap.Find(Slot);
	if (IdPtr == nullptr) { return Quote; } // 空槽 = 键缺席，幂等
	const int64 OldId = *IdPtr;
	const FAnjiaoItemEntry* Entry = FindInstance(OldId);

	RevokeContributions(OldId);
	Equipped.SlotMap.Remove(Slot);

	FAnjiaoEquipChangedEvent Ev;
	Ev.Slot = Slot;
	Ev.OldInstanceId = OldId;
	Ev.NewInstanceId = 0;
	Ev.RowId = Entry ? Entry->RowId : NAME_None;
	Ev.AtSimSeconds = CurrentSimSeconds();
	EquipSubscribers.Broadcast(Ev);

	MaybeEmitEncBandChange();
	return Quote;
}

FAnjiaoSwapQuote UAnjiaoItemSubsystem::UnequipQuoteOnly(EAnjiaoSlot Slot) const
{
	// 只读卸装报价（零写入）：出耗时/战斗准入位；空槽幂等（无件可卸 ⇒ 失败理由）。
	const FAnjiaoItemCfgRow* SwapRow = RequireSwapRow(Slot);
	FAnjiaoSwapQuote Quote;
	Quote.Slot = Slot;
	if (SwapRow != nullptr)
	{
		Quote.SecondsCost = SwapRow->Seconds;
		Quote.bAllowedInCombat = SwapRow->Flag;
	}
	if (!Equipped.SlotMap.Contains(Slot))
	{
		Quote.FailReasonRowId = FName(TEXT("ITM-SWAP-FAIL-EMPTY-SLOT"));
	}
	return Quote;
}

// ============================================================ C12 换装意图消费（EVT-UI-005；先报价→起锁→锁内执行）

FAnjiaoSwapQuote UAnjiaoItemSubsystem::HandleSwapIntent(const FAnjiaoUiSwapIntent& Intent)
{
	// ① 先报价（API-ITEM-020，只读零写入）：出耗时/战斗准入位/未满足前置/结构失败理由。
	FAnjiaoSwapQuote Quote = Intent.bUnequip ? UnequipQuoteOnly(Intent.Slot) : QuoteSwap(Intent.Slot, Intent.InstanceId);
	if (!Quote.FailReasonRowId.IsNone())
	{
		return Quote; // 结构性校验不过 ⇒ 零写表（GWT-UI-06）
	}
	// ② 战斗准入：bAllowedInCombat=false 且战斗态 ⇒ 拒绝零写表（护甲饰品非战斗才可换，API-INP-005）。
	if (!Quote.bAllowedInCombat && SwapCombatReadoutFn.IsSet() && SwapCombatReadoutFn())
	{
		Quote.FailReasonRowId = FName(TEXT("ITM-SWAP-FAIL-IN-COMBAT"));
		return Quote;
	}
	// ③ 起锁（API-INP-001，SWAP-LOCK-* 槽位→动作行映射）；起锁先于执行（ADR-S-0021 D-5）。
	if (SwapBeginActionFn.IsSet() && SwapActionRowResolver.IsSet())
	{
		const FName SwapActionRow = SwapActionRowResolver(Intent.Slot);
		if (!SwapActionRow.IsNone())
		{
			FAnjiaoActionIntent ActionIntent;
			ActionIntent.ActionRowId = SwapActionRow;
			ActionIntent.HeldItemInstanceId = Intent.InstanceId;
			const FAnjiaoActionQuote ActionQuote = SwapBeginActionFn(ActionIntent);
			if (!ActionQuote.bAllowed)
			{
				Quote.FailReasonRowId = ActionQuote.BlockReasonRowId;
				return Quote; // 起锁失败 ⇒ 零写表
			}
		}
	}
	// ④ 锁内执行（API-ITEM-007/008）。
	if (Intent.bUnequip)
	{
		Quote = Unequip(Intent.Slot);
	}
	else
	{
		Quote = Equip(Intent.Slot, Intent.InstanceId);
	}
	return Quote;
}

// ============================================================ 只读合计（009/010）

FAnjiaoTrailReadout UAnjiaoItemSubsystem::GetTrailReadout() const
{
	FAnjiaoTrailReadout Out;
	for (const TPair<EAnjiaoSlot, int64>& Pair : Equipped.SlotMap)
	{
		const FAnjiaoItemEntry* Entry = FindInstance(Pair.Value);
		if (Entry == nullptr) { continue; }
		if (DuraBandOf(*Entry) == EAnjiaoDuraBand::BROKEN && HasDuraAxis(*Entry)) { continue; } // 损毁件来源缺席
		const FAnjiaoEquipmentRow* Equip = FindEquipRow(Entry->RowId);
		if (Equip == nullptr) { continue; }
		Out.ScTotal += Equip->Sc;
		FAnjiaoSlotValue V;
		V.Slot = SlotShortName(Pair.Key);
		V.Value = Equip->Sc;
		Out.PerSlot.Add(V);
	}
	return Out;
}

FAnjiaoThermalReadout UAnjiaoItemSubsystem::GetThermalReadout() const
{
	FAnjiaoThermalReadout Out;
	for (const TPair<EAnjiaoSlot, int64>& Pair : Equipped.SlotMap)
	{
		const FAnjiaoItemEntry* Entry = FindInstance(Pair.Value);
		if (Entry == nullptr) { continue; }
		if (HasDuraAxis(*Entry) && DuraBandOf(*Entry) == EAnjiaoDuraBand::BROKEN) { continue; }
		const FAnjiaoEquipmentRow* Equip = FindEquipRow(Entry->RowId);
		if (Equip == nullptr) { continue; }
		Out.CwTotal += Equip->Cw;
		Out.WpTotal += Equip->Wp;
		FAnjiaoSlotValue V;
		V.Slot = SlotShortName(Pair.Key);
		V.Value = Equip->Cw;
		Out.PerSlot.Add(V);
	}
	// 失温档判定与后果一律不实现（OPEN-0229 owner=B9）；本读数只出合计。
	return Out;
}

// ============================================================ 耐久（011 唯一 writer / 012 读数）

FAnjiaoDuraReadout UAnjiaoItemSubsystem::ApplyWear(int64 InstanceId, EAnjiaoWearCause Cause, EAnjiaoDamageType DamageType)
{
	FAnjiaoItemEntry* Entry = FindInstance(InstanceId);
	checkf(Entry != nullptr, TEXT("[Anjiao] API-ITEM-011: instance %lld not found."), InstanceId);
	if (Entry == nullptr) { return FAnjiaoDuraReadout(); }

	if (!HasDuraAxis(*Entry))
	{
		// 无耐久轴类别：不扣值，返回标记（不断言，012 同口径）。
		return GetDuraReadout(InstanceId);
	}

	// TOOL_USE 一条原因路径 ⛔OPEN-0230：缺 TOOL-WEAR-* 行即断言报号，不猜 N。
	if (Cause == EAnjiaoWearCause::TOOL_USE)
	{
		bool bHasToolWear = false;
		for (const TPair<FName, FAnjiaoItemCfgRow>& P : Cfg.Rows)
		{
			if (P.Value.Subject == SubjectToolWear) { bHasToolWear = true; break; }
		}
		checkf(bHasToolWear, TEXT("[Anjiao] API-ITEM-011: TOOL-WEAR-* rows empty — OPEN-0230, no guessed N (path not admitted)."));
		if (!bHasToolWear) { return GetDuraReadout(InstanceId); } // 捕获态守卫：零写入
	}

	// 原因基准损耗行（WEAR-<Cause>；调用方只报原因不报数值）。
	FName WearRowId;
	switch (Cause)
	{
	case EAnjiaoWearCause::HIT_DEALT: WearRowId = WearHitDealt; break;
	case EAnjiaoWearCause::CRIT_DEALT: WearRowId = WearCritDealt; break;
	case EAnjiaoWearCause::CHOP_HARD: WearRowId = WearChopHard; break;
	case EAnjiaoWearCause::HIT_TAKEN: WearRowId = WearHitTaken; break;
	case EAnjiaoWearCause::CRIT_TAKEN: WearRowId = WearCritTaken; break;
	case EAnjiaoWearCause::TYPED_HIT: WearRowId = WearTypedHit; break;
	case EAnjiaoWearCause::BLOCK_SUCCESS: WearRowId = WearBlockSuccess; break;
	case EAnjiaoWearCause::FALL: WearRowId = WearFall; break;
	case EAnjiaoWearCause::WATER_EXPOSURE: WearRowId = WearWaterExposure; break;
	case EAnjiaoWearCause::COLD_EXPOSURE: WearRowId = WearColdExposure; break;
	case EAnjiaoWearCause::UNMAINTAINED: WearRowId = WearUnmaintained; break;
	default: WearRowId = WearHitDealt; break;
	}
	const FAnjiaoItemCfgRow* WearRow = Cfg.FindRow(WearRowId);
	checkf(WearRow != nullptr, TEXT("[Anjiao] API-ITEM-011: WEAR-* row '%s' missing — OPEN-0008, no fallback to zero wear."), *WearRowId.ToString());
	if (WearRow == nullptr) { return GetDuraReadout(InstanceId); }

	// 材质×类型抗性倍率（仅 TYPED_HIT；复用 TYP-DAMAGE-TYPE，不建第二套）。
	int32 TypedNumer = 1000, TypedDenum = 1000;
	if (Cause == EAnjiaoWearCause::TYPED_HIT)
	{
		const FAnjiaoEquipmentRow* Equip = FindEquipRow(Entry->RowId);
		const EAnjiaoMaterialTier Tier = Equip ? Equip->MaterialTier : EAnjiaoMaterialTier::M0;
		const FName TypedRowId = FName(FString::Printf(TEXT("%sM%d-%d"), *WearTypedPrefix.ToString(),
			static_cast<int32>(Tier), static_cast<int32>(DamageType)));
		const FAnjiaoItemCfgRow* TypedRow = Cfg.FindRow(TypedRowId);
		checkf(TypedRow != nullptr && TypedRow->Denum > 0,
			TEXT("[Anjiao] API-ITEM-011: material×type wear row '%s' missing — OPEN-0008."), *TypedRowId.ToString());
		if (TypedRow != nullptr && TypedRow->Denum > 0) { TypedNumer = TypedRow->Numer; TypedDenum = TypedRow->Denum; }
	}

	const EAnjiaoDuraBand PrevBand = DuraBandOf(*Entry);
	const bool bFailing = (PrevBand == EAnjiaoDuraBand::FAILING);
	const FAnjiaoItemCfgRow* MultRow = Cfg.FindRow(WearMultFailing);
	checkf(MultRow != nullptr && MultRow->Denum > 0,
		TEXT("[Anjiao] API-ITEM-011: WEAR-MULT-FAILING row missing — OPEN-0008 (濒毁加倍由 writer 内部读表)."));
	const int32 FailingNumer = (MultRow && MultRow->Denum > 0) ? MultRow->Numer : 1000;
	const int32 FailingDenum = (MultRow && MultRow->Denum > 0) ? MultRow->Denum : 1000;

	const int32 Amount = AnjiaoItemRules::WearAmountOf(WearRow->Numer, TypedNumer, TypedDenum,
		bFailing, FailingNumer, FailingDenum);
	const int32 MaxDura = MaxDuraOf(*Entry);
	// ★ 全工程耐久当前值唯一赋值点（GWT-ITEM-02：API-ITEM-011 唯一 writer）。钳在 [0,上限]。
	Entry->CurrentDura = FMath::Clamp(Entry->CurrentDura - Amount, 0, MaxDura);

	const EAnjiaoDuraBand NewBand = DuraBandOf(*Entry);
	if (NewBand != PrevBand)
	{
		FAnjiaoDuraBandChangedEvent Ev;
		Ev.InstanceId = InstanceId;
		Ev.RowId = Entry->RowId;
		Ev.PrevBand = PrevBand;
		Ev.NewBand = NewBand;
		Ev.AtSimSeconds = CurrentSimSeconds();
		DuraBandSubscribers.Broadcast(Ev); // 只发跨档沿，不发每次扣减
	}
	// 归零即 BROKEN 且实例不删（停止注入贡献项、仍占重量）；损毁 ≠ 消失。
	if (NewBand == EAnjiaoDuraBand::BROKEN && PrevBand != EAnjiaoDuraBand::BROKEN)
	{
		RevokeContributions(InstanceId);
	}
	return GetDuraReadout(InstanceId);
}

FAnjiaoDuraReadout UAnjiaoItemSubsystem::GetDuraReadout(int64 InstanceId) const
{
	const FAnjiaoItemEntry* Entry = FindInstance(InstanceId);
	checkf(Entry != nullptr, TEXT("[Anjiao] API-ITEM-012: instance %lld not found."), InstanceId);
	FAnjiaoDuraReadout Out;
	if (Entry == nullptr) { return Out; }
	Out.InstanceId = InstanceId;
	Out.ToolUseCount = Entry->ToolUseCount; // ⛔OPEN-0230 期间只作显示读数
	if (!HasDuraAxis(*Entry))
	{
		Out.bHasDuraAxis = false; // 无耐久轴标记，不断言
		return Out;
	}
	Out.bHasDuraAxis = true;
	Out.CurrentDura = Entry->CurrentDura;
	Out.MaxDura = MaxDuraOf(*Entry);
	Out.Band = DuraBandOf(*Entry);
	return Out;
}

// ============================================================ 贡献项（013）

FAnjiaoEquipContributions UAnjiaoItemSubsystem::GetEquipmentContributions(int64 InstanceId) const
{
	const FAnjiaoItemEntry* Entry = FindInstance(InstanceId);
	checkf(Entry != nullptr, TEXT("[Anjiao] API-ITEM-013: instance %lld not found."), InstanceId);
	if (Entry == nullptr) { return FAnjiaoEquipContributions(); }

	const bool bBroken = HasDuraAxis(*Entry) && DuraBandOf(*Entry) == EAnjiaoDuraBand::BROKEN;
	const FAnjiaoEquipmentRow* Equip = FindEquipRow(Entry->RowId);
	const int32 AcBonus = Equip ? Equip->AcBonus : 0;
	const bool bHasAc = Equip != nullptr && AcBonus != 0;
	const int32 StrReq = Equip ? Equip->StrRequirement : 0;

	checkf(StrengthResolver.IsSet(), TEXT("[Anjiao] API-ITEM-013: strength resolver (API-CHR-001) not bound."));
	const int32 CurrentStr = StrengthResolver.IsSet() ? StrengthResolver() : 0;

	const FAnjiaoItemCfgRow* PrereqRow = Cfg.FindRow(PrereqStr);
	checkf(PrereqRow != nullptr, TEXT("[Anjiao] API-ITEM-013: PREREQ-STR row missing — OPEN-0008."));
	const int32 PrereqAcDelta = PrereqRow ? PrereqRow->Numer : 0;
	const int32 PrereqMoveNumer = PrereqRow ? PrereqRow->Lower : 1000;
	const int32 PrereqMoveDenum = PrereqRow ? PrereqRow->Upper : 1000;

	return AnjiaoItemRules::ContributionsOf(InstanceId, bBroken, AcBonus, bHasAc, StrReq, CurrentStr,
		PrereqAcDelta, PrereqMoveNumer, PrereqMoveDenum, PrereqStr, CurrentSimSeconds());
}

// ============================================================ 维修报价与保养（014/015）

FAnjiaoRepairQuote UAnjiaoItemSubsystem::QuoteRepair(int64 InstanceId) const
{
	const FAnjiaoItemEntry* Entry = FindInstance(InstanceId);
	checkf(Entry != nullptr, TEXT("[Anjiao] API-ITEM-014: instance %lld not found."), InstanceId);
	checkf(Entry != nullptr && HasDuraAxis(*Entry), TEXT("[Anjiao] API-ITEM-014: instance has no durability axis."));
	if (Entry == nullptr || !HasDuraAxis(*Entry)) { return FAnjiaoRepairQuote(); }

	// 原配方：按产物行 ID 反查（内容快照；缺配方断言报号）。
	checkf(Content != nullptr, TEXT("[Anjiao] API-ITEM-014: content api not bound."));
	const FAnjiaoRecipeRow* Recipe = nullptr;
	// 遍历配方找产物匹配（快照只读口无按产物索引，本批线性查；规模小）。
	// 注：IAnjiaoContentApi 无 FindRecipeByProduct，经 FindRecipeRow 需行 ID ⇒ 用 UseRowIds 反查。
	const FAnjiaoItemRow* Item = RequireItemRow(Entry->RowId);
	if (Item != nullptr)
	{
		for (FName RecipeId : Item->UseRowIds)
		{
			const FAnjiaoRecipeRow* Candidate = Content->FindRecipeRow(RecipeId);
			if (Candidate != nullptr && Candidate->ProductId == Entry->RowId) { Recipe = Candidate; break; }
		}
	}
	checkf(Recipe != nullptr, TEXT("[Anjiao] API-ITEM-014: recipe for '%s' not found — OPEN-0008."), *Entry->RowId.ToString());
	if (Recipe == nullptr) { return FAnjiaoRepairQuote(); }

	TArray<FName> MatIds;
	TArray<int32> MatAmounts;
	for (const FAnjiaoItemAmount& A : Recipe->Inputs) { MatIds.Add(A.ItemRowId); MatAmounts.Add(A.Count); }

	// M4 奇物需同种奇物材料（材料行 ID 由 REPAIR-M4-MATERIAL 行给；缺行断言）。
	const FAnjiaoEquipmentRow* Equip = FindEquipRow(Entry->RowId);
	if (Equip != nullptr && Equip->MaterialTier == EAnjiaoMaterialTier::M4)
	{
		const FAnjiaoItemCfgRow* M4Row = nullptr;
		for (const TPair<FName, FAnjiaoItemCfgRow>& P : Cfg.Rows)
		{
			if (P.Value.Subject == SubjectRepairM4Material) { M4Row = &P.Value; break; }
		}
		checkf(M4Row != nullptr, TEXT("[Anjiao] API-ITEM-014: REPAIR-M4-MATERIAL row missing — OPEN-0008 (M4 需同种奇物)."));
		if (M4Row != nullptr) { MatIds.Add(M4Row->Band); MatAmounts.Add(1); }
	}

	const int32 MaxDura = MaxDuraOf(*Entry);
	const FAnjiaoItemRow* ItemRow = RequireItemRow(Entry->RowId);
	const EAnjiaoMaterialTier Tier = Equip ? Equip->MaterialTier : EAnjiaoMaterialTier::M0;
	const FName TierName = FName(FString::Printf(TEXT("M%d"), static_cast<int32>(Tier)));
	const FName QualityName = QualityShortName(Entry->Quality);
	int32 MatTierNumer = 1000, MatTierDenum = 1000, QualNumer = 1000, QualDenum = 1000;
	for (const TPair<FName, FAnjiaoItemCfgRow>& P : Cfg.Rows)
	{
		if (P.Value.Subject == SubjectMaterialDura && P.Value.Band == TierName && P.Value.Denum > 0)
		{ MatTierNumer = P.Value.Numer; MatTierDenum = P.Value.Denum; }
		if (P.Value.Subject == SubjectQualityDura && P.Value.Band == QualityName && P.Value.Denum > 0)
		{ QualNumer = P.Value.Numer; QualDenum = P.Value.Denum; }
	}

	const int32 RepairBasePct = CfgScalar(AnjiaoItemCfgIds::RepairBase); // 百分比基值走表（不裸写 100）
	return AnjiaoItemRules::QuoteRepairOf(Entry->CurrentDura, MaxDura, Entry->RepairCount,
		MatIds, MatAmounts, Recipe->WorkSeconds, Recipe->VigorCost,
		CfgScalar(RepairMaterialRatio), RepairBasePct, CfgScalar(RepairTimeRatio), RepairBasePct,
		CfgScalar(RepairVigorRatio), RepairBasePct, CfgScalar(RepairSurchargeFrom), CfgScalar(RepairSurchargeMult), RepairBasePct,
		ItemRow ? ItemRow->BaseDura : 0, MatTierNumer, MatTierDenum, QualNumer, QualDenum,
		CfgScalar(RepairDecayEvery), CfgScalar(RepairDecayAmount));
}

bool UAnjiaoItemSubsystem::ApplyMaintenance(int64 InstanceId, EAnjiaoMaintAction Action)
{
	FAnjiaoItemEntry* Entry = FindInstance(InstanceId);
	checkf(Entry != nullptr, TEXT("[Anjiao] API-ITEM-015: instance %lld not found."), InstanceId);
	if (Entry == nullptr) { return false; }
	if (!HasDuraAxis(*Entry))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Anjiao] API-ITEM-015: instance %lld has no durability axis — maintenance skipped."), InstanceId);
		return false;
	}
	FName MaintRowId;
	switch (Action)
	{
	case EAnjiaoMaintAction::OIL: MaintRowId = MaintOil; break;
	case EAnjiaoMaintAction::SHARPEN: MaintRowId = MaintSharpen; break;
	case EAnjiaoMaintAction::WAX: MaintRowId = MaintWax; break;
	case EAnjiaoMaintAction::FUMIGATE: MaintRowId = MaintFumigate; break;
	default: break;
	}
	const FAnjiaoItemCfgRow* MaintRow = Cfg.FindRow(MaintRowId);
	checkf(MaintRow != nullptr, TEXT("[Anjiao] API-ITEM-015: MAINT-* row '%s' missing — OPEN-0008."), *MaintRowId.ToString());
	if (MaintRow == nullptr) { return false; }

	// 保养写 MaintNextDueSimSeconds 并投到期绑定；不改耐久上限（上限衰减只由维修次数触发）。
	const int64 Now = CurrentSimSeconds();
	Entry->MaintNextDueSimSeconds = Now + MaintRow->Seconds;
	BindExpiry(InstanceId, MaintExpireCause(), NAME_None);
	return true;
}

// ============================================================ 消耗品与投射物（016/017）

bool UAnjiaoItemSubsystem::ApplyConsumable(int64 InstanceId, EAnjiaoConsumableKind Kind)
{
	FAnjiaoItemEntry* Entry = FindInstance(InstanceId);
	checkf(Entry != nullptr, TEXT("[Anjiao] API-ITEM-016: instance %lld not found."), InstanceId);
	if (Entry == nullptr) { return false; }

	if (Kind == EAnjiaoConsumableKind::THROW)
	{
		SpendProjectile(InstanceId); // THROW 转 017
		return true;
	}

	// DRINK/APPLY_WEAPON/APPLY_EQUIP：消耗一件；效果一律以贡献项交出（本组不持有增益位，归 B11）。
	if (Kind == EAnjiaoConsumableKind::APPLY_WEAPON || Kind == EAnjiaoConsumableKind::APPLY_EQUIP)
	{
		// 涂层/毒写 CoatingNextDueSimSeconds（生效期到期；时长行值 ⛔OPEN-0008 归内容批）。
		Entry->CoatingNextDueSimSeconds = CurrentSimSeconds(); // 时长行缺失时只记当前时刻（不猜时长）
	}
	RemoveItem(InstanceId, 1, FName(TEXT("ITM-USE-CONSUMABLE")));
	return true;
}

FAnjiaoProjectileSpentEvent UAnjiaoItemSubsystem::SpendProjectile(int64 InstanceId)
{
	FAnjiaoItemEntry* Entry = FindInstance(InstanceId);
	checkf(Entry != nullptr, TEXT("[Anjiao] API-ITEM-017: instance %lld not found."), InstanceId);
	FAnjiaoProjectileSpentEvent Out;
	if (Entry == nullptr) { return Out; }

	// 叠加上限 ⛔OPEN-0026：PROJ-CAP-* 行缺值即断言报号（消耗判定本身可实装）。
	const FAnjiaoItemCfgRow* CapRow = Cfg.FindRow(CapProjStack);
	checkf(CapRow != nullptr && CapRow->Numer > 0,
		TEXT("[Anjiao] API-ITEM-017: PROJ-CAP-* row missing/empty — OPEN-0026, no guessed stack cap."));
	if (CapRow == nullptr || CapRow->Numer <= 0) { return Out; }

	const FAnjiaoItemRow* Row = RequireItemRow(Entry->RowId);
	// 弹药类别判定：内容行检索标签 AMMO（Tags 是检索标签；类别轴 TYP-ITEM-KIND 由行查得，本批以标签承载）。
	const bool bAmmo = Row != nullptr && Row->Tags.Contains(FName(TEXT("AMMO")));
	checkf(bAmmo, TEXT("[Anjiao] API-ITEM-017: SpendProjectile on non-ammo row '%s' (ammo tag required)."), *Entry->RowId.ToString());
	if (!bAmmo) { return Out; }

	Entry->Quantity -= 1;
	Out.InstanceId = InstanceId;
	Out.RowId = Entry->RowId;
	Out.Remaining = Entry->Quantity;
	Out.AtSimSeconds = CurrentSimSeconds();
	ProjectileSubscribers.Broadcast(Out); // EVT-ITEM-005

	if (Entry->Quantity <= 0)
	{
		// 弹药无耐久轴 ⇒ 件数归零即移除实例（与损毁不删实例不冲突）。
		UnbindExpiry(InstanceId);
		for (FAnjiaoInventorySlot& Slot : Inventory.Slots) { Slot.InstanceIds.Remove(InstanceId); }
		Instances.Instances.RemoveAll([InstanceId](const FAnjiaoItemEntry& E) { return E.InstanceId == InstanceId; });
	}
	MaybeEmitEncBandChange();
	return Out;
}

// ============================================================ C9 维修计数递增（API-BLD-018 执行侧专用）

void UAnjiaoItemSubsystem::IncrementRepairCount(int64 InstanceId)
{
	// RepairCount 是 MOD-ITEM 之外唯一被允许改的装备侧字段（GWT-ITEM-02 / GWT-BLD-06 唯一例外），且只能加一。
	// 本口不写 CurrentDura（耐久当前值唯一 writer 仍是 API-ITEM-011）。
	FAnjiaoItemEntry* Entry = FindInstance(InstanceId);
	checkf(Entry != nullptr, TEXT("[Anjiao] IncrementRepairCount: instance %lld not found."), InstanceId);
	if (Entry == nullptr) { return; }
	Entry->RepairCount += 1;
}

// ============================================================ 到期绑定（018）

FName UAnjiaoItemSubsystem::SettlerOf(FName RowId) const
{
	const FAnjiaoItemRow* Row = Content ? Content->FindItemRow(RowId) : nullptr;
	if (Row == nullptr) { return FName(TEXT("MOD-ITEM")); }
	if (Row->Category == EAnjiaoItemCategory::FOOD) { return FName(TEXT("MOD-FOOD")); }
	// 尸体（CREATURE 产出）归 MOD-ECO（C10 兑现 C6 预告接缝）：
	// 尸体行 = 某生物行 Drops 产出的物品行（SourceRowIds 含生物行 ID 反查）。
	// 判据：物品行 SourceRowIds 指向任一生物行 ⇒ 尸体 ⇒ Settler=MOD-ECO。
	if (Content != nullptr)
	{
		for (const FName& SrcRowId : Row->SourceRowIds)
		{
			if (Content->FindCreatureRow(SrcRowId) != nullptr)
			{
				return FName(TEXT("MOD-ECO"));
			}
		}
	}
	return FName(TEXT("MOD-ITEM"));
}

void UAnjiaoItemSubsystem::EnqueueBinding(FAnjiaoSpoilageBinding& Binding)
{
	checkf(Clock.IsValid(), TEXT("[Anjiao] API-ITEM-018: clock not bound — cannot enqueue expiry (no silent drop)."));
	if (!Clock.IsValid()) { return; }
	const int64 SeqId = Clock->EnqueueExpiry(EAnjiaoExpiryCategory::SPOILAGE,
		Binding.DeadlineSimSeconds, FName(TEXT("ITEM")), Binding.RowId);
	Binding.QueueSeqId = SeqId;
}

void UAnjiaoItemSubsystem::BindExpiry(int64 InstanceId, EAnjiaoWearCause CauseOnExpire, FName SlowdownSourceRowId)
{
	FAnjiaoItemEntry* Entry = FindInstance(InstanceId);
	checkf(Entry != nullptr, TEXT("[Anjiao] API-ITEM-018: instance %lld not found."), InstanceId);
	if (Entry == nullptr) { return; }
	const FAnjiaoItemRow* Row = RequireItemRow(Entry->RowId);
	if (Row == nullptr) { return; }

	checkf(Clock.IsValid(), TEXT("[Anjiao] API-ITEM-018: clock not bound."));
	if (!Clock.IsValid()) { return; }

	// 截止时刻：保养/涂层到期用实例上的绝对时刻（015/016 已写）；腐坏用 API-WRL-007 换算。
	int64 Deadline = -1;
	if (CauseOnExpire == MaintExpireCause() && Entry->MaintNextDueSimSeconds >= 0)
	{
		Deadline = Entry->MaintNextDueSimSeconds;
	}
	else if (Row->bSpoils && Row->SpoilPeriodDays > 0)
	{
		// 截止经 API-WRL-007 换算绝对模拟秒（不存剩余量）。
		Deadline = Clock->DeadlineOf(Row->SpoilPeriodDays, 0, 0);
	}
	else
	{
		// 无腐坏行且非保养到期 → 不投并记信息（生皮会坏、鞣革不坏 = 表行差异，不是代码分支）。
		UE_LOG(LogTemp, Verbose, TEXT("[Anjiao] API-ITEM-018: row '%s' has no spoilage — not enqueued."), *Entry->RowId.ToString());
		return;
	}

	// 同实例再投即取代（先撤旧绑定）。
	UnbindExpiry(InstanceId);

	FAnjiaoSpoilageBinding Binding;
	Binding.InstanceId = InstanceId;
	Binding.RowId = Entry->RowId;
	Binding.DeadlineSimSeconds = Deadline;
	Binding.SlowdownSourceRowId = SlowdownSourceRowId; // 只传来源行 ID，不传倍率值（值归 B8）
	Binding.CauseOnExpire = CauseOnExpire;
	Binding.Settler = SettlerOf(Entry->RowId);
	EnqueueBinding(Binding);
	Spoilage.Bindings.Add(Binding);
}

int32 UAnjiaoItemSubsystem::UnbindExpiry(int64 InstanceId)
{
	int32 Removed = 0;
	for (int32 i = Spoilage.Bindings.Num() - 1; i >= 0; --i)
	{
		if (Spoilage.Bindings[i].InstanceId == InstanceId)
		{
			// 队列项撤销（C6 补时钟 RemoveExpiry；不存在返回 0 幂等）。
			if (Clock.IsValid()) { Clock->RemoveExpiry(Spoilage.Bindings[i].QueueSeqId); }
			Spoilage.Bindings.RemoveAt(i);
			++Removed;
		}
	}
	return Removed;
}

void UAnjiaoItemSubsystem::OnExpiry(const FAnjiaoExpiryEntry& Entry)
{
	// 按实例级明细面找绑定（队列项 OwnerId 只承载行 ID，实例寻址靠 RUN-SPOILAGE）。
	for (int32 i = 0; i < Spoilage.Bindings.Num(); ++i)
	{
		const FAnjiaoSpoilageBinding& Binding = Spoilage.Bindings[i];
		if (Binding.QueueSeqId != Entry.SeqId) { continue; }

		FAnjiaoItemExpiredEvent Ev;
		Ev.InstanceId = Binding.InstanceId;
		Ev.RowId = Binding.RowId;
		Ev.Cause = Binding.CauseOnExpire;
		Ev.Settler = Binding.Settler;
		Ev.AtSimSeconds = CurrentSimSeconds();
		ExpiredSubscribers.Broadcast(Ev); // EVT-ITEM-004 逐项各发一条，快进不合并

		// 装备时间型 → 本模块 011；食材/尸体结算归 MOD-FOOD/MOD-ECO（经 Settler 回调，不订阅本事件）。
		if (Binding.Settler == FName(TEXT("MOD-ITEM")))
		{
			ApplyWear(Binding.InstanceId, Binding.CauseOnExpire, EAnjiaoDamageType::BLUNT);
		}
		Spoilage.Bindings.RemoveAt(i);
		return;
	}
	// 队列项无对应绑定 = 已被撤销（幂等）；不静默丢到期，记诊断。
	UE_LOG(LogTemp, Verbose, TEXT("[Anjiao] API-ITEM-018: expiry SeqId %lld has no binding (already unbound)."), Entry.SeqId);
}

// ============================================================ 装束预设（019）

void UAnjiaoItemSubsystem::SavePreset(int32 Index, FName Name, const TMap<EAnjiaoSlot, FName>& SlotRows)
{
	checkf(Index >= 0 && Index < PresetCount, TEXT("[Anjiao] API-ITEM-019: preset index %d out of range (PresetCount)."), Index);
	if (Index < 0 || Index >= PresetCount) { return; }
	for (const TPair<EAnjiaoSlot, FName>& Pair : SlotRows)
	{
		checkf(!Pair.Value.IsNone(), TEXT("[Anjiao] API-ITEM-019: empty row id in preset slot."));
	}
	while (Presets.Presets.Num() <= Index) { Presets.Presets.Add(FAnjiaoPresetEntry()); }
	Presets.Presets[Index].Name = Name;
	Presets.Presets[Index].SlotRows = SlotRows; // 存行 ID 非实例号（换同型武器不失效）
	Equipped.ActivePresetIndex = Index;
}

FAnjiaoPresetGap UAnjiaoItemSubsystem::GetPresetGap(int32 Index) const
{
	checkf(Index >= 0 && Index < PresetCount, TEXT("[Anjiao] API-ITEM-019: preset index %d out of range."), Index);
	FAnjiaoPresetGap Out;
	if (Index < 0 || Index >= PresetCount || Index >= Presets.Presets.Num()) { return Out; }
	const FAnjiaoPresetEntry& Preset = Presets.Presets[Index];

	for (const TPair<EAnjiaoSlot, FName>& Pair : Preset.SlotRows)
	{
		// 背包里有几件可用（按行 ID 匹配；只提示不自动换）。
		bool bFound = false;
		for (const FAnjiaoItemEntry& Entry : Instances.Instances)
		{
			if (Entry.RowId == Pair.Value)
			{
				Out.AvailableInstanceIds.Add(Entry.InstanceId);
				bFound = true;
			}
		}
		if (!bFound) { Out.MissingSlots.Add(Pair.Key); }
		const FAnjiaoItemCfgRow* SwapRow = RequireSwapRow(Pair.Key);
		if (SwapRow != nullptr) { Out.TotalSwapSeconds += SwapRow->Seconds; }
	}
	return Out;
}

// ============================================================ C7 存档采集/恢复（生产路径）

void UAnjiaoItemSubsystem::ExportState(FAnjiaoItemInstances& OutInstances, FAnjiaoInventory& OutInventory,
	FAnjiaoEquipped& OutEquipped, FAnjiaoSpoilageBindings& OutSpoilage, FAnjiaoItemPresets& OutPresets) const
{
	// W5 收面的 MOD-ITEM 份：只读值拷贝（发号器随面取出）。
	OutInstances = Instances;
	OutInventory = Inventory;
	OutEquipped = Equipped;
	OutSpoilage = Spoilage;
	OutPresets = Presets;
}

void UAnjiaoItemSubsystem::ImportState(FAnjiaoItemInstances&& InInstances, FAnjiaoInventory&& InInventory,
	FAnjiaoEquipped&& InEquipped, FAnjiaoSpoilageBindings&& InSpoilage, FAnjiaoItemPresets&& InPresets)
{
	// SEQ-LOAD L8/L9 的 MOD-ITEM 份：发号器逐字恢复，禁重算（GWT-ITEM-06/D-10）。
	Instances = MoveTemp(InInstances);
	Inventory = MoveTemp(InInventory);
	Equipped = MoveTemp(InEquipped);
	Spoilage = MoveTemp(InSpoilage);
	Presets = MoveTemp(InPresets);
	bEncBandInitialized = false; // 读档后首次查档即正确档（派生量零落盘）
}

// ============================================================ 测试夹具

#if WITH_DEV_AUTOMATION_TESTS
void UAnjiaoItemSubsystem::InitializeWithConfigForTest(FAnjiaoItemCfgView&& View, UAnjiaoClockSubsystem* InClock, const IAnjiaoContentApi* InContent)
{
	// 与生产 LoadItemConfig 同一条成型路径：档边界行集（EncBandRows/DuraBandRows）由 BuildConfigView 派生。
	TMap<FName, FAnjiaoItemCfgRow> Rows = MoveTemp(View.Rows);
	BuildConfigView(Rows);
	ValidateConfig();
	Cfg.bReady = true;
	Clock = InClock;
	Content = InContent;
	if (Clock.IsValid())
	{
		Clock->RegisterExpiryHandler(EAnjiaoExpiryCategory::SPOILAGE,
			FAnjiaoExpiryHandler::CreateUObject(this, &UAnjiaoItemSubsystem::OnExpiry));
	}
}
#endif