"""Pieces and dressing of the Prism Cave (no side effects on import) and its test corner."""
import math
import random

import unreal

import zones_common
import zones_modular as modular
import zones_swamp as swamp
from zones_common import ENV, eal, load, rot  # noqa: F401

CAVE = "/Game/Props/Cave/"
CEILING_Z = 1400.0
VOID_Z = -440.0
EDGES = (CAVE + "SM_CrackEdgeA", CAVE + "SM_CrackEdgeB")
CORNER_GROUND = "/Game/Developers/H5E/SM_Ground_"
PUZZLE_STONE = ENV + "MI_Cave_PuzzleStone"  # lighter than the walls behind it
# Three tints of the same slate, so that no two neighbouring pieces have the same tone.
WALL_SKINS = ({"Stone": ENV + "MI_Cave_Stone"}, {"Stone": ENV + "MI_Cave_StoneCool"}, {"Stone": ENV + "MI_Cave_StoneWarm"})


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
    # Black sheets just in front of the sides of the ground mesh, which would show the paving between the edge stones.
    tall, mid = -VOID_Z - 3.0, (VOID_Z - 3.0) / 2.0
    for x, y, yaw, length in (((x0 + x1) / 2.0, y0 + 1.0, 0.0, x1 - x0), ((x0 + x1) / 2.0, y1 - 1.0, 0.0, x1 - x0),
                              (x0 + 1.0, (y0 + y1) / 2.0, 90.0, y1 - y0), (x1 - 1.0, (y0 + y1) / 2.0, 90.0, y1 - y0)):
        side = lv.mesh(zones_common.SHAPES + "Plane", (x, y, mid), (length / 100.0, tall / 100.0, 1.0), ENV + "MI_Cave_Void",
                       rot(yaw=yaw, roll=90.0), collide=False, shadow=False)
        side.static_mesh_component.set_editor_property("affect_distance_field_lighting", False)


def existing(names):
    return [CAVE + n for n in names if eal.does_asset_exist(CAVE + n)]


# Order of the wall pieces along a run (artist's mix: never two D together).
WALL_ORDER = "ACBDCADB"


def walls(batch, side, start, end, fixed):
    """A straight run of 400 cm wall pieces; side = which edge of the room ('min_y', 'max_x', 'max_y', 'min_x'). The
    pieces A to D are mixed with a fixed seed and change in tint, depth, sink and height, so that no course of stones runs
    along the wall; boulders and small crystals break its foot (without collision)."""
    yaw = {"min_y": 0.0, "max_x": 90.0, "max_y": 180.0, "min_x": -90.0}[side]
    count = max(1, int(round((end - start) / 400.0)))
    step = (end - start) / count
    rng = random.Random("%s %d %d %d" % (side, start, end, fixed))
    first, skin = rng.randrange(len(WALL_ORDER)), 0
    boulder = existing(("SM_CaveBoulder",))
    dx, dy = zones_common.turn(0.0, 1.0, yaw)  # towards the room
    for i in range(count):
        t = start + step * (i + 0.5)
        x, y = (t, fixed) if side.endswith("_y") else (fixed, t)
        meshes = existing(("SM_CaveWall" + WALL_ORDER[(first + i) % len(WALL_ORDER)],)) or [CAVE + "SM_CaveWall" + "AB"[i % 2]]
        skin = (skin + rng.randint(1, 2)) % 3
        back = rng.uniform(0.0, 25.0)
        shell(batch, meshes[0], x - dx * back, y - dy * back, -rng.uniform(0.0, 80.0), yaw,
              (step / 400.0, rng.uniform(0.9, 1.1), rng.uniform(1.0, 1.1)), skin=WALL_SKINS[skin])

        def foot(path, across, out, z, turned, size, **options):
            batch.add(path, x + dy * across + dx * out, y - dx * across + dy * out, z, turned, size, shadow=False,
                      cull=(6000.0, 7000.0), **options)

        if boulder and i % 3 != 2:
            foot(boulder[0], rng.uniform(-160.0, 160.0), rng.uniform(25.0, 40.0), -4.0, yaw + rng.uniform(-12, 12),
                 rng.uniform(0.7, 0.95), skin=WALL_SKINS[(skin + 1) % 3])
        elif rng.random() < 0.6:
            foot(CAVE + "SM_CaveCrystalS", rng.uniform(-150.0, 150.0), rng.uniform(40.0, 70.0), -4.0, rng.uniform(0, 360),
                 rng.uniform(0.8, 1.2))


# Flagstone groups of the artist and their radius in cm, in the mix 2 A : 2 B : 1 C.
SLABS = {"SM_CaveFloorSlabA": 100.0, "SM_CaveFloorSlabB": 72.0, "SM_CaveFloorSlabC": 58.0}
SLAB_MIX = "ABACB"


def paving(batch, ax, ay, bx, by, width, z=0.0, holes=()):
    """Flagstones along the segment (ax, ay)-(bx, by), for bridges and ways: groups of slabs that stand 3.5 cm out, never
    overlapping (no coplanar faces), without collision. holes = rectangles (x0, x1, y0, y1) left unpaved."""
    length = math.hypot(bx - ax, by - ay)
    if not existing(SLABS) or length < 1.0:
        return
    ux, uy = (bx - ax) / length, (by - ay) / length
    yaw = math.degrees(math.atan2(uy, ux))
    rng = random.Random("%d %d %d %d" % (ax, ay, bx, by))
    lanes = max(1, int(width // 210.0))
    for lane in range(lanes):
        along, previous, n = rng.uniform(0.0, 60.0), 0.0, lane * 2
        while True:
            name = "SM_CaveFloorSlab" + SLAB_MIX[n % len(SLAB_MIX)]
            size = rng.uniform(0.92, 1.05)
            radius = SLABS[name] * size
            along += 0.96 * (previous + radius) if previous else radius
            if along + radius * 0.5 > length:
                break
            spare = max(0.0, width / lanes / 2.0 - radius)
            across = (lane + 0.5) * width / lanes - width / 2.0 + rng.uniform(-spare, spare)
            x, y = ax + ux * along - uy * across, ay + uy * along + ux * across
            previous, n = radius, n + 1
            if any(h[0] - radius * 0.6 < x < h[1] + radius * 0.6 and h[2] - radius * 0.6 < y < h[3] + radius * 0.6
                   for h in holes):
                continue
            # The longest side along the way, turned in half turns so that the groups do not run into each other.
            batch.add(CAVE + name, x, y, z, yaw + 180.0 * rng.randrange(2) + rng.uniform(-8, 8), size, shadow=False,
                      skin={"Stone": ENV + "MI_Cave_Slab"})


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


def shards(lv, x, y, parent=None, ident="", yaw=0.0, z=0.0, wide=1.0):
    """The eight pieces where the barrier stands, hidden: the game swaps the whole for them, moves them apart and raises
    Dissolve on their material. Without parent they are tagged "Shard"; with the root of a gate, [Part, ident, "Shard"]."""
    for i, (dx, dy, dz) in enumerate(SHARDS):
        ox, oy = zones_common.turn(dx * wide, dy, yaw)
        path, at = CAVE + "SM_CrystalBarrierP%d" % (i + 1), (x + ox, y + oy, z + dz)
        if parent is None:
            a = lv.mesh(path, at, (wide, 1, 1), ENV + "MI_Cave_CrystalShatter", rot(yaw=yaw), kind="Shard", collide=False,
                        shadow=False, movable=True)
            a.set_actor_hidden_in_game(True)
        else:
            modular.piece(lv, parent, ident, "Shard", path, at, yaw, (wide, 1.0, 1.0),
                          {"Crystal": ENV + "MI_Cave_CrystalShatter"}, hidden=True)


def barrier(lv, x, y, yaw=0.0, parent=None, ident="", z=0.0, width=630.0):
    """The crystal barrier and its hidden pieces. parent = the blocking root of the gate (zones_pieces.gate): the whole is
    [Part, ident, "Whole"] and the pieces [Part, ident, "Shard"]. yaw = 0 spans X, 90 spans Y; width in cm."""
    wide = width / 630.0
    path = CAVE + "SM_CrystalBarrier"
    if parent is None:
        lv.mesh(path, (x, y, z), (wide, 1, 1), rotation=rot(yaw=yaw), collide=False, shadow=False)
    else:
        modular.piece(lv, parent, ident, "Whole", path, (x, y, z), yaw, (wide, 1.0, 1.0))
    shards(lv, x, y, parent, ident, yaw, z, wide)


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


def prism(lv, batch, symbol, x, y, lit, ident=None, z=0.0):
    """A prism with its four symbols. Without ident it is scenery in the state given by lit. With ident it is a switch of
    a puzzle: blocking root [ident, "PulseTarget"] with a dull crystal; the bright crystal, the white symbols and the
    light are "Lit" parts, the pale symbols "Unlit" parts (lit is ignored: saved off). Returns the root or None."""
    symbol = swamp.SYMBOLS.get(symbol, symbol)
    skin = {"Stone": PUZZLE_STONE, "Crystal": ENV + "MI_Cave_CrystalOff"}
    bright = {"Light": ENV + "MI_Cave_PrismLight", "Shade": ENV + "MI_Cave_PrismShade"}
    gem, scale = (x, y, z + 236.0), (1.45, 1.45, 1.55)
    if ident is None:
        batch.add(CAVE + "SM_PuzzlePrism", x, y, z, collide=True, skin=skin)
        for dx, dy, yaw in swamp.MARK_FACES:
            batch.add(swamp.SWAMP + "SM_Mark" + symbol, x + dx, y + dy, z + swamp.MARK_Z, yaw, swamp.MARK_SCALE,
                      skin={"Glow": ENV + ("MI_Cave_GlowOn" if lit else "MI_Cave_GlowOff")}, shadow=False)
        if lit:
            batch.add(modular.GEM, gem[0], gem[1], gem[2], 0.0, scale, skin=bright, shadow=False)
            lv.light((x, y, z + 300.0), (214, 226, 255), 130.0, 650.0)
        return None
    root = modular.solid(lv, CAVE + "SM_PuzzlePrism", x, y, z, ident=ident, kind="PulseTarget", skin=skin)
    for state, glow in (("Unlit", "MI_Cave_GlowOff"), ("Lit", "MI_Cave_GlowOn")):
        for dx, dy, yaw in swamp.MARK_FACES:
            modular.piece(lv, root, ident, state, swamp.SWAMP + "SM_Mark" + symbol, (x + dx, y + dy, z + swamp.MARK_Z),
                          yaw, swamp.MARK_SCALE, {"Glow": ENV + glow})
    modular.piece(lv, root, ident, "Lit", modular.GEM, gem, 0.0, scale, bright)
    modular.lamp(lv, root, ident, "Lit", (x, y, z + 300.0), (214, 226, 255), 130.0, 650.0)
    return root


def shrine(lv, batch, x, y, yaw=-100.0, ident=None, z=0.0):
    """The shrine of zones_swamp in the materials of the cave. Returns the root."""
    return swamp.shrine(lv, batch, x, y, yaw, ident, "Cueva", z)


def cluster(lv, batch, size, x, y, yaw=0.0, scale=1.0, light=None, magenta=False):
    """A crystal cluster. Its glow is constant in the material; light = (colour, candelas, radius) adds one of the few real
    lights of the zone, without shadows."""
    options = {"skin": {"Crystal": ENV + "MI_Cave_CrystalPink"}} if magenta else {}
    batch.add(CAVE + "SM_CaveCrystal" + size, x, y, 0.0, yaw, scale, collide=size != "S", shadow=size != "S", **options)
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
    ground = CORNER_GROUND + "Cueva"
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
    barrier(lv, -700.0, -830.0)
    batch.add(CAVE + "SM_ShadowGate", 900.0, -830.0, shadow=False)
    walls(batch, "min_y", -300.0, 500.0, -800.0)
    walls(batch, "min_y", 1300.0, 2100.0, -800.0)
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
    prism(lv, batch, "Star", (PIT[0] + PIT[1]) / 2.0, (PIT[2] + PIT[3]) / 2.0, False, ident="Corner.Star")
    modular.light_up(prism(lv, batch, "Moon", 700.0, 1100.0, True, ident="Corner.Moon"))
    shrine(lv, batch, -900.0, 1200.0, -90.0, ident="Corner.Shrine")
    for name, x, y, yaw in (("StalactitesA", -350, -300, 20), ("StalactitesB", -900, -100, 70), ("StalactitesA", 300, -500, 200),
                            ("StalactitesB", 700, -100, 10), ("StalactitesA", 900, 500, 90), ("StalactitesB", 100, 200, 130)):
        shell(batch, CAVE + "SM_" + name, float(x), float(y), CEILING_Z, -float(yaw))
    for x, y, yaw in ((620, -330, 30), (-1120, 860, 200)):
        batch.add(CAVE + "SM_CaveColumn", float(x), float(y), 0.0, -float(yaw), collide=True)
    for x, y, s in ((-1230.0, 150.0, 0.55), (-1240.0, 1050.0, 0.45), (2040.0, 280.0, 0.6), (1850.0, -740.0, 0.4),
                    (250.0, 1540.0, 0.5), (-520.0, -750.0, 0.3)):  # half columns that cut the run of the walls
        batch.add(CAVE + "SM_CaveColumn", x, y, 0.0, rng.uniform(0, 360), (s, s, 1.0), shadow=False, skin=WALL_SKINS[1])
    paving(batch, -200.0, -760.0, -200.0, 1500.0, 440.0, holes=(PIT, CRACK))  # the bridge between the pit and the crack
    paving(batch, -1250.0, 760.0, 30.0, 760.0, 320.0, holes=(PIT, CRACK))
    paving(batch, 370.0, 120.0, 2050.0, 120.0, 320.0, holes=(PIT, CRACK))
    for name, x, y, yaw, s in (("StalagmitesA", -1130, -420, 40, 1.0), ("StalagmitesB", -160, -560, 0, 1.0),
                               ("StalagmitesA", 1340, -250, 200, 1.0), ("StalagmitesB", 560, 380, 120, 1.1),
                               ("StalagmitesA", -700, 1350, 80, 1.0), ("StalagmitesB", 1800, 1200, 10, 1.0)):
        batch.add(CAVE + "SM_" + name, float(x), float(y), 0.0, -float(yaw), s, collide=name.endswith("A"))
    blue, pink = (110, 150, 255), (255, 100, 220)
    cluster(lv, batch, "L", -1130, -610, -20, light=(blue, 220.0, 800.0))
    cluster(lv, batch, "M", -240, -640, -200, light=(pink, 100.0, 600.0), magenta=True)
    cluster(lv, batch, "S", -300, -520, -40)
    cluster(lv, batch, "M", 500, -560, -90, light=(blue, 120.0, 650.0))
    cluster(lv, batch, "S", 540, 300, -10, 1.2)
    cluster(lv, batch, "L", 1330, -470, -140, 0.9, light=(blue, 200.0, 800.0))
    cluster(lv, batch, "S", -1150, 560)
    cluster(lv, batch, "M", -1100, 1300, 30, light=(pink, 120.0, 650.0), magenta=True)
    for _ in range(14):
        x, y = rng.uniform(450.0, 1350.0), rng.uniform(600.0, 1500.0)
        cluster(lv, batch, "S", x, y, rng.uniform(0, 360), rng.uniform(0.7, 1.1), magenta=rng.random() < 0.3)
    lv.light((-700.0, -650.0, 190.0), (130, 170, 255), 90.0, 650.0)
    batch.flush()
    modular.light_and_post("Cueva")
    modular.player_start(lv, START[0], START[1], START[2])
    for tag, (loc, target, fov) in CAMERAS.items():
        lv.camera(tag, loc, target, fov)
