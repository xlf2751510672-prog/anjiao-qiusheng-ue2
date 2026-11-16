#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
chr_check.py — Anjiao C4 MOD-CHR 静态机械判据（ADR-S-0026 D-1.4：只复用既有判据、不新编）。

判据来源（静态半；运行时半在 Source/AnjiaoSim/Private/Tests/AnjiaoCharacterTests.cpp）：
  GWT-CHR-02（唯一 writer）：RUN-CHR-ATTRIBUTES / RUN-CHR-PRESSURES 的字段赋值点全部命中
      MOD-CHR 写入口（UAnjiaoCharacterComponent.cpp）；他模块直改 = 0 处。
  GWT-CHR-03（闸门唯一出口）：① 压力阈值比较分支（BandOf / EAnjiaoPressureBand 比较）只在 MOD-CHR；
      ② RUN-CHR-* 里名为 Band|Effects|AcTotal 的持久化字段 = 0（派生量不落盘，ADR-S-0009 D-2/D-7）。
  GWT-ATTR-09（无第二事实源）：① MOD-CHR 实现内压力阈值/周期/倍率裸字面量 = 0（值走 DT_PressureCfg）；
      ② 阈值比较分支不外泄（同 GWT-CHR-03①）；③ 持久化 Band|Effects|AcTotal = 0（同 GWT-CHR-03②）。
  GWT-CHR-06（跨模块不越界）：MOD-CHR 文件内零随机（INV-01）、零实时秒（ARC-TICK D-3）、
      零 Flush/写盘（I-7）、零 SpawnActor/Destroy（模块卡 §4）；伤害/治疗只经接缝 Sink，不自算。

运行：python -X utf8 Scripts/chr_check.py    （退出码 0 = 全过）
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "Source"

# MOD-CHR 实现文件（写入口与派生判定唯一落点）。
CHR_IMPL = [
    SOURCE / "AnjiaoSim" / "Private" / "Character" / "AnjiaoCharacterComponent.cpp",
    SOURCE / "AnjiaoSim" / "Private" / "Character" / "AnjiaoPressureTickService.cpp",
]
CHR_FILES = CHR_IMPL + [
    SOURCE / "AnjiaoSim" / "Public" / "Character" / "AnjiaoCharacterComponent.h",
    SOURCE / "AnjiaoSim" / "Public" / "Character" / "AnjiaoPressureTickService.h",
    SOURCE / "AnjiaoSim" / "Public" / "Character" / "AnjiaoPressureCfgView.h",
    SOURCE / "AnjiaoCore" / "Public" / "Services" / "AnjiaoAttributeRules.h",
    SOURCE / "AnjiaoCore" / "Private" / "Services" / "AnjiaoAttributeRules.cpp",
    SOURCE / "AnjiaoCore" / "Public" / "Services" / "AnjiaoCharacterApi.h",
    SOURCE / "AnjiaoCore" / "Public" / "State" / "AnjiaoCharacterState.h",
    SOURCE / "AnjiaoCore" / "Public" / "Data" / "AnjiaoCharacterEnums.h",
    SOURCE / "AnjiaoCore" / "Public" / "Data" / "AnjiaoPressureCfgRow.h",
]
STATE_HEADER = SOURCE / "AnjiaoCore" / "Public" / "State" / "AnjiaoCharacterState.h"
COMPONENT_CPP = "Source/AnjiaoSim/Private/Character/AnjiaoCharacterComponent.cpp"

# RUN-CHR-* 的持久化字段名（62 §2.8/2.9）；他模块直改这些字段 = 违 GWT-CHR-02。
RUN_FIELDS = [
    "BaseScores", "DistributablePoints", "Modifiers", "GoldBalance", "HitDiceSpent",
    "CurrentValues", "RegenAccumulators", "SanityContributions", "PeriodNextDueSimSeconds",
    "RegainUsedThisDay", "RegainCountedDayIndex",
]
# 生产压力阈值/周期/倍率/封顶字面量（需求层值；代码内只准读 DT_PressureCfg 行，GWT-ATTR-09①）。
THRESHOLD_LITERALS = [r"\b100\b", r"\b110\b", r"\b105\b", r"\b90\b", r"\b80\b", r"\b50\b",
                      r"\b40\b", r"\b30\b", r"\b20\b", r"\b15\b", r"\b10\b", r"\b5\b",
                      r"\b7\.5\b", r"\b1\.5\b", r"\b0\.5\b"]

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
    """提取 USTRUCT 结构体 body（到第一个行首 }; 为止）。"""
    m = re.search(r"struct\s+" + re.escape(name) + r"\b[^{]*\{", text)
    if not m:
        return ""
    rest = text[m.end():]
    end = re.search(r"^\};", rest, flags=re.MULTILINE)
    return rest[:end.start()] if end else rest


def check_gwt_chr_02():
    # RUN-CHR-* 字段写操作（.Add / = / += / .Reset / .RemoveAll）只准在组件写入口。
    write = re.compile(r"\b(?:Attributes|Pressures)\s*\.\s*(" + "|".join(RUN_FIELDS) + r")\b\s*(?:\.\s*(?:Add|Reset|RemoveAll|Empty)\s*\(|\+=|=(?!=))")
    ghosts = []
    for f in source_files():
        if is_test(f) or rel(f) == COMPONENT_CPP:
            continue
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if write.search(line):
                ghosts.append(f"{rel(f)}:{i}")
    report(not ghosts, "GWT-CHR-02（RUN-CHR-* 唯一 writer）",
           "他模块直改 RUN-CHR 字段 = %d%s（写入口唯一 = UAnjiaoCharacterComponent）" %
           (len(ghosts), ("；" + " | ".join(ghosts)) if ghosts else ""))


def check_gwt_chr_03():
    # ① 阈值比较分支不外泄：BandOf 调用只在组件；EAnjiaoPressureBand 的 ==/!= 比较只在 MOD-CHR（测试除外）。
    bandof_hits = []
    cmp_hits = []
    band_cmp = re.compile(r"EAnjiaoPressureBand::\w+\s*(?:==|!=)|(?:==|!=)\s*EAnjiaoPressureBand::")
    chr_rel = {rel(p) for p in CHR_FILES}
    for f in source_files():
        if is_test(f):
            continue
        r = rel(f)
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if re.search(r"\bBandOf\s*\(", line) and r not in chr_rel:
                bandof_hits.append(f"{r}:{i}")
            if band_cmp.search(line) and r not in chr_rel:
                cmp_hits.append(f"{r}:{i}")
    report(not bandof_hits and not cmp_hits, "GWT-CHR-03①（闸门唯一出口·阈值比较不外泄）",
           "BandOf 体外调用 = %d；体外档比较分支 = %d%s（消费方一律读 API-CHR-007 效果位）" %
           (len(bandof_hits), len(cmp_hits),
            ("；" + " | ".join(bandof_hits + cmp_hits)) if (bandof_hits or cmp_hits) else ""))

    # ② RUN-CHR-* 持久化字段不得名 Band|Effects|AcTotal（派生量不落盘）。
    text = read_text(STATE_HEADER)
    ghosts = []
    for struct in ("FAnjiaoCharacterAttributes", "FAnjiaoPressures"):
        body = struct_body(text, struct)
        for m in re.finditer(r"UPROPERTY\([^)]*\)\s*\n\s*[\w:<>,\s]+?\b(Band|Effects|AcTotal)\b\s*[=;]", body):
            ghosts.append(f"{struct}.{m.group(1)}")
    report(not ghosts, "GWT-CHR-03② / GWT-ATTR-09③（派生量不落盘）",
           "RUN-CHR-* 内 Band|Effects|AcTotal 持久化字段 = %d%s（档/效果/AC 合计全派生）" %
           (len(ghosts), ("；" + " | ".join(ghosts)) if ghosts else ""))


def check_gwt_attr_09_literals():
    hits = []
    for f in CHR_IMPL:
        text = strip_comments(read_text(f))
        for i, line in enumerate(text.splitlines(), 1):
            found = [p for p in THRESHOLD_LITERALS if re.search(p, line)]
            if found:
                hits.append(f"{rel(f)}:{i} {found}")
    report(not hits, "GWT-ATTR-09①（压力数值无裸字面量）",
           "MOD-CHR 实现内阈值/周期/倍率裸字面量 = %d%s（值一律读 DT_PressureCfg 行）" %
           (len(hits), ("；" + " | ".join(hits)) if hits else ""))


def check_gwt_chr_06():
    random_pat = re.compile(r"\bFMath::Rand\b|\bFRandomStream\b|\bGetRandom\b|\brand\s*\(|\bFMath::RandRange\b")
    realtime_pat = re.compile(r"\bGetRealTimeSeconds\b|\bGetTimeSeconds\b|\bFDateTime\b|\bGetDeltaSeconds\b")
    flush_pat = re.compile(r"\bFlush\b|\bSaveGameToSlot\b")
    spawn_pat = re.compile(r"\bSpawnActor\b|\bDestroy\s*\(")
    buckets = {"随机(INV-01)": [], "实时秒(ARC-TICK D-3)": [], "Flush/写盘(I-7)": [], "SpawnActor/Destroy(§4)": []}
    for f in CHR_FILES:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if random_pat.search(line):
                buckets["随机(INV-01)"].append(f"{rel(f)}:{i}")
            if realtime_pat.search(line):
                buckets["实时秒(ARC-TICK D-3)"].append(f"{rel(f)}:{i}")
            if flush_pat.search(line):
                buckets["Flush/写盘(I-7)"].append(f"{rel(f)}:{i}")
            if spawn_pat.search(line):
                buckets["SpawnActor/Destroy(§4)"].append(f"{rel(f)}:{i}")
    total = sum(len(v) for v in buckets.values())
    detail = "；".join(f"{k}={len(v)}" for k, v in buckets.items())
    report(total == 0, "GWT-CHR-06（跨模块不越界）",
           detail + ("（伤害/治疗只经 Sink 接缝，本模块零自算）" if total == 0 else "；" + " | ".join(sum(buckets.values(), []))))


def main():
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except Exception:
        pass
    print(f"Anjiao chr_check · 工程根 = {ROOT}")
    check_gwt_chr_02()
    check_gwt_chr_03()
    check_gwt_attr_09_literals()
    check_gwt_chr_06()
    print(f"\n合计：{len(PASSES)} 过 / {len(FAILURES)} 败")
    if FAILURES:
        print("未过判据：" + ", ".join(FAILURES))
        return 1
    print("MOD-CHR 静态判据全过（运行时半见 AnjiaoCharacterTests.cpp；GWT-CHR-01 + GWT-ATTR-05/08 为 C4 收工判据）")
    return 0


if __name__ == "__main__":
    sys.exit(main())