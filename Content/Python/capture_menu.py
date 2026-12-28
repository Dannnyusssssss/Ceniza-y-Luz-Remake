"""Runs inside the game started with -game on L_Lumbre (./Scripts/capture.ps1 -Menu): the title and character selection scenes
with the real twins, their Blades and the lights of zones_menu.py. Everything is spawned at run time; nothing is saved.

Arguments: <job file, JSON> [watch]
Job: {"out": folder, "warmup": seconds, "shots": [shot, ...]}. A shot:
  name, width, height
  scene        "Menu" or "Select": camera (Cam_<scene>) and marks (<scene>Alba, <scene>Ciro) of the map
  focus        "Alba" / "Ciro": that twin steps forward, turns to the camera and gets full light (Select only)
  camera       optional override of the map camera: {"loc": [x, y, height over the ground], "yaw", "pitch", "fov"}
  twins        optional override of the marks: {"Alba": {"at": [x, y], "yaw"}, "Ciro": ...}
  lights       optional override of zones_menu.LIGHTS
  profile      seconds of CSV profile after the picture (frame limit off)
With "watch" the game stays open and runs the job file again every time it changes (writes <job>.done), until a job says
"quit": true. Without it the game closes after the job.
"""
import json
import math
import os
import sys
import time

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import zones_menu  # noqa: E402
import zones_terrain  # noqa: E402

job_path = sys.argv[1]
watch = "watch" in sys.argv[2:]
MAP = "/Game/Maps/L_Lumbre.L_Lumbre"
ANIM = "/Game/Characters/Shared/Anims/A_Idle"
ground = zones_menu.terrain_height

state = {"stamp": 0.0, "queue": [], "next": 0.0, "scene": None, "t0": time.time(), "job": None, "profile": None}


def world():
    return unreal.find_object(None, MAP)


def cmd(text):
    unreal.SystemLibrary.execute_console_command(world(), text)
    unreal.log("CAPTURE cmd: " + text)


def controller():
    return unreal.GameplayStatics.get_player_controller(world(), 0)


def summon(class_name):
    cls = getattr(unreal, class_name)
    before = set(unreal.GameplayStatics.get_all_actors_of_class(world(), cls))
    unreal.SystemLibrary.execute_console_command(world(), "summon " + class_name, controller())
    new = [a for a in unreal.GameplayStatics.get_all_actors_of_class(world(), cls) if a not in before]
    if not new:
        raise RuntimeError("summon " + class_name)
    return new[0]


def rot(pitch=0.0, yaw=0.0):
    return unreal.Rotator(roll=0.0, pitch=pitch, yaw=yaw)


def build_scene():
    scales = {r["Name"]: float(r["HeightScale"]) for r in zones_menu.characters()}
    scene = {"twins": {}, "lights": {}}
    pawn = unreal.GameplayStatics.get_player_pawn(world(), 0)
    for name in ("Alba", "Ciro"):
        actor = summon("SkeletalMeshActor")
        comp = actor.skeletal_mesh_component
        comp.set_skinned_asset_and_update(unreal.load_asset("/Game/Characters/%s/SK_%s" % (name, name)))
        comp.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
        comp.play_animation(unreal.load_asset(ANIM), True)
        comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        comp.set_render_custom_depth(True)
        comp.set_custom_depth_stencil_value(1)
        actor.set_actor_scale3d(unreal.Vector(scales[name], scales[name], scales[name]))
        blade = summon("StaticMeshActor")
        bc = blade.static_mesh_component
        bc.set_mobility(unreal.ComponentMobility.MOVABLE)
        bc.set_static_mesh(unreal.load_asset("/Game/Props/Blade/SM_Blade"))
        bc.set_material(bc.get_material_index("Blade"), unreal.load_asset("/Game/Materials/MI_%s_Blade" % name))
        bc.set_material(bc.get_material_index("Hilt"), unreal.load_asset("/Game/Materials/MI_%s_Hilt" % name))
        bc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        bc.set_render_custom_depth(True)
        bc.set_custom_depth_stencil_value(1)
        snap = unreal.AttachmentRule.SNAP_TO_TARGET
        blade.attach_to_component(comp, "weapon_r", snap, snap, unreal.AttachmentRule.KEEP_RELATIVE, False)
        bc.set_relative_scale3d(unreal.Vector(1, 1, 1))
        scene["twins"][name] = actor
        scene["lights"][name] = [summon("SpotLight"), summon("SpotLight")]
    scene["camera"] = summon("CameraActor")
    if pawn:
        pawn.set_actor_hidden_in_game(True)
    controller().un_possess()
    state["scene"] = scene


def tagged(tag):
    found = unreal.GameplayStatics.get_all_actors_with_tag(world(), tag)
    if not found:
        raise RuntimeError("Falta en el mapa: " + tag)
    return found[0]


def place(shot):
    scene, kind = state["scene"], shot["scene"]
    camera = scene["camera"]
    cc = camera.camera_component
    spec = shot.get("camera")
    if spec:
        x, y, h = spec["loc"]
        loc = unreal.Vector(x, y, ground(x, y) + h)
        look = rot(spec["pitch"], spec["yaw"])
        fov = spec["fov"]
    else:
        source = tagged("Cam_" + kind)
        loc, look = source.get_actor_location(), source.get_actor_rotation()
        fov = source.camera_component.get_editor_property("field_of_view")
    camera.set_actor_location_and_rotation(loc, look, False, True)
    cc.set_field_of_view(fov)
    cc.set_constraint_aspect_ratio(False)
    controller().set_view_target_with_blend(camera, 0.0)

    lights = shot.get("lights") or zones_menu.LIGHTS
    for name in ("Alba", "Ciro"):
        override = shot.get("twins", {}).get(name)
        if override:
            x, y = override["at"]
            yaw = override["yaw"]
        else:
            mark = tagged(kind + name)
            x, y = mark.get_actor_location().x, mark.get_actor_location().y
            yaw = mark.get_actor_rotation().yaw
        focused = kind == "Select" and shot.get("focus") == name
        if focused:  # one step towards the camera, looking at it
            dx, dy = loc.x - x, loc.y - y
            d = math.hypot(dx, dy)
            x, y = x + dx / d * zones_menu.STEP, y + dy / d * zones_menu.STEP
            yaw = math.degrees(math.atan2(dy, dx))
        feet = unreal.Vector(x, y, ground(x, y))
        scene["twins"][name].set_actor_location_and_rotation(feet, rot(yaw=yaw), False, True)

        dim = zones_menu.UNFOCUSED if kind == "Select" and shot.get("focus") and not focused else 1.0
        specs = lights.get(kind, {}).get(name)  # the title scene has no lights of its own
        for i, actor in enumerate(scene["lights"][name]):
            if specs:
                put_light(actor, specs[i], feet, dim)
            else:
                actor.get_component_by_class(unreal.SpotLightComponent).set_intensity(0.0)


def put_light(actor, spec, feet, dim):
    """spec of zones_menu.LIGHTS: offset from the feet in world axes, aim = height of the point aimed at."""
    ox, oy, oz = spec["offset"]
    at = unreal.Vector(feet.x + ox, feet.y + oy, feet.z + oz)
    dx, dy, dz = feet.x - at.x, feet.y - at.y, feet.z + spec["aim"] - at.z
    look = rot(math.degrees(math.atan2(dz, math.hypot(dx, dy))), math.degrees(math.atan2(dy, dx)))
    light = actor.get_component_by_class(unreal.SpotLightComponent)
    light.set_mobility(unreal.ComponentMobility.MOVABLE)
    actor.set_actor_location_and_rotation(at, look, False, True)
    light.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS)
    light.set_intensity(spec["candelas"] * dim)
    light.set_light_color(unreal.LinearColor(*[v / 255.0 for v in spec["color"]], 1.0), True)
    light.set_attenuation_radius(spec["radius"])
    light.set_outer_cone_angle(spec["outer"])
    light.set_inner_cone_angle(spec["inner"])
    light.set_cast_shadows(spec["shadows"])


def steps(job):
    """(delay before, action) in order."""
    out = []
    for shot in job.get("shots", []):
        path = "%s/%s.png" % (job["out"], shot["name"])
        out.append((0.0, lambda s=shot: place(s)))
        out.append((float(shot.get("settle", 4.0)), lambda p=path, s=shot: cmd(
            'HighResShot %dx%d filename="%s"' % (s["width"], s["height"], p))))
        if shot.get("profile"):
            out.append((3.0, lambda: (cmd("t.MaxFPS 0"), cmd("r.VSync 0"), cmd("CsvProfile Start"))))
            out.append((float(shot["profile"]), lambda n=shot["name"]: (unreal.log("CAPTURE profile " + n),
                                                                        cmd("CsvProfile Stop"))))
        out.append((3.0, lambda: None))
    return out


def finish():
    with open(job_path + ".done", "w") as f:
        f.write("done")
    if not watch or state["job"].get("quit"):
        cmd("quit")


def tick(delta):
    now = time.time()
    try:
        if now - state["t0"] < state.get("warmup", 5.0):
            if state["job"] is None and os.path.isfile(job_path):
                with open(job_path, encoding="utf-8") as f:
                    state["warmup"] = json.load(f).get("warmup", 20.0)
            return
        if state["queue"]:
            if now >= state["next"]:
                state["queue"].pop(0)[1]()
                if state["queue"]:
                    state["next"] = now + state["queue"][0][0]
                else:
                    finish()
            return
        if not os.path.isfile(job_path):
            return
        stamp = os.path.getmtime(job_path)
        if stamp == state["stamp"]:
            return
        state["stamp"] = stamp
        with open(job_path, encoding="utf-8") as f:
            state["job"] = json.load(f)
        if state["scene"] is None:
            build_scene()
        state["queue"] = steps(state["job"]) or [(0.0, lambda: None)]
        state["next"] = now + state["queue"][0][0]
    except Exception as error:  # a bad job must not leave the game running for ever
        unreal.log_error("CAPTURE menu failed: %s" % error)
        state["queue"] = []
        if state["job"] is None or not watch:
            cmd("quit")
        else:
            finish()


unreal.register_slate_post_tick_callback(tick)
unreal.log("CAPTURE armed: menu scenes %s" % job_path)
