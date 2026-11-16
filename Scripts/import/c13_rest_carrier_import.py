# Anjiao · 内容导入批（第五十八批）· DT_PressureCfg 长休载体档行增量导入（编辑器内执行，经 mcp_call.py）。
# 增量手法：读既有行（c13_pressure_import 39 行）→ 合并载体档行 → 整表写回。
# 值来源：床档 地铺50/简易床65/木床+床垫75 ← 需/13-combat §2.3.8 长休载体 [已定]（帐篷65/睡袋50[初值]）。
# 行 ID 约定 = PRS-MULT-REST-LONG-HP-<设施行ID>（阶段0代码按此查档，无档行回落基础行50%）。
# 报告项：帐篷/睡袋在需求层只有规则声明、无 TAB-FACILITIES 设施行 ⇒ 载体档行暂缺，
#   设施行补建归需求层数据批（不代行补表）；当前床三行可走通分档机制。
# 枚举序数：Pressure HUNGER=0；Kind MULT=3。
# 用法：python -X utf8 Scripts/mcp_call.py Scripts/import/c13_rest_carrier_import.py
import unreal
import json

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
path = "/Game/Data/DT_PressureCfg"

def carrier_row(facility_row_id, numer, denum, srcref):
    rid = f"PRS-MULT-REST-LONG-HP-{facility_row_id}"
    return {"Name": rid, "Id": rid, "Pressure": 0, "Kind": 3, "Lower": 0, "Upper": 0,
            "Numer": numer, "Denum": denum, "RoundingMode": 0, "Band": "HUNGER_SATED",
            "SourceRef": srcref}

new_rows = [
    carrier_row("FAC-地铺", 50, 100, "需/13-combat §2.3.8 地铺档50% [已定]"),
    carrier_row("FAC-简易床", 65, 100, "需/13-combat §2.3.8 简易床档65% [已定]"),
    carrier_row("FAC-木床＋床垫", 75, 100, "需/13-combat §2.3.8 木床+床垫档75% [已定]"),
]

if not unreal.EditorAssetLibrary.does_asset_exist(path):
    unreal.log_error("[C13] DT_PressureCfg not found — run c13_pressure_import.py first.")
else:
    dt = unreal.EditorAssetLibrary.load_asset(path)
    existing_json = unreal.DataTableFunctionLibrary.export_data_table_to_json_string(dt)
    existing = json.loads(existing_json) if existing_json else []
    merged = {r["Name"]: r for r in existing if isinstance(r, dict) and "Name" in r}
    for r in new_rows:
        merged[r["Name"]] = r
    unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(dt, json.dumps(list(merged.values()), ensure_ascii=False))
    unreal.EditorAssetLibrary.save_asset(path)
    unreal.log(f"[C13] DT_PressureCfg merged: {len(existing)} existing + {len(new_rows)} carrier tiers = {len(merged)} rows.")
