"""Entry point of ./Scripts/import.ps1 -Art: FBX exported from Blender (Art/export/) -> assets with their materials.

Steps: import_twins (Alba, Ciro, Blade, dummy, shared clips), build_hit_windows (hit windows from Balance.csv),
build_alba_materials (twin materials), import_enemies (4 enemies, projectile, clips, Impact/ActiveEnd notifies) and
build_enemy_materials (M_Enemy, outline, projectile, lock-on marker and their instances from Enemies.csv).

Needs the master materials (build_materials.py, part of import_all.py). Reproducible: running it twice gives the same assets.
"""
import importlib
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

for step in ("import_twins", "build_hit_windows", "build_alba_materials", "import_enemies", "build_enemy_materials"):
    if step in sys.modules:
        importlib.reload(sys.modules[step])
    else:
        importlib.import_module(step)
