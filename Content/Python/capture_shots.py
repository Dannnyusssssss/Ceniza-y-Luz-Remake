"""Runs inside the game started with -game by ./Scripts/capture.ps1 (does not move the camera).

Arguments: <screenshot path> <width> <height> <warm-up seconds> <profile seconds, 0 = no profile> <map path> [camera tag]
           [expr=<Twin>:<n>] [pose=<Twin>:<clip>@<seconds>]
With a camera tag (e.g. Cam_Twins) the view switches to the fixed map camera that carries that tag (cuts, no blend).
The game's controller refuses camera actors while it has a pawn, so the pawn is released first (capture only).
expr=Alba:1   sets the Expression parameter (face atlas cell) of the actor tagged TwinAlba.
pose=Ciro:A_Attack3@0.2   freezes the actor tagged TwinCiro on that time of a clip of /Game/Characters/Shared/Anims.
Waits for the scene to settle (shaders, streaming, temporal history), takes a HighResShot, optionally records a
CSV profile, and quits.
"""
import sys
import time
import unreal

shot, width, height, warmup, profile = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), float(sys.argv[4]), float(sys.argv[5])
map_path = sys.argv[6]  # e.g. /Game/Maps/L_LookTest.L_LookTest : in -game the loaded map is the game world
camera_tag = sys.argv[7] if len(sys.argv) > 7 and "=" not in sys.argv[7] else ""
options = {}
for a in sys.argv[7:]:
    if "=" in a:
        k, v = a.split("=", 1)
        options[k] = v

state = {"t0": time.time(), "step": 0, "t_mark": 0.0, "cam_done": not camera_tag, "opts_done": not options}


def world():
    return unreal.find_object(None, map_path)


def twin(name):
    found = unreal.GameplayStatics.get_all_actors_with_tag(world(), "Twin" + name)
    return found[0] if found else None


def set_camera():
    cams = unreal.GameplayStatics.get_all_actors_with_tag(world(), camera_tag)
    if not cams:
        unreal.log_error("CAPTURE camera with tag not found: " + camera_tag)
        return
    pc = unreal.GameplayStatics.get_player_controller(world(), 0)
    pc.un_possess()
    pc.set_view_target_with_blend(cams[0], 0.0)
    unreal.log("CAPTURE view target: " + camera_tag)


def apply_options():
    if "expr" in options:
        who, n = options["expr"].split(":")
        comp = twin(who).skeletal_mesh_component
        slot = comp.get_material_index("Face")
        comp.create_dynamic_material_instance(slot).set_scalar_parameter_value("Expression", float(n))
        unreal.log("CAPTURE expression %s %s" % (who, n))
    if "pose" in options:
        who, rest = options["pose"].split(":")
        clip_name, t = rest.split("@")
        clip = unreal.load_asset("/Game/Characters/Shared/Anims/" + clip_name)
        comp = twin(who).skeletal_mesh_component
        comp.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
        comp.play_animation(clip, False)
        comp.set_position(float(t), False)
        comp.set_play_rate(0.0)
        unreal.log("CAPTURE pose %s %s@%s" % (who, clip_name, t))


def cmd(text):
    unreal.SystemLibrary.execute_console_command(world(), text)
    unreal.log("CAPTURE cmd: " + text)


def tick(delta):
    now = time.time() - state["t0"]
    if not state["cam_done"] and now >= max(1.0, warmup - 8.0):
        state["cam_done"] = True
        set_camera()
    if not state["opts_done"] and now >= max(1.0, warmup - 6.0):
        state["opts_done"] = True
        apply_options()
    if state["step"] == 0 and now >= warmup:
        cmd('HighResShot %dx%d filename="%s"' % (width, height, shot))
        state["step"], state["t_mark"] = 1, now
    elif state["step"] == 1 and now >= state["t_mark"] + 3.0:
        if profile > 0:
            cmd("CsvProfile Start")
            state["step"], state["t_mark"] = 2, now
        else:
            state["step"] = 4
    elif state["step"] == 2 and now >= state["t_mark"] + profile:
        cmd("CsvProfile Stop")
        state["step"], state["t_mark"] = 3, now
    elif state["step"] == 3 and now >= state["t_mark"] + 3.0:
        state["step"] = 4
    elif state["step"] == 4:
        state["step"] = 5
        cmd("quit")


unreal.register_slate_post_tick_callback(tick)
unreal.log("CAPTURE armed: %s %dx%d warm-up %.0fs profile %.0fs options %s" % (shot, width, height, warmup, profile, options))
