# Anjiao · 内容导入批（第五十八批）· DT_Facilities 业务表导入（本地解析 md → JSON，经 ue_write_table.py 写入）。
# 源：需求库 30-DATA/34-facilities.md（TAB-FACILITIES 契约 10 有效列；exposure_delta 作废不派生）。
# 弃列登记：name/tier/notes 三列代码行结构体无字段（契约 63 §2.3 定死 10 列）⇒ 弃列导入并登记报告项。
# 映射：facility_id→RowId / footprint→FootprintCells（"N/段"取N）/ build_cost→BuildCost /
#   work_s→BuildWorkSeconds / drive→Drive / inputs→CycleInputs / cycle_s→CycleSeconds /
#   outputs→CycleOutputs / wear_layer→WearLayer（L2;L3 取首档 [技术值]）/ category→FacilityCategory。
# 用法：python -X utf8 Scripts/import/c13_facilities_import.py
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import md_table as md

OUT_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out_facilities.json")
AUDIT_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "audit_facilities.json")


def parse_footprint(s):
    if md.is_missing(s):
        return {"X": 1, "Y": 1}
    m = re.search(r"(\d+)", md.strip_tags(s))
    n = int(m.group(1)) if m else 1
    return {"X": n, "Y": 1}


def parse_cycle_inputs(s):
    """自由文本投入（'原木 ×1 / 4 分钟'）→ 尽力解析 {行ID×N}；无法解析落空并审计。"""
    if md.is_missing(s):
        return []
    amts = md.parse_amounts(s)
    if amts:
        return amts
    m = re.search(r"([^\s/×]+)\s*[×x]\s*(\d+)", md.strip_tags(s))
    if m:
        return [{"ItemRowId": m.group(1).strip(), "Count": int(m.group(2))}]
    return []


def main():
    audit = md.Audit("DT_Facilities")
    rows = []
    path = os.path.join(md.REQ_DATA, "34-facilities.md")
    for rid, cells in md.rows_as_dicts(path).items():
        audit.rows += 1

        def g(col):
            return cells.get(col, "")

        drive = md.DRIVE.get(md.strip_tags(g("drive")))
        if drive is None:
            if not md.is_missing(g("drive")):
                audit.note_unknown("drive", g("drive"))
            drive = 0
        cat = md.FAC_CATEGORY.get(md.strip_tags(g("category")))
        if cat is None:
            if not md.is_missing(g("category")):
                audit.note_unknown("category", g("category"))
            cat = 0
        wear_s = md.strip_tags(g("wear_layer"))
        wear = 0
        if "L3" in wear_s and "L2" not in wear_s:
            wear = 1
        elif "L2" in wear_s:
            wear = 0
        elif not md.is_missing(g("wear_layer")):
            audit.note_unknown("wear_layer", g("wear_layer"))
        if md.is_missing(g("work_s")):
            audit.note_missing("work_s")
        if md.is_missing(g("cycle_s")):
            audit.note_missing("cycle_s")
        cycle_inputs = parse_cycle_inputs(g("inputs"))
        if not md.is_missing(g("inputs")) and not cycle_inputs:
            audit.note_missing("inputs_unparsed")
        cycle_outputs = md.parse_amounts(g("outputs"))
        if not md.is_missing(g("outputs")) and not cycle_outputs:
            audit.note_missing("outputs_unparsed")

        rows.append({
            "Name": rid,
            "RowId": rid,
            "FootprintCells": parse_footprint(g("footprint")),
            "BuildCost": md.parse_amounts(g("build_cost")),
            "BuildWorkSeconds": md.parse_int(g("work_s")),
            "Drive": drive,
            "CycleInputs": cycle_inputs,
            "CycleSeconds": md.parse_int(g("cycle_s")),
            "CycleOutputs": cycle_outputs,
            "WearLayer": wear,
            "FacilityCategory": cat,
        })

    json.dump(rows, open(OUT_JSON, "w", encoding="utf-8"), ensure_ascii=False)
    json.dump(audit.summary(), open(AUDIT_JSON, "w", encoding="utf-8"), ensure_ascii=False, indent=1)
    print(f"[C13] DT_Facilities parsed {len(rows)} rows -> {OUT_JSON}")
    print(json.dumps(audit.summary(), ensure_ascii=False))


if __name__ == "__main__":
    main()
