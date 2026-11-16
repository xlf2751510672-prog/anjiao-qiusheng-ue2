# Anjiao · 内容导入批（第五十八批）· DT_FoodCfg 行值导入（编辑器内执行，经 mcp_call.py）。
# 值来源（逐行 SourceRef 标注，需求库 20-SYSTEM/22-food）：
#   腐坏三层 剩余>30%新鲜/10–30%临期(恢复70%理智−2)/<10%腐败(恢复0理智−5) ← §2.4 [已定]
#   剧毒延迟2日/冷冻跳临期/罐装40日×0.9 ← §2.4 [已定]
#   单调递减 1.00/0.85/0.70/0.55/0.50下限，滑动48小时 ← §1.4 [已定]
#   焦糊 恢复×0.6/理智−2 ← §5.4 [已定]
#   单道封顶40/小口≤15/大餐≥25 ← §1.2/§3.2 [已定]
#   撑胀 30秒内≥3次→移速−15%体力恢复−20%持续60秒 ← §3.5 [已定]（MOVE 行单值承载，体力−20%归消费接缝，报告项）
#   预处理七项时长 ← §2.6 [已定]（对象/产物行引用归业务表联动批）
#   风味六标签 ← §2.5（文案与去腥需求，无系统数值）
#   生食风险六档 0/10/20/35/60/100% + 剧毒1d4 ← §3.3 [已定]
#   进食时长 1.0/1.5/2.5秒；打断损失50%理智−2 ← §3.2 [已定]
#   代谢 40+CON×2/昼25夜15(625‰)/长休×0.5/封顶80 ← §3.1 [已定]
#   饥饿档效果 体力恢复倍率+环位闸门 ← §3.4 + 需/12-character §3.5.1（理智贡献值未给逐档数值⇒0留接缝，报告项）
# 枚举序数：Kind BAND_EDGE=0/PERIOD=1/MULT=3/FLAG=4/CAP=5；PreprocessKind RINSE=0…DETANNIN=6。
# 用法：python -X utf8 Scripts/mcp_call.py Scripts/import/c13_food_import.py
import unreal
import json

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
path = "/Game/Data/DT_FoodCfg"

BAND, PERIOD, MULT, FLAG, CAP = 0, 1, 3, 4, 5

def row(rid, kind, subject, numer=0, denum=1, lower=0, upper=0, seconds=0, flag=False,
        band="", refs=None, preproc=0, srcref=""):
    return {"Id": rid, "Kind": kind, "Subject": subject, "Band": band, "PreprocessKind": preproc,
            "Numer": numer, "Denum": denum, "Lower": lower, "Upper": upper, "Seconds": seconds,
            "Flag": flag, "RefRowIds": refs or [], "RoundingMode": 0, "SourceRef": srcref}

rows = [
    # ---- 腐坏三层（剩余比例千分比区间；Numer=恢复修正千分比，Lower=理智修正）----
    row("FOOD-BAND-SPOIL-FRESH", BAND, "SPOIL-BAND", 1000, 1000, lower=301, upper=1000, band="FRESH",
        srcref="需/22-food §2.4 新鲜 剩余>30% 恢复100% [已定]"),
    row("FOOD-BAND-SPOIL-NEAR", BAND, "SPOIL-BAND", 700, 1000, lower=100, upper=300, band="NEAR_EXPIRY",
        srcref="需/22-food §2.4 临期 剩余10–30% 恢复70%理智−2 buff失效 [已定]"),
    row("FOOD-BAND-SPOIL-ROTTEN", BAND, "SPOIL-BAND", 0, 1000, lower=0, upper=99, band="ROTTEN",
        srcref="需/22-food §2.4 腐败 剩余<10% 恢复0理智−5 不可入膳 [已定]"),
    # ---- 腐坏例外 ----
    row("FOOD-SPOIL-TOXIC-DELAY", PERIOD, "SPOIL-EXCEPT", 0, 1, seconds=2 * 2880, band="TOXIC-DELAY",
        srcref="需/22-food §2.4 剧毒=腐败后再过2日 [已定]"),
    row("FOOD-SPOIL-FROZEN", FLAG, "SPOIL-EXCEPT", 0, 1, flag=True, band="FROZEN",
        srcref="需/22-food §2.4 冷冻跳过临期（解冻后12游戏时内食用归消费接缝）[已定]"),
    row("FOOD-SPOIL-CANNED", CAP, "SPOIL-EXCEPT", 40, 1, band="CANNED",
        srcref="需/22-food §2.4 罐装保质期40日（工艺×0.9味损归业务表工艺列）[已定]"),
    # ---- 单调递减（次数区间→系数千分比；窗口48小时）----
    row("FOOD-MONOTONY-WINDOW", PERIOD, "MONOTONY", 0, 1, seconds=48 * 120, band="WINDOW",
        srcref="需/22-food §1.4 滑动48小时窗口 [已定]"),
    row("FOOD-MONOTONY-EXEMPT", FLAG, "MONOTONY", 0, 1, flag=True, band="EXEMPT",
        srcref="需/22-food §1.4 不计入项：纯调味/饮用水/生食浆果野果（RefRowIds归业务表联动）[已定]"),
    row("FOOD-BAND-MONOTONY-N1", BAND, "MONOTONY", 1000, 1000, lower=1, upper=1, band="N1",
        srcref="需/22-food §1.4 第1次×1.00 [已定]"),
    row("FOOD-BAND-MONOTONY-N2", BAND, "MONOTONY", 850, 1000, lower=2, upper=2, band="N2",
        srcref="需/22-food §1.4 第2次×0.85 [已定]"),
    row("FOOD-BAND-MONOTONY-N3", BAND, "MONOTONY", 700, 1000, lower=3, upper=3, band="N3",
        srcref="需/22-food §1.4 第3次×0.70 [已定]"),
    row("FOOD-BAND-MONOTONY-N4", BAND, "MONOTONY", 550, 1000, lower=4, upper=4, band="N4",
        srcref="需/22-food §1.4 第4次×0.55 [已定]"),
    row("FOOD-BAND-MONOTONY-N5", BAND, "MONOTONY", 500, 1000, lower=5, upper=100000, band="N5",
        srcref="需/22-food §1.4 第5次及以后×0.50下限 [已定]"),
    # ---- 焦糊 ----
    row("FOOD-BURNT-HUNGER", MULT, "BURNT", 600, 1000, band="HUNGER",
        srcref="需/22-food §5.4 焦糊恢复×0.6 [已定]"),
    row("FOOD-BURNT-SANITY", CAP, "BURNT", -2, 1, band="SANITY",
        srcref="需/22-food §5.4 焦糊理智−2、不再提供buff [已定]"),
    # ---- 单道封顶与进食档阈值 ----
    row("FOOD-MEAL-CAP-SINGLE", CAP, "MEAL-CAP", 40, 1, band="SINGLE",
        srcref="需/22-food §1.2 单道料理恢复硬上限40 [已定]"),
    row("FOOD-MEAL-CAP-SMALL", CAP, "MEAL-CAP", 15, 1, band="SMALL",
        srcref="需/22-food §3.2 小口阈值≤15点 [已定]"),
    row("FOOD-MEAL-CAP-FEAST", CAP, "MEAL-CAP", 25, 1, band="FEAST",
        srcref="需/22-food §3.2 大餐阈值≥25点 [已定]"),
    # ---- 撑胀 ----
    row("FOOD-SATIETY-COUNT", CAP, "SATIETY", 3, 1, band="COUNT",
        srcref="需/22-food §3.5 30秒内连续进食≥3次成立撑胀 [已定]"),
    row("FOOD-SATIETY-WINDOW", PERIOD, "SATIETY", 0, 1, seconds=30, band="WINDOW",
        srcref="需/22-food §3.5 撑胀判定窗口30秒 [已定]"),
    row("FOOD-SATIETY-MOVE", MULT, "SATIETY", 850, 1000, band="MOVE",
        srcref="需/22-food §3.5 撑胀移速−15%（体力恢复−20%归消费接缝，报告项）[已定]"),
    # ---- 预处理七项（时长；对象/产物行引用归业务表联动批）----
    row("FOOD-PREPROC-RINSE", PERIOD, "PREPROC", 0, 1, seconds=10, preproc=0,
        srcref="需/22-food §2.6 漂洗10s（幽光菇/鸡嗉囊谷物/藻团）[已定]"),
    row("FOOD-PREPROC-PEEL", PERIOD, "PREPROC", 0, 1, seconds=10, preproc=1,
        srcref="需/22-food §2.6 去泥削根10s（蕨根/芦苇根茎/睡莲根/冻根茎/藕）[已定]"),
    row("FOOD-PREPROC-FLUSH", PERIOD, "PREPROC", 0, 1, seconds=15, preproc=2,
        srcref="需/22-food §2.6 翻洗15s（鸡胗/牛胃/獾皮袋）[已定]"),
    row("FOOD-PREPROC-DESCALE", PERIOD, "PREPROC", 0, 1, seconds=12, preproc=3,
        srcref="需/22-food §2.6 去鳞12s（生鲟肉/生鲤厚片）[已定]"),
    row("FOOD-PREPROC-TENDERIZE", PERIOD, "PREPROC", 0, 1, seconds=8, preproc=4,
        srcref="需/22-food §2.6 拍松8s（生鱿鱼肉/触腕/生蛇肉）[已定]"),
    row("FOOD-PREPROC-BLEED", PERIOD, "PREPROC", 0, 1, seconds=15, preproc=5,
        srcref="需/22-food §2.6 放血15s（全部内脏/血类）[已定]"),
    row("FOOD-PREPROC-DETANNIN", PERIOD, "PREPROC", 0, 1, seconds=30, preproc=6,
        srcref="需/22-food §2.6 去单宁30s（橡实/榉实/石蕊地衣）[已定]"),
    # ---- 风味六标签（文案与去腥需求，无系统数值）----
    row("FOOD-FLAVOR-GAMY", FLAG, "FLAVOR", 0, 1, band="GAMY", srcref="需/22-food §2.5 膻（需杜松浆果/香辛料去除）"),
    row("FOOD-FLAVOR-FISHY", FLAG, "FLAVOR", 0, 1, band="FISHY", srcref="需/22-food §2.5 腥（未去腥恢复−20%归业务表联动）"),
    row("FOOD-FLAVOR-REPROCESS", FLAG, "FLAVOR", 0, 1, band="REPROCESS", srcref="需/22-food §2.5 重加工（必须工艺2/3否则剧毒）"),
    row("FOOD-FLAVOR-EARTHY", FLAG, "FLAVOR", 0, 1, band="EARTHY", srcref="需/22-food §2.5 土苦（需焯水/泡煮）"),
    row("FOOD-FLAVOR-HALLUCINOGENIC", FLAG, "FLAVOR", 0, 1, band="HALLUCINOGENIC", srcref="需/22-food §2.5 致幻（辨识失败理智±3）"),
    row("FOOD-FLAVOR-GUILTY", FLAG, "FLAVOR", 0, 1, band="GUILTY", srcref="需/22-food §2.5 罪恶（恢复高理智+2）"),
    # ---- 生食风险六档（概率千分比；POISON 行 Lower/Upper=毒素骰 1d4）----
    row("FOOD-RISK-SAFE", CAP, "RISK", 0, 1000, band="SAFE", srcref="需/22-food §3.3 安全档0% [已定]"),
    row("FOOD-RISK-LOW", CAP, "RISK", 100, 1000, band="LOW", srcref="需/22-food §3.3 低风险10%（理智−2/1h）[已定]"),
    row("FOOD-RISK-MEDIUM", CAP, "RISK", 200, 1000, band="MEDIUM", srcref="需/22-food §3.3 中风险20%（理智−3/日）[已定]"),
    row("FOOD-RISK-HIGH", CAP, "RISK", 350, 1000, band="HIGH", srcref="需/22-food §3.3 高风险35%（理智−3/日+体力恢复−25%/2h）[已定]"),
    row("FOOD-RISK-EXTREME", CAP, "RISK", 600, 1000, band="EXTREME", srcref="需/22-food §3.3 极高风险60%（理智−5+1d4毒素）[已定]"),
    row("FOOD-RISK-RAW", CAP, "RISK", 1000, 1000, band="RAW", srcref="需/22-food §3.3 禁止生食100%剧毒态 [已定]"),
    row("FOOD-RISK-POISON", CAP, "RISK", 0, 1, lower=1, upper=4, band="POISON", srcref="需/22-food §3.3 剧毒1d4毒素伤害 [已定]"),
    # ---- 进食三档时长 + 打断 ----
    # [技术值] INGEST 行 Seconds 列按千分之一秒承载（需求层 1.0/1.5/2.5s 含小数；ActionSeconds 读数同口径，消费方换算）。
    row("FOOD-INGEST-SMALL", PERIOD, "INGEST", 0, 1, seconds=1000, band="SMALL", srcref="需/22-food §3.2 小口1.0s=1000ms [已定]（Seconds列毫秒口径 [技术值]）"),
    row("FOOD-INGEST-NORMAL", PERIOD, "INGEST", 0, 1, seconds=1500, band="NORMAL", srcref="需/22-food §3.2 普通1.5s=1500ms [已定]（Seconds列毫秒口径 [技术值]）"),
    row("FOOD-INGEST-FEAST", PERIOD, "INGEST", 0, 1, seconds=2500, band="FEAST", srcref="需/22-food §3.2 大餐2.5s=2500ms [已定]（Seconds列毫秒口径 [技术值]）"),
    row("FOOD-INGEST-INTERRUPT", CAP, "INGEST-INTERRUPT", 50, 1, lower=2,
        srcref="需/22-food §3.2 打断食物损失50%（至少保留1点）理智−2 [已定]"),
    # ---- 饥饿档效果（Numer=体力恢复千分比，Lower=理智贡献[逐档数值未给⇒0留接缝]，Flag=环位闸门）----
    row("FOOD-HUNGER-EFFECT-SATED", CAP, "HUNGER-EFFECT", 2000, 1000, lower=0, flag=False, band="HUNGER_SATED",
        srcref="需/22-food §3.4 + 需/12-character §3.5.1 饥饿>90体力恢复翻倍 [已定]"),
    row("FOOD-HUNGER-EFFECT-STABLE", CAP, "HUNGER-EFFECT", 1000, 1000, lower=0, flag=False, band="HUNGER_STABLE",
        srcref="需/12-character §3.5.1 饥饿50–90正常恢复、环位恢复解锁 [已定]"),
    row("FOOD-HUNGER-EFFECT-LOW", CAP, "HUNGER-EFFECT", 1000, 1000, lower=0, flag=True, band="HUNGER_LOW",
        srcref="需/12-character §3.5.1 饥饿<50停环位恢复 [已定]"),
    row("FOOD-HUNGER-EFFECT-VERYLOW", CAP, "HUNGER-EFFECT", 500, 1000, lower=0, flag=True, band="HUNGER_VERY_LOW",
        srcref="需/12-character §3.5.1 饥饿<30体力恢复减半+停环位 [已定]"),
    row("FOOD-HUNGER-EFFECT-CRITICAL", CAP, "HUNGER-EFFECT", 500, 1000, lower=0, flag=True, band="HUNGER_CRITICAL",
        srcref="需/12-character §3.5.1 饥饿<15理智随时间降低（贡献值未给逐档数值⇒0留接缝）[已定]"),
    row("FOOD-HUNGER-EFFECT-EMPTY", CAP, "HUNGER-EFFECT", 500, 1000, lower=0, flag=True, band="HUNGER_EMPTY",
        srcref="需/12-character §3.5.1 饥饿=0每2秒扣2HP（归MOD-CHR）+停环位 [已定]"),
    # ---- 代谢四参数 ----
    row("FOOD-METAB-BASE", CAP, "METAB", 40, 1, band="BASE", srcref="需/22-food §3.1 每日代谢=40+体质调整值×2 [已定]"),
    row("FOOD-METAB-DAY-SHARE", MULT, "METAB", 625, 1000, band="DAY-SHARE", srcref="需/22-food §3.1 昼25/夜15（昼占比625‰）[已定]"),
    row("FOOD-METAB-LONGREST", MULT, "METAB", 500, 1000, band="LONGREST", srcref="需/22-food §3.1 长休期间消耗×0.5 [已定]"),
    row("FOOD-METAB-CAP", CAP, "METAB", 80, 1, band="CAP", srcref="需/22-food §3.1 单日总消耗封顶80 [已定]"),
]

if unreal.EditorAssetLibrary.does_asset_exist(path):
    dt = unreal.EditorAssetLibrary.load_asset(path)
else:
    factory = unreal.DataTableFactory()
    factory.set_editor_property("struct", unreal.AnjiaoFoodCfgRow.static_struct())
    dt = asset_tools.create_asset(asset_name="DT_FoodCfg", package_path="/Game/Data",
                                  asset_class=unreal.DataTable, factory=factory)

if dt is not None:
    json_rows = []
    for r in rows:
        entry = {"Name": r["Id"]}
        entry.update(r)
        json_rows.append(entry)
    unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(dt, json.dumps(json_rows, ensure_ascii=False))
    unreal.EditorAssetLibrary.save_asset(path)
    unreal.log(f"[C13] DT_FoodCfg filled {len(rows)} rows (spoil/monotony/burnt/meal/satiety/preproc/flavor/risk/ingest/hunger-effect/metab).")
else:
    unreal.log_error("[C13] failed to create/load DT_FoodCfg.")
