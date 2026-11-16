// Anjiao · MOD-ECON 契约接口（C11；定义体唯一落点 30-CONTRACT/35，本头只切保留面签名）。
// 接口声明只在 AnjiaoCore、实现只在 AnjiaoSim（UAnjiaoEconomySubsystem，进程级）、注入点唯一装配根（D-7）。
// 纯虚接口跨模块不加 ANJIAOCORE_API（同 C7 IAnjiaoSaveBridge / C10 IAnjiaoMgcApi 手法，避 dllimport 链接错）。
// 🧊 第三十一批冻结（ADR-S-0019 D-1）：API-ECON-003~007 / DAILY / EVT-ECON-001~003 / JOB-RAID-ROLL 零代码不声明。
//   保留面：API-ECON-001 QuotePrice（去好感折扣/限购分支，bQuotaExceeded 恒 false）/ 002 ExecuteTrade（去限购计数）/
//   EVT-ECON-004 OnTradeCompleted / 黑市 / 金币转交 API-CHR-015。签名与号段不动，恢复须另走 ADR。
// 纪律：零金币字段（经 API-CHR-015）；零自掷骰（黑市被骗经 API-CHT-DIE SAMPLING 域，INV-01）；
//   零战斗态自持（只读 API-INP-005）；零增益槽（转交 API-MGC-012）；零叠加合算（唯一 API-CHT-003）；
//   零 RUN-FACILITY-*/RUN-ITEM-*/RUN-CHT-VITALS 赋值（后果转交）；零 SpawnActor；零写盘（MOD-SAV）。
#pragma once

#include "CoreMinimal.h"
#include "State/AnjiaoEconomyState.h"

// ---- EVT-ECON-004 订阅口（发布点唯一 UAnjiaoEconomySubsystem；只发事实沿，载荷不落盘） ----
// 🧊 EVT-ECON-001/002/003 随阵营冻结不声明（零代码）。
DECLARE_MULTICAST_DELEGATE_OneParam(FAnjiaoTradeCompletedSignature, const FAnjiaoTradeCompletedEvent&);

/**
 * IAnjiaoEconApi — API-ECON-001/002（35 §2 保留面）。
 * 失败语义统一：缺行/非法参数 → Development 断言报号（禁止回退原价/折率=1，L3）；
 * 前置不成立（金币不足/件数不足）→ 返回 bSuccess=false + ReasonRowId，零写入（原子）。
 * 被骗是合法结果（非失败）。定价三口径同函数（ADR-S-0018 D-1，全工程定价公式唯一一处）。
 */
class IAnjiaoEconApi
{
public:
	virtual ~IAnjiaoEconApi() = default;

	/**
	 * API-ECON-001：唯一定价服务（买/卖/黑市三口径同函数）。纯查询、零扣料、零金币变动、幂等。
	 * 基准价值读 TYP-ITEM-ROW.BaseValueGold；买入折率（魅力斜率+下限）/卖出折半/黑市折价查 PRICE-* 行。
	 * 🧊 好感折扣（友善×0.6）与限购分支冻结：阵营固定中立 ×1.0，bQuotaExceeded 恒 false。
	 * 黑市口径只配 BLACK_MARKET 商人；卖出适用范围按「仅注册商人」保守（⛔OPEN-0032）。
	 * 缺行（ItemRowId/PRICE-*）→ 断言报号，禁回退原价。
	 */
	virtual FAnjiaoPriceQuote QuotePrice(FName ItemRowId, EAnjiaoPriceKind Kind,
		EAnjiaoMerchantKind MerchantKind, FName FactionRowId, int32 Quantity) const = 0;

	/**
	 * API-ECON-002：执行交易（买入入包/卖出移除/黑市被骗骰/金币转交）。非幂等、原子（任一步失败整单回滚）。
	 * 买入 = 经 API-CHR-015 扣金币 + 经 API-ITEM-001 入包；卖出 = 经 API-ITEM-002 移除 + 经 API-CHR-015 加金币。
	 * 黑市被骗经 API-CHT-DIE（SAMPLING 域，概率查 PRICE-* 行）掷一次，命中则金币两失（bScammed=true）。
	 * 🧊 F3 限购计数 QuotaUsed++ 与超限转黑市分支冻结（不消费）。黑市奇物只卖不直买（OPEN-0171 ✅）。
	 * 发 EVT-ECON-004。金币不足/件数不足/缺行 → bSuccess=false + ReasonRowId，零写入。
	 */
	virtual FAnjiaoTradeOutcome ExecuteTrade(FName ItemRowId, EAnjiaoPriceKind Kind,
		EAnjiaoMerchantKind MerchantKind, FName FactionRowId, int32 Quantity, int64 InstanceId) = 0;

	// ---- 事件订阅口（订阅方禁止轮询自己做沿检测） ----

	/** EVT-ECON-004：交易完成沿（每次成交恰发一条，含被骗；快进逐项各发）。 */
	virtual FAnjiaoTradeCompletedSignature& OnTradeCompleted() = 0;
};