"""Dressing of the Prism Cave (no side effects on import): closed walls and roof, cracks, flagstones along the ways,
columns, stalagmites and stalactites, crystal clusters with the few lights of the zone and shafts of light. Fixed seeds.
"""
import random

import zones_cave as cave
import zones_village as village
from zones_common import ENV
from zones_wilds_scatter import Room, fireflies

CAVE = cave.CAVE
# tag: (location, target). The roof is hidden by the capture for Cam_Top.
CAMERAS = {
    "Cam_Entry": ((-3760, -60, 340), (-2000, 40, 120)),
    "Cam_Prisms": ((-2150, -120, 460), (-900, 150, 40)),
    "Cam_Shrine": ((-2620, -1900, 370), (-2850, -2650, 130)),
    "Cam_Crack": ((-520, -340, 360), (700, 120, 100)),
    "Cam_Treasure": ((950, 950, 400), (950, 2500, 90)),
    "Cam_Boss": ((1560, -420, 430), (3000, 120, 140)),
    "Cam_Seal": ((3390, -300, 300), (3900, 60, 160)),
    "Cam_Top": ((-200, 0, 7600), (0, 0, 0)),
}
BLUE, PINK = (110, 150, 255), (255, 100, 220)
ROOF_BODY = 1200.0  # underside of the unseen roof: under the lowest stalactite, far above what the camera climbs
ARCH_HALF = 400.0  # the arch stands for two wall pieces
FIREFLIES = ((-2600, 200), (-1600, -600), (-500, 400), (800, 1500), (2400, 0))
# (size, x, y, yaw, scale, light in candelas or 0, magenta): groups that frame each room and light the way.
CLUSTERS = (("L", -3700, -720, 30, 1.0, 200.0, False), ("M", -3620, 760, 200, 1.0, 110.0, True),
            ("L", -2350, 560, 120, 0.9, 150.0, False), ("M", -1900, -520, 300, 1.0, 110.0, True),
            ("M", -450, -520, 60, 1.1, 140.0, False), ("M", -430, 560, 250, 1.0, 110.0, True),
            ("L", 640, -760, 10, 1.0, 190.0, False), ("M", 620, 720, 170, 1.0, 110.0, True),
            ("M", -3330, -2860, 45, 1.0, 120.0, False), ("M", -2270, -2860, 135, 1.0, 110.0, True),
            ("L", 1180, 3020, 225, 0.8, 150.0, True), ("M", 620, 2950, 20, 1.0, 100.0, False),
            ("L", 1620, -1440, 40, 1.0, 180.0, False), ("L", 1620, 1440, 310, 1.0, 180.0, True),
            ("L", 3100, -1440, 140, 1.0, 180.0, True), ("L", 3100, 1440, 220, 1.0, 180.0, False),
            ("M", 3700, -900, 80, 1.0, 100.0, False), ("M", 3700, 900, 280, 1.0, 100.0, True))


def walls_and_roof(lv, batch):
    hx, hy = lv.zone["halfX"], lv.zone["halfY"]
    for x, y, yaw in ((-hx, -hy, 0.0), (-hx, hy, -90.0), (hx, hy, 180.0), (hx, -hy, 90.0)):
        cave.shell(batch, CAVE + "SM_CaveWallCorner", x, y, 0.0, yaw)
    cave.walls(batch, "min_y", -hx + 200, hx - 200, -hy)
    cave.walls(batch, "max_y", -hx + 200, hx - 200, hy)
    for side, x, yaw in (("min_x", -hx, -90.0), ("max_x", hx, 90.0)):
        cave.walls(batch, side, -hy + 200, -ARCH_HALF, x)
        cave.walls(batch, side, ARCH_HALF, hy - 200, x)
        cave.shell(batch, CAVE + "SM_CaveArch", x, 0.0, 0.0, yaw)
    cave.blockers(lv, (-hx, hx, -hy, hy))
    cave.ceiling(batch, (-hx, hx, -hy, hy))
    roof = lv.shape("Cube", (0, 0, ROOF_BODY + 100.0), (hx * 2 + 200, hy * 2 + 200, 200), None, kind="Ceiling", visible=False)
    roof.static_mesh_component.set_editor_property("can_ever_affect_navigation", False)
    # Half columns that cut the run of the walls.
    rng = random.Random(lv.zone["scatter"]["seed"] + 1)
    for i in range(-3, 4):
        for x, y in ((i * 1050.0 + rng.uniform(-200, 200), -hy + 40.0), (i * 1050.0 + rng.uniform(-200, 200), hy - 40.0)):
            s = rng.uniform(0.35, 0.65)
            batch.add(CAVE + "SM_CaveColumn", x, y, 0.0, rng.uniform(0, 360), (s, s, 1.0), shadow=False,
                      skin=cave.WALL_SKINS[1])


def ways(lv, batch, holes):
    for p in lv.zone["paths"]:
        cave.paving(batch, p["AX"], p["AY"], p["BX"], p["BY"], p["width"] * 0.9, holes=holes)


def rocks(lv, batch, puzzles):
    z = lv.zone
    s = z["scatter"]
    # The arena stays clear: the Guardian moves in a straight line.
    boss = z["bossRoom"]
    lanes = ((boss["minX"] + 300, 0, boss["maxX"] - 300, 0, 2400),
             (-2800, -1800, -2800, -2600, 420), (950, 1960, 950, 2800, 420))
    room = Room(z, puzzles, extra=((-2800, -2400, 420), (3600, 0, 500), (-3700, 0, 600)), lanes=lanes)
    rng = room.rng
    count = [0]

    def big(x, y):
        count[0] += 1
        if count[0] % 2:
            scale = rng.uniform(0.55, 0.85)
            batch.add(CAVE + "SM_CaveColumn", x, y, 0.0, rng.uniform(0, 360), (scale, scale, 1.0), collide=True)
        else:
            batch.add(CAVE + "SM_StalagmitesA", x, y, lv.ground(x, y) - 4.0, rng.uniform(0, 360), rng.uniform(0.8, 1.25),
                      collide=True)

    room.spread(s["innerTrees"], 170, big, gap=520, clearings=True)
    boulder = cave.existing(("SM_CaveBoulder",)) or [CAVE + "SM_StalagmitesB"]

    def small(x, y):
        path = boulder[0] if rng.random() < 0.55 else CAVE + "SM_StalagmitesB"
        batch.add(path, x, y, lv.ground(x, y) - 6.0, rng.uniform(0, 360), rng.uniform(0.7, 1.15), shadow=False,
                  cull=(7000.0, 8000.0))

    room.spread(s["rocks"], 90, small, gap=240)

    def shard(x, y):
        options = {"skin": {"Crystal": ENV + "MI_Cave_CrystalPink"}} if rng.random() < 0.3 else {}
        batch.add(CAVE + "SM_CaveCrystalS", x, y, lv.ground(x, y) - 3.0, rng.uniform(0, 360), rng.uniform(0.7, 1.2),
                  shadow=False, cull=(6000.0, 7000.0), **options)

    room.spread(90, 60, shard, gap=200, inset=100.0)

    def mushroom(x, y):
        village.add(lv, "SM_MushroomsA", x, y, lv.ground(x, y), rng.uniform(0, 360), rng.uniform(0.8, 1.2))

    room.spread(s["mushrooms"], 50, mushroom)


def behind_the_arena(lv, batch):
    """The two closed strips beside the room of the Guardian and the space behind it: filled, never walked."""
    rng = random.Random(lv.zone["scatter"]["seed"] + 2)
    hx, hy = lv.zone["halfX"], lv.zone["halfY"]
    for side in (-1, 1):
        for i in range(34):
            x, y = rng.uniform(1650.0, hx - 250.0), side * rng.uniform(1950.0, hy - 150.0)
            kind = rng.random()
            if kind < 0.2:
                s = rng.uniform(0.6, 1.0)
                batch.add(CAVE + "SM_CaveColumn", x, y, 0.0, rng.uniform(0, 360), (s, s, 1.0), shadow=False)
            elif kind < 0.8:
                batch.add(CAVE + "SM_Stalagmites" + "AB"[i % 2], x, y, -8.0, rng.uniform(0, 360), rng.uniform(1.0, 1.7),
                          shadow=False)
            else:
                batch.add(CAVE + "SM_CaveCrystalM", x, y, -8.0, rng.uniform(0, 360), rng.uniform(0.7, 1.2), shadow=False)
        for x in (1900.0, 2450.0, 3000.0):  # half columns that frame the room of the Guardian, flush with its walls
            batch.add(CAVE + "SM_CaveColumn", x, side * 1630.0, 0.0, rng.uniform(0, 360), (0.45, 0.45, 1.0), shadow=False,
                      skin=cave.WALL_SKINS[2])


def roof_and_crystals(lv, batch):
    z = lv.zone
    rng = random.Random(z["scatter"]["seed"] + 3)
    hx, hy = z["halfX"], z["halfY"]
    for i in range(10):
        for j in range(8):
            if (i + 2 * j) % 3 == 2:
                continue
            x = -hx + 400.0 + 800.0 * i + rng.uniform(-260, 260)
            y = -hy + 400.0 + 800.0 * j + rng.uniform(-260, 260)
            cave.shell(batch, CAVE + "SM_Stalactites" + "AB"[rng.randrange(2)], x, y, cave.CEILING_Z, rng.uniform(0, 360),
                       rng.uniform(0.8, 1.0))
    for size, x, y, yaw, scale, candelas, magenta in CLUSTERS:
        light = (PINK if magenta else BLUE, candelas, 750.0) if candelas else None
        cave.cluster(lv, batch, size, x, y, yaw, scale, light=light, magenta=magenta)
        for _ in range(3):
            cave.cluster(lv, batch, "S", x + rng.uniform(-190, 190), y + rng.uniform(-160, 160), rng.uniform(0, 360),
                         rng.uniform(0.7, 1.1), magenta=magenta)
    for i, c in enumerate(z["crystals"]):
        magenta = i % 3 == 2
        cave.cluster(lv, batch, "L" if i % 2 == 0 else "M", c["X"], c["Y"], 77.0 * i,
                     light=(PINK if magenta else BLUE, 150.0, 750.0), magenta=magenta)


def dress(lv, batch, puzzles, holes):
    for h in holes:
        cave.crack(lv, batch, h)
    walls_and_roof(lv, batch)
    ways(lv, batch, holes)
    rocks(lv, batch, puzzles)
    behind_the_arena(lv, batch)
    roof_and_crystals(lv, batch)
    fireflies(lv, FIREFLIES)
