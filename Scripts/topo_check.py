#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
topo_check.py — Anjiao UE 工程拓扑机械判据（C1 交付，ADR-S-0026 D-1.4：只复用既有判据、不新编）。

判据来源：系统设计库 10-ARCH/11-process-topology.md（ARC-TOPOLOGY）
  B-1  AnjiaoPresentation / AnjiaoSave 内 grep '#include ".*Sim.*"' = 0 命中
  B-2  AnjiaoSim 依赖表（Public+Private）不含 UMG / Slate / SlateCore / EnhancedInput
  B-3  AnjiaoSave 依赖表只含 AnjiaoCore（+ 引擎模块），不含其他 Anjiao* 模块
  B-4  AnjiaoGame 内不出现 API-* 实现体（代理判定：不得继承 AnjiaoCore 声明的任何接口；
       ANJIAO_BIND_API_* 宏只准在 Core 定义。C1 Core 尚无接口 => 平凡通过，C2+ 起生效）
  B-5  .uproject 的 AnjiaoEditor Type=Editor，且不出现在 Anjiao.Target.cs 模块列表
  D-7  API-* 实现指针赋值点（ANJIAO_BIND_API_* 调用，排除 #define 行）全部落在唯一装配根
       文件 AnjiaoGame/Private/AnjiaoAssemblyRoot.cpp；四个装配钩子各恰有 1 处外部调用点。
       C1 绑定表为空（接缝留空，L3）=> 0 个绑定点；C2 起逐批在装配根补（C2 = 1 个
       ContentSnapshot），判 PASS 并报数。
  GWT-TOPO-02  AnjiaoSim 内 grep 'FRand|FMath::RandRange|Randomize' 命中只准出现在
       API-CHT-DIE 实现体文件（约定：该文件含注释标记 'API-CHT-DIE implementation'，
       C5 实装骰子服务时打标；其余文件命中 = 违反 INV-01，报错）。C1 应为 0 命中。
  D-4 接线证据  DefaultEngine.ini 的 GameDefaultMap/EditorStartupMap 指向 M_Principal，
       且 Content/Maps/M_Principal.umap 存在。（Is Partitioned=false 在编辑器内经 MCP
       验证并记回执——二进制 .umap 不在本脚本解析范围。）

运行：python -X utf8 Scripts/topo_check.py    （退出码 0 = 全过）
"""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "Source"
ASSEMBLY_ROOT_REL = "AnjiaoGame/Private/AnjiaoAssemblyRoot.cpp"

FAILURES = []
PASSES = []


def report(ok, criterion, detail):
    tag = "PASS" if ok else "FAIL"
    print(f"[{tag}] {criterion}: {detail}")
    (PASSES if ok else FAILURES).append(criterion)


def read_text(path):
    return path.read_text(encoding="utf-8-sig", errors="replace")


def module_sources(module):
    base = SOURCE / module
    return sorted(p for p in base.rglob("*") if p.suffix in (".h", ".cpp"))


def build_cs_deps(module):
    """Extract Public/PrivateDependencyModuleNames from <module>.Build.cs AddRange blocks."""
    text = read_text(SOURCE / module / f"{module}.Build.cs")
    deps = set()
    for block in re.findall(
        r"(?:Public|Private)DependencyModuleNames\.AddRange\(new\s+string\[\]\s*\{(.*?)\}\)",
        text, re.DOTALL):
        deps.update(re.findall(r'"([^"]+)"', block))
    return deps


def check_b1():
    pat = re.compile(r'#include\s+"[^"]*Sim[^"]*"')
    hits = []
    for module in ("AnjiaoPresentation", "AnjiaoSave"):
        for f in module_sources(module):
            for i, line in enumerate(read_text(f).splitlines(), 1):
                if pat.search(strip_line_comment(line)):
                    hits.append(f"{f.relative_to(ROOT)}:{i}: {line.strip()}")
    report(not hits, "B-1", "Presentation/Save 含 Sim 头命中 = %d%s" %
           (len(hits), ("；" + " | ".join(hits)) if hits else "（跨模块签名只走 Core）"))


def check_b2():
    deps = build_cs_deps("AnjiaoSim")
    forbidden = {"UMG", "Slate", "SlateCore", "EnhancedInput"}
    bad = deps & forbidden
    report(not bad, "B-2", "AnjiaoSim 依赖表 = %s；禁项命中 = %s" %
           (sorted(deps), sorted(bad) if bad else "无"))


def check_b3():
    deps = build_cs_deps("AnjiaoSave")
    bad = {d for d in deps if d.startswith("Anjiao") and d != "AnjiaoCore"}
    report(not bad, "B-3", "AnjiaoSave 依赖表 = %s；非 Core 的 Anjiao* 依赖 = %s" %
           (sorted(deps), sorted(bad) if bad else "无"))


def core_declared_interfaces():
    ifaces = set()
    pat = re.compile(r"class\s+(?:\w+_API\s+)?(I\w+)\s*:\s*public\s+IInterface")
    # C2 起：UINTERFACE 标准模式（U 类继承 UInterface，I 类同名去 U 前缀）。
    upat = re.compile(r"UINTERFACE\s*\([^)]*\)\s*class\s+(?:\w+_API\s+)?U(\w+)\s*:\s*public\s+UInterface",
                      re.DOTALL)
    for f in module_sources("AnjiaoCore"):
        if f.suffix == ".h":
            text = read_text(f)
            ifaces.update(pat.findall(text))
            ifaces.update("I" + name for name in upat.findall(text))
    return ifaces


def check_b4():
    ifaces = core_declared_interfaces()
    hits = []
    inh = re.compile(r"public\s+(I\w+)")
    macro_def = re.compile(r"^\s*#define\s+ANJIAO_BIND_API_", re.MULTILINE)
    for f in module_sources("AnjiaoGame"):
        text = "\n".join(strip_line_comment(ln) for ln in read_text(f).splitlines())
        for name in inh.findall(text):
            if name in ifaces:
                hits.append(f"{f.relative_to(ROOT)}: 实现体继承 Core 接口 {name}")
        if macro_def.search(text):
            hits.append(f"{f.relative_to(ROOT)}: 在 Game 内定义绑定宏（只准 Core 定义）")
    report(not hits, "B-4", "Core 已声明接口 %d 个；AnjiaoGame 实现体/宏定义命中 = %d%s" %
           (len(ifaces), len(hits), ("；" + " | ".join(hits)) if hits else "（只做注入与装配）"))


def check_b5():
    # R2 重建适配：工程文件名随工程根自动发现（Anjiao → Anjiao2），判据不变。
    uproject_path = next(ROOT.glob("*.uproject"))
    proj_name = uproject_path.stem
    uproject = json.loads(read_text(uproject_path))
    editor_mod = next((m for m in uproject["Modules"] if m["Name"] == "AnjiaoEditor"), None)
    type_ok = editor_mod is not None and editor_mod.get("Type") == "Editor"
    game_target = read_text(SOURCE / f"{proj_name}.Target.cs")
    listed = '"AnjiaoEditor"' in game_target
    report(type_ok and not listed, "B-5",
           ".uproject AnjiaoEditor.Type=%s；Game target 含 AnjiaoEditor = %s" %
           (editor_mod.get("Type") if editor_mod else "缺失", listed))


def strip_line_comment(line):
    """去掉 // 行注释（接缝注释里的宏示例不算赋值点；字符串内 // 的极端情形本工程不存在）。"""
    idx = line.find("//")
    return line if idx < 0 else line[:idx]


def check_d7():
    root_file = SOURCE / ASSEMBLY_ROOT_REL
    if not root_file.exists():
        report(False, "D-7", f"唯一装配根文件缺失：{ASSEMBLY_ROOT_REL}")
        return
    bind_pat = re.compile(r"ANJIAO_BIND_API_(?:PROCESS|WORLD)\s*\(")
    stray, bind_count = [], 0
    for f in SOURCE.rglob("*"):
        if f.suffix not in (".h", ".cpp"):
            continue
        for i, line in enumerate(read_text(f).splitlines(), 1):
            if line.lstrip().startswith("#define"):
                continue  # 宏定义行（Core）不算赋值点
            if bind_pat.search(strip_line_comment(line)):
                rel = f.relative_to(SOURCE).as_posix()
                if rel == ASSEMBLY_ROOT_REL:
                    bind_count += 1
                else:
                    stray.append(f"{rel}:{i}")
    # 四个装配钩子：根文件之外各恰 1 处调用点
    hook_pat = re.compile(
        r"AnjiaoAssemblyRoot::(AssembleProcess|DisassembleProcess|AssembleWorld|DisassembleWorld)\s*\(")
    hook_sites = {}
    for f in SOURCE.rglob("*"):
        if f.suffix not in (".h", ".cpp"):
            continue
        rel = f.relative_to(SOURCE).as_posix()
        if rel in (ASSEMBLY_ROOT_REL, "AnjiaoGame/Private/AnjiaoAssemblyRoot.h"):
            continue
        for line in read_text(f).splitlines():
            for name in hook_pat.findall(strip_line_comment(line)):
                hook_sites.setdefault(name, []).append(rel)
    hooks_ok = all(len(hook_sites.get(h, [])) == 1 for h in
                   ("AssembleProcess", "DisassembleProcess", "AssembleWorld", "DisassembleWorld"))
    ok = not stray and hooks_ok
    report(ok, "D-7",
           "绑定点 %d 个全部在唯一装配根（C1 空表 → C2 起逐批在装配根补）；越界 %s；钩子调用点 %s" %
           (bind_count, stray if stray else "无",
            {h: hook_sites.get(h, []) for h in ("AssembleProcess", "DisassembleProcess",
                                                "AssembleWorld", "DisassembleWorld")}))


def check_gwt_topo_02():
    pat = re.compile(r"\bFRand\b|\bFMath::RandRange\b|\bRandomize\b")
    hits, allowed = [], 0
    for f in module_sources("AnjiaoSim"):
        text = read_text(f)
        lines = [(i, ln) for i, ln in enumerate(text.splitlines(), 1) if pat.search(ln)]
        if not lines:
            continue
        if "API-CHT-DIE implementation" in text:
            allowed += len(lines)  # 唯一骰子入口实现体（C5 打标）
        else:
            hits.extend(f"{f.relative_to(ROOT)}:{i}" for i, _ in lines)
    report(not hits, "GWT-TOPO-02",
           "AnjiaoSim 随机 grep：API-CHT-DIE 实现体内 %d 处（C1 应为 0）；体外命中 = %d%s" %
           (allowed, len(hits), ("；" + " | ".join(hits)) if hits else "（INV-01 无旁路）"))


def check_d4_wiring():
    ini = read_text(ROOT / "Config" / "DefaultEngine.ini")
    map_ok = ("GameDefaultMap=/Game/Maps/M_Principal.M_Principal" in ini
              and "EditorStartupMap=/Game/Maps/M_Principal.M_Principal" in ini)
    umap = ROOT / "Content" / "Maps" / "M_Principal.umap"
    report(map_ok and umap.exists(), "D-4 接线证据",
           "ini 双地图指向 M_Principal = %s；.umap 存在 = %s（IsPartitioned=false 经 MCP 在编辑器内验证，见回执）" %
           (map_ok, umap.exists()))


def main():
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except Exception:
        pass
    print(f"Anjiao topo_check · 工程根 = {ROOT}")
    check_b1()
    check_b2()
    check_b3()
    check_b4()
    check_b5()
    check_d7()
    check_gwt_topo_02()
    check_d4_wiring()
    print(f"\n合计：{len(PASSES)} 过 / {len(FAILURES)} 败")
    if FAILURES:
        print("未过判据：" + ", ".join(FAILURES))
        return 1
    print("ARC-TOPOLOGY B-1~B-5 / D-7 / GWT-TOPO-02 全过（C1 收工判据）")
    return 0


if __name__ == "__main__":
    sys.exit(main())