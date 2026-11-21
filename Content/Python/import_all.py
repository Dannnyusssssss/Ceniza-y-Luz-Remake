"""Entry point of ./Scripts/import.ps1: runs every step in order (assets, materials, test maps)."""
import importlib
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

for step in ("import_characters", "build_materials", "build_faces", "assign_character_materials", "import_props", "build_looktest"):
    if step in sys.modules:
        importlib.reload(sys.modules[step])
    else:
        importlib.import_module(step)
