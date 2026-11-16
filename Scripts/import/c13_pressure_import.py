# Anjiao · 内容导入批（第五十八批）· DT_PressureCfg 行值导入（编辑器内执行，经 mcp_call.py）。
# 值来源（逐行 SourceRef 标注，需求库 = anjiao-qiusheng-design）：
#   档边界 ← 需/12-character §3.5.1/3.5.2/3.5.3 阈值效果表（饥饿 >90/<50/<30/<15/=0；体力 0；理智 <80/<40/<20/<10 无归零档）
#   上限 100+调整值×5 ← §3.5 基础数值；代谢 40+CON×2 封顶 80 ← §3.5.1（OPEN-0056 ✅）
#   体力恢复 (5+CON)/5 每 5 秒定点累加 ← §3.5.2 取整口径（OPEN-0223 ✅ ADR-0028 第 3 条 ACCUMULATE）
#   负重 STR×7.5kg / ×1.5 禁移 ← §3.1.2c [初值]；超载扣饥饿暂不启用 ← §3.1.2c [已定]
#   饥饿归零每 2 秒扣 2 HP ← §3.5.1（OPEN-0228 ✅ ADR-0028 第 8 条）；黑暗每 2 秒扣 1 理智 ← §3.5.3
#   理智日增封顶 +30 ← §3.5.3 [初值]；饥饿<15 理智随时间降低 ← §3.5.1 阈值表
#   休息参数 ← 需/13-combat §2.3.8（短休 10 实时分钟=600 模拟秒 [初值]、半量体力、长休理智+30、代谢×0.5）
#   长休 HP 基础 50% 下限 ← 需/13-combat §2.3.8（载体档行 PRS-MULT-REST-LONG-HP-<设施行ID> 随业务表补）
# 枚举序数：Pressure HUNGER=0/VIGOR=1/SANITY=2；Kind BAND_EDGE=0/PERIOD=1/RATE=2/MULT=3/FLAG=4/CAP=5；
#           RoundingMode FLOOR=0/CEIL=1/ACCUMULATE=2；Band 序数照 EAnjiaoPressureBand（13 成员）。
# 用法：python -X utf8 Scripts/mcp_call.py Scripts/import/c13_pressure_import.py
# 幂等：整表替换重填（同 C6~C11 手法）。
import unreal
import json

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
path = "/Game/Data/DT_PressureCfg"

H, V, S = 0, 1, 2  # Pressure
BAND, PERIOD, RATE, MULT, FLAG, CAP = 0, 1, 2, 3, 4, 5  # Kind
ACCUMULATE = 2
# Band 序数（EAnjiaoPressureBand）
HS, HST, HL, HVL, HC, HE, VR, VE, SS, SST, SU, SF, SB = range(13)

def row(rid, pressure, kind, numer, denum=1, lower=0, upper=0, band=HS, rounding=0, srcref=""):
    return {"Id": rid, "Pressure": pressure, "Kind": kind, "Lower": lower, "Upper": upper,
            "Numer": numer, "Denum": denum, "RoundingMode": rounding, "Band": band, "SourceRef": srcref}

rows = [
    # ---- 饥饿六档（>90 饱腹 / 50–90 稳定 / 30–49 偏低 / 15–29 很低 / 1–14 危急 / 0 归零）----
    row("PRS-BAND-HUNGER-SATED", H, BAND, 0, 1, 91, 1000, HS, 0, "需/12-character §3.5.1 阈值 >90 体力恢复翻倍"),
    row("PRS-BAND-HUNGER-STABLE", H, BAND, 0, 1, 50, 90, HST, 0, "需/12-character §3.5.1 阈值 50–90（<50 停环位恢复）"),
    row("PRS-BAND-HUNGER-LOW", H, BAND, 0, 1, 30, 49, HL, 0, "需/12-character §3.5.1 阈值 30–49（<30 体力恢复减半）"),
    row("PRS-BAND-HUNGER-VERYLOW", H, BAND, 0, 1, 15, 29, HVL, 0, "需/12-character §3.5.1 阈值 15–29"),
    row("PRS-BAND-HUNGER-CRITICAL", H, BAND, 0, 1, 1, 14, HC, 0, "需/12-character §3.5.1 阈值 <15 理智随时间降低"),
    row("PRS-BAND-HUNGER-EMPTY", H, BAND, 0, 1, 0, 0, HE, 0, "需/12-character §3.5.1 阈值 =0 每2秒扣2HP（OPEN-0228 ✅）"),
    # ---- 体力两档 ----
    row("PRS-BAND-VIGOR-READY", V, BAND, 0, 1, 1, 1000, VR, 0, "需/12-character §3.5.2 体力 >0"),
    row("PRS-BAND-VIGOR-EXHAUSTED", V, BAND, 0, 1, 0, 0, VE, 0, "需/12-character §3.5.2 体力耗尽效果 [已定]"),
    # ---- 理智五档（无归零档，0 落 BROKEN）----
    row("PRS-BAND-SANITY-STABLE", S, BAND, 0, 1, 80, 1000, SS, 0, "需/12-character §3.5.3 阈值 ≥80"),
    row("PRS-BAND-SANITY-STRAINED", S, BAND, 0, 1, 40, 79, SST, 0, "需/12-character §3.5.3 阈值 <80 停偏高阶环位"),
    row("PRS-BAND-SANITY-UNNERVED", S, BAND, 0, 1, 20, 39, SU, 0, "需/12-character §3.5.3 阈值 <40 概率刷克苏鲁"),
    row("PRS-BAND-SANITY-FRAGILE", S, BAND, 0, 1, 10, 19, SF, 0, "需/12-character §3.5.3 阈值 <20 停环位+更强刷新"),
    row("PRS-BAND-SANITY-BROKEN", S, BAND, 0, 1, 0, 9, SB, 0, "需/12-character §3.5.3 阈值 <10 无法施法（无归零档）"),
    # ---- 周期 ----
    row("PRS-PERIOD-VIGOR-REGEN", V, PERIOD, 5, 1, 0, 0, VR, 0, "需/12-character §3.5.2 每5秒恢复（取整口径 OPEN-0223 ✅）"),
    row("PRS-PERIOD-HUNGER-METABOLISM", H, PERIOD, 2880, 1, 0, 0, HS, 0, "需/12-character §3.5.1 每日基准代谢（日锚点结算，本行仅周期声明）"),
    row("PRS-PERIOD-HUNGER-HP", H, PERIOD, 2, 1, 0, 0, HE, 0, "需/12-character §3.5.1 归零每2秒扣HP（OPEN-0228 ✅）"),
    row("PRS-PERIOD-SANITY-DARK", S, PERIOD, 2, 1, 0, 0, SS, 0, "需/12-character §3.5.3 黑暗每2秒扣1理智（环境池）"),
    # ---- 速率（体力恢复分子 5+CON，分母 5，定点累加）----
    row("PRS-RATE-VIGOR-REGEN", V, RATE, 5, 5, 0, 0, VR, ACCUMULATE, "需/12-character §3.5.2 取整口径 [已定]（OPEN-0223 ✅ ADR-0028 第3条）"),
    # ---- 封顶 ----
    row("PRS-CAP-HUNGER-DAILY", H, CAP, 80, 1, 0, 0, HS, 0, "需/12-character §3.5.1 单日总消耗封顶80（OPEN-0056 ✅）"),
    row("PRS-CAP-SANITY-DAILY", S, CAP, 30, 1, 0, 0, SS, 0, "需/12-character §3.5.3 全局日增上限+30 [初值]"),
    row("PRS-CAP-HUNGER-BASE", H, CAP, 100, 1, 0, 0, HS, 0, "需/12-character §3.5.1 上限=100+体质调整值×5"),
    row("PRS-CAP-VIGOR-BASE", V, CAP, 100, 1, 0, 0, VR, 0, "需/12-character §3.5.2 上限=100+体质调整值×5"),
    row("PRS-CAP-SANITY-BASE", S, CAP, 100, 1, 0, 0, SS, 0, "需/12-character §3.5.3 上限=100+智力调整值×5"),
    row("PRS-CAP-CARRY-PERSTR", H, CAP, 15, 2, 0, 0, HS, 0, "需/12-character §3.1.2c 承重=力量×7.5kg [初值]"),
    row("PRS-CAP-HUNGER-METABASE", H, CAP, 40, 1, 0, 0, HS, 0, "需/12-character §3.5.1 每日基准=40+体质调整值×2（OPEN-0056 ✅）"),
    row("PRS-CAP-HUNGER-HPAMT", H, CAP, 2, 1, 0, 0, HE, 0, "需/12-character §3.5.1 归零每次扣2HP（内部衰竭，OPEN-0228 ✅）"),
    # ---- 倍率 ----
    row("PRS-MULT-CAP-PERMOD", H, MULT, 5, 1, 0, 0, HS, 0, "需/12-character §3.5 上限每调整值+5"),
    row("PRS-MULT-HUNGER-METAPERMOD", H, MULT, 2, 1, 0, 0, HS, 0, "需/12-character §3.5.1 代谢每体质调整值+2（OPEN-0056 ✅）"),
    row("PRS-MULT-LONGREST-METABOLISM", H, MULT, 1, 2, 0, 0, HS, 0, "需/12-character §3.5.1 长休代谢×0.5（OPEN-0057 ✅）"),
    row("PRS-MULT-VIGOR-DOUBLED", V, MULT, 2, 1, 0, 0, VR, 0, "需/12-character §3.5.1 饥饿>90 体力恢复翻倍"),
    row("PRS-MULT-VIGOR-HALVED", V, MULT, 1, 2, 0, 0, VR, 0, "需/12-character §3.5.1 饥饿<30 体力恢复减半"),
    row("PRS-MULT-CARRY-STOP", H, MULT, 3, 2, 0, 0, HS, 0, "需/12-character §3.1.2c 绝对上限=承重×1.5 禁移 [初值]"),
    # ---- 开关 ----
    row("PRS-FLAG-SANITY-DECAY", H, FLAG, 1, 1, 0, 0, HC, 0, "需/12-character §3.5.1 饥饿<15 理智随时间降低（生理池）"),
    row("PRS-FLAG-OVERLOAD-DRAIN", H, FLAG, 0, 1, 0, 0, HS, 0, "需/12-character §3.1.2c 超载扣饥饿暂不启用 [已定]"),
    row("PRS-FLAG-SPAWN-ROLL", H, FLAG, 1, 1, 0, 0, HS, 0, "需/12-character §3.5.3 理智<40 概率刷新克苏鲁（结构行，判定归 MOD-ECO）"),
    # ---- C12 休息参数（载体档行随业务表补）----
    row("PRS-PERIOD-REST-SHORT", V, PERIOD, 600, 1, 0, 0, VR, 0, "需/13-combat §2.3.8 短休10实时分钟=600模拟秒 [初值]"),
    row("PRS-MULT-REST-SHORT-VIGOR", V, MULT, 1, 2, 0, 0, VR, 0, "需/13-combat §2.3.8 短休恢复1/2最大体力 [已定]"),
    row("PRS-MULT-REST-LONG-HP", H, MULT, 1, 2, 0, 0, HS, 0, "需/13-combat §2.3.8 长休HP无床载体取50%下限（载体档行另补）"),
    row("PRS-CAP-REST-LONG-SANITY", S, CAP, 30, 1, 0, 0, SS, 0, "需/13-combat §2.3.8 长休理智+30（受日增封顶 INV-05）"),
]

if unreal.EditorAssetLibrary.does_asset_exist(path):
    dt = unreal.EditorAssetLibrary.load_asset(path)
else:
    factory = unreal.DataTableFactory()
    factory.set_editor_property("struct", unreal.AnjiaoPressureCfgRow.static_struct())
    dt = asset_tools.create_asset(asset_name="DT_PressureCfg", package_path="/Game/Data",
                                  asset_class=unreal.DataTable, factory=factory)

if dt is not None:
    json_rows = []
    for r in rows:
        entry = {"Name": r["Id"]}
        entry.update(r)
        json_rows.append(entry)
    unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(dt, json.dumps(json_rows, ensure_ascii=False))
    unreal.EditorAssetLibrary.save_asset(path)
    unreal.log(f"[C13] DT_PressureCfg filled {len(rows)} rows (13 band + 4 period + 1 rate + 8 cap + 6 mult + 3 flag + 4 rest).")
else:
    unreal.log_error("[C13] failed to create/load DT_PressureCfg.")
