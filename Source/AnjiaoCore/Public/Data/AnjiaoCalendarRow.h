// Anjiao · DT_GameCalendar RowStruct（C3 实装 62-structs §2.7；B2 契约，第九张表 = 本层技术配置表）。
// 纪律：字段名/类型逐一照 62 §2.7（D-1 单向派生，不改名不合并不补列）；行值一律归内容导入批次
// （⛔OPEN-0008；季长/区块边长两条接缝 ✅已解除〔ADR-0028〕OPEN-0221/0222，值仍待需求库回填）。
// 一张表四类行（UE DataTable 单一 RowStruct 约束 ⇒ 并集列，行 ID 前缀判别，未用列保持默认值；
// 同 DT_PressureCfg「仅 BAND_EDGE 用」列手法）：
//   CAL-PHASE-*      → Phase / StartHour / EndHour（+ Note，ADR-S-0008 D-4 列清单）
//   CAL-ANCHOR-DAILY → Hour / Minute（↑ 需/21-building 第 3.6.2 节，首版 06:00）
//   CAL-SEASON-*     → Season / LengthDays（⛔ 季长值待回填，缺行启动断言报 OPEN-0222）
//   CAL-SPACE-CHUNK  → CellsPerEdge（⛔ 边长值待回填，缺行启动断言报 OPEN-0221；C++ 零边长常量）
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Data/AnjiaoWorldEnums.h"
#include "AnjiaoCalendarRow.generated.h"

/** TYP-CALENDAR-ROW ← DT_GameCalendar（62 §2.7，形状 [契约已定]；行值 ⛔OPEN-0008）。 */
USTRUCT(BlueprintType)
struct FAnjiaoCalendarRow : public FTableRowBase
{
	GENERATED_BODY()

	/** 行 ID，唯一、与表键一致（CAL-PHASE-001 / CAL-ANCHOR-DAILY / CAL-SEASON-* / CAL-SPACE-CHUNK）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Calendar")
	FName RowId;

	/** 仅 CAL-PHASE-* 用：相位成员（↑ INT-GAME-DAY；本层不重述昼/夜时长）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Calendar")
	EAnjiaoDayPhase Phase = EAnjiaoDayPhase::DAY;

	/** 仅 CAL-PHASE-* 用：起始小时（0–23，本层表示选择 [技术值]，ADR-S-0008 D-4）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Calendar")
	int32 StartHour = 0;

	/** 仅 CAL-PHASE-* 用：结束小时（0–23，不含端点；NIGHT 行跨日界由派生侧处理）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Calendar")
	int32 EndHour = 0;

	/** 仅 CAL-ANCHOR-DAILY 用：日结算锚点小时（↑ 需/21-building 第 3.6.2 节）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Calendar")
	int32 Hour = 0;

	/** 仅 CAL-ANCHOR-DAILY 用：日结算锚点分钟。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Calendar")
	int32 Minute = 0;

	/** 仅 CAL-SEASON-* 用：季成员（↑ 需/23-ecology 第 1.8 节两季制）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Calendar")
	EAnjiaoSeason Season = EAnjiaoSeason::GROWING;

	/** 仅 CAL-SEASON-* 用：一季多少游戏日（⛔OPEN-0222 值待需求库回填；缺行启动断言，不猜值）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Calendar")
	int32 LengthDays = 0;

	/** 仅 CAL-SPACE-CHUNK 用：区块每边格数（⛔OPEN-0221 值待需求库回填；缺行启动断言，不猜值）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Calendar")
	int32 CellsPerEdge = 0;

	/** 仅 CAL-PHASE-* 用：口径注记（ADR-S-0008 D-4 列清单的 note 列；逐行写 ↑ 出处，可机械审计）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Calendar")
	FString Note;
};