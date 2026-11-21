"""Runs inside the game started with -game by ./Scripts/capture.ps1 (does not move the camera).

Arguments: <screenshot path> <width> <height> <warm-up seconds> <profile seconds, 0 = no profile> <map path> [camera tag]
With a camera tag (e.g. Cam_Alba) the view switches to the fixed map camera that carries that tag (cuts, no blend).
Waits for the scene to settle (shaders, streaming, temporal history), takes a HighResShot, optionally records a
CSV profile, and quits.
"""
import sys
import time
import unreal

shot, width, height, warmup, profile = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), float(sys.argv[4]), float(sys.argv[5])
camera_tag = sys.argv[7] if len(sys.argv) > 7 else ""
map_path = sys.argv[6]  # e.g. /Game/Maps/L_LookTest.L_LookTest : in -game the loaded map is the game world

state = {"t0": time.time(), "step": 0, "t_mark": 0.0, "cam_done": not camera_tag}


def set_camera():
    world = unreal.find_object(None, map_path)
    cams = unreal.GameplayStatics.get_all_actors_with_tag(world, camera_tag)
    if not cams:
        unreal.log_error("CAPTURE camera with tag not found: " + camera_tag)
        return
    pc = unreal.GameplayStatics.get_player_controller(world, 0)
    pc.set_view_target_with_blend(cams[0], 0.0)
    unreal.log("CAPTURE view target: " + camera_tag)


def cmd(text):
    world = unreal.find_object(None, map_path)
    unreal.SystemLibrary.execute_console_command(world, text)
    unreal.log("CAPTURE cmd: " + text)


def tick(delta):
    now = time.time() - state["t0"]
    if not state["cam_done"] and now >= max(1.0, warmup - 8.0):
        state["cam_done"] = True
        set_camera()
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
unreal.log("CAPTURE armed: %s %dx%d warm-up %.0fs profile %.0fs" % (shot, width, height, warmup, profile))
