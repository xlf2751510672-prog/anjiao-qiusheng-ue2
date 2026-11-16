# Anjiao · 内容导入批（第五十八批）· DT_FacilityCfg 行值导入（编辑器内执行，经 mcp_call.py）。
# 值来源（逐行 SourceRef 标注，需求库 20-SYSTEM/21-building + ADR-0028）：
#   拆除三模式 60%/50%/40% ← §3.5 [已定]（清残骸工时 8s 体力 4；降级退该级升级料 40%）
#   打断退料 放弃50%/被砸30% ← §3.1/§3.4 [已定]
#   扣料族序 背包→密封仓→地窖 ← §4.2.1（容器行 ID [技术值]：BAG-MAIN 创建链约定 + CONTAINER-* 派生接缝）
#   仓储减缓 ×0.6/×0.5/×0.25/×0.35 ← ADR-0028 第11条（OPEN-0231 ✅ [初值]；烘干架改判加工设施 第12条）
#   疾病 理智−5/日、体力恢复×0.5、移速−10%、3日自愈 ← ADR-0028 第13条（OPEN-0233 ✅ INT-DISEASE [初值]；效果侧不实现）
#   箭矢回收 40% ← §8.2 链E [已定]（OPEN-0026 准入已开，产物行 EQ-B-Am1）
#   基地规模 F0–F3 双因子 ← §3.6.2 [已定]（保护费冻结但规模判定已定；占地格/Tier 总和边界）
# 留空不填（⛔）：BUILD-*/UPGRADE-*/PRODUCTION-*/WEAR-L3-* 逐设施行（需业务表 127 行设施联动，归阶段2联动批）；
#   SCAN-*（扫描半径 30m 无消费点，结构留接缝）。
# 枚举序数：Kind BAND_EDGE=0/PERIOD=1/MULT=3/CAP=5；WearTrigger PER_PERIOD_DAY=0。
# 用法：python -X utf8 Scripts/mcp_call.py Scripts/import/c13_facility_import.py
import unreal
import json

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
path = "/Game/Data/DT_FacilityCfg"

BAND, PERIOD, MULT, CAP = 0, 1, 3, 5

def row(rid, kind, subject, numer=0, denum=1, lower=0, upper=0, seconds=0, flag=False,
        band="", refs=None, wear=0, srcref=""):
    return {"Id": rid, "Kind": kind, "Subject": subject, "Band": band, "WearTrigger": wear,
            "Numer": numer, "Denum": denum, "Lower": lower, "Upper": upper, "Seconds": seconds,
            "Flag": flag, "RefRowIds": refs or [], "RoundingMode": 0, "SourceRef": srcref}

rows = [
    # ---- 拆除三模式（退料率千分比；§3.5 [已定]）----
    row("FAC-DEMOLISH-INTACT", CAP, "DEMOLISH", 600, 1000, band="DEMOLISH",
        srcref="需/21-building §3.5 拆除完好退60%（工时/体力40%）[已定]"),
    row("FAC-DEMOLISH-RUBBLE", CAP, "DEMOLISH", 500, 1000, seconds=8, lower=4, band="CLEAR_RUBBLE",
        srcref="需/21-building §3.5 清砸毁残骸退50%+废料×2，固定8s体力4 [已定]"),
    row("FAC-DEMOLISH-DOWNGRADE", CAP, "DEMOLISH", 400, 1000, band="DOWNGRADE",
        srcref="需/21-building §3.5 降级退该级升级料40%（工时/体力25%）[已定]"),
    # ---- 打断原因退料率 ----
    row("FAC-INTERRUPT-ABANDON", CAP, "DEMOLISH", 500, 1000,
        srcref="需/21-building §3.1 玩家放弃退50%材料 [已定]"),
    row("FAC-INTERRUPT-SMASHED", CAP, "DEMOLISH", 300, 1000,
        srcref="需/21-building §3.4 被砸毁按已投入材料退30% [已定]"),
    row("FAC-INTERRUPT-SLOWDOWN", CAP, "DEMOLISH", 2000, 1000,
        srcref="需/21-building §3.2 体力不足降速50%（工时翻倍=2000千分比）[已定]"),
    # ---- 扣料族序（背包优先；容器行 ID [技术值]）----
    row("FAC-STORAGE-ORDER-DEFAULT", CAP, "STORAGE-ORDER", 0, 1,
        refs=["BAG-MAIN", "CONTAINER-FAC-密封仓", "CONTAINER-FAC-地窖", "CONTAINER-FAC-防腐地窖", "CONTAINER-FAC-冰窖"],
        srcref="需/21-building §4.2.1 扣料族序背包→密封→分类→木箱→地窖（容器行派生接缝 [技术值]）"),
    # ---- 仓储减缓四值（ADR-0028 第11条 OPEN-0231 ✅ [初值]；RefRowIds=设施行 ID）----
    row("FAC-SLOWDOWN-SEALED", MULT, "SLOWDOWN", 600, 1000, refs=["FAC-密封仓"],
        srcref="ADR-0028 第11条 密封仓腐坏速率×0.6 [初值]（OPEN-0231 ✅）"),
    row("FAC-SLOWDOWN-CELLAR", MULT, "SLOWDOWN", 500, 1000, refs=["FAC-地窖"],
        srcref="ADR-0028 第11条 地窖腐坏速率×0.5 [初值]（OPEN-0231 ✅）"),
    row("FAC-SLOWDOWN-ANTISEPTIC", MULT, "SLOWDOWN", 250, 1000, refs=["FAC-防腐地窖"],
        srcref="ADR-0028 第11条 防腐地窖腐坏速率×0.25 [初值]（OPEN-0231 ✅）"),
    row("FAC-SLOWDOWN-ICE", MULT, "SLOWDOWN", 350, 1000, refs=["FAC-冰窖"],
        srcref="ADR-0028 第11条 冰窖腐坏速率×0.35 [初值]（OPEN-0231 ✅）"),
    # ---- 疾病定义体（ADR-0028 第13条 OPEN-0233 ✅ INT-DISEASE [初值]；效果侧不实现，值供后续消费）----
    row("FAC-MEDICAL-DISEASE-SANITY", CAP, "MEDICAL", -5, 1,
        srcref="ADR-0028 第13条 疾病理智每日−5 [初值]（INT-DISEASE）"),
    row("FAC-MEDICAL-DISEASE-VIGOR", MULT, "MEDICAL", 500, 1000,
        srcref="ADR-0028 第13条 疾病体力恢复×0.5 [初值]（INT-DISEASE）"),
    row("FAC-MEDICAL-DISEASE-MOVE", MULT, "MEDICAL", 900, 1000,
        srcref="ADR-0028 第13条 疾病移速−10% [初值]（INT-DISEASE）"),
    row("FAC-MEDICAL-DISEASE-DURATION", PERIOD, "MEDICAL", 0, 1, seconds=3 * 2880,
        srcref="ADR-0028 第13条 疾病3游戏日自愈 [初值]（INT-DISEASE）"),
    row("FAC-MEDICAL-STEAM-ROOM", CAP, "MEDICAL", 0, 1, refs=["FAC-草药蒸汽房"],
        srcref="ADR-0028 第13条 蒸汽房为疾病解除入口（患病概率修正−60%归概率行接缝）"),
    row("FAC-MEDICAL-ALCHEMY", CAP, "MEDICAL", 0, 1, refs=["FAC-炼金台"],
        srcref="ADR-0028 第13条 炼金台药剂为疾病解除入口"),
    # ---- 箭矢回收（§8.2 链E [已定]；OPEN-0026 准入已开）----
    row("FAC-RECOVERY-ARROW", CAP, "RECOVERY", 400, 1000, refs=["EQ-B-Am1"],
        srcref="需/21-building §8.2 链E 战斗后现场回收40%未损箭矢 [已定]"),
    # ---- 基地规模 F0–F3 双因子（§3.6.2 [已定]；Lower/Upper=区间边界）----
    row("FAC-ASSESS-CELL-F0", BAND, "ASSESS", 0, 1, lower=0, upper=11, band="CELL-FACTOR",
        srcref="需/21-building §3.6.2 F0 占地≤11格 [已定]"),
    row("FAC-ASSESS-CELL-F1", BAND, "ASSESS", 0, 1, lower=12, upper=27, band="CELL-FACTOR",
        srcref="需/21-building §3.6.2 F1 占地12–27格 [已定]"),
    row("FAC-ASSESS-CELL-F2", BAND, "ASSESS", 0, 1, lower=28, upper=51, band="CELL-FACTOR",
        srcref="需/21-building §3.6.2 F2 占地28–51格 [已定]"),
    row("FAC-ASSESS-CELL-F3", BAND, "ASSESS", 0, 1, lower=52, upper=100000, band="CELL-FACTOR",
        srcref="需/21-building §3.6.2 F3 占地≥52格 [已定]"),
    row("FAC-ASSESS-TIER-F0", BAND, "ASSESS", 0, 1, lower=0, upper=12, band="TIER-FACTOR",
        srcref="需/21-building §3.6.2 F0 Tier总和≤12 [已定]"),
    row("FAC-ASSESS-TIER-F1", BAND, "ASSESS", 0, 1, lower=13, upper=30, band="TIER-FACTOR",
        srcref="需/21-building §3.6.2 F1 Tier总和13–30 [已定]"),
    row("FAC-ASSESS-TIER-F2", BAND, "ASSESS", 0, 1, lower=31, upper=60, band="TIER-FACTOR",
        srcref="需/21-building §3.6.2 F2 Tier总和31–60 [已定]"),
    row("FAC-ASSESS-TIER-F3", BAND, "ASSESS", 0, 1, lower=61, upper=100000, band="TIER-FACTOR",
        srcref="需/21-building §3.6.2 F3 Tier总和≥61 [已定]"),
]

if unreal.EditorAssetLibrary.does_asset_exist(path):
    dt = unreal.EditorAssetLibrary.load_asset(path)
else:
    factory = unreal.DataTableFactory()
    factory.set_editor_property("struct", unreal.AnjiaoFacilityCfgRow.static_struct())
    dt = asset_tools.create_asset(asset_name="DT_FacilityCfg", package_path="/Game/Data",
                                  asset_class=unreal.DataTable, factory=factory)

if dt is not None:
    json_rows = []
    for r in rows:
        entry = {"Name": r["Id"]}
        entry.update(r)
        json_rows.append(entry)
    unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(dt, json.dumps(json_rows, ensure_ascii=False))
    unreal.EditorAssetLibrary.save_asset(path)
    unreal.log(f"[C13] DT_FacilityCfg filled {len(rows)} rows (demolish/interrupt + storage order + 4 slowdown + 6 medical + recovery + 8 assess).")
else:
    unreal.log_error("[C13] failed to create/load DT_FacilityCfg.")
