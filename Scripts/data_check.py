#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
data_check.py — Anjiao C2 数据管线机械判据（ADR-S-0026 C2；判据复用 10-ARCH/14 GWT-DATA-*，不新编）。

GWT-DATA-01（逐列闭合）：设计库 63 §2.1~2.7 + 64 §2 的每一列 → UE 头文件 UPROPERTY 字段，
    或带 ⛔ 的"不建字段/不派生"处置，两者必居其一；反向 UE 字段 ⊆ 映射结果（无幽灵列）；
    加载器 manifest（AnjiaoContentSubsystem.cpp 的 FieldSet）与头文件字段集逐一相等。
    设计库不在本机 → 本判据 SKIP 并警告（check.py 跨库跳过同型），其余判据照跑。
GWT-DATA-02（无运行时改表路径）：全 Source 去注释后 grep AddRow/DeleteRow = 0；
    Empty 只计 DataTable 语境命中（判据本意 = DT_* 无写回路径；C1 注册表 TMap.Empty()
    是服务解绑、非表写路径，报数放行）；UDataTable 不出现在 Core 公共头（ADR-S-0012 D-2）；
    内容访问口 IAnjiaoContentApi 全部 virtual 为 const（只读，零可写入口）。
GWT-DATA-04（作废列）：ExposureDelta 字段 = 0；EAnjiaoDuraLayer 恰两成员 L2/L3（L1 永不建）。
GWT-DATA-06（数值改动不迁存档 · 静态半）：内容头零 SchemaVersion；AnjiaoSave 零内容头引用
    （ADR-S-0012 D-4 静态内容零存档列）。运行时半（填一行 → 旧存档不迁移）归 C7 存档管线，
    本脚本不代验。

运行：python -X utf8 Scripts/data_check.py [--design-root PATH]    （退出码 0 = 全过）
"""
import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "Source"
CORE_PUBLIC_DATA = SOURCE / "AnjiaoCore" / "Public" / "Data"
DEFAULT_DESIGN_ROOT = Path("C:/Users/12398/Desktop/anjiao-qiusheng-system-design")

FAILURES = []
PASSES = []
SKIPS = []


def report(ok, criterion, detail):
    tag = "PASS" if ok else "FAIL"
    print(f"[{tag}] {criterion}: {detail}")
    (PASSES if ok else FAILURES).append(criterion)


def skip(criterion, detail):
    print(f"[SKIP] {criterion}: {detail}")
    SKIPS.append(criterion)


def read_text(path):
    return path.read_text(encoding="utf-8-sig", errors="replace")


def strip_comments(text):
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.DOTALL)
    return "\n".join(line.split("//")[0] for line in text.splitlines())


def source_files():
    return sorted(p for p in SOURCE.rglob("*") if p.suffix in (".h", ".cpp"))


# ---------------------------------------------------------------- UE 头解析

def parse_struct_fields(header_text):
    """struct 名 → [字段名]（只认 UPROPERTY 紧随的声明行；注释行跳过）。"""
    structs = {}
    decl = re.compile(r"^\s*[A-Za-z_]\w*(?:<[^>]*>)?\s+([A-Za-z_]\w*)\s*(?:=[^;]*)?;\s*$")
    for m in re.finditer(r"struct\s+(FAnjiao\w+)\s*(?::\s*public\s+FTableRowBase)?\s*\{(.*?)\n\};",
                         header_text, re.DOTALL):
        name, body = m.group(1), m.group(2)
        fields, pending = [], False
        for line in body.splitlines():
            s = line.strip()
            if s.startswith("UPROPERTY("):
                pending = True
            elif pending and decl.match(line):
                fields.append(decl.match(line).group(1))
                pending = False
            elif s and not s.startswith(("/", "*")):
                pending = False
        structs[name] = fields
    return structs


def parse_enum_members(header_text, enum_name):
    m = re.search(r"enum\s+class\s+" + enum_name + r"\s*:\s*uint8\s*\{(.*?)\};",
                  header_text, re.DOTALL)
    if not m:
        return None
    body = strip_comments(m.group(1))
    return [x.strip() for x in body.split(",") if x.strip()]


# ---------------------------------------------------------------- 63/64 解析

SECTION_STRUCT = {
    "2.1": "FAnjiaoItemRow", "2.2": "FAnjiaoRecipeRow", "2.3": "FAnjiaoFacilityRow",
    "2.4": "FAnjiaoCreatureRow", "2.5": "FAnjiaoSpellRow", "2.6": "FAnjiaoFoodRow",
    "2.7": "FAnjiaoEquipmentRow",
}


def parse_mapping_rows(text, section_pat):
    """返回 [(节号, 列名, 字段列表或 None=处置, 行原文)]；只取数据行。"""
    rows = []
    section = None
    for line in text.splitlines():
        if line.startswith("#"):
            h = re.match(section_pat, line)
            section = h.group(1) if h else None  # 2.8/2.9 及其后章节一律复位
            continue
        if section and line.startswith("|"):
            cells = [c.strip() for c in line.strip().strip("|").split("|")]
            if len(cells) < 2 or cells[0].startswith(("需求层", "---", "字段")) or set(cells[0]) <= {"-"}:
                continue
            col = cells[0].strip("`")
            spec = cells[1]
            if "不建字段" in spec or "不派生" in spec:
                rows.append((section, col, None, line))
            else:
                fields = re.findall(r"`(\w+)`", spec)
                rows.append((section, col, fields, line))
    return rows


def check_gwt_data_01(design_root, structs, manifests):
    f63 = design_root / "60-DATA-MODEL" / "63-table-mapping.md"
    f64 = design_root / "60-DATA-MODEL" / "64-asset-binding.md"
    if not f63.exists() or not f64.exists():
        skip("GWT-DATA-01", f"设计库不在本机（{design_root}）——跨库跳过；UE 侧闭合仍由 manifest↔头文件检查覆盖")
        check_manifest_closure(structs, manifests)
        return

    problems = []
    mapped_by_struct = {s: set() for s in SECTION_STRUCT.values()}
    mapped_by_struct["FAnjiaoAssetBindingRow"] = set()
    col_count = field_count = disposition_count = 0

    rows63 = parse_mapping_rows(read_text(f63), r"^### (2\.\d) `TYP-")
    for section, col, fields, raw in rows63:
        struct = SECTION_STRUCT.get(section)
        if struct is None:
            continue  # 2.8 内联小结构 / 2.9 快照，不是列映射
        col_count += 1
        if fields is None:
            disposition_count += 1
            if "⛔" not in raw and "作废" not in raw:
                problems.append(f"{section} {col}: 处置行缺 ⛔/作废 标记")
            camel = "".join(w.capitalize() for w in col.split("_"))
            if camel in structs.get(struct, []):
                problems.append(f"{struct}: 处置列 {col} 竟建了字段 {camel}")
        else:
            for f in fields:
                field_count += 1
                mapped_by_struct[struct].add(f)
                if f not in structs.get(struct, []):
                    problems.append(f"{struct}: 映射字段 {f}（列 {col}）在头文件缺失")

    # 64 §2 绑定表：字段列直接是 UE 字段名；末行 `Tris` / `TexSize` 两字段。
    text64 = read_text(f64)
    m = re.search(r"### `TYP-ASSET-BINDING`.*?\n(.*?)\n### ", text64, re.DOTALL)
    if not m:
        problems.append("64: 未找到 TYP-ASSET-BINDING 字段表")
    else:
        for line in m.group(1).splitlines():
            if not line.startswith("|"):
                continue
            cells = [c.strip() for c in line.strip().strip("|").split("|")]
            if not cells or cells[0].startswith(("字段", "---")) or set(cells[0]) <= {"-"}:
                continue
            for f in re.findall(r"`(\w+)`", cells[0]):
                field_count += 1
                mapped_by_struct["FAnjiaoAssetBindingRow"].add(f)
                if f not in structs.get("FAnjiaoAssetBindingRow", []):
                    problems.append(f"FAnjiaoAssetBindingRow: 映射字段 {f} 在头文件缺失")

    # 反向：UE 字段 ⊆ 映射（幽灵列静态检查；运行时由 SEQ-BOOT B3 断言兜底）。
    for struct, mapped in mapped_by_struct.items():
        for f in structs.get(struct, []):
            if f not in mapped:
                problems.append(f"{struct}: 字段 {f} 不在 63/64 映射内（幽灵列）")

    report(not problems, "GWT-DATA-01",
           "63/64 共 %d 列 → %d 字段 + %d 处置（不建字段/不派生）；闭合问题 = %d%s" %
           (col_count, field_count, disposition_count, len(problems),
            ("；" + " | ".join(problems)) if problems else "（逐列有字段或带 ⛔ 处置，无第三种）"))
    check_manifest_closure(structs, manifests)


def check_manifest_closure(structs, manifests):
    """加载器 FieldSet manifest ↔ 头文件 UPROPERTY 集（D-4 断言①的静态预检）。"""
    problems = []
    for var, fields in manifests.items():
        struct = MANIFEST_STRUCT[var]
        a, b = set(fields), set(structs.get(struct, []))
        if a != b:
            problems.append(f"{var}: manifest−头={sorted(a - b)} 头−manifest={sorted(b - a)}")
    report(not problems, "GWT-DATA-01b（manifest↔头文件）",
           "八张表 manifest 与 UPROPERTY 集逐一相等；差异 = %d%s" %
           (len(problems), ("；" + " | ".join(problems)) if problems else ""))


MANIFEST_STRUCT = {
    "ItemFields": "FAnjiaoItemRow", "RecipeFields": "FAnjiaoRecipeRow",
    "FacilityFields": "FAnjiaoFacilityRow", "CreatureFields": "FAnjiaoCreatureRow",
    "SpellFields": "FAnjiaoSpellRow", "FoodFields": "FAnjiaoFoodRow",
    "EquipmentFields": "FAnjiaoEquipmentRow", "BindingFields": "FAnjiaoAssetBindingRow",
}


def parse_manifests(cpp_text):
    out = {}
    for m in re.finditer(r"const TArray<FName> (\w+) = FieldSet\(\{(.*?)\}\);", cpp_text, re.DOTALL):
        out[m.group(1)] = re.findall(r'TEXT\("([^"]+)"\)', m.group(2))
    return out


# ---------------------------------------------------------------- GWT-DATA-02

def check_gwt_data_02():
    write_hits, empty_table_hits, empty_other = [], [], []
    for f in source_files():
        text = strip_comments(read_text(f))
        rel = f.relative_to(ROOT).as_posix()
        for i, line in enumerate(text.splitlines(), 1):
            if re.search(r"\bAddRow\b|\bDeleteRow\b", line):
                write_hits.append(f"{rel}:{i}")
            if re.search(r"\bEmpty\b", line):
                if "UDataTable" in text:
                    empty_table_hits.append(f"{rel}:{i}")
                else:
                    empty_other.append(f"{rel}:{i}")
    ok = not write_hits and not empty_table_hits
    report(ok, "GWT-DATA-02（grep 写表路径）",
           "AddRow/DeleteRow 命中 = %d；DataTable 语境 Empty 命中 = %d；"
           "非表语境 Empty（C1 注册表 TMap 解绑，判据本意不含）= %d 处%s" %
           (len(write_hits), len(empty_table_hits), len(empty_other),
            ("；" + " | ".join(write_hits + empty_table_hits)) if not ok else ""))

    core_leak = [f.relative_to(ROOT).as_posix()
                 for f in (SOURCE / "AnjiaoCore" / "Public").rglob("*.h")
                 if "UDataTable" in read_text(f)]
    report(not core_leak, "GWT-DATA-02（UDataTable 不出管线）",
           "Core 公共头含 UDataTable = %d%s（ADR-S-0012 D-2：表对象只留在 Sim 加载函数栈内）" %
           (len(core_leak), ("；" + " | ".join(core_leak)) if core_leak else ""))

    api = read_text(SOURCE / "AnjiaoCore" / "Public" / "Services" / "AnjiaoContentApi.h")
    virtuals = [ln.strip() for ln in api.splitlines() if "virtual" in ln]
    nonconst = [ln for ln in virtuals if not re.search(r"const\s*=\s*0;", ln)]
    report(virtuals and not nonconst, "GWT-DATA-02（访问口只读）",
           "IAnjiaoContentApi virtual = %d 条，全部 const 纯虚；非 const = %d%s" %
           (len(virtuals), len(nonconst), ("；" + " | ".join(nonconst)) if nonconst else ""))


# ---------------------------------------------------------------- GWT-DATA-04

def check_gwt_data_04(structs):
    exposure = [f"{s}.{fld}" for s, fields in structs.items() for fld in fields
                if "exposure" in fld.lower()]
    report(not exposure, "GWT-DATA-04（作废列零字段）",
           "ExposureDelta 类字段命中 = %d%s（TAB-FACILITIES.exposure_delta 永不派生，INV-09）" %
           (len(exposure), ("；" + " | ".join(exposure)) if exposure else ""))

    enums = read_text(CORE_PUBLIC_DATA / "AnjiaoContentEnums.h")
    members = parse_enum_members(enums, "EAnjiaoDuraLayer")
    ok = members == ["L2_CONSUMABLE", "L3_DECAY"]
    report(ok, "GWT-DATA-04（wear_layer 两档）",
           "EAnjiaoDuraLayer 成员 = %s（L1 结构耐久已取消，永不建成员；↑ ADR-0006）" % members)


# ---------------------------------------------------------------- GWT-DATA-06

def check_gwt_data_06():
    schema_hits = []
    for f in CORE_PUBLIC_DATA.glob("*.h"):
        for i, line in enumerate(strip_comments(read_text(f)).splitlines(), 1):
            if re.search(r"SchemaVersion|schema_version", line):
                schema_hits.append(f"{f.name}:{i}")
    report(not schema_hits, "GWT-DATA-06（内容面零存档版本）",
           "内容头 SchemaVersion 命中（去注释）= %d（静态内容不进存档，填值不迁 schema；ADR-S-0012 D-4）" %
           len(schema_hits))

    save_refs = []
    for f in (SOURCE / "AnjiaoSave").rglob("*"):
        if f.suffix not in (".h", ".cpp"):
            continue
        text = read_text(f)
        if re.search(r'#include\s+"Data/Anjiao|FAnjiao\w*Row', text):
            save_refs.append(f.relative_to(ROOT).as_posix())
    report(not save_refs, "GWT-DATA-06（Save 不引用内容面）",
           "AnjiaoSave 引用内容头/行结构 = %d%s（运行时半『填一行旧存档不迁移』归 C7，不代验）" %
           (len(save_refs), ("；" + " | ".join(save_refs)) if save_refs else ""))


# ---------------------------------------------------------------- main

def main():
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except Exception:
        pass
    ap = argparse.ArgumentParser()
    ap.add_argument("--design-root", default=str(DEFAULT_DESIGN_ROOT))
    args = ap.parse_args()
    design_root = Path(args.design_root)

    print(f"Anjiao data_check · 工程根 = {ROOT}")

    headers = {}
    for f in CORE_PUBLIC_DATA.glob("*.h"):
        headers[f.name] = read_text(f)
    rows_text = headers.get("AnjiaoContentRows.h", "")
    binding_text = headers.get("AnjiaoAssetBindingRow.h", "")
    structs = parse_struct_fields(rows_text)
    structs.update(parse_struct_fields(binding_text))

    cpp = read_text(SOURCE / "AnjiaoSim" / "Private" / "Data" / "AnjiaoContentSubsystem.cpp")
    manifests = parse_manifests(cpp)

    check_gwt_data_01(design_root, structs, manifests)
    check_gwt_data_02()
    check_gwt_data_04(structs)
    check_gwt_data_06()

    print(f"\n合计：{len(PASSES)} 过 / {len(FAILURES)} 败 / {len(SKIPS)} 跳过")
    if FAILURES:
        print("未过判据：" + ", ".join(FAILURES))
        return 1
    print("GWT-DATA-01/02/04/06（静态侧）全过；GWT-DATA-03 由 SEQ-BOOT 运行时断言承载，06 运行时半归 C7。")
    return 0


if __name__ == "__main__":
    sys.exit(main())