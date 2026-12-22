"""Cara de Alba: atlas de expresiones pintado por capas (ojos alargados y entrecerrados, iris de granate a magenta,
párpado doble, cejas finas, rubor cálido) y las medidas de los rasgos sobre la cabeza.

Mismo contrato que `lib/facepaint.py`: cuatro celdas en horizontal (neutra, ojos cerrados, esfuerzo, neutra), RGB =
color del rasgo y A = cobertura. Las formas del ojo se dan en unidades propias (u hacia fuera, v hacia arriba; el ojo
mide unas 80 de ancho) y `UNIT` las pasa a metros.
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

UNIT = 0.00064
EYE_X, EYE_Z = 0.0498, 1.5215     # centro del ojo
EYE_U = 7.0                       # ese centro, en unidades del ojo
NOSE_Z, MOUTH_Z, BROW_Z = 1.4945, 1.4690, 1.5715

# Contorno del globo visible: párpado de arriba (de dentro afuera) y de abajo (de fuera adentro).
LID_TOP = [(-34, 5), (-32, 12.5), (-26, 18.5), (-16, 22.6), (-3, 24.2), (10, 23.8), (22, 21.6), (33, 17.6), (42, 11.4), (47.8, 4.4)]
LID_LOW = [(47.8, 4.4), (43, -4), (36.5, -12), (28, -18), (15, -20.8), (2, -21), (-12, -20), (-23, -16.5), (-30.5, -8), (-34, 5)]
EFFORT_TOP = [(-34, 3), (-31, 9), (-24, 13), (-14, 16.5), (-2, 19), (11, 20.3), (23, 20), (34, 17.5), (43, 12), (48, 5)]
EFFORT_LOW = [(48, 5), (43, -3), (36, -9.5), (27, -14), (15, -16.5), (2, -16.8), (-12, -16), (-23, -13), (-30.5, -6), (-34, 3)]
IRIS_C, IRIS_R = (2.5, 5.0), 30.5
EAR_PATCH = ((0.0690, 0.0885), (1.4325, 1.4520))   # parche de la oreja en la textura (x, z)


# Banda de arriba de la celda (la tapa siempre el pelo): ahí va pintada la piel del cuello y del escote.
NECK_ROWS = (1.5868, 1.6098)
NECK_Z = [(1.300, 0.00), (1.350, 0.27), (1.388, 0.50), (1.428, 0.74), (1.475, 1.00)]   # altura -> fracción
NECK_CUT = 1.388          # por debajo, escote (mitad izquierda de la banda); por encima, cuello (mitad derecha)
NECK_PAD = 0.07
FOREHEAD_Z = 1.5825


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
        p = np.atleast_2d(np.asarray(pts, np.float64))
        return np.stack([side * (EYE_X + (p[:, 0] - EYE_U) * UNIT), EYE_Z + (p[:, 1] + dy) * UNIT], axis=1)

    def seen(self, side, pts):
        """Unidades relativas al centro del iris SIN reflejar (los brillos vienen del mismo lado en los dos ojos)."""
        p = np.atleast_2d(np.asarray(pts, np.float64))
        cx = side * (EYE_X + (IRIS_C[0] - EYE_U) * UNIT)
        return np.stack([cx + p[:, 0] * UNIT, EYE_Z + (IRIS_C[1] + p[:, 1]) * UNIT], axis=1)

    def stroke(self, side, pts, width, color, opacity=1.0, clip=None, seen=False, n=8):
        """Trazo suave por unos puntos en unidades del ojo; `width(t)` en esas unidades."""
        line = spline(pts, n)
        f = self.seen if seen else self.at
        w = width if callable(width) else (lambda t, w=width: w)
        self.paint(self.shape(f(side, brush(line, w))), color, opacity, clip)


# ---------------------------------------------------------------------------
# Piel: rubor, volumen, nariz
# ---------------------------------------------------------------------------

def _skin(cv, contour):
    """Volumen suave hacia el contorno, rubor bajo los ojos con trama fina y nariz."""
    warm, rose = rgb("#ff8a7c"), rgb("#ff6f86")
    shade = mix(cv.skin, rgb("#d9788f"), 0.55)
    # Mejillas y mandíbula se oscurecen un poco hacia el borde.
    everywhere = cv.everywhere()
    x, z = cv.grid(everywhere)
    edge = np.interp(z, contour[:, 0], contour[:, 1])
    t = pt.smooth(0.60, 1.02, np.abs(x) / np.maximum(edge, 1e-4)) * pt.smooth(1.575, 1.500, z)
    under = pt.smooth(1.4395, 1.4322, z)
    cv.paint(pt.Patch(0, 0, np.maximum(t * 0.42, under * 0.75).astype(np.float32)), shade, 0.62)
    for side in (1, -1):
        c = cv.at(side, [(15, -39)])[0]
        cv.paint(cv.glow(c[0], c[1], 58 * UNIT, 29 * UNIT, 0.10 * side, 1.5), rose, 0.50)
        c = cv.at(side, [(9, -29)])[0]
        cv.paint(cv.glow(c[0], c[1], 40 * UNIT, 13 * UNIT, 0.0, 1.3), warm, 0.55)
        # Trama: rayitas inclinadas que se apagan hacia los lados.
        for k in range(15):
            u = -14 + k * 3.7 + cv.rng.uniform(-0.7, 0.7)
            v = -33 - 7.5 * np.sin(np.pi * (k + 0.5) / 15) + cv.rng.uniform(-1.2, 1.2)
            fade = np.sin(np.pi * (k + 0.8) / 15.6)
            ln = 4.2 + 2.6 * fade
            line = bezier((-ln * 0.36, -ln * 0.62), (0.2, 0.0), (ln * 0.36, ln * 0.62), n=8) + (u, v)
            if side < 0:                           # misma inclinación en las dos mejillas
                line = np.stack([2 * u - line[:, 0], line[:, 1]], axis=1)
            cv.paint(cv.shape(cv.at(side, brush(line, spindle(0.42)))), rgb("#d9455f"), 0.34 * fade)
    cv.paint(cv.glow(0, NOSE_Z + 0.004, 0.030, 0.011, 0, 1.5), rose, 0.20)
    # Nariz: línea corta de sombra y un brillo pequeño al otro lado.
    n = np.array([0.0, NOSE_Z])
    line = np.array([(-0.0004, 0.0036), (-0.0014, 0.0010), (-0.0009, -0.0011)])
    cv.paint(cv.soft(cv.shape(n + brush(spline(line, 8), spindle(0.0010))), 0.0009), rgb("#dc6a74"), 0.60)
    cv.paint(cv.shape(n + brush(spline(line, 8), spindle(0.00030))), rgb("#a8394f"), 0.80)
    cv.paint(cv.soft(cv.ellipse(0.0010, NOSE_Z + 0.0021, 0.00065, 0.0014, 0.15), 0.0005), rgb("#fffaf4"), 0.80)


# ---------------------------------------------------------------------------
# Ojo abierto
# ---------------------------------------------------------------------------

def _iris_color(x_c, z_c):
    """Color base del iris por altura (de abajo a arriba) y oscurecido hacia el borde."""
    stops = [(-1.00, "#ff9be2"), (-0.80, "#ff5cc0"), (-0.58, "#ff2f86"), (-0.34, "#ff1f52"), (-0.10, "#f0143d"), (0.05, "#cf0e32"),
             (0.17, "#8c0a22"), (0.30, "#560617"), (0.50, "#360510"), (0.75, "#25040c"), (1.00, "#1b0307")]
    ts = [s[0] for s in stops]
    cols = np.stack([rgb(s[1]) for s in stops])

    def color(x, z):
        u, v = (x - x_c) / (IRIS_R * UNIT), (z - z_c) / (IRIS_R * UNIT)
        u, v = np.broadcast_arrays(u, v)
        # El degradado se comba: la luz se queda abajo, en forma de media luna.
        h = v + 0.16 * u * u
        base = np.stack([np.interp(h, ts, cols[:, k]) for k in range(3)], axis=-1)
        r = np.sqrt(u * u + v * v)
        ring = pt.smooth(0.80, 1.0, r) * pt.smooth(-0.95, -0.35, v)
        return mix(base, rgb("#33040f"), (ring * 0.92)[..., None]).astype(np.float32)

    return color


def _open_eye(cv, side, top, low, soft_lid=1.0):
    top_l, low_l = spline(top, 10), spline(low, 10)
    ball_pts = np.vstack([top_l, low_l[1:-1]])
    ball = cv.shape(cv.at(side, ball_pts))
    ball = cv.soft(ball, 0.00022)
    clip = cv.full(ball)

    # Blanco del ojo, lavanda: violeta bajo el párpado, casi blanco abajo.
    cz = EYE_Z
    stops = [(-21, "#f4f0ff"), (-8, "#dcd3f7"), (6, "#b7a3de"), (16, "#8762a8"), (26, "#5c3478")]
    ts, cs = [s[0] for s in stops], np.stack([rgb(s[1]) for s in stops])
    cv.paint(ball, lambda x, z: np.stack([np.interp(np.broadcast_to((z - cz) / UNIT, (z.shape[0], x.shape[1])), ts, cs[:, k]) for k in range(3)], -1))
    # Lagrimal rosado.
    p = cv.at(side, [(-32, -4)])[0]
    cv.paint(cv.glow(p[0], p[1], 9 * UNIT, 15 * UNIT), rgb("#ffb3c4"), 0.75, clip)

    # Iris.
    c = cv.at(side, [IRIS_C])[0]
    R = IRIS_R * UNIT
    disc = cv.soft(cv.ellipse(c[0], c[1], R, R, n=120), 0.00020)
    iris = cv.full(disc) * clip
    # Sombra del iris sobre el blanco, para que no quede recortado.
    cv.paint(cv.soft(cv.ellipse(c[0], c[1], R * 1.03, R * 1.03, n=90), 0.0011), rgb("#5b2a63"), 0.55, clip)
    cv.paint(disc, _iris_color(c[0], c[1]), 1.0, clip)
    S = lambda u, v: cv.seen(side, [(u, v)])[0]
    # Fibras: rayos finos desde la pupila, claros abajo y oscuros arriba.
    for k in range(96):
        a = 2 * np.pi * (k + cv.rng.uniform(-0.45, 0.45)) / 96
        r0, r1 = cv.rng.uniform(0.24, 0.48), cv.rng.uniform(0.66, 0.97)
        w = cv.rng.uniform(0.25, 0.85)
        down = -np.sin(a)
        line = np.array([(np.cos(a) * r * IRIS_R, np.sin(a) * r * IRIS_R) for r in np.linspace(r0, r1, 5)])
        if down > -0.25:
            col, op = (rgb("#ff9ac8") if cv.rng.random() < 0.55 else rgb("#ffd0e6")), 0.11 + 0.12 * max(down, 0)
        else:
            col, op = rgb("#e01c3a"), 0.18
        cv.paint(cv.shape(cv.seen(side, brush(line, spindle(w)))), col, op, iris)
    for k in range(40):
        a = np.pi * (1.03 + 0.94 * cv.rng.random())
        line = np.array([(np.cos(a) * r * IRIS_R, np.sin(a) * r * IRIS_R) for r in np.linspace(cv.rng.uniform(0.45, 0.6), cv.rng.uniform(0.75, 0.9), 4)])
        cv.paint(cv.shape(cv.seen(side, brush(line, spindle(cv.rng.uniform(0.2, 0.5))))), rgb("#a3083c"), 0.32, iris)
    # Manchas suaves de luz en la mitad de abajo, como vidrio con brasas dentro.
    for _ in range(16):
        a, r = np.pi * (1.10 + 0.80 * cv.rng.random()), IRIS_R * cv.rng.uniform(0.40, 0.88)
        p = S(np.cos(a) * r, np.sin(a) * r)
        cv.paint(cv.glow(p[0], p[1], cv.rng.uniform(2.2, 5.0) * UNIT, cv.rng.uniform(1.6, 3.6) * UNIT), rgb("#ff8fd6" if cv.rng.random() < 0.6 else "#ff4fa8"), 0.50, iris)
    # Brasas a los lados de la pupila.
    for u, v, rx, ry, col, op in ((12, -3, 15, 10, "#ff2b3f", 0.75), (-11, -6, 14, 10, "#ff2457", 0.65), (0, -15, 23, 10, "#ff4fb2", 0.70),
                                  (5, -21.5, 12, 6, "#ff9ff0", 0.80), (-12, -17, 9, 6, "#ff86da", 0.55)):
        p = S(u, v)
        cv.paint(cv.glow(p[0], p[1], rx * UNIT, ry * UNIT), rgb(col), op, iris)
    # Pupila pequeña en gota: se funde arriba con la sombra y se enciende abajo.
    pupil = np.array([(0.9, 9.4), (3.6, 6.0), (4.2, 1.8), (2.8, -2.4), (0.6, -4.8), (-1.8, -2.2), (-2.7, 1.6), (-1.8, 5.8)])
    halo = pupil * (2.2, 1.6) + (0.0, 2.0)
    cv.paint(cv.soft(cv.shape(cv.seen(side, spline(halo, 8, closed=True))), 0.0017), rgb("#6a0519"), 0.70, iris)
    drop = cv.soft(cv.shape(cv.seen(side, spline(pupil, 8, closed=True))), 0.00080)
    pz = EYE_Z + IRIS_C[1] * UNIT
    cv.paint(drop, lambda x, z: np.broadcast_to(mix(rgb("#8a0a22"), rgb("#26030b"), pt.smooth(pz - 0.0046, pz + 0.0012, z)[..., None]), (z.shape[0], x.shape[1], 3)), 0.92, iris)
    cv.paint(cv.soft(cv.shape(cv.seen(side, brush(spline([(-1.5, 2.6), (-1.6, -0.8), (0.2, -4.6)], 6), spindle(0.55)))), 0.00012), rgb("#ff5468"), 0.55, iris)
    # Luz del borde de abajo.
    arc = np.array([(np.cos(a) * 0.905 * IRIS_R, np.sin(a) * 0.905 * IRIS_R) for a in np.linspace(np.pi * 1.10, np.pi * 1.90, 24)])
    cv.paint(cv.soft(cv.shape(cv.seen(side, brush(arc, spindle(1.0)))), 0.0003), rgb("#ffc2f2"), 0.65, iris)

    # Sombra del párpado sobre iris y blanco.
    lid = np.vstack([top_l + (0, 9), (top_l + (0, -8.5 * soft_lid))[::-1]])
    cv.paint(cv.soft(cv.shape(cv.at(side, lid)), 0.0017), rgb("#22030d"), 0.82, clip)
    lid = np.vstack([top_l + (0, 6), (top_l + (0, -3.0))[::-1]])
    cv.paint(cv.soft(cv.shape(cv.at(side, lid)), 0.0007), rgb("#160208"), 0.85, clip)

    # Brillos: barra lila arriba, cuña blanca abajo a la derecha, y chispas.
    bar = spline([(-22, 12.5), (-15, 14.2), (-8.5, 13.4)], 8)
    cv.paint(cv.soft(cv.shape(cv.seen(side, brush(bar, spindle(3.0, 0.45)) + (0.6, -1.0))), 0.0008), rgb("#9a4dff"), 0.80, clip)
    cv.paint(cv.soft(cv.shape(cv.seen(side, brush(bar, spindle(1.75, 0.40)))), 0.00018), rgb("#f3e6ff"), 1.0, clip)
    p = S(-4.8, 10.4)
    cv.paint(cv.soft(cv.ellipse(p[0], p[1], 1.9 * UNIT, 1.6 * UNIT), 0.00016), rgb("#ffd3fb"), 0.98, clip)
    wedge = spline([(5.5, -12.0), (12.5, -15.2), (23.5, -17.0)], 10)
    cv.paint(cv.soft(cv.shape(cv.seen(side, brush(wedge, spindle(3.5, 0.6)))), 0.0009), rgb("#ff9be6"), 0.70, clip)
    cv.paint(cv.soft(cv.shape(cv.seen(side, brush(wedge, lambda t: 2.7 * np.sin(np.pi * min(t * 1.18 + 0.02, 1.0)) ** 0.75 + 0.35 * (t > 0.8)))), 0.00016), rgb("#ffffff"), 1.0, clip)
    cv.paint(cv.shape(cv.seen(side, brush(spline([(-18, -21), (-13, -19), (-8, -16.5)], 6), spindle(0.95)))), rgb("#ffd9f8"), 0.95, clip)
    for u, v, r, op in ((27.3, 5.6, 1.9, 1.0), (-5.5, -13.8, 0.95, 0.9), (3.2, -10.4, 0.6, 0.8), (-1.2, -18.5, 0.8, 0.85)):
        p = S(u, v)
        cv.paint(cv.soft(cv.ellipse(p[0], p[1], r * UNIT, r * 1.25 * UNIT), 0.00013), rgb("#fff4fc"), op, clip)
    return top_l, low_l


def _lashes(cv, side, top_l, crease=True, lift=0.0):
    """Pestaña superior: masa oscura con hebras en los extremos, rayitas sobre el párpado doble y chispas de luz."""
    dark, warm, red = rgb("#1a0309"), rgb("#43101c"), rgb("#7c1f30")
    # Masa: del borde del párpado hacia arriba, con más cuerpo por fuera.
    x = top_l[:, 0]
    t = (x - x.min()) / (x.max() - x.min())
    body = 4.6 + 11.0 * np.clip(np.sin(np.pi * np.clip(t * 0.86 + 0.06, 0, 1)), 0, 1) ** 0.50
    upper = top_l + np.stack([-(1 - t) * 3.0 + t ** 2 * 5.5, body], axis=1)
    wing = spline([(47.6, 3.8), (52.5, 6.6), (57.5, 8.4), (64.5, 11.8)], 8)
    wing_top = spline([(64.5, 11.8), (57.5, 16.0), tuple(upper[-4])], 8)
    inner = spline([tuple(upper[3]), (-37.6, 11.6), (-40.6, 3.8), (-41.8, -3.4)], 8)
    inner_back = spline([(-41.8, -3.4), (-37.4, 2.2), tuple(top_l[0] + (0.3, 0.2))], 8)
    shape = np.vstack([inner[::-1], upper[4:-4], wing_top[::-1], wing[::-1], (top_l[::-1])[1:-1] + (0, -0.8), inner_back[::-1]])
    cv.paint(cv.soft(cv.shape(cv.at(side, shape)), 0.0010), red, 0.45)
    zc = EYE_Z
    cv.paint(cv.soft(cv.shape(cv.at(side, shape)), 0.00016),
             lambda xx, zz: mix(dark, warm, (np.broadcast_to(pt.smooth(22, 42, (zz - zc) / UNIT - lift), (zz.shape[0], xx.shape[1])) * 0.85)[..., None]))
    # Hebras: finas, nacen dentro de la masa y pasan de oscuro a granate hacia la punta.
    hairs = [((-24, 21), (-37, 14), (-47.0, 8.0), 1.6, warm), ((-27, 17), (-39.0, 7), (-44.5, -3.5), 1.5, warm), ((-30, 12), (-38.4, 2), (-39.5, -10.0), 1.3, red),
             ((-22, 26), (-35, 22), (-44.0, 17.0), 1.2, warm), ((-32, 8), (-36.6, 0), (-35.4, -7.5), 1.0, red), ((-20, 24), (-38, 17), (-50.0, 13.5), 0.9, warm),
             ((28, 26), (49, 22.0), (63.5, 18.6), 2.0, warm), ((34, 15), (55, 11.6), (67.5, 14.8), 1.9, warm), ((38, 9), (54, 3.8), (62.5, 4.6), 1.7, warm),
             ((22, 31), (43, 28.6), (57, 25.0), 1.3, warm), ((36, 11), (54, 8.0), (65.5, 9.0), 1.1, red)]
    for a, b, c, w, tip in hairs:
        a, b, c = (np.array(q, float) for q in (a, b, c))
        p0, p1 = cv.at(side, [a])[0], cv.at(side, [c])[0]
        d = p1 - p0
        def tone(xx, zz, p0=p0, d=d, tip=tip):
            q = ((xx - p0[0]) * d[0] + (zz - p0[1]) * d[1]) / (d @ d)
            return mix(dark, tip, pt.smooth(0.35, 1.0, q)[..., None]).astype(np.float32)
        cv.paint(cv.soft(cv.shape(cv.at(side, brush(bezier(a, b, c, n=24), lambda t, w=w: w * min(t / 0.22, 1.0) ** 0.8 * (1 - t) ** 0.75))), 0.00008), tone)
    # Hilos de luz a lo largo de la pestaña: que se lea hecha de pelos.
    for k, off in enumerate((0.34, 0.52, 0.68, 0.84)):
        lo, hi = 6 + 5 * k, len(top_l) - 14 + 4 * k
        line = (top_l * (1 - off) + upper * off)[lo:hi]
        cv.stroke(side, line[::4], spindle(0.30 + 0.05 * (k % 2)), red, 0.42, n=4)
    for u, v, ln, op in ((-23.5, 30.0, 3.0, 0.95), (-10.5, 34.6, 3.4, 0.95), (25.5, 29.6, 3.4, 0.90), (-16.8, 34.4, 1.2, 0.8)):
        s0 = np.interp(u, top_l[:, 0], np.arange(len(top_l)))
        k0 = int(s0)
        d = top_l[min(k0 + 3, len(top_l) - 1)] - top_l[max(k0 - 3, 0)]
        d = d / np.linalg.norm(d)
        base = np.array((u, np.interp(u, top_l[:, 0], top_l[:, 1]) + np.interp(u, top_l[:, 0], body) * 0.62))
        cv.paint(cv.soft(cv.shape(cv.at(side, brush(bezier(base - d * ln * 0.6, base + (0, 0.25), base + d * ln * 0.6, n=14), spindle(0.80, 0.8)))), 0.00012), rgb("#fff3e2"), op)
    if not crease:
        return upper
    # Párpado doble: piel algo más rosada entre la pestaña y el pliegue, línea fina y rayitas.
    fold = upper[8:-8] + np.stack([np.linspace(-2.5, 3.0, len(upper) - 16), 5.6 + 2.2 * np.sin(np.linspace(0.2, np.pi - 0.4, len(upper) - 16))], axis=1)
    cv.stroke(side, fold[::6], spindle(0.48, 0.6), rgb("#8b3a4c"), 0.88, n=5)
    for u, ln, lean in ((-20.5, 7.0, -2.2), (-3.0, 6.2, -0.5), (15.5, 5.4, 1.4)):
        v = np.interp(u, upper[:, 0], upper[:, 1]) - 0.8
        cv.paint(cv.shape(cv.at(side, brush(bezier((u, v), (u + lean * 0.3, v + ln * 0.5), (u + lean, v + ln)), needle(0.85, 0.7)))), warm, 0.95)
    return upper


def _lower_lid(cv, side, low_l):
    """Línea fina bajo el iris, luz del borde y dos pestañitas en el rabillo."""
    mid = low_l[14:-22]
    cv.stroke(side, (mid + (0, -0.4))[::5], spindle(0.75, 0.6), rgb("#9e1c3f"), 0.90, n=5)
    cv.paint(cv.soft(cv.shape(cv.at(side, brush(mid + (0, -2.4), spindle(1.0)))), 0.0005), rgb("#ffe0d8"), 0.65)
    cv.stroke(side, [(8, -23.6), (15, -25.0), (24, -22.6)], spindle(0.45), rgb("#b8485a"), 0.70)
    cv.stroke(side, [(47.5, 3.0), (44.0, -4.5), (38.5, -11.0)], needle(0.85, 0.7), rgb("#5a1424"), 0.85)


# ---------------------------------------------------------------------------
# Ojo cerrado, cejas y boca
# ---------------------------------------------------------------------------

def _closed_eye(cv, side):
    dark, warm = rgb("#1a0309"), rgb("#43101c")
    line = spline([(-34, 0), (-24, -9.5), (-10, -14.8), (6, -16.2), (22, -13.6), (36, -7.0), (47, 1.0)], 10)
    width = lambda t: 1.0 + 3.6 * np.sin(np.pi * min(max(t * 0.92 + 0.06, 0), 1)) ** 0.7
    cv.paint(cv.soft(cv.shape(cv.at(side, brush(line, width))), 0.0009), rgb("#7c1f30"), 0.50)
    cv.paint(cv.shape(cv.at(side, brush(line, width))), dark)
    for a, b, c, w in (((44, -1), (54, 1.5), (66, 9), 2.4), ((40, -5), (52, -6), (64, -1), 2.2), ((32, -10), (42, -15), (52, -14), 1.8), ((20, -15), (27, -22), (35, -23.5), 1.5),
                       ((6, -17), (9, -23), (14, -26), 1.2), ((-8, -16), (-9, -21), (-8, -24.5), 1.0), ((-30, -4), (-37, -4), (-42, 0), 1.4)):
        cv.paint(cv.shape(cv.at(side, brush(bezier(a, b, c), needle(w, 0.85)))), warm)
    cv.stroke(side, [(-24, 7), (-8, 2.6), (8, 1.6), (24, 4.6), (38, 11)], spindle(0.7, 0.6), rgb("#8b3a4c"), 0.8)
    cv.stroke(side, [(-20, 13), (0, 9.0), (20, 11.5)], spindle(0.4, 0.6), rgb("#b8606e"), 0.5)


def _brow(cv, side, expr):
    """Ceja fina y larga, algo caída hacia fuera; en esfuerzo baja por dentro."""
    if expr == "effort":
        pts = [(-29, 57), (-14, 62.5), (8, 71), (32, 76), (56, 74)]
    elif expr == "closed":
        pts = [(-27, 70), (-10, 76.5), (12, 79), (36, 76), (59, 68)]
    else:
        pts = [(-26, 76.0), (-10, 80.6), (12, 82.0), (36, 78.0), (61, 69.0)]
    pts = np.array(pts, float) + (0, (BROW_Z - 1.5715) / UNIT)
    col = mix(rgb("#3f0a18"), cv.hair, 0.12)
    line = spline(pts, 10)
    width = lambda t: 2.95 * (0.35 + 0.65 * min(t / 0.13, 1) ** 0.7) * (1 - max(t - 0.16, 0) / 0.84) ** 0.55 + 0.08
    cv.paint(cv.soft(cv.shape(cv.at(side, brush(line, width))), 0.0009), rgb("#c0596a"), 0.45)
    cv.paint(cv.soft(cv.shape(cv.at(side, brush(line, width))), 0.00016), col, 0.95)
    for k in range(6):                             # pelitos del arranque
        i = 1 + k * 3
        p, d = line[i], line[i + 3] - line[i]
        d = d / np.linalg.norm(d)
        cv.paint(cv.shape(cv.at(side, brush(bezier(p - d * 2.0 - (0, 0.8), p + d * 1.5 + (0, 0.6), p + d * 5.5 + (0, 1.5)), spindle(0.34)))), col, 0.85)


def _mouth(cv, expr):
    o = np.array([0.0, MOUTH_Z])
    line, lip = rgb("#8f2439"), rgb("#f07886")
    U = UNIT
    if expr == "effort":
        outer = spline(np.array([(-15, 3.6), (-7, 6.6), (0, 5.8), (7, 6.6), (15, 3.6), (11, -6.5), (0, -11.0), (-11, -6.5)], float) * U, 8, closed=True)
        m = cv.soft(cv.shape(o + outer), 0.0002)
        clip = cv.full(m)
        cv.paint(m, lambda x, z: np.broadcast_to(mix(rgb("#4d0b1c"), rgb("#8a1a32"), pt.smooth(MOUTH_Z + 0.003, MOUTH_Z - 0.006, z)[..., None]), (z.shape[0], x.shape[1], 3)))
        cv.paint(cv.shape(o + np.array([(-14, 8), (14, 8), (12, 1.9), (0, 0.9), (-12, 1.9)], float) * U), rgb("#fff7f4"), 1.0, clip)
        cv.paint(cv.soft(cv.ellipse(0, MOUTH_Z - 9.5 * U, 8 * U, 4.6 * U), 0.0004), rgb("#ee6f80"), 1.0, clip)
        cv.paint(cv.shape(o + brush(np.vstack([outer, outer[:1]]), 0.62 * U)), line)
        cv.paint(cv.soft(cv.shape(o + brush(bezier((-6 * U, -14.4 * U), (0, -15.8 * U), (6 * U, -14.4 * U)), spindle(0.8 * U))), 0.0004), rgb("#c4576a"), 0.6)
        return
    # Boca cerrada y pequeña: sonrisa apenas insinuada, tinte leve en el labio de abajo.
    seam = spline(np.array([(-13.0, 1.9), (-8.6, 0.2), (-3.4, -0.35), (0, -0.75), (3.4, -0.35), (8.6, 0.2), (13.0, 1.9)], float) * U, 8)
    top = spline(np.array([(-10.5, 1.2), (-3.6, 2.7), (0, 2.1), (3.6, 2.7), (10.5, 1.2)], float) * U, 8)
    bottom = spline(np.array([(10.0, -0.2), (5.4, -4.4), (0, -5.4), (-5.4, -4.4), (-10.0, -0.2)], float) * U, 8)
    cv.paint(cv.soft(cv.shape(o + np.vstack([top, seam[::-1]])), 0.0009), lip, 0.26)
    cv.paint(cv.soft(cv.shape(o + np.vstack([seam, bottom])), 0.0010), lip, 0.44)
    cv.paint(cv.soft(cv.shape(o + brush(seam, spindle(1.1 * U, 0.5))), 0.0006), rgb("#d9596c"), 0.45)
    cv.paint(cv.shape(o + brush(seam, lambda t: U * (0.30 + 0.34 * np.exp(-((t - 0.5) / 0.16) ** 2) + 0.42 * np.exp(-((abs(t - 0.5) - 0.41) / 0.045) ** 2)) * min(min(t, 1 - t) / 0.05, 1.0))), line, 0.95)
    cv.paint(cv.soft(cv.ellipse(1.2 * U, MOUTH_Z - 2.9 * U, 2.3 * U, 0.60 * U), 0.00022), rgb("#fff4f0"), 0.70)
    cv.paint(cv.soft(cv.shape(o + brush(bezier((-4.6 * U, -8.4 * U), (0, -9.4 * U), (4.6 * U, -8.4 * U)), spindle(0.7 * U))), 0.0006), rgb("#cf6072"), 0.38)


# ---------------------------------------------------------------------------
# Celdas y atlas
# ---------------------------------------------------------------------------

def _ear(cv):
    """Oreja vista de lado, en las esquinas de abajo de la celda (fuera del contorno de la cara)."""
    line, inner = rgb("#a04458"), rgb("#ec9aa0")
    for side in (1, -1):
        (x0, x1), (z0, z1) = EAR_PATCH
        P = lambda q, side=side: np.stack([side * (x0 + (x1 - x0) * np.asarray(q, float)[:, 0]), z0 + (z1 - z0) * np.asarray(q, float)[:, 1]], axis=1)
        blank = cv.shape(P([(-0.12, -0.2), (1.2, -0.2), (1.2, 1.12), (-0.12, 1.12)]))
        # Por delante toma el color de la cara junto a la oreja: no se nota dónde empieza.
        r, k = int((1.512 - cv.y0) * cv.ky), int((side * 0.0872 - cv.x0) * cv.kx)
        cheek = cv.pre[r - 3:r + 4, k - 3:k + 4].mean((0, 1)) + (1 - cv.a[r - 3:r + 4, k - 3:k + 4].mean()) * cv.skin
        cv.paint(blank, lambda x, z, cheek=cheek: np.broadcast_to(mix(cheek, cv.skin, pt.smooth(0.24, 0.66, (np.abs(x) - x0) / (x1 - x0))[..., None]), (z.shape[0], x.shape[1], 3)), 1.0)
        concha = spline(P([(0.36, 0.26), (0.30, 0.46), (0.38, 0.70), (0.58, 0.82), (0.74, 0.70), (0.68, 0.50), (0.56, 0.34)]), 8, closed=True)
        cv.paint(cv.soft(cv.shape(concha), 0.0008), inner, 0.80)
        cv.paint(cv.shape(brush(spline(P([(0.24, 0.62), (0.32, 0.84), (0.56, 0.93), (0.80, 0.80), (0.84, 0.58), (0.72, 0.38)]), 8), spindle(0.00022))), line, 0.75)
        cv.paint(cv.shape(brush(spline(P([(0.34, 0.30), (0.42, 0.42), (0.40, 0.56), (0.52, 0.66), (0.64, 0.60)]), 8), spindle(0.00028))), line, 0.85)


def _neck(cv):
    """Cuello y escote: sombra de la barbilla con borde curvo, clavículas, hoyuelo y tendones (media vuelta, simétrico)."""
    (z0, z1), W, m = NECK_ROWS, FACE_X[1] - FACE_X[0], NECK_PAD
    shade, deep = mix(cv.skin, rgb("#b04a72"), 0.42), mix(cv.skin, rgb("#8d2f5e"), 0.52)
    warm = mix(cv.skin, rgb("#d9788f"), 0.34)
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
            col = mix(col, shade, (pt.smooth(edge - 0.012, edge + 0.012, v) * 0.92)[..., None])
            col = mix(col, deep, (pt.smooth(0.70, 0.98, v) * 0.75)[..., None])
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
        soft(tendon, 5.0, 3.4, pink, 0.30)
        soft(tendon[:3], 0.95, 0.6, line, 0.30)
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


def cell(expr, colors, contour, shadow=None, size=CELL, ss=SUPER):
    """Una expresión. `shadow`: función (lienzo) -> máscara de la sombra que echa el pelo sobre la cara."""
    cv = Face(colors, size, ss)
    _skin(cv, contour)
    if shadow is not None:
        cv.paint(pt.Patch(0, 0, shadow(cv)), mix(cv.skin, rgb("#b04a72"), 0.46), 0.58)
    for side in (1, -1):
        _brow(cv, side, expr)
        if expr == "closed":
            _closed_eye(cv, side)
            continue
        top, low = (EFFORT_TOP, EFFORT_LOW) if expr == "effort" else (LID_TOP, LID_LOW)
        top_l, low_l = _open_eye(cv, side, top, low, 1.0 if expr != "effort" else 0.7)
        _lower_lid(cv, side, low_l)
        _lashes(cv, side, top_l, lift=0.0 if expr != "effort" else -5.0)
    _mouth(cv, expr)
    _ear(cv)
    _neck(cv)
    return cv.result(cv.skin)


def draw_atlas(path, name, colors, contour, shadow=None, size=CELL):
    out = np.zeros((size, size * 4, 4), np.float32)
    done = {}
    for k, expr in enumerate(fp.EXPRESSIONS):
        if expr not in done:
            done[expr] = cell(expr, colors, contour, shadow, size)
        out[:, k * size:(k + 1) * size, :3], out[:, k * size:(k + 1) * size, 3] = done[expr]
    return pt.save_image(name, out, path)
