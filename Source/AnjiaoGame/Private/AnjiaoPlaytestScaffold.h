// Anjiao · AnjiaoPlaytestScaffold — [玩测脚手架] 世界布置（第五十九批；验收走查前置）。
// 非正式世界生成（B13 归正式批）：灰盒假人（真实生物行）+ 采集点播种 + 长休床铺 + 玩测备料。
// 纪律：假人/采集点标记不入存档面；床铺/备料经既有 API 入正式面（玩测口径，回执注明）；
//   零自创规则数值（HP/AC 读内容行，再生周期读 REGEN-* 行）；零 RUN-* 直写（全经既有写入口）。
// 读档重登记：存档逐实体面含假人生命体征 ⇒ 读档前按同身份重生成假人（L10 行 ID 不悬空）。
#pragma once

#include "CoreMinimal.h"
#include "State/AnjiaoSaveSlot.h"

class UWorld;
class AActor;
class AAnjiaoPlaytestDummy;

namespace AnjiaoPlaytestScaffold
{
	/** 创建链成功后调用：备料 + 假人 + 采集点 + 床铺（幂等；仅非 Shipping 构建生效）。 */
	void SetupWorld(UWorld* World);

	/** 读档世界切换接缝内调用（回填前）：按槽内生命体征面重登记假人（幂等）。 */
	void PrepareForLoad(UWorld* World, const FAnjiaoSaveSlot& Slot);

	/** 会话解绑调用：销毁假人与采集点标记（床铺/备料属正式面，随世界卸载）。 */
	void Teardown();

	/** 最近一个存活假人（攻击目标寻址用；无则 nullptr）。 */
	AAnjiaoPlaytestDummy* FindNearestDummy(UWorld* World, FVector FromLocation);
}