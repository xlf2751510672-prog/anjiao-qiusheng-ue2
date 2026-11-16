# Anjiao · 内容导入批（第五十八批）· DT_CombatCfg 行值导入（编辑器内执行，经 mcp_call.py）。
# 值来源：
#   CRIT-RANGE-BASE 20–20 ← 需/13-combat §2.3.7（OPEN-0224 ✅ ADR-0028 第 4 条：nat20 恒暴击，勇士扩展归 FEATURE）
#   FLAG-CRIT-DOUBLES-DICE=false ← ADR-0028 第 4 条③（暴击伤害骰×2、固定加值不翻）
#   HP-TERM-STR 1/2 FLOOR ← 需/15-class §5.1（OPEN-0225 ✅：floor(力调÷2)、负记 0；消费归 MaxHp 解析器）
#   MITIG-*（OPEN-0226 ✅ 首版空集）/ TRUNC-*（OPEN-0227 ✅ 不截断）：无行即忠实表达，不建行。
# 枚举序数：Kind BAND_EDGE=0/MULT=3/FLAG=4/CAP=5；RoundingMode FLOOR=0。
# 用法：python -X utf8 Scripts/mcp_call.py Scripts/import/c13_combat_import.py
import unreal
import json

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
path = "/Game/Data/DT_CombatCfg"

rows = [
    {"Name": "CMB-CRIT-RANGE-BASE", "Id": "CMB-CRIT-RANGE-BASE", "Kind": 0, "Subject": "CRIT",
     "Numer": 0, "Denum": 1, "Flag": False, "RangeFrom": 20, "RangeTo": 20, "RoundingMode": 0,
     "SourceRef": "需/13-combat §2.3.7 基础暴击档 nat20（OPEN-0224 ✅ ADR-0028 第4条）"},
    {"Name": "CMB-FLAG-CRIT-DOUBLES-DICE", "Id": "CMB-FLAG-CRIT-DOUBLES-DICE", "Kind": 4, "Subject": "CRIT",
     "Numer": 0, "Denum": 1, "Flag": False, "RangeFrom": 0, "RangeTo": 0, "RoundingMode": 0,
     "SourceRef": "ADR-0028 第4条③ 暴击骰数×2、固定加值不翻（FLAG=false）"},
    {"Name": "CMB-HP-TERM-STR", "Id": "CMB-HP-TERM-STR", "Kind": 5, "Subject": "HP-TERM",
     "Numer": 1, "Denum": 2, "Flag": False, "RangeFrom": 0, "RangeTo": 0, "RoundingMode": 0,
     "SourceRef": "需/15-class §5.1 HP力量项=floor(力调÷2)负记0（OPEN-0225 ✅）"},
]

if unreal.EditorAssetLibrary.does_asset_exist(path):
    dt = unreal.EditorAssetLibrary.load_asset(path)
else:
    factory = unreal.DataTableFactory()
    factory.set_editor_property("struct", unreal.AnjiaoCombatCfgRow.static_struct())
    dt = asset_tools.create_asset(asset_name="DT_CombatCfg", package_path="/Game/Data",
                                  asset_class=unreal.DataTable, factory=factory)

if dt is not None:
    unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(dt, json.dumps(rows, ensure_ascii=False))
    unreal.EditorAssetLibrary.save_asset(path)
    unreal.log(f"[C13] DT_CombatCfg filled {len(rows)} rows (CRIT base + flag + HP-TERM-STR; MITIG/TRUNC 空集不建行).")
else:
    unreal.log_error("[C13] failed to create/load DT_CombatCfg.")
