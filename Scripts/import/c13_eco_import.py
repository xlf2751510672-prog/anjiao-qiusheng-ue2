# Anjiao · 内容导入批（第五十八批）· DT_EcoCfg 增量行值导入（编辑器内执行，经 mcp_call.py）。
# 增量手法：读既有行（C10 已导入 THERMAL 25 行）→ 合并新行（同 ID 覆盖）→ 整表写回。
# 值来源（逐行 SourceRef 标注，需求库 20-SYSTEM/23-ecology）：
#   尸体存在时长 大4/中3/小2日 ← §1.5 [初值]（微型/超大型未给⇒就近小2/大4 [技术值]）
#   腐化四阶段 新鲜→待腐(第2天)→腐坏(第3天)→白骨 ← §1.5 [初值]（剩余比例千分比区间 [技术值] 按日程推导）
#   枯竭 3日内击杀>上限80%→补刷×2持5日 ← §1.7 [初值]
#   采集 体力1点/耗时1–3秒/连根标记 ← §1.8 获取路径表 [已定]（时长取上界3s [技术值]）
#   季节产出 浆果菌×1.2/×0.3、肉量×1.1/×0.7 ← §1.8 两季落地表 [初值]
# 留空不填（⛔）：TRAIL-*（INT-SC-TRAILEFFECT 数值口径待定）、SPAWN-CAP/PERIOD 逐物种行（补刷周期归生物业务表联动批）。
# 枚举序数：Kind BAND_EDGE=0/PERIOD=1/MULT=3/CAP=5。
# 用法：python -X utf8 Scripts/mcp_call.py Scripts/import/c13_eco_import.py
import unreal
import json

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
path = "/Game/Data/DT_EcoCfg"

BAND, PERIOD, MULT, CAP = 0, 1, 3, 5
DAY = 2880  # 1 游戏日模拟秒

def row(rid, kind, subject, numer=0, denum=1, lower=0, upper=0, seconds=0, flag=False,
        band="", refs=None, srcref=""):
    return {"Id": rid, "Kind": kind, "Subject": subject, "Band": band, "Numer": numer, "Denum": denum,
            "Lower": lower, "Upper": upper, "Seconds": seconds, "Flag": flag, "RefRowIds": refs or [],
            "RoundingMode": 0, "SourceRef": srcref}

new_rows = [
    # ---- 尸体存在时长（五体型；§1.5 [初值]）----
    row("ECO-SPAN-CORPSE-TINY", PERIOD, "CORPSE-SPAN", 0, 1, seconds=2 * DAY, band="TINY",
        srcref="需/23-ecology §1.5 小型2日（微型未给就近小 [初值][技术值]）"),
    row("ECO-SPAN-CORPSE-SMALL", PERIOD, "CORPSE-SPAN", 0, 1, seconds=2 * DAY, band="SMALL",
        srcref="需/23-ecology §1.5 小型尸体2日 [初值]"),
    row("ECO-SPAN-CORPSE-MEDIUM", PERIOD, "CORPSE-SPAN", 0, 1, seconds=3 * DAY, band="MEDIUM",
        srcref="需/23-ecology §1.5 中型尸体3日 [初值]"),
    row("ECO-SPAN-CORPSE-LARGE", PERIOD, "CORPSE-SPAN", 0, 1, seconds=4 * DAY, band="LARGE",
        srcref="需/23-ecology §1.5 大型及以上4日 [初值]"),
    row("ECO-SPAN-CORPSE-HUGE", PERIOD, "CORPSE-SPAN", 0, 1, seconds=4 * DAY, band="HUGE",
        srcref="需/23-ecology §1.5 大型及以上4日（超大型同档 [初值]）"),
    # ---- 腐化四阶段（剩余比例千分比区间；按 §1.5 日程推导 [技术值]）----
    row("ECO-STAGE-FRESH", BAND, "CORPSE-STAGE", 0, 1, lower=667, upper=1000, band="FRESH",
        srcref="需/23-ecology §1.5 新鲜（第1天，剩余>2/3 [初值][技术值]）"),
    row("ECO-STAGE-PENDING", BAND, "CORPSE-STAGE", 0, 1, lower=334, upper=666, band="PENDING_ROT",
        srcref="需/23-ecology §1.5 待腐（第2天 [初值][技术值]）"),
    row("ECO-STAGE-ROTTEN", BAND, "CORPSE-STAGE", 0, 1, lower=1, upper=333, band="ROTTEN",
        srcref="需/23-ecology §1.5 腐坏（第3天，肉类转污物 [初值][技术值]）"),
    row("ECO-STAGE-BONES", BAND, "CORPSE-STAGE", 0, 1, lower=-1000, upper=0, band="BONES",
        srcref="需/23-ecology §1.5 白骨（末期 [初值][技术值]）"),
    # ---- 枯竭参数（全局；§1.7 [初值]）----
    row("ECO-SPAWN-THRESHOLD-GLOBAL", MULT, "SPAWN", 800, 1000, band="THRESHOLD",
        srcref="需/23-ecology §1.7 3日内击杀>上限80%进入枯竭 [初值]"),
    row("ECO-SPAWN-WINDOW-GLOBAL", PERIOD, "SPAWN", 0, 1, seconds=3 * DAY, band="WINDOW",
        srcref="需/23-ecology §1.7 枯竭判定窗口3游戏日 [初值]"),
    row("ECO-SPAWN-DURATION-GLOBAL", PERIOD, "SPAWN", 0, 1, seconds=5 * DAY, band="DURATION",
        srcref="需/23-ecology §1.7 枯竭持续5日 [初值]"),
    row("ECO-SPAWN-MULT-GLOBAL", MULT, "SPAWN", 2, 1, band="MULT",
        srcref="需/23-ecology §1.7 枯竭期补刷周期×2 [初值]"),
    # ---- 采集参数（§1.8 获取路径表 [已定]）----
    row("ECO-GATHER-VIGOR", CAP, "GATHER", 1, 1, band="VIGOR",
        srcref="需/23-ecology §1.8 采集消耗体力1点 [已定]"),
    row("ECO-GATHER-SECONDS", PERIOD, "GATHER", 0, 1, seconds=3, band="SECONDS",
        srcref="需/23-ecology §1.8 采集耗时1–3秒取上界 [已定][技术值]"),
    row("ECO-GATHER-UPROOT", CAP, "GATHER", 0, 1, flag=True, band="UPROOT",
        srcref="需/23-ecology §1.8 连根拔起获种子资源消失（标记行）[已定]"),
    # ---- 季节产出（§1.8 两季落地表 [初值]）----
    row("ECO-SEASON-YIELD-BERRY-GROWING", MULT, "SEASON-YIELD", 1200, 1000, band="GROWING",
        srcref="需/23-ecology §1.8 生长季浆果菌产量×1.2 [初值]"),
    row("ECO-SEASON-YIELD-BERRY-BARREN", MULT, "SEASON-YIELD", 300, 1000, band="BARREN",
        srcref="需/23-ecology §1.8 枯季浆果菌产量×0.3 [初值]"),
    row("ECO-SEASON-YIELD-MEAT-GROWING", MULT, "SEASON-YIELD", 1100, 1000, band="GROWING",
        srcref="需/23-ecology §1.8 生长季草食动物肉量×1.1 [初值]"),
    row("ECO-SEASON-YIELD-MEAT-BARREN", MULT, "SEASON-YIELD", 700, 1000, band="BARREN",
        srcref="需/23-ecology §1.8 枯季草食动物肉量×0.7 [初值]"),
]

if not unreal.EditorAssetLibrary.does_asset_exist(path):
    factory = unreal.DataTableFactory()
    factory.set_editor_property("struct", unreal.AnjiaoEcoCfgRow.static_struct())
    dt = asset_tools.create_asset(asset_name="DT_EcoCfg", package_path="/Game/Data",
                                  asset_class=unreal.DataTable, factory=factory)
else:
    dt = unreal.EditorAssetLibrary.load_asset(path)

if dt is not None:
    # 读既有行（保留 C10 THERMAL 25 行），合并新行（同 ID 覆盖）。
    existing_json = unreal.DataTableFunctionLibrary.export_data_table_to_json_string(dt)
    existing = json.loads(existing_json) if existing_json else []
    merged = {r["Name"]: r for r in existing if isinstance(r, dict) and "Name" in r}
    for r in new_rows:
        entry = {"Name": r["Id"]}
        entry.update(r)
        merged[r["Id"]] = entry
    unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(dt, json.dumps(list(merged.values()), ensure_ascii=False))
    unreal.EditorAssetLibrary.save_asset(path)
    unreal.log(f"[C13] DT_EcoCfg merged: {len(existing)} existing + {len(new_rows)} new = {len(merged)} rows (THERMAL preserved).")
else:
    unreal.log_error("[C13] failed to create/load DT_EcoCfg.")
