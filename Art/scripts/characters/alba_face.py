"""Cara de Alba: atlas de expresiones pintado por capas (ojos grandes de iris carmesí a magenta, párpado doble, cejas finas,
rubor con trama, labio brillante) y las medidas de los rasgos sobre la cabeza.

Mismo contrato que `lib/facepaint.py`: cuatro celdas en horizontal (neutra, ojos cerrados, esfuerzo, neutra), RGB =
color del rasgo y A = cobertura. Las formas del ojo se dan en unidades propias desde el centro del iris (u hacia fuera,
v hacia arriba; el ojo mide unas 82 de ancho) y `UNIT` las pasa a metros. `alba_head.py` usa las mismas curvas para abrir
el párpado, hundir el globo y levantar las pestañas.
"""

import numpy as np

import facepaint as fp
import paint as pt
from paint import bezier, brush, mix, needle, rgb, spindle, spline

CELL = 1024
SUPER = 2
# Zona de la cabeza que cubre la celda (metros, vista de frente): toda la cara, de sien a sien.
FACE_X = (-0.0905, 0.0905)
FACE_Z = (1.4300, 1.6110)

UNIT = 0.00060
EYE_X, EYE_Z = 0.0469, 1.5243     # centro del iris
NOSE_Z, MOUTH_Z, BROW_Z = 1.5010, 1.4706, 1.5735

# Contorno del ojo abierto: párpado de arriba (de dentro afuera) y de abajo (de fuera adentro).
LID_TOP = [(-38, -4), (-37, 2), (-34, 7.6), (-29, 11.8), (-21.5, 14.9), (-12.5, 16.6), (-2.5, 16.9), (8, 15.6), (18, 12.7), (26.5, 8.8), (34, 3.8), (40, -1.4), (44.4, -6.4)]
LID_LOW = [(44.4, -6.4), (41, -12.2), (35.3, -18.2), (28.5, -23), (20.5, -26.5), (11, -28.3), (0, -28.7), (-11, -27.5), (-20.5, -25), (-28, -21), (-33.5, -15.6), (-37, -9.8), (-38, -4)]
EFFORT_TOP = [(-38, -4), (-36.6, 0.5), (-33, 4.4), (-27, 7.6), (-19, 10), (-9, 11.4), (2, 11.8), (12, 11.1), (21, 9.2), (29, 6.2), (35.6, 2.2), (40.6, -2), (44.4, -6.4)]
EFFORT_LOW = [(44.4, -6.4), (40, -11.6), (33.5, -16.2), (26, -19.8), (17, -22.3), (7, -23.4), (-4, -23.2), (-14, -21.9), (-23, -19.2), (-30, -15.2), (-35, -10), (-38, -4)]
IRIS_C, IRIS_R = (0.0, 0.0), 31.2
# Franja de la pestaña de arriba: borde libre (el del párpado) y borde de arriba, punto a punto de dentro afuera.
LASH_LOW = [(-40.4, -6.4), (-37.7, 0.6), (-33.2, 8), (-26.6, 12.5), (-18.3, 15.2), (-8.7, 16.5), (2.5, 16.1), (12.8, 14), (22.2, 10.5), (30.6, 5.8), (38.2, 0), (45, -6.9), (51, -11)]
LASH_TOP = [(-42.6, 1.4), (-40, 12), (-34.6, 20.6), (-27.4, 25.8), (-18.7, 28.8), (-8.5, 30.2), (3.1, 30), (14, 27.4), (24.9, 22.8), (34.4, 17), (43.1, 9.8), (49.6, 1.6), (53.6, -8.6)]
# Pelos del borde libre: (u, largo en metros, inclinación hacia fuera).
LASH_EDGE = [(-30, 0.0024, -0.45), (-21, 0.0028, -0.30), (-11, 0.0030, -0.15), (-1, 0.0032, 0.0), (8, 0.0034, 0.18), (16, 0.0037, 0.36), (24, 0.0041, 0.55), (31, 0.0044, 0.78), (37, 0.0047, 1.0)]
# Mechones de los extremos: tres puntos (u, v, cuánto se separa de la piel), semigrosor y si se ven también con el ojo cerrado.
LASH_TUFTS = [
    (((-33, 13, 0.9), (-43, 11, 2.2), (-51.5, 4.5, 4.0)), 1.9, False), (((-35, 7, 0.9), (-44, 3, 2.2), (-51, -6.5, 3.8)), 2.1, False), (((-36, 1, 0.8), (-42, -4, 1.9), (-46.5, -13, 3.0)), 1.8, False),
    (((38, 9, 2.6), (48, 5, 4.6), (55.5, -3, 5.6)), 2.2, False), (((42, 2, 2.4), (49.5, -3.5, 4.2), (54, -12, 5.0)), 2.1, True), (((32, 16, 2.4), (44, 13.5, 4.4), (53.5, 7.0, 5.8)), 1.7, False),
    (((44, -4, 1.8), (48, -10, 3.2), (50, -18.5, 4.0)), 1.5, True)]
EAR_PATCH = ((0.0645, 0.0893), (1.4314, 1.4625))   # recorte de la oreja en la textura (x, z)
EAR_BOX = ((-1.12, 1.70), (-2.95, 3.00))            # lo que cubre, en centímetros del plano de la oreja
LASH_PATCH = ((0.0580, 0.0618), (1.4316, 1.4480))  # recorte de las pestañas sueltas


# Banda de arriba de la celda (la tapa siempre el pelo): ahí va pintada la piel del cuello y del escote.
NECK_ROWS = (1.5868, 1.6098)
NECK_Z = [(1.300, 0.00), (1.350, 0.27), (1.388, 0.50), (1.428, 0.74), (1.475, 1.00)]   # altura -> fracción
NECK_CUT = 1.388          # por debajo, escote (mitad izquierda de la banda); por encima, cuello (mitad derecha)
NECK_PAD = 0.07
FOREHEAD_Z = 1.5825


def use(**values):
    """Cambia las medidas de los rasgos (constantes de este archivo); devuelve las de antes."""
    before = {k: globals()[k] for k in values}
    globals().update(values)
    return before


# ---------------------------------------------------------------------------
# Curvas del ojo que comparten la pintura y la malla
# ---------------------------------------------------------------------------

def eye_to_tex(side, pts):
    """Unidades del ojo -> (x, z) de la textura, en metros. `side`: +1 su izquierda."""
    p = np.atleast_2d(np.asarray(pts, np.float64))
    return np.stack([side * (EYE_X + p[:, 0] * UNIT), EYE_Z + p[:, 1] * UNIT], axis=1)


def lid_loop(grow=0.0, n=4):
    """Contorno cerrado del párpado, desde el lagrimal por arriba; `grow` lo separa hacia fuera."""
    q = np.vstack([spline(LID_TOP, n)[:-1], spline(LID_LOW, n)[:-1]])
    if not grow:
        return q
    d = np.roll(q, -1, 0) - np.roll(q, 1, 0)
    nn = np.stack([-d[:, 1], d[:, 0]], axis=1)
    nn /= np.maximum(np.linalg.norm(nn, axis=1, keepdims=True), 1e-9)
    for _ in range(6):                                 # en los rabillos las normales se reparten: el contorno no se cruza
        nn = (nn * 2 + np.roll(nn, 1, 0) + np.roll(nn, -1, 0)) / 4
        nn /= np.linalg.norm(nn, axis=1, keepdims=True)
    if ((q - q.mean(0)) * nn).sum() < 0:
        nn = -nn
    return q + nn * grow


def lid_top_share(loop, n=4):
    """1 en el párpado de arriba, 0 en el de abajo, con paso suave en los rabillos."""
    k = (len(LID_TOP) - 1) * n
    t = np.zeros(len(loop))
    t[:k] = np.sin(np.pi * np.clip(np.arange(k) / k * 0.96 + 0.02, 0, 1)) ** 0.45
    return t


def lash_band(n=4):
    return spline(LASH_LOW, n), spline(LASH_TOP, n)


def lash_uv(side, t, fixed=False, cells=4):
    """UV de los mechones sueltos: t de la raíz (0) a la punta (1). Los `fixed` se ven en todas las celdas; los demás
    toman el color de la piel con el ojo cerrado, y ahí desaparecen."""
    (x0, x1), (z0, z1) = LASH_PATCH
    x, z = side * (x0 + (x1 - x0) * (0.25 if fixed else 0.75)), z0 + 0.0008 + (z1 - z0 - 0.0016) * min(max(t, 0.0), 1.0)
    return ((x - FACE_X[0]) / (FACE_X[1] - FACE_X[0]) / cells, (z - FACE_Z[0]) / (FACE_Z[1] - FACE_Z[0]))


def ear_spot(side, pts):
    """Plano de la oreja (cm) -> (x, z) de la textura."""
    (x0, x1), (z0, z1) = EAR_PATCH
    (u0, u1), (v0, v1) = EAR_BOX
    p = np.atleast_2d(np.asarray(pts, np.float64))
    return np.stack([side * (x0 + (x1 - x0) * (p[:, 0] - u0) / (u1 - u0)), z0 + (z1 - z0) * (p[:, 1] - v0) / (v1 - v0)], axis=1)


def ear_uv(side, u, v, cells=4):
    (u0, u1), (v0, v1) = EAR_BOX
    x, z = ear_spot(side, [(min(max(u, u0 + 0.04), u1 - 0.04), min(max(v, v0 + 0.04), v1 - 0.04))])[0]
    return ((x - FACE_X[0]) / (FACE_X[1] - FACE_X[0]) / cells, (z - FACE_Z[0]) / (FACE_Z[1] - FACE_Z[0]))


def neck_v(z):
    return float(np.interp(z, [q[0] for q in NECK_Z], [q[1] for q in NECK_Z]))


def _neck_spot(phi, v, part):
    """Ángulo (grados, simétrico) y fracción de altura -> punto de la celda en su mitad de la banda."""
    m = NECK_PAD
    a = m * 0.5 + np.abs(phi) / 180.0 * (1 - m)
    b = m + (np.asarray(v) - 0.5 * part) / 0.5 * (1 - 2 * m)
    x = FACE_X[0] + (FACE_X[1] - FACE_X[0]) * 0.5 * (part + a)
    return x, NECK_ROWS[0] + (NECK_ROWS[1] - NECK_ROWS[0]) * b


def neck_uv(phi, z, part, cells=4):
    """UV del cuello y el escote: `phi` en grados (0 delante); `part` 0 escote, 1 cuello."""
    x, zt = _neck_spot(phi, neck_v(z), part)
    return ((x - FACE_X[0]) / (FACE_X[1] - FACE_X[0]) / cells, (zt - FACE_Z[0]) / (FACE_Z[1] - FACE_Z[0]))


def neck_uv_at(phi, v, part, cells=4):
    """Como `neck_uv`, con la fracción de altura ya calculada (1 = borde de la mandíbula)."""
    x, zt = _neck_spot(phi, v, part)
    return ((x - FACE_X[0]) / (FACE_X[1] - FACE_X[0]) / cells, (zt - FACE_Z[0]) / (FACE_Z[1] - FACE_Z[0]))


class Face(pt.Canvas):
    """Lienzo de una celda, con atajos para las unidades del ojo."""

    def __init__(self, colors, size=CELL, ss=SUPER):
        super().__init__(size, size, FACE_X, FACE_Z, ss=ss)
        self.skin = rgb(colors[0])
        self.hair = rgb(colors[1])
        self.iris = rgb(colors[3])
        self.rng = np.random.default_rng(11)

    def at(self, side, pts, dy=0.0):
        """Unidades del ojo -> metros, en el ojo de ese lado (+1 = su izquierda)."""
        return eye_to_tex(side, np.atleast_2d(np.asarray(pts, np.float64)) + (0, dy))

    def seen(self, side, pts):
        """Unidades relativas al centro del iris SIN reflejar (los brillos vienen del mismo lado en los dos ojos)."""
        p = np.atleast_2d(np.asarray(pts, np.float64))
        return np.stack([side * EYE_X + p[:, 0] * UNIT, EYE_Z + p[:, 1] * UNIT], axis=1)

    def stroke(self, side, pts, width, color, opacity=1.0, clip=None, seen=False, n=8):
        """Trazo suave por unos puntos en unidades del ojo; `width(t)` en esas unidades."""
        line = spline(pts, n)
        f = self.seen if seen else self.at
        w = width if callable(width) else (lambda t, w=width: w)
        self.paint(self.shape(f(side, brush(line, w))), color, opacity, clip)


# ---------------------------------------------------------------------------
# Piel: rubor, volumen, nariz
# ---------------------------------------------------------------------------

def _skin(cv, facing):
    """Volumen suave donde la cara gira hacia el lado y hacia abajo, rubor bajo los ojos con trama fina y nariz.
    `facing`: (xs, zs, valores) de `alba_head.facing_table`."""
    coral, rose = rgb("#ff7f78"), rgb("#f96f8a")
    shade = mix(cv.skin, rgb("#c04f78"), 0.46)
    everywhere = cv.everywhere()
    x, z = cv.grid(everywhere)
    xs, zs, values = facing
    fx = np.clip(np.interp(np.abs(x[0]), xs, np.arange(len(xs))), 0, len(xs) - 1.001)
    fz = np.clip(np.interp(z[:, 0], zs, np.arange(len(zs))), 0, len(zs) - 1.001)
    j, i = fx.astype(int), fz.astype(int)
    tx, tz = (fx - j)[None, :], (fz - i)[:, None]
    row = lambda k: values[k][:, j] * (1 - tx) + values[k][:, j + 1] * tx
    f = pt.blur_array((row(i) * (1 - tz) + row(i + 1) * tz).astype(np.float32), 0.0016 * cv.kx)
    turn = pt.smooth(0.46, -0.06, f)
    cv.paint(pt.Patch(0, 0, turn.astype(np.float32)), shade, 0.50)
    cv.paint(pt.Patch(0, 0, (pt.smooth(0.40, 0.10, f) * pt.smooth(1.500, 1.470, z)).astype(np.float32)), coral, 0.10)
    for side in (1, -1):
        c = cv.at(side, [(6, -36)])[0]
        cv.paint(cv.glow(c[0], c[1], 0.0315, 0.0150, 0.10 * side, 1.45), rose, 0.46)
        c = cv.at(side, [(9, -33.5)])[0]
        cv.paint(cv.glow(c[0], c[1], 0.0230, 0.0090, 0.10 * side, 1.3), coral, 0.52)
        # Trama: rayitas inclinadas y paralelas que se apagan hacia los lados.
        for k in range(17):
            u = -20 + k * 3.1 + cv.rng.uniform(-0.5, 0.5)
            v = -38.5 - 3.4 * np.sin(np.pi * (k + 0.5) / 17) + 0.10 * (u - 6) + cv.rng.uniform(-0.8, 0.8)
            fade = np.sin(np.pi * (k + 0.8) / 17.6)
            ln = 3.6 + 2.8 * fade
            line = np.array([(-ln * 0.42, -ln * 0.62), (0.0, 0.0), (ln * 0.42, ln * 0.62)]) + (u, v)
            if side < 0:                           # misma inclinación en las dos mejillas
                line = np.stack([2 * u - line[:, 0], line[:, 1]], axis=1)
            cv.paint(cv.shape(cv.at(side, brush(spline(line, 4), spindle(0.40)))), rgb("#d23f5c"), 0.40 * fade)
    # Nariz: sombra corta a un lado y un brillo pequeño en la punta.
    cv.paint(cv.glow(0, NOSE_Z + 0.002, 0.0140, 0.0085, 0, 1.5), rose, 0.24)
    n = np.array([0.0, NOSE_Z])
    mark = spline(np.array([(-0.0016, 0.0034), (-0.0028, 0.0004), (-0.0030, -0.0016), (-0.0016, -0.0022), (-0.0009, -0.0004)]), 6, closed=True)
    cv.paint(cv.soft(cv.shape(n + mark), 0.00065), rgb("#d0607a"), 0.72)
    cv.paint(cv.shape(n + brush(spline(np.array([(-0.0024, 0.0008), (-0.0028, -0.0012), (-0.0018, -0.0021)]), 6), spindle(0.00022))), rgb("#a43a55"), 0.70)
    cv.paint(cv.soft(cv.ellipse(0.0008, NOSE_Z + 0.0014, 0.0007, 0.0012, 0.15), 0.0004), rgb("#fffaf4"), 0.85)


# ---------------------------------------------------------------------------
# Ojo abierto
# ---------------------------------------------------------------------------

def _iris_color(x_c, z_c):
    """Color base del iris por altura (de abajo a arriba) y oscurecido hacia el borde."""
    stops = [(-1.00, "#ffa6ec"), (-0.84, "#ff62d4"), (-0.68, "#ff30aa"), (-0.52, "#ff1770"), (-0.34, "#ff0a4c"), (-0.12, "#f2073e"), (0.04, "#d00532"),
             (0.17, "#a00425"), (0.30, "#6c031b"), (0.44, "#470314"), (0.60, "#2f030e"), (1.00, "#1f0209")]
    ts = [s[0] for s in stops]
    cols = np.stack([rgb(s[1]) for s in stops])

    def color(x, z):
        u, v = (x - x_c) / (IRIS_R * UNIT), (z - z_c) / (IRIS_R * UNIT)
        u, v = np.broadcast_arrays(u, v)
        # El degradado se comba: la luz se queda abajo, en forma de media luna.
        h = v + 0.15 * u * u
        base = np.stack([np.interp(h, ts, cols[:, k]) for k in range(3)], axis=-1)
        r = np.sqrt(u * u + v * v)
        ring = pt.smooth(0.80, 0.985, r) * pt.smooth(-0.96, -0.45, v)
        return mix(base, rgb("#2c030d"), (ring * 0.94)[..., None]).astype(np.float32)

    return color


def _open_eye(cv, side, top, low, soft_lid=1.0):
    top_l, low_l = spline(top, 10), spline(low, 10)
    ball = cv.soft(cv.shape(cv.at(side, np.vstack([top_l + (0, 1.5), low_l[1:-1]]))), 0.00016)
    clip = cv.full(ball)

    # Blanco del ojo, lavanda: violeta bajo el párpado, casi blanco abajo por dentro.
    stops = [(-31, "#efeaff"), (-20, "#d9d0f6"), (-8, "#c1b0e6"), (6, "#9b7fc6"), (20, "#5a3578")]
    ts, cs = [s[0] for s in stops], np.stack([rgb(s[1]) for s in stops])
    cv.paint(ball, lambda x, z: np.stack([np.interp(np.broadcast_to((z - EYE_Z) / UNIT, (z.shape[0], x.shape[1])), ts, cs[:, k]) for k in range(3)], -1))
    p = cv.at(side, [(-37, -8)])[0]
    cv.paint(cv.glow(p[0], p[1], 9 * UNIT, 17 * UNIT), rgb("#ffb9d2"), 0.55, clip)
    p = cv.at(side, [(42, -6)])[0]
    cv.paint(cv.glow(p[0], p[1], 13 * UNIT, 13 * UNIT), rgb("#8f5aa6"), 0.55, clip)

    # Iris.
    c = cv.at(side, [IRIS_C])[0]
    R = IRIS_R * UNIT
    disc = cv.soft(cv.ellipse(c[0], c[1], R, R, n=140), 0.00016)
    iris = cv.full(disc) * clip
    # Sombra del iris sobre el blanco, para que no quede recortado, y un filo rosa.
    cv.paint(cv.soft(cv.ellipse(c[0], c[1], R * 1.03, R * 1.03, n=90), 0.0010), rgb("#6a2a68"), 0.50, clip)
    cv.paint(cv.ellipse(c[0], c[1], R * 1.022, R * 1.022, n=140), rgb("#ef9cc6"), 0.70, clip)
    cv.paint(disc, _iris_color(c[0], c[1]), 1.0, clip)
    S = lambda u, v: cv.seen(side, [(u, v)])[0]
    # Fibras: rayos finos desde la pupila, claros abajo y oscuros arriba.
    for k in range(92):
        a = 2 * np.pi * (k + cv.rng.uniform(-0.45, 0.45)) / 92
        r0, r1 = cv.rng.uniform(0.26, 0.48), cv.rng.uniform(0.62, 0.94)
        w = cv.rng.uniform(0.22, 0.75)
        down = -np.sin(a)
        line = np.array([(np.cos(a) * r * IRIS_R, np.sin(a) * r * IRIS_R) for r in np.linspace(r0, r1, 5)])
        if down > -0.25:
            col, op = (rgb("#ff8fbe") if cv.rng.random() < 0.55 else rgb("#ffc4e2")), 0.04 + 0.07 * max(down, 0)
        else:
            col, op = rgb("#d81838"), 0.12
        cv.paint(cv.shape(cv.seen(side, brush(line, spindle(w)))), col, op, iris)
    # Dos llamas oscuras a los lados: dan profundidad al rojo.
    for pts in ([(-24, 6), (-17, 1), (-14, -8), (-15, -15)], [(24, 5), (19, 0), (17.5, -8), (19, -14)]):
        cv.paint(cv.soft(cv.shape(cv.seen(side, brush(spline(pts, 8), lambda t: 3.4 * (1 - t) ** 0.9 + 0.2))), 0.0009), rgb("#8c0524"), 0.55, iris)
    # Luz de abajo: dos gajos rosa y violeta con una junta fina, como vidrio con brasas dentro.
    for pts, col, op in (([(-23, -19), (-14, -17.5), (-5, -19.5), (-3.4, -30.5), (-14, -29)], "#f04cd6", 0.80), ([(-2.2, -20), (7, -18.5), (18, -19.5), (23, -21), (13, -29), (-2, -31)], "#ff72dc", 0.85),
                         ([(2, -23), (9, -22), (13, -25), (4, -29)], "#ffb2f2", 0.75), ([(-17, -21.5), (-11, -20.5), (-9, -25), (-14, -26)], "#ffa0ee", 0.55)):
        cv.paint(cv.soft(cv.shape(cv.seen(side, spline(pts, 8, closed=True))), 0.0011), rgb(col), op, iris)
    cv.paint(cv.soft(cv.shape(cv.seen(side, brush(spline([(-3.6, -18), (-2.6, -24), (-3.2, -31)], 8), spindle(0.75)))), 0.00025), rgb("#c80f74"), 0.55, iris)
    for _ in range(13):
        a, r = np.pi * (1.12 + 0.76 * cv.rng.random()), IRIS_R * cv.rng.uniform(0.52, 0.90)
        p = S(np.cos(a) * r, np.sin(a) * r)
        cv.paint(cv.glow(p[0], p[1], cv.rng.uniform(1.6, 3.8) * UNIT, cv.rng.uniform(1.2, 2.6) * UNIT), rgb("#ffa4ea" if cv.rng.random() < 0.6 else "#ff4fb4"), 0.50, iris)
    # Brasas a los lados de la pupila.
    for u, v, rx, ry, col, op in ((13, -6, 13, 10, "#ff1f48", 0.70), (-12, -8, 13, 10, "#ff1a4c", 0.62), (0, -15, 20, 7, "#ff3f9a", 0.60)):
        p = S(u, v)
        cv.paint(cv.glow(p[0], p[1], rx * UNIT, ry * UNIT), rgb(col), op, iris)
    # Pupila rasgada en gota: se funde arriba con la sombra y se enciende por un lado.
    pupil = np.array([(2.0, 6.0), (4.6, 3.6), (5.4, -1.0), (4.2, -6.0), (1.2, -9.6), (-0.8, -9.0), (1.0, -5.4), (1.5, -1.0), (0.8, 3.0)])
    cv.paint(cv.soft(cv.shape(cv.seen(side, spline(pupil * (1.6, 1.25) + (-0.8, 0.6), 8, closed=True))), 0.0014), rgb("#5a0418"), 0.75, iris)
    cv.paint(cv.soft(cv.shape(cv.seen(side, spline(pupil, 8, closed=True))), 0.00030), rgb("#1c0208"), 0.95, iris)
    cv.paint(cv.soft(cv.shape(cv.seen(side, brush(spline([(-1.6, 2.0), (-3.0, -3.0), (-1.4, -8.4), (1.0, -10.6)], 8), spindle(0.75)))), 0.00016), rgb("#7a0620"), 0.75, iris)
    cv.paint(cv.soft(cv.shape(cv.seen(side, brush(spline([(-0.2, 0.0), (-0.9, -4.0), (0.2, -8.0)], 8), spindle(0.8)))), 0.00016), rgb("#ff3a5e"), 0.70, iris)

    # Sombra del párpado sobre iris y blanco.
    lid = np.vstack([top_l + (0, 9), (top_l + (0, -6.0 * soft_lid))[::-1]])
    cv.paint(cv.soft(cv.shape(cv.at(side, lid)), 0.0014), rgb("#2a0410"), 0.66, clip)
    lid = np.vstack([top_l + (0, 6), (top_l + (0, -1.2))[::-1]])
    cv.paint(cv.soft(cv.shape(cv.at(side, lid)), 0.0005), rgb("#1a0209"), 0.80, clip)

    # Brillos: barra lila arriba, cuña blanca abajo a la derecha, raya rosa a la izquierda y chispas.
    bar = spline([(-23, 11.6), (-16, 12.4), (-8.6, 10.4)], 8)
    cv.paint(cv.soft(cv.shape(cv.seen(side, brush(bar, spindle(3.4, 0.45)) + (0.5, -0.8))), 0.0007), rgb("#8f3dff"), 0.80, clip)
    cv.paint(cv.soft(cv.shape(cv.seen(side, brush(bar, spindle(2.0, 0.40)))), 0.00012), rgb("#f4e6ff"), 1.0, clip)
    cv.paint(cv.soft(cv.shape(cv.seen(side, brush(bar + (0.2, 0.2), spindle(1.15, 0.45)))), 0.00016), rgb("#c79bff"), 0.65, clip)
    p = S(-8.4, 7.2)
    cv.paint(cv.soft(cv.ellipse(p[0], p[1], 2.0 * UNIT, 1.4 * UNIT, 0.15), 0.00014), rgb("#ff9cf4"), 1.0, clip)
    wedge = np.array([(4.6, -16.8), (7.4, -16.6), (15, -18.6), (24.6, -20.2), (24.0, -21.4), (16.8, -21.4), (12.6, -22.4), (8.4, -20.8), (5.6, -18.8)])
    cv.paint(cv.soft(cv.shape(cv.seen(side, spline(wedge, 5, closed=True))), 0.0008), rgb("#ff8fe6"), 0.75, clip)
    cv.paint(cv.soft(cv.shape(cv.seen(side, spline(wedge, 5, closed=True))), 0.00012), rgb("#ffffff"), 1.0, clip)
    streak = spline([(-27.5, -25.2), (-20.0, -23.0), (-11.4, -19.8)], 8)
    cv.paint(cv.soft(cv.shape(cv.seen(side, brush(streak, spindle(1.05, 0.6)))), 0.00014), rgb("#ffd6fa"), 0.95, clip)
    for u, v, r, op in ((27.6, -2.0, 2.0, 1.0), (-7.4, -16.8, 1.0, 0.85), (0.8, -13.2, 0.7, 0.75), (18.6, -27.4, 0.8, 0.70)):
        p = S(u, v)
        cv.paint(cv.soft(cv.ellipse(p[0], p[1], r * UNIT, r * 1.2 * UNIT), 0.00011), rgb("#fff4fc"), op, clip)
    return top_l, low_l


def _lashes(cv, side, low, crease=True):
    """Pestaña superior: masa granate oscuro entre `low` (borde del párpado) y `LASH_TOP`, con vetas, puntas gruesas en los dos
    extremos, tres chispas de luz, rayitas arriba y el pliegue del párpado doble. `LASH_TUFTS` le da volumen a las puntas."""
    dark, warm, red = rgb("#1b040b"), rgb("#3c0a16"), rgb("#7c1c2a")
    lo, hi = spline(low, 10), spline(LASH_TOP, 10)
    shape = np.vstack([lo + (0, -1.0), hi[::-1]])
    spikes = [((-34, 14), (-43, 12.5), (-51.5, 5.5), 2.3), ((-36.5, 8), (-44.5, 4.5), (-51.5, -5.5), 2.5), ((-37.5, 2), (-43, -3), (-47.5, -13), 2.2), ((-38, -3), (-41, -8), (-42.5, -17), 1.7),
              ((35, 14), (46, 11.5), (54.5, 5.5), 2.6), ((40, 7), (49, 2.5), (55.5, -5), 2.8), ((44, 0), (50, -5), (53.5, -13.5), 2.4), ((45.5, -6), (48.5, -11), (49.5, -19), 2.0)]
    blades = [cv.shape(cv.at(side, brush(bezier(a, b, c, n=14), needle(w, 0.95)))) for a, b, c, w in spikes]
    cv.paint(cv.soft(cv.shape(cv.at(side, shape)), 0.0011), rgb("#a8465a"), 0.50)
    for k, q in enumerate(blades):
        cv.paint(cv.soft(q, 0.0006), rgb("#a8465a"), 0.40)
        cv.paint(q, mix(dark, red, 0.34 if k < 4 else 0.14), 0.97)
    cv.paint(cv.soft(cv.shape(cv.at(side, shape)), 0.00014), dark)
    clip = cv.full(cv.shape(cv.at(side, shape)))
    m = len(lo)
    along = lambda s, a, b_: (lo * (1 - s) + hi * s)[int(a * (m - 1)):int(b_ * (m - 1)) + 1]
    # El extremo de dentro y el borde de arriba, en castaño rojizo.
    p = cv.at(side, [(-41, 6)])[0]
    cv.paint(cv.glow(p[0], p[1], 15 * UNIT, 20 * UNIT), red, 0.62, clip)
    cv.paint(cv.soft(cv.shape(cv.at(side, brush(along(0.90, 0.0, 1.0), spindle(3.0, 0.5)))), 0.0007), warm, 0.85, clip)
    # Vetas a lo largo: que se lea hecha de pelos.
    for k in range(20):
        s = cv.rng.uniform(0.34, 0.96)
        a = cv.rng.uniform(0.02, 0.62)
        line = along(s, a, min(a + cv.rng.uniform(0.22, 0.42), 0.98)) + (0, cv.rng.uniform(-0.4, 0.4))
        cv.paint(cv.shape(cv.at(side, brush(line[::3], spindle(cv.rng.uniform(0.24, 0.52))))), red if k % 4 else rgb("#a63c48"), cv.rng.uniform(0.24, 0.44), clip)
    for u, v, ln, w, turn, op in ((-29.5, 21.0, 1.9, 0.85, 0.35, 0.95), (-13.2, 26.6, 1.5, 0.80, 0.10, 0.90), (23.5, 18.6, 2.4, 0.65, -0.42, 0.85)):
        d = np.array((np.cos(turn), np.sin(turn)))
        line = np.stack([(u, v) - d * ln, np.array((u, v)) + (0, 0.25), (u, v) + d * ln])
        cv.paint(cv.soft(cv.shape(cv.at(side, brush(spline(line, 6), spindle(w, 0.6)))), 0.00010), rgb("#fff1e4"), op, clip)
    # Pelitos que salen del borde de arriba, con la base metida en la masa.
    for (u0, v0), (u1, v1), w in (((-17, 27.6), (-21.4, 37.4), 1.25), ((-3, 29.4), (-3.6, 39.0), 1.25), ((11.5, 27.0), (15.4, 35.0), 1.15), ((-31, 22.4), (-38.0, 29.6), 1.15), ((24, 22.0), (31.0, 28.0), 1.05)):
        cv.paint(cv.shape(cv.at(side, brush(bezier((u0, v0), ((u0 + u1) / 2 + 0.6, (v0 + v1) / 2), (u1, v1)), needle(w, 0.9)))), warm, 0.97)
    if not crease:
        return
    # Párpado doble: piel algo más rosada entre la pestaña y el pliegue, y línea fina.
    fold = spline([(-44, 21), (-38.5, 28.8), (-30, 35.4), (-20, 39.4), (-9, 41.2), (3, 40.8), (14.5, 37.8), (26, 32.6), (37, 25.4), (46.5, 16.6)], 8)
    lidskin = np.vstack([hi, fold[::-1]])
    cv.paint(cv.soft(cv.shape(cv.at(side, lidskin)), 0.0008), rgb("#e98a9a"), 0.34)
    cv.paint(cv.shape(cv.at(side, brush(fold, spindle(0.52, 0.55)))), rgb("#8b3a4c"), 0.88)


def _lower_lid(cv, side, low_l):
    """Línea fina bajo el iris, luz del borde y dos pestañitas en el rabillo."""
    m = len(low_l)
    mid = low_l[int(m * 0.24):int(m * 0.74)]
    cv.paint(cv.soft(cv.shape(cv.at(side, brush(mid[::4] + (0, -0.2), spindle(0.85, 0.55)))), 0.00012), rgb("#8e1c3c"), 0.92)
    cv.paint(cv.shape(cv.at(side, brush(low_l[int(m * 0.02):int(m * 0.30):4], spindle(0.45, 0.6)))), rgb("#b4557a"), 0.70)
    cv.paint(cv.soft(cv.shape(cv.at(side, brush(mid[::4] + (0, -2.6), spindle(1.0)))), 0.0005), rgb("#ffe4dc"), 0.70)
    for pts, w in (([(5, -32.2), (10, -34.4), (15.5, -32.8)], 0.42), ([(17, -31.0), (21.5, -33.2)], 0.40)):
        cv.paint(cv.shape(cv.at(side, brush(spline(pts, 6), spindle(w)))), rgb("#a5405a"), 0.75)
    for a, b, c, w in (((41.5, -12.0), (44.8, -15.5), (45.8, -20.8), 0.85), ((37.0, -17.6), (40.0, -21.0), (40.6, -25.6), 0.65)):
        cv.paint(cv.shape(cv.at(side, brush(bezier(a, b, c), needle(w, 0.75)))), rgb("#5a1424"), 0.90)


# ---------------------------------------------------------------------------
# Ojo cerrado, cejas y boca
# ---------------------------------------------------------------------------

def _closed_eye(cv, side):
    dark, warm = rgb("#16040a"), rgb("#4a131c")
    line = spline([(-38, -4), (-28, -12.6), (-14, -18.2), (2, -20.0), (18, -18.4), (32, -13.4), (45, -5.8)], 10)
    width = lambda t: 1.0 + 3.6 * np.sin(np.pi * min(max(t * 0.92 + 0.06, 0), 1)) ** 0.7
    cv.paint(cv.soft(cv.shape(cv.at(side, brush(line, width))), 0.0009), rgb("#8a2f36"), 0.50)
    cv.paint(cv.shape(cv.at(side, brush(line, width))), dark)
    for a, b, c, w in (((41, -8), (51, -8), (62, -1), 2.2), ((34, -13.5), (45, -17), (55, -14.5), 1.8), ((22, -18), (30, -24.5), (38, -26), 1.5),
                       ((8, -20.5), (12, -27), (17, -29.5), 1.2), ((-7, -19.8), (-8, -25), (-6.5, -28.5), 1.0), ((-34, -7), (-41, -7.5), (-46, -4), 1.4)):
        cv.paint(cv.shape(cv.at(side, brush(bezier(a, b, c), needle(w, 0.85)))), warm)
    cv.stroke(side, [(-28, 5), (-12, 0.4), (4, -1.2), (20, 1.0), (36, 7.6)], spindle(0.7, 0.6), rgb("#8b3a4c"), 0.8)
    cv.stroke(side, [(-24, 12), (-4, 8.0), (16, 10.0)], spindle(0.4, 0.6), rgb("#b8606e"), 0.5)


def _brow(cv, side, expr):
    """Ceja fina y larga, algo caída hacia fuera; en esfuerzo baja por dentro."""
    if expr == "effort":
        pts = [(-29, 58), (-14, 64), (6, 72.5), (30, 78), (54, 74)]
    elif expr == "closed":
        pts = [(-27, 71), (-10, 77.5), (10, 80.5), (34, 77), (57, 68)]
    else:
        pts = [(-27, 76.6), (-11, 82.2), (6, 85.2), (24, 83.8), (41, 78), (59, 68.4)]
    line = spline(np.array(pts, float) + (0, (BROW_Z - 1.5735) / UNIT), 10)
    col = mix(rgb("#3a0a16"), cv.hair, 0.10)
    width = lambda t: 2.5 * (0.30 + 0.70 * min(t / 0.16, 1) ** 0.7) * (1 - max(t - 0.20, 0) / 0.80) ** 0.60 + 0.06
    cv.paint(cv.soft(cv.shape(cv.at(side, brush(line, width))), 0.0008), rgb("#b4505f"), 0.45)
    cv.paint(cv.soft(cv.shape(cv.at(side, brush(line, width))), 0.00014), col, 0.96)
    for k in range(6):                             # pelitos del arranque
        i = 1 + k * 3
        p, d = line[i], line[i + 3] - line[i]
        d = d / np.linalg.norm(d)
        cv.paint(cv.shape(cv.at(side, brush(bezier(p - d * 2.0 - (0, 0.8), p + d * 1.5 + (0, 0.5), p + d * 5.5 + (0, 1.2)), spindle(0.32)))), col, 0.85)


def _mouth(cv, expr):
    o = np.array([0.0, MOUTH_Z])
    mm = 0.001
    line, lip = rgb("#5c1226"), rgb("#ee7f98")
    P = lambda pts, n=8, closed=False: o + spline(np.array(pts, float) * mm, n, closed=closed)
    if expr == "effort":
        outer = P([(-10.5, 2.4), (-5, 4.4), (0, 3.8), (5, 4.4), (10.5, 2.4), (8, -4.6), (0, -7.6), (-8, -4.6)], closed=True)
        m = cv.soft(cv.shape(outer), 0.0002)
        clip = cv.full(m)
        cv.paint(m, lambda x, z: np.broadcast_to(mix(rgb("#4d0b1c"), rgb("#8a1a32"), pt.smooth(MOUTH_Z + 0.003, MOUTH_Z - 0.006, z)[..., None]), (z.shape[0], x.shape[1], 3)))
        cv.paint(cv.shape(o + np.array([(-10, 6), (10, 6), (8.4, 1.3), (0, 0.5), (-8.4, 1.3)], float) * mm), rgb("#fff7f4"), 1.0, clip)
        cv.paint(cv.soft(cv.ellipse(0, MOUTH_Z - 6.6 * mm, 5.6 * mm, 3.2 * mm), 0.0004), rgb("#ee6f80"), 1.0, clip)
        cv.paint(cv.shape(brush(np.vstack([outer, outer[:1]]), 0.42 * mm)), line)
        cv.paint(cv.soft(cv.shape(brush(P([(-4.2, -9.8), (0, -10.8), (4.2, -9.8)]), spindle(0.6 * mm))), 0.0004), rgb("#c4576a"), 0.6)
        return
    # Boca cerrada: sonrisa suave, línea oscura que se pierde en el centro y labio de abajo con brillo.
    seam = P([(-13.8, 1.5), (-11.6, 0.55), (-8.2, 0.35), (-4.4, -0.05), (0, -1.05), (4.4, -0.05), (8.2, 0.35), (11.6, 0.55), (13.8, 1.5)])
    top = P([(-9.0, 0.7), (-5.2, 1.7), (-2.0, 1.9), (0, 1.45), (2.0, 1.9), (5.2, 1.7), (9.0, 0.7)])
    bottom = P([(10.4, 0.1), (6.4, -3.7), (2.4, -6.0), (0, -6.4), (-2.4, -6.0), (-6.4, -3.7), (-10.4, 0.1)])
    cv.paint(cv.soft(cv.shape(np.vstack([top, seam[::-1]])), 0.0006), rgb("#dc7288"), 0.62)
    full = cv.soft(cv.shape(np.vstack([seam[8:-8], bottom])), 0.0011)
    cv.paint(full, lip, 0.78)
    cv.paint(cv.soft(cv.ellipse(0, MOUTH_Z - 2.6 * mm, 5.6 * mm, 1.7 * mm), 0.0008), rgb("#e65f80"), 0.45)
    cv.paint(cv.soft(cv.shape(brush(seam, spindle(0.75 * mm, 0.5))), 0.0005), rgb("#cc5470"), 0.55)
    # La línea: gruesa en los lados, fina y clara en el centro.
    n = len(seam)
    for part, side in ((seam[:int(n * 0.31)], 1), (seam[int(n * 0.69):], -1)):
        cv.paint(cv.shape(brush(part, lambda t, side=side: mm * 0.50 * max(np.sin(np.pi * min(max((t if side > 0 else 1 - t) * 0.86 + 0.10, 0), 1)), 0) ** 0.7)), line, 0.97)
    cv.paint(cv.shape(brush(seam[int(n * 0.26):int(n * 0.74)], spindle(0.17 * mm, 0.4))), rgb("#a13a56"), 0.80)
    cv.paint(cv.soft(cv.shape(brush(P([(-3.0, -2.9), (-0.4, -3.25), (2.4, -2.9)]), spindle(0.62 * mm, 0.6))), 0.00016), rgb("#fff6f6"), 0.95)
    cv.paint(cv.soft(cv.ellipse(0.4 * mm, MOUTH_Z + 0.75 * mm, 1.3 * mm, 0.35 * mm), 0.0002), rgb("#ffdfe4"), 0.60)
    cv.paint(cv.soft(cv.shape(brush(P([(-3.6, -8.4), (0, -9.2), (3.6, -8.4)]), spindle(0.75 * mm))), 0.0007), rgb("#cf6072"), 0.34)


# ---------------------------------------------------------------------------
# Celdas y atlas
# ---------------------------------------------------------------------------

def _lash_patch(cv, expr):
    """Color de los mechones sueltos de las pestañas, de la raíz a la punta."""
    (x0, x1), (z0, z1) = LASH_PATCH
    mid = (x0 + x1) / 2
    for side in (1, -1):
        for a, b, shown in ((x0 - 0.0008, mid, True), (mid, x1 + 0.0008, expr != "closed")):
            box = cv.shape([(side * a, z0 - 0.0008), (side * b, z0 - 0.0008), (side * b, z1 + 0.0008), (side * a, z1 + 0.0008)])
            if shown:
                cv.paint(box, lambda x, z: np.broadcast_to(mix(rgb("#1b040b"), rgb("#6a1a26"), pt.smooth(z0 + 0.25 * (z1 - z0), z1, z)[..., None]), (z.shape[0], x.shape[1], 3)))
            else:
                cv.paint(box, cv.skin)


def _ear(cv, tones=("#8e3a50", "#e68a9a", "#bf5a74")):
    """Oreja vista de lado en su recorte: hélix, concha y trago con línea fina y sombra rosada."""
    line, inner, deep = (rgb(q) for q in tones)
    for side in (1, -1):
        P = lambda q, side=side: ear_spot(side, q)
        S = lambda q, n=8, closed=False, side=side: ear_spot(side, spline(q, n, closed=closed))
        (u0, u1), (v0, v1) = EAR_BOX
        blank = cv.shape(P([(u0 - 0.1, v0 - 0.12), (u1 + 0.1, v0 - 0.12), (u1 + 0.1, v1 + 0.12), (u0 - 0.1, v1 + 0.12)]))
        clip = cv.full(blank)
        # Por delante toma el color de la cara junto a la oreja: no se nota dónde empieza.
        r, k = int((1.500 - cv.y0) * cv.ky), int((side * 0.0880 - cv.x0) * cv.kx)
        cheek = cv.pre[r - 3:r + 4, k - 3:k + 4].mean((0, 1)) + (1 - cv.a[r - 3:r + 4, k - 3:k + 4].mean()) * cv.skin
        (x0, x1), _z = EAR_PATCH
        cv.paint(blank, lambda x, z, cheek=cheek: np.broadcast_to(mix(cheek, cv.skin, pt.smooth(0.10, 0.62, (np.abs(x) - x0) / (x1 - x0))[..., None]), (z.shape[0], x.shape[1], 3)), 1.0)
        bowl = [(-0.62, 0.95), (-0.30, 1.70), (0.30, 2.10), (0.86, 1.92), (1.02, 1.25), (0.92, 0.45), (0.62, -0.45), (0.10, -1.15), (-0.42, -1.10), (-0.52, -0.55), (-0.30, 0.10)]
        cv.paint(cv.soft(cv.shape(S(bowl, closed=True)), 0.0009), inner, 0.85, clip)
        pit = [(-0.52, 0.55), (-0.10, 1.05), (0.36, 0.72), (0.44, 0.05), (0.22, -0.62), (-0.16, -0.88), (-0.44, -0.72), (-0.28, -0.15)]
        cv.paint(cv.soft(cv.shape(S(pit, closed=True)), 0.0006), deep, 0.70, clip)
        stroke = lambda q, w, op: cv.paint(cv.shape(brush(S(q), spindle(w, 0.6))), line, op, clip)
        stroke([(-0.78, 1.10), (-0.52, 1.95), (0.05, 2.36), (0.66, 2.34), (1.08, 1.86), (1.20, 1.10), (1.08, 0.28), (0.80, -0.55)], 0.00026, 0.90)
        stroke([(0.02, 1.62), (0.42, 1.12), (0.52, 0.42), (0.40, -0.35), (0.08, -0.98), (-0.40, -1.18)], 0.00024, 0.85)
        stroke([(-0.80, 0.30), (-0.56, -0.20), (-0.58, -0.80), (-0.34, -1.16)], 0.00024, 0.80)
        cv.paint(cv.soft(cv.shape(brush(S([(0.95, 2.35), (1.38, 1.55), (1.36, 0.60)]), spindle(0.0007))), 0.0005), rgb("#fff6f0"), 0.75, clip)


def _neck(cv):
    """Cuello y escote: bajo la mandíbula en sombra, sombra de la barbilla con borde curvo, clavículas y hoyuelo (media vuelta, simétrico)."""
    (z0, z1), W, m = NECK_ROWS, FACE_X[1] - FACE_X[0], NECK_PAD
    shade, deep = mix(cv.skin, rgb("#a83c64"), 0.42), mix(cv.skin, rgb("#8a2650"), 0.56)
    warm = mix(cv.skin, rgb("#d9788f"), 0.34)
    edge_skin = mix(cv.skin, rgb("#d2627e"), 0.34)
    pink = mix(cv.skin, rgb("#c25c78"), 0.70)
    line, lite = rgb("#b4566a"), rgb("#fff6f0")
    mm = lambda q: q * 0.0000885                              # milímetros reales (en vertical) -> unidades del lienzo
    for part in (0, 1):
        xa, xb = FACE_X[0] + W * 0.5 * part, FACE_X[0] + W * 0.5 * (part + 1)
        area = cv.shape([(xa, z0 - 0.0010), (xb, z0 - 0.0010), (xb, z1 + 0.0010), (xa, z1 + 0.0010)])
        clip = cv.full(area)

        def base(x, z, part=part, xa=xa):
            phi = ((x - xa) / (W * 0.5) - m * 0.5) / (1 - m) * 180
            v = 0.5 * part + ((z - z0) / (z1 - z0) - m) / (1 - 2 * m) * 0.5
            phi, v = np.broadcast_arrays(np.abs(phi), v)
            col = mix(cv.skin, warm, (pt.smooth(38, 95, phi) * 0.55)[..., None])
            # Sombra de la barbilla: baja más por el centro.
            edge = 0.560 + 0.060 * np.cos(np.radians(phi) * 2.2) + 0.00016 * phi
            col = mix(col, shade, (pt.smooth(edge - 0.012, edge + 0.012, v) * 0.95)[..., None])
            col = mix(col, deep, (pt.smooth(0.70, 0.87, v) * 0.80)[..., None])
            # Plano de debajo de la mandíbula: rebote cálido y, en el borde, la piel de la cara.
            col = mix(col, shade, (pt.smooth(0.88, 0.985, v) * 0.55)[..., None])
            col = mix(col, edge_skin, (pt.smooth(0.985, 0.999, v) * pt.smooth(100, 84, phi))[..., None])
            col = mix(col, shade, (pt.smooth(105, 150, phi) * 0.80)[..., None])
            return mix(col, shade, (pt.smooth(0.16, 0.02, v) * 0.75)[..., None]).astype(np.float32)

        cv.paint(area, base, 1.0)
        Q = lambda pts, part=part: spline([tuple(float(c) for c in _neck_spot(a, v, part)) for a, v in pts], 12)

        def soft(pts, half, blur, color, op, dy=0.0, power=0.7):
            cv.paint(cv.soft(cv.shape(brush(Q(pts) + (0, mm(dy)), spindle(mm(half), power))), mm(blur)), color, op, clip)

        bone = [(9, 0.300), (22, 0.285), (40, 0.300), (58, 0.330), (74, 0.345)]
        soft(bone, 7.5, 4.5, pink, 0.55, dy=-3.0)
        soft(bone, 1.35, 0.5, line, 0.80)
        soft(bone, 4.0, 2.2, lite, 0.65, dy=6.5)
        tendon = [(7, 0.330), (13, 0.420), (24, 0.540), (40, 0.660)]
        soft(tendon, 5.0, 3.4, pink, 0.20)
        soft(tendon[:3], 0.80, 0.7, line, 0.10)
        notch = [(0, 0.300), (3.5, 0.312), (6, 0.340)]
        soft(notch, 5.0, 3.0, pink, 0.50)
        soft(notch, 1.1, 0.5, line, 0.60)


def fringe_shadow(outlines, drop=(-0.0025, -0.0070), sigma=0.0030):
    """Sombra del flequillo sobre la cara: las siluetas de los mechones vistas de frente, corridas según la luz."""
    import alba_head as ah

    polys = []
    for o in outlines:
        q = np.array([(p.x, p.z) for p in o if p.z < 1.640])
        if len(q) < 3:
            continue
        x = ah.front_to_tex(q[:, 0] + drop[0])
        polys.append(np.stack([x, q[:, 1] + drop[1]], axis=1))

    def mask(cv):
        acc = np.zeros((cv.h, cv.w), np.float32)
        for q in polys:
            m = cv.shape(q)
            acc[m.rows, m.cols] = np.maximum(acc[m.rows, m.cols], m.a)
        return np.clip(pt.blur_array(acc, sigma * cv.kx), 0, 1)

    return mask


def cell(expr, colors, facing, shadow=None, size=CELL, ss=SUPER):
    """Una expresión. `shadow`: función (lienzo) -> máscara de la sombra que echa el pelo sobre la cara."""
    cv = Face(colors, size, ss)
    _skin(cv, facing)
    if shadow is not None:
        cv.paint(pt.Patch(0, 0, shadow(cv)), mix(cv.skin, rgb("#b04a72"), 0.46), 0.58)
    for side in (1, -1):
        _brow(cv, side, expr)
        if expr == "closed":
            _closed_eye(cv, side)
            continue
        effort = expr == "effort"
        _top, low_l = _open_eye(cv, side, EFFORT_TOP if effort else LID_TOP, EFFORT_LOW if effort else LID_LOW, 0.7 if effort else 1.0)
        _lower_lid(cv, side, low_l)
        _lashes(cv, side, [LASH_LOW[0], *EFFORT_TOP[1:-1], *LASH_LOW[-2:]][:len(LASH_TOP)] if effort else LASH_LOW)
    _mouth(cv, expr)
    _lash_patch(cv, expr)
    _ear(cv)
    _neck(cv)
    return cv.result(cv.skin)


def draw_atlas(path, name, colors, facing, shadow=None, size=CELL, cell=cell):
    out = np.zeros((size, size * 4, 4), np.float32)
    done = {}
    for k, expr in enumerate(fp.EXPRESSIONS):
        if expr not in done:
            done[expr] = cell(expr, colors, facing, shadow, size)
        out[:, k * size:(k + 1) * size, :3], out[:, k * size:(k + 1) * size, 3] = done[expr]
    return pt.save_image(name, out, path)
