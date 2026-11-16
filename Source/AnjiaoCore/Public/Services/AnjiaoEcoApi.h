// Anjiao · MOD-ECO 契约接口（C10；定义体唯一落点 30-CONTRACT/37，本头只切签名）。
// 接口声明只在 AnjiaoCore、实现只在 AnjiaoSim（UAnjiaoEcoSubsystem，World 级）、注入点唯一装配根（D-7）。
// 纯虚接口跨模块不加 ANJIAOCORE_API（构造/析构内联，避 dllimport 链接错；同 C7 IAnjiaoSaveBridge 手法）。
// 纪律：零新 JOB-*（腐坏/补刷走统一到期队列）；零新 EXP-* 类别（SPOILAGE/RESPAWN 均既有）；
//       零随机自掷（INV-01，概率经 API-CHT-DIE）；零 HP 写（INV-02，本模块无扣血）；
//       零 SpawnActor（生物 Actor 归表现层）；RUN-SPOILAGE/RUN-WORLD-STATE/RUN-ITEM-INSTANCE 零写入；
//       派生量不落盘（阶段/枯竭/可采/上限全现算）；基地卫生零实装（OPEN-0234 已取消）。
#pragma once

#include "CoreMinimal.h"
#include "State/AnjiaoWorldState.h"
#include "State/AnjiaoEcologyState.h"

// ---- 三条 EVT-ECO-* 订阅口（发布点唯一 UAnjiaoEcoSubsystem；只发沿，载荷不落盘） ----
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoCarcassSettledSignature, const FAnjiaoCarcassSettledEvent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoPopulationDepletedSignature, const FAnjiaoPopulationDepletedEvent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoCreatureAggroSignature, const FAnjiaoCreatureAggroEvent&);

/**
 * IAnjiaoEcoApi — API-ECO-001/003/005/008/009 + GATHER/TRAIL/CARCASS/THERMAL/DAILY（37 §2）。
 * 失败语义统一：缺行/非法参数 → Development 断言报号（禁止静默回退默认）；
 * 结构性校验不过 → 返回失败原因 ID 不写表（GATHER）。
 */
class IAnjiaoEcoApi
{
public:
	virtual ~IAnjiaoEcoApi() = default;

	// ---- 种群与刷新面（37 §2.1） ----

	/** API-ECO-001：区块逐物种读数（当前数事实 + 上限/枯竭/补刷派生）。纯查询。 */
	virtual FAnjiaoPopulationReadout GetChunkPopulation(FAnjiaoChunkKey ChunkKey) const = 0;

	/** API-ECO-003：击杀沿（尸体生成 + 腐坏绑定 + 种群 −− + 枯竭窗口 + 投/重写 EXP-RESPAWN）。返回尸体实例号。 */
	virtual int64 OnCreatureKilled(FName CreatureRowId, FAnjiaoCellKey DeathCell) = 0;

	/** API-ECO-008：EXP-RESPAWN 回调（未达上限则 ++；唯一补刷入口；按队列项消费幂等）。 */
	virtual void RespawnSettle(FAnjiaoChunkKey ChunkKey, FName CreatureRowId) = 0;

	// ---- 采集面（37 §2.2；GatherPath FName 占位 ⛔INT-GATHER-METHOD） ----

	/** API-ECO-009：采集节点读数（可采派生 now ≥ RegenDeadline）。纯查询。 */
	virtual FAnjiaoGatherNodeReadout GetGatherNodeReadout(FAnjiaoCellKey NodeCell) const = 0;

	/** API-ECO-GATHER：植物采集（NodeCell 寻址）+ 尸体处理（TargetInstanceId 寻址）两条基础链。 */
	virtual FAnjiaoGatherResult Gather(FName GatherPath, int64 TargetInstanceId, FAnjiaoCellKey NodeCell) = 0;

	// ---- 尸体腐坏结算面（37 §2.3；① 层唯一结算方） ----

	/** API-ECO-005：尸体阶段与剩余比例现算（允许查白骨件）。纯查询。 */
	virtual FAnjiaoCarcassReadout GetCarcassReadout(int64 InstanceId) const = 0;

	/** API-ECO-CARCASS：Settler=MOD-ECO 的唯一结算入口（到期回调驱动；副作用只有发沿 + 回报）。 */
	virtual FAnjiaoCarcassSettle SettleCarcass(int64 InstanceId) = 0;

	// ---- 索敌与失温面（37 §2.4；只读消费 API-ITEM-009/010 合计） ----

	/** API-ECO-TRAIL：SC 索敌结算（追踪距离 = 基准 ×(1 + SC × 系数)；掠食者筛选 ⛔INT-HOSTILITY）。 */
	virtual FAnjiaoTrailEffect GetTrailEffect(int64 CharacterInstanceId, FName CreatureRowId) const = 0;

	/** API-ECO-THERMAL：CW/WP 环境需求档读数（合计转交 + 需求档比较；后果经 THERMAL-* 已决行）。 */
	virtual FAnjiaoThermalDemand GetThermalDemand(int64 CharacterInstanceId) const = 0;

	// ---- 日结算面（37 §2.5，SEQ-DAILY-TICK S5） ----

	/** API-ECO-DAILY：对账补算（走 CARCASS/008 同一入口）+ 再生推进 + 枯竭恢复 + 回报未完成项。Anchor 幂等。 */
	virtual FAnjiaoEcoDailyOutcome DailySettlement(int64 AnchorSimSeconds) = 0;

	// ---- 事件订阅口（订阅方禁止轮询做沿检测） ----

	/** EVT-ECO-001：尸体到期结算沿（逐项各发一条，快进不合并；中间阶段沿不发）。 */
	virtual FAnjiaoCarcassSettledSignature& OnCarcassSettled() = 0;

	/** EVT-ECO-002：种群进入枯竭沿（同一区块快进中只发最终一条）。 */
	virtual FAnjiaoPopulationDepletedSignature& OnPopulationDepleted() = 0;

	/** EVT-ECO-003：索敌进入沿（B14 新增；门控经 API-INP-007 直调，不订阅本事件）。 */
	virtual FAnjiaoCreatureAggroSignature& OnCreatureAggro() = 0;
};