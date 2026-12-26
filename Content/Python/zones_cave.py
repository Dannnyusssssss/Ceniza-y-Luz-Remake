"""Pieces and dressing of the Prism Cave (no side effects on import) and its test corner."""
import random

import unreal

import zones_common
import zones_modular as modular
import zones_swamp as swamp
from zones_common import ENV

CAVE = "/Game/Props/Cave/"
CEILING_Z = 1400.0
VOID_Z = -440.0
EDGES = (CAVE + "SM_CrackEdgeA", CAVE + "SM_CrackEdgeB")


def shell(batch, path, x, y, z=0.0, yaw=0.0, scale=1.0, **options):
    """Walls and roof: they close the view but cast no shadow (the fill light of the zone stands for the crystals)."""
    batch.add(path, x, y, z, yaw, scale, shadow=False, **options)


def crack(lv, batch, rect):
    """Edge pieces and black bottom of a crack or a pit (x0, x1, y0, y1). The ground must have the same hole."""
    x0, x1, y0, y1 = rect
    modular.around(batch, rect, EDGES, CAVE + "SM_CrackCorner", shadow=False)
    bottom = lv.mesh(zones_common.SHAPES + "Plane", ((x0 + x1) / 2.0, (y0 + y1) / 2.0, VOID_Z),
                     ((x1 - x0) / 100.0, (y1 - y0) / 100.0, 1.0), ENV + "MI_Cave_Void", kind="Scenery", collide=False,
                     shadow=False)
    bottom.static_mesh_component.set_editor_property("affect_distance_field_lighting", False)


def walls(batch, side, start, end, fixed):
    """A straight run of 400 cm wall pieces; side = which edge of the room ('min_y', 'max_x', 'max_y', 'min_x')."""
    yaw = {"min_y": 0.0, "max_x": 90.0, "max_y": 180.0, "min_x": -90.0}[side]
    count = max(1, int(round((end - start) / 400.0)))
    step = (end - start) / count
    for i in range(count):
        t = start + step * (i + 0.5)
        x, y = (t, fixed) if side.endswith("_y") else (fixed, t)
        shell(batch, CAVE + "SM_CaveWall" + "ABBAAB"[i % 6], x, y, 0.0, yaw, (step / 400.0, 1.0, 1.0))


def blockers(lv, room, height=900.0):
    """Unseen boxes along the four walls, taller than the camera can climb (about 7.3 m): the wall meshes have no
    collision, and the camera would look in from outside."""
    x0, x1, y0, y1 = room
    for x, y, sx, sy in (((x0 + x1) / 2.0, y0 + 40.0, x1 - x0, 100.0), ((x0 + x1) / 2.0, y1 - 40.0, x1 - x0, 100.0),
                         (x0 + 40.0, (y0 + y1) / 2.0, 100.0, y1 - y0), (x1 - 40.0, (y0 + y1) / 2.0, 100.0, y1 - y0)):
        lv.shape("Cube", (x, y, height / 2.0), (sx, sy, height), None, kind="Bound", visible=False)


# Centre of each piece of the barrier from the origin of the whole (docs/ART.md, "Ciénaga y Cueva").
SHARDS = ((-210, 3, 80), (-76, -13, 80), (36, 0, 88), (206, 0, 79), (-222, 1, 203), (-46, -2, 218), (97, -13, 195),
          (221, -1, 204))


def shards(lv, x, y):
    """The eight pieces where the barrier stands, hidden: the game swaps the whole for them, moves them apart and raises
    Dissolve on their material. Tagged "Shard"."""
    for i, (dx, dy, dz) in enumerate(SHARDS):
        a = lv.mesh(CAVE + "SM_CrystalBarrierP%d" % (i + 1), (x + dx, y + dy, dz), material=ENV + "MI_Cave_CrystalShatter",
                    kind="Shard", collide=False, shadow=False, movable=True)
        a.set_actor_hidden_in_game(True)


def ceiling(batch, bounds):
    """800 x 800 slabs at 14 m, turned a quarter at a time."""
    x0, x1, y0, y1 = bounds
    x, i = x0 + 400.0, 0
    while x - 400.0 < x1:
        y, j = y0 + 400.0, 0
        while y - 400.0 < y1:
            shell(batch, CAVE + "SM_CaveCeiling" + "AB"[(i + j) % 2], x, y, CEILING_Z, 90.0 * ((i * 2 + j) % 4))
            y, j = y + 800.0, j + 1
        x, i = x + 800.0, i + 1


def prism(lv, batch, symbol, x, y, lit):
    batch.add(CAVE + "SM_PuzzlePrism", x, y, collide=True)
    skin = {"Glow": ENV + ("MI_Cave_GlowOn" if lit else "MI_Cave_GlowOff")}
    for dx, dy, yaw in ((0, 40, 0.0), (40, 0, -90.0), (0, -40, 180.0), (-40, 0, 90.0)):
        batch.add(swamp.SWAMP + "SM_Mark" + symbol, x + dx, y + dy, swamp.MARK_Z, yaw, skin=skin, shadow=False)
    if lit:
        lv.light((x, y, 300.0), (214, 196, 255), 130.0, 650.0)


def cluster(lv, batch, size, x, y, yaw=0.0, scale=1.0, light=None):
    """A crystal cluster. Its glow is constant in the material; light = (colour, candelas, radius) adds one of the few real
    lights of the zone, without shadows."""
    batch.add(CAVE + "SM_CaveCrystal" + size, x, y, 0.0, yaw, scale, collide=size != "S", shadow=size != "S")
    if light:
        lv.light((x, y + 90.0, 150.0 * scale), *light)


# ---------------------------------------------------------------------------
# Test corner
# ---------------------------------------------------------------------------

ROOM = (-1300.0, 2100.0, -800.0, 1600.0)
CRACK = (30.0, 370.0, -800.0, 1500.0)
PIT = (-1000.0, -400.0, -80.0, 520.0)
CAMERAS = {
    "Cam_A": ((-330.0, 1080.0, 300.0), (-60.0, -500.0, 330.0), 95.0),
    "Cam_B": ((1150.0, 760.0, 330.0), (-420.0, -420.0, 420.0), 90.0),
    "Cam_C": ((-1100.0, 1300.0, 520.0), (500.0, -300.0, 150.0), 90.0),
}
START = (-230.0, 420.0, -90.0)


def corner(lv):
    """Walls, a roof at 14 m, the great crack, a pit with its prism, clusters, columns, the barrier and the shadow gate."""
    rng = random.Random(7)
    batch = modular.Batch(lv)
    ground = modular.GROUND_MESHES + "Cueva"
    material = ENV + "MI_Env_GroundCueva"
    modular.ground_with_holes(ground, material, ROOM, [CRACK, PIT], cell=100.0, depth=-150.0)
    a = lv.mesh(ground, (0, 0, 0), material=material, kind="Ground")
    a.static_mesh_component.set_collision_profile_name("BlockAll")
    crack(lv, batch, CRACK)
    crack(lv, batch, PIT)
    # North side: a corner, two arched exits (barrier and shadow gate) and plain wall.
    shell(batch, CAVE + "SM_CaveWallCorner", -1300.0, -800.0)
    for x in (-700.0, 900.0):
        shell(batch, CAVE + "SM_CaveArch", x, -800.0)
    batch.add(CAVE + "SM_CrystalBarrier", -700.0, -830.0)
    shards(lv, -700.0, -830.0)
    batch.add(CAVE + "SM_ShadowGate", 900.0, -830.0, shadow=False)
    for name, x in (("A", -100), ("B", 300), ("A", 1500), ("B", 1900)):
        shell(batch, CAVE + "SM_CaveWall" + name, float(x), -800.0)
    walls(batch, "min_x", -600.0, 1400.0, -1300.0)
    shell(batch, CAVE + "SM_CaveWallCorner", -1300.0, 1600.0, 0.0, -90.0)
    walls(batch, "max_y", -1100.0, 1900.0, 1600.0)
    shell(batch, CAVE + "SM_CaveWallCorner", 2100.0, 1600.0, 0.0, 180.0)
    walls(batch, "max_x", -600.0, 1400.0, 2100.0)
    shell(batch, CAVE + "SM_CaveWallCorner", 2100.0, -800.0, 0.0, 90.0)
    for i in range(4):
        shell(batch, CAVE + "SM_CaveRidge", 1500.0, -460.0 + 400.0 * i, 0.0, -90.0 - 180.0 * (i % 2), collide=True)
    ceiling(batch, ROOM)
    blockers(lv, ROOM)
    prism(lv, batch, "Star", (PIT[0] + PIT[1]) / 2.0, (PIT[2] + PIT[3]) / 2.0, False)
    for name, x, y, yaw in (("StalactitesA", -350, -300, 20), ("StalactitesB", -900, -100, 70), ("StalactitesA", 300, -500, 200),
                            ("StalactitesB", 700, -100, 10), ("StalactitesA", 900, 500, 90), ("StalactitesB", 100, 200, 130)):
        shell(batch, CAVE + "SM_" + name, float(x), float(y), CEILING_Z, -float(yaw))
    for x, y, yaw in ((620, -330, 30), (-1120, 860, 200)):
        batch.add(CAVE + "SM_CaveColumn", float(x), float(y), 0.0, -float(yaw), collide=True)
    for name, x, y, yaw, s in (("StalagmitesA", -1130, -420, 40, 1.0), ("StalagmitesB", -160, -560, 0, 1.0),
                               ("StalagmitesA", 1340, -250, 200, 1.0), ("StalagmitesB", 560, 380, 120, 1.1),
                               ("StalagmitesA", -700, 1350, 80, 1.0), ("StalagmitesB", 1800, 1200, 10, 1.0)):
        batch.add(CAVE + "SM_" + name, float(x), float(y), 0.0, -float(yaw), s, collide=name.endswith("A"))
    blue, violet, pink = (110, 130, 255), (176, 128, 255), (255, 110, 230)
    cluster(lv, batch, "L", -1130, -610, -20, light=(blue, 220.0, 800.0))
    cluster(lv, batch, "M", -240, -640, -200, light=(pink, 100.0, 600.0))
    cluster(lv, batch, "S", -300, -520, -40)
    cluster(lv, batch, "M", 500, -560, -90, light=(blue, 120.0, 650.0))
    cluster(lv, batch, "S", 540, 300, -10, 1.2)
    cluster(lv, batch, "L", 1330, -470, -140, 0.9, light=(blue, 200.0, 800.0))
    cluster(lv, batch, "S", -1150, 560)
    cluster(lv, batch, "M", -1100, 1300, 30, light=(violet, 120.0, 650.0))
    for _ in range(14):
        x, y = rng.uniform(450.0, 1350.0), rng.uniform(600.0, 1500.0)
        cluster(lv, batch, "S", x, y, rng.uniform(0, 360), rng.uniform(0.7, 1.1))
    lv.light((-700.0, -650.0, 190.0), (160, 165, 255), 90.0, 650.0)
    batch.flush()
    modular.light_and_post("Cueva")
    modular.player_start(lv, START[0], START[1], START[2])
    for tag, (loc, target, fov) in CAMERAS.items():
        lv.camera(tag, loc, target, fov)
