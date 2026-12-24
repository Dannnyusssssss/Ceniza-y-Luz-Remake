"""Puesto de pociones de Oren (SM_Stall), su mercancía (SM_StallGoods) y la farola del pueblo (SM_Lantern).

El cliente está en -X y Oren atiende desde +X. Mostrador de 160 (X) x 480 (Y) con el tablero a 108 cm; la mercancía
comparte origen con el puesto: se colocan las dos en el mismo punto.
"""

import math

import numpy as np

from nature import unit
from village_kit import Frame, Kit, X, Y, Z

TOP = 108.0                             # tablero del mostrador
STEP = 134.0                            # grada de detrás
SHELF = 186.0                           # balda alta, entre los postes de atrás
POST_Y = 226.0
# Toldo, de atrás adelante: x, altura.
AWNING = ((96.0, 322.0), (-76.0, 279.0), (-150.0, 252.0))


# ---------------------------------------------------------------------------
# Puesto
# ---------------------------------------------------------------------------

def awning_point(x, y):
    """Tela tendida entre tres travesaños: cae un poco entre uno y otro y entre los puntales."""
    (x0, z0), (x1, z1), (x2, z2) = AWNING
    if x > x1:
        t = (x0 - x) / (x0 - x1)
        z = z0 + (z1 - z0) * t - 6.0 * math.sin(math.pi * t)
    else:
        t = (x1 - x) / (x1 - x2)
        z = z1 + (z2 - z1) * t - 5.0 * math.sin(math.pi * t)
    span = abs(math.sin(math.pi * (y + POST_Y) / (2 * POST_Y))) if abs(y) < POST_Y else 0.0
    out = min(1.0, max(0.0, (x1 - x) / (x1 - x2)))             # solo cuelga entre puntales en el borde de fuera
    return np.array([x, y, z - 5.0 * span * out + 1.6 * math.sin(y / 37.0 + x / 60.0)])


def awning(k):
    stripes, half = 10, 262.0
    cols = {0: 6, 1: 3, 2: 2}[k.lod]
    xs = {0: (96, 62, 24, -14, -48, -76, -100, -126, -150), 1: (96, 24, -76, -150), 2: (96, -76, -150)}[k.lod]
    phase = k.rng.uniform(0, 6.28, 3)
    for i in range(stripes):
        tone = float(i % 2 == 0)
        y0, y1 = -half + 2 * half * i / stripes, -half + 2 * half * (i + 1) / stripes
        ys = np.linspace(y0, y1, cols)
        k.sheet("Cloth", [[awning_point(x, y) for y in ys] for x in xs], Z, tones=tone, thick=1.0)
        # Faldón delantero: una onda por franja, con la punta redonda y algo de vuelo.
        rows = {0: 4, 1: 2, 2: 2}[k.lod]
        grid = []
        for j in range(rows):
            line = []
            for y in ys:
                u = 2 * (y - y0) / (y1 - y0) - 1
                drop = 17.0 + 15.0 * math.sqrt(max(0.0, 1 - u * u * 0.96))
                t = j / (rows - 1)
                p = awning_point(-150.0, y)
                swing = 3.2 * math.sin(y / 21.0 + phase[0]) + 1.1 * math.sin(y / 11.0 + phase[1])
                line.append(p + (-0.8 - 5.0 * t + swing * t, 0, -drop * t + 0.6))
            grid.append(line)
        k.sheet("Cloth", grid, -X, tones=tone, thick=0.9)
    for s in (-1, 1):                                          # caídas laterales con borde ondulado
        waves = 5
        for w in range(waves):
            x0, x1 = 94.0 - 244.0 * w / waves, 94.0 - 244.0 * (w + 1) / waves
            line = np.linspace(x0, x1, cols)
            grid = []
            for t in np.linspace(0, 1, 3 if k.lod == 0 else 2):
                grid.append([awning_point(x, s * half) + (0, s * (0.3 + 2.7 * t + 1.8 * t * math.sin(x / 15.0 + phase[2])),
                             -t * (12.0 + 11.0 * math.sqrt(max(0.0,
                                                               1 - (2 * (x - x0) / (x1 - x0) - 1) ** 2 * 0.96))) + 1.0) for x in line])
            k.sheet("Cloth", grid, Y * s, tones=float(w % 2 == 0), thick=0.9, until=1)


def planks(k, fr, a, b, z0, z1, slot="Wood", lo=17, hi=25, depth=5.0):
    """Tablas verticales de anchos distintos, alguna más corta o más hundida."""
    r = np.random.RandomState(k.rng.randint(1 << 30))
    cuts = [a]
    while b - cuts[-1] > hi:
        cuts.append(cuts[-1] + min(r.uniform(lo, hi), b - cuts[-1] - lo * 0.7))
    cuts.append(b)
    for u0, u1 in zip(cuts, cuts[1:]):
        k.box(slot, fr.p((u0 + u1) / 2, (z0 + z1) / 2 + r.uniform(-1, 1), r.uniform(-0.8, 1.6)), (u1 - u0 - 0.9, z1 - z0, depth),
              axes=(fr.u, fr.v, fr.n),
              bevel=1.8, jitter=0.6, skip="zyY", until=1)
    if k.lod == 2:
        k.box(slot, fr.p((a + b) / 2, (z0 + z1) / 2, 0), (b - a, z1 - z0, depth), axes=(fr.u, fr.v, fr.n), skip="zyY")


def crate(k, center, size, yaw=0.0, slot="Wood"):
    """Caja de listones con esquineros."""
    c, s = math.cos(yaw), math.sin(yaw)
    ax = np.array([(c, s, 0), (-s, c, 0), (0, 0, 1)], float)
    center, (sx, sy, sz) = np.array(center, float), size
    inner = 5 if k.lod == 0 else 0
    k.box("WoodDark" if k.lod == 0 else slot, center, (sx - inner, sy - inner, sz - 1.5), axes=ax, shade=0.6 if k.lod == 0 else 0.85,
          until=1)
    for n_ax, u_ax, half, width in ((0, 1, sx / 2, sy), (1, 0, sy / 2, sx)):
        for side in (-1, 1):
            for i in range(3):
                z = -sz / 2 + (i + 0.5) * sz / 3
                size3 = [0, 0, sz / 3 - 1.6]
                size3[n_ax], size3[u_ax] = 3.0, width
                k.box(slot, center + ax[n_ax] * side * (half - 1.5) + Z * z, size3, axes=ax, bevel=1.2, jitter=0.4, until=0,
                      skip=("X" if side < 0 else "x") if n_ax == 0 else ("Y" if side < 0 else "y"))
    for a in (-1, 1):
        for b in (-1, 1):
            k.box("WoodDark", center + ax[0] * a * (sx / 2 - 2.2) + ax[1] * b * (sy / 2 - 2.2), (6.5, 6.5, sz + 1.5), axes=ax, bevel=1.4,
                  jitter=0.3, until=0)


def sign(k, at):
    """Muestra colgada: tabla redonda con la silueta de un frasco (sin letras)."""
    at = np.array(at, float)
    k.lathe("Wood", [(0, -2.6), (20, -2.6), (20, 2.6), (0, 2.6)], 16, at, axis=X, tone=0.75, until=1)
    k.lathe("WoodDark", [(17.5, -3), (19, -4.4), (22.5, -4.4), (22.5, 4.4), (19, 4.4), (17.5, 3)], 16, at, axis=X, crease=60,
            wear=(0, 0.6, 0.8, 0.8, 0.6, 0), until=1)
    flask = [(0, -13), (5.5, -13), (10.5, -8.5), (11, -3), (8, 2), (3.2, 5.5), (3.2, 10.5), (5.5, 11.5), (5.5, 14.5), (0, 14.5)]
    fan = [(a * s, b) for s, pts in ((1, flask), (-1, flask[::-1][1:-1])) for a, b in pts]
    for side in (-1, 1):
        k.seed(1)
        if k.lod < 2:
            d = X * side
            rim, base = [at + Y * a + Z * b + d * 5.2 for a, b in fan], [at + Y * a + Z * b + d * 2.0 for a, b in fan]
            half = len(flask)
            strips = [(i, i + 1, len(fan) - i - 1) for i in range(1, half - 2)] + [(i, len(fan) - i - 1,
                                                                                    (len(fan) - i) % len(fan)) for i in range(1,
                                                                                                                              half - 2)]
            uv = [(a / 100, b / 100) for a, b in fan]
            k.put("WoodDark", rim, [d] * len(fan), uv, [t for t in strips if len(set(t)) == 3], 0.05, 0.0, 0.9)
            away = [Y * a + Z * b for a, b in fan]
            n = len(fan)
            k.put("WoodDark", rim + base, [unit(q + d * 3) for q in away] + [unit(q) for q in away], uv * 2,
                  [f for i in range(n) for f in ((i, (i + 1) % n, n + (i + 1) % n), (i, n + (i + 1) % n, n + i))], 0.05,
                  [0.7] * n + [0.0] * n, 0.9)
    for s in (-1, 1):
        k.tube("WoodDark", [at + (0, s * 12, 16), at + (0, s * 12, 52)], 1.6, sides=5, until=1, caps=False)


def stall(lod=0):
    k = Kit(4520, lod)
    front, back = Frame((-66, 0, 0), -Y, Z), Frame((66, 0, 0), Y, Z)
    ends = [Frame((0, s * 224, 0), X * -s, Z) for s in (-1, 1)]
    ends = [f if np.dot(f.n, Y * s) > 0 else Frame(f.o, -f.u, Z) for f, s in zip(ends, (-1, 1))]
    # Cuerpo: tablas entre largueros, con un hueco abierto en el centro del frente.
    planks(k, front, -222, -80, 4, 92)
    planks(k, front, 80, 222, 4, 92)
    planks(k, back, -222, 222, 4, 92, lo=26, hi=38)
    for fr in ends:
        planks(k, fr, -62, 62, 4, 92)
    k.box("WoodDark", (12, 0, 48), (6, 160, 88), shade=0.6, skip="X", bevel=0, until=1)
    if lod == 2:
        k.box("WoodDark", (-60, 0, 48), (12, 162, 90), shade=0.6, skip="zZyYX")
    for s in (-1, 1):                                          # fondo oscuro tras las juntas de las tablas
        k.box("WoodDark", (0, s * 152, 48), (124, 140, 84), shade=0.5, bevel=0, skip="zZ", until=1)
    for s in (-1, 1):
        k.box("WoodDark", (-28, s * 80, 50), (76, 5, 84), shade=0.7, bevel=0, until=1)
    k.box("Wood", (-28, 0, 11), (78, 156, 6), bevel=1.6, jitter=0.6, until=1)
    for y in (-226, -80, 80, 226):
        k.box("WoodDark", (-66, y, 45), (15, 15, 106), bevel=2.6, jitter=0.8, skip="Z", until=2 if abs(y) > 200 else 1)
        if abs(y) > 200:
            k.box("WoodDark", (66, y, 45), (15, 15, 106), bevel=2.6, jitter=0.8, skip="Z")
    for z, w, spans in ((6, 17, ((-222, -80), (80, 222), (-80, 80))), (90, 17, ((-222, 222),))):
        for a, b in spans:
            k.beam("WoodDark", [front.p(a, z, 2), front.p(b, z, 2)], front.n, w, 6, back=3, segs=3, until=2 if z > 50 else 1)
        for fr in ends:
            k.beam("WoodDark", [fr.p(-62, z, 2), fr.p(62, z, 2)], fr.n, w, 6, back=3, segs=2, until=1)
        k.beam("WoodDark", [back.p(-222, z, 2), back.p(222, z, 2)], back.n, w, 5, back=3, segs=2, until=1)
    for s, (a, b) in ((1, (-212, -92)), (-1, (92, 212))):      # aspas de refuerzo en los paños del frente
        k.beam("WoodDark", [front.p(a if s > 0 else b, 20, 1.5), front.p(b if s > 0 else a, 82, 1.5)], front.n, 11, 5, back=2, bow=Z * 5,
               segs=4, until=1)
    # Tablero: cuatro tablones largos con testas desiguales.
    r = np.random.RandomState(31)
    for i in range(4):
        x = -60 + 40 * i
        k.box("Wood", (x, r.uniform(-2, 2), TOP - 5.5), (39.0, 478 + r.uniform(-4, 5), 11 + r.uniform(-0.6, 0.6)), bevel=2.6, jitter=0.7,
              tone=(0.2, 0.75, 0.4, 0.9)[i])
    # Grada y balda alta.
    k.box("Wood", (44, 0, STEP - 3.5), (58, 356, 7), bevel=2.2, jitter=0.7, tone=0.65)
    for y in (-160, -54, 54, 160):
        k.box("WoodDark", (44, y, (TOP + STEP) / 2 - 3), (50, 7, STEP - TOP - 4), bevel=1.6, skip="zZ", until=2 if abs(y) > 100 else 1)
    k.box("Wood", (70, 0, SHELF - 3), (32, 446, 6), bevel=2.0, jitter=0.7, tone=0.35)
    for y in (-196, 0, 196):
        k.beam("WoodDark", [(78, y, SHELF - 25), (59, y, SHELF - 4)], (-1, 0, -1), 6, 5, back=2, closed=True, segs=1, until=1)
    k.beam("WoodDark", [(80, -224, SHELF - 20), (80, 224, SHELF - 20)], (-1, 0, 0), 12, 3, back=3, closed=True, segs=2, until=1)
    # Postes, travesaños y puntales del toldo.
    height = {s: awning_point(s * 72, POST_Y)[2] - 9.5 for s in (-1, 1)}
    top = {-1: 6.2, 1: 9.5} if k.lod == 2 else {-1: 0.0, 1: 0.0}  # sin travesaños, el puntal llega hasta la tela
    for sx in (-1, 1):
        for sy in (-1, 1):
            k.beam("WoodDark", [(sx * 72, sy * POST_Y, TOP - 14), (sx * 72, sy * POST_Y, height[sx] + top[sx])], (sx, 0, 0), 14, 7, back=7,
                   closed=True, bevel=3.0, segs=3, jitter=0.9)
        k.beam("WoodDark", [(sx * 72, -250, height[sx]), (sx * 72, 250, height[sx])], (0, 0, 1), 11, 5, back=7, closed=True, bevel=2.6,
               segs=4, jitter=0.6, bow=(0, 0, -3))
        for sy in (-1, 1):
            k.beam("WoodDark", [(sx * 72, sy * (POST_Y - 2), height[sx] - 46), (sx * 72, sy * (POST_Y - 48), height[sx] - 7)],
                   (0, -sy, -1), 9, 4, back=4, closed=True,
                   bow=(0, sy * 3, 3), segs=3, until=1)
    for sy in (-1, 1):
        k.beam("WoodDark", [(82, sy * POST_Y, height[1] - 2), (-80, sy * POST_Y, height[-1] - 2)], (0, 0, 1), 10, 4, back=5, closed=True,
               segs=4, until=1, bow=(0, 0, -6))
        k.beam("WoodDark", [(-74, sy * POST_Y, 218), (-146, sy * POST_Y, 246)], (0, 0, 1), 9, 4, back=5, closed=True, bow=(0, 0, -5),
               segs=4, until=1)
    k.tube("WoodDark", [(-147, y, 246 - 4.0 * abs(math.sin(math.pi * (y + POST_Y) / (2 * POST_Y)))) for y in np.linspace(-254, 254, 9)],
           4.0, sides=7, until=1)
    awning(k)
    sign(k, (-146, -178, 198))
    # Hueco del centro: dos cajas y un rollo de tela.
    crate(k, (-34, -42, 32), (48, 56, 36), yaw=0.08)
    crate(k, (-30, 26, 28), (44, 50, 28), yaw=-0.10)
    k.tube("Cloth", [(-52, 24, 48.5), (-8, 28, 48.5)], 8.0, sides=9, tone=1.0, until=1)
    k.tube("Cloth", [(-50, 40, 47.5), (-10, 42, 47.5)], 7.0, sides=9, tone=0.0, until=1)
    k.warp(1.2, scale=140)
    k.bake(reach=70.0)
    return k


# ---------------------------------------------------------------------------
# Mercancía
# ---------------------------------------------------------------------------

# Perfiles (radio, altura), boca (altura y radio del corcho).
FLASKS = {
    "round": ([(9, 0), (15.5, 3), (19.5, 11), (19.5, 18), (14.5, 27), (7, 32), (5, 36), (5, 45), (8, 46.5), (8, 50), (4.4, 50)], 48, 4.6),
    "tall": ([(9.5, 0), (11.5, 2.5), (11.5, 33), (9, 39), (4.8, 44), (4.8, 53), (7.4, 54.5), (7.4, 58), (4.2, 58)], 56, 4.4),
    "cone": ([(19, 0), (21, 3), (17.5, 12), (6.4, 31), (5.2, 37), (5.2, 42), (8.2, 43.5), (8.2, 47), (4.6, 47)], 45, 4.8),
    "gourd": ([(10, 0), (15.5, 4), (16.5, 11), (12, 18), (7.6, 22), (10.5, 28), (10, 34), (5, 39), (4.6, 45), (7, 46.5), (7, 49.5),
               (4, 49.5)], 47.5, 4.2),
    "squat": ([(15, 0), (18.5, 3), (18.5, 17), (15, 22), (13.5, 24)], 0, 0),
    "drop": ([(0, 0), (6, 5), (11.5, 14), (12.5, 20), (9, 29), (4.2, 38), (3.6, 47), (6, 48.5), (6, 51.5), (3.4, 51.5)], 49.5, 3.6),
    "vial": ([(5, 0), (6.2, 1.5), (6.2, 15), (3.2, 19), (3.2, 23), (4.8, 24), (4.8, 26), (2.8, 26)], 24.5, 2.8),
}
COLORS = (0.1, 0.3, 0.5, 0.7, 0.9)      # R de Glass: cinco pociones


def simplify(prof, count):
    """Perfil con `count` puntos: conserva los que más se apartan de la línea entre los elegidos."""
    p = np.array(prof, float)
    keep = [0, len(p) - 1]
    while len(keep) < min(count, len(p)):
        keep.sort()
        gap = np.zeros(len(p))
        for a, b in zip(keep, keep[1:]):
            d = unit(p[b] - p[a])
            for i in range(a + 1, b):
                gap[i] = abs(d[0] * (p[i] - p[a])[1] - d[1] * (p[i] - p[a])[0])
        keep.append(int(np.argmax(gap)))
    return [prof[i] for i in sorted(keep)]


def potion(k, kind, x, y, z, color, scale=1.0, sides=8, cord=True, until=2, corked=True):
    """Frasco con su corcho; el de gota va en un aro de madera con tres patas y el bajo lleva tapa de tela."""
    prof, mouth, rad = FLASKS[kind]
    if k.lod:
        prof, sides = simplify(prof, 5 if z < STEP else 4), 8 if z < STEP else 7
    elif z >= STEP:
        prof = simplify(prof, 9 if z < SHELF else 7)
    lift = 9.0 if kind == "drop" else -0.3
    base = np.array([x, y, z + lift * scale])
    wear = [0.0] * len(prof)
    if k.lod == 0 and mouth:
        wear[-3] = wear[-2] = 0.9
    k.lathe("Glass", [(a * scale, b * scale) for a, b in prof], sides, base, tone=COLORS[color], wear=wear, crease=62, until=until)
    if mouth and corked:
        k.lathe("Wood", [(rad * scale, 0), (rad * 1.18 * scale, 7.5 * scale), (rad * 0.9 * scale, 9 * scale),
                         (0, 9 * scale)] if k.lod == 0 else [(rad * scale, 0), (rad * scale, 8 * scale), (0, 9 * scale)], 6,
                base + Z * mouth * scale,
                tone=0.85, until=min(until, 1 if z < SHELF else 0), crease=60)
    if kind == "squat":
        k.lathe("Cloth", [(19.5 * scale, 17.5 * scale), (15.5 * scale, 21.5 * scale), (15.8 * scale, 25 * scale),
                          (11 * scale, 29 * scale), (0, 30.5 * scale)], 12, base,
                tone=float(color % 2), crease=70, until=1)
        k.tube("Wood", [base + (math.cos(a) * 15.8 * scale, math.sin(a) * 15.8 * scale, 22 * scale) for a in np.linspace(0, 2 * math.pi,
                                                                                                                         9)[:-1]], 1.2,
               sides=3, ring=True, until=0)
    elif kind == "drop":
        ring = [(x + math.cos(a) * 12.5 * scale, y + math.sin(a) * 12.5 * scale, z + 24 * scale) for a in np.linspace(0, 2 * math.pi,
                                                                                                                      9)[:-1]]
        k.tube("Wood", ring, 1.8 * scale, sides=4, ring=True, until=0, tone=0.2)
        for i in range(3):
            a = i * 2.094 + 0.5
            k.beam("Wood", [(x + math.cos(a) * 16 * scale, y + math.sin(a) * 16 * scale, z - 0.4),
                            (x + math.cos(a) * 11.0 * scale, y + math.sin(a) * 11.0 * scale, z + 25 * scale)],
                   (math.cos(a), math.sin(a), 0), 3.4, 1.4, back=1.4, closed=True, segs=1, until=1, tone=0.2, bevel=0, caps=False)
    elif cord and mouth:
        neck = {"round": (5.4, 38), "tall": (5.2, 46), "cone": (5.6, 38), "gourd": (8.2, 21.5)}.get(kind)
        if neck:
            pts = [base + (math.cos(a) * neck[0] * scale, math.sin(a) * neck[0] * scale, neck[1] * scale) for a in np.linspace(0,
                                                                                                                               2 * math.pi, 7)[:-1]]
            k.tube("Cloth", pts, 1.8 * scale, sides=3, ring=True, until=0, tone=float((color + 1) % 2))


def sack(k, x, y, z, scale=1.0, tone=0.0):
    """Saquito atado con cordel."""
    prof = [(12, -0.3), (17.5, 5), (17, 14), (10.5, 22), (4.8, 26), (7.5, 31), (10.0, 35), (3, 33)]
    prof = simplify(prof, 4) if k.lod else prof
    k.lathe("Cloth", [(a * scale, b * scale) for a, b in prof], 9, (x, y, z), tone=tone, squash=(1.0, 0.88), crease=75, phase=0.3)
    k.tube("Wood", [(x + math.cos(a) * 5.4 * scale, y + math.sin(a) * 4.9 * scale, z + 26 * scale) for a in np.linspace(0, 2 * math.pi,
                                                                                                                        8)[:-1]],
           1.6 * scale, sides=3,
           ring=True, until=0, tone=0.2)


def open_sack(k, x, y, z):
    """Saco abierto con el borde vuelto, lleno de hojas secas."""
    prof = [(15, -0.3), (20.5, 6), (19.5, 18), (17, 25), (20, 27.5), (21, 24.5)]
    k.lathe("Cloth", simplify(prof, 4) if k.lod else prof, 10, (x, y, z), tone=0.0, squash=(0.92, 1.0), crease=75)
    k.cobble("Leaves", (x, y, z + 22), (31, 33, 17), bump=0.25, rings=5, arc=6, tone=0.6, shade=0.85, wear=0.0)
    r = np.random.RandomState(5)
    if k.lod < 2:
        k.seed()
        for i in range(10 if k.lod == 0 else 5):
            a = i * 2.4
            out = np.array([math.cos(a), math.sin(a), 0])
            k.leaf(np.array([x, y, z + 26.5]) + out * r.uniform(1, 9), out * r.uniform(0.5, 1) + Z * r.uniform(0.4, 1.0), Z,
                   r.uniform(11, 15), 7.5, r.rand(), wind=(0, 0.05))


def bunch(k, x, y, z, length, seed, flowers=False):
    """Manojo de hierbas boca abajo, atado con cinta al travesaño."""
    r = np.random.RandomState(seed)
    tone = r.rand()
    k.tube("Cloth", [(x, y, z + 25), (x, y, z - 8)], 1.0, sides=3, tone=0.0, caps=False)
    k.lathe("Cloth", [(4.0, -13), (4.0, -7)], 6, (x, y, z), tone=1.0, until=0)
    k.lathe("Leaves", [(0, -3), (3.4, -5), (3.6, -12), (7.5, -22), (0, -0.8 * length)][::-1], 5, (x, y, z), tone=tone, shade=0.8,
            crease=90)
    k.seed()
    for i in range(13 if k.lod == 0 else 5):
        a = i * 2.4 + r.uniform(-0.3, 0.3)
        out = np.array([math.cos(a), math.sin(a), 0.0])
        start = np.array([x, y, z - 12.0 - 0.45 * length * (i % 4) / 4]) + out * 3.5
        k.leaf(start, -Z + out * r.uniform(0.25, 0.75), out + Z * 0.3, length * r.uniform(0.42, 0.58), 9.0 if k.lod == 0 else 14.0,
               float(np.clip(tone + r.uniform(-0.2, 0.2), 0, 1)),
               wind=(0.05, 0.3), droop=-0.10)


def balance(k, x, y, z):
    """Balanza de dos platillos."""
    prof = [(13, -0.3), (13, 2.5), (3.4, 6), (2.2, 14), (2.2, 41), (4, 44), (0, 49)]
    k.lathe("Metal", simplify(prof, 4) if k.lod else prof, 9, (x, y, z), tone=0.6, crease=62,
            wear=(0, 0.9, 0, 0, 0, 0.7, 0) if k.lod == 0 else 0.0)
    arm = [(x, y - 29, z + 42), (x, y - 16, z + 41), (x, y, z + 44.5), (x, y + 16, z + 42.5), (x, y + 29, z + 45)]
    k.tube("Metal", arm, (1.3, 1.9, 2.4, 1.9, 1.3), sides=6, tone=0.6, wear=0.3)
    for s, top, level in ((-1, 42, 16.0), (1, 45, 19.0)):
        cy = y + s * 29
        k.lathe("Metal", [(0, 0.0), (7.5, 0.6), (13.5, 4.2), (14.5, 5), (0, 2.0)], 10, (x, cy, z + level), tone=0.8, crease=40,
                wear=(0, 0, 0.6, 1, 0), until=0)
        for i in range(3):
            a = i * 2.094 + 0.4
            k.tube("Metal", [(x, cy, z + top), (x + math.cos(a) * 13.4, cy + math.sin(a) * 13.4, z + level + 4.6)], 0.8, sides=3,
                   tone=0.4, caps=False, until=0)


def goods(lod=0):
    k = Kit(4530, lod)
    # Mostrador, de -Y a +Y: siluetas distintas y aire entre ellas.
    potion(k, "round", -34, -188, TOP, 0, 1.12, sides=10)
    potion(k, "tall", -8, -158, TOP, 3, 1.0)
    potion(k, "vial", -46, -152, TOP, 2, 1.1, sides=6, until=0)
    potion(k, "vial", -52, -134, TOP, 4, 1.1, sides=6, until=0)
    potion(k, "cone", -30, -108, TOP, 1, 1.05, sides=10)
    open_sack(k, -28, -58, TOP)
    balance(k, -30, 14, TOP)
    potion(k, "squat", -36, 78, TOP, 4, 0.95)
    sack(k, -4, 100, TOP, 0.95, 0.0)
    potion(k, "gourd", -32, 128, TOP, 2, 1.08)
    potion(k, "vial", -52, 156, TOP, 0, 1.1, sides=6, until=0)
    potion(k, "drop", -26, 184, TOP, 1, 1.05)
    # Grada.
    for kind, y, color, scale in (("tall", -150, 1, 0.95), ("gourd", -112, 4, 0.95), ("drop", -70, 2, 0.95), ("round", -24, 3, 0.95),
                                  ("cone", 28, 4, 0.92),
                                  ("tall", 70, 0, 1.0), ("round", 114, 1, 0.9), ("squat", 156, 3, 0.85)):
        potion(k, kind, 42, y, STEP, color, scale, sides=7, cord=kind in ("round", "gourd"))
    # Balda alta.
    for kind, y, color, scale in (("squat", -186, 2, 0.75), ("cone", -140, 0, 0.72), ("tall", -104, 4, 0.72), ("round", 92, 2, 0.72),
                                  ("gourd", 138, 1, 0.75)):
        potion(k, kind, 68, y, SHELF, color, scale, sides=6, cord=False)
    sack(k, 68, 186, SHELF, 0.8, 1.0)
    # Hierbas colgadas del travesaño de delante.
    for i, (y, length) in enumerate(((-132, 44), (-96, 36), (100, 36), (138, 44))):
        bunch(k, -70, y, 247, length, 60 + i)
    k.warp(1.2, scale=140)
    return k


# ---------------------------------------------------------------------------
# Farola
# ---------------------------------------------------------------------------

LIGHT_Z = 244.0


def lantern(lod=0):
    k = Kit(4540, lod)
    k.box("Stone", (0, 0, 2), (50, 48, 26), bevel=5, jitter=2.0, skip="z")
    turn = [(math.cos(0.12), math.sin(0.12), 0), (-math.sin(0.12), math.cos(0.12), 0), (0, 0, 1)]
    k.box("Stone", (0.5, 0, 22), (35, 34, 17), axes=turn, bevel=4.5, jitter=1.4, skip="z")
    k.beam("WoodDark", [(0, 0, 26), (0, 0, 211)], X, 17, 8.5, back=8.5, closed=True, bevel=4.0, segs=5, jitter=0.8)
    k.box("WoodDark", (0, 0, 38), (23, 23, 17), bevel=3, jitter=0.6)
    k.box("WoodDark", (0, 0, 160), (22, 22, 9), bevel=2.6, jitter=0.5)
    dirs = [np.array([math.cos(a), math.sin(a), 0.0]) for a in (0, math.pi / 2, math.pi, 3 * math.pi / 2)]
    for d in dirs:                                             # cuatro tornapuntas curvas bajo la bandeja
        k.beam("WoodDark", [d * 7 + Z * 164, d * 21 + Z * 209], d - Z * 0.6, 8, 4, back=4, closed=True, bevel=2.0, segs=5,
               bow=(d * 5 - Z * 7), jitter=0.3)
    k.box("WoodDark", (0, 0, 212), (50, 50, 8), bevel=2.6, jitter=0.6)
    k.box("WoodDark", (0, 0, 218), (37, 37, 6), bevel=2.0, jitter=0.4)
    r2 = math.sqrt(2)
    k.lathe("Glow", [(13.0 * r2, 219), (18.5 * r2, 268)], 4, (0, 0, 0), phase=math.pi / 4, facet=True, reduce=False, tone=0.5)
    for a in (-1, 1):
        for b in (-1, 1):
            k.beam("WoodDark", [(a * 13.5, b * 13.5, 218), (a * 19.5, b * 19.5, 270)], (a, b, 0), 6.5, 2.5, back=2.5, closed=True,
                   bevel=1.4, segs=1, jitter=0.2)
    for d in dirs:
        side = np.cross(Z, d)
        k.beam("WoodDark", [d * 13.0 + Z * 219, d * 18.4 + Z * 268], d, 3.6, 1.8, back=1, bevel=0.9, segs=1, jitter=0.1, until=1)
        k.beam("WoodDark", [d * 16.0 + Z * 247 - side * 15, d * 16.0 + Z * 247 + side * 15], d, 3.6, 1.8, back=1, bevel=0.9, segs=1,
               jitter=0.1, until=0)
    k.box("WoodDark", (0, 0, 270), (48, 48, 6), bevel=2.0, jitter=0.4)
    # Sombrerete de barro: dos cuerpos a cuatro aguas con canto grueso y limatesas.
    for prof, tone in (([(20 * r2, 270), (33.5 * r2, 268.5), (34.5 * r2, 272.5), (25 * r2, 278), (15 * r2, 288)], 0.35),
                       ([(12 * r2, 285), (20 * r2, 284), (20.6 * r2, 287.5), (12 * r2, 294), (4 * r2, 306)], 0.65)):
        k.lathe("Roof", prof, 4, (0, 0, 0), phase=math.pi / 4, facet=True, reduce=False, tone=tone, wear=(0, 0.2, 0.9, 0, 0), crease=10)
    for a in (-1, 1):
        for b in (-1, 1):
            k.tube("Roof", [(a * 35, b * 35, 272), (a * 25.5, b * 25.5, 279), (a * 15, b * 15, 289.5)], (3.4, 3.0, 2.4), sides=6,
                   tone=0.8, until=0)
            k.tube("Roof", [(a * 21, b * 21, 287), (a * 12.3, b * 12.3, 295), (a * 4, b * 4, 307)], (3.0, 2.6, 2.0), sides=6, tone=0.9,
                   until=0)
    k.lathe("WoodDark", [(7, 301), (7.5, 306), (3.4, 309), (5.8, 314), (5.2, 319), (0, 324)], 8, (0, 0, 0), wear=(0, 0.7, 0, 0.7, 0.4, 0),
            until=1)
    k.bake(reach=45.0)
    return k
