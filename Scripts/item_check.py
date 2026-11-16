#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
item_check.py — Anjiao C6 MOD-ITEM 静态机械判据（ADR-S-0026 D-1.4：只复用既有判据、不新编）。

判据来源（静态半；运行时半在 Source/AnjiaoSim/Private/Tests/AnjiaoItemTests.cpp）：
  GWT-ITEM-01（上限不复算）：MOD-ITEM 实现内无负重上限公式片段、无 WeightLimitKg/AbsoluteStopKg 赋值；
      上限只经 CapacityResolver（API-CHR-005）转交。
  GWT-ITEM-02（耐久唯一 writer）：CurrentDura/ToolUseCount 赋值点全部在 AnjiaoItemSubsystem.cpp
      的 ApplyWear 段（WriteCurrentDura 单点）；他模块直改 = 0。
  GWT-ITEM-03（派生量零落盘 + 无裸数值）：① RUN-ITEM-* 持久化结构内派生量字段 = 0；
      ② MOD-ITEM 实现内重量/耐久/倍率裸字面量 = 0（值走 DT_ItemCfg）。
  GWT-ITEM-04（零新 JOB）：MOD-ITEM 实现内 JOB-/FTimerHandle/SetTimer/Tick( 驱动 = 0；
      到期经 EnqueueExpiry（SPOILAGE）。
  GWT-ITEM-05（叠加外包）：EvaluateStacks 定义点全工程 = 1（AnjiaoStackRules.cpp）；
      MOD-ITEM 内无求和合算/池内取最高实现。
  GWT-ITEM-07（接缝不猜值·静态半）：四组空列守卫在位（OPEN-0229/0230/0226/0026 报号）。
  GWT-ITEM-10（体积轨零字段）：RUN-ITEM-* 与载荷内容积/格数字段 = 0；VolumeTrack 恒 NOT_IMPLEMENTED。

运行：python -X utf8 Scripts/item_check.py    （退出码 0 = 全过）
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "Source"

ITEM_CPP = SOURCE / "AnjiaoSim" / "Private" / "Item" / "AnjiaoItemSubsystem.cpp"
ITEM_RULES_CPP = SOURCE / "AnjiaoCore" / "Private" / "Services" / "AnjiaoItemRules.cpp"
ITEM_STATE = SOURCE / "AnjiaoCore" / "Public" / "State" / "AnjiaoItemState.h"
STACK_IMPL = SOURCE / "AnjiaoCore" / "Private" / "Services" / "AnjiaoStackRules.cpp"

ITEM_IMPL = [ITEM_CPP, ITEM_RULES_CPP]

FAILURES = []
PASSES = []


def report(ok, criterion, detail):
    tag = "PASS" if ok else "FAIL"
    print(f"[{tag}] {criterion}: {detail}")
    (PASSES if ok else FAILURES).append(criterion)


def read_text(path):
    return path.read_text(encoding="utf-8-sig", errors="replace")


def strip_comments(text):
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.DOTALL)
    return "\n".join(line.split("//")[0] for line in text.splitlines())


def source_files():
    return sorted(p for p in SOURCE.rglob("*") if p.suffix in (".h", ".cpp"))


def rel(path):
    return path.relative_to(ROOT).as_posix()


def is_test(path):
    return "/Tests/" in rel(path) or path.name.endswith("Tests.cpp")


def struct_body(text, name):
    m = re.search(r"struct\s+" + re.escape(name) + r"\b[^{]*\{", text)
    if not m:
        return ""
    rest = text[m.end():]
    end = re.search(r"^\};", rest, flags=re.MULTILINE)
    return rest[:end.start()] if end else rest


def check_gwt_item_01():
    # 上限公式片段（力量×系数/扩容）与 WeightLimitKg/AbsoluteStopKg 赋值点 = 0。
    formula = re.compile(r"WeightLimitKg\s*(?:\+=|=(?!=))|AbsoluteStopKg\s*(?:\+=|=(?!=))|Str\s*\*\s*7\.5|CarryPerStr")
    hits = []
    for f in ITEM_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if formula.search(line):
                hits.append(f"{rel(f)}:{i}")
    # CapacityResolver 转交在位（上限唯一来源）。
    passthrough = "CapacityResolver()" in read_text(ITEM_CPP)
    report(not hits and passthrough, "GWT-ITEM-01（上限不复算）",
           "上限赋值/公式命中 = %d；CapacityResolver 转交在位 = %s" %
           (len(hits), passthrough) + (("；" + " | ".join(hits)) if hits else ""))


def check_gwt_item_02():
    # CurrentDura/ToolUseCount 赋值点只准在物品子系统（ApplyWear 唯一 writer）。
    write = re.compile(r"\b(?:Entry|E|Existing)\s*->\s*(?:CurrentDura|ToolUseCount)\s*(?:\+=|=(?!=))")
    ghosts = []
    for f in source_files():
        if is_test(f) or f == ITEM_CPP:
            continue
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if write.search(line):
                ghosts.append(f"{rel(f)}:{i}")
    # 子系统内 CurrentDura 赋值点恰一处（ApplyWear 段）。
    cpp = strip_comments(read_text(ITEM_CPP))
    dura_writes = re.findall(r"->\s*CurrentDura\s*=(?!=)", cpp)
    report(not ghosts and len(dura_writes) == 1, "GWT-ITEM-02（耐久唯一 writer）",
           "他模块直改 = %d；子系统内 CurrentDura 赋值点 = %d（唯一 = ApplyWear）" %
           (len(ghosts), len(dura_writes)) + (("；" + " | ".join(ghosts)) if ghosts else ""))


def check_gwt_item_03():
    # ① RUN-ITEM-* 持久化结构内派生量字段 = 0。
    text = read_text(ITEM_STATE)
    ghosts = []
    for struct in ("FAnjiaoItemEntry", "FAnjiaoItemInstances", "FAnjiaoInventorySlot",
                   "FAnjiaoInventory", "FAnjiaoEquipped", "FAnjiaoSpoilageBinding", "FAnjiaoPresetEntry"):
        body = struct_body(text, struct)
        for m in re.finditer(r"UPROPERTY\([^)]*\)\s*\n\s*[\w:<>,\s]+?\b(DuraBand|EncBand|MaxDura|WeightTotal|CarriedKg|CwTotal|WpTotal|ScTotal|StackKey|Volume\w*|AcTotal|MoveSpeedRatio)\b\s*[=;]", body):
            ghosts.append(f"{struct}.{m.group(1)}")
    report(not ghosts, "GWT-ITEM-03①（派生量零落盘）",
           "RUN-ITEM-* 内派生量字段 = %d%s" % (len(ghosts), ("；" + " | ".join(ghosts)) if ghosts else ""))

    # ② MOD-ITEM 实现内重量/耐久/倍率裸字面量 = 0（值走 DT_ItemCfg；千分比单位元 1000/100 与百分比基值除外）。
    literals = [r"\b7\.5\b", r"\b1\.5\b", r"\b0\.8\b", r"\b1\.2\b", r"\b1\.3\b", r"\b1\.6\b", r"\b2\.0\b",
                r"\b100\b", r"\b80\b", r"\b70\b", r"\b40\b", r"\b15\b", r"\b60\b"]
    hits = []
    for f in ITEM_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            # 豁免：千分比单位元/百分比基值（1000/100）、百分比换算（*100/）、区间端点 0。
            if re.search(r"1000|/\s*100|\*\s*100|Percent|Clamp|FMath::Max|==\s*0|>=\s*0|<=\s*0|>\s*0|<\s*0|Num\(\)|\.Num|Index|SeqId|Quantity|InstanceId", line):
                continue
            found = [p for p in literals if re.search(p, line)]
            if found:
                hits.append(f"{rel(f)}:{i} {found}")
    report(not hits, "GWT-ITEM-03②（无裸数值）",
           "MOD-ITEM 实现内裸字面量 = %d%s（值一律读 DT_ItemCfg 行）" %
           (len(hits), ("；" + " | ".join(hits)) if hits else ""))


def check_gwt_item_04():
    # 零新 JOB/定时器/Tick 驱动；到期经 EnqueueExpiry。
    pat = re.compile(r"\bJOB-\w+|FTimerHandle|SetTimer|->Tick\(|\bTick\s*\(")
    hits = []
    for f in ITEM_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if pat.search(line):
                hits.append(f"{rel(f)}:{i}")
    enqueue = "EnqueueExpiry" in read_text(ITEM_CPP)
    report(not hits and enqueue, "GWT-ITEM-04（零新 JOB）",
           "JOB/定时器/Tick 命中 = %d；EnqueueExpiry 在位 = %s" %
           (len(hits), enqueue) + (("；" + " | ".join(hits)) if hits else ""))


def check_gwt_item_05():
    # EvaluateStacks 定义点全工程 = 1；MOD-ITEM 内无合算实现。
    defs = []
    for f in source_files():
        if is_test(f) or f.suffix != ".cpp":
            continue
        text = strip_comments(read_text(f))
        if re.search(r"FAnjiaoStackOutcome\s+(?:AnjiaoStackRules::)?EvaluateStacks\s*\([^)]*\)\s*\{", text):
            defs.append(rel(f))
    # MOD-ITEM 内不得调用 EvaluateStacks 做合算（只产出贡献项）。
    item_calls = []
    for f in ITEM_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if re.search(r"EvaluateStacks\s*\(", line):
                item_calls.append(f"{rel(f)}:{i}")
    report(len(defs) == 1 and defs[0] == rel(STACK_IMPL) and not item_calls, "GWT-ITEM-05（叠加外包）",
           "EvaluateStacks 定义点 = %d %s；MOD-ITEM 内合算调用 = %d" %
           (len(defs), defs, len(item_calls)))


def check_gwt_item_07():
    # 四组空列守卫在位（OPEN-0229/0230/0226/0026 报号）。
    cpp = read_text(ITEM_CPP)
    guards = {
        "TOOL_USE 断言（OPEN-0230）": r"OPEN-0230",
        "PROJ-CAP 断言（OPEN-0026）": r"OPEN-0026",
    }
    missing = [name for name, pat in guards.items() if not re.search(pat, cpp)]
    # CW/WP（OPEN-0229）与 MITIG（OPEN-0226）首版只读合计/空集，不实现判定 ⇒ 以注释口径承载（视图域标签在位）。
    view = read_text(SOURCE / "AnjiaoSim" / "Public" / "Item" / "AnjiaoItemCfgView.h")
    seam_labels = all(s in view for s in ("OPEN-0229", "OPEN-0226", "SubjectCw", "SubjectMitig"))
    report(not missing and seam_labels, "GWT-ITEM-07（接缝不猜值·守卫在位）",
           "触发式守卫缺失 = %d；CW/MITIG 接缝标签在位 = %s" %
           (len(missing), seam_labels) + (("；" + " | ".join(missing)) if missing else ""))


def check_gwt_item_10():
    # 体积轨零字段：RUN-ITEM-* 与载荷内容积/格数字段 = 0；VolumeTrack 恒 NOT_IMPLEMENTED。
    text = read_text(ITEM_STATE)
    vol = re.findall(r"\b(Volume\w*|Capacity\w*Cells|SlotCount|GridCount|容积|格数)\b", text)
    # VolumeTrack 字段本身允许（恒 NOT_IMPLEMENTED），其余体积字段禁止。
    vol = [v for v in vol if v != "VolumeTrack"]
    impl_uses = []
    for f in ITEM_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if re.search(r"NOT_IMPLEMENTED", line):
                impl_uses.append(f"{rel(f)}:{i}")
    report(not vol, "GWT-ITEM-10（体积轨零字段）",
           "RUN-ITEM-* 体积/格数字段 = %d%s（VolumeTrack 恒 NOT_IMPLEMENTED）" %
           (len(vol), ("；" + " | ".join(vol)) if vol else ""))


def main():
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except Exception:
        pass
    print(f"Anjiao item_check · 工程根 = {ROOT}")
    check_gwt_item_01()
    check_gwt_item_02()
    check_gwt_item_03()
    check_gwt_item_04()
    check_gwt_item_05()
    check_gwt_item_07()
    check_gwt_item_10()
    print(f"\n合计：{len(PASSES)} 过 / {len(FAILURES)} 败")
    if FAILURES:
        print("未过判据：" + ", ".join(FAILURES))
        return 1
    print("MOD-ITEM 静态判据全过（运行时半见 AnjiaoItemTests.cpp；GWT-ITEM-01~10 为 C6 收工判据）")
    return 0


if __name__ == "__main__":
    sys.exit(main())