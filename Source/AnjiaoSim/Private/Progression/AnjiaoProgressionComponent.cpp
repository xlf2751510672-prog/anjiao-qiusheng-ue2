// Anjiao · UAnjiaoProgressionComponent 实现（C8；MOD-CLS 成长宿主）。
// RUN-CLS-PROGRESSION 唯一 writer（GWT-CLS-02）；求值转调 AnjiaoClsRules（Core 纯函数）。
// 红线自检：零随机（INV-01）、零 HP 写（INV-02）、零 SpawnActor、零 JOB/EXP、零事件订阅、
// 零先攻（⛔OPEN-0235）、对 RUN-CHR-ATTRIBUTES/RUN-INP-ACTION-GATE 赋值点 = 0（加点只经 API-CHR-014 请求）。
#include "Progression/AnjiaoProgressionComponent.h"
#include "Services/AnjiaoClsRules.h"

UAnjiaoProgressionComponent::UAnjiaoProgressionComponent()
{
	PrimaryComponentTick.bCanEverTick = false; // 成长无周期节拍（调用驱动，模块卡 25 §6）
}

// ---------------------------------------------------------------- 配置与状态注入

void UAnjiaoProgressionComponent::InitializeWithConfig(const FAnjiaoClsCfgView& InCfg)
{
	Cfg = InCfg;
}

void UAnjiaoProgressionComponent::InitializeClass(FName InClassRowId)
{
	// 创建时选定职业（终身不可改）；已选则短路（第二次调用无副作用）。
	if (!Progression.ClassRowId.IsNone())
	{
		return;
	}
	checkf(!InClassRowId.IsNone(),
		TEXT("[Anjiao] API-CLS: InitializeClass 行 ID 为空（SEQ-CHAR-CREATE 归 B15）"));
	const FAnjiaoClsCfgRow* ClassRow = Cfg.FindRow(InClassRowId);
	checkf(ClassRow != nullptr,
		TEXT("[Anjiao] API-CLS OPEN-0008: DT_ClassCfg 缺 CLASS-* 行 '%s'"), *InClassRowId.ToString());
	if (ClassRow == nullptr) { return; } // 捕获态守卫
	Progression.ClassRowId = InClassRowId;
	Progression.Level = 1;
	Progression.XpTotal = 0;
}

void UAnjiaoProgressionComponent::RestoreFromSave(const FAnjiaoClsProgression& InProgression)
{
	// SEQ-LOAD L8 的 MOD-CLS 份：整体回填，派生量零回填（读档后现算）；读档不结算（I-8）。
	Progression = InProgression;
	LastResetCycleKey = -1; // 休息幂等锚点重置（读档后新周期）
}

int64 UAnjiaoProgressionComponent::CurrentSimSeconds() const
{
	return SimSecondsResolver.IsSet() ? SimSecondsResolver() : 0;
}

// ---------------------------------------------------------------- 等级与经验（API-CLS-001/002/003）

FAnjiaoLevelReadout UAnjiaoProgressionComponent::GetLevelReadout() const
{
	const FAnjiaoClsCfgRow* CapRow = nullptr;
	const FAnjiaoClsCfgRow* XpNextRow = nullptr;
	if (!Progression.ClassRowId.IsNone())
	{
		// CLASS-CAP-* 行：把 CLASS- 前缀替换为 CLASS-CAP-（行 ID 约定 [技术值]）。
		const FString CapId = Progression.ClassRowId.ToString().Replace(TEXT("CLS-CLASS-"), TEXT("CLS-CLASS-CAP-"));
		CapRow = Cfg.FindRow(FName(*CapId));
		XpNextRow = Cfg.XpRowForLevel(Progression.Level + 1);
	}
	return AnjiaoClsRules::GetLevelReadout(Progression, CapRow, XpNextRow);
}

FAnjiaoXpGrantOutcome UAnjiaoProgressionComponent::GrantXp(FName SourceRowId, int32 Times)
{
	FAnjiaoXpGrantOutcome Out;
	Out.SourceRowId = SourceRowId;
	const FAnjiaoClsCfgRow* SrcRow = Cfg.FindRow(SourceRowId);
	checkf(SrcRow != nullptr,
		TEXT("[Anjiao] API-CLS-002 OPEN-0008/OPEN-0019: DT_ClassCfg 缺 XP-SRC-* 行 '%s'（经验来源值禁猜值）"),
		*SourceRowId.ToString());
	checkf(Times >= 1,
		TEXT("[Anjiao] API-CLS-002: Times=%d ≤ 0（次数是事实计数）"), Times);
	if (SrcRow == nullptr || Times < 1) { return Out; } // 捕获态守卫
	checkf(!SrcRow->bOnce,
		TEXT("[Anjiao] API-CLS-002: 一次性来源 '%s' 误用 GrantXp（应走 GrantXpOnce）"), *SourceRowId.ToString());
	if (SrcRow->bOnce) { return Out; } // 误用入口 ⇒ 断言 + 零副作用
	return GrantXpInternal(SourceRowId, SrcRow->XpGrant * Times);
}

FAnjiaoXpGrantOutcome UAnjiaoProgressionComponent::GrantXpOnce(FName SourceRowId, FName OnceKey)
{
	FAnjiaoXpGrantOutcome Out;
	Out.SourceRowId = SourceRowId;
	const FAnjiaoClsCfgRow* SrcRow = Cfg.FindRow(SourceRowId);
	checkf(SrcRow != nullptr,
		TEXT("[Anjiao] API-CLS-002 OPEN-0008/OPEN-0019: DT_ClassCfg 缺 XP-SRC-* 行 '%s'"), *SourceRowId.ToString());
	checkf(!OnceKey.IsNone(),
		TEXT("[Anjiao] API-CLS-002: OnceKey 为空（一次性来源须带对象键）"));
	if (SrcRow == nullptr || OnceKey.IsNone()) { return Out; } // 捕获态守卫
	checkf(SrcRow->bOnce,
		TEXT("[Anjiao] API-CLS-002: 可重复来源 '%s' 误用 GrantXpOnce"), *SourceRowId.ToString());
	if (!SrcRow->bOnce) { return Out; }
	// 幂等闸门：键已在 OnceXpKeys ⇒ 零授予零写入零沿（GWT-CLS-10）。
	if (Progression.OnceXpKeys.Contains(OnceKey))
	{
		Out.bAlreadyGranted = true;
		return Out;
	}
	// 组合键追加与写 XpTotal 同一次原子写（先记账再授予，授予内部不再碰 OnceXpKeys）。
	Progression.OnceXpKeys.Add(OnceKey);
	return GrantXpInternal(SourceRowId, SrcRow->XpGrant);
}

FAnjiaoXpGrantOutcome UAnjiaoProgressionComponent::GrantXpInternal(FName SourceRowId, int32 XpAmount)
{
	FAnjiaoXpGrantOutcome Out;
	Out.SourceRowId = SourceRowId;
	checkf(!Progression.ClassRowId.IsNone(),
		TEXT("[Anjiao] API-CLS-002: 角色未创建（ClassRowId 空）即授予 XP"));
	if (Progression.ClassRowId.IsNone()) { return Out; }

	const FString CapId = Progression.ClassRowId.ToString().Replace(TEXT("CLS-CLASS-"), TEXT("CLS-CLASS-CAP-"));
	const FAnjiaoClsCfgRow* CapRow = Cfg.FindRow(FName(*CapId));
	checkf(CapRow != nullptr,
		TEXT("[Anjiao] API-CLS-002 OPEN-0008: DT_ClassCfg 缺 CLASS-CAP-* 行"));
	if (CapRow == nullptr) { return Out; }

	const int32 OldLevel = Progression.Level;
	Progression.XpTotal += XpAmount; // XpTotal 只增不减
	Out.XpGranted = XpAmount;

	// 连升多级（查 XP-* 阈值行集，封顶不再涨）。
	TArray<const FAnjiaoClsCfgRow*> XpRows = Cfg.RowsWithPrefix(TEXT("CLS-XP-"));
	int32 NewLevel = OldLevel;
	int32 LevelsGained = 0;
	bool bCapReached = false;
	AnjiaoClsRules::EvaluateLevelUp(Progression.XpTotal, CapRow->LevelCap, XpRows, NewLevel, LevelsGained, bCapReached);
	Out.LevelsGained = LevelsGained;
	Out.bCapReached = bCapReached;
	if (NewLevel > OldLevel)
	{
		Progression.Level = NewLevel;
		EmitLevelUps(OldLevel, NewLevel);
	}
	return Out;
}

void UAnjiaoProgressionComponent::EmitLevelUps(int32 OldLevel, int32 NewLevel)
{
	// 每升一级恰一条沿 + 请求加点（4/8/12 级各 +2，↑ 需/15-class 5.3）+ HP 回满转交（✅OPEN-0225）。
	const int64 Now = CurrentSimSeconds();
	for (int32 Lv = OldLevel + 1; Lv <= NewLevel; ++Lv)
	{
		FAnjiaoLevelChangedEvent Evt;
		Evt.OldLevel = Lv - 1;
		Evt.NewLevel = Lv;
		Evt.XpTotal = Progression.XpTotal;
		Evt.AtSimSeconds = Now;
		LevelChangedSubscribers.Broadcast(Evt);

		// 可分配点只经 API-CHR-014 请求（writer MOD-CHR，GWT-CLS-02）；4/8/12 级各 +2。
		if (Lv == 4 || Lv == 8 || Lv == 12)
		{
			checkf(PointsRequestSink.IsSet(),
				TEXT("[Anjiao] API-CLS-002: 加点请求接缝未绑定（API-CHR-014，装配根 D-7）"));
			if (PointsRequestSink.IsSet())
			{
				PointsRequestSink(2, FName(*FString::Printf(TEXT("CLS-LEVELUP-%d"), Lv)));
			}
		}
		// 升级 HP 回满转交 MOD-CHT（✅OPEN-0225；未绑定则只记账，接缝）。
		if (LevelUpHpSink.IsSet())
		{
			LevelUpHpSink(Lv);
		}
	}
}

int32 UAnjiaoProgressionComponent::HpFixedPerLevel(FName ClassRowId) const
{
	return AnjiaoClsRules::HpFixedPerLevel(Cfg.FindRow(ClassRowId));
}

// ---------------------------------------------------------------- 熟练与施法者（API-CLS-004/009/010）

int32 UAnjiaoProgressionComponent::GetProficiencyBonus() const
{
	return AnjiaoClsRules::GetProficiencyBonus(Progression.Level);
}

bool UAnjiaoProgressionComponent::IsProficient(FName ProficiencyRowId) const
{
	return Progression.ProficiencyRowIds.Contains(ProficiencyRowId);
}

FAnjiaoCasterReadout UAnjiaoProgressionComponent::GetCasterReadout() const
{
	return AnjiaoClsRules::GetCasterReadout(Cfg.FindRow(Progression.ClassRowId));
}

bool UAnjiaoProgressionComponent::SetProficiencies(TConstArrayView<FName> RowIds)
{
	// 含未登记行 ⇒ 断言 + 整批拒绝（不部分写入）；同集合重复调用短路。
	for (const FName& RowId : RowIds)
	{
		const FAnjiaoClsCfgRow* Row = Cfg.FindRow(RowId);
		checkf(Row != nullptr,
			TEXT("[Anjiao] API-CLS-010 OPEN-0008: DT_ClassCfg 缺 PROF-* 行 '%s'（整批拒绝）"), *RowId.ToString());
		if (Row == nullptr) { return false; } // 捕获态守卫
	}
	// 同集合短路（序无关）。
	if (RowIds.Num() == Progression.ProficiencyRowIds.Num())
	{
		bool bSame = true;
		for (const FName& RowId : RowIds)
		{
			if (!Progression.ProficiencyRowIds.Contains(RowId)) { bSame = false; break; }
		}
		if (bSame) { return true; }
	}
	Progression.ProficiencyRowIds.Reset();
	for (const FName& RowId : RowIds)
	{
		Progression.ProficiencyRowIds.Add(RowId);
	}
	return true;
}

TArray<FName> UAnjiaoProgressionComponent::GetProficiencyRows() const
{
	return Progression.ProficiencyRowIds;
}

// ---------------------------------------------------------------- 一次性选定（API-CLS-005/008）

bool UAnjiaoProgressionComponent::CanSelectOnce(FName RowId, int32 RequiredLevel, FName CurrentSelection) const
{
	if (!CurrentSelection.IsNone())
	{
		return false; // 已选 ⇒ 终身不可改（第二次短路 false）
	}
	if (Progression.Level < RequiredLevel)
	{
		return false; // 等级不足
	}
	const FAnjiaoClsCfgRow* Row = Cfg.FindRow(RowId);
	checkf(Row != nullptr,
		TEXT("[Anjiao] API-CLS-005 OPEN-0008: DT_ClassCfg 缺行 '%s'（选定禁猜值）"), *RowId.ToString());
	return Row != nullptr;
}

bool UAnjiaoProgressionComponent::SelectSubclass(FName SubclassRowId)
{
	if (!CanSelectOnce(SubclassRowId, 3, Progression.SubclassRowId))
	{
		return false;
	}
	Progression.SubclassRowId = SubclassRowId;
	return true;
}

bool UAnjiaoProgressionComponent::SelectFightingStyle(FName StyleRowId)
{
	if (!CanSelectOnce(StyleRowId, 1, Progression.FightingStyleRowId))
	{
		return false;
	}
	Progression.FightingStyleRowId = StyleRowId;
	return true;
}

bool UAnjiaoProgressionComponent::SelectWeaponMastery(FName MasteryRowId)
{
	if (!CanSelectOnce(MasteryRowId, 12, Progression.WeaponMasteryRowId))
	{
		return false;
	}
	Progression.WeaponMasteryRowId = MasteryRowId; // 只写选择，效果侧经 API-CLS-008 求值
	return true;
}

FName UAnjiaoProgressionComponent::GetWeaponMasterySelection() const
{
	return Progression.WeaponMasteryRowId; // 只回选择，不回效果（空选择合法）
}

// ---------------------------------------------------------------- 职业能力（API-CLS-006/011/012）

FAnjiaoFeatureReadout UAnjiaoProgressionComponent::GetFeatureReadout(FName FeatureRowId) const
{
	return AnjiaoClsRules::GetFeatureReadout(Progression, Cfg.FindRow(FeatureRowId));
}

TArray<FAnjiaoFeatureReadout> UAnjiaoProgressionComponent::GetUnlockedFeatures() const
{
	TArray<FAnjiaoFeatureReadout> Out;
	for (const FAnjiaoClsCfgRow* Row : Cfg.RowsWithPrefix(TEXT("CLS-FEATURE-")))
	{
		if (Row != nullptr && Row->UnlockLevel <= Progression.Level)
		{
			Out.Add(AnjiaoClsRules::GetFeatureReadout(Progression, Row));
		}
	}
	return Out;
}

bool UAnjiaoProgressionComponent::SpendFeatureUse(FName FeatureRowId)
{
	const FAnjiaoClsCfgRow* Row = Cfg.FindRow(FeatureRowId);
	checkf(Row != nullptr,
		TEXT("[Anjiao] API-CLS-012 OPEN-0008: DT_ClassCfg 缺 FEATURE-* 行 '%s'"), *FeatureRowId.ToString());
	if (Row == nullptr) { return false; } // 捕获态守卫
	if (Row->UnlockLevel > Progression.Level)
	{
		return false; // 未解锁
	}
	const int32 Spent = Progression.FeatureUses.FindRef(FeatureRowId);
	if (Spent >= Row->UsesCap)
	{
		return false; // 次数耗尽
	}
	Progression.FeatureUses.FindOrAdd(FeatureRowId) = Spent + 1; // 已用次数 ++（事实）
	return true;
}

void UAnjiaoProgressionComponent::ResetFeatureUses(EAnjiaoRestKind RestKind)
{
	// 幂等：同一休息周期重复调用短路（不重复发沿）。周期键以调用序号近似（B15 休息链每次休息递增）。
	// 按恢复节拍列清零对应条目（长休清长休类、短休清短休类）。
	TArray<FName> ResetIds;
	for (const FAnjiaoClsCfgRow* Row : Cfg.RowsWithPrefix(TEXT("CLS-FEATURE-")))
	{
		if (Row != nullptr && Row->ResetOn == RestKind)
		{
			if (Progression.FeatureUses.Contains(Row->Id))
			{
				ResetIds.Add(Row->Id);
			}
		}
	}
	// 空集清零也发沿（每次休息恰一条）；但同一周期重复调用短路。
	const int64 CycleKey = static_cast<int64>(RestKind) * 1000000 + CurrentSimSeconds();
	if (CycleKey == LastResetCycleKey)
	{
		return; // 同一周期短路（幂等）
	}
	LastResetCycleKey = CycleKey;
	for (const FName& Id : ResetIds)
	{
		Progression.FeatureUses.Remove(Id);
	}
	FAnjiaoFeatureResetEvent Evt;
	Evt.RestKind = RestKind;
	Evt.ResetFeatureRowIds = ResetIds;
	Evt.AtSimSeconds = CurrentSimSeconds();
	FeatureResetSubscribers.Broadcast(Evt);
}

// ---------------------------------------------------------------- 贡献项出口（API-CLS-007/013）

TArray<FAnjiaoStackContribution> UAnjiaoProgressionComponent::GetStyleContributions() const
{
	return AnjiaoClsRules::GetStyleContributions(Progression, Cfg.FindRow(Progression.FightingStyleRowId));
}

FAnjiaoStackContribution UAnjiaoProgressionComponent::GetAttackIntervalContribution() const
{
	return AnjiaoClsRules::GetAttackIntervalContribution(Progression,
		Cfg.FindRow(AnjiaoClsCfgIds::FeatureExtraAttack),
		Cfg.FindRow(AnjiaoClsCfgIds::FeatureExtraAttackImproved));
}

bool UAnjiaoProgressionComponent::AllocateAbilityPoint(EAnjiaoAbility Attr, int32 NewScore)
{
	// C12 EVT-UI-008：只发起请求，经接缝转交 MOD-CHR 校验余额并写基础值 + 消费余额（writer 唯一 MOD-CHR）。
	// 本组件零 RUN-CHR-ATTRIBUTES 赋值（GWT-CLS-02）；未绑定接缝 ⇒ false（不静默改属性）。
	if (!AllocatePointSink.IsSet())
	{
		return false;
	}
	return AllocatePointSink(Attr, NewScore);
}

// ---------------------------------------------------------------- 测试夹具

#if WITH_DEV_AUTOMATION_TESTS
void UAnjiaoProgressionComponent::InitializeForTest(FAnjiaoClsCfgView&& InCfg, FAnjiaoClsProgression&& InProgression)
{
	Cfg = MoveTemp(InCfg);
	Progression = MoveTemp(InProgression);
	LastResetCycleKey = -1;
}
#endif