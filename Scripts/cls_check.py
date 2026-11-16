#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
cls_check.py — Anjiao C8 MOD-CLS 静态机械判据（ADR-S-0026 D-1.4：只复用既有判据、不新编）。

判据来源（静态半；运行时半在 Source/AnjiaoSim/Private/Tests/AnjiaoProgressionTests.cpp）：
  GWT-CLS-01（派生量零落盘）：RUN-CLS-PROGRESSION 持久化结构内派生量字段 = 0
      （LevelCap/XpToNext/ProficiencyBonus/CasterKind/MaxRing/FeatureUsesRemaining/Initiative）。
  GWT-CLS-02（writer 唯一 / 加点只请求）：MOD-CLS 内对 RUN-CHR-ATTRIBUTES（含 DistributablePoints）赋值 = 0；
      RUN-CLS-PROGRESSION 写只在 AnjiaoProgressionComponent.cpp。
  GWT-CLS-03（加值单点）：MOD-CLS 内无熟练加值公式实现（转调 ProficiencyBonusOf）。
  GWT-CLS-07（先攻零实装）：MOD-CLS 内 Initiative/先攻/RollInitiative/TurnOrder = 0。
  GWT-CLS-08（只出贡献项）：MOD-CLS 内无池内取高/池间相加/比率相乘实现或最终攻击间隔合成式。
  GWT-CLS-M3（零订阅/零节拍/零随机）：MOD-CLS 内事件订阅点/JOB 注册/EXP 投递/FMath::Rand/FRandomStream = 0。

运行：python -X utf8 Scripts/cls_check.py    （退出码 0 = 全过）
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "Source"

CLS_CPP = SOURCE / "AnjiaoSim" / "Private" / "Progression" / "AnjiaoProgressionComponent.cpp"
CLS_RULES_CPP = SOURCE / "AnjiaoCore" / "Private" / "Services" / "AnjiaoClsRules.cpp"
CLS_STATE = SOURCE / "AnjiaoCore" / "Public" / "State" / "AnjiaoSaveSectionProgression.h"
STACK_IMPL = SOURCE / "AnjiaoCore" / "Private" / "Services" / "AnjiaoStackRules.cpp"

CLS_IMPL = [CLS_CPP, CLS_RULES_CPP]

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


def check_gwt_cls_01():
    # RUN-CLS-PROGRESSION 持久化结构内派生量字段 = 0。
    body = struct_body(read_text(CLS_STATE), "FAnjiaoClsProgression")
    ghosts = []
    for m in re.finditer(r"\b(LevelCap|XpToNext|ProficiencyBonus|CasterKind|MaxRing|FeatureUsesRemaining|Initiative)\b\s*[=;]", body):
        ghosts.append(m.group(1))
    report(not ghosts, "GWT-CLS-01（派生量零落盘）",
           "RUN-CLS-PROGRESSION 内派生量字段 = %d%s" % (len(ghosts), ("；" + " | ".join(ghosts)) if ghosts else ""))


def check_gwt_cls_02():
    # MOD-CLS 内对 DistributablePoints / RUN-CHR-ATTRIBUTES 赋值 = 0（加点只经 API-CHR-014 请求）。
    write = re.compile(r"\bDistributablePoints\s*(?:\+=|=(?!=))|Attributes\s*\.\s*\w+\s*(?:\+=|=(?!=))")
    hits = []
    for f in CLS_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if write.search(line):
                hits.append(f"{rel(f)}:{i}")
    # 加点请求接缝在位（PointsRequestSink）。
    passthrough = "PointsRequestSink" in read_text(CLS_CPP)
    report(not hits and passthrough, "GWT-CLS-02（writer 唯一 / 加点只请求）",
           "MOD-CLS 内属性面赋值 = %d；加点请求接缝在位 = %s%s" %
           (len(hits), passthrough, ("；" + " | ".join(hits)) if hits else ""))


def check_gwt_cls_03():
    # MOD-CLS 内无熟练加值公式实现（四阶阈值 1/5/9/12 的分支判定只准在 AnjiaoStackRules）。
    formula = re.compile(r"Level\s*>=\s*12|Level\s*>=\s*9|Level\s*>=\s*5")
    hits = []
    for f in CLS_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if formula.search(line):
                hits.append(f"{rel(f)}:{i}")
    # 转调 ProficiencyBonusOf 在位。
    passthrough = "ProficiencyBonusOf" in read_text(CLS_RULES_CPP)
    report(not hits and passthrough, "GWT-CLS-03（加值单点）",
           "MOD-CLS 内加值公式 = %d；转调 ProficiencyBonusOf = %s%s" %
           (len(hits), passthrough, ("；" + " | ".join(hits)) if hits else ""))


def check_gwt_cls_07():
    # MOD-CLS 内先攻零实装。
    pat = re.compile(r"Initiative|先攻|RollInitiative|TurnOrder")
    hits = []
    for f in CLS_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if pat.search(line):
                hits.append(f"{rel(f)}:{i}")
    report(not hits, "GWT-CLS-07（先攻零实装）",
           "MOD-CLS 内先攻命中 = %d%s" % (len(hits), ("；" + " | ".join(hits)) if hits else ""))


def check_gwt_cls_08():
    # MOD-CLS 内无叠加合算实现（EvaluateStacks 定义点全工程 = 1）；只出贡献项。
    defs = []
    for f in source_files():
        if is_test(f) or f.suffix != ".cpp":
            continue
        text = strip_comments(read_text(f))
        if re.search(r"FAnjiaoStackOutcome\s+(?:AnjiaoStackRules::)?EvaluateStacks\s*\([^)]*\)\s*\{", text):
            defs.append(rel(f))
    # MOD-CLS 内不得调用 EvaluateStacks 做合算（只产出贡献项）。
    cls_calls = []
    for f in CLS_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if re.search(r"EvaluateStacks\s*\(", line):
                cls_calls.append(f"{rel(f)}:{i}")
    report(len(defs) == 1 and defs[0] == rel(STACK_IMPL) and not cls_calls, "GWT-CLS-08（只出贡献项）",
           "EvaluateStacks 定义点 = %d %s；MOD-CLS 内合算调用 = %d" %
           (len(defs), defs, len(cls_calls)))


def check_gwt_cls_m3():
    # MOD-CLS 内零订阅/零节拍/零随机。
    pat = re.compile(r"AddDynamic|AddUObject|\bJOB-\w+|EnqueueExpiry|EXP-\w+|FMath::Rand|FRandomStream|SpawnActor")
    hits = []
    for f in CLS_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if pat.search(line):
                hits.append(f"{rel(f)}:{i}")
    report(not hits, "GWT-CLS-M3（零订阅/零节拍/零随机）",
           "MOD-CLS 内订阅/JOB/EXP/随机/Actor 命中 = %d%s" % (len(hits), ("；" + " | ".join(hits)) if hits else ""))


def main():
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except Exception:
        pass
    print(f"Anjiao cls_check · 工程根 = {ROOT}")
    check_gwt_cls_01()
    check_gwt_cls_02()
    check_gwt_cls_03()
    check_gwt_cls_07()
    check_gwt_cls_08()
    check_gwt_cls_m3()
    print(f"\n合计：{len(PASSES)} 过 / {len(FAILURES)} 败")
    if FAILURES:
        print("未过判据：" + ", ".join(FAILURES))
        return 1
    print("MOD-CLS 静态判据全过（运行时半见 AnjiaoProgressionTests.cpp；GWT-CLS-01~10 为 C8 收工判据）")
    return 0


if __name__ == "__main__":
    sys.exit(main())