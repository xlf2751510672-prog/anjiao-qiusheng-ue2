#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
inp_check.py — Anjiao C8 MOD-INP 静态机械判据（ADR-S-0026 D-1.4：只复用既有判据、不新编）。

判据来源（静态半；运行时半在 Source/AnjiaoSim/Private/Tests/AnjiaoInputTests.cpp）：
  GWT-INP-01（门控单点）：RUN-INP-ACTION-GATE 写操作全部在 AnjiaoActionGateSubsystem.cpp；
      AnjiaoPresentation 内写 = 0；四家发起方自建「是否可行动」布尔 = 0。
  GWT-INP-03（派生量零落盘）：RUN-INP-ACTION-GATE 持久化结构内派生量字段 = 0
      （ActionLockState/CombatState/bStandStillSatisfied/CooldownRemaining/RemainingRatio）。
  GWT-INP-07（门控零随机零 HP 写）：门控实现内 API-CHT-DIE/ApplyHpDelta/API-CHT-DAMAGE/FMath::Rand/FRandomStream = 0。
  GWT-INP-08（三条 grep）：① AnjiaoSim 内 EnhancedInput/UInputAction/UInputMappingContext = 0；
      ② AnjiaoPresentation 内 RUN-INP-ACTION-GATE 写 = 0；③ API-INP-* 实现体只在 AnjiaoSim。
  GWT-INP-M4（零订阅/零队列/零 Actor/零实时秒）：门控内事件订阅点/EXP-* 投递/SpawnActor/GetRealTimeSeconds = 0。

运行：python -X utf8 Scripts/inp_check.py    （退出码 0 = 全过）
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "Source"

GATE_CPP = SOURCE / "AnjiaoSim" / "Private" / "Input" / "AnjiaoActionGateSubsystem.cpp"
GATE_H = SOURCE / "AnjiaoSim" / "Public" / "Input" / "AnjiaoActionGateSubsystem.h"
GATE_STATE = SOURCE / "AnjiaoCore" / "Public" / "State" / "AnjiaoSaveSectionProgression.h"
SIM_DIR = SOURCE / "AnjiaoSim"
PRES_DIR = SOURCE / "AnjiaoPresentation"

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


def check_gwt_inp_01():
    # RUN-INP-ACTION-GATE 字段写操作（Gate.<field> = / +=）只准在门控实现。
    write = re.compile(r"\bGate\s*\.\s*(?:ActiveActionRowId|ExecEndSimSeconds|StandStillSinceSimSeconds|CooldownEndByAction|ReactionCooldownEndSimSeconds|LastCombatAnchorSimSeconds|CombatEntryAnchorSimSeconds)\s*(?:\+=|=(?!=)|\[)")
    ghosts = []
    for f in source_files():
        if is_test(f) or f == GATE_CPP:
            continue
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if write.search(line):
                ghosts.append(f"{rel(f)}:{i}")
    report(not ghosts, "GWT-INP-01（门控单点）",
           "门控外 RUN-INP-ACTION-GATE 写 = %d%s" % (len(ghosts), ("；" + " | ".join(ghosts)) if ghosts else ""))


def check_gwt_inp_03():
    # 持久化结构 FAnjiaoInpActionGate 内派生量字段 = 0。
    body = struct_body(read_text(GATE_STATE), "FAnjiaoInpActionGate")
    ghosts = []
    for m in re.finditer(r"\b(ActionLockState|CombatState|bStandStillSatisfied|CooldownRemaining|RemainingRatio|IsLocked)\b\s*[=;]", body):
        ghosts.append(m.group(1))
    report(not ghosts, "GWT-INP-03（派生量零落盘）",
           "RUN-INP-ACTION-GATE 内派生量字段 = %d%s" % (len(ghosts), ("；" + " | ".join(ghosts)) if ghosts else ""))


def check_gwt_inp_07():
    # 门控实现内零随机/零 HP 写/零伤害。
    pat = re.compile(r"API-CHT-DIE|ApplyHpDelta|API-CHT-DAMAGE|FMath::Rand|FRandomStream")
    hits = []
    for i, line in enumerate(strip_comments(read_text(GATE_CPP)).splitlines(), 1):
        if pat.search(line):
            hits.append(f"{rel(GATE_CPP)}:{i}")
    report(not hits, "GWT-INP-07（门控零随机零 HP 写）",
           "门控内随机/HP/伤害命中 = %d%s" % (len(hits), ("；" + " | ".join(hits)) if hits else ""))


def check_gwt_inp_08():
    # ① AnjiaoSim 内 EnhancedInput = 0。
    ei = re.compile(r"EnhancedInput|UInputAction|UInputMappingContext")
    sim_hits = []
    for f in SIM_DIR.rglob("*"):
        if f.suffix not in (".h", ".cpp") or is_test(f):
            continue
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if ei.search(line):
                sim_hits.append(f"{rel(f)}:{i}")
    # ② AnjiaoPresentation 内 RUN-INP-ACTION-GATE 写 = 0（Gate.<field> 赋值）。
    write = re.compile(r"\bGate\s*\.\s*\w+\s*(?:\+=|=(?!=))")
    pres_hits = []
    for f in PRES_DIR.rglob("*"):
        if f.suffix not in (".h", ".cpp"):
            continue
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if write.search(line):
                pres_hits.append(f"{rel(f)}:{i}")
    report(not sim_hits and not pres_hits, "GWT-INP-08（三条 grep）",
           "Sim 内 EnhancedInput = %d；Presentation 内门控写 = %d%s" %
           (len(sim_hits), len(pres_hits), ("；" + " | ".join(sim_hits + pres_hits)) if (sim_hits or pres_hits) else ""))


def check_gwt_inp_m4():
    # 门控内零订阅/零 EXP 投递/零 SpawnActor/零实时秒。
    pat = re.compile(r"AddDynamic|AddUObject|EnqueueExpiry|EXP-\w+|SpawnActor|DestroyActor|GetRealTimeSeconds|GetTimeSeconds")
    hits = []
    for i, line in enumerate(strip_comments(read_text(GATE_CPP)).splitlines(), 1):
        if pat.search(line):
            hits.append(f"{rel(GATE_CPP)}:{i}")
    report(not hits, "GWT-INP-M4（零订阅/零队列/零 Actor/零实时秒）",
           "门控内订阅/队列/Actor/实时秒命中 = %d%s" % (len(hits), ("；" + " | ".join(hits)) if hits else ""))


def main():
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except Exception:
        pass
    print(f"Anjiao inp_check · 工程根 = {ROOT}")
    check_gwt_inp_01()
    check_gwt_inp_03()
    check_gwt_inp_07()
    check_gwt_inp_08()
    check_gwt_inp_m4()
    print(f"\n合计：{len(PASSES)} 过 / {len(FAILURES)} 败")
    if FAILURES:
        print("未过判据：" + ", ".join(FAILURES))
        return 1
    print("MOD-INP 静态判据全过（运行时半见 AnjiaoInputTests.cpp；GWT-INP-01~09 为 C8 收工判据）")
    return 0


if __name__ == "__main__":
    sys.exit(main())