"""Pueblo de Lumbre: muro, casa, puesto de Oren con su mercancía, farola, bordillos, arbusto y flores (SM_*, mallas fijas).

- SM_WallA, SM_WallB: tramos de 320 cm a lo largo de X. Las piedras del borde encajan como dientes con las del tramo
  siguiente: las hiladas y las juntas del límite son las mismas en los dos tramos, así que valen en cualquier orden.
- SM_WallEnd: pilar de remate, centrado en su origen; tapa los dientes sueltos del último tramo.
- SM_HouseA: village_house.py. SM_Stall, SM_StallGoods y SM_Lantern: village_stall.py. Piezas básicas: village_kit.py.
- SM_CurbA/B/C, SM_ShrubA, SM_FlowersA/B: aquí.

Se construye en el espacio de exportación (cm, +Z arriba, +X adelante). El importador de Unreal invierte el eje Y.
Todas las semillas son fijas: dos ejecuciones dan la misma malla.
"""

import math
import os

import bpy
import numpy as np

import common as c
import lod_kit
import nature as nat
from nature import smooth, unit
from village_house import house
from village_kit import Frame, Kit, X, Y, Z
from village_stall import goods, lantern, stall

BUDGET = {"SM_WallA": (3500, 1950, 750), "SM_WallB": (3500, 1950, 750), "SM_WallEnd": (3500, 950, 420), "SM_HouseA": (16000, 5000, 1200),
          "SM_Stall": (8000, 2000, 400), "SM_StallGoods": (5000, 1200), "SM_Lantern": (2500, 600), "SM_CurbA": (120, 40),
          "SM_CurbB": (120, 40),
          "SM_CurbC": (120, 40), "SM_ShrubA": (900, 250), "SM_FlowersA": (260, 80), "SM_FlowersB": (260, 80)}
FOLIAGE_MESHES = ("SM_ShrubA", "SM_FlowersA", "SM_FlowersB")
SEGMENT = 320.0
TIGHT = 2.4                             # lo que se abre cada junta del pilar en el LOD 2, sin biseles


def lod_name(name, lod):
    return name + (f"_LOD{lod}" if lod else "")


# ---------------------------------------------------------------------------
# Muro
# ---------------------------------------------------------------------------

COURSES = (-13.0, 30.0, 64.0, 98.0, 131.0, 158.0)
BORDER = {-1: (9.0, -11.0, 7.0, -12.0, 10.0), 1: (-8.0, 12.0, -10.0, 9.0, -11.0)}  # junta de cada hilada en el límite del tramo


class Shifted:
    """Copias de un tramo a los dos lados: la oclusión de los bordes sale como dentro del muro."""

    def __init__(self, k):
        co = np.array(k.co)
        self.co = np.vstack([co - X * SEGMENT, co + X * SEGMENT])
        self.faces = list(k.faces) + [tuple(i + len(co) for i in f) for f in k.faces]


def wall_side(k, sign, seed):
    """Una cara del muro. `sign` = -1 mira a -Y y 1 a +Y."""
    r = np.random.RandomState(seed)
    fr = Frame((0, 0, 0), X * -sign, Z)
    waves = r.uniform(0, 6.28, (len(COURSES), 2))

    def line(i, x):
        calm = float(smooth(0.0, 45.0, 140.0 - abs(x)))        # recto junto al límite: igual en todos los tramos
        return COURSES[i] + (calm * (4.0 * math.sin(x / 41.0 + waves[i, 0]) + 2.5 * math.sin(x / 19.0 + waves[i, 1])) if i else 0.0)

    tall = []                                                  # piedras de dos hiladas
    for i in (0, 2):
        x0 = r.uniform(-105, 55)
        tall.append((i + int(r.rand() < 0.5), x0, x0 + r.uniform(34, 48)))
    for i in range(5):
        lo, hi = -SEGMENT / 2 + BORDER[sign][i], SEGMENT / 2 + BORDER[sign][i]
        busy = sorted((a, b) for t, a, b in tall if t in (i, i - 1))
        gaps, at = [], lo
        for a, b in busy:
            gaps.append((at, a))
            at = max(at, b)
        gaps.append((at, hi))
        for a, b in gaps:
            if b - a < 6:
                continue
            cuts = [a]
            while b - cuts[-1] > 62:
                cuts.append(cuts[-1] + min(r.choice((26, 36, 46, 56)) + r.uniform(-5, 5), b - cuts[-1] - 24))
            cuts.append(b)
            for x0, x1 in zip(cuts, cuts[1:]):
                s0, s1 = (0.0 if e in (lo, hi) else r.uniform(-3.5, 3.5) for e in (x0, x1))
                stone(k, fr, sign, line, i, i + 1, x0, x1, s0, s1, r)
        for t, a, b in tall:
            if t == i:
                stone(k, fr, sign, line, i, i + 2, a, b, r.uniform(-3, 3), r.uniform(-3, 3), r)


def stone(k, fr, sign, line, i, j, x0, x1, s0, s1, r):
    g = 1.6
    quad = [(x0 + g + s0, line(i, x0) + g), (x1 - g + s1, line(i, x1) + g), (x1 - g - s1, line(j, x1) - g),
            (x0 + g - s0, line(j, x0) - g)]
    proud = 43.5 - 1.1 * i + r.uniform(-2.5, 2.0) + (4.5 if r.rand() < 0.13 else 0.0)
    parts = [quad]
    if x1 - x0 > 34 and j == i + 1 and r.rand() < 0.16:        # dos lajas en el hueco de una
        t = r.uniform(0.40, 0.60)
        lerp = lambda p, q, a: (p[0] + (q[0] - p[0]) * a, p[1] + (q[1] - p[1]) * a)
        parts = [[quad[0], quad[1], lerp(quad[1], quad[2], t - 0.05), lerp(quad[0], quad[3], t - 0.05)],
                 [lerp(quad[0], quad[3], t + 0.05), lerp(quad[1], quad[2], t + 0.05), quad[2], quad[3]]]
    for part in parts:
        pts = [(-sign * x, z) for x, z in part]
        if sign > 0:
            pts = pts[::-1]
        k.pillow("Stone", fr, pts, 26.0, proud + r.uniform(-1, 1), bevel=5.0, tilt=0.09, thin=True)


def coping(k, r, low):
    """Remate de losas gruesas y desiguales que cruzan todo el muro."""
    a, b = -SEGMENT / 2 + 5.0, SEGMENT / 2 + 5.0
    cuts = [a]
    while b - cuts[-1] > 70:
        cuts.append(cuts[-1] + min(r.uniform(36, 64), b - cuts[-1] - 34))
    cuts.append(b)
    for i, (x0, x1) in enumerate(zip(cuts, cuts[1:])):
        h = r.uniform(25, 38)
        turn = r.uniform(-0.05, 0.05)
        ax = [(math.cos(turn), math.sin(turn), r.uniform(-0.045, 0.045)), (-math.sin(turn), math.cos(turn), r.uniform(-0.03, 0.03)),
              (0, 0, 1)]
        if i == low:                                           # falta una losa: dos cantos sueltos en su sitio
            k.cobble("Stone", ((x0 * 2 + x1) / 3 - 2, 12, 162), (26, 40, 24), bump=0.2)
            k.cobble("Stone", ((x0 + 2 * x1) / 3 + 1, -16, 160), (24, 34, 18), bump=0.2)
            continue
        k.box("Stone", ((x0 + x1) / 2, r.uniform(-2, 2), 155 + h / 2), (x1 - x0 - 2.4, 93 + r.uniform(-4, 5), h), axes=ax, bevel=7.0,
              jitter=2.6, skip="z", wear=0.8)


def wall(variant, lod):
    seed = 4600 + variant * 50
    k = Kit(seed, lod)
    k.fine = 2 if lod else 0                                   # las mismas losas y piedras en todos los LOD
    k.box("Stone", (0, 0, 72), (SEGMENT, 62, 170), bevel=0, tone=0.2, shade=0.45, skip="z")
    for sign in (-1, 1):
        k.rng.seed(seed + 5 + sign)
        wall_side(k, sign, seed + 10 + sign)
    k.rng.seed(seed + 9)
    coping(k, np.random.RandomState(seed + 9), 3 if variant else -1)
    if variant:                                                # la losa caída, al pie del muro
        k.cobble("Stone", (38, -61, 6), (46, 30, 26), axes=[(0.93, 0.33, 0.10), (-0.33, 0.93, 0.12), (0, 0, 1)], bump=0.18, rings=7,
                 arc=9)
        k.cobble("Stone", (84, -54, 3), (22, 17, 15), axes=[(0.6, -0.8, 0), (0.8, 0.6, 0), (0, 0, 1)], bump=0.18)
    k.bake(reach=45.0, extra=Shifted(k), only=("Stone",))
    if lod:
        lod_kit.prune(k)
        lod_kit.match(k, wall(variant, 0), tone_of=(0,), beside=Shifted(k))
    return k


def wall_end(lod):
    """Pilar de remate: sillares grandes alternados, base ancha y tapa a cuatro aguas."""
    k = Kit(4720, lod)
    r = np.random.RandomState(4721)
    k.fine = 2 if lod else 0
    k.box("Stone", (0, 0, 92), (90, 90, 196), bevel=0, tone=0.25, shade=0.55, skip="zZ")
    joints = (0, *(lod_kit.backing(k, ((0, 0, 9), (106, 102, 46))) if lod == 2 else ()))
    tight = TIGHT if lod == 2 else 0.0                           # sin biseles, la junta se abre lo que ellos ocupaban
    zs = (-14, 34, 66, 100, 132, 164, 186)
    for i, (z0, z1) in enumerate(zip(zs, zs[1:])):
        size = (124.0, 120.0) if i == 0 else (106.0 + r.uniform(-2, 2), 106.0 + r.uniform(-2, 2))
        a = r.uniform(0.38, 0.46) if i % 2 else r.uniform(0.54, 0.62)
        b = 1.0 - a
        for sx, sy, wx, wy in ((-1, -1, a, b), (1, -1, b, a), (1, 1, a, b), (-1, 1, b, a)):  # molinete: juntas nunca alineadas
            w = (size[0] * wx - 1.6, size[1] * wy - 1.6)
            grow = r.uniform(-1.5, 2.5)
            k.box("Stone", (sx * (size[0] / 2 - w[0] / 2 + grow + tight / 2), sy * (size[1] / 2 - w[1] / 2 + grow + tight / 2), (z0 + z1) / 2),
                  (w[0] - tight, w[1] - tight, z1 - z0 - 1.8 - 2 * tight), bevel=5.0 if lod < 2 else 0.0, jitter=1.8,
                  skip="z" if i == 0 else "", wear=0.8)
    k.box("Stone", (0, 0, 194), (130, 128, 18), bevel=5.5, jitter=1.8, wear=0.9)
    root2 = math.sqrt(2)
    k.lathe("Stone", [(57 * root2, 202), (54 * root2, 209), (20 * root2, 226), (0, 230)], 4, (0, 0, 0), phase=math.pi / 4, facet=True,
            reduce=False,
            wear=(0, 0.7, 0.3, 0.3))
    k.lathe("Stone", [(13, 220), (15, 228), (20, 236), (20.5, 246), (15, 255), (0, 260)], 10 if lod < 2 else 7, (0, 0, 0), crease=70,
            wear=(0, 0.2, 0.2, 0.2, 0.2, 0.2))
    k.bake(reach=45.0)
    if lod:
        lod_kit.prune(k)
        lod_kit.match(k, wall_end(0), tone_of=joints)
    return k


# ---------------------------------------------------------------------------
# Bordillos, arbusto y flores
# ---------------------------------------------------------------------------

def curb(index, lod):
    k = Kit(4800 + index, lod)
    size = ((36, 18.0, 20.0), (30, 20.0, 18.4), (41, 17.0, 21.5))[index]
    turn = (0.03, -0.05, 0.0)[index]
    k.cobble("Stone", (0, 0, -2.6), size, axes=[(1, turn, 0.02 * (index - 1)), (-turn, 1, 0), (0, 0, 1)], bump=(0.10, 0.16, 0.13)[index],
             rings=7, arc=9, power=0.34, blunt=0.20, wear=0.9,
             tone=0.5)
    p = np.array(k.co)
    col = np.array(k.col)
    col[:, 2] = np.clip(0.62 + 0.38 * smooth(-3.0, 5.0, p[:, 2]), 0.45, 1.0)
    k.col = list(col)
    return k


class ShrubMass(nat.Mass):
    """Masa de follaje como las del árbol, con la forma redonda del arbusto entero en la normal."""

    def normal(self, d):
        d = np.atleast_2d(d)
        out = unit(d / self.r)
        whole = unit((self.point(d) - (0, 0, 14.0)) / np.array([47.0, 47.0, 52.0]) ** 2)
        return unit(out * 0.70 + whole * 0.30 + Z * 0.12)


SHRUB = [((0, 3, 36), (31, 33, 28), 5), ((13, -23, 25), (26, 25, 22), 4), ((-15, 25, 23), (26, 24, 21), 4),
         ((21, 16, 17), (23, 24, 18), 4), ((-22, -13, 19), (23, 24, 19), 4)]


def shrub(lod):
    k = Kit(4850, lod)
    rng = np.random.RandomState(4851)
    masses = [ShrubMass(rng, *row) for row in SHRUB]

    def wind(p):
        return 0.65 * smooth(6.0, 62.0, np.atleast_2d(p)[:, 2]) * (0.6 + 0.4 * smooth(10.0, 45.0,
                                                                                      np.linalg.norm(np.atleast_2d(p)[:, :2], axis=1)))

    def shade(own, d, p):
        crease = np.min([m.depth(p) for m in masses if m is not own], axis=0)
        return np.clip((0.60 + 0.40 * smooth(-0.6, 0.4, d[:, 2])) * (0.66 + 0.34 * smooth(0.92, 1.30,
                                                                                          crease)) * (0.70 + 0.30 * smooth(-2.0, 26.0,
                                                                                                                           p[:, 2])),
                       0.45, 1.0)

    verts, faces = nat.ringed(8, (36, 74, 116)) if lod == 0 else nat.ringed(6, (50, 105))
    for m in masses:
        p = m.point(verts, 0.90 if lod == 0 else 0.98)
        p[:, 2] = np.maximum(p[:, 2], -5.0)
        hidden = np.any([o.depth(p) < 0.84 for o in masses if o is not m], axis=0) | (p[:, 2] < -4.0)
        keep = [f for f in faces if not all(hidden[i] for i in f)]
        used = sorted({i for f in keep for i in f})
        remap = {i: j for j, i in enumerate(used)}
        d, p = verts[used], p[used]
        k.seed()
        k.put("Leaves", p, m.normal(d), np.column_stack([np.arctan2(d[:, 1], d[:, 0]) / 6.283 + 0.5, d[:, 2] * 0.5 + 0.5]),
              [tuple(remap[i] for i in f) for f in keep], wind(p), 0.42, shade(m, d, p) * 0.88)
    tufts = []
    golden = math.pi * (3 - math.sqrt(5))
    for m in masses:
        r = np.random.RandomState(m.seed)
        n = 44
        for i in range(n):
            z = 1 - 1.55 * (i + 0.5) / n
            a = i * golden + m.c[0]
            d = unit(np.array([math.sqrt(max(0, 1 - z * z)) * math.cos(a), math.sqrt(max(0, 1 - z * z)) * math.sin(a),
                               z]) + r.normal(size=3) * 0.10)
            p = m.point(d, 0.95)[0]
            if p[2] > 5 and not any(o is not m and o.depth(p)[0] < 0.94 for o in masses):
                tufts.append((m, d, p, r.randint(1 << 30)))
    order, dist = [0], None                                    # los más separados primero: cada LOD usa un prefijo
    pos = np.array([t[2] for t in tufts])
    dist = np.linalg.norm(pos - pos[0], axis=1)
    while len(order) < len(tufts):
        j = int(np.argmax(dist))
        order.append(j)
        dist = np.minimum(dist, np.linalg.norm(pos - pos[j], axis=1))
        dist[order] = -1
    per, tris = {0: (3, 4), 1: (2, 2)}[lod]
    room = (BUDGET["SM_ShrubA"][lod] - 6 - k.triangles()) // (per * tris)
    for j in order[:room]:
        m, d, p, seed = tufts[j]
        r = np.random.RandomState(seed)
        n = m.normal(d)[0]
        down = -Z + d * d[2]
        a = r.uniform(0, 6.28)
        u, v = nat.tangents(d)
        fall = unit(down * 1.3 + (u * math.cos(a) + v * math.sin(a)) * (0.5 + 1.2 * abs(d[2])))
        side = np.cross(d, fall)
        tone = r.rand()
        b = float(shade(m, d[None], p[None])[0])
        w = float(wind(p)[0])
        k.seed()
        for q in range(per):
            s = q - (per - 1) / 2
            tilt = r.uniform(0.45, 0.85)
            along = unit((fall + side * s * 0.85) * math.cos(tilt) + d * math.sin(tilt))
            base = m.point(d, 0.84)[0] + side * s * 5.5 - fall * 3.0
            start = len(k.no)
            k.leaf(base, along, d, r.uniform(14, 18) * (1.0 if lod == 0 else 1.5), r.uniform(10, 12) * (1.0 if lod == 0 else 1.3),
                   float(np.clip(tone + r.uniform(-0.2, 0.2), 0, 1)), wind=(w, min(1.0, w + 0.25)), shade=min(1.0, b * 1.08), droop=0.30,
                   tree_contract=True)
            k.no[start:] = [unit(n * 0.92 + unit(x - m.c) * 0.08) for x in k.co[start:]]
    k.col = [np.array([q[0], q[1], max(q[2], 0.45)]) for q in k.col]
    return k


def stem(k, path, width, tone, sway):
    """Tallo de tres caras: lo justo para que se lea de lado."""
    path = np.array(path, float)
    n = len(path)
    ring = [np.array([math.cos(a), math.sin(a), 0]) for a in (0.3, 2.394, 4.489)]
    co = [p + q * width / 2 for p in path for q in ring]
    t = np.linspace(0, 1, n)
    faces = [f for i in range(n - 1) for j in range(3) for f in ((3 * i + j, 3 * i + (j + 1) % 3, 3 * i + 3 + (j + 1) % 3),
                                                                 (3 * i + j, 3 * i + 3 + (j + 1) % 3, 3 * i + 3 + j))]
    k.put("Leaves", co, [q + Z * 0.4 for _p in path for q in ring], [(p[2] / 100, j / 3) for p in path for j in range(3)], faces, tone,
          [sway * a ** 1.5 for a in t for _ in range(3)], [0.60 + 0.35 * a for a in t for _ in range(3)])


def flowers(kind, lod):
    """A: margaritas abiertas de tallo largo. B: espigas de campanillas."""
    k = Kit(4900 + kind, lod)
    r = np.random.RandomState(4910 + kind)
    count = 5 if kind == 0 else 5
    for i in range(count):
        a = 2 * math.pi * i / (count - 1) + r.uniform(-0.3, 0.3) if i else 0.0
        far = r.uniform(8, 14) if i else 0.0
        out = np.array([math.cos(a), math.sin(a), 0.0])
        root = out * far * 0.45 - Z * 4.0
        high = (r.uniform(22, 29) if i else 33.0) if kind == 0 else (r.uniform(24, 31) if i else 35.0)
        top = out * (far + (5 if i else 0)) + Z * high
        tone = 0.72 * r.rand()
        k.seed()
        mid = root * 0.5 + top * 0.5 + (-out * 2.5 + Z * 3)
        stem(k, [root, top] if lod or kind else [root, mid, top], 1.5 if lod == 0 else 2.0, 0.35, 0.75)
        if kind == 0:
            face = unit(Z * 0.70 + out * 0.80 + X * 0.05)
            k.bloom(top, face, r.uniform(6.6, 8.2) * (1.0 if lod == 0 else 1.12), petals=7 if lod == 0 else 3, tone=tone, wind=0.8,
                    cup=0.16, round_tip=True, spin=r.uniform(0, 1), core=lod == 0,
                    plump=0.36 if lod == 0 else 0.75)
        else:
            axis = unit(top - root)
            e1, e2 = nat.tangents(axis)
            whorls = 4 if lod == 0 else 1
            for w in range(whorls):
                t = w / max(1, whorls - 1)
                center = top - axis * (13.5 * (1 - t) - 1.0)
                if lod:
                    center = top - axis * 14.0
                size = (6.8 - 3.4 * t) if lod == 0 else 8.0
                petals = 4 if lod == 0 and w < 3 else 3
                for j in range(petals):
                    b = 2 * math.pi * (j + 0.5 * (w % 2)) / petals + i
                    ray, side = e1 * math.cos(b) + e2 * math.sin(b), e2 * math.cos(b) - e1 * math.sin(b)
                    tip = center + ray * size * 0.95 + (axis * size * 0.25 if lod == 0 else axis * 15.0 - ray * 5.0)
                    co = [center + axis * size * 0.75, center + ray * size * 0.62 + side * size * 0.52, tip,
                          center + ray * size * 0.62 - side * size * 0.52]
                    k.put("Petals", co, [ray + axis, ray + side * 0.5 + axis * 0.5, ray + axis * 0.2, ray - side * 0.5 + axis * 0.5],
                          [(0.5, 0), (1, 0.6), (0.5, 1), (0, 0.6)],
                          [(0, 1, 2), (0, 2, 3)], min(0.95, tone + 0.05 * w), 0.7 + 0.2 * t, [0.75, 0.95, 1.0, 0.95])
    leaves = (13 if kind == 0 else 9) if lod == 0 else 6
    k.seed()
    for i in range(leaves):
        a = 2.4 * i + 0.4
        out = np.array([math.cos(a), math.sin(a), 0.0])
        length = r.uniform(13, 20) * (1.0 if lod == 0 else 1.2)
        k.leaf(out * r.uniform(1, 5) - Z * 3.0, out * r.uniform(0.5, 1.0) + Z * r.uniform(0.7, 1.1), Z * 0.8 - out * 0.4, length,
               length * (0.36 if kind == 0 else 0.26) * (1.0 if lod == 0 else 1.4),
               r.rand(), wind=(0.0, 0.35), shade=0.90, droop=0.30)
    return k


# ---------------------------------------------------------------------------
# Construcción, exportación y comprobaciones
# ---------------------------------------------------------------------------

BUILDERS = {"SM_WallA": lambda lod: wall(0, lod), "SM_WallB": lambda lod: wall(1, lod), "SM_WallEnd": wall_end,
            "SM_HouseA": lambda lod: house(lod=lod), "SM_Stall": stall,
            "SM_StallGoods": goods, "SM_Lantern": lantern, "SM_CurbA": lambda lod: curb(0, lod), "SM_CurbB": lambda lod: curb(1, lod),
            "SM_CurbC": lambda lod: curb(2, lod),
            "SM_ShrubA": shrub, "SM_FlowersA": lambda lod: flowers(0, lod), "SM_FlowersB": lambda lod: flowers(1, lod)}
NAMES = tuple(lod_name(n, i) for n, tris in BUDGET.items() for i in range(len(tris)))
nat.BUDGET.update({lod_name(n, i): t for n, tris in BUDGET.items() for i, t in enumerate(tris)})


def build(names=tuple(BUDGET), lods=(0, 1, 2)):
    """Mallas acumuladas: {nombre con LOD: Kit}. La mercancía toma la sombra del puesto que la rodea."""
    out = {}
    for name in names:
        for lod in range(len(BUDGET[name])):
            if lod in lods:
                out[lod_name(name, lod)] = BUILDERS[name](lod)
    for lod in (0, 1):
        n = lod_name("SM_StallGoods", lod)
        if n in out:
            around = stall(lod)
            out[n].support = around
            out[n].bake(reach=40.0, extra=around, ground=False)
    return out


def check_parts(name, k):
    """Piezas sueltas: todo debe tocar a algo que llegue al suelo (o, en la mercancía, al puesto)."""
    free = k.loose(getattr(k, "support", None))
    where = [np.round(np.mean([k.co[i] for f, o in zip(k.faces, k.part_of) if o == part for i in f],
                              axis=0)).tolist() for part in free[:5]]
    return {"parts": max(k.part_of) + 1,
            "loose": len(free)}, [f"{name}: {len(free)} piezas flotando, por ejemplo en {where}"] if free else []


def check_faces(obj):
    """Lados cuya cara delantera no mira hacia donde apunta su normal propia (deben ser cero)."""
    data = nat.arrays(obj)
    co, no = data["co"].reshape(-1, 3, 3), data["no"].reshape(-1, 3, 3)
    face = np.cross(co[:, 1] - co[:, 0], co[:, 2] - co[:, 0])
    area = np.linalg.norm(face, axis=1)
    return int(((face * no.sum(axis=1)).sum(axis=1) < 0).sum()), int((area < 1e-3).sum())


def seam_check(objs):
    """Juntas del límite: cada hilada debe tener piedra pegada a la junta común, a los dos lados y en los dos tramos.

    Devuelve las que fallan. La tolerancia es lo que se comen las esquinas gastadas.
    """
    edge = {}
    for name in ("SM_WallA", "SM_WallB"):
        co = np.unique(np.round(nat.arrays(objs[name])["co"], 2), axis=0)
        for key, sign in (("left", -1), ("right", 1)):
            for face, side in (("front", -1), ("back", 1)):
                q = co[np.abs(co[:, 1] * side - 26.0) < 0.05]  # arranque de las piedras en el núcleo
                for i, off in enumerate(BORDER[side]):
                    x = sign * SEGMENT / 2 + off + (1.6 if sign < 0 else -1.6)
                    inward = (x - q[:, 0]) * sign
                    row = q[(inward > -0.1) & (inward < 4.0) & (q[:, 2] > COURSES[i]) & (q[:, 2] < COURSES[i + 1])]
                    edge.setdefault((key, face, i), []).append(len(row))
    return [str(key) for key, v in edge.items() if min(v) < 1]


def lod_match(objs):
    """Siluetas de cada LOD contra el principal: intersección / unión de frente (a lo largo de X) y de lado (de Y)."""
    out = {}
    for name, tris in BUDGET.items():
        co = nat.arrays(objs[name])["co"]
        lo, hi = co.min(axis=0) - 12, co.max(axis=0) + 12
        cell = max(0.8, float((hi - lo).max()) / 150)
        for lod in range(1, len(tris)):
            row = []
            for axis in (0, 1):
                keep = [i for i in range(3) if i != axis]
                opts = {"cell": cell, "low": tuple(lo[keep]), "size": tuple((hi - lo)[keep] + cell)}
                a, b = nat.silhouette(objs[name], axis, **opts), nat.silhouette(objs[lod_name(name, lod)], axis, **opts)
                row.append(round(float((a & b).sum() / (a | b).sum()), 3))
            out[lod_name(name, lod)] = row
    return out


def run(args, spec, repo, out_root, report, bld):
    blend = os.path.join(out_root, spec["blend"])
    export_dir = os.path.join(out_root, "Art", "export")
    errors = []
    report["parts"] = {}
    before = {}
    if args.mode == "generate":
        before = nat.exported(bld, export_dir, NAMES)
        c.reset_scene()
        meshes = build()
        report["far_lods"] = {n: k.report for n, k in meshes.items() if hasattr(k, "report")}
        for n, k in meshes.items():
            if not n.startswith(FOLIAGE_MESHES):
                report["parts"][n], errs = check_parts(n, k)
                errors += errs + lod_kit.check(n, k)
        objs = {n: k.finish(n).to_object(n) for n, k in meshes.items()}
        c.save_blend(blend)
    else:
        if not os.path.isfile(blend):
            raise RuntimeError(f"No existe {blend}")
        bpy.ops.wm.open_mainfile(filepath=blend)
        objs = {n: bpy.data.objects[n] for n in NAMES}
        nat.SLOTS.update({n: tuple(m.name for m in o.data.materials) for n, o in objs.items()})
    source = {n: nat.arrays(o) for n, o in objs.items()}
    if args.mode != "previews":
        report["written"], report["faces"] = nat.export_changed(export_dir, objs, before), {}
        for n, o in objs.items():
            back, thin = check_faces(o)
            report["faces"][n] = {"reversed": back, "degenerate": thin}
            if back or thin:
                errors.append(f"{n}: {back} lados al revés y {thin} sin superficie")
        report["lod_match"] = lod_match(objs)
        wrong = seam_check(objs)
        if wrong:
            errors.append(f"SM_WallA/B: juntas del límite que no coinciden: {wrong}")
    if args.previews:
        import village_preview

        report["previews"] = village_preview.previews(os.path.abspath(args.previews), objs)
    if args.mode != "previews":
        report["props"] = {}
        for n in NAMES:
            sink = None if n.startswith("SM_StallGoods") else (-20.0, -2.0)
            info, errs = nat.verify_one(bld, n, os.path.join(export_dir, f"{n}.fbx"), source[n], sink=sink)
            report["props"][n] = info
            errors += errs
    report["errors"] = errors
    report["ok"] = not errors
