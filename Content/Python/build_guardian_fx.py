"""Niagara of the broken armour of the Crystal Guardian: /Game/VFX/NS_GuardianArmorBreak and _Reduced (Reduce Motion or
Reduce Flicker: a few slow pieces and no ring). Spawned by the game code at the Core socket. Needs the Guardian materials
(import_guardian.py, build_guardian_materials.py). Full editor, like build_zone_fx.py:
The two assets must not exist when it runs (the engine cannot recreate them in the same session): delete them first.
  UnrealEditor <project> -nullrhi -unattended -EnablePlugins=CascadeToNiagaraConverter -ExecCmds="py .../build_guardian_fx.py"
Nothing loops or blinks: the pieces keep their steady glow and shrink as they fall.
"""
import builtins
import os
import sys
import traceback

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
_previous = getattr(builtins, "CENIZA_NO_BUILD", False)
builtins.CENIZA_NO_BUILD = True
from import_guardian import DEST, functions_of  # noqa: E402
builtins.CENIZA_NO_BUILD = _previous

PIECE = DEST + "/SM_GuardianShard"


def run():
    zone = functions_of("build_zone_fx.py")
    pale, violet, ring = zone["PALE"], zone["VIOLET"], zone["RING"]
    systems = {
        "NS_GuardianArmorBreak": [
            dict(label="Plates", colour=pale, alpha=1.0, life=(0.7, 0.95), size=1.0, grow=1.0, burst=16, radius=120.0,
                 speed=760.0, drag=0.8, gravity=900.0, mesh=PIECE, mesh_scale=2.0),
            dict(label="Splinters", colour=pale, alpha=1.0, life=(0.55, 0.85), size=1.0, grow=1.0, burst=26, radius=100.0,
                 speed=950.0, drag=1.2, gravity=900.0, mesh=PIECE, mesh_scale=0.8),
            dict(label="Ring", colour=violet, alpha=0.4, life=(0.35, 0.36), size=160.0, grow=3.6, burst=1, material=ring),
            dict(label="Dust", colour=pale, alpha=0.2, life=(0.7, 1.0), size=110.0, grow=1.7, burst=10, radius=120.0,
                 speed=140.0, drag=2.0),
        ],
        "NS_GuardianArmorBreak_Reduced": [
            dict(label="Plates", colour=pale, alpha=1.0, life=(0.8, 1.0), size=1.0, grow=1.0, burst=10, radius=150.0,
                 speed=110.0, drag=1.0, gravity=300.0, mesh=PIECE, mesh_scale=1.5),
        ],
    }
    state = {"ticks": 0}

    def tick(delta):
        state["ticks"] += 1
        if state["ticks"] == 30:  # let the editor finish starting
            try:
                if not hasattr(unreal, "FXConverterUtilitiesLibrary"):
                    raise RuntimeError("Falta -EnablePlugins=CascadeToNiagaraConverter")
                for name, emitters in systems.items():
                    zone["build_system"](name, emitters)
                unreal.log("GUARDIAN_FX done")
            except Exception:  # noqa: BLE001 - report it and still close the editor
                unreal.log_error("GUARDIAN_FX " + traceback.format_exc())
        elif state["ticks"] == 90:
            unreal.SystemLibrary.execute_console_command(None, "QUIT_EDITOR")

    unreal.register_slate_post_tick_callback(tick)


run()
