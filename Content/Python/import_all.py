"""Entry point of ./Scripts/import.ps1: runs every step in order (assets, materials, test maps)."""
import importlib
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

for step in ("build_materials", "import_art", "build_looktest", "import_lumbre", "build_lumbre_materials", "import_nature", "import_village", "import_scenery", "build_zones", "import_ui"):
    if step in sys.modules:
        importlib.reload(sys.modules[step])
    else:
        importlib.import_module(step)
