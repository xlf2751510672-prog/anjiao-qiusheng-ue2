# Anjiao · 内容导入批（第五十八批）· DT_GameCalendar 行值导入（编辑器内执行，经 mcp_call.py）。
# 值来源（逐行 Note 标注）：
#   昼 15h/夜 9h ← 需/40-INTERFACE INT-GAME-DAY（1 游戏日=48 实时分钟，昼 30/夜 18；1 游戏小时=120 模拟秒）
#   日锚点 06:00 ← 需/21-building §3.6.2
#   季长 24 日 ← 需/23-ecology §1.8 季长定义（OPEN-0222 ✅ ADR-0028 第 2 条，两季等长 [初值]）
#   区块边长 16 格 ← 需/40-INTERFACE INT-CHUNK（OPEN-0221 ✅ ADR-0028 第 1 条 [初值]）
# 用法：python -X utf8 Scripts/mcp_call.py Scripts/import/c13_calendar_import.py
# 幂等：整表替换重填（同 C6~C11 手法）；枚举序数 DAY=0/NIGHT=1、GROWING=0/BARREN=1。
import unreal
import json

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
path = "/Game/Data/DT_GameCalendar"

rows = [
    {"Name": "CAL-PHASE-DAY", "RowId": "CAL-PHASE-DAY", "Phase": 0, "StartHour": 6, "EndHour": 21,
     "Hour": 0, "Minute": 0, "Season": 0, "LengthDays": 0, "CellsPerEdge": 0,
     "Note": "↑ 需/40-INTERFACE INT-GAME-DAY 昼30实时分钟=15游戏小时（6:00–21:00）"},
    {"Name": "CAL-PHASE-NIGHT", "RowId": "CAL-PHASE-NIGHT", "Phase": 1, "StartHour": 21, "EndHour": 6,
     "Hour": 0, "Minute": 0, "Season": 0, "LengthDays": 0, "CellsPerEdge": 0,
     "Note": "↑ 需/40-INTERFACE INT-GAME-DAY 夜18实时分钟=9游戏小时（21:00–6:00 跨日界）"},
    {"Name": "CAL-ANCHOR-DAILY", "RowId": "CAL-ANCHOR-DAILY", "Phase": 0, "StartHour": 0, "EndHour": 0,
     "Hour": 6, "Minute": 0, "Season": 0, "LengthDays": 0, "CellsPerEdge": 0,
     "Note": "↑ 需/21-building §3.6.2 日结算锚点 06:00"},
    {"Name": "CAL-SEASON-GROWING", "RowId": "CAL-SEASON-GROWING", "Phase": 0, "StartHour": 0, "EndHour": 0,
     "Hour": 0, "Minute": 0, "Season": 0, "LengthDays": 24, "CellsPerEdge": 0,
     "Note": "↑ 需/23-ecology §1.8 季长定义 1季=24游戏日 [初值]（OPEN-0222 ✅ ADR-0028）"},
    {"Name": "CAL-SEASON-BARREN", "RowId": "CAL-SEASON-BARREN", "Phase": 0, "StartHour": 0, "EndHour": 0,
     "Hour": 0, "Minute": 0, "Season": 1, "LengthDays": 24, "CellsPerEdge": 0,
     "Note": "↑ 需/23-ecology §1.8 季长定义 两季等长各24日 [初值]（OPEN-0222 ✅ ADR-0028）"},
    {"Name": "CAL-SPACE-CHUNK", "RowId": "CAL-SPACE-CHUNK", "Phase": 0, "StartHour": 0, "EndHour": 0,
     "Hour": 0, "Minute": 0, "Season": 0, "LengthDays": 0, "CellsPerEdge": 16,
     "Note": "↑ 需/40-INTERFACE INT-CHUNK 1区块=16×16占地格 [初值]（OPEN-0221 ✅ ADR-0028）"},
]

if unreal.EditorAssetLibrary.does_asset_exist(path):
    dt = unreal.EditorAssetLibrary.load_asset(path)
else:
    factory = unreal.DataTableFactory()
    factory.set_editor_property("struct", unreal.AnjiaoCalendarRow.static_struct())
    dt = asset_tools.create_asset(asset_name="DT_GameCalendar", package_path="/Game/Data",
                                  asset_class=unreal.DataTable, factory=factory)

if dt is not None:
    unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(dt, json.dumps(rows, ensure_ascii=False))
    unreal.EditorAssetLibrary.save_asset(path)
    unreal.log(f"[C13] DT_GameCalendar filled {len(rows)} rows (2 phases + anchor + 2 seasons + chunk).")
else:
    unreal.log_error("[C13] failed to create/load DT_GameCalendar.")
