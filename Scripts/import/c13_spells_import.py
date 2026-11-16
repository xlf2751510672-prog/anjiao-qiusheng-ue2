# Anjiao · 内容导入批（第五十八批）· DT_Spells 业务表导入（本地解析 md → JSON，经 ue_write_table.py 写入）。
# 源：需求库 30-DATA/31-spells-cantrip.md（26）+ lv1-3.md（154）+ lv4-6.md（103）= 283 主表行。
#   cleric.md 职业视图不重复入表（只用于 class_list 并集）；ip.md 删除留痕不导入。
# 映射：spell_id→RowId / 环位→Level / 法术名→DisplayName / 伤害类型→DamageType / 法术伤害→DamageExpr /
#   施法距离→RangeCells（尺×0.3048÷2m/格 四舍五入 [技术值]）/ 专注→bConcentration / 冷却→CooldownSeconds /
#   ip_status→IpStatus / release_first→bReleaseFirst。
# 缺失列处置（报告项）：casting_time_s/vigor_cost 源表无列 ⇒ 0 待 B11 派生；
#   duration 主表无列 ⇒ 0（戏法持续列文本归一：瞬间→0，X分钟→X×120模拟秒，X轮→X×12模拟秒 [技术值]）；
#   save_or_attack 戏法列直读，主表从效果文本推断（含"豁免"→SAVE，含"法术攻击"→ATTACK，默认SAVE [技术值]）；
#   class_list 戏法"施法者"列 + cleric 视图并集（职业名→CLS-CLASS-* 行ID [技术值]，职业表未建全）。
# 用法：python -X utf8 Scripts/import/c13_spells_import.py
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import md_table as md

OUT_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out_spells.json")
AUDIT_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "audit_spells.json")

CLASS_MAP = {"战士": "FIGHTER", "法师": "WIZARD", "术士": "SORCERER", "邪术师": "WARLOCK",
             "牧师": "CLERIC", "德鲁伊": "DRUID", "吟游诗人": "BARD", "圣武士": "PALADIN",
             "游侠": "RANGER", "武僧": "MONK", "野蛮人": "BARBARIAN"}


def parse_range_cells(s):
    if md.is_missing(s):
        return 0
    t = md.strip_tags(s)
    if "自身" in t or "接触" in t or "触及" in t:
        return 0
    m = re.search(r"(\d+(?:\.\d+)?)\s*尺", t)
    if not m:
        return 0
    feet = float(m.group(1))
    return int(round(feet * 0.3048 / 2.0))


def parse_duration_seconds(s):
    if md.is_missing(s):
        return 0
    t = md.strip_tags(s)
    if "瞬间" in t:
        return 0
    m = re.search(r"(\d+)\s*分钟", t)
    if m:
        return int(m.group(1)) * 120
    m = re.search(r"(\d+)\s*小时", t)
    if m:
        return int(m.group(1)) * 7200
    m = re.search(r"(\d+)\s*轮", t)
    if m:
        return int(m.group(1)) * 12
    return 0


def parse_resolution(s, effect_text):
    t = md.strip_tags(s) if not md.is_missing(s) else ""
    if "攻击" in t:
        return 1
    if "豁免" in t:
        return 0
    e = effect_text or ""
    if "法术攻击" in e or "攻击检定" in e and "豁免" not in e:
        return 1
    return 0


def parse_class_list(caster_s, cleric_ids, rid):
    out = []
    if not md.is_missing(caster_s):
        for name in re.split(r"[/、,，]", md.strip_tags(caster_s)):
            name = name.strip()
            if name in CLASS_MAP:
                out.append("CLS-CLASS-" + CLASS_MAP[name])
    if rid in cleric_ids and "CLS-CLASS-CLERIC" not in out:
        out.append("CLS-CLASS-CLERIC")
    return out


def main():
    audit = md.Audit("DT_Spells")
    # cleric 视图行 ID 集（class_list 并集用）
    cleric_ids = set(md.rows_as_dicts(os.path.join(md.REQ_DATA, "31-spells-cleric.md")).keys())
    rows = []
    seen = set()
    for fn in ["31-spells-cantrip.md", "31-spells-lv1-3.md", "31-spells-lv4-6.md"]:
        path = os.path.join(md.REQ_DATA, fn)
        is_cantrip = "cantrip" in fn
        for rid, cells in md.rows_as_dicts(path).items():
            if not rid.startswith("SP-"):
                continue
            if rid in seen:
                audit.note_unknown("duplicate_id", rid)
                continue
            seen.add(rid)
            audit.rows += 1

            def g(col):
                return cells.get(col, "")

            dmg_type_s = md.strip_tags(g("伤害类型"))
            dmg_type = md.DAMAGE_TYPE.get(dmg_type_s, 0)
            if dmg_type_s and dmg_type_s not in md.DAMAGE_TYPE and not md.is_missing(g("伤害类型")):
                audit.note_unknown("damage_type", dmg_type_s)
            name = md.strip_tags(g("戏法名") if is_cantrip else g("法术名"))
            effect = md.strip_tags(g("效果"))
            dmg_s = g("伤害（1级）") if is_cantrip else g("法术伤害")
            resolution = parse_resolution(g("豁免/攻击") if is_cantrip else "", effect)
            class_list = parse_class_list(g("施法者") if is_cantrip else "", cleric_ids, rid)
            release_s = md.strip_tags(g("release_first")).lower()
            b_release = release_s in ("true", "是", "1")

            rows.append({
                "Name": rid,
                "RowId": rid,
                "DisplayName": name,
                "Level": md.parse_int(g("环位")),
                "CastingSeconds": 0,  # 源表无列，待 B11 派生（报告项）
                "RangeCells": parse_range_cells(g("施法距离")),
                "DurationSimSeconds": parse_duration_seconds(g("持续")) if is_cantrip else 0,
                "bConcentration": md.parse_bool(g("专注")),
                "Resolution": resolution,
                "DamageExpr": md.parse_dice(dmg_s),
                "DamageType": dmg_type,
                "VigorCost": 0,  # 源表无列，待 B11 派生（报告项）
                "CooldownSeconds": md.parse_int(g("冷却")),
                "UpcastNote": "",  # 升环已取消，恒空（OPEN-0240）
                "ClassRowIds": class_list,
                "IpStatus": 0,  # 现存行全 SRD
                "bReleaseFirst": b_release,
            })

    json.dump(rows, open(OUT_JSON, "w", encoding="utf-8"), ensure_ascii=False)
    json.dump(audit.summary(), open(AUDIT_JSON, "w", encoding="utf-8"), ensure_ascii=False, indent=1)
    print(f"[C13] DT_Spells parsed {len(rows)} rows -> {OUT_JSON}")
    print(json.dumps(audit.summary(), ensure_ascii=False))


if __name__ == "__main__":
    main()
