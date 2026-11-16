# Anjiao · 内容导入批（第五十八批）· DT_Food 业务表导入（本地解析 md → JSON，经 ue_write_table.py 写入）。
# 源：需求库 30-DATA/39-food.md（TAB-FOOD 13 列契约；slots 不建字段 ⛔OPEN-0133）。
# 映射：food_id→RowId / name→DisplayName / tier→Tier（工艺0–3）/ hunger_recover→HungerRecover /
#   sanity_recover→SanityRecover（±0→0）/ buff_id→BuffRowId / weight_kg→WeightKg /
#   shelf_life→ShelfLifeDays / raw_risk→bRawRisk / ingredients→Ingredients（克数保留 int 克 [技术值]）/
#   facility_id→FacilityRowId（自由文本设施名占位 [技术值]，业务表联动批对齐行ID）/ price_gold→PriceGold。
# 用法：python -X utf8 Scripts/import/c13_foodbiz_import.py
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import md_table as md

OUT_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out_food.json")
AUDIT_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "audit_food.json")


def main():
    audit = md.Audit("DT_Food")
    rows = []
    path = os.path.join(md.REQ_DATA, "39-food.md")
    for rid, cells in md.rows_as_dicts(path).items():
        audit.rows += 1

        def g(col):
            return cells.get(col, "")

        tier = md.CRAFT_TIER.get(md.strip_tags(g("tier")))
        if tier is None:
            if not md.is_missing(g("tier")):
                audit.note_unknown("tier", g("tier"))
            tier = 0
        if md.is_missing(g("weight_kg")):
            audit.note_missing("weight_kg")
        facility = md.strip_tags(g("facility_id"))
        if facility == "—":
            facility = ""

        rows.append({
            "Name": rid,
            "RowId": rid,
            "DisplayName": md.strip_tags(g("name")),
            "Tier": tier,
            "HungerRecover": md.parse_int(g("hunger_recover")),
            "SanityRecover": md.parse_signed_int(g("sanity_recover")),
            "BuffRowId": "" if md.is_missing(g("buff_id")) else md.strip_tags(g("buff_id")),
            "WeightKg": md.parse_float(g("weight_kg")),
            "ShelfLifeDays": md.parse_int(g("shelf_life")),
            "bRawRisk": md.parse_bool(g("raw_risk")),
            "Ingredients": md.parse_amounts(g("ingredients"), grams=True),
            "FacilityRowId": facility,
            "PriceGold": md.parse_float(g("price_gold")),
        })

    json.dump(rows, open(OUT_JSON, "w", encoding="utf-8"), ensure_ascii=False)
    json.dump(audit.summary(), open(AUDIT_JSON, "w", encoding="utf-8"), ensure_ascii=False, indent=1)
    print(f"[C13] DT_Food parsed {len(rows)} rows -> {OUT_JSON}")
    print(json.dumps(audit.summary(), ensure_ascii=False))


if __name__ == "__main__":
    main()
