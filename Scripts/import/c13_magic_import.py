# Anjiao · 内容导入批（第五十八批）· DT_MgcCfg 行值导入（编辑器内执行，经 mcp_call.py）。
# 值来源（逐行 SourceRef 标注）：
#   法术位数量表 1–12级×1–6环 ← 需/14-magic §4.4 [已定]（v1.5 设计定案初值，校准归 OPEN-0021；半施法者减半由代码派生）
#   环位恢复 2×N饥饿/5×N秒 ← 需/12-character §3.5.1 [已定]
#   专注 单次≥20%MaxHp、DC=max(10,伤/2) ← ADR-0030 D-1（OPEN-0241 ✅ 无窗口）
#   记忆法术位 等级+施法调整值+4 ← 需/14-magic §4.1 [已定]（OPEN-0243 ✅ 随时可换）
#   冷却 戏法全局2s/单法术20s/反应20s ← 需/14-magic §4.5 [已定]
#   料理增益12类 ← 需/22-food §4.3 [初值]（时长为实时分钟，按1游戏小时=120模拟秒换算；
#     D1/A4/A5/C1/C2 为条件免疫/速率修正/档位修正，非简单贡献项，只载时长、效果归消费接缝，报告项）
# 留空不填（⛔）：SPELL-FLAG-*（反应触发窗口 OPEN-0018 / 仪式冷却[待定]）。
# 枚举序数：Kind PERIOD=1/MULT=3/CAP=5；StackKind ADDITIVE=0/RATIO=1。
# 用法：python -X utf8 Scripts/mcp_call.py Scripts/import/c13_magic_import.py
import unreal
import json

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
path = "/Game/Data/DT_MgcCfg"

PERIOD, MULT, CAP = 1, 3, 5

def row(rid, kind, subject, numer=0, denum=1, lower=0, upper=0, seconds=0, flag=False,
        band="", refs=None, pool="", stackkind=0, stackvalue=0, srcref=""):
    return {"Id": rid, "Kind": kind, "Subject": subject, "Band": band, "Numer": numer, "Denum": denum,
            "Lower": lower, "Upper": upper, "Seconds": seconds, "Flag": flag, "RefRowIds": refs or [],
            "Pool": pool, "StackKind": stackkind, "StackValue": stackvalue, "RoundingMode": 0, "SourceRef": srcref}

rows = []

# ---- 法术位数量表（§4.4 [已定]；— = 0 未解锁）----
SLOT_TABLE = {
    1: [4, 0, 0, 0, 0, 0], 2: [5, 0, 0, 0, 0, 0], 3: [6, 2, 0, 0, 0, 0],
    4: [7, 3, 0, 0, 0, 0], 5: [8, 3, 2, 0, 0, 0], 6: [8, 4, 3, 0, 0, 0],
    7: [9, 4, 3, 2, 0, 0], 8: [9, 5, 4, 2, 0, 0], 9: [10, 5, 4, 3, 1, 0],
    10: [11, 6, 5, 3, 2, 0], 11: [11, 6, 5, 4, 2, 1], 12: [12, 6, 5, 4, 2, 1],
}
for level, rings in SLOT_TABLE.items():
    for ring, count in enumerate(rings, start=1):
        rows.append(row(f"MGC-CAP-SLOT-L{level}R{ring}", CAP, "SLOT-CAP", count, 1,
                        band=f"R{ring}", srcref=f"需/14-magic §4.4 法术位数量表 Lv{level} {ring}环={count} [已定]（校准归OPEN-0021）"))

rows += [
    # ---- 环位恢复（每环成本/时长）----
    row("MGC-RECOVERY-HUNGER-PER-RING", CAP, "SLOT-RECOVERY", 2, 1, band="HUNGER-PER-RING",
        srcref="需/12-character §3.5.1 每N环恢复消耗2×N饥饿 [已定]"),
    row("MGC-RECOVERY-SECONDS-PER-RING", PERIOD, "SLOT-RECOVERY", 0, 1, seconds=5, band="SECONDS-PER-RING",
        srcref="需/12-character §3.5.1 每N环恢复时间5×N秒 [已定]"),
    # ---- 专注（ADR-0030 D-1，OPEN-0241 ✅）----
    row("MGC-CONC-THRESHOLD", MULT, "CONCENTRATION", 200, 1000, band="THRESHOLD",
        srcref="ADR-0030 D-1 受击单次≥20%MaxHp触发专注豁免（OPEN-0241 ✅ 无窗口）"),
    row("MGC-CONC-DCFLOOR", CAP, "CONCENTRATION", 10, 1, band="DC-FLOOR",
        srcref="ADR-0030 D-1 专注DC=max(10,伤害/2)"),
    # ---- 记忆法术位 ----
    row("MGC-MEMORIZE-BONUS", CAP, "MEMORIZE", 4, 1, band="BONUS",
        srcref="需/14-magic §4.1 记忆法术位=等级+施法调整值+4（OPEN-0243 ✅ 随时可换）[已定]"),
    # ---- 冷却三档 ----
    row("MGC-CD-CANTRIP", PERIOD, "CD", 0, 1, seconds=2, band="CANTRIP",
        srcref="需/14-magic §4.5 戏法全局2秒冷却 [已定]"),
    row("MGC-CD-SPELL", PERIOD, "CD", 0, 1, seconds=20, band="SPELL",
        srcref="需/14-magic §4.5 单法术独立20秒冷却 [已定]"),
    row("MGC-CD-REACTION", PERIOD, "CD", 0, 1, seconds=20, band="REACTION",
        srcref="需/14-magic §4.5 反应类各自独立20秒冷却（无动作速度限制）[已定]"),
    # ---- 料理增益12类（§4.3 [初值]；时长实时分钟×120模拟秒；条件类效果归消费接缝）----
    row("MGC-BUFF-MEAL-A1", PERIOD, "BUFF", 0, 1, seconds=600, pool="HIT", stackkind=0, stackvalue=1,
        srcref="需/22-food §4.3 A1战意 攻击与伤害骰+1 10min [初值]（伤害骰+1归DAMAGE池接缝）"),
    row("MGC-BUFF-MEAL-A2", PERIOD, "BUFF", 0, 1, seconds=300, pool="ATTACK_INTERVAL", stackkind=1, stackvalue=900,
        srcref="需/22-food §4.3 A2疾速 攻击间隔−10% 5min [初值]"),
    row("MGC-BUFF-MEAL-A3", PERIOD, "BUFF", 0, 1, seconds=600, pool="AC_OTHER", stackkind=0, stackvalue=1,
        srcref="需/22-food §4.3 A3稳守 AC+1 10min [初值]"),
    row("MGC-BUFF-MEAL-D1", PERIOD, "BUFF", 0, 1, seconds=900,
        srcref="需/22-food §4.3 D1明目 昏暗检定劣势消除 15min [初值]（条件免疫归消费接缝）"),
    row("MGC-BUFF-MEAL-A4", PERIOD, "BUFF", 0, 1, seconds=1800,
        srcref="需/22-food §4.3 A4铁胃 免疫脏食/剧毒判定 30min [初值]（条件免疫归消费接缝）"),
    row("MGC-BUFF-MEAL-A5", PERIOD, "BUFF", 0, 1, seconds=900,
        srcref="需/22-food §4.3 A5耐冻 寒冷体力惩罚取消+理智扣减×1/2 15min [初值]（速率修正归消费接缝）"),
    row("MGC-BUFF-MEAL-E1", PERIOD, "BUFF", 0, 1, seconds=900, pool="VIGOR_REGEN", stackkind=1, stackvalue=1200,
        srcref="需/22-food §4.3 E1耐力 体力恢复+20% 15min [初值]"),
    row("MGC-BUFF-MEAL-E2", PERIOD, "BUFF", 0, 1, seconds=1800, pool="GATHER_YIELD", stackkind=1, stackvalue=1250,
        srcref="需/22-food §4.3 E2丰饶 采集产量+25%向下取整 30min [初值]"),
    row("MGC-BUFF-MEAL-E3", PERIOD, "BUFF", 0, 1, seconds=1800, pool="BUILD_TIME", stackkind=1, stackvalue=850,
        srcref="需/22-food §4.3 E3巧手 建造工时−15% 30min [初值]"),
    row("MGC-BUFF-MEAL-E4", PERIOD, "BUFF", 0, 1, seconds=1800, pool="CARRY_CAP", stackkind=1, stackvalue=1300,
        srcref="需/22-food §4.3 E4轻装 负重上限+30%（不突破×1.5绝对上限）30min [初值]"),
    row("MGC-BUFF-MEAL-C1", PERIOD, "BUFF", 0, 1, seconds=900,
        srcref="需/22-food §4.3 C1明台 黑暗理智扣除−1/2s→−1/6s 15min [初值]（速率修正归消费接缝）"),
    row("MGC-BUFF-MEAL-C2", PERIOD, "BUFF", 0, 1, seconds=-1,
        srcref="需/22-food §4.3 C2安眠 下次长休质量+1档 至下次长休 [初值]（档位修正归消费接缝，−1=常驻至长休）"),
]

if unreal.EditorAssetLibrary.does_asset_exist(path):
    dt = unreal.EditorAssetLibrary.load_asset(path)
else:
    factory = unreal.DataTableFactory()
    factory.set_editor_property("struct", unreal.AnjiaoMgcCfgRow.static_struct())
    dt = asset_tools.create_asset(asset_name="DT_MgcCfg", package_path="/Game/Data",
                                  asset_class=unreal.DataTable, factory=factory)

if dt is not None:
    json_rows = []
    for r in rows:
        entry = {"Name": r["Id"]}
        entry.update(r)
        json_rows.append(entry)
    unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(dt, json.dumps(json_rows, ensure_ascii=False))
    unreal.EditorAssetLibrary.save_asset(path)
    unreal.log(f"[C13] DT_MgcCfg filled {len(rows)} rows (30 slot-cap + recovery/conc/memorize/cd + 12 meal buffs).")
else:
    unreal.log_error("[C13] failed to create/load DT_MgcCfg.")
