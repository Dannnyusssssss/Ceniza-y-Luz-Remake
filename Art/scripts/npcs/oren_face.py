"""Cara de Oren: medidas de la cabeza de un hombre adulto (mandíbula ancha, nariz grande, ojos pequeños y risueños) y su atlas de
expresiones pintado.

La construcción es la de los gemelos (`alba_head.py`, `alba_face.py`); aquí están las tablas propias, que se ponen en uso con
`in_use()`, y la pintura. Mismo contrato: cuatro celdas (neutra, ojos cerrados, esfuerzo, neutra).
"""

import contextlib

import numpy as np

import alba_face as af
import alba_head as ah
import paint as pt
from paint import bezier, brush, mix, needle, rgb, smooth, spindle, spline

SHADE, BLUSH, LINE, INK = "#b5745a", "#d9765c", "#5a2c1f", "#1d1210"
U = 0.00060

HEAD = {
    "FRONT": [(1.4300, -0.0670), (1.4330, -0.0734), (1.4380, -0.0776), (1.4450, -0.0792), (1.4530, -0.0794), (1.4620, -0.0798), (1.4720, -0.0810), (1.4830, -0.0822), (1.4950, -0.0830), (1.5100, -0.0828),
              (1.5250, -0.0818), (1.5400, -0.0816), (1.5580, -0.0856), (1.5760, -0.0872), (1.5950, -0.0862), (1.6200, -0.0812), (1.6430, -0.0706), (1.6620, -0.0556), (1.6770, -0.0370), (1.6870, -0.0170),
              (1.6920, 0.0010), (1.6935, 0.0190)],
    "SQUARE": [(1.4300, 2.10), (1.4460, 2.35), (1.4620, 2.60), (1.4780, 2.75), (1.4940, 2.85), (1.5100, 2.95), (1.5260, 3.05), (1.5400, 3.10), (1.5600, 3.00), (1.5800, 2.74), (1.6100, 2.45), (1.6500, 2.20), (1.6935, 2.00)],
    "JAW": [(0.0000, -0.0670, 1.4300), (0.0090, -0.0662, 1.4303), (0.0180, -0.0632, 1.4318), (0.0276, -0.0574, 1.4350), (0.0372, -0.0484, 1.4396), (0.0456, -0.0374, 1.4458), (0.0528, -0.0256, 1.4534),
            (0.0584, -0.0138, 1.4624), (0.0628, -0.0026, 1.4724), (0.0662, 0.0076, 1.4830), (0.0686, 0.0160, 1.4934), (0.0702, 0.0200, 1.5000)],
    "WIDTH_UP": [(1.5110, 0.0772), (1.5220, 0.0806), (1.5340, 0.0830), (1.5470, 0.0848), (1.5620, 0.0862), (1.5800, 0.0874), (1.5980, 0.0876), (1.6200, 0.0850), (1.6430, 0.0782), (1.6620, 0.0664),
                 (1.6770, 0.0508), (1.6870, 0.0330), (1.6920, 0.0160), (1.6935, 0.0010)],
    "EDGE_BACK": [(90.0, 1.5005), (98.0, 1.5015), (110.0, 1.5025), (130.0, 1.5025), (155.0, 1.5015), (180.0, 1.5010)],
    "RELIEF": [
        (0.0410, 1.5400, 0.0230, 0.0150, 0.0150, -0.0046),   # cuencas
        (0.0470, 1.5060, 0.0220, 0.0150, 0.0200, 0.0046),    # mejillas
        (0.0760, 1.5480, 0.0120, 0.0230, 0.0190, -0.0014),   # sien
        (0.0000, 1.5260, 0.0078, 0.0230, 0.0170, 0.0086),    # puente
        (0.0000, 1.5030, 0.0098, 0.0120, 0.0062, 0.0142),    # punta de la nariz
        (0.0112, 1.5000, 0.0060, 0.0064, 0.0044, 0.0058),    # aletas
        (0.0300, 1.5650, 0.0260, 0.0070, 0.0080, 0.0030),    # arco de la ceja
        (0.0000, 1.4740, 0.0220, 0.0100, 0.0100, 0.0022),    # volumen de la boca
        (0.0000, 1.4731, 0.0150, 0.0012, 0.0012, -0.0010),   # línea de la boca
        (0.0000, 1.4690, 0.0110, 0.0034, 0.0036, 0.0022),    # labio de abajo
        (0.0000, 1.4600, 0.0150, 0.0045, 0.0050, -0.0014),   # surco bajo el labio
        (0.0000, 1.4420, 0.0180, 0.0110, 0.0085, 0.0030),    # mentón
    ],
    "NECK": [(1.3980, 0.0560, -0.0375, 0.0600), (1.4065, 0.0545, -0.0350, 0.0600), (1.4200, 0.0530, -0.0322, 0.0615), (1.4350, 0.0525, -0.0290, 0.0640), (1.4500, 0.0530, -0.0255, 0.0680), (1.4650, 0.0545, -0.0215, 0.0735),
             (1.4800, 0.0570, -0.0175, 0.0806), (1.4950, 0.0605, -0.0130, 0.0890), (1.5150, 0.0660, -0.0080, 0.1000)],
    "EAR_SIZE": 0.0102,
    # Rejilla más abierta que la de los gemelos: un vecino se ve a más distancia.
    "FRONT_PHI": [0, 3, 6, 9, 12, 15, 18, 21, 24, 27, 30.5, 34, 38, 42, 46, 50, 54, 58, 62, 67, 72, 78, 84, 87.5],
    "BACK_ANG": [90, 95, 101, 109, 120, 134, 150, 166, 180],
    "ROW_STEP": 0.0036,
}

LID_TOP = [(-30, -4.5), (-28.6, 0.6), (-25.4, 5.0), (-20.6, 8.8), (-14, 11.6), (-6, 13.0), (2.5, 13.2), (10.6, 12.0), (17.8, 9.6), (24, 6.4), (29.2, 2.8), (33, -0.8), (35.4, -4.4)]
LID_LOW = [(35.4, -4.4), (32.4, -7.6), (27.6, -10.4), (22, -12.6), (15.6, -14.1), (8.2, -15), (0, -15.2), (-8, -14.8), (-15, -13.8), (-21, -12.0), (-25.6, -9.8), (-28.6, -7.2), (-30, -4.5)]
_low = lambda pts, k=0.93, m=0.84: [(u * k, v * m) for u, v in pts]                      # ojos pequeños, de párpado pesado
LID_TOP, LID_LOW = _low(LID_TOP), _low(LID_LOW)
FACE = {
    "EYE_X": 0.0392, "EYE_Z": 1.5370, "MOUTH_Z": 1.4712, "NOSE_Z": 1.5000,
    "LID_TOP": LID_TOP, "LID_LOW": LID_LOW,
    "EFFORT_TOP": [(u, -4.5 + (v + 4.5) * 0.60) for u, v in LID_TOP], "EFFORT_LOW": [(u, -4.4 + (v + 4.4) * 0.72) for u, v in LID_LOW],
    "IRIS_R": 12.6,
    "LASH_LOW": _low([(-32, -5.8), (-29, 0.8), (-25.6, 5.2), (-20.6, 8.9), (-14, 11.6), (-6, 13.0), (2.5, 13.1), (10.6, 11.9), (17.8, 9.4), (24.2, 6.1), (29.8, 2.4), (34.4, -1.8), (37.4, -6.2)]),
    "LASH_TOP": _low([(-32.6, -3.6), (-30.4, 3.4), (-26.6, 8.0), (-21.2, 11.9), (-14.2, 14.9), (-6, 16.5), (2.6, 16.8), (11.2, 15.7), (19, 13.1), (26, 9.6), (32.2, 5.4), (37.0, 0.4), (39.4, -5.0)]),
    "LASH_EDGE": [], "LASH_TUFTS": [],
}
EAR_ORIGIN = (0.0820, 0.0245, 1.5190)


@contextlib.contextmanager
def in_use():
    """Pone las medidas de Oren en la construcción común mientras dura el bloque."""
    from mathutils import Vector

    face = af.use(**FACE)
    head = ah.use(**HEAD, EAR_ORIGIN=Vector(EAR_ORIGIN))
    try:
        yield
    finally:
        af.use(**face)
        ah.use(**head)


def beard_line(x):
    """Altura del borde de arriba de la barba a `x` metros del centro (vista de frente)."""
    return np.interp(np.abs(x), [0.0, 0.014, 0.022, 0.034, 0.048, 0.060, 0.070, 0.080, 0.090], [1.4620, 1.4640, 1.4720, 1.4770, 1.4850, 1.4960, 1.5060, 1.5180, 1.5300])


def _skin(cv, facing, hair):
    """Piel tostada: sombra en los lados, mejillas encendidas, nariz con volumen y el nacimiento de la barba."""
    everywhere = cv.everywhere()
    cv.paint(everywhere, cv.skin)
    x, z = cv.grid(everywhere)
    xs, zs, values = facing
    fx = np.clip(np.interp(np.abs(x[0]), xs, np.arange(len(xs))), 0, len(xs) - 1.001)
    fz = np.clip(np.interp(z[:, 0], zs, np.arange(len(zs))), 0, len(zs) - 1.001)
    j, i = fx.astype(int), fz.astype(int)
    tx, tz = (fx - j)[None, :], (fz - i)[:, None]
    row = lambda k: values[k][:, j] * (1 - tx) + values[k][:, j + 1] * tx
    f = pt.blur_array((row(i) * (1 - tz) + row(i + 1) * tz).astype(np.float32), 0.0016 * cv.kx)
    cv.paint(pt.Patch(0, 0, smooth(0.42, -0.06, f).astype(np.float32)), rgb(SHADE), 0.46)
    for side in (1, -1):
        q = cv.at(side, [(12, -40)])[0]
        cv.paint(cv.glow(q[0], q[1], 0.021, 0.0125, 0.10 * side, 1.5), rgb(BLUSH), 0.46)
        q = cv.at(side, [(16, -34)])[0]
        cv.paint(cv.glow(q[0], q[1], 0.010, 0.0046, 0.15 * side, 1.4), rgb("#ffd9b4"), 0.40)
    n = np.array([0.0, af.NOSE_Z])
    P = lambda pts, m=8, closed=False: n + spline(np.array(pts, float) * 0.001, m, closed=closed)
    # Nariz: plano de sombra a un lado, punta sonrosada con luz, aletas y orificios.
    cv.paint(cv.glow(0, af.NOSE_Z + 0.004, 0.0120, 0.0085, 0, 1.4), rgb(BLUSH), 0.46)
    cv.paint(cv.soft(cv.shape(P([(3.0, 34), (6.4, 20), (9.0, 9), (13.4, 3), (12.6, -3), (6.5, -4.6), (3.4, 0), (4.2, 10), (2.6, 22)], closed=True)), 0.0009), rgb(SHADE), 0.80)
    cv.paint(cv.soft(cv.shape(P([(-3.0, 30), (-5.6, 18), (-8.6, 8), (-13, 3), (-12, -2), (-9.6, 4), (-6.4, 12), (-4.2, 24)], closed=True)), 0.0007), rgb(SHADE), 0.55)
    cv.paint(cv.soft(cv.shape(P([(-9, -2.0), (0, -4.4), (9, -2.0), (6, -6.8), (0, -8.0), (-6, -6.8)], closed=True)), 0.0008), rgb(SHADE), 0.72)
    cv.paint(cv.soft(cv.ellipse(-0.0022, af.NOSE_Z + 0.0062, 0.0026, 0.0034, 0.3), 0.0007), rgb("#ffe6cb"), 0.80)
    cv.paint(cv.soft(cv.shape(brush(P([(-2.4, 14), (-2.0, 22), (-1.4, 30)]), spindle(0.0011))), 0.0006), rgb("#ffe0c0"), 0.55)
    for sx in (1, -1):
        cv.paint(cv.shape(brush(P([(sx * 13.6, 5.4), (sx * 15.0, 1.4), (sx * 13.0, -2.4), (sx * 9.6, -1.8)]), spindle(0.00070))), rgb(LINE), 0.92)
        cv.paint(cv.shape(brush(P([(sx * 8.6, -2.4), (sx * 5.6, -4.2), (sx * 3.0, -3.0)]), spindle(0.00085))), rgb(LINE), 0.90)
        # Surco de la sonrisa, hasta el bigote.
        cv.paint(cv.shape(brush(P([(sx * 17.5, 3), (sx * 24, -4), (sx * 28.5, -13)]), spindle(0.00058))), rgb("#8d4c38"), 0.78)
        cv.paint(cv.soft(cv.shape(brush(P([(sx * 19, 3), (sx * 25.5, -4), (sx * 30, -13)]), spindle(0.0014))), 0.0009), rgb(SHADE), 0.45)
    # Frente: dos arrugas finas.
    for dz, w in ((0.0430, 0.022), (0.0360, 0.016)):
        line = np.stack([np.linspace(-w, w, 12), af.EYE_Z + dz + 0.0012 * np.cos(np.linspace(-1.5, 1.5, 12))], 1)
        cv.paint(cv.shape(brush(line, spindle(0.00042))), rgb("#a05c44"), 0.75)
    # Nacimiento de la barba: se funde con la piel bajo el volumen de los mechones.
    edge = beard_line(x)
    grow = smooth(edge + 0.0050, edge - 0.0030, z + 0.0012 * np.sin(x * 2600) + 0.0008 * np.sin(x * 5700 + 1))
    lip = np.exp(-((x / 0.0135) ** 4)) * smooth(1.4600, 1.4640, z)
    cv.paint(pt.Patch(0, 0, np.broadcast_to(grow * (1 - lip) * smooth(0.090, 0.078, np.abs(x)), (z.shape[0], x.shape[1])).astype(np.float32)), hair, 0.88)


def _open_eye(cv, side, top, low, soft_lid=1.0):
    top_l, low_l = spline(top, 10), spline(low, 10)
    ball = cv.soft(cv.shape(cv.at(side, np.vstack([top_l + (0, 1.5), low_l[1:-1]]))), 0.00016)
    clip = cv.full(ball)
    ts, cs = [-16, -4, 5, 13], np.stack([rgb(q) for q in ("#fffaf2", "#f7efe6", "#dccbc0", "#a98a80")])
    cv.paint(ball, lambda x, z: np.stack([np.interp(np.broadcast_to((z - af.EYE_Z) / U, (z.shape[0], x.shape[1])), ts, cs[:, k]) for k in range(3)], -1))
    for u in (-28, 33):
        q = cv.at(side, [(u, -6)])[0]
        cv.paint(cv.glow(q[0], q[1], 7 * U, 9 * U), rgb("#d98a78"), 0.50, clip)
    c, R = cv.at(side, [(0, 0)])[0], af.IRIS_R * U
    disc = cv.soft(cv.ellipse(c[0], c[1], R, R * 1.06, n=100), 0.00016)
    iris = cv.full(disc) * clip
    cv.paint(cv.soft(cv.ellipse(c[0], c[1], R * 1.07, R * 1.12, n=90), 0.0008), rgb("#8b6a5e"), 0.45, clip)
    stops = [(-1.0, "#f0bd6c"), (-0.70, "#cf8f42"), (-0.35, "#a66c30"), (0.0, "#7d4c22"), (0.35, "#573215"), (1.0, "#2d170c")]
    vs, col = [s[0] for s in stops], np.stack([rgb(s[1]) for s in stops])

    def tone(x, z):
        u, v = np.broadcast_arrays((x - c[0]) / R, (z - c[1]) / R)
        base = np.stack([np.interp(v + 0.12 * u * u, vs, col[:, k]) for k in range(3)], -1)
        r = np.sqrt(u * u + (v / 1.06) ** 2)
        return mix(base, rgb("#24110a"), (smooth(0.78, 0.97, r) * 0.95)[..., None]).astype(np.float32)

    cv.paint(disc, tone, 1.0, clip)
    S = lambda pts: cv.seen(side, pts)
    for k in range(44):                                  # fibras
        a = 2 * np.pi * (k + cv.rng.uniform(-0.4, 0.4)) / 44
        line = np.array([(np.cos(a) * r * af.IRIS_R, np.sin(a) * r * af.IRIS_R) for r in np.linspace(cv.rng.uniform(0.42, 0.52), cv.rng.uniform(0.66, 0.90), 4)])
        down = np.sin(a) < 0.1
        cv.paint(cv.shape(S(brush(line, spindle(cv.rng.uniform(0.25, 0.6))))), rgb("#ffdf9a" if down else "#2d150a"), 0.26, iris)
    p = S([(0, 0.4)])[0]
    cv.paint(cv.soft(cv.ellipse(p[0], p[1], 5.0 * U, 5.6 * U), 0.00030), rgb("#140907"), 0.97, iris)
    lid = np.vstack([top_l + (0, 9), (top_l + (0, -4.4 * soft_lid))[::-1]])
    cv.paint(cv.soft(cv.shape(cv.at(side, lid)), 0.0007), rgb("#2a120c"), 0.60, clip)
    for u, v, rx, ry, op in ((-4.8, 3.9, 3.1, 2.7, 1.0), (5.2, -5.4, 1.5, 1.3, 0.85)):
        q = S([(u, v)])[0]
        cv.paint(cv.soft(cv.ellipse(q[0], q[1], rx * U, ry * U), 0.00012), rgb("#fffdf4"), op, clip)
    return low_l


def _lids(cv, side, low, top, low_l):
    """Línea de pestañas corta, párpado de arriba con su pliegue, bolsa y patas de gallo."""
    dark = rgb(INK)
    lo, hi = spline(low, 10), spline(top, 10)
    shape = np.vstack([lo + (0, -0.6), hi[::-1]])
    cv.paint(cv.soft(cv.shape(cv.at(side, shape)), 0.0008), rgb("#8a4a38"), 0.45)
    cv.paint(cv.soft(cv.shape(cv.at(side, shape)), 0.00014), dark)
    fold = spline(np.array(top[1:-1]) + (0, 4.6) + np.stack([np.linspace(1, 3, 11), 1.6 * np.sin(np.linspace(0, np.pi, 11))], 1), 8)
    cv.paint(cv.soft(cv.shape(np.vstack([cv.at(side, hi[10:-10]), cv.at(side, fold[::-1])])), 0.0008), rgb(SHADE), 0.55)
    cv.paint(cv.shape(cv.at(side, brush(fold, spindle(0.62, 0.55)))), rgb(LINE), 0.85)
    m = len(low_l)
    cv.paint(cv.soft(cv.shape(cv.at(side, brush(low_l[int(m * 0.04):int(m * 0.86):4] + (0, -0.4), spindle(0.90, 0.5)))), 0.00012), rgb("#6a3426"), 0.88)
    bag = spline([(-22, -19.5), (-8, -23.6), (8, -24.4), (22, -21.0)], 8)
    cv.paint(cv.shape(cv.at(side, brush(bag, spindle(0.52)))), rgb("#94533e"), 0.62)
    cv.paint(cv.soft(cv.shape(cv.at(side, brush(bag + (0, 2.2), spindle(1.6)))), 0.0006), rgb("#f2c49c"), 0.55)
    _crow(cv, side)


def _crow(cv, side):
    for pts, w in (([(41, 0), (47, 2.6), (54, 7.4)], 0.62), ([(42, -5.5), (49, -5.6), (56, -3.0)], 0.62), ([(40, -11), (46, -13.4), (52, -13.6)], 0.52)):
        cv.paint(cv.shape(cv.at(side, brush(spline(pts, 6), needle(w, 0.7)))), rgb("#8d4c38"), 0.80)


def _closed_eye(cv, side):
    """Ojo cerrado de quien sonríe: arco hacia arriba."""
    line = spline([(-30, -7), (-20, -0.6), (-6, 3.4), (8, 3.4), (21, -0.8), (35, -8.4)], 10)
    cv.paint(cv.shape(cv.at(side, brush(line, lambda t: 1.0 + 1.5 * np.sin(np.pi * min(max(t, 0), 1)) ** 0.7))), rgb(INK))
    cv.stroke(side, [(-22, 9), (-4, 13), (12, 12.4), (30, 4)], spindle(0.62, 0.6), rgb(LINE), 0.7)
    cv.stroke(side, [(-20, -16), (-2, -19.5), (18, -18)], spindle(0.50, 0.6), rgb("#94533e"), 0.6)
    _crow(cv, side)


def _brow(cv, side, expr, hair):
    """Ceja poblada y ancha: arco amable, con pelos que se salen del borde."""
    pts = {"effort": [(-33, 14), (-15, 20), (6, 27), (28, 29), (47, 21)], "closed": [(-33, 30), (-15, 36), (6, 39), (28, 36), (48, 25)]}.get(expr, [(-34, 23), (-15, 29.5), (6, 33), (28, 30.5), (49, 19.5)])
    line = spline(pts, 10)
    width = lambda t: 7.4 * (0.62 + 0.38 * min(t / 0.14, 1)) * (1 - t) ** 0.50 + 0.10
    body = cv.shape(cv.at(side, brush(line, width)))
    cv.paint(cv.soft(body, 0.0010), rgb("#7c4634"), 0.45)
    cv.paint(cv.soft(body, 0.00018), hair, 0.98)
    n = len(line)
    for k in range(26):
        t = (k + 0.5) / 26
        i = min(int(t * (n - 2)), n - 2)
        d = line[i + 1] - line[i]
        d = d / np.linalg.norm(d)
        up = np.array((-d[1], d[0]))
        w = width(t)
        s = 1 if k % 3 else -1
        a = line[i] + up * (w * (0.45 * s + 0.1))
        ln = 4.6 + 1.8 * np.sin(k * 2.3)
        cv.paint(cv.shape(cv.at(side, brush(bezier(a, a + d * ln * 0.5 + up * (s * 0.9), a + d * ln + up * (s * 1.6 + 0.3)), needle(1.05, 0.8)))), hair if k % 2 else mix(hair, rgb("#a4693f"), 0.22), 0.92)


def _mouth(cv, expr):
    """Boca amable: el labio de arriba lo tapa el bigote."""
    o, mm = np.array([0.0, af.MOUTH_Z]), 0.001
    P = lambda pts, n=8, closed=False: o + spline(np.array(pts, float) * mm, n, closed=closed)
    if expr == "effort":
        outer = P([(-13.5, 2.6), (-6, 3.6), (0, 3.4), (6, 3.6), (13.5, 2.6), (10, -4.6), (0, -7.0), (-10, -4.6)], closed=True)
        m = cv.soft(cv.shape(outer), 0.0002)
        clip = cv.full(m)
        cv.paint(m, rgb("#5e2019"))
        cv.paint(cv.shape(o + np.array([(-14, 6), (14, 6), (11.6, 0.2), (0, -0.6), (-11.6, 0.2)], float) * mm), rgb("#fff5e8"), 1.0, clip)
        cv.paint(cv.soft(cv.ellipse(0, af.MOUTH_Z - 6.6 * mm, 6.4 * mm, 3.0 * mm), 0.0004), rgb("#cf6a58"), 1.0, clip)
        cv.paint(cv.shape(brush(np.vstack([outer, outer[:1]]), 0.45 * mm)), rgb(LINE))
        return
    lift = 0.8 if expr == "closed" else 0.0
    seam = P([(-16, 2.6 + lift), (-12, 0.6), (-6, -0.7), (0, -1.1), (6, -0.7), (12, 0.6), (16, 2.6 + lift)])
    cv.paint(cv.soft(cv.shape(np.vstack([seam[8:-8], P([(10.5, -1.2), (6, -4.6), (0, -5.8), (-6, -4.6), (-10.5, -1.2)])])), 0.0007), rgb("#c9705a"), 0.85)
    cv.paint(cv.soft(cv.ellipse(-0.0014, af.MOUTH_Z - 3.2 * mm, 3.4 * mm, 0.8 * mm), 0.0004), rgb("#ffc7a6"), 0.70)
    cv.paint(cv.shape(brush(seam, spindle(0.62 * mm, 0.45))), rgb(LINE), 0.95)
    cv.paint(cv.soft(cv.shape(brush(P([(-6, -8.2), (0, -9.0), (6, -8.2)]), spindle(1.0 * mm))), 0.0007), rgb(SHADE), 0.6)


def _neck(cv):
    """Cuello: sombra tostada bajo la mandíbula, con borde nítido; más abajo lo tapa el pañuelo."""
    (z0, z1), W, m = af.NECK_ROWS, af.FACE_X[1] - af.FACE_X[0], af.NECK_PAD
    shade, deep, edge = mix(cv.skin, rgb("#a8674c"), 0.62), mix(cv.skin, rgb("#7f4734"), 0.66), mix(cv.skin, rgb(SHADE), 0.42)
    for part in (0, 1):
        xa, xb = af.FACE_X[0] + W * 0.5 * part, af.FACE_X[0] + W * 0.5 * (part + 1)

        def base(x, z, part=part, xa=xa):
            phi, v = np.broadcast_arrays(np.abs(((x - xa) / (W * 0.5) - m * 0.5) / (1 - m) * 180), 0.5 * part + ((z - z0) / (z1 - z0) - m) / (1 - 2 * m) * 0.5)
            col = mix(cv.skin, shade, (smooth(0.545, 0.575, v + 0.05 * np.cos(np.radians(phi) * 2.0)) * 0.92)[..., None])
            col = mix(col, deep, (smooth(0.74, 0.90, v) * 0.60)[..., None])
            col = mix(col, edge, (smooth(0.984, 0.999, v) * smooth(100, 84, phi))[..., None])
            return mix(col, shade, (smooth(100, 150, phi) * 0.75)[..., None]).astype(np.float32)

        cv.paint(cv.shape([(xa, z0 - 0.0010), (xb, z0 - 0.0010), (xb, z1 + 0.0010), (xa, z1 + 0.0010)]), base)


def cell(expr, colors, facing, shadow=None, size=af.CELL, ss=af.SUPER):
    cv = af.Face(colors, size, ss)
    hair = mix(rgb(colors[1]), rgb(INK), 0.30)
    _skin(cv, facing, hair)
    if shadow is not None:
        cv.paint(pt.Patch(0, 0, shadow(cv)), rgb("#a45f48"), 0.62)
    effort = expr == "effort"
    for side in (1, -1):
        if expr == "closed":
            _closed_eye(cv, side)
        else:
            low = _open_eye(cv, side, af.EFFORT_TOP if effort else af.LID_TOP, af.EFFORT_LOW if effort else af.LID_LOW, 0.7 if effort else 1.0)
            drop = np.array([(0, -7.0 * np.sin(np.pi * k / 12) ** 0.7) for k in range(13)]) if effort else 0.0
            _lids(cv, side, np.array(af.LASH_LOW) + drop, np.array(af.LASH_TOP) + drop, low)
        _brow(cv, side, expr, hair)
    _mouth(cv, expr)
    af._ear(cv, ("#7c4030", "#d08a6c", "#a85f48"))
    _neck(cv)
    return cv.result(cv.skin)
