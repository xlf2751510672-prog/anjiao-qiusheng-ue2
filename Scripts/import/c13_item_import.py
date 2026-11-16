# Anjiao · 内容导入批（第五十八批）· DT_ItemCfg 行值导入（编辑器内执行，经 mcp_call.py）。
# 值来源（逐行 SourceRef 标注，需求库 20-SYSTEM/24-equip-item）：
#   负重三档 ← §1.5 + 需/12-character §3.1.2c（承重 STR×7.5kg、×1.5 禁移；档边界为百分比声明行，判定走 API-CHR-005）
#   耐久五档 70/40/15 ← §3.3 [初值]；濒毁损耗×2 ← §3.3
#   损耗事件 ← §3.2 [初值]（命中−1/暴击−3/砍硬−5/被 hit−1/被暴击−3/格挡−2/摔落−5 取区间下界[技术值]/涉水−1每小时/极寒−1每10分钟/不维护−1每日）
#   材质耐久系数 M0×0.8/M1×1.0/M2×1.3/M3×1.6/M4×2.0 ← §1.4 [已定]
#   品质耐久系数 普通×1.0/优良×1.2/精制×1.5/独特×1.8 ← §1.3 [已定]
#   维修 材料25%/工时30%/体力30%CEIL/每3次−1/第6次起×1.5 ← §3.4.1 [已定]
#   保养 上油7日/磨刃5秒/打蜡7日[初值]/熏香1日 ← §3.4.2
#   换装 13 槽 ← §5.2（与 DT_ActionCfg 换装锁同批）
#   穿戴前置 AC−2/移速−10% ← §5.1 [已定]
# 留空不填（⛔）：STACK-KEY-*（OPEN-0066）、PROJ-CAP-*（OPEN-0026）、CW-*/WP-*（业务表列供给 OPEN-0229）、
#   TOOL-WEAR-*（OPEN-0230 次数轴已作废，单轴口径）、MITIG-*（OPEN-0226 空集）、WEAR-TYPED-*（§3.2.1 按护甲材质分类，
#   代码键为 M 档，映射待需求层澄清——报告项）、REPAIR-M4-MATERIAL（奇物材料行归业务表）。
# 枚举序数：Kind BAND_EDGE=0/PERIOD=1/RATE=2/MULT=3/FLAG=4/CAP=5；RoundingMode FLOOR=0/CEIL=1/ACCUMULATE=2；
#   WearCause HIT_DEALT=0…UNMAINTAINED=10。模拟秒：1 游戏日=2880、1 游戏小时=120。
# 用法：python -X utf8 Scripts/mcp_call.py Scripts/import/c13_item_import.py
import unreal
import json

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
path = "/Game/Data/DT_ItemCfg"

BAND, PERIOD, RATE, MULT, FLAG, CAP = 0, 1, 2, 3, 4, 5
FLOOR, CEIL = 0, 1

def row(rid, kind, subject, numer=0, denum=1, lower=0, upper=0, seconds=0, flag=False,
        band="", cause=0, dmg=0, rounding=FLOOR, srcref=""):
    return {"Id": rid, "Kind": kind, "Subject": subject, "Cause": cause, "DamageType": dmg,
            "Band": band, "Numer": numer, "Denum": denum, "Lower": lower, "Upper": upper,
            "Seconds": seconds, "Flag": flag, "RoundingMode": rounding, "SourceRef": srcref}

rows = [
    # ---- 负重三档（百分比声明行；判定走 API-CHR-005 容量，EncumbranceBandOf 不复算）----
    row("ITM-BAND-ENCUMBRANCE-NORMAL", BAND, "ENC", 0, 1, 0, 99, band="NORMAL",
        srcref="需/24-equip-item §1.5 + 需/12-character §3.1.2c 承重内 [已定]"),
    row("ITM-BAND-ENCUMBRANCE-OVERLOADED", BAND, "ENC", 0, 1, 100, 149, band="OVERLOADED",
        srcref="需/12-character §3.1.2c 超重移速−25% [初值]"),
    row("ITM-BAND-ENCUMBRANCE-IMMOBILE", BAND, "ENC", 0, 1, 150, 1000, band="IMMOBILE",
        srcref="需/12-character §3.1.2c 承重×1.5 禁移 [初值]"),
    # ---- 耐久五档（百分比区间）----
    row("ITM-BAND-DURA-GOOD", BAND, "DURA-BAND", 0, 1, 70, 100, band="GOOD", srcref="需/24-equip-item §3.3 良好 100–70% [初值]"),
    row("ITM-BAND-DURA-WORN", BAND, "DURA-BAND", 0, 1, 40, 69, band="WORN", srcref="需/24-equip-item §3.3 磨损 69–40% [初值]"),
    row("ITM-BAND-DURA-DAMAGED", BAND, "DURA-BAND", 0, 1, 15, 39, band="DAMAGED", srcref="需/24-equip-item §3.3 破损 39–15%（伤害−1/AC−1/盾减半）[初值]"),
    row("ITM-BAND-DURA-FAILING", BAND, "DURA-BAND", 0, 1, 1, 14, band="FAILING", srcref="需/24-equip-item §3.3 濒毁 14–1%（损耗×2）[初值]"),
    row("ITM-BAND-DURA-BROKEN", BAND, "DURA-BAND", 0, 1, 0, 0, band="BROKEN", srcref="需/24-equip-item §3.3 损毁 0%（失效不消失）[初值]"),
    # ---- 损耗事件（RATE：Numer=每次损耗量）----
    row("ITM-WEAR-HIT-DEALT", RATE, "WEAR", 1, 1, cause=0, srcref="需/24-equip-item §3.2 命中一次−1 [初值]"),
    row("ITM-WEAR-CRIT-DEALT", RATE, "WEAR", 3, 1, cause=1, srcref="需/24-equip-item §3.2 暴击命中−3 [初值]"),
    row("ITM-WEAR-CHOP-HARD", RATE, "WEAR", 5, 1, cause=2, srcref="需/24-equip-item §3.2 砍硬目标−5 [初值]"),
    row("ITM-WEAR-HIT-TAKEN", RATE, "WEAR", 1, 1, cause=3, srcref="需/24-equip-item §3.2 被命中一次−1 [初值]"),
    row("ITM-WEAR-CRIT-TAKEN", RATE, "WEAR", 3, 1, cause=4, srcref="需/24-equip-item §3.2 暴击被打中−3 [初值]"),
    row("ITM-WEAR-TYPED-HIT", RATE, "WEAR", 1, 1, cause=5, srcref="需/24-equip-item §3.2 特定类型基准1×材质抗性行（WEAR-TYPED-* 映射待澄清，报告项）"),
    row("ITM-WEAR-BLOCK-SUCCESS", RATE, "WEAR", 2, 1, cause=6, srcref="需/24-equip-item §3.2 格挡成功−2 [初值]"),
    row("ITM-WEAR-FALL", RATE, "WEAR", 5, 1, cause=7, srcref="需/24-equip-item §3.2 摔落−5~−15 取区间下界 [初值][技术值]（高度标度归实装期）"),
    row("ITM-WEAR-WATER-EXPOSURE", RATE, "WEAR", 1, 1, cause=8, srcref="需/24-equip-item §3.2 涉水/雨−1每小时（上油可免）[初值]"),
    row("ITM-WEAR-COLD-EXPOSURE", RATE, "WEAR", 1, 1, cause=9, srcref="需/24-equip-item §3.2 极寒−1每10分钟（皮革冻裂）[初值]"),
    row("ITM-WEAR-UNMAINTAINED", RATE, "WEAR", 1, 1, cause=10, srcref="需/24-equip-item §3.2 长期不维护−1每日 [初值]"),
    row("ITM-WEAR-MULT-FAILING", MULT, "WEAR", 2, 1, srcref="需/24-equip-item §3.3 濒毁档损耗×2 [初值]"),
    # ---- 材质耐久系数（§1.4 [已定]）----
    row("ITM-MAT-M0", MULT, "MATERIAL-DURA", 800, 1000, band="M0", srcref="需/24-equip-item §1.4 M0 耐久×0.8 [已定]"),
    row("ITM-MAT-M1", MULT, "MATERIAL-DURA", 1000, 1000, band="M1", srcref="需/24-equip-item §1.4 M1 耐久×1.0 [已定]"),
    row("ITM-MAT-M2", MULT, "MATERIAL-DURA", 1300, 1000, band="M2", srcref="需/24-equip-item §1.4 M2 耐久×1.3 [已定]"),
    row("ITM-MAT-M3", MULT, "MATERIAL-DURA", 1600, 1000, band="M3", srcref="需/24-equip-item §1.4 M3 耐久×1.6 [已定]"),
    row("ITM-MAT-M4", MULT, "MATERIAL-DURA", 2000, 1000, band="M4", srcref="需/24-equip-item §1.4 M4 耐久×2.0 [已定]"),
    # ---- 品质耐久系数（§1.3 [已定]）----
    row("ITM-QUAL-NORMAL", MULT, "QUALITY-DURA", 1000, 1000, band="NORMAL", srcref="需/24-equip-item §1.3 普通×1.0 [已定]"),
    row("ITM-QUAL-FINE", MULT, "QUALITY-DURA", 1200, 1000, band="FINE", srcref="需/24-equip-item §1.3 优良×1.2 [已定]"),
    row("ITM-QUAL-REFINED", MULT, "QUALITY-DURA", 1500, 1000, band="REFINED", srcref="需/24-equip-item §1.3 精制×1.5 [已定]"),
    row("ITM-QUAL-UNIQUE", MULT, "QUALITY-DURA", 1800, 1000, band="UNIQUE", srcref="需/24-equip-item §1.3 独特×1.8 [已定]"),
    # ---- 维修（§3.4.1 [已定]）----
    row("ITM-REPAIR-MATERIAL-RATIO", CAP, "REPAIR", 25, 1, srcref="需/24-equip-item §3.4.1 维修材料=25%原配方×缺损比 [已定]"),
    row("ITM-REPAIR-TIME-RATIO", CAP, "REPAIR", 30, 1, srcref="需/24-equip-item §3.4.1 维修工时=30%原制作×缺损比 [已定]"),
    row("ITM-REPAIR-VIGOR-RATIO", CAP, "REPAIR", 30, 1, rounding=CEIL, srcref="需/24-equip-item §3.4.1 维修体力=30%制作体力向上取整 [已定]"),
    row("ITM-REPAIR-DECAY-EVERY", CAP, "REPAIR", 3, 1, srcref="需/24-equip-item §3.4.1 每3次维修上限−1 [已定]"),
    row("ITM-REPAIR-DECAY-AMOUNT", CAP, "REPAIR", 1, 1, srcref="需/24-equip-item §3.4.1 每次衰减1点 [已定]"),
    row("ITM-REPAIR-SURCHARGE-FROM", CAP, "REPAIR", 6, 1, srcref="需/24-equip-item §3.4.1 第6次维修起加价 [已定]"),
    row("ITM-REPAIR-SURCHARGE-MULT", CAP, "REPAIR", 150, 1, srcref="需/24-equip-item §3.4.1 加价×1.5（百分比基值100）[已定]"),
    row("ITM-REPAIR-BASE", CAP, "REPAIR", 100, 1, srcref="需/24-equip-item §3.4.1 百分比基值100（走表不裸写）"),
    # ---- 保养（§3.4.2；Seconds=效果期模拟秒）----
    row("ITM-MAINT-OIL", PERIOD, "MAINT", 0, 1, seconds=7 * 2880, srcref="需/24-equip-item §3.4.2 上油免锈蚀7日 [已定]"),
    row("ITM-MAINT-SHARPEN", PERIOD, "MAINT", 0, 1, seconds=5, srcref="需/24-equip-item §3.4.2 磨刃5秒（伤害骰取高一次，效果归B11）"),
    row("ITM-MAINT-WAX", PERIOD, "MAINT", 0, 1, seconds=7 * 2880, srcref="需/24-equip-item §3.4.2 打蜡保持WP防冻裂（时长7日 [初值][技术值]）"),
    row("ITM-MAINT-FUMIGATE", PERIOD, "MAINT", 0, 1, seconds=2880, srcref="需/24-equip-item §3.4.2 熏香SC−2持续1日 [初值]"),
    # ---- 换装 13 槽（§5.2；Seconds=非战斗耗时，Flag=战斗内允许）----
    row("ITM-SWAP-MAIN", PERIOD, "SWAP", 0, 1, seconds=0, flag=True, srcref="需/24-equip-item §5.2 MAIN 即时/战斗1秒（战斗耗时归动作行接缝）"),
    row("ITM-SWAP-OFF", PERIOD, "SWAP", 0, 1, seconds=0, flag=True, srcref="需/24-equip-item §5.2 OFF 即时/战斗1秒"),
    row("ITM-SWAP-RANGED", PERIOD, "SWAP", 0, 1, seconds=0, flag=True, srcref="需/24-equip-item §5.2 RANGED 即时/战斗1秒"),
    row("ITM-SWAP-HEAD", PERIOD, "SWAP", 0, 1, seconds=3, flag=False, srcref="需/24-equip-item §5.2 HEAD 3秒/战斗禁止"),
    row("ITM-SWAP-HANDS", PERIOD, "SWAP", 0, 1, seconds=3, flag=False, srcref="需/24-equip-item §5.2 HANDS 3秒/战斗禁止"),
    row("ITM-SWAP-FEET", PERIOD, "SWAP", 0, 1, seconds=3, flag=False, srcref="需/24-equip-item §5.2 FEET 3秒/战斗禁止"),
    row("ITM-SWAP-WAIST", PERIOD, "SWAP", 0, 1, seconds=3, flag=False, srcref="需/24-equip-item §5.2 WAIST 3秒/战斗禁止"),
    row("ITM-SWAP-BODY", PERIOD, "SWAP", 0, 1, seconds=15, flag=False, srcref="需/24-equip-item §5.2 BODY 15秒/战斗禁止（临战换甲不可行）"),
    row("ITM-SWAP-NECK", PERIOD, "SWAP", 0, 1, seconds=2, flag=False, srcref="需/24-equip-item §5.2 NECK 2秒/战斗禁止"),
    row("ITM-SWAP-CLOAK", PERIOD, "SWAP", 0, 1, seconds=2, flag=False, srcref="需/24-equip-item §5.2 CLOAK 2秒/战斗禁止"),
    row("ITM-SWAP-RING", PERIOD, "SWAP", 0, 1, seconds=2, flag=False, srcref="需/24-equip-item §5.2 RING 2秒/战斗禁止（双戒指共用）"),
    row("ITM-SWAP-AMULET", PERIOD, "SWAP", 0, 1, seconds=2, flag=False, srcref="需/24-equip-item §5.2 AMULET 2秒/战斗禁止"),
    # ---- 穿戴前置（§5.1 [已定]：Numer=AC 降额，Lower/Upper=移速比率）----
    row("ITM-PREREQ-STR", MULT, "PREREQ", -2, 1, lower=900, upper=1000, srcref="需/24-equip-item §5.1 力量未达：AC−2、移速−10% [已定]"),
]

if unreal.EditorAssetLibrary.does_asset_exist(path):
    dt = unreal.EditorAssetLibrary.load_asset(path)
else:
    factory = unreal.DataTableFactory()
    factory.set_editor_property("struct", unreal.AnjiaoItemCfgRow.static_struct())
    dt = asset_tools.create_asset(asset_name="DT_ItemCfg", package_path="/Game/Data",
                                  asset_class=unreal.DataTable, factory=factory)

if dt is not None:
    json_rows = []
    for r in rows:
        entry = {"Name": r["Id"]}
        entry.update(r)
        json_rows.append(entry)
    unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(dt, json.dumps(json_rows, ensure_ascii=False))
    unreal.EditorAssetLibrary.save_asset(path)
    unreal.log(f"[C13] DT_ItemCfg filled {len(rows)} rows (3 enc + 5 dura + 12 wear + 9 factors + 8 repair + 4 maint + 12 swap + 1 prereq).")
else:
    unreal.log_error("[C13] failed to create/load DT_ItemCfg.")
