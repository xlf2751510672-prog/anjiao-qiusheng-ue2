# Anjiao · 内容导入批（第五十八批）· DT_Equipment 业务表导入（本地解析 md → JSON，经 ue_write_table.py 写入）。
# 源：需求库 30-DATA/40-equipment.md（TAB-EQUIPMENT 16 列契约；spoils 一列两值拆两字段）。
# 映射：equip_id→RowId / slot→Slot / ac_bonus→AcBonus（'10+敏'取基数10，敏捷加值归 API-CHT-001 [技术值]）/
#   damage_dice→DamageDice / properties→PropertyRowIds / str_req→StrRequirement /
#   stealth_disadv→bStealthDisadvantage / weight_kg→WeightKg / rarity→Rarity / durability→BaseDura /
#   spoils→bSpoils+SpoilPeriodDays / material_tier→MaterialTier / cw→Cw / wp→Wp / sc→Sc / obtain→Obtain。
# 用法：python -X utf8 Scripts/import/c13_equipment_import.py
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import md_table as md

OUT_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out_equipment.json")
AUDIT_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "audit_equipment.json")


def parse_ac(s):
    if md.is_missing(s):
        return 0
    m = re.search(r"\d+", md.strip_tags(s))
    return int(m.group(0)) if m else 0


def main():
    audit = md.Audit("DT_Equipment")
    rows = []
    path = os.path.join(md.REQ_DATA, "40-equipment.md")
    for rid, cells in md.rows_as_dicts(path).items():
        audit.rows += 1

        def g(col):
            return cells.get(col, "")

        slot = md.SLOT.get(md.strip_tags(g("slot")))
        if slot is None:
            if not md.is_missing(g("slot")):
                audit.note_unknown("slot", g("slot"))
            slot = 0
        rarity = md.RARITY.get(md.strip_tags(g("rarity")))
        if rarity is None:
            if not md.is_missing(g("rarity")):
                audit.note_unknown("rarity", g("rarity"))
            rarity = 0
        material = md.MATERIAL.get(md.strip_tags(g("material_tier")))
        if material is None:
            if not md.is_missing(g("material_tier")):
                audit.note_unknown("material_tier", g("material_tier"))
            material = 0
        obtain = md.OBTAIN.get(md.strip_tags(g("obtain")))
        if obtain is None:
            if not md.is_missing(g("obtain")):
                audit.note_unknown("obtain", g("obtain"))
            obtain = 0
        b_spoils, spoil_days = md.parse_spoils(g("spoils"))
        if md.is_missing(g("weight_kg")):
            audit.note_missing("weight_kg")

        rows.append({
            "Name": rid,
            "RowId": rid,
            "Slot": slot,
            "AcBonus": parse_ac(g("ac_bonus")),
            "DamageDice": md.parse_dice(g("damage_dice")),
            "PropertyRowIds": md.parse_refs(g("properties")),
            "StrRequirement": md.parse_int(g("str_req")),
            "bStealthDisadvantage": md.parse_bool(g("stealth_disadv")),
            "WeightKg": md.parse_float(g("weight_kg")),
            "Rarity": rarity,
            "BaseDura": md.parse_int(g("durability")),
            "bSpoils": b_spoils,
            "SpoilPeriodDays": spoil_days,
            "MaterialTier": material,
            "Cw": md.parse_signed_int(g("cw")),
            "Wp": md.parse_signed_int(g("wp")),
            "Sc": md.parse_signed_int(g("sc")),
            "Obtain": obtain,
        })

    json.dump(rows, open(OUT_JSON, "w", encoding="utf-8"), ensure_ascii=False)
    json.dump(audit.summary(), open(AUDIT_JSON, "w", encoding="utf-8"), ensure_ascii=False, indent=1)
    print(f"[C13] DT_Equipment parsed {len(rows)} rows -> {OUT_JSON}")
    print(json.dumps(audit.summary(), ensure_ascii=False))


if __name__ == "__main__":
    main()
