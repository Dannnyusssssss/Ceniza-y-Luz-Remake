"""The corner of Oren in the village (X > 300, Y > 400, with its outer ring) dressed with the nature models of
import_nature.py, the grass of the whole village and the far hills. Used by build_zones.py. Fixed seeds, instanced meshes.
"""
import math
import random

import unreal

import zones_village as village
from zones_common import ENV, rot
from zones_scatter import segment_distance

NATURE = "/Game/Props/Nature/"
GOLD = ENV + "MI_Tree_LeavesGold"

# (x, y, scale, yaw, gold). Inner trees: far enough from paths, the stall and the house that no crown reaches the camera.
INNER = ((1900, 820, 1.0, 20, False), (2080, 2330, 0.92, 140, True), (390, 2520, 0.8, 250, False))
# Outer ring, east (beyond the wall) and south: two loose rows with gaps that let the hills through.
RING = ((2960, 620, 0.95, 80, False), (3450, 1180, 1.12, 210, False), (2930, 1780, 0.85, 300, True),
        (3500, 2450, 1.05, 30, False), (2980, 3060, 1.0, 165, False), (560, 3150, 0.95, 95, False),
        (1180, 3650, 1.1, 330, True), (1760, 3120, 0.82, 200, False), (2350, 3600, 1.0, 10, False))


def transform(x, y, z, yaw, scale):
    return unreal.Transform(location=unreal.Vector(x, y, z), rotation=rot(yaw=yaw), scale=unreal.Vector(scale, scale, scale))


def trees(lv):
    for gold in (False, True):
        chosen = [transform(x, y, lv.ground(x, y) - 2.0, yaw, s) for x, y, s, yaw, g in INNER if g == gold]
        lv.instances(NATURE + "SM_TreeA", chosen, "Tree", material=GOLD if gold else None, slot="Leaves", collide=True,
                     wpo_off=4000)
    for x, y, s, yaw, gold in RING:  # joined to the other trees without collision (zones_village.flush)
        village.add_tree(lv, x, y, yaw, s, gold)


def blocked(zone, x, y):
    if any(segment_distance(x, y, p)[0] < p["width"] / 2.0 + 75 for p in zone["paths"]):
        return True
    for s in zone["structures"]:
        if abs(x - s["X"]) < s["sizeX"] / 2.0 + 30 and abs(y - s["Y"]) < s["sizeY"] / 2.0 + 30:
            return True
    if any(abs(x - b["X"]) < b["halfX"] + 25 and abs(y - b["Y"]) < b["halfY"] + 25 for b in zone["blocks"]):
        return True
    # Room around people, signs and everything the player uses, so that they are never covered.
    return village.near(zone, x, y, 110)


def grass(lv):
    zone = lv.zone
    rng = random.Random(zone["scatter"]["seed"] + 2)
    clumps = {"SM_GrassA": [], "SM_GrassB": []}

    def add(x, y, scale, tall):
        if not (x > 320 and y > 420) or blocked(zone, x, y):
            return
        place(x, y, scale, tall)

    def place(x, y, scale, tall):
        name = "SM_GrassA" if rng.random() < (0.8 if tall else 0.4) else "SM_GrassB"
        clumps[name].append(transform(x, y, lv.ground(x, y) - 3.0, rng.uniform(0, 360), scale))

    def patch(cx, cy, radius, count, low, high, tall=False):
        for _ in range(count):
            a, r = rng.uniform(0, 2.0 * math.pi), radius * math.sqrt(rng.random())
            edge = 1.0 - 0.35 * r / radius  # shorter at the rim of the patch
            add(cx + r * math.cos(a), cy + r * math.sin(a), rng.uniform(low, high) * edge, tall)

    # Patches with clearings over the whole corner.
    y = 520.0
    while y < 3900.0:
        x = 420.0
        while x < 3700.0:
            if rng.random() < 0.72:
                inside = x < zone["halfX"] and y < zone["halfY"]
                radius = rng.uniform(110, 230)
                patch(x + rng.uniform(-120, 120), y + rng.uniform(-120, 120), radius,
                      int(radius * radius / (1500.0 if inside else 3800.0)), 0.7, 1.15)
            x += 370.0
        y += 370.0
    # Taller along the wall, the foot of the house and the trunks.
    y = 460.0
    while y < 2780.0:
        patch(2405, y + rng.uniform(-30, 30), 70, rng.randint(4, 8), 1.1, 1.6, True)
        y += rng.uniform(90, 170)
    house = next(s for s in zone["structures"] if s["id"] == "Lumbre.S04")
    hx, hy = house["sizeX"] / 2.0 + 75, house["sizeY"] / 2.0 + 75
    for i in range(26):
        t = i / 26.0 * 4.0
        side, f = int(t), t - int(t)
        px, py = [(-hx + 2 * hx * f, -hy), (hx, -hy + 2 * hy * f), (hx - 2 * hx * f, hy), (-hx, hy - 2 * hy * f)][side]
        if not (side == 0 and abs(px) < 130):  # not in front of the door
            patch(house["X"] + px, house["Y"] + py, 65, rng.randint(3, 7), 1.0, 1.45, True)
    for x, y, s, _, _ in INNER:
        patch(x, y, 130, 22, 0.9, 1.45, True)

    village_grass(zone, place)
    corner_flowers(lv)

    for name, transforms in clumps.items():
        lv.instances(NATURE + name, transforms, "Grass", shadow=False, cull=(2200, 3200), wpo_off=3400)


def village_grass(zone, place):
    """The rest of the village, thinner than the corner: groups with bare ground between them, and taller tufts at the
    foot of walls and houses. Its own seed, so that the corner does not change."""
    rng = random.Random(zone["scatter"]["seed"] + 4)

    def patch(cx, cy, radius, count, low, high, tall=False):
        for _ in range(count):
            a, r = rng.uniform(0, 2.0 * math.pi), radius * math.sqrt(rng.random())
            x, y = cx + r * math.cos(a), cy + r * math.sin(a)
            if not (x > 320 and y > 420) and abs(x) < zone["halfX"] + 500 and abs(y) < zone["halfY"] + 500 \
                    and not blocked(zone, x, y):
                place(x, y, rng.uniform(low, high) * (1.0 - 0.35 * r / radius), tall)

    y = -zone["halfY"] + 100.0
    while y < zone["halfY"]:
        x = -zone["halfX"] + 100.0
        while x < zone["halfX"]:
            if rng.random() < 0.55:
                radius = rng.uniform(80, 200)
                patch(x + rng.uniform(-150, 150), y + rng.uniform(-150, 150), radius, int(radius * radius / 1500.0), 0.65, 1.1)
            x += 390.0
        y += 390.0
    for b in zone["blocks"]:
        if b["kind"] != "wall":
            continue
        y = b["Y"] - b["halfY"] + 100.0
        while y < b["Y"] + b["halfY"]:
            patch(b["X"] - b["halfX"] - 60, y + rng.uniform(-30, 30), 65, rng.randint(3, 7), 1.0, 1.45, True)
            y += rng.uniform(110, 230)
    for s in zone["structures"]:
        if s["kind"] != "house":
            continue
        hx, hy = s["sizeX"] / 2.0 + 70, s["sizeY"] / 2.0 + 70
        for i in range(18):
            t = (i + rng.random()) / 18.0 * 4.0
            side, f = int(t), t - int(t)
            px, py = [(-hx + 2 * hx * f, -hy), (hx, -hy + 2 * hy * f), (hx - 2 * hx * f, hy), (-hx, hy - 2 * hy * f)][side]
            patch(s["X"] + px, s["Y"] + py, 55, rng.randint(2, 5), 0.95, 1.4, True)


def corner_flowers(lv):
    """A few groups by the stall, the house and the trunks of the corner."""
    rng = random.Random(lv.zone["scatter"]["seed"] + 6)
    for x, y in ((560, 620), (700, 800), (520, 1750), (650, 1880), (1180, 1180), (1330, 1650), (1650, 1500),
                 (1850, 920), (2250, 700), (2280, 1350), (2150, 2180), (430, 2320)):
        if not blocked(lv.zone, x, y):
            village.flower_cluster(lv, rng, x, y, rng.randint(2, 4))


def hills(lv):
    """Three copies of the arc around the zone (slightly different sizes: the overlapping ends never share a surface), and a
    ground skirt that runs under them so that no point of play sees the end of the world."""
    far = lv.terrain.far_top  # under the lowest dip of the ground mesh, which dives into it at its rim
    lv.shape("Cube", (0, 0, far - 50), (26000, 26000, 100), "Grass", kind="GroundFar", collide=False, shadow=False)
    for i, scale in enumerate((0.75, 0.766, 0.734)):  # nearer than modelled: they close the empty plain
        a = lv.mesh(NATURE + "SM_HillsA", (0, 0, far + 2.0), (scale, scale, scale * 1.15), rotation=rot(yaw=20.0 + 120.0 * i), kind="Hills",
                    collide=False, shadow=False)
        a.static_mesh_component.set_editor_property("affect_distance_field_lighting", False)


def corner(lv):
    trees(lv)
    grass(lv)
    hills(lv)
