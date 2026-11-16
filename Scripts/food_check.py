#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
food_check.py — Anjiao C9 MOD-FOOD 静态机械判据（ADR-S-0026 D-1.4：只复用既有判据、不新编）。

判据来源（静态半；运行时半在 Source/AnjiaoSim/Private/Tests/AnjiaoFoodTests.cpp）：
  GWT-FOOD-01（零新 JOB-*、只投一类到期项）：MOD-FOOD 内 JOB-/FTimerHandle/SetTimer/Tick( = 0；
      不向 RUN-EXPIRY-QUEUE 投非腐坏项（EnqueueExpiry = 0，腐坏经 MOD-ITEM 绑定）；
      RUN-CRAFT-SLOTS/RUN-FOOD-MONOTONY 内 Progress/Remaining/IsBurnt/Factor = 0。
  GWT-FOOD-02（无裸数值）：MOD-FOOD 实现内恢复量/概率/倍率/时长/系数类字面量 = 0。
  GWT-FOOD-03（恢复量单一来源）：MOD-FOOD 内 HungerRecover 之外的恢复量求值式 = 0；
      CraftMult 在料理求值路径上的运行时消费方 = 0。
  GWT-FOOD-04（骰子与伤害唯一入口）：MOD-FOOD 内 FMath::Rand/FRandomStream 与 HP 加减 = 0；
      风险掷骰经 Dice->Roll、毒素经 ApplyDamage 且类型 POISON。
  GWT-FOOD-05（派生量不落盘）：RUN-* 内 FreshnessBand/RemainingRatio/MonotonyFactor/MealValue/SatietyBand/IsBurnt/IsToxic = 0。
  GWT-FOOD-10（增益位零字段）：MOD-FOOD 内 RUN-BUFF-SLOTS/槽位字段/到期清空实现 = 0；增益只转交 BuffRowId。
  GWT-FOOD-M1（装配边界）：MOD-FOOD 内 SpawnActor = 0；FoodService 注入点唯一在装配根。

运行：python -X utf8 Scripts/food_check.py    （退出码 0 = 全过）
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "Source"

FOOD_CPP = SOURCE / "AnjiaoSim" / "Private" / "Food" / "AnjiaoFoodSubsystem.cpp"
FOOD_RULES_CPP = SOURCE / "AnjiaoCore" / "Private" / "Services" / "AnjiaoFoodRules.cpp"
FOOD_STATE = SOURCE / "AnjiaoCore" / "Public" / "State" / "AnjiaoSaveSectionFacility.h"
ASSEMBLY_CPP = SOURCE / "AnjiaoGame" / "Private" / "AnjiaoAssemblyRoot.cpp"

FOOD_IMPL = [FOOD_CPP, FOOD_RULES_CPP]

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


def check_gwt_food_01():
    # MOD-FOOD 内零新 JOB/定时器；不投到期项（腐坏经 MOD-ITEM 绑定）；槽/单调结构无派生字段。
    pat = re.compile(r"\bJOB-\w+|FTimerHandle|SetTimer|\bTick\s*\(|EnqueueExpiry")
    hits = []
    for f in FOOD_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if pat.search(line):
                hits.append(f"{rel(f)}:{i}")
    text = read_text(FOOD_STATE)
    ghosts = []
    for struct_name in ["FAnjiaoCraftSlot", "FAnjiaoMonotonyEntry"]:
        body = struct_body(text, struct_name)
        for m in re.finditer(r"\b(Progress|Remaining|IsBurnt|Factor)\b\s*[=;]", body):
            ghosts.append(f"{struct_name}.{m.group(1)}")
    report(not hits and not ghosts, "GWT-FOOD-01（零新 JOB、只投一类）",
           "MOD-FOOD 内 JOB/定时器/投递命中 = %d；槽/单调派生字段 = %d%s" %
           (len(hits), len(ghosts), ("；" + " | ".join(hits + ghosts)) if (hits or ghosts) else ""))


def check_gwt_food_02():
    # MOD-FOOD 实现内裸数值 = 0（千分比单位元 1000 豁免）。
    pat = re.compile(r"(?<![\w.])(\d{2,})(?![\w.])")
    hits = []
    for f in FOOD_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if "SourceRef" in line or "TEXT(" in line:
                continue
            for m in pat.finditer(line):
                val = int(m.group(1))
                if val in (1000,):
                    continue
                hits.append(f"{rel(f)}:{i}={val}")
    report(not hits, "GWT-FOOD-02（无裸数值）",
           "MOD-FOOD 内裸数值命中 = %d%s" % (len(hits), ("；" + " | ".join(hits)) if hits else ""))


def check_gwt_food_03():
    # MOD-FOOD 内 CraftMult 运行时消费方 = 0（恢复量单一来源 = TYP-FOOD-ROW 两列）。
    craft_mult = []
    for f in FOOD_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if re.search(r"CraftMult", line):
                craft_mult.append(f"{rel(f)}:{i}")
    # 正向：求值直接读 HungerRecover/SanityRecover。
    rules = read_text(FOOD_RULES_CPP)
    reads_cols = "FoodRow.HungerRecover" in rules and "FoodRow.SanityRecover" in rules
    report(not craft_mult and reads_cols, "GWT-FOOD-03（恢复量单一来源）",
           "CraftMult 消费方 = %d；直接读表列在位 = %s%s" %
           (len(craft_mult), reads_cols, ("；" + " | ".join(craft_mult)) if craft_mult else ""))


def check_gwt_food_04():
    # MOD-FOOD 内零自掷随机/零 HP 加减；掷骰经 Roll、毒素经 ApplyDamage（POISON）。
    pat = re.compile(r"FMath::Rand|FRandomStream|\bHP\s*[+\-]=|CurrentHp\s*[+\-]=")
    hits = []
    for f in FOOD_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if pat.search(line):
                hits.append(f"{rel(f)}:{i}")
    cpp = read_text(FOOD_CPP)
    via_dice = "Dice->Roll" in cpp or "->Roll(" in cpp
    via_damage = "ApplyDamage" in cpp and "POISON" in cpp
    report(not hits and via_dice and via_damage, "GWT-FOOD-04（骰子与伤害唯一入口）",
           "MOD-FOOD 内自掷/HP 加减 = %d；经 Roll = %s；经 ApplyDamage(POISON) = %s%s" %
           (len(hits), via_dice, via_damage, ("；" + " | ".join(hits)) if hits else ""))


def check_gwt_food_05():
    # RUN-* 内派生量字段 = 0（鲜度/单调系数/求值/撑胀/焦糊/剧毒）。
    text = read_text(FOOD_STATE)
    ghosts = []
    for struct_name in ["FAnjiaoCraftSlot", "FAnjiaoMonotonyEntry", "FAnjiaoCraftSlots", "FAnjiaoFoodMonotony"]:
        body = struct_body(text, struct_name)
        for m in re.finditer(r"\b(FreshnessBand|RemainingRatio|MonotonyFactor|MealValue|SatietyBand|IsBurnt|IsToxic)\b\s*[=;]", body):
            ghosts.append(f"{struct_name}.{m.group(1)}")
    report(not ghosts, "GWT-FOOD-05（派生量不落盘）",
           "RUN-* 内派生量字段 = %d%s" % (len(ghosts), ("；" + " | ".join(ghosts)) if ghosts else ""))


def check_gwt_food_10():
    # MOD-FOOD 内增益位零字段（RUN-BUFF-SLOTS/槽位/到期清空 = 0）；只转交 BuffRowId。
    pat = re.compile(r"RUN-BUFF-SLOTS|BuffSlots|FAnjiaoBuffEntry|到期清空")
    hits = []
    for f in FOOD_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if pat.search(line):
                hits.append(f"{rel(f)}:{i}")
    cpp = read_text(FOOD_CPP)
    transfer = "BuffRequestSink" in cpp
    report(not hits and transfer, "GWT-FOOD-10（增益位零字段）",
           "MOD-FOOD 内增益位符号 = %d；BuffRowId 转交在位 = %s%s" %
           (len(hits), transfer, ("；" + " | ".join(hits)) if hits else ""))


def check_gwt_food_m1():
    # MOD-FOOD 内 SpawnActor = 0；FoodService 注入点唯一在装配根。
    pat = re.compile(r"SpawnActor|DestroyActor")
    hits = []
    for f in FOOD_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if pat.search(line):
                hits.append(f"{rel(f)}:{i}")
    assembly = read_text(ASSEMBLY_CPP)
    bind_count = len(re.findall(r'ANJIAO_BIND_API_WORLD\s*\(\s*FName\s*\(\s*TEXT\s*\(\s*"FoodService"', assembly))
    report(not hits and bind_count == 1, "GWT-FOOD-M1（装配边界）",
           "MOD-FOOD 内 spawn = %d；FoodService 注入点 = %d（应 1）%s" %
           (len(hits), bind_count, ("；" + " | ".join(hits)) if hits else ""))


def main():
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except Exception:
        pass
    print(f"Anjiao C9 MOD-FOOD 静态判据（工程根 {ROOT}）")
    check_gwt_food_01()
    check_gwt_food_02()
    check_gwt_food_03()
    check_gwt_food_04()
    check_gwt_food_05()
    check_gwt_food_10()
    check_gwt_food_m1()
    print(f"\n合计：{len(PASSES)} 过 / {len(FAILURES)} 败")
    if FAILURES:
        print("未过判据：" + "、".join(FAILURES))
        return 1
    print("MOD-FOOD 静态判据全过。")
    return 0


if __name__ == "__main__":
    sys.exit(main())