# Anjiao · 内容导入批（第五十八批）· DT_Items 业务表导入（本地解析 md → JSON，经 ue_write_table.py 写入）。
# 源：需求库 30-DATA/33-items-*.md 八分册（TAB-ITEMS 14 列契约）。
# 映射：item_id→RowId / name→DisplayName / category→Category / weight_kg→WeightKg /
#   stack_max→StackMax / rarity→Rarity / quality_tier→Quality / base_value_gold→BaseValueGold /
#   spoils→bSpoils+SpoilPeriodDays（一列两值拆两字段）/ source_refs→SourceRowIds / use_refs→UseRowIds /
#   durability→BaseDura / tags→Tags；slots 不建字段（⛔OPEN-0133）。
# ⛔未给/空 → 默认值并审计；[初值] 标签剥离搬值。
# 用法：python -X utf8 Scripts/import/c13_items_import.py
import glob
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import md_table as md

OUT_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out_items.json")
AUDIT_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "audit_items.json")


def main():
    audit = md.Audit("DT_Items")
    rows = []
    seen = set()
    files = sorted(glob.glob(os.path.join(md.REQ_DATA, "33-items-*.md")))
    for f in files:
        for rid, cells in md.rows_as_dicts(f).items():
            if rid in seen:
                audit.note_unknown("duplicate_id", rid)
                continue
            seen.add(rid)
            audit.rows += 1

            def g(col):
                return cells.get(col, "")

            category = md.CATEGORY.get(md.strip_tags(g("category")))
            if category is None:
                audit.note_unknown("category", g("category"))
                category = 0
            rarity = md.RARITY.get(md.strip_tags(g("rarity")))
            if rarity is None:
                if not md.is_missing(g("rarity")):
                    audit.note_unknown("rarity", g("rarity"))
                rarity = 0
            quality = md.QUALITY.get(md.strip_tags(g("quality_tier")))
            if quality is None:
                if not md.is_missing(g("quality_tier")):
                    audit.note_unknown("quality_tier", g("quality_tier"))
                quality = 0
            b_spoils, spoil_days = md.parse_spoils(g("spoils"))
            if md.is_missing(g("weight_kg")):
                audit.note_missing("weight_kg")
            if md.is_missing(g("stack_max")):
                audit.note_missing("stack_max")
            if md.is_missing(g("base_value_gold")):
                audit.note_missing("base_value_gold")

            rows.append({
                "Name": rid,
                "RowId": rid,
                "DisplayName": md.strip_tags(g("name")),
                "Category": category,
                "WeightKg": md.parse_float(g("weight_kg")),
                "StackMax": md.parse_int(g("stack_max")),
                "Rarity": rarity,
                "Quality": quality,
                "BaseValueGold": md.parse_float(g("base_value_gold")),
                "bSpoils": b_spoils,
                "SpoilPeriodDays": spoil_days,
                "SourceRowIds": md.parse_refs(g("source_refs")),
                "UseRowIds": md.parse_refs(g("use_refs")),
                "BaseDura": md.parse_int(g("durability")),
                "Tags": md.parse_tags(g("tags")),
            })

    json.dump(rows, open(OUT_JSON, "w", encoding="utf-8"), ensure_ascii=False)
    json.dump(audit.summary(), open(AUDIT_JSON, "w", encoding="utf-8"), ensure_ascii=False, indent=1)
    print(f"[C13] DT_Items parsed {len(rows)} rows from {len(files)} files -> {OUT_JSON}")
    print(json.dumps(audit.summary(), ensure_ascii=False))


if __name__ == "__main__":
    main()
