// Anjiao · UAnjiaoMagicSubsystem — MOD-MGC 宿主（C10；模块卡 24 §4 第一行）。
// World 级（UWorldSubsystem，单实例随 World 生死）：法术位/增益是玩家这一局的资源账本（逐角色一份以身份寻址）。
// 持有：RUN-SPELL-SLOTS + RUN-BUFF-SLOTS（C7 已建形状，本批接 writer；一面两节点同 SEC-WORLD 手法）。
// 口径：ADR-S-0017（D-1 存已用派生剩余 / D-2 三类到期队列 / D-3 专注互斥 / D-4 三槽+列表 / D-5 DC 纯函数 / D-6 存档面）；
//       30-CONTRACT/36 MGC 半边（15 条 + 4 EVT）；40-STATE/46（SM-CONCENTRATION 派生态机）。
// 纪律：零新 JOB-*（EXP-COOLDOWN/EXP-RECOVERY/EXP-BUFF 三类经 JOB-EXPIRY-TICK）；零随机自掷/零 HP 写（INV-01/02）；
//       零叠加求值（唯一 API-CHT-003，GWT-MGC-04）；压力闸门唯一 API-CHR-007；战斗态只读 API-INP-005（不自持）；
//       RUN-CHR-*/RUN-CHT-*/RUN-CLS-* 零赋值；MOD-CLS 不反向依赖；派生量不落盘；链内零 Flush（I-7）；
//       零先攻节点（OPEN-0235）；升环零入口（OPEN-0240）；专注单次 ≥20%（OPEN-0241 已决）；
//       恢复串行低→高 + 长休全环位（OPEN-0242 已决）；记忆随时可换（OPEN-0243 已决）。
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Services/AnjiaoMgcApi.h"
#include "Services/AnjiaoContentApi.h"
#include "State/AnjiaoSaveSectionMagic.h"
#include "State/AnjiaoCombatState.h"
#include "State/AnjiaoCharacterState.h"
#include "State/AnjiaoWorldState.h"
#include "Magic/AnjiaoMgcCfgView.h"
#include "AnjiaoMagicSubsystem.generated.h"

class UAnjiaoClockSubsystem;
class IAnjiaoCharacterApi;
class IAnjiaoClsApi;
class IAnjiaoDiceApi;
class IAnjiaoDamageableApi;
class IAnjiaoCombatApi;
class IAnjiaoInputApi;

UCLASS()
class ANJIAOSIM_API UAnjiaoMagicSubsystem : public UWorldSubsystem, public IAnjiaoMgcApi
{
	GENERATED_BODY()

public:
	// ---- UWorldSubsystem ----
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	/** 生产路径：受检加载 DT_MgcCfg（第十张技术配置表，归 C10）→ 建视图 → 注册三类到期回调 + 订阅受击/跨零/长休沿。 */
	void LoadMagicConfig();

	const FAnjiaoMgcCfgView& GetConfigView() const { return Cfg; }

	// ---- IAnjiaoMgcApi（36 §2；001/002 静态纯函数在 AnjiaoMagicRules） ----
	virtual FAnjiaoSpellSlotReadout GetSpellSlotReadout() const override;
	virtual bool SpendSlot(int32 Ring, FName SpellRowId) override;
	virtual FAnjiaoSlotRecoveryOutcome SettleSlotRecovery(int32 Ring) override;
	virtual bool RequestSlotRecovery(int32 Ring) override;
	virtual bool SetMemorizedSpells(TConstArrayView<FName> SpellRowIds) override;
	virtual FAnjiaoConcentrationReadout GetConcentrationReadout() const override;
	virtual FAnjiaoCastQuote QuoteCast(FName SpellRowId, int64 TargetInstanceId) const override;
	virtual FAnjiaoCastOutcome CastSpell(FName SpellRowId, int64 TargetInstanceId) override;
	virtual FAnjiaoDiseaseDispel DispelDisease(int64 TargetInstanceId, FName SpellRowId) override;
	virtual bool ApplyBuff(FName BuffRowId, EAnjiaoBuffSource SourceKind, FName SourceId, int64 ExpireSimSeconds) override;
	virtual int32 RevokeBuff(FName SourceId) override;
	virtual FAnjiaoBuffReadout GetBuffReadout() const override;
	virtual TArray<FAnjiaoStackContribution> GetBuffContributions() const override;
	virtual void DailySettlement(int64 AnchorSimSeconds) override;

	// ---- 事件订阅口（唯一发布点本子系统） ----
	virtual FAnjiaoSpellCastSignature& OnSpellCast() override { return SpellCastSubscribers; }
	virtual FAnjiaoConcentrationChangedSignature& OnConcentrationChanged() override { return ConcentrationChangedSubscribers; }
	virtual FAnjiaoBuffChangedSignature& OnBuffChanged() override { return BuffChangedSubscribers; }
	virtual FAnjiaoSlotRecoveredSignature& OnSlotRecovered() override { return SlotRecoveredSubscribers; }

	// ---- 上游接缝（装配根 D-7 注入；未绑定即断言报号） ----
	void SetClock(UAnjiaoClockSubsystem* InClock) { Clock = InClock; }
	void SetContentApi(const IAnjiaoContentApi* InContent) { Content = InContent; }
	void SetCharacterApi(IAnjiaoCharacterApi* InChar) { Character = InChar; }
	void SetClsApi(IAnjiaoClsApi* InCls) { Cls = InCls; }
	void SetDiceApi(IAnjiaoDiceApi* InDice) { Dice = InDice; }
	void SetDamageableApi(IAnjiaoDamageableApi* InDamageable) { Damageable = InDamageable; }
	void SetCombatApi(IAnjiaoCombatApi* InCombat) { Combat = InCombat; }
	void SetInputApi(IAnjiaoInputApi* InInput) { Input = InInput; }
	/** 角色实例号接缝（专注/受击目标判定；装配根经主角色注入）。 */
	void SetCharacterIdentity(FName InRowId, int64 InInstanceId) { CharacterRowId = InRowId; CharacterInstanceId = InInstanceId; }
	/** 疾病态读写接缝（本体归 B8/内容批次；未绑定 ⇒ DispelDisease 返回无病零副作用）。 */
	void SetDiseaseReader(TFunction<bool(int64)> Fn) { DiseaseReader = MoveTemp(Fn); }
	void SetDiseaseWriter(TFunction<void(int64, bool)> Fn) { DiseaseWriter = MoveTemp(Fn); }

	// ---- RUN-* 只读面（C7 存档汇总 / 判据用） ----
	const FAnjiaoSpellSlots& GetSpellSlots() const { return SpellSlots; }
	const FAnjiaoBuffSlots& GetBuffSlots() const { return BuffSlots; }

	// ---- C7 存档采集/恢复口（生产路径；MOD-SAV 经桥调用） ----
	void ExportState(FAnjiaoSpellSlots& OutSpellSlots, FAnjiaoBuffSlots& OutBuffSlots) const;
	void ImportState(FAnjiaoSpellSlots&& InSpellSlots, FAnjiaoBuffSlots&& InBuffSlots);

	// ---- 长休批量恢复（SEQ-REST L7 caller，OPEN-0242 已决：一次性回满全部环位绕过阈值） ----
	void RecoverAllSlotsLongRest();

	/**
	 * C12 角色就位后重订阅（创建链/读档生成角色后由装配根调用；LoadMagicConfig 时角色未就位）。
	 * 幂等：先撤旧句柄再订阅受击/跨零/长休三条沿（与生产 LoadMagicConfig 同路径）。
	 */
	void ResubscribeCharacterEvents();

#if WITH_DEV_AUTOMATION_TESTS
	void InitializeWithConfigForTest(FAnjiaoMgcCfgView&& View, UAnjiaoClockSubsystem* InClock, const IAnjiaoContentApi* InContent);
#endif

private:
	// ---- 内部助手 ----
	int64 Now() const;
	const FAnjiaoSpellRow* RequireSpellRow(FName RowId) const;
	const FAnjiaoMgcCfgRow* RequireCfgRow(FName RowId) const;
	int32 CfgScalar(FName RowId) const;

	/** 每环上限现算（SLOT-CAP-* by 等级 × 环位；HALF 逐环减半四舍五入、最高 3 环）。 */
	int32 RingCapOf(int32 Ring) const;
	/** 记忆容量现算（等级 + 施法调整值 + MEMORIZE-BONUS）。 */
	int32 MemorizeCapOf() const;
	/** 施法属性调整值（经 API-CHR-001/002 + API-CLS-009 施法属性）。 */
	int32 CastingAbilityModOf() const;

	/** 冷却截止现算（队列 EXP-COOLDOWN 项；戏法全局项 CANTRIP-GLOBAL）。 */
	int64 CooldownEndOf(FName SpellRowId, bool bCantrip) const;
	/** 投/重写冷却项（施放时定值；加速只缩冷却，比率经 API-CHT-003）。 */
	void EnqueueCooldown(FName SpellRowId, bool bCantrip, int64 Deadline);

	/** 专注替换/清空（SM-CONCENTRATION；发 EVT-MGC-002）。 */
	void ReplaceConcentration(FName NewSpellRowId, FName ReasonRowId);
	void ClearConcentration(FName ReasonRowId);

	/** 增益到期项投/撤（EXP-BUFF；OwnerId = SourceId）。 */
	void EnqueueBuffExpiry(FName SourceId, int64 Deadline);
	void RemoveBuffExpiry(FName SourceId);

	/** 清空全部增益 + 专注（死亡/长休；发 EVT-MGC-003 逐项 + EVT-MGC-002）。 */
	void ClearAllBuffs(FName ReasonRowId);

	/** 受击沿回调（EVT-CHT-001：单次 ≥20% MaxHp → 体质豁免，失败清专注）。 */
	void OnDamageResolved(const FAnjiaoDamageResolved& Event);
	/** HP 跨零沿回调（EVT-CHT-002：清专注 + 清增益）。 */
	void OnHpZeroCrossed(const FAnjiaoHpZeroCrossEvent& Event);
	/** 长休沿回调（EVT-CHR-002 LONG：清增益 + 清专注 + 全环位恢复）。 */
	void OnRestSettled(const FAnjiaoRestSettledEvent& Event);

	/** 三类到期回调（COOLDOWN/RECOVERY/BUFF；唯一合法驱动方 JOB-EXPIRY-TICK）。 */
	void OnCooldownExpiry(const FAnjiaoExpiryEntry& Entry);
	void OnRecoveryExpiry(const FAnjiaoExpiryEntry& Entry);
	void OnBuffExpiry(const FAnjiaoExpiryEntry& Entry);

	/** 发 EVT-MGC-003 增益变化沿。 */
	void EmitBuffChanged(FName SourceId, FName BuffRowId, EAnjiaoBuffSource SourceKind, FName ChangeKind);

	// ---- 状态（RUN-SPELL-SLOTS / RUN-BUFF-SLOTS 唯一 writer = 本子系统） ----
	FAnjiaoSpellSlots SpellSlots;
	FAnjiaoBuffSlots BuffSlots;

	FAnjiaoMgcCfgView Cfg;

	/** S2 幂等锚点（-1 = 尚未结算）。 */
	int64 LastDailyAnchor = -1;

	/** 恢复串行闸门（✅OPEN-0242：按环位从低到高排队；当前在途恢复环位，−1 = 无）。 */
	int32 PendingRecoveryRing = -1;

	/** 冷却到期项索引（法术行 ID → SeqId；戏法全局项键 = CANTRIP-GLOBAL）。 */
	TMap<FName, int64> CooldownSeqBySpell;
	/** 增益到期项索引（SourceId → SeqId）。 */
	TMap<FName, int64> BuffSeqBySource;
	/** 恢复到期项索引（环位 → SeqId）。 */
	TMap<int32, int64> RecoverySeqByRing;

	/** 事件订阅口（唯一发布点本子系统）。 */
	FAnjiaoSpellCastSignature SpellCastSubscribers;
	FAnjiaoConcentrationChangedSignature ConcentrationChangedSubscribers;
	FAnjiaoBuffChangedSignature BuffChangedSubscribers;
	FAnjiaoSlotRecoveredSignature SlotRecoveredSubscribers;

	/** 上游接缝（装配根 D-7 注入）。 */
	UAnjiaoClockSubsystem* Clock = nullptr;
	const IAnjiaoContentApi* Content = nullptr;
	IAnjiaoCharacterApi* Character = nullptr;
	IAnjiaoClsApi* Cls = nullptr;
	IAnjiaoDiceApi* Dice = nullptr;
	IAnjiaoDamageableApi* Damageable = nullptr;
	IAnjiaoCombatApi* Combat = nullptr;
	IAnjiaoInputApi* Input = nullptr;
	FName CharacterRowId;
	int64 CharacterInstanceId = 0;
	TFunction<bool(int64)> DiseaseReader;
	TFunction<void(int64, bool)> DiseaseWriter;

	/** 订阅句柄（Deinitialize 移除）。 */
	FDelegateHandle DamageResolvedHandle;
	FDelegateHandle HpZeroCrossedHandle;
	FDelegateHandle RestSettledHandle;
};