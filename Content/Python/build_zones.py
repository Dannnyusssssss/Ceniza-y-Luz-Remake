"""Builds /Game/Maps/L_Lumbre and /Game/Maps/L_Bosque from Data/Zones.json and Data/Puzzles.json (centimetres): ground, hills,
paths, blocks, structures, trees and rocks (fixed seed), chests, beacons, people, signs, gates, puzzle pieces, entry points,
exits, enemy points, light, post-process and the NavMesh of both agents. Placement only. It rebuilds the maps in place, so do
not edit them by hand. Run: ./Scripts/import.ps1 -Script build_zones.py   (needs the materials, props, characters and
import_nature.py).

Actors the game looks up: label and first tag = id, second tag = kind (see zones_common.py). Kinds: Entry, Chest, Beacon, Npc,
Sign, Gate, Exit, EnemyGroup, Switch, Mural, Reset, PushBlock, Plate, Solid, Structure, Block. Also "PlayerStart" (default
entry of the zone), "Dummy" and "Altar" (Lumbre). Cameras Cam_* are only for capture.ps1 -Map.
"""
import collections
import csv
import json
import math
import os
import subprocess
import sys
import tempfile
import time

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import env_textures  # noqa: E402
import zones_pieces as pieces  # noqa: E402
import zones_village as village  # noqa: E402
from zones_corner import corner  # noqa: E402
from zones_scatter import scatter, segment_distance  # noqa: E402
from zones_common import DOME, ELL, ENV, MAT, Level, build_dome, build_mist, eal, rot, spawn_light_and_post  # noqa: E402

MAPS = "/Game/Maps"
ZONES = ("Lumbre", "Bosque")
DEFAULT_ENTRY = {"Lumbre": "Start", "Bosque": "FromLumbre"}
MARGIN = 1200.0  # ground beyond the playable area, where the outer ring of trees stands

# tag: (location, target)
CAMERAS = {
    "Lumbre": {
        "Cam_Start": ((-2150, 0, 330), (-400, 0, 80)),
        "Cam_Plaza": ((-900, -500, 420), (500, 700, 60)),
        "Cam_Sanctuary": ((500, -500, 380), (1650, -1450, 120)),
        "Cam_Gate": ((1500, 250, 300), (2500, 0, 140)),
        "Cam_Top": ((-3300, -2600, 3600), (100, 100, 0)),
        # The corner of Oren: entering from the path, under a tree and the grass up close.
        "Cam_Corner": ((-60, 130, 280), (1150, 1500, 190)),
        "Cam_CornerTree": ((1330, 420, 210), (2150, 1150, 290)),
        "Cam_CornerGrass": ((1900, 1250, 95), (2420, 1750, 40)),
        # The village from the height of the player: the plaza, the wall with its gate and the entry looking back.
        "Cam_Low": ((-520, -420, 190), (700, 1150, 90)),
        "Cam_Wall": ((1750, 620, 230), (2500, -180, 110)),
        "Cam_Back": ((-700, 150, 280), (-2600, -100, 90)),
    },
    "Bosque": {
        "Cam_Start": ((-3900, 0, 320), (-2400, 100, 80)),
        "Cam_Puzzle": ((-1300, 100, 700), (100, 1100, 0)),
        "Cam_Symbols": ((-1400, -600, 420), (-1350, -2000, 90)),
        "Cam_Claro": ((1200, -250, 420), (2200, 700, 60)),
        "Cam_Fireflies": ((1600, 1200, 260), (2900, 1500, 100)),
        "Cam_Top": ((-4900, -3400, 4800), (0, 0, 0)),
    },
}


def load_data():
    def read(name):
        with open(os.path.join(unreal.Paths.project_dir(), "Data", name), "r", encoding="utf-8", newline="") as f:
            return json.load(f) if name.endswith(".json") else list(csv.DictReader(f))

    zones = {z["id"]: z for z in read("Zones.json")["zones"]}
    puzzles = {p["id"]: p for p in read("Puzzles.json")["puzzles"]}
    npcs = {r["Name"]: r for r in read("Npcs.csv")}
    return zones, puzzles, npcs


def terrain(lv):
    z = lv.zone
    grass = "Grass" if z["id"] == "Lumbre" else "GrassForest"
    hx, hy = z["halfX"], z["halfY"]
    lv.shape("Cube", (0, 0, -50), ((hx + MARGIN) * 2, (hy + MARGIN) * 2, 100), grass, kind="Ground")
    for b in z["bumps"]:
        lv.mesh(DOME, (b["X"], b["Y"], 0), (b["radius"] / 100.0, b["radius"] / 100.0, b["height"] / 100.0),
                ENV + "MI_Env_" + grass, ident=b["id"], kind="Bump", shadow=False)
    # Paths, paving and the puzzle grid are painted by the ground material (mask made from the data); each path keeps a
    # point with its id.
    for p in z["paths"]:
        x, y = (p["AX"] + p["BX"]) / 2, (p["AY"] + p["BY"]) / 2
        lv.point((x, y, lv.ground(x, y)), 0.0, p["id"], "Path")
    # Unseen walls at the edge of the zone.
    for x, y, sx, sy in ((hx + 60, 0, 100, hy * 2 + 220), (-hx - 60, 0, 100, hy * 2 + 220),
                         (0, hy + 60, hx * 2 + 220, 100), (0, -hy - 60, hx * 2 + 220, 100)):
        lv.shape("Cube", (x, y, 200), (sx, sy, 400), None, kind="Bound", visible=False)


def blocks(lv, puzzles):
    z = lv.zone
    by_footprint = {(s["X"], s["Y"]): s["kind"] for s in z["structures"]}
    for b in z["blocks"]:
        x, y, hx, hy, h = b["X"], b["Y"], b["halfX"], b["halfY"], b["height"]
        mural = next((p for p in puzzles.values() if p.get("mural") and p["zone"] == z["id"]
                      and (p["mural"]["X"], p["mural"]["Y"]) == (x, y)), None)
        if mural:
            pieces.mural(lv, mural, b)
            continue
        kind = by_footprint.get((x, y))
        modelled = village.active(lv) and b["kind"] == "wall"  # seen as the models of zones_village.wall
        hidden = modelled or kind in ("house", "stall", "well")  # the structure is what is seen; the block is its collision
        if b["id"] == "Lumbre.B13":
            mat = "Stone"  # altar of the Blade
        elif b["kind"] == "ruin":
            mat = "StoneMoss"
        else:
            mat = "Stone"
        root = lv.shape("Cube", (x, y, h / 2), (hx * 2, hy * 2, h), mat, ident=b["id"], kind="Block", visible=not hidden)
        if b["kind"] in ("wall", "ruin") and not modelled:  # capstones, slightly uneven
            along_y = hy >= hx
            half = hy if along_y else hx
            n = max(1, int(half * 2 // 160))
            for i in range(n):
                t = -half + (i + 0.5) * half * 2 / n
                loc = (x, y + t, h + 9) if along_y else (x + t, y, h + 9)
                step = half * 2 / n - 8
                size = (hx * 2 + 24, step, 18 + 14 * (i % 3 == 1)) if along_y else (step, hy * 2 + 24, 18 + 14 * (i % 3 == 1))
                lv.shape("Cube", loc, size, "Stone", parent=root, ident=b["id"], collide=False)


def markers(lv):
    z = lv.zone
    for e in z["entries"]:
        lv.point((e["X"], e["Y"], lv.ground(e["X"], e["Y"]) + 100), e["YawDegrees"], e["id"], "Entry")
        if e["id"] == DEFAULT_ENTRY[z["id"]]:
            a = ELL.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(e["X"], e["Y"], lv.ground(e["X"], e["Y"]) + 100),
                                           rot(yaw=e["YawDegrees"]))
            lv.register(a, "PlayerStart", "PlayerStart")
    for e in z["exits"]:
        a = ELL.spawn_actor_from_class(unreal.TriggerBox, unreal.Vector(e["X"], e["Y"], 150), rot())
        a.get_component_by_class(unreal.BoxComponent).set_box_extent(unreal.Vector(e["halfX"], e["halfY"], 150))
        lv.register(a, e["id"], "Exit")
    for e in z["enemies"]:
        lv.point((e["X"], e["Y"], lv.ground(e["X"], e["Y"])), 180.0, e["id"], "EnemyGroup")
    if z["dummy"]:
        lv.point((z["dummy"]["X"], z["dummy"]["Y"], 0), 180.0, "Dummy", "Dummy")
    if z["altar"]:
        a = z["altar"]
        lv.mesh("/Game/Props/Blade/SM_Blade", (a["X"], a["Y"], 190), rotation=rot(pitch=-90), ident="Altar", kind="Altar",
                collide=False, movable=True)
        lv.light((a["X"] - 60, a["Y"], 190), (170, 220, 255), 6.0, 600.0)
    for c in z["crystals"]:
        gz = lv.ground(c["X"], c["Y"])
        root = lv.shape("Cone", (c["X"], c["Y"], gz + 80), (60, 60, 160), MAT + "/MI_Crystal_R1", kind="Crystal")
        for dx, dy, h, tilt in ((45, 10, 90, 20), (-35, 30, 70, -25), (0, -45, 60, 15)):
            lv.shape("Cone", (c["X"] + dx, c["Y"] + dy, gz + h / 2), (34, 34, h), MAT + "/MI_Crystal_R1",
                     rotation=rot(pitch=tilt), parent=root, ident="Crystal", collide=False)


def sign_yaw(zone, s):
    """The written face looks at the nearest path, or back along the walk (-X) if it stands on it."""
    d, (px, py) = min(segment_distance(s["X"], s["Y"], p) for p in zone["paths"])
    if s["id"] == "Bosque.CartelSimbolos":
        return 90.0
    if s["id"] == "Bosque.CartelBloques":
        return -135.0
    if d < 40 or d > 800:
        return 180.0
    return math.degrees(math.atan2(py - s["Y"], px - s["X"]))


def build_zone(zone, puzzles, npcs):
    lv = Level(zone)
    spawn_light_and_post(zone["id"])
    terrain(lv)
    blocks(lv, puzzles)
    for s in zone["structures"]:
        pieces.STRUCTURES[s["kind"]](lv, s)
    for g in zone["gates"]:
        pieces.gate(lv, g)
    for c in zone["chests"]:
        pieces.chest(lv, c)
    for b in zone["beacons"]:
        pieces.beacon(lv, b)
    for n in zone["npcs"]:
        pieces.person(lv, n, npcs[n["id"]])
    for s in zone["signs"]:
        pieces.sign(lv, s, sign_yaw(zone, s))
    for pid in zone["puzzles"]:
        p = puzzles[pid]
        (pieces.blocks_puzzle if p["kind"] == "blocks" else pieces.sequence_puzzle)(lv, p)
    markers(lv)
    scatter(lv, puzzles)
    if village.active(lv):
        village.dress(lv)
        corner(lv)
        village.flush(lv)
    side = lambda half: (half + 100.0) * 2.0 / 200.0  # noqa: E731
    vol = ELL.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(0, 0, 300))
    vol.set_actor_scale3d(unreal.Vector(side(zone["halfX"]), side(zone["halfY"]), 4.0))
    vol.set_actor_label("NavBounds_" + zone["id"])
    for tag, (loc, target) in CAMERAS[zone["id"]].items():
        lv.camera(tag, loc, target)


def map_path(zone_id):
    return MAPS + "/L_" + zone_id


def check_nav(zone):
    """Every entry, enemy group and chest must be on the NavMesh and reachable from the default entry (gates and push blocks
    do not cut the NavMesh)."""
    world = ELL.get_editor_world()
    lv = Level(zone)
    nav = unreal.NavigationSystemV1
    start = next(e for e in zone["entries"] if e["id"] == DEFAULT_ENTRY[zone["id"]])
    origin = unreal.Vector(start["X"], start["Y"], lv.ground(start["X"], start["Y"]) + 50)
    bad = []
    points = zone["entries"] + zone["enemies"] + zone["chests"] + zone["npcs"]
    for p in points:
        loc = unreal.Vector(p["X"], p["Y"], lv.ground(p["X"], p["Y"]) + 30)
        hit = nav.project_point_to_navigation(world, loc, None, None, unreal.Vector(180, 180, 150))
        if hit is None:
            bad.append(p["id"] + " (off the NavMesh)")
            continue
        path = nav.find_path_to_location_synchronously(world, origin, hit)
        if path is None or path.is_partial():
            bad.append(p["id"] + " (no full path)")
    unreal.log("ZONES NAV %s: %d of %d points reachable %s" % (zone["id"], len(points) - len(bad), len(points), bad))
    return not bad


def navmesh_phase(zone_id):
    """Inside the full editor (no render): the navigation data is only built while the editor ticks."""
    zones = load_data()[0]
    ELL.load_level(map_path(zone_id))
    world = ELL.get_editor_world()
    state = {"t0": time.time(), "asked": False, "quit_at": None, "done": False}

    def tick(delta):
        if state["done"]:
            if state["quit_at"] and time.time() >= state["quit_at"]:
                state["quit_at"] = None
                unreal.SystemLibrary.execute_console_command(world, "QUIT_EDITOR")
            return
        now = time.time() - state["t0"]
        navs = [a for a in ELL.get_all_level_actors() if a.get_class().get_name() == "RecastNavMesh"]
        if not state["asked"] and now > 3.0:
            state["asked"] = True
            unreal.SystemLibrary.execute_console_command(world, "RebuildNavigation")
            return
        ready = state["asked"] and now > 10.0 and len(navs) >= 2 and not unreal.NavigationSystemV1.is_navigation_being_built(world)
        if ready or now > 200.0:
            state["done"] = True
            state["quit_at"] = time.time() + 2.0
            if not ready:
                unreal.log_error("ZONES NAV %s timeout (recast actors: %d)" % (zone_id, len(navs)))
                return
            if not check_nav(zones[zone_id]):
                unreal.log_warning("ZONES NAV %s has unreachable points" % zone_id)
            ELL.save_current_level()
            unreal.log("ZONES NAV %s saved, recast actors: %d" % (zone_id, len(navs)))

    unreal.register_slate_post_tick_callback(tick)


def launch_navmesh_phase(zone_id):
    exe = os.path.join(unreal.Paths.engine_dir(), "Binaries", "Win64", "UnrealEditor.exe")
    project = unreal.Paths.convert_relative_path_to_full(unreal.Paths.get_project_file_path())
    script = os.path.abspath(__file__).replace("\\", "/")
    log = os.path.join(tempfile.gettempdir(), "zones_nav_%s.log" % zone_id)
    if os.path.isfile(log):
        os.remove(log)
    cmd = [exe, project, "-nullrhi", "-nosplash", "-NoSound", "-unattended", "-nohmd", "-abslog=" + log, "-ExecCmds=py " + script]
    process = subprocess.Popen(cmd, env=dict(os.environ, CENIZA_ZONE_NAV=zone_id))
    try:
        process.wait(timeout=500)
    except subprocess.TimeoutExpired:
        process.kill()
        raise RuntimeError("La fase de navegacion no termino: " + log)
    saved = False
    with open(log, "r", encoding="utf-8", errors="replace") as f:
        for line in f:
            if "ZONES NAV" in line:
                unreal.log(line.strip())
                saved = saved or "saved, recast" in line
    if not saved:
        raise RuntimeError("No se guardo el NavMesh de %s: %s" % (zone_id, log))


def run():
    if os.environ.get("CENIZA_ZONE_NAV"):
        navmesh_phase(os.environ["CENIZA_ZONE_NAV"])
        return
    zones, puzzles, npcs = load_data()
    eal.make_directory(MAPS)
    build_dome()
    build_mist()
    env_textures.refresh_masks()
    # CENIZA_ZONES=Lumbre rebuilds only that map (the other one stays byte for byte).
    wanted = [z for z in ZONES if z in os.environ.get("CENIZA_ZONES", ",".join(ZONES)).split(",")]
    for zone_id in wanted:
        if eal.does_asset_exist(map_path(zone_id)):
            ELL.load_level(map_path(zone_id))
            keep = ("Brush", "WorldSettings", "DefaultPhysicsVolume")
            for a in ELL.get_all_level_actors():
                if a.get_class().get_name() not in keep:
                    ELL.destroy_actor(a)
        else:
            ELL.new_level(map_path(zone_id))
        build_zone(zones[zone_id], puzzles, npcs)
        ELL.save_current_level()
        actors = ELL.get_all_level_actors()
        kinds = collections.Counter(str(a.tags[1]) if len(a.tags) > 1 and str(a.tags[0]) != "Part" else
                                    "Part" if a.tags else a.get_class().get_name() for a in actors)
        unreal.log("ZONES KINDS %s %s" % (zone_id, dict(sorted(kinds.items()))))
        unreal.log("MAP %s (geometry saved, %d actors)" % (map_path(zone_id), len(actors)))
    for zone_id in wanted:
        launch_navmesh_phase(zone_id)


run()
