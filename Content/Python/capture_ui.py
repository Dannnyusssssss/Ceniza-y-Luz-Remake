"""Runs inside the game started by ./Scripts/capture.ps1 -Interface: opens a screen of the interface and takes a picture of
the window with the interface on it (the engine's high resolution screenshot leaves the interface out).

Arguments: <output folder> <name prefix> <screen> <device> <text sizes, 0..2 joined by '+'> <warm-up seconds>
           [<menu drift, -1..1> <profile seconds>]
The samples of the kit (Pieces, Modal) are opened with the development command Ceniza.UiTest; the player's settings are not
touched, the text size of the sample is its own. The front screens (Notice, Brief, Menu...) are opened with Ceniza.Front,
which writes made-up data and only runs on a throwaway -userdir (capture.ps1 passes one). Every picture is taken with
Ceniza.UiShot, once per text size. With profile seconds, a CSV profile of the last screen follows its picture.
The pieces of a journey between zones (Travel..., Banner..., GoTo) are taken in a game being played (capture.ps1 passes
-Character, which keeps the saved game in memory): the card is held still with Ceniza.Travel.Show, the names of the zones,
the way-out hint and a failed journey are the real ones, reached with the development commands and timed waits.
"""
import os
import sys
import time

import unreal

try:
    folder, prefix, screen, device = sys.argv[1:5]
    sizes = [int(s) for s in sys.argv[5].split("+")]
    warmup = float(sys.argv[6])
    drift = float(sys.argv[7]) if len(sys.argv) > 7 else 0.0
    profile = float(sys.argv[8]) if len(sys.argv) > 8 else 0.0
except (IndexError, ValueError):
    # Bad arguments: close the game at once instead of leaving it open until the script gives up.
    unreal.SystemLibrary.execute_console_command(None, "quit")
    raise

SIZE_NAMES = ("Normal", "Large", "ExtraLarge")
SAMPLES = ("Pieces", "Modal")
# Seconds for the screen to open, wrap its texts and settle, and at most for the picture to be written.
SETTLE = 3.0
SHOT_LIMIT = 15.0

state = {"t0": time.time(), "index": 0, "step": "warmup", "mark": 0.0, "path": ""}


# The level being played: the journeys change it.
current = {"map": "L_Lumbre"}


def world():
    return unreal.find_object(None, "/Game/Maps/%s.%s" % (current["map"], current["map"]))


def cmd(text):
    unreal.SystemLibrary.execute_console_command(world(), text)
    unreal.log("CAPTURE cmd: " + text)


# Seconds from asking for a journey until the name of the new zone is fully there, and until everything is gone.
BANNER_UP = 5.6
JOURNEY_OVER = 11.0


def journey_steps(size):
    """What leads to each picture of a journey: ("cmd", text), ("map", level now loaded), ("wait", s), ("shot", suffix)."""
    held = "Ceniza.Travel.Show %s %s %s " + str(size)
    off = "Ceniza.Travel.Show Off - - %d" % size
    go = lambda zone: [("cmd", "Ceniza.Zone %s" % zone), ("wait", 1.5), ("map", "L_%s" % zone)]
    if screen == "TravelCard":
        return [("cmd", held % ("Card", "Lumbre", "Bosque")), ("wait", 2.0), ("shot", "")]
    if screen == "TravelCardStart":
        return [("cmd", held % ("Card", "-", "Lumbre")), ("wait", 2.0), ("shot", "")]
    if screen.startswith("Banner"):
        zone = screen[len("Banner"):]
        first = go("Bosque") + [("wait", JOURNEY_OVER)] if zone == "Lumbre" else []
        return [("cmd", off)] + first + go(zone) + [("wait", BANNER_UP - 1.5), ("shot", "")]
    if screen == "GoTo":
        return go("Bosque") + [("wait", JOURNEY_OVER), ("cmd", "Ceniza.Goto Exit Bosque.ToLumbre 300 0"), ("wait", 2.0),
                               ("shot", "")]
    if screen == "TravelFailed":
        return [("cmd", "Ceniza.Travel.Fail 1"), ("cmd", "Ceniza.Travel.Cross Lumbre.ToBosque"), ("wait", 2.8),
                ("shot", ""), ("wait", 4.0), ("shot", "_hud")]
    return None


def journey_tick(now):
    """Runs the steps of a journey's picture, once per text size. False if the screen is not one of a journey."""
    if "steps" not in state:
        if state["index"] >= len(sizes):
            state["step"] = "done"
            cmd("quit")
            return True
        state["steps"] = journey_steps(sizes[state["index"]])
        state["at"] = 0
    if state["at"] >= len(state["steps"]):
        del state["steps"]
        state["index"] += 1
        return True
    kind, value = state["steps"][state["at"]]
    if kind == "cmd":
        cmd(value)
    elif kind == "map":
        current["map"] = value
    elif kind == "wait":
        if state["mark"] == 0.0:
            state["mark"] = now
        if now - state["mark"] < value:
            return True
    elif kind == "shot":
        if state["mark"] == 0.0:
            state["path"] = "%s/%s%s%s.png" % (folder, prefix, SIZE_NAMES[sizes[state["index"]]], value)
            state["mark"] = now
            cmd("Ceniza.UiShot %s" % state["path"])
            return True
        written = os.path.isfile(state["path"]) and now - state["mark"] >= 0.3
        if not written and now - state["mark"] < SHOT_LIMIT:
            return True
        if not written:
            unreal.log_error("CAPTURE picture not written: " + state["path"])
    state["mark"] = 0.0
    state["at"] += 1
    return True


def tick(delta):
    now = time.time()
    if state["step"] == "journey":
        journey_tick(now)
        return
    step = state["step"]
    if step == "warmup":
        if now - state["t0"] >= warmup:
            state["step"] = "journey" if journey_steps(0) else "open"
    elif step == "open":
        if state["index"] >= len(sizes):
            if profile > 0:
                # After the screen is shown: showing it caps the frame rate again.
                cmd("t.MaxFPS 0")
                cmd("r.VSync 0")
                state["step"], state["mark"] = "uncapped", now
                return
            state["step"] = "done"
            cmd("quit")
            return
        size = sizes[state["index"]]
        state["path"] = "%s/%s%s.png" % (folder, prefix, SIZE_NAMES[size])
        if screen in SAMPLES:
            cmd("Ceniza.UiTest %s %d %s" % (screen, size, device))
        else:
            cmd("Ceniza.Front %s %d" % (screen, size))
            cmd("Ceniza.MenuDrift %f" % drift)
        state["step"], state["mark"] = "settle", now
    elif step == "settle" and now - state["mark"] >= SETTLE:
        # A menu is up: its frame limit should be the one in force.
        unreal.log("CAPTURE t.MaxFPS %.0f" % unreal.SystemLibrary.get_console_variable_float_value("t.MaxFPS"))
        cmd("Ceniza.UiShot %s" % state["path"])
        state["step"], state["mark"] = "shot", now
    elif step == "shot":
        written = os.path.isfile(state["path"]) and now - state["mark"] >= 1.0
        if written or now - state["mark"] >= SHOT_LIMIT:
            if not written:
                unreal.log_error("CAPTURE picture not written: " + state["path"])
            state["index"] += 1
            state["step"] = "open"
    elif step == "uncapped" and now - state["mark"] >= SETTLE:
        cmd("csvprofile start")
        state["step"], state["mark"] = "profile", now
    elif step == "profile" and now - state["mark"] >= profile:
        cmd("csvprofile stop")
        state["step"], state["mark"] = "written", now
    elif step == "written" and now - state["mark"] >= SETTLE:
        state["step"] = "done"
        cmd("quit")


unreal.register_slate_post_tick_callback(tick)
unreal.log("CAPTURE armed: interface %s %s sizes %s" % (screen, device, sizes))
