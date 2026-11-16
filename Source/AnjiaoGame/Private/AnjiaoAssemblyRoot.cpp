// Anjiao · the single assembly root (C1, ARC-TOPOLOGY D-7).
// 全工程 API-* 实现指针的唯一赋值点（Scripts/topo_check.py 强制）。只做注入，零业务规则（B-4）。
#include "AnjiaoAssemblyRoot.h"
#include "Services/AnjiaoServiceRegistry.h"
#include "Data/AnjiaoContentSubsystem.h"
#include "World/AnjiaoClockSubsystem.h"
#include "World/AnjiaoWorldIndexSubsystem.h"
#include "Character/AnjiaoPressureTickService.h"
#include "Services/AnjiaoCombatApi.h"
#include "Combat/AnjiaoCombatSubsystem.h"
#include "Combat/AnjiaoDiceService.h"
#include "Item/AnjiaoItemSubsystem.h"
#include "Input/AnjiaoActionGateSubsystem.h"
#include "Progression/AnjiaoProgressionComponent.h"
#include "Facility/AnjiaoFacilitySubsystem.h"
#include "Food/AnjiaoFoodSubsystem.h"
#include "Eco/AnjiaoEcoSubsystem.h"
#include "Magic/AnjiaoMagicSubsystem.h"
#include "Economy/AnjiaoEconomySubsystem.h"
#include "Dungeon/AnjiaoDungeonSubsystem.h"
#include "Character/AnjiaoCharacterComponent.h"
#include "Combat/AnjiaoDamageableComponent.h"
#include "AnjiaoSaveSubsystem.h"
#include "Save/AnjiaoSaveWorldBridge.h"
#include "AnjiaoUiService.h"
#include "AnjiaoGameSession.h"
#include "Misc/Paths.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

void AnjiaoAssemblyRoot::AssembleProcess(UGameInstance* GameInstance)
{
	// ============================================================================
	// 进程域绑定表（D-7 唯一点）。归属批次实装时在此补一行，
	// 不得在别处绑定、不得造 stub 实现、不得猜值（L3 / ADR-S-0026 D-3）。
	// 宿主 = GameInstance 级 Subsystem（ARC-OWNERSHIP D-1/D-2 白名单三件 + MOD-SAV）。
	//
	// ✅ C2（数据管线）已兑现：内容表/资产绑定只读快照访问口（ARC-DATAPIPELINE / ADR-S-0012）。
	//    绑定 id = "ContentSnapshot"（非编号 API-*，不预占号段 L10）；实现体在 AnjiaoSim，
	//    由 GameInstance SubsystemCollection 持有（注册表只弱观察，GC 规则 D-3）。
	// ✅ C3（MOD-WRL）已兑现：时钟/日历（API-WRL-001~008，IAnjiaoClockApi）。
	//    绑定 id = "WorldClock"；宿主进程级（ARC-OWNERSHIP D-2 白名单第①件，跨 World 不销毁）。
	//    LoadCalendar 在 SEQ-BOOT 世界生成之前（模块卡 §3）；缺行启动断言报 OPEN 号（GWT-WRL-07）。
	// ✅ C7（MOD-SAV）已兑现：存档会话（API-SAV-001~010 + DAILY，IAnjiaoSaveApi）。
	//    绑定 id = "SaveSession"；宿主进程级（ARC-OWNERSHIP D-2 白名单第④件，跨 World 不销毁）。
	//    BootSaveSession 跑 SEQ-BOOT B6~B8（面清单自检 + 读设置 + 读索引，只列不载）；桥与战斗读数在世界域注入。
	// ============================================================================
	checkf(GameInstance, TEXT("[Anjiao] AssembleProcess: GameInstance host is null (D-7)."));

	UAnjiaoContentSubsystem* Content = GameInstance->GetSubsystem<UAnjiaoContentSubsystem>();
	checkf(Content, TEXT("[Anjiao] AssembleProcess: UAnjiaoContentSubsystem missing — host whitelist broken (D-2)."));
	Content->LoadContent(); // SEQ-BOOT：启动期一次成型，二次装载即断言（ADR-S-0012 I-2）。
	ANJIAO_BIND_API_PROCESS(FName(TEXT("ContentSnapshot")), Content);

	UAnjiaoClockSubsystem* Clock = GameInstance->GetSubsystem<UAnjiaoClockSubsystem>();
	checkf(Clock, TEXT("[Anjiao] AssembleProcess: UAnjiaoClockSubsystem missing — host whitelist broken (D-2)."));
	Clock->LoadCalendar(); // SEQ-BOOT：日历一次成型；先于世界生成（否则首日结算丢失）。
	ANJIAO_BIND_API_PROCESS(FName(TEXT("WorldClock")), Clock);

	UAnjiaoSaveSubsystem* Save = GameInstance->GetSubsystem<UAnjiaoSaveSubsystem>();
	checkf(Save, TEXT("[Anjiao] AssembleProcess: UAnjiaoSaveSubsystem missing — host whitelist broken (D-2)."));
	// SEQ-BOOT B6~B8：存档根目录 = 项目 Saved/SaveGames（一槽一文件 + 索引 + 设置）。
	const FString SaveDir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SaveGames"));
	Save->BootSaveSession(SaveDir);
	ANJIAO_BIND_API_PROCESS(FName(TEXT("SaveSession")), Save);

	UE_LOG(LogTemp, Log,
		TEXT("[Anjiao] Assembly root (process): 3 API services bound (ContentSnapshot C2, WorldClock C3, SaveSession C7); bridge injected at world scope (D-7)."));
}

void AnjiaoAssemblyRoot::DisassembleProcess()
{
	FAnjiaoServiceRegistry::Get().UnbindAllProcess();
	UE_LOG(LogTemp, Log, TEXT("[Anjiao] Assembly root (process): unbound all (GameInstance shutdown)."));
}

void AnjiaoAssemblyRoot::AssembleWorld(UWorld* World)
{
	// ============================================================================
	// World 域绑定表（D-7 唯一点）。归属批次实装时在此补一行。
	// 宿主 = World 级 Subsystem / 服务（ARC-OWNERSHIP D-1）。
	//
	// ✅ C3（MOD-WRL）已兑现：空间索引（API-WRL-009~011，IAnjiaoWorldIndexApi）。
	//    绑定 id = "WorldIndex"；宿主 World 级（探索进度按 World 分仓，主世界不因进地牢丢失）。
	// ✅ C4（MOD-CHR）已兑现：属性/三压力节拍服务（CG-ATTR，JOB-PRESSURE-TICK）。
	//    绑定 id = "CharacterPressure"（非编号 API-*，不预占号段 L10）；宿主 World 级 UWorldSubsystem。
	//    LoadPressureConfig 在 SEQ-BOOT 显式调用（同 C3 LoadCalendar）；缺行启动断言报 OPEN-0223（GWT-ATTR-08）。
	//    每角色 IAnjiaoCharacterApi 由 UAnjiaoCharacterComponent 实现，B15 创建链生成时经 RegisterCharacter 登记。
	// ✅ C5（MOD-CHT）已兑现：骰子唯一入口（非 UObject，ARC-RNG）+ 战斗服务（API-CHT-006 / 可伤组件登记）。
	//    绑定 id = "CombatDice"（共享指针，宿主 UAnjiaoCombatSubsystem 持 TSharedRef）+ "CombatService"。
	//    LoadCombatConfig 在 SEQ-BOOT 显式调用（同 C3/C4）；缺 CRIT-* 行启动断言报 OPEN-0008（GWT-CHT-07）。
	//    叠加统一服务 API-CHT-003 是静态纯函数（AnjiaoStackRules），不经注册表（编译期供给，同 API-WRL-012）。
	// ✅ C6（MOD-ITEM）已兑现：容器/堆叠/重量轨/耐久两层 + 实例发号器（API-ITEM-001~020）。
	//    绑定 id = "ItemService"；宿主 World 级 UWorldSubsystem（物品宿主是容器不是持物者，D-7）。
	//    LoadItemConfig 在 SEQ-BOOT 显式调用（同 C3/C4/C5）；四组空列接缝被请求时断言报号（GWT-ITEM-07）。
	//    角色登记（RegisterCharacter）归创建链 B15；C6 测试夹具直注。上游接缝：API-CHR-005/001/004 + 时钟。
	// ✅ C7（MOD-SAV）已兑现：面采集/回写桥（IAnjiaoSaveBridge 的 Sim 侧实现）。
	//    绑定 id = "SaveWorldBridge"；宿主 World 级。装配根把桥注入进程级 Save 会话（SetBridge）。
	//    战斗态读数接缝（API-INP-005）归 C8：本批不注入 ⇒ CanSaveNow 保守拒绝 + Development 断言（D-7，禁默认放行）；
	//    C7 测试经夹具注入战斗读数。PIE 冒烟只验装配绑定，不触发存档（同 C3~C6 上游闸门先挡手法）。
	// ✅ C8（MOD-INP）已兑现：动作门控（API-INP-001~007，IAnjiaoInputApi）+ T1 JOB-ACTION-TICK。
	//    绑定 id = "ActionGate"；宿主 World 级 UTickableWorldSubsystem（地牢与地表同一 World，只有一份）。
	//    LoadActionConfig 在 SEQ-BOOT 显式调用；缺行启动断言报 OPEN-0008/0016（GWT-INP-05）。
	//    战斗态读数（API-INP-005）注入进程级 Save 会话（SetCombatReadout）⇒ CanSaveNow 闸门兑现（GWT-SAV-11）。
	//    成长组件（MOD-CLS）是 Actor 级，随角色 Pawn 生成（创建链 B15）；本批经装配根挂采集/移动组件。
	// ✅ C9（MOD-BLD/MOD-FOOD）已兑现：设施调度（API-BLD-001~020 + S3/S6）+ 食谱/腐坏/日代谢（API-FOOD-001~016 + S2）。
	//    绑定 id = "FacilityService"/"FoodService"；宿主 World 级。LoadXxxConfig 在 SEQ-BOOT 显式调用；
	//    缺行启动断言报 OPEN-0008（GWT-BLD-07/GWT-FOOD-07）。日结算经时钟 provider 钩子（S2/S3/S6，零新 JOB）。
	//    腐坏结算订阅 EVT-ITEM-004（Settler=MOD-FOOD）；日代谢四参数经角色 MetabolismResolver 注入（计账仍归 CHR）。
	// ✅ C10（MOD-ECO/MOD-MGC）已兑现：生态结算（API-ECO-001~009 + GATHER/TRAIL/CARCASS/THERMAL/DAILY + S5）
	//    + 法术增益位（API-MGC-003~015 + DAILY + S2 MGC 半边）。绑定 id = "EcoService"/"MagicService"；宿主 World 级。
	//    LoadXxxConfig 在 SEQ-BOOT 显式调用；缺行启动断言报 OPEN-0008/0021/0229（GWT-ECO-06/GWT-MGC-06）。
	//    尸体结算订阅 EVT-ITEM-004（Settler=MOD-ECO）；料理增益经 BuffRequestSink → API-MGC-012 唯一入料口。
	//    失温后果经 THERMAL-* 已决行（OPEN-0229，ADR-0028 第 9 条）；日结算经时钟 provider 钩子（S2/S5，零新 JOB）。
	// ✅ C11（MOD-ECON/MOD-DUN）已兑现：定价交易（进程级 EconomyService，🧊 冻结面零代码）+ 地牢撤离（World 级 DungeonService）。
	//    LoadXxxConfig 在 SEQ-BOOT 显式调用；缺行启动断言报 OPEN-0008/0203（GWT-ECON-10/GWT-DUN-05）。
	//    经济零 RUN 态（定价/交易全派生）；地牢持实例/保险/唯一性首通鲸尸，零新 JOB/EXP（全事件驱动）。
	// ⛔ 接缝 C12（MOD-UI）：只读 HUD 与意图 + 五链贯通验收 → ANJIAO_BIND_API_WORLD(...)
	// ============================================================================
	checkf(World, TEXT("[Anjiao] AssembleWorld: World host is null (D-7)."));

	UAnjiaoWorldIndexSubsystem* WorldIndex = World->GetSubsystem<UAnjiaoWorldIndexSubsystem>();
	checkf(WorldIndex, TEXT("[Anjiao] AssembleWorld: UAnjiaoWorldIndexSubsystem missing — host whitelist broken (D-1)."));
	ANJIAO_BIND_API_WORLD(FName(TEXT("WorldIndex")), WorldIndex);

	UAnjiaoPressureTickService* Pressure = World->GetSubsystem<UAnjiaoPressureTickService>();
	checkf(Pressure, TEXT("[Anjiao] AssembleWorld: UAnjiaoPressureTickService missing — host whitelist broken (D-1)."));
	Pressure->LoadPressureConfig(); // SEQ-BOOT：压力配置一次成型 + 向时钟登记 JOB-PRESSURE-TICK provider。
	ANJIAO_BIND_API_WORLD(FName(TEXT("CharacterPressure")), Pressure);

	UAnjiaoCombatSubsystem* Combat = World->GetSubsystem<UAnjiaoCombatSubsystem>();
	checkf(Combat, TEXT("[Anjiao] AssembleWorld: UAnjiaoCombatSubsystem missing — host whitelist broken (D-1)."));
	Combat->LoadCombatConfig(); // SEQ-BOOT：战斗配置一次成型；缺 CRIT-* 行启动断言报 OPEN-0008（GWT-CHT-07）。
	ANJIAO_BIND_API_WORLD(FName(TEXT("CombatDice")), Combat->GetDiceService()); // 非 UObject 共享指针（ARC-RNG 1.1）
	ANJIAO_BIND_API_WORLD(FName(TEXT("CombatService")), Combat);

	UAnjiaoItemSubsystem* Item = World->GetSubsystem<UAnjiaoItemSubsystem>();
	checkf(Item, TEXT("[Anjiao] AssembleWorld: UAnjiaoItemSubsystem missing — host whitelist broken (D-1)."));
	// 时钟/内容是进程级宿主（AssembleProcess 已绑）；经 GameInstance 取，不依赖 AssembleProcess 局部变量。
	UGameInstance* GI = World->GetGameInstance();
	checkf(GI, TEXT("[Anjiao] AssembleWorld: GameInstance missing — process scope not assembled (D-2)."));
	if (GI != nullptr)
	{
		Item->SetClock(GI->GetSubsystem<UAnjiaoClockSubsystem>()); // 到期队列投递/撤销 + DeadlineOf（C3）。
		Item->SetContentApi(GI->GetSubsystem<UAnjiaoContentSubsystem>()); // 内容快照只读口（C2）。
	}
	Item->LoadItemConfig(); // SEQ-BOOT：物品配置一次成型；四组空列接缝被请求时断言报号（GWT-ITEM-07）。
	ANJIAO_BIND_API_WORLD(FName(TEXT("ItemService")), Item);

	// C8：动作门控（World 级）+ T1 provider 注册 + 上游接缝注入（角色/物品/成长只读）。
	UAnjiaoActionGateSubsystem* Gate = World->GetSubsystem<UAnjiaoActionGateSubsystem>();
	checkf(Gate, TEXT("[Anjiao] AssembleWorld: UAnjiaoActionGateSubsystem missing — host whitelist broken (D-1)."));
	Gate->SetClock(GI ? GI->GetSubsystem<UAnjiaoClockSubsystem>() : nullptr);
	Gate->SetItemApi(Item); // 耐久只读（API-ITEM-012，准入损毁判定）
	Gate->LoadActionConfig(); // SEQ-BOOT：动作配置一次成型；缺行启动断言报 OPEN-0008/0016（GWT-INP-05）。
	ANJIAO_BIND_API_WORLD(FName(TEXT("ActionGate")), Gate);
	if (UAnjiaoClockSubsystem* ClockForGate = GI ? GI->GetSubsystem<UAnjiaoClockSubsystem>() : nullptr)
	{
		// T1 JOB-ACTION-TICK provider（弱引用捕获，门控销毁自动失效；同 C4 压力 provider 手法）。
		TWeakObjectPtr<UAnjiaoActionGateSubsystem> WeakGate(Gate);
		FAnjiaoActionTickProvider ActionProvider;
		ActionProvider.GetNextDue = [WeakGate]() -> int64
		{
			UAnjiaoActionGateSubsystem* G = WeakGate.Get();
			return G ? G->GetNextActionDue() : MAX_int64;
		};
		ActionProvider.SettleTo = [WeakGate](int64 SimSeconds)
		{
			if (UAnjiaoActionGateSubsystem* G = WeakGate.Get())
			{
				G->SettleActionTo(SimSeconds);
			}
		};
		ClockForGate->RegisterActionTickProvider(MoveTemp(ActionProvider));
	}

	// C9：设施调度（World 级）+ 食物主体（World 级）+ 日结算 provider 注册 + 上游接缝注入。
	UAnjiaoFacilitySubsystem* Facility = World->GetSubsystem<UAnjiaoFacilitySubsystem>();
	checkf(Facility, TEXT("[Anjiao] AssembleWorld: UAnjiaoFacilitySubsystem missing — host whitelist broken (D-1)."));
	UAnjiaoClockSubsystem* ClockForFacility = GI ? GI->GetSubsystem<UAnjiaoClockSubsystem>() : nullptr;
	Facility->SetClock(ClockForFacility);
	Facility->SetItemApi(Item);
	Facility->SetContentApi(GI ? GI->GetSubsystem<UAnjiaoContentSubsystem>() : nullptr);
	// 角色接口经主角色取（创建链 B15 生成；未生成则 nullptr，开工前置校验跳过）。
	if (UAnjiaoCharacterComponent* PrimaryChar = Pressure->GetPrimaryCharacter())
	{
		Facility->SetCharacterApi(PrimaryChar);
	}
	Facility->LoadFacilityConfig(); // SEQ-BOOT：设施配置一次成型；缺行启动断言报 OPEN-0008（GWT-BLD-07）。
	ANJIAO_BIND_API_WORLD(FName(TEXT("FacilityService")), Facility);

	UAnjiaoFoodSubsystem* Food = World->GetSubsystem<UAnjiaoFoodSubsystem>();
	checkf(Food, TEXT("[Anjiao] AssembleWorld: UAnjiaoFoodSubsystem missing — host whitelist broken (D-1)."));
	Food->SetClock(ClockForFacility);
	Food->SetItemApi(Item);
	Food->SetFacilityApi(Facility);
	Food->SetContentApi(GI ? GI->GetSubsystem<UAnjiaoContentSubsystem>() : nullptr);
	if (UAnjiaoCharacterComponent* PrimaryCharForFood = Pressure->GetPrimaryCharacter())
	{
		Food->SetCharacterApi(PrimaryCharForFood);
		// 日代谢四参数 resolver（API-FOOD-016 → API-CHR-DAILY；计账仍唯一在 CHR，I-9）。
		TWeakObjectPtr<UAnjiaoFoodSubsystem> WeakFood(Food);
		PrimaryCharForFood->SetMetabolismResolver([WeakFood]() -> FAnjiaoMetabolismParams
		{
			UAnjiaoFoodSubsystem* F = WeakFood.Get();
			return F ? F->GetDailyMetabolism() : FAnjiaoMetabolismParams();
		});
		// 撑胀/缺粮档体力恢复修正（API-FOOD-015/010 → API-CHR-009；千分比贡献项，取整归 CHR）。
		TWeakObjectPtr<UAnjiaoCharacterComponent> WeakChar(PrimaryCharForFood);
		Food->SetSatietyVigorSink([WeakChar](int32 RatioPermille, int64 ExpireSimSeconds)
		{
			if (UAnjiaoCharacterComponent* C = WeakChar.Get())
			{
				C->InjectVigorRegenModifier(RatioPermille, FName(TEXT("FOOD-SATIETY")), ExpireSimSeconds);
			}
		});
	}
	// 骰子/可伤接口（风险掷骰 INV-01 / 毒素伤害 INV-02；可伤组件经主角色取）。
	if (Combat != nullptr)
	{
		const TSharedRef<FAnjiaoDiceService> DiceRef = Combat->GetDiceService();
		Food->SetDiceApi(&DiceRef.Get()); // FAnjiaoDiceService : IAnjiaoDiceApi（派生→基类）
	}
	if (UAnjiaoCharacterComponent* PrimaryCharForDmg = Pressure->GetPrimaryCharacter())
	{
		if (UAnjiaoDamageableComponent* Dmg = PrimaryCharForDmg->GetOwner()->FindComponentByClass<UAnjiaoDamageableComponent>())
		{
			Food->SetDamageableApi(Dmg);
		}
	}
	Food->LoadFoodConfig(); // SEQ-BOOT：食物配置一次成型；缺行启动断言报 OPEN-0008（GWT-FOOD-07）。
	ANJIAO_BIND_API_WORLD(FName(TEXT("FoodService")), Food);

	// C9 日结算 provider（S2/S3/S6；弱引用捕获，宿主销毁自动失效；零新 JOB，同 C4 压力 provider 手法）。
	if (ClockForFacility != nullptr)
	{
		TWeakObjectPtr<UAnjiaoFoodSubsystem> WeakFoodForDaily(Food);
		TWeakObjectPtr<UAnjiaoFacilitySubsystem> WeakFacilityForDaily(Facility);
		FAnjiaoDailySettleProvider DailyProvider;
		DailyProvider.FoodDaily = [WeakFoodForDaily](int64 AnchorSimSeconds)
		{
			if (UAnjiaoFoodSubsystem* F = WeakFoodForDaily.Get())
			{
				F->DailySettlement(AnchorSimSeconds);
			}
		};
		DailyProvider.BldDaily = [WeakFacilityForDaily](int64 AnchorSimSeconds)
		{
			if (UAnjiaoFacilitySubsystem* Fac = WeakFacilityForDaily.Get())
			{
				Fac->DailySettlement(AnchorSimSeconds);
			}
		};
		DailyProvider.BldAssess = [WeakFacilityForDaily](int64 AnchorSimSeconds)
		{
			if (UAnjiaoFacilitySubsystem* Fac = WeakFacilityForDaily.Get())
			{
				Fac->AssessSettlement(AnchorSimSeconds);
			}
		};
		ClockForFacility->RegisterDailySettleProvider(MoveTemp(DailyProvider));
	}

	// C10：生态结算（World 级）+ 法术增益位（World 级）+ 上游接缝注入。
	UAnjiaoEcoSubsystem* Eco = World->GetSubsystem<UAnjiaoEcoSubsystem>();
	checkf(Eco, TEXT("[Anjiao] AssembleWorld: UAnjiaoEcoSubsystem missing — host whitelist broken (D-1)."));
	Eco->SetClock(ClockForFacility);
	Eco->SetItemApi(Item);
	Eco->SetContentApi(GI ? GI->GetSubsystem<UAnjiaoContentSubsystem>() : nullptr);
	// 区块键换算接缝（WorldIndex 静态助手；CellsPerEdge 走 CAL-SPACE-CHUNK 行）。
	Eco->SetChunkKeyResolver([](FAnjiaoCellKey Cell) -> FAnjiaoChunkKey
	{
		return UAnjiaoWorldIndexSubsystem::ChunkKeyFromCell(Cell, 8);
	});
	if (UAnjiaoCharacterComponent* PrimaryCharForEco = Pressure->GetPrimaryCharacter())
	{
		Eco->SetCharacterApi(PrimaryCharForEco);
		// 失温后果转交口（HP 扣减经伤害管线 INTERNAL_FAILURE / 移速比率经叠加贡献项 / HP 上限经角色调整）。
		TWeakObjectPtr<UAnjiaoCharacterComponent> WeakCharForEco(PrimaryCharForEco);
		if (UAnjiaoDamageableComponent* DmgForEco = PrimaryCharForEco->GetOwner()->FindComponentByClass<UAnjiaoDamageableComponent>())
		{
			TWeakObjectPtr<UAnjiaoDamageableComponent> WeakDmgForEco(DmgForEco);
			Eco->SetThermalHpSink([WeakDmgForEco](int32 Amount)
			{
				if (UAnjiaoDamageableComponent* D = WeakDmgForEco.Get())
				{
					FAnjiaoDamageRequest Req;
					Req.Expr.Count = 0; // 固定量扣减（无骰）；类型 INTERNAL_FAILURE 四步不减免。
					Req.Type = EAnjiaoDamageType::INTERNAL_FAILURE;
					Req.FlatBonus = Amount;
					Req.SourceRowId = FName(TEXT("THERMAL-FROSTBITE"));
					D->ApplyDamage(Req);
				}
			});
		}
		Eco->SetThermalMaxHpSink([WeakCharForEco](int32 Delta, int64 Expire)
		{
			// HP 上限临时调整（失温态 −20；不自动截断，OPEN-0227）。
			// 经角色 MaxHp 调整贡献项（C10 新增接缝；未绑定则只记不投递）。
			if (UAnjiaoCharacterComponent* C = WeakCharForEco.Get())
			{
				C->InjectMaxHpModifier(Delta, FName(TEXT("THERMAL-HYPOTHERMIA")), Expire);
			}
		});
	}
	if (Combat != nullptr)
	{
		const TSharedRef<FAnjiaoDiceService> DiceRefForEco = Combat->GetDiceService();
		Eco->SetDiceApi(&DiceRefForEco.Get());
	}
	Eco->LoadEcoConfig(); // SEQ-BOOT：生态配置一次成型；缺行启动断言报 OPEN-0008/0229（GWT-ECO-06）。
	ANJIAO_BIND_API_WORLD(FName(TEXT("EcoService")), Eco);

	UAnjiaoMagicSubsystem* Magic = World->GetSubsystem<UAnjiaoMagicSubsystem>();
	checkf(Magic, TEXT("[Anjiao] AssembleWorld: UAnjiaoMagicSubsystem missing — host whitelist broken (D-1)."));
	Magic->SetClock(ClockForFacility);
	Magic->SetContentApi(GI ? GI->GetSubsystem<UAnjiaoContentSubsystem>() : nullptr);
	if (UAnjiaoCharacterComponent* PrimaryCharForMagic = Pressure->GetPrimaryCharacter())
	{
		Magic->SetCharacterApi(PrimaryCharForMagic);
		Magic->SetCharacterIdentity(FName(TEXT("PLAYER")), 1);
		if (UAnjiaoDamageableComponent* DmgForMagic = PrimaryCharForMagic->GetOwner()->FindComponentByClass<UAnjiaoDamageableComponent>())
		{
			Magic->SetDamageableApi(DmgForMagic);
		}
		if (UAnjiaoProgressionComponent* ProgForMagic = PrimaryCharForMagic->GetOwner()->FindComponentByClass<UAnjiaoProgressionComponent>())
		{
			Magic->SetClsApi(ProgForMagic);
		}
	}
	if (Combat != nullptr)
	{
		const TSharedRef<FAnjiaoDiceService> DiceRefForMagic = Combat->GetDiceService();
		Magic->SetDiceApi(&DiceRefForMagic.Get());
		Magic->SetCombatApi(Combat);
	}
	Magic->SetInputApi(Gate);
	Magic->LoadMagicConfig(); // SEQ-BOOT：法术配置一次成型；缺行启动断言报 OPEN-0008/0021（GWT-MGC-06）。
	ANJIAO_BIND_API_WORLD(FName(TEXT("MagicService")), Magic);

	// C10 料理增益转交（BuffRequestSink → API-MGC-012 唯一入料口；SourceKind=MEAL）。
	{
		TWeakObjectPtr<UAnjiaoMagicSubsystem> WeakMagicForBuff(Magic);
		Food->SetBuffRequestSink([WeakMagicForBuff](FName BuffRowId, FName SourceId, int64 ExpireSimSeconds)
		{
			if (UAnjiaoMagicSubsystem* M = WeakMagicForBuff.Get())
			{
				M->ApplyBuff(BuffRowId, EAnjiaoBuffSource::MEAL, SourceId, ExpireSimSeconds);
			}
		});
	}

	// C10 日结算 provider（S2 MGC 半边 + S5 ECO；弱引用捕获，零新 JOB，同 C9 手法）。
	if (ClockForFacility != nullptr)
	{
		TWeakObjectPtr<UAnjiaoMagicSubsystem> WeakMagicForDaily(Magic);
		TWeakObjectPtr<UAnjiaoEcoSubsystem> WeakEcoForDaily(Eco);
		FAnjiaoDailySettleProvider C10DailyProvider;
		C10DailyProvider.MgcDaily = [WeakMagicForDaily](int64 AnchorSimSeconds)
		{
			if (UAnjiaoMagicSubsystem* M = WeakMagicForDaily.Get())
			{
				M->DailySettlement(AnchorSimSeconds);
			}
		};
		C10DailyProvider.EcoDaily = [WeakEcoForDaily](int64 AnchorSimSeconds)
		{
			if (UAnjiaoEcoSubsystem* E = WeakEcoForDaily.Get())
			{
				E->DailySettlement(AnchorSimSeconds);
			}
		};
		ClockForFacility->RegisterDailySettleProvider(MoveTemp(C10DailyProvider));
	}

	// C11：MOD-ECON 定价交易（进程级，照模块卡 30 §4；🧊 冻结面零代码，只保留定价/交易/黑市/金币转交）。
	// 宿主 GameInstance 级（跨 World 不销毁以保跨地牢连续）；LoadEconConfig 在 SEQ-BOOT 显式调用。
	UAnjiaoEconomySubsystem* Economy = GI ? GI->GetSubsystem<UAnjiaoEconomySubsystem>() : nullptr;
	checkf(Economy, TEXT("[Anjiao] AssembleWorld: UAnjiaoEconomySubsystem missing — host whitelist broken (D-2)."));
	Economy->SetClock(ClockForFacility);
	Economy->SetContentApi(GI ? GI->GetSubsystem<UAnjiaoContentSubsystem>() : nullptr);
	Economy->SetItemApi(Item);
	if (UAnjiaoCharacterComponent* PrimaryCharForEcon = Pressure->GetPrimaryCharacter())
	{
		Economy->SetCharacterApi(PrimaryCharForEcon);
	}
	if (Combat != nullptr)
	{
		const TSharedRef<FAnjiaoDiceService> DiceRefForEcon = Combat->GetDiceService();
		Economy->SetDiceApi(&DiceRefForEcon.Get()); // 黑市被骗骰 SAMPLING 域（INV-01）。
	}
	Economy->SetBackpackContainer(FName(TEXT("BAG-MAIN"))); // 买入入包目标（创建链 B15 约定）。
	Economy->LoadEconConfig(); // SEQ-BOOT：经济配置一次成型；缺 PRICE-* 行启动断言报 OPEN-0008（GWT-ECON-10）。
	ANJIAO_BIND_API_PROCESS(FName(TEXT("EconomyService")), Economy);

	// C11：MOD-DUN 地牢撤离（World 级；实例/保险/唯一性首通鲸尸 writer，零新 JOB/EXP，全事件驱动）。
	UAnjiaoDungeonSubsystem* Dungeon = World->GetSubsystem<UAnjiaoDungeonSubsystem>();
	checkf(Dungeon, TEXT("[Anjiao] AssembleWorld: UAnjiaoDungeonSubsystem missing — host whitelist broken (D-1)."));
	Dungeon->SetClock(ClockForFacility);
	Dungeon->SetContentApi(GI ? GI->GetSubsystem<UAnjiaoContentSubsystem>() : nullptr);
	Dungeon->SetItemApi(Item);
	Dungeon->SetInputApi(Gate); // 战斗态只读 API-INP-005（撤离闸门，不自持）。
	if (UAnjiaoCharacterComponent* PrimaryCharForDun = Pressure->GetPrimaryCharacter())
	{
		Dungeon->SetCharacterApi(PrimaryCharForDun);
		Dungeon->SetCharacterIdentity(FName(TEXT("PLAYER")), 1);
		if (UAnjiaoDamageableComponent* DmgForDun = PrimaryCharForDun->GetOwner()->FindComponentByClass<UAnjiaoDamageableComponent>())
		{
			Dungeon->SetDamageableApi(DmgForDun); // 死亡回满经 API-CHT-005（INV-02）+ 订阅 EVT-CHT-002。
		}
		if (UAnjiaoProgressionComponent* ProgForDun = PrimaryCharForDun->GetOwner()->FindComponentByClass<UAnjiaoProgressionComponent>())
		{
			Dungeon->SetClsApi(ProgForDun); // 层首通一次性 XP 经 API-CLS-002 GrantXpOnce。
		}
	}
	if (Combat != nullptr)
	{
		const TSharedRef<FAnjiaoDiceService> DiceRefForDun = Combat->GetDiceService();
		Dungeon->SetDiceApi(&DiceRefForDun.Get()); // 种子 GENERATION / 掉落 LOOT / 死亡丢物 SAMPLING（INV-01）。
	}
	if (GI != nullptr)
	{
		Dungeon->SetSaveApi(GI->GetSubsystem<UAnjiaoSaveSubsystem>()); // 进出地牢存档请求 + 难度/最近自动档读口。
	}
	Dungeon->SetBackpackContainer(FName(TEXT("BAG-MAIN"))); // 战利品入包目标（创建链 B15 约定）。
	Dungeon->LoadDunConfig(); // SEQ-BOOT：地牢配置一次成型；缺 INS-* 行启动断言报 OPEN-0203（GWT-DUN-05）。
	ANJIAO_BIND_API_WORLD(FName(TEXT("DungeonService")), Dungeon);

	// C7：面采集/回写桥（World 级）+ 注入进程级 Save 会话（桥在 Sim，Save 不依赖 Sim，B-3）。
	UAnjiaoSaveWorldBridge* SaveBridge = World->GetSubsystem<UAnjiaoSaveWorldBridge>();
	checkf(SaveBridge, TEXT("[Anjiao] AssembleWorld: UAnjiaoSaveWorldBridge missing — host whitelist broken (D-1)."));
	ANJIAO_BIND_API_WORLD(FName(TEXT("SaveWorldBridge")), SaveBridge);
	if (GI != nullptr)
	{
		if (UAnjiaoSaveSubsystem* Save = GI->GetSubsystem<UAnjiaoSaveSubsystem>())
		{
			Save->SetBridge(SaveBridge); // 收面/回填经桥（D-1/I-5）。
			// C8：战斗态读数注入（API-INP-005 → API-SAV-007 唯一闸门消费方，GWT-SAV-11）。
			// 返回 true = 读数可用；bOutBlocksSave = 战斗态 bBlocksSave。门控销毁 ⇒ 返回 false ⇒ 保守拒绝 + 断言。
			TWeakObjectPtr<UAnjiaoActionGateSubsystem> WeakGateForSave(Gate);
			Save->SetCombatReadout([WeakGateForSave](bool& bOutBlocksSave) -> bool
			{
				UAnjiaoActionGateSubsystem* G = WeakGateForSave.Get();
				if (!G)
				{
					return false; // 读数缺失 ⇒ CanSaveNow 保守拒绝 + Development 断言（C7 原口径）
				}
				bOutBlocksSave = G->GetCombatStateReadout().bBlocksSave;
				return true;
			});
		}
	}

	// ✅ C12（MOD-UI）已兑现：只读 HUD 与意图（UiService World 级 + SettingsService 进程级）+ 五链贯通验收。
	//    绑定 id = "UiIntent"（IAnjiaoUiIntentApi，八条意图 + 只读消费面）；会话编排（创建链/意图路由/Pawn 生成单入口）
	//    在 AnjiaoGameSession（装配侧，B-4 零业务规则）。U 组具体内容 ⛔OPEN-0248~0253 留接缝。
	UAnjiaoUiService* Ui = World->GetSubsystem<UAnjiaoUiService>();
	checkf(Ui, TEXT("[Anjiao] AssembleWorld: UAnjiaoUiService missing — host whitelist broken (D-1)."));
	ANJIAO_BIND_API_WORLD(FName(TEXT("UiIntent")), Ui);
	AnjiaoGameSession::AssembleSession(World);

	UE_LOG(LogTemp, Log,
		TEXT("[Anjiao] Assembly root (world '%s'): 14 API services bound (WorldIndex C3, CharacterPressure C4, CombatDice+CombatService C5, ItemService C6, ActionGate C8, FacilityService+FoodService C9, EcoService+MagicService C10, EconomyService+DungeonService C11, SaveWorldBridge C7, UiIntent C12); combat readout + daily settle providers (S2/S3/S5/S6) + buff request sink + C12 session (create chain/intent routing/Pawn spawn) injected (D-7)."),
		*GetNameSafe(World));
}

void AnjiaoAssemblyRoot::DisassembleWorld()
{
	AnjiaoGameSession::DisassembleSession();
	FAnjiaoServiceRegistry::Get().UnbindAllWorld();
	UE_LOG(LogTemp, Log, TEXT("[Anjiao] Assembly root (world): unbound all (GameMode EndPlay)."));
}