"""Casas del pueblo: generador paramétrico (ancho, fondo, variante, semilla y LOD). Las otras casas (houses.py) usan sus piezas.

La cumbrera va a lo largo de X (el lado largo). Se diseña con la puerta y dos ventanas hacia -Y y al final se gira media
vuelta: en el FBX miran a +Y y, como el importador de Unreal invierte ese eje, en el juego miran a -Y local sin girar
nada. La huella `width` x `depth` es la del zócalo de piedra; el tejado sobresale 35 cm en los hastiales y 55 en los aleros.
"""

import math

import numpy as np

from nature import smooth, unit
from village_kit import Frame, Kit, X, Y, Z

INSET = 13.0                            # el revoco queda por dentro del zócalo
PLINTH = 52.0                           # alto del zócalo
WALL = 266.0                            # alto de la pared en el alero
# Variante: puerta (fracción del ancho), buhardilla (o None), chimenea (x, y en fracciones) y hastiales con ventana.
VARIANTS = {0: {"door": -0.02, "dormer": 0.17, "chimney": (-0.29, 0.10), "attic": (1,)},
            1: {"door": 0.14, "dormer": None, "chimney": (0.30, 0.10), "attic": (1, -1)},
            2: {"door": 0.0, "dormer": -0.20, "chimney": (0.27, -0.09), "attic": (-1,)}}


class Roof:
    """Superficie del tejado: pendiente que se tiende en el alero y cumbrera algo vencida por el centro."""

    def __init__(self, width, depth, wall=WALL, pitch=0.99, row=42.0, tile=38.0):
        self.wall, self.row, self.tile = wall, row, tile       # alto de la pared en el alero y medidas de la teja
        self.hx, self.run = width / 2 + 35.0, depth / 2 + 55.0
        self.drop = pitch * self.run
        q = (depth / 2 - INSET) / self.run
        self.top = wall + 24.0 + self.drop * (1.18 * q - 0.18 * q * q)
        s = np.linspace(0, 1, 60)
        self.slope = np.concatenate([[0], np.cumsum(np.hypot(np.diff(s) * self.run, np.diff(1.18 * s - 0.18 * s * s) * self.drop))])
        self.length = float(self.slope[-1])

    def ridge(self, x):
        t = x / self.hx
        return self.top - 13.0 + 22.0 * t * t + 2.0 * math.sin(3.0 * t + 0.8)

    def z(self, x, q):
        return self.ridge(x) - self.drop * (1.18 * q - 0.18 * q * q) + 2.5 * math.sin(x / 95.0 + 1.3) * q

    def at(self, x, dist, side, off=0.0):
        """Punto a `dist` cm de la cumbrera ladera abajo, levantado `off`; devuelve también ladera abajo y normal."""
        q = float(np.interp(dist, self.slope, np.linspace(0, 1, 60))) + max(0.0, dist - self.length) / self.run * 0.75
        p = lambda qq, xx=x: np.array([xx, side * qq * self.run, self.z(xx, qq)])
        down = unit(p(q + 0.01) - p(q - 0.01))
        along = unit(p(q, x + 2) - p(q, x - 2))
        n = np.cross(along, down)
        n = n if n[2] > 0 else -n
        return p(q) + n * off, down, n, along

    def under(self, x, y):
        """Altura de la cara de abajo del tejado: remate de los hastiales."""
        return self.z(x, abs(y) / self.run) - 9.0


def split(r, a, b, lo, hi):
    """Juntas verticales de `a` a `b` con anchos al azar entre lo y hi."""
    cuts = [a]
    while b - cuts[-1] > hi:
        cuts.append(cuts[-1] + min(r.uniform(lo, hi), b - cuts[-1] - lo))
    return cuts + [b]


def plinth(k, faces, door, base=-14.0):
    """Dos hiladas de piedra alrededor de la casa y sillares en las esquinas."""
    for f, (fr, half) in enumerate(faces):
        r = np.random.RandomState(k.rng.randint(1 << 30))
        z1 = 21.0 + r.uniform(-3, 3)
        for row, (z0, top) in enumerate(((base, z1), (z1, PLINTH))):
            spans = [(-half + 24, half - 24)]
            if f == 0 and door is not None:
                spans = [(-half + 24, door - 66), (door + 66, half - 24)]
            for a, b in spans:
                cuts = split(r, a, b, 44, 92)
                for u0, u1 in zip(cuts, cuts[1:]):
                    g = 1.6
                    up = r.uniform(-3, 3) if row else 0.0
                    k.pillow("Stone", fr, [(u0 + g, z0 + g), (u1 - g, z0 + g), (u1 - g, top - g + up), (u0 + g, top - g + up)],
                             -4.0, r.uniform(9.0, 14.0), bevel=4.5, tilt=0.06, until=row, plain=row == 0)
        k.sheet("Stone", [[fr.p(a, z, 2.0) for z in (base, PLINTH - 5)] for a in (-half, 0, half)], fr.n, tones=0.35, shade=0.6)
    (fx, hx), (fy, hy) = (faces[0][0], faces[0][1]), (faces[1][0], faces[1][1])
    for sx in (-1, 1):
        for sy in (-1, 1):
            for row, (z0, z1) in enumerate(((base, 20), (20, 57))):
                size = (50 + 10 * (row == 0), 46 + 10 * (row == 1), z1 - z0 - 1.5)
                at = (sx * (hx + 14.5 - size[0] / 2), sy * (hy + 14.5 - size[1] / 2), (z0 + z1) / 2)
                k.box("Stone", at, size, bevel=5.0, jitter=1.6, skip="z" if row == 0 else "", wear=0.8)


def plaster(k, fr, half, top, cols, rows, amount=1.6):
    """Paño de revoco con ondulación muy suave; `top(u)` da el remate."""
    phase = k.rng.uniform(0, 6.28, 4)
    if k.lod:
        cols, rows = (max(2, cols // 3), 2) if k.lod == 1 else (2, 1)
        cols += cols % 2
    us = np.linspace(-half, half, cols + 1)
    grid, shade = [], []
    for u in us:
        z1 = top(u)
        zs = np.linspace(PLINTH - 14, z1, rows + 1)
        edge = 0.0 if abs(abs(u) - half) < 1 else 1.0
        grid.append([fr.p(u, z, edge * amount * (math.sin(u / 61 + phase[0]) + math.sin(z / 47 + phase[1] + u / 130)) * 0.5) for z in zs])
        shade.append([1.0 - 0.10 * float(smooth(95, 45, z)) for z in zs])
    k.sheet("Plaster", grid, fr.n, tones=0.5, shade=shade)


def flower_box(k, fr, u, v, w):
    """Jardinera colgada bajo la ventana: cajón de tablas, dos escuadras, hojas y flores."""
    k.box("WoodDark", fr.p(u, v, 19), (w, 20, 17), axes=(fr.u, fr.n, fr.v), bevel=1.8, jitter=0.8, skip="y")
    for s in (-1, 1):
        k.beam("WoodDark", [fr.p(u + s * w * 0.32, v - 24, 1), fr.p(u + s * w * 0.32, v - 5, 22)], fr.n, 6, 4, back=3, segs=1,
               closed=True, until=0)
    r = np.random.RandomState(k.rng.randint(1 << 30))
    count = 24
    blooms = [(r.uniform(-0.45, 0.45), r.uniform(-7, 8), r.uniform(7, 22), r.uniform(5.2, 7.6), r.rand()) for _ in range(11)]
    if k.lod < 2:
        k.seed()
        # Mata: un lomo opaco con hojas grandes por encima, algunas colgando por delante.
        for i in range(count if k.lod == 0 else 11):
            a = -0.5 + (i + 0.5) / (count if k.lod == 0 else 11)
            out = r.uniform(-0.5, 1.0)
            along = unit(fr.v * r.uniform(0.15, 1.0) + fr.n * out + fr.u * r.uniform(-0.8, 0.8))
            base = fr.p(u + a * w * 0.92, v + 6.5, 19 + out * 4)
            k.leaf(base, along, fr.n * 0.6 + fr.v * 0.8, r.uniform(15, 23) * (1.0 if k.lod == 0 else 1.5),
                   r.uniform(9, 12) * (1.0 if k.lod == 0 else 1.7),
                   r.rand(), wind=(0.0, 0.15), shade=0.92, droop=0.45)
    k.cobble("Leaves", fr.p(u, v + 8, 19), (w * 0.94, 19, 15), axes=(fr.u, fr.n, fr.v), bump=0.35, tone=0.3, shade=0.8, wear=0.0, rings=5,
             arc=5)
    if k.lod < 2:
        k.seed()
        for i, (a, out, up, size, tone) in enumerate(blooms if k.lod == 0 else blooms[::2]):
            face = unit(fr.n * 0.9 + fr.v * 0.55 + fr.u * a * 0.8)
            k.bloom(fr.p(u + a * w * 0.95, v + up * 0.85 + 2, 21 + out + 6), face, size * (1.0 if k.lod == 0 else 1.5),
                    petals=5 if k.lod == 0 else 3,
                    tone=0.75 * tone, wind=0.12, spin=tone * 6, core=k.lod == 0)


def window(k, fr, u, v, w, h, shutters=True, flowers=True, sill=True, bars=(1, 1), small=False):
    """Ventana encendida: cristal con ranura Glow, marco, parteluz, alféizar, contraventanas y jardinera."""
    k.seed()
    k.put("Glow", [fr.p(u - w / 2 - 2, v - 2, 4), fr.p(u + w / 2 + 2, v - 2, 4), fr.p(u + w / 2 + 2, v + h + 2, 4),
                   fr.p(u - w / 2 - 2, v + h + 2, 4)],
          [fr.n] * 4, [(0, 0), (w / 100, 0), (w / 100, h / 100), (0, h / 100)], [(0, 1, 2), (0, 2, 3)], 0.5, 0.0, 1.0)
    t = 7.0 if small else 10.0
    d = 10.0 if small else 14.0
    for s in (-1, 1):
        k.beam("WoodDark", [fr.p(u + s * (w / 2 + t / 2), v - 3, 0), fr.p(u + s * (w / 2 + t / 2), v + h + 3, 0)], fr.n, t, d, back=2,
               segs=1)
    k.beam("WoodDark", [fr.p(u - w / 2 - t - 6, v + h + t / 2, 0), fr.p(u + w / 2 + t + 6, v + h + t / 2, 0)], fr.n, t + 3, d + 3, back=2,
           bow=fr.v * 3.0, segs=3)
    for i in range(bars[0]):                                   # uno, en el centro; dos, a los tercios
        x = u + w * ((i + 1) / (bars[0] + 1) - 0.5)
        k.beam("WoodDark", [fr.p(x, v, 3), fr.p(x, v + h, 3)], fr.n, 6, 6, segs=1, until=1)
    if bars[1]:
        k.beam("WoodDark", [fr.p(u - w / 2, v + h * 0.56, 3), fr.p(u + w / 2, v + h * 0.56, 3)], fr.n, 6, 5, segs=1, until=1)
    if sill:
        k.box("WoodDark", fr.p(u, v - 5, 9), (w + 2 * t + 10, 22, 8), axes=(fr.u, fr.n, fr.v), bevel=2, jitter=0.8, skip="y")
    if shutters:
        for s in (-1, 1):
            hinge = fr.turned(u + s * (w / 2 + t + 1), v - 2, 8.0, 0.20 * s)
            sw = w / 2 + 2
            for i in range(3):
                k.box("Wood", hinge.p(s * (i + 0.5) * sw / 3, h / 2 + 2, 2), (sw / 3 - 0.6, h + 5, 4.5), axes=(hinge.u, hinge.v, hinge.n),
                      bevel=1.6,
                      jitter=0.8, skip="z", until=0)
            k.box("Wood", hinge.p(s * sw / 2, h / 2 + 2, 2), (sw, h + 5, 4.5), axes=(hinge.u, hinge.v, hinge.n), until=2 if k.lod else -1)
            for q in (0.17, 0.80):
                k.box("WoodDark", hinge.p(s * sw * 0.48, h * q + 2, 5.5), (sw * 0.94, 9, 4), axes=(hinge.u, hinge.v, hinge.n), bevel=1.4,
                      jitter=0.5, skip="z", until=1)
    if flowers:
        flower_box(k, fr, u, v - 21, w + 14)


def door(k, fr, u):
    """Puerta de tablones con herrajes forjados, dintel curvo, ventanillo encendido y umbral de piedra."""
    w, h = 102.0, 204.0
    r = np.random.RandomState(k.rng.randint(1 << 30))
    for i in range(5):
        a = u - w / 2 + (i + 0.5) * w / 5
        k.box("Wood", fr.p(a, h / 2 + 5, r.uniform(1.0, 2.6)), (w / 5 - 0.8, h, 7), axes=(fr.u, fr.v, fr.n), bevel=2.0, jitter=0.4,
              skip="zyY", until=1)
    k.box("Wood", fr.p(u, h / 2 + 5, 1.8), (w, h, 7), axes=(fr.u, fr.v, fr.n), until=2 if k.lod == 2 else -1)
    for s in (-1, 1):
        k.beam("WoodDark", [fr.p(u + s * (w / 2 + 11), 2, 0), fr.p(u + s * (w / 2 + 11), h + 12, 0)], fr.n, 24, 17, back=3, bevel=3.0)
    k.beam("WoodDark", [fr.p(u - w / 2 - 36, h + 13, 0), fr.p(u + w / 2 + 36, h + 13, 0)], fr.n, 27, 21, back=3, bevel=3.4,
           bow=fr.v * 7.0, segs=5)
    for q in (0.17, 0.56):                                     # bisagras largas con punta
        z = 5 + h * q
        k.box("WoodDark", fr.p(u - w * 0.10, z, 6.6), (w * 0.72, 7.5, 3.4), axes=(fr.u, fr.v, fr.n), bevel=1.2, jitter=0.3, skip="z",
              until=1, tone=0.02, shade=0.8)
        k.box("WoodDark", fr.p(u + w * 0.28, z, 6.7), (11, 11, 3.4), axes=(unit(fr.u + fr.v), unit(fr.v - fr.u), fr.n), bevel=1.2,
              skip="z", until=0, tone=0.02, shade=0.8)
    ring = [fr.p(u + w * 0.34 + math.sin(a) * 6.5, 101 + math.cos(a) * 6.5, 9.0) for a in np.linspace(0, 2 * math.pi, 11)[:-1]]
    k.tube("WoodDark", ring, 1.5, sides=5, ring=True, until=0, tone=0.02, shade=0.8)
    k.box("WoodDark", fr.p(u + w * 0.34, 108, 7), (8, 8, 5), axes=(fr.u, fr.v, fr.n), bevel=1.6, skip="z", until=0, tone=0.02, shade=0.8)
    diamond = Frame(fr.p(u, 160, 0), fr.u, fr.v)
    k.seed(1)
    if k.lod < 2:
        k.put("Glow", [diamond.p(-13, -13, 6.8), diamond.p(13, -13, 6.8), diamond.p(13, 13, 6.8), diamond.p(-13, 13, 6.8)], [fr.n] * 4,
              [(0, 0), (0.26, 0), (0.26, 0.26), (0, 0.26)], [(0, 1, 2), (0, 2, 3)], 0.5, 0.0, 1.0)
    for a, b, c, d in ((-16, 0, 6, 38), (16, 0, 6, 38), (0, -16, 38, 6), (0, 16, 38, 6)):
        k.box("WoodDark", diamond.p(a, b, 6.8), (c, d, 7), axes=(fr.u, fr.v, fr.n), bevel=1.4, skip="z", until=0)
    k.box("Stone", fr.p(u - 2, -1, 20), (142, 52, 21), axes=(fr.u, fr.n, fr.v), bevel=5.0, jitter=2.0, skip="zy", wear=1.0)


def timbers(k, faces, roof, door_u):
    """Entramado: esquinas, durmientes, carreras, pies derechos y tornapuntas curvas."""
    (front, hx), (right, hy) = faces[0], faces[1]
    for sx in (-1, 1):
        for sy in (-1, 1):
            k.box("WoodDark", (sx * (hx - 7), sy * (hy - 7), (PLINTH + WALL + 18) / 2), (30, 30, WALL + 18 - PLINTH), bevel=3.5,
                  jitter=1.2, skip="zZ")
    for f, (fr, half) in enumerate(faces):
        gable = f % 2 == 1
        k.beam("WoodDark", [fr.p(-half + 6, WALL - 6, 0), fr.p(half - 6, WALL - 6, 0)], fr.n, 24, 10 if not gable else 13, back=3,
               bevel=3, segs=4, jitter=1.1)
        spans = [(-half + 6, half - 6)]
        if f == 0:
            spans = [(-half + 6, door_u - 74), (door_u + 74, half - 6)]
        for a, b in spans:
            k.beam("WoodDark", [fr.p(a, PLINTH + 7, 0), fr.p(b, PLINTH + 7, 0)], fr.n, 17, 9, back=3, bevel=2.6, segs=2, until=1)
        if f == 0:
            for s in (-1, 1):                                  # tornapuntas entre la esquina y la carrera
                k.beam("WoodDark", [fr.p(s * (half - 14), 172, 0), fr.p(s * (half - 62), WALL - 14, 0)], fr.n, 16, 8, back=3,
                       bow=(fr.v - fr.u * s) * 5, segs=4)
        elif gable:
            for s in (-1, 1):
                k.beam("WoodDark", [fr.p(s * half * 0.36, PLINTH + 10, 0), fr.p(s * half * 0.36, WALL - 14, 0)], fr.n, 19, 8, back=3)
                k.beam("WoodDark", [fr.p(s * (half - 14), PLINTH + 14, 0), fr.p(s * (half * 0.36 + 12), WALL - 18, 0)], fr.n, 17, 7,
                       back=3,
                       bow=(fr.v + fr.u * s) * 13, segs=5)
            mid = WALL + 0.52 * (roof.top - WALL)
            reach = roof.run * (1 - (mid - WALL + 32) / (roof.top - WALL + 40)) * 0.80
            k.beam("WoodDark", [fr.p(-reach, mid + 8, 0), fr.p(reach, mid + 8, 0)], fr.n, 18, 10, back=3, segs=2)
            k.beam("WoodDark", [fr.p(0, mid + 12, 0), fr.p(0, roof.top - 40, 0)], fr.n, 18, 8, back=3)
            for s in (-1, 1):
                k.beam("WoodDark", [fr.p(s * half * 0.62, WALL + 4, 0), fr.p(s * 58, mid + 2, 0)], fr.n, 16, 7, back=3,
                       bow=(fr.v + fr.u * s) * 9, segs=4)
        else:
            for a in (-0.42, 0.0, 0.42):
                k.beam("WoodDark", [fr.p(a * half * 1.05, PLINTH + 10, 0), fr.p(a * half * 1.05, WALL - 14, 0)], fr.n, 20, 8, back=3)
            for s in (-1, 1):
                k.beam("WoodDark", [fr.p(s * (half - 16), PLINTH + 14, 0), fr.p(s * (half * 0.44 + 14), WALL - 18, 0)], fr.n, 17, 7,
                       back=3,
                       bow=(fr.v + fr.u * s) * 14, segs=5)


def tiles(k, roof, hole):
    """Hiladas de tejas con relieve; `hole(x, dist, side)` quita las que taparía la buhardilla."""
    rows = int(round(roof.length / roof.row))
    step = roof.length / rows
    lean = roof.tile
    for side in (-1, 1):
        r = np.random.RandomState(k.rng.randint(1 << 30))
        for row in range(rows - 1, -1, -1):
            cuts = [-roof.hx - 4 + r.uniform(-2, 3)]
            first = 0.55 if row % 2 else 1.0
            while roof.hx + 4 - cuts[-1] > lean * 1.35:
                cuts.append(cuts[-1] + lean * r.uniform(0.92, 1.10) * first)
                first = 1.0
            cuts.append(roof.hx + 4 + r.uniform(-3, 2))
            for x0, x1 in zip(cuts, cuts[1:]):
                seed, tone = r.randint(1 << 30), r.rand()
                k.rng.seed(seed)
                x, top = (x0 + x1) / 2, row * step - 9.0
                if hole(x, top + step, side):
                    continue
                p, down, _n, along = roof.at(x, max(top, 2.0), side, 1.0)
                low, _d, _n2, _a = roof.at(x, top + step * 1.24, side, 7.0)
                k.tile(p, along, low - p, x1 - x0 - 1.0, float(np.linalg.norm(low - p)),
                       tone=0.15 + 0.7 * tone if r.rand() < 0.86 else round(tone),
                       lift=(0.0, 0.0))
        if k.lod == 2:                                         # lejos: cinco faldones escalonados por agua
            xs, bands = np.linspace(-roof.hx - 2, roof.hx + 2, 5), 5
            for i in range(bands):
                a, b = i * roof.length / bands, (i + 1) * roof.length / bands + 7
                k.sheet("Roof", [[roof.at(x, a, side, 2.0)[0], roof.at(x, b, side, 8.0)[0]] for x in xs], (0, side * 0.7, 0.7),
                        tones=0.35 + 0.1 * (i % 4))
                n = roof.at(0, b, side)[1]
                k.sheet("Roof", [[roof.at(x, b, side, 8.0)[0], roof.at(x, b, side, 1.0)[0]] for x in xs], n, tones=0.35, shade=0.8)


def ridge_caps(k, line, radius, length):
    """Tejas de cumbrera a lo largo de una línea, solapadas."""
    line = np.array(line, float)
    dist = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))])
    count = max(1, int(round(dist[-1] / length)))
    at = lambda s: np.array([np.interp(s, dist, line[:, i]) for i in range(3)])
    if k.lod:
        n = min(6, count) if k.lod == 1 else 2
        pts = [at(s) for s in np.linspace(0, dist[-1], n + 1)]
        side = unit(np.cross(pts[1] - pts[0], Z))
        k.sheet("Roof", [[p + side * radius * 1.1 - Z * radius, p + Z * radius * 0.2, p - side * radius * 1.1 - Z * radius] for p in pts],
                Z, tones=0.4)
        return
    for i in range(count):
        r = k.seed(0)
        a, b = at(dist[-1] * i / count - 3), at(dist[-1] * (i + 1) / count + 3)
        e = unit(b - a)
        side = unit(np.cross(e, Z))
        up = np.cross(side, e)
        tone, turn = r.rand(), r.normal() * 0.03
        side = unit(side + e * turn)
        r0, r1 = radius * r.uniform(0.94, 1.0), radius * r.uniform(1.06, 1.14)
        shape = ((-1.05, -1.02), (-0.62, -0.22), (-0.24, 0.12), (0.24, 0.12), (0.62, -0.22), (1.05, -1.02))   # a caballo de la arista
        arc = range(len(shape))
        ray = [side * x + up * y for x, y in shape]
        face = [unit(side * x * 0.9 + up * (1.0 - 0.35 * abs(x))) for x, _y in shape]
        rows = [(a, r0, 0.0), (b - e * 2.5, r1, 0.0), (b, r1 - 0.8, 0.9)]
        co = [p + q * rad for p, rad, _w in rows for q in ray]
        n = len(arc)
        uv = [(np.dot(p, e) / 100, j * radius / 200) for p, _r, _w in rows for j in range(n)]
        faces = [f for u in range(2) for j in range(n - 1) for f in ((u * n + j, u * n + j + 1, (u + 1) * n + j + 1),
                                                                     (u * n + j, (u + 1) * n + j + 1, (u + 1) * n + j))]
        k.put("Roof", co, face * 3, uv, faces, tone, [w for _p, _r, w in rows for _ in arc], 1.0)
        rim = [b + q * (r1 - 0.8) for q in ray] + [b + q * (r1 - 0.8) - up * 6.0 for q in ray]
        k.put("Roof", rim, [e + q * 0.3 for q in ray] * 2, [(j * radius / 200, 0.06 * (m // n)) for m,
                                                            j in enumerate(list(range(n)) * 2)],
              [f for j in range(n - 1) for f in ((j, j + 1, n + j + 1), (j, n + j + 1, n + j))], tone, [0.7] * n + [0.0] * n,
              [0.95] * n + [0.6] * n)


def roofing(k, roof, dormer):
    """Tablero, canecillos, tapajuntas de los hastiales, tejas y cumbrera."""
    xs = np.linspace(-roof.hx, roof.hx, {0: 9, 1: 5, 2: 3}[k.lod])
    ds = np.linspace(0, roof.length, {0: 5, 1: 4, 2: 3}[k.lod])
    for side in (-1, 1):
        if k.lod < 2:
            k.sheet("Roof", [[roof.at(x, d, side, 0.0)[0] for d in ds] for x in xs], (0, side * 0.7, 0.7), tones=0.3, shade=0.6)
        k.sheet("WoodDark", [[roof.at(x, d, side, -9.0)[0] for d in ds] for x in xs], (0, -side * 0.7, -0.7), tones=0.55, shade=0.85)
        k.beam("WoodDark", [roof.at(x, roof.length - 3, side, -5.0)[0] for x in np.linspace(-roof.hx + 1, roof.hx - 1, 7)],
               (0, side, -0.2), 11, 3, back=3,
               closed=True, until=1)
        count = 9
        for i in range(count):
            x = -roof.hx + 46 + (2 * roof.hx - 92) * i / (count - 1)
            a, b = roof.at(x, roof.length - 96, side, -15)[0], roof.at(x, roof.length - 9, side, -14)[0]
            k.beam("WoodDark", [a, b], (0, side * 0.7, -0.7), 13, 8, back=8, closed=True, segs=1, until=1 if i % 2 == 0 else 0, bevel=2.6)
    for sx in (-1, 1):
        for side in (-1, 1):
            path = [roof.at(sx * (roof.hx - 2), d, side, -4.0)[0] for d in np.linspace(2, roof.length + 6, 6)]
            k.beam("WoodDark", path, (sx, 0, 0), 24, 5, back=4, closed=True, bevel=2.6, jitter=0.5)
        # Remate de los hastiales: poste corto con cabeza redonda.
        x = sx * (roof.hx - 1)
        k.lathe("WoodDark", [(6.5, -44), (5.5, -30), (5.5, 16), (9.5, 22), (9.5, 30), (0, 37)], 7, (x + sx * 3, 0, roof.ridge(x) + 8),
                until=1)
    hole = (lambda x, d, side: False) if dormer is None else dormer.covers
    tiles(k, roof, hole)
    ridge_caps(k, [(x, 0, roof.ridge(x) + 6.0) for x in np.linspace(-roof.hx - 3, roof.hx + 3, 15)], 19.0, 46.0)


class Dormer:
    """Buhardilla con ventana encendida y tejadillo a dos aguas propio, sobre el faldón delantero.

    `half` = media anchura; `at` = dónde está su cara (fracción del faldón); `wall` y `rise` = alto de su pared y de su hastial.
    """

    def __init__(self, roof, x, half=56.0, at=0.66, wall=84.0, rise=66.0, light=(50, 56, 14)):
        self.roof, self.x, self.light = roof, x, light
        self.half, self.face = half, -at * roof.run
        self.base = roof.z(x, at) - 10
        self.eave = self.base + wall
        self.top = self.eave + rise
        self.drop = rise + 12.0
        q = np.linspace(0, 1, 200)
        z = np.array([roof.z(x, v) for v in q])
        self.meet = lambda h: -roof.run * float(q[np.argmin(np.abs(z - h))])    # dónde corta el faldón a la altura h
        self.back = self.meet(self.top) + 12

    def covers(self, x, d, side):
        if side > 0:
            return False
        y = self.roof.at(x, d, side)[0][1]
        return abs(x - self.x) < self.half - 4 and self.face + 12 < y < self.back - 60

    def build(self, k):
        fr = Frame((self.x, self.face, 0), X, Z)
        h, roof = self.half, self.roof
        pent = [(-h, self.base - 16), (h, self.base - 16), (h, self.eave), (0, self.top - 8), (-h, self.eave)]
        k.seed()
        k.put("Plaster", [fr.p(a, b, 0) for a, b in pent], [fr.n] * 5, [(a / 100, b / 100) for a, b in pent],
              [(0, 1, 2), (0, 2, 4), (2, 3, 4)], 0.5)
        for s in (-1, 1):
            cheek = [(self.face, self.base - 16), (self.face, self.eave + 2), (self.back - 40, self.eave + 2)]
            k.seed()
            k.put("Plaster", [(self.x + s * h, y, z) for y, z in cheek], [X * s] * 3, [(y / 100, z / 100) for y, z in cheek], [(0, 1, 2)],
                  0.5)
            k.beam("WoodDark", [fr.p(s * (h - 5), self.base - 12, 0), fr.p(s * (h - 5), self.eave + 3, 0)], fr.n, 15, 8, back=9,
                   closed=True)
        k.beam("WoodDark", [fr.p(-h, self.eave + 2, 0), fr.p(h, self.eave + 2, 0)], fr.n, 12, 8, back=3, segs=1)
        w, high, up = self.light
        window(k, fr, 0, self.base + up, w, high, shutters=False, flowers=False, small=True)
        run, front = h + 20, self.face - 24
        length = math.hypot(run, self.drop)
        for s in (-1, 1):
            down = unit(np.array([s * run, 0, -self.drop]))
            n = np.array([s * self.drop, 0, run]) / length
            top = np.array([self.x, 0, self.top + 6])
            pt = lambda d, y, off=0.0: top + down * d + Y * y + n * off
            back = lambda d: self.meet(self.top + 6 - self.drop * d / length) + 16
            k.sheet("Roof", [[pt(0, y0), pt(length, y1)] for y0, y1 in ((front + 2, front + 2), (back(0), back(length)))], n, tones=0.3,
                    shade=0.6 if k.lod < 2 else 1.0)
            k.sheet("WoodDark", [[pt(0, front + 2, -6), pt(length, front + 2, -6)], [pt(0, back(0), -6), pt(length, back(length), -6)]],
                    -n, tones=0.5)
            k.beam("WoodDark", [pt(1, front, -2), pt(length + 4, front, -2)], (0, -1, 0), 14, 4, back=4, closed=True, segs=2)
            rows = max(3, int(round(length / 40.0)))
            step = length / rows
            for row in range(rows - 1, -1, -1):
                r = np.random.RandomState(k.rng.randint(1 << 30))
                first = np.arange(front - 3 + (17 if row % 2 else 32), back(row * step) + 10, 32)
                cuts = [front - 3] + list(first + r.uniform(-2, 2, len(first)))
                for y0, y1 in zip(cuts, cuts[1:]):
                    p = pt(max(row * step - 7, 1), (y0 + y1) / 2, 2.0)
                    low = pt((row + 1) * step + 4, (y0 + y1) / 2, 7.5)
                    k.tile(p, Y, low - p, y1 - y0 - 1.0, float(np.linalg.norm(low - p)), lift=(0.0, 0.0))
        ridge_caps(k, [(self.x, self.back + 20, self.top + 10), (self.x, front - 4, self.top + 12)], 15.0, 40.0)


def chimney(k, roof, x, y):
    """Chimenea de sillarejo con remate de losa y dos caños de barro."""
    z0, z1 = roof.z(x, min(1.0, (abs(y) + 40) / roof.run)) - 25, roof.ridge(x) + 78
    rows = max(3, int(round((z1 - z0) / 33)))
    h = (z1 - z0) / rows
    for i in range(rows):
        grow = 5.0 if i == rows - 1 else 0.0
        z = z0 + (i + 0.5) * h
        wide = 0.56 if i % 2 else 0.44
        sx, sy = 78 + grow * 2, 66 + grow * 2
        k.box("Stone", (x - sx / 2 + sx * wide / 2, y, z), (sx * wide - 1.6, sy, h - 1.2), bevel=4.5, jitter=2.0,
              skip="z" if i == 0 else "", wear=0.8, until=1)
        k.box("Stone", (x + sx / 2 - sx * (1 - wide) / 2, y, z), (sx * (1 - wide) - 1.6, sy, h - 1.2), bevel=4.5, jitter=2.0,
              skip="z" if i == 0 else "", wear=0.8, until=1)
    k.box("Stone", (x, y, (z0 + z1) / 2), (66, 54, z1 - z0 - 2) if k.lod == 0 else (78, 66, z1 - z0 - 2), until=2 if k.lod != 1 else -1,
          tone=0.3, shade=0.6 if k.lod == 0 else 1.0, bevel=0, skip="zZ")
    k.box("Stone", (x, y, z1 + 5), (102, 90, 13), bevel=4.5, jitter=1.6)
    for s in (-1, 1):
        k.lathe("Roof", [(12, 0), (11, 20), (14.5, 22), (14.5, 28), (9.5, 28), (8.5, 14)], 9, (x + s * 21, y + s * 3, z1 + 10),
                wear=(0, 0, 0.8, 0.8, 0.3, 0), until=0)


def house(width=800.0, depth=600.0, variant=0, seed=4511, lod=0):
    """Casa completa. Para otra casa basta con cambiar medidas (el lado largo es X), variante y semilla."""
    v = VARIANTS[variant % len(VARIANTS)]
    k = Kit(seed, lod)
    hx, hy = width / 2 - INSET, depth / 2 - INSET
    faces = [(Frame((0, -hy, 0), X, Z), hx), (Frame((hx, 0, 0), Y, Z), hy), (Frame((0, hy, 0), -X, Z), hx),
             (Frame((-hx, 0, 0), -Y, Z), hy)]
    roof = Roof(width, depth)
    door_u = v["door"] * width
    wins = [((-hx + door_u - 62) / 2 - 2, 92), ((hx + door_u + 62) / 2 + 2, 92)]
    k.rng.seed(seed + 1)
    plinth(k, faces, door_u)
    plaster(k, *faces[0], lambda u: roof.under(u, hy) - 5, 14, 4)
    plaster(k, *faces[2], lambda u: roof.under(-u, hy) - 5, 10, 3)
    for f, sx in ((1, 1), (3, -1)):
        plaster(k, *faces[f], lambda u: roof.under(sx * hx, u), 12, 6)
    k.rng.seed(seed + 2)
    timbers(k, faces, roof, door_u)
    door(k, faces[0][0], door_u)
    for i, (u, w) in enumerate(wins):
        k.rng.seed(seed + 10 + i)
        window(k, faces[0][0], u, 118, w, 92)
    for f, sx in ((1, 1), (3, -1)):
        if sx in v["attic"]:
            window(k, faces[f][0], 0, WALL + 34, 58, 66, shutters=False, flowers=False, small=True)
        else:
            k.beam("WoodDark", [faces[f][0].p(0, WALL, 0), faces[f][0].p(0, WALL + 0.52 * (roof.top - WALL), 0)], faces[f][0].n, 19, 8,
                   back=3)
    window(k, faces[2][0], 0.21 * width, 124, 74, 76, flowers=False, shutters=False)
    dormer = None if v["dormer"] is None else Dormer(roof, v["dormer"] * width)
    k.rng.seed(seed + 3)
    roofing(k, roof, dormer)
    k.rng.seed(seed + 4)
    if dormer:
        dormer.build(k)
    k.rng.seed(seed + 5)
    chimney(k, roof, v["chimney"][0] * width, v["chimney"][1] * depth)
    k.warp(2.2)
    k.co = [p * (-1.0, -1.0, 1.0) for p in k.co]
    k.no = [n * (-1.0, -1.0, 1.0) for n in k.no]
    k.bake(reach=85.0)
    return k
