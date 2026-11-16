#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
sav_check.py — Anjiao C7 MOD-SAV 静态机械判据（ADR-S-0026 D-1.4：只复用既有判据、不新编）。

判据来源（静态半；运行时半在 Source/AnjiaoSim/Private/Tests/AnjiaoSaveTests.cpp）：
  GWT-SAV-02（版本键唯一）：迁移分派只认 header.SchemaVersion；面级 SchemaVersion 只在盖章/校验分支。
  GWT-SAV-04（槽事实源唯一）：「有哪些槽」存储点只有 RUN-SAVE-INDEX（索引载体）；无第二处槽清单。
  GWT-SAV-05（实时秒隔离）：AnjiaoSim 内 GetRealTimeSeconds/GetTimeSeconds/FTimerManager = 0；
      AnjiaoSave 内实时读点只在计时器一处（DeltaTime 累加，D-6）。
  GWT-SAV-07（派生量零入档）：槽载荷类型图无 AActor 派生类型、无 TObjectPtr<AActor>；
      持久化结构内无档位/合计/上限类派生字段名。
  GWT-SAV-09（迁移纯字段）：Migrate_vN_to_vN+1 体内无随机入口/结算入口/写盘/EVT 发布。
  GWT-SCHEMA-04（派生量零入档）：槽载荷无派生量字段；发号器/DrawsUsed 在档（运行时半验逐字相等）。
  GWT-SCHEMA-05（设置载体分工）：RUN-SETTINGS 无画质字段；设置不在迁移链；槽内无键位/音量字段。
  GWT-SCHEMA-06（零第二事实源）：槽内字段名与 FAnjiao* UPROPERTY 名一致（零重命名，抽样核对）。
  GWT-SCHEMA-08（无数据库无 SQL）：全工程 grep CREATE TABLE/SQLite/sqlite3 = 0；存档只经 USaveGame。
  GWT-WRITE-04（红线扫描）：AnjiaoSave 内无 HP/压力/耐久/金币赋值点；无 FRand/FMath::RandRange。

运行：python -X utf8 Scripts/sav_check.py    （退出码 0 = 全过）
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "Source"

SAVE_DIR = SOURCE / "AnjiaoSave"
SAVE_SUBSYSTEM_CPP = SAVE_DIR / "Private" / "AnjiaoSaveSubsystem.cpp"
SAVE_MIGRATION_CPP = SAVE_DIR / "Private" / "AnjiaoSaveMigration.cpp"
SAVE_FILE_CPP = SAVE_DIR / "Private" / "AnjiaoSaveFile.cpp"
SLOT_HEADER = SOURCE / "AnjiaoCore" / "Public" / "State" / "AnjiaoSaveSlot.h"
SAVE_STATE_HEADER = SOURCE / "AnjiaoCore" / "Public" / "State" / "AnjiaoSaveState.h"
SETTINGS_HEADER = SAVE_STATE_HEADER  # RUN-SETTINGS 在 AnjiaoSaveState.h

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


def save_files():
    return sorted(p for p in SAVE_DIR.rglob("*") if p.suffix in (".h", ".cpp"))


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


# ---------------------------------------------------------------- GWT-SAV-02（版本键唯一）

def check_gwt_sav_02():
    # 迁移分派只认 header.SchemaVersion：MigrateToCurrent 的 switch 用 FromVersion（来自 header）。
    mig = strip_comments(read_text(SAVE_MIGRATION_CPP))
    # 分派入口存在且按版本号 switch。
    has_dispatch = "MigrateToCurrent" in mig and re.search(r"switch\s*\(\s*V\s*\)", mig)
    # 面级 SchemaVersion 只在盖章（= V / = 数字）出现，不参与分派（无 if (Slot.X.SchemaVersion) 选函数）。
    dispatch_by_section = re.search(r"if\s*\([^)]*\.SchemaVersion[^)]*\)\s*\{[^}]*Migrate_v", mig)
    report(bool(has_dispatch) and not dispatch_by_section, "GWT-SAV-02（版本键唯一）",
           "迁移分派按 header 版本 switch = %s；按面版本选函数 = %s（18 处副本只盖章/校验）" %
           (bool(has_dispatch), bool(dispatch_by_section)))


# ---------------------------------------------------------------- GWT-SAV-04（槽事实源唯一）

def check_gwt_sav_04():
    # 「有哪些槽」存储点只有索引载体（UAnjiaoSaveIndexGame.Index / FAnjiaoSaveIndex）。
    # 全工程搜 TArray<FAnjiaoSaveIndexEntry> 的存储成员（UPROPERTY），只准在索引结构内。
    holders = []
    for f in source_files():
        if is_test(f):
            continue
        text = read_text(f)
        for m in re.finditer(r"UPROPERTY\([^)]*\)\s*\n\s*TArray<FAnjiaoSaveIndexEntry>\s+(\w+)", text):
            holders.append(f"{rel(f)}:{m.group(1)}")
    # 只允许 FAnjiaoSaveIndex.Slots 一处（索引载体）。
    ok = len(holders) == 1 and holders[0].endswith("AnjiaoSaveState.h:Slots")
    report(ok, "GWT-SAV-04（槽事实源唯一）",
           "槽清单存储点 = %d %s（唯一 = RUN-SAVE-INDEX.Slots）" % (len(holders), holders))


# ---------------------------------------------------------------- GWT-SAV-05（实时秒隔离）

def check_gwt_sav_05():
    # AnjiaoSim 内实时读点 = 0（沿用 ARC-TICK D-3）。
    sim_pat = re.compile(r"\bGetRealTimeSeconds\b|\bGetTimeSeconds\b|\bFTimerManager\b")
    sim_hits = []
    for f in source_files():
        if "AnjiaoSim" not in rel(f) or is_test(f):
            continue
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if sim_pat.search(line):
                sim_hits.append(f"{rel(f)}:{i}")
    # AnjiaoSave 内实时读点只在计时器一处（Tick 的 DeltaTime 累加，D-6）。
    save_realtime = []
    for f in save_files():
        if is_test(f):
            continue
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if re.search(r"\bGetRealTimeSeconds\b|\bGetTimeSeconds\b|\bFTimerManager\b|\bFDateTime::Now\b|\bFPlatformTime\b", line):
                save_realtime.append(f"{rel(f)}:{i}")
    # Save 的 Tick 用 DeltaTime（实时帧间隔）是 D-6 唯一实时读点；上面 grep 不命中 DeltaTime（它是参数）。
    # 校验计时器存在且只产请求（RealtimeAccumulatorSeconds += DeltaTime）。
    sub = strip_comments(read_text(SAVE_SUBSYSTEM_CPP))
    timer_present = "RealtimeAccumulatorSeconds += DeltaTime" in sub
    report(not sim_hits and not save_realtime and timer_present, "GWT-SAV-05（实时秒隔离）",
           "AnjiaoSim 实时读点 = %d；AnjiaoSave 实时 API 读点 = %d；计时器 DeltaTime 累加在位 = %s（D-6 唯一实时读点）" %
           (len(sim_hits), len(save_realtime), timer_present) +
           (("；" + " | ".join(sim_hits + save_realtime)) if (sim_hits or save_realtime) else ""))


# ---------------------------------------------------------------- GWT-SAV-07 / GWT-SCHEMA-04（派生量零入档）

def check_derived_zero():
    # 槽载荷类型图无 AActor 派生类型 / TObjectPtr<AActor>。
    actor_hits = []
    state_dir = SOURCE / "AnjiaoCore" / "Public" / "State"
    for f in state_dir.glob("AnjiaoSave*.h"):
        text = strip_comments(read_text(f))
        if re.search(r"\bAActor\b|\bTObjectPtr\s*<\s*AActor|TSubclassOf\s*<\s*AActor", text):
            actor_hits.append(rel(f))
    # 持久化结构内派生量字段名（档位/合计/上限/剩余比例/战斗态等）。
    derived_names = ["MaxHp", "AcTotal", "WeightTotal", "CarriedKg", "CwTotal", "WpTotal", "ScTotal",
                     "DuraBand", "EncBand", "PressureBand", "CombatState", "ActionLockState",
                     "ConcentrationState", "RemainingRatio", "LevelCap", "XpToNext"]
    derived_hits = []
    for f in state_dir.glob("AnjiaoSave*.h"):
        text = read_text(f)
        for name in derived_names:
            # 只计 UPROPERTY 字段声明（非注释/非函数）。
            if re.search(r"UPROPERTY\([^)]*\)\s*\n\s*[\w:<>,\s]+?\b" + name + r"\b\s*[=;]", text):
                derived_hits.append(f"{rel(f)}:{name}")
    report(not actor_hits and not derived_hits, "GWT-SAV-07 / GWT-SCHEMA-04（派生量零入档）",
           "槽载荷 AActor 类型 = %d；派生量字段 = %d%s（发号器/DrawsUsed 在档，运行时半验逐字相等）" %
           (len(actor_hits), len(derived_hits),
            ("；" + " | ".join(actor_hits + derived_hits)) if (actor_hits or derived_hits) else ""))


# ---------------------------------------------------------------- GWT-SAV-09（迁移纯字段）

def check_gwt_sav_09():
    mig = strip_comments(read_text(SAVE_MIGRATION_CPP))
    # 迁移体内禁：随机入口/结算入口/写盘/EVT 发布。
    forbidden = {
        "随机入口": r"\bRoll\s*\(|\bFRand\b|\bFMath::RandRange\b|API-CHT-DIE",
        "结算入口": r"API-\w+-DAILY|ApplyDamage|DailySettlement|SettleTo",
        "写盘": r"\bFlush\s*\(|WriteSlotAtomic|SaveGameToSlot",
        "EVT 发布": r"\.Broadcast\s*\(",
    }
    hits = []
    for label, pat in forbidden.items():
        for i, line in enumerate(mig.splitlines(), 1):
            if re.search(pat, line):
                hits.append(f"{label}@{i}")
    report(not hits, "GWT-SAV-09（迁移纯字段操作）",
           "迁移体内随机/结算/写盘/EVT 命中 = %d%s（只字段级增删改 + 盖章）" %
           (len(hits), ("；" + " | ".join(hits)) if hits else ""))


# ---------------------------------------------------------------- GWT-SCHEMA-05（设置载体分工）

def check_gwt_schema_05():
    settings = struct_body(read_text(SETTINGS_HEADER), "FAnjiaoSettings")
    # ① RUN-SETTINGS 无画质字段。
    quality = re.search(r"\b(Quality|Resolution|GraphicsQuality|ScreenPercentage|ViewDistance)\w*\s*[=;]", settings)
    # ② 设置不在迁移链（迁移 cpp 无 Settings 字样）。
    mig = strip_comments(read_text(SAVE_MIGRATION_CPP))
    settings_in_mig = "Settings" in mig or "FAnjiaoSettings" in mig
    # ③ 槽内无键位/音量字段（槽聚合头无 MasterVolume/KeyOverrides）。
    slot = read_text(SLOT_HEADER)
    slot_has_settings = re.search(r"\b(MasterVolume|KeyOverrides|UiPrefs)\b", strip_comments(slot))
    report(not quality and not settings_in_mig and not slot_has_settings, "GWT-SCHEMA-05（设置载体分工）",
           "设置面画质字段 = %s；设置在迁移链 = %s；槽内键位/音量 = %s（画质走引擎设置，设置独立文件不进迁移链）" %
           (bool(quality), settings_in_mig, bool(slot_has_settings)))


# ---------------------------------------------------------------- GWT-SCHEMA-08（无数据库无 SQL）

def check_gwt_schema_08():
    pat = re.compile(r"\bCREATE\s+TABLE\b|\bSQLite\b|\bsqlite3\b", re.IGNORECASE)
    hits = []
    for f in source_files():
        if is_test(f):
            continue
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if pat.search(line):
                hits.append(f"{rel(f)}:{i}")
    # 存档只经 USaveGame（载体存在）。
    carrier = "public USaveGame" in read_text(SAVE_DIR / "Public" / "AnjiaoSaveFile.h")
    report(not hits and carrier, "GWT-SCHEMA-08（无数据库无 SQL）",
           "CREATE TABLE/SQLite/sqlite3 命中 = %d；USaveGame 载体在位 = %s%s" %
           (len(hits), carrier, ("；" + " | ".join(hits)) if hits else ""))


# ---------------------------------------------------------------- GWT-WRITE-04（红线扫描）

def check_gwt_write_04():
    # AnjiaoSave 内无 HP/压力/耐久/金币的业务赋值点（D-1：只搬运面，零业务写入）。
    # 排除迁移文件：Migrate_vN_to_vN+1 补声明零值（GoldBalance=0/HitDiceSpent=0）是 15 §2.4 的合法
    # 字段级动作（D-3 三件套），非业务写入；其纯度由 GWT-SAV-09 单独管（判据词避撞，同 C6 教训）。
    biz_write = re.compile(
        r"\.\s*(CurrentHp|CurrentValues|CurrentDura|GoldBalance|HitDiceSpent|RegenAccumulators)\s*(?:\+=|=(?!=))")
    biz_hits = []
    rand_hits = []
    for f in save_files():
        if is_test(f) or f == SAVE_MIGRATION_CPP:
            continue
        text = strip_comments(read_text(f))
        for i, line in enumerate(text.splitlines(), 1):
            if biz_write.search(line):
                biz_hits.append(f"{rel(f)}:{i}")
            if re.search(r"\bFRand\b|\bFMath::RandRange\b|\bFRandomStream\b", line):
                rand_hits.append(f"{rel(f)}:{i}")
    report(not biz_hits and not rand_hits, "GWT-WRITE-04（红线扫描）",
           "AnjiaoSave 业务赋值点 = %d（迁移补零值除外，归 GWT-SAV-09）；随机命中 = %d%s" %
           (len(biz_hits), len(rand_hits),
            ("；" + " | ".join(biz_hits + rand_hits)) if (biz_hits or rand_hits) else ""))


# ---------------------------------------------------------------- GWT-SCHEMA-06（字段名零重命名，抽样）

def check_gwt_schema_06():
    # 槽聚合头的字段名与权威分册一致（抽样核对关键字段名存在）。
    slot = read_text(SLOT_HEADER)
    expected = ["Clock", "ExpiryQueue", "CharacterAttributes", "Pressures", "RngStreams",
                "ItemInstances", "Inventory", "Equipped", "Spoilage", "ItemPresets",
                "FacilityInstances", "WorldState", "EcoPopulation", "ClsProgression",
                "InpActionGate", "SpellSlots", "BuffSlots", "EconRelation", "UniqueMarks",
                "DunInstance", "DunInsurance"]
    missing = [name for name in expected if not re.search(r"\b" + name + r"\s*;", slot)]
    report(not missing, "GWT-SCHEMA-06（字段名零重命名·抽样）",
           "槽聚合 21 面字段名缺失 = %d%s（与权威分册 FAnjiao* 名一致）" %
           (len(missing), ("；" + " | ".join(missing)) if missing else ""))


def main():
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except Exception:
        pass
    print(f"Anjiao sav_check · 工程根 = {ROOT}")
    check_gwt_sav_02()
    check_gwt_sav_04()
    check_gwt_sav_05()
    check_derived_zero()
    check_gwt_sav_09()
    check_gwt_schema_05()
    check_gwt_schema_08()
    check_gwt_write_04()
    check_gwt_schema_06()
    print(f"\n合计：{len(PASSES)} 过 / {len(FAILURES)} 败")
    if FAILURES:
        print("未过判据：" + ", ".join(FAILURES))
        return 1
    print("MOD-SAV 静态判据全过（运行时半见 AnjiaoSaveTests.cpp；GWT-SAV-01~11 + GWT-BOOT/LOAD/WRITE + GWT-SCHEMA 为 C7 收工判据）")
    return 0


if __name__ == "__main__":
    sys.exit(main())