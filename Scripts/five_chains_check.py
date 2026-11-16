#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
five_chains_check.py — Anjiao C12 五链贯通静态机械判据（ADR-S-0026 D-1.4：只复用既有判据、不新编）。

判据来源（静态半；运行时半在 Source/AnjiaoSim/Private/Tests/AnjiaoFiveChainsTests.cpp）：
  GWT-FIVE-CHAINS-01（五链齐备）：五条基础链各有实现宿主与判据测试文件。
  GWT-FIVE-CHAINS-02（无悬空 caller）：原标"caller 归 B15"的入口均已写实——
      API-CLS-011 ResetFeatureUses（休息链调用）/ API-MGC-005 长休批量 RecoverAllSlotsLongRest（休息链调用）/
      API-CHR-015 创建注入 ApplyGoldDelta（创建链调用）/ API-CLS-005 创建选风格 SelectFightingStyle（创建链调用）。
  ③ 采集链：API-ECO-GATHER 经 API-INP-001 起锁 → 产出经 API-ITEM-001 入包（三段签名齐备）。
  ④ 战斗链：SEQ-ATTACK A1~A8（ResolveAttack 实现 + 击杀后果 OnCreatureKilled/GrantXp 直调）。

运行：python -X utf8 Scripts/five_chains_check.py    （退出码 0 = 全过）
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "Source"

CHAR_CPP = SOURCE / "AnjiaoSim" / "Private" / "Character" / "AnjiaoCharacterComponent.cpp"
SESSION_CPP = SOURCE / "AnjiaoGame" / "Private" / "AnjiaoGameSession.cpp"
MGC_CPP = SOURCE / "AnjiaoSim" / "Private" / "Magic" / "AnjiaoMagicSubsystem.cpp"
PROG_CPP = SOURCE / "AnjiaoSim" / "Private" / "Progression" / "AnjiaoProgressionComponent.cpp"
ECO_CPP = SOURCE / "AnjiaoSim" / "Private" / "Eco/AnjiaoEcoSubsystem.cpp"
COMBAT_CPP = SOURCE / "AnjiaoSim" / "Private" / "Combat" / "AnjiaoCombatSubsystem.cpp"
ITEM_CPP = SOURCE / "AnjiaoSim" / "Private" / "Item" / "AnjiaoItemSubsystem.cpp"
GATE_CPP = SOURCE / "AnjiaoSim" / "Private" / "Input" / "AnjiaoActionGateSubsystem.cpp"
SAVE_CPP = SOURCE / "AnjiaoSave" / "Private" / "AnjiaoSaveSubsystem.cpp"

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


def check_gwt_five_chains_01():
    # 五链各有实现宿主 + 判据测试文件。
    chains = {
        "① 进游戏": (SAVE_CPP, "LoadSlot"),
        "② 建角色": (SESSION_CPP, "RunCreateChain"),
        "③ 采集": (ECO_CPP, "Gather"),
        "④ 战斗": (COMBAT_CPP, "ResolveAttack"),
        "⑤ 存档": (SAVE_CPP, "WriteSlotInternal"),
    }
    missing = []
    for name, (path, symbol) in chains.items():
        if symbol not in read_text(path):
            missing.append(name)
    # 判据测试文件存在。
    test_files = [
        SOURCE / "AnjiaoSim" / "Private" / "Tests" / "AnjiaoCreateTests.cpp",
        SOURCE / "AnjiaoSim" / "Private" / "Tests" / "AnjiaoRestTests.cpp",
        SOURCE / "AnjiaoSim" / "Private" / "Tests" / "AnjiaoFiveChainsTests.cpp",
        SOURCE / "AnjiaoGame" / "Private" / "Tests" / "AnjiaoUiTests.cpp",
    ]
    missing_tests = [rel(p) for p in test_files if not p.exists()]
    report(not missing and not missing_tests, "GWT-FIVE-CHAINS-01（五链齐备）",
           "缺实现宿主 = %s；缺判据测试 = %s" %
           (missing if missing else "无", missing_tests if missing_tests else "无"))


def check_gwt_five_chains_02():
    # 原"caller 归 B15"入口均已写实（生产调用方存在，非仅测试）。
    char = read_text(CHAR_CPP)
    session = read_text(SESSION_CPP)
    # API-CLS-011 ResetFeatureUses：休息链经 ResetFeatureUsesFn 接缝调用（装配根注入 Prog->ResetFeatureUses）。
    rest_reset = "ResetFeatureUsesFn" in char and "ResetFeatureUses" in session
    # API-MGC-005 长休批量 RecoverAllSlotsLongRest：休息链经 LongRestSlotRecoveryFn 接缝调用。
    rest_slot = "LongRestSlotRecoveryFn" in char and "RecoverAllSlotsLongRest" in session
    # API-CHR-015 创建注入 ApplyGoldDelta：创建链调用。
    create_gold = "ApplyGoldDelta" in session and "CREATE-GOLD" in session
    # API-CLS-005 创建选风格 SelectFightingStyle：创建链调用。
    create_style = "SelectFightingStyle" in session
    report(rest_reset and rest_slot and create_gold and create_style,
           "GWT-FIVE-CHAINS-02（无悬空 caller）",
           "休息链 ResetFeatureUses caller = %s；长休批量 caller = %s；创建金币注入 caller = %s；创建选风格 caller = %s" %
           (rest_reset, rest_slot, create_gold, create_style))


def check_gather_chain():
    # ③ 采集链：API-ECO-GATHER 产出入包经 API-ITEM-001；门控起锁 API-INP-001。
    eco = read_text(ECO_CPP)
    gate = read_text(GATE_CPP)
    item = read_text(ITEM_CPP)
    gather_acquire = "AcquireItem" in eco
    gate_begin = "BeginAction" in gate
    item_acquire = "AcquireItem" in item
    report(gather_acquire and gate_begin and item_acquire, "③ 采集链三段签名齐备",
           "ECO 产出入包 = %s；门控起锁 = %s；ITEM 入包 = %s" % (gather_acquire, gate_begin, item_acquire))


def check_attack_chain():
    # ④ 战斗链：ResolveAttack 实现 + 击杀后果直调（OnCreatureKilled/GrantXp 在五链测试与 Game 会话）。
    combat = read_text(COMBAT_CPP)
    eco = read_text(ECO_CPP)
    prog = read_text(PROG_CPP)
    resolve = "ResolveAttack" in combat
    kill_eco = "OnCreatureKilled" in eco
    kill_xp = "GrantXp" in prog
    report(resolve and kill_eco and kill_xp, "④ 战斗链 A1~A8 齐备",
           "ResolveAttack = %s；击杀生态后果 = %s；击杀经验 = %s" % (resolve, kill_eco, kill_xp))


def main():
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except Exception:
        pass
    print(f"Anjiao five_chains_check · 工程根 = {ROOT}")
    check_gwt_five_chains_01()
    check_gwt_five_chains_02()
    check_gather_chain()
    check_attack_chain()
    print(f"\n{len(PASSES)} passed, {len(FAILURES)} failed")
    if FAILURES:
        print("FAILED: " + ", ".join(FAILURES))
        sys.exit(1)
    sys.exit(0)


if __name__ == "__main__":
    main()
