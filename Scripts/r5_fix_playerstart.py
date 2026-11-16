# R5 地图布置修正：PlayerStart 移开阔地（R4 回执口径 (-1000,-1000,96)，R4 未落盘，本批补齐）。
# 编辑器世界执行（PIE 期资产编辑被禁 ⇒ 先停 PIE）。零规则改动，只动表现层布置。
import unreal

MAP = "/Game/Maps/M_Principal.M_Principal"
w = unreal.load_object(None, MAP)
print("MAP:", w.get_path_name() if w else None)

starts = unreal.GameplayStatics.get_all_actors_of_class(w, unreal.PlayerStart)
print("START_COUNT:", len(starts))
for s in starts:
    old = s.get_actor_location()
    s.set_actor_location(unreal.Vector(-1000.0, -1000.0, 96.0), False, False)
    new = s.get_actor_location()
    print("PLAYERSTART_MOVED:", (round(old.x, 1), round(old.y, 1), round(old.z, 1)),
          "->", (round(new.x, 1), round(new.y, 1), round(new.z, 1)))

ok = unreal.EditorAssetLibrary.save_asset(MAP, False)
print("MAP_SAVED:", ok)
