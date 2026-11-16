# Anjiao2 · 重建 R5（第六十四批）· PIE 全链复验冒烟（编辑器内执行，经 mcp_call.py）。
# [玩测脚手架] 真实 UI 按钮 + Enhanced Input 注入走 创建→移动→攻击→采集→休息→存档→读档；
#   读权威子系统状态验证（R5 新增 PlaytestRead* 只读反射口，零规则零写，同第五十九批 PlaytestReadHp 先例）。
# 时序口径：Python 调用阻塞游戏线程 ⇒ 注入与读取分次独立 MCP 调用；
#   inject_action 排队单帧（下一输入帧应用、再下一帧释放）；inject_action_for 持续注入不降后台帧率。
# 用法：python -X utf8 Scripts/mcp_call.py Scripts/r5_step_<阶段>.py（薄入口 import 本模块 run(阶段)）
#   阶段 ∈ setup | create | move | move2 | attack | attack_burst | gather | short_rest | long_rest | save | load | status | stop
#   引擎内执行无 argv ⇒ 每阶段一个薄入口文件；注入与读取分次独立调用（时序口径见上）。
import unreal
import json
import time
import math

CELL = 200.0
IA_MOVE = "/Game/Input/Actions/IA_Move"
IA_ATTACK = "/Game/Input/IA_Attack"
IA_GATHER = "/Game/Input/IA_Gather"


def pie_world():
    info = json.loads(unreal.PIEActorService.resolve_world("server"))
    if not info.get("success"):
        return None
    return unreal.load_object(None, info["world_path"])


def pawns(w):
    return unreal.GameplayStatics.get_all_actors_of_class(w, unreal.AnjiaoCharacterPawn)


def dummies(w):
    return unreal.GameplayStatics.get_all_actors_of_class(w, unreal.AnjiaoPlaytestDummy)


def find_widget(class_name):
    for obj in unreal.ObjectIterator(unreal.UserWidget):
        fn = obj.get_full_name()
        if "Default__" not in fn and class_name in fn:
            return obj
    return None


def click(w, button_name):
    menu = find_widget("AnjiaoMenuWidget")
    if menu is None:
        print("MENU_NONE")
        return False
    btn = unreal.load_object(None, menu.get_path_name() + ".WidgetTree." + button_name)
    if btn is None:
        print("BUTTON_MISSING:", button_name)
        return False
    btn.on_clicked.broadcast()
    return True


def call(w, obj_path, func, args="{}"):
    res = json.loads(unreal.PIEActorService.call_function("server", obj_path, func, args))
    if res.get("success") and res.get("executed_locally"):
        return res.get("return")
    print("CALL_FAIL:", func, res.get("error_code"), res.get("message"))
    return None


def sub_path(w, cls_name):
    # 引擎 Python 未暴露 SubsystemBlueprintLibrary ⇒ ObjectIterator 按 PIE 世界前缀过滤
    # （编辑器世界同名子系统不带 UEDPIE 前缀，天然排除）。
    short = cls_name.rsplit(".", 1)[-1]
    prefix = w.get_path_name() + ":"
    for obj in unreal.ObjectIterator(unreal.Subsystem):
        fn = obj.get_full_name()
        if "Default__" in fn:
            continue
        parts = fn.split(" ", 1)
        if len(parts) == 2 and parts[0] == short and parts[1].startswith(prefix):
            return obj.get_path_name()
    return None


def gi_sub_path(w, cls_name):
    gi = unreal.GameplayStatics.get_game_instance(w)
    if gi is None:
        return None
    short = cls_name.rsplit(".", 1)[-1]
    prefix = gi.get_path_name() + "."
    for obj in unreal.ObjectIterator(unreal.Subsystem):
        fn = obj.get_full_name()
        if "Default__" in fn:
            continue
        parts = fn.split(" ", 1)
        if len(parts) == 2 and parts[0] == short and parts[1].startswith(prefix):
            return obj.get_path_name()
    return None


def pawn_loc(w):
    ps = pawns(w)
    if not ps:
        return None
    loc = ps[0].get_actor_location()
    return (round(loc.x, 1), round(loc.y, 1), round(loc.z, 1))


def pawn_cell(w):
    loc = pawn_loc(w)
    if loc is None:
        return None
    return (math.floor(loc[0] / CELL), math.floor(loc[1] / CELL))


def player_start_cell(w):
    starts = unreal.GameplayStatics.get_all_actors_of_class(w, unreal.PlayerStart)
    if not starts:
        return (-5, -5)  # R4 实测出生 (-1000,-1000,96) 的保守回落
    loc = starts[0].get_actor_location()
    return (math.floor(loc.x / CELL), math.floor(loc.y / CELL))


def dummy_hp(w):
    ds = dummies(w)
    if not ds:
        return None
    return call(w, ds[0].get_path_name() + ".Damageable", "PlaytestReadHp")


def parse_import_text(s):
    """极简 ImportText 解析（(Key=Value,Key=(...)) 嵌套结构；值无逗号/括号歧义）。"""
    pos = 0

    def skip_ws():
        nonlocal pos
        while pos < len(s) and s[pos] in " \t\r\n":
            pos += 1

    def parse_value():
        nonlocal pos
        skip_ws()
        if pos < len(s) and s[pos] == "(":
            pos += 1
            d = {}
            skip_ws()
            while pos < len(s) and s[pos] != ")":
                k = parse_token()
                skip_ws()
                if pos < len(s) and s[pos] == "=":
                    pos += 1
                    d[k] = parse_value()
                else:
                    d[k] = True
                skip_ws()
                if pos < len(s) and s[pos] == ",":
                    pos += 1
            pos += 1  # ')'
            return d
        return parse_token()

    def parse_token():
        nonlocal pos
        start = pos
        while pos < len(s) and s[pos] not in "=,() \t\r\n":
            pos += 1
        return s[start:pos]

    return parse_value()


def hud_snapshot(w):
    hud = find_widget("AnjiaoHudWidget")
    if hud is None:
        return None
    r = call(w, hud.get_path_name(), "GetHudReadout")
    if isinstance(r, str):
        t = r.strip()
        if t.startswith("{"):
            try:
                return json.loads(t)
            except (json.JSONDecodeError, ValueError):
                return None
        if t.startswith("("):
            try:
                return parse_import_text(t)
            except Exception:
                print("HUD_PARSE_FAIL:", t[:200])
                return None
        return None
    return r


def inject(action, x=1.0, y=0.0):
    r = unreal.InputService.inject_action(action, x, y, 0.0, -1)
    return json.loads(r) if isinstance(r, str) else r


def hold(action, seconds, x=1.0, y=0.0):
    r = unreal.InputService.inject_action_for(action, seconds, x, y, 0.0, -1)
    return json.loads(r) if isinstance(r, str) else r


def authority_snapshot(w):
    """读权威子系统状态（R5 只读反射口；全部经既有读口转抄，零规则零写）。"""
    out = {}
    clock = gi_sub_path(w, "/Script/AnjiaoSim.AnjiaoClockSubsystem")
    if clock:
        out["sim_seconds"] = call(w, clock, "PlaytestReadSimSeconds")
    item = sub_path(w, "/Script/AnjiaoSim.AnjiaoItemSubsystem")
    if item:
        out["item_count"] = call(w, item, "PlaytestReadItemCount")
    fac = sub_path(w, "/Script/AnjiaoSim.AnjiaoFacilitySubsystem")
    if fac:
        out["facility_count"] = call(w, fac, "PlaytestReadFacilityCount")
    gate = sub_path(w, "/Script/AnjiaoSim.AnjiaoActionGateSubsystem")
    if gate:
        out["blocks_save"] = call(w, gate, "PlaytestReadBlocksSave")
    save = gi_sub_path(w, "/Script/AnjiaoSave.AnjiaoSaveSubsystem")
    if save:
        out["slot_count"] = call(w, save, "PlaytestReadSlotCount")
        out["recent_auto_slot"] = call(w, save, "PlaytestReadMostRecentAutoSlot")
        out["flush_count"] = call(w, save, "PlaytestReadFlushCount")
    ps = pawns(w)
    if ps:
        char = ps[0].get_path_name() + ".Character"
        out["hit_dice_spent"] = call(w, char, "PlaytestReadHitDiceSpent")
        out["vigor"] = call(w, char, "PlaytestReadVigor")
        out["player_hp"] = call(w, ps[0].get_path_name() + ".Damageable", "PlaytestReadHp")
        # HUD 转抄快照只在角色就位后读（创建前读会触发容量解析器守卫断言，第五十九批同坑）。
        hud = hud_snapshot(w)
        if hud:
            def hg(struct_key, field):
                st = hud.get(struct_key, hud.get(struct_key.lower(), {}))
                if not isinstance(st, dict):
                    return None
                return st.get(field, st.get(field.lower()))
            out["hud"] = {
                "hunger": hg("Hunger", "CurrentValue"),
                "vigor": hg("Vigor", "CurrentValue"),
                "sanity": hg("Sanity", "CurrentValue"),
                "gold": hud.get("DisplayGold", hud.get("display_gold")),
                "display_sim_seconds": hud.get("DisplaySimSeconds", hud.get("display_sim_seconds")),
                "can_save": hud.get("bCanSave", hud.get("b_can_save")),
            }
    out["dummy_hp"] = dummy_hp(w)
    out["pawn_loc"] = pawn_loc(w)
    out["pawn_cell"] = pawn_cell(w)
    return out


def node_readout(w, cell):
    eco = sub_path(w, "/Script/AnjiaoSim.AnjiaoEcoSubsystem")
    if not eco:
        return None
    args = json.dumps({"CellX": cell[0], "CellY": cell[1]})
    return {
        "row": call(w, eco, "PlaytestReadNodeRow", args),
        "gatherable": call(w, eco, "PlaytestReadNodeGatherable", args),
        "regen_deadline": call(w, eco, "PlaytestReadNodeRegenDeadline", args),
    }


def face_pawn_toward(w, target_xy):
    """把控制器 yaw 对准目标（模板移动相对 control rotation；只改表现层朝向，零规则写）。"""
    ps = pawns(w)
    if not ps:
        return False
    pc = ps[0].get_controller()
    if pc is None:
        return False
    loc = ps[0].get_actor_location()
    dx = target_xy[0] - loc.x
    dy = target_xy[1] - loc.y
    yaw = math.degrees(math.atan2(dy, dx))
    # Python Rotator 构造序 = Roll, Pitch, Yaw（R4 技术值⑤）；
    # 俯仰固定 -15（第三人称表现视角；此前误序曾把 pitch 污染到 89.9）。
    pc.set_control_rotation(unreal.Rotator(0.0, -15.0, yaw))
    return True


def hold_move_toward(w, target_xy, seconds):
    """持续注入移动（相机相对轴）：先对准目标，再按模板 IA_Move 语义 X=右/Y=前 注入。"""
    if not face_pawn_toward(w, target_xy):
        return None
    return hold(IA_MOVE, seconds, 0.0, 1.0)


# ============================================================ 分阶段入口

def step_setup():
    # 后台节流禁用（第五十九批口径：新世界继承 60 tick，注入不被饿死）。
    unreal.SystemLibrary.execute_console_command(None, "t.IdleWhenNotForeground 0")
    unreal.SystemLibrary.execute_console_command(None, "t.MaxFPS 0")
    r = json.loads(unreal.PerformanceService.start_pie())
    print("SETUP_PIE:", json.dumps(r, ensure_ascii=False))


def step_create():
    w = pie_world()
    if w is None:
        print("PIE_NOT_RUNNING")
        return
    print("CREATE_CLICK:", click(w, "PlaytestCreateBtn"))


def step_move():
    w = pie_world()
    if w is None:
        print("PIE_NOT_RUNNING")
        return
    before = pawn_loc(w)
    # 两段持续注入（各 0.8s ≈ 400cm）：+X 前进，再 +Y 侧移（模板相机相对轴）。
    loc = pawn_loc(w)
    r1 = hold_move_toward(w, (loc[0] + 800.0, loc[1]), 0.8)
    print("MOVE_HOLD_1:", json.dumps(r1, ensure_ascii=False))


def step_move2():
    w = pie_world()
    if w is None:
        print("PIE_NOT_RUNNING")
        return
    loc = pawn_loc(w)
    r2 = hold_move_toward(w, (loc[0], loc[1] + 800.0), 0.8)
    print("MOVE_HOLD_2:", json.dumps(r2, ensure_ascii=False))


def step_attack():
    # 单跳逼近（一次调用只注入一段；sleep 会阻塞游戏线程致注入不处理 ⇒ 分次调用）。
    w = pie_world()
    if w is None:
        print("PIE_NOT_RUNNING")
        return
    ds = dummies(w)
    if not ds:
        print("DUMMY_NONE")
        return
    dloc = ds[0].get_actor_location()
    loc = pawn_loc(w)
    dist = math.hypot(dloc.x - loc[0], dloc.y - loc[1])
    print("ATTACK_DIST_BEFORE:", round(dist, 1))
    if dist >= 150.0:
        print("ATTACK_HOP:", json.dumps(hold_move_toward(w, (dloc.x, dloc.y), 0.8), ensure_ascii=False))
    else:
        face_pawn_toward(w, (dloc.x, dloc.y))
        print("ATTACK_IN_RANGE")


def step_attack_fire():
    w = pie_world()
    if w is None:
        print("PIE_NOT_RUNNING")
        return
    print("ATTACK_HP_BEFORE:", dummy_hp(w))
    print("ATTACK_INJECT:", json.dumps(inject(IA_ATTACK), ensure_ascii=False))


def step_gather():
    # 单跳逼近采集点格中心（分次调用；到达判定由调用方读状态后决定）。
    # 若被碰撞推上斜坡（z 高于出生胶囊中心 20+），先回出生点旁平地中转，再直线逼近。
    w = pie_world()
    if w is None:
        print("PIE_NOT_RUNNING")
        return
    sx, sy = player_start_cell(w)
    target = (sx + 2, sy + 1)
    center = (target[0] * CELL + CELL / 2, target[1] * CELL + CELL / 2)
    print("GATHER_TARGET_CELL:", target, "NODE:", json.dumps(node_readout(w, target), ensure_ascii=False))
    cx, cy = pawn_cell(w)
    if (cx, cy) == target:
        print("GATHER_AT_CELL")
        return
    loc = pawn_loc(w)
    if loc[2] > 120.0:
        waypoint = (-800.0, -1000.0)
        print("GATHER_RETURN_FLAT:", json.dumps(hold_move_toward(w, waypoint, 1.0), ensure_ascii=False))
        return
    print("GATHER_HOP:", json.dumps(hold_move_toward(w, center, 0.6), ensure_ascii=False))


def step_gather_fire():
    w = pie_world()
    if w is None:
        print("PIE_NOT_RUNNING")
        return
    print("GATHER_CELL:", pawn_cell(w))
    print("GATHER_INJECT:", json.dumps(inject(IA_GATHER), ensure_ascii=False))


def step_short_rest():
    w = pie_world()
    if w is None:
        print("PIE_NOT_RUNNING")
        return
    print("SHORT_REST_CLICK:", click(w, "PlaytestShortRestBtn"))


def step_long_rest():
    w = pie_world()
    if w is None:
        print("PIE_NOT_RUNNING")
        return
    print("LONG_REST_CLICK:", click(w, "PlaytestLongRestBtn"))


def step_save():
    w = pie_world()
    if w is None:
        print("PIE_NOT_RUNNING")
        return
    print("SAVE_CLICK:", click(w, "PlaytestSaveBtn"))


def step_load():
    w = pie_world()
    if w is None:
        print("PIE_NOT_RUNNING")
        return
    print("LOAD_CLICK:", click(w, "PlaytestLoadBtn"))


def step_status():
    w = pie_world()
    if w is None:
        print("PIE_NOT_RUNNING")
        return
    snap = authority_snapshot(w)
    print("AUTHORITY:", json.dumps(snap, ensure_ascii=False, default=str))
    sx, sy = player_start_cell(w)
    target = (sx + 2, sy + 1)
    print("NODE:", json.dumps(node_readout(w, target), ensure_ascii=False, default=str))


def step_stop():
    r = json.loads(unreal.PerformanceService.stop_pie())
    print("STOP_PIE:", json.dumps(r, ensure_ascii=False))


STEPS = {
    "setup": step_setup,
    "create": step_create,
    "move": step_move,
    "move2": step_move2,
    "attack": step_attack,
    "attack_fire": step_attack_fire,
    "gather": step_gather,
    "gather_fire": step_gather_fire,
    "short_rest": step_short_rest,
    "long_rest": step_long_rest,
    "save": step_save,
    "load": step_load,
    "status": step_status,
    "stop": step_stop,
}

def run(name):
    fn = STEPS.get(name)
    if fn is None:
        print("UNKNOWN_STEP:", name, "available:", ",".join(STEPS))
        return
    fn()
    print("STEP_DONE:", name)
