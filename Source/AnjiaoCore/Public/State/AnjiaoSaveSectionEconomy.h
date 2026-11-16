// Anjiao · SEC-ECON(#19) 存档面载荷（C7 实装 71-structs-economy §2.1；🧊 第三十一批冻结保留）。
// 🧊 冻结说明（需求库 ADR-0030 D-8 / 本层 ADR-S-0019）：阵营机制全面冻结 ⇒ 本面落盘值中立、
// 面与字段面不变、不新增迁移；writer/reader 标注为冻结前口径留痕，冻结期触发点 = 0。恢复须另走 ADR。
// 三条硬纪律：USTRUCT 不含 AActor/TObjectPtr；逻辑实体只用 FName 行 ID；派生量不落盘。
// 字段名逐一照 71，不自造。SchemaVersion 一处副本（74 §3.1）。金币不在此（在 SEC-CHR-ATTR.GoldBalance）。
// C7 只建形状 + 迁移 + 接缝：writer 宿主归 C11（MOD-ECON），本批无写入方（冻结项零代码）。
#pragma once

#include "CoreMinimal.h"
#include "AnjiaoSaveSectionEconomy.generated.h"

/** TYP-FACTION-RELATION（71 §2.1）。逐阵营一条；好感档存 int32 序号事实（0=敌视…4=同盟，不建枚举）。 */
USTRUCT(BlueprintType)
struct FAnjiaoFactionRelation
{
	GENERATED_BODY()

	/** 好感档序号（0–4，事实、落盘）；迁移补 2（中立 = 声明过的默认档）。F 档/倍率/概率全派生。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Economy")
	int32 RelationTier = 2;

	/** 欠费期数（≥0，事实）；迁移补 0。账单到期未缴 +1、缴清归 0。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Economy")
	int32 ArrearsPeriods = 0;

	/** 当期账单截止绝对模拟秒；−1 = 无账单（哨兵）；到期投 EXP-BILL 项。零倒计时字段。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Economy")
	int64 BillDeadlineSimSeconds = -1;

	/** 戒备期标志（事实；独立轴不是好感档）；缴清当期账单即清。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Economy")
	bool bAlertActive = false;

	/** 跨档问询已发键集（只增不减）；迁移补空集。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Economy")
	TArray<FName> InquiryDoneKeys;

	/** 同盟挡袭下次可用绝对模拟秒；−1 = 可用（哨兵）；非同盟档不消费本字段。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Economy")
	int64 AllianceBlockDeadlineSimSeconds = -1;

	/** 限购已用计数（键 = QUOTA-* 行 ID）；迁移补空 TMap（零已用）；额度上限派生。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Economy")
	TMap<FName, int32> QuotaUsed;

	/** 限购窗口锚点绝对模拟秒；窗口长度 ⛔OPEN-0246（字段照落盘、QUOTA-WINDOW-* 行留空）；−1 = 未初始化。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Economy")
	int64 QuotaWindowAnchorSimSeconds = -1;

	/** 已接任务键集（空集接缝 ⛔OPEN-0247：任务系统全库零定义体，只存形状、零写入方）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Economy")
	TArray<FName> TaskKeys;
};

/**
 * RUN-ECON-RELATION（71 §2.1，[契约已定]，🧊冻结保留）。聚落关系面唯一事实源，World 级一份。
 * 两阵营各一条、互不影响（归属判定 ⛔OPEN-0244，本面两条照存）。
 * 不落盘：F 档结论/缴费倍率/买价折扣/袭击概率/限购额度上限与剩余/账单金额/「是否可被袭击」。无发号器。
 */
USTRUCT(BlueprintType)
struct FAnjiaoEconRelation
{
	GENERATED_BODY()

	/** 键 = 阵营行 ID（两阵营，FACTION-* 行）；值 = 该阵营关系条目。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Economy")
	TMap<FName, FAnjiaoFactionRelation> Factions;

	/** 全局版本冗余校验副本。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anjiao|Economy")
	int32 SchemaVersion = 0;
};