"""
Квартира 67 — генератор уровня в Unreal Engine 5.8.
Запуск: Tools > Execute Python Script (карта пустая или L_Kvartira уже открыта).

Строит ту же планировку, что в веб-срезе (метры -> сантиметры):
зал 5x4.5, коридор 2x9, кухня 4x5, спальня 4.2x4, ванная, кладовка и высокая лестничная клетка.
Расставляет свет, интерактив, PlayerStart и монстра. Материалы — заглушки: их имена
совпадают с тем, что потом лежит в Content/Materials.
"""
import unreal

M = 100.0  # метр
MAP_DIR = "/Game/Maps"

def log(m): unreal.log(f"[Kvartira67] {m}")

def ensure_level():
    # В UE 5.8 NewLevel API живёт в LevelEditorSubsystem.
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if unreal.EditorAssetLibrary.does_asset_exist(f"{MAP_DIR}/L_Kvartira"):
        les.load_level(f"{MAP_DIR}/L_Kvartira")
        log("карта загружена")
    else:
        les.new_level(f"{MAP_DIR}/L_Kvartira")
        log("карта создана")

CUBE = None
def cube():
    global CUBE
    if CUBE is None:
        CUBE = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
    return CUBE

def box(name, center_m, size_m, folder="Apartment", material=None):
    a = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.StaticMeshActor, unreal.Vector(center_m[0]*M, center_m[1]*M, center_m[2]*M))
    a.set_actor_label(name)
    a.set_folder_path(folder)
    a.set_actor_scale3d(unreal.Vector(size_m[0], size_m[1], size_m[2]))
    c = a.static_mesh_component
    c.set_static_mesh(cube())
    if material:
        c.set_material(0, material)
    return a

def wall(name, x1, z1, x2, z2, h=2.8, t=0.16):
    horiz = abs(x2 - x1) > abs(z2 - z1)
    sx = abs(x2 - x1) + (0.0 if horiz else t)
    sz = abs(z2 - z1) + (t if horiz else 0.0)
    return box(name, ((x1+x2)/2, (z1+z2)/2, h/2), (max(sx, t) if not horiz else sx, max(sz, t) if horiz else sz, h), "Walls")

def slab(kind, name, x1, z1, x2, z2, y=0.0, h=2.8):
    folder = "Floors" if kind == "floor" else "Ceilings"
    z = y - 0.05 if kind == "floor" else h + 0.05
    return box(name, ((x1+x2)/2, (z1+z2)/2, z), (abs(x2-x1), abs(z2-z1), 0.1), folder)

def light(name, loc_m, intensity=1200.0, color=(1.0, 0.82, 0.62), radius=800.0, temp=2700.0):
    a = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.PointLight, unreal.Vector(loc_m[0]*M, loc_m[1]*M, loc_m[2]*M))
    a.set_actor_label(name)
    a.set_folder_path("Lighting")
    c = a.point_light_component
    c.set_mobility(unreal.ComponentMobility.STATIONARY)
    c.set_editor_property("intensity", intensity)
    c.set_editor_property("attenuation_radius", radius)
    c.set_editor_property("use_temperature", True)
    c.set_editor_property("temperature", temp)
    c.set_intensity(intensity)
    return a

def actor(cls_path, name, loc_m, rot=(0,0,0), tag=None, folder="Story", props=None):
    cls = unreal.load_class(None, cls_path)
    if not cls:
        log(f"класс не найден: {cls_path}")
        return None
    a = unreal.EditorLevelLibrary.spawn_actor_from_class(
        cls, unreal.Vector(loc_m[0]*M, loc_m[1]*M, loc_m[2]*M), unreal.Rotator(rot[0], rot[1], rot[2]))
    a.set_actor_label(name)
    a.set_folder_path(folder)
    for k, v in (props or {}).items():
        try: a.set_editor_property(k, v)
        except Exception as e: log(f"{name}.{k}: {e}")
    if tag:
        try: a.set_editor_property("story_tag", unreal.Name(tag))
        except Exception as e: log(f"{name}.story_tag: {e}")
    return a

def main():
    ensure_level()

    # ---------- полы и потолки
    for nm, a, b, c, d in [
        ("Living",  0, 0, 5, 4.5), ("Hall", 0, 4.5, 2, 13.5),
        ("Kitchen", 2, 4.5, 6, 9.5), ("Bedroom", 2, 9.5, 6.2, 13.5),
        ("Bath",   -2.6, 6, 0, 9.6), ("Storage", -2.6, 9.6, 0, 12.6)]:
        slab("floor", f"Floor_{nm}", a, b, c, d)
        slab("ceil",  f"Ceil_{nm}",  a, b, c, d)
    slab("floor", "Floor_Stair", -1.5, 13.5, 3.5, 18, y=-0.18)
    slab("ceil",  "Ceil_Stair",  -1.5, 13.5, 3.5, 18, h=5.2)

    # ---------- стены (проёмы = разрывы)
    walls = [
        # зал
        (0,0,5,0), (0,0,0,1.3), (0,3.1,0,4.5),
        (0,4.5,0.55,4.5), (1.45,4.5,2,4.5), (2,4.5,5,4.5), (5,0,5,4.5),
        # коридор
        (0,4.5,0,6), (0,7.3,0,8.1), (0,9.6,0,10.4), (0,11.2,0,13.5),
        (2,5.2,2,6), (2,6,2,10.6), (2,11.4,2,13.5),
        (0,13.5,0.45,13.5), (1.35,13.5,2,13.5),
        # кухня
        (6,4.5,6,6.4), (6,8.6,6,9.5), (2,9.5,6,9.5),
        # спальня
        (6.2,9.5,6.2,11.0), (6.2,12.4,6.2,13.5), (2,13.5,6.2,13.5),
        # ванная / кладовка
        (-2.6,6,0,6), (-2.6,9.6,0,9.6), (-2.6,6,-2.6,9.6), (-2.6,9.6,-2.6,12.6), (-2.6,12.6,0,12.6),
    ]
    for i, (x1, z1, x2, z2) in enumerate(walls):
        wall(f"W_{i:02d}", x1, z1, x2, z2)

    # ---------- лестничная клетка: две полные высоты стены + проём в квартиру
    for i, (x1, z1, x2, z2) in enumerate([
            (-1.5,13.5,-1.5,18), (3.5,13.5,3.5,18), (-1.5,18,3.5,18)]):
        wall(f"W_Stair_{i}", x1, z1, x2, z2, h=5.2)
    # ступени наверх, для силуэта
    for i in range(7):
        box(f"Step_{i}", (2.75, 17.4 - i*0.32, 1.0 + i*0.18), (1.4, 0.3, 0.18), "Stair")

    # ---------- свет
    light("Lamp_Hall_Mid",   (1.0, 9.0, 2.55), 900, radius=650)
    light("Lamp_Hall_Far",   (1.0, 12.6, 2.55), 700, radius=600)
    light("Lamp_Kitchen",    (4.4, 7.2, 2.35), 800, radius=700)
    light("Lamp_Bedroom",    (4.1, 11.8, 2.45), 850, radius=700)
    light("Lamp_Nightstand", (5.9, 12.3, 0.95), 260, radius=350, temp=2400)
    light("Lamp_Living",     (4.55, 3.65, 1.85), 750, radius=650)
    light("Lamp_Stair",      (1.0, 15.4, 2.15), 1500, radius=900, temp=3000)
    light("Moon_Bedroom",    (2.0, 13.7, 1.9), 500, radius=600, temp=8000)
    light("Moon_Kitchen",    (5.6, 7.5, 1.9), 420, radius=600, temp=8000)

    # ---------- интерактив
    actor("/Script/Kvartira67.KvInteractableActor", "KV_Clock",   (5.6, 7.9, 1.85), tag="clock_kitchen")
    actor("/Script/Kvartira67.KvInteractableActor", "KV_Mirror",  (6.1, 11.5, 1.5), tag="mirror_bed")
    actor("/Script/Kvartira67.KvInteractableActor", "KV_Switch",  (2.15, 12.3, 1.3), tag="switch")
    actor("/Script/Kvartira67.KvInteractableActor", "KV_Note",    (5.95, 11.5, 1.45), tag="note")
    actor("/Script/Kvartira67.KvPeepholeActor",     "KV_Peephole",(0.9, 13.55, 1.5), rot=(0,0,0), tag="peephole",
          props={"EyeYaw": 90.0})
    actor("/Script/Kvartira67.KvDoorActor", "KV_Door_Living",   (0.55, 4.5, 1.02), tag="door_living")
    actor("/Script/Kvartira67.KvDoorActor", "KV_Door_Bedroom",  (2.0, 11.0, 1.02), tag="door_bedroom")
    actor("/Script/Kvartira67.KvDoorActor", "KV_Door_Entrance", (0.9, 13.5, 1.02), tag="door_entrance",
          props={"Locked": True})

    # ---------- игрок
    ps = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.PlayerStart, unreal.Vector(4.15*M, 11.1*M, 95))
    ps.set_actor_label("PlayerStart")
    ps.set_folder_path("Core")
    ps.set_actor_rotation(unreal.Rotator(0, -90, 0), False)

    # ---------- монстр
    cls = unreal.load_class(None, "/Script/Kvartira67.KvCreature")
    if cls:
        cr = unreal.EditorLevelLibrary.spawn_actor_from_class(
            cls, unreal.Vector(1.02*M, 15.2*M, 0), unreal.Rotator(0, 180, 0))
        cr.set_actor_label("KV_Creature")
        cr.set_folder_path("Story")

    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level()
    log("готово: L_Kvartira собрана")

main()
