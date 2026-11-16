// Anjiao · UAnjiaoPressureTickService 实现（C4；JOB-PRESSURE-TICK 宿主，World 级）。
// 本服务只加载配置 + 注册节拍 + 驱动组件，不持压力值、零规则零数值（判定在 UAnjiaoCharacterComponent）。
// 启动断言（GWT-ATTR-08）：缺被引用行 / RATE 行 RoundingMode 缺 → 报 OPEN-0223 + 行 ID，禁回退默认值。
#include "Character/AnjiaoPressureTickService.h"
#include "Character/AnjiaoCharacterComponent.h"
#include "World/AnjiaoClockSubsystem.h"
#include "Data/AnjiaoCheckedTableLoad.h"
#include "Services/AnjiaoStackRules.h"
#include "State/AnjiaoCombatState.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"

using namespace AnjiaoPressureCfgIds;

void UAnjiaoPressureTickService::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// 不在 Initialize 自动加载（同 C3 时钟 LoadCalendar 模式）：生产唯一加载点 = 装配根 AssembleWorld
	// 显式调 LoadPressureConfig（SEQ-BOOT）。空表 ⛔OPEN-0008 时断言只发生在游戏启动，不炸编辑器_boot。
}

void UAnjiaoPressureTickService::Deinitialize()
{
	ClearClockProvider();
	Characters.Reset();
	Super::Deinitialize();
}

bool UAnjiaoPressureTickService::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	// 游戏世界与编辑器预览世界承载节拍；Inactive/Preview 等不跑（与 WorldIndex 同型）。
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE || WorldType == EWorldType::Editor;
}

void UAnjiaoPressureTickService::LoadPressureConfig()
{
	checkf(!Cfg.bReady, TEXT("[Anjiao] SEQ-BOOT: DT_PressureCfg must form exactly once (C4 MOD-CHR)."));

	TMap<FName, FAnjiaoPressureCfgRow> Rows;
	const TArray<FName> Fields = AnjiaoCheckedTableLoad::FieldSet({
		TEXT("Id"), TEXT("Pressure"), TEXT("Kind"), TEXT("Lower"), TEXT("Upper"),
		TEXT("Numer"), TEXT("Denum"), TEXT("RoundingMode"), TEXT("Band"), TEXT("SourceRef") });
	AnjiaoCheckedTableLoad::LoadTableChecked<FAnjiaoPressureCfgRow>(
		TEXT("/Game/Data/DT_PressureCfg.DT_PressureCfg"),
		FAnjiaoPressureCfgRow::StaticStruct(), Fields, &FAnjiaoPressureCfgRow::Id, Rows,
		TEXT("Anjiao SEQ-BOOT (C4 MOD-CHR pressure cfg)"));

	BuildConfigView(Rows);

	// 注册节拍：向进程级时钟登记 pressure provider（JOB-PRESSURE-TICK 进 AdvanceTo 边界集）。
	if (UWorld* World = GetWorld())
	{
		if (UGameInstance* GI = World->GetGameInstance())
		{
			if (UAnjiaoClockSubsystem* Clock = GI->GetSubsystem<UAnjiaoClockSubsystem>())
			{
				RegisterClockProvider(Clock);
			}
		}
	}

	UE_LOG(LogTemp, Log,
		TEXT("[Anjiao] PressureCfg formed (SEQ-BOOT, C4): rows=%d. Row values ⛔OPEN-0008 belong to content-import; ")
		TEXT("missing referenced rows / RATE RoundingMode assert with OPEN-0223 (GWT-ATTR-08)."), Cfg.Rows.Num());
}

void UAnjiaoPressureTickService::BuildConfigView(const TMap<FName, FAnjiaoPressureCfgRow>& Rows)
{
	Cfg = FAnjiaoPressureCfgView();
	Cfg.Rows = Rows;
	for (const TPair<FName, FAnjiaoPressureCfgRow>& P : Rows)
	{
		if (P.Value.Kind == EAnjiaoCfgKind::BAND_EDGE)
		{
			Cfg.BandRows.FindOrAdd(P.Value.Pressure).Add(P.Value);
		}
	}
	// 档边界行按 Lower 升序（派生确定性与表行录入顺序无关）。
	for (TPair<EAnjiaoPressureId, TArray<FAnjiaoPressureCfgRow>>& Pair : Cfg.BandRows)
	{
		Pair.Value.Sort([](const FAnjiaoPressureCfgRow& A, const FAnjiaoPressureCfgRow& B) { return A.Lower < B.Lower; });
	}
	ValidateConfig();
	Cfg.bReady = true;
}

void UAnjiaoPressureTickService::ValidateConfig() const
{
	// GWT-ATTR-08：被引用行缺失 / RATE 行 RoundingMode 缺 → 启动断言报 OPEN-0223 + 行 ID，禁回退默认值。
	// 三压力各须有 BAND_EDGE 行（41 §1：缺行不得默认最高档）。
	for (EAnjiaoPressureId P : { EAnjiaoPressureId::HUNGER, EAnjiaoPressureId::VIGOR, EAnjiaoPressureId::SANITY })
	{
		const TArray<FAnjiaoPressureCfgRow>* Bands = Cfg.FindBandRows(P);
		checkf(Bands != nullptr && Bands->Num() > 0,
			TEXT("[Anjiao] SEQ-BOOT OPEN-0223: DT_PressureCfg 缺压力 %d 的 BAND_EDGE 行（GWT-ATTR-08，禁默认档）"),
			static_cast<int32>(P));
	}
	// 体力恢复 RATE 行：须存在、分母非零、RoundingMode 已裁决（OPEN-0223 ✅ ACCUMULATE；缺值即断言）。
	const FAnjiaoPressureCfgRow* Rate = Cfg.FindRow(RateVigorRegen);
	checkf(Rate != nullptr,
		TEXT("[Anjiao] SEQ-BOOT OPEN-0223: DT_PressureCfg 缺 PRS-RATE-VIGOR-REGEN 行（GWT-ATTR-08，取整口径禁猜）"));
	// FCheckScope 计数并继续（不展开 callee）：checkf 失败后不得解引用空 Rate（同 C3 ValidateCalendarView 手法）。
	// 生产路径 checkf 已终止进程，此守卫只为测试捕获态安全；缺行时 Denum 检查跳过，计数仍恰 1。
	if (Rate != nullptr)
	{
		checkf(Rate->Denum != 0,
			TEXT("[Anjiao] SEQ-BOOT OPEN-0223: PRS-RATE-VIGOR-REGEN Denum=0（进位分母不得为零）"));
	}
	// 周期行（JOB-PRESSURE-TICK 驱动）须存在。
	for (FName PeriodRow : { PeriodVigorRegen, PeriodHungerHp, PeriodSanityDark })
	{
		checkf(Cfg.FindRow(PeriodRow) != nullptr,
			TEXT("[Anjiao] SEQ-BOOT OPEN-0223: DT_PressureCfg 缺周期行 %s（GWT-ATTR-08）"), *PeriodRow.ToString());
	}
}

void UAnjiaoPressureTickService::RegisterCharacter(UAnjiaoCharacterComponent* Comp)
{
	if (Comp == nullptr)
	{
		return;
	}
	Comp->InitializeWithConfig(Cfg);
	// 时钟读数接缝：即时写入口发沿时取当前绝对 SimSeconds 盖戳（32 §3 载荷带绝对时刻）。
	TWeakObjectPtr<UAnjiaoClockSubsystem> WeakClock = BoundClock;
	Comp->SetSimSecondsResolver([WeakClock]() -> int64
	{
		UAnjiaoClockSubsystem* C = WeakClock.Get();
		return C ? C->GetSimSeconds() : 0;
	});
	// ✅ C5 API-CHT-003 接缝兑现：实时值合算外包 MOD-CHT（FORM-STACK-01，本模块零叠加规则）。
	// 基础值 + 修改器列表 → 叠加求值（同池取最高、池间相加）；修改器池名按属性维度 [技术值]（记 C5 回执）。
	Comp->SetStackResolver([](EAnjiaoAbility Attr, int32 Base, const TArray<FAnjiaoAbilityModifier>& Mods) -> int32
	{
		TArray<FAnjiaoStackContribution> Items;
		for (const FAnjiaoAbilityModifier& M : Mods)
		{
			if (M.Attr != Attr)
			{
				continue; // 只合算本属性维度的修改器
			}
			FAnjiaoStackContribution Item;
			Item.Pool = FName(FString::Printf(TEXT("ABILITY_%d"), static_cast<int32>(Attr)));
			Item.Kind = EAnjiaoStackKind::ADDITIVE;
			Item.Value = M.Delta;
			Item.SourceId = M.SourceId;
			Items.Add(MoveTemp(Item));
		}
		return Base + AnjiaoStackRules::EvaluateStacks(Items).Total;
	});
	// ⛔ HealSink / DamageSink 接缝保持条件式（C4 既定设计）：可伤组件由创建链 B15 / 怪物 B13 生成并登记，
	//    届时经 CombatSubsystem::RegisterDamageable 绑定治疗投递（API-CHT-005）与归零扣血（INTERNAL_FAILURE 管线）。
	//    C5 管线能力已就绪（UAnjiaoDamageableComponent），生产宿主待 B15；未绑定则只记账/只出位（不扣血）。
	Characters.AddUnique(Comp);
}

void UAnjiaoPressureTickService::UnregisterCharacter(UAnjiaoCharacterComponent* Comp)
{
	Characters.RemoveAll([&](const TWeakObjectPtr<UAnjiaoCharacterComponent>& W) { return W.Get() == Comp; });
}

UAnjiaoCharacterComponent* UAnjiaoPressureTickService::GetPrimaryCharacter() const
{
	// 单玩家首版一 World 一角色（ADR-S-0025）：取首个有效登记组件；无角色返回 nullptr（桥据此跳过角色面）。
	for (const TWeakObjectPtr<UAnjiaoCharacterComponent>& W : Characters)
	{
		if (UAnjiaoCharacterComponent* C = W.Get())
		{
			return C;
		}
	}
	return nullptr;
}

// ---- pressure provider 回调（遍历已登记组件；时钟只调函数不含规则，I-10） ----

int64 UAnjiaoPressureTickService::ProviderNextDue() const
{
	int64 Earliest = MAX_int64;
	for (const TWeakObjectPtr<UAnjiaoCharacterComponent>& W : Characters)
	{
		if (UAnjiaoCharacterComponent* C = W.Get())
		{
			Earliest = FMath::Min(Earliest, C->GetNextPressureDue());
		}
	}
	return Earliest;
}

void UAnjiaoPressureTickService::ProviderSettleTo(int64 SimSeconds)
{
	for (const TWeakObjectPtr<UAnjiaoCharacterComponent>& W : Characters)
	{
		if (UAnjiaoCharacterComponent* C = W.Get())
		{
			C->AdvancePressuresTo(SimSeconds);
		}
	}
}

void UAnjiaoPressureTickService::ProviderBeginTransaction()
{
	for (const TWeakObjectPtr<UAnjiaoCharacterComponent>& W : Characters)
	{
		if (UAnjiaoCharacterComponent* C = W.Get())
		{
			C->BeginBandTransaction();
		}
	}
}

void UAnjiaoPressureTickService::ProviderFlushEvents(int64 SimSeconds)
{
	for (const TWeakObjectPtr<UAnjiaoCharacterComponent>& W : Characters)
	{
		if (UAnjiaoCharacterComponent* C = W.Get())
		{
			C->FlushBandEvents(SimSeconds);
		}
	}
}

void UAnjiaoPressureTickService::ProviderDailySettle(int64 AnchorSimSeconds)
{
	for (const TWeakObjectPtr<UAnjiaoCharacterComponent>& W : Characters)
	{
		if (UAnjiaoCharacterComponent* C = W.Get())
		{
			C->DailySettlement(AnchorSimSeconds);
		}
	}
}

void UAnjiaoPressureTickService::RegisterClockProvider(UAnjiaoClockSubsystem* Clock)
{
	if (Clock == nullptr)
	{
		return;
	}
	TWeakObjectPtr<UAnjiaoPressureTickService> WeakThis(this);
	FAnjiaoPressureTickProvider Provider;
	Provider.GetNextDue = [WeakThis]() -> int64
	{
		UAnjiaoPressureTickService* S = WeakThis.Get();
		return S ? S->ProviderNextDue() : MAX_int64;
	};
	Provider.SettleTo = [WeakThis](int64 T)
	{
		if (UAnjiaoPressureTickService* S = WeakThis.Get()) { S->ProviderSettleTo(T); }
	};
	Provider.BeginTransaction = [WeakThis]()
	{
		if (UAnjiaoPressureTickService* S = WeakThis.Get()) { S->ProviderBeginTransaction(); }
	};
	Provider.FlushEvents = [WeakThis](int64 T)
	{
		if (UAnjiaoPressureTickService* S = WeakThis.Get()) { S->ProviderFlushEvents(T); }
	};
	Provider.DailySettle = [WeakThis](int64 Anchor)
	{
		if (UAnjiaoPressureTickService* S = WeakThis.Get()) { S->ProviderDailySettle(Anchor); }
	};
	Clock->RegisterPressureTickProvider(MoveTemp(Provider));
	BoundClock = Clock;
}

void UAnjiaoPressureTickService::ClearClockProvider()
{
	if (UAnjiaoClockSubsystem* Clock = BoundClock.Get())
	{
		Clock->ClearPressureTickProvider();
	}
	BoundClock = nullptr;
}

#if WITH_DEV_AUTOMATION_TESTS
void UAnjiaoPressureTickService::InitializeWithConfigForTest(FAnjiaoPressureCfgView&& View, UAnjiaoClockSubsystem* Clock)
{
	// 测试夹具：直构视图（绕过资产加载），启动断言仍走同一条 ValidateConfig。
	Cfg = MoveTemp(View);
	ValidateConfig();
	Cfg.bReady = true;
	RegisterClockProvider(Clock);
}
#endif