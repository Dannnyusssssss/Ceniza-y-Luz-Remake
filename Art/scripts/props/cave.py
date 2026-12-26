"""Cueva de Prisma: paredes y techo modulares, columnas, estalactitas, borde de grieta, prisma de puzzle, cristales, barrera y puerta de sombra.

Mallas fijas que se repiten por instancias, sin texturas. El importador invierte el eje Y: lo que aquí mira a -Y, en Unreal mira a +Y.

- SM_CaveWallA, SM_CaveWallB: tramos de 400 x 1 440 a lo largo de X. El origen está en la línea de la pared y el interior queda hacia +Y
  (en Unreal). Las peñas de los extremos se meten en el tramo vecino: no hay junta que casar.
- SM_CaveWallCorner: rincón (el interior, hacia +X +Y); ocupa 200 cm de cada pared. SM_CaveWallEnd: remate suelto, visible por todos lados.
- SM_CaveWallC (planchas diagonales y hendiduras) y SM_CaveWallD (contrafuerte con repisas): se alternan con A y B y rompen sus hiladas.
  SM_CaveBoulder: rocas para el pie del muro.
- SM_CaveFloorSlabA, SM_CaveFloorSlabB, SM_CaveFloorSlabC: corros de losas gastadas; giran en cualquier ángulo y se pueden solapar.
- SM_CaveRidge: muro bajo de 400 x 120 x 300 entre salas, de dos caras.
- SM_CaveArch: dos tramos (800) con una boca de 640 x 400 y un túnel ciego detrás.
- SM_CaveCeilingA, SM_CaveCeilingB: losetas de 800 x 800 con el origen en el plano del techo; giran de 90 en 90.
- SM_StalactitesA, SM_StalactitesB: origen arriba. SM_CaveColumn: del suelo al techo de 1 400. SM_StalagmitesA, SM_StalagmitesB.
- SM_CrackEdgeA, SM_CrackEdgeB (200 a lo largo de X) y SM_CrackCorner: como la orilla de la Ciénaga, con el vacío hacia +Y.
- SM_PuzzlePrism: sale del fondo del foso; lleva los símbolos de la antorcha (swamp.py) a la misma altura.
- SM_CaveCrystalS, SM_CaveCrystalM, SM_CaveCrystalL: racimos; `Glow` es lo que brilla siempre.
- SM_CrystalBarrier (640 x 300) y sus ocho trozos SM_CrystalBarrierP1 a P8, con el origen en el centro de cada uno.
- SM_ShadowGate: velo de sombra de 600 x 300 con un sello (aro y barra), para el paso que no se abre.
"""

import math

import numpy as np

import scenery_kit as sk
import swamp
import zone_kit as zk
from nature import smooth, tangents, unit
from sanctuary import plate, post
from village_kit import Frame, X, Y, Z
from zone_kit import Wild, far

BUDGET = {"SM_CaveWallA": (2000, 500), "SM_CaveWallB": (2100, 600), "SM_CaveWallC": (2100, 640), "SM_CaveWallD": (2300, 680), "SM_CaveBoulder": (1000, 280),
          "SM_CaveFloorSlabA": (800, 220), "SM_CaveFloorSlabB": (420, 110), "SM_CaveFloorSlabC": (400, 110), "SM_CaveWallCorner": (2400, 620), "SM_CaveWallEnd": (1800, 420), "SM_CaveArch": (3800, 1000), "SM_CaveRidge": (1700, 400),
          "SM_CaveCeilingA": (1400, 380), "SM_CaveCeilingB": (1400, 380), "SM_CaveColumn": (2000, 520), "SM_StalagmitesA": (1200,),
          "SM_StalagmitesB": (1000,), "SM_StalactitesA": (1000,), "SM_StalactitesB": (1100,), "SM_CrackEdgeA": (1200, 320),
          "SM_CrackEdgeB": (1600, 480), "SM_CrackCorner": (1650, 440), "SM_PuzzlePrism": (2700, 700), "SM_CaveCrystalS": (640,), "SM_CaveCrystalM": (1100, 380),
          "SM_CaveCrystalL": (1400, 460), "SM_CrystalBarrier": (2000, 700), **{f"SM_CrystalBarrierP{i}": (520,) for i in range(1, 9)}, "SM_ShadowGate": (2700, 760)}
HEIGHT = 1400.0                         # del suelo al plano del techo
CLEAR = 1200.0                          # nada cuelga por debajo de esta altura
DEEP = -440.0                           # hasta dónde bajan las paredes de las grietas


# ---------------------------------------------------------------------------
# Paredes
# ---------------------------------------------------------------------------

# Hiladas de peñas: de z0 a z1, cuánto pueden entrar en la sala (cm) y bisel.
ROWS = [(-70, 200, 38, 5.0), (150, 480, 28, 5.5), (420, 780, 46, 6.0), (720, 1090, 64, 6.5), (1020, 1450, 105, 7.0)]


def cliff(k, r, frame, x0, x1, rows=ROWS, spread=36.0, wide=205.0, cuts=(), tones=(0.30, 0.75)):
    """Peñasco: hiladas de peñas grandes, trabadas, a lo largo del eje u de `frame` (n mira a la sala)."""
    for i, (z0, z1, reach, bevel) in enumerate(rows):
        n = max(1, int(round((x1 - x0) / wide + (0.5 if i % 2 else 0.0))))
        joints = np.linspace(x0, x1, n + 1)
        joints[1:-1] += r.uniform(-spread, spread, n - 1)
        for a, b in zip(joints, joints[1:]):
            mid = (a + b) / 2
            high = (z1 - z0) * r.uniform(0.54, 0.62)
            reach_i = reach * r.uniform(0.45, 1.0)
            center = frame.p(mid, (z0 + z1) / 2 + r.uniform(-18, 18), 0) - frame.n * 62.0
            axes_radii = np.abs(frame.u) * (b - a) * 0.64 + np.abs(frame.n) * (62.0 + reach_i) * 1.12 + Z * high
            k.crag(center, axes_radii, r, 15, lean=0.13, bevel=bevel, tone=r.uniform(*tones), flat=0.84, rough=0.17, hide=-frame.n,
                   cuts=[(frame.n, frame.p(0, 0, reach)), (-frame.n, frame.p(0, 0, -80.0)), *cuts], wear=0.75)


def backing(k, frame, xs, zs, depth=-42.0, shade=0.55, tone=0.12):
    """Fondo de las juntas, liso en los bordes para que siga en el tramo vecino."""
    xs, zs = np.array(xs, float), np.array(zs, float)
    keep = lambda q: q if k.lod == 0 else q[[0, *range(1, len(q) - 1, 2), len(q) - 1]] if k.lod == 1 else q[[0, len(q) - 1]]
    if k.lod == 2:
        zs = zs[[0, len(zs) // 2, len(zs) - 1]]
    else:
        zs = keep(zs)
    xs = keep(xs)
    wave = lambda x, z: 16.0 * math.sin(math.pi * (x - xs[0]) / (xs[-1] - xs[0])) * math.sin(x / 41.0 + z / 97.0)
    k.skin("Stone", [[frame.p(x, z, depth + wave(x, z)) for z in zs] for x in xs], frame.n, tone, shade)


INNER = Frame((0, 0, 0), X, Z)          # normal -Y: hacia la sala
ROOM = [(0, 1, 0), (0, 1, 0.35), (0.45, 1, 0.1), (-0.45, 1, 0.1), (0, 1, -0.2)]  # desde dónde se ven las paredes
UP = [(0, 0, 1), (0.6, 0, 1), (-0.6, 0.2, 1), (0, -0.6, 1)]     # y el techo


def wall(kind, lod=0):
    name = "SM_CaveWall" + "AB"[kind]
    k = Wild(8700 + 40 * kind, lod)
    r = np.random.RandomState(8711 + 40 * kind)
    backing(k, INNER, np.linspace(-200, 200, 5), np.linspace(-70, 1450, 9))
    cliff(k, r, INNER, -200, 200)
    if kind == 0:                                              # derrumbe al pie
        for x, y, s in ((-120, -14, (58, 40, 52)), (-46, -26, (32, 26, 30)), (138, -18, (44, 32, 40))):
            k.crag((x, y, -4), s, r, 14, bevel=3.6, tone=r.uniform(0.4, 0.8), floor=-20.0)
    else:                                                      # vena de cristal en una repisa
        k.crag((96, -8, 300), (64, 44, 40), r, 14, bevel=4.2, tone=0.7)
        for x, z, lean, turn, rad, long in ((86, 318, 12, 200, 13, 92), (112, 316, 26, 330, 10, 66), (66, 312, 34, 215, 8, 52), (98, 314, 40, 265, 8, 46)):
            crystal(k, (x, -22, z), math.radians(lean), math.radians(turn), rad, long, r)
    k.ground_moss(low=-30.0, high=150.0, amount=0.5)
    k.bake(reach=130.0)
    return far(k, name, lambda lo: wall(kind, lo), looks=ROOM)


def sheet(k, r, poly, reach, bevel=6.0, tone=None, tilt=0.07, fold=None, chips=2, back=-80.0):
    """Plancha de roca pegada a la pared: contorno convexo en (x, z), cara inclinada, un quiebro a lo largo (`fold`) y esquinas saltadas."""
    poly = np.array(poly, float)
    mid = poly.mean(axis=0)
    span = np.ptp(poly, axis=0)
    planes = [(Y, -back), (-Z, mid[1] + 95.0)]
    t = r.uniform(-tilt, tilt, 2)
    planes.append((unit(np.array([t[0], -1.0, t[1]])), reach / math.hypot(1.0, *t)))
    side = fold if fold is not None else r.choice([-1.0, 1.0])
    along = unit(poly[2] - poly[0])
    n = np.array([along[1], -along[0]]) * side                 # quiebro paralelo al largo de la plancha
    n3 = unit(np.array([n[0] * 0.62, -1.0, n[1] * 0.62 + r.uniform(-0.08, 0.08)]))
    planes.append((n3, float(n3 @ np.array([n[0] * span[0] * r.uniform(0.02, 0.16), -reach, 0.0]))))
    for p, q in zip(poly - mid, np.roll(poly - mid, -1, axis=0)):
        e = q - p
        n = unit(np.array([e[1], -r.uniform(0.10, 0.34) * np.linalg.norm(e), -e[0]]))
        planes.append((n, float(n @ np.array([p[0], -reach * 0.35, p[1]]))))
    for _ in range(chips):
        p = (poly - mid)[r.randint(len(poly))]
        n = unit(np.array([p[0] / span[0] * 2, -r.uniform(0.5, 1.1), p[1] / span[1] * 2]))
        planes.append((n, float(n @ np.array([p[0], -reach, p[1]])) - r.uniform(14, 34)))
    k.chisel("Stone", planes, (mid[0], 0, mid[1]), bevel=k.edge(bevel), tone=tone, wear=0.75, hide=Y)


def stave(a, b, w0, w1, r):
    """Contorno de una plancha larga de `a` a `b`, con las puntas partidas al sesgo."""
    a, b = np.array(a, float), np.array(b, float)
    d = unit(b - a)
    n = np.array([d[1], -d[0]])
    s0, s1 = r.uniform(-0.7, 0.7) * w0, r.uniform(-0.8, 0.8) * w1
    return [a - n * w0 - d * s0, a + n * w0 + d * s0, b + n * w1 - d * abs(s1), b + n * w1 * 0.1 + d * w1 * 0.55, b - n * w1 + d * min(s1, 0)]


# Planchas de la pared C: de dónde a dónde (x, z), media anchura abajo y arriba, saliente y tono.
STAVES = [((-172, -90), (-92, 610), 74, 58, 26, 0.36), ((112, -90), (212, 700), 60, 66, 20, 0.62), ((-32, -90), (22, 430), 60, 82, 52, 0.72), ((66, 330), (176, 1010), 62, 76, 66, 0.44),
          ((-70, 520), (52, 1190), 52, 70, 34, 0.30), ((-186, 500), (-116, 1130), 66, 92, 82, 0.66), ((170, 900), (232, 1470), 82, 70, 112, 0.56), ((48, 1090), (92, 1470), 72, 84, 74, 0.38),
          ((-98, 1010), (-30, 1470), 60, 74, 128, 0.52), ((-214, 1080), (-190, 1470), 66, 60, 70, 0.34)]


def wall_slant(lod=0):
    """Tramo C: planchas enormes, casi de pie y todas vencidas hacia el mismo lado, con hendiduras hondas entre ellas."""
    k = Wild(8860, lod)
    r = np.random.RandomState(8866)
    backing(k, INNER, np.linspace(-200, 200, 5), np.linspace(-70, 1450, 9), shade=0.42, tone=0.05)
    for a, b, w0, w1, reach, tone in STAVES:
        sheet(k, r, stave(a, b, w0, w1, r), reach, tone=tone, bevel=6.5)
    for poly, reach, tone in (([(18, 380), (70, 350), (96, 470), (40, 520)], 78, 0.8), ([(-150, 640), (-70, 600), (-60, 690), (-120, 740)], 56, 0.75),
                              ([(150, 640), (214, 620), (230, 720), (176, 770)], 50, 0.35)):  # cuñas atascadas en las hendiduras
        sheet(k, r, poly, reach, tone=tone, bevel=4.0, chips=1)
    for x, y, s in ((-78, -22, (44, 30, 54)), (70, -18, (30, 26, 34)), (176, -24, (52, 34, 40)), (-200, -20, (36, 28, 26))):
        k.crag((x, y, -4), s, r, 14, bevel=3.4, tone=r.uniform(0.4, 0.8), floor=-20.0)
    k.ground_moss(low=-30.0, high=150.0, amount=0.5)
    k.bake(reach=130.0)
    return far(k, "SM_CaveWallC", wall_slant, looks=ROOM)


# Contrafuerte de la pared D: contorno (x, z), saliente y tono. Donde el bloque de abajo sale más que el de encima queda una repisa.
STEPS = [([(-92, -90), (108, -90), (98, 232), (-78, 262)], 120, 0.60), ([(-112, 170), (22, 190), (34, 486), (-96, 520)], 88, 0.42), ([(-6, 200), (116, 190), (92, 742), (10, 770)], 96, 0.70),
         ([(-96, 480), (32, 460), (24, 930), (-66, 900)], 46, 0.56), ([(10, 730), (104, 700), (128, 1010), (22, 1050)], 52, 0.36), ([(-110, 860), (22, 880), (52, 1210), (-84, 1260)], 104, 0.66),
         ([(-40, 1140), (120, 960), (152, 1470), (-60, 1470)], 138, 0.48)]


def wall_buttress(lod=0):
    """Tramo D: contrafuerte grueso y torcido, con repisas a distintas alturas, entre dos paños hundidos de peñas muy desiguales."""
    k = Wild(8880, lod)
    r = np.random.RandomState(8885)
    backing(k, INNER, np.linspace(-200, 200, 5), np.linspace(-70, 1450, 9), shade=0.45, tone=0.05)
    for poly, reach, tone in (([(-250, -90), (-96, -90), (-108, 330), (-232, 372)], 22, 0.40), ([(-236, 350), (-150, 330), (-96, 560), (-120, 860), (-226, 800)], 34, 0.62),
                              ([(-250, 780), (-104, 850), (-96, 1090), (-240, 1130)], 58, 0.34), ([(-244, 1090), (-90, 1060), (-60, 1470), (-250, 1470)], 96, 0.54),
                              ([(96, -90), (246, -90), (236, 540), (104, 600)], 18, 0.52), ([(104, 560), (240, 520), (248, 690), (110, 720)], 46, 0.74),
                              ([(110, 690), (244, 660), (250, 1130), (128, 1090)], 28, 0.38), ([(130, 1060), (250, 1090), (250, 1470), (140, 1470)], 104, 0.60)):
        sheet(k, r, poly, reach, tone=tone, bevel=6.0, tilt=0.10)
    for poly, reach, tone in STEPS:
        sheet(k, r, poly, reach, tone=tone, bevel=7.0, tilt=0.05, chips=2, back=-60.0)
    for x, y, z, s, tone in ((-34, -98, 262, (30, 20, 18), 0.80), (-46, -66, 512, (30, 24, 20), 0.74), (52, -74, 758, (30, 22, 20), 0.58)):  # piedras sueltas en las repisas
        k.crag((x, y, z), s, r, 13, bevel=2.6, tone=tone)
    for x, y, s in ((-112, -40, (48, 38, 60)), (132, -34, (56, 40, 42)), (-186, -20, (40, 30, 30)), (92, -76, (28, 24, 24))):
        k.crag((x, y, -4), s, r, 14, bevel=3.6, tone=r.uniform(0.4, 0.8), floor=-20.0)
    k.ground_moss(low=-30.0, high=150.0, amount=0.5)
    k.bake(reach=130.0)
    return far(k, "SM_CaveWallD", wall_buttress, looks=ROOM)


def boulder(lod=0):
    """Rocas caídas para el pie del muro: tapan la línea entre la pared y el suelo. Lo alto queda contra la pared (y > 0)."""
    k = Wild(8895, lod)
    r = np.random.RandomState(8896)
    for x, y, s, tone in ((-52, 14, (78, 56, 92), 0.46), (54, 22, (64, 48, 60), 0.66), (4, -30, (46, 36, 38), 0.80), (112, -4, (38, 32, 32), 0.40), (-122, -14, (34, 28, 28), 0.70),
                          (74, -40, (22, 18, 17), 0.55), (-78, -50, (18, 16, 13), 0.62), (34, -68, (12, 11, 9), 0.75)):
        k.crag((x, y, -2), s, r, 15 if s[0] > 40 else 12, bevel=1.2 + 0.045 * s[0], tone=tone, flat=0.84, rough=0.18, cuts=[(-Z, (0, 0, -24))])
    k.ground_moss(low=-20.0, high=60.0, amount=0.5)
    k.bake(reach=60.0)
    return far(k, "SM_CaveBoulder", boulder)


# Corros de losas: medidas del corro, centros de cada losa, las que están rajadas y las que faltan.
PAVING = {"A": ((122, 98), [(-78, -44), (-22, -62), (44, -50), (92, -8), (-88, 26), (-26, 2), (36, 14), (-34, 62), (26, 72), (82, 56)], (5, 2), ()),
          "B": ((84, 74), [(-44, -30), (16, -42), (58, -6), (-50, 28), (-2, 14), (36, 48)], (4,), (5,)),
          "C": ((74, 54), [(-10, -4), (52, -30), (56, 22), (-58, 34)], (0, 0), ())}


def clip_poly(poly, n, d):
    """Trozo de un contorno convexo con p·n <= d."""
    out = []
    for p, q in zip(poly, np.roll(poly, -1, axis=0)):
        a, b = float(p @ n) - d, float(q @ n) - d
        if a <= 0:
            out.append(p)
        if (a < 0 < b) or (b < 0 < a):
            out.append(p + (q - p) * a / (a - b))
    return np.array(out)


def paving(kind, lod=0):
    """Losas gastadas, casi a ras: juntas de 3 a 6 cm, contorno roto y alguna rajada en dos."""
    name = "SM_CaveFloorSlab" + kind
    k = Wild(8930 + 7 * "ABC".index(kind), lod)
    r = np.random.RandomState(8934 + 7 * "ABC".index(kind))
    (hx, hy), seeds, cracked, missing = PAVING[kind]
    seeds = np.array(seeds, float)
    rim = [(np.array([math.cos(a), math.sin(a)]), math.hypot(hx * math.cos(a), hy * math.sin(a)) * r.uniform(0.86, 1.04)) for a in np.linspace(0, 2 * math.pi, 9)[:-1] + r.uniform(-0.2, 0.2, 8)]
    for i, s in enumerate(seeds):
        poly = np.array([(-300, -300), (300, -300), (300, 300), (-300, 300)], float)
        for n, d in rim:
            poly = clip_poly(poly, n, d)
        for j, q in enumerate(seeds):
            if j != i:
                n = unit(q - s)
                poly = clip_poly(poly, n, float(n @ (s + q)) / 2 - r.uniform(1.3, 2.8))
        for _ in range(2):                                     # esquinas rotas
            p = poly[r.randint(len(poly))]
            n = unit(p - poly.mean(axis=0) + r.uniform(-6, 6, 2))
            poly = clip_poly(poly, n, float(p @ n) - r.uniform(3, 11))
        if i in missing or len(poly) < 3:
            continue
        pieces, top, tone = [poly], r.uniform(1.6, 3.4), r.uniform(0.35, 0.85)
        for _ in range(cracked.count(i)):
            q = pieces.pop(0)
            a = r.uniform(0, math.pi)
            n = np.array([math.cos(a), math.sin(a)])
            d = float(q.mean(axis=0) @ n) + r.uniform(-7, 7)
            pieces += [clip_poly(q, n, d - 0.7), clip_poly(q, -n, -d - 0.7)]
        for q in pieces:
            keep = [p for p, w in zip(q, np.roll(q, 1, axis=0)) if np.linalg.norm(p - w) > 2.2]
            if len(keep) >= 3:
                k.slab(keep, -13, top + r.uniform(-0.5, 0.3), r, bevel=1.7, tone=tone + r.uniform(-0.06, 0.06), wear=0.8, tilt=0.006, floor=-9.0)
    k.bake(reach=30.0)
    return far(k, name, lambda lo: paving(kind, lo))


def wall_corner(lod=0):
    """Rincón: la sala queda hacia +X -Y."""
    k = Wild(8790, lod)
    r = np.random.RandomState(8792)
    side = Frame((0, 0, 0), Y, Z)                              # normal +X
    zs = np.linspace(-70, 1450, 9)
    backing(k, INNER, np.linspace(-60, 200, 4), zs)
    backing(k, side, np.linspace(-200, 60, 4), zs)
    for i, (z0, z1, reach, bevel) in enumerate(ROWS):          # peñas grandes en el ángulo y una a cada lado
        high = (z1 - z0) * 0.60
        mid = (z0 + z1) / 2
        room = unit(X - Y)
        k.crag((-14, 14, mid + r.uniform(-15, 15)), (118 + 7 * i, 118 + 7 * i, high), r, 17, lean=0.10, bevel=bevel, tone=r.uniform(0.35, 0.7), flat=0.86, rough=0.14,
               cuts=[(room, room * (78.0 + 9 * i)), (Y, (0, 78, 0)), (-X, (-78, 0, 0))], wear=0.75)
        for frame, at in ((INNER, 132 + r.uniform(-14, 14)), (side, -132 + r.uniform(-14, 14))):
            center = frame.p(at, mid + r.uniform(-40, 40), 0) - frame.n * 62.0
            k.crag(center, np.abs(frame.u) * 92 + np.abs(frame.n) * (62 + reach * 0.8) * 1.12 + Z * high, r, 15, lean=0.13, bevel=bevel, tone=r.uniform(0.3, 0.75),
                   flat=0.84, rough=0.17, hide=-frame.n, cuts=[(frame.n, frame.p(0, 0, reach)), (-frame.n, frame.p(0, 0, -80.0))], wear=0.75)
    k.ground_moss(low=-30.0, high=150.0, amount=0.5)
    k.bake(reach=130.0)
    return far(k, "SM_CaveWallCorner", wall_corner, looks=[(-1, 1, 0), (-1, 1, -0.3), (-1, 0.5, 0), (-0.5, 1, 0)])


def wall_end(lod=0):
    """Remate: pilar de roca que se sostiene solo; tapa el final de una pared."""
    k = Wild(8800, lod)
    r = np.random.RandomState(8803)
    for i, (z0, z1, _reach, bevel) in enumerate(ROWS):
        high = (z1 - z0) * 0.62
        wide = (122, 104, 98, 108, 128)[i]
        k.crag((r.uniform(-12, 12), 40 + r.uniform(-10, 10), (z0 + z1) / 2), (wide, wide * 0.92, high), r, 18, lean=0.08, bevel=bevel, tone=r.uniform(0.35, 0.7),
               flat=0.86, rough=0.14, wear=0.75)
        a = 2.3 * i
        k.crag((math.cos(a) * 62, 40 + math.sin(a) * 55, (z0 + z1) / 2 + 60), (62, 56, high * 0.62), r, 14, lean=0.14, bevel=bevel * 0.8, tone=r.uniform(0.3, 0.75), wear=0.75)
    k.ground_moss(low=-30.0, high=150.0, amount=0.5)
    k.bake(reach=130.0)
    return far(k, "SM_CaveWallEnd", wall_end)


def ridge(lod=0):
    """Muro bajo de 400 x 120 x 300 para separar salas: se ve por las dos caras y acaba en plano, a ras de su largo."""
    k = Wild(8820, lod)
    r = np.random.RandomState(8826)
    k.slab([(-203, -34), (203, -34), (203, 34), (-203, 34)], -60, 236, r, bevel=0.0, tone=0.15, shade=0.6, wear=0.0, tilt=0.0)
    ends = [(X, (206, 0, 0)), (-X, (-206, 0, 0)), (Y, (0, 70, 0)), (-Y, (0, -70, 0))]
    for i, (z0, z1, n) in enumerate(((-70, 176, 2), (112, 300, 3))):
        joints = np.linspace(-200, 200, n + 1)
        joints[1:-1] += r.uniform(-26, 26, n - 1)
        for a, b in zip(joints, joints[1:]):
            top = z1 + (r.uniform(-14, 22) if i else 0)
            for s in (-1, 1) if i == 0 else (0,):
                k.crag(((a + b) / 2, s * 30, (z0 + top) / 2 + r.uniform(-8, 8)), ((b - a) * 0.63, 52 if i == 0 else 84, (top - z0) * 0.60), r, 15, lean=0.10, bevel=4.6,
                       tone=r.uniform(0.30, 0.75), flat=0.85, rough=0.16, wear=0.75, cuts=[*ends, (Z, (0, 0, top + 8))])
    k.ground_moss(low=-30.0, high=110.0, amount=0.5)
    k.bake(reach=90.0)
    return far(k, "SM_CaveRidge", ridge)


def arch(lod=0):
    """Boca de 640 x 400 entre dos jambas, con dintel de tres peñas y un túnel ciego."""
    k = Wild(8840, lod)
    r = np.random.RandomState(8844)
    upper = [(430, 780, 46, 6.0), ROWS[3], ROWS[4]]
    backing(k, INNER, np.linspace(-400, 400, 7), np.linspace(452, 1450, 6))
    for s in (-1, 1):
        a, b = sorted((s * 326.0, s * 400.0))
        inside = (-X * s, (s * 322.0, 0, 0))
        for i, (z0, z1) in enumerate(((-70, 190), (130, 330), (270, 500))):
            k.crag((s * 392, 34 + 6 * i, (z0 + z1) / 2), (78, 92, (z1 - z0) * 0.62), r, 16, lean=0.08, bevel=5.0, tone=r.uniform(0.35, 0.75), flat=0.86, rough=0.14,
                   cuts=[inside, (-Y, (0, -40, 0))], wear=0.8)
        k.crag((s * 352, -18, 4), (40, 30, 44), r, 13, bevel=3.6, tone=0.6, floor=-20.0, cuts=[inside])
    for x, w, tone in ((-236, 170, 0.45), (6, 176, 0.65), (244, 166, 0.5)):  # dintel
        low = 398 if abs(x) < 50 else 392
        k.crag((x, 6, 500), (w, 78, 120), r, 16, lean=0.05, bevel=6.0, tone=tone, flat=0.90, rough=0.12,
               cuts=[(unit(-Z - X * np.sign(x) * (0.0 if abs(x) < 50 else -0.16)), (x, 0, low + (0 if abs(x) < 50 else -8))), (-Y, (0, -52, 0)), (Y, (0, 84, 0))], wear=0.8)
    cliff(k, r, INNER, -400, 400, rows=upper, cuts=[(-Z, (0, 0, 430))])
    depth = np.array([20.0, 130.0, 240.0, 330.0])[:: 1 if lod < 2 else 3]
    ring = [(-326, -30), (-338, 200), (-312, 360), (-160, 428), (0, 440), (160, 428), (312, 360), (338, 200), (326, -30)]
    dark = [np.interp(d, (20, 330), (0.85, 0.45)) for d in depth]
    k.skin("Stone", [[(x * (1 - 0.0005 * d), d, z) for x, z in ring] for d in depth], [[(-x, 0, 200 - z) for x, z in ring] for _d in depth],
           [[0.35 - 0.0009 * d] * len(ring) for d in depth], [[q] * len(ring) for q in dark])
    k.skin("Stone", [[(x, 328, -30), (x, 328, 440)] for x in (-330, 0, 330)], -Y, 0.0, 0.45)
    k.ground_moss(low=-30.0, high=150.0, amount=0.5)
    k.bake(reach=130.0)
    return far(k, "SM_CaveArch", arch, looks=ROOM)


# ---------------------------------------------------------------------------
# Techo
# ---------------------------------------------------------------------------

def ceiling(kind, lod=0):
    """Loseta: bóveda baja ondulada, a z 0 en los bordes, con losas de roca que cuelgan hasta 110 cm."""
    name = "SM_CaveCeiling" + "AB"[kind]
    k = Wild(8900 + 40 * kind, lod)
    r = np.random.RandomState(8903 + 40 * kind)
    n = (9, 6, 4)[lod]
    ax = np.linspace(-400, 400, n)
    phase = (0.4, 2.1)[kind]
    fall = lambda x, y: -(math.cos(x * math.pi / 800) * math.cos(y * math.pi / 800)) ** 0.7 * (34 + 16 * math.sin(x / 87 + phase) * math.sin(y / 103 + 2 * phase))
    k.skin("Stone", [[(x, y, fall(x, y) if abs(x) < 399 and abs(y) < 399 else 0.0) for y in ax] for x in ax], -Z, 0.22, 0.75)
    spots = (((-250, -230, 175, 150, 66), (60, -280, 165, 120, 84), (300, -170, 130, 165, 58), (-300, 60, 130, 160, 88), (-20, 10, 190, 150, 52), (270, 120, 170, 140, 96),
              (-180, 300, 180, 125, 60), (120, 310, 150, 120, 78)),
             ((-280, -270, 150, 140, 90), (-60, -190, 150, 170, 56), (210, -270, 190, 130, 74), (320, 0, 120, 160, 92), (80, 60, 170, 130, 62), (-220, 70, 185, 130, 78),
              (-60, 310, 160, 130, 96), (260, 300, 160, 140, 60)))[kind]
    for x, y, a, b, down in spots:
        k.crag((x, y, 0), (a, b, down * 1.15), r, 15, lean=0.08, bevel=6.0, tone=r.uniform(0.25, 0.65), flat=0.84, rough=0.15, hide=Z, wear=0.7,
               cuts=[(Z, (0, 0, 14)), (-Z, (0, 0, -min(110.0, down + 14)))])
    k.support = sk.Rest(-420, 420, -420, 420, 0.0)
    k.bake(reach=120.0, ground=False)
    return far(k, name, lambda lo: ceiling(kind, lo), looks=UP)


def spire(k, base, height, radius, r, sides=8, parts=3, up=1, lean=0.05, tone=0.5, blunt=0.10, sink=0.0, power=0.85, slot="Stone"):
    """Estalagmita (up = 1) o estalactita (-1): tambores que se estrechan, algo descolocados, y una punta."""
    base = np.array(base, float)
    lean_v = np.array([*r.uniform(-lean, lean, 2), 0.0])
    cuts = np.concatenate([[-sink / height], np.cumsum(np.linspace(1.25, 0.8, parts)) / np.linspace(1.25, 0.8, parts).sum()])
    wide = lambda t: radius * (blunt + (1 - blunt) * max(0.0, 1 - max(t, 0.0)) ** power) * (1 + 0.35 * math.exp(-max(t, 0.0) * 9))
    for i, (t0, t1) in enumerate(zip(cuts, cuts[1:])):
        r0, r1 = wide(t0), wide(t1)
        half = (t1 - t0) * height / 2
        last = i == parts - 1
        turn = r.uniform(0, 6.28)
        planes = []
        for j in range(sides):
            a = turn + 2 * math.pi * j / sides + r.uniform(-0.12, 0.12)
            slope = (r0 - r1) / (2 * half)
            planes.append((unit(np.array([math.cos(a), math.sin(a), slope])), (r0 + r1) / 2 / math.hypot(1, slope) * r.uniform(0.92, 1.06)))
        top = half + (0 if last else 3.0)
        planes += [(unit(np.array([*r.uniform(-0.2, 0.2, 2), 1.0])) if last else Z, top * (0.97 if last else 1.0)), (-Z, half + 3.0)]
        mid = (t0 + t1) / 2 * height
        center = base + up * Z * mid + lean_v * mid + np.array([*r.uniform(-0.06, 0.06, 2), 0.0]) * r0
        ax = [X, Y * up, Z * up]
        k.chisel(slot, planes, center, ax, bevel=k.edge(max(1.6, r0 * 0.07)), tone=tone + r.uniform(-0.10, 0.10), wear=0.8)


def stalactites(kind, lod=0):
    name = "SM_Stalactites" + "AB"[kind]
    k = Wild(9000 + 20 * kind, lod)
    r = np.random.RandomState(9004 + 20 * kind)
    k.crag((0, 0, 0), (96, 78, 34) if kind == 0 else (120, 66, 28), r, 14, lean=0.05, bevel=4.0, tone=0.5, hide=Z, cuts=[(Z, (0, 0, 14))])
    spec = (((-8, 4, 186, 38, 3), (46, -22, 118, 25, 3), (-52, 26, 92, 22, 2), (22, 40, 64, 16, 2)),
            ((-72, 6, 104, 20, 2), (-32, -16, 140, 23, 3), (14, 14, 84, 18, 2), (48, -10, 122, 22, 3), (86, 10, 60, 15, 2)))[kind]
    for x, y, h, rad, parts in spec:
        spire(k, (x, y, 0), h, rad, r, 7, parts, up=-1, lean=0.03, tone=0.5, sink=8)
    k.support = sk.Rest(-90, 90, -90, 90, 0.0)
    k.bake(reach=60.0, ground=False)
    return far(k, name, lambda lo: stalactites(kind, lo), looks=UP)


def stalagmites(kind, lod=0):
    name = "SM_Stalagmites" + "AB"[kind]
    k = Wild(9040 + 20 * kind, lod)
    r = np.random.RandomState(9047 + 20 * kind)
    spec = (((0, 0, 292, 50, 4), (44, -30, 170, 32, 3), (-46, 22, 116, 28, 2)),
            ((-10, 6, 98, 30, 3), (34, -18, 66, 23, 2), (-44, -22, 48, 20, 2), (22, 34, 34, 17, 2)))[kind]
    for x, y, h, rad, parts in spec:
        spire(k, (x, y, 0), h, rad, r, 8, parts, tone=0.5, sink=26)
    for x, y, s in ((58, 34, 20), (-30, -46, 22), (8, 56, 15))[: 3 if kind == 0 else 2]:
        k.crag((x, y, -2), (s, s * 0.8, s * 0.7), r, 12, bevel=2.0, tone=r.uniform(0.35, 0.75), floor=-8.0)
    k.ground_moss(low=-20.0, high=60.0, amount=0.55)
    k.bake(reach=70.0)
    return far(k, name, lambda lo: stalagmites(kind, lo))


def column(lod=0):
    """Columna: una estalagmita y una estalactita que se han juntado, en tambores irregulares. Cintura de unos 50 cm de radio."""
    k = Wild(9080, lod)
    r = np.random.RandomState(9081)
    levels = [-40, 120, 270, 430, 580, 720, 860, 1010, 1170, 1310, 1430]
    wide = [118, 88, 70, 59, 53, 51, 58, 68, 84, 112, 158]
    at = lambda z: np.array([16 * math.sin(z / 260.0), 13 * math.sin(z / 330.0 + 1.0) - 10, 0.0])
    for i, (z0, z1) in enumerate(zip(levels, levels[1:])):
        half, turn = (z1 - z0) / 2, r.uniform(0, 6.28)
        slope = (wide[i] - wide[i + 1]) / (2 * half)
        planes = []
        for j in range(9):
            a = turn + 2 * math.pi * j / 9 + r.uniform(-0.10, 0.10)
            planes.append((unit(np.array([math.cos(a), math.sin(a), slope])), (wide[i] + wide[i + 1]) / 2 / math.hypot(1, slope) * r.uniform(0.92, 1.06)))
        tilt = unit(np.array([*r.uniform(-0.10, 0.10, 2), 1.0]))
        k.chisel("Stone", planes + [(tilt, half + 7), (-Z, half + 7)], at((z0 + z1) / 2) + Z * (z0 + z1) / 2, bevel=k.edge(5.0), tone=r.uniform(0.35, 0.7), wear=0.8)
    for a, z, s in ((0.6, 0, (46, 40, 60)), (2.9, 0, (52, 44, 42)), (4.7, 0, (36, 38, 72))):
        k.crag((92 * math.cos(a), 92 * math.sin(a), z), s, r, 13, bevel=3.4, tone=r.uniform(0.35, 0.75), floor=-20.0)
    for a, h in ((1.5, 118), (3.9, 150), (5.6, 96)):           # colgantes alrededor del capitel
        spire(k, (118 * math.cos(a), 118 * math.sin(a), 1410), h, 24, r, 7, 2, up=-1, lean=0.02, sink=10)
    k.ground_moss(low=-20.0, high=90.0, amount=0.55)
    k.bake(reach=110.0)
    return far(k, "SM_CaveColumn", column)


# ---------------------------------------------------------------------------
# Grietas
# ---------------------------------------------------------------------------

def lip(k, r, poly, tone, chips=1):
    """Losa del borde: canto claro y gastado, con alguna esquina saltada."""
    k.slab(poly, -36, r.uniform(2.5, 5.0), r, bevel=4.6, tone=tone, wear=1.0, tilt=0.012)


def drop(k, r, frame, x0, x1, count=2):
    """Pared de la grieta: tres hiladas de peñas que entran más cuanto más abajo."""
    for z0, z1, reach in ((-170, -26, 2), (-310, -130, 22), (-455, -270, 38)):
        joints = np.linspace(x0, x1, count + 1)
        joints[1:-1] += r.uniform(-22, 22, count - 1)
        for a, b in zip(joints, joints[1:]):
            center = frame.p((a + b) / 2, (z0 + z1) / 2, 0) - frame.n * 38.0
            k.crag(center, np.abs(frame.u) * (b - a) * 0.66 + np.abs(frame.n) * (38 + reach * r.uniform(0.5, 1.0)) * 1.15 + Z * (z1 - z0) * 0.60, r, 14, lean=0.10,
                   bevel=4.0, tone=r.uniform(0.35, 0.65), flat=0.85, rough=0.16, hide=-frame.n, wear=0.7,
                   cuts=[(frame.n, frame.p(0, 0, reach)), (-frame.n, frame.p(0, 0, -60.0)), (Z, (0, 0, -24.0))])


def fade(k):
    """Hacia el fondo todo se apaga: el borde queda como lo más claro."""
    k.sink_tone(-60.0, DEEP + 60.0)


def crack_edge(kind, lod=0):
    name = "SM_CrackEdge" + "AB"[kind]
    k = Wild(9120 + 40 * kind, lod)
    r = np.random.RandomState(9122 + 40 * kind)
    k.skin("Stone", [[(x, 26, z) for z in (-2, -160, -300, DEEP)[:: 1 if lod < 2 else 3]] for x in (-100, 0, 100)[:: 1 if lod < 2 else 2]], -Y, 0.1, 0.5)
    if kind == 0:
        lip(k, r, [(-99.5, -5), (-10.6, -7), (-4.6, 40), (-16, 86), (-64, 92), (-99.5, 78)], 0.86)
        lip(k, r, [(-9.4, -4), (52, -8), (56.4, 30), (50, 72), (10, 78), (-3.4, 40)], 0.74)
        lip(k, r, [(53.4, -5), (99.5, -5), (99.5, 78), (72, 88), (51.6, 72), (57.6, 30)], 0.92)
    else:
        lip(k, r, [(-99.5, -5), (-48, -8), (-40.6, 34), (-50, 80), (-99.5, 78)], 0.76)
        lip(k, r, [(-46.6, -6), (28.6, -4), (22, 60), (4, 94), (-36, 90), (-48.6, 76), (-39.4, 34)], 0.92)
        lip(k, r, [(30, -7), (99.5, -5), (99.5, 78), (60, 84), (23.4, 62)], 0.82)
    drop(k, r, INNER, -100, 100)
    if kind == 1:                                              # cristales que asoman bajo el borde: marcan el vacío
        for x, z, lean, turn, rad, long in ((-26, -70, 62, 262, 9, 58), (-8, -84, 80, 285, 7, 44), (-46, -88, 84, 240, 6.5, 40), (58, -178, 70, 275, 8, 52), (74, -190, 88, 300, 6, 36)):
            crystal(k, (x, 6, z), math.radians(lean), math.radians(turn), rad, long, r)
    k.bake(reach=70.0, ground=False)
    fade(k)
    return far(k, name, lambda lo: crack_edge(kind, lo), looks=[(0, 1, -0.2), (0.4, 1, -0.4), (-0.4, 1, -0.4)])


def crack_corner(lod=0):
    """Esquina de un foso: el vacío queda hacia +X -Y."""
    k = Wild(9200, lod)
    r = np.random.RandomState(9203)
    side = Frame((0, 0, 0), Y, Z)
    zs = (-2, -160, -300, DEEP)[:: 1 if lod < 2 else 3]
    k.skin("Stone", [[(x, 26, z) for z in zs] for x in (-26, 100)], -Y, 0.1, 0.5)
    k.skin("Stone", [[(-26, y, z) for z in zs] for y in (-100, 26)], X, 0.1, 0.5)
    lip(k, r, [(25.4, -4), (99.5, -5), (99.5, 78), (70, 90), (31.4, 84)], 0.76)
    lip(k, r, [(4, -25.4), (-84, -31.4), (-90, -70), (-78, -99.5), (5, -99.5)], 0.88)
    lip(k, r, [(5, -24), (24, -5), (30, 84), (-52, 90), (-90, 52), (-84, -30)], 0.94)
    drop(k, r, INNER, 22, 100, 1)
    drop(k, r, side, -100, -22, 1)
    room = unit(X - Y)
    for z0, z1, reach in ((-170, -26, 16), (-310, -130, 34), (-455, -270, 48)):
        k.crag((-16, 16, (z0 + z1) / 2), (62, 62, (z1 - z0) * 0.62), r, 15, lean=0.08, bevel=4.0, tone=r.uniform(0.35, 0.65), wear=0.7,
               cuts=[(room, room * reach), (Z, (0, 0, -24.0)), (Y, (0, 60, 0)), (-X, (-60, 0, 0))])
    k.bake(reach=70.0, ground=False)
    fade(k)
    return far(k, "SM_CrackCorner", crack_corner, looks=[(-1, 1, -0.3), (-1, 0.6, -0.5), (-0.6, 1, -0.5)])


# ---------------------------------------------------------------------------
# Cristales
# ---------------------------------------------------------------------------

def crystal(k, base, lean, heading, radius, height, r, sides=6, slot="Crystal", squash=1.0, split=None, half=0, grow=0.0, until=2, root=14.0):
    """Cristal largo con la punta tallada. R = altura dentro del cristal entero, también en un trozo.

    `split` = (altura, inclinación) del plano por donde se parte; `half` = -1 el pie, 1 la punta, 0 entero, 2 la rodaja de la fisura.
    """
    d = unit(np.array([math.sin(lean) * math.cos(heading), math.sin(lean) * math.sin(heading), math.cos(lean)]))
    u, v = tangents(d)
    turn = r.uniform(0, 6.28)
    peak = np.array([r.uniform(-0.25, 0.25) * radius, r.uniform(-0.25, 0.25) * radius, height])
    planes = []
    for i in range(sides):
        a = turn + 2 * math.pi * i / sides + r.uniform(-0.16, 0.16)
        n = np.array([math.cos(a), math.sin(a) / squash, 0.0])
        n = unit(n) + Z * 0.06
        planes.append((unit(n), radius * r.uniform(0.86, 1.04) * float(np.linalg.norm([math.cos(a), squash * math.sin(a)])) + grow))
        n = unit(np.array([math.cos(a + 0.2), math.sin(a + 0.2) / squash, r.uniform(0.50, 0.78)]))
        planes.append((n, float(n @ peak) + grow))
    if half != 2:                                              # punta roma: igual de alta en todos los LOD
        planes.append((Z, height - 0.12 * radius))
    if half != 1:
        planes.append((-Z, root))
    if split is not None and half:
        n = unit(np.array([split[1], 0.12, 1.0]))
        w = float(n @ np.array([0, 0, split[0]]))
        if half in (-1, 2):
            planes.append((n, w + (1.1 if half == 2 else 0.0)))
        if half in (1, 2):
            planes.append((-n, -w + (1.1 if half == 2 else 0.0)))
    first = len(k.co)
    k.chisel(slot, planes, base, (u, v, d), bevel=k.edge(max(0.7, radius * 0.075)) if half != 2 else 0.0, gem=True, until=until, floor=1e9 if half == 0 else None, wear=1.0)
    for i in range(first, len(k.co)):
        c = np.array(k.col[i], float)
        c[0] = np.clip((float((k.co[i] - np.array(base, float)) @ d) + root) / (height + root), 0, 1)
        k.col[i] = c


# Racimos: base (x, y), inclinación y rumbo (grados), radio y largo. Los de `Glow` son finos y van en el corazón.
CLUSTERS = {"S": ([((0, 0), 6, 40, 8.5, 58), ((9, 6), 26, 30, 6.5, 42), ((-9, 4), 32, 160, 6, 38), ((0, -10), 30, 275, 5.5, 34)], [((4, -3), 14, 300, 3.6, 40), ((-4, 7), 20, 100, 3.2, 32)],
                  [((0, 0, -4), (22, 19, 13))]),
            "M": ([((0, 0), 5, 60, 24, 182), ((26, 10), 24, 25, 17, 132), ((-25, 14), 28, 155, 16, 120), ((-4, -25), 26, 262, 15, 104), ((34, -20), 44, 325, 10, 74),
                   ((-34, -14), 46, 205, 10, 68)], [((12, -14), 14, 310, 8, 118), ((-14, -6), 17, 200, 7, 96), ((8, 22), 24, 70, 7, 88)],
                  [((0, 0, -4), (50, 44, 24)), ((44, 18, -4), (22, 20, 16))]),
            "L": ([((0, 0), 6, 200, 42, 338), ((50, 18), 20, 20, 31, 252), ((-52, 20), 24, 165, 30, 232), ((8, -48), 22, 280, 27, 196), ((62, -34), 40, 330, 19, 142),
                   ((-62, -30), 44, 210, 18, 128), ((14, 56), 34, 80, 20, 150)], [((26, -20), 12, 320, 13, 210), ((-26, -10), 15, 195, 12, 176), ((20, 34), 20, 60, 12, 160)],
                  [((0, 0, -6), (92, 82, 38)), ((74, 40, -6), (40, 34, 28)), ((-70, -46, -6), (38, 40, 24))])}


def cluster(size, lod=0):
    name = "SM_CaveCrystal" + size
    k = Wild(9240 + 20 * "SML".index(size), lod)
    r = np.random.RandomState(9241 + 20 * "SML".index(size))
    big, inner, rocks = CLUSTERS[size]
    for i, (center, radii) in enumerate(rocks):
        k.crag(center, radii, r, 14, bevel=0.06 * radii[0], tone=0.45 + 0.1 * i, floor=-10.0)
    for slot, table in (("Crystal", big), ("Glow", inner)):
        for (x, y), lean, heading, radius, long in table:
            crystal(k, (x, y, 4), math.radians(lean), math.radians(heading), radius, long, r, slot=slot, sides=6 if slot == "Crystal" else 5)
    k.ground_moss(low=-10.0, high=26.0, amount=0.6)
    k.bake(reach=45.0)
    return far(k, name, lambda lo: cluster(size, lo), looks=[(1, 0, -0.1), (0, 1, -0.1), (-1, 0, -0.1), (0, -1, -0.1), (1, 1, -1)], above=1.0)


def prism(lod=0):
    """Prisma de puzzle: aguja de roca que sube del foso, bloque de símbolos y un cristal de tres caras entre tres uñas."""
    k = Wild(9320, lod)
    r = np.random.RandomState(9322)
    levels, wide = (DEEP - 10, -330, -220, -120, -24), (104, 84, 68, 60, 58)
    for i, (z0, z1) in enumerate(zip(levels, levels[1:])):
        k.crag((r.uniform(-7, 7), r.uniform(-7, 7), (z0 + z1) / 2), (wide[i] * 1.12, wide[i] * 1.08, (z1 - z0) * 0.70), r, 17, lean=0.05, bevel=4.0, tone=r.uniform(0.35, 0.65),
               flat=0.88, rough=0.12, wear=0.7)
    k.chisel("Stone", post(52, -40, 2, r, 1.20), (0, 0, -18), bevel=k.edge(4.0), tone=0.7)
    k.chisel("Stone", post(41, 0, 18, r, 1.22), (0, 0, 13), bevel=k.edge(3.0), tone=0.6)
    k.chisel("Stone", post(28, 0, 62, r, 1.20), (0, 0, 51), bevel=k.edge(2.6), tone=0.42)
    for i in range(4):                                         # tres muescas de luz en el fuste
        a = i * math.pi / 2
        n = np.round([math.cos(a), math.sin(a), 0.0])
        fr = Frame(n * 28.0, np.cross(Z, n), Z)
        for z, w in ((36, 13), (50, 9), (62, 5)):
            plate(k, "Metal", fr, [(-w, z), (0, z - 5), (w, z), (0, z + 5)], -2.0, 2.2, bevel=k.edge(0.7), tone=0.7, until=2)
    swamp.head(k)
    swamp.marks(k)
    k.chisel("Stone", post(33, 0, 12, r, 1.22), (0, 0, 168), bevel=k.edge(2.4), tone=0.55)
    tri = [math.pi / 2 + 2 * math.pi * i / 3 for i in range(3)]
    for a in tri:                                              # uñas en las tres aristas
        d = np.array([math.cos(a), math.sin(a), 0.0])
        k.wood([d * 20 + Z * 170, d * 38 + Z * 184, d * 45 + Z * 206, d * 36 + Z * 230, d * 27 + Z * 240], (6.5, 6.5, 5.4, 3.6, 0.6), 6, 7, flute=0.0, slot="Metal", tone=0.5,
               wear=0.35, shade=lambda co: np.ones(len(co)))
    sides = [(np.array([math.cos(a + math.pi), math.sin(a + math.pi), 0.0]), 18.0) for a in tri]
    caps = [(unit(np.array([math.cos(a + math.pi), math.sin(a + math.pi), 0.42])), 27.0) for a in tri]
    caps += [(unit(np.array([math.cos(a + math.pi), math.sin(a + math.pi), -0.55])), 32.0) for a in tri]
    k.chisel("Crystal", sides + caps + [(-Z, 62.0), (Z, 70.0)], (0, 0, 234), bevel=k.edge(2.6), gem=True, wear=1.0)
    k.bake(reach=60.0, ground=False)
    fade(k)
    return far(k, "SM_PuzzlePrism", prism)


# Barrera: x, y, inclinación hacia +X (grados), radio, largo, altura de la fisura y su inclinación.
SHARDS = [(-264, 6, -5, 62, 266, 120, 0.35), (-182, -10, 6, 62, 312, 176, -0.30), (-96, 12, -4, 64, 284, 128, 0.28), (-6, -8, 3, 70, 334, 190, -0.25),
          (86, 12, 5, 64, 290, 132, 0.32), (176, -10, -4, 63, 318, 172, -0.34), (274, 6, 4, 62, 260, 118, 0.30)]
SPLINTERS = [(-226, 30, 9, 33, 186), (-140, -32, -9, 34, 164), (-50, 32, 8, 33, 194), (42, -34, -8, 35, 172), (132, 32, 9, 33, 190), (221, -30, -8, 34, 168)]
# Trozos: (cristales, mitad, astillas). Cada uno se lleva un pedazo de barrera.
PARTS = [((0, 1), -1, (0, 1)), ((2,), -1, (2,)), ((3, 4), -1, (3,)), ((5, 6), -1, (4, 5)), ((0, 1), 1, ()), ((2, 3), 1, ()), ((4,), 1, ()), ((5, 6), 1, ())]


def shard(k, i, half):
    x, y, lean, radius, long, cut, tilt = SHARDS[i]
    r = np.random.RandomState(9400 + i)
    crystal(k, (x, y, 0), math.radians(abs(lean)), 0.0 if lean > 0 else math.pi, radius, long, r, slot="Glow" if half == 2 else "Crystal", squash=0.64, split=(cut, tilt),
            half=half, grow=0.7 if half == 2 else 0.0, root=26.0)


def splinter(k, i):
    x, y, lean, radius, long = SPLINTERS[i]
    r = np.random.RandomState(9450 + i)
    crystal(k, (x, y, 0), math.radians(abs(lean)), 0.0 if lean > 0 else math.pi, radius, long, r, squash=0.8, root=26.0)


def barrier(lod=0):
    """Muralla de cristales trabados; las fisuras que brillan dicen por dónde se romperá."""
    k = Wild(9360, lod)
    for i in range(len(SHARDS)):
        shard(k, i, 0)
        shard(k, i, 2)
    for i in range(len(SPLINTERS)):
        splinter(k, i)
    k.co = [np.array([np.clip(p[0], -324, 324), p[1], p[2]]) for p in k.co]
    k.bake(reach=50.0)
    return far(k, "SM_CrystalBarrier", barrier)


PIVOTS = {}


def piece(n, lod=0):
    """Trozo de la barrera, con el origen en su centro (PIVOTS dice dónde va)."""
    k = Wild(9380 + n, lod)
    big, half, small = PARTS[n]
    for i in big:
        shard(k, i, half)
    for i in small:
        splinter(k, i)
    co = np.array(k.co)
    co[:, 0] = np.clip(co[:, 0], -324, 324)
    mid = np.round((co.min(axis=0) + co.max(axis=0)) / 2)
    PIVOTS[f"SM_CrystalBarrierP{n + 1}"] = mid
    k.co = list(co)
    k.bake(reach=50.0, ground=half < 0)
    k.co = list(co - mid)
    k.free = True
    return k


# ---------------------------------------------------------------------------
# Puerta de sombra
# ---------------------------------------------------------------------------

def shadow_gate(lod=0):
    """Dos cortinas de lenguas de sombra a los lados de un velo macizo y, en el centro, el sello: un aro cruzado por una barra."""
    k = Wild(9480, lod)
    r = np.random.RandomState(9484)
    xs = np.linspace(-300, 300, (25, 13, 9)[lod])
    top = lambda x: 236 + 26 * math.sin(x / 61.0 + 0.6) + 16 * math.sin(x / 23.0)
    for s in (-1, 1):
        k.skin("Shadow", [[(x, s * 4, -20), (x, s * 5, 90), (x, s * 2.5, top(x) - 30), (x, 0, top(x))] for x in xs], Y * s, [[0.0, 0.2, 0.55, 0.8]] * len(xs), 0.9)
        n = 13
        for i in range(n):
            x = -282 + 564 * i / (n - 1) + r.uniform(-10, 10) + (0 if s < 0 else 12)
            h, w, b = r.uniform(214, 316), r.uniform(24, 33), r.uniform(-24, 24)
            x = float(np.clip(x, -272, 272))
            y = s * r.uniform(11, 17)
            k.wood([(x, y, -20), (x + 0.2 * b, y * 1.15, h * 0.26), (x - 0.5 * b, y, h * 0.56), (x + 0.3 * b, y * 0.8, h * 0.82), (x + b, y * 0.6, h)],
                   (w * 0.95, w, w * 0.84, w * 0.46, 0.6), 6, 7, flute=0.07, lobes=2, slot="Shadow", tone=(0.0, 1.0), wear=0.0, squash=0.42, shade=lambda co: np.ones(len(co)))
    for s in (-1, 1):                                          # sello, por las dos caras
        ring = [(54 * math.cos(a), s * 38.0, 150 + 54 * math.sin(a)) for a in np.linspace(0, 2 * math.pi, (24, 16, 12)[lod] + 1)[:-1]]
        path = np.array(ring)
        if k.seed() is not None:
            n = len(path)
            out = unit(path - (0, s * 38.0, 150))
            co = np.vstack([path - out * 3.6, path + out * 3.6, path - out * 5.0 - Y * s * 20, path + out * 5.0 - Y * s * 20])
            no = np.vstack([np.tile(Y * s, (2 * n, 1)), -out, out])
            quads = lambda a, b: [t for i in range(n) for t in ((a + i, a + (i + 1) % n, b + (i + 1) % n), (a + i, b + (i + 1) % n, b + i))]
            k.put("Glow", co, no, co[:, [0, 2]] / 100, quads(0, n) + quads(0, 2 * n) + quads(n, 3 * n), 0.6)
        bar = [(-40, 0), (-26, -8), (26, -8), (40, 0), (26, 8), (-26, 8)]
        plate(k, "Glow", Frame((0, s * 36.0, 150), X * -s, Z), bar, -18.0, 2.0, bevel=k.edge(1.0), tone=0.9, until=2)
    k.free = True
    k.bake(reach=30.0)
    return k


BUILDERS = {"SM_CaveWallA": lambda lod: wall(0, lod), "SM_CaveWallB": lambda lod: wall(1, lod), "SM_CaveWallC": wall_slant, "SM_CaveWallD": wall_buttress,
            "SM_CaveBoulder": boulder, **{"SM_CaveFloorSlab" + s: (lambda lod, s=s: paving(s, lod)) for s in "ABC"}, "SM_CaveWallCorner": wall_corner, "SM_CaveWallEnd": wall_end,
            "SM_CaveArch": arch, "SM_CaveRidge": ridge, "SM_CaveCeilingA": lambda lod: ceiling(0, lod), "SM_CaveCeilingB": lambda lod: ceiling(1, lod), "SM_CaveColumn": column,
            "SM_StalagmitesA": lambda lod: stalagmites(0, lod), "SM_StalagmitesB": lambda lod: stalagmites(1, lod), "SM_StalactitesA": lambda lod: stalactites(0, lod),
            "SM_StalactitesB": lambda lod: stalactites(1, lod), "SM_CrackEdgeA": lambda lod: crack_edge(0, lod), "SM_CrackEdgeB": lambda lod: crack_edge(1, lod),
            "SM_CrackCorner": crack_corner, "SM_PuzzlePrism": prism, **{"SM_CaveCrystal" + s: (lambda lod, s=s: cluster(s, lod)) for s in "SML"},
            "SM_CrystalBarrier": barrier, **{f"SM_CrystalBarrierP{i + 1}": (lambda lod, i=i: piece(i, lod)) for i in range(8)}, "SM_ShadowGate": shadow_gate}
BUILDERS = {n: zk.two(make) for n, make in BUILDERS.items()}
SINKS = {**{n: (-140.0, -60.0) for n in ("SM_CaveWallA", "SM_CaveWallB", "SM_CaveWallC", "SM_CaveWallD", "SM_CaveWallCorner", "SM_CaveWallEnd", "SM_CaveArch", "SM_CaveRidge")},
         **{"SM_CaveFloorSlab" + s: (-14.5, -9.0) for s in "ABC"}, "SM_CaveBoulder": (-30.0, -5.0), "SM_CaveColumn": (-90.0, -30.0),
         "SM_StalagmitesA": (-45.0, -15.0), "SM_StalagmitesB": (-45.0, -15.0), "SM_CaveCrystalS": (-30.0, -8.0), "SM_CaveCrystalM": (-60.0, -15.0),
         "SM_CaveCrystalL": (-100.0, -20.0), "SM_CrystalBarrier": (-45.0, -15.0), "SM_ShadowGate": (-30.0, -12.0),
         **{n: None for n in BUDGET if n[3:].startswith(("CaveCeiling", "Stalactites", "Crack", "PuzzlePrism", "CrystalBarrierP"))}}
# Metros de cada cambio de LOD.
JUMPS = {**{n: (45,) for n in ("SM_CaveWallA", "SM_CaveWallB", "SM_CaveWallC", "SM_CaveWallD", "SM_CaveWallCorner", "SM_CaveWallEnd", "SM_CaveArch", "SM_CaveRidge", "SM_CaveCeilingA", "SM_CaveCeilingB")},
         **{n: (40,) for n in ("SM_CaveColumn", "SM_PuzzlePrism", "SM_CrystalBarrier", "SM_ShadowGate", "SM_CaveCrystalL")},
         **{n: (35,) for n in ("SM_CrackEdgeA", "SM_CrackEdgeB", "SM_CrackCorner", "SM_CaveCrystalM", "SM_CaveBoulder")},
         **{"SM_CaveFloorSlab" + s: (25,) for s in "ABC"}}


# ---------------------------------------------------------------------------
# Vistas previas
# ---------------------------------------------------------------------------

CRACK, PIT = (30, 370, -1500, 800), (-1000, -400, -520, 80)     # gran grieta y foso de un prisma en el rincón de muestra


def nook():
    """Rincón montado con las mismas reglas que el juego."""
    items = [("SM_CaveWallCorner", (-1300, 800, 0), 0, 1.0), ("SM_CaveArch", (-700, 800, 0), 0, 1.0), ("SM_CrystalBarrier", (-700, 830, 0), 0, 1.0),
             ("SM_CaveArch", (900, 800, 0), 0, 1.0), ("SM_ShadowGate", (900, 830, 0), 0, 1.0)]
    items += [("SM_CaveRidge", (1500, 460 - 400 * i, 0), 90 + 180 * (i % 2), 1.0) for i in range(4)]
    items += [("SM_CaveWall" + n, (x, 800, 0), 0, 1.0) for n, x in (("A", -100), ("B", 300), ("A", 1500), ("B", 1900))]
    items += [("SM_CaveWall" + "BA"[i % 2], (-1300, 400 - 400 * i, 0), 90, 1.0) for i in range(5)]
    for i in range(5):
        for j in range(4):
            items.append(("SM_CaveCeiling" + "AB"[(i + j) % 2], (-900 + 800 * i, 400 - 800 * j, HEIGHT), 90 * ((i * 2 + j) % 4), 1.0))
    for rect in (CRACK, PIT):
        items += zk.around_rect(*rect, ("SM_CrackEdgeA", "SM_CrackEdgeB"), "SM_CrackCorner")
    px, py = (PIT[0] + PIT[1]) / 2, (PIT[2] + PIT[3]) / 2
    items += [("SM_PuzzlePrism", (px, py, 0), 0, 1.0)] + swamp.marks_at("Star", px, py)
    for n, x, y, yaw, s in (("StalactitesA", -350, 300, 20, 1.0), ("StalactitesB", -900, 100, 70, 1.0), ("StalactitesA", 300, 500, 200, 1.0), ("StalactitesB", 700, 100, 10, 1.0),
                            ("StalactitesA", 900, -500, 90, 1.0), ("StalactitesB", 100, -200, 130, 1.0)):
        items.append(("SM_" + n, (x, y, HEIGHT), yaw, s))
    for n, x, y, yaw, s in (("CaveColumn", 620, 330, 30, 1.0), ("CaveColumn", -1120, -860, 200, 1.0), ("StalagmitesA", -1130, 420, 40, 1.0), ("StalagmitesB", -160, 560, 0, 1.0),
                            ("StalagmitesA", 1340, 250, 200, 1.0), ("StalagmitesB", 560, -380, 120, 1.1), ("CaveCrystalL", -1130, 610, 20, 1.0), ("CaveCrystalM", -240, 640, 200, 1.0),
                            ("CaveCrystalS", -300, 520, 40, 1.0), ("CaveCrystalM", 500, 560, 90, 1.0), ("CaveCrystalS", 540, -300, 10, 1.2), ("CaveCrystalL", 1330, 470, 140, 0.9),
                            ("CaveCrystalS", -1150, -560, 0, 1.0)):
        items.append(("SM_" + n, (x, y, 0), yaw, s))
    return items


LAMPS = [((-1080, 540, 190), "#7a8cff", 9e6), ((-260, 560, 150), "#b080ff", 6e6), ((500, 480, 150), "#8f8cff", 6e6), ((1290, 400, 190), "#7a8cff", 8e6),
         ((-700, 640, 170), "#9aa0ff", 5e6), ((-700, -420, 280), "#d0a8ff", 4e6)]


def previews(out, objs, repo, report, bld):
    import zone_preview as zp

    for o in objs.values():
        zp.paint(o, "cave")
        o.hide_render = True
    marks = {}
    for n in ("SM_MarkSun", "SM_MarkMoon", "SM_MarkStar"):
        marks[n] = swamp.BUILDERS[n](0).finish(n).to_object(n)
        zp.paint(marks[n], "cave")
        marks[n].hide_render = True
        marks[n + "_Off"] = zp.unlit(marks[n], "cave", "#9d98b6")
    every = {**objs, **marks}
    figure = zp.alba(bld, repo)
    lit = lambda kind, note="_Off": [("SM_PuzzlePrism", (0, 0, 0), 0)] + [(n, q, w) for n, q, w, _s in swamp.marks_at(kind, 0, 0, note=note)]
    apart = [(n, (p[0] * 1.22, p[1], (p[2] + 26) * 1.25), 0) for n, p in PIVOTS.items()]
    turned = lambda parts, yaw=90: [(n, (-p[1], p[0], p[2]), w + yaw) for n, p, w in parts]
    head = "Cueva de Prisma: piezas de entorno (Alba, 169 cm)"
    paths = [zp.catalog(out, "cave", every, figure, BUDGET, "cueva_piezas1", head, [
        [("SM_CaveWallA", 90), ("SM_CaveWallB", 90), ("SM_CaveWallCorner", 45), ("SM_CaveWallEnd", 90), None, ("SM_CaveColumn", 0)],
        [("SM_CaveArch", [("SM_CaveArch", (0, 0, 0), 90), ("SM_CrystalBarrier", (-30, 0, 0), 90)], "con la barrera"), None, ("SM_CaveRidge", 90),
         ("SM_CaveArch", [("SM_CaveArch", (0, 0, 0), 90), ("SM_ShadowGate", (-30, 0, 0), 90)], "con la puerta de sombra")],
        [("SM_CaveCeilingA", 0), ("SM_CaveCeilingB", 0), None, ("SM_StalactitesA", 0), ("SM_StalactitesB", 90)]],
        raise_by={"SM_CaveCeilingA": 330.0, "SM_CaveCeilingB": 330.0, "SM_StalactitesA": 330.0, "SM_StalactitesB": 330.0}, tilt=(4, 4, -30), cap=620)]
    paths.append(zp.catalog(out, "cave", every, figure, BUDGET, "cueva_piezas2", head, [
        [("SM_PuzzlePrism", lit("Sun", ""), "Sol"), ("SM_PuzzlePrism", lit("Moon"), "Luna"), None, ("SM_CrackEdgeA", 90), ("SM_CrackEdgeB", 90), ("SM_CrackCorner", 45)],
        [("SM_CrystalBarrier", 90), None, ("SM_CrystalBarrierP1", turned(apart), "P1 a P8, separados")],
        [("SM_CaveCrystalS", 0), ("SM_CaveCrystalM", 0), ("SM_CaveCrystalL", 0), None, ("SM_StalagmitesA", 0), ("SM_StalagmitesB", 0)]],
        raise_by={"SM_PuzzlePrism": 460.0, "SM_CrackEdgeA": 470.0, "SM_CrackEdgeB": 470.0, "SM_CrackCorner": 470.0}, tilt=(14, 8, 8), cap=620))
    grow = lambda q: (q[0] - 12, q[1] + 12, q[2] - 12, q[3] + 12)
    paths.append(zp.scene(out, "cave", every, nook(), figure, (-230, -380, 0), 60, [grow(CRACK), grow(PIT)], "cueva_rincon",
                          [((-330, -1080, 300), (-60, 500, 330), 95), ((1150, -760, 330), (-420, 420, 420), 90)], fog=1.6, lamps=LAMPS, sun_shadow=False, pit=DEEP))
    zp.materials("cave")
    high = lambda n: HEIGHT if n[3:].startswith(("CaveCeiling", "Stalactites")) else 110.0 if n.startswith("SM_Crack") else 0.0
    report["lod_jumps"], sheets = zp.lod_jumps(out, "cave", objs, figure, [(n, m, -65, high(n)) for n, m in JUMPS.items()], "cueva_lod")
    return paths + sheets


# ---------------------------------------------------------------------------
# Comprobaciones propias, sobre los FBX exportados
# ---------------------------------------------------------------------------

def check(bld, out_root, report):
    import os

    import bpy

    import nature as nat

    def points(name):
        bld.import_fbx(os.path.join(out_root, "Art", "export", f"{name}.fbx"))
        return nat.arrays(next(o for o in bpy.data.objects if o.type == "MESH"))["co"]

    out, errors = report.setdefault("cave", {}), report["errors"]
    whole = None
    for base, tris in BUDGET.items():
        for lod in range(len(tris)):
            name = sk.vil.lod_name(base, lod)
            if base.startswith(("SM_CaveCeiling", "SM_Stalactites")):
                low = HEIGHT + float(points(name)[:, 2].min())
                out[name] = {"clear_cm": round(low, 1)}
                bad = low < CLEAR
            elif base in ("SM_CaveWallA", "SM_CaveWallB", "SM_CaveWallC", "SM_CaveWallD", "SM_CaveArch", "SM_CaveWallCorner"):
                co = points(name)
                inward = -co[:, 1] if base != "SM_CaveWallCorner" else np.minimum(-co[:, 1], co[:, 0])
                body = (co[:, 2] > 0) & (co[:, 2] < 200)
                out[name] = {"reach_low_cm": round(float(inward[body].max()), 1), "reach_cm": round(float(inward.max()), 1)}
                bad = out[name]["reach_low_cm"] > {"SM_CaveWallCorner": 120, "SM_CaveWallD": 125}.get(base, 65) or out[name]["reach_cm"] > 170
                if base == "SM_CaveArch":
                    hole = (np.abs(co[:, 0]) < 310) & (co[:, 2] > 2) & (co[:, 2] < 355) & (co[:, 1] < 110)  # el túnel del fondo sí se estrecha
                    out[name]["inside_mouth"] = int(hole.sum())
                    bad = bad or hole.any()
            elif base.startswith("SM_CaveFloorSlab"):
                out[name] = {"above_cm": round(float(points(name)[:, 2].max()), 1)}
                bad = out[name]["above_cm"] > 4.0
            elif base == "SM_CaveRidge":
                co = points(name)
                out[name] = {"reach_low_cm": round(float(np.abs(co[(co[:, 2] > 0) & (co[:, 2] < 200), 1]).max()), 1), "long_cm": round(float(np.abs(co[:, 0]).max() * 2), 1)}
                bad = out[name]["reach_low_cm"] > 75 or out[name]["long_cm"] > 415
            elif base.startswith("SM_Crack"):
                co = points(name)
                top = co[co[:, 2] > -30]
                over = top[:, 1].min() if base != "SM_CrackCorner" else np.maximum(-top[:, 0], top[:, 1])[(top[:, 0] > 0) & (top[:, 1] < 0)].min(initial=0)
                out[name] = {"above_cm": round(float(co[:, 2].max()), 1), "over_void_cm": round(float(-over), 1), "deep_cm": round(float(co[:, 2].min()), 1)}
                bad = out[name]["above_cm"] > 7 or out[name]["over_void_cm"] > (10 if base != "SM_CrackCorner" else 16)
            elif base == "SM_CrystalBarrier" and lod == 0:
                co = points(name)
                whole, bad = (co.min(axis=0), co.max(axis=0)), False
            else:
                continue
            if bad:
                errors.append(f"{name}: fuera de medida {out[name]}")
    parts = [points(n) + p for n, p in PIVOTS.items()]
    box = np.vstack(parts)
    gap = float(np.abs(np.vstack([box.min(axis=0) - whole[0], box.max(axis=0) - whole[1]])).max())
    out["barrier_parts_gap_cm"] = round(gap, 2)
    report["pivots"] = {n: p.tolist() for n, p in PIVOTS.items()}
    if gap > 3.0:
        errors.append(f"SM_CrystalBarrier: los trozos no la rehacen ({gap:.1f} cm)")


def run(args, spec, repo, out_root, report, bld):
    sheets = lambda out, objs: previews(out, objs, repo, report, bld)
    sk.run(args, spec, repo, out_root, report, bld, BUDGET, BUILDERS, sheets, SINKS)
    if args.mode == "previews":
        return
    check(bld, out_root, report)
    report["ok"] = not report["errors"]
