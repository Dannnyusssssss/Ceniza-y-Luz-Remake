"""Santuario, pozo y puertas de Lumbre (SM_*, mallas fijas): columna, dintel, altar de la Hoja, cristales, pozo y portones.

- SM_SanctuaryColumn: bloque de 80 x 80 x 360, capitel hasta 385. SM_SanctuaryBeam: 1000 cm a lo largo de Y, de 385 a 430;
  descansa en dos columnas separadas 900 cm.
- SM_Altar: 200 x 200 x 110. Motivo propio, la «espiga de luz»: una hoja de almendra y tres trazos que se abren a cada lado.
  La piedra de arriba abraza la punta de la Hoja, que se clava en el centro.
- SM_CrystalA, SM_CrystalB: racimos de cristal sobre una peña.
- SM_Well (brocal, postes, tejadillo, torno y cubo) y SM_WellWater (el agua, aparte: otro material).
- SM_GatePlank, SM_GatePlankS, SM_GatePlankL: portones de 480, 300 y 640 cm, a lo largo de X.
"""

import math

import numpy as np

import scenery_kit as sk
from nature import tangents, unit
from scenery_kit import Scenery, block_planes, rock_planes
from village_house import ridge_caps
from village_kit import Frame, X, Y, Z

BUDGET = {"SM_SanctuaryColumn": (3000, 1000, 240), "SM_SanctuaryBeam": (4800, 1500, 300), "SM_Altar": (4200, 1300, 300),
          "SM_CrystalA": (1300, 420, 260), "SM_CrystalB": (1300, 420, 260), "SM_Well": (5000, 1300, 420), "SM_WellWater": (40,),
          "SM_GatePlank": (3200, 1000, 300), "SM_GatePlankS": (3000, 900, 300), "SM_GatePlankL": (3400, 1100, 300)}


# ---------------------------------------------------------------------------
# Piezas talladas
# ---------------------------------------------------------------------------

def plate(k, slot, fr, poly, d0, d1, bevel=1.2, until=1, **kw):
    """Placa de contorno convexo (en sentido antihorario) pegada al plano `fr`, de d0 a d1."""
    poly = np.array(poly, float)
    mid = poly.mean(axis=0)
    planes = [(np.array([0, 0, 1.0]), d1), (np.array([0, 0, -1.0]), -d0)]
    for p, q in zip(poly - mid, np.roll(poly - mid, -1, axis=0)):
        e = q - p
        n = unit(np.array([e[1], -e[0], 0.0]))
        planes.append((n, float(n[0] * p[0] + n[1] * p[1])))
    k.chisel(slot, planes, fr.p(mid[0], mid[1], 0), (fr.u, fr.v, fr.n), bevel=bevel, until=until, soft=0.05, **{"hide": -fr.n, **kw})


def spike(k, slot, fr, u, v, h, depth=4.0, until=1, tone=None):
    """La espiga de luz: hoja de almendra y tres trazos que se abren a cada lado."""
    w = 0.115 * h
    plate(k, slot, fr, [(u, v - 0.50 * h), (u + w, v - 0.12 * h), (u + 0.62 * w, v + 0.22 * h), (u, v + 0.50 * h), (u - 0.62 * w, v + 0.22 * h),
                        (u - w, v - 0.12 * h)], -2.0, depth, until=until, tone=tone)
    for s in (-1, 1):
        for at, length in ((0.10, 0.25), (-0.13, 0.33), (-0.36, 0.27)):
            a = np.array([u + s * 0.17 * h, v + at * h])
            d = np.array([s * math.sin(0.92), math.cos(0.92)])
            n = np.array([-d[1], d[0]]) * 0.036 * h
            b = a + d * length * h
            q = [a - n, a + (b - a) * 0.75 - n * 1.2, b, a + (b - a) * 0.75 + n * 1.2, a + n]
            area = sum(q[i][0] * q[(i + 1) % 5][1] - q[(i + 1) % 5][0] * q[i][1] for i in range(5))
            plate(k, slot, fr, q if area > 0 else q[::-1], -2.0, depth * 0.8, bevel=0.0, until=min(until, 1), tone=tone)


def post(half, z0, z1, r, corner=1.24, lean=0.012):
    """Tambor de columna: cuadrado con las cuatro esquinas achaflanadas."""
    planes = []
    for i in range(8):
        a = i * math.pi / 4
        n = np.array([math.cos(a), math.sin(a), r.uniform(-lean, lean)])
        planes.append((unit(n), half * (corner if i % 2 else 1.0)))
    return planes + [(Z, (z1 - z0) / 2), (-Z, (z1 - z0) / 2)]


def column(lod=0):
    k = Scenery(5100, lod)
    r = np.random.RandomState(5101)
    k.ashlar((0, 0, -1), (106, 106, 54), r, chips=3, chip=0.20, bevel=5.0, floor=-20.0)
    k.chisel("Stone", post(47, 24, 46, r), (0, 0, 35), bevel=4.5)
    levels = (44.0, 118.0, 196.0, 270.0, 340.0)
    for i, (z0, z1) in enumerate(zip(levels, levels[1:])):
        planes = post(40.5 - 0.5 * i, z0, z1, r)
        for _ in range((2, 1, 1, 2)[i]):                       # esquinas saltadas
            a = math.pi / 4 + math.pi / 2 * r.randint(4)
            n = unit(np.array([math.cos(a), math.sin(a), r.choice((-0.8, 0.8))]))
            planes.append((n, float(np.dot(np.abs(n), (30, 30, (z1 - z0) / 2)) - r.uniform(2, 9))))
        turn = math.radians(r.uniform(-1.6, 1.6))
        k.chisel("Stone", planes, (r.uniform(-1, 1), r.uniform(-1, 1), (z0 + z1) / 2),
                 [(math.cos(turn), math.sin(turn), 0), (-math.sin(turn), math.cos(turn), 0), Z], bevel=3.6, keep=10)
    k.chisel("Stone", post(44.5, 0, 13, r), (0, 0, 264), bevel=3.0, until=1)
    flare = []                                                 # capitel: se abre hacia arriba
    for i in range(8):
        a = i * math.pi / 4
        flare.append((unit(np.array([math.cos(a), math.sin(a), -0.52])), 41.5 if i % 2 == 0 else 49.0))
    k.chisel("Stone", flare + [(Z, 15.0), (-Z, 16.0)], (0, 0, 351), bevel=3.0)
    k.ashlar((0, 0, 374.5), (117, 117, 21), r, chips=3, chip=0.45, bevel=4.0)
    for i in range(4):                                         # espigas en las cuatro caras, a la altura de los ojos
        a = i * math.pi / 2
        n = np.array([math.cos(a), math.sin(a), 0.0])
        spike(k, "Stone", Frame(n * 40.0, np.cross(Z, n), Z), 0, 158, 58, depth=3.2)
    k.cushion((22, 26, 386), (34, 28), 7.0, 13)
    k.cushion((-34, -30, 386), (20, 24), 5.0, 14)
    k.creeper([(50, -26, 10), (46, -20, 46), (42, -6, 92), (41, 14, 130), (38, 32, 176), (24, 41, 220), (6, 42, 262)], 21, gap=8.0)
    k.creeper([(44, 10, 40), (38, 30, 70), (20, 41, 98), (-4, 41, 118), (-22, 41, 150)], 22, gap=8.0)
    k.ground_moss()
    k.bake(reach=60.0)
    k.co = [np.clip(p, (-55.0, -55.0, -99.0), (55.0, 55.0, 999.0)) if 0 < p[2] < 180 else p for p in k.co]
    return k


def beam(lod=0):
    """Dintel de piedra de una pieza, con canecillos de madera encima y enredadera que cuelga entre las columnas."""
    k = Scenery(5150, lod)
    r = np.random.RandomState(5151)
    planes = block_planes((62, 1000, 45), r, chips=7, chip=0.42, lean=0.006)
    k.chisel("Stone", planes, (0, 0, 407.5), bevel=4.5, keep=9)
    fr = {s: Frame((s * 31.0, 0, 0), Y * s, Z) for s in (-1, 1)}
    for s in (-1, 1):                                          # moldura y tres espigas por cara
        k.box("Stone", (s * 32.5, 0, 392.5), (7, 966, 9), bevel=2.0, jitter=0.6, until=1)
        spike(k, "Stone", fr[s], 0, 413, 28, depth=3.0, until=0)
    ys = np.linspace(-432, 432, 9)
    for i, y in enumerate(ys):                                 # canecillos: cruzan el dintel, con las puntas labradas
        half = 66 + r.uniform(-5, 6)
        top = 436 + r.uniform(-1.0, 1.0)
        turn = r.uniform(-0.03, 0.03)
        end = [(-Z + X * 0.8), (-Z - X * 0.8)]
        k.chisel("WoodDark", [(Y, 7.5), (-Y, 7.5), (Z, 7.0), (-Z, 9.0), (X, half), (-X, half), (unit(end[0]), 0.62 * half + 6.0),
                              (unit(end[1]), 0.62 * half + 6.0)], (0, y, top), [(1, turn, 0), (-turn, 1, 0), Z], bevel=1.8)
    for s in (-1, 1):                                          # dos largueros atados sobre los canecillos
        k.beam("WoodDark", [(s * 40, -478, 447), (s * 40, 478, 447)], Z, 9, 5, back=5, closed=True, segs=4, jitter=0.9, bow=(0, 0, -1.5))
    k.cushion((4, -330, 432), (22, 62), 6.0, 31)
    k.cushion((-6, 372, 432), (20, 46), 5.0, 32)
    k.creeper([(30, -480, 398), (34, -400, 420), (18, -330, 432), (-22, -250, 432), (-33, -180, 414), (-32, -90, 404)], 41, gap=8.0)
    k.creeper([(-20, 470, 431), (20, 400, 431), (33, 330, 414), (33, 240, 402), (30, 150, 418), (10, 80, 431)], 42, gap=8.0)
    drops = ((35, -372, 74), (36, -296, 46), (-36, -214, 88), (-36, -140, 52), (35, 300, 82), (36, 214, 50), (35, 176, 30), (-36, 420, 60),
             (-36, 352, 36), (35, -430, 34))
    for i, (x, y, fall) in enumerate(drops):                   # tallos que cuelgan por fuera del dintel
        s = np.sign(x)
        k.creeper([(x - s * 7, y, 430), (x, y + 2, 424), (x + s * 3, y + 5, 412 - 0.35 * fall), (x + s * 1, y + 1, 412 - 0.7 * fall),
                   (x + s * 2, y + 4, 412 - fall)], 60 + i, leaf=(9.0, 13.5), gap=6.5, hang=True)
    k.support = sk.Rest(-50, 50, -500, 500, 385.0)             # los capiteles
    k.bake(reach=60.0)
    return k


def altar(lod=0):
    """Pedestal cuadrado: zócalo, cuatro paneles con la espiga de luz, tapa labrada y la corona de piedra que sostiene la Hoja."""
    k = Scenery(5200, lod)
    r = np.random.RandomState(5201)
    k.box("Stone", (0, 0, 38), (166, 166, 130), bevel=0, tone=0.25, shade=0.62 if lod < 2 else 0.95, skip="zZ")
    for i, (sx, sy, wx, wy) in enumerate(((-1, -1, 0.56, 0.44), (1, -1, 0.44, 0.56), (1, 1, 0.56, 0.44), (-1, 1, 0.44, 0.56))):
        w = np.array([222 * wx - 1.5, 222 * wy - 1.5])         # molinete de cuatro sillares: zócalo
        k.ashlar((sx * (111 - w[0] / 2), sy * (111 - w[1] / 2), -3), (*w, 50), r, chips=2, chip=0.18, bevel=5.0, floor=-20.0)
    k.chisel("Stone", [(X, 100), (-X, 100), (Y, 100), (-Y, 100), (Z, 6), (-Z, 6)]
             + [(unit(np.array([a, b, 0.0])), 133) for a in (-1, 1) for b in (-1, 1)], (0, 0, 26), bevel=3.0)
    for sx in (-1, 1):
        for sy in (-1, 1):                                     # pilares de las esquinas
            k.ashlar((sx * 82, sy * 82, 58), (31, 31, 62), r, chips=1, chip=0.25, bevel=3.4)
    for i in range(4):
        a = i * math.pi / 2
        n = np.array([math.cos(a), math.sin(a), 0.0])
        fr = Frame(n * 86.0, np.cross(Z, n), Z)
        k.box("Stone", fr.p(0, 58, -2), (136, 62, 10), axes=(fr.u, fr.v, fr.n), bevel=2.0, jitter=0.6, skip="z", tone=0.62)
        for u in (-1, 1):                                      # marco del panel
            k.box("Stone", fr.p(u * 60, 58, 5), (9, 60, 8), axes=(fr.u, fr.v, fr.n), bevel=1.8, jitter=0.5, skip="z", until=1)
        spike(k, "Crystal", fr, 0, 57, 50, depth=5.6, until=2)
    planes = block_planes((221, 221, 24), r, chips=5, chip=0.7, lean=0.006)
    k.chisel("Stone", planes, (0, 0, 98), bevel=5.0, keep=6)
    k.chisel("Stone", [(unit(np.array([math.cos(i * math.pi / 4 + 0.3927), math.sin(i * math.pi / 4 + 0.3927), 0.45])), 52) for i in range(8)]
             + [(Z, 4), (-Z, 5)], (0, 0, 110), bevel=1.6, until=1)
    for i in range(8):                                         # surcos de luz sobre la tapa, del centro a los bordes
        a = i * math.pi / 4
        d = np.array([math.cos(a), math.sin(a), 0.0])
        fr = Frame((0, 0, 110), d, np.cross(Z, d))
        far = 94 if i % 2 == 0 else 112
        plate(k, "Crystal", fr, [(60, -2.4), (far - 7, -2.4), (far, 0), (far - 7, 2.4), (60, 2.4), (57, 0)], -3.0, 1.3, bevel=0.6)
    k.lathe("Crystal", [(0, 116.4), (17, 116.4)], 8, (0, 0, 0), tone=0.8, until=1)
    for i in range(6):                                         # corona partida: abraza la punta de la Hoja
        a = i * math.pi / 3 + 0.2
        h = (27, 19, 23, 17, 25, 20)[i]
        side = math.pi / 6 - 0.09
        planes = [(X, 33.0), (-X, -15.5), (np.array([-math.sin(side), math.cos(side), 0]), 0.0),
                  (np.array([-math.sin(side), -math.cos(side), 0]), 0.0), (unit(np.array([0.75, r.uniform(-0.2, 0.2), 1.0])), 0.6 * 24 + 0.8 * h),
                  (-Z, 2.0)]
        k.chisel("Stone", planes, (0, 0, 112), [(math.cos(a), math.sin(a), 0), (-math.sin(a), math.cos(a), 0), Z], bevel=1.8, until=1)
    k.cushion((82, -78, 111), (28, 30), 6.0, 51)
    k.cushion((-82, 84, 111), (30, 22), 5.0, 54)
    k.cushion((-20, -103, 23), (46, 8), 3.5, 53, until=0)
    k.cushion((103, 34, 23), (8, 40), 3.5, 52, until=0)
    k.ground_moss(high=24.0)
    k.bake(reach=60.0)
    return k


# ---------------------------------------------------------------------------
# Cristales
# ---------------------------------------------------------------------------

def gem(k, base, lean, heading, radius, height, r, sides=6, until=2):
    """Cristal: prisma que se afila apenas, con la punta tallada algo descentrada."""
    d = unit(np.array([math.sin(lean) * math.cos(heading), math.sin(lean) * math.sin(heading), math.cos(lean)]))
    u, v = tangents(d)
    turn = r.uniform(0, 6.28)
    peak = np.array([r.uniform(-0.25, 0.25) * radius, r.uniform(-0.25, 0.25) * radius, height])
    planes = [(-Z, 14.0)]
    for i in range(sides):
        a = turn + 2 * math.pi * i / sides + r.uniform(-0.16, 0.16)
        planes.append((unit(np.array([math.cos(a), math.sin(a), 0.07])), radius * r.uniform(0.86, 1.04)))
        n = unit(np.array([math.cos(a + 0.2), math.sin(a + 0.2), r.uniform(0.50, 0.78)]))
        planes.append((n, float(n @ peak)))
    k.chisel("Crystal", planes, base, (u, v, d), bevel=max(0.7, radius * 0.075), gem=True, until=until, floor=1e9, wear=1.0)


# Racimo: base (x, y), inclinación y rumbo (grados), radio y largo.
GEMS = {"SM_CrystalA": [((0, 0), 4, 40, 23, 166), ((24, 14), 19, 30, 15, 112), ((-24, 12), 23, 155, 14, 98), ((2, -26), 21, 268, 15, 88),
                        ((-14, -18), 34, 228, 9, 58), ((28, -12), 38, 335, 10, 62), ((-4, 28), 36, 98, 9, 52)],
        "SM_CrystalB": [((-6, 4), 16, 170, 20, 128), ((20, -8), 13, 340, 17, 142), ((4, 26), 27, 80, 13, 86), ((-28, -14), 36, 205, 12, 84),
                        ((40, 8), 40, 12, 11, 70), ((8, -26), 33, 290, 11, 66), ((-24, 24), 41, 130, 8, 50)]}


def crystal(name, lod=0):
    k = Scenery(5300 if name.endswith("A") else 5340, lod)
    r = np.random.RandomState(5301 if name.endswith("A") else 5341)
    wide = 1.0 if name.endswith("A") else 1.16
    k.chisel("Stone", rock_planes((56 * wide, 50, 34), r, 15) + [(-Z, 24.0)], (0, 0, -3), bevel=3.0, floor=-16.0)
    k.chisel("Stone", rock_planes((27, 22, 19), r, 12), (46 * wide, -26, 0), bevel=2.4, floor=-8.0, until=1)
    k.chisel("Stone", rock_planes((22, 26, 16), r, 12), (-46 * wide, 24, -1), bevel=2.4, floor=-8.0, until=1)
    for (x, y), lean, heading, radius, length in GEMS[name]:
        gem(k, (x, y, 16), math.radians(lean), math.radians(heading), radius, length - 16, r)
    k.cushion((-34 * wide, -12, 22), (20, 20), 5.0, 71, drop=16.0)
    k.cushion((30 * wide, 24, 22), (18, 16), 5.0, 72, drop=16.0)
    k.ground_moss(high=16.0)
    k.bake(reach=45.0)
    return k


# ---------------------------------------------------------------------------
# Pozo
# ---------------------------------------------------------------------------

def well(lod=0):
    k = Scenery(5400, lod)
    r = np.random.RandomState(5401)
    for i in range(4):                                         # grada cuadrada: cubre el bloque hasta las esquinas
        a = i * math.pi / 2
        ax = [(math.cos(a), math.sin(a), 0), (-math.sin(a), math.cos(a), 0), Z]
        k.ashlar(np.array([[-28, -70, 0]]) @ np.array(ax) + (0, 0, -7), (134, 50, 48), r, axes=ax, chips=2, chip=0.16, bevel=4.5, floor=-20.0)
    n = 11
    for row, (z0, z1, outer, inner) in enumerate(((14, 53, 90, 60), (53, 90, 88, 61), (89, 111, 95, 56))):
        for i in range(n):
            a = 2 * math.pi * (i + 0.5 * (row % 2)) / n
            half = math.pi / n - 0.2 / 75
            planes = [(unit(np.array([1.0, r.uniform(-0.04, 0.04), r.uniform(-0.03, 0.03)])), outer * r.uniform(0.985, 1.01)), (-X, -inner),
                      (np.array([-math.sin(half), math.cos(half), 0]), -0.5), (np.array([-math.sin(half), -math.cos(half), 0]), -0.5),
                      (unit(Z + X * r.uniform(-0.03, 0.03)), (z1 - z0) / 2 + 0.4), (-Z, (z1 - z0) / 2 + 0.4)]
            if r.rand() < 0.4:
                planes.append((unit(np.array([1.0, r.choice((-0.8, 0.8)), r.uniform(0.3, 0.9)])),
                               float(unit(np.array([1.0, 0.8, 0.6])) @ (outer, outer * math.tan(half), 16)) - 5))
            k.chisel("Stone", planes, (0, 0, (z0 + z1) / 2), [(math.cos(a), math.sin(a), 0), (-math.sin(a), math.cos(a), 0), Z],
                     bevel=3.4, until=1)
    if lod == 2:                                               # lejos: el brocal de una pieza
        k.lathe("Stone", [(88, 10), (88, 90), (95, 90), (95, 110), (57, 110), (57, 60)], 11, (0, 0, 0), reduce=False, facet=True, shade=0.85)
    for s in (-1, 1):                                          # postes: empotrados en el brocal
        y = s * 75
        k.beam("WoodDark", [(0, y, 40), (0, y, 292)], X, 17, 8.5, back=8.5, closed=True, bevel=2.6, segs=3)
        k.beam("WoodDark", [(-74, y, 236), (74, y, 236)], Z, 13, 7, back=7, closed=True, bevel=2.2, segs=2)
        for t in (-1, 1):                                      # tornapuntas y pares
            k.beam("WoodDark", [(0, y, 192), (t * 44, y, 233)], (0, s, 0), 10, 5, back=5, closed=True, segs=3, bow=(0, 0, -4.0), until=1)
            k.beam("WoodDark", [(t * 2, y, 294), (t * 88, y, 233)], (0, s, 0), 11, 5, back=5, closed=True, segs=2)
    k.beam("WoodDark", [(0, -114, 290), (0, 114, 290)], Z, 13, 6, back=8, closed=True, bevel=2.2, segs=3)
    for t in (-1, 1):
        k.beam("WoodDark", [(t * 70, -112, 246), (t * 70, 112, 246)], Z, 10, 5, back=5, closed=True, bevel=2.0, segs=3)
    ridge, run, drop, half = 304.0, 96.0, 68.0, 122.0
    length = math.hypot(run, drop)
    for t in (-1, 1):                                          # tejadillo: tablero, tejas y tapajuntas
        down = np.array([t * run, 0, -drop]) / length
        n_up = np.array([t * drop, 0, run]) / length
        at = lambda d, y, off=0.0: np.array([0, y, ridge]) + down * d + n_up * off
        k.sheet("WoodDark", [[at(0, -half, -4), at(length, -half, -4)], [at(0, half, -4), at(length, half, -4)]], -n_up, tones=0.5, shade=0.85)
        k.sheet("Roof", [[at(0, -half), at(length, -half)], [at(0, half), at(length, half)]], n_up, tones=0.35, shade=0.7 if lod < 2 else 1.0)
        rows = 3
        for row in range(rows - 1, -1, -1):
            cuts = np.linspace(-half, half, 7) + (0 if row % 2 else 18)
            cuts = [-half - 1] + [q for q in cuts if -half + 8 < q < half - 8] + [half + 1]
            for y0, y1 in zip(cuts, cuts[1:]):
                p = at(max(row * length / rows - 7, 1), (y0 + y1) / 2, 1.5)
                low = at((row + 1) * length / rows + 5, (y0 + y1) / 2, 7.0)
                k.tile(p, Y, low - p, y1 - y0 - 1.0, float(np.linalg.norm(low - p)), lift=(0.0, 0.0))
        for s in (-1, 1):
            k.beam("WoodDark", [at(0, s * half, -1), at(length + 5, s * half, -1)], (0, s, 0), 14, 4, back=4, closed=True, segs=2)
        k.beam("WoodDark", [at(length - 1, -half, -4), at(length - 1, half, -4)], down, 9, 3, back=3, closed=True, segs=3, until=1)
    ridge_caps(k, [(0, y, ridge + 5) for y in np.linspace(-half - 3, half + 3, 5)], 15.0, 36.0)
    # Torno por encima de la cabeza, con la cuerda enrollada, manivela y cubo.
    k.lathe("WoodDark", [(4.5, -100), (4.5, 104)], 8, (0, 0, 200), axis=Y, tone=0.3, grain=True)
    turns = [(-36, 11.5), (-32, 11.5), (-32, 9.0)] + [q for i in range(12) for q in ((-30 + i * 5, 10.2), (-27.5 + i * 5, 12.4))] + [(30, 9.0), (32, 11.5), (36, 11.5)]
    if lod:
        turns = [(-36, 11.5), (36, 11.5)]
    k.lathe("WoodDark", [(0, -36)] + [(q, y) for y, q in turns] + [(0, 36)], 9, (0, 0, 200), axis=Y, tone=0.98, wear=0.5, crease=70)
    k.beam("WoodDark", [(0, 99, 200), (24, 99, 214)], Y, 7, 3, back=3, closed=True, segs=1, until=1)
    k.lathe("WoodDark", [(2.6, -2), (3.4, 6), (3.0, 20), (0, 21)], 7, (22, 100, 213), axis=Y, until=1)
    rope = [(11.5, 4, 200), (12, 4, 186), (11.6, 3, 172), (12, 3, 157)]
    k.tube("WoodDark", rope, 1.7, sides=6, tone=1.0, wear=0.3, until=1)
    top = 142.0
    arch = [(12 + 17.5 * math.cos(a), 3, top - 3 + 20 * math.sin(a)) for a in np.linspace(0, math.pi, 8)]
    k.tube("WoodDark", arch, 1.3, sides=5, tone=0.0, shade=0.8, until=1)
    if lod == 2:                                               # lejos, la cuerda y el cubo cuelgan de una sola varilla
        k.beam("WoodDark", [(12, 3, top - 34), (10, 3, 200)], X, 3, 1.5, back=1.5, closed=True, tone=1.0)
    k.lathe("WoodDark", [(0, top - 32), (14.5, top - 32), (18.5, top), (16.5, top), (13.5, top - 26), (0, top - 26)], 11, (12, 3, 0), tone=0.85,
            crease=40, grain=True, wear=(0, 0.3, 0.6, 0.6, 0, 0))
    for z in (top - 26, top - 8):
        rad = 14.5 + 4.0 * (z - top + 32) / 32
        k.lathe("WoodDark", [(rad + 0.1, z), (rad + 1.3, z + 0.4), (rad + 1.8, z + 4.0), (rad + 0.6, z + 4.6)], 11, (12, 3, 0), tone=0.0, shade=0.75, until=0)
    k.cushion((-64, 44, 112), (18, 22), 4.0, 81)
    k.cushion((-86, -84, 18), (26, 22), 4.0, 82)
    k.cushion((84, 82, 18), (22, 26), 4.0, 83)
    k.ground_moss(high=20.0)
    k.bake(reach=60.0)
    return k


def well_water(lod=0):
    """Espejo de agua dentro del brocal."""
    k = Scenery(5450, lod)
    k.seed()
    ring = [(63.0 * math.cos(a), 63.0 * math.sin(a), 62.0) for a in np.linspace(0, 2 * math.pi, 17)[:-1]]
    k.put("Water", ring + [(0, 0, 62.0)], [Z] * 17, [(p[0] / 100, p[1] / 100) for p in ring] + [(0, 0)],
          [(i, (i + 1) % 16, 16) for i in range(16)], 0.5, 0.0, [0.6] * 16 + [0.85])
    k.free = True
    return k


# ---------------------------------------------------------------------------
# Portones
# ---------------------------------------------------------------------------

def gate(width, seed, lod=0):
    """Portón de dos hojas de tablones con herrajes, igual por las dos caras. El arco de arriba es de una hoja a la otra."""
    k = Scenery(seed, lod)
    r = np.random.RandomState(seed + 1)
    half = width / 2 + 2.0
    rise = 34.0
    top = lambda x: 250.0 + rise * (1 - (x / half) ** 2)
    fr = {s: Frame((0, 0, 0), -X * s, Z) for s in (-1, 1)}     # las dos caras: normal -Y y +Y
    for leaf in (-1, 1):
        x0, x1 = (1.0, half) if leaf > 0 else (-half, -1.0)
        n = max(4, int(round((x1 - x0) / 36.0)))
        cuts = np.linspace(x0, x1, n + 1)
        cuts[1:-1] += r.uniform(-3, 3, n - 1)
        for a, b in zip(cuts, cuts[1:]):                       # tablones, con la punta cortada según el arco
            face = Frame((0, 0, 0), X, Z)
            d = r.uniform(3.4, 5.0)
            plate(k, "Wood", face, [(a + 0.5, -20 + r.uniform(-3, 0)), (b - 0.5, -20 + r.uniform(-3, 0)), (b - 0.5, top(b) + 2), (a + 0.5, top(a) + 2)],
                  -d, d, bevel=1.7, until=1, hide=None)
        w = x1 - x0
        edge = np.linspace(x0, x1, 5)                          # tablero de detrás: cierra las juntas y es lo que queda lejos
        plate(k, "Wood", Frame((0, 0, 0), X, Z), [(x0, -19), (x1, -19)] + [(x, top(x) - 1) for x in edge[::-1]],
              *((-2.4, 2.4) if lod < 2 else (-4.5, 4.5)), bevel=0.0, tone=0.12 if lod < 2 else 0.5, until=2, hide=None)
        for s in (-1, 1):
            f = fr[s]
            flip = -s                                          # u de la cara respecto a x
            P = lambda x, z, d=4.0: f.p(x * flip, z, d)
            for x in (x0 + leaf * 0 + 8.5, x1 - 8.5):          # montantes
                k.beam("WoodDark", [P(x, -22), P(x, top(x) - 4)], f.n, 17, 7, back=4.4, bevel=2.4)
            for z in (22, 128):
                k.beam("WoodDark", [P(x0 + 3, z), P(x1 - 3, z)], f.n, 17, 6, back=1, bevel=2.2, segs=2, until=1 if z > 100 else 2)
            xs = np.linspace(x0 + 1, x1 - 1, 5)
            k.beam("WoodDark", [P(x, top(x) - 4) for x in xs], f.n, 20, 8.5, back=4.4, bevel=2.6)
            hinge = x1 if leaf > 0 else x0                     # tornapunta desde el quicio
            inner = x0 if leaf > 0 else x1
            k.beam("WoodDark", [P(hinge - leaf * 16, 34), P(inner + leaf * 18, 118)], f.n, 14, 5, back=1, segs=3, bow=(0, 0, 5.0), until=1)
            for z in (74, 196):                                # bisagras de hierro con punta
                reach = 0.70 * w
                a, b = hinge - leaf * 2, hinge - leaf * reach
                q = [(a, z - 5), (b, z - 3.2), (b - leaf * 9, z), (b, z + 3.2), (a, z + 5)]
                q = [(x * flip, y) for x, y in q]
                area = sum(q[i][0] * q[(i + 1) % 5][1] - q[(i + 1) % 5][0] * q[i][1] for i in range(5))
                plate(k, "Metal", f, q if area > 0 else q[::-1], 4.0, 8.0, bevel=0.9, tone=0.15, until=1)
                for t in (0.12, 0.50):                         # clavos
                    x = hinge - leaf * (2 + t * w)
                    k.lathe("Metal", [(2.6, 0), (2.4, 1.4), (0, 2.6)], 6, P(x, z, 7.8), axis=f.n, tone=0.45, until=0)
            ring = [P(inner + leaf * (24 + 7.5 * math.sin(a)), 104 + 7.5 * math.cos(a), 11.5 + 1.0 * math.cos(a)) for a in
                    np.linspace(0, 2 * math.pi, 11)[:-1]]
            k.tube("Metal", ring, 1.5, sides=5, ring=True, until=0, tone=0.35)
            k.box("Metal", P(inner + leaf * 24, 112, 7), (9, 12, 9), axes=(f.u, f.v, f.n), bevel=1.6, skip="z", until=1, tone=0.2)
    for s in (-1, 1):                                          # placa central con la espiga de luz, partida entre las dos hojas
        f = fr[s]
        for leaf in (-1, 1):
            u = leaf
            q = [(u * 0.8, 126), (u * 22, 138), (u * 28, 162), (u * 19, 190), (u * 0.8, 204)]
            plate(k, "Metal", f, q if leaf > 0 else q[::-1], 3.0, 13.5, bevel=1.4, tone=0.55, until=2)
        spike(k, "Metal", Frame(f.p(0, 0, 12.5), f.u, f.v), 0, 164, 46, depth=3.4, tone=1.0)
    k.bake(reach=40.0)
    return k


BUILDERS = {"SM_SanctuaryColumn": column, "SM_SanctuaryBeam": beam, "SM_Altar": altar,
            "SM_CrystalA": lambda lod: crystal("SM_CrystalA", lod), "SM_CrystalB": lambda lod: crystal("SM_CrystalB", lod),
            "SM_Well": well, "SM_WellWater": well_water, "SM_GatePlank": lambda lod: gate(480, 5500, lod),
            "SM_GatePlankS": lambda lod: gate(300, 5520, lod), "SM_GatePlankL": lambda lod: gate(640, 5540, lod)}
SINKS = {"SM_SanctuaryBeam": None, "SM_WellWater": None, "SM_CrystalA": (-34.0, -14.0), "SM_CrystalB": (-34.0, -14.0),
         "SM_GatePlank": (-26.0, -18.0), "SM_GatePlankS": (-26.0, -18.0), "SM_GatePlankL": (-26.0, -18.0)}
LIMITS = {"SM_SanctuaryColumn": (40, 40), "SM_Altar": (100, 100), "SM_Well": (90, 90)}


def lods(name, gap, axis=1, count=3):
    return [(name + (f"_LOD{i}" if i else ""), tuple((i - (count - 1) / 2) * gap if a == axis else 0 for a in range(3)), 0, 1.0) for i in range(count)]


SHEETS = [
    {"name": "columna", "items": [("SM_SanctuaryColumn", (0, 0, 0), 0, 1)], "figure": (0, 110, 0), "cams": [(150, 6, 1), (60, 10, 1), (-60, 4, 1)]},
    {"name": "altar", "items": [("SM_Altar", (0, 0, 0), 0, 1)], "figure": (0, 170, 0), "cams": [(150, 12, 1), (110, 30, 1.2), (-50, 8, 1.1)]},
    {"name": "cristales", "items": [("SM_CrystalA", (0, -90, 0), 0, 1), ("SM_CrystalB", (0, 90, 0), 0, 1)], "figure": (20, 0, 0),
     "cams": [(180, 8, 1), (120, 14, 1), (20, 6, 1)]},
    {"name": "santuario", "items": [("SM_SanctuaryColumn", (-450 + 900 * (i % 2), -450 + 900 * (i // 2), 0), 90 * i, 1) for i in range(4)]
     + [("SM_SanctuaryBeam", (-450, 0, 0), 0, 1), ("SM_SanctuaryBeam", (450, 0, 0), 180, 1), ("SM_Altar", (50, 0, 0), 0, 1),
        ("SM_CrystalA", (550, -550, 0), 0, 1), ("SM_CrystalB", (550, 550, 0), 0, 1)], "figure": (-300, 60, 0),
     "cams": [(155, 9, 1.35), (215, 5, 1.5)], "size": (960, 640)},
    {"name": "dintel", "items": [("SM_SanctuaryBeam", (0, 0, 0), 0, 1), ("SM_SanctuaryColumn", (0, 450, 0), 0, 1),
                                 ("SM_SanctuaryColumn", (0, -450, 0), 90, 1)], "figure": (60, 200, 0), "cams": [(170, 3, 1.6), (15, -4, 1.7)],
     "size": (960, 520)},
    {"name": "pozo", "items": [("SM_Well", (0, 0, 0), 0, 1), ("SM_WellWater", (0, 0, 0), 0, 1)], "figure": (-70, 170, 0),
     "cams": [(155, 10, 1.05), (100, 26, 1.1), (-40, 4, 1.1)]},
    {"name": "portones", "items": [("SM_GatePlank", (0, 0, 0), 0, 1), ("SM_GatePlankS", (430, 0, 0), 0, 1), ("SM_GatePlankL", (-600, 0, 0), 0, 1)],
     "figure": (40, 90, 0), "cams": [(80, 6, 1.5)], "size": (1700, 560)},
    {"name": "porton", "items": [("SM_GatePlank", (0, 0, 0), 0, 1)], "figure": (160, 70, 0), "cams": [(75, 4, 1.25), (-60, 8, 1.2)], "size": (800, 640)},
    {"name": "lod_santuario", "items": lods("SM_SanctuaryColumn", 220) + [(n, (300, y, 0), a, s) for n, (_x, y, _z), a, s in lods("SM_Altar", 330)],
     "cams": [(170, 8, 1.2)], "size": (1500, 640)},
    {"name": "lod_pozo", "items": lods("SM_Well", 330) + [(n, (300, y, 0), a, s) for n, (_x, y, _z), a, s in lods("SM_CrystalA", 260)],
     "cams": [(170, 8, 1.2)], "size": (1500, 640)},
]


def run(args, spec, repo, out_root, report, bld):
    sk.run(args, spec, repo, out_root, report, bld, BUDGET, BUILDERS, SHEETS, SINKS, LIMITS)
