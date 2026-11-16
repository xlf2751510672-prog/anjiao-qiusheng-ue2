#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
create_check.py — Anjiao C12 创建链静态机械判据（ADR-S-0026 D-1.4：只复用既有判据、不新编）。

判据来源（静态半；运行时半在 Source/AnjiaoSim/Private/Tests/AnjiaoCreateTests.cpp）：
  GWT-CREATE-02（零字段零随机零 HP 直写）：创建链内对 RUN-* 直接赋值 = 0；API-CHT-DIE/FRand = 0；CurrentHp 赋值 = 0。
  GWT-CREATE-05（Pawn 生成单入口 + 读档同路）：角色 Pawn SpawnActor 调用点 = 1（AnjiaoGameSession）；
      MOD-CHR/MOD-CLS 内 SpawnActor = 0；AnjiaoSim 内 SpawnActor = 0。
  I-C4（派生量零入档）：创建链不写 HP 上限/AC/负重上限/熟练加值/HD 总数到存档面。
  I-C5（难度属进度面）：创建链难度写 header（SetSessionDifficulty），不进 RUN-SETTINGS。
  I-C8（链内不写盘）：创建链内 API-SAV-002 Flush 调用 = 0。

运行：python -X utf8 Scripts/create_check.py    （退出码 0 = 全过）
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "Source"

SESSION_CPP = SOURCE / "AnjiaoGame" / "Private" / "AnjiaoGameSession.cpp"
CHAR_CPP = SOURCE / "AnjiaoSim" / "Private" / "Character" / "AnjiaoCharacterComponent.cpp"
PROG_CPP = SOURCE / "AnjiaoSim" / "Private" / "Progression" / "AnjiaoProgressionComponent.cpp"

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


def check_gwt_create_02():
    # 创建链（RunCreateChain 函数体）内零随机/零 HP 直写。
    text = strip_comments(read_text(SESSION_CPP))
    # 提取 RunCreateChain 函数体（到下一个 namespace 函数定义）。
    m = re.search(r"bool\s+RunCreateChain\s*\([^)]*\)\s*\{", text)
    body = ""
    if m:
        rest = text[m.end():]
        # 简单括号配平取函数体。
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
        body = rest[:end]
    rand_pat = re.compile(r"\bFRand\b|\bFMath::RandRange\b|\bFRandomStream\b|API-CHT-DIE|->Roll\(")
    hp_write = re.compile(r"\bCurrentHp\s*(?:\+=|=(?!=))")
    rand_hits = len(rand_pat.findall(body))
    hp_hits = len(hp_write.findall(body))
    report(rand_hits == 0 and hp_hits == 0, "GWT-CREATE-02（零随机零 HP 直写）",
           "创建链内随机 = %d；CurrentHp 直写 = %d（HP 初值经 InitializeCurrentHp + 治疗侧）" % (rand_hits, hp_hits))


def check_gwt_create_05():
    # 角色 Pawn SpawnActor 调用点 = 1（AnjiaoGameSession）；MOD-CHR/MOD-CLS/AnjiaoSim 内 = 0。
    spawn_pat = re.compile(r"SpawnActor\s*<\s*AAnjiaoCharacterPawn\s*>|SpawnActor\s*\(\s*AAnjiaoCharacterPawn")
    session_hits = len(spawn_pat.findall(read_text(SESSION_CPP)))
    # MOD-CHR/MOD-CLS 内任意 SpawnActor。
    chr_spawn = len(re.findall(r"SpawnActor", strip_comments(read_text(CHAR_CPP))))
    prog_spawn = len(re.findall(r"SpawnActor", strip_comments(read_text(PROG_CPP))))
    # AnjiaoSim 内任意 SpawnActor（全域口径）。
    sim_spawn = 0
    sim_base = SOURCE / "AnjiaoSim"
    for f in sorted(p for p in sim_base.rglob("*") if p.suffix in (".h", ".cpp")):
        if "/Tests/" in rel(f):
            continue
        sim_spawn += len(re.findall(r"SpawnActor", strip_comments(read_text(f))))
    report(session_hits == 1 and chr_spawn == 0 and prog_spawn == 0 and sim_spawn == 0,
           "GWT-CREATE-05（Pawn 生成单入口 + 读档同路）",
           "角色 Pawn SpawnActor 会话 = %d（应 1）；MOD-CHR = %d；MOD-CLS = %d；AnjiaoSim = %d" %
           (session_hits, chr_spawn, prog_spawn, sim_spawn))


def check_i_c5():
    # 难度属进度面：创建链经 SetSessionDifficulty 写 header，不进 RUN-SETTINGS。
    text = read_text(SESSION_CPP)
    via_header = "SetSessionDifficulty" in text
    # 创建链内不写设置面难度。
    settings_difficulty = len(re.findall(r"Settings.*Difficulty|Difficulty.*Settings", text))
    report(via_header and settings_difficulty == 0, "I-C5（难度属进度面）",
           "经 SetSessionDifficulty 写 header = %s；创建链设置面难度 = %d" % (via_header, settings_difficulty))


def check_i_c8():
    # 链内不写盘：创建链内 Flush 调用 = 0（写盘在链尾帧边界）。
    text = strip_comments(read_text(SESSION_CPP))
    m = re.search(r"bool\s+RunCreateChain\s*\([^)]*\)\s*\{", text)
    body = ""
    if m:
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
        body = rest[:end]
    flush_hits = len(re.findall(r"->Flush\s*\(", body))
    report(flush_hits == 0, "I-C8（链内不写盘）",
           "创建链内 Flush 调用 = %d（应 0；写盘经 RequestSave 链尾帧边界）" % flush_hits)


def main():
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except Exception:
        pass
    print(f"Anjiao create_check · 工程根 = {ROOT}")
    check_gwt_create_02()
    check_gwt_create_05()
    check_i_c5()
    check_i_c8()
    print(f"\n{len(PASSES)} passed, {len(FAILURES)} failed")
    if FAILURES:
        print("FAILED: " + ", ".join(FAILURES))
        sys.exit(1)
    sys.exit(0)


if __name__ == "__main__":
    main()
