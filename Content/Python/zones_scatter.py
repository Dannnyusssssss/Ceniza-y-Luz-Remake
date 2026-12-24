"""Decoration of the zone maps with the fixed seed of Data/Zones.json (used by build_zones.py): trees, rocks, flowers,
mushrooms and fireflies, away from paths, structures and everything the player uses.
"""
import math
import random

import unreal

import zones_village as village
from zones_common import ELL, MAT, load, rot


def segment_distance(x, y, p):
    ax, ay, bx, by = p["AX"], p["AY"], p["BX"], p["BY"]
    dx, dy = bx - ax, by - ay
    t = max(0.0, min(1.0, ((x - ax) * dx + (y - ay) * dy) / float(dx * dx + dy * dy)))
    return math.hypot(x - ax - t * dx, y - ay - t * dy), (ax + t * dx, ay + t * dy)


class Spots:
    """Where decoration may not go."""

    def __init__(self, zone, puzzles):
        self.zone = zone
        self.circles = []
        self.rects = [(b["X"], b["Y"], b["halfX"], b["halfY"]) for b in zone["blocks"]]
        self.rects += [(s["X"], s["Y"], s["sizeX"] / 2, s["sizeY"] / 2) for s in zone["structures"]]
        for key in ("entries", "chests", "beacons", "npcs", "signs", "crystals", "gates", "enemies"):
            self.circles += [(i["X"], i["Y"], 220.0) for i in zone.get(key, [])]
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


def cheap(actor, far=0.0):
    """Decoration stays out of the distance field used by Lumen; small pieces also stop being drawn far away."""
    c = actor.static_mesh_component
    c.set_editor_property("affect_distance_field_lighting", False)
    if far:
        c.set_editor_property("ld_max_draw_distance", far)
    return c


def in_corner(lv, x, y):
    """Corner of Oren in the village, dressed by zones_corner.py with the new models instead of primitives."""
    return lv.zone["id"] == "Lumbre" and x > 300 and y > 400


def by_well(zone, x, y):
    return any(s["kind"] == "well" and math.hypot(x - s["X"], y - s["Y"]) < 400 for s in zone["structures"])


def tree(lv, rng, x, y, leaves, near):
    skip = in_corner(lv, x, y)  # the random numbers are drawn anyway: the rest of the map does not change
    z = lv.ground(x, y)
    height = rng.uniform(300, 430)
    trunk = rng.uniform(42, 66)
    modelled = village.active(lv)  # seen as SM_TreeA; near trees keep their trunk as unseen collision
    if not skip and modelled:
        if near:
            lv.shape("Cylinder", (x, y, z + height / 2), (trunk, trunk, height), None, kind="Tree", visible=False)
    elif not skip:
        lv.shape("Cylinder", (x, y, z + height / 2), (trunk, trunk, height), "Bark", kind="Tree", collide=near)
    crown = rng.uniform(250, 370)
    mat = rng.choice(leaves)
    blobs = [(0.0, 0.0, 40.0, crown)]
    for i in range(3 if near else 1):
        a = math.radians(120 * i + rng.uniform(0, 90))
        blobs.append((math.cos(a) * crown * 0.33, math.sin(a) * crown * 0.33, rng.uniform(-10, 130), crown * rng.uniform(0.52, 0.72)))
    if modelled and not skip:
        look = random.Random("%d %d" % (int(x), int(y)))  # its own numbers: the scatter keeps the same sequence
        if near:
            # The visible trunk is about as thick as its collision; the crown is kept narrow and high for the camera.
            scale = min(0.85, max(0.68, trunk / 2.0 / village.TRUNK_RADIUS))
            yaw, stretch = look.uniform(0, 360), 1.18
            if by_well(lv.zone, x, y):  # first view of the village: the crown goes high, the stall and the house show
                yaw, scale, stretch = 260.0, 0.62, 1.9
            village.add_tree(lv, x, y, yaw, scale, mat == "LeavesAutumn", stretch)
        else:
            # The outer ring has no collision: more variety of size and place, so that it does not read as a row.
            village.add_tree(lv, x + look.uniform(-110, 110), y + look.uniform(-110, 110), look.uniform(0, 360),
                             look.uniform(0.7, 1.2), mat == "LeavesAutumn", look.uniform(0.85, 1.2))
    for dx, dy, dz, d in [] if skip or modelled else blobs:
        a = lv.shape("Sphere", (x + dx, y + dy, z + height + dz), (d, d, d * 0.8), mat, kind="Canopy", collide=False)
        c = cheap(a)
        c.set_editor_property("world_position_offset_disable_distance", 2500)
        # The sway of the leaves is a few centimetres: keep their virtual shadow cached.
        c.set_editor_property("shadow_cache_invalidation_behavior", unreal.ShadowCacheInvalidationBehavior.RIGID)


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
        size = (d, d * rng.uniform(0.6, 0.9), d * rng.uniform(0.45, 0.7))
        mat = "StoneMoss" if rng.random() < 0.5 else "Stone"
        turned = rot(yaw=rng.uniform(0, 360))
        if not in_corner(lv, x, y):
            lv.shape("Sphere", (x, y, lv.ground(x, y) + d * 0.18), size, mat, rotation=turned, kind="Rock", collide=d > 90)

    place(s["rocks"], 100, True, rock, gap=200)

    def flower(x, y):
        if village.active(lv):
            look = random.Random("%d %d" % (int(x), int(y)))
            for _ in range(5 * 3):  # the numbers of the old flowers, so that the rest of the scatter does not move
                rng.random()
            rng.choice(range(4))
            if not in_corner(lv, x, y):
                village.flower_cluster(lv, look, x, y, look.randint(2, 3))
            return
        colour = rng.choice(["LeavesAutumn", "Roof", "Plaster", "Plaster"])
        for _ in range(5):
            px, py = x + rng.uniform(-55, 55), y + rng.uniform(-55, 55)
            gz = lv.ground(px, py)
            h = rng.uniform(10, 20)
            if in_corner(lv, x, y):
                continue
            cheap(lv.shape("Cylinder", (px, py, gz + h / 2), (3, 3, h), "Leaves", kind="Flower", collide=False, shadow=False), 4000)
            cheap(lv.shape("Sphere", (px, py, gz + h), (24, 24, 10), colour, kind="Flower", collide=False, shadow=False), 4000)

    place(s["flowers"], 40, False, flower)

    def mushroom(x, y):
        glow = rng.random() < 0.3
        for i in range(3):
            px, py = x + rng.uniform(-40, 40), y + rng.uniform(-40, 40)
            gz = lv.ground(px, py)
            h = rng.uniform(18, 46) if i else rng.uniform(45, 70)
            cheap(lv.shape("Cylinder", (px, py, gz + h / 2), (h * 0.24, h * 0.24, h), "Plaster", kind="Mushroom", collide=False,
                           shadow=False), 4000)
            cheap(lv.shape("Sphere", (px, py, gz + h), (h * 0.85, h * 0.85, h * 0.45),
                           MAT + "/MI_Crystal_R1" if glow else "Roof", kind="Mushroom", collide=False, shadow=False), 5000)

    place(s["mushrooms"], 60, False, mushroom)
    if s["fireflies"]:
        fireflies = load("/Game/VFX/NS_Fireflies")
        # Boxes of 12 x 12 x 2 m along the walk; each keeps about 60 alive.
        for x, y in ((-2900, 100), (-1400, -900), (-300, 500), (600, -700), (1700, 500), (2700, 1400)):
            a = ELL.spawn_actor_from_class(unreal.NiagaraActor, unreal.Vector(x, y, lv.ground(x, y) + 130), rot())
            a.get_component_by_class(unreal.NiagaraComponent).set_asset(fireflies)
            lv.register(a, "", "Fireflies")
