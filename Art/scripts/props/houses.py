"""Tres casas más para Lumbre con las piezas de village_house.py: otra cubierta, otro entramado y otros huecos.

- SM_HouseB (800 x 600): tejado empinado sin buhardilla, entramado de pies derechos muy juntos y puerta a la derecha.
- SM_HouseC (800 x 500): casa baja y larga de tejado tendido, aspas de madera, puerta centrada y dos buhardillas pequeñas.
- SM_HouseD (800 x 600): pared alta, un frontón grande en la fachada, arcos y abanicos de madera, y ventana ancha.

Misma orientación que SM_HouseA: el lado largo es X y, en el juego, la puerta mira a -Y local. El zócalo baja 28 cm.
"""

import math

import numpy as np

import scenery_kit as sk
from sanctuary import lods
from village_house import INSET, PLINTH, Dormer, Roof, chimney, door, plaster, plinth, roofing, window
from village_kit import Frame, X, Y, Z

BUDGET = {"SM_HouseB": (14500, 4800, 1500), "SM_HouseC": (14500, 4800, 1500), "SM_HouseD": (14500, 4800, 1500)}
BASE = -28.0

# Caras: 0 fachada, 1 derecha, 2 trasera, 3 izquierda. Ventana: (cara, centro, alféizar, ancho, alto, contraventanas, flores, parteluces).
HOUSES = {
    "SM_HouseB": {"size": (800.0, 600.0), "seed": 4611, "wall": 312.0, "pitch": 1.26, "tile": (53.0, 47.0), "door": 162.0, "frame": "studs",
                  "windows": [(0, -262, 122, 86, 92, True, True, (1, 1)), (0, -44, 122, 86, 92, True, True, (1, 1)), (0, 312, 132, 50, 66, False, False, (0, 1)),
                              (2, -150, 126, 72, 76, False, False, (1, 1)), (2, 190, 126, 72, 76, False, False, (1, 1)), (3, -80, 126, 66, 76, False, False, (1, 1)),
                              (1, 0, 346, 58, 74, False, False, (1, 1)), (3, 0, 346, 58, 74, False, False, (1, 1)), (1, 0, 494, 34, 40, False, False, (1, 0))],
                  "dormers": [], "chimney": (-0.02, 0.14)},
    "SM_HouseC": {"size": (800.0, 500.0), "seed": 4631, "wall": 284.0, "pitch": 0.84, "tile": (50.0, 47.0), "door": 0.0, "frame": "cross",
                  "windows": [(0, -286, 112, 62, 92, False, True, (1, 1)), (0, -152, 112, 62, 92, False, True, (1, 1)), (0, 152, 112, 62, 92, False, True, (1, 1)),
                              (0, 286, 112, 62, 92, False, True, (1, 1)), (1, 0, 120, 78, 84, True, True, (1, 1)), (2, 8, 124, 72, 76, False, False, (1, 1)),
                              (3, 0, 318, 46, 50, False, False, (1, 1))],
                  "dormers": [{"x": -196.0, "half": 46.0, "at": 0.64, "wall": 66.0, "rise": 50.0, "light": (42, 42, 14)},
                              {"x": 196.0, "half": 46.0, "at": 0.64, "wall": 66.0, "rise": 50.0, "light": (42, 42, 14)}], "chimney": (0.36, 0.06)},
    "SM_HouseD": {"size": (800.0, 600.0), "seed": 4653, "wall": 306.0, "pitch": 0.96, "tile": (50.0, 46.0), "door": -214.0, "frame": "arch",
                  "windows": [(0, 56, 120, 146, 98, True, True, (2, 1)), (0, 318, 126, 48, 84, False, False, (0, 1)), (2, -205, 128, 76, 80, False, False, (1, 1)),
                              (2, 205, 128, 76, 80, False, False, (1, 1)), (3, 120, 128, 62, 76, False, True, (1, 1))],
                  "dormers": [{"x": 96.0, "half": 128.0, "at": 0.78, "wall": 74.0, "rise": 112.0, "light": (78, 72, 30)}], "chimney": (-0.31, 0.10)},
}


def hole(u, v, w, h, shutters, flowers):
    """Hueco que deja libre el entramado: marco, contraventanas y jardinera."""
    side = w / 2 + 20 + (w / 2 + 6 if shutters else 0)
    return u - side, u + side, v - (48 if flowers else 16), v + h + 22


def clear(holes, a, b, z0, z1):
    return all(b < u0 or a > u1 or z1 < v0 or z0 > v1 for u0, u1, v0, v1 in holes)


def gaps(holes, a, b, z0, z1):
    """Trozos de `a` a `b` que no pisan ningún hueco a esa altura."""
    cuts = [a]
    for u0, u1, v0, v1 in sorted(holes):
        if v0 < z1 and v1 > z0 and u1 > a and u0 < b:
            cuts += [u0, u1]
    cuts.append(b)
    return [(p, q) for p, q in zip(cuts[::2], cuts[1::2]) if q - p > 24]


def timbers(k, faces, roof, style, door_u, holes):
    """Esquinas, carreras y durmientes, comunes a las tres; dentro, el dibujo de cada casa."""
    wall = roof.wall
    (_front, hx), (_right, hy) = faces[0], faces[1]
    put = lambda fr, a, b, w=18, d=8, **kw: k.beam("WoodDark", [fr.p(*a, 0), fr.p(*b, 0)], fr.n, w, d, back=3, **kw)
    for sx in (-1, 1):
        for sy in (-1, 1):
            k.box("WoodDark", (sx * (hx - 7), sy * (hy - 7), (PLINTH + wall + 18) / 2), (30, 30, wall + 18 - PLINTH), bevel=3.5, jitter=1.2, skip="zZ")
    for f, (fr, half) in enumerate(faces):
        gable, free = f % 2 == 1, holes[f]
        put(fr, (-half + 6, wall - 6), (half - 6, wall - 6), 24, 13 if gable else 10, bevel=3, segs=4, jitter=1.1)
        spans = [(-half + 6, door_u - 74), (door_u + 74, half - 6)] if f == 0 else [(-half + 6, half - 6)]
        for a, b in spans:
            put(fr, (a, PLINTH + 7), (b, PLINTH + 7), 17, 9, bevel=2.6, segs=2, until=1)
        lean = lambda u: roof.under(hx if f == 1 else -hx, u) - 14     # remate del hastial
        low, high = PLINTH + 12, wall - 15
        if style == "studs":
            n = int(round(2 * half / 76))
            us = np.linspace(-half + 16, half - 16, n + 1)
            for u in us[1:-1]:
                if clear(free, u - 10, u + 10, low, high):
                    put(fr, (u, low), (u, high), 17, 8, segs=1)
            if f:
                z = PLINTH + 0.50 * (wall - PLINTH)
                for a, b in gaps(free, -half + 18, half - 18, z - 8, z + 8):
                    put(fr, (a, z), (b, z), 14, 6, segs=2, until=1)
            if gable:
                mid = wall + 0.50 * (lean(0) - wall)
                reach = half * 0.52
                for a, b in gaps(free, -reach, reach, mid - 9, mid + 9):
                    put(fr, (a, mid), (b, mid), 18, 10, segs=2)
                for u in us[1:-1]:
                    top = lean(u)
                    if top - wall < 40:
                        continue
                    if not clear(free, u - 10, u + 10, wall, mid):
                        continue
                    put(fr, (u, wall + 4), (u, min(top, mid - 6) if abs(u) < reach else top), 16, 7, segs=1)
                    if abs(u) < reach and top - mid > 34 and clear(free, u - 10, u + 10, mid, top):
                        put(fr, (u, mid + 6), (u, top), 15, 7, segs=1, until=1)
        elif style == "cross":
            posts = {0: (-219, 219), 1: (-0.52, 0.52), 2: (-0.5, 0.0, 0.5), 3: (-0.34, 0.34)}[f]
            us = [q if f == 0 else q * half for q in posts]
            for u in us:
                if clear(free, u - 8, u + 8, low, high):
                    put(fr, (u, low), (u, high), 19, 8)
            edges = [-half + 14, *us, half - 14]
            if f:
                for a, b in zip(edges, edges[1:]):             # un aspa por paño libre
                    if clear(free, a + 14, b - 14, low, high):
                        put(fr, (a + 13, low + 4), (b - 13, high - 4), 17, 8, segs=2)
                        put(fr, (a + 13, high - 4), (b - 13, low + 4), 17, 6, segs=2)
            if gable:
                mid = wall + 0.46 * (lean(0) - wall)
                for s in (-1, 1):                              # tornapuntas en uve desde la carrera a los pares
                    u = s * half * 0.50
                    if clear(free, min(0, u) + 20, max(0, u) - 20, wall, mid):
                        put(fr, (s * 10, wall + 8), (u, lean(u)), 17, 8, segs=2)
                    put(fr, (s * half * 0.74, wall + 6), (s * half * 0.74, lean(half * 0.74)), 15, 7, segs=1, until=1)
                if clear(free, -8, 8, wall, lean(0)):
                    put(fr, (0, wall + 6), (0, lean(0)), 19, 9, segs=1)
        else:
            us = {0: (), 1: (0.0,), 2: (-0.30, 0.30), 3: (-0.12,)}[f]
            us = [q * half for q in us]
            for u in us:
                put(fr, (u, low), (u, high), 20, 8)
            edges = [-half + 10, *us, half - 10]
            if f:
                for a, b in zip(edges, edges[1:]):             # dos maderos curvos que cierran en arco
                    if clear(free, a + 14, b - 14, low, high):
                        m = (a + b) / 2
                        for s, foot in ((1, a + 14), (-1, b - 14)):
                            put(fr, (foot, low), (m - s * 7, high - 2), 19, 8, bow=(fr.v * 0.6 - fr.u * s) * 26, segs=5)
            else:
                for s in (-1, 1):                              # en la fachada, solo los codales de las esquinas
                    put(fr, (s * (half - 14), wall - 96), (s * (half - 64), wall - 14), 16, 8, bow=(fr.v - fr.u * s) * 5, segs=4)
            if gable:
                for deg in (24, 57, 90, 123, 156):             # abanico desde el centro de la carrera
                    a = math.radians(deg)
                    d = np.array([math.cos(a), math.sin(a)])
                    t = next(t for t in range(20, 900, 4) if wall + 10 + d[1] * t > lean(d[0] * t))
                    put(fr, (d[0] * 26, wall + 10 + d[1] * 26), (d[0] * t, wall + 10 + d[1] * t), 17, 8, segs=2)
                k.lathe("WoodDark", [(30, -4), (30, 7), (26, 10), (0, 11)], 12, fr.p(0, wall + 10, 0), axis=fr.n, until=1, grain=True, crease=40)


class Covers:
    """Todas las buhardillas a la vez, para quitar las tejas que tapan."""

    def __init__(self, dormers):
        self.dormers = dormers

    def covers(self, x, d, side):
        return any(q.covers(x, d, side) for q in self.dormers)


def house(name, lod=0):
    v = HOUSES[name]
    (width, depth), seed = v["size"], v["seed"]
    k = sk.Scenery(seed, lod)
    hx, hy = width / 2 - INSET, depth / 2 - INSET
    faces = [(Frame((0, -hy, 0), X, Z), hx), (Frame((hx, 0, 0), Y, Z), hy), (Frame((0, hy, 0), -X, Z), hx), (Frame((-hx, 0, 0), -Y, Z), hy)]
    roof = Roof(width, depth, v["wall"], v["pitch"], *v["tile"])
    door_u = v["door"]
    k.rng.seed(seed + 1)
    plinth(k, faces, door_u, BASE)
    plaster(k, *faces[0], lambda u: roof.under(u, hy) - 5, 12, 3)
    plaster(k, *faces[2], lambda u: roof.under(-u, hy) - 5, 10, 3)
    for f, sx in ((1, 1), (3, -1)):
        plaster(k, *faces[f], lambda u: roof.under(sx * hx, u), 12, 5)
    k.rng.seed(seed + 2)
    holes = {f: [hole(*w[1:7]) for w in v["windows"] if w[0] == f] for f in range(4)}
    holes[0].append((door_u - 90, door_u + 90, 0, 250))
    timbers(k, faces, roof, v["frame"], door_u, holes)
    door(k, faces[0][0], door_u)
    for i, (f, u, z, w, h, shutters, flowers, bars) in enumerate(v["windows"]):
        k.rng.seed(seed + 10 + i)
        window(k, faces[f][0], u, z, w, h, shutters=shutters, flowers=flowers, bars=bars, small=w < 60)
    dormers = [Dormer(roof, **q) for q in v["dormers"]]
    k.rng.seed(seed + 3)
    roofing(k, roof, Covers(dormers) if dormers else None)
    k.rng.seed(seed + 4)
    for q in dormers:
        q.build(k)
        if q.half > 100:                                       # frontón: codales curvos y carrera, como el resto de la casa
            fr = Frame((q.x, q.face, 0), X, Z)
            for s in (-1, 1):
                k.beam("WoodDark", [fr.p(s * (q.half - 12), q.base + 6, 0), fr.p(s * 34, q.top - 34, 0)], fr.n, 16, 8, back=3, segs=5,
                       bow=(fr.v + fr.u * s) * 16)
    k.rng.seed(seed + 5)
    chimney(k, roof, v["chimney"][0] * width, v["chimney"][1] * depth)
    k.warp(2.2)
    k.co = [p * (-1.0, -1.0, 1.0) for p in k.co]
    k.no = [n * (-1.0, -1.0, 1.0) for n in k.no]
    k.bake(reach=85.0)
    return k


BUILDERS = {n: (lambda lod, n=n: house(n, lod)) for n in HOUSES}
SINKS = {n: (-31.0, -24.0) for n in HOUSES}
SHEETS = [{"name": "casa_" + n[-1].lower(), "items": [(n, (0, 0, 0), 0, 1)], "figure": (-40 if n.endswith("B") else 60, 400, 0),
           "cams": [(62, 5, 0.95), (150, 5, 0.95), (242, 5, 0.95), (330, 5, 0.95)], "size": (640, 560), "lens": 32} for n in HOUSES] + [
    {"name": "casas", "items": [("SM_HouseB", (980, 0, 0), 0, 1), ("SM_HouseC", (0, 0, 0), 0, 1), ("SM_HouseD", (-980, 0, 0), 0, 1)], "figure": (0, 420, 0),
     "cams": [(90, 3, 1.35)], "size": (1800, 640)}] + [
    {"name": "lod_casa_" + n[-1].lower(), "items": lods(n, 1000), "cams": [(25, 12, 1.5)], "size": (1600, 560)} for n in HOUSES]


def run(args, spec, repo, out_root, report, bld):
    sk.run(args, spec, repo, out_root, report, bld, BUDGET, BUILDERS, SHEETS, SINKS)
