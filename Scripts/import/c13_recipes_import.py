# Anjiao · 内容导入批（第五十八批）· DT_Recipes 业务表导入（本地解析 md → JSON，经 ue_write_table.py 写入）。
# 源：需求库 30-DATA/38-recipes-food.md（TAB-RECIPES 12 列契约；烹饪 63 道 + 第 0 层等）。
# 映射：recipe_id→RowId / product_item_id→ProductId / inputs→Inputs（克数保留 int 克 [技术值]）/
#   facility_id→FacilityRowId（自由文本设施名占位 [技术值]）/ drive→Drive / work_s→WorkSeconds（⛔→0）/
#   vigor_cost→VigorCost（'1（取菜动作…）'取首整数）/ hunger_cost→HungerCost（⛔OPEN-0108→0）/
#   craft_mult→CraftMult（×1000 千分比）/ tier→Tier（T0–T5）/ unlock_req→UnlockReqRowId（自由文本占位 [技术值]）/
#   output_per_cycle→OutputPerCycle。
# 用法：python -X utf8 Scripts/import/c13_recipes_import.py
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import md_table as md

OUT_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out_recipes.json")
AUDIT_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "audit_recipes.json")


def parse_tier(s):
    if md.is_missing(s):
        return 0
    m = re.search(r"T(\d)", md.strip_tags(s))
    return int(m.group(1)) if m else 0


def main():
    audit = md.Audit("DT_Recipes")
    rows = []
    path = os.path.join(md.REQ_DATA, "38-recipes-food.md")
    for rid, cells in md.rows_as_dicts(path).items():
        audit.rows += 1

        def g(col):
            return cells.get(col, "")

        drive = md.DRIVE.get(md.strip_tags(g("drive")))
        if drive is None:
            if not md.is_missing(g("drive")):
                audit.note_unknown("drive", g("drive"))
            drive = 0
        if md.is_missing(g("work_s")):
            audit.note_missing("work_s")
        if md.is_missing(g("hunger_cost")):
            audit.note_missing("hunger_cost")
        facility = md.strip_tags(g("facility_id"))
        if facility == "—":
            facility = ""
        unlock = md.strip_tags(g("unlock_req"))
        if unlock == "—":
            unlock = ""
        craft_mult = md.parse_float(g("craft_mult"), 1.0)

        rows.append({
            "Name": rid,
            "RowId": rid,
            "ProductId": md.strip_tags(g("product_item_id")),
            "Inputs": md.parse_amounts(g("inputs"), grams=True),
            "FacilityRowId": facility,
            "Drive": drive,
            "WorkSeconds": md.parse_int(g("work_s")),
            "VigorCost": md.parse_int(g("vigor_cost")),
            "HungerCost": md.parse_int(g("hunger_cost")),
            "CraftMult": int(round(craft_mult * 1000)),
            "Tier": parse_tier(g("tier")),
            "UnlockReqRowId": unlock,
            "OutputPerCycle": md.parse_int(g("output_per_cycle"), 1),
        })

    json.dump(rows, open(OUT_JSON, "w", encoding="utf-8"), ensure_ascii=False)
    json.dump(audit.summary(), open(AUDIT_JSON, "w", encoding="utf-8"), ensure_ascii=False, indent=1)
    print(f"[C13] DT_Recipes parsed {len(rows)} rows -> {OUT_JSON}")
    print(json.dumps(audit.summary(), ensure_ascii=False))


if __name__ == "__main__":
    main()
