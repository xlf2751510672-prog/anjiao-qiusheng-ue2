# Anjiao · 内容导入批（第五十八批）· 业务表共享解析器（本地 Python 3，UTF-8）。
# 职责：读需求库 md 表格 → 单元格解析（⛔/初值/骰式/数量/枚举）→ UE 行 dict。
# 纪律：⛔未给/OPEN-* 一律落默认值并计入审计（不猜值）；[初值]/[待玩测] 标签剥离后搬值；
#   每行 SourceRef 由调用方写入（文件+行ID）；解析异常逐行记录不中断。
# 用法：被 c13_*_import.py 导入（本地运行，产物 JSON 经 mcp_call 写入编辑器）。
import os
import re

REQ_DATA = r"C:\Users\12398\Desktop\anjiao-qiusheng-design\30-DATA"

# ---- 枚举映射（序数照 UE 枚举；未识别值落默认并审计）----
CATEGORY = {"材料": 0, "半成品": 1, "工具": 2, "武器": 3, "护甲": 4, "附件": 5, "食物": 6, "其他": 7}
RARITY = {"常见": 0, "少见": 1, "稀有": 2, "极稀": 3, "唯一": 4}
QUALITY = {"普通": 0, "优良": 1, "精制": 2, "独特": 3}
SLOT = {"HEAD": 0, "NECK": 1, "CLOAK": 2, "BODY": 3, "HANDS": 4, "FEET": 5, "WAIST": 6,
        "RING_L": 7, "RING_R": 8, "AMULET": 9, "MAIN": 10, "OFF": 11, "RANGED": 12,
        # 别名 [技术值]：RING→左戒指槽（双戒指实例由装备侧选槽）；MAIN/OFF 双手→MAIN；BACKPACK 非槽位→默认（报告项）
        "RING": 7, "MAIN/OFF": 10}
MATERIAL = {"M0": 0, "M1": 1, "M2": 2, "M3": 3, "M4": 4}
OBTAIN = {"制作": 0, "战利品·商店": 1, "战利品": 1, "商店": 1}
CRAFT_TIER = {"工艺0": 0, "工艺1": 1, "工艺2": 2, "工艺3": 3}
DRIVE = {"人力": 0, "燃料": 1, "耗材": 2, "时间": 3, "法术位": 4}
BODY_SIZE = {"微型": 0, "小型": 1, "中型": 2, "大型": 3, "超大型": 4}
DANGER = {"Ⅰ": 0, "Ⅱ": 0, "Ⅲ": 1, "Ⅳ": 1, "Ⅴ": 2}  # [技术值] Ⅲ/Ⅳ 跨区取高档（23-ecology §1.1 映射，报告项）
FAC_CATEGORY = {"结构": 0, "工作台": 1, "存储设施": 2, "防御": 3, "防御设施": 3, "生产设施": 4, "生活设施": 5}
DAMAGE_TYPE = {"钝击": 0, "穿刺": 1, "斩击": 2, "挥砍": 2, "火焰": 3, "寒冷": 4, "闪电": 5, "酸蚀": 6,
               "毒素": 7, "力场": 8, "心灵": 9, "光耀": 10, "黯蚀": 11, "雷鸣": 12}
DURA_LAYER = {"L2": 0, "L3": 1}


def is_missing(s):
    """⛔/未给/OPEN/空/— 一律视为缺失。"""
    if s is None:
        return True
    t = str(s).strip()
    return (t == "" or t == "—" or t == "-" or t == "⛔" or "⛔" in t
            or "未给" in t or "OPEN-" in t or t == "±0")


def strip_tags(s):
    """剥离 [初值]/[待玩测]/[已定] 等标签与首尾空白。"""
    if s is None:
        return ""
    t = str(s).strip()
    t = re.sub(r"\[(初值|待玩测[^\]]*|已定|技术值|推导|待定)\]", "", t)
    return t.strip()


def parse_float(s, default=0.0):
    if is_missing(s):
        return default
    t = strip_tags(s)
    m = re.search(r"-?\d+(\.\d+)?", t)
    return float(m.group(0)) if m else default


def parse_int(s, default=0):
    if is_missing(s):
        return default
    t = strip_tags(s)
    m = re.search(r"-?\d+", t)
    return int(m.group(0)) if m else default


def parse_signed_int(s, default=0):
    """+1/−2/±0 形式。"""
    if is_missing(s):
        return default
    t = strip_tags(s).replace("−", "-").replace("＋", "+")
    m = re.search(r"[+-]?\d+", t)
    return int(m.group(0)) if m else default


def parse_bool(s, default=False):
    if is_missing(s):
        return default
    t = strip_tags(s)
    if t.startswith("是"):
        return True
    if t.startswith("否"):
        return False
    return default


def parse_days(s, default=0):
    """'是·7日'/'0.5日'/'2日（INT-GAME-DAY）' → 游戏日（float 向下取整段保留小数→int 四舍五入）。"""
    if is_missing(s):
        return default
    t = strip_tags(s)
    m = re.search(r"(\d+(?:\.\d+)?)\s*日", t)
    if not m:
        return default
    return int(round(float(m.group(1))))


def parse_spoils(s):
    """spoils 列 '是·7日'/'否' → (bSpoils, days)。"""
    if is_missing(s):
        return False, 0
    t = strip_tags(s)
    if t.startswith("否"):
        return False, 0
    if t.startswith("是"):
        return True, parse_days(t, 0)
    return False, 0


def parse_dice(s):
    """'1d4'/'2d6+3'/'1（固定）' → {Count,Faces,Modifier,Advantage}；缺失 → 全0。"""
    out = {"Count": 0, "Faces": 0, "Modifier": 0, "Advantage": 0}
    if is_missing(s):
        return out
    t = strip_tags(s).replace("−", "-")
    m = re.search(r"(\d+)\s*d\s*(\d+)\s*([+-]\s*\d+)?", t)
    if m:
        out["Count"] = int(m.group(1))
        out["Faces"] = int(m.group(2))
        if m.group(3):
            out["Modifier"] = int(m.group(3).replace(" ", ""))
        return out
    m = re.search(r"(\d+)\s*（固定）", t)
    if m:
        out["Count"] = 0
        out["Faces"] = 0
        out["Modifier"] = int(m.group(1))
    return out


def parse_amounts(s, grams=False):
    """'{IT-行ID×60g};{IT-行ID×2}' 或 '{IT-行ID×2.0}' → [{ItemRowId,Count}]。
    grams=True 时克数保留为 Count（int 克）；否则按件数（小数四舍五入，最小1）。"""
    out = []
    if is_missing(s):
        return out
    for m in re.finditer(r"\{([^{}×]+)×([^{}]+)\}", str(s)):
        row_id = m.group(1).strip()
        qty_s = m.group(2).strip()
        qm = re.search(r"(\d+(?:\.\d+)?)", qty_s)
        if not qm:
            continue
        q = float(qm.group(1))
        count = int(round(q)) if grams else max(1, int(round(q)))
        out.append({"ItemRowId": row_id, "Count": count})
    return out


def parse_refs(s):
    """分号分隔行 ID 列表（'CRE-3-2-1;FOOD-2.2-H'）。"""
    if is_missing(s):
        return []
    t = strip_tags(s)
    return [x.strip() for x in re.split(r"[;；]", t) if x.strip()]


def parse_tags(s):
    if is_missing(s):
        return []
    t = strip_tags(s)
    return [x.strip() for x in re.split(r"[;；]", t) if x.strip()]


def parse_drops(s):
    """'{IT-行ID,1,必掉}；{IT-行ID,1-4,d100≤90}' → [{ItemRowId,Count,Chance}]。
    必掉→Chance{1,100,0}（d100≤100 恒真）；d100≤N→{1,100,0} 概率语义归消费侧（Chance 只载骰式）；
    数量区间取上界 [技术值]；条件文本（季节/品质）剥离并审计。"""
    out = []
    if is_missing(s):
        return out
    for m in re.finditer(r"\{([^{}]+)\}", str(s)):
        parts = [p.strip() for p in m.group(1).split(",")]
        if len(parts) < 2:
            continue
        row_id = parts[0]
        cm = re.search(r"(\d+)(?:\s*[-–~]\s*(\d+))?", parts[1])
        count = int(cm.group(2) or cm.group(1)) if cm else 1
        chance = {"Count": 1, "Faces": 100, "Modifier": 0, "Advantage": 0}
        if len(parts) >= 3:
            prob = parts[2]
            pm = re.search(r"d100\s*[≤<]=?\s*(\d+)", prob)
            if pm:
                chance = {"Count": 1, "Faces": 100, "Modifier": 0, "Advantage": 0}
            elif "必掉" in prob:
                chance = {"Count": 1, "Faces": 100, "Modifier": 0, "Advantage": 0}
        out.append({"ItemRowId": row_id, "Count": count, "Chance": chance})
    return out


def read_md_tables(path):
    """读 md 文件全部表格块：返回 [(header_cells, [row_cells...])]。"""
    tables = []
    header = None
    rows = []
    for line in open(path, encoding="utf-8").read().splitlines():
        if not line.startswith("|"):
            if header is not None:
                tables.append((header, rows))
                header, rows = None, []
            continue
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if all(re.fullmatch(r":?-{3,}:?", c) for c in cells if c):
            continue
        if header is None:
            header = cells
        else:
            rows.append(cells)
    if header is not None:
        tables.append((header, rows))
    return tables


def rows_as_dicts(path, id_col=0):
    """读文件全部表块，返回 {行ID: {列名: 值}}（跳过表头行/分隔行/空ID）。"""
    out = {}
    for header, rows in read_md_tables(path):
        for cells in rows:
            if len(cells) <= id_col:
                continue
            rid = cells[id_col].strip()
            if not rid or rid == header[id_col] or re.fullmatch(r":?-{3,}:?", rid):
                continue
            out[rid] = dict(zip(header, cells))
    return out


class Audit:
    """逐表审计：缺失值/未识别枚举/行数。"""

    def __init__(self, name):
        self.name = name
        self.rows = 0
        self.missing = {}
        self.unknown = {}

    def note_missing(self, col):
        self.missing[col] = self.missing.get(col, 0) + 1

    def note_unknown(self, col, val):
        key = f"{col}={val}"
        self.unknown[key] = self.unknown.get(key, 0) + 1

    def summary(self):
        return {"table": self.name, "rows": self.rows, "missing": self.missing, "unknown": self.unknown}
