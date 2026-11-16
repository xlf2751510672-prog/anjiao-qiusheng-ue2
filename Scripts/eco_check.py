#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
eco_check.py — Anjiao C10 MOD-ECO 静态机械判据（ADR-S-0026 D-1.4：只复用既有判据、不新编）。

判据来源（静态半；运行时半在 Source/AnjiaoSim/Private/Tests/AnjiaoEcoTests.cpp）：
  GWT-ECO-01（零新 JOB-*、零新 EXP 类别）：MOD-ECO 内 JOB-/FTimerHandle/SetTimer/Tick( = 0；
      投递类别只有 SPOILAGE（经 MOD-ITEM 绑定）/RESPAWN；RUN-ECO-POPULATION 内
      Progress/Remaining/IsDepleted/IsAtCap/IsGatherable/CarcassStage = 0。
  GWT-ECO-02（无裸数值）：MOD-ECO 实现内恢复量/概率/倍率/时长/系数类字面量 = 0。
  GWT-ECO-03（尸体结算唯一入口）：MOD-ECO 内 EVT-ITEM-004 订阅按 Settler=MOD-ECO 过滤；
      不重复注册 SPOILAGE（一类一权威）。
  GWT-ECO-04（派生量不落盘）：RUN-* 内 CarcassStage/RemainingRatio/IsDepleted/IsAtCap/
      PopulationCap/RespawnRemaining/IsGatherable/ThermalBand/DeathSimSeconds = 0。
  GWT-ECO-05（骰子唯一入口）：MOD-ECO 内 FMath::Rand/FRandomStream = 0；概率经 Dice->Roll。
  GWT-ECO-08（基地卫生零实装）：MOD-ECO 内每游戏夜相位档/卫生订阅/腐坏尸体扣理智 = 0。
  GWT-ECO-09（SC/刀具/CW-WP 只消费不定义）：MOD-ECO 内 SC 单件值/刀具倍率/CW-WP 单件值定义 = 0；
      TYP-HOSTILITY 零成员、采集路径无冻结枚举。
  GWT-ECO-M1（装配边界）：MOD-ECO 内 SpawnActor = 0；EcoService 注入点唯一在装配根。

运行：python -X utf8 Scripts/eco_check.py    （退出码 0 = 全过）
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "Source"

ECO_CPP = SOURCE / "AnjiaoSim" / "Private" / "Eco" / "AnjiaoEcoSubsystem.cpp"
ECO_RULES_CPP = SOURCE / "AnjiaoCore" / "Private" / "Services" / "AnjiaoEcoRules.cpp"
ECO_STATE = SOURCE / "AnjiaoCore" / "Public" / "State" / "AnjiaoSaveSectionWorld.h"
ASSEMBLY_CPP = SOURCE / "AnjiaoGame" / "Private" / "AnjiaoAssemblyRoot.cpp"

ECO_IMPL = [ECO_CPP, ECO_RULES_CPP]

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


def check_gwt_eco_01():
    # MOD-ECO 内零新 JOB/定时器；RUN-ECO-POPULATION 无派生字段。
    pat = re.compile(r"\bJOB-\w+|FTimerHandle|SetTimer|\bTick\s*\(")
    hits = []
    for f in ECO_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if pat.search(line):
                hits.append(f"{rel(f)}:{i}")
    text = read_text(ECO_STATE)
    ghosts = []
    for struct_name in ["FAnjiaoSpeciesPopulation", "FAnjiaoGatherNode", "FAnjiaoEcoPopulation"]:
        body = struct_body(text, struct_name)
        for m in re.finditer(r"\b(Progress|Remaining|IsDepleted|IsAtCap|IsGatherable|CarcassStage)\b\s*[=;]", body):
            ghosts.append(f"{struct_name}.{m.group(1)}")
    report(not hits and not ghosts, "GWT-ECO-01（零新 JOB、派生零字段）",
           "MOD-ECO 内 JOB/定时器命中 = %d；RUN-ECO 派生字段 = %d%s" %
           (len(hits), len(ghosts), ("；" + " | ".join(hits + ghosts)) if (hits or ghosts) else ""))


def check_gwt_eco_02():
    # MOD-ECO 实现内裸数值 = 0（千分比单位元 1000 豁免）。
    pat = re.compile(r"(?<![\w.])(\d{2,})(?![\w.])")
    hits = []
    for f in ECO_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if "SourceRef" in line or "TEXT(" in line:
                continue
            for m in pat.finditer(line):
                val = int(m.group(1))
                if val in (1000,):
                    continue
                hits.append(f"{rel(f)}:{i}={val}")
    report(not hits, "GWT-ECO-02（无裸数值）",
           "MOD-ECO 内裸数值命中 = %d%s" % (len(hits), ("；" + " | ".join(hits)) if hits else ""))


def check_gwt_eco_03():
    # 尸体结算订阅 EVT-ITEM-004 按 Settler=MOD-ECO 过滤；不重复注册 SPOILAGE。
    cpp = read_text(ECO_CPP)
    via_settler = 'Event.Settler != FName(TEXT("MOD-ECO"))' in cpp
    no_spoilage_register = "RegisterExpiryHandler(EAnjiaoExpiryCategory::SPOILAGE" not in cpp
    report(via_settler and no_spoilage_register, "GWT-ECO-03（尸体结算唯一入口）",
           "按 Settler=MOD-ECO 过滤 = %s；不重复注册 SPOILAGE = %s" % (via_settler, no_spoilage_register))


def check_gwt_eco_04():
    # RUN-* 内派生量字段 = 0。
    text = read_text(ECO_STATE)
    ghosts = []
    for struct_name in ["FAnjiaoSpeciesPopulation", "FAnjiaoGatherNode", "FAnjiaoEcoPopulation", "FAnjiaoChunkPopulation"]:
        body = struct_body(text, struct_name)
        for m in re.finditer(r"\b(CarcassStage|RemainingRatio|IsDepleted|IsAtCap|PopulationCap|RespawnRemaining|IsGatherable|ThermalBand|DeathSimSeconds)\b\s*[=;]", body):
            ghosts.append(f"{struct_name}.{m.group(1)}")
    report(not ghosts, "GWT-ECO-04（派生量不落盘）",
           "RUN-* 内派生量字段 = %d%s" % (len(ghosts), ("；" + " | ".join(ghosts)) if ghosts else ""))


def check_gwt_eco_05():
    # MOD-ECO 内零自掷随机；概率经 Dice->Roll。
    pat = re.compile(r"FMath::Rand|FRandomStream")
    hits = []
    for f in ECO_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if pat.search(line):
                hits.append(f"{rel(f)}:{i}")
    cpp = read_text(ECO_CPP)
    via_dice = "Dice->Roll" in cpp
    report(not hits and via_dice, "GWT-ECO-05（骰子唯一入口）",
           "MOD-ECO 内自掷 = %d；经 Dice->Roll = %s%s" % (len(hits), via_dice, ("；" + " | ".join(hits)) if hits else ""))


def check_gwt_eco_08():
    # 基地卫生零实装（OPEN-0234 已取消）。
    pat = re.compile(r"卫生|Hygiene|每游戏夜|NightlySanity|腐坏尸体扣理智")
    hits = []
    for f in ECO_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if pat.search(line):
                hits.append(f"{rel(f)}:{i}")
    report(not hits, "GWT-ECO-08（基地卫生零实装）",
           "MOD-ECO 内卫生符号 = %d%s" % (len(hits), ("；" + " | ".join(hits)) if hits else ""))


def check_gwt_eco_09():
    # SC/刀具/CW-WP 只消费不定义；TYP-HOSTILITY 零成员、采集路径无冻结枚举。
    enums = read_text(SOURCE / "AnjiaoCore" / "Public" / "Data" / "AnjiaoEcoEnums.h")
    no_hostility_enum = "EAnjiaoHostility" not in enums
    no_gather_enum = "EAnjiaoGatherMethod" not in enums
    no_thermal_enum = "EAnjiaoCwBand" not in enums and "EAnjiaoWetness" not in enums
    cpp = read_text(ECO_CPP)
    consumes_sc = "GetTrailReadout" in cpp
    consumes_cw = "GetThermalReadout" in cpp
    report(no_hostility_enum and no_gather_enum and no_thermal_enum and consumes_sc and consumes_cw,
           "GWT-ECO-09（只消费不定义）",
           "HOSTILITY 零枚举 = %s；采集零枚举 = %s；失温零枚举 = %s；消费 SC = %s；消费 CW = %s" %
           (no_hostility_enum, no_gather_enum, no_thermal_enum, consumes_sc, consumes_cw))


def check_gwt_eco_m1():
    # MOD-ECO 内 SpawnActor = 0；EcoService 注入点唯一在装配根。
    pat = re.compile(r"SpawnActor|DestroyActor")
    hits = []
    for f in ECO_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if pat.search(line):
                hits.append(f"{rel(f)}:{i}")
    assembly = read_text(ASSEMBLY_CPP)
    bind_count = len(re.findall(r'ANJIAO_BIND_API_WORLD\s*\(\s*FName\s*\(\s*TEXT\s*\(\s*"EcoService"', assembly))
    report(not hits and bind_count == 1, "GWT-ECO-M1（装配边界）",
           "MOD-ECO 内 spawn = %d；EcoService 注入点 = %d（应 1）%s" %
           (len(hits), bind_count, ("；" + " | ".join(hits)) if hits else ""))


def main():
    check_gwt_eco_01()
    check_gwt_eco_02()
    check_gwt_eco_03()
    check_gwt_eco_04()
    check_gwt_eco_05()
    check_gwt_eco_08()
    check_gwt_eco_09()
    check_gwt_eco_m1()
    print(f"\n{len(PASSES)} passed, {len(FAILURES)} failed")
    if FAILURES:
        print("FAILED: " + ", ".join(FAILURES))
        sys.exit(1)
    sys.exit(0)


if __name__ == "__main__":
    main()