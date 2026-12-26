"""Builds one test corner of the Swamp and one of the Cave with the final pieces, in /Game/Developers/H5E (never versioned):
  ./Scripts/import.ps1 -Script build_zone_corners.py
Needs import_zone_props.py. CENIZA_ZONES=Cueva rebuilds only that one."""
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import zones_cave  # noqa: E402
import zones_swamp  # noqa: E402
from zones_common import ELL, Level, eal  # noqa: E402

FOLDER = "/Game/Developers/H5E"
BUILD = {"Cienaga": zones_swamp.corner, "Cueva": zones_cave.corner}


def run():
    eal.make_directory(FOLDER)
    for zone_id in os.environ.get("CENIZA_ZONES", "Cienaga,Cueva").split(","):
        path = FOLDER + "/L_Corner" + zone_id
        if eal.does_asset_exist(path):
            ELL.load_level(path)
            for a in ELL.get_all_level_actors():
                if a.get_class().get_name() not in ("Brush", "WorldSettings", "DefaultPhysicsVolume"):
                    ELL.destroy_actor(a)
        else:
            ELL.new_level(path)
        BUILD[zone_id](Level({"id": zone_id, "bumps": []}))
        ELL.save_current_level()
        unreal.log("CORNER %s saved, %d actors" % (path, len(ELL.get_all_level_actors())))


run()
