# Anjiao · 内容导入批 · 编辑器内通用写表助手（经 mcp_call.py 执行）。
# 读本地 JSON 行数组 → 建表（如缺）→ fill_data_table_from_json_string → save_asset。
# 用法：先写参数文件 Scripts/import/_write_params.json {"table","struct","json"}，
#   再 python -X utf8 Scripts/mcp_call.py Scripts/import/ue_write_table.py
import unreal
import json
import os

_params_path = r"D:\Unreal Projects\Anjiao\Scripts\import\_write_params.json"
_params = json.load(open(_params_path, encoding="utf-8")) if os.path.exists(_params_path) else {}
table = _params.get("table", "")
struct_name = _params.get("struct", "")
json_path = _params.get("json", "")

if not table or not struct_name or not json_path:
    unreal.log_error("[C13] ue_write_table: set ANJIAO_IMPORT_TABLE/STRUCT/JSON env vars.")
else:
    rows = json.load(open(json_path, encoding="utf-8"))
    path = f"/Game/Data/{table}"
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        dt = unreal.EditorAssetLibrary.load_asset(path)
    else:
        factory = unreal.DataTableFactory()
        factory.set_editor_property("struct", getattr(unreal, struct_name).static_struct())
        dt = asset_tools.create_asset(asset_name=table, package_path="/Game/Data",
                                      asset_class=unreal.DataTable, factory=factory)
    if dt is not None:
        if _params.get("merge") and unreal.EditorAssetLibrary.does_asset_exist(path):
            existing_json = unreal.DataTableFunctionLibrary.export_data_table_to_json_string(dt)
            existing = json.loads(existing_json) if existing_json else []
            merged = {r["Name"]: r for r in existing if isinstance(r, dict) and "Name" in r}
            for r in rows:
                merged[r["Name"]] = r
            rows = list(merged.values())
        unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(dt, json.dumps(rows, ensure_ascii=False))
        unreal.EditorAssetLibrary.save_asset(path)
        unreal.log(f"[C13] {table} filled {len(rows)} rows.")
    else:
        unreal.log_error(f"[C13] failed to create/load {table}.")
