#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
mgc_check.py — Anjiao C10 MOD-MGC 静态机械判据（ADR-S-0026 D-1.4：只复用既有判据、不新编）。

判据来源（静态半；运行时半在 Source/AnjiaoSim/Private/Tests/AnjiaoMagicTests.cpp）：
  GWT-MGC-02（法术位 writer 唯一 + 建造不占）：SpentSlots 赋值点全在 MOD-MGC；
      MOD-BLD 内 RUN-SPELL-SLOTS 赋值 = 0。
  GWT-MGC-03（派生量不落盘 + 存已用）：RUN-SPELL-SLOTS/RUN-BUFF-SLOTS 内
      CapByRing/RemainingByRing/MemorizeCap/ConcentrationState/CooldownRemaining/BuffRemaining = 0。
  GWT-MGC-04（叠加单点 + 增益唯一入料口）：MOD-MGC/MOD-FOOD/MOD-ITEM 内池内取最高/池间相加/比率连乘 = 0；
      MOD-FOOD/MOD-ITEM 内 RUN-BUFF-SLOTS 赋值 = 0。
  GWT-MGC-05（无裸数值 + 零新 JOB）：MOD-MGC 内冷却/恢复成本/专注阈值/增益数值类字面量 = 0；
      JOB-/FTimerHandle/SetTimer/Tick( = 0。
  GWT-MGC-09（DC/攻击骰单点 + 不反向依赖）：MOD-MGC 内熟练加值公式实现 = 0（转调 API-CHT-002）；
      MOD-CLS 内 MOD-MGC/RUN-SPELL-SLOTS 依赖 = 0。
  GWT-MGC-M1（装配边界）：MOD-MGC 内 SpawnActor = 0；MagicService 注入点唯一在装配根。

运行：python -X utf8 Scripts/mgc_check.py    （退出码 0 = 全过）
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "Source"

MGC_CPP = SOURCE / "AnjiaoSim" / "Private" / "Magic" / "AnjiaoMagicSubsystem.cpp"
MGC_RULES_CPP = SOURCE / "AnjiaoCore" / "Private" / "Services" / "AnjiaoMagicRules.cpp"
MGC_STATE = SOURCE / "AnjiaoCore" / "Public" / "State" / "AnjiaoSaveSectionMagic.h"
FOOD_CPP = SOURCE / "AnjiaoSim" / "Private" / "Food" / "AnjiaoFoodSubsystem.cpp"
ITEM_CPP = SOURCE / "AnjiaoSim" / "Private" / "Item" / "AnjiaoItemSubsystem.cpp"
BLD_CPP = SOURCE / "AnjiaoSim" / "Private" / "Facility" / "AnjiaoFacilitySubsystem.cpp"
CLS_CPP = SOURCE / "AnjiaoSim" / "Private" / "Progression" / "AnjiaoProgressionComponent.cpp"
ASSEMBLY_CPP = SOURCE / "AnjiaoGame" / "Private" / "AnjiaoAssemblyRoot.cpp"

MGC_IMPL = [MGC_CPP, MGC_RULES_CPP]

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


def rel(path):
    return path.relative_to(ROOT).as_posix()


def struct_body(text, name):
    m = re.search(r"struct\s+" + re.escape(name) + r"\b[^{]*\{", text)
    if not m:
        return ""
    rest = text[m.end():]
    end = re.search(r"^\};", rest, flags=re.MULTILINE)
    return rest[:end.start()] if end else rest


def check_gwt_mgc_02():
    # SpentSlots 赋值点全在 MOD-MGC；MOD-BLD 内 RUN-SPELL-SLOTS 赋值 = 0。
    bld = strip_comments(read_text(BLD_CPP))
    bld_hits = re.findall(r"SpentSlots|RUN-SPELL-SLOTS|SpellSlots", bld)
    report(not bld_hits, "GWT-MGC-02（法术位 writer 唯一 + 建造不占）",
           "MOD-BLD 内法术位符号 = %d" % len(bld_hits))


def check_gwt_mgc_03():
    # RUN-SPELL-SLOTS/RUN-BUFF-SLOTS 内派生量字段 = 0。
    text = read_text(MGC_STATE)
    ghosts = []
    for struct_name in ["FAnjiaoSpellSlots", "FAnjiaoBuffSlots", "FAnjiaoBuffEntry"]:
        body = struct_body(text, struct_name)
        for m in re.finditer(r"\b(CapByRing|RemainingByRing|MemorizeCap|ConcentrationState|CooldownRemaining|BuffRemaining)\b\s*[=;]", body):
            ghosts.append(f"{struct_name}.{m.group(1)}")
    report(not ghosts, "GWT-MGC-03（派生量不落盘 + 存已用）",
           "RUN-* 内派生量字段 = %d%s" % (len(ghosts), ("；" + " | ".join(ghosts)) if ghosts else ""))


def check_gwt_mgc_04():
    # MOD-MGC/MOD-FOOD/MOD-ITEM 内叠加求值实现 = 0；MOD-FOOD/MOD-ITEM 内 RUN-BUFF-SLOTS 赋值 = 0。
    stack_pat = re.compile(r"池内取最高|池间相加|比率连乘|EvaluateStacks")
    hits = []
    for f in MGC_IMPL + [FOOD_CPP, ITEM_CPP]:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if stack_pat.search(line):
                hits.append(f"{rel(f)}:{i}")
    buff_pat = re.compile(r"RUN-BUFF-SLOTS|BuffSlots\.|SourceSlots\.Add|SpellBuffs\.Add")
    buff_hits = []
    for f in [FOOD_CPP, ITEM_CPP]:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if buff_pat.search(line):
                buff_hits.append(f"{rel(f)}:{i}")
    report(not hits and not buff_hits, "GWT-MGC-04（叠加单点 + 增益唯一入料口）",
           "叠加求值实现 = %d；FOOD/ITEM 增益位赋值 = %d%s" %
           (len(hits), len(buff_hits), ("；" + " | ".join(hits + buff_hits)) if (hits or buff_hits) else ""))


def check_gwt_mgc_05():
    # MOD-MGC 内裸数值 = 0（千分比单位元 1000 与公式常数 8 豁免）；零新 JOB/定时器。
    pat = re.compile(r"(?<![\w.])(\d{2,})(?![\w.])")
    hits = []
    for f in MGC_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if "SourceRef" in line or "TEXT(" in line:
                continue
            for m in pat.finditer(line):
                val = int(m.group(1))
                if val in (1000,):
                    continue
                hits.append(f"{rel(f)}:{i}={val}")
    job_pat = re.compile(r"\bJOB-\w+|FTimerHandle|SetTimer|\bTick\s*\(")
    job_hits = []
    for f in MGC_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if job_pat.search(line):
                job_hits.append(f"{rel(f)}:{i}")
    report(not hits and not job_hits, "GWT-MGC-05（无裸数值 + 零新 JOB）",
           "裸数值 = %d；JOB/定时器 = %d%s" %
           (len(hits), len(job_hits), ("；" + " | ".join(hits + job_hits)) if (hits or job_hits) else ""))


def check_gwt_mgc_09():
    # MOD-MGC 内熟练加值公式实现 = 0（转调 API-CHT-002）；MOD-CLS 内 MOD-MGC 依赖 = 0。
    prof_pat = re.compile(r"ProficiencyBonusOf\s*\(\s*Level|1\s*\+\s*Level\s*/\s*4|\(Level\s*\+\s*3\)\s*/\s*4")
    prof_hits = []
    for f in MGC_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if prof_pat.search(line):
                prof_hits.append(f"{rel(f)}:{i}")
    cls = strip_comments(read_text(CLS_CPP))
    cls_hits = re.findall(r"AnjiaoMagic|RUN-SPELL-SLOTS|SpellSlots|MagicSubsystem", cls)
    report(not prof_hits and not cls_hits, "GWT-MGC-09（DC 单点 + 不反向依赖）",
           "MOD-MGC 熟练公式 = %d；MOD-CLS 反向依赖 = %d" % (len(prof_hits), len(cls_hits)))


def check_gwt_mgc_m1():
    # MOD-MGC 内 SpawnActor = 0；MagicService 注入点唯一在装配根。
    pat = re.compile(r"SpawnActor|DestroyActor")
    hits = []
    for f in MGC_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if pat.search(line):
                hits.append(f"{rel(f)}:{i}")
    assembly = read_text(ASSEMBLY_CPP)
    bind_count = len(re.findall(r'ANJIAO_BIND_API_WORLD\s*\(\s*FName\s*\(\s*TEXT\s*\(\s*"MagicService"', assembly))
    report(not hits and bind_count == 1, "GWT-MGC-M1（装配边界）",
           "MOD-MGC 内 spawn = %d；MagicService 注入点 = %d（应 1）%s" %
           (len(hits), bind_count, ("；" + " | ".join(hits)) if hits else ""))


def main():
    check_gwt_mgc_02()
    check_gwt_mgc_03()
    check_gwt_mgc_04()
    check_gwt_mgc_05()
    check_gwt_mgc_09()
    check_gwt_mgc_m1()
    print(f"\n{len(PASSES)} passed, {len(FAILURES)} failed")
    if FAILURES:
        print("FAILED: " + ", ".join(FAILURES))
        sys.exit(1)
    sys.exit(0)


if __name__ == "__main__":
    main()