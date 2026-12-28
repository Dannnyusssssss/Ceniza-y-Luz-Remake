"""Builds /Game/Maps/L_Lumbre, L_Bosque, L_Cienaga and L_Cueva from Data/Zones.json and Data/Puzzles.json (centimetres): ground, hills,
paths, blocks, structures, trees and rocks (fixed seed), chests, beacons, people, signs, gates, puzzle pieces, entry points,
exits, enemy points, light, post-process and the NavMesh of both agents. Placement only. It rebuilds the maps in place, so do
not edit them by hand. Run: ./Scripts/import.ps1 -Script build_zones.py   (needs the materials, props, characters and
import_scenery.py; the two wild zones, in zones_wilds*.py, also build_zone_materials.py, import_zone_props.py and
build_zone_fx.py).

Actors the game looks up: label and first tag = id, second tag = kind (see zones_common.py). Kinds: Entry, Chest, Beacon, Npc,
Sign, Gate, Exit, EnemyGroup, Switch, Mural, Reset, PushBlock, Plate, Solid, Structure, Block, PulseTarget, Shrine, Crack,
BossRoom. Also "PlayerStart" (default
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
import zones_menu  # noqa: E402
import zones_pieces as pieces  # noqa: E402
import zones_village as village  # noqa: E402
import zones_wilds  # noqa: E402
import zones_wilds_sync  # noqa: E402
from zones_camera import camera_bodies  # noqa: E402
from zones_corner import corner  # noqa: E402
from zones_scatter import scatter, segment_distance  # noqa: E402
from zones_common import (ELL, ENV, Level, build_crescent, build_ground_mesh, build_mist, eal, rot,  # noqa: E402
                          spawn_light_and_post)

MAPS = "/Game/Maps"
ZONES = ("Lumbre", "Bosque", "Cienaga", "Cueva")
DEFAULT_ENTRY = {"Lumbre": "Start", "Bosque": "FromLumbre", "Cienaga": "FromBosque", "Cueva": "FromCienaga"}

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
    material = ENV + "MI_Env_" + grass
    ground = lv.mesh(build_ground_mesh(lv, material), (0, 0, 0), material=material, kind="Ground")
    ground.static_mesh_component.set_collision_profile_name("BlockAll")
    # The hills are part of the ground mesh; each keeps a point with its id.
    for b in z["bumps"]:
        lv.point((b["X"], b["Y"], lv.ground(b["X"], b["Y"])), 0.0, b["id"], "Bump")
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
    """The blocks are the collision. What is seen: the walls of the village, the ruins, or the model of the structure that
    stands there. A block with none of them stays visible."""
    z = lv.zone
    by_footprint = {(s["X"], s["Y"]): s["kind"] for s in z["structures"]}
    sanctuaries = [s for s in z["structures"] if s["kind"] == "sanctuary"]
    for b in z["blocks"]:
        x, y, hx, hy, h = b["X"], b["Y"], b["halfX"], b["halfY"], b["height"]
        mural = next((p for p in puzzles.values() if p.get("mural") and p["zone"] == z["id"]
                      and (p["mural"]["X"], p["mural"]["Y"]) == (x, y)), None)
        if mural:
            pieces.mural(lv, mural, b)
            continue
        hidden = ((village.active(lv) and b["kind"] == "wall") or b["kind"] == "ruin"
                  or by_footprint.get((x, y)) in ("house", "stall", "well")
                  or any(village.inside(s, b) for s in sanctuaries))
        # The body follows what is seen where the model is not the box of the data: the round well, the wider altar and
        # the stones of the village wall, with a pillar at each end.
        shape, size = "Cube", (hx * 2, hy * 2, h)
        wall = village.active(lv) and b["kind"] == "wall"
        if by_footprint.get((x, y)) == "well":
            shape, size = "Cylinder", (194, 194, h)
        elif hx >= 60 and any(village.inside(s, b) for s in sanctuaries):
            size = (220, 220, 145)
        elif wall:
            size = (86, hy * 2, h)
        root = lv.shape(shape, (x, y, h / 2), size, "Stone", ident=b["id"], kind="Block", visible=not hidden)
        if wall:
            for end in (y - hy + village.WALL_END, y + hy - village.WALL_END):
                lv.shape("Cube", (x, end, 130), (104, 104, 260), None, parent=root, ident=b["id"], visible=False)
        if by_footprint.get((x, y)) == "well":  # the low stone beside the rim
            lv.shape("Cube", (x + 80, y - 80, 22), (30, 30, 44), None, parent=root, ident=b["id"], visible=False)
        if hx < 60 and any(village.inside(s, b) for s in sanctuaries):  # the foot of the column
            lv.shape("Cube", (x, y, 125), (90, 90, 250), None, parent=root, ident=b["id"], visible=False)
        if b["kind"] == "ruin":
            ruin(lv, b, root)


def ruin(lv, b, root):
    """Modules of about 250 cm along the longer side of the block, all turned the same way, and a broken end at each tip."""
    x, y, hx, hy = b["X"], b["Y"], b["halfX"], b["halfY"]
    along_y = hy >= hx
    half, thick = (hy, hx) if along_y else (hx, hy)
    yaw = 90.0 if along_y else 0.0

    def place(name, t, turned, scale):
        px, py = (x, y + t) if along_y else (x + t, y)
        village.add(lv, name, px, py, lv.ground(px, py), turned, scale)

    n = max(1, int(round(half * 2 / 250.0)))
    step = half * 2.0 / n
    pattern = "ABBABAAB"
    for i in range(n):
        place("SM_RuinWall" + pattern[(i + int(b["id"][-2:])) % len(pattern)], -half + (i + 0.5) * step, yaw,
              (step / 250.0, 1.15 if thick >= 60 else 1.0, 1.0))
    place("SM_RuinEnd", -half + 55.0, yaw, 1.0)
    place("SM_RuinEnd", half - 55.0, yaw + 180.0, 1.0)
    for t in (-half + 55.0, half - 55.0):  # the broken ends are wider than a thin wall
        px, py = (x, y + t) if along_y else (x + t, y)
        lv.shape("Cube", (px, py, 100), (126, 126, 200), None, parent=root, ident=b["id"], visible=False)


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
    for i, c in enumerate([] if z["id"] in zones_wilds.ZONES else z["crystals"]):  # the wild zones dress their own
        gz = lv.ground(c["X"], c["Y"])
        name = "SM_CrystalA" if i % 2 == 0 else "SM_CrystalB"
        # Unseen body around the base and the spikes of the model.
        lv.shape("Cylinder", (c["X"], c["Y"], gz + 80), (80, 80, 160), None, kind="Crystal", visible=False)
        lv.hull(c["X"], c["Y"], gz, 77.0 * i, village.CRYSTAL_OUTLINE[name], 160.0)
        village.add(lv, name, c["X"], c["Y"], gz, 77.0 * i)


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


def build_village_or_forest(lv, puzzles, npcs):
    zone = lv.zone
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


def build_zone(zone, puzzles, npcs):
    lv = Level(zone)
    if zone["id"] in zones_wilds.ZONES:
        zones_wilds.build(lv, puzzles, npcs, sign_yaw)
        markers(lv)
    else:
        build_village_or_forest(lv, puzzles, npcs)
    camera_bodies(lv, ELL.get_all_level_actors())
    side = lambda half: (half + 100.0) * 2.0 / 200.0  # noqa: E731
    vol = ELL.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(0, 0, 300))
    vol.set_actor_scale3d(unreal.Vector(side(zone["halfX"]), side(zone["halfY"]), 4.0))
    vol.set_actor_label("NavBounds_" + zone["id"])
    for tag, (loc, target) in CAMERAS.get(zone["id"], {}).items():
        lv.camera(tag, loc, target)
    if zone["id"] == "Lumbre":
        zones_menu.spawn()


def map_path(zone_id):
    return MAPS + "/L_" + zone_id


def check_nav(zone):
    """Every entry, enemy group, chest and neighbour (in the wild zones also beacons, shrines, signs and exits) must be on the
    NavMesh and reachable from the default entry, or in the Cave also from the one beyond the great crack, which is only
    crossed with the Impulse (gates and push blocks do not cut the NavMesh; water and cracks do)."""
    world = ELL.get_editor_world()
    lv = Level(zone)
    nav = unreal.NavigationSystemV1
    starts = [DEFAULT_ENTRY[zone["id"]]] + (["Medio"] if zone["id"] == "Cueva" else [])

    def project(p):
        loc = unreal.Vector(p["X"], p["Y"], lv.ground(p["X"], p["Y"]) + 30)
        return nav.project_point_to_navigation(world, loc, None, None, unreal.Vector(180, 180, 150))

    def walks(origin, hit):
        path = nav.find_path_to_location_synchronously(world, origin, hit)
        return path is not None and not path.is_partial()

    origins = [project(e) for e in zone["entries"] if e["id"] in starts]
    bad = []
    points = zone["entries"] + zone["enemies"] + zone["chests"] + zone["npcs"]
    if zone["id"] in zones_wilds.ZONES:
        points = points + zone["beacons"] + zone["shrines"] + zone["signs"] + zone["exits"]
    for p in points:
        hit = project(p)
        if hit is None:
            bad.append(p["id"] + " (off the NavMesh)")
        elif not any(walks(origin, hit) for origin in origins if origin is not None):
            bad.append(p["id"] + " (no full path)")
    if zone["id"] == "Cueva" and len(origins) == 2 and None not in origins and walks(origins[0], origins[1]):
        bad.append("the great crack can be walked around")
    unreal.log("ZONES NAV %s: %d of %d points reachable %s" % (zone["id"], len(points) - len(bad), len(points), bad))
    return not bad


def navmesh_phase(zone_id):
    """Inside the full editor (no render): the navigation data is only built while the editor ticks."""
    zones = load_data()[0]
    ELL.load_level(map_path(zone_id))
    world = ELL.get_editor_world()
    state = {"t0": time.time(), "asked": 0.0, "tries": 0, "quit_at": None, "done": False}
    meshes = {c.static_mesh for a in ELL.get_all_level_actors() for c in a.get_components_by_class(unreal.StaticMeshComponent)}

    def tick(delta):
        if state["done"]:
            if state["quit_at"] and time.time() >= state["quit_at"]:
                state["quit_at"] = None
                unreal.SystemLibrary.execute_console_command(world, "QUIT_EDITOR")
            return
        now = time.time() - state["t0"]
        navs = [a for a in ELL.get_all_level_actors() if a.get_class().get_name() == "RecastNavMesh"]
        if not state["asked"] and now > 3.0:
            for m in meshes - {None}:  # asking for its render data waits for a mesh that is still compiling (no collision yet)
                m.get_num_triangles(0)
            state["asked"], state["tries"] = now, state["tries"] + 1
            unreal.SystemLibrary.execute_console_command(world, "RebuildNavigation")
            return
        ready = (state["asked"] and now - state["asked"] > 7.0 and len(navs) >= 2
                 and not unreal.NavigationSystemV1.is_navigation_being_built(world))
        if not ready and now <= 200.0:
            return
        reachable = bool(ready) and check_nav(zones[zone_id])
        if not reachable and now <= 60.0:  # the ground may have got its collision after the build started: once more
            state["asked"] = 0.0
            return
        state["done"] = True
        state["quit_at"] = time.time() + 2.0
        if not reachable:  # never save a map without a complete NavMesh: launch_navmesh_phase stops when "saved" is missing
            unreal.log_error("ZONES NAV %s incomplete, not saved (recast actors: %d, tries: %d)" % (zone_id, len(navs), state["tries"]))
            return
        ELL.save_current_level()
        unreal.log("ZONES NAV %s saved, recast actors: %d, tries: %d" % (zone_id, len(navs), state["tries"]))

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
    synced = os.environ.get("CENIZA_ZONE_SYNC")
    if synced:  # only the points of the data: the built map keeps its look
        ELL.load_level(map_path(synced))
        zones_wilds_sync.sync_points(zones[synced])
        ELL.save_current_level()
        launch_navmesh_phase(synced)
        return
    eal.make_directory(MAPS)
    build_mist()
    build_crescent()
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
