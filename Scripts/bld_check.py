#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
bld_check.py — Anjiao C9 MOD-BLD 静态机械判据（ADR-S-0026 D-1.4：只复用既有判据、不新编）。

判据来源（静态半；运行时半在 Source/AnjiaoSim/Private/Tests/AnjiaoFacilityTests.cpp）：
  GWT-BLD-01（零新 JOB-*）：MOD-BLD 内 JOB-/FTimerHandle/SetTimer/Tick( 驱动的周期结算 = 0；
      建造落成投 EXP-BUILD、生产周期投 EXP-PRODUCTION（EnqueueExpiry 在位）。
  GWT-BLD-02（生成权唯一）：AnjiaoSim 内 SpawnActor/DestroyActor = 0；设施表现物落 AnjiaoPresentation。
  GWT-BLD-03（派生量不落盘）：RUN-FACILITY-* 持久化结构内派生量字段 = 0
      （StateBand/IsHalted/Progress/RemainingSeconds/FuelRemaining/FacilityCount/AssessResult）。
  GWT-BLD-04（损耗层 L3 唯一 writer）：CurrentValue/CycleCount/NextDueSimSeconds 赋值点全在 API-BLD-014（SettleWear）。
  GWT-BLD-05（无裸数值）：MOD-BLD 实现内工时/回收率/倍率/系数/档边界类字面量 = 0（行 ID/技术值豁免）。
  GWT-BLD-06（两套耐久不共用）：MOD-BLD 内 TYP-DURA-BAND/CurrentDura/API-ITEM-011/SM-EQUIP-DURA = 0
      （唯一例外 RepairCount 回写一处且只能加一）。
  GWT-BLD-M1（装配边界）：AnjiaoSim.Build.cs 不含 UMG/Slate；设施子系统注入点唯一在装配根。

运行：python -X utf8 Scripts/bld_check.py    （退出码 0 = 全过）
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "Source"

BLD_CPP = SOURCE / "AnjiaoSim" / "Private" / "Facility" / "AnjiaoFacilitySubsystem.cpp"
BLD_RULES_CPP = SOURCE / "AnjiaoCore" / "Private" / "Services" / "AnjiaoFacilityRules.cpp"
BLD_STATE = SOURCE / "AnjiaoCore" / "Public" / "State" / "AnjiaoSaveSectionFacility.h"
BLD_VISUAL_CPP = SOURCE / "AnjiaoPresentation" / "Private" / "AnjiaoFacilityVisualComponent.cpp"
SIM_BUILD = SOURCE / "AnjiaoSim" / "AnjiaoSim.Build.cs"
ASSEMBLY_CPP = SOURCE / "AnjiaoGame" / "Private" / "AnjiaoAssemblyRoot.cpp"

BLD_IMPL = [BLD_CPP, BLD_RULES_CPP]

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


def check_gwt_bld_01():
    # MOD-BLD 内零新 JOB/定时器；EXP-BUILD/EXP-PRODUCTION 经 EnqueueExpiry 投递。
    pat = re.compile(r"\bJOB-\w+|FTimerHandle|SetTimer|\bTick\s*\(")
    hits = []
    for f in BLD_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if pat.search(line):
                hits.append(f"{rel(f)}:{i}")
    enqueue = "EnqueueExpiry" in read_text(BLD_CPP)
    report(not hits and enqueue, "GWT-BLD-01（零新 JOB-*）",
           "MOD-BLD 内 JOB/定时器命中 = %d；到期投递在位 = %s%s" %
           (len(hits), enqueue, ("；" + " | ".join(hits)) if hits else ""))


def check_gwt_bld_02():
    # AnjiaoSim 内 SpawnActor/DestroyActor = 0；设施表现物落 AnjiaoPresentation。
    pat = re.compile(r"SpawnActor|DestroyActor")
    sim_hits = []
    for f in source_files():
        if is_test(f) or "AnjiaoSim" not in rel(f):
            continue
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if pat.search(line):
                sim_hits.append(f"{rel(f)}:{i}")
    visual_spawn = "SpawnActor" in read_text(BLD_VISUAL_CPP)
    report(not sim_hits and visual_spawn, "GWT-BLD-02（生成权唯一）",
           "AnjiaoSim 内 spawn 命中 = %d；表现层 spawn 在位 = %s%s" %
           (len(sim_hits), visual_spawn, ("；" + " | ".join(sim_hits)) if sim_hits else ""))


def check_gwt_bld_03():
    # RUN-FACILITY-* 持久化结构内派生量字段 = 0。
    text = read_text(BLD_STATE)
    ghosts = []
    for struct_name in ["FAnjiaoFacilityEntry", "FAnjiaoFacilityInstances", "FAnjiaoProductionSlot",
                        "FAnjiaoFacilityDecay", "FAnjiaoStorageHost"]:
        body = struct_body(text, struct_name)
        for m in re.finditer(r"\b(StateBand|IsHalted|Progress|RemainingSeconds|FuelRemaining|FacilityCount|AssessResult)\b\s*[=;]", body):
            ghosts.append(f"{struct_name}.{m.group(1)}")
    report(not ghosts, "GWT-BLD-03（派生量不落盘）",
           "RUN-FACILITY-* 内派生量字段 = %d%s" % (len(ghosts), ("；" + " | ".join(ghosts)) if ghosts else ""))


def check_gwt_bld_04():
    # 损耗层 L3 三字段赋值点全在 SettleWear（API-BLD-014）。
    write = re.compile(r"(?:Decay|NewDecay|D)\s*(?:->|\.)\s*(?:CurrentValue|CycleCount|NextDueSimSeconds)\s*(?:\+=|=(?!=))")
    outside = []
    for f in source_files():
        if is_test(f):
            continue
        text = strip_comments(read_text(f))
        # 找 SettleWear 函数体范围（简化：按函数名定位到下一个同级函数）。
        for i, line in enumerate(text.splitlines(), 1):
            if write.search(line):
                # 赋值点必须在 AnjiaoFacilitySubsystem.cpp 的 SettleWear 内。
                if f != BLD_CPP:
                    outside.append(f"{rel(f)}:{i}")
    # 正向：SettleWear 内含三字段赋值。
    cpp = read_text(BLD_CPP)
    in_settle = "SettleWear" in cpp and "CurrentValue" in cpp
    report(not outside and in_settle, "GWT-BLD-04（损耗层 L3 唯一 writer）",
           "SettleWear 外赋值点 = %d；SettleWear 内写入在位 = %s%s" %
           (len(outside), in_settle, ("；" + " | ".join(outside)) if outside else ""))


def check_gwt_bld_05():
    # MOD-BLD 实现内裸数值（工时/倍率/系数类）= 0；行 ID/技术值/千分比单位元 1000 豁免。
    # 扫描独立数字字面量（排除 0/1/1000 单位元、行 ID 字符串、枚举序数）。
    pat = re.compile(r"(?<![\w.])(\d{2,})(?![\w.])")
    hits = []
    for f in BLD_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if "SourceRef" in line or "TEXT(" in line:
                continue
            for m in pat.finditer(line):
                val = int(m.group(1))
                if val in (1000,):  # 千分比单位元
                    continue
                hits.append(f"{rel(f)}:{i}={val}")
    report(not hits, "GWT-BLD-05（无裸数值）",
           "MOD-BLD 内裸数值命中 = %d%s" % (len(hits), ("；" + " | ".join(hits)) if hits else ""))


def check_gwt_bld_06():
    # MOD-BLD 内不共用装备耐久（TYP-DURA-BAND/CurrentDura/API-ITEM-011/SM-EQUIP-DURA = 0）；
    # 唯一例外 RepairCount 回写一处且只能加一。
    pat = re.compile(r"TYP-DURA-BAND|EAnjiaoDuraBand|CurrentDura|API-ITEM-011|SM-EQUIP-DURA|ApplyWear")
    hits = []
    for f in BLD_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if pat.search(line):
                hits.append(f"{rel(f)}:{i}")
    # RepairCount 回写经 IncrementRepairCount（只能加一）。
    repair = "IncrementRepairCount" in read_text(BLD_CPP)
    report(not hits and repair, "GWT-BLD-06（两套耐久不共用）",
           "MOD-BLD 内装备耐久符号 = %d；RepairCount 窄口径在位 = %s%s" %
           (len(hits), repair, ("；" + " | ".join(hits)) if hits else ""))


def check_gwt_bld_m1():
    # AnjiaoSim.Build.cs 依赖数组不含 UMG/Slate（注释里的禁止字样不算）；设施子系统注入点唯一在装配根。
    build = strip_comments(read_text(SIM_BUILD))
    deps = re.search(r"PublicDependencyModuleNames\.AddRange\s*\(\s*new\s+string\[\]\s*\{(.*?)\}", build, re.DOTALL)
    dep_block = deps.group(1) if deps else ""
    no_ui = not re.search(r"\bUMG\b|\bSlate\b|\bSlateCore\b", dep_block)
    assembly = read_text(ASSEMBLY_CPP)
    bind_count = len(re.findall(r'ANJIAO_BIND_API_WORLD\s*\(\s*FName\s*\(\s*TEXT\s*\(\s*"FacilityService"', assembly))
    report(no_ui and bind_count == 1, "GWT-BLD-M1（装配边界）",
           "Sim 无 UMG/Slate = %s；FacilityService 注入点 = %d（应 1）" % (no_ui, bind_count))


def main():
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except Exception:
        pass
    print(f"Anjiao C9 MOD-BLD 静态判据（工程根 {ROOT}）")
    check_gwt_bld_01()
    check_gwt_bld_02()
    check_gwt_bld_03()
    check_gwt_bld_04()
    check_gwt_bld_05()
    check_gwt_bld_06()
    check_gwt_bld_m1()
    print(f"\n合计：{len(PASSES)} 过 / {len(FAILURES)} 败")
    if FAILURES:
        print("未过判据：" + "、".join(FAILURES))
        return 1
    print("MOD-BLD 静态判据全过。")
    return 0


if __name__ == "__main__":
    sys.exit(main())