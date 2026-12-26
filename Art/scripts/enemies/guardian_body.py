"""Guardián de Cristal: volúmenes del cuerpo (SK_Guardian), la coraza (SK_GuardianArmor), la púa y el fragmento.

Un capullo de cristal que flota: tronco oscuro forrado de placas superpuestas, núcleo dorado en un engaste de varias capas, cinco
pétalos de dos tramos que nacen junto al pecho, se doblan en un codo y caen; faldar de placas, cola de tres hebras torcidas y una
cabeza en capullo entreabierto con una sola rendija encendida. Medidas en cm, +X adelante, +Y su izquierda.
"""

import math

import numpy as np

from guardian_kit import Stock, Z, catmull, unit

CORE = np.array([42.0, 0.0, 232.0])
AIM = unit(np.array([1.0, 0.0, 0.10]))                         # hacia dónde mira el núcleo

# Pétalos: rumbo (grados), nacimiento, comba del brazo, codo, comba de la hoja y punta, en (radio, alto); semiancho de la hoja y tono (0 violeta, 1 azul, 2 pálido).
PETALS = {"front": (0, (30, 172), (58, 176), (84, 160), (108, 122), (122, 56), 33, 2.0),
          "left": (66, (34, 196), (84, 244), (122, 304), (178, 280), (232, 176), 45, 1.0),
          "right": (-70, (34, 196), (86, 240), (126, 296), (180, 268), (226, 160), 45, 1.0),
          "backleft": (142, (30, 200), (80, 252), (116, 312), (172, 292), (226, 192), 43, 0.0),
          "backright": (-138, (30, 200), (78, 256), (112, 318), (166, 302), (222, 204), 43, 0.0)}
HEAD = (np.array([-18.0, 0.0, 303.0]), np.array([13.0, 0.0, 392.0]))
BUD = [(0, 15), (0.14, 31), (0.34, 39), (0.55, 37), (0.75, 26), (0.90, 12), (1, 3)]
# Valvas de la coraza: nombre, rumbo, (radio, alto) de arriba abajo, semiancho (o izquierda y derecha), hueso del que cuelga y curvatura.
VALVES = (("skirt_l", 40, ((74, 214), (100, 176), (106, 128), (88, 52)), (28, 58, 52, 0), "hips", 1.0), ("skirt_r", -42, ((74, 210), (99, 172), (104, 124), (90, 60)), (28, 58, 51, 0), "hips", 1.0),
          ("skirt_bl", 110, ((74, 208), (103, 170), (106, 122), (84, 58)), (30, 62, 53, 0), "hips", 1.0), ("skirt_br", -112, ((74, 212), (103, 174), (107, 126), (88, 50)), (30, 62, 54, 0), "hips", 1.0),
          ("skirt_b", 180, ((76, 206), (103, 168), (106, 116), (80, 40)), (28, 58, 50, 0), "hips", 1.0),
          ("breast_l", 17, ((68, 312), (88, 276), (98, 232), (80, 178)), ((16, 34, 36, 0), (13, 27, 29, 0)), "chest", 0.9), ("breast_r", -17, ((66, 318), (87, 280), (96, 236), (80, 184)), ((13, 27, 29, 0), (16, 34, 36, 0)), "chest", 0.9),
          ("shoulder_l", 104, ((84, 344), (134, 318), (152, 268), (132, 206)), (16, 37, 34, 0), "chest", 0.5), ("shoulder_r", -106, ((84, 342), (136, 316), (154, 262), (136, 200)), (16, 37, 34, 0), "chest", 0.5),
          ("back", 181, ((56, 326), (92, 292), (102, 244), (84, 188)), (18, 34, 32, 0), "chest", 0.8),
          ("hood_l", 88, ((10, 404), (40, 386), (58, 344), (50, 292)), (9, 52, 74, 30), "head", 1.0), ("hood_r", -88, ((10, 401), (39, 383), (57, 340), (50, 288)), (9, 52, 74, 30), "head", 1.0))


def heading(deg):
    a = math.radians(deg)
    return np.array([math.cos(a), math.sin(a), 0.0])


def ramp(x, a, b):
    t = min(1.0, max(0.0, (x - a) / (b - a)))
    return t * t * (3 - 2 * t)


def two(a, b, t):
    return {a: 1.0 - t, b: t} if 0 < t < 1 else {b if t >= 1 else a: 1.0}


def petal_points(name):
    deg, *rz, _w, _tone = PETALS[name]
    d = heading(deg)
    return d, [d * r + Z * z for r, z in rz]


def petal_joints(name):
    """Cabezas de los tres huesos y punta del último."""
    _d, (p0, _m, p1, m2, p2) = petal_points(name)
    blade = catmull([p1, m2, p2], [0, 0.42, 1])
    return p0, p1, blade[1], p2


def trunk(q, _s=0):
    z = q[2]
    return two("hips", "chest", ramp(z, 158, 196)) if z < 280 else two("chest", "neck", ramp(z, 286, 304))


# ---------------------------------------------------------------------------
# Piezas
# ---------------------------------------------------------------------------

def cluster(k, at, out, size, count, seed, bone, spread=0.75, tone=0.0, slot="Body"):
    """Cristal joven que crece en una junta: una aguja mayor y otras alrededor, todas inclinadas hacia fuera."""
    r = np.random.RandomState(300 + seed)
    out = unit(np.asarray(out, float))
    a = unit(np.cross(out, (0.3, 0.2, 0.9)))
    b = np.cross(out, a)
    for i in range(count):
        q = 2.4 * i + r.uniform(0, 0.8)
        lean = 0.0 if i == 0 else spread * r.uniform(0.6, 1.0)
        away = a * math.cos(q) + b * math.sin(q)
        d = unit(out + away * lean)
        long = size * (1.0 if i == 0 else r.uniform(0.38, 0.72))
        base = np.asarray(at, float) + away * size * (0.0 if i == 0 else 0.17) - d * size * 0.06
        k.needle(base, base + d * long * 1.18, long * r.uniform(0.15, 0.20), kind="young", bone=bone, slot=slot, seed=seed * 20 + i, sides=5 if i < 2 else 4,
                 bevel=0.15 if size * (1 if i == 0 else 0.5) > 19 else 0.0, tone=tone)


def core(k):
    """Núcleo y engaste: fondo oscuro, piedra tallada, aro de luz, bisel en bloques, aro exterior y garras desiguales."""
    x = unit(np.cross(Z, AIM))                                 # +Y
    y = np.cross(AIM, x)
    at = lambda a, r, h: CORE + (x * math.cos(a) + y * math.sin(a)) * r + AIM * h
    k.gem(CORE - AIM * 7, (9, 34, 34), kind="void", bone="chest", slot="Body", sides=12, rows=4, axis=AIM)
    k.gem(CORE + AIM * 5, (21, 24, 24), kind="core", bone="core", sides=10, rows=7, axis=AIM, dense=1.3)
    k.hoop(CORE + AIM * 1, AIM, 27.5, [(-1.4, 0), (1.4, 0), (1.0, 3.2), (-1.0, 3.2)], kind="ember", slot="Glow", bone="chest", count=22)
    k.hoop(CORE, AIM, 34.0, [(-5.0, -5), (6, -6), (7.4, 3), (2.4, 10.5), (-3.8, 8)], blocks=9, dent=0.20, seed=1, dense=1.2)
    k.hoop(CORE - AIM * 7, AIM, 44.5, [(-6, -5), (6.5, -9), (8, -2), (1.5, 5.5), (-5, 5)], blocks=13, dent=0.24, seed=2)
    for i, (deg, long) in enumerate(((14, 1.0), (62, 0.80), (118, 1.0), (163, 0.86), (207, 1.0), (252, 0.62), (301, 1.0), (338, 0.72))):
        a = math.radians(deg)
        k.leaf([at(a, 56, -20), at(a, 51, 2), at(a, 40, 14), at(a, 40 - 17 * long, 13)], [at(a, 1, 0.3) - CORE, at(a, 1, 0.8) - CORE, AIM, AIM], [(0, 5), (0.35, 7.5), (0.7, 5.5), (1, 0)], 5.0, kind="claw",
               rows=6, ridge=1.6, seed=30 + i, cols=(0.14, 0.85), facet=0.3, dense=1.2)


def torso(k):
    k.strand([(-8, 0, 126), (-8, 0, 176), (-5, 0, 222), (-7, 0, 264), (-14, 0, 300)], [(0, 38), (0.26, 34), (0.5, 46), (0.74, 47), (0.9, 34), (1, 20)], bone=trunk, sides=11, rows=11,
             squash=[(0, 1.05), (0.26, 1.08), (0.6, 1.24), (1, 1.0)], seed=1, face=(1, 0, 0))
    core(k)
    for s in (1, -1):
        m = lambda x, y, z: (x, y * s, z)
        n = 0 if s > 0 else 1
        # Pectorales: salen de debajo del engaste y suben hasta el hombro.
        k.leaf([m(38, 26, 206), m(35, 50, 232), m(20, 72, 262), m(-2, 88, 292)], [m(1, 0.35, -0.1), m(0.9, 0.6, 0.1), m(0.62, 0.72, 0.35), m(0.3, 0.7, 0.7)],
               ([(0, 12), (0.3, 27), (0.65, 27), (0.9, 13), (1, 0)], [(0, 14), (0.3, 24), (0.65, 25), (0.9, 12), (1, 0)]), 10, rows=10, notches=1 + n, hollow=True, seed=40 + n, ridge=3.0, wrap=62, back=0.6)
        k.leaf([m(33, 10, 270), m(30, 32, 282), m(14, 58, 296), m(-8, 76, 312)], [m(1, 0.1, 0.45), m(0.8, 0.35, 0.6), m(0.5, 0.5, 0.7), m(0.2, 0.5, 0.9)],
               [(0, 8), (0.3, 16), (0.7, 15), (1, 0)], 8, rows=8, notches=1, hollow=True, seed=44 + n, ridge=2.4, wrap=40)
        # Costillas: tres placas que abrazan el talle, cada una bajo la anterior.
        for i in range(3):
            z = 202 - 15 * i
            k.leaf([m(37 - 3 * i, 5, z - 10), m(30 - 2 * i, 27 - 2 * i, z - 4), m(8, 45 - 4 * i, z + 5), m(-18, 45 - 4 * i, z + 14)], [m(1, 0.1, 0), m(0.8, 0.6, 0), m(0.3, 1, 0), m(-0.4, 1, 0)],
                   [(0, 5), (0.25, 10.5 - i), (0.7, 9 - i), (1, 0)], 6.5, bone=trunk, rows=7, hollow=True, seed=50 + 3 * n + i, ridge=1.8, cols=(0.16, 0.86))
        # Costados y omóplato.
        k.leaf([m(-2, 57, 274), m(-6, 58, 238), m(-8, 46, 196), m(-10, 40, 168)], [m(0, 1, 0.2), m(0, 1, 0), m(0, 1, -0.1), m(0, 1, 0)], [(0, 18), (0.3, 27), (0.7, 20), (1, 0)], 8, bone=trunk, rows=9,
               notches=1, hollow=True, seed=60 + n, wrap=48, ridge=2.5)
        k.leaf([m(-34, 14, 296), m(-46, 34, 276), m(-44, 50, 240), m(-34, 50, 204)], [m(-1, 0.1, 0.5), m(-1, 0.4, 0.2), m(-0.9, 0.6, 0), m(-0.8, 0.7, -0.1)], [(0, 10), (0.3, 24), (0.7, 20), (1, 0)], 9, rows=10,
               notches=2, hollow=True, seed=64 + n, wrap=46, ridge=3.0, back=0.6)
        shoulder(k, s)
    # Gorguera y quilla del vientre.
    k.leaf([(8, 0, 308), (27, 0, 293), (41, 0, 272), (47, 0, 262)], [(0.4, 0, 1), (0.8, 0, 0.7), (1, 0, 0.5), (1, 0, 0.4)], [(0, 15), (0.4, 19), (0.8, 10), (1, 0)], 7, rows=7, hollow=True, seed=70, ridge=3.5, wrap=30)
    k.leaf([(43, 0, 196), (40, 0, 178), (38, 0, 160), (46, 0, 136)], [(1, 0, 0), (1, 0, 0), (1, 0, 0.1), (1, 0, 0.3)], [(0, 9), (0.4, 14), (0.75, 10), (1, 0)], 7, bone="hips", rows=7, hollow=True, seed=71, ridge=3.0, wrap=30)
    # Espinazo: placas en cheurón que se montan de arriba abajo, con cristal entre ellas.
    for i, (z, w) in enumerate(((300, 17), (274, 23), (246, 24), (216, 20), (188, 16))):
        k.leaf([(-34, 0, z + 14), (-50, 0, z), (-60, 0, z - 20), (-72, 0, z - 40)], [(-0.7, 0, 0.9), (-1, 0, 0.4), (-1, 0, 0.3), (-1, 0, 0.5)], [(0, w * 0.6), (0.35, w), (0.75, w * 0.6), (1, 0)], 9, bone=trunk,
               rows=8, notches=i % 2, hollow=True, seed=74 + i, ridge=4.0, wrap=26)
    for i, (y, z, long) in enumerate(((15, 266, 40), (-17, 238, 48), (14, 206, 32))):
        cluster(k, (-56, y, z), (-1, y / 26, 0.5), long, 3, 10 + i, "chest", tone=0.2 * i)


def shoulder(k, s):
    """Hombrera: base oscura, tres placas grandes escalonadas y cristal joven (más en su izquierda)."""
    m = lambda x, y, z: (x, y * s, z)
    n = 0 if s > 0 else 1
    k.gem(m(-8, 74, 276), (26, 27, 24), kind="under", slot="Body", bone="chest", sides=9, rows=5, axis=(0, 0, 1))
    wide = (41, 36, 29)
    for i in range(3):
        lift, far = 13 - 13 * i, 7 * i
        k.leaf([m(-10, 36 + 9 * i, 300 + lift), m(-10, 72 + far, 303 + lift), m(-10, 98 + far, 284 + lift), m(-10, 112 + far + 3 * n, 250 + lift - 8 * n * (i == 0))],
               [m(0, -0.1, 1), m(0, 0.35, 1), m(0, 1, 0.55), m(0, 1, 0.05)],
               ([(0, wide[i] * 0.55), (0.3, wide[i]), (0.65, wide[i] * 0.92), (0.88, wide[i] * 0.45), (1, 0)], [(0, wide[i] * 0.6), (0.3, wide[i] * 0.94), (0.65, wide[i] * 0.86), (0.88, wide[i] * 0.5), (1, 0)]),
               11 - i, rows=11, notches=2 - (i + n) % 2, depth=0.2, hollow=i < 2, seed=90 + 5 * n + i, ridge=4.5 - i, wrap=[(0, 60), (0.5, 38), (1, 46)], back=0.5)
    for i, (x, z, long) in enumerate(((34, 266, 30), (-50, 270, 34))):
        cluster(k, m(x, 78, z), m(0.8 if x > 0 else -0.9, 0.7, 0.1), long, 3, 20 + 4 * n + i, "chest")
    if s > 0:
        cluster(k, m(-14, 66, 312), m(-0.25, 0.45, 1), 52, 5, 28, "chest", tone=0.4)
    else:
        cluster(k, m(-10, 60, 314), m(0.1, 0.3, 1), 28, 3, 29, "chest")


def petal(k, name):
    """Brazo forrado de placas, rodela en el codo y hoja con nervio, filo dentado y una segunda hoja más corta a un lado."""
    deg, *_rz, wide, tone = PETALS[name]
    d, (p0, m1, p1, m2, p2) = petal_points(name)
    across = np.cross(Z, d)
    bones = [f"petal_{name}_{i:02d}" for i in (1, 2, 3)]
    seed = 200 + 20 * list(PETALS).index(name)
    front = name == "front"
    size = 0.70 if front else 1.0
    r = np.random.RandomState(seed)
    arm = lambda t: catmull([p0, m1, p1], np.atleast_1d(t))
    under = unit(d * 0.75 - Z * 0.55) if not front else unit(d * 0.35 + Z)  # cara de fuera del brazo
    j1 = lambda q, s: two(bones[0], bones[1], ramp(s, 0.90, 1.0) * 0.4)
    k.leaf([*arm([0, 0.33, 0.66, 1.0])], under, [(0, 19 * size), (0.25, 31 * size), (0.6, 36 * size), (0.88, 29 * size), (1, 17 * size)], [(0, 15), (0.6, 13), (1, 9)], kind="plate", bone=j1, rows=9, notches=2, cols=(0.12, 0.80),
           depth=0.12, seed=seed, ridge=4, back=1.0, wrap=58, dark=0.35)
    if not front:                                              # placas montadas por fuera y por dentro
        off = lambda t, h: arm(t) + under * h
        k.leaf([*off([0.02, 0.22, 0.44, 0.66], 14)], under, [(0, 14), (0.35, 25), (0.75, 17), (1, 0)], 9, bone=bones[0], rows=9, notches=1, hollow=True, seed=seed + 1, ridge=3.5, wrap=36)
        k.leaf([*off([0.40, 0.60, 0.80, 1.02], 13)], under, [(0, 16), (0.35, 27), (0.75, 19), (1, 0)], 8, bone=bones[0], rows=9, notches=2, hollow=True, seed=seed + 2, ridge=3.0, wrap=38)
        k.leaf([*off([0.10, 0.35, 0.62, 0.92], -13)], -under, [(0, 12), (0.35, 23), (0.75, 17), (1, 0)], 8, bone=bones[0], rows=9, notches=1, hollow=True, seed=seed + 3, ridge=3.0, wrap=40)
    blade = lambda t: catmull([p1, m2, p2], np.atleast_1d(t))
    top = [unit(d * 0.25 + Z), unit(d * 0.7 + Z * 0.8), unit(d + Z * 0.45), unit(d + Z * 0.35)]
    fold = lambda q, s: two(bones[1], bones[2], ramp(s, 0.30, 0.56))
    shape = lambda a, b: [(0, wide * 0.40), (0.10, wide * 0.80), (0.30, wide * a), (0.52, wide * b), (0.78, wide * 0.44), (0.92, wide * 0.17), (1, 0)]
    pair = (shape(1.0, 0.86), shape(0.90, 0.80)) if deg >= 0 else (shape(0.90, 0.80), shape(1.0, 0.86))
    k.leaf([*blade([0, 0.25, 0.5, 0.75, 1.0])], top, pair, [(0, 11), (0.2, 9.5), (0.6, 5.5), (1, 1.6)], kind="petal", bone=fold, slot="Petal", rows=19, notches=3, depth=0.20, seed=seed + 4, ridge=[(0, 5), (0.7, 2.5), (1, 0)],
           edge=0.35, chevron=0.13, facet=0.75, back=0.6, cols=(0.08, 0.36, 0.66, 0.90), wrap=[(0, 60), (1, 95)], tone=tone, dense=1.1)
    side = -1 if r.rand() < 0.5 else 1                         # segunda hoja, por debajo y abierta hacia un lado
    lower = lambda t, w: blade(t)[0] + across * side * w * size - top[1] * 7
    k.leaf([lower(0.03, 9), lower(0.24, 28), lower(0.48, 44), lower(0.66, 50)], top[:3], [(0, wide * 0.25), (0.35, wide * 0.50), (0.7, wide * 0.34), (1, 0)], [(0, 7), (1, 1.5)], kind="petal", bone=lambda q, s: fold(q, 0.03 + 0.63 * s), slot="Petal",
           rows=11, notches=1, seed=seed + 5, ridge=2.5, edge=0.35, chevron=0.13, back=0.6, tone=tone * 0.7 + 0.1)
    raised = lambda t, h: blade(t)[0] + unit(d * 0.6 + Z * 0.8) * h
    k.leaf([raised(0.0, 11), raised(0.16, 10), raised(0.34, 7), raised(0.52, 4)], top[:3], [(0, 9 * size), (0.3, 13 * size), (0.7, 8 * size), (1, 0)], [(0, 8), (1, 2)], kind="plate", bone=lambda q, s: fold(q, 0.52 * s), rows=8, hollow=True, seed=seed + 6, ridge=3.0,
           chevron=0.16, light=0.25)
    # Codo: rodela que cubre el doblez y cristal joven.
    e, f = unit(p1 - m1), unit(m2 - p1)
    crown = unit(e - f + Z * 0.4)
    k.leaf([p1 - e * 30 * size + under * 15, p1 - e * 4 + unit(under + crown) * 17 * size, p1 + f * 16 + crown * 13 * size, p1 + f * 44 * size + top[1] * 9], [under, unit(under + crown), crown, top[1]] if not front else top[0],
           [(0, 8 * size), (0.3, 24 * size), (0.65, 21 * size), (1, 0)], 9, bone=lambda q, s: two(bones[0], bones[1], ramp(s, 0.35, 0.75)), rows=9, notches=1, hollow=True, seed=seed + 7, ridge=4.0, wrap=30)
    if not front:
        for i, sgn in enumerate((1, -1)):
            cluster(k, p1 + across * sgn * 17 - Z * 2, across * sgn * 0.8 + crown * 0.9 + d * 0.2, (36, 22)[(i + seed // 20) % 2], 3 if i else 4, 40 + seed // 20 * 2 + i, bones[0], tone=0.3 * tone)


def hips(k):
    """Cinturón en bloques y faldar de dos capas."""
    k.hoop((-8, 0, 176), (0.05, 0, 1), 37, [(-6, -6), (5, -8), (8, 0), (5, 8), (-6, 7)], blocks=11, dent=0.18, bone="hips", face=(1, 0, 0), seed=4, squash=1.08)
    r = np.random.RandomState(77)
    base = np.array([-8.0, 0.0, 0.0])
    for i, deg in enumerate((58, 100, 140, 180, 222, 262, 304, 18, -20)):  # capa de dentro, oscura y larga
        d = heading(deg)
        low = 62 + r.uniform(-9, 14)
        k.leaf([base + d * 30 + Z * 170, base + d * 46 + Z * 136, base + d * 42 + Z * 100, base + d * 36 + Z * low], d, [(0, 12), (0.3, 19), (0.65, 14), (1, 0)], 7, bone="hips", rows=7, notches=1, hollow=True, seed=110 + i, ridge=3, dense=0.75, cols=(0.12, 0.84),
               wrap=40, dark=0.45)
    for i, deg in enumerate((37, 80, 122, 163, 203, 245, 284, 325)):       # capa de fuera: ancha, con vuelo
        d = heading(deg)
        low, w = 90 + r.uniform(-12, 14), (27, 29, 26, 25, 25, 27, 29, 26)[i]
        k.leaf([base + d * 34 + Z * 190, base + d * 56 + Z * 166, base + d * 65 + Z * 132, base + d * 73 + Z * low], [d * 0.6 + Z * 0.8, d + Z * 0.4, d + Z * 0.1, d], [(0, w * 0.5), (0.28, w), (0.6, w * 0.8), (0.85, w * 0.36), (1, 0)],
               10, bone="hips", rows=9, notches=2, depth=0.2, seed=125 + i, ridge=4.5, wrap=48, back=0.5)
    for i, (deg, long) in enumerate(((60, 30), (143, 36), (222, 28), (300, 38))):
        d = heading(deg)
        cluster(k, base + d * 56 + Z * 172, d + Z * 0.5, long, 3, 60 + i, "hips", tone=0.2)


TAIL = [(-8, 0, 140), (-8, 3, 108), (-10, 7, 76), (-20, 10, 44), (-42, 8, 18)]


def tail_bone(q, _s=0):
    z = q[2]
    if z > 104:
        return two("tail_01", "hips", ramp(z, 112, 132))
    if z > 74:
        return two("tail_02", "tail_01", ramp(z, 86, 100))
    return two("tail_04", "tail_03", ramp(z, 30, 46)) if z < 52 else two("tail_03", "tail_02", ramp(z, 58, 72))


def tail(k):
    """Tres hebras que se trenzan alrededor del eje y se abren al final, con aletas."""
    s = np.linspace(0, 1, 9)
    for i, (end, thick) in enumerate(((1.0, 1.0), (0.86, 0.9), (0.94, 0.8))):
        mid = catmull(TAIL, s * end)
        pts = []
        for j, q in enumerate(s):
            a = 2 * math.pi * (i / 3 + 0.85 * q)
            away = 14 * (1 - 0.55 * q) + 15 * max(0.0, q - 0.62) ** 1.2 * 3
            pts.append(mid[j] + np.array([math.cos(a), math.sin(a), 0.0]) * away)
        k.strand(pts, [(0, 21 * thick), (0.35, 18 * thick), (0.7, 12 * thick), (0.92, 5 * thick), (1, 0.4)], kind="tail", bone=tail_bone, sides=6, rows=13, seed=20 + i, twist=0.3, rough=0.08, cap=(False, True))
        for t, long in ((0.34 + 0.1 * i, 30), (0.62 + 0.05 * i, 22)):
            p = catmull(pts, [t, min(1, t + 0.06)])
            d = unit(p[1] - p[0])
            away = unit(p[0] - catmull(TAIL, [t * end])[0])
            q = p[0] + away * 6
            k.leaf([q, q + d * long * 0.4 + away * long * 0.35, q + d * long * 0.9 + away * long * 0.62], np.cross(d, away), [(0, 5), (0.35, 8), (1, 0)], [(0, 5), (1, 1)], kind="petal", slot="Petal", bone=tail_bone, rows=6,
                   seed=170 + 3 * i + int(t * 10), cols=(0.12, 0.8), edge=0.4, tone=0.4, back=0.9)


def bud(s, phi, k=1.0):
    """Punto del capullo de la cabeza y su dirección hacia fuera; `phi` = 0 al frente."""
    a, b = HEAD
    axis = unit(b - a)
    fx = unit(np.array([1.0, 0, 0]) - axis * axis[0])
    fy = np.cross(axis, fx)
    d = fx * math.cos(math.radians(phi)) + fy * math.sin(math.radians(phi))
    t = np.array(BUD, float)
    bend = np.array([-1.0, 0, 0]) * 7.0 * math.sin(math.pi * min(max(s, 0), 1))  # la nuca se arquea
    return a + (b - a) * s + bend + d * np.interp(s, t[:, 0], t[:, 1]) * k, d


def sepal(k, phi, span, half, seed, lift=1.0, spiral=16.0, thick=6.0, rows=9, notches=1, flare=0.0, **info):
    """Sépalo que sigue la superficie del capullo. `half` = semiángulos (izquierda, derecha) por tramo, en grados."""
    ss = np.linspace(*span, 7)
    t = (ss - span[0]) / (span[1] - span[0])
    pts, ups = zip(*[bud(q, phi + spiral * (q - 0.5), lift + flare * w**2) for q, w in zip(ss, t)])
    prof = np.array(BUD, float)
    rad = np.interp(ss, prof[:, 0], prof[:, 1]) * lift
    along = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(np.array(pts), axis=0), axis=1))])
    along /= along[-1]
    table = lambda h: [(a, float(q * math.radians(np.interp(w, *np.array(h, float).T)))) for a, q, w in zip(along, rad, t)]
    k.leaf(pts, np.array(ups), (table(half[0]), table(half[1])), thick, bone="head", hollow=True, rows=rows, notches=notches, seed=seed, wrap=[(a, max(6.0, q)) for a, q in zip(along, rad)], dense=1.25, **info)


def head(k):
    """Capullo entreabierto: hueco oscuro, la rendija como única mirada, sépalos en espiral y dos cejas que cierran en V."""
    k.strand([(-14, 0, 292), (-15, 0, 306), (-12, 0, 318)], [(0, 21), (0.5, 16), (1, 20)], bone=lambda q, s: two("neck", "head", ramp(s, 0.4, 0.9)), sides=8, rows=4, seed=5)
    a, b = HEAD
    mid = a + (b - a) * 0.46 + np.array([-9.0, 0, 0])
    k.gem(mid, (41, 27, 27), kind="void", slot="Body", bone="head", sides=12, rows=7, axis=b - a, dense=1.2)
    slit = [bud(q, 0, 0.86)[0] for q in (0.22, 0.38, 0.55, 0.70, 0.80)]
    k.leaf(slit, bud(0.5, 0)[1], [(0, 0), (0.22, 2.6), (0.5, 4.2), (0.78, 2.4), (1, 0)], [(0, 1.5), (0.5, 4), (1, 1.5)], kind="slit", slot="Glow", bone="head", rows=9, seed=130, cols=(0.3, 0.8), ridge=1.4, facet=0.2, dense=1.6)
    for s in (1, -1):                                          # párpados: dos láminas dentro del hueco que afilan la mirada
        lid = [bud(q, s * p, 0.84)[0] for q, p in ((0.18, 13), (0.36, 21), (0.56, 21), (0.78, 9))]
        k.leaf(lid, [bud(0.5, s * 24)[1]] * 2, ([(0, 2), (0.4, 9), (1, 1)], [(0, 2), (0.4, 9), (1, 1)]), 3.5, kind="plate", bone="head", rows=6, hollow=True, seed=132 + s, dark=0.55, cols=(0.2, 0.85), dense=1.2)
    open_ = [(0, 46), (0.30, 36), (0.52, 32), (0.74, 40), (1, 44)]
    shut = [(0, 52), (0.4, 50), (1, 40)]
    sepal(k, 58, (0.02, 0.99), (shut, open_), 140, 1.05, notches=1)
    sepal(k, -56, (0.02, 0.97), (open_, shut), 141, 1.00, notches=2)
    sepal(k, 122, (0.0, 1.01), (shut, shut), 142, 1.0, notches=1)
    sepal(k, -120, (0.0, 1.0), (shut, shut), 143, 1.06, notches=1)
    sepal(k, 180, (0.0, 1.05), (shut, shut), 144, 1.12, notches=2)
    # Cejas: arrancan altas detrás de la sien, pasan pegadas y bajan en punta hacia el centro. Juntas dibujan una V sobre la rendija.
    for s, drop, far in ((1, 0.0, 1.62), (-1, 0.02, 1.44)):
        pts, ups = zip(*[bud(q - drop, s * p, lift) for q, p, lift in ((0.93, 112, far * 1.25), (0.80, 84, 1.34), (0.70, 54, 1.16), (0.60, 28, 1.10), (0.47, 9, 1.05))])
        w = [(0, 0), (0.22, 6), (0.5, 10), (0.8, 7), (1, 0)]
        k.leaf(pts, np.array(ups), w, [(0, 2), (0.4, 7), (1, 3)], bone="head", rows=11, notches=1, seed=146 + s, ridge=2.5, dense=1.3, light=0.10, back=0.8)
    for i, (phi, top) in enumerate(((26, 0.30), (84, 0.42), (138, 0.36), (196, 0.44), (250, 0.38), (-32, 0.34))):  # cáliz
        sepal(k, phi, (-0.06, top), ([(0, 30), (0.5, 34), (1, 0)],) * 2, 150 + i, 1.14, spiral=0, thick=5.5, rows=6, notches=0, flare=0.22, cols=(0.14, 0.86))
    # Cresta: una pluma grande vencida hacia atrás y dos menores, una partida.
    for i, (y, lean, long, w) in enumerate(((0, 0.0, 73, 14), (11, 0.32, 56, 10), (-12, -0.36, 44, 10))):
        p = np.array([-38.0, y, 334.0 - 5 * i])
        d = unit(np.array([-0.52, lean, 1.0]))
        k.leaf([p, p + d * long * 0.35 + np.array([-7, 0, 0]), p + d * long * 0.7 + np.array([-8, 0, 0]), p + d * long], (-1, lean, 0.2) if i else (-1, 0, 0.3), [(0, w * 0.6), (0.3, w), (0.7, w * 0.6), (1, 0 if i < 2 else w * 0.35)],
               [(0, 8), (1, 1.5)], kind="petal", slot="Petal", bone="head", rows=11, notches=2 - (i > 0), seed=160 + i, ridge=3, edge=0.4, back=0.9, tone=1.7, dense=1.2)
    tip = bud(0.96, 0)[0]
    cluster(k, tip - Z * 3, (0.10, 0, 1), 15, 3, 70, "head", spread=0.4, tone=0.5)


def body():
    k = Stock()
    torso(k)
    hips(k)
    tail(k)
    for name in PETALS:
        petal(k, name)
    head(k)
    return k.weld()


# ---------------------------------------------------------------------------
# Coraza, púa y fragmento
# ---------------------------------------------------------------------------

def armor():
    """Coraza de doce valvas que encajan entre los pétalos y los dejan libres: faldón, peto en dos mitades, hombros, espaldar y capuz."""
    k = Stock()
    for i, (_name, deg, rz, half, bone_of, lean) in enumerate(VALVES):
        d = heading(deg)
        side = np.cross(Z, d)
        pts = [d * r + Z * z for r, z in rz]
        tang = unit(np.gradient(np.array(pts), axis=0))
        ups = unit(np.cross(side, tang))
        ups *= np.sign(ups @ d)[:, None]
        sides = half if isinstance(half[0], tuple) else (half, half)
        pair = tuple([(q, float(w)) for q, w in zip(np.linspace(0, 1, len(h)), h)] for h in sides)
        round_ = [(q, max(24.0, float(r) * lean)) for q, (r, _z) in zip(np.linspace(0, 1, len(rz)), rz)]
        bone = f"armor_{i + 1:02d}"
        k.leaf(pts, ups, pair, [(0, 9), (0.35, 13), (0.8, 9), (1, 4)], kind="armor", bone=bone, slot="Armor", rows=7, notches=2, depth=0.20, seed=420 + i, wrap=round_, ridge=[(0, 3), (0.4, 7), (1, 2)], edge=2.4,
               chevron=0.12, facet=0.9, back=0.4, cols=(0.12, 0.52, 0.90))
        wide = max(max(h) for h in sides)
        # Escamas montadas: dos más estrechas sobre el nervio, la de arriba pisa a la de abajo.
        for j, (a, b) in enumerate(((0.36, 0.84), (0.06, 0.52))):
            q = np.linspace(a, b, 4)
            lift = catmull(ups, q) * (12.0 + 4.0 * j)
            k.leaf(catmull(pts, q) + lift, catmull(ups, q), [(0, wide * 0.24), (0.35, wide * 0.44), (0.75, wide * 0.26), (1, 0)], 7, kind="armor", bone=bone, slot="Armor", rows=5, seed=440 + 2 * i + j, wrap=max(20.0, 0.7 * rz[1][0]),
                   ridge=4, cols=(0.12, 0.84), hollow=True, light=0.35)
        if i % 2 == 0 and bone_of != "head":
            q = catmull(pts, [0.12])[0]
            cluster(k, q + ups[0] * 10 + side * wide * 0.3, unit(ups[0] + Z * 0.9), 26, 2, 80 + i, bone, tone=0.9, slot="Armor")
    return k.weld()


def spike():
    """Púa de suelo: hoja de cristal torcida con nervio y mellas, forrada de placas en la base, con hermanas menores y losas levantadas. Origen a ras de suelo."""
    k = Stock()

    def blade(base, tip, sway, wide, seed, tone, rows, notches, turn):
        """Hoja que sube de `base` a `tip`, combada `sway` cm, con dos caras iguales de trabajadas."""
        a, b = np.array(base, float), np.array(tip, float)
        d = unit(b - a)
        out = unit(np.array([math.cos(math.radians(turn)), math.sin(math.radians(turn)), 0.1]))
        bow = np.cross(d, out) * sway
        pts = [a, a + (b - a) * 0.36 + bow, a + (b - a) * 0.70 + bow * 0.7, b]
        table = lambda q: [(0, wide * 0.72 * q), (0.16, wide * q), (0.45, wide * 0.78 * q), (0.78, wide * 0.36 * q), (0.93, wide * 0.13), (1, 0)]
        k.leaf(pts, out, (table(1.0), table(0.84)), [(0, wide * 0.55), (0.5, wide * 0.40), (0.85, wide * 0.18), (1, 1)], kind="petal", bone="root", slot="Crystal", rows=rows, notches=notches, depth=0.24, seed=seed,
               ridge=[(0, wide * 0.24), (0.7, wide * 0.12), (1, 0)], edge=0.8, chevron=0.14, facet=0.5, back=1.0, bend=34, cols=(0.12, 0.45, 0.82), tone=tone)
        return pts, out

    pts, out = blade((-16, 0, -40), (18, 6, 262), 13, 40, 500, 0.9, 14, 3, 14)
    for j, (face, top, w) in enumerate(((out, 0.50, 19), (-out, 0.40, 21))):  # placas que trepan por la hoja, como en los pétalos
        q = catmull(pts, [0.10, 0.10 + top * 0.35, 0.10 + top * 0.7, 0.10 + top])
        k.leaf(q + face * np.array([22, 21, 15, 7])[:, None], face, [(0, w * 0.8), (0.3, w), (0.7, w * 0.6), (1, 0)], 7, kind="plate", bone="root", slot="Crystal", rows=8, notches=2, seed=506 + j, ridge=4, wrap=34, hollow=True, light=0.12)
    for i, (deg, lean, long, w) in enumerate(((62, 0.34, 158, 22), (190, 0.44, 122, 19), (292, 0.38, 140, 20))):
        d = heading(deg)
        a = d * 20 - Z * 28
        blade(a, a + unit(d * lean + Z) * long, 7 * (-1) ** i, w, 510 + i, (1.3, 0.4, 0.9)[i], 8, 2, deg)
    for i, (deg, long) in enumerate(((22, 66), (128, 54), (246, 74), (330, 50))):
        d = heading(deg)
        cluster(k, d * 30 - Z * 6, d * 0.8 + Z, long, 3, 90 + i, "root", tone=0.4, slot="Crystal")
    for i, (deg, long) in enumerate(((0, 40), (48, 34), (100, 42), (165, 36), (222, 44), (275, 34), (322, 40))):
        d = heading(deg)
        k.leaf([d * 18 - Z * 10, d * 38 + Z * 9, d * (38 + long)], [d * -0.3 + Z, d * 0.3 + Z], [(0, 12), (0.35, 17), (0.8, 10), (1, 0)], 9, kind="plate", bone="root", slot="Crystal", rows=6, notches=1, seed=520 + i, cols=(0.14, 0.85), ridge=2.5)
    return k.weld()


def splinter():
    """Fragmento volador: hoja con nervio que apunta a +X, con dos esquirlas pegadas. Origen en su centro."""
    k = Stock()
    k.leaf([(-34, 0, 0), (-12, 0, 1.5), (14, 0, 1), (40, 0, 0)], (0, 0, 1), [(0, 3), (0.22, 11), (0.5, 9.5), (0.85, 3), (1, 0)], [(0, 6), (0.4, 6.5), (1, 0.3)], kind="petal", bone="root", slot="Crystal", rows=11, notches=2, seed=540, ridge=3.4,
           edge=0.4, back=1.0, facet=0.7, tone=1.3)
    for s, x in ((1, -20), (-1, -12)):
        k.needle((x, 4 * s, 0), (x - 20, 15 * s, 3 * s), 3.6, kind="young", bone="root", slot="Crystal", seed=544 + s, sides=5, tone=0.6)
    k.needle((-20, 0, 0), (-50, 0, 0), 3.8, kind="slit", bone="root", slot="Crystal", seed=546, sides=5, bevel=0.0)
    return k.weld()


BUILD = {"SK_Guardian": body, "SK_GuardianArmor": armor, "SM_GuardianSpike": spike, "SM_GuardianShard": splinter}
SLOTS = {"SK_Guardian": ("Body", "Petal", "Glow"), "SK_GuardianArmor": ("Armor",), "SM_GuardianSpike": ("Crystal",), "SM_GuardianShard": ("Crystal",)}
DENSITY = {"core": 0.9, "tail": 0.75, "slit": 1.2, "void": 0.35, "under": 0.6, "young": 0.8}  # detalle de textura por tipo de pieza
