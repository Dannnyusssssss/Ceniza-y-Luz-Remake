"""Title and character selection scenes of L_Lumbre: two cameras (Cam_Menu, Cam_Select), four TargetPoints where the game
places the twins (MenuAlba, MenuCiro, SelectAlba, SelectCiro; one tag each, yaw = where the twin looks) and the values of the
lights the game creates at run time (also used by capture_menu.py). Nothing here has collision or a mesh.

build_zones.py calls spawn() when it rebuilds Lumbre. To add or update only these actors in the built map (saved once, and
only if something changed): ./Scripts/import.ps1 -Script zones_menu.py
"""
import csv
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import zones_terrain  # noqa: E402

PROJECT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")

# The values were chosen with pictures of both scenes: ./Scripts/capture.ps1 -Menu
# The title is in the Sanctuary of the Blade of Light: the altar and the twins stay right of the left veil of the menu.
# name -> location (x, y, height over the ground), yaw, pitch and horizontal field of view.
CAMERAS = {
    "Cam_Menu": {"loc": (746.0, -1728.0, 270.0), "yaw": 7.7, "pitch": -6.0, "fov": 58.0},
    "Cam_Select": {"loc": (150.0, 0.0, 160.0), "yaw": 0.0, "pitch": -6.0, "fov": 40.0},
}
# name -> (x, y, yaw). Alba stands to the left in both pictures; in the selection each one looks towards the other.
MARKS = {
    "MenuAlba": (1584.0, -1583.0, 179.8),
    "MenuCiro": (1472.0, -1290.0, -138.9),
    "SelectAlba": (960.0, -122.0, 132.0),
    "SelectCiro": (960.0, 122.0, -132.0),
}
STEP = 60.0  # the focused twin walks this far towards the camera and looks at it
UNFOCUSED = 0.45  # intensity of the lights of the twin without focus

# Two spot lights per twin, only in the selection. offset: cm from the feet of the twin in world axes (they move with the
# step, they do not turn with the twin). They point at the twin, "aim" cm over its feet. Cone angles are half angles.
# The key (warm, from the front left) comes first and the rim (the colour of the twin, from behind) second.
_KEY = {"offset": (-220.0, -110.0, 230.0), "aim": 130.0, "color": (255, 236, 214), "candelas": 70.0, "radius": 500.0,
        "outer": 24.0, "inner": 10.0, "shadows": False}
_RIM = {"offset": (140.0, 90.0, 175.0), "aim": 135.0, "color": (255, 60, 140), "candelas": 260.0, "radius": 320.0,
        "outer": 24.0, "inner": 12.0, "shadows": False}
LIGHTS = {"Select": {"Alba": [_KEY, _RIM], "Ciro": [_KEY, dict(_RIM, color=(30, 225, 210))]}}

_terrain = []


def zone_data():
    with open(os.path.join(PROJECT, "Data", "Zones.json"), encoding="utf-8") as f:
        return next(z for z in json.load(f)["zones"] if z["id"] == "Lumbre")


def characters():
    with open(os.path.join(PROJECT, "Data", "Characters.csv"), encoding="utf-8", newline="") as f:
        return list(csv.DictReader(f))


def terrain_height(x, y):
    if not _terrain:
        _terrain.append(zones_terrain.Terrain(zone_data()))
    return _terrain[0].height(x, y)


def wanted():
    """tag -> (class name, location, pitch, yaw, field of view or None)."""
    out = {}
    for tag, spec in CAMERAS.items():
        x, y, h = spec["loc"]
        out[tag] = ("CameraActor", (x, y, terrain_height(x, y) + h), spec["pitch"], spec["yaw"], spec["fov"])
    for tag, (x, y, yaw) in MARKS.items():
        out[tag] = ("TargetPoint", (x, y, terrain_height(x, y)), 0.0, yaw, None)
    return out


def spawn():
    """Spawns the actors in the open map (editor)."""
    import unreal

    for tag, (class_name, loc, pitch, yaw, fov) in wanted().items():
        a = unreal.EditorLevelLibrary.spawn_actor_from_class(getattr(unreal, class_name), unreal.Vector(*loc),
                                                             unreal.Rotator(roll=0.0, pitch=pitch, yaw=yaw))
        a.set_actor_label(tag)
        a.tags = [unreal.Name(tag)]
        a.set_folder_path(unreal.Name("Menu"))
        if fov is not None:
            c = a.get_component_by_class(unreal.CameraComponent)
            c.set_editor_property("field_of_view", fov)
            c.set_editor_property("constrain_aspect_ratio", False)


def matches(actor, spec):
    import unreal

    class_name, loc, pitch, yaw, fov = spec
    at, r = actor.get_actor_location(), actor.get_actor_rotation()
    near = (actor.get_class().get_name() == class_name and max(abs(at.x - loc[0]), abs(at.y - loc[1]), abs(at.z - loc[2])) < 0.1
            and abs(r.pitch - pitch) < 0.05 and abs((r.yaw - yaw + 180.0) % 360.0 - 180.0) < 0.05)
    if near and fov is not None:
        c = actor.get_component_by_class(unreal.CameraComponent)
        near = abs(c.get_editor_property("field_of_view") - fov) < 0.05
    return near


def update_map():
    import unreal

    level = unreal.EditorLevelLibrary
    if not level.load_level("/Game/Maps/L_Lumbre"):
        raise RuntimeError("No se pudo abrir L_Lumbre")
    target = wanted()
    found = [a for a in level.get_all_level_actors() if a.tags and str(a.tags[0]) in target]
    if len(found) == len(target) and len({str(a.tags[0]) for a in found}) == len(target) \
            and all(matches(a, target[str(a.tags[0])]) for a in found):
        unreal.log("MENU L_Lumbre already up to date, not saved")
        return
    for a in found:
        level.destroy_actor(a)
    spawn()
    level.save_current_level()
    unreal.log("MENU L_Lumbre saved with %s" % sorted(target))


if __name__ == "__main__":
    update_map()
