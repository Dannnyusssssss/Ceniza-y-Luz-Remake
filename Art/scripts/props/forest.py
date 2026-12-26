"""Bosque: rocas, ruinas, piedra hincada, setas y flores de sombra (SM_*, mallas fijas que se repiten por instancias).

- SM_RockA (40 cm), SM_RockB (90) y SM_RockC (160), con el musgo en el canal A.
- SM_RuinWallA y SM_RuinWallB (rota): módulos de 250 cm a lo largo de X, de 106 de grueso y tres hiladas de sillares hasta 182. Las juntas
  del límite son las mismas en los dos: valen en cualquier orden, todos con el mismo giro.
- SM_RuinEnd: pilar roto que tapa los extremos de un tramo. SM_RuinPillar: pilar alto de 120 x 100 x 380.
- SM_StandingStone: piedra hincada de 45 x 80. SM_MushroomsA y SM_FlowersC: corro de setas y campanillas de sombra.
"""

import math

import numpy as np

import lod_kit
import scenery_kit as sk
from nature import smooth, unit
from sanctuary import lods, spike
from scenery_kit import Scenery, block_planes, rock_planes
from village import stem
from village_kit import Frame, X, Y, Z

BUDGET = {"SM_RockA": (360, 130), "SM_RockB": (800, 260, 110), "SM_RockC": (1300, 420, 140), "SM_RuinWallA": (2400, 1050, 430),
          "SM_RuinWallB": (2400, 1050, 430), "SM_RuinEnd": (1500, 600, 250), "SM_RuinPillar": (2400, 720, 200), "SM_StandingStone": (900, 260, 90),
          "SM_MushroomsA": (960, 240), "SM_FlowersC": (300, 90)}
MODULE = 250.0


# ---------------------------------------------------------------------------
# Rocas
# ---------------------------------------------------------------------------

# Peñas de cada roca: centro, semiejes y número de caras. Matas de musgo: centro, radios, grueso y cuánto puede bajar.
ROCKS = {"SM_RockA": ([((0, 0, 1), (23, 18, 26), 15)], [((-2, 1, 22), (12, 10), 3.0, 10.0)], 10.0),
         "SM_RockB": ([((-5, 0, 12), (44, 34, 45), 18), ((33, -17, -2), (20, 17, 25), 12)], [((-8, 3, 48), (24, 20), 5.0, 20.0),
                                                                                       ((34, -17, 18), (11, 10), 3.0, 9.0)], 24.0),
         "SM_RockC": ([((-14, 4, 26), (64, 52, 86), 21), ((44, -20, 2), (40, 34, 60), 15), ((-56, -36, -2), (25, 22, 33), 12)],
                      [((-16, 6, 98), (36, 30), 7.0, 34.0), ((44, -22, 52), (23, 19), 5.0, 20.0), ((-57, -36, 26), (13, 12), 3.5, 10.0)], 30.0)}


def rock(name, lod=0):
    seed = 6000 + 20 * list(ROCKS).index(name)
    k = Scenery(seed, lod)
    r = np.random.RandomState(seed + 1)
    masses, mats, deep = ROCKS[name]
    for i, (center, radii, count) in enumerate(masses):
        lean = r.uniform(-0.20, 0.20, 2)
        axes = [(1, 0, lean[0]), (0, 1, lean[1]), unit(np.array([-lean[0], -lean[1], 1.0]))]
        planes = rock_planes(radii, r, count, flat=0.78, rough=0.24) + [(-Z, center[2] + deep)]
        k.chisel("Stone", planes, center, axes, bevel=0.042 * float(np.mean(radii[:2])), floor=-6.0, wear=0.55, until=2 if i < 2 else 1, tone=0.45 + 0.1 * i)
    for i, (center, radius, thick, drop) in enumerate(mats):
        k.cushion(center, radius, thick, seed + 5 + i, drop=drop, until=2 if i == 0 else 1)
    k.ground_moss(low=-6.0, high=0.22 * float(sum(m[1][2] for m in masses[:1])) + 8.0, amount=0.85)
    k.bake(reach=40.0)
    return k


# ---------------------------------------------------------------------------
# Ruinas
# ---------------------------------------------------------------------------

COURSES = (-28.0, 60.0, 121.0, 182.0)
BORDER = (5.0, -5.0, 5.0)               # junta de cada hilada en el límite del módulo


class Beside:
    """Copias del módulo a los dos lados, para la oclusión de los bordes."""

    def __init__(self, k):
        co = np.array(k.co)
        self.co = np.vstack([co - X * MODULE, co + X * MODULE])
        self.faces = list(k.faces) + [tuple(i + len(co) for i in f) for f in k.faces]


def tight(k, planes, sides):
    """LOD 2 sin biseles: la junta se abre lo que ellos ocupaban, y se ve el fondo. `sides` = planos que retroceden (4, el asiento)."""
    if k.fine and k.lod == 2:
        for i in sides:
            planes[i] = (planes[i][0], planes[i][1] - (3.2 if i == 4 else 1.8))
    return planes


def finer(k, base, tone_of=(), beside=None):
    """Remate de los LOD 1 y 2: sin caras tapadas y con el color del LOD 0."""
    if k.lod:
        lod_kit.prune(k)
        lod_kit.match(k, base(), tone_of=tone_of, beside=beside)


def sill(k, x0, x1, z0, z1, r, seam=(False, False), chips=2, thick=106.0, cut=None):
    """Sillar que cruza todo el muro. `seam` = extremos que casan con el módulo vecino; `cut` = plano de rotura."""
    half = np.array([(x1 - x0) / 2 - 0.5, thick / 2 + r.uniform(-1.5, 3.0), (z1 - z0) / 2 - 0.4])
    planes = block_planes(half * 2, r, chips, 0.17, lean=0.018)
    for s, fixed in zip((-1, 1), seam):
        if fixed:
            planes[0 if s < 0 else 1] = (X * s, float(half[0]))
    if cut is not None:
        planes.append(cut)
    tight(k, planes, (0, 1, 4) if z0 in COURSES[:-1] and z1 in COURSES else (0, 1))
    k.chisel("Stone", planes, ((x0 + x1) / 2, r.uniform(-1.5, 1.5), (z0 + z1) / 2), bevel=4.2 if k.lod < 2 else 0.0, floor=-20.0, keep=7 if cut else 6, wear=0.85)


# Cortes interiores de cada hilada y lo que queda de la cuarta: (x0, x1, alto, inclinación de la rotura).
RUINS = {0: (((-46, 44), (-78, 8, 66), (-30, 58)), ((-100, -34, 34, 0.35), (-34, 18, 22, -0.5), (72, 112, 27, 0.3))),
         1: (((-62, 20), (-20, 60), (-68, 26)), ((66, 110, 30, 0.45),))}


def ruin_wall(variant, lod=0):
    seed = 6100 + 40 * variant
    k = Scenery(seed, lod)
    r = np.random.RandomState(seed + 1)
    inner, crown = RUINS[variant]
    k.fine = 2 if lod else 0
    k.box("Stone", (0, 0, 44), (MODULE, 86, 144), bevel=0, tone=0.2, shade=0.5, skip="xXzZ")
    joints = (0,)
    if lod:                                                    # detrás de la última hilada no hay nada: sin caras interiores se vería el otro lado
        upper = [((0, 0, 148), (MODULE, 90, 60))] if variant == 0 else [((-96, 0, 122), (50, 90, 8)), ((78, 0, 122), (92, 90, 8))]
        joints += lod_kit.backing(k, *([((0, 0, 46), (MODULE, 90, 148))] if lod == 2 else []), *upper)
    for i, (z0, z1) in enumerate(zip(COURSES, COURSES[1:])):
        cuts = [-MODULE / 2 + BORDER[i], *inner[i], MODULE / 2 + BORDER[i]]
        for j, (x0, x1) in enumerate(zip(cuts, cuts[1:])):
            if variant == 1 and i == 2 and j == 1:             # el hueco: un trozo de sillar y cascotes
                sill(k, x0, x0 + 46, z0, z0 + 40, r, chips=1, cut=(unit(np.array([0.75, 0.1, 1.0])), 14.0))
                for n, (x, y, z, size) in enumerate(((8, 22, 128, 24), (2, -24, 127, 22), (18, -2, 131, 17))):
                    k.chisel("Stone", rock_planes((size, size * 0.8, size * 0.62), r, 11) + [(-Z, z - 114.0)], (x, y, z), bevel=2.2 if lod < 2 else 0.0,
                             until=2 if lod else 1)
                continue
            cut = None
            if variant == 1 and i == 2 and j == 0:
                cut = (unit(np.array([1.0, 0.15, 0.9])), 44.0)
            if variant == 1 and i == 2 and j == 2:
                cut = (unit(np.array([-1.0, -0.2, 0.7])), 49.0)
            sill(k, x0, x1, z0, z1, r, (j == 0, j == len(cuts) - 2), chips=1 if i == 0 else 2, cut=cut)
    for x0, x1, high, tilt in crown:                           # restos de la cuarta hilada
        sill(k, x0, x1, 182, 182 + high, r, chips=2, thick=96.0, cut=(unit(np.array([tilt, 0.15, 1.0])), high * 0.30))
    seeds = r.randint(1 << 20, size=8)
    if variant == 0:
        k.cushion((44, 6, 183), (26, 36), 7.0, seeds[0], until=2)
        k.cushion((-70, -20, 208), (24, 22), 5.0, seeds[1], drop=14.0)
        k.creeper([(94, 40, 186), (92, 55, 168), (84, 56, 130), (92, 56, 96), (80, 57, 60), (86, 57, 26)], seeds[2], leaf=(11, 16), gap=7.0)
        k.creeper([(84, 50, 184), (70, 54, 158), (58, 54, 128), (62, 54, 104)], seeds[3], leaf=(10, 15), gap=7.0)
        k.creeper([(-60, -50, 184), (-64, -56, 150), (-54, -56, 112), (-62, -57, 78)], seeds[4], leaf=(11, 16), gap=7.0)
    else:
        k.cushion((-92, 4, 183), (22, 38), 7.0, seeds[0], until=2)
        k.cushion((-30, 26, 122), (22, 20), 5.0, seeds[1], drop=14.0)
        k.cushion((56, -26, 183), (18, 20), 5.0, seeds[2], drop=14.0)
        k.creeper([(-104, -46, 184), (-98, -56, 160), (-90, -56, 122), (-98, -57, 84), (-88, -58, 40)], seeds[3], leaf=(11, 16), gap=7.0)
        k.creeper([(38, 52, 176), (44, 56, 140), (36, 56, 104), (46, 57, 70)], seeds[4], leaf=(10, 15), gap=7.0)
    k.ground_moss(high=34.0, amount=0.85)
    k.bake(reach=55.0, extra=Beside(k))
    trim(k, 64.5)
    finer(k, lambda: ruin_wall(variant, 0), joints, Beside(k))
    return k


def trim(k, half):
    """Las hojas no salen más de 15 cm de la colisión a la altura del jugador."""
    k.co = [np.array([p[0], np.clip(p[1], -half, half), p[2]]) if 0 < p[2] < 180 else p for p in k.co]


def stack(k, r, levels, sizes, chips=2):
    """Hiladas de dos sillares, partidas a lo largo y a lo ancho por turnos."""
    for i, ((z0, z1), (sx, sy)) in enumerate(zip(zip(levels, levels[1:]), sizes)):
        t = r.uniform(0.42, 0.58)
        axis = i % 2
        whole = (sx, sy)[axis]
        for s, share in ((-1, t), (1, 1 - t)):
            size = [sx, sy, z1 - z0 - 0.8]
            size[axis] = whole * share - 0.8
            at = [r.uniform(-1, 1), r.uniform(-1, 1), (z0 + z1) / 2]
            at[axis] = s * (whole / 2 - size[axis] / 2)
            k.chisel("Stone", tight(k, block_planes(size, r, chips, 0.15, lean=0.02), (2 * axis + (s < 0), 4)), at,
                     bevel=4.4 if k.lod < 2 or not k.fine else 0.0, floor=-20.0, keep=6, wear=0.85)


def ruin_end(lod=0):
    k = Scenery(6200, lod)
    r = np.random.RandomState(6201)
    k.fine = 2 if lod else 0
    joints = lod_kit.backing(k, ((0, 0, 75), (109, 109, 206)), ((0, 0, 7), (119, 119, 72))) if lod == 2 else ()
    stack(k, r, (-28, 46, 106, 164), ((134, 134), (125, 125), (122, 122)))
    k.chisel("Stone", block_planes((122, 122, 58), r, 1, 0.2) + [(unit(np.array([0.55, 0.30, 1.0])), 20.0), (unit(np.array([-0.5, 0.8, 0.7])), 48.0)],
             (0, 0, 193), bevel=4.6 if lod < 2 else 0.0, keep=8)
    k.cushion((-18, -30, 214), (30, 26), 6.0, 61, drop=22.0, until=2)
    k.cushion((58, -58, 47), (10, 12), 3.0, 62)
    k.creeper([(-40, -58, 200), (-46, -64, 168), (-34, -64, 128), (-42, -65, 88), (-30, -66, 50)], 63, leaf=(11, 16), gap=7.0)
    k.ground_moss(high=34.0, amount=0.85)
    k.bake(reach=55.0)
    trim(k, 69.5)
    finer(k, lambda: ruin_end(0), joints)
    return k


def ruin_pillar(lod=0):
    """Pilar alto para los lados de una barrera: base, fuste, espiga de luz tallada y remate roto."""
    k = Scenery(6240, lod)
    r = np.random.RandomState(6241)
    stack(k, r, (-28, 40), ((146, 126),))
    stack(k, r, (40, 116, 192, 268, 338), ((128, 108), (125, 105), (123, 104), (124, 104)), chips=1)
    k.ashlar((0, 0, 352), (150, 130, 28), r, chips=4, chip=0.45, bevel=5.0)
    k.chisel("Stone", block_planes((112, 94, 66), r, 2, 0.25) + [(unit(np.array([0.5, -0.35, 1.0])), 22.0), (unit(np.array([-0.8, -0.4, 0.6])), 44.0)],
             (0, 0, 398), bevel=5.0, keep=8)
    for s in (-1, 1):
        n = X * s
        spike(k, "Stone", Frame(n * 60.0, np.cross(Z, n), Z), 0, 232, 84, depth=5.5)
    k.cushion((20, 18, 423), (28, 24), 6.0, 71, drop=24.0, until=2)
    k.cushion((-62, -48, 367), (14, 18), 5.0, 72, drop=10.0)
    k.creeper([(64, -40, 366), (70, -50, 340), (62, -53, 300), (54, -53, 250), (60, -54, 200), (48, -54, 150)], 73, leaf=(11, 16), gap=7.0)
    k.creeper([(-64, 30, 160), (-63, 38, 110), (-65, 24, 70), (-66, 32, 36)], 74, leaf=(11, 16), gap=7.0)
    k.ground_moss(high=34.0, amount=0.85)
    k.bake(reach=60.0)
    return k


def standing_stone(lod=0):
    """Piedra hincada: losa alta que se estrecha, con el filo de arriba inclinado."""
    k = Scenery(6280, lod)
    r = np.random.RandomState(6281)
    planes = [(unit(np.array([1.0, 0.03, 0.040])), 25.0), (unit(np.array([-1.0, 0.05, 0.030])), 25.5), (unit(np.array([0.04, 1.0, 0.050])), 44.0),
              (unit(np.array([-0.05, -1.0, 0.060])), 44.0), (unit(np.array([0.10, 0.42, 1.0])), 90.0), (-Z, 113.0),
              (unit(np.array([0.2, -0.75, 1.0])), 93.0), (unit(np.array([1.0, 0.9, 0.25])), 47.0), (unit(np.array([-1.0, -0.95, 0.30])), 46.5),
              (unit(np.array([0.9, -0.8, -0.3])), 47.5), (unit(np.array([-1.0, 0.7, -0.35])), 46.0), (unit(np.array([-0.9, 0.25, 1.0])), 82.0),
              (unit(np.array([1.0, 0.1, 0.8])), 74.0)]
    k.chisel("Stone", planes, (0, 0, 85), bevel=2.6, floor=-20.0, tone=0.5, wear=0.5)
    for center, size in (((20, -34, 1), (15, 17, 13)), ((-19, 38, 0), (14, 13, 11))):  # calzos al pie
        k.chisel("Stone", rock_planes(size, r, 11) + [(-Z, 24.0)], center, bevel=1.8, floor=-6.0, until=1)
    k.cushion((0, -12, 172), (17, 22), 5.0, 81, drop=18.0, until=2)
    k.creeper([(27, 28, 8), (28, 18, 48), (26, 26, 84), (24, 12, 116)], 82, leaf=(9, 13), gap=8.0)
    k.ground_moss(high=48.0, amount=0.9)
    k.bake(reach=45.0)
    return k


# ---------------------------------------------------------------------------
# Setas y flores
# ---------------------------------------------------------------------------

# Seta: base (x, y), alto, radio del sombrero, inclinación (grados) y rumbo.
CAPS = [((0, 0), 47, 21, 5, 40), ((21, 9), 33, 15, 13, 20), ((-17, 13), 27, 13.5, 15, 145), ((7, -20), 21, 11, 17, 285), ((-19, -12), 14, 8.5, 19, 215),
        ((27, -12), 12, 7.5, 16, 330)]


def mushrooms(lod=0):
    """Corro de setas de sombrero ancho con el borde claro. Tono: 0 pie y láminas, 0,55 borde y 1 sombrero."""
    k = Scenery(6320, lod)
    for i, ((x, y), h, cap, lean, heading) in enumerate(CAPS):
        a, b = math.radians(lean), math.radians(heading)
        axis = np.array([math.sin(a) * math.cos(b), math.sin(a) * math.sin(b), math.cos(a)])
        base = (x, y, 0)
        foot = 0.15 * h + 1.6
        sides = 9 if i < 3 else 7
        if lod == 0:
            k.lathe("Mushroom", [(foot * 1.25, -5), (foot, 0.18 * h), (foot * 0.68, 0.55 * h), (foot * 0.78, 0.84 * h)], sides, base, axis=axis, tone=0.0,
                    shade=0.92, crease=80)
            k.lathe("Mushroom", [(foot * 0.70, 0.80 * h), (cap * 0.94, 0.74 * h)], sides + 2, base, axis=axis, tone=0.12, shade=0.62)
            k.lathe("Mushroom", [(cap * 0.94, 0.74 * h), (cap, 0.78 * h), (cap * 0.90, 0.86 * h)], sides + 2, base, axis=axis, tone=0.55, crease=80)
            k.lathe("Mushroom", [(cap * 0.90, 0.86 * h), (cap * 0.62, 0.86 * h + cap * 0.24), (cap * 0.24, 0.86 * h + cap * 0.40), (0, 0.86 * h + cap * 0.44)],
                    sides + 2, base, axis=axis, tone=1.0 - 0.06 * i, crease=80)
        else:
            k.lathe("Mushroom", [(foot * 1.2, -5), (foot * 0.8, 0.84 * h)], 4, base, axis=axis, tone=0.0, shade=0.92, reduce=False)
            k.lathe("Mushroom", [(foot * 0.7, 0.80 * h), (cap, 0.76 * h)], 6, base, axis=axis, tone=0.12, shade=0.62, reduce=False)
            k.lathe("Mushroom", [(cap, 0.76 * h), (cap * 0.70, 0.86 * h + cap * 0.20), (0, 0.86 * h + cap * 0.44)], 6, base, axis=axis,
                    tone=0.92 - 0.06 * i, crease=80, reduce=False)
    k.bake(reach=26.0)
    return k


def flowers(lod=0):
    """Campanillas de sombra: tallos arqueados con flores que cuelgan y hojas anchas en la base."""
    k = Scenery(6360, lod)
    r = np.random.RandomState(6361)
    for i in range(4):
        a = 2 * math.pi * i / 3 + r.uniform(-0.3, 0.3) if i else 0.6
        out = np.array([math.cos(a), math.sin(a), 0.0])
        high = 34.0 if i == 0 else r.uniform(23, 29)
        root = out * (2.0 if i == 0 else 5.0) - Z * 4.0
        path = [root, root + out * 2 + Z * (high * 0.62), root + out * 9 + Z * high, root + out * 17 + Z * (high * 0.90)]
        k.seed()
        stem(k, path if lod == 0 else [path[0], path[2], path[3]], 1.3 if lod == 0 else 2.0, 0.30, 0.7)
        tone = 0.30 + 0.45 * r.rand()
        bells = 4 if i == 0 else 3
        for j in range(bells):
            t = (j + 0.6) / bells
            p = path[1] * (1 - t) ** 2 * 0.4 + path[2] * (1 - 0.4 * (1 - t) ** 2 - t ** 2) + path[3] * t ** 2
            size = (6.4 - 1.5 * t) * (1.0 if lod == 0 else 1.25)
            hang = unit(-Z + out * 0.35)
            e1 = unit(np.cross(hang, Y if abs(hang[1]) < 0.9 else X))
            e2 = np.cross(hang, e1)
            if lod and j % 2:
                continue
            k.seed()
            for q in range(4 if lod == 0 else 2):              # campana: cuatro pétalos que se abren abajo
                b = 2 * math.pi * q / (4 if lod == 0 else 2) + j
                ray, side = e1 * math.cos(b) + e2 * math.sin(b), e2 * math.cos(b) - e1 * math.sin(b)
                w = size * (0.55 if lod == 0 else 0.95)
                top = p + hang * 0.5
                co = [top, top + hang * size * 0.75 + ray * size * 0.42 + side * w, top + hang * size * 1.35 + ray * size * 0.72,
                      top + hang * size * 0.75 + ray * size * 0.42 - side * w]
                k.put("Petals", co, [ray - hang * 0.6, ray + side * 0.4, ray, ray - side * 0.4], [(0.5, 0), (1, 0.6), (0.5, 1), (0, 0.6)],
                      [(0, 1, 2), (0, 2, 3)], min(0.95, tone + 0.06 * j), 0.6 + 0.25 * t, [0.70, 0.95, 1.0, 0.95])
    k.seed()
    for i in range(9 if lod == 0 else 5):
        a = 2.4 * i + 0.9
        out = np.array([math.cos(a), math.sin(a), 0.0])
        length = r.uniform(17, 25) * (1.0 if lod == 0 else 1.15)
        k.leaf(out * r.uniform(1, 4) - Z * 3.5, out * r.uniform(0.7, 1.2) + Z * r.uniform(0.6, 1.0), Z * 0.8 - out * 0.4, length, length * 0.42 * (1.0 if lod == 0 else 1.3),
               r.rand(), wind=(0.0, 0.3), shade=0.88, droop=0.38)
    k.free = True
    return k


BUILDERS = {**{n: (lambda lod, n=n: rock(n, lod)) for n in ROCKS}, "SM_RuinWallA": lambda lod: ruin_wall(0, lod),
            "SM_RuinWallB": lambda lod: ruin_wall(1, lod), "SM_RuinEnd": ruin_end, "SM_RuinPillar": ruin_pillar,
            "SM_StandingStone": standing_stone, "SM_MushroomsA": mushrooms, "SM_FlowersC": flowers}
SINKS = {"SM_RockA": (-16.0, -6.0), "SM_RockB": (-32.0, -18.0), "SM_RockC": (-38.0, -20.0), "SM_MushroomsA": (-9.0, -3.0), "SM_FlowersC": (-9.0, -3.0)}
LIMITS = {"SM_RuinWallA": (999, 50), "SM_RuinWallB": (999, 50), "SM_RuinEnd": (55, 55), "SM_RuinPillar": (60, 50), "SM_StandingStone": (22.5, 40)}


def row(names, length, y0=0.0):
    """Tramo de ruina de `length` cm: módulos estirados lo justo y un pilar en cada extremo."""
    n = max(1, int(round(length / MODULE)))
    step = length / n
    return [("SM_RuinWall" + names[i % len(names)], ((i - (n - 1) / 2) * step, y0, 0), 0, (step / MODULE, 1, 1)) for i in range(n)] + [
        ("SM_RuinEnd", (s * (length / 2 - 55), y0, 0), 0 if s < 0 else 180, 1) for s in (-1, 1)]


SHEETS = [
    {"name": "rocas", "items": [("SM_RockA", (0, -120, 0), 0, 1), ("SM_RockB", (0, -30, 0), 0, 1), ("SM_RockC", (0, 120, 0), 0, 1)], "figure": (-10, 260, 0),
     "cams": [(180, 14, 1.2), (30, 10, 1.2)], "size": (960, 520)},
    {"name": "ruina", "items": row("ABAB", 1000), "figure": (-120, 120, 0), "cams": [(110, 9, 1.5), (-75, 9, 1.5)], "size": (960, 520)},
    {"name": "ruina_modulos", "items": [("SM_RuinWallA", (-170, 0, 0), 0, 1), ("SM_RuinWallB", (170, 0, 0), 0, 1)], "figure": (0, 90, 0),
     "cams": [(90, 14, 1.35), (-100, 18, 1.35)], "size": (960, 520)},
    {"name": "pilares", "items": [("SM_RuinEnd", (0, -160, 0), 0, 1), ("SM_RuinPillar", (0, 40, 0), 0, 1), ("SM_StandingStone", (0, 200, 0), 0, 1)],
     "figure": (-60, -60, 0), "cams": [(180, 8, 1.1), (25, 10, 1.1)], "size": (900, 640)},
    {"name": "circulo", "items": [("SM_StandingStone", (300 * math.cos(math.radians(a)), 300 * math.sin(math.radians(a)), 0), a + 180 * (i % 2),
                                   (1, 1, 0.85 + 0.08 * (i * 37 % 5))) for i, a in enumerate((0, 36, 144, 180, 216, 252, 288, 324))],
     "figure": (0, 0, 0), "cams": [(90, 16, 1.2)], "size": (1200, 560)},
    {"name": "setas", "items": [("SM_MushroomsA", (0, -45, 0), 0, 1), ("SM_FlowersC", (0, 45, 0), 0, 1), ("SM_MushroomsA_LOD1", (60, -45, 0), 0, 1),
                                ("SM_FlowersC_LOD1", (60, 45, 0), 0, 1)], "cams": [(180, 24, 1.1), (150, 10, 1.2)], "size": (900, 560)},
    {"name": "lod_bosque", "items": lods("SM_RuinWallB", 200) + [(n, (300, y, 0), a, s) for n, (_x, y, _z), a, s in lods("SM_RockC", 220)]
     + [(n, (-200, y, 0), a, s) for n, (_x, y, _z), a, s in lods("SM_StandingStone", 110)], "cams": [(178, 22, 1.4)], "size": (1500, 700)},
]


def run(args, spec, repo, out_root, report, bld):
    sk.run(args, spec, repo, out_root, report, bld, BUDGET, BUILDERS, SHEETS, SINKS, LIMITS)
