"""Decoration of the zone maps with the fixed seed of Data/Zones.json (used by build_zones.py): trees, rocks, flowers,
mushrooms and fireflies, away from paths, structures and everything the player uses.
"""
import math
import random

import unreal

import zones_village as village
from zones_common import ELL, load, rot
from zones_terrain import ADDED_LATER


def segment_distance(x, y, p):
    ax, ay, bx, by = p["AX"], p["AY"], p["BX"], p["BY"]
    dx, dy = bx - ax, by - ay
    t = max(0.0, min(1.0, ((x - ax) * dx + (y - ay) * dy) / float(dx * dx + dy * dy)))
    return math.hypot(x - ax - t * dx, y - ay - t * dy), (ax + t * dx, ay + t * dy)


# Where these groups stood when the Bosque was sown: they moved away from the arrival points afterwards, and the seeded
# decoration keeps its places (the look of the zone does not change).
SOWN_AT = {"Bosque.E03": (200, -900), "Bosque.E04": (2300, -1000), "Bosque.E05": (2700, 1400)}


class Spots:
    """Where decoration may not go."""

    def __init__(self, zone, puzzles):
        self.zone = zone
        self.circles = []
        self.rects = [(b["X"], b["Y"], b["halfX"], b["halfY"]) for b in zone["blocks"]]
        self.rects += [(s["X"], s["Y"], s["sizeX"] / 2, s["sizeY"] / 2) for s in zone["structures"]]
        for key in ("entries", "chests", "beacons", "npcs", "signs", "crystals", "gates", "enemies"):
            for i in zone.get(key, []):
                if (zone["id"], i.get("id")) in ADDED_LATER:
                    continue
                x, y = SOWN_AT.get(i.get("id"), (i["X"], i["Y"]))
                self.circles.append((x, y, 220.0))
        for extra in (zone.get("dummy"), zone.get("altar")):
            if extra:
                self.circles.append((extra["X"], extra["Y"], 300.0))
        for p in puzzles.values():
            if p["zone"] != zone["id"]:
                continue
            if p["kind"] == "blocks":
                half = p["cellSize"] * p["cols"] / 2.0
                self.rects.append((p["origin"]["X"] + half - 100, p["origin"]["Y"] + half - 100, half + 60, half + 60))
                self.circles.append((p["reset"]["X"], p["reset"]["Y"], 200.0))
            else:
                self.circles += [(s["X"], s["Y"], 300.0) for s in p["switches"]]

    def free(self, x, y, margin, clearings):
        z = self.zone
        if any(segment_distance(x, y, p)[0] < p["width"] / 2 + margin for p in z["paths"]):
            return False
        if any(abs(x - rx) < hx + margin and abs(y - ry) < hy + margin for rx, ry, hx, hy in self.rects):
            return False
        if any(math.hypot(x - cx, y - cy) < r + margin for cx, cy, r in self.circles):
            return False
        return not (clearings and any(math.hypot(x - c["X"], y - c["Y"]) < c["radius"] for c in z["scatter"]["clear"]))


def in_corner(lv, x, y):
    """Corner of Oren in the village, dressed by zones_corner.py with the new models instead of primitives."""
    return lv.zone["id"] == "Lumbre" and x > 300 and y > 400


def by_well(zone, x, y):
    return any(s["kind"] == "well" and math.hypot(x - s["X"], y - s["Y"]) < 400 for s in zone["structures"])


def tree(lv, rng, x, y, leaves, near):
    skip = in_corner(lv, x, y)  # the random numbers are drawn anyway: the rest of the map does not change
    height = rng.uniform(300, 430)
    trunk = rng.uniform(42, 66)
    rng.uniform(250, 370)  # numbers of the former crown, so that the scatter keeps the same places
    mat = rng.choice(leaves)
    for _ in range((3 if near else 1) * 3):
        rng.random()
    if skip:
        return
    autumn = mat == "LeavesAutumn"
    look = random.Random("%d %d" % (int(x), int(y)))  # its own numbers: the scatter keeps the same sequence
    if village.active(lv):
        if near:
            # Seen as SM_TreeA; the trunk keeps its unseen collision. The crown is narrow and high for the camera.
            z = lv.ground(x, y) - 4.0
            lv.shape("Cylinder", (x, y, z + height / 2), (trunk, trunk, height), None, kind="Tree", visible=False)
            scale = min(0.85, max(0.68, trunk / 2.0 / village.TRUNK_RADIUS))
            yaw, stretch = look.uniform(0, 360), 1.18
            if by_well(lv.zone, x, y):  # first view of the village: the crown goes high, the stall and the house show
                yaw, scale, stretch = 260.0, 0.62, 1.9
            village.add_tree(lv, x, y, yaw, scale, autumn, stretch)
            return
    elif near:
        # Three species; the trunk capsule of the mesh is the collision. Its thickness follows the former trunk.
        species = look.choice(("SM_TreeA", "SM_TreeA", "SM_TreeB", "SM_TreeB", "SM_TreeC"))
        low, high, radius, stretch = {"SM_TreeA": (0.72, 0.88, 38.8, 1.2), "SM_TreeB": (0.75, 0.95, 32.0, 1.0),
                                      "SM_TreeC": (0.6, 0.7, 50.0, 1.25)}[species]
        scale = min(high, max(low, trunk / 2.0 / radius))
        village.add_tree(lv, x, y, look.uniform(0, 360), scale, autumn, stretch, species, True)
        return
    # The outer ring has no collision: more variety of size and place, so that it does not read as a row.
    species = "SM_TreeA" if village.active(lv) else look.choice(("SM_TreeA", "SM_TreeB", "SM_TreeC"))
    village.add_tree(lv, x + look.uniform(-110, 110), y + look.uniform(-110, 110), look.uniform(0, 360),
                     look.uniform(0.7, 1.2), autumn, look.uniform(0.85, 1.2), species)


def scatter(lv, puzzles):
    z = lv.zone
    s = z["scatter"]
    rng = random.Random(s["seed"])
    spots = Spots(z, puzzles)
    hx, hy = z["halfX"], z["halfY"]
    leaves = ["Leaves", "Leaves", "LeavesAutumn"] if z["id"] == "Lumbre" else ["Leaves", "LeavesDark", "LeavesDark",
                                                                              "LeavesAutumn"]

    def place(count, margin, clearings, action, gap=0.0):
        done = []
        for _ in range(count * 60):
            if len(done) >= count:
                break
            x, y = rng.uniform(-hx + 150, hx - 150), rng.uniform(-hy + 150, hy - 150)
            if spots.free(x, y, margin, clearings) and all(math.hypot(x - a, y - b) >= gap for a, b in done):
                done.append((x, y))
                action(x, y)
        unreal.log("ZONES %s scatter %d of %d" % (z["id"], len(done), count))

    place(s["innerTrees"], 140, True, lambda x, y: tree(lv, rng, x, y, leaves, True), gap=330)
    # Outer ring: two staggered rows all around.
    n = s["outerTrees"]
    perimeter = 4.0 * (hx + hy)
    for i in range(n):
        d = perimeter * i / n
        out = 280 + (i % 2) * 380 + rng.uniform(-90, 90)
        if d < 2 * hx:
            x, y = -hx + d, -hy - out
        elif d < 2 * hx + 2 * hy:
            x, y = hx + out, -hy + (d - 2 * hx)
        elif d < 4 * hx + 2 * hy:
            x, y = hx - (d - 2 * hx - 2 * hy), hy + out
        else:
            x, y = -hx - out, hy - (d - 4 * hx - 2 * hy)
        tree(lv, rng, x + rng.uniform(-60, 60), y + rng.uniform(-60, 60), leaves, False)

    def rock(x, y):
        d = rng.uniform(60, 170)
        for _ in range(3):  # numbers of the former shape and material
            rng.random()
        yaw = rng.uniform(0, 360)
        if in_corner(lv, x, y):
            return
        # The model and its size follow the former width; only the big ones collide.
        if d <= 90:
            name, scale = "SM_RockA", min(1.15, max(0.9, d / 65.0))
        elif d <= 130:
            name, scale = "SM_RockB", min(1.15, max(0.85, d / 110.0))
        else:
            name, scale = "SM_RockC", min(1.0, max(0.85, d / 165.0))
        village.add(lv, name, x, y, lv.ground(x, y), yaw, scale)

    place(s["rocks"], 100, True, rock, gap=200)

    def flower(x, y):
        look = random.Random("%d %d" % (int(x), int(y)))
        for _ in range(5 * 3):  # the numbers of the former flowers, so that the rest of the scatter does not move
            rng.random()
        rng.choice(range(4))
        if in_corner(lv, x, y):
            return
        names = ("SM_FlowersA", "SM_FlowersB") if village.active(lv) else ("SM_FlowersC",)
        village.flower_cluster(lv, look, x, y, look.randint(2, 3), names)

    place(s["flowers"], 40, False, flower)

    def mushroom(x, y):
        for _ in range(1 + 3 * 3):  # numbers of the former mushrooms
            rng.random()
        look = random.Random("%d %d" % (int(x), int(y)))
        village.add(lv, "SM_MushroomsA", x, y, lv.ground(x, y), look.uniform(0, 360), look.uniform(0.85, 1.25))

    place(s["mushrooms"], 60, False, mushroom)
    if s["fireflies"]:
        fireflies = load("/Game/VFX/NS_Fireflies")
        # Boxes of 12 x 12 x 2 m along the walk; each keeps about 60 alive.
        for x, y in ((-2900, 100), (-1400, -900), (-300, 500), (600, -700), (1700, 500), (2700, 1400)):
            a = ELL.spawn_actor_from_class(unreal.NiagaraActor, unreal.Vector(x, y, lv.ground(x, y) + 130), rot())
            a.get_component_by_class(unreal.NiagaraComponent).set_asset(fireflies)
            lv.register(a, "", "Fireflies")
