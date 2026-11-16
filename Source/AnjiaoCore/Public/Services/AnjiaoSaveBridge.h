// Anjiao · MOD-SAV 面采集/回写桥（C7；Save 只依赖 Core 的 B-3 边界与各 writer 模块的接缝）。
// 背景：AnjiaoSave 不得依赖 AnjiaoSim（B-3），但收面/回填必须触达各 writer 的 RUN-* 状态。
// 处置：桥接口声明在 Core（纯虚），实现在 Sim（UAnjiaoSaveWorldBridge，持各 writer 宿主弱引用），
//       装配根 D-7 单点把桥注入 Save 会话（进程级）。Save 只经桥「收面/回填」，零业务写入（D-1/I-5）。
// 纪律：桥是机械搬运面，不含任何规则/数值/派生量计算；派生量重算由各 writer 在回填后自行完成（D-9/L8）。
//       逐实体面（VITALS/MITIGATIONS）按「行 ID + 实例号」寻址；无 writer 宿主的面（#13~#21 归 C9+）
//       采集时返回声明零值、回填时留接缝（本批不造写入方，L3）。
#pragma once

#include "CoreMinimal.h"
#include "State/AnjiaoSaveSlot.h"

/**
 * IAnjiaoSaveBridge — 面采集/回写桥（进程级一份，由 Sim 侧实现、装配根注入）。
 * CollectSlot：只读快照式收面（不写任何 RUN-*，W5）；RestoreSlot：把面回填各 writer（L8，唯一 writer 各写自己那份）。
 * 两个方向都只搬运载荷；发号器与随机流水逐字恢复（D-10，禁重算）在 RestoreSlot 内由 MOD-SAV 经桥完成。
 */
// 纯虚接口（无 .cpp 定义）：不加 ANJIAOCORE_API——构造/析构内联，避免 dllimport 无导出定义的链接错（C4273 同型）。
class IAnjiaoSaveBridge
{
public:
	IAnjiaoSaveBridge() = default;
	virtual ~IAnjiaoSaveBridge() = default;

	/**
	 * 收面（W5）：把当前各 RUN-* 面的值拷贝填进 OutSlot（header 由 MOD-SAV 另行盖章）。
	 * 只读，不写任何 RUN-*；无 writer 宿主的面填声明零值（#13~#21 归 C9+，本批不造写入方）。
	 * bOutHasWorld = 当前是否有玩法世界（无世界时只收进程级面：时钟/到期/随机流）。
	 */
	virtual void CollectSlot(FAnjiaoSaveSlot& OutSlot, bool& bOutHasWorld) const = 0;

	/**
	 * 回写（L8/L9）：把 InSlot 各面回填进各 writer 的 RUN-*（唯一 writer 各写自己那份），
	 * 随后各模块自行重算派生量。发号器（NextInstanceId/NextFacilityInstanceId）与随机流水
	 * （BaseSeed + DrawsUsed）逐字恢复、禁重算（D-10）。读档不结算（I-8）：不推进 SimSeconds、不扣口粮。
	 * 返回 false = 回填失败（如行 ID 悬空），由 MOD-SAV 断言报号（不静默截断、不造默认值）。
	 */
	virtual bool RestoreSlot(const FAnjiaoSaveSlot& InSlot) = 0;

	/**
	 * 读档后不变式校验（L10）：行 ID 不悬空、CurrentHp 与三压力在域内、SimSeconds 与到期队列绝对时刻自洽。
	 * 越界 ⇒ 只断言报号、不静默截断、不造默认值（OPEN-0227 ✅）。返回 false = 存在越界（MOD-SAV 据此拒载）。
	 */
	virtual bool ValidateRestored(const FAnjiaoSaveSlot& InSlot) const = 0;
};