"""Cara de Ciro: medidas de la cabeza y de los rasgos, y el atlas de expresiones pintado (ojos azules rasgados, cejas firmes,
nariz recta y boca seria).

La construcción es la de los gemelos (`alba_head.py`, `alba_face.py`): aquí están las tablas propias de Ciro, que se ponen en uso
con `in_use()`, y la pintura de su cara. Mismo contrato: cuatro celdas (neutra, ojos cerrados, esfuerzo, neutra).
"""

import contextlib

import numpy as np

import alba_face as af
import alba_head as ah
import paint as pt
from paint import bezier, brush, mix, needle, rgb, smooth, spindle, spline

SKIN = "#fbdabf"
SHADE = "#e0a088"          # sombra cálida de la piel
LINE = "#5b2a24"
U = 0.00060

# Cabeza: cara más larga que la de Alba, mandíbula recta y mentón marcado.
HEAD = {
    "FRONT": [(1.4300, -0.0640), (1.4330, -0.0704), (1.4380, -0.0746), (1.4450, -0.0766), (1.4530, -0.0772), (1.4620, -0.0782), (1.4720, -0.0800), (1.4830, -0.0816), (1.4950, -0.0826), (1.5100, -0.0828),
              (1.5250, -0.0822), (1.5400, -0.0818), (1.5580, -0.0842), (1.5760, -0.0868), (1.5950, -0.0866), (1.6200, -0.0822), (1.6430, -0.0718), (1.6620, -0.0566), (1.6770, -0.0376), (1.6870, -0.0172),
              (1.6920, 0.0010), (1.6935, 0.0190)],
    "SQUARE": [(1.4300, 1.95), (1.4460, 2.10), (1.4620, 2.30), (1.4780, 2.52), (1.4940, 2.74), (1.5100, 2.96), (1.5260, 3.10), (1.5400, 3.14), (1.5600, 3.00), (1.5800, 2.74), (1.6100, 2.45), (1.6500, 2.20), (1.6935, 2.00)],
    "JAW": [(0.0000, -0.0640, 1.4300), (0.0064, -0.0632, 1.4304), (0.0132, -0.0604, 1.4322), (0.0206, -0.0556, 1.4360), (0.0286, -0.0486, 1.4412), (0.0368, -0.0390, 1.4480), (0.0446, -0.0280, 1.4562),
            (0.0516, -0.0160, 1.4654), (0.0576, -0.0038, 1.4750), (0.0622, 0.0072, 1.4848), (0.0648, 0.0160, 1.4940), (0.0676, 0.0200, 1.5000)],
    "WIDTH_UP": [(1.5110, 0.0742), (1.5220, 0.0784), (1.5340, 0.0814), (1.5470, 0.0838), (1.5620, 0.0858), (1.5800, 0.0874), (1.5980, 0.0878), (1.6200, 0.0852), (1.6430, 0.0782), (1.6620, 0.0664),
                 (1.6770, 0.0508), (1.6870, 0.0330), (1.6920, 0.0160), (1.6935, 0.0010)],
    "EDGE_BACK": [(90.0, 1.5005), (98.0, 1.5015), (110.0, 1.5025), (130.0, 1.5025), (155.0, 1.5015), (180.0, 1.5010)],
    "RELIEF": [
        (0.0465, 1.5440, 0.0270, 0.0170, 0.0165, -0.0038),   # cuencas
        (0.0480, 1.4970, 0.0240, 0.0200, 0.0220, 0.0016),    # pómulos
        (0.0760, 1.5450, 0.0120, 0.0230, 0.0190, -0.0014),   # sien
        (0.0000, 1.5250, 0.0060, 0.0250, 0.0160, 0.0058),    # puente
        (0.0000, 1.5020, 0.0062, 0.0130, 0.0046, 0.0118),    # punta de la nariz
        (0.0066, 1.4996, 0.0044, 0.0048, 0.0032, 0.0020),    # aletas
        (0.0300, 1.5640, 0.0260, 0.0060, 0.0070, 0.0014),    # arco de la ceja
        (0.0000, 1.4740, 0.0200, 0.0100, 0.0100, 0.0018),    # volumen de la boca
        (0.0000, 1.4768, 0.0110, 0.0030, 0.0024, 0.0009),    # labio de arriba
        (0.0000, 1.4731, 0.0150, 0.0012, 0.0012, -0.0010),   # línea de la boca
        (0.0000, 1.4696, 0.0095, 0.0028, 0.0030, 0.0015),    # labio de abajo
        (0.0000, 1.4600, 0.0140, 0.0045, 0.0050, -0.0016),   # surco bajo el labio
        (0.0000, 1.4420, 0.0150, 0.0100, 0.0085, 0.0024),    # mentón
    ],
    "NECK": [(1.3980, 0.0470, -0.0315, 0.0540), (1.4065, 0.0454, -0.0290, 0.0540), (1.4200, 0.0444, -0.0262, 0.0560), (1.4350, 0.0444, -0.0236, 0.0596), (1.4500, 0.0456, -0.0208, 0.0646), (1.4650, 0.0482, -0.0180, 0.0712),
             (1.4800, 0.0520, -0.0150, 0.0796), (1.4950, 0.0570, -0.0118, 0.0890), (1.5150, 0.0640, -0.0080, 0.1000)],
}

# Rasgos: ojos más estrechos y rasgados, con el rabillo alto.
FACE = {
    "EYE_X": 0.0462, "EYE_Z": 1.5402, "MOUTH_Z": 1.4731, "NOSE_Z": 1.5000,
    "LID_TOP": [(-37, -3.8), (-35.4, 1.88), (-31.8, 7.9), (-26, 12.78), (-17.6, 16.36), (-7.4, 18.24), (3, 18.42), (13.2, 16.92), (22.4, 14.1), (30.6, 10.53), (37, 6.77), (41.4, 3.38), (44, 0.38)],
    "LID_LOW": [(44, 0.38), (40.6, -6.08), (35, -11.78), (28, -16.53), (20, -19.76), (10.6, -21.66), (0, -22.23), (-10, -21.66), (-19, -19.76), (-26.6, -16.72), (-32, -12.54), (-35.4, -8.17), (-37, -3.8)],
    "EFFORT_TOP": [(-37, -4), (-35, 0.4), (-31, 4.2), (-25, 7.4), (-17, 9.8), (-7.4, 11.4), (3, 11.8), (13, 11), (22, 9.2), (30, 7), (36.6, 4.6), (41, 2.4), (44, 0.4)],
    "EFFORT_LOW": [(44, 0.4), (39.6, -5.2), (33.4, -10), (26, -14), (17, -16.8), (7, -18), (-4, -18), (-14, -17), (-23, -15), (-29.6, -12), (-34, -8.6), (-37, -4)],
    "IRIS_R": 22.2,
    "LASH_LOW": [(-39.4, -5.4), (-36, 2.07), (-32, 8.27), (-26, 12.97), (-17.6, 16.45), (-7.4, 18.24), (3, 18.33), (13.2, 16.83), (22.4, 13.91), (30.8, 10.15), (38, 6.02), (44.6, 1.69), (50.6, -1.6)],
    "LASH_TOP": [(-40.6, -1.6), (-38, 6.2), (-33.2, 12.22), (-26.8, 17.3), (-18, 21.24), (-7.4, 23.5), (3.2, 24.06), (13.8, 22.94), (23.8, 20.3), (33, 16.36), (41.6, 11.47), (49, 6.39), (55, 1.13)],
    "LASH_EDGE": [(8, 0.0016, 0.18), (16, 0.0019, 0.36), (24, 0.0022, 0.55), (31, 0.0024, 0.78), (37, 0.0026, 1.0)],
    "LASH_TUFTS": [(((40, 11, 1.4), (49, 8.5, 2.6), (57.5, 4.0, 3.2)), 1.8, False), (((43, 4, 1.4), (50, 1.5, 2.4), (55.5, -3.0, 2.8)), 1.6, True)],
}
EAR_ORIGIN = (0.0800, 0.0245, 1.5235)


@contextlib.contextmanager
def in_use():
    """Pone las medidas de Ciro en la construcción común mientras dura el bloque."""
    from mathutils import Vector

    face = af.use(**FACE)
    head = ah.use(**HEAD, EAR_ORIGIN=Vector(EAR_ORIGIN))
    try:
        yield
    finally:
        af.use(**face)
        ah.use(**head)


# ---------------------------------------------------------------------------
# Piel
# ---------------------------------------------------------------------------

def _skin(cv, facing):
    """Piel entera (no depende del color de la tabla de datos), sombra cálida en los lados y nariz de un trazo."""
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
    cv.paint(pt.Patch(0, 0, smooth(0.42, -0.06, f).astype(np.float32)), rgb(SHADE), 0.42)
    for side in (1, -1):
        q = cv.at(side, [(8, -40)])[0]
        cv.paint(cv.glow(q[0], q[1], 0.026, 0.013, 0.08 * side, 1.5), rgb("#f3a08c"), 0.30)
    n = np.array([0.0, af.NOSE_Z])
    P = lambda pts, m=8, closed=False: n + spline(np.array(pts, float) * 0.001, m, closed=closed)
    # Plano de sombra a un lado del puente, muy suave, y las dos marcas de la base.
    cv.paint(cv.soft(cv.shape(P([(0.6, 21), (4.6, 10), (6.6, 1.0), (4.0, -1.6), (1.0, -1.2), (1.2, 9)], closed=True)), 0.0008), rgb("#eeb79c"), 0.75)
    cv.paint(cv.soft(cv.ellipse(-0.0012, af.NOSE_Z + 0.004, 0.0013, 0.0034), 0.0007), rgb("#fff0e2"), 0.75)
    for sx in (1, -1):
        cv.paint(cv.shape(brush(P([(sx * 5.6, 0.2), (sx * 4.2, -1.7), (sx * 2.2, -1.1)]), spindle(0.00036))), rgb(LINE), 0.80)


# ---------------------------------------------------------------------------
# Ojos
# ---------------------------------------------------------------------------

def _open_eye(cv, side, top, low, soft_lid=1.0):
    top_l, low_l = spline(top, 10), spline(low, 10)
    ball = cv.soft(cv.shape(cv.at(side, np.vstack([top_l + (0, 1.5), low_l[1:-1]]))), 0.00016)
    clip = cv.full(ball)
    ts, cs = [-24, -8, 6, 18], np.stack([rgb(q) for q in ("#ffffff", "#f3f6fb", "#d3dbe9", "#94a2c0")])
    cv.paint(ball, lambda x, z: np.stack([np.interp(np.broadcast_to((z - af.EYE_Z) / U, (z.shape[0], x.shape[1])), ts, cs[:, k]) for k in range(3)], -1))
    q = cv.at(side, [(-35, -5)])[0]
    cv.paint(cv.glow(q[0], q[1], 7 * U, 11 * U), rgb("#f0a79a"), 0.55, clip)
    c, R = cv.at(side, [(0, 0)])[0], af.IRIS_R * U
    disc = cv.soft(cv.ellipse(c[0], c[1], R, R * 1.06, n=140), 0.00016)
    iris = cv.full(disc) * clip
    cv.paint(cv.soft(cv.ellipse(c[0], c[1], R * 1.05, R * 1.10, n=90), 0.0009), rgb("#7d8fb4"), 0.45, clip)
    stops = [(-1.0, "#9df0f6"), (-0.74, "#62d3ea"), (-0.42, "#3aa6d8"), (-0.08, "#2878b8"), (0.24, "#1d5290"), (0.58, "#163566"), (1.0, "#10244a")]
    vs, col = [s[0] for s in stops], np.stack([rgb(s[1]) for s in stops])

    def tone(x, z):
        u, v = np.broadcast_arrays((x - c[0]) / R, (z - c[1]) / R)
        base = np.stack([np.interp(v + 0.12 * u * u, vs, col[:, k]) for k in range(3)], -1)
        r = np.sqrt(u * u + (v / 1.06) ** 2)
        return mix(base, rgb("#0f2344"), (smooth(0.80, 0.97, r) * 0.95)[..., None]).astype(np.float32)

    cv.paint(disc, tone, 1.0, clip)
    S = lambda pts: cv.seen(side, pts)
    for k in range(64):                                  # fibras
        a = 2 * np.pi * (k + cv.rng.uniform(-0.4, 0.4)) / 64
        line = np.array([(np.cos(a) * r * af.IRIS_R, np.sin(a) * r * af.IRIS_R) for r in np.linspace(cv.rng.uniform(0.40, 0.52), cv.rng.uniform(0.66, 0.90), 4)])
        down = np.sin(a) < 0.1
        cv.paint(cv.shape(S(brush(line, spindle(cv.rng.uniform(0.25, 0.7))))), rgb("#c4f8ff" if down else "#0f2b58"), 0.22 if down else 0.28, iris)
    cv.paint(cv.soft(cv.shape(S(spline([(-15, -11), (-6, -15), (6, -15), (15, -11), (10, -20), (0, -23), (-10, -20)], 8, closed=True))), 0.0009), rgb("#a6f6f8"), 0.62, iris)
    p = S([(0, 0.8)])[0]
    cv.paint(cv.soft(cv.ellipse(p[0], p[1], 10.6 * U, 11.8 * U), 0.0011), rgb("#143a72"), 0.75, iris)
    cv.paint(cv.soft(cv.ellipse(p[0], p[1], 7.4 * U, 8.6 * U), 0.00030), rgb("#081327"), 0.97, iris)
    lid = np.vstack([top_l + (0, 9), (top_l + (0, -6.4 * soft_lid))[::-1]])
    cv.paint(cv.soft(cv.shape(cv.at(side, lid)), 0.0009), rgb("#0c1a38"), 0.62, clip)
    # Brillos: uno grande arriba a la izquierda, uno pequeño al lado y dos cuñas abajo.
    for u, v, rx, ry, op in ((-10.5, 8.2, 4.9, 4.4, 1.0), (-15.6, -2.4, 2.3, 2.7, 0.95), (9.6, 7.0, 1.7, 1.7, 0.80)):
        q = S([(u, v)])[0]
        cv.paint(cv.soft(cv.ellipse(q[0], q[1], rx * U * 1.35, ry * U * 1.35), 0.0008), rgb("#8fd8ff"), 0.50 * op, clip)
        cv.paint(cv.soft(cv.ellipse(q[0], q[1], rx * U, ry * U), 0.00012), rgb("#ffffff"), op, clip)
    for pts in ([(7, -13.5), (12, -9.5), (16.5, -9)], [(3.5, -17.5), (10, -15), (15, -13.4)]):
        cv.paint(cv.soft(cv.shape(S(brush(spline(pts, 8), spindle(1.0)))), 0.00014), rgb("#eaffff"), 0.95, iris)
    return low_l


def _lashes(cv, side, low, top):
    """Línea de arriba: fina por dentro, gruesa hacia fuera y con dos puntas en el rabillo; encima, el pliegue."""
    dark, warm = rgb("#170f16"), rgb("#4a2a2a")
    lo, hi = spline(low, 10), spline(top, 10)
    shape = np.vstack([lo + (0, -0.8), hi[::-1]])
    cv.paint(cv.soft(cv.shape(cv.at(side, shape)), 0.0009), rgb("#a86a58"), 0.45)
    for a, b, c, w in (((40, 11), (49, 9), (58.5, 4.5), 2.4), ((44, 4), (51, 1.8), (56.5, -3), 2.0), ((-35.5, 3), (-39, -1), (-41.5, -7.5), 1.3)):
        cv.paint(cv.shape(cv.at(side, brush(bezier(a, b, c, n=14), needle(w, 0.9)))), dark, 0.97)
    cv.paint(cv.soft(cv.shape(cv.at(side, shape)), 0.00014), dark)
    clip = cv.full(cv.shape(cv.at(side, shape)))
    m = len(lo)
    mid = (lo * 0.35 + hi * 0.65)
    cv.paint(cv.soft(cv.shape(cv.at(side, brush(mid[int(m * 0.05):int(m * 0.55):3], spindle(1.2)))), 0.0003), warm, 0.75, clip)
    fold = spline(np.array(top[1:-1]) + (0, 6.6) + np.stack([np.linspace(2, 0, 11), 2.4 * np.sin(np.linspace(0, np.pi, 11))], 1), 8)
    cv.paint(cv.soft(cv.shape(np.vstack([cv.at(side, hi[10:-10]), cv.at(side, fold[::-1])])), 0.0008), rgb(SHADE), 0.42)
    cv.paint(cv.shape(cv.at(side, brush(fold, spindle(0.62, 0.55)))), rgb("#7c4538"), 0.88)


def _lower_lid(cv, side, low_l):
    m = len(low_l)
    cv.paint(cv.soft(cv.shape(cv.at(side, brush(low_l[int(m * 0.22):int(m * 0.80):4] + (0, -0.4), spindle(0.85, 0.5)))), 0.00012), rgb("#6d3a36"), 0.88)
    cv.paint(cv.shape(cv.at(side, brush(low_l[int(m * 0.01):int(m * 0.30):4], spindle(0.75, 0.6)))), rgb("#4b2a2c"), 0.85)


def _closed_eye(cv, side):
    line = spline([(-37, -6), (-26, -13), (-12, -17), (3, -17.6), (18, -15.2), (32, -9.6), (46, -1.6)], 10)
    width = lambda t: 1.0 + 2.6 * np.sin(np.pi * min(max(t * 0.80 + 0.12, 0), 1)) ** 0.7
    cv.paint(cv.shape(cv.at(side, brush(line, width))), rgb("#170f16"))
    for a, b, c, w in (((42, -5), (50, -3), (58, 1), 2.0), ((34, -10), (44, -11.5), (52, -9), 1.6)):
        cv.paint(cv.shape(cv.at(side, brush(bezier(a, b, c), needle(w, 0.85)))), rgb("#170f16"))
    cv.stroke(side, [(-26, 4), (-8, 0), (12, 1.2), (34, 8)], spindle(0.7, 0.6), rgb("#7c4538"), 0.8)


def _brow(cv, side, expr):
    """Ceja recta: gruesa junto a la nariz, sube hacia fuera y acaba en punta."""
    pts = {"effort": [(-40, 24), (-20, 33), (4, 43), (28, 51), (54, 52)], "closed": [(-42, 36), (-20, 42), (4, 47), (28, 50), (54, 47)]}.get(expr, [(-41, 29.5), (-20, 38), (4, 45.6), (28, 51), (56, 51.5)])
    line = spline(pts, 10)
    width = lambda t: 4.3 * (0.62 + 0.38 * min(t / 0.12, 1)) * (1 - t) ** 0.62 + 0.10
    cv.paint(cv.soft(cv.shape(cv.at(side, brush(line, width))), 0.0009), rgb("#9a6a62"), 0.40)
    cv.paint(cv.soft(cv.shape(cv.at(side, brush(line, width))), 0.00014), rgb("#1c2340"), 0.97)
    cv.paint(cv.soft(cv.shape(cv.at(side, brush(line[3:30] + (0, 1.0), spindle(0.9)))), 0.0003), rgb("#3b4f86"), 0.70)


def _mouth(cv, expr):
    o, mm = np.array([0.0, af.MOUTH_Z]), 0.001
    P = lambda pts, n=8, closed=False: o + spline(np.array(pts, float) * mm, n, closed=closed)
    line = rgb(LINE)
    if expr == "effort":
        outer = P([(-12.5, 2.0), (-6, 4.0), (0, 3.6), (6, 4.0), (12.5, 2.0), (10, -4.4), (0, -6.8), (-10, -4.4)], closed=True)
        m = cv.soft(cv.shape(outer), 0.0002)
        clip = cv.full(m)
        cv.paint(m, rgb("#6a2226"))
        cv.paint(cv.shape(o + np.array([(-14, 6), (14, 6), (11.6, 0.4), (0, -0.4), (-11.6, 0.4)], float) * mm), rgb("#fffaf4"), 1.0, clip)
        cv.paint(cv.shape(o + np.array([(-14, -8), (14, -8), (9.5, -3.4), (0, -4.0), (-9.5, -3.4)], float) * mm), rgb("#f1e4de"), 0.95, clip)
        cv.paint(cv.shape(brush(np.vstack([outer, outer[:1]]), 0.50 * mm)), line)
        return
    seam = P([(-18.6, -0.4), (-15, 0.5), (-8, 0.55), (0, 0.15), (8, 0.55), (15, 0.5), (18.6, -0.4)])
    cv.paint(cv.soft(cv.shape(np.vstack([seam[8:-8], P([(12, -1.0), (6, -3.6), (0, -4.4), (-6, -3.6), (-12, -1.0)])])), 0.0010), rgb("#eba690"), 0.55)
    n = len(seam)
    cv.paint(cv.shape(brush(seam, spindle(0.26 * mm, 0.35))), rgb("#8a4a3e"), 0.95)
    for part, a in ((seam[:int(n * 0.30)], 0), (seam[int(n * 0.70):], 1)):
        cv.paint(cv.shape(brush(part, lambda t, a=a: mm * 0.62 * (max(1 - (t if a == 0 else 1 - t), 0) ** 0.8 * 0.8 + 0.12))), line, 0.95)
    cv.paint(cv.soft(cv.shape(P([(-7, -8.2), (0, -7.4), (7, -8.2), (4.6, -10.4), (0, -11.2), (-4.6, -10.4)], closed=True)), 0.0008), rgb(SHADE), 0.62)


def _lash_patch(cv, expr):
    """Color de las puntas sueltas del rabillo."""
    (x0, x1), (z0, z1) = af.LASH_PATCH
    mid = (x0 + x1) / 2
    for side in (1, -1):
        for a, b, shown in ((x0 - 0.0008, mid, True), (mid, x1 + 0.0008, expr != "closed")):
            cv.paint(cv.shape([(side * a, z0 - 0.0008), (side * b, z0 - 0.0008), (side * b, z1 + 0.0008), (side * a, z1 + 0.0008)]), rgb("#170f16") if shown else cv.skin)


def _neck(cv):
    """Cuello: piel en sombra bajo la mandíbula, con un borde nítido; más abajo lo tapa la bufanda."""
    (z0, z1), W, m = af.NECK_ROWS, af.FACE_X[1] - af.FACE_X[0], af.NECK_PAD
    shade, deep = mix(cv.skin, rgb("#c87f6c"), 0.62), mix(cv.skin, rgb("#a65f58"), 0.70)
    edge = mix(cv.skin, rgb(SHADE), 0.40)
    for part in (0, 1):
        xa, xb = af.FACE_X[0] + W * 0.5 * part, af.FACE_X[0] + W * 0.5 * (part + 1)

        def base(x, z, part=part, xa=xa):
            phi, v = np.broadcast_arrays(np.abs(((x - xa) / (W * 0.5) - m * 0.5) / (1 - m) * 180), 0.5 * part + ((z - z0) / (z1 - z0) - m) / (1 - 2 * m) * 0.5)
            col = mix(cv.skin, shade, (smooth(0.545, 0.575, v + 0.05 * np.cos(np.radians(phi) * 2.0)) * 0.92)[..., None])
            col = mix(col, deep, (smooth(0.74, 0.90, v) * 0.55)[..., None])
            col = mix(col, edge, (smooth(0.984, 0.999, v) * smooth(100, 84, phi))[..., None])
            return mix(col, deep, (smooth(100, 150, phi) * 0.70)[..., None]).astype(np.float32)

        cv.paint(cv.shape([(xa, z0 - 0.0010), (xb, z0 - 0.0010), (xb, z1 + 0.0010), (xa, z1 + 0.0010)]), base)


def cell(expr, colors, facing, shadow=None, size=af.CELL, ss=af.SUPER):
    cv = af.Face([SKIN, *colors[1:]], size, ss)
    _skin(cv, facing)
    if shadow is not None:
        cv.paint(pt.Patch(0, 0, shadow(cv)), rgb("#d98f7c"), 0.62)
    effort = expr == "effort"
    for side in (1, -1):
        if expr == "closed":
            _closed_eye(cv, side)
        else:
            low = _open_eye(cv, side, af.EFFORT_TOP if effort else af.LID_TOP, af.EFFORT_LOW if effort else af.LID_LOW, 0.7 if effort else 1.0)
            _lower_lid(cv, side, low)
            drop = np.array([(0, -7.6 * np.sin(np.pi * k / 12) ** 0.7) for k in range(13)]) if effort else 0.0
            _lashes(cv, side, np.array(af.LASH_LOW) + drop, np.array(af.LASH_TOP) + drop)
        _brow(cv, side, expr)
    _mouth(cv, expr)
    _lash_patch(cv, expr)
    af._ear(cv, ("#7c4538", "#efb096", "#cf8570"))
    _neck(cv)
    return cv.result(cv.skin)
