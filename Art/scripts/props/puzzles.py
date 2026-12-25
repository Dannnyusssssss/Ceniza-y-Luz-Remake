"""Letrero y piezas de los puzzles de Lumbre y Bosque (SM_*, mallas fijas): letrero, mural, interruptor, bloque y piedra fija.

Las cotas son las de los cubos de colisión que sustituyen. El importador invierte el eje Y: la cara que en Unreal mira a +Y se
modela aquí en -Y.

- SM_Signpost: tablero de 110 x 70 con el centro en z 118; la cara escrita mira a +X. Los trazos no son letras.
- SM_MuralStone (240 x 60 x 220) y SM_SwitchStone (100 x 60 x 150): cara lisa a 30 cm del centro, donde el juego pinta los símbolos.
- SM_PushBlock: caja de madera herrada, siempre dentro de 160 x 160 x 160. SM_PuzzleSolid: sillares fijos de 180 x 180 x 160.
- Las que llevan contorno (letrero, interruptor y bloque) son volúmenes cerrados y sin hojas sueltas.
"""

import math

import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

import scenery_kit as sk
from forest import stack
from nature import tangents, unit
from sanctuary import lods, plate
from scenery_kit import Scenery, block_planes, rock_planes
from village_kit import Frame, X, Y, Z

BUDGET = {"SM_Signpost": (1200, 420, 150), "SM_MuralStone": (2000, 640, 200), "SM_SwitchStone": (1100, 360, 130), "SM_PushBlock": (1900, 520, 220),
          "SM_PuzzleSolid": (1300, 400, 130)}
FACE = -30.0                            # cara de los símbolos (en Unreal, +30)
DARK = "WoodDark"


def smooth_face(k, xs, zs, tone=0.5):
    """Cara plana mirando a -Y en FACE, en rejilla para que la oclusión de los bordes no manche el centro."""
    if k.seed() is None:
        return
    co = [(x, FACE, z) for z in zs for x in xs]
    n = len(xs)
    faces = [f for j in range(len(zs) - 1) for i in range(n - 1) for a in [j * n + i] for f in ((a, a + 1, a + n + 1), (a, a + n + 1, a + n))]
    k.put("Stone", co, [-Y] * len(co), [(x / 100, z / 100) for x, _y, z in co], faces, tone)


def sealed(k, name):
    """Para el contorno de casco invertido: desde fuera nunca se ve el revés de una cara. 26 rumbos, rayos cada 3 cm."""
    tree = BVHTree.FromPolygons([tuple(p) for p in k.co], list(k.faces))
    co = np.array(k.co)
    mid, reach = (co.min(axis=0) + co.max(axis=0)) / 2, float(np.linalg.norm(np.ptp(co, axis=0))) / 2
    shown = total = 0
    for d in [unit(np.array([a, b, c], float) + (0.013, 0.021, 0.017)) for a in (-1, 0, 1) for b in (-1, 0, 1) for c in (-1, 0, 1) if a or b or c]:
        u, v = tangents(d)
        for s in np.arange(-reach, reach, 3.0):
            for t in np.arange(-reach, reach, 3.0):
                _p, n, i, _d = tree.ray_cast(Vector(mid + d * 2 * reach + u * s + v * t), Vector(-d), 4 * reach)
                if i is not None:
                    a, b, c = (np.array(k.co[j]) for j in k.faces[i])
                    total += 1
                    back = float(np.cross(b - a, c - a) @ d) < -1e-6
                    shown += back
    print(f"CONTORNO {name} LOD{k.lod}: {shown} de {total} rayos ven el revés")
    if shown > total * 0.0005:
        raise RuntimeError(f"{name}: {shown} de {total} rayos ven el revés de una cara")
    return k


# ---------------------------------------------------------------------------
# Letrero
# ---------------------------------------------------------------------------

# Trazos de cada renglón: (inicio, fin) a lo largo del tablero.
LINES = (((-35, -13), (-7, 9), (15, 35)), ((-35, -21), (-15, 13), (19, 32)), ((-35, -5), (1, 19)))


def scrawl(k, fr, a, b, v, d, r):
    """Trazo de gubia: cinta ondulada que se afina en las puntas."""
    if k.seed(1) is None:
        return
    n = max(3, int((b - a) / 2.0)) if k.lod == 0 else 2
    phase, co = r.uniform(0, 6.28), []
    for t in np.linspace(0, 1, n + 1):
        u = a + (b - a) * t
        mid = v + (1.25 * math.sin(phase + u * 0.62) if k.lod == 0 else 0.0)
        half = 0.5 + 1.5 * math.sin(math.pi * min(1.0, 0.15 + t * 0.8)) ** 0.6
        co += [fr.p(u, mid - half, d), fr.p(u, mid + half, d)]
    k.put(DARK, co, [fr.n] * len(co), [(p[1] / 100, p[2] / 100) for p in co],
          [f for i in range(0, 2 * n, 2) for f in ((i, i + 2, i + 3), (i, i + 3, i + 1))], 0.0, 0.0, 0.72)


def signpost(lod=0):
    k = Scenery(7000, lod)
    r = np.random.RandomState(7001)
    k.beam(DARK, [(-9, 0, -26), (-9, 0, 170)], X, 13, 6.5, back=6.5, closed=True, bevel=2.2, segs=3, bow=(0, 1.2, 0), tone=0.45)
    fr = Frame((0, 0, 118), Y, Z)
    for (v, h, w, shift, turn), marks in zip(((23.4, 22.6, 108, 1.0, 0.010), (0.2, 22.8, 112, -1.5, -0.008), (-23.2, 23.0, 105, 1.5, 0.006)), LINES):
        u_ax = fr.u * math.cos(turn) + fr.v * math.sin(turn)
        k.box("Wood", fr.p(shift, v, 1.0), (w, h, 7.2), axes=(u_ax, np.cross(fr.n, u_ax), fr.n), bevel=1.7, jitter=0.35, tone=0.45 + 0.4 * r.rand())
        for a, b in marks:
            scrawl(k, fr, a, b, v + turn * (a + b) / 2, 5.3, r)
        for u in (-46, 46):
            k.lathe(DARK, [(2.2, 0), (2.0, 1.2), (0, 1.9)], 6, fr.p(u, v, 4.3), axis=fr.n, tone=0.2, until=0)
    for u in (-46, 46):                                        # travesaños por detrás
        k.box(DARK, fr.p(u, 0, -4.6), (10, 62, 5.4), axes=(fr.u, fr.v, fr.n), bevel=1.4, jitter=0.4, tone=0.4, until=1)
    k.box(DARK, (-4, 0, 161), (9, 92, 7), bevel=1.6, jitter=0.4, tone=0.3, until=1)
    for s in (-1, 1):                                          # tejadillo a dos aguas
        a = math.radians(27)
        down = np.array([s * math.cos(a), 0, -math.sin(a)])
        up = np.array([s * math.sin(a), 0, math.cos(a)])
        k.box(DARK, np.array([-5, 0, 174]) + down * 9.6, (20, 124, 3.8), axes=(down, np.cross(up, down), up), bevel=1.3, jitter=0.7, tone=0.55)
    for center, size, until in (((2, -13, 0), (12, 13, 11), 2), ((-3, 14, -1), (13, 11, 10), 1), ((-22, 1, -1), (10, 12, 10), 1)):
        k.chisel("Stone", rock_planes(size, r, 11), center, bevel=1.5, until=until, wear=0.5)
    k.ground_moss(low=-8.0, high=16.0, amount=0.9)
    k.bake(reach=30.0)
    return sealed(k, "SM_Signpost")


# ---------------------------------------------------------------------------
# Piedras de los símbolos
# ---------------------------------------------------------------------------

def mural(lod=0):
    """Losa antigua enmarcada: zócalo, jambas y dintel de sillares alrededor de la cara de los símbolos (x ±117, z 75-187)."""
    k = Scenery(7100, lod)
    r = np.random.RandomState(7101)
    slab = [(X, 122.0), (-X, 122.0), (-Y, 28.5), (unit(Y + Z * 0.02), 28.0), (Z, 106.0), (-Z, 60.0), (unit(np.array([0.9, 0.9, 0.5])), 118.0)]
    k.chisel("Stone", slab, (0, 0, 92), bevel=4.0, tone=0.42)
    count = (8, 5, 3)[lod]
    smooth_face(k, np.linspace(-120, 120, count), np.linspace(42, 196, (6, 4, 3)[lod]))
    cuts = (-135.0, -52.0, 47.0, 135.0)
    for i, (a, b) in enumerate(zip(cuts, cuts[1:])):           # zócalo
        k.ashlar(((a + b) / 2, r.uniform(-1, 1), 8), (b - a - 0.8, 78, 72), r, chips=2, chip=0.13, bevel=4.5, floor=-20.0, tone=(0.3, 0.55, 0.4)[i])
    for s in (-1, 1):                                          # jambas
        levels = (40.0, 92.0, 147.0, 196.0) if s < 0 else (40.0, 104.0, 152.0, 196.0)
        for z0, z1 in zip(levels, levels[1:]):
            k.chisel("Stone", block_planes((15.6, 72, z1 - z0 - 0.6), r, 1, 0.5, lean=0.012), (s * 127.2, r.uniform(-1, 1), (z0 + z1) / 2), bevel=2.8,
                     keep=6, tone=0.35 + 0.4 * r.rand())
    k.box("Stone", (0, -30, 193), (236, 8, 7), bevel=1.8, jitter=0.4, until=1, tone=0.6, skip="xXY")
    k.ashlar((-62, 0, 209), (156, 80, 27), r, chips=3, chip=0.5, bevel=4.2, tone=0.5)
    k.chisel("Stone", block_planes((119, 78, 26), r, 2, 0.5) + [(unit(np.array([1.0, -0.25, 0.9])), 47.0)], (77, 0, 208.5), bevel=4.2, keep=7, tone=0.35)
    k.chisel("Stone", block_planes((92, 58, 20), r, 2, 0.5) + [(unit(np.array([0.7, 0.2, 1.0])), 27.0)], (-38, 2, 231), bevel=3.6, keep=7, tone=0.65)
    k.cushion((58, 4, 222), (30, 24), 5.0, 91, drop=14.0)
    k.cushion((-112, -8, 223), (20, 22), 4.5, 92, drop=12.0)
    k.cushion((-104, -34, 44), (26, 7), 3.0, 93, drop=8.0, until=0)
    k.cushion((66, 34, 44), (34, 8), 3.5, 94, drop=8.0, until=0)
    k.creeper([(-126, -34, 222), (-130, -39, 200), (-126, -36, 168), (-128, -36, 132), (-125, -36, 96), (-127, -39, 40)], 95, leaf=(8, 11.5), gap=7.5)
    k.creeper([(70, 36, 222), (76, 40, 200), (66, 30, 160), (80, 30, 122), (70, 30, 84)], 96, leaf=(11, 16), gap=9.0)
    k.ground_moss(high=34.0, amount=0.85)
    k.bake(reach=45.0)
    k.co = [np.clip(p, (-135.0, -45.0, -99.0), (135.0, 45.0, 999.0)) if p[2] < 181 else p for p in k.co]
    return k


def switch_stone(lod=0):
    """Medallón de piedra sobre un pie: cabeza de ocho lados con un cerco que rodea la cara de los símbolos (radio 41, centro z 100)."""
    k = Scenery(7200, lod)
    r = np.random.RandomState(7201)
    k.ashlar((0, 0, 5), (105, 66, 54), r, chips=3, chip=0.2, bevel=4.2, tone=0.35)
    k.ashlar((0, 0, 43), (84, 50, 40), r, chips=1, chip=0.12, bevel=3.2, tone=0.6)
    octo = [(np.array([math.cos(i * math.pi / 4), 0, math.sin(i * math.pi / 4)]), 49.6) for i in range(8)]
    head = octo + [(-Y, 29.2 if lod < 2 else 30.0), (unit(Y + Z * 0.04), 28.5), (unit(np.array([0.8, 0.9, 0.7])), 46.0), (unit(np.array([-1.0, 0.8, 0.2])), 50.0)]
    k.chisel("Stone", head, (0, 0, 100), bevel=3.4, tone=0.45, keep=10)
    if k.seed(1) is not None:                                  # cara lisa (lejos, la de la propia cabeza)
        sides = 16
        rings = (0.0, 22.0, 43.0) if lod == 0 else (0.0, 43.0)
        co, faces = [(0, FACE, 100)], []
        for i, rad in enumerate(rings[1:]):
            base = len(co)
            co += [(rad * math.cos(2 * math.pi * (j + 0.5) / sides), FACE, 100 + rad * math.sin(2 * math.pi * (j + 0.5) / sides)) for j in range(sides)]
            for j in range(sides):
                q = (j + 1) % sides
                faces += [(0, base + j, base + q)] if i == 0 else [(base - sides + j, base + j, base + q), (base - sides + j, base + q, base - sides + q)]
        k.put("Stone", co, [-Y] * len(co), [(p[0] / 100, p[2] / 100) for p in co], faces, 0.5)
    fr = Frame((0, 0, 100), X, Z)
    for i in range(8):                                         # cerco: ocho dovelas
        a0, a1 = (i - 0.5) * math.pi / 4 + 0.012, (i + 0.5) * math.pi / 4 - 0.012
        c = math.cos(math.pi / 8)
        poly = [(q / c * math.cos(a), q / c * math.sin(a)) for q, a in ((41.2, a0), (49.0, a0), (49.0, a1), (41.2, a1))]
        plate(k, "Stone", fr, poly, 27.0, 34.4 + r.uniform(-0.5, 0.5), bevel=1.7, until=1, tone=0.55 + 0.35 * r.rand(), hide=None)
    k.cushion((-1, 6, 150), (13, 13), 3.5, 97, drop=2.5)
    k.ground_moss(high=30.0, amount=0.85)
    k.bake(reach=35.0)
    return sealed(k, "SM_SwitchStone")


# ---------------------------------------------------------------------------
# Bloque que se empuja y piedra fija
# ---------------------------------------------------------------------------

def push_block(lod=0):
    """Caja de tablones con cantoneras de hierro y un rombo en cada cara: igual por los cuatro lados."""
    k = Scenery(7300, lod)
    core = 73.5 if lod < 2 else 76.5
    k.box("Wood", (0, 0, 79), (2 * core, 2 * core, 154), bevel=0, tone=0.1 if lod < 2 else 0.6, shade=0.55 if lod < 2 else 0.95)
    for sx in (-1, 1):
        for sy in (-1, 1):
            k.box(DARK, (sx * 68.5, sy * 68.5, 80), (21, 21, 156), bevel=2.0, tone=0.5)
            for z in (13, 147):                                # cantoneras
                k.box("Metal", (sx * 66.8, sy * 66.8, z), (26, 26, 26), bevel=2.0, tone=0.35)
    state = k.rng.get_state()
    for i in range(4):
        k.rng.set_state(state)                                 # el mismo azar: cuatro caras iguales
        a = i * math.pi / 2
        n = np.round([math.cos(a), math.sin(a), 0.0])
        fr = Frame((0, 0, 0), np.cross(Z, n), Z)
        ax = (fr.u, fr.v, fr.n)
        for j in range(5):
            k.box("Wood", fr.p(-46.8 + 23.4 * j, 80, 73.0), (22.7, 130, 7.4), axes=ax, bevel=1.7, skip="yYz", tone=(0.55, 0.8, 0.42, 0.7, 0.6)[j], until=1)
        k.box(DARK, fr.p(0, 10.5, 72), (118, 18, 14), axes=ax, bevel=2.0, skip="xXz", tone=0.4)
        k.box(DARK, fr.p(0, 149.5, 70), (118, 18, 18), axes=ax, bevel=2.0, skip="xX", tone=0.4)
        k.box(DARK, fr.p(0, 80, 73), (118, 17, 11), axes=ax, bevel=2.0, skip="xXz", tone=0.6, until=1)
        plate(k, "Metal", fr, [(0, 58), (22, 80), (0, 102), (-22, 80)], 70.0, 79.8, bevel=1.8, tone=0.6, until=1)
        plate(k, "Metal", fr, [(0, 71), (9, 80), (0, 89), (-9, 80)], 78.0, 80.0, bevel=0.0, tone=0.05, until=0)
    for j in range(5):                                         # tapa
        k.box("Wood", (0, -50.0 + 25.0 * j, 153.5), (126, 24.3, 7), bevel=1.7, skip="xXz", tone=(0.7, 0.45, 0.8, 0.5, 0.65)[j], until=1)
    k.bake(reach=30.0)
    k.co = [np.clip(p, (-80.0, -80.0, 0.0), (80.0, 80.0, 160.0)) for p in k.co]
    return sealed(k, "SM_PushBlock")


def puzzle_solid(lod=0):
    """Piedra que no se mueve: tres hiladas de sillares hundidas en el suelo, con musgo y enredadera."""
    k = Scenery(7400, lod)
    r = np.random.RandomState(7401)
    stack(k, r, (-26, 58, 112), ((184, 184), (174, 174)))
    k.chisel("Stone", block_planes((108, 178, 46), r, 2, 0.3) + [(unit(np.array([-0.8, -0.7, 0.9])), 73.0)], (-35, 0, 135), bevel=5.0, keep=7, tone=0.6)
    k.chisel("Stone", block_planes((68, 176, 42), r, 2, 0.3) + [(unit(np.array([0.7, 0.8, 1.0])), 66.0)], (54.5, 0, 133), bevel=5.0, keep=7, tone=0.35)
    k.cushion((-34, 30, 158), (40, 36), 6.0, 61, drop=16.0, until=2)
    k.cushion((58, -46, 154), (24, 28), 5.0, 62, drop=14.0)
    k.creeper([(-88, 40, 152), (-90, 46, 118), (-88, 34, 88), (-92, 44, 56), (-93, 34, 24)], 63, leaf=(11, 16), gap=8.5)
    k.creeper([(40, -89, 150), (34, -89, 116), (46, -89, 84), (36, -93, 50)], 64, leaf=(11, 16), gap=8.5)
    k.ground_moss(high=44.0, amount=0.95)
    k.bake(reach=45.0)
    return k


BUILDERS = {"SM_Signpost": signpost, "SM_MuralStone": mural, "SM_SwitchStone": switch_stone, "SM_PushBlock": push_block, "SM_PuzzleSolid": puzzle_solid}
SINKS = {"SM_Signpost": (-30.0, -20.0), "SM_MuralStone": (-34.0, -20.0), "SM_SwitchStone": (-26.0, -16.0), "SM_PushBlock": None}
LIMITS = {"SM_MuralStone": (120, 30), "SM_SwitchStone": (50, 30), "SM_PushBlock": (64.5, 64.5), "SM_PuzzleSolid": (90, 90)}  # el bloque: 80 justos


# ---------------------------------------------------------------------------
# Vistas previas, con los símbolos del juego (medidas de zones_pieces.py) solo para comprobar que caben
# ---------------------------------------------------------------------------

def symbols(places):
    k = Scenery(7900)

    def bar(x, z, dx, dz, length, width, angle):
        a = math.radians(angle)
        u = np.array([math.cos(a), 0, math.sin(a)])
        k.box("Glow", (x + dx * 1.4, FACE - 2, z + dz * 1.4), (length * 1.4, 4, width * 1.4), axes=(u, Y, np.cross(u, Y)), bevel=0)

    def disc(x, z, diameter):
        k.lathe("Glow", [(diameter * 0.7, 0), (diameter * 0.7, 4), (0, 4)], 20, (x, FACE, z), axis=-Y)

    for name, x, z, dots in places:
        if name == "Sol":
            disc(x, z, 24)
            for i in range(8):
                a = math.radians(45 * i)
                bar(x, z, 22 * math.cos(a), 22 * math.sin(a), 12, 5, 45 * i)
        elif name == "Estrella":
            for angle, length in ((0, 56), (90, 56), (45, 30), (135, 30)):
                bar(x, z, 0, 0, length, 8, angle)
        else:
            disc(x, z, 48)
        for d in range(dots):
            k.box("Glow", (x + (d - (dots - 1) / 2) * 16, FACE - 2, z - 60), (11, 5, 11), bevel=0)
    return k


def at(name, x=0, y=0, turn=0, z=0):
    return (name, (x, y, z), turn, 1)


SHEETS = [
    {"name": "puzzles", "items": [at("SM_MuralStone", 0, 0), at("pvMural", 0, 0), at("SM_SwitchStone", 240, 0), at("pvSwitch", 240, 0), at("SM_PushBlock", 410, 0),
                                  at("SM_PuzzleSolid", 640, 0)], "figure": (-190, 0, 0), "cams": [(-90, 5, 1.0), (-62, 20, 1.0), (110, 14, 1.0)], "size": (1150, 560)},
    {"name": "letrero", "items": [at("SM_Signpost")], "figure": (0, 105, 0), "cams": [(0, 4, 1.15), (38, 12, 1.15), (205, 10, 1.15)]},
    {"name": "puzzles_cerca", "items": [at("SM_SwitchStone", 0, 0), at("pvSwitch", 0, 0), at("SM_PushBlock", 200, 0)], "cams": [(-70, 12, 1.2), (-130, 30, 1.2)],
     "size": (960, 640)},
    {"name": "lod_puzzles", "items": lods("SM_MuralStone", 330, 0) + [(n, (x, -260, 0), a, s) for n, (x, _y, _z), a, s in lods("SM_PushBlock", 330, 0)]
     + [(n, (x, -480, 0), a, s) for n, (x, _y, _z), a, s in lods("SM_SwitchStone", 330, 0)]
     + [(n, (x, -650, 0), a - 90, s) for n, (x, _y, _z), a, s in lods("SM_Signpost", 330, 0)], "cams": [(-90, 28, 1.3)], "size": (1300, 1000)},
]


def previews(out, objs):
    import scenery_preview

    marks = {"pvMural": [("Sol", -78, 145, 1), ("Estrella", 0, 145, 2), ("Luna", 78, 145, 3)], "pvSwitch": [("Sol", 0, 100, 0)]}
    return scenery_preview.sheets(out, {**objs, **{n: symbols(p).finish(n).to_object(n) for n, p in marks.items()}}, SHEETS)


def run(args, spec, repo, out_root, report, bld):
    sk.run(args, spec, repo, out_root, report, bld, BUDGET, BUILDERS, previews, SINKS, LIMITS)
