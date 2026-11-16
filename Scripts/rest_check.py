#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
rest_check.py — Anjiao C12 休息链静态机械判据（ADR-S-0026 D-1.4：只复用既有判据、不新编）。

判据来源（静态半；运行时半在 Source/AnjiaoSim/Private/Tests/AnjiaoRestTests.cpp）：
  GWT-REST-06（清零单路径 + 零新节拍）：休息链内对增益/专注清空入口直调 = 0（沿用 MGC 订阅）；
      休息链新增 JOB-*/EXP-* = 0；链内 API-SAV-002 Flush = 0；API-CHT-DIE/FRand = 0。
  I-R1（零新节拍零自建结算）：休息链内 FTimerHandle/SetTimer 周期结算 = 0。
  I-R3（零 HP 直写零随机）：休息链内 CurrentHp 赋值 = 0；FRand/API-CHT-DIE = 0。
  I-R5（清零分工不越界）：休息链只直调 ResetFeatureUses + RecoverAllSlotsLongRest；
      增益/专注清空（ClearAllBuffs/ClearConcentration）直调 = 0。
  I-R7（链内不写盘）：休息链内 Flush = 0。

运行：python -X utf8 Scripts/rest_check.py    （退出码 0 = 全过）
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "Source"

CHAR_CPP = SOURCE / "AnjiaoSim" / "Private" / "Character" / "AnjiaoCharacterComponent.cpp"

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


def rest_body():
    # 提取 RequestRest 函数体。
    text = strip_comments(read_text(CHAR_CPP))
    m = re.search(r"FAnjiaoRestOutcome\s+UAnjiaoCharacterComponent::RequestRest\s*\([^)]*\)\s*\{", text)
    if not m:
        return ""
    rest = text[m.end():]
    depth = 1
    end = 0
    for i, ch in enumerate(rest):
        if ch == '{':
            depth += 1
        elif ch == '}':
            depth -= 1
            if depth == 0:
                end = i
                break
    return rest[:end]


def check_gwt_rest_06():
    body = rest_body()
    # 增益/专注清空直调 = 0（沿用 MGC 对 EVT-CHR-002 的订阅）。
    clear_direct = len(re.findall(r"ClearAllBuffs|ClearConcentration|RevokeBuff\s*\(", body))
    # 新增 JOB/EXP = 0。
    job_hits = len(re.findall(r"\bJOB-\w+|EnqueueExpiry|RegisterExpiryHandler", body))
    # 链内 Flush = 0。
    flush_hits = len(re.findall(r"->Flush\s*\(", body))
    # 零随机。
    rand_hits = len(re.findall(r"\bFRand\b|\bFMath::RandRange\b|API-CHT-DIE|->Roll\(", body))
    report(clear_direct == 0 and job_hits == 0 and flush_hits == 0 and rand_hits == 0,
           "GWT-REST-06（清零单路径 + 零新节拍）",
           "增益/专注清空直调 = %d；JOB/EXP = %d；Flush = %d；随机 = %d" %
           (clear_direct, job_hits, flush_hits, rand_hits))


def check_i_r1():
    body = rest_body()
    timer_hits = len(re.findall(r"FTimerHandle|SetTimer", body))
    report(timer_hits == 0, "I-R1（零新节拍零自建结算）",
           "休息链内定时器周期结算 = %d（恢复经 API-WRL-008 快进 + JOB-PRESSURE-TICK）" % timer_hits)


def check_i_r3():
    body = rest_body()
    hp_write = len(re.findall(r"\bCurrentHp\s*(?:\+=|=(?!=))", body))
    rand_hits = len(re.findall(r"\bFRand\b|\bFMath::RandRange\b|API-CHT-DIE|->Roll\(", body))
    report(hp_write == 0 and rand_hits == 0, "I-R3（零 HP 直写零随机）",
           "休息链内 CurrentHp 直写 = %d；随机 = %d（HP 经治疗侧 HealSink，生命骰固定值不掷骰）" % (hp_write, rand_hits))


def check_i_r5():
    body = rest_body()
    # 只直调 ResetFeatureUses + RecoverAllSlotsLongRest（经接缝）；增益/专注清空不直调。
    via_reset = "ResetFeatureUsesFn" in body
    via_slot = "LongRestSlotRecoveryFn" in body
    clear_direct = len(re.findall(r"ClearAllBuffs|ClearConcentration|RevokeBuff\s*\(", body))
    report(via_reset and via_slot and clear_direct == 0, "I-R5（清零分工不越界）",
           "经 ResetFeatureUses 接缝 = %s；经长休批量接缝 = %s；增益/专注清空直调 = %d" %
           (via_reset, via_slot, clear_direct))


def check_i_r7():
    body = rest_body()
    flush_hits = len(re.findall(r"->Flush\s*\(", body))
    report(flush_hits == 0, "I-R7（链内不写盘）",
           "休息链内 Flush = %d（写盘经 RestSaveRequestFn 链尾帧边界）" % flush_hits)


def main():
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except Exception:
        pass
    print(f"Anjiao rest_check · 工程根 = {ROOT}")
    check_gwt_rest_06()
    check_i_r1()
    check_i_r3()
    check_i_r5()
    check_i_r7()
    print(f"\n{len(PASSES)} passed, {len(FAILURES)} failed")
    if FAILURES:
        print("FAILED: " + ", ".join(FAILURES))
        sys.exit(1)
    sys.exit(0)


if __name__ == "__main__":
    main()
