"""
Квартира 67 — пост-процесс и атмосфера.
Создаёт/настраивает PostProcessVolume (unbound) для ночи в панельной квартире:
Lumen, тёплый баланс, плёночное зерно, виньетка, глубина резкости у глазка.

Запуск: Tools > Execute Python Script внутри UE 5.8 (карта L_Kvartira открыта).
"""
import unreal

def log(m): unreal.log(f"[Kvartira67][PP] {m}")

def find_or_spawn(actor_class, label):
    for a in unreal.EditorLevelLibrary.get_all_level_actors():
        if a.get_actor_label() == label:
            return a
    a = unreal.EditorLevelLibrary.spawn_actor_from_class(actor_class, unreal.Vector(0, 0, 0))
    a.set_actor_label(label)
    return a

def main():
    # --- экспоненциальный туман: пыль и глубина
    fog = find_or_spawn(unreal.ExponentialHeightFog, "Fog_Apartment")
    comp = fog.get_editor_property("Component")
    comp.set_editor_property("fog_density", 0.018)
    comp.set_editor_property("fog_height_falloff", 0.12)
    comp.set_editor_property("fog_inscattering_luminance", unreal.LinearColor(0.055, 0.05, 0.042, 1.0))
    comp.set_editor_property("enable_volumetric_fog", True)
    comp.set_editor_property("volumetric_fog_scattering_distribution", 0.55)
    comp.set_editor_property("volumetric_fog_extinction_scale", 1.4)
    log("туман настроен")

    # --- пост-процесс на весь уровень
    pp = find_or_spawn(unreal.PostProcessVolume, "PP_Kvartira")
    pp.set_editor_property("unbound", True)
    settings = pp.get_editor_property("settings")

    # экспозиция: фиксированная, «как глаза привыкли»
    settings.set_editor_property("override_auto_exposure_method", True)
    settings.set_editor_property("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL)
    settings.set_editor_property("override_auto_exposure_bias", True)
    settings.set_editor_property("auto_exposure_bias", 10.6)

    # тёплый баланс и мягкий контраст
    settings.set_editor_property("override_color_grading_intensity", True)
    settings.set_editor_property("color_grading_intensity", unreal.Vector4(1.05, 0.98, 0.90, 1.0))

    settings.set_editor_property("override_bloom_intensity", True)
    settings.set_editor_property("bloom_intensity", 0.55)
    settings.set_editor_property("override_bloom_threshold", True)
    settings.set_editor_property("bloom_threshold", 0.85)

    settings.set_editor_property("override_vignette_intensity", True)
    settings.set_editor_property("vignette_intensity", 0.55)

    settings.set_editor_property("override_film_grain_intensity", True)
    settings.set_editor_property("film_grain_intensity", 0.16)

    settings.set_editor_property("override_scene_fringe_intensity", True)
    settings.set_editor_property("scene_fringe_intensity", 1.8)

    # лёгкая десатурация: цвет есть, но пыль его съедает
    settings.set_editor_property("override_color_saturation", True)
    settings.set_editor_property("color_saturation", unreal.Vector4(0.90, 0.90, 0.90, 1.0))

    settings.set_editor_property("override_white_temp", True)
    settings.set_editor_property("white_temp", 5800.0)

    settings.set_editor_property("override_depth_of_field_focal_distance", True)
    settings.set_editor_property("depth_of_field_focal_distance", 250.0)

    pp.set_editor_property("settings", settings)
    log("пост-процесс выставлен")

    # --- room volumes, чтобы сюжет понимал комнаты
    rooms = [
        ("Room_Living",  (2.5, 2.25, 1.4), (2.5, 2.25, 1.4), "living"),
        ("Room_Hall",    (1.0, 9.0, 1.4),  (1.0, 4.5, 1.4),  "hall"),
        ("Room_Kitchen", (4.0, 7.0, 1.4),  (2.0, 2.5, 1.4),  "kitchen"),
        ("Room_Bedroom", (4.1, 11.5, 1.4), (2.1, 2.0, 1.4),  "bedroom"),
        ("Room_Bath",    (-1.3, 7.8, 1.4), (1.3, 1.8, 1.4),  "bath"),
        ("Room_Stair",   (1.0, 15.75, 2.6),(2.5, 2.25, 2.6), "stair"),
    ]
    cls = unreal.load_class(None, "/Script/Kvartira67.KvRoomVolume")
    if not cls:
        log("класс KvRoomVolume не найден — пропускаю комнаты")
    else:
        for label, loc, ext, room_id in rooms:
            a = unreal.EditorLevelLibrary.spawn_actor_from_class(cls, unreal.Vector(loc[0]*100, loc[1]*100, loc[2]*100))
            a.set_actor_label(label)
            a.set_actor_scale3d(unreal.Vector(1,1,1))
            try:
                a.set_editor_property("room_id", room_id)
            except Exception:
                pass
            bounds = a.get_editor_property("bounds")
            if bounds:
                bounds.set_editor_property("box_extent", unreal.Vector(ext[0]*100, ext[1]*100, ext[2]*100))
            a.set_folder_path("Rooms")
        log("комнатные объёмы созданы")

    unreal.EditorLevelLibrary.save_current_level()
    log("готово")

main()
