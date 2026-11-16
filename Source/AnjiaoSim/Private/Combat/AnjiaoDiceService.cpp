// Anjiao · FAnjiaoDiceService 实现 — API-CHT-DIE implementation（C5；ARC-RNG / INV-01 唯一随机点）。
// 本文件是全工程唯一允许出现随机函数调用的编译单元（GWT-CHT-01 / GWT-TOPO-02）。
// 算法均为 [技术值]（ARC-RNG 明示：需求层不关心程序内部怎么产生一个 d20）：
//   MixSeed / NextWord = SplitMix64 变体；NextFace = Lemire 有界乘法简化版（拒绝采样消取模偏差）。
#include "Combat/AnjiaoDiceService.h"
#include "HAL/PlatformTLS.h"

// API-CHT-DIE implementation（topo_check.py GWT-TOPO-02 打标：本文件内随机 grep 合法）

namespace
{
	// 游戏线程 ID（首次调用时记录；ARC-RNG 1.4 单点纪律）。
	uint32 GAnjiaoGameThreadId = 0;
}

void FAnjiaoDiceService::AssertGameThread()
{
	const uint32 Current = FPlatformTLS::GetCurrentThreadId();
	if (GAnjiaoGameThreadId == 0)
	{
		GAnjiaoGameThreadId = Current; // 首次调用线程即游戏线程（服务只在同步结算链内被调）
	}
	checkf(Current == GAnjiaoGameThreadId,
		TEXT("API-CHT-DIE: 非游戏线程调用（ARC-RNG 1.4：禁止异步/Worker 线程掷骰，锁会破坏确定性）"));
}

uint64 FAnjiaoDiceService::MixSeed(int64 BaseSeed, uint8 DomainOrdinal)
{
	// SplitMix64 变体 [技术值]：BaseSeed 与域序数定长混合，一次性派生（不随 DrawsUsed 变）。
	uint64 Z = static_cast<uint64>(BaseSeed) + 0x9E3779B97F4A7C15ULL * (static_cast<uint64>(DomainOrdinal) + 1);
	Z = (Z ^ (Z >> 30)) * 0xBF58476D1CE4E5B9ULL;
	Z = (Z ^ (Z >> 27)) * 0x94D049BB133111EBULL;
	return Z ^ (Z >> 31);
}

uint64 FAnjiaoDiceService::NextWord(EAnjiaoRngDomain Domain)
{
	// SplitMix64 步进 [技术值]：每取一词状态进一位（流状态派生自 BaseSeed+域序数，DrawsUsed 另记颗数）。
	const uint8 Ordinal = static_cast<uint8>(Domain);
	uint64& State = StreamState[Ordinal];
	State += 0x9E3779B97F4A7C15ULL;
	uint64 Z = State;
	Z = (Z ^ (Z >> 30)) * 0xBF58476D1CE4E5B9ULL;
	Z = (Z ^ (Z >> 27)) * 0x94D049BB133111EBULL;
	return Z ^ (Z >> 31);
}

int32 FAnjiaoDiceService::NextFace(EAnjiaoRngDomain Domain, int32 Faces)
{
	// 拒绝采样 [技术值]（Lemire 有界乘法简化版）：取模偏差必须消除（ARC-RNG 1.3）。
	// 64 位词映射 [1, Faces]：先取高 32 位乘 Faces 得候选，低 32 位 < 阈值则拒绝重取。
	// 循环次数由流决定，不引入实时性 ⇒ 仍可重放。
	checkf(Faces >= 2, TEXT("API-CHT-DIE: Faces=%d < 2（面数合法域由入口把关）"), Faces);
	const uint64 M = static_cast<uint64>(Faces);
	const uint64 Threshold = (0x100000000ULL - M) % M; // 2^32 mod M 的拒绝阈值
	for (;;)
	{
		const uint64 Word = NextWord(Domain);
		const uint64 Low = Word & 0xFFFFFFFFULL;
		if (Low >= Threshold)
		{
			const uint64 High = Word >> 32;
			return static_cast<int32>((High * M) >> 32) + 1; // [1, Faces]
		}
		// 拒绝：继续取下一词（不预生成、不批量抽）。
	}
}

void FAnjiaoDiceService::InjectBaseSeed(int64 Seed)
{
	checkf(!bSeedInjected, TEXT("API-CHT-DIE: BaseSeed 重复注入（只准一次：新档 B15 / 读档 C7 / 单测）"));
	checkf(Seed != 0, TEXT("API-CHT-DIE: BaseSeed=0 是未注入哨兵，不得作为合法种子（禁引擎默认种子）"));
	Streams.BaseSeed = Seed;
	Streams.DrawsUsed.Empty();
	for (uint8 D = 0; D < 5; ++D)
	{
		StreamState[D] = MixSeed(Seed, D);
		Streams.DrawsUsed.Add(static_cast<EAnjiaoRngDomain>(D), 0);
	}
	bSeedInjected = true;
}

void FAnjiaoDiceService::RestoreStreams(const FAnjiaoRngStreams& InStreams)
{
	// 读档恢复（C7）：BaseSeed + DrawsUsed 整体恢复；流状态重放到 DrawsUsed 位置（不重放历史点数）。
	checkf(InStreams.BaseSeed != 0, TEXT("API-CHT-DIE: 读档 BaseSeed=0（存档损坏，禁引擎默认种子）"));
	Streams = InStreams;
	for (uint8 D = 0; D < 5; ++D)
	{
		const EAnjiaoRngDomain Domain = static_cast<EAnjiaoRngDomain>(D);
		StreamState[D] = MixSeed(InStreams.BaseSeed, D);
		const int64* Used = InStreams.DrawsUsed.Find(Domain);
		const int64 Steps = Used ? *Used : 0;
		// 重放流状态到 DrawsUsed 位置（只进状态、不产点数；新增域补 0，INV-07）。
		for (int64 I = 0; I < Steps; ++I)
		{
			StreamState[D] += 0x9E3779B97F4A7C15ULL;
		}
		if (!Streams.DrawsUsed.Contains(Domain))
		{
			Streams.DrawsUsed.Add(Domain, 0);
		}
	}
	bSeedInjected = true;
}

FAnjiaoDiceResult FAnjiaoDiceService::Roll(const FAnjiaoDiceExpr& Expr, EAnjiaoRngDomain Domain)
{
	AssertGameThread();
	checkf(bSeedInjected, TEXT("API-CHT-DIE: BaseSeed 未注入（SEQ-BOOT 责任；禁引擎默认种子，GWT-CHT-01）"));
	checkf(Expr.Count >= 1, TEXT("API-CHT-DIE: Count=%d < 1（禁回退默认骰池）"), Expr.Count);
	checkf(Expr.Faces >= 2, TEXT("API-CHT-DIE: Faces=%d < 2（禁回退默认骰池）"), Expr.Faces);
	checkf(static_cast<uint8>(Domain) < 5, TEXT("API-CHT-DIE: Domain 非成员"));

	FAnjiaoDiceResult Out;
	const bool bDual = (Expr.Advantage != EAnjiaoAdvantage::NONE);

	if (bDual)
	{
		// 优劣势 = 双骰取高/取低（全工程仅此一处，INV-01）；消耗 2 步（ARC-RNG 1.3）。
		const int32 A = NextFace(Domain, Expr.Faces);
		const int32 B = NextFace(Domain, Expr.Faces);
		Out.NaturalDice.Add(A);
		Out.NaturalDice.Add(B);
		const bool bTakeHigh = (Expr.Advantage == EAnjiaoAdvantage::ADVANTAGE);
		Out.bHighDieUsed = bTakeHigh;
		Out.NaturalValue = bTakeHigh ? FMath::Max(A, B) : FMath::Min(A, B);
		Streams.DrawsUsed[Domain] += 2;
	}
	else
	{
		// N dM：消耗 N 步；逐颗明细。
		int32 Sum = 0;
		for (int32 I = 0; I < Expr.Count; ++I)
		{
			const int32 Face = NextFace(Domain, Expr.Faces);
			Out.NaturalDice.Add(Face);
			Sum += Face;
		}
		Out.NaturalValue = Sum;
		Streams.DrawsUsed[Domain] += Expr.Count;
	}

	Out.Total = Out.NaturalValue + Expr.Modifier;
	return Out;
}