// Anjiao · MOD-SAV 契约访问口（C7 实装 15-save-pipeline §3 的 API-SAV-* 与 EVT-SAV-*）。
// 接口在 AnjiaoCore、实现在 AnjiaoSave（B-3：Save 只依赖 Core）；装配根唯一绑定（D-7）：
//   进程域 id = "SaveSession"（存档会话 Subsystem，GameInstance 级，ARC-OWNERSHIP D-2 白名单第④件）。
// 纪律：本组零 JOB-*（写盘同步在帧边界，唯一「节拍」是 D-6 实时计时器，只产请求不产结算）；
//       零随机（唯一例外 D-8「随机丢 1 件」且必经 API-CHT-DIE）；零游戏数值（存什么 ↑ 60-DATA-MODEL，何时存 ↑ 需求层）。
// MOD-SAV 只序列化与迁移、不认识任何系统规则（D-1）：禁止解释任何字段语义、禁止任何 HP/压力/耐久/金币赋值点。
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "State/AnjiaoSaveState.h"
#include "State/AnjiaoSaveSlot.h"
#include "AnjiaoSaveApi.generated.h"

/** EVT-SAV-001 OnSlotWritten（写盘/载入完成共用；唯一发布点 MOD-SAV）。订阅方 MOD-UI 提示。 */
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoSlotWrittenSignature, const FAnjiaoSlotWrittenEvent&);
/** EVT-SAV-002 OnSaveFault（存档故障；禁止任何模块据此改游戏状态）。订阅方 MOD-UI 告警 + 开发期日志。 */
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoSaveFaultSignature, const FAnjiaoSaveFaultEvent&);

/** API-SAV-007 闸门读数（15 §3）：bAllowed + 拒绝理由行 ID（DT_SaveCfg.SAVE-GATE-*）。 */
USTRUCT(BlueprintType)
struct FAnjiaoSaveGate
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Save")
	bool bAllowed = false;

	UPROPERTY(BlueprintReadOnly, Category = "Anjiao|Save")
	FName BlockReasonRowId;
};

UINTERFACE(BlueprintType)
class ANJIAOCORE_API UAnjiaoSaveApi : public UInterface
{
	GENERATED_BODY()
};

/**
 * IAnjiaoSaveApi — MOD-SAV 契约（15 §3，001~010 + DAILY）。
 * 全工程唯一写盘点 = API-SAV-002 Flush（I-7）；唯一「能不能存档」出口 = API-SAV-007 CanSaveNow（D-7）。
 * 读档 = API-SAV-004 LoadSlot（先建 World、再按行 ID 重建、最后回填面，D-9；派生量零入档）。
 */
class ANJIAOCORE_API IAnjiaoSaveApi
{
	GENERATED_BODY()

public:
	/**
	 * API-SAV-001 RequestSave：入队一个存档请求（带幂等键）。返回是否新接受（false = 同键短路或闸门拒绝）。
	 * 只改挂起请求集，不改任何游戏状态、不写盘；请求在下一合法帧边界被 Flush 消费。
	 * 同 (Trigger, Key) 重复投递只算一次（拂晓双触发去重，D-5）；闸门拒绝 ⇒ 保留请求至战斗结束（不丢弃）。
	 */
	virtual bool RequestSave(EAnjiaoSaveTrigger Trigger, int64 IdempotencyKey) = 0;

	/**
	 * API-SAV-002 Flush：实际写盘（全工程唯一写盘点）。前置 = 帧边界且无任何 SEQ-* 链在执行 + CanSaveNow 通过。
	 * 按 D-4 轮转选自动槽 → 收面（只读快照式取数，不写任何 RUN-*）→ 盖 header（含 18 处冗余副本）→
	 * temp→rename → 更新索引 → 发 EVT-SAV-001。写失败 ⇒ 原槽与 .bak 均不动 + EVT-SAV-002。
	 */
	virtual EAnjiaoMigrateOutcome Flush() = 0;

	/**
	 * API-SAV-003 SaveManual：新建手动槽（不占自动轮转），随后走 Flush。战斗中直接拒绝（不挂起，按钮置灰语义）。
	 * 槽名非空；同名允许并存（靠槽 ID 区分）。闸门拒绝 ⇒ 返回 false 且不产生任何文件。
	 */
	virtual bool SaveManual(const FString& DisplayName) = 0;

	/**
	 * API-SAV-004 LoadSlot：读档（终结档拒载，D-8）。读 header → 版本低于当前 ⇒ 逐级 Migrate →
	 * 按 SEQ-LOAD 三段回填各面 → 恢复发号器与随机流水（D-10，禁重算）→ 各模块自行重算派生量。
	 * 版本高于当前 ⇒ 拒载（只进不退）；文件损坏 ⇒ 回退 .bak 重试一次，仍失败拒载（D-11，禁造新档冒充成功）。
	 */
	virtual EAnjiaoMigrateOutcome LoadSlot(int32 SlotId) = 0;

	/** API-SAV-005 ListSlots：只读列槽（终结档也在列表里，只读纪念）。索引损坏 ⇒ 视为无槽、不扫盘重建。 */
	virtual TArray<FAnjiaoSaveIndexEntry> ListSlots() const = 0;

	/** API-SAV-006 GetHeader：只读槽首控制块（终结档可读 header）。槽文件缺失但索引有行 ⇒ 报 EVT-SAV-002 并标不可用。 */
	virtual FAnjiaoSaveHeader GetHeader(int32 SlotId) const = 0;

	/**
	 * API-SAV-007 CanSaveNow：全工程唯一「能不能存档」出口。战斗态只经 API-INP-005 读 bBlocksSave 一位，
	 * 本组不自持战斗态、不订阅 EVT-INP-*（D-7）。读数缺失 ⇒ Development 断言 + 保守拒绝（禁默认放行）。
	 */
	virtual FAnjiaoSaveGate CanSaveNow() const = 0;

	/**
	 * API-SAV-008 Migrate：逐级纯字段迁移（vN→vN+1，不掷骰、不结算、不发 EVT-*）。
	 * 对同一输入幂等；就地改载荷 + 把 header 与各面冗余副本写成当前版本。某级函数缺失 ⇒ 断言报面名与版本号。
	 * 迁移中途异常 ⇒ 不写回原槽（在副本上做，成功才落盘）。调用方唯一 = API-SAV-004。
	 */
	virtual EAnjiaoMigrateOutcome Migrate(FAnjiaoSaveSlot& InOutSlot, int32 FromVersion) = 0;

	/**
	 * API-SAV-009 MarkTerminated：硬核终结标记（写 bTerminated=true、SlotKind 转 TERMINATED_READ_ONLY）。
	 * 幂等；此后 LoadSlot 对该槽恒拒。对简单档调用 ⇒ 断言（简单档处置是三选一，不是终结）。本组不判死亡。
	 */
	virtual bool MarkTerminated(int32 SlotId) = 0;

	/**
	 * API-SAV-010 ExportDebugJson：单向调试导出（仅 Development；Shipping 空实现）。
	 * 只产字符串不写盘；不存在任何「从 JSON 导入」入口（grep 命中即违例）。槽损坏 ⇒ 返回错误标记串不抛异常。
	 */
	virtual FString ExportDebugJson(int32 SlotId) const = 0;

	/**
	 * API-SAV-DAILY SettleDailySummary（= SEQ-DAILY-TICK S8）：只读汇总当日结算面板 → 投递
	 * RequestSave(DAILY_ANCHOR, AnchorSimSeconds) → 由 SEQ-SAVE-WRITE 在链尾之后 flush（不在 S8 内部直接写盘）。
	 * 幂等键 = AnchorSimSeconds（与 S0/I-5 同一把键）；拂晓相位档若已同刻投过 ⇒ 被 001 短路。
	 */
	virtual void SettleDailySummary(int64 AnchorSimSeconds) = 0;

	// ---- 事件订阅口（唯一发布点 MOD-SAV） ----
	virtual FAnjiaoSlotWrittenSignature& OnSlotWritten() = 0;
	virtual FAnjiaoSaveFaultSignature& OnSaveFault() = 0;

	// ---- 会话只读口（C11 MOD-DUN 死亡流程消费；非编号 API-SAV-*，不预占号段 L10） ----

	/** 当前会话难度（读档时缓存 header.Difficulty；未读/写任何槽默认硬核保守）。 */
	virtual EAnjiaoDifficulty GetCurrentDifficulty() const = 0;

	/** 最近自动档槽 ID（可用 ∧ 非终结自动槽中概要日序最大者；无 ⇒ 0。简单模式 LOAD_RECENT 消费）。 */
	virtual int32 GetMostRecentAutoSlotId() const = 0;
};