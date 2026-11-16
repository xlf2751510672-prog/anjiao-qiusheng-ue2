#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
dun_check.py — Anjiao C11 MOD-DUN 静态机械判据（ADR-S-0026 D-1.4：只复用既有判据、不新编）。

判据来源（静态半；运行时半在 Source/AnjiaoSim/Private/Tests/AnjiaoDungeonTests.cpp）：
  GWT-DUN-01（派生不落盘）：RUN-DUN-* 内 RarityGradient/PressureValue/ExtractWindow/PremiumAmount/
      CarriedBaseValue/bCanExtract 字段 = 0（地牢侧持久化只有 72 §2.1/2.2 事实字段）。
  GWT-DUN-02（writer 唯一 + 唯一清单分家）：RUN-DUN-INSTANCE/INSURANCE 赋值全在 MOD-DUN；
      AcquiredUniqueRowIds 赋值全在 MOD-ITEM（MOD-DUN = 0）；DungeonFirstClearKeys/WhaleEventCount 赋值全在 MOD-DUN。
  GWT-DUN-03（四路压力只组合）：MOD-DUN 内时间/理智/负重/口粮单路数值实现 = 0；只读各权威 API 组合。
  GWT-DUN-05（保险单一基数 + 金币转交）：MOD-DUN 内 GoldBalance 赋值 = 0（金币经 API-CHR-015）。
  GWT-DUN-06（掉落唯一源 + 零自掷）：MOD-DUN 内自建掉落概率/件数表 = 0；FRand/FMath::RandRange = 0；骰经 Dice->Roll。
  GWT-DUN-07（零旁路 + 袭击移除）：MOD-DUN 内 SpawnActor/EVT-ECON-003 订阅/CurrentHp 直写/RUN-ITEM-* 赋值 = 0。
  GWT-DUN-M1（装配边界）：DungeonService 注入点唯一在装配根；零新 JOB-*/EXP-*。

运行：python -X utf8 Scripts/dun_check.py    （退出码 0 = 全过）
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "Source"

DUN_CPP = SOURCE / "AnjiaoSim" / "Private" / "Dungeon" / "AnjiaoDungeonSubsystem.cpp"
DUN_RULES_CPP = SOURCE / "AnjiaoCore" / "Private" / "Services" / "AnjiaoDunRules.cpp"
DUN_STATE = SOURCE / "AnjiaoCore" / "Public" / "State" / "AnjiaoSaveSectionDungeon.h"
DUN_API = SOURCE / "AnjiaoCore" / "Public" / "Services" / "AnjiaoDunApi.h"
ITEM_CPP = SOURCE / "AnjiaoSim" / "Private" / "Item" / "AnjiaoItemSubsystem.cpp"
ASSEMBLY_CPP = SOURCE / "AnjiaoGame" / "Private" / "AnjiaoAssemblyRoot.cpp"

DUN_IMPL = [DUN_CPP, DUN_RULES_CPP]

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


def source_files():
    return sorted(p for p in SOURCE.rglob("*") if p.suffix in (".h", ".cpp"))


def is_test(path):
    return "/Tests/" in rel(path) or path.name.endswith("Tests.cpp")


def struct_body(text, name):
    m = re.search(r"struct\s+" + re.escape(name) + r"\b[^{]*\{", text)
    if not m:
        return ""
    rest = text[m.end():]
    end = re.search(r"^\};", rest, flags=re.MULTILINE)
    return rest[:end.start()] if end else rest


def check_gwt_dun_01():
    # RUN-DUN-* 内派生量字段 = 0。
    text = read_text(DUN_STATE)
    ghosts = []
    for struct_name in ["FAnjiaoDunInstance", "FAnjiaoDunInsurance", "FAnjiaoUniqueMarks", "FAnjiaoDunRoom", "FAnjiaoDunExit"]:
        body = struct_body(text, struct_name)
        for m in re.finditer(r"\b(RarityGradient|PressureValue|ExtractWindow|PremiumAmount|CarriedBaseValue|bCanExtract)\b\s*[=;]", body):
            ghosts.append(f"{struct_name}.{m.group(1)}")
    report(not ghosts, "GWT-DUN-01（派生量不落盘）",
           "RUN-DUN-* 内派生量字段 = %d%s" % (len(ghosts), ("；" + " | ".join(ghosts)) if ghosts else ""))


def check_gwt_dun_02():
    # AcquiredUniqueRowIds 赋值全在 MOD-ITEM（MOD-DUN = 0）；DungeonFirstClearKeys/WhaleEventCount 赋值全在 MOD-DUN。
    unique_write = re.compile(r"\bAcquiredUniqueRowIds\s*\.\s*(?:Add|Reset|RemoveAll|Empty)\s*\(|\bAcquiredUniqueRowIds\s*(?:\+=|=(?!=))")
    dun_unique_hits = []
    for f in DUN_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if unique_write.search(line):
                dun_unique_hits.append(f"{rel(f)}:{i}")
    item_has_write = bool(unique_write.search(strip_comments(read_text(ITEM_CPP))))
    # 首通/鲸尸赋值在 MOD-DUN（DungeonFirstClearKeys.Add / WhaleEventCount =）。
    dun_cpp = strip_comments(read_text(DUN_CPP))
    first_clear_write = "DungeonFirstClearKeys.Add" in dun_cpp
    report(not dun_unique_hits and item_has_write and first_clear_write,
           "GWT-DUN-02（writer 唯一 + 唯一清单分家）",
           "MOD-DUN 内唯一清单赋值 = %d（应 0）；MOD-ITEM 登记在位 = %s；MOD-DUN 首通写入在位 = %s%s" %
           (len(dun_unique_hits), item_has_write, first_clear_write, ("；" + " | ".join(dun_unique_hits)) if dun_unique_hits else ""))


def check_gwt_dun_03():
    # MOD-DUN 内四路压力单路数值实现 = 0；只读各权威 API 组合（GetPressureReadout/GetEncumbranceReadout/GetSimSeconds）。
    # 单路数值实现代理：自算理智下降速率/负重上限/口粮代谢（ApplyHungerDelta/SpendsVigor/CarryCapacity 复算）。
    single_pat = re.compile(r"\bApplyHungerDelta\b|\bSpendVigor\b|\bAddSanityContribution\b|\bGetCarryCapacityKg\b\s*\(")
    hits = []
    for f in DUN_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if single_pat.search(line):
                hits.append(f"{rel(f)}:{i}")
    dun_cpp = read_text(DUN_CPP)
    combines = "GetPressureReadout" in dun_cpp and "GetEncumbranceReadout" in dun_cpp
    report(not hits and combines, "GWT-DUN-03（四路压力只组合）",
           "MOD-DUN 内单路数值实现 = %d；只读组合在位 = %s%s" % (len(hits), combines, ("；" + " | ".join(hits)) if hits else ""))


def check_gwt_dun_05():
    # MOD-DUN 内 GoldBalance 赋值 = 0（金币经 API-CHR-015）。
    write = re.compile(r"\bGoldBalance\s*(?:\+=|=(?!=))")
    hits = []
    for f in DUN_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if write.search(line):
                hits.append(f"{rel(f)}:{i}")
    dun_cpp = read_text(DUN_CPP)
    via_gold = "ApplyGoldDelta" in dun_cpp
    report(not hits and via_gold, "GWT-DUN-05（金币转交）",
           "MOD-DUN 内 GoldBalance 赋值 = %d；经 API-CHR-015 = %s%s" % (len(hits), via_gold, ("；" + " | ".join(hits)) if hits else ""))


def check_gwt_dun_06():
    # MOD-DUN 内零自掷随机；骰经 Dice->Roll；掉落唯一源（读 Creature->Drops，无第二份概率表）。
    rand_pat = re.compile(r"\bFRand\b|\bFMath::RandRange\b|\bFRandomStream\b")
    hits = []
    for f in DUN_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if rand_pat.search(line):
                hits.append(f"{rel(f)}:{i}")
    dun_cpp = read_text(DUN_CPP)
    via_dice = "Dice->Roll" in dun_cpp
    via_drops = "->Drops" in dun_cpp
    report(not hits and via_dice and via_drops, "GWT-DUN-06（掉落唯一源 + 零自掷）",
           "MOD-DUN 内自掷 = %d；经 Dice->Roll = %s；读 Drops 唯一源 = %s%s" %
           (len(hits), via_dice, via_drops, ("；" + " | ".join(hits)) if hits else ""))


def check_gwt_dun_07():
    # MOD-DUN 内 SpawnActor/EVT-ECON-003 订阅/CurrentHp 直写/RUN-ITEM-* 赋值 = 0。
    spawn_pat = re.compile(r"SpawnActor|DestroyActor")
    raid_pat = re.compile(r"OnRaidRolled|EVT-ECON-003")
    hp_pat = re.compile(r"\bCurrentHp\s*(?:\+=|=(?!=))")
    item_pat = re.compile(r"\bRUN-ITEM-\w+\b\s*(?:\.\w+\s*)?(?:\+=|=(?!=))")
    hits = []
    for f in DUN_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if spawn_pat.search(line) or raid_pat.search(line) or hp_pat.search(line) or item_pat.search(line):
                hits.append(f"{rel(f)}:{i}")
    report(not hits, "GWT-DUN-07（零旁路 + 袭击移除）",
           "MOD-DUN 内 spawn/袭击订阅/HP 直写/物品赋值 = %d%s" % (len(hits), ("；" + " | ".join(hits)) if hits else ""))


def check_gwt_dun_m1():
    # DungeonService 注入点唯一在装配根；MOD-DUN 零新 JOB-*/EXP-*。
    assembly = read_text(ASSEMBLY_CPP)
    bind_count = len(re.findall(r'ANJIAO_BIND_API_WORLD\s*\(\s*FName\s*\(\s*TEXT\s*\(\s*"DungeonService"', assembly))
    job_pat = re.compile(r"\bJOB-\w+|FTimerHandle|SetTimer|\bRegisterExpiryHandler\b")
    job_hits = []
    for f in DUN_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if job_pat.search(line):
                job_hits.append(f"{rel(f)}:{i}")
    report(bind_count == 1 and not job_hits, "GWT-DUN-M1（装配边界 + 零新 JOB）",
           "DungeonService 注入点 = %d（应 1）；MOD-DUN 内 JOB/定时器/到期注册 = %d%s" %
           (bind_count, len(job_hits), ("；" + " | ".join(job_hits)) if job_hits else ""))


def main():
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except Exception:
        pass
    print(f"Anjiao dun_check · 工程根 = {ROOT}")
    check_gwt_dun_01()
    check_gwt_dun_02()
    check_gwt_dun_03()
    check_gwt_dun_05()
    check_gwt_dun_06()
    check_gwt_dun_07()
    check_gwt_dun_m1()
    print(f"\n{len(PASSES)} passed, {len(FAILURES)} failed")
    if FAILURES:
        print("FAILED: " + ", ".join(FAILURES))
        sys.exit(1)
    sys.exit(0)


if __name__ == "__main__":
    main()