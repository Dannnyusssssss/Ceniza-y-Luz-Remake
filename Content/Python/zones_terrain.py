"""Height of the ground of a zone (pure Python, no engine calls): the hills of the data, long soft waves that stay level
under everything built or used, and a taller roll outside the playable area. build_zones.py makes the ground mesh from the
same grid, so height() is exactly the surface that is seen and walked on. Numbers: "relief" of each zone in Data/Zones.json.
"""
import bisect
import json
import math
import os
import random

CELL = 100.0  # grid step over the playable area
CELL_OUT = 250.0  # grid step outside it
MARGIN = 2000.0  # ground beyond the playable area
KEEP = 100.0  # level border around every footprint: one grid cell
CLAMP_SLOPE = math.tan(math.radians(4.8))  # how fast the waves may grow away from a level footprint
CLAMP_SOFT = 50.0  # cm over which that growth starts
# Half size (cm) of the level square around the points of the data that are used in play.
POINT_ROOM = {"entries": 150.0, "beacons": 150.0, "chests": 120.0, "npcs": 120.0}
SPOT_ROOM = 200.0  # dummy and altar
PUZZLE_ROOM = 150.0  # switches and reset button
# Added to a zone that was already dressed: they neither level the ground nor count as taken by the seeded decoration
# (zones_scatter.py), so that the zone keeps its look. Each one stands on gentle ground that the decoration had left free.
ADDED_LATER = {("Bosque", "Bosque.Rincon"), ("Cienaga", "Cienaga.Orilla"), ("Cueva", "Cueva.Hondon"), ("Cueva", "Oren")}


def smooth(t):
    t = max(0.0, min(1.0, t))
    return t * t * (3.0 - 2.0 * t)


def load_puzzles():
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Data", "Puzzles.json")
    with open(path, encoding="utf-8") as f:
        return json.load(f)["puzzles"]


def level_shapes(zone, puzzles):
    """Footprints where the waves are flat: capsules (ax, ay, bx, by, radius) and boxes (x, y, half x, half y)."""
    capsules = [(p["AX"], p["AY"], p["BX"], p["BY"], p["width"] / 2.0) for p in zone["paths"]]
    boxes = [(b["X"], b["Y"], b["halfX"], b["halfY"]) for key in ("blocks", "gates", "exits") for b in zone[key]]
    boxes += [(s["X"], s["Y"], s["sizeX"] / 2.0, s["sizeY"] / 2.0) for s in zone["structures"]]
    for key, room in POINT_ROOM.items():
        boxes += [(i["X"], i["Y"], room, room) for i in zone[key] if (zone["id"], i.get("id")) not in ADDED_LATER]
    boxes += [(zone[k]["X"], zone[k]["Y"], SPOT_ROOM, SPOT_ROOM) for k in ("dummy", "altar") if zone[k]]
    for p in puzzles:
        if p["zone"] != zone["id"]:
            continue
        if p["kind"] == "blocks":
            cell = p["cellSize"]
            hx, hy = cell * p["rows"] / 2.0, cell * p["cols"] / 2.0  # rows run along X, columns along Y
            boxes.append((p["origin"]["X"] - cell / 2.0 + hx, p["origin"]["Y"] - cell / 2.0 + hy, hx, hy))
            boxes.append((p["reset"]["X"], p["reset"]["Y"], PUZZLE_ROOM, PUZZLE_ROOM))
        else:
            boxes += [(s["X"], s["Y"], PUZZLE_ROOM, PUZZLE_ROOM) for s in p["switches"]]
    return capsules, boxes


class Waves:
    """A few long sine waves in random directions; wavelengths from `length` to 1.6 times it."""

    def __init__(self, seed, length, count=5):
        rng = random.Random(seed)
        self.waves = []
        for i in range(count):
            angle = math.pi * (i + rng.uniform(-0.3, 0.3)) / count
            k = 2.0 * math.pi / (length * (1.0 + 0.6 * rng.random()))
            self.waves.append((k * math.cos(angle), k * math.sin(angle), rng.uniform(0.0, 2.0 * math.pi)))

    def at(self, x, y):
        """In [-1, 1]."""
        return sum(math.sin(kx * x + ky * y + phase) for kx, ky, phase in self.waves) / len(self.waves)


def axis(half):
    """Grid lines of one axis, symmetric: fine over the playable area, coarse outside."""
    inner = half + CELL
    n = int(math.ceil(2.0 * inner / CELL))
    lines = [-inner + 2.0 * inner * i / n for i in range(n + 1)]
    out = half + MARGIN - inner
    m = int(math.ceil(out / CELL_OUT))
    outer = [inner + out * i / m for i in range(1, m + 1)]
    return [-v for v in reversed(outer)] + lines + outer


class Terrain:
    def __init__(self, zone, puzzles=None):
        relief = zone["relief"]
        self.zone = zone
        self.hx, self.hy = zone["halfX"], zone["halfY"]
        self.amplitude = float(relief["amplitude"])
        self.outer = float(relief["outerAmplitude"])
        self.capsules, self.boxes = level_shapes(zone, load_puzzles() if puzzles is None else puzzles)
        self.waves = Waves(relief["seed"], relief["wavelength"])
        self.roll = Waves(relief["seed"] + 1, relief["wavelength"] * 1.3)
        # The sum of the waves rarely lines up: scale it so that the open ground does reach the amplitude.
        step = 200
        self.peak = max((abs(self.waves.at(x, y)) for x in range(-self.hx, self.hx + 1, step)
                         for y in range(-self.hy, self.hy + 1, step) if self.level_distance(x, y) > 250.0), default=1.0)
        self.xs, self.ys = axis(self.hx), axis(self.hy)
        self.cache = {}

    # Unseen ground of the far plain (zones_corner.hills): under the lowest dip of the zone.
    @property
    def far_top(self):
        return -(self.amplitude + 5.0)

    def level_distance(self, x, y):
        """Distance to the nearest footprint that stays level (0 on it and on its border)."""
        best = 1e9
        for ax, ay, bx, by, radius in self.capsules:
            dx, dy = bx - ax, by - ay
            t = max(0.0, min(1.0, ((x - ax) * dx + (y - ay) * dy) / float(dx * dx + dy * dy)))
            best = min(best, math.hypot(x - ax - t * dx, y - ay - t * dy) - radius)
        for cx, cy, hx, hy in self.boxes:
            best = min(best, math.hypot(max(abs(x - cx) - hx, 0.0), max(abs(y - cy) - hy, 0.0)))
        return max(best - KEEP, 0.0)

    def bumps(self, x, y):
        z = 0.0
        for b in self.zone["bumps"]:
            d = math.hypot(x - b["X"], y - b["Y"])
            if d < b["radius"]:
                z = max(z, b["height"] * math.cos(math.pi * 0.5 * d / b["radius"]) ** 2)
        return z

    def outside(self, x, y):
        """Distance beyond the playable rectangle (0 inside)."""
        return math.hypot(max(abs(x) - self.hx, 0.0), max(abs(y) - self.hy, 0.0))

    def relief(self, x, y):
        """What the waves add to the hills of the data."""
        away = self.level_distance(x, y)
        out = self.outside(x, y)
        z = 0.0
        if away > 0.0 and self.amplitude > 0.0:
            limit = CLAMP_SLOPE * (math.hypot(away, CLAMP_SOFT) - CLAMP_SOFT)
            wave = self.amplitude * max(-1.0, min(1.0, self.waves.at(x, y) / self.peak))
            if limit > 0.0:
                z = limit * math.tanh(wave / limit)
        fade = 1.0 - smooth((out - 1300.0) / 700.0)
        # Taller roll outside: it only rises, gently, and lies down again before the edge of the mesh.
        roll = self.outer * smooth((out - 60.0) / 690.0) * (0.6 + 0.4 * self.roll.at(x, y))
        z = (z + roll * smooth(away / 300.0)) * fade
        # The rim of the mesh dives under the far plain, so there is never a gap to see through.
        return z + (self.far_top - 2.0) * smooth((out - (MARGIN - 300.0)) / 300.0)

    def vertex(self, i, j):
        z = self.cache.get((i, j))
        if z is None:
            x, y = self.xs[i], self.ys[j]
            z = self.cache[(i, j)] = self.bumps(x, y) + self.relief(x, y)
        return z

    def height(self, x, y):
        """Height of the ground mesh (each cell is split along the diagonal from its low corner to its high one)."""
        if not (self.xs[0] <= x <= self.xs[-1] and self.ys[0] <= y <= self.ys[-1]):
            return self.far_top
        i = min(bisect.bisect_right(self.xs, x), len(self.xs) - 1) - 1
        j = min(bisect.bisect_right(self.ys, y), len(self.ys) - 1) - 1
        u = (x - self.xs[i]) / (self.xs[i + 1] - self.xs[i])
        v = (y - self.ys[j]) / (self.ys[j + 1] - self.ys[j])
        z00, z11 = self.vertex(i, j), self.vertex(i + 1, j + 1)
        if u >= v:
            z10 = self.vertex(i + 1, j)
            return z00 + (z10 - z00) * u + (z11 - z10) * v
        z01 = self.vertex(i, j + 1)
        return z00 + (z11 - z01) * u + (z01 - z00) * v
