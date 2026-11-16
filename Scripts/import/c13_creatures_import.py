# Anjiao · 内容导入批（第五十八批）· DT_Creatures 业务表导入（本地解析 md → JSON，经 ue_write_table.py 写入）。
# 源：需求库 30-DATA/37-creatures-*.md 十分册（TAB-CREATURES 13 列契约）。
# 映射：creature_id→RowId / name→DisplayName / biome→BiomeRowId（群系表未建，语义名占位 [技术值]）/
#   danger→Danger（Ⅰ/Ⅱ→ZONE_LV1_4、Ⅲ/Ⅳ→ZONE_LV5_8、Ⅴ→ZONE_LV9_12，Ⅲ/Ⅳ 跨区取高档 [技术值] 报告项）/
#   size→BodySize / hp→MaxHp / ac→BaseAc / damage_dice→DamageDice（'1（固定）'→Modifier=1）/
#   hostility→Hostility（FName 占位 ⛔INT-HOSTILITY 零成员）/ yield_total_kg→YieldTotalKg /
#   drops→Drops（骰式概率；数量区间取上界 [技术值]）/ respawn_days→RespawnPeriodDays（小数日四舍五入 [技术值]）/ notes→Notes。
# 用法：python -X utf8 Scripts/import/c13_creatures_import.py
import glob
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import md_table as md

OUT_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out_creatures.json")
AUDIT_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "audit_creatures.json")


def main():
    audit = md.Audit("DT_Creatures")
    rows = []
    seen = set()
    files = sorted(glob.glob(os.path.join(md.REQ_DATA, "37-creatures-*.md")))
    for f in files:
        for rid, cells in md.rows_as_dicts(f).items():
            if rid in seen:
                audit.note_unknown("duplicate_id", rid)
                continue
            seen.add(rid)
            audit.rows += 1

            def g(col):
                return cells.get(col, "")

            danger = md.DANGER.get(md.strip_tags(g("danger")))
            if danger is None:
                if not md.is_missing(g("danger")):
                    audit.note_unknown("danger", g("danger"))
                danger = 3  # UNDEFINED
            size = md.BODY_SIZE.get(md.strip_tags(g("size")))
            if size is None:
                if not md.is_missing(g("size")):
                    audit.note_unknown("size", g("size"))
                size = 2
            if md.is_missing(g("yield_total_kg")):
                audit.note_missing("yield_total_kg")
            hostility = md.strip_tags(g("hostility"))
            if md.is_missing(g("hostility")):
                hostility = ""
                audit.note_missing("hostility")

            rows.append({
                "Name": rid,
                "RowId": rid,
                "DisplayName": md.strip_tags(g("name")),
                "BiomeRowId": md.strip_tags(g("biome")),
                "Danger": danger,
                "BodySize": size,
                "MaxHp": md.parse_int(g("hp")),
                "BaseAc": md.parse_int(g("ac")),
                "DamageDice": md.parse_dice(g("damage_dice")),
                "Hostility": hostility,
                "YieldTotalKg": md.parse_float(g("yield_total_kg")),
                "Drops": md.parse_drops(g("drops")),
                "RespawnPeriodDays": md.parse_days(g("respawn_days")),
                "Notes": md.strip_tags(g("notes")),
            })

    json.dump(rows, open(OUT_JSON, "w", encoding="utf-8"), ensure_ascii=False)
    json.dump(audit.summary(), open(AUDIT_JSON, "w", encoding="utf-8"), ensure_ascii=False, indent=1)
    print(f"[C13] DT_Creatures parsed {len(rows)} rows from {len(files)} files -> {OUT_JSON}")
    print(json.dumps(audit.summary(), ensure_ascii=False))


if __name__ == "__main__":
    main()
