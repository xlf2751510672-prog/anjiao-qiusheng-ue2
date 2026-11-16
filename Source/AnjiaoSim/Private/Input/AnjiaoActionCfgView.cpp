// Anjiao · DT_ActionCfg 视图成型（C8；生产加载与测试注入共用，同 C5 BuildConfigView 手法）。
// 启动断言：行 ID 与键一致；行值仍 ⛔OPEN-0008/OPEN-0016 由内容批次落表。
// 空表（0 行）合法（载体先交，同 C3~C7）；缺被引用行按需触发报号（GWT-INP-05）。
#include "Input/AnjiaoActionCfgView.h"

void BuildActionConfigView(const TMap<FName, FAnjiaoActionCfgRow>& Rows, FAnjiaoActionCfgView& OutView)
{
	OutView = FAnjiaoActionCfgView();
	OutView.Rows = Rows;
	for (const TPair<FName, FAnjiaoActionCfgRow>& P : Rows)
	{
		checkf(!P.Key.IsNone() && P.Key == P.Value.Id,
			TEXT("[Anjiao] SEQ-BOOT B4: DT_ActionCfg 行 ID 与键不一致（'%s'）"), *P.Key.ToString());
	}
	OutView.bReady = true;
}