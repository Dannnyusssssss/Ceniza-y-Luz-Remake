"""Entry point of ./Scripts/import.ps1 -Art: FBX exported from Blender (Art/export/) -> assets with their materials.

Needs the master materials (build_materials.py, part of import_all.py). Reproducible: running it twice gives the same assets.
"""
import importlib
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

for step in ("import_twins", "build_hit_windows", "build_alba_materials"):
    if step in sys.modules:
        importlib.reload(sys.modules[step])
    else:
        importlib.import_module(step)
