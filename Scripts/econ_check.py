#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
econ_check.py — Anjiao C11 MOD-ECON 静态机械判据（ADR-S-0026 D-1.4：只复用既有判据、不新编）。

判据来源（静态半；运行时半在 Source/AnjiaoSim/Private/Tests/AnjiaoEconomyTests.cpp）：
  GWT-ECON-01（定价单函数）：全工程定价公式（UnitPriceOf 实现）唯一一处（AnjiaoEconRules.cpp）；
      买/卖/黑市三口径同函数，无第二处定价实现。
  GWT-ECON-04（零裸数值）：MOD-ECON 实现内需求层系数（÷25/6折/÷2/×0.65/8%/×1.5 等）字面量 = 0（一律走 PRICE-* 行）。
  GWT-ECON-05（袭击唯一掷骰/零自掷）：MOD-ECON 内 FRand/FMath::RandRange/FRandomStream = 0；骰经 Dice->Roll。
  GWT-ECON-07（后果只转交）：MOD-ECON 内 RUN-FACILITY-*/RUN-ITEM-*/RUN-CHT-VITALS 赋值 = 0；库存经 API-ITEM-001/002。
  GWT-ECON-08（金币单一账本）：全工程 GoldBalance 赋值点唯一（API-CHR-015 组件写入口）；MOD-ECON 内零金币字段。
  GWT-ECON-03（派生量零落盘）：经济状态头无 ScaleTier/PayMultiplier/RaidProbability/QuotaCap/BillAmount 落盘字段。
  🧊 冻结面零代码（ADR-S-0019 D-1）：MOD-ECON 内 JOB-RAID-ROLL/收税/好感/限购/任务符号 = 0；
      EVT-ECON-001/002/003 发布点 = 0；API-ECON-003~007/DAILY 实现 = 0。
  GWT-ECON-M1（装配边界）：MOD-ECON 内 SpawnActor = 0；EconomyService 注入点唯一在装配根。

运行：python -X utf8 Scripts/econ_check.py    （退出码 0 = 全过）
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "Source"

ECON_CPP = SOURCE / "AnjiaoSim" / "Private" / "Economy" / "AnjiaoEconomySubsystem.cpp"
ECON_RULES_CPP = SOURCE / "AnjiaoCore" / "Private" / "Services" / "AnjiaoEconRules.cpp"
ECON_STATE = SOURCE / "AnjiaoCore" / "Public" / "State" / "AnjiaoEconomyState.h"
ECON_API = SOURCE / "AnjiaoCore" / "Public" / "Services" / "AnjiaoEconApi.h"
ASSEMBLY_CPP = SOURCE / "AnjiaoGame" / "Private" / "AnjiaoAssemblyRoot.cpp"
CHAR_CPP = SOURCE / "AnjiaoSim" / "Private" / "Character" / "AnjiaoCharacterComponent.cpp"

ECON_IMPL = [ECON_CPP, ECON_RULES_CPP]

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


def check_gwt_econ_01():
    # 定价公式实现唯一一处（AnjiaoEconRules.cpp 的 UnitPriceOf）；他处无第二套买/卖/黑市定价。
    impl_sites = []
    for f in source_files():
        if is_test(f):
            continue
        text = strip_comments(read_text(f))
        # 定价求值体定义（double ... UnitPriceOf(...) {）只准在 EconRules。
        if re.search(r"double\s+\w*::?UnitPriceOf\s*\([^)]*\)\s*\{", text) or \
           re.search(r"double\s+UnitPriceOf\s*\([^)]*\)\s*\{", text):
            impl_sites.append(rel(f))
    ok = len(impl_sites) == 1 and impl_sites[0].endswith("AnjiaoEconRules.cpp")
    report(ok, "GWT-ECON-01（定价单函数）",
           "定价求值体实现点 = %d %s（唯一 = AnjiaoEconRules.cpp）" % (len(impl_sites), impl_sites))


def check_gwt_econ_04():
    # MOD-ECON 实现内需求层系数字面量 = 0（千分比单位元 1000 与 d100 面数 100 豁免）。
    # 需求层系数：25（÷25 斜率）/600（6折）/500（÷2）/650（×0.65）/80（8%）/1500（×1.5）/3000（×3）。
    pat = re.compile(r"(?<![\w.])(25|600|500|650|80|1500|3000)(?![\w.])")
    hits = []
    for f in ECON_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if "SourceRef" in line or "TEXT(" in line:
                continue
            for m in pat.finditer(line):
                hits.append(f"{rel(f)}:{i}={m.group(1)}")
    report(not hits, "GWT-ECON-04（零裸数值）",
           "MOD-ECON 内需求层系数命中 = %d%s（一律走 PRICE-* 行）" % (len(hits), ("；" + " | ".join(hits)) if hits else ""))


def check_gwt_econ_05():
    # MOD-ECON 内零自掷随机；骰经 Dice->Roll。
    pat = re.compile(r"\bFRand\b|\bFMath::RandRange\b|\bFRandomStream\b")
    hits = []
    for f in ECON_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if pat.search(line):
                hits.append(f"{rel(f)}:{i}")
    cpp = read_text(ECON_CPP)
    via_dice = "Dice->Roll" in cpp
    report(not hits and via_dice, "GWT-ECON-05（骰子唯一入口）",
           "MOD-ECON 内自掷 = %d；经 Dice->Roll = %s%s" % (len(hits), via_dice, ("；" + " | ".join(hits)) if hits else ""))


def check_gwt_econ_07():
    # MOD-ECON 内 RUN-FACILITY-*/RUN-ITEM-*/RUN-CHT-VITALS 赋值 = 0；库存经 API-ITEM-001/002。
    pat = re.compile(r"\b(RUN-FACILITY-\w+|RUN-ITEM-\w+|RUN-CHT-VITALS)\b\s*(?:\.\w+\s*)?(?:\+=|=(?!=))")
    hits = []
    for f in ECON_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if pat.search(line):
                hits.append(f"{rel(f)}:{i}")
    cpp = read_text(ECON_CPP)
    via_item = "AcquireItem" in cpp and "RemoveItem" in cpp
    report(not hits and via_item, "GWT-ECON-07（后果只转交）",
           "MOD-ECON 内 RUN 赋值 = %d；经 API-ITEM-001/002 = %s%s" % (len(hits), via_item, ("；" + " | ".join(hits)) if hits else ""))


def check_gwt_econ_08():
    # 全工程 GoldBalance 赋值点唯一（组件 ApplyGoldDelta）；MOD-ECON 内零金币字段赋值。
    write = re.compile(r"\bGoldBalance\s*(?:\+=|=(?!=))")
    sites = []
    for f in source_files():
        # 只扫 .cpp 业务赋值点；头文件字段声明的默认初始化器（GoldBalance = 0.0）不是写入（GWT-ECON-08）。
        if is_test(f) or f.suffix != ".cpp":
            continue
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if write.search(line):
                sites.append(f"{rel(f)}:{i}")
    # 唯一写入口在角色组件（迁移补零值在 AnjiaoSaveMigration.cpp 是合法字段级动作，排除）。
    biz_sites = [s for s in sites if "AnjiaoSaveMigration" not in s]
    ok = len(biz_sites) == 1 and biz_sites[0].endswith("AnjiaoCharacterComponent.cpp:" + biz_sites[0].split(":")[-1])
    econ_gold = []
    for f in ECON_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if write.search(line):
                econ_gold.append(f"{rel(f)}:{i}")
    report(ok and not econ_gold, "GWT-ECON-08（金币单一账本）",
           "GoldBalance 业务赋值点 = %d %s（唯一 = API-CHR-015）；MOD-ECON 内金币赋值 = %d" %
           (len(biz_sites), biz_sites, len(econ_gold)))


def check_gwt_econ_03():
    # 经济状态头无派生量落盘字段（ScaleTier/PayMultiplier/RaidProbability/QuotaCap/BillAmount）。
    text = read_text(ECON_STATE)
    ghosts = []
    for name in ["ScaleTier", "PayMultiplier", "RaidProbability", "QuotaCap", "BillAmount", "bCanRaid"]:
        if re.search(r"UPROPERTY\([^)]*\)\s*\n\s*[\w:<>,\s]+?\b" + name + r"\b\s*[=;]", text):
            ghosts.append(name)
    report(not ghosts, "GWT-ECON-03（派生量零落盘）",
           "经济状态头派生量字段 = %d%s" % (len(ghosts), ("；" + " | ".join(ghosts)) if ghosts else ""))


def check_frozen_zero():
    # 🧊 冻结面零代码（ADR-S-0019 D-1）：MOD-ECON 内冻结符号 = 0；EVT-ECON-001/002/003 发布 = 0。
    frozen_pat = re.compile(r"JOB-RAID-ROLL|PayProtection|GetRelationReadout|GetRaidReadout|ResolveInquiry|"
                            r"ApplyFactionTaskReward|OnRelationChanged|OnBillGenerated|OnRaidRolled|"
                            r"RelationTier\s*\+\+|QuotaUsed\s*\+\+|ArrearsPeriods\s*\+\+")
    hits = []
    for f in ECON_IMPL + [ECON_API]:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if frozen_pat.search(line):
                hits.append(f"{rel(f)}:{i}")
    report(not hits, "🧊 冻结面零代码（ADR-S-0019）",
           "MOD-ECON 内冻结符号（收税/袭击/好感/限购/任务）= %d%s" % (len(hits), ("；" + " | ".join(hits)) if hits else ""))


def check_gwt_econ_m1():
    # MOD-ECON 内 SpawnActor = 0；EconomyService 注入点唯一在装配根。
    pat = re.compile(r"SpawnActor|DestroyActor")
    hits = []
    for f in ECON_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if pat.search(line):
                hits.append(f"{rel(f)}:{i}")
    assembly = read_text(ASSEMBLY_CPP)
    bind_count = len(re.findall(r'ANJIAO_BIND_API_PROCESS\s*\(\s*FName\s*\(\s*TEXT\s*\(\s*"EconomyService"', assembly))
    report(not hits and bind_count == 1, "GWT-ECON-M1（装配边界）",
           "MOD-ECON 内 spawn = %d；EconomyService 注入点 = %d（应 1）%s" %
           (len(hits), bind_count, ("；" + " | ".join(hits)) if hits else ""))


def main():
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except Exception:
        pass
    print(f"Anjiao econ_check · 工程根 = {ROOT}")
    check_gwt_econ_01()
    check_gwt_econ_04()
    check_gwt_econ_05()
    check_gwt_econ_07()
    check_gwt_econ_08()
    check_gwt_econ_03()
    check_frozen_zero()
    check_gwt_econ_m1()
    print(f"\n{len(PASSES)} passed, {len(FAILURES)} failed")
    if FAILURES:
        print("FAILED: " + ", ".join(FAILURES))
        sys.exit(1)
    sys.exit(0)


if __name__ == "__main__":
    main()