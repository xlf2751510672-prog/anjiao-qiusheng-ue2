#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
wrl_check.py — Anjiao C3 MOD-WRL 静态机械判据（ADR-S-0026 D-1.4：只复用既有判据、不新编）。

判据来源（静态半；运行时半在 Source/AnjiaoSim/Private/Tests/AnjiaoWorldTests.cpp）：
  GWT-WRL-02（唯一 writer）：全 Source 的 SimSeconds 赋值点 = 1 且在时钟宿主；
      Data/ 与 State/ 之外不得出现 DayIndex/Phase/Season 的 UPROPERTY 存储字段
      （日历量一律派生，第二处存储 = 违 ARC-TICK D-3 / ARC-OWNERSHIP D-5；
      State/AnjiaoWorldState.h 的载荷字段与 Data/ 的内容表行是形状不是计数器）。
  GWT-TS-06（换算唯一出口）：长度换算字面量（0.3048 / 100.0 / 2.0）命中只在
      AnjiaoUnitScaleProvider.cpp 一处；日长常量 2880 只在 AnjiaoTimeRules.h。
  GWT-TICK-03 / ARC-TICK D-2（宿主）：AnjiaoSim 内零 AActor 子类；
      MOD-WRL 文件内 SpawnActor/Destroy 调用点 = 0（模块卡 §4）。
  GWT-TICK-05（唯一真源·静态半）：无 float/double 时刻字段（State/ 内
      *Seconds/*Time/*Deadline 字段只准 int64；尺度系数 double 除外）。
  ARC-TICK D-3（禁实时）：MOD-WRL 文件内 GetRealTimeSeconds/GetTimeSeconds/FDateTime = 0。
  I-7（链内零 Flush）：AnjiaoSim 内 Flush/SaveGameToSlot 命中 = 0（写盘归 C7）。
  JOB 计数（模块卡 §6）：MOD-WRL 的 JOB-* 恰四个，不得新增第五个。
  自足头（模块卡 §3）：MOD-WRL 文件内 ResolveProcessApi/ResolveWorldApi = 0
      （本模块是事件源头，不消费他模块 API）。

运行：python -X utf8 Scripts/wrl_check.py    （退出码 0 = 全过）
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "Source"
WRL_FILES = [
    SOURCE / "AnjiaoSim" / "Public" / "World" / "AnjiaoClockSubsystem.h",
    SOURCE / "AnjiaoSim" / "Private" / "World" / "AnjiaoClockSubsystem.cpp",
    SOURCE / "AnjiaoSim" / "Public" / "World" / "AnjiaoWorldIndexSubsystem.h",
    SOURCE / "AnjiaoSim" / "Private" / "World" / "AnjiaoWorldIndexSubsystem.cpp",
    SOURCE / "AnjiaoCore" / "Private" / "Services" / "AnjiaoTimeRules.cpp",
]
SCALE_SUPPLY = "Source/AnjiaoCore/Private/Services/AnjiaoUnitScaleProvider.cpp"
TIME_RULES = "Source/AnjiaoCore/Public/Services/AnjiaoTimeRules.h"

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
    return path.relative_to(ROOT).as_posix()  # 统一正斜杠（Windows 下 Path 默认反斜杠）


def check_gwt_wrl_02():
    # SimSeconds 赋值点（+= / =，排除比较与声明初始化之外的误报：只认 .SimSeconds 或 ->SimSeconds）。
    assign = re.compile(r"(?:\.|->)SimSeconds\s*(?:\+=|=(?!=))")
    hits = []
    for f in source_files():
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if assign.search(line):
                hits.append(f"{rel(f)}:{i}")
    ok = len(hits) == 1 and hits[0].startswith("Source/AnjiaoSim/Private/World/AnjiaoClockSubsystem.cpp:")
    report(ok, "GWT-WRL-02（SimSeconds 唯一赋值点）",
           "赋值点 = %d%s（唯一 writer = MOD-WRL JOB-CLOCK-ADVANCE）" %
           (len(hits), ("；" + " | ".join(hits)) if hits else ""))

    # 第二处日历存储：Data/（内容表行）与 State/（事件/读数载荷）之外不得有 DayIndex/Phase/Season 存储字段。
    storage = re.compile(r"UPROPERTY\([^)]*\)\s*\n\s*(?:EAnjiao\w+|int32|int64)\s+(DayIndex|Phase|Season)\b")
    ghosts = []
    for f in source_files():
        if f.suffix != ".h":
            continue
        r = rel(f)
        if "/Public/Data/" in r or "/Public/State/" in r:
            continue
        for m in storage.finditer(read_text(f)):
            ghosts.append(f"{r}: {m.group(1)}")
    report(not ghosts, "GWT-WRL-02（无第二处日历存储）",
           "Data/State 之外的日历存储字段 = %d%s（日历量一律派生，GWT-TICK-05 同源）" %
           (len(ghosts), ("；" + " | ".join(ghosts)) if ghosts else ""))


def check_gwt_ts_06():
    literals = [r"\b0\.3048\b", r"\b100\.0\b", r"\b2\.0\b"]
    hits, allowed = [], 0
    for f in source_files():
        text = strip_comments(read_text(f))
        found = [p for p in literals if re.search(p, text)]
        if not found:
            continue
        if rel(f) == SCALE_SUPPLY:
            allowed += len(found)
        else:
            hits.append(f"{rel(f)}: {found}")
    report(not hits, "GWT-TS-06（长度换算唯一出口）",
           "供给点内命中 %d 类；体外命中 = %d%s" %
           (allowed, len(hits), ("；" + " | ".join(hits)) if hits else "（AnjiaoUnitScaleProvider 唯一）"))

    day_hits = []
    for f in source_files():
        if re.search(r"\b2880\b", strip_comments(read_text(f))):
            if rel(f) != TIME_RULES:
                day_hits.append(rel(f))
    report(not day_hits, "GWT-TS-06（日长常量唯一来源）",
           "2880 只在 AnjiaoTimeRules.h；体外命中 = %d%s（测试经 DayLengthSimSeconds 引用）" %
           (len(day_hits), ("；" + " | ".join(day_hits)) if day_hits else ""))


def check_host_discipline():
    actor_hits = []
    for f in source_files():
        if "AnjiaoSim" not in rel(f):
            continue
        if re.search(r":\s*public\s+AActor\b", strip_comments(read_text(f))):
            actor_hits.append(rel(f))
    report(not actor_hits, "GWT-TICK-03 / D-2（Sim 零 Actor）",
           "AnjiaoSim 内 AActor 子类 = %d%s（MOD-WRL 不提供 Actor，宿主只走 Subsystem）" %
           (len(actor_hits), ("；" + " | ".join(actor_hits)) if actor_hits else ""))

    spawn_hits = []
    for f in WRL_FILES:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if re.search(r"\bSpawnActor\b|\bDestroy\s*\(", line):
                spawn_hits.append(f"{rel(f)}:{i}")
    report(not spawn_hits, "模块卡 §4（MOD-WRL 零实体操作）",
           "SpawnActor/Destroy 调用点 = %d%s" %
           (len(spawn_hits), ("；" + " | ".join(spawn_hits)) if spawn_hits else ""))


def check_no_realtime():
    hits = []
    pat = re.compile(r"\bGetRealTimeSeconds\b|\bGetTimeSeconds\b|\bFDateTime\b|\bGetWorld\(\)->GetTimeSeconds")
    for f in WRL_FILES:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if pat.search(line):
                hits.append(f"{rel(f)}:{i}")
    report(not hits, "ARC-TICK D-3（模拟层禁实时）",
           "MOD-WRL 实时读点 = %d%s" % (len(hits), ("；" + " | ".join(hits)) if hits else ""))

    float_time = []
    state = SOURCE / "AnjiaoCore" / "Public" / "State" / "AnjiaoWorldState.h"
    for m in re.finditer(r"(float|double)\s+(\w*(?:Seconds|Time|Deadline)\w*)\s*=", read_text(state)):
        float_time.append(m.group(2))
    report(not float_time, "GWT-TICK-05（时刻只准 int64）",
           "State/ 内 float/double 时刻字段 = %d%s（尺度系数 double 不在判据内）" %
           (len(float_time), ("；" + " | ".join(float_time)) if float_time else ""))


def check_i7_no_flush():
    hits = []
    for f in source_files():
        if "AnjiaoSim" not in rel(f):
            continue
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if re.search(r"\bFlush\b|\bSaveGameToSlot\b", line):
                hits.append(f"{rel(f)}:{i}")
    report(not hits, "I-7（链内零 Flush / 零写盘）",
           "AnjiaoSim 内 Flush/SaveGameToSlot = %d%s（写盘统一归 C7 SEQ-SAVE-WRITE）" %
           (len(hits), ("；" + " | ".join(hits)) if hits else ""))


def check_job_count():
    # MOD-WRL 自有 JOB 恰四个（模块卡 §6）。他模块经 provider 钩子接入的节拍不计入：
    # JOB-PRESSURE-TICK 归 MOD-CHR（C4）、JOB-ACTION-TICK 归 MOD-INP（C8，ADR-S-0016 D-5）——
    # 时钟只是驱动方（RegisterPressureTickProvider / RegisterActionTickProvider），不持有这些 JOB。
    provider_owned = {"PRESSURE-TICK", "ACTION-TICK"}
    jobs = set()
    for f in WRL_FILES[:2]:  # 四个 JOB 全在时钟宿主（模块卡 §6）
        jobs.update(re.findall(r"JOB-([A-Z-]+)", read_text(f)))
    jobs -= provider_owned  # 排除他模块 provider 节拍（非 MOD-WRL 新增）
    expected = {"CLOCK-ADVANCE", "PHASE-TICK", "DAILY-TICK", "EXPIRY-TICK"}
    report(jobs == expected, "模块卡 §6（JOB 恰四个）",
           "MOD-WRL 自有 JOB-* = %s（provider 节拍 PRESSURE/ACTION 归 CHR/INP，不计入）" % sorted(jobs))


def check_self_contained():
    hits = []
    for f in WRL_FILES:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if re.search(r"\bResolveProcessApi\b|\bResolveWorldApi\b", line):
                hits.append(f"{rel(f)}:{i}")
    report(not hits, "模块卡 §3（自足头，不消费他模块）",
           "MOD-WRL 内注册表解析点 = %d%s（本模块是事件源头；同模块直访日历视图不在此列）" %
           (len(hits), ("；" + " | ".join(hits)) if hits else ""))


def main():
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except Exception:
        pass
    print(f"Anjiao wrl_check · 工程根 = {ROOT}")
    check_gwt_wrl_02()
    check_gwt_ts_06()
    check_host_discipline()
    check_no_realtime()
    check_i7_no_flush()
    check_job_count()
    check_self_contained()
    print(f"\n合计：{len(PASSES)} 过 / {len(FAILURES)} 败")
    if FAILURES:
        print("未过判据：" + ", ".join(FAILURES))
        return 1
    print("MOD-WRL 静态判据全过（运行时半见 AnjiaoWorldTests.cpp；GWT-TICK-02 为 C3 收工判据）")
    return 0


if __name__ == "__main__":
    sys.exit(main())