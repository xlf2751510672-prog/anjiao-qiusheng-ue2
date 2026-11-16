// Anjiao · DT_ItemCfg 启动期只读视图（C6；仿 FAnjiaoPressureCfgView/FAnjiaoCombatCfgView 手法）。
// 普通 C++ 结构（非 USTRUCT）：不进 GC/存档；唯一 writer = 启动期受检加载（生产）或测试夹具注入口。
// 纪律：本视图只装「行值拷贝 + 索引」，零规则零派生；档/损耗/报价判定在 AnjiaoItemRules 与子系统（读视图）。
// 四组空列接缝（CW-*/WP-* OPEN-0229、TOOL-WEAR-* OPEN-0230、MITIG-* OPEN-0226、PROJ-CAP-* 值 OPEN-0026）
// 在被请求时断言报号（GWT-ITEM-07），不在启动期整体断言（否则与 C3/C4/C5 空表闸门叠加无意义）。
#pragma once

#include "CoreMinimal.h"
#include "Data/AnjiaoItemCfgRow.h"

struct FAnjiaoItemCfgView
{
	/** 全部行按 Id 索引（值拷贝；改名即断链，66 §4）。 */
	TMap<FName, FAnjiaoItemCfgRow> Rows;

	/** Subject=ENC 的 BAND_EDGE 行（负重三档边界完备性校验用）。 */
	TArray<FAnjiaoItemCfgRow> EncBandRows;

	/** Subject=DURA-BAND 的 BAND_EDGE 行（五档，按 Lower 升序）。 */
	TArray<FAnjiaoItemCfgRow> DuraBandRows;

	/** 视图成型标记（受检加载通过后才 true）。 */
	bool bReady = false;

	const FAnjiaoItemCfgRow* FindRow(FName Id) const { return Rows.Find(Id); }
};

/**
 * DT_ItemCfg 行 ID 常量（结构，非数值；66 §4 命名规则 ITM-<Kind 简名>-<域>-<档>）。
 * 行 ID 是「读哪一行」的键，值本身 ⛔OPEN-0008 由内容批次落表。本命名集是 C6 [技术值] 选择（记回执）；
 * 改名即断链（40-STATE/42、47 守卫与启动断言都读它）。裸字面量阈值/损耗/系数禁止出现在实现代码（GWT-ITEM-03②）。
 */
namespace AnjiaoItemCfgIds
{
	/** 装束预设套数（结构常量，↑ 需/24-equip-item §5.3「三套」；非可调数值）。 */
	inline constexpr int32 PresetCount = 3;

	// ---- 负重档边界（ENC-BAND-*；两边界 = 超重/绝对上限，值 ⛔OPEN-0008） ----
	inline const FName BandEncNormal = FName(TEXT("ITM-BAND-ENCUMBRANCE-NORMAL"));
	inline const FName BandEncOverloaded = FName(TEXT("ITM-BAND-ENCUMBRANCE-OVERLOADED"));
	inline const FName BandEncImmobile = FName(TEXT("ITM-BAND-ENCUMBRANCE-IMMOBILE"));

	// ---- 耐久五档边界（DURA-BAND-*；百分比区间，值 ⛔OPEN-0008） ----
	inline const FName BandDuraGood = FName(TEXT("ITM-BAND-DURA-GOOD"));
	inline const FName BandDuraWorn = FName(TEXT("ITM-BAND-DURA-WORN"));
	inline const FName BandDuraDamaged = FName(TEXT("ITM-BAND-DURA-DAMAGED"));
	inline const FName BandDuraFailing = FName(TEXT("ITM-BAND-DURA-FAILING"));
	inline const FName BandDuraBroken = FName(TEXT("ITM-BAND-DURA-BROKEN"));

	// ---- 损耗原因（WEAR-*；Numer=基准损耗量，Cause 列标原因；值 ⛔OPEN-0008） ----
	inline const FName WearHitDealt = FName(TEXT("ITM-WEAR-HIT-DEALT"));
	inline const FName WearCritDealt = FName(TEXT("ITM-WEAR-CRIT-DEALT"));
	inline const FName WearChopHard = FName(TEXT("ITM-WEAR-CHOP-HARD"));
	inline const FName WearHitTaken = FName(TEXT("ITM-WEAR-HIT-TAKEN"));
	inline const FName WearCritTaken = FName(TEXT("ITM-WEAR-CRIT-TAKEN"));
	inline const FName WearTypedHit = FName(TEXT("ITM-WEAR-TYPED-HIT"));
	inline const FName WearBlockSuccess = FName(TEXT("ITM-WEAR-BLOCK-SUCCESS"));
	inline const FName WearFall = FName(TEXT("ITM-WEAR-FALL"));
	inline const FName WearWaterExposure = FName(TEXT("ITM-WEAR-WATER-EXPOSURE"));
	inline const FName WearColdExposure = FName(TEXT("ITM-WEAR-COLD-EXPOSURE"));
	inline const FName WearUnmaintained = FName(TEXT("ITM-WEAR-UNMAINTAINED"));

	/** 材质×伤害类型抗性倍率行（Subject=WEAR-TYPED-HIT，Cause=TYPED_HIT，DamageType 列区分；值 ⛔OPEN-0008）。 */
	inline const FName WearTypedPrefix = FName(TEXT("ITM-WEAR-TYPED-"));

	/** 濒毁档损耗加倍（WEAR-MULT-FAILING；Numer/Denum 倍率，值 ⛔OPEN-0008）。 */
	inline const FName WearMultFailing = FName(TEXT("ITM-WEAR-MULT-FAILING"));

	// ---- 耐久上限四因子中的两系数组（材质/品质；Subject=MATERIAL-DURA/QUALITY-DURA，Band 列标档名） ----
	inline const FName SubjectMaterialDura = FName(TEXT("MATERIAL-DURA"));
	inline const FName SubjectQualityDura = FName(TEXT("QUALITY-DURA"));

	// ---- 维修（REPAIR-*；三系数 + 衰减 + 加价，值 ⛔OPEN-0008） ----
	inline const FName RepairMaterialRatio = FName(TEXT("ITM-REPAIR-MATERIAL-RATIO"));
	inline const FName RepairTimeRatio = FName(TEXT("ITM-REPAIR-TIME-RATIO"));
	inline const FName RepairVigorRatio = FName(TEXT("ITM-REPAIR-VIGOR-RATIO"));
	inline const FName RepairDecayEvery = FName(TEXT("ITM-REPAIR-DECAY-EVERY"));
	inline const FName RepairDecayAmount = FName(TEXT("ITM-REPAIR-DECAY-AMOUNT"));
	inline const FName RepairSurchargeFrom = FName(TEXT("ITM-REPAIR-SURCHARGE-FROM"));
	inline const FName RepairSurchargeMult = FName(TEXT("ITM-REPAIR-SURCHARGE-MULT"));
	/** 维修公式百分比基值（REPAIR-BASE；Numer=100 走表，实现不裸写）。 */
	inline const FName RepairBase = FName(TEXT("ITM-REPAIR-BASE"));

	// ---- 保养（MAINT-*；Seconds=间隔秒，值 ⛔OPEN-0008） ----
	inline const FName MaintOil = FName(TEXT("ITM-MAINT-OIL"));
	inline const FName MaintSharpen = FName(TEXT("ITM-MAINT-SHARPEN"));
	inline const FName MaintWax = FName(TEXT("ITM-MAINT-WAX"));
	inline const FName MaintFumigate = FName(TEXT("ITM-MAINT-FUMIGATE"));

	// ---- 堆叠键 FLAG（STACK-KEY-*；⛔OPEN-0066 关闭只改这两行） ----
	inline const FName StackUseQuality = FName(TEXT("ITM-FLAG-STACK-USE-QUALITY"));
	inline const FName StackUseDura = FName(TEXT("ITM-FLAG-STACK-USE-DURA"));

	// ---- 换装（SWAP-*；Seconds=耗时，Flag=战斗内允许；值 ⛔OPEN-0008） ----
	inline const FName SwapMain = FName(TEXT("ITM-SWAP-MAIN"));
	inline const FName SwapOff = FName(TEXT("ITM-SWAP-OFF"));
	inline const FName SwapRanged = FName(TEXT("ITM-SWAP-RANGED"));
	inline const FName SwapHead = FName(TEXT("ITM-SWAP-HEAD"));
	inline const FName SwapHands = FName(TEXT("ITM-SWAP-HANDS"));
	inline const FName SwapFeet = FName(TEXT("ITM-SWAP-FEET"));
	inline const FName SwapWaist = FName(TEXT("ITM-SWAP-WAIST"));
	inline const FName SwapBody = FName(TEXT("ITM-SWAP-BODY"));
	inline const FName SwapNeck = FName(TEXT("ITM-SWAP-NECK"));
	inline const FName SwapCloak = FName(TEXT("ITM-SWAP-CLOAK"));
	inline const FName SwapRing = FName(TEXT("ITM-SWAP-RING"));
	inline const FName SwapAmulet = FName(TEXT("ITM-SWAP-AMULET"));

	// ---- 结构性校验失败原因行（SWAP-FAIL-*；只作原因 ID，不承载数值） ----
	inline const FName SwapFailOccupied = FName(TEXT("ITM-SWAP-FAIL-OCCUPIED"));
	inline const FName SwapFailShieldSlot = FName(TEXT("ITM-SWAP-FAIL-SHIELD-SLOT"));
	inline const FName SwapFailTwoHandedOff = FName(TEXT("ITM-SWAP-FAIL-TWOHANDED-OFF"));
	inline const FName SwapFailDualWield = FName(TEXT("ITM-SWAP-FAIL-DUALWIELD"));
	inline const FName SwapFailRingSame = FName(TEXT("ITM-SWAP-FAIL-RING-SAME"));
	inline const FName SwapFailAffinity = FName(TEXT("ITM-SWAP-FAIL-AFFINITY"));

	// ---- 穿戴前置不足后果（PREREQ-*；AC 降额/移速比率，值 ⛔OPEN-0008） ----
	inline const FName PrereqStr = FName(TEXT("ITM-PREREQ-STR"));

	// ---- 四组空列接缝的域标签（被请求即断言报号，GWT-ITEM-07） ----
	inline const FName SubjectCw = FName(TEXT("CW"));
	inline const FName SubjectWp = FName(TEXT("WP"));
	inline const FName SubjectToolWear = FName(TEXT("TOOL-WEAR"));
	inline const FName SubjectMitig = FName(TEXT("MITIG"));
	inline const FName CapProjStack = FName(TEXT("ITM-CAP-PROJ-STACK"));

	/** 失温环境需求档行（CW-*；OPEN-0229 结算 owner=B9，本模块只在被请求时断言报号）。 */
	inline const FName CwRequirement = FName(TEXT("ITM-CW-REQUIREMENT"));
	/** M4 奇物维修材料行（Subject=REPAIR-M4-MATERIAL，Band=奇物材料行 ID；值 ⛔OPEN-0008）。 */
	inline const FName SubjectRepairM4Material = FName(TEXT("REPAIR-M4-MATERIAL"));
}