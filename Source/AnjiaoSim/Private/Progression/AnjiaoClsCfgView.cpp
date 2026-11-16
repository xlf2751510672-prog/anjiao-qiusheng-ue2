// Anjiao · DT_ClassCfg 视图成型（C8；生产加载与测试注入共用，同 C5 BuildConfigView 手法）。
// 启动断言：被引用行缺行即报 OPEN 号（GWT-CLS-06）；行值仍 ⛔OPEN-0008/OPEN-0019 由内容批次落表。
// 本批只校验「形状与行 ID 约定」，不填任何行值；空表（0 行）合法（载体先交，同 C3~C7）。
#include "Progression/AnjiaoClsCfgView.h"

void BuildClsConfigView(const TMap<FName, FAnjiaoClsCfgRow>& Rows, FAnjiaoClsCfgView& OutView)
{
	OutView = FAnjiaoClsCfgView();
	OutView.Rows = Rows;

	// 行 ID 约定校验：每行 Id 与键一致、非空（共享受检加载器已查，此处复核视图自洽）。
	for (const TPair<FName, FAnjiaoClsCfgRow>& P : Rows)
	{
		checkf(!P.Key.IsNone() && P.Key == P.Value.Id,
			TEXT("[Anjiao] SEQ-BOOT B4: DT_ClassCfg 行 ID 与键不一致（'%s'）"), *P.Key.ToString());
	}

	// XP 阈值曲线单调性（若存在 XP-* 行）：1→12 级阈值递增；缺行不在此断言（按需触发报号，GWT-CLS-06）。
	// 注：只校验等级阈值行 CLS-XP-NN；XP 来源行 CLS-XP-SRC-*（XpGrant 轴，XpThreshold=0）不参与阈值单调。
	TArray<const FAnjiaoClsCfgRow*> XpRows = OutView.RowsWithPrefix(TEXT("CLS-XP-"));
	int32 PrevThreshold = -1;
	for (const FAnjiaoClsCfgRow* Row : XpRows)
	{
		if (Row == nullptr) { continue; }
		if (Row->Id.ToString().StartsWith(TEXT("CLS-XP-SRC-"))) { continue; } // 来源行非阈值行
		checkf(Row->XpThreshold >= PrevThreshold,
			TEXT("[Anjiao] SEQ-BOOT: DT_ClassCfg XP-* 阈值非单调（'%s' = %d < 前级 %d）"),
			*Row->Id.ToString(), Row->XpThreshold, PrevThreshold);
		PrevThreshold = Row->XpThreshold;
	}

	OutView.bReady = true;
}