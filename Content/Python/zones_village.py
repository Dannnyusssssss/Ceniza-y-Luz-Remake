"""The village of Lumbre dressed with the models of import_village.py and the tree of import_nature.py (used by
build_zones.py). Only visuals: every collision stays where the zone data puts it, so these meshes have none.

Repeated pieces are gathered while the map is built and spawned at the end (flush) as one instanced actor per mesh and
material. Fixed seeds, apart from the ones of the scatter, so that nothing else in the map moves.
"""
import math
import os
import random
import struct
import tempfile
import zlib

import unreal

from zones_common import ENV, rot, turn

VILLAGE = "/Game/Props/Village/"
TREE = "/Game/Props/Nature/SM_TreeA"
GOLD = ENV + "MI_Tree_LeavesGold"
# Axis of the trunk of SM_TreeA at body height and its radius there, at scale 1 (cm, measured on the mesh).
TRUNK_AXIS, TRUNK_RADIUS = (15.0, -16.0), 33.0
WALL_END = 66.0  # half size of SM_WallEnd
WALL_LENGTH = 340.0

# mesh -> (casts shadow, cull start, cull end, distance at which the sway stops)
PIECES = {
    "SM_WallA": (True, 0, 0, 0), "SM_WallB": (True, 0, 0, 0), "SM_WallEnd": (True, 0, 0, 0),
    "SM_Lantern": (True, 0, 0, 0), "SM_CurbA": (False, 0, 0, 0), "SM_CurbB": (False, 0, 0, 0),
    "SM_CurbC": (False, 0, 0, 0), "SM_ShrubA": (True, 0, 0, 3000),
    # Small bright flowers shimmer far away: they sink into the grass (material fade) before they are culled.
    "SM_FlowersA": (False, 2500, 3400, 3600), "SM_FlowersB": (False, 2500, 3400, 3600),
}


def active(lv):
    return lv.zone["id"] == "Lumbre"


def add(lv, name, x, y, z, yaw, scale=1.0):
    """scale: one number or (x, y, z)."""
    if not hasattr(lv, "pieces"):
        lv.pieces = {}
    s = scale if isinstance(scale, tuple) else (scale, scale, scale)
    lv.pieces.setdefault(name, []).append(
        unreal.Transform(location=unreal.Vector(x, y, z), rotation=rot(yaw=yaw), scale=unreal.Vector(*s)))


def add_tree(lv, x, y, yaw, scale, gold, stretch=1.0):
    """A tree whose visible trunk stands on (x, y). stretch raises the crown without widening it."""
    dx, dy = turn(TRUNK_AXIS[0] * scale, TRUNK_AXIS[1] * scale, yaw)
    if not hasattr(lv, "trees"):
        lv.trees = {False: [], True: []}
    lv.trees[gold].append(unreal.Transform(location=unreal.Vector(x - dx, y - dy, lv.ground(x, y) - 3.0),
                                           rotation=rot(yaw=yaw), scale=unreal.Vector(scale, scale, scale * stretch)))


def flower_cluster(lv, rng, x, y, count):
    name = rng.choice(("SM_FlowersA", "SM_FlowersB"))
    for i in range(count):
        a, r = rng.uniform(0, 2.0 * math.pi), 0.0 if i == 0 else rng.uniform(32, 62)
        px, py = x + r * math.cos(a), y + r * math.sin(a)
        add(lv, name, px, py, lv.ground(px, py) - 1.0, rng.uniform(0, 360), rng.uniform(0.8, 1.2))


# ---------------------------------------------------------------------------
# Single pieces
# ---------------------------------------------------------------------------

def single(lv, name, x, y, parent, ident):
    return lv.mesh(VILLAGE + name, (x, y, lv.ground(x, y)), parent=parent, ident=ident, collide=False)


def structure_root(lv, s):
    """Unseen marker that carries the id of the structure (the block of the zone is its collision)."""
    return lv.shape("Cube", (s["X"], s["Y"], 50), (50, 50, 50), None, ident=s["id"], kind="Structure", collide=False,
                    visible=False)


def house(lv, s):
    single(lv, "SM_HouseA", s["X"], s["Y"], structure_root(lv, s), s["id"])


def stall(lv, s):
    root = structure_root(lv, s)
    single(lv, "SM_Stall", s["X"], s["Y"], root, s["id"])
    single(lv, "SM_StallGoods", s["X"], s["Y"], root, s["id"])


def lantern(lv, s):
    """Same post collision and same steady light as before; the model is instanced."""
    x, y, ident = s["X"], s["Y"], s["id"]
    z = lv.ground(x, y)
    root = lv.shape("Cylinder", (x, y, z + 110), (16, 16, 220), None, ident=ident, kind="Structure", visible=False)
    add(lv, "SM_Lantern", x, y, z, 0.0)
    lv.light((x, y, z + 244), (255, 190, 110), 12.0, 900.0, ident=ident, parent=root)


def wall(lv, b):
    """A wall block along Y: a pillar at each end (inner face flush with the block) and runs of the two wall models.
    The fallen slab of SM_WallB sticks out of its local +Y: with yaw -90 it lies outside the village."""
    x, y, half = b["X"], b["Y"], b["halfY"]
    ends = (y - half + WALL_END, y + half - WALL_END)
    for end in ends:
        add(lv, "SM_WallEnd", x, end, 0.0, 90.0, (1.0, 1.0, 1.05))
    span = ends[1] - ends[0]  # the runs end inside the pillars
    n = max(1, int(round(span / WALL_LENGTH)))
    step = span / n
    pattern = "ABAABABBAB"
    first = 0 if y < 0 else 3
    for i in range(n):
        name = "SM_Wall" + pattern[(i + first) % len(pattern)]
        yaw = -90.0 if name == "SM_WallB" or (i * 7 + first) % 3 else 90.0
        add(lv, name, x, ends[0] + (i + 0.5) * step, 0.0, yaw, ((step + 9.0) / WALL_LENGTH, 1.0, 1.0 + 0.02 * ((i * 5 + first) % 3 - 1)))


# ---------------------------------------------------------------------------
# Kerb of the plaza: it follows the edge that the ground material really paints
# ---------------------------------------------------------------------------

def read_noise():
    """T_EnvNoise as written by env_maps.py (8 bit RGBA, unfiltered rows) when the masks were refreshed."""
    path = os.path.join(tempfile.gettempdir(), "ceniza_env_maps", "T_EnvNoise.png")
    with open(path, "rb") as f:
        data = f.read()
    pos, body, size = 8, b"", 0
    while pos < len(data):
        length, kind = struct.unpack(">I4s", data[pos:pos + 8])
        if kind == b"IHDR":
            size = struct.unpack(">I", data[pos + 8:pos + 12])[0]
        elif kind == b"IDAT":
            body += data[pos + 8:pos + 8 + length]
        pos += length + 12
    raw = zlib.decompress(body)
    stride = size * 4 + 1
    if any(raw[j * stride] for j in range(size)):
        raise RuntimeError("Formato inesperado en " + path)
    return size, raw, stride


def green(noise, u, v):
    """Bilinear, wrapping sample of the G channel."""
    size, raw, stride = noise
    x, y = u * size - 0.5, v * size - 0.5
    ix, iy = int(math.floor(x)), int(math.floor(y))
    fx, fy = x - ix, y - iy

    def at(i, j):
        return raw[(j % size) * stride + 1 + (i % size) * 4 + 1] / 255.0

    top = at(ix, iy) * (1 - fx) + at(ix + 1, iy) * fx
    low = at(ix, iy + 1) * (1 - fx) + at(ix + 1, iy + 1) * fx
    return top * (1 - fy) + low * fy


def curbs(lv):
    """Same distances and noise as M_EnvGround (build_env_materials.GROUND_CODE): paving inside ds < 0, dirt inside
    dp < 0. The kerb runs just outside the paving and opens where a path arrives."""
    zone = lv.zone
    noise = read_noise()
    plaza = next(p for p in zone["paths"] if p["id"] == "Lumbre.Path04")
    others = [p for p in zone["paths"] if p["id"] != plaza["id"]]
    ax, ay, bx, by, radius = plaza["AX"], plaza["AY"], plaza["BX"], plaza["BY"], plaza["width"] / 2.0

    def noises(x, y):
        mid = green(noise, x / 900.0 + 0.31, y / 900.0 + 0.31)
        fine = green(noise, x / 400.0 + 0.63, y / 400.0 + 0.63)
        return mid - 0.5, fine - 0.5

    def edge(px, py, nx, ny):
        """Outermost point along the normal where the paving is still painted."""
        t = 45.0
        while t > -45.0:
            mid, fine = noises(px + nx * t, py + ny * t)
            if t + mid * 36.0 + fine * 20.0 <= -1.5:
                break
            t -= 2.0
        return px + nx * t, py + ny * t

    def on_path(x, y):
        mid, fine = noises(x, y)
        for p in others:
            dx, dy = p["BX"] - p["AX"], p["BY"] - p["AY"]
            t = max(0.0, min(1.0, ((x - p["AX"]) * dx + (y - p["AY"]) * dy) / float(dx * dx + dy * dy)))
            d = math.hypot(x - p["AX"] - t * dx, y - p["AY"] - t * dy) - p["width"] / 2.0
            if d + mid * 70.0 + fine * 34.0 < 30.0:
                return True
        return False

    # The plaza is a capsule along Y: two straight sides and two half circles.
    straight, arc = by - ay, math.pi * radius
    total = 2.0 * (straight + arc)

    def outline(s):
        s %= total
        if s < straight:
            return ax + radius, ay + s, 1.0, 0.0
        s -= straight
        if s < arc:
            a = s / radius
            return bx + radius * math.cos(a), by + radius * math.sin(a), math.cos(a), math.sin(a)
        s -= arc
        if s < straight:
            return bx - radius, by - s, -1.0, 0.0
        a = math.pi + (s - straight) / radius
        return ax + radius * math.cos(a), ay + radius * math.sin(a), math.cos(a), math.sin(a)

    # Walk the painted edge itself, so that the stones keep the same spacing on its bends.
    points = []
    for i in range(int(total // 8.0)):
        px, py, nx, ny = outline(i * 8.0)
        ex, ey = edge(px, py, nx, ny)
        points.append((ex + nx * 9.0, ey + ny * 9.0))
    # The edge is ragged at a small scale; a kerb is laid in a smoother line.
    n = len(points)
    points = [(sum(points[(i + k) % n][0] for k in range(-5, 6)) / 11.0, sum(points[(i + k) % n][1] for k in range(-5, 6)) / 11.0)
              for i in range(n)]

    rng = random.Random(zone["scatter"]["seed"] + 5)
    walked, last, step = 0.0, points[0], 0.0
    for point in points[1:] + points[:1]:
        seg = math.hypot(point[0] - last[0], point[1] - last[1])
        while seg > 0.0 and walked + seg >= step:
            f = (step - walked) / seg
            x, y = last[0] + (point[0] - last[0]) * f, last[1] + (point[1] - last[1]) * f
            yaw = math.degrees(math.atan2(point[1] - last[1], point[0] - last[0]))
            scale = rng.uniform(0.94, 1.08)
            if not on_path(x, y):
                add(lv, rng.choice(("SM_CurbA", "SM_CurbB", "SM_CurbC")), x, y, lv.ground(x, y) - rng.uniform(2.0, 3.5),
                    yaw + rng.uniform(-4.0, 4.0) + rng.choice((0.0, 180.0)), (scale, rng.uniform(0.9, 1.05), 1.0))
            step += 39.0 * scale
        walked += seg
        last = point


# ---------------------------------------------------------------------------
# Shrubs at the foot of walls and houses
# ---------------------------------------------------------------------------

def near(zone, x, y, room):
    """Close to something the player uses or talks to."""
    points = [i for key in ("npcs", "signs", "chests", "beacons", "entries", "crystals") for i in zone[key]]
    points += [zone[key] for key in ("dummy", "altar") if zone[key]]
    return any(math.hypot(x - i["X"], y - i["Y"]) < room for i in points)


def shrubs(lv):
    zone = lv.zone
    rng = random.Random(zone["scatter"]["seed"] + 3)

    def bush(x, y, low, high):
        if near(zone, x, y, 170) or abs(y) < 420 and x > 2000:
            return
        add(lv, "SM_ShrubA", x, y, lv.ground(x, y) - 3.0, rng.uniform(0, 360), rng.uniform(low, high))

    for b in zone["blocks"]:
        if b["kind"] != "wall":
            continue
        y = b["Y"] - b["halfY"] + rng.uniform(150, 300)
        while y < b["Y"] + b["halfY"] - 80:
            x = b["X"] - b["halfX"] - rng.uniform(40, 62)
            bush(x, y, 0.75, 1.15)
            if rng.random() < 0.4:
                bush(x - rng.uniform(0, 30), y + rng.uniform(55, 80), 0.5, 0.75)
            y += rng.uniform(260, 560)
    for s in zone["structures"]:
        if s["kind"] != "house":
            continue
        x, y, hx, hy = s["X"], s["Y"], s["sizeX"] / 2.0, s["sizeY"] / 2.0
        # The door looks at the middle of the village (same rule as zones_pieces.house): keep its front clear.
        door = (-1 if x > 0 else 1, 0) if abs(x) >= abs(y) else (0, -1 if y > 0 else 1)
        for nx, ny in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            half = hy if nx else hx
            spots = [-half * 0.85, half * 0.85] if (nx, ny) == door else [rng.uniform(-half, -half * 0.3),
                                                                          rng.uniform(half * 0.2, half)]
            for across in spots:
                out = (hx if nx else hy) + rng.uniform(58, 75)
                bush(x + nx * out + abs(ny) * across, y + ny * out + abs(nx) * across, 0.7, 1.1)


def outer_shrubs(lv):
    """Big bushes among and behind the trees of the outer ring, out of reach: they break the bare line of the plain."""
    zone = lv.zone
    rng = random.Random(zone["scatter"]["seed"] + 7)
    hx, hy = zone["halfX"], zone["halfY"]
    for _ in range(70):
        d = rng.uniform(0, 4.0 * (hx + hy))
        out = rng.uniform(220, 1100)
        if d < 2 * hx:
            x, y = -hx + d, -hy - out
        elif d < 2 * hx + 2 * hy:
            x, y = hx + out, -hy + (d - 2 * hx)
        elif d < 4 * hx + 2 * hy:
            x, y = hx - (d - 2 * hx - 2 * hy), hy + out
        else:
            x, y = -hx - out, hy - (d - 4 * hx - 2 * hy)
        for _ in range(rng.randint(1, 3)):
            px, py = x + rng.uniform(-130, 130), y + rng.uniform(-130, 130)
            if abs(px) > hx + 120 or abs(py) > hy + 120:
                add(lv, "SM_ShrubA", px, py, lv.ground(px, py) - 8.0, rng.uniform(0, 360), rng.uniform(1.1, 2.3))


def flush(lv):
    for name, transforms in sorted(getattr(lv, "pieces", {}).items()):
        shadow, start, end, sway = PIECES[name]
        lv.instances(VILLAGE + name, transforms, "Village", shadow=shadow, cull=(start, end), wpo_off=sway)
    for gold, transforms in sorted(getattr(lv, "trees", {}).items()):
        lv.instances(TREE, transforms, "TreeFar", material=GOLD if gold else None, slot="Leaves", wpo_off=4000)


def dress(lv):
    for b in lv.zone["blocks"]:
        if b["kind"] == "wall":
            wall(lv, b)
    curbs(lv)
    shrubs(lv)
    outer_shrubs(lv)
