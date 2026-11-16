# Anjiao · 内容导入批（第五十八批）· DT_ItemCfg STACK-KEY-* 行增量导入（工作口径填值）。
# 增量手法：读既有行（c13_item_import 54 行）→ 合并 STACK-KEY 行 → 整表写回。
# 值来源（工作口径，非 OPEN-0066 正式裁决）：
#   需/11-world §6.2.1「品质与耐久必须逐件存」[已定] + ADR-S-0011 D-2 堆叠键 (RowId,Quality,DuraState)：
#   有品质或耐久者逐件不合并（FLAG=true 键含该段）；无品质无耐久类别（消耗品/弹药/材料）
#   后两段恒为同一常量 ⇒ 按 RowId 合并。OPEN-0066 正式关闭仍归需求层（体积轨顺延），本批按工作口径填值使启动可跑。
# 枚举序数：Kind FLAG=4。
# 用法：python -X utf8 Scripts/mcp_call.py Scripts/import/c13_stackkey_import.py
import unreal
import json

path = "/Game/Data/DT_ItemCfg"

new_rows = [
    {"Name": "ITM-FLAG-STACK-USE-QUALITY", "Id": "ITM-FLAG-STACK-USE-QUALITY", "Kind": 4,
     "Subject": "STACK", "Cause": 0, "DamageType": 0, "Band": "", "Numer": 1, "Denum": 1,
     "Lower": 0, "Upper": 0, "Seconds": 0, "Flag": True, "RoundingMode": 0,
     "SourceRef": "需/11-world §6.2.1 品质逐件存（工作口径；OPEN-0066 正式关闭归需求层）"},
    {"Name": "ITM-FLAG-STACK-USE-DURA", "Id": "ITM-FLAG-STACK-USE-DURA", "Kind": 4,
     "Subject": "STACK", "Cause": 0, "DamageType": 0, "Band": "", "Numer": 1, "Denum": 1,
     "Lower": 0, "Upper": 0, "Seconds": 0, "Flag": True, "RoundingMode": 0,
     "SourceRef": "需/11-world §6.2.1 耐久逐件存（工作口径；OPEN-0066 正式关闭归需求层）"},
]

if not unreal.EditorAssetLibrary.does_asset_exist(path):
    unreal.log_error("[C13] DT_ItemCfg not found — run c13_item_import first.")
else:
    dt = unreal.EditorAssetLibrary.load_asset(path)
    existing_json = unreal.DataTableFunctionLibrary.export_data_table_to_json_string(dt)
    existing = json.loads(existing_json) if existing_json else []
    merged = {r["Name"]: r for r in existing if isinstance(r, dict) and "Name" in r}
    for r in new_rows:
        merged[r["Name"]] = r
    unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(dt, json.dumps(list(merged.values()), ensure_ascii=False))
    unreal.EditorAssetLibrary.save_asset(path)
    unreal.log(f"[C13] DT_ItemCfg merged: {len(existing)} existing + {len(new_rows)} stack-key = {len(merged)} rows.")
