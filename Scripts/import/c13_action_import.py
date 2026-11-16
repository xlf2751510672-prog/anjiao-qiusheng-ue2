# Anjiao · 内容导入批（第五十八批）· DT_ActionCfg 行值导入（编辑器内执行，经 mcp_call.py）。
# 值来源（逐行 SourceRef 标注）：
#   执行时长 2 秒 ← 需/13-combat §2.3.4 加速类效果 [已定]（执行独立、不被比率缩短）；三段占比 §3.2.7 [初值] 归 OPEN-0016 校准
#   逐武器间隔 8 类 ← 需/13-combat §3.2.6 逐武器攻击间隔初值表 [初值]（OPEN-0237 ✅ 间隔=冷却；OPEN-0016 手感校准）
#   重弩装填 2.5s ← 需/36b-weapons R8（OPEN-0191 ✅ 装填 2s→2.5s）
#   站定 0.5s ← INT-STAND-STILL [已定]（成立边界 ⛔OPEN-0024 留接缝）；弩免站定 ← OPEN-0191 ✅
#   脱战 5s ← INT-COMBAT-STATE [初值]（OPEN-0238 ✅）
#   换装 13 槽 ← 需/24-equip-item §5.2（MAIN/OFF/RANGED 即时/战斗1秒；HEAD/HANDS/FEET/WAIST 3秒禁战斗；BODY 15秒禁战斗；饰品 2秒禁战斗）
# [技术值] 本批：IntervalMillis/StandThresholdMillis 千分之一秒列（承载 0.8–2.5s/0.5s 小数；代码同步改）；
#   粗粒度 ACT-*-ATTACK-MELEE/RANGED 行保留为 C8 兼容回落（近战=单手档 1.2s、远程=短弓档 1.0s），逐武器行选择归后续装配批。
#   ACT-EXEC-REACTION 时长无需求层权威值 ⇒ 不建行（⛔OPEN-0008，反应动作归 B11）。
# 用法：python -X utf8 Scripts/mcp_call.py Scripts/import/c13_action_import.py
import unreal
import json

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
path = "/Game/Data/DT_ActionCfg"

def row(rid, exec_s=0, attack=False, locks=False, reaction=False, interval_ms=0, reload_s=0,
        stand_ms=0, exempt=False, slot=0, swap_action="", swap_row="", combat_exit_s=0, srcref=""):
    return {"Id": rid, "ExecSeconds": exec_s, "bIsAttack": attack, "bLocksMovement": locks,
            "bIsReaction": reaction, "IntervalMillis": interval_ms, "ReloadSeconds": reload_s,
            "StandThresholdMillis": stand_ms, "bExempt": exempt, "Slot": slot,
            "SwapActionRowId": swap_action, "SwapRowId": swap_row,
            "CombatExitSeconds": combat_exit_s, "SourceRef": srcref}

EXEC_SRC = "需/13-combat §2.3.4 执行2秒 [已定]（三段占比 §3.2.7 [初值] 归 OPEN-0016）"
rows = [
    # ---- 粗粒度执行行（C8 兼容回落；逐武器行选择归后续装配批）----
    row("ACT-EXEC-ATTACK-MELEE", 2, True, True, srcref=EXEC_SRC + "；近战回落=单手档"),
    row("ACT-EXEC-ATTACK-RANGED", 2, True, True, srcref=EXEC_SRC + "；远程回落=短弓档"),
    row("ACT-INTERVAL-ATTACK-MELEE", interval_ms=1200, srcref="需/13-combat §3.2.6 单手档 1.2s [初值]（近战回落）"),
    row("ACT-INTERVAL-ATTACK-RANGED", interval_ms=1000, srcref="需/13-combat §3.2.6 短弓档 1.0s [初值]（远程回落）"),
    row("ACT-RELOAD-RANGED", reload_s=0, srcref="需/13-combat §3.2.6 短弓即时装填（重弩见 HEAVY-CROSSBOW 行）"),
    # ---- 逐武器 8 类（§3.2.6 全表 [初值]）----
    row("ACT-EXEC-LIGHT-MELEE", 2, True, True, srcref=EXEC_SRC),
    row("ACT-INTERVAL-LIGHT-MELEE", interval_ms=800, srcref="需/13-combat §3.2.6 轻近战 0.8s [初值]"),
    row("ACT-EXEC-ONEHAND", 2, True, True, srcref=EXEC_SRC),
    row("ACT-INTERVAL-ONEHAND", interval_ms=1200, srcref="需/13-combat §3.2.6 单手 1.2s [初值]"),
    row("ACT-EXEC-TWOHAND", 2, True, True, srcref=EXEC_SRC),
    row("ACT-INTERVAL-TWOHAND", interval_ms=1800, srcref="需/13-combat §3.2.6 双手 1.8s [初值]"),
    row("ACT-EXEC-SHORTBOW", 2, True, True, srcref=EXEC_SRC),
    row("ACT-INTERVAL-SHORTBOW", interval_ms=1000, srcref="需/13-combat §3.2.6 短弓 1.0s [初值]"),
    row("ACT-EXEC-LONGBOW", 2, True, True, srcref=EXEC_SRC),
    row("ACT-INTERVAL-LONGBOW", interval_ms=1400, srcref="需/13-combat §3.2.6 长弓 1.4s [初值]（需站定 0.5s）"),
    row("ACT-EXEC-HAND-CROSSBOW", 2, True, True, srcref=EXEC_SRC),
    row("ACT-INTERVAL-HAND-CROSSBOW", interval_ms=1200, srcref="需/13-combat §3.2.6 手弩 1.2s [初值]（免站定 OPEN-0191 ✅）"),
    row("ACT-EXEC-HEAVY-CROSSBOW", 2, True, True, srcref=EXEC_SRC),
    # 重弩间隔 2.5s 已含装填全额（§3.2.6 口径）⇒ 不另建 ACT-RELOAD 行（避免冷却双算；装填 2.5s 小数无法入整秒列，记报告项）。
    row("ACT-INTERVAL-HEAVY-CROSSBOW", interval_ms=2500, srcref="需/13-combat §3.2.6 重弩 2.5s [初值]（=装填值 36b R8，OPEN-0191 ✅）"),
    row("ACT-EXEC-FOCUS", 2, True, True, srcref=EXEC_SRC),
    row("ACT-INTERVAL-FOCUS", interval_ms=1200, srcref="需/13-combat §3.2.6 法器 1.2s [初值]（与单手齐）"),
    # ---- 站定 / 脱战 ----
    row("ACT-STAND-RANGED", stand_ms=500, exempt=False, srcref="INT-STAND-STILL 0.5s [已定]（边界 ⛔OPEN-0024；弩免站定归逐武器行选择接缝）"),
    row("ACT-COMBAT-EXIT", combat_exit_s=5, srcref="INT-COMBAT-STATE 最后锚点后 5s [初值]（OPEN-0238 ✅）"),
]

# ---- 换装锁 13 槽（需/24-equip-item §5.2；槽位序数照 EAnjiaoSlot）----
SLOTS = {  # 槽名: (序数, 非战斗秒, 战斗中允许, 战斗秒)
    "HEAD": (0, 3, False, 0), "NECK": (1, 2, False, 0), "CLOAK": (2, 2, False, 0),
    "BODY": (3, 15, False, 0), "HANDS": (4, 3, False, 0), "FEET": (5, 3, False, 0),
    "WAIST": (6, 3, False, 0), "RING_L": (7, 2, False, 0), "RING_R": (8, 2, False, 0),
    "AMULET": (9, 2, False, 0), "MAIN": (10, 0, True, 1), "OFF": (11, 0, True, 1),
    "RANGED": (12, 0, True, 1),
}
SWAP_ITEM_ROW = {"RING_L": "ITM-SWAP-RING", "RING_R": "ITM-SWAP-RING"}  # 双戒指共用一条 ITM-SWAP-RING
for name, (ordinal, ooc_s, in_combat, combat_s) in SLOTS.items():
    exec_id = f"ACT-EXEC-SWAP-{name}"
    lock_id = f"ACT-SWAP-LOCK-{name}"
    item_row = SWAP_ITEM_ROW.get(name, f"ITM-SWAP-{name}")
    src = f"需/24-equip-item §5.2 {name} 非战斗{'即时' if ooc_s == 0 else str(ooc_s) + '秒'}" + ("，战斗中1秒" if in_combat else "，战斗中禁止")
    if ooc_s > 0:
        # 非即时换装：建执行行（锁移动）；战斗态准入由 ITM-SWAP-* Flag 拒绝（先于起锁）。
        rows.append(row(exec_id, ooc_s, False, True, srcref=src))
        rows.append(row(lock_id, slot=ordinal, swap_action=exec_id, swap_row=item_row, srcref=src + "（槽位→动作行映射）"))
    else:
        # 即时换装（MAIN/OFF/RANGED）：不建执行行（避免零秒冷却误算）；战斗中 1 秒锁定归逐武器动作行选择接缝（报告项）。
        rows.append(row(lock_id, slot=ordinal, swap_action="", swap_row=item_row, srcref=src + "（即时；战斗1秒归接缝）"))

if unreal.EditorAssetLibrary.does_asset_exist(path):
    dt = unreal.EditorAssetLibrary.load_asset(path)
else:
    factory = unreal.DataTableFactory()
    factory.set_editor_property("struct", unreal.AnjiaoActionCfgRow.static_struct())
    dt = asset_tools.create_asset(asset_name="DT_ActionCfg", package_path="/Game/Data",
                                  asset_class=unreal.DataTable, factory=factory)

if dt is not None:
    json_rows = []
    for r in rows:
        entry = {"Name": r["Id"]}
        entry.update(r)
        json_rows.append(entry)
    unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(dt, json.dumps(json_rows, ensure_ascii=False))
    unreal.EditorAssetLibrary.save_asset(path)
    unreal.log(f"[C13] DT_ActionCfg filled {len(rows)} rows (exec/interval 8 classes + stand/combat + 13 swap locks).")
else:
    unreal.log_error("[C13] failed to create/load DT_ActionCfg.")
