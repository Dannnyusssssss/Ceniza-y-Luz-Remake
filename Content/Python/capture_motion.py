"""Runs inside the game started with -game by ./Scripts/capture.ps1 -Motion (measurement of temporal stability).

Arguments: <output folder> <width> <height> <warm-up seconds> <frames> <map path> <camera tag> [key=value ...]
Takes two sequences of consecutive frames of the real viewport (console command Shot, output resolution, fixed time step):
  still_####.png  the camera does not move: everything that changes is flicker (characters, fireflies and leaves are out)
  move_####.png   slow deterministic turn and advance, the same path for the same frame index
and, if the class mask material exists, mask.png (sky / ground / rest). It only moves a fixed map camera, never the
player's one, and nothing is saved in the project.

Options (lists use "+", a space inside a console command is "~"):
  var=BandStrength:0+Soft:0.2   scalar parameters of the post-process (dynamic instance)
  pp=/Game/Developers/x/M_A+/Game/...    replaces the post-process of the map by these materials ("none" removes it)
  flat=1                                 environment materials with a single tone (procedural pattern off)
  hide=Npc+Player+Path                   actors hidden, by tag (Player = the pawn)
  keep=1                                 keeps characters and particles visible in the still sequence
  focus=<actor tag>/<distance>/<height>/<yaw offset>   camera in front of an actor (Player = the pawn)
  eye=x/y/z  at=x/y/z                    camera placed by hand
  tour=<focus>+<focus>...                one frame per actor instead of the sequences ("Enemy" = the nearest enemy)
  wind=1                                 foliage keeps swaying (ReduceMotion off; by default the capture stops it)
  walk=1                                 the pawn runs across the view during the move sequence (ghosting)
  seq=still+move                         sequences to take
  speed=<factor>                         speed of the camera path (default 1)
  cmd=r.Foo~1+r.Bar~0                    console commands
  profile=<seconds>                      no frames: CSV profile with per-pass GPU times, then ProfileGPU in the log
  overlay=0  customdepth=0               characters without their outline overlay / custom depth
  propoverlay=0                          usable objects without their outline overlay
"""
import math
import os
import sys
import time

import unreal

out_dir, width, height = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
warmup, frames, map_path, camera_tag = float(sys.argv[4]), int(sys.argv[5]), sys.argv[6], sys.argv[7]
opt = dict(a.split("=", 1) for a in sys.argv[8:])

MASK = "/Game/Developers/H45/M_PP_H45_Mask"
FPS = 60.0
YAW_PER_FRAME = 0.25 * float(opt.get("speed", 1))  # degrees: 15 per second
STEP_PER_FRAME = 3.0 * float(opt.get("speed", 1))  # cm: 180 per second
SETTLE = 90  # frames without capturing after any change (temporal history)

state = {"t": 0.0, "frame": 0, "queue": None, "cam": None, "keep": []}


def world():
    return unreal.find_object(None, map_path)


def cmd(text):
    unreal.SystemLibrary.execute_console_command(world(), text)


def tagged(tag):
    if tag == "Player":
        p = unreal.GameplayStatics.get_player_character(world(), 0) or state.get("pawn")
        return [p] if p else []
    return list(unreal.GameplayStatics.get_all_actors_with_tag(world(), tag))


def actors(cls):
    return list(unreal.GameplayStatics.get_all_actors_of_class(world(), cls))


def mid(parent):
    m = unreal.MaterialLibrary.create_dynamic_material_instance(world(), parent)
    state["keep"].append(m)
    return m


def blend(materials, weight):
    for volume in actors(unreal.PostProcessVolume):
        for m in materials:
            volume.add_or_update_blendable(m, weight)


def post_process():
    original = unreal.load_asset("/Game/Materials/M_PP_Anime")
    state["pp"] = [original]
    if "var" not in opt and "pp" not in opt:
        return
    names = opt.get("pp", "/Game/Materials/M_PP_Anime")
    new = []
    if names != "none":
        for path in names.split("+"):
            m = mid(unreal.load_asset(path))
            for pair in opt.get("var", "").split("+"):
                if pair:
                    k, v = pair.split(":")
                    m.set_scalar_parameter_value(k, float(v))
            new.append(m)
    blend([original], 0.0)
    blend(new, 1.0)
    state["pp"] = new
    unreal.log("CAPTURE post-process: %s %s" % (names, opt.get("var", "")))


def flatten():
    """ColorB and ColorC take the value of ColorA: the pattern stays in the shader but has no contrast."""
    cache = {}
    n = 0
    for a in actors(unreal.StaticMeshActor):
        c = a.static_mesh_component
        for i in range(c.get_num_materials()):
            m = c.get_material(i)
            if not m or not m.get_name().startswith("MI_Env_") or m.get_name() == "MI_Env_Water":
                continue
            if m.get_name() not in cache:
                d = mid(m)
                values = m.get_editor_property("vector_parameter_values")
                base = next(v.parameter_value for v in values if str(v.parameter_info.name) == "ColorA")
                d.set_vector_parameter_value("ColorB", base)
                d.set_vector_parameter_value("ColorC", base)
                cache[m.get_name()] = d
            c.set_material(i, cache[m.get_name()])
            n += 1
    unreal.log("CAPTURE flat pattern on %d components" % n)


def characters():
    return actors(unreal.SkeletalMeshActor) + actors(unreal.Character)


def aim(spec):
    """Camera in front of an actor: <tag>/<distance>/<height>/<yaw offset>."""
    cam = state["cam"]
    tag, dist, up, yaw_off = spec.split("/")
    if tag == "Enemy":
        found = actors(unreal.load_class(None, "/Script/CenizaYLuz.CenizaEnemy"))
        here = state["pawn"].get_actor_location()
        found.sort(key=lambda a: (a.get_actor_location() - here).length())
    else:
        found = tagged(tag)
    if not found:
        unreal.log_warning("CAPTURE no actor " + tag)
        return
    target = found[0]
    centre = target.get_actor_location()
    if isinstance(target, unreal.SkeletalMeshActor):
        centre = unreal.Vector(centre.x, centre.y, centre.z + 90.0)
    elif tag not in ("Player", "Enemy"):
        centre = target.get_actor_bounds(False)[0]
    yaw = math.radians(target.get_actor_rotation().yaw + float(yaw_off))
    eye = unreal.Vector(centre.x + float(dist) * math.cos(yaw), centre.y + float(dist) * math.sin(yaw), centre.z + float(up))
    place(cam, eye, centre)


def setup():
    w = world()
    pc = unreal.GameplayStatics.get_player_controller(w, 0)
    state["pawn"] = unreal.GameplayStatics.get_player_pawn(w, 0)
    mpc = unreal.load_asset("/Game/Materials/Env/MPC_Ambient")
    for name in ("ReduceMotion", "ReduceFlicker"):
        value = 0.0 if name == "ReduceMotion" and opt.get("wind") == "1" else 1.0
        unreal.MaterialLibrary.set_scalar_parameter_value(w, mpc, name, value)
    post_process()
    if opt.get("flat") == "1":
        flatten()
    for tag in opt.get("hide", "").split("+"):
        if tag:
            found = tagged(tag)
            for a in found:
                a.set_actor_hidden_in_game(True)
            unreal.log("CAPTURE hidden %s: %d" % (tag, len(found)))
    for a in characters():
        for c in a.get_components_by_class(unreal.SkeletalMeshComponent):
            if opt.get("overlay") == "0":
                c.set_editor_property("overlay_material_max_draw_distance", 0.01)
            if opt.get("customdepth") == "0":
                c.set_render_custom_depth(False)
    if opt.get("propoverlay") == "0":
        n = 0
        for a in actors(unreal.StaticMeshActor):
            c = a.static_mesh_component
            if c.get_editor_property("overlay_material"):
                c.set_overlay_material(None)
                n += 1
        unreal.log("CAPTURE prop outlines removed: %d" % n)
    for text in opt.get("cmd", "").split("+"):
        if text:
            cmd(text.replace("~", " "))
    cam = tagged(camera_tag)[0]
    state["cam"] = cam
    if "focus" in opt:
        aim(opt["focus"])
    elif "eye" in opt:
        place(cam, unreal.Vector(*map(float, opt["eye"].split("/"))), unreal.Vector(*map(float, opt["at"].split("/"))))
    cam.root_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    pc.un_possess()
    pc.set_view_target_with_blend(cam, 0.0)
    state["loc"], state["rot"] = cam.get_actor_location(), cam.get_actor_rotation()
    loc = state["loc"]
    unreal.log("CAPTURE camera %s at %.0f %.0f %.0f yaw %.1f" % (camera_tag, loc.x, loc.y, loc.z, state["rot"].yaw))


def place(cam, eye, at):
    cam.root_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    cam.set_actor_location_and_rotation(eye, unreal.MathLibrary.find_look_at_rotation(eye, at), False, True)


def hide_moving():
    if opt.get("keep") == "1":
        return
    for a in characters():
        a.set_actor_hidden_in_game(True)
        for child in a.get_attached_actors():
            child.set_actor_hidden_in_game(True)
    for a in actors(unreal.NiagaraActor):
        a.set_actor_hidden_in_game(True)


def show_moving():
    for a in characters() + actors(unreal.NiagaraActor):
        hidden = opt.get("hide", "").split("+")
        if not any(a in tagged(t) for t in hidden if t):
            a.set_actor_hidden_in_game(False)


def pose_camera(i):
    """Frame i of the path: turn and advance from the starting pose."""
    r, loc = state["rot"], state["loc"]
    yaw = r.yaw - YAW_PER_FRAME * frames * 0.5 + YAW_PER_FRAME * i
    f = math.radians(r.yaw)
    state["cam"].set_actor_location_and_rotation(
        unreal.Vector(loc.x + STEP_PER_FRAME * i * math.cos(f), loc.y + STEP_PER_FRAME * i * math.sin(f), loc.z),
        unreal.Rotator(roll=r.roll, pitch=r.pitch, yaw=yaw), False, True)


def walk_pawn(i):
    pawn = state.get("pawn")
    if not pawn:
        return
    if i == 0:
        clip = unreal.load_asset("/Game/Characters/Shared/Anims/A_Run")
        comp = pawn.mesh
        comp.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
        comp.play_animation(clip, True)
        r = state["rot"]
        f, loc = math.radians(r.yaw), state["loc"]
        ahead = unreal.Vector(loc.x + 450.0 * math.cos(f), loc.y + 450.0 * math.sin(f), pawn.get_actor_location().z)
        state["walk"] = (ahead, unreal.Vector(-math.sin(f), math.cos(f), 0.0))
        pawn.set_actor_rotation(unreal.Rotator(roll=0, pitch=0, yaw=r.yaw + 90.0), True)
    ahead, side = state["walk"]
    offset = -200.0 + 6.0 * i  # 360 cm per second
    pawn.set_actor_location(unreal.Vector(ahead.x + side.x * offset, ahead.y + side.y * offset, ahead.z), False, True)


def shot(name):
    path = os.path.join(out_dir, name).replace("\\", "/")
    cmd('Shot filename="%s"' % path)
    unreal.log("CAPTURE frame %s engine %d" % (name, unreal.SystemLibrary.get_frame_count()))


def steps():
    """Generator: one yield = one engine frame."""
    setup()
    has_mask = os.path.isfile(os.path.join(unreal.Paths.project_content_dir(), MASK[6:] + ".uasset"))
    mask = mid(unreal.load_asset(MASK)) if has_mask else None
    if mask:
        blend([mask], 1.0)  # drawn once during the warm-up so that its shader is compiled when it is needed
        for _ in range(5):
            yield
        blend([mask], 0.0)
    ready = time.time() + 10.0  # materials loaded by setup compile in the background
    while time.time() < ready:
        yield
    for _ in range(SETTLE):
        yield
    if "profile" in opt:
        cmd("r.GPUCsvStatsEnabled 1")
        yield
        cmd("CsvProfile Start")
        end = state["t"] + float(opt["profile"])
        while state["t"] < end:
            yield
        cmd("CsvProfile Stop")
        for _ in range(60):
            yield
        cmd("r.ProfileGPU.ShowUI 0")
        cmd("ProfileGPU")
        for _ in range(60):
            yield
        cmd("quit")
        return
    if "tour" in opt:  # one frame per actor: tour_00.png, tour_01.png...
        for n, spec in enumerate(opt["tour"].split("+")):
            aim(spec)
            for _ in range(SETTLE):
                yield
            shot("tour_%02d.png" % n)
            for _ in range(5):
                yield
        cmd("quit")
        return
    seq = opt.get("seq", "still+move").split("+")
    if "still" in seq:
        hide_moving()
        for _ in range(SETTLE):
            yield
        for i in range(frames):
            shot("still_%04d.png" % i)
            yield
        for _ in range(5):
            yield
        if mask:
            blend(state["pp"], 0.0)
            blend([mask], 1.0)
            for _ in range(20):
                yield
            shot("mask.png")
            for _ in range(5):
                yield
            blend([mask], 0.0)
            blend(state["pp"], 1.0)
        show_moving()
    if "move" in seq:
        for _ in range(SETTLE):
            pose_camera(0)
            if opt.get("walk") == "1":
                walk_pawn(0)
            yield
        for i in range(frames):
            pose_camera(i)
            if opt.get("walk") == "1":
                walk_pawn(i)
            shot("move_%04d.png" % i)
            yield
    for _ in range(30):
        yield
    cmd("quit")


def tick(delta):
    state["t"] += delta
    if state["t"] < 1.0 or world() is None:
        return
    if state["queue"] is None:
        state["frame"] += 1
        if state["frame"] < warmup * FPS:
            return
        state["queue"] = steps()
    try:
        next(state["queue"])
    except StopIteration:
        state["queue"] = iter(())
    except Exception as e:  # noqa: BLE001
        unreal.log_error("CAPTURE motion failed: %r" % e)
        cmd("quit")
        state["queue"] = iter(())


unreal.register_slate_post_tick_callback(tick)
unreal.log("CAPTURE armed: motion %s %s %s" % (out_dir, camera_tag, opt))
