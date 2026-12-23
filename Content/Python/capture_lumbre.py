"""Runs inside the game (-game) on L_LumbreShots (build_lumbre_shots.py): one HighResShot per fixed camera, then quits.

Arguments: <screenshot prefix> <width> <height> <warm-up seconds> <camera tag>[+<camera tag>...]
Writes <prefix>_<tag without Cam_>.png. The view switches between map cameras; the player's camera is not moved.
"""
import sys
import time

import unreal

prefix, width, height, warmup = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), float(sys.argv[4])
cameras = sys.argv[5].split("+")  # "," separates commands in -ExecCmds
MAP = "/Game/Developers/LumbreShots/L_LumbreShots.L_LumbreShots"
state = {"t0": time.time(), "i": 0}


def world():
    return unreal.find_object(None, MAP)


def command(text):
    unreal.SystemLibrary.execute_console_command(world(), text)


def view(tag):
    cam = unreal.GameplayStatics.get_all_actors_with_tag(world(), tag)[0]
    pc = unreal.GameplayStatics.get_player_controller(world(), 0)
    pc.un_possess()
    pc.set_view_target_with_blend(cam, 0.0)


def shot(tag):
    command('HighResShot %dx%d filename="%s_%s.png"' % (width, height, prefix, tag[4:]))
    unreal.log("CAPTURE shot " + tag)


steps = []
for n, tag in enumerate(cameras):
    start = warmup + 7.0 * n
    steps.append((start - 5.0, lambda t=tag: view(t)))
    steps.append((start, lambda t=tag: shot(t)))
steps.append((warmup + 7.0 * len(cameras), lambda: command("quit")))


def tick(delta):
    if state["i"] < len(steps) and time.time() - state["t0"] >= steps[state["i"]][0]:
        _, fn = steps[state["i"]]
        state["i"] += 1
        fn()


unreal.register_slate_post_tick_callback(tick)
unreal.log("CAPTURE armed: %s" % cameras)
