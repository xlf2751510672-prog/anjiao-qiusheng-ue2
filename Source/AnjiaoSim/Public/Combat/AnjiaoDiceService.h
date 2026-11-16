// Anjiao · FAnjiaoDiceService — API-CHT-DIE 唯一随机入口实现（C5；ARC-RNG / INV-01）。
// 非 UObject 纯服务（ARC-RNG 1.1：不进 GC、不出现在 .uasset）；宿主 UAnjiaoCombatSubsystem 持 TSharedRef，
// 装配根经 ANJIAO_BIND_API_WORLD(..., MakeShared<FAnjiaoDiceService>()) 绑定（D-7 唯一点）。
// 本文件是全工程唯一允许出现随机函数调用的编译单元（GWT-CHT-01 / GWT-TOPO-02 打标 'API-CHT-DIE implementation'）。
// 确定性四条（ARC-RNG）：分域种子派生（SplitMix64 变体 [技术值]）/ 逐骰消耗（实际颗数）/
// 拒绝采样消取模偏差（Lemire 简化版 [技术值]）/ 游戏逻辑线程单点（零锁）。
#pragma once

#include "CoreMinimal.h"
#include "Services/AnjiaoCombatApi.h"

/**
 * FAnjiaoDiceService — RUN-RNG-STREAMS 唯一 writer（Roll 内部进位）。
 * 重放一致性：StreamSeed[Domain] = MixSeed(BaseSeed, DomainOrdinal)，一次性派生不随 DrawsUsed 变；
 * 每次 Roll 从该域流取词，消耗步数 = 实际掷出颗数（N dM = N；优劣势 = 2；正常 = 1）。
 * 不预生成、不批量抽、不按表达式复杂度折算（ARC-RNG 1.3）。
 */
class ANJIAOSIM_API FAnjiaoDiceService : public IAnjiaoDiceApi
{
public:
	FAnjiaoDiceService() = default;

	// ---- IAnjiaoDiceApi ----
	virtual FAnjiaoDiceResult Roll(const FAnjiaoDiceExpr& Expr, EAnjiaoRngDomain Domain) override;
	virtual const FAnjiaoRngStreams& GetStreams() const override { return Streams; }
	virtual void InjectBaseSeed(int64 Seed) override;
	virtual void RestoreStreams(const FAnjiaoRngStreams& InStreams) override;

private:
	/** 64 位定长混合（SplitMix64 变体 [技术值]，ARC-RNG 1.2）；序数输入稳定可重放（不用 FName 哈希）。 */
	static uint64 MixSeed(int64 BaseSeed, uint8 DomainOrdinal);

	/** 取该域流下一个 64 位词（SplitMix64 步进 [技术值]）；DrawsUsed 进位由 Roll 按颗数记。 */
	uint64 NextWord(EAnjiaoRngDomain Domain);

	/** 拒绝采样映射 [1, Faces]（Lemire 有界乘法简化版 [技术值]；循环次数由流决定，不引入实时性）。 */
	int32 NextFace(EAnjiaoRngDomain Domain, int32 Faces);

	/** 游戏线程断言（ARC-RNG 1.4：非游戏线程调用即断言；零锁）。 */
	static void AssertGameThread();

	/** RUN-RNG-STREAMS（BaseSeed + 每域 DrawsUsed；SchemaVersion 由 MOD-SAV 盖章 C7）。 */
	FAnjiaoRngStreams Streams;

	/** 每域流状态（派生自 BaseSeed + 域序数 + DrawsUsed；不持久化——现算可重放）。 */
	uint64 StreamState[5] = { 0, 0, 0, 0, 0 };

	/** BaseSeed 已注入标记（0 = 未注入哨兵；Roll 时断言，禁引擎默认种子）。 */
	bool bSeedInjected = false;
};