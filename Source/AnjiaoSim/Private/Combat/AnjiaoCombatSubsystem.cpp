// Anjiao · UAnjiaoCombatSubsystem 实现（C5；API-CHT-006 攻击骰解析 + DT_CombatCfg 加载）。
// 暴击五条（↑ 需/13-combat 2.3.7 / ADR-0028 第 4 条，OPEN-0224 ✅ 已决）：
//   ① nat20 自动命中且暴击 ② 暴击范围查 CRIT-* 行（能力参数，非硬编码 20）③ 暴击伤害骰数 ×2 固定加值不翻
//   ④ bForcedCritSource 仍过命中判定 ⑤ nat1 仅失手（大失误已作废）。
// 优劣势组装：来源位由调用方置（STAND_SHORT/VIGOR_ZERO 恒劣势）；同时有优劣势 ⇒ 抵消正常掷一个 d20（2.3.6）。
#include "Combat/AnjiaoCombatSubsystem.h"
#include "Combat/AnjiaoDiceService.h"
#include "Combat/AnjiaoDamageableComponent.h"
#include "Data/AnjiaoCheckedTableLoad.h"
#include "Services/AnjiaoStackRules.h"
#include "Services/AnjiaoCharacterApi.h"
#include "Engine/World.h"

using namespace AnjiaoCombatCfgIds;

void UAnjiaoCombatSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	DiceService = MakeShared<FAnjiaoDiceService>();
	// 不在 Initialize 自动加载（同 C3/C4 模式）：生产唯一加载点 = 装配根 AssembleWorld 显式调 LoadCombatConfig。
}

void UAnjiaoCombatSubsystem::Deinitialize()
{
	Damageables.Reset();
	DiceService.Reset();
	Super::Deinitialize();
}

bool UAnjiaoCombatSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE || WorldType == EWorldType::Editor;
}

void UAnjiaoCombatSubsystem::LoadCombatConfig()
{
	checkf(!Cfg.bReady, TEXT("[Anjiao] SEQ-BOOT: DT_CombatCfg must form exactly once (C5 MOD-CHT)."));

	TMap<FName, FAnjiaoCombatCfgRow> Rows;
	const TArray<FName> Fields = AnjiaoCheckedTableLoad::FieldSet({
		TEXT("Id"), TEXT("Kind"), TEXT("Subject"), TEXT("Numer"), TEXT("Denum"),
		TEXT("Flag"), TEXT("RangeFrom"), TEXT("RangeTo"), TEXT("RoundingMode"), TEXT("SourceRef") });
	AnjiaoCheckedTableLoad::LoadTableChecked<FAnjiaoCombatCfgRow>(
		TEXT("/Game/Data/DT_CombatCfg.DT_CombatCfg"),
		FAnjiaoCombatCfgRow::StaticStruct(), Fields, &FAnjiaoCombatCfgRow::Id, Rows,
		TEXT("Anjiao SEQ-BOOT (C5 MOD-CHT combat cfg)"));

	BuildConfigView(Rows);

	UE_LOG(LogTemp, Log,
		TEXT("[Anjiao] CombatCfg formed (SEQ-BOOT, C5): rows=%d. Row values ⛔OPEN-0008 belong to content-import; ")
		TEXT("missing CRIT-* rows assert with OPEN-0008 (GWT-CHT-07)."), Cfg.Rows.Num());
}

void UAnjiaoCombatSubsystem::BuildConfigView(const TMap<FName, FAnjiaoCombatCfgRow>& Rows)
{
	Cfg = FAnjiaoCombatCfgView();
	Cfg.Rows = Rows;
	ValidateConfig();
	Cfg.bReady = true;
}

void UAnjiaoCombatSubsystem::ValidateConfig() const
{
	// GWT-CHT-07：CRIT-* 被引用行缺失 → 启动断言报 OPEN-0008，禁按任何默认暴击口径继续跑（L3）。
	const FAnjiaoCombatCfgRow* CritRange = Cfg.FindRow(CritRangeBase);
	checkf(CritRange != nullptr,
		TEXT("[Anjiao] SEQ-BOOT OPEN-0008: DT_CombatCfg 缺 CMB-CRIT-RANGE-BASE 行（GWT-CHT-07，暴击档禁猜值）"));
	const FAnjiaoCombatCfgRow* CritFlag = Cfg.FindRow(FlagCritDoublesDice);
	checkf(CritFlag != nullptr,
		TEXT("[Anjiao] SEQ-BOOT OPEN-0008: DT_CombatCfg 缺 CMB-FLAG-CRIT-DOUBLES-DICE 行（GWT-CHT-07）"));
	// FCheckScope 捕获态守卫（同 C4 手法）：checkf 失败后不得解引用空指针。
	if (CritRange != nullptr)
	{
		checkf(CritRange->RangeFrom >= 1 && CritRange->RangeTo >= CritRange->RangeFrom,
			TEXT("[Anjiao] SEQ-BOOT: CRIT-RANGE-BASE 区间非法 [%d,%d]"), CritRange->RangeFrom, CritRange->RangeTo);
	}
	// MITIG-* / TRUNC-* 首版空集（OPEN-0226/0227 ✅）：无行即忠实表达，不在此断言（注入/越界时才报号）。
	// HP-TERM-STR（OPEN-0225）：上限解析器绑定时才需要，启动期不强制（MaxHp 现算路径断言）。
}

bool UAnjiaoCombatSubsystem::IsCriticalRoll(int32 NaturalValue) const
{
	// nat20 恒暴击（①）；范围扩展查 CRIT-* 行（②，能力参数：勇士 19–20 / 18–20）。
	if (NaturalValue == 20)
	{
		return true;
	}
	const FAnjiaoCombatCfgRow* CritRange = Cfg.FindRow(CritRangeBase);
	checkf(CritRange != nullptr, TEXT("API-CHT-006: CRIT-RANGE-BASE 缺行（⛔OPEN-0008，禁默认口径）"));
	if (CritRange == nullptr) { return false; } // 测试捕获态守卫
	return NaturalValue >= CritRange->RangeFrom && NaturalValue <= CritRange->RangeTo;
}

void UAnjiaoCombatSubsystem::RegisterDamageable(UAnjiaoDamageableComponent* Comp)
{
	if (Comp == nullptr)
	{
		return;
	}
	Comp->SetDiceService(DiceService.Get());
	Damageables.AddUnique(Comp);
}

void UAnjiaoCombatSubsystem::UnregisterDamageable(UAnjiaoDamageableComponent* Comp)
{
	Damageables.RemoveAll([&](const TWeakObjectPtr<UAnjiaoDamageableComponent>& W) { return W.Get() == Comp; });
}

UAnjiaoDamageableComponent* UAnjiaoCombatSubsystem::FindDamageable(FName RowId, int64 InstanceId) const
{
	for (const TWeakObjectPtr<UAnjiaoDamageableComponent>& W : Damageables)
	{
		UAnjiaoDamageableComponent* C = W.Get();
		if (C && C->GetRowId() == RowId && C->GetInstanceId() == InstanceId)
		{
			return C;
		}
	}
	return nullptr;
}

// ---------------------------------------------------------------- C7 存档采集/恢复（MOD-SAV 经桥调用）

const FAnjiaoRngStreams& UAnjiaoCombatSubsystem::GetRngStreams() const
{
	checkf(DiceService.IsValid(), TEXT("[Anjiao] GetRngStreams: dice service not built (SEQ-BOOT / test fixture)."));
	return DiceService->GetStreams();
}

void UAnjiaoCombatSubsystem::CollectVitalsAndMitigations(TArray<FAnjiaoVitalsEntry>& OutVitals,
	TArray<FAnjiaoMitigationsEntry>& OutMitigations) const
{
	// W5 收面的 MOD-CHT 份：遍历已登记可伤组件，按行 ID + 实例号自带寻址键（65 §2.3/2.4 逐实体一份）。
	for (const TWeakObjectPtr<UAnjiaoDamageableComponent>& W : Damageables)
	{
		UAnjiaoDamageableComponent* C = W.Get();
		if (!C)
		{
			continue;
		}
		FAnjiaoVitalsEntry V;
		V.RowId = C->GetRowId();
		V.InstanceId = C->GetInstanceId();
		V.Vitals = C->GetVitals();
		OutVitals.Add(V);

		FAnjiaoMitigationsEntry M;
		M.RowId = C->GetRowId();
		M.InstanceId = C->GetInstanceId();
		M.Mitigations = C->GetMitigations();
		OutMitigations.Add(M);
	}
}

bool UAnjiaoCombatSubsystem::RestoreFromSave(const FAnjiaoRngStreams& InStreams,
	const TArray<FAnjiaoVitalsEntry>& InVitals, const TArray<FAnjiaoMitigationsEntry>& InMitigations)
{
	// L9：随机流逐字恢复（BaseSeed + DrawsUsed；禁重放历史，D-10/ADR-S-0010 D-1）。
	checkf(DiceService.IsValid(), TEXT("[Anjiao] RestoreFromSave: dice service not built."));
	DiceService->RestoreStreams(InStreams);

	// L8：逐实体面按行 ID + 实例号定位组件回填（RestoreVitals 内含越界断言不截断，OPEN-0227）。
	for (const FAnjiaoVitalsEntry& V : InVitals)
	{
		UAnjiaoDamageableComponent* C = FindDamageable(V.RowId, V.InstanceId);
		if (C == nullptr)
		{
			// 行 ID 悬空（实体未登记）⇒ 返回 false，由 MOD-SAV 断言报号（不静默跳过，L10）。
			UE_LOG(LogTemp, Warning,
				TEXT("[Anjiao] RestoreFromSave: vitals entity %s#%lld not registered (dangling row id)."),
				*V.RowId.ToString(), V.InstanceId);
			return false;
		}
		C->RestoreVitals(V.Vitals);
	}
	for (const FAnjiaoMitigationsEntry& M : InMitigations)
	{
		UAnjiaoDamageableComponent* C = FindDamageable(M.RowId, M.InstanceId);
		if (C == nullptr)
		{
			UE_LOG(LogTemp, Warning,
				TEXT("[Anjiao] RestoreFromSave: mitigations entity %s#%lld not registered (dangling row id)."),
				*M.RowId.ToString(), M.InstanceId);
			return false;
		}
		C->RestoreMitigations(M.Mitigations);
	}
	return true;
}

FAnjiaoAttackResolution UAnjiaoCombatSubsystem::ResolveAttack(const FAnjiaoAttackIntent& Intent)
{
	FAnjiaoAttackResolution Out;
	checkf(Cfg.bReady, TEXT("API-CHT-006: 战斗配置未就绪（SEQ-BOOT 未加载，禁默认口径）"));
	checkf(!Intent.AttackerRowId.IsNone() && !Intent.TargetRowId.IsNone(),
		TEXT("API-CHT-006: 攻击者/目标行 ID 必填"));

	// 定位目标可伤组件（行 ID + 实例号寻址；未登记 → 断言，不猜）。
	UAnjiaoDamageableComponent* Target = FindDamageable(Intent.TargetRowId, Intent.TargetInstanceId);
	checkf(Target != nullptr,
		TEXT("API-CHT-006: 目标 %s#%lld 未登记可伤组件（创建链 B15 / 怪物 B13 责任）"),
		*Intent.TargetRowId.ToString(), Intent.TargetInstanceId);
	if (Target == nullptr) { return Out; } // 测试捕获态守卫

	// 上游组装（⛔ C8/B15/内容接缝）：攻击者总加值 + 伤害骰 + 固定加值；目标 AC。
	checkf(AttackBuildResolver.IsSet(),
		TEXT("API-CHT-006: 攻击组装解析器未绑定（⛔ C8/B15 接缝：加值经 API-CHT-002/003 + 内容行）"));
	checkf(TargetAcResolver.IsSet(),
		TEXT("API-CHT-006: 目标 AC 解析器未绑定（⛔ B15/内容接缝：经 API-CHR-013 + API-CHT-001）"));
	if (!AttackBuildResolver.IsSet() || !TargetAcResolver.IsSet()) { return Out; } // 测试捕获态守卫
	const FAnjiaoAttackBuild Build = AttackBuildResolver(Intent);
	Out.TargetAC = TargetAcResolver(Intent.TargetRowId, Intent.TargetInstanceId);

	// 优劣势组装（↑ 需/13-combat 2.3.6）：STAND_SHORT/VIGOR_ZERO 恒劣势位（已定两条）；
	// 同时存在优势与劣势 ⇒ 抵消正常掷一个 d20。优势来源（COVER/SPELL_EFFECT 的具体极性）待 B10/B11 扩展，
	// 本批只消费已定劣势来源位（判定归调用方，本模块不判站定、不读移动状态）。
	EAnjiaoAdvantage Advantage = EAnjiaoAdvantage::NONE;
	for (EAnjiaoAdvantageSource Src : Intent.AdvantageSources)
	{
		if (Src == EAnjiaoAdvantageSource::STAND_SHORT || Src == EAnjiaoAdvantageSource::VIGOR_ZERO)
		{
			Advantage = EAnjiaoAdvantage::DISADVANTAGE;
		}
	}

	// 命中骰 d20 + 攻击者总加值（COMBAT 域；优劣势双骰取高/取低全工程仅此一处，INV-01）。
	FAnjiaoDiceExpr HitExpr;
	HitExpr.Count = 1;
	HitExpr.Faces = 20;
	HitExpr.Modifier = Build.AttackModifier;
	HitExpr.Advantage = Advantage;
	Out.Roll = DiceService->Roll(HitExpr, EAnjiaoRngDomain::COMBAT);

	// 命中判定（①⑤）：nat20 自动命中；nat1 自动失手（无大失误后果）；否则 Total >= 目标 AC。
	const int32 Nat = Out.Roll.NaturalValue;
	if (Nat == 20)
	{
		Out.bHit = true;
	}
	else if (Nat == 1)
	{
		Out.bHit = false;
	}
	else
	{
		Out.bHit = (Out.Roll.Total >= Out.TargetAC);
	}

	// 暴击档（②③④）：nat20 恒暴击；范围查 CRIT-* 行（能力参数）；bForcedCritSource 仍须命中（④）。
	Out.bCrit = Out.bHit && (IsCriticalRoll(Nat) || Intent.bForcedCritSource);

	if (!Out.bHit)
	{
		return Out; // 失手：不进管线（MISS 不在 TYP-DAMAGE-RESULT-KIND，33 §2）
	}

	// 命中后掷伤害骰并转交管线（本函数不写 HP，INV-02）。
	// 暴击倍率（③）：伤害骰数 ×2、固定加值不翻（ADR-0028 第 4 条③）。
	FAnjiaoDamageRequest Request;
	Request.Expr = Build.DamageExpr;
	if (Out.bCrit)
	{
		Request.Expr.Count *= 2; // 只翻骰数
	}
	Request.Expr.Modifier = 0; // 固定加值走 FlatBonus（不随暴击翻倍，不混入骰池调整值）
	Request.Type = EAnjiaoDamageType::BLUNT; // [技术值] 伤害类型由内容行决定（B15/内容接缝）；C5 单测显式覆盖
	Request.AttackerRowId = Intent.AttackerRowId;
	Request.SourceRowId = Intent.SourceRowId;
	Request.SourceKind = EAnjiaoDamageSourceKind::WEAPON;
	Request.FlatBonus = Build.FlatBonus; // 经 API-CHT-003 求值，暴击不翻
	Request.TargetRowId = Intent.TargetRowId;
	Request.TargetInstanceId = Intent.TargetInstanceId;
	Out.Damage = Target->ApplyDamage(Request);
	return Out;
}

#if WITH_DEV_AUTOMATION_TESTS
void UAnjiaoCombatSubsystem::InitializeWithConfigForTest(FAnjiaoCombatCfgView&& View, int64 BaseSeed)
{
	// NewObject 直构不走 Initialize（UWorldSubsystem 生命周期由引擎管），测试夹具补建骰子服务。
	if (!DiceService.IsValid())
	{
		DiceService = MakeShared<FAnjiaoDiceService>();
	}
	Cfg = MoveTemp(View);
	ValidateConfig();
	Cfg.bReady = true;
	DiceService->InjectBaseSeed(BaseSeed);
}
#endif