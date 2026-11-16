// Anjiao · MOD-SAV 逐级迁移实现（C7；15 §2.4 逐字 / ADR-S-0013 D-2~D-5）。
// 红线（每级共守）：纯字段操作——不掷骰（API-CHT-DIE）、不结算（API-*-DAILY/API-CHT-DAMAGE）、
// 不写盘（API-SAV-002）、不发 EVT-*、不读内容表反推进度（GWT-SAV-09/I-3）。
// 默认值只来自各分册声明的零值/空集/哨兵（ADR-S-0013 D-5）。本文件零随机、零实时秒、零游戏数值。
#include "AnjiaoSaveMigration.h"

namespace AnjiaoSaveMigration
{
	namespace
	{
		/** 盖 header 版本键（唯一迁移键，D-2）。各面冗余副本由各级单独盖（不参与分派）。 */
		void StampHeader(FAnjiaoSaveSlot& Slot, int32 Version)
		{
			Slot.Header.SchemaVersion = Version;
		}

		/** 统一盖全部 18 处面级冗余副本（74 §3.1 逐分册明细；迁移完成后调到当前版本）。 */
		void StampAllSectionCopies(FAnjiaoSaveSlot& Slot, int32 V)
		{
			Slot.Clock.SchemaVersion = V;                 // #1（62）
			Slot.RngStreams.SchemaVersion = V;            // #5（65；#6 VITALS 无副本）
			Slot.ItemInstances.SchemaVersion = V;         // #8（66）
			Slot.Inventory.SchemaVersion = V;             // #9
			Slot.Equipped.SchemaVersion = V;              // #10
			Slot.Spoilage.SchemaVersion = V;              // #11
			Slot.ItemPresets.SchemaVersion = V;           // #12
			Slot.FacilityInstances.SchemaVersion = V;     // #13（67，一面四节点只一处）
			Slot.WorldState.SchemaVersion = V;            // #15（68）
			Slot.EcoPopulation.SchemaVersion = V;         // #15
			Slot.ClsProgression.SchemaVersion = V;        // #16（69）
			Slot.InpActionGate.SchemaVersion = V;         // #17
			Slot.SpellSlots.SchemaVersion = V;            // #18（70）
			Slot.BuffSlots.SchemaVersion = V;             // #18
			Slot.EconRelation.SchemaVersion = V;          // #19（71）
			Slot.DunInstance.SchemaVersion = V;           // #21（72）
			Slot.DunInsurance.SchemaVersion = V;          // #21
			Slot.UniqueMarks.SchemaVersion = V;           // #20
		}
	}

	// ---------------------------------------------------------------- v1→v2（B8：设施 + 料理）

	EAnjiaoMigrateOutcome Migrate_v1_to_v2(FAnjiaoSaveSlot& Slot)
	{
		// #13 SEC-FACILITY：四容器一律补空集；设施发号器补声明初值（与 SEC-ITEM.NextInstanceId 两台互不共用）。
		// 红线：不得从 DT_FacilityCfg/DT_FoodCfg 行数据反推任何设施/料理条目（凭空造基地）；不得补默认设施。
		Slot.FacilityInstances = FAnjiaoFacilityInstances();
		Slot.FacilityInstances.NextFacilityInstanceId = 1; // 声明初值（67 §2.1）
		Slot.FacilitySlots = FAnjiaoFacilitySlots();
		Slot.FacilityWear = FAnjiaoFacilityWear();
		Slot.FacilityStorage = FAnjiaoFacilityStorage();
		// #14 SEC-FOOD：出锅槽与单调计数补空集。
		Slot.CraftSlots = FAnjiaoCraftSlots();
		Slot.FoodMonotony = FAnjiaoFoodMonotony();
		// 盖章：header + #13 一处冗余副本（一面四节点只一处，随实例面，74 §3.1）。
		StampHeader(Slot, 2);
		Slot.FacilityInstances.SchemaVersion = 2;
		return EAnjiaoMigrateOutcome::OK;
	}

	// ---------------------------------------------------------------- v2→v3（B9：世界探索 + 生态）

	EAnjiaoMigrateOutcome Migrate_v2_to_v3(FAnjiaoSaveSlot& Slot)
	{
		// #15 SEC-WORLD：已探索区块空集 + 种群两 TMap 空集。无新发号器（尸体复用 SEC-ITEM.NextInstanceId，已在 v1）。
		// 红线：不得从 DT_EcoCfg 行数据反推种群/采集节点（凭空造生态）；不得补默认已探索区块。
		// 尸体腐化进度不在本级（SEC-SPOILAGE #11 自 v1 已在）。
		Slot.WorldState = FAnjiaoWorldState();
		Slot.EcoPopulation = FAnjiaoEcoPopulation();
		StampHeader(Slot, 3);
		Slot.WorldState.SchemaVersion = 3;
		Slot.EcoPopulation.SchemaVersion = 3;
		return EAnjiaoMigrateOutcome::OK;
	}

	// ---------------------------------------------------------------- v3→v4（B10：成长 + 门控）

	EAnjiaoMigrateOutcome Migrate_v3_to_v4(FAnjiaoSaveSlot& Slot)
	{
		// #16 SEC-CLS：Level=1、XpTotal=0（声明初值）；四 FName 空；两数组空集；FeatureUses 空 TMap。
		// 红线：不得从 DT_ClassCfg/DT_ActionCfg 反推职业/子职/风格/熟练/能力次数；不得补默认职业；
		//       不得预填能力键（上限派生，空 TMap = 一次没用过）；不得补 DistributablePoints（在 #3，本级不碰）；
		//       不得猜 Difficulty（v3 档已有该字段，本级不改其值）。
		Slot.ClsProgression = FAnjiaoClsProgression();
		Slot.ClsProgression.Level = 1;
		Slot.ClsProgression.XpTotal = 0;
		// #17 SEC-INP：ActiveActionRowId 空（⇒ 读档后态派生 IDLE）；三个 int64 补哨兵；CooldownEndByAction 空 TMap。
		Slot.InpActionGate = FAnjiaoInpActionGate();
		Slot.InpActionGate.ActiveActionRowId = NAME_None;
		Slot.InpActionGate.ExecEndSimSeconds = -1;
		Slot.InpActionGate.StandStillSinceSimSeconds = -1;
		Slot.InpActionGate.ReactionCooldownEndSimSeconds = -1;
		// 两战斗态锚点在 v8 才加（本级不存在该字段，保持结构默认 −1）。
		StampHeader(Slot, 4);
		Slot.ClsProgression.SchemaVersion = 4;
		Slot.InpActionGate.SchemaVersion = 4;
		return EAnjiaoMigrateOutcome::OK;
	}

	// ---------------------------------------------------------------- v4→v5（B11：法术 + 增益）

	EAnjiaoMigrateOutcome Migrate_v4_to_v5(FAnjiaoSaveSlot& Slot)
	{
		// #18 SEC-MGC：SpentSlots 空 TMap（= 零消耗 = 满法术位，剩余由上限−已用现算）；记忆空集；专注空（⇒ NONE）。
		// 增益：SourceSlots 空 TMap、SpellBuffs 空集。无新发号器。
		// 红线：不得从 DT_MgcCfg/DT_ClassCfg 反推法术位/记忆/增益；不得预填已用数；不得补默认法术（选取窗口 ⛔OPEN-0243）。
		// 冷却/恢复/增益到期项不在本级（SEC-EXPIRY #2 自 v1 已在）。
		Slot.SpellSlots = FAnjiaoSpellSlots();
		Slot.BuffSlots = FAnjiaoBuffSlots();
		StampHeader(Slot, 5);
		Slot.SpellSlots.SchemaVersion = 5;
		Slot.BuffSlots.SchemaVersion = 5;
		return EAnjiaoMigrateOutcome::OK;
	}

	// ---------------------------------------------------------------- v5→v6（B12：经济关系 + 金币）

	EAnjiaoMigrateOutcome Migrate_v5_to_v6(FAnjiaoSaveSlot& Slot)
	{
		// #19 SEC-ECON：逐阵营 RelationTier=2（中立 = 声明默认档）、ArrearsPeriods=0、BillDeadline=−1、
		// bAlertActive=false、InquiryDoneKeys/TaskKeys 空集、AllianceBlockDeadline=−1、QuotaUsed 空 TMap、QuotaWindowAnchor=−1。
		// 红线：不得从 DT_EconCfg 反推好感/账单/限购；不得补非 2 档；不得给 GoldBalance 补初始 20 金（创建链的事）。
		// 账单到期项不在本级（SEC-EXPIRY #2 自 v1 已在）。
		// 两阵营行 ID 落 DT_EconCfg.FACTION-*（需求层 11-world §1.5.1 已定名：北方灰穗联盟 / 南方炉岭商盟）。
		// 本批不读内容表，按声明补两条中立条目。[技术值] 行 ID 键名用已定名音译（结构非数值；
		// 具体键名与值 ⛔OPEN-0008 归内容导入批核对，改名即断链——记 C7 回执）。
		Slot.EconRelation = FAnjiaoEconRelation();
		for (FName FactionId : { FName(TEXT("FACTION-HUISUI")), FName(TEXT("FACTION-LULING")) })
		{
			FAnjiaoFactionRelation Rel;
			Rel.RelationTier = 2;
			Rel.ArrearsPeriods = 0;
			Rel.BillDeadlineSimSeconds = -1;
			Rel.bAlertActive = false;
			Rel.AllianceBlockDeadlineSimSeconds = -1;
			Rel.QuotaWindowAnchorSimSeconds = -1;
			Slot.EconRelation.Factions.Add(FactionId, Rel);
		}
		// #3 SEC-CHR-ATTR 加 GoldBalance：补 0（声明零值；初始 20 金由创建链 B15 注入，不在迁移里造）。
		Slot.CharacterAttributes.GoldBalance = 0.0;
		StampHeader(Slot, 6);
		Slot.EconRelation.SchemaVersion = 6;
		return EAnjiaoMigrateOutcome::OK;
	}

	// ---------------------------------------------------------------- v6→v7（B13：地牢 + 唯一性）

	EAnjiaoMigrateOutcome Migrate_v6_to_v7(FAnjiaoSaveSlot& Slot)
	{
		// #21 SEC-DUN：bActive=false、InstanceSeed=0（哨兵）、CurrentLayer=0、RoomAssembly/ExhaustedNodes/ExitPoints 空集、
		// ExpeditionStart=−1；保险 DeathSurchargeDeadline=−1、InsuredEquipment 空集、InsuredCount=0。
		// #20 SEC-UNIQUE：AcquiredUniqueRowIds/DungeonFirstClearKeys 空集、WhaleEventCount=0。
		// 红线：不得从 DT_DunCfg/TYP-CREATURE-ROW.Drops 反推实例/保险/唯一性条目；不得给 bActive 补 true；
		//       不得预填唯一装备。SEC-ECON #19 冻结保留不动（本级不改其值）。金币/战利品本体/HP 不在本级。
		Slot.DunInstance = FAnjiaoDunInstance();
		Slot.DunInsurance = FAnjiaoDunInsurance();
		Slot.UniqueMarks = FAnjiaoUniqueMarks();
		StampHeader(Slot, 7);
		Slot.DunInstance.SchemaVersion = 7;
		Slot.DunInsurance.SchemaVersion = 7;
		Slot.UniqueMarks.SchemaVersion = 7;
		return EAnjiaoMigrateOutcome::OK;
	}

	// ---------------------------------------------------------------- v7→v8（B14：战斗态两锚点）

	EAnjiaoMigrateOutcome Migrate_v7_to_v8(FAnjiaoSaveSlot& Slot)
	{
		// #17 SEC-INP 加两战斗态锚点：各补 −1 哨兵（无锚点 ⇒ 读档后态派生 OUT_OF_COMBAT）。
		// 红线：不得从 DT_ActionCfg.COMBAT-* 反推锚点时刻（凭空造一次战斗）；不得补非 −1 值；
		//       不得在本级写 CooldownEndByAction（冷却段归后续批次）；RUN-SETTINGS 不在本级（独立文件不进迁移链）。
		Slot.InpActionGate.LastCombatAnchorSimSeconds = -1;
		Slot.InpActionGate.CombatEntryAnchorSimSeconds = -1;
		StampHeader(Slot, 8);
		Slot.InpActionGate.SchemaVersion = 8;
		return EAnjiaoMigrateOutcome::OK;
	}

	// ---------------------------------------------------------------- v8→v9（B15：生命骰已用数）

	EAnjiaoMigrateOutcome Migrate_v8_to_v9(FAnjiaoSaveSlot& Slot)
	{
		// #3 SEC-CHR-ATTR 加 HitDiceSpent：补 0（声明零值 = 一颗没用过）。
		// 红线：不得按等级反推已用颗数（凭空消耗玩家 HD）；不得补非 0 值；HD 总数不入档（派生 = Level）；
		//       金币不在本级（GoldBalance 自 v6 已在）。#3 无版本副本（62 唯一副本在 RUN-GAME-CLOCK，74 §3.1）⇒ 只盖 header。
		Slot.CharacterAttributes.HitDiceSpent = 0;
		StampHeader(Slot, 9);
		return EAnjiaoMigrateOutcome::OK;
	}

	// ---------------------------------------------------------------- v9→v10（C11：简单模式死亡递增计数）

	EAnjiaoMigrateOutcome Migrate_v9_to_v10(FAnjiaoSaveSlot& Slot)
	{
		// #21 SEC-DUN 保险加 SimpleDeathCount：补 0（声明零值 = 一次没死过；ADR-S-0020 D-3 已决「递增计数事实落
		// RUN-DUN-INSURANCE 侧」，72 §2.2 原漏列，C11 按已决 ADR 补齐）。
		// 红线：不得按金币/物品反推死亡次数（凭空造死亡）；不得补非 0 值；惩罚千分比是派生量不入档
		//       （基础 20%/步长 10% 经 AnjiaoDunRules::DeathPenaltyPermilleOf 现算）。#21 保险有版本副本，盖章。
		Slot.DunInsurance.SimpleDeathCount = 0;
		StampHeader(Slot, 10);
		Slot.DunInsurance.SchemaVersion = 10;
		return EAnjiaoMigrateOutcome::OK;
	}

	// ---------------------------------------------------------------- 逐级入口

	EAnjiaoMigrateOutcome MigrateToCurrent(FAnjiaoSaveSlot& InOutSlot, int32 FromVersion)
	{
		if (FromVersion > CurrentSchemaVersion)
		{
			return EAnjiaoMigrateOutcome::VERSION_TOO_NEW; // 只进不退（ADR-S-0013 D-2）
		}
		if (FromVersion == CurrentSchemaVersion)
		{
			return EAnjiaoMigrateOutcome::OK; // 已是当前版，无需迁移
		}
		if (FromVersion < 1)
		{
			return EAnjiaoMigrateOutcome::FAILED; // 起始值 1（ADR-S-0006 D-3），低于 1 视为坏档
		}

		// 逐级顺序执行（每级纯函数；任一级失败即返回，不写回原槽——调用方在副本上做）。
		for (int32 V = FromVersion; V < CurrentSchemaVersion; ++V)
		{
			EAnjiaoMigrateOutcome Outcome = EAnjiaoMigrateOutcome::FAILED;
			switch (V)
			{
			case 1: Outcome = Migrate_v1_to_v2(InOutSlot); break;
			case 2: Outcome = Migrate_v2_to_v3(InOutSlot); break;
			case 3: Outcome = Migrate_v3_to_v4(InOutSlot); break;
			case 4: Outcome = Migrate_v4_to_v5(InOutSlot); break;
			case 5: Outcome = Migrate_v5_to_v6(InOutSlot); break;
			case 6: Outcome = Migrate_v6_to_v7(InOutSlot); break;
			case 7: Outcome = Migrate_v7_to_v8(InOutSlot); break;
			case 8: Outcome = Migrate_v8_to_v9(InOutSlot); break;
			case 9: Outcome = Migrate_v9_to_v10(InOutSlot); break;
			default:
				// 某级函数缺失 ⇒ FAILED（调用方断言报「从 vN 到 vN+1 缺迁移」，GWT-SAV-03）。
				return EAnjiaoMigrateOutcome::FAILED;
			}
			if (Outcome != EAnjiaoMigrateOutcome::OK)
			{
				return Outcome;
			}
		}
		// 迁移完成后统一盖全部 18 处冗余副本到当前版本（D-2：副本是 header 的冗余校验副本）。
		// 各级只盖新增面副本；既有面（#1~#12）的旧副本在此统一到 header，保证读档 L5 校验通过。
		StampAllSectionCopies(InOutSlot, CurrentSchemaVersion);
		return EAnjiaoMigrateOutcome::OK;
	}
}