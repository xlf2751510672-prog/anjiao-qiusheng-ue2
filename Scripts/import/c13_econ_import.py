# Anjiao · 内容导入批（第五十八批）· DT_EconCfg 行值导入（编辑器内执行，经 mcp_call.py）。
# 值来源（逐行 SourceRef 标注，需求库 20-SYSTEM/25-economy + 10-CORE/11-world）：
#   买入斜率 ÷25 / 下限6折 ← INT-PRICE-BUY [已定]（买价=原价值×(1−魅力调整值/25)，最低6折）
#   卖出折半 ← INT-PRICE-SELL [已定]（适用范围 OPEN-0032 按仅注册商人保守实现）
#   黑市 ×0.65 / 被骗8% / 奇物×3 ← §5 [初值]（OPEN-0171 奇物仅黑市三倍价限量）
#   两阵营群系清单 ← 需/11-world §1.5.1 [已定]（OPEN-0244 ✅ 中心格归属；冻结期仅商人归属用）
# 留空不填（⛔/🧊）：DRIFT-*（OPEN-0071 曲线未定）、PREMIUM-*（OPEN-0052 餐馆溢价待立项）、
#   BILL/RELATION/RAID/QUOTA/QUEST/SCALE（ADR-S-0019 冻结零代码）。
# [技术值] FACTION RefRowIds 群系键为语义名（群系表未建，业务表联动批对齐）。
# 枚举序数：Kind MULT=3/CAP=5。
# 用法：python -X utf8 Scripts/mcp_call.py Scripts/import/c13_econ_import.py
import unreal
import json

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
path = "/Game/Data/DT_EconCfg"

MULT, CAP = 3, 5

def row(rid, kind, subject, numer=0, denum=1, band="", refs=None, srcref=""):
    return {"Id": rid, "Kind": kind, "Subject": subject, "Band": band, "Numer": numer, "Denum": denum,
            "Lower": 0, "Upper": 0, "Seconds": 0, "Flag": False, "RefRowIds": refs or [],
            "RoundingMode": 0, "SourceRef": srcref}

rows = [
    row("ECON-PRICE-BUY-SLOPE", CAP, "PRICE", 25, 1, band="BUY-SLOPE",
        srcref="需/25-economy INT-PRICE-BUY 买入斜率分母25 [已定]"),
    row("ECON-PRICE-BUY-FLOOR", MULT, "PRICE", 600, 1000, band="BUY-FLOOR",
        srcref="需/25-economy INT-PRICE-BUY 买入下限6折 [已定]"),
    row("ECON-PRICE-SELL-RATIO", MULT, "PRICE", 500, 1000, band="SELL-RATIO",
        srcref="需/25-economy INT-PRICE-SELL 卖出=原价值÷2 [已定]（范围OPEN-0032保守实现）"),
    row("ECON-PRICE-BLACK-RATIO", MULT, "PRICE", 650, 1000, band="BLACK-RATIO",
        srcref="需/25-economy §5 黑市卖价=基准×0.65 [初值]"),
    row("ECON-PRICE-BLACK-SCAM", MULT, "PRICE", 80, 1000, band="BLACK-SCAM",
        srcref="需/25-economy §5 黑市8%概率被骗 [初值]"),
    row("ECON-PRICE-CURIO-MULT", MULT, "PRICE", 3000, 1000, band="CURIO-MULT",
        srcref="需/25-economy §5 奇物仅黑市三倍价限量（OPEN-0171 ✅）[初值]"),
    row("FACTION-HUISUI", CAP, "FACTION", 0, 1, refs=["温带森林", "草原丘陵草甸"],
        srcref="需/11-world §1.5.1 灰穗联盟势力范围（OPEN-0244 ✅ 中心格归属；群系键 [技术值] 待业务表对齐）"),
    row("FACTION-LULING", CAP, "FACTION", 0, 1, refs=["山地石林", "荒漠", "沼泽", "海岸"],
        srcref="需/11-world §1.5.1 炉岭商盟势力范围（OPEN-0244 ✅ 中心格归属；群系键 [技术值] 待业务表对齐）"),
]

if unreal.EditorAssetLibrary.does_asset_exist(path):
    dt = unreal.EditorAssetLibrary.load_asset(path)
else:
    factory = unreal.DataTableFactory()
    factory.set_editor_property("struct", unreal.AnjiaoEconCfgRow.static_struct())
    dt = asset_tools.create_asset(asset_name="DT_EconCfg", package_path="/Game/Data",
                                  asset_class=unreal.DataTable, factory=factory)

if dt is not None:
    json_rows = []
    for r in rows:
        entry = {"Name": r["Id"]}
        entry.update(r)
        json_rows.append(entry)
    unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(dt, json.dumps(json_rows, ensure_ascii=False))
    unreal.EditorAssetLibrary.save_asset(path)
    unreal.log(f"[C13] DT_EconCfg filled {len(rows)} rows (6 price params + 2 factions; DRIFT/PREMIUM/冻结组留空).")
else:
    unreal.log_error("[C13] failed to create/load DT_EconCfg.")
