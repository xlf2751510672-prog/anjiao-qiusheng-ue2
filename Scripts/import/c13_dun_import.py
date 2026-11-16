# Anjiao · 内容导入批（第五十八批）· DT_DunCfg 增量行值导入（编辑器内执行，经 mcp_call.py）。
# 增量手法：读既有行（C11 已导入 INS/DEATH 9 行）→ 合并新行 → 整表写回。
# 值来源：撤离点结构 入口原路+深层单向各一处 ← 需/26-dungeon §5 [初值]（数量与开闭规则玩测调）。
# 留空不填（⛔OPEN-0008）：DUN-GEN-ROOMS（每层房间数区间无具体数字）、DUN-ROOM-POOL（模板池 [待实装期]）、
#   DUN-PRESS-BUDGET（远征预算无具体数字）——需求层只定结构未给数值，不猜。
# 枚举序数：Kind CAP=5。
# 用法：python -X utf8 Scripts/mcp_call.py Scripts/import/c13_dun_import.py
import unreal
import json

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
path = "/Game/Data/DT_DunCfg"

CAP = 5

def row(rid, kind, subject, numer=0, denum=1, band="", refs=None, srcref=""):
    return {"Id": rid, "Kind": kind, "Subject": subject, "Band": band, "Numer": numer, "Denum": denum,
            "Lower": 0, "Upper": 0, "Seconds": 0, "Flag": False, "RefRowIds": refs or [],
            "RoundingMode": 0, "SourceRef": srcref}

new_rows = [
    row("DUN-EXIT-ENTRY", CAP, "EXIT", 1, 1, band="ENTRY_RETURN",
        srcref="需/26-dungeon §5 入口原路撤离点每实例1处 [初值]"),
    row("DUN-EXIT-DEEP", CAP, "EXIT", 1, 1, band="DEEP_ONEWAY",
        srcref="需/26-dungeon §5 深层单向撤离点每实例1处 [初值]"),
]

if not unreal.EditorAssetLibrary.does_asset_exist(path):
    factory = unreal.DataTableFactory()
    factory.set_editor_property("struct", unreal.AnjiaoDunCfgRow.static_struct())
    dt = asset_tools.create_asset(asset_name="DT_DunCfg", package_path="/Game/Data",
                                  asset_class=unreal.DataTable, factory=factory)
else:
    dt = unreal.EditorAssetLibrary.load_asset(path)

if dt is not None:
    existing_json = unreal.DataTableFunctionLibrary.export_data_table_to_json_string(dt)
    existing = json.loads(existing_json) if existing_json else []
    merged = {r["Name"]: r for r in existing if isinstance(r, dict) and "Name" in r}
    for r in new_rows:
        entry = {"Name": r["Id"]}
        entry.update(r)
        merged[r["Id"]] = entry
    unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(dt, json.dumps(list(merged.values()), ensure_ascii=False))
    unreal.EditorAssetLibrary.save_asset(path)
    unreal.log(f"[C13] DT_DunCfg merged: {len(existing)} existing + {len(new_rows)} new = {len(merged)} rows (INS/DEATH preserved; GEN/ROOM/PRESS 留空).")
else:
    unreal.log_error("[C13] failed to create/load DT_DunCfg.")
