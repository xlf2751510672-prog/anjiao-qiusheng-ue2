# Anjiao · 内容导入批（第五十八批）· DT_FacilityCfg BUILD-* 逐设施联动行增量导入。
# 增量手法：读既有行（c13_facility_import 26 行）→ 合并 BUILD 行 → 整表写回。
# 值来源（逐行 SourceRef 标注）：
#   work_s ← 34-facilities.md work_s 列（实时秒=模拟秒同刻度）
#   体力 = ⌈工时/2⌉ ← 需/21-building §3.2 [已定]
#   饥饿档基准 轻3/标6/重12/巨25 ← 34-facilities.md notes "建造饥饿档" + 需/21-building §3.3 [已定]
#   分段许可 = 工时≥20s ← 需/21-building §3.4 [已定]
#   降速系数 2000‰（体力不足工时翻倍）← 需/21-building §3.2 [已定]
# 留空不填（⛔）：材料递增项 Numer=0（需求层只给饥饿递增 0.5√N，材料递增无逐设施值；
#   代码线性模型与 √N 不符，归后续代码批，报告项）；UPGRADE-*/WEAR-L3-* 逐设施行（升级料增量与 L3 维度待需求层逐设施数据）。
# 行 ID 约定：FAC-BUILD-<设施行ID>（Band=设施行ID，QuoteBuild 按 Band 寻址）。
# 用法：python -X utf8 Scripts/import/c13_facility_build_import.py（本地解析）→ ue_write_table.py 写入
import json
import math
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import md_table as md

OUT_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out_facility_build.json")
AUDIT_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "audit_facility_build.json")

HUNGER_TIER = {"轻": 3, "标": 6, "重": 12, "巨": 25}


def main():
    audit = md.Audit("DT_FacilityCfg_BUILD")
    path = os.path.join(md.REQ_DATA, "34-facilities.md")
    new_rows = []
    for rid, cells in md.rows_as_dicts(path).items():
        work_s = md.parse_int(cells.get("work_s", ""))
        if work_s <= 0:
            audit.note_missing("work_s")
            continue
        audit.rows += 1
        notes = cells.get("notes", "")
        hm = re.search(r"建造饥饿档[:：]\s*(轻|标|重|巨)\s*(\d+)", notes)
        hunger = int(hm.group(2)) if hm else 0
        if not hm:
            audit.note_missing("hunger_tier")
        vigor = math.ceil(work_s / 2)
        build_rid = f"FAC-BUILD-{rid}"
        new_rows.append({
            "Name": build_rid, "Id": build_rid, "Kind": 1, "Subject": "BUILD", "Band": rid,
            "WearTrigger": 0, "Numer": 0, "Denum": 2000, "Lower": vigor, "Upper": hunger,
            "Seconds": work_s, "Flag": work_s >= 20, "RefRowIds": [], "RoundingMode": 0,
            "SourceRef": f"34-facilities {rid} work_s={work_s}；体力⌈工时/2⌉={vigor}（21-building §3.2）；"
                         f"饥饿档{hunger}（21-building §3.3）；分段≥20s（§3.4）；材料递增留0（无逐设施值，报告项）",
        })

    json.dump(new_rows, open(OUT_JSON, "w", encoding="utf-8"), ensure_ascii=False)
    json.dump(audit.summary(), open(AUDIT_JSON, "w", encoding="utf-8"), ensure_ascii=False, indent=1)
    print(f"[C13] BUILD rows parsed {len(new_rows)} -> {OUT_JSON}")
    print(json.dumps(audit.summary(), ensure_ascii=False))


if __name__ == "__main__":
    main()
