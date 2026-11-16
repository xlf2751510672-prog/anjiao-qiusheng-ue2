#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
cht_check.py — Anjiao C5 MOD-CHT 静态机械判据（ADR-S-0026 D-1.4：只复用既有判据、不新编）。

判据来源（静态半；运行时半在 Source/AnjiaoSim/Private/Tests/AnjiaoCombatTests.cpp）：
  GWT-CHT-01（唯一随机入口，INV-01）：AnjiaoSim/AnjiaoGame 内 grep 随机函数调用，命中全部位于
      骰子服务实现体（含 'API-CHT-DIE implementation' 打标）；其余模块命中 = 0。
  GWT-CHT-02（无第二处伤害自算，INV-02）：CurrentHp 赋值点全部在 UAnjiaoDamageableComponent.cpp
      （API-CHT-005 / 初始化 / 读档恢复）；他模块直改 = 0。
  GWT-CHT-06（叠加单点）：「池内取最高」实现（EvaluateStacks）全工程定义点 = 1（AnjiaoStackRules.cpp）。
  GWT-CHT-08（无第二事实源）：① RUN-CHT-* 持久化结构内名为 MaxHp|AcTotal|LastDamage|bDead|Resistance
      的合成字段 = 0（派生量不落盘）；② MOD-CHT 实现内暴击档/倍率裸字面量 = 0（值走 DT_CombatCfg）。
  GWT-CHT-09（接缝不猜值·静态半）：FLAT_REDUCE 注入断言存在、INTERNAL_FAILURE 注入断言存在、
      上限越界断言存在（三处守卫代码均在位）。

运行：python -X utf8 Scripts/cht_check.py    （退出码 0 = 全过）
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "Source"

DICE_IMPL = SOURCE / "AnjiaoSim" / "Private" / "Combat" / "AnjiaoDiceService.cpp"
DAMAGEABLE_CPP = "Source/AnjiaoSim/Private/Combat/AnjiaoDamageableComponent.cpp"
STACK_IMPL = SOURCE / "AnjiaoCore" / "Private" / "Services" / "AnjiaoStackRules.cpp"
COMBAT_STATE = SOURCE / "AnjiaoCore" / "Public" / "State" / "AnjiaoCombatState.h"

CHT_IMPL = [
    DICE_IMPL,
    SOURCE / "AnjiaoSim" / "Private" / "Combat" / "AnjiaoDamageableComponent.cpp",
    SOURCE / "AnjiaoSim" / "Private" / "Combat" / "AnjiaoCombatSubsystem.cpp",
    STACK_IMPL,
]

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
    # R2 重建适配：模板模块 Anjiao2（表现层基类来源，99-重建编排计划第九节）不属业务六模块，
    # 其变体演示代码的引擎随机调用不在 INV-01 业务口径内；判据本身不变。
    return sorted(p for p in SOURCE.rglob("*")
                  if p.suffix in (".h", ".cpp")
                  and p.relative_to(SOURCE).parts[0] != "Anjiao2")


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


def check_gwt_cht_01():
    # 随机函数调用点只准在骰子服务实现体（打标 'API-CHT-DIE implementation'）。
    pat = re.compile(r"\bFMath::RandRange\b|\bFRand\b|\bFThreadSafeRand\b|\brand\s*\(|\bstd::mt19937\b|\bFRandomStream\b")
    stray, allowed = [], 0
    for f in source_files():
        if is_test(f):
            continue
        text = read_text(f)
        lines = [(i, ln) for i, ln in enumerate(strip_comments(text).splitlines(), 1) if pat.search(ln)]
        if not lines:
            continue
        if "API-CHT-DIE implementation" in text:
            allowed += len(lines)
        else:
            stray.extend(f"{rel(f)}:{i}" for i, _ in lines)
    report(not stray, "GWT-CHT-01（唯一随机入口 INV-01）",
           "骰子服务实现体内 %d 处；体外命中 = %d%s" %
           (allowed, len(stray), ("；" + " | ".join(stray)) if stray else "（无旁路）"))


def check_gwt_cht_02():
    # CurrentHp 赋值点只准在可伤组件（API-CHT-005 / 初始化 / 读档恢复）。
    write = re.compile(r"\b(?:Vitals|InVitals)\s*\.\s*CurrentHp\s*(?:\+=|=(?!=))")
    ghosts = []
    for f in source_files():
        if is_test(f) or rel(f) == DAMAGEABLE_CPP:
            continue
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if write.search(line):
                ghosts.append(f"{rel(f)}:{i}")
    report(not ghosts, "GWT-CHT-02（无第二处伤害自算 INV-02）",
           "他模块直改 CurrentHp = %d%s（写入口唯一 = UAnjiaoDamageableComponent）" %
           (len(ghosts), ("；" + " | ".join(ghosts)) if ghosts else ""))


def check_gwt_cht_06():
    # 「池内取最高」实现定义点全工程 = 1（EvaluateStacks 函数体）。
    defs = []
    for f in source_files():
        if is_test(f) or f.suffix != ".cpp":
            continue  # 只计 .cpp 实现；头文件纯声明不算第二实现点
        text = strip_comments(read_text(f))
        # 定义可能在命名空间块内（无 AnjiaoStackRules:: 前缀），故按返回类型+函数名+函数体匹配。
        if re.search(r"FAnjiaoStackOutcome\s+(?:AnjiaoStackRules::)?EvaluateStacks\s*\([^)]*\)\s*\{", text):
            defs.append(rel(f))
    report(len(defs) == 1 and defs[0] == rel(STACK_IMPL), "GWT-CHT-06（叠加单点）",
           "EvaluateStacks 定义点 = %d %s（全库唯一合算实现）" % (len(defs), defs))


def check_gwt_cht_08():
    # ① RUN-CHT-* 持久化结构内派生量字段 = 0。
    text = read_text(COMBAT_STATE)
    ghosts = []
    for struct in ("FAnjiaoVitals", "FAnjiaoMitigations", "FAnjiaoRngStreams"):
        body = struct_body(text, struct)
        for m in re.finditer(r"UPROPERTY\([^)]*\)\s*\n\s*[\w:<>,\s]+?\b(MaxHp|AcTotal|LastDamage|bDead|Resistance)\b\s*[=;]", body):
            ghosts.append(f"{struct}.{m.group(1)}")
    report(not ghosts, "GWT-CHT-08①（派生量不落盘）",
           "RUN-CHT-* 内 MaxHp|AcTotal|LastDamage|bDead|Resistance 字段 = %d%s" %
           (len(ghosts), ("；" + " | ".join(ghosts)) if ghosts else ""))

    # ② MOD-CHT 实现内暴击档/倍率裸字面量 = 0（值走 DT_CombatCfg；千分比单位元 1000/2 与域序数除外）。
    # 暴击档 20/19/18、抗性档 25/50/75、易伤倍率 2 等生产值不得硬编码。
    literals = [r"\b20\b", r"\b19\b", r"\b18\b", r"\b25\b", r"\b50\b", r"\b75\b"]
    hits = []
    for f in CHT_IMPL:
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            # 豁免：d20 命中骰框架（Faces=20）与 nat20/nat1 规则判定点（需求层已决五条，非可调档位值）；
            # 只查暴击档区间扩展（19/18）与抗性档（25/50/75）等生产值是否硬编码。
            if re.search(r"RangeFrom|RangeTo|Faces\s*=\s*20|==\s*20|Nat\s*==", line):
                continue
            found = [p for p in literals if re.search(p, line)]
            if found:
                hits.append(f"{rel(f)}:{i} {found}")
    report(not hits, "GWT-CHT-08②（暴击/抗性档无裸字面量）",
           "MOD-CHT 实现内档位裸字面量 = %d%s（值一律读 DT_CombatCfg 行）" %
           (len(hits), ("；" + " | ".join(hits)) if hits else ""))


def check_gwt_cht_09():
    # 三处接缝守卫代码在位（注入断言 / 越界断言）。
    dmg = read_text(ROOT / DAMAGEABLE_CPP)
    guards = {
        "FLAT_REDUCE 注入断言（OPEN-0226）": r"FLAT_REDUCE[^\n]*\n[^\n]*checkf|checkf[^\n]*FLAT_REDUCE",
        "INTERNAL_FAILURE 注入断言（OPEN-0228）": r"checkf[^\n]*INTERNAL_FAILURE",
        "上限越界断言（OPEN-0227）": r"checkf[^\n]*OPEN-0227|OPEN-0227[^\n]*\n[^\n]*checkf",
    }
    missing = [name for name, pat in guards.items() if not re.search(pat, dmg)]
    report(not missing, "GWT-CHT-09（接缝不猜值·守卫在位）",
           "三处守卫缺失 = %d%s" % (len(missing), ("；" + " | ".join(missing)) if missing else "（注入/越界均断言报号）"))


def main():
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except Exception:
        pass
    print(f"Anjiao cht_check · 工程根 = {ROOT}")
    check_gwt_cht_01()
    check_gwt_cht_02()
    check_gwt_cht_06()
    check_gwt_cht_08()
    check_gwt_cht_09()
    print(f"\n合计：{len(PASSES)} 过 / {len(FAILURES)} 败")
    if FAILURES:
        print("未过判据：" + ", ".join(FAILURES))
        return 1
    print("MOD-CHT 静态判据全过（运行时半见 AnjiaoCombatTests.cpp；GWT-CHT-01/02/06/07/09 为 C5 收工判据）")
    return 0


if __name__ == "__main__":
    sys.exit(main())