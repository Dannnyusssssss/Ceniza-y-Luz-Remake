"""Ciénaga de Ecos: árboles, raíces, juncos, nenúfares, orilla del agua honda, antorcha de puzzle y altar de habilidad.

Mallas fijas que se repiten por instancias, sin texturas. El importador invierte el eje Y: lo que aquí mira a -Y, en Unreal mira a +Y.

- SM_SwampTreeA: tronco en alto sobre raíces zancudas, copa de sombrilla y cortinas de hojas que cuelgan.
- SM_SwampTreeB: pie muy abierto en contrafuertes, tronco partido en dos guías (una seca y rota) y pocas masas planas.
- SM_SwampRootsA, SM_SwampRootsB: arcos de raíz y nudos que asoman.
- SM_ReedsA (con espigas) y SM_ReedsB (baja y abierta). SM_LilyPadsA (con flor) y SM_LilyPadsB: origen a ras de agua.
- SM_SwampShoreA, SM_SwampShoreB (tramos de 200 cm a lo largo de X) y SM_SwampShoreCorner: el origen está en el límite del agua honda;
  el agua queda hacia +Y (en Unreal) y en la esquina, hacia +X +Y. El agua va en z WATER.
- SM_SwampWater: 800 x 1400 con la orilla más oscura; estirada lo justo vale para otros rectángulos.
- SM_PuzzleTorch y SM_TorchFlame (la llama, aparte: se muestra al encenderla). SM_MarkSun, SM_MarkMoon, SM_MarkStar: relieves de
  64 cm que se ponen en las cuatro caras de la antorcha o del prisma.
- SM_AbilityShrine: altar de Pulso e Impulso. La espiga de luz del juego, en cristal, entre dos hojas de piedra.
"""

import math

import numpy as np

import nature as nat
import scenery_kit as sk
import zone_kit as zk
from nature import Species, smooth, unit
from sanctuary import plate, post, spike
from scenery_kit import block_planes
from village_kit import Frame, X, Y, Z
from zone_kit import Wild, far

BUDGET = {"SM_SwampTreeA": (10000, 6000, 2900, 1400), "SM_SwampTreeB": (7000, 4000, 2000, 1000), "SM_SwampRootsA": (700, 340),
          "SM_SwampRootsB": (740, 380), "SM_ReedsA": (480, 260), "SM_ReedsB": (200,), "SM_LilyPadsA": (280,), "SM_LilyPadsB": (170,),
          "SM_SwampShoreA": (1200, 300), "SM_SwampShoreB": (1200, 300), "SM_SwampShoreCorner": (1200, 300), "SM_SwampWater": (40,),
          "SM_PuzzleTorch": (3400, 800), "SM_TorchFlame": (420,), "SM_MarkSun": (240,), "SM_MarkMoon": (160,),
          "SM_MarkStar": (100,), "SM_AbilityShrine": (2600, 700)}
WATER = -28.0                           # altura del agua bajo el suelo
FACE = 40.0                             # de la cara de los símbolos al eje de la antorcha y del prisma
MARK_Z = 122.0                          # centro de los símbolos


# ---------------------------------------------------------------------------
# Árboles
# ---------------------------------------------------------------------------

def a_path(z):
    t = max(z, 0.0) / 100.0
    return np.array([26.0 * math.sin(t * 0.85) + 4.0 * t, -30.0 * math.sin(t * 0.62) + 3.0 * t, z])


def a_profile(a, z):
    """Fino en el pie, donde solo baja una raíz, y grueso donde se juntan las zancas."""
    r = 9.0 + 27.0 * smooth(70, 215, z) - 23.0 * smooth(270, 610, z)
    return r * (1.0 + 0.10 * math.cos(5 * a - z * 0.014) * (1 - smooth(300, 460, z)))


A_MASSES = [((40, 0, 662), (176, 170, 78), 7), ((-196, 74, 588), (152, 146, 64), 7), ((70, -236, 580), (150, 146, 64), 7), ((246, 84, 566), (146, 140, 60), 6),
            ((-26, 262, 552), (140, 134, 58), 6), ((-150, -176, 622), (124, 118, 56), 5)]
TREE_A = Species(
    "SM_SwampTreeA", 9107, A_MASSES,
    [(1, 292, 17.0), (2, 322, 17.0), (3, 352, 15.0), (4, 306, 14.0), (5, 392, 12.0)], [], [], [], a_path, a_profile,
    ((-14, 30, 80, 125, 160, 195, 235, 280, 330, 390, 460, 540, 640), (-14, 70, 140, 200, 270, 360, 470, 640), (-14, 90, 200, 330, 470, 640),
     (-14, 120, 210, 400, 640)),
    (0.0, 0.0, 540.0), (420.0, 420.0, 200.0), guide=420.0, sway=(330.0, 520.0, 300.0, 520.0), dark=(330.0, 560.0), low=0.0, high=(600.0, 720.0),
    tip_depth=22.0, height=(700.0, 780.0))
# Zancas: rumbo, alcance, altura de salida y radio.
STILTS = [(0.15, 150, 236, 11.0), (0.95, 118, 190, 9.0), (1.75, 158, 222, 11.0), (2.55, 126, 176, 8.5), (3.30, 162, 240, 11.5), (4.15, 122, 188, 9.0),
          (4.90, 150, 226, 10.5), (5.65, 128, 172, 8.5)]


def b_path(z):
    t = max(z, 0.0) / 100.0
    return np.array([-16.0 * t + 40.0 * smooth(2.6, 5.6, t) + 14.0 * smooth(5.6, 9.0, t), 9.0 * math.sin(t * 0.75) + 5.0 * t, z])


def b_profile(a, z):
    """Contrafuertes: seis aletas que se abren en el pie."""
    r = 41.0 - 13.0 * smooth(120, 420, z) - 20.0 * smooth(420, 860, z)
    fin = max(0.0, 0.5 + 0.5 * math.cos(6 * a + 0.5 * math.sin(2 * a) - z * 0.002)) ** 1.6
    return r * (1 + 0.09 * fin * (1 - smooth(200, 420, z))) + math.exp(-max(z, -6.0) / 74.0) * (16.0 + 62.0 * fin)


B_MASSES = [((62, 46, 872), (150, 140, 56), 6), ((-196, 96, 716), (156, 140, 50), 6), ((188, -104, 742), (142, 132, 48), 6), ((-60, 236, 606), (134, 120, 44), 5)]
TREE_B = Species(
    "SM_SwampTreeB", 9207, B_MASSES, [(1, 560, 17.0), (2, 600, 16.0), (3, 470, 15.0)], [], [], [], b_path, b_profile,
    ((-16, -4, 8, 24, 46, 76, 112, 160, 225, 310, 410, 520, 640, 750, 856), (-16, 2, 26, 64, 120, 210, 340, 520, 700, 856), (-16, 14, 60, 150, 330, 600, 856),
     (-16, 20, 90, 260, 856)),
    (0.0, 0.0, 700.0), (330.0, 330.0, 260.0), guide=640.0, sway=(420.0, 620.0, 420.0, 700.0), dark=(480.0, 800.0), low=0.0, high=(820.0, 960.0),
    tip_depth=18.0, height=(1000.0, 1120.0))
# Ramas secas: puntos y radios. La primera es la guía rota.
SNAGS = [([(-26, 40, 430), (-86, -30, 520), (-122, -74, 640), (-128, -96, 780), (-150, -112, 868)], (19, 16, 12, 8, 1.4)),
         ([(-124, -80, 660), (-176, -92, 700), (-206, -140, 742)], (7, 5, 1.6)),
         ([(18, 44, 640), (92, 70, 690), (134, 128, 716), (196, 150, 764)], (9, 7, 5, 1.5)),
         ([(-22, 26, 360), (24, -46, 402), (40, -104, 398), (74, -146, 424)], (9, 7, 5, 1.6)),
         ([(56, 44, 850), (70, 40, 960), (62, 30, 1052)], (10, 7, 1.8))]
SPECIES = {"SM_SwampTreeA": TREE_A, "SM_SwampTreeB": TREE_B}
LEAVES = {"SM_SwampTreeA": 7400, "SM_SwampTreeB": 6200}  # triángulos de tronco, copa y ramas en el LOD 0, sin lo que se añade aquí


def limb(mesh, points, radii, lod, sides=8, rings=9):
    """Rama o raíz con la corteza del árbol."""
    m = max(3, (sides, int(sides * 0.75), sides // 2, 3)[lod])
    n = max(3, (rings, int(rings * 0.75), rings // 2, rings // 3 + 1)[lod])
    path = nat.catmull(points, n)
    rad = np.interp(np.linspace(0, 1, n), np.linspace(0, 1, len(radii)), radii) * nat.girth(m)
    nat.add_tube(mesh, path, rad, m, 0.5, nat.bark_shade)


def strands(mesh, lod, per_mass, length, seed):
    """Cortinas: tiras de hojas estrechas que cuelgan del borde de cada masa. Las mismas en los cuatro LOD."""
    rng = np.random.RandomState(seed)
    count = 0
    for m in mesh.masses:
        turn = rng.uniform(0, 6.28)
        for i in range(per_mass):
            a = turn + 2 * math.pi * i / per_mass + rng.uniform(-0.22, 0.22)
            d = unit(np.array([math.cos(a), math.sin(a), rng.uniform(-0.42, -0.16)]))
            q = rng.rand(4)
            seeds = rng.randint(1 << 30)
            p = m.point(d, 0.90)[0]
            if any(o is not m and o.depth(p)[0] < 1.0 for o in mesh.masses):
                continue
            out = unit(d * (1, 1, 0))
            side = np.array([-out[1], out[0], 0.0])
            long = length[0] + (length[1] - length[0]) * q[0]
            at = lambda t: p + out * (14.0 * math.sin(t * 2.6)) - Z * long * t + side * (9.0 * math.sin(t * 4.0 + 6.28 * q[1]))
            w0, tone = float(nat.wind(p)[0]), 0.15 + 0.7 * q[2]
            r = np.random.RandomState(seeds)
            leaves = max(4, int(long / 15.0))
            for j in range(leaves):
                e = r.rand(3)
                t = (j + 0.3 * e[0]) / leaves
                if lod == 3 and j % 2:
                    continue
                size = (31.0 - 11.0 * t) * (1.0 if lod < 3 else 1.75)
                s = 1 if j % 2 else -1
                along = unit(-Z + side * s * (0.55 - 0.25 * t) + out * 0.25 * (e[1] - 0.3))
                face = unit(out + side * s * 0.45)
                across = unit(np.cross(face, along))
                base = at(t)
                wide = size * (0.40 if lod < 2 else 0.62)
                if lod < 2:
                    co = [base, base + along * size * 0.45 + across * wide / 2, base + along * size, base + along * size * 0.45 - across * wide / 2]
                    uv, tris, y = [(0.5, 0), (1, 0.45), (0.5, 1), (0, 0.45)], [(0, 1, 2), (0, 2, 3)], np.array([0, 0.45, 1, 0.45])
                else:
                    co = [base + across * wide / 2, base + along * size, base - across * wide / 2]
                    uv, tris, y = [(1, 0), (0.5, 1), (0, 0)], [(0, 1, 2)], np.array([0, 1, 0])
                sway = np.clip(w0 + (0.95 - w0) * (t + (y * size) / long) ** 1.3, 0, 1)
                leaf_tone = float(np.clip(tone + 0.35 * (e[2] - 0.5), 0, 1))
                mesh.add(co, [face * 0.8 + unit(p - m.c) * 0.3 + Z * 0.15] * len(co),
                         np.column_stack([sway, np.full(len(co), leaf_tone), np.full(len(co), 0.72 + 0.28 * t)]), uv, tris, mat=1, orient=True)
                count += 1
    mesh.hanging = count


def swamp_tree(name, lod):
    full = nat.TREE_BUDGET
    nat.TREE_BUDGET = (LEAVES[name],) + tuple(full[1:])        # el resto es para zancas, ramas secas y cortinas
    try:
        mesh = nat.tree(lod, SPECIES[name])
    finally:
        nat.TREE_BUDGET = full
    if name.endswith("A"):
        for a, reach, z, r0 in STILTS:
            d = np.array([math.cos(a), math.sin(a), 0.0])
            bend = np.array([-d[1], d[0], 0.0]) * (16 if z > 200 else -14)
            top = a_path(z)
            limb(mesh, [top - d * 4 + Z * 6, top * (1, 1, 0) + d * 0.40 * reach + bend * 0.5 + Z * (z * 0.86), d * 0.74 * reach + bend + Z * z * 0.50,
                        d * 0.92 * reach + bend * 0.6 + Z * z * 0.18, d * reach - Z * 16], (r0 * 1.25, r0, r0 * 0.86, r0 * 0.80, r0 * 0.95), lod, 8, 9)
        strands(mesh, lod, 11, (90.0, 250.0), 9301)
    else:
        for i, (points, radii) in enumerate(SNAGS):
            limb(mesh, points, radii, lod, 8 if i == 0 else 6, 9 if i == 0 else 6)
        strands(mesh, lod, 6, (50.0, 130.0), 9302)
    return zk.leafy(name, mesh, lod, BUDGET[name])


# ---------------------------------------------------------------------------
# Raíces sueltas, juncos y nenúfares
# ---------------------------------------------------------------------------

def roots(kind, lod=0):
    name = "SM_SwampRoots" + "AB"[kind]
    k = Wild(8200 + 40 * kind, lod)
    r = np.random.RandomState(8201 + 40 * kind)
    if kind == 0:                                              # arcos que salen y vuelven a entrar
        k.wood([(-118, 26, -22), (-92, 18, 22), (-42, 2, 70), (18, -10, 78), (66, -10, 44), (104, 6, -20)], (11, 12, 13, 12, 10, 9), 9, 13)
        k.wood([(-40, -72, -20), (-30, -42, 26), (-6, -4, 60), (30, 34, 40), (58, 66, -18)], (8, 9, 10, 8, 6.5), 8, 11)
        k.wood([(-64, 8, 48), (-74, 40, 38), (-92, 72, 8), (-104, 88, -18)], (7.5, 6.5, 5.5, 4.5), 7, 8, until=2)
        k.wood([(34, -10, 72), (56, -40, 52), (88, -58, 14), (102, -66, -16)], (7.5, 6.5, 5, 4), 7, 8, until=2)
        k.wood([(-12, -8, 66), (-24, 24, 34), (-20, 46, -16)], (5, 4, 3.4), 6, 6, until=2)
    else:                                                      # nudos: conos de punta roma, más altos en el centro
        for x, y, h, w in ((0, 0, 64, 15), (30, 14, 44, 12), (-26, 20, 36, 11), (-14, -30, 48, 12), (24, -26, 24, 9), (-46, -8, 20, 8), (52, -8, 16, 7.5)):
            lean = r.uniform(-0.16, 0.16, 2)
            top = np.array([x + lean[0] * h, y + lean[1] * h, h])
            base = np.array([x, y, 0.0])
            k.wood([base - Z * 18, base * 0.72 + top * 0.28, base * 0.34 + top * 0.66, base * 0.1 + top * 0.9, top], (w * 1.7, w, w * 0.62, w * 0.55, w * 0.10), 7, 7,
                   flute=0.13, lobes=4)
        k.wood([(-60, 30, -16), (-28, 24, 5), (4, 4, 10), (34, 10, 5), (72, 24, -14)], (6, 7, 8, 7, 5), 6, 7)
        k.wood([(-24, -66, -14), (-16, -32, 5), (0, -2, 9), (12, 34, 4), (6, 66, -14)], (5, 6, 7, 6, 5), 6, 7)
    k.bake(reach=45.0)
    return zk.keep(name, k)


def blade(k, root, heading, height, lean, width, tone, rings, sway=1.0):
    """Hoja de junco: nace derecha, se vence hacia fuera y acaba en punta."""
    out = np.array([math.cos(heading), math.sin(heading), 0.0])
    across = np.array([-out[1], out[0], 0.0])
    co, no, wind, shade, uv = [], [], [], [], []
    ts = np.linspace(0, 1, rings + 1) ** 0.85
    for t in ts:
        p = root + out * (lean * height * t ** 2.4) + Z * height * (t - 0.42 * lean * t ** 3)
        w = width * float(np.interp(t, (0, 0.35, 0.75, 1), (0.75, 1.0, 0.66, 0))) / 2
        for s in ((-1, 1) if t < 1 else (0,)):
            co.append(p + across * w * s)
            no.append(unit(Z * 0.55 + out * (0.55 + 0.3 * t) + across * s * 0.35))
            wind.append(sway * t ** 1.7)
            shade.append(0.52 + 0.48 * float(smooth(0.0, 0.65, t)))
            uv.append((0.5 + 0.5 * s, t))
    n = len(ts) - 1
    faces = [f for i in range(n - 1) for f in ((2 * i, 2 * i + 1, 2 * i + 3), (2 * i, 2 * i + 3, 2 * i + 2))] + [(2 * n - 2, 2 * n - 1, 2 * n)]
    k.put("Leaves", co, no, uv, faces, tone, wind, shade)


def reeds(kind, lod=0):
    """A: espadaña alta con espigas pardas. B: junco bajo que se abre en abanico."""
    k = Wild(8300 + 20 * kind, lod)
    r = np.random.RandomState(8301 + 20 * kind)
    k.seed()
    wide = 1.0 if lod == 0 else 1.08                           # el LOD 1 conserva todas las hojas, con menos anillos
    count = 26 if kind == 0 else 24
    for i in range(count):
        a, q = 2.4 * i, r.rand(6)
        far_out = (19.0 if kind == 0 else 15.0) * math.sqrt((i + 0.5) / count)
        root = np.array([math.cos(a) * far_out, math.sin(a) * far_out, -12.0])
        height = (98 + 62 * q[0]) if kind == 0 else (52 + 34 * q[0])
        lean = (0.10 + 0.30 * q[1] + 0.012 * far_out) if kind == 0 else (0.34 + 0.45 * q[1])
        blade(k, root, a + (q[2] - 0.5) * 1.1, height, lean, (5.0 + 2.0 * q[3]) * wide * (1.0 if kind == 0 else 0.86), 0.15 + 0.7 * q[4], 4 if lod == 0 else 3)
    if kind == 0:
        for i in range(5):                                     # tallos con espiga: el viento los mueve enteros
            a, q = 1.3 + 1.26 * i, r.rand(4)
            root = np.array([math.cos(a) * 9, math.sin(a) * 9, -12.0])
            lean = np.array([math.cos(a), math.sin(a), 0]) * (6 + 12 * q[0])
            h = 142 + 38 * q[1]
            top = root + lean + Z * h
            sway = lambda t: 0.75 * t ** 1.7
            at = lambda t: root + lean * t ** 1.6 + Z * h * t
            ring = [np.array([math.cos(b), math.sin(b), 0]) for b in (0.4, 2.49, 4.59)]
            ts = (0, 0.5, 1.0) if lod == 0 else (0, 1.0)
            k.seed()
            k.put("Leaves", [at(t) + e * (1.5 if lod == 0 else 2.0) for t in ts for e in ring], [e + Z * 0.2 for _t in ts for e in ring],
                  [(j / 3, t) for t in ts for j in range(3)],
                  [f for n in range(len(ts) - 1) for j in range(3) for f in ((3 * n + j, 3 * n + (j + 1) % 3, 3 * n + 3 + (j + 1) % 3),
                                                                            (3 * n + j, 3 * n + 3 + (j + 1) % 3, 3 * n + 3 + j))],
                  0.45, [sway(t) for t in ts for _e in ring], [0.6 + 0.4 * t for t in ts for _e in ring])
            m = 6 if lod == 0 else 4
            axis = unit(at(1.0) - at(0.9))
            rings = [(-15, 1.4), (-12.5, 3.5), (0, 3.7), (2.5, 1.2), (10, 0.0)] if lod == 0 else [(-15, 2.0), (0, 4.4), (10, 0.0)]
            co, no, uv, tone = [], [], [], []
            e1, e2 = nat.tangents(axis)
            for z, rad in rings:
                for j in range(m):
                    b = 2 * math.pi * j / m
                    ray = e1 * math.cos(b) + e2 * math.sin(b)
                    co.append(top + axis * z + ray * rad)
                    no.append(ray + axis * 0.15)
                    uv.append((j / m, (z + 15) / 25))
                    tone.append(0.12 if z < 1 else 0.75)
            faces = []
            for n in range(len(rings) - 1):
                for j in range(m):
                    b0, b1, c0, c1 = n * m + j, n * m + (j + 1) % m, (n + 1) * m + j, (n + 1) * m + (j + 1) % m
                    faces += [(b0, b1, c1)] + ([(b0, c1, c0)] if rings[n + 1][1] > 0 else [])
            k.put("Petals", co, no, uv, faces, tone, sway(1.0), 0.95)
    k.free = True
    return k


# Hojas flotantes: centro, radio, rumbo del corte y altura sobre el agua.
PADS = {0: [((-6, 4), 37, 0.6, 1.4), ((52, 26), 26, 2.4, 1.0), ((34, -38), 30, 4.0, 1.8), ((-54, -34), 24, 5.2, 1.0), ((-46, 48), 19, 1.7, 1.6), ((78, -14), 14, 3.1, 0.8)],
        1: [((0, 0), 29, 3.6, 1.4), ((-48, 14), 21, 0.9, 1.0), ((40, 24), 18, 5.0, 1.8), ((14, -44), 23, 2.0, 1.0)]}


def lily_pads(kind, lod=0):
    """Hojas con un corte y el borde vuelto hacia arriba; la A lleva una flor."""
    k = Wild(8360 + 10 * kind, lod)
    n = 14
    for (x, y), rad, cut, z in PADS[kind]:
        r = k.seed()
        tone, tilt = 0.2 + 0.6 * r.rand(), r.uniform(-0.02, 0.02, 2)
        rim = 2.0 + 2.4 * r.rand()
        ts = np.linspace(cut + 0.26, cut + 2 * math.pi - 0.26, n)
        ring = [np.array([math.cos(a), math.sin(a), 0.0]) * rad * (1 + 0.035 * math.sin(3 * a + cut)) for a in ts]
        mid = np.array([math.cos(cut), math.sin(cut), 0.0]) * rad * 0.12
        lift = lambda q: Z * (z + tilt @ q[:2])
        co, no, uv, shade, faces = [mid + lift(mid)], [Z], [(0.5, 0.5)], [0.78], []
        rows = ((0.86, 0.0, 0.96), (1.0, rim, 1.0))
        for q, up, sh in rows:
            co += [p * q + lift(p * q) + Z * up for p in ring]
            no += [Z - unit(p) * (0.35 if up else 0.05) for p in ring]
            uv += [(0.5 + p[0] / rad * 0.5 * q, 0.5 + p[1] / rad * 0.5 * q) for p in ring]
            shade += [sh] * n
        faces += [(0, 1 + i, 2 + i) for i in range(n - 1)]
        faces += [t for i in range(n - 1) for t in ((1 + i, 1 + n + i, 2 + n + i), (1 + i, 2 + n + i, 2 + i))]
        at = np.array([x, y, 0.0])
        k.put("Leaves", [p + at for p in co], no, uv, faces, tone, 0.0, shade)
    if kind == 0:                                              # flor: dos coronas de pétalos
        k.seed()
        c = np.array([12.0, 16.0, 2.0])
        k.bloom(c + Z * 1.5, Z, 13.5, petals=8, tone=0.12, wind=0.0, cup=0.35, core=False, plump=0.40)
        k.bloom(c + Z * 3.5, Z, 9.5, petals=6, tone=0.45, wind=0.0, cup=0.95, spin=0.4, plump=0.46)
    k.free = True
    return k


# ---------------------------------------------------------------------------
# Orilla
# ---------------------------------------------------------------------------

# Perfil del ribazo: distancia hacia el agua, altura, musgo, tono, luz y si queda en los LOD 1 y 2.
BANK = [(-82, -30, 1, 0.45, 0.95, 2), (-62, -8, 1, 0.50, 1, 1), (-42, 2, 1, 0.55, 1, 2), (-24, 6.5, 1, 0.65, 1, 1), (-10, 6.5, 1, 0.75, 1, 2), (-1, 2, 0.95, 0.75, 1, 2),
        (4, -5, 0.55, 0.6, 0.85, 1), (3, -13, 0.08, 0.45, 0.62, 2), (1, -20, 0, 0.30, 0.60, 0), (6, -28, 0, 0.12, 0.72, 2), (13, -40, 0, 0.05, 0.62, 1),
        (22, -56, 0, 0.0, 0.5, 2)]
FILLET = 56.0                           # radio con que se redondea la esquina


def bank(k, line, phase):
    """Ribazo de barro y musgo. `line(s)` = (punto del límite, dirección hacia el agua), s de -1 a 1. En los extremos, el perfil limpio."""
    rows = [q for q in BANK if q[5] >= k.lod]
    ss = np.linspace(-1, 1, (19, 13, 9)[k.lod])
    grid, moss, tone, shade = [], [], [], []
    for s in ss:
        p, d = line(s)
        free = math.cos(s * math.pi / 2) ** 2                  # sin ondas en los extremos: todos los tramos casan
        lip = free * (5.0 * math.sin(3.1 * s + phase) + 4.0 * math.sin(7.3 * s + 2 * phase))
        rise = free * (2.2 * math.sin(4.3 * s + 1.7 * phase) + 1.4 * math.sin(9.1 * s + phase))
        grid.append([np.array([p[0], p[1], 0.0]) + np.array([d[0], d[1], 0.0]) * (q[0] + lip * float(smooth(-80, -10, q[0]))) + Z * (q[1] + rise * float(q[1] > -25))
                     for q in rows])
        moss.append([q[2] * (1 if q[2] == 1 else 1 + 0.5 * free * math.sin(6 * s + phase)) for q in rows])
        tone.append([np.clip(q[3] + 0.12 * free * math.sin(5 * s + 3 * phase), 0, 1) for q in rows])
        shade.append([q[4] for q in rows])
    grid = np.array(grid)
    water = np.array([[(*line(s)[1], 0.35)] * len(rows) for s in ss])
    k.skin("Mud", grid, water + Z * 0.8, tone, shade, np.clip(moss, 0, 1), wear=0.0)


def straight(s):
    return np.array([100.0 * s, 0.0]), np.array([0.0, -1.0])


def around(s):
    """Esquina: de (100, 0) a (0, -100), con el agua hacia +X -Y."""
    arm, arc = 100.0 - FILLET, FILLET * math.pi / 2
    u = (s + 1) / 2 * (2 * arm + arc)
    if u <= arm:
        return np.array([100.0 - u, 0.0]), np.array([0.0, -1.0])
    if u >= arm + arc:
        return np.array([0.0, -FILLET - (u - arm - arc)]), np.array([1.0, 0.0])
    a = math.pi / 2 + (u - arm) / FILLET
    ray = np.array([math.cos(a), math.sin(a)])
    return np.array([FILLET, -FILLET]) + ray * FILLET, -ray


def shore(kind, lod=0):
    """0 y 1: tramos rectos. 2: esquina."""
    name = "SM_SwampShore" + ("A", "B", "Corner")[kind]
    k = Wild(8400 + 40 * kind, lod)
    r = np.random.RandomState(8401 + 40 * kind)
    line = around if kind == 2 else straight
    bank(k, line, (0.7, 2.9, 1.8)[kind])
    if kind == 0:                                              # raíz que cruza el borde y bebe
        k.wood([(-60, 76, -14), (-46, 40, 4), (-26, 8, 7), (-12, -9, -8), (-2, -22, -34), (4, -28, -54)], (6, 8.5, 8.5, 7.5, 6, 5), 8, 12, buried=-28)
        k.wood([(-34, 18, 7), (-52, 1, 5), (-62, -11, -12), (-68, -20, -44)], (6, 5.5, 4.6, 4), 7, 8, buried=-28)
        k.crag((44, -14, -27), (27, 18, 21), r, 13, bevel=2.6, tone=0.5)
        k.crag((74, 1, -8), (15, 13, 15), r, 12, bevel=2.0, tone=0.35)
        k.crag((14, -31, -34), (13, 11, 13), r, 11, bevel=1.8, tone=0.6)
    elif kind == 1:                                            # peñas
        k.crag((-46, -8, -18), (32, 22, 29), r, 15, bevel=3.0, tone=0.45)
        k.crag((-6, -19, -31), (20, 16, 18), r, 12, bevel=2.2, tone=0.6)
        k.crag((62, -9, -22), (24, 18, 22), r, 13, bevel=2.6, tone=0.4)
        k.crag((-78, -19, -33), (13, 12, 14), r, 11, bevel=1.8, tone=0.55)
        k.crag((22, 6, 0), (17, 15, 12), r, 12, bevel=2.0, tone=0.55)
    else:
        k.crag((24, -20, -20), (30, 28, 29), r, 15, bevel=3.0, tone=0.45)
        k.crag((60, -20, -32), (17, 14, 17), r, 12, bevel=2.0, tone=0.6)
        k.wood([(-60, -76, -14), (-36, -71, 4), (-8, -66, 7), (8, -64, -7), (19, -64, -34), (24, -62, -52)], (6, 7.5, 7, 6.5, 5, 4.5), 7, 11, buried=-28)
        k.wood([(-20, -70, 6), (-14, -84, 5), (2, -88, 2), (12, -89, -14), (18, -90, -46)], (5, 5, 4.4, 4, 3.4), 6, 8, buried=-28)
    if kind < 2:                                               # las peñas del borde, con su mata de musgo
        k.cushion((74, 1, 5) if kind == 0 else (-46, -6, 8), (12, 10) if kind == 0 else (22, 14), 3.2, 8500 + kind, drop=9.0, until=2)
    else:
        k.cushion((23, -19, 6), (20, 18), 3.6, 8502, drop=9.0, until=2)
    k.ground_moss(low=-34.0, high=6.0, amount=0.7)
    k.bake(reach=40.0, ground=False)
    return far(k, name, lambda lo: shore(kind, lo))


def water(lod=0):
    """Agua quieta: el borde más oscuro (B 0,6) y el centro claro (0,85), en una franja de 90 cm."""
    k = Wild(8460, lod)
    k.seed()
    xs, ys = (-400.0, -310.0, 310.0, 400.0), (-700.0, -610.0, 610.0, 700.0)
    co = [(x, y, 0.0) for x in xs for y in ys]
    shade = [0.85 if i in (1, 2) and j in (1, 2) else 0.6 for i in range(4) for j in range(4)]
    faces = [f for i in range(3) for j in range(3) for a in [4 * i + j] for f in (((a, a + 4, a + 5), (a, a + 5, a + 1)) if (i, j) not in ((0, 2), (2, 0)) else
                                                                                 ((a, a + 4, a + 1), (a + 4, a + 5, a + 1)))]
    k.put("Water", co, [Z] * 16, [(x / 100, y / 100) for x, y, _z in co], faces, 0.5, 0.0, shade)
    k.free = True
    return k


# ---------------------------------------------------------------------------
# Antorcha de puzzle
# ---------------------------------------------------------------------------

def marks(k, metal="Metal", tone=0.45):
    """Marco de las cuatro caras de los símbolos: 70 x 70 libres, con el centro en MARK_Z."""
    for i in range(4):
        a = i * math.pi / 2
        n = np.round([math.cos(a), math.sin(a), 0.0])
        fr = Frame(n * (FACE - 0.4) + Z * MARK_Z, np.cross(Z, n), Z)
        for s, (o, q) in enumerate(((40.5, 35.5),) * 4):
            c, d = math.cos(s * math.pi / 2), math.sin(s * math.pi / 2)
            turn = lambda x, y, c=c, d=d: (x * c - y * d, x * d + y * c)
            plate(k, metal, fr, [turn(-o, -o), turn(o, -o), turn(q, -q), turn(-q, -q)], -3.0, 3.4, bevel=1.1 if k.lod == 0 else 0.0, tone=tone + 0.1 * (s % 2), until=2)


def head(k, half=FACE):
    """Bloque de los símbolos: cuatro caras lisas y las esquinas matadas."""
    planes = [(n * s, half) for n in (X, Y) for s in (-1, 1)] + [(unit(np.array([a, b, 0.0])), half * 1.27) for a in (-1, 1) for b in (-1, 1)]
    k.chisel("Stone", planes + [(Z, 43.0), (-Z, 43.0)], (0, 0, MARK_Z), bevel=k.edge(3.0), tone=0.30, soft=0.0)


def torch(lod=0):
    """Pilar con pie de peñas dentro del agua, bloque de símbolos y brasero de cuatro uñas."""
    k = Wild(8500, lod)
    r = np.random.RandomState(8501)
    k.chisel("Stone", post(48, -64, 4, r, 1.18), (0, 0, -30), bevel=k.edge(4.0), tone=0.4)
    for x, y, z, s in ((46, 18, -34, (30, 26, 30)), (-30, 44, -36, (32, 27, 27)), (-44, -26, -32, (28, 30, 32)), (22, -48, -38, (30, 24, 26)), (64, -26, -40, (17, 16, 18))):
        k.crag((x, y, z), s, r, 13, bevel=2.8, tone=0.35 + 0.3 * r.rand())
    k.chisel("Stone", post(41, 0, 18, r, 1.22), (0, 0, 13), bevel=k.edge(3.0), tone=0.6)
    k.chisel("Stone", [(q, w) for q, w in post(28, 0, 62, r, 1.20)], (0, 0, 51), bevel=k.edge(2.6), tone=0.42)
    for i in range(4):                                         # la espiga de luz en el fuste
        a = i * math.pi / 2
        n = np.round([math.cos(a), math.sin(a), 0.0])
        spike(k, "Metal", Frame(n * 28.0, np.cross(Z, n), Z), 0, 50, 34, depth=2.4, until=1, tone=0.6)
    head(k)
    marks(k)
    k.chisel("Stone", post(31, 0, 12, r, 1.22), (0, 0, 168), bevel=k.edge(2.4), tone=0.55)
    n = (12, 10, 8)[lod]
    k.lathe("Metal", [(20, 172), (27, 177), (40, 188), (47, 200), (50, 201), (50, 207), (45, 207), (38, 197), (0, 194)], n, (0, 0, 0), crease=34, tone=0.35,
            wear=(0, 0, 0.2, 0.3, 0.9, 0.9, 0.5, 0, 0), reduce=False)
    for i in range(4):                                         # uñas que abrazan la llama
        a = i * math.pi / 2 + math.pi / 4
        d = np.array([math.cos(a), math.sin(a), 0.0])
        k.wood([d * 36 + Z * 184, d * 50 + Z * 200, d * 55 + Z * 220, d * 47 + Z * 240, d * 38 + Z * 252], (4.4, 5.2, 4.6, 3.2, 0.6), 6, 7, flute=0.0, slot="Metal",
               tone=0.5, wear=0.35, shade=lambda co: np.ones(len(co)))
    for x, y, s in ((-13, 8, 13), (15, 10, 12), (2, -15, 13), (0, 4, 14)):  # carbones
        k.crag((x, y, 199), (s, s, s * 0.7), r, 10, bevel=1.2, tone=0.0, shade=0.6)
    k.cushion((-30, 44, -13), (22, 18), 4.0, 8511, drop=14.0, until=2)
    k.cushion((46, 18, -9), (18, 16), 4.0, 8512, drop=14.0, until=2)
    k.ground_moss(low=-34.0, high=34.0, amount=0.8)
    k.bake(reach=45.0, ground=False)
    return far(k, "SM_PuzzleTorch", torch)


def flame(lod=0):
    """Llama de cinco lenguas (R = altura: 0 base clara, 1 punta). Mismo origen que la antorcha."""
    k = Wild(8540, lod)
    for x, y, h, w, bend in ((0, 0, 74, 17, (7, -4)), (13, 7, 50, 12, (9, 8)), (-12, 9, 46, 12, (-9, 7)), (4, -14, 54, 12, (3, -11)), (-13, -9, 32, 10, (-9, -6))):
        b = np.array([*bend, 0.0])
        base = np.array([x, y, 192.0])
        k.wood([base, base + Z * h * 0.22 + b * 0.05, base + Z * h * 0.50 - b * 0.35, base + Z * h * 0.78 + b * 0.25, base + Z * h + b], (w * 0.55, w, w * 0.78, w * 0.36, 0.4),
               6, 7, flute=0.10, lobes=2, slot="Glow", tone=(0.0, 1.0), wear=0.0, shade=lambda co: np.ones(len(co)))
    k.free = True
    return k


# ---------------------------------------------------------------------------
# Altar de habilidad
# ---------------------------------------------------------------------------

def shrine(lod=0):
    """Dos hojas de piedra que se abren alrededor de la espiga de luz, hecha de cristal, sobre una grada de ocho lados."""
    k = Wild(8600, lod)
    r = np.random.RandomState(8601)
    octo = lambda w, a0=0.0: [(np.array([math.cos(a0 + i * math.pi / 4), math.sin(a0 + i * math.pi / 4), 0.0]), w) for i in range(8)]
    for i in range(8):                                         # grada: ocho cuñas
        a = i * math.pi / 4
        c, s = math.cos(a), math.sin(a)
        half = math.pi / 8
        planes = [(X, 98.0 + r.uniform(-2, 2)), (-X, -40.0), (np.array([-math.sin(half), math.cos(half), 0]), -0.6), (np.array([-math.sin(half), -math.cos(half), 0]), -0.6),
                  (unit(Z + X * 0.03 + Y * r.uniform(-0.02, 0.02)), 21.0), (-Z, 21.0)]
        k.chisel("Stone", planes, (0, 0, -8), [(c, s, 0), (-s, c, 0), Z], bevel=k.edge(3.6), floor=-20.0, tone=0.35 + 0.4 * r.rand())
    k.chisel("Stone", octo(66.0) + [(Z, 9.0), (-Z, 9.0)], (0, 0, 20), bevel=k.edge(3.4), tone=0.55)
    for i in range(8):                                         # surcos de luz en la grada
        a = (i + 0.5) * math.pi / 4
        d = np.array([math.cos(a), math.sin(a), 0.0])
        fr = Frame((0, 0, 29), d, np.cross(Z, d))
        plate(k, "Glow", fr, [(38, -1.9), (57, -2.6), (63, 0), (57, 2.6), (38, 1.9)], -2.0, 1.2, bevel=k.edge(0.5), tone=0.7, until=2)
    k.chisel("Stone", [(unit(q + Z * 0.16), w) for q, w in octo(27.0, math.pi / 8)] + [(Z, 24.0), (-Z, 24.0)], (0, 0, 50), bevel=k.edge(2.8), tone=0.42)
    k.chisel("Stone", [(unit(q - Z * 0.75), w) for q, w in octo(27.0)] + [(Z, 7.0), (-Z, 12.0)], (0, 0, 78), bevel=k.edge(2.4), tone=0.6)
    k.lathe("Glow", [(20, 85.6), (0, 86.4)], 8, (0, 0, 0), tone=0.5, reduce=False)
    for s in (-1, 1):                                          # hojas: tres dovelas que siguen una curva
        arc = [np.array([0.0, s * y, z]) for y, z in ((60, 20), (74, 84), (66, 148), (30, 212))]
        wide = (30.0, 40.0, 31.0, 3.0)
        for i in range(3):
            p, q = arc[i], arc[i + 1]
            e = unit(q - p)
            n = unit(np.cross(X, e)) * -s
            n = n if n[1] * s > 0 else -n                      # hacia fuera
            long = float(np.linalg.norm(q - p)) / 2
            w0, w1 = wide[i], wide[i + 1]
            slope = (w0 - w1) / (2 * long)
            thick = (15.0, 13.0, 9.5)[i]
            planes = [(unit(X + Z * slope), (w0 + w1) / 2 / math.hypot(1, slope)), (unit(-X + Z * slope), (w0 + w1) / 2 / math.hypot(1, slope)),
                      (unit(Y + X * 0.32), thick), (unit(Y - X * 0.32), thick), (-Y, thick * 0.55), (Z, long + 1.5), (-Z, long + 3.0)]
            k.chisel("Stone", planes, (p + q) / 2, [X * (1 if np.dot(np.cross(n, e), X) > 0 else -1), n, e], bevel=k.edge(3.0), tone=(0.4, 0.6, 0.5)[i])
        k.crag((26, s * 70, 24), (17, 13, 15), r, 11, bevel=1.8, tone=0.5)
        k.crag((-24, s * 74, 22), (14, 15, 12), r, 11, bevel=1.8, tone=0.4)
    gem = lambda c, ax, planes, tone=None: k.chisel("Crystal", planes, c, ax, bevel=k.edge(1.3), gem=True, wear=1.0, tone=tone)
    almond = [(unit(np.array([math.cos(a), 1.35 * math.sin(a), 0.40])), 15.0) for a in np.arange(6) * math.pi / 3]
    almond += [(unit(np.array([math.cos(a + 0.5), 1.35 * math.sin(a + 0.5), -0.62])), 16.5) for a in np.arange(6) * math.pi / 3]
    gem((0, 0, 124), [Y, -X, Z], almond)
    for s in (-1, 1):                                          # los tres trazos de cada lado, sueltos entre las hojas y la almendra
        for z, long, y in ((156, 13, 24), (132, 18, 29), (108, 14, 26)):
            e = unit(np.array([0.0, s * 0.86, 0.62]))
            side = unit(np.cross(e, X))
            gem((0, s * y, z), [X, side, e], [(unit(q * (1, 1, 0) + Z * h), w) for q, w in ((X, 4.4), (-X, 4.4), (Y, 4.4), (-Y, 4.4)) for h in (0.28, -0.28)] + [(Z, long), (-Z, long)])
    k.cushion((-70, 44, 14), (22, 20), 4.0, 8611, until=2)
    k.cushion((58, -62, 14), (20, 16), 4.0, 8612, until=2)
    k.ground_moss(high=26.0, amount=0.75)
    k.support = zk.Rests((-99, 99, -99, 99, -10.0), *((-6, 6, -60, 60, z) for z in (108.0, 132.0, 156.0)))  # los trazos flotan a propósito
    k.bake(reach=50.0)
    return far(k, "SM_AbilityShrine", shrine)


BUILDERS = {**{n: (lambda lod, n=n: swamp_tree(n, lod)) for n in SPECIES}, "SM_SwampRootsA": lambda lod: roots(0, lod), "SM_SwampRootsB": lambda lod: roots(1, lod),
            "SM_ReedsA": lambda lod: reeds(0, lod), "SM_ReedsB": lambda lod: reeds(1, lod), "SM_LilyPadsA": lambda lod: lily_pads(0, lod),
            "SM_LilyPadsB": lambda lod: lily_pads(1, lod), "SM_SwampShoreA": zk.two(lambda lod: shore(0, lod)), "SM_SwampShoreB": zk.two(lambda lod: shore(1, lod)),
            "SM_SwampShoreCorner": zk.two(lambda lod: shore(2, lod)), "SM_SwampWater": water, "SM_PuzzleTorch": zk.two(torch), "SM_TorchFlame": flame,
            "SM_MarkSun": lambda lod: zk.symbol("Sun", lod), "SM_MarkMoon": lambda lod: zk.symbol("Moon", lod),
            "SM_MarkStar": lambda lod: zk.symbol("Estrella", lod), "SM_AbilityShrine": zk.two(shrine)}
SINKS = {"SM_SwampTreeA": (-34.0, -8.0), "SM_SwampTreeB": (-24.0, -8.0), "SM_SwampRootsA": (-32.0, -14.0), "SM_SwampRootsB": (-26.0, -12.0),
         "SM_ReedsA": (-14.0, -8.0), "SM_ReedsB": (-14.0, -8.0), "SM_SwampShoreA": (-66.0, -40.0), "SM_SwampShoreB": (-66.0, -40.0),
         "SM_SwampShoreCorner": (-66.0, -40.0), "SM_PuzzleTorch": (-90.0, -50.0), "SM_AbilityShrine": (-34.0, -18.0),
         **{n: None for n in ("SM_LilyPadsA", "SM_LilyPadsB", "SM_SwampWater", "SM_TorchFlame", "SM_MarkSun", "SM_MarkMoon", "SM_MarkStar")}}
# Metros de cada cambio de LOD.
JUMPS = {"SM_SwampTreeA": (20, 38, 60), "SM_SwampTreeB": (20, 38, 60), "SM_SwampRootsA": (25,), "SM_SwampRootsB": (25,), "SM_ReedsA": (22,),
         "SM_SwampShoreA": (35,), "SM_SwampShoreB": (35,), "SM_SwampShoreCorner": (35,), "SM_PuzzleTorch": (40,), "SM_AbilityShrine": (40,)}


def marks_at(kind, x, y, z=0.0, note=""):
    """Las cuatro copias de un símbolo alrededor de la antorcha o del prisma: (malla, posición, giro, escala)."""
    return [("SM_Mark" + kind + note, (x + FACE * math.sin(a), y - FACE * math.cos(a), z + MARK_Z), math.degrees(a), 1.0) for a in np.arange(4) * math.pi / 2]


def corner(objs, extra):
    """Rincón montado con las mismas reglas que el juego: el agua del oeste con una antorcha encendida y otra apagada."""
    items = zk.around_rect(-400, 400, -700, 700, ("SM_SwampShoreA", "SM_SwampShoreB"), "SM_SwampShoreCorner") + [("SM_SwampWater", (0, 0, WATER), 0, 1.0)]
    for kind, x, y, on in (("Star", -40, 250, True), ("Moon", 60, -330, False)):
        items += [("SM_PuzzleTorch", (x, y, 0), 0, 1.0)] + marks_at(kind, x, y, note="" if on else "_Off") + ([("SM_TorchFlame", (x, y, 0), 0, 1.0)] if on else [])
    r = np.random.RandomState(5)
    for x, y, s in ((-330, 560, 1.0), (-300, 610, 0.8), (330, 480, 1.05), (350, 540, 0.9), (300, -600, 1.0), (345, -560, 0.85), (-345, -470, 0.9), (350, 60, 0.8)):
        items.append(("SM_ReedsA", (x, y, WATER), r.uniform(0, 360), s))
        items.append(("SM_ReedsB", (x + r.uniform(-40, 40), y - 50, WATER), r.uniform(0, 360), s * 1.1))
    for x, y in ((-230, 420), (180, 520), (-150, -120), (210, -80), (-250, 40), (120, 90), (240, -420)):
        items.append(("SM_LilyPads" + "AB"[r.randint(2)], (x, y, WATER), r.uniform(0, 360), r.uniform(0.85, 1.2)))
    for x, y, n, yaw, s in ((860, 520, "A", 40, 1.0), (1150, -260, "B", 200, 1.0), (980, 1300, "B", 80, 0.92), (1750, 700, "A", 160, 1.1), (1900, -900, "A", 250, 0.95),
                            (2500, 200, "B", 10, 1.1), (2900, 1500, "A", 90, 1.05), (2700, -1900, "B", 300, 1.0), (520, -1250, "A", 310, 0.95), (3600, -600, "A", 20, 1.1)):
        items.append(("SM_SwampTree" + n, (x, y, 0), yaw, s))
    for x, y, n, yaw in ((620, 330, "A", 20), (560, -300, "B", 100), (-560, 480, "B", 10), (700, -760, "A", 80), (900, 130, "B", 200)):
        items.append(("SM_SwampRoots" + n, (x, y, 0), yaw, 1.0))
    items.append(("SM_AbilityShrine", (1350, 330, 0), 100, 1.0))
    for i in range(5):                                         # la ruina de siempre, al fondo
        items.append(("SM_RuinWall" + "AB"[i % 2], (1600, -1000 + 250 * i, 0), 90, 1.0))
    items += [("SM_RuinEnd", (1600, -1070, 0), 90, 1.0), ("SM_RuinEnd", (1600, 70, 0), 270, 1.0)]
    for x, y, n in ((-560, -160, "SM_RockB"), (640, 80, "SM_RockC"), (520, 700, "SM_RockB"), (-610, 700, "SM_RockC")):
        items.append((n, (x, y, 0), r.uniform(0, 360), 1.0))
    for _ in range(420):                                       # hierba alrededor, sin pisar el agua
        x, y = r.uniform(-900, 1500), r.uniform(-1300, 1300)
        if abs(x) < 450 and abs(y) < 750:
            continue
        items.append(("SM_Grass" + "AB"[r.randint(2)], (x, y, 0), r.uniform(0, 360), r.uniform(0.8, 1.2)))
    return [q for q in items if q[0] in objs or q[0] in extra]


def previews(out, objs, bld, repo, report):
    import zone_preview as zp

    extra = zp.borrow(repo, "swamp", {"forest.blend": ("SM_RuinWallA", "SM_RuinWallB", "SM_RuinEnd", "SM_RockB", "SM_RockC"), "nature.blend": ("SM_GrassA", "SM_GrassB")})
    for o in objs.values():
        zp.paint(o, "swamp")
        o.hide_render = True
    extra.update({n + "_Off": zp.unlit(objs[n], "swamp") for n in ("SM_MarkSun", "SM_MarkMoon", "SM_MarkStar")})
    on = lambda kind, note="_Off": [("SM_PuzzleTorch", (0, 0, 0), 0)] + [(n, q, w) for n, q, w, _s in marks_at(kind, 0, 0, note=note)]
    figure = zp.alba(bld, repo)
    paths = [zp.catalog(out, "swamp", {**objs, **extra}, figure, BUDGET, "cienaga_piezas", "Ciénaga de Ecos: piezas de entorno (Alba, 169 cm)", [
        [("SM_SwampTreeA", 0), ("SM_SwampTreeB", 0), None, ("SM_AbilityShrine", 0)],
        [("SM_PuzzleTorch", on("Sun", "") + [("SM_TorchFlame", (0, 0, 0), 0)], "encendida, Sol"),
         ("SM_PuzzleTorch", on("Moon"), "apagada, Luna"), ("SM_PuzzleTorch", on("Star"), "apagada, Estrella"), None, ("SM_ReedsA", 0), ("SM_ReedsB", 0)],
        [("SM_SwampShoreA", 90), ("SM_SwampShoreB", 90), ("SM_SwampShoreCorner", 45), None, ("SM_SwampRootsA", 20), ("SM_SwampRootsB", 0), ("SM_LilyPadsA", 0), ("SM_LilyPadsB", 0)]], raise_by={"SM_PuzzleTorch": 34.0, "SM_SwampShoreA": 58.0, "SM_SwampShoreB": 58.0, "SM_SwampShoreCorner": 58.0}, tilt=(9, 9, 24))]
    paths.append(zp.scene(out, "swamp", {**objs, **extra}, corner(objs, extra), figure, (-560, 40, 0), 20, [(-410, 410, -710, 710)], "cienaga_rincon",
                          [((-1010, -330, 235), (200, 130, 55), 82), ((-250, 1120, 200), (120, -60, 40), 74)]))
    zp.materials("swamp")
    report["lod_jumps"], sheets = zp.lod_jumps(out, "swamp", objs, figure, [(n, m, -70 if "Mark" in n else 25, -WATER if n.startswith("SM_SwampShore") else 0) for n, m in JUMPS.items()], "cienaga_lod")
    return paths + sheets


def run(args, spec, repo, out_root, report, bld):
    sheets = lambda out, objs: previews(out, objs, bld, repo, report)
    sk.run(args, spec, repo, out_root, report, bld, BUDGET, BUILDERS, sheets, SINKS)
    if args.mode == "previews":
        return
    ends = {"SM_SwampShoreA": [(0, -100), (0, 100)], "SM_SwampShoreB": [(0, -100), (0, 100)], "SM_SwampShoreCorner": [(0, 100), (1, -100)]}
    report["seams"] = {}
    for lod in range(2):                                       # el .blend guarda el LOD 0; los demás se miran en su FBX
        zk.check_seams(bld, out_root, report, {sk.vil.lod_name(n, lod): v for n, v in ends.items()})
    report["ok"] = not report["errors"]
