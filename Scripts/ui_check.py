#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
ui_check.py — Anjiao C12 MOD-UI 静态机械判据（ADR-S-0026 D-1.4：只复用既有判据、不新编）。

判据来源（静态半；运行时半在 Source/AnjiaoGame/Private/Tests/AnjiaoUiTests.cpp）：
  GWT-UI-01（纯只读、零反向调用）：MOD-UI 内对进度 RUN-* 赋值 = 0；SpawnActor/DestroyActor = 0；
      AnjiaoSim 内对 MOD-UI/UMG 调用 = 0；MOD-UI 内战斗态自判 = 0。
  GWT-UI-02（意图载荷零数值）：八条意图载荷无秒数/保费/惩罚/比例/点购消耗/HP 预览字段。
  GWT-UI-05（存档按钮单来源）：存档按钮亮灭只读 API-SAV-007；MOD-UI 内脱战计时器 = 0。
  GWT-UI-07（设置与进度分离）：RUN-SETTINGS 在迁移链出现 = 0；设置内 Difficulty = 0；进度槽内键位/音量 = 0。
  GWT-UI-08（冻结面板零渲染）：MOD-UI 内 EVT-ECON-001~003 订阅 = 0。
  GWT-UI-M1（表现层物理边界）：AnjiaoSim 依赖不含 UMG/Slate；MOD-UI 零 SpawnActor。
  GWT-UI-M2（设置面与进度面不混）：同 GWT-UI-07。
  GWT-UI-M3（零节拍零队列）：MOD-UI 内 JOB-/到期投递 = 0。
  GWT-UI-M4（冻结面板零渲染 + 战斗态单来源）：同 GWT-UI-08 + 脱战计时器 = 0。

运行：python -X utf8 Scripts/ui_check.py    （退出码 0 = 全过）
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "Source"

UI_SERVICE = SOURCE / "AnjiaoPresentation" / "Private" / "AnjiaoUiService.cpp"
UI_SERVICE_H = SOURCE / "AnjiaoPresentation" / "Public" / "AnjiaoUiService.h"
SETTINGS_SERVICE = SOURCE / "AnjiaoPresentation" / "Private" / "AnjiaoSettingsService.cpp"
HUD_WIDGET = SOURCE / "AnjiaoPresentation" / "Private" / "AnjiaoHudWidget.cpp"
MENU_WIDGET = SOURCE / "AnjiaoPresentation" / "Private" / "AnjiaoMenuWidget.cpp"
UI_STATE = SOURCE / "AnjiaoCore" / "Public" / "State" / "AnjiaoUiState.h"
UI_API = SOURCE / "AnjiaoCore" / "Public" / "Services" / "AnjiaoUiApi.h"
SAVE_STATE = SOURCE / "AnjiaoCore" / "Public" / "State" / "AnjiaoSaveState.h"
SAVE_MIGRATION = SOURCE / "AnjiaoSave" / "Private" / "AnjiaoSaveMigration.cpp"
SIM_BUILD = SOURCE / "AnjiaoSim" / "AnjiaoSim.Build.cs"

UI_IMPL = [UI_SERVICE, SETTINGS_SERVICE, HUD_WIDGET, MENU_WIDGET]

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


def ui_files():
    # MOD-UI 范围 = C12 UI 文件（UiService/SettingsService/HudWidget/MenuWidget + Core UI 契约）。
    # 设施视觉组件（AnjiaoFacilityVisualComponent）属 C9 MOD-BLD 表现层，非 MOD-UI（其 SpawnActor 是设施灰盒权威）。
    files = [
        SOURCE / "AnjiaoPresentation" / "Public" / "AnjiaoUiService.h",
        SOURCE / "AnjiaoPresentation" / "Private" / "AnjiaoUiService.cpp",
        SOURCE / "AnjiaoPresentation" / "Public" / "AnjiaoSettingsService.h",
        SOURCE / "AnjiaoPresentation" / "Private" / "AnjiaoSettingsService.cpp",
        SOURCE / "AnjiaoPresentation" / "Public" / "AnjiaoHudWidget.h",
        SOURCE / "AnjiaoPresentation" / "Private" / "AnjiaoHudWidget.cpp",
        SOURCE / "AnjiaoPresentation" / "Public" / "AnjiaoMenuWidget.h",
        SOURCE / "AnjiaoPresentation" / "Private" / "AnjiaoMenuWidget.cpp",
        SOURCE / "AnjiaoCore" / "Public" / "State" / "AnjiaoUiState.h",
        SOURCE / "AnjiaoCore" / "Public" / "Services" / "AnjiaoUiApi.h",
        SOURCE / "AnjiaoCore" / "Public" / "Data" / "AnjiaoUiEnums.h",
    ]
    return [p for p in files if p.exists()]


def check_gwt_ui_01():
    # MOD-UI 内对进度 RUN-* 赋值 = 0；SpawnActor/DestroyActor = 0；战斗态自判 = 0。
    run_write = re.compile(r"\bRUN-(?!SETTINGS)\w+\b\s*(?:\.\w+\s*)?(?:\+=|=(?!=))")
    spawn_pat = re.compile(r"SpawnActor|DestroyActor")
    # 战斗态自判代理：自造脱战计时（最近 N 秒没攻击）；只读 API-SAV-007/API-INP-005 不算。
    combat_self = re.compile(r"LastAttackTime|SecondsSinceAttack|脱战计时|RecentAttack")
    hits = []
    for f in ui_files():
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if run_write.search(line) or spawn_pat.search(line) or combat_self.search(line):
                hits.append(f"{rel(f)}:{i}")
    # AnjiaoSim 内对 UMG/UiService 调用 = 0（反向调用）。
    sim_reverse = []
    sim_base = SOURCE / "AnjiaoSim"
    rev_pat = re.compile(r"AnjiaoUiService|UserWidget|UAnjiaoHudWidget|UAnjiaoMenuWidget")
    for f in sorted(p for p in sim_base.rglob("*") if p.suffix in (".h", ".cpp")):
        if "/Tests/" in rel(f):
            continue
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if rev_pat.search(line):
                sim_reverse.append(f"{rel(f)}:{i}")
    report(not hits and not sim_reverse, "GWT-UI-01（纯只读、零反向调用）",
           "MOD-UI 内 RUN-* 写/spawn/战斗自判 = %d；Sim 反向调用 UI = %d%s" %
           (len(hits), len(sim_reverse), ("；" + " | ".join(hits + sim_reverse)) if (hits or sim_reverse) else ""))


def check_gwt_ui_02():
    # 八条意图载荷无秒数/保费/惩罚/比例/点购消耗/HP 预览/判定结论字段。
    text = read_text(UI_STATE)
    forbidden = re.compile(r"\b(Seconds|Duration|Premium|Penalty|Ratio|Percent|Cost|HpPreview|AcPreview|bAllowed|Result|Outcome)\b\s*[=;]")
    hits = []
    for i, line in enumerate(strip_comments(text).splitlines(), 1):
        if forbidden.search(line):
            hits.append(f"{rel(UI_STATE)}:{i}")
    report(not hits, "GWT-UI-02（意图载荷零数值）",
           "意图载荷禁用字段命中 = %d%s" % (len(hits), ("；" + " | ".join(hits)) if hits else ""))


def check_gwt_ui_05():
    # 存档按钮亮灭只读 API-SAV-007；MOD-UI 内脱战计时器 = 0。
    ui_cpp = read_text(UI_SERVICE)
    via_sav007 = "CanSaveNow" in ui_cpp
    timer_pat = re.compile(r"FTimerHandle|SetTimer|LastAttackTime|SecondsSinceAttack")
    hits = []
    for f in ui_files():
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if timer_pat.search(line):
                hits.append(f"{rel(f)}:{i}")
    report(via_sav007 and not hits, "GWT-UI-05（存档按钮单来源）",
           "经 API-SAV-007 = %s；脱战计时器命中 = %d%s" %
           (via_sav007, len(hits), ("；" + " | ".join(hits)) if hits else ""))


def check_gwt_ui_07():
    # RUN-SETTINGS 在迁移链出现 = 0；设置内 Difficulty = 0；进度槽内键位/音量 = 0。
    mig = strip_comments(read_text(SAVE_MIGRATION))
    settings_in_mig = len(re.findall(r"RUN-SETTINGS|FAnjiaoSettings|SettingsVersion", mig))
    save_state = read_text(SAVE_STATE)
    # 设置结构体内 Difficulty 字段（FAnjiaoSettings 块内）。
    m = re.search(r"struct\s+FAnjiaoSettings\b[^{]*\{(.*?)\n\};", save_state, re.DOTALL)
    settings_body = m.group(1) if m else ""
    difficulty_in_settings = len(re.findall(r"\bDifficulty\b", settings_body))
    # 进度槽（FAnjiaoSaveSlot）内键位/音量字段。
    slot_text = read_text(SOURCE / "AnjiaoCore" / "Public" / "State" / "AnjiaoSaveSlot.h")
    keyvol_in_slot = len(re.findall(r"\b(KeyOverrides|MasterVolume|KeyBinding|UiPrefs)\b", slot_text))
    report(settings_in_mig == 0 and difficulty_in_settings == 0 and keyvol_in_slot == 0,
           "GWT-UI-07（设置与进度分离）",
           "RUN-SETTINGS 进迁移链 = %d；设置内 Difficulty = %d；进度槽内键位/音量 = %d" %
           (settings_in_mig, difficulty_in_settings, keyvol_in_slot))


def check_gwt_ui_08():
    # MOD-UI 内 EVT-ECON-001~003 订阅 = 0（冻结面板零渲染）。
    econ_pat = re.compile(r"EVT-ECON-001|EVT-ECON-002|EVT-ECON-003|OnRaidRolled|OnRelationChanged|OnBillIssued")
    hits = []
    for f in ui_files():
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if econ_pat.search(line):
                hits.append(f"{rel(f)}:{i}")
    report(not hits, "GWT-UI-08（冻结面板零渲染）",
           "MOD-UI 内冻结经济事件订阅 = %d%s" % (len(hits), ("；" + " | ".join(hits)) if hits else ""))


def check_gwt_ui_m1():
    # AnjiaoSim 依赖不含 UMG/Slate/SlateCore；MOD-UI 零 SpawnActor。
    build = read_text(SIM_BUILD)
    deps = set(re.findall(r'"([^"]+)"', build))
    bad = deps & {"UMG", "Slate", "SlateCore"}
    spawn_pat = re.compile(r"SpawnActor|DestroyActor")
    spawn_hits = []
    for f in ui_files():
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if spawn_pat.search(line):
                spawn_hits.append(f"{rel(f)}:{i}")
    report(not bad and not spawn_hits, "GWT-UI-M1（表现层物理边界）",
           "AnjiaoSim 禁项依赖 = %s；MOD-UI spawn = %d%s" %
           (sorted(bad) if bad else "无", len(spawn_hits), ("；" + " | ".join(spawn_hits)) if spawn_hits else ""))


def check_gwt_ui_m3():
    # MOD-UI 内 JOB-/到期投递 = 0（事件驱动刷新，零节拍零队列）。
    job_pat = re.compile(r"\bJOB-\w+|EnqueueExpiry|RegisterExpiryHandler|FTimerHandle|SetTimer")
    hits = []
    for f in ui_files():
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if job_pat.search(line):
                hits.append(f"{rel(f)}:{i}")
    report(not hits, "GWT-UI-M3（零节拍零队列）",
           "MOD-UI 内 JOB/到期/定时器 = %d%s" % (len(hits), ("；" + " | ".join(hits)) if hits else ""))


def check_gwt_ui_m4():
    # 冻结面板零渲染 + 战斗态单来源（同 08 + 脱战计时器）。
    econ_pat = re.compile(r"EVT-ECON-001|EVT-ECON-002|EVT-ECON-003")
    timer_pat = re.compile(r"LastAttackTime|SecondsSinceAttack|脱战计时")
    hits = []
    for f in ui_files():
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if econ_pat.search(line) or timer_pat.search(line):
                hits.append(f"{rel(f)}:{i}")
    report(not hits, "GWT-UI-M4（冻结面板零渲染 + 战斗态单来源）",
           "MOD-UI 内冻结事件/脱战计时 = %d%s" % (len(hits), ("；" + " | ".join(hits)) if hits else ""))


def main():
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except Exception:
        pass
    print(f"Anjiao ui_check · 工程根 = {ROOT}")
    check_gwt_ui_01()
    check_gwt_ui_02()
    check_gwt_ui_05()
    check_gwt_ui_07()
    check_gwt_ui_08()
    check_gwt_ui_m1()
    check_gwt_ui_m3()
    check_gwt_ui_m4()
    print(f"\n{len(PASSES)} passed, {len(FAILURES)} failed")
    if FAILURES:
        print("FAILED: " + ", ".join(FAILURES))
        sys.exit(1)
    sys.exit(0)


if __name__ == "__main__":
    main()
