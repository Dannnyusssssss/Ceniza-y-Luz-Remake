"""Caras de los vecinos (Ilse, Teo y Mara): herramientas comunes para dar a cada uno sus medidas, sus rasgos y el nacimiento del pelo.

La construcción es la de los gemelos (`alba_head.py`, `alba_face.py`). Aquí la celda de la cara llega más arriba, para que quepa la
frente entera: el pelo nace pintado en la piel y los mechones de malla salen de esas mismas raíces. Cada vecino trae sus tablas (`HEAD`,
`FACE`), su `LOOK` (colores y trazos) y su `Hairline`. Mismo contrato que las demás: neutra, ojos cerrados, esfuerzo, neutra.
"""

import contextlib

import numpy as np
from mathutils import Vector

import alba_face as af
import alba_head as ah
import oren_face
import paint as pt
from paint import bezier, brush, mix, needle, rgb, smooth, spindle, spline

U = 0.00060
# Reparto de la celda: cara, frente algo comprimida y, arriba, la banda del cuello.
LAYOUT = {"FACE_Z": (1.4300, 1.6500), "FOREHEAD_Z": 1.6235, "NECK_ROWS": (1.6265, 1.6485)}
KNEE_Z, TOP_Z = 1.5850, 1.6520
_ZS = np.array([1.4300, 1.4400, KNEE_Z, TOP_Z, 1.7000])
_TS = np.array([LAYOUT["FACE_Z"][0] + 0.0016, 1.4400, KNEE_Z, LAYOUT["FOREHEAD_Z"], LAYOUT["FOREHEAD_Z"]])


def tex_z(z):
    """Altura en la cabeza -> altura en la textura."""
    q = np.interp(z, _ZS, _TS)
    return float(q) if np.ndim(z) == 0 else q


# ---------------------------------------------------------------------------
# Medidas
# ---------------------------------------------------------------------------

def widen(table, k, col=1):
    """Tabla con la columna `col` multiplicada por `k` [(altura, factor)]; la altura es la última o la primera columna."""
    zs, ks = zip(*k)
    out = []
    for row in table:
        z = row[2] if len(row) == 3 else row[0]
        q = list(row)
        q[col if len(row) == 2 else 0] *= float(np.interp(z, zs, ks))
        out.append(tuple(q))
    return out


def eye(base, wide, tall, tilt=0.0, thick=1.0, top=1.0, low=1.0):
    """Tablas del ojo a partir de las de Oren (pequeño) o Alba (grande): ancho, alto, caída del rabillo (`tilt` > 0 lo sube), alto del
    párpado de arriba y del de abajo por separado, y grosor de la línea de pestañas."""
    src = oren_face.FACE if base == "oren" else {k: getattr(af, k) for k in ("LID_TOP", "LID_LOW", "EFFORT_TOP", "EFFORT_LOW", "LASH_LOW", "LASH_TOP")}
    f = lambda u, v: (u * wide, v * tall * (top if v > 0 else low) + tilt * u)
    out = {k: [f(*q) for q in src[k]] for k in ("LID_TOP", "LID_LOW", "EFFORT_TOP", "EFFORT_LOW", "LASH_LOW", "LASH_TOP")}
    out["LASH_TOP"] = [tuple(np.array(a) + (np.array(b) - np.array(a)) * thick) for a, b in zip(out["LASH_LOW"], out["LASH_TOP"])]
    out.update(LASH_EDGE=[], LASH_TUFTS=[])
    return out


@contextlib.contextmanager
def in_use(head, face):
    """Pone las medidas de un vecino en la construcción común mientras dura el bloque."""
    before = af.use(**LAYOUT, **face)
    old = ah.use(tex_z=tex_z, **head)
    depth = {k: getattr(ah._Eye, k) for k in ("RIM_TOP", "RIM_LOW", "BOWL")}       # ojo más pequeño: globo menos hundido, o la luz lo parte en dos
    ah._Eye.RIM_TOP, ah._Eye.RIM_LOW, ah._Eye.BOWL = 0.0013, 0.0004, 0.0012
    try:
        yield
    finally:
        for k, v in depth.items():
            setattr(ah._Eye, k, v)
        af.use(**before)
        ah.use(**old)


# ---------------------------------------------------------------------------
# Nacimiento del pelo
# ---------------------------------------------------------------------------

class Hairline:
    """Línea del pelo en la piel: puntos (x de la textura, altura) del centro de la frente a la oreja, y hacia dónde crece en cada uno
    (grados: 90 hacia arriba, 0 hacia fuera). La usan la pintura y los mechones."""

    def __init__(self, pts, grow):
        self.p = spline(pts, 14)
        g = np.interp(np.linspace(0, len(pts) - 1, len(self.p)), np.arange(len(grow)), grow)
        self.d = np.stack([np.cos(np.radians(g)), np.sin(np.radians(g))], 1)

    def at(self, s, inward=0.0):
        """(x, z) en la fracción `s`, `inward` metros pelo adentro; y la dirección."""
        i = np.clip(s, 0, 1) * (len(self.p) - 1)
        k = np.arange(len(self.p))
        q = np.array([np.interp(i, k, self.p[:, c]) for c in (0, 1)])
        d = np.array([np.interp(i, k, self.d[:, c]) for c in (0, 1)])
        d /= np.linalg.norm(d)
        return q + d * inward, d

    def spot(self, s, side, off=0.0, inward=0.0):
        """Punto en el espacio, a `off` de la piel."""
        (x, z), _d = self.at(s, inward)
        p = ah.skin_point(ah.phi_at(side * max(x, 0.0), z), z)
        n = (p - Vector((0, 0.022, 1.555))).normalized()
        return p + n * off

    def paint(self, cv, dark, mid, light, shade, wisps=46, n=300, length=(0.007, 0.014), under=0.0035, deep=0.0):
        """Sombra en la piel, fondo oscuro que entra poco a poco, raíces finas y pelusa suelta en el borde."""
        T = lambda q: np.stack([np.asarray(q)[:, 0], tex_z(np.asarray(q)[:, 1])], 1)
        end = self.p[-1]
        for side in (1, -1):
            flip = np.array([side, 1.0])

            def region(inward):
                edge = self.p + self.d * inward
                return T(np.vstack([edge, [(0.0915, end[1] + inward)], [(0.0915, 1.700)], [(-0.0005, 1.700)]])) * flip

            cv.paint(cv.soft(cv.shape(region(-0.0010)), 0.0034), shade, 0.42)
            cv.paint(cv.soft(cv.shape(region(under)), 0.0016), dark, 0.96)
            cv.paint(cv.soft(cv.shape(region(under + 0.004)), 0.0010), dark, 1.0)
            for k in range(n + wisps):
                loose = k >= n
                s = cv.rng.random()
                start = -cv.rng.uniform(0.0012, 0.0042) if loose else cv.rng.uniform(-0.0022, 0.0050)
                if deep and not loose and k % 3 == 0:                      # mechas pelo adentro, donde el pelo es corto y se ve el fondo
                    start = 0.004 + deep * cv.rng.random()
                q, d = self.at(s, start)
                turn = np.radians(cv.rng.normal(0, 13 if loose else 7))
                d = np.array([d[0] * np.cos(turn) - d[1] * np.sin(turn), d[0] * np.sin(turn) + d[1] * np.cos(turn)])
                ln = cv.rng.uniform(0.0045, 0.0085) if loose else cv.rng.uniform(*length)
                nn = np.array([-d[1], d[0]]) * ln * cv.rng.uniform(-0.09, 0.09)
                line = np.stack([q, q + d * ln * 0.5 + nn, q + d * ln])
                if line[:, 0].min() < -0.004:
                    continue
                half = cv.rng.uniform(0.00012, 0.00018) if loose else cv.rng.uniform(0.00022, 0.00046)
                tone = mix(dark, mid, cv.rng.uniform(0.0, 1.0)) if k % 5 else light
                cv.paint(cv.shape(T(brush(spline(line, 5), spindle(half, 0.65))) * flip), tone, cv.rng.uniform(0.40, 0.62) if loose else cv.rng.uniform(0.72, 0.95))


def hair_shadow(outlines, drop=(-0.0020, -0.0060), sigma=0.0026):
    """Sombra de los mechones sobre la frente (siluetas vistas de frente, corridas según la luz)."""
    polys = []
    for o in outlines:
        q = np.array([(p.x, p.z) for p in o if p.y < 0.010])
        if len(q) > 2:
            polys.append(np.stack([ah.front_to_tex(q[:, 0] + drop[0], 1.575), tex_z(q[:, 1] + drop[1])], 1))

    def mask(cv):
        acc = np.zeros((cv.h, cv.w), np.float32)
        for q in polys:
            m = cv.shape(q)
            acc[m.rows, m.cols] = np.maximum(acc[m.rows, m.cols], m.a)
        return np.clip(pt.blur_array(acc, sigma * cv.kx), 0, 1)

    return mask


# ---------------------------------------------------------------------------
# Pintura
# ---------------------------------------------------------------------------

def _turned(cv, facing):
    """Cuánto mira la piel hacia la luz, en todo el lienzo."""
    x, z = cv.grid(cv.everywhere())
    xs, zs, values = facing
    fx = np.clip(np.interp(np.abs(x[0]), xs, np.arange(len(xs))), 0, len(xs) - 1.001)
    fz = np.clip(np.interp(z[:, 0], zs, np.arange(len(zs))), 0, len(zs) - 1.001)
    j, i = fx.astype(int), fz.astype(int)
    tx, tz = (fx - j)[None, :], (fz - i)[:, None]
    row = lambda k: values[k][:, j] * (1 - tx) + values[k][:, j + 1] * tx
    return pt.blur_array((row(i) * (1 - tz) + row(i + 1) * tz).astype(np.float32), 0.0016 * cv.kx)


def _skin(cv, L, facing):
    """Piel: sombra donde la cara gira, mejillas y luz del pómulo."""
    cv.paint(cv.everywhere(), cv.skin)
    f = _turned(cv, facing)
    cv.paint(pt.Patch(0, 0, smooth(0.42, -0.06, f).astype(np.float32)), rgb(L["shade"]), L.get("shade_op", 0.46))
    for side in (1, -1):
        (u, v, rx, rz, op) = L["cheek"]
        q = cv.at(side, [(u, v)])[0]
        cv.paint(cv.glow(q[0], q[1], rx, rz, 0.12 * side, 1.5), rgb(L["blush"]), op)
        (u, v, rx, rz, op) = L["bone"]
        q = cv.at(side, [(u, v)])[0]
        cv.paint(cv.glow(q[0], q[1], rx, rz, 0.22 * side, 1.4), rgb(L["lite"]), op)


def _nose(cv, L):
    """Nariz: plano de sombra, base, punta con luz, aletas y orificios. `nose` = (ancho, alto, fuerza del puente, fuerza del rubor)."""
    kx, ky, bridge, warm = L["nose"]
    n = np.array([0.0, af.NOSE_Z])
    P = lambda pts, m=8, closed=False: n + spline(np.array(pts, float) * (0.001 * kx, 0.001 * ky), m, closed=closed)
    S, line = rgb(L["shade"]), rgb(L["line"])
    cv.paint(cv.glow(0, af.NOSE_Z + 0.004 * ky, 0.0120 * kx, 0.0085 * ky, 0, 1.4), rgb(L["blush"]), warm)
    cv.paint(cv.soft(cv.shape(P([(2.8, 32), (5.6, 20), (8.2, 9), (12.6, 3), (12.0, -3), (6.5, -4.6), (3.4, 0), (4.2, 10), (2.8, 22)], closed=True)), 0.0010), S, 0.70 * bridge)
    cv.paint(cv.soft(cv.shape(P([(-3.0, 28), (-5.4, 18), (-8.2, 8), (-12.6, 3), (-11.6, -2), (-9.4, 4), (-6.2, 12), (-4.2, 23)], closed=True)), 0.0008), S, 0.42 * bridge)
    cv.paint(cv.soft(cv.shape(P([(-9, -2.0), (0, -4.4), (9, -2.0), (6, -6.8), (0, -8.0), (-6, -6.8)], closed=True)), 0.0008), S, 0.66)
    cv.paint(cv.soft(cv.ellipse(-0.0018 * kx, af.NOSE_Z + 0.0060 * ky, 0.0024 * kx, 0.0030 * ky, 0.3), 0.0007), rgb(L["lite"]), 0.80)
    cv.paint(cv.soft(cv.shape(brush(P([(-2.2, 14), (-1.8, 21), (-1.2, 28)]), spindle(0.0010))), 0.0006), rgb(L["lite"]), 0.55 * bridge)
    for sx in (1, -1):
        cv.paint(cv.shape(brush(P([(sx * 13.2, 5.0), (sx * 14.6, 1.4), (sx * 12.8, -2.2), (sx * 9.8, -1.8)]), spindle(L.get("ala", 0.00052)))), line, 0.85)
        cv.paint(cv.shape(brush(P([(sx * 8.6, -2.4), (sx * 5.6, -4.0), (sx * 3.0, -3.0)]), spindle(0.00074))), line, 0.88)


def _eye(cv, L, side, top, low, lid=1.0):
    """Ojo abierto: blanco cálido, iris con fibras, pupila, sombra del párpado y dos brillos."""
    top_l, low_l = spline(top, 10), spline(low, 10)
    if top is af.EFFORT_TOP:
        cv.paint(cv.soft(cv.shape(cv.at(side, np.vstack([spline(af.LID_TOP, 8), spline(af.LID_LOW, 8)]))), 0.0005), rgb(L.get("lid", L["shade"])), 0.24)
    ball = cv.soft(cv.shape(cv.at(side, np.vstack([top_l + (0, 1.5), low_l[1:-1]]))), 0.00016)
    clip = cv.full(ball)
    lo, hi = low_l[:, 1].min(), top_l[:, 1].max()
    ts, cs = [lo, lo * 0.3, hi * 0.35, hi], np.stack([rgb(q) for q in L["white"]])
    cv.paint(ball, lambda x, z: np.stack([np.interp(np.broadcast_to((z - af.EYE_Z) / U, (z.shape[0], x.shape[1])), ts, cs[:, k]) for k in range(3)], -1))
    for u, op in ((top_l[0, 0] + 2, 0.55), (top_l[-1, 0] - 2, 0.42)):
        q = cv.at(side, [(u, (lo + hi) * 0.4)])[0]
        cv.paint(cv.glow(q[0], q[1], 7 * U, 10 * U), rgb(L["corner"]), op, clip)
    c, R = cv.at(side, [(0, 0)])[0], af.IRIS_R * U
    disc = cv.soft(cv.ellipse(c[0], c[1], R, R * 1.06, n=110), 0.00016)
    iris = cv.full(disc) * clip
    cv.paint(cv.soft(cv.ellipse(c[0], c[1], R * 1.07, R * 1.12, n=90), 0.0008), rgb(L["corner"]), 0.45, clip)
    vs, col = [s[0] for s in L["iris"]], np.stack([rgb(s[1]) for s in L["iris"]])
    ring = rgb(L["ring"])

    def tone(x, z):
        u, v = np.broadcast_arrays((x - c[0]) / R, (z - c[1]) / R)
        base = np.stack([np.interp(v + 0.12 * u * u, vs, col[:, k]) for k in range(3)], -1)
        return mix(base, ring, (smooth(0.78, 0.97, np.sqrt(u * u + (v / 1.06) ** 2)) * 0.92)[..., None]).astype(np.float32)

    cv.paint(disc, tone, 1.0, clip)
    S = lambda pts: cv.seen(side, pts)
    for k in range(56):
        a = 2 * np.pi * (k + cv.rng.uniform(-0.4, 0.4)) / 56
        line = np.array([(np.cos(a) * r * af.IRIS_R, np.sin(a) * r * af.IRIS_R) for r in np.linspace(cv.rng.uniform(0.42, 0.52), cv.rng.uniform(0.66, 0.90), 4)])
        down = np.sin(a) < 0.1
        cv.paint(cv.shape(S(brush(line, spindle(cv.rng.uniform(0.25, 0.6))))), rgb(L["fiber"]) if down else ring, 0.26, iris)
    k = af.IRIS_R
    cv.paint(cv.soft(cv.shape(S(spline(np.array([(-0.50, -0.42), (0, -0.56), (0.50, -0.42), (0.34, -0.80), (0, -0.92), (-0.34, -0.80)]) * k, 8, closed=True))), 0.0008), rgb(L["fiber"]), 0.42, iris)
    p = S([(0, 0.4)])[0]
    cv.paint(cv.soft(cv.ellipse(p[0], p[1], 0.52 * k * U, 0.56 * k * U), 0.0010), ring, 0.60, iris)
    cv.paint(cv.soft(cv.ellipse(p[0], p[1], 0.37 * k * U, 0.41 * k * U), 0.00028), rgb("#120a10"), 0.97, iris)
    over = np.vstack([top_l + (0, 9), (top_l + (0, -L.get("lid_shadow", 4.6) * lid))[::-1]])
    cv.paint(cv.soft(cv.shape(cv.at(side, over)), 0.0008), rgb(L["ink"]), 0.58, clip)
    for u, v, rx, ry, op in ((-0.38, 0.34, 0.22, 0.20, 1.0), (0.42, -0.40, 0.11, 0.10, 0.85)):
        q = S([(u * k, v * k)])[0]
        cv.paint(cv.soft(cv.ellipse(q[0], q[1], rx * k * U, ry * k * U), 0.00012), rgb("#fffdf8"), op, clip)
    return low_l


def _lids(cv, L, side, low, top, low_l):
    """Línea de pestañas, puntas del rabillo (si las lleva), pliegue del párpado, borde de abajo y ojera."""
    ink, S, line = rgb(L["ink"]), rgb(L["shade"]), rgb(L["line"])
    lo, hi = spline(low, 10), spline(top, 10)
    shape = np.vstack([lo + (0, -0.6), hi[::-1]])
    cv.paint(cv.soft(cv.shape(cv.at(side, shape)), 0.0009), S, 0.55)
    for a, b, c, w in L.get("tips", ()):
        cv.paint(cv.shape(cv.at(side, brush(bezier(a, b, c, n=14), needle(w, 0.9)))), ink, 0.97)
    cv.paint(cv.soft(cv.shape(cv.at(side, shape)), 0.00014), ink)
    rise, drop, deep, half = L["fold"]                                       # separación, caída hacia fuera, sombra y grosor
    m = len(top) - 2
    fold = spline(np.array(top[1:-1]) + (0, rise) + np.stack([np.linspace(0, 2, m), rise * 0.35 * np.sin(np.linspace(0, np.pi, m)) - drop * np.linspace(0, 1, m) ** 2], 1), 8)
    cv.paint(cv.soft(cv.shape(np.vstack([cv.at(side, hi[10:-10]), cv.at(side, fold[::-1])])), 0.0008), rgb(L.get("lid", L["shade"])), deep)
    cv.paint(cv.shape(cv.at(side, brush(fold, spindle(half, 0.55)))), line, 0.82)
    n = len(low_l)
    cv.paint(cv.soft(cv.shape(cv.at(side, brush(low_l[int(n * 0.03):int(n * 0.84):4] + (0, -0.4), spindle(L.get("lower", 0.80), 0.5)))), 0.00012), line, 0.80)
    for a, b, c, w in L.get("low_tips", ()):
        cv.paint(cv.shape(cv.at(side, brush(bezier(a, b, c), needle(w, 0.75)))), ink, 0.85)


def _closed(cv, L, side):
    """Ojo cerrado: `closed` = puntos de la línea; con las mismas puntas."""
    lid = np.vstack([spline(af.LID_TOP, 8), spline(af.LID_LOW, 8)])                 # el globo es cóncavo y recibe más luz: se compensa
    cv.paint(cv.soft(cv.shape(cv.at(side, lid)), 0.0005), rgb(L.get("lid", L["shade"])), 0.24)
    line = spline(L["closed"], 10)
    w = L.get("closed_w", 1.7)
    width = lambda t: 0.9 + w * np.sin(np.pi * min(max(t, 0), 1)) ** 0.7
    cv.paint(cv.soft(cv.shape(cv.at(side, brush(line, width))), 0.0009), rgb(L["shade"]), 0.55)
    cv.paint(cv.shape(cv.at(side, brush(line, width))), rgb(L["ink"]))
    for a, b, c, w in L.get("closed_tips", ()):
        cv.paint(cv.shape(cv.at(side, brush(bezier(a, b, c), needle(w, 0.85)))), rgb(L["ink"]))
    cv.stroke(side, line[::10] * (0.88, 1.0) + (1, L["fold"][0] + 8), spindle(0.60, 0.6), rgb(L["line"]), 0.65)


def _brow(cv, L, side, expr):
    """Ceja por pelos: `brow` = puntos por expresión, semigrosor, cuántos pelos, su largo y cuánto se despeinan."""
    B = L["brow"]
    line = spline(B.get(expr, B["neutral"]), 10)
    half, hairs, long_, wild = B["half"], B["hairs"], B["long"], B["wild"]
    col, warm = rgb(B["color"]), rgb(B["light"])
    width = lambda t: half * (B.get("start", 0.60) + (1 - B.get("start", 0.60)) * min(t / 0.18, 1)) * (1 - t) ** B.get("taper", 0.50) + 0.10
    body = cv.shape(cv.at(side, brush(line, width)))
    cv.paint(cv.soft(body, 0.0012), rgb(L["shade"]), 0.42)
    cv.paint(cv.soft(body, 0.00034), col, B.get("fill", 0.85))
    n = len(line)
    for k in range(hairs):
        t = (k + 0.5) / hairs
        i = min(int(t * (n - 2)), n - 2)
        d = line[i + 1] - line[i]
        d = d / np.linalg.norm(d)
        up = np.array((-d[1], d[0]))
        if up[1] < 0:
            up = -up
        w, s = width(t), (1 if k % 3 else -1)
        a = line[i] + up * (w * (0.50 * s - 0.1))
        ln = long_ * (1 + 0.35 * np.sin(k * 2.3))
        lift = wild * (1.35 - t)
        cv.paint(cv.shape(cv.at(side, brush(bezier(a, a + d * ln * 0.5 + up * (s * 0.5 * lift), a + d * ln + up * (s * lift + 0.3)), needle(B.get("hair", 0.9), 0.8)))), col if k % 3 else warm, 0.90)


def _mouth(cv, L, expr):
    """Boca: `mouth` = semiancho y altos de los dos labios (mm), cuánto suben las comisuras, colores y arco de Cupido."""
    M = L["mouth"]
    o, mm = np.array([0.0, af.MOUTH_Z]), 0.001
    w, up, dn, lift = M["wide"], M["top"], M["low"], M["lift"]
    P = lambda pts, n=8, closed=False: o + spline(np.array(pts, float) * mm, n, closed=closed)
    line, tone = rgb(L["line"]), rgb(M["color"])
    if expr == "effort":
        outer = P([(-w * 0.90, 2.4), (-w * 0.42, 3.8), (0, 3.4), (w * 0.42, 3.8), (w * 0.90, 2.4), (w * 0.66, -4.8), (0, -7.4), (-w * 0.66, -4.8)], closed=True)
        rim = P([(-w * 0.98, 2.4), (-w * 0.40, 3.9 + up), (0, 3.2 + up * 0.7), (w * 0.40, 3.9 + up), (w * 0.98, 2.4), (w * 0.72, -5.0 - dn * 0.5), (0, -7.6 - dn * 0.7), (-w * 0.72, -5.0 - dn * 0.5)], closed=True)
        cv.paint(cv.soft(cv.shape(rim), 0.0006), tone, M["op"])
        m = cv.soft(cv.shape(outer), 0.0002)
        clip = cv.full(m)
        cv.paint(m, rgb("#5a1f1c"))
        cv.paint(cv.shape(o + np.array([(-w, 6), (w, 6), (w * 0.78, 0.6), (0, -0.4), (-w * 0.78, 0.6)], float) * mm), rgb("#fff5ea"), 1.0, clip)
        cv.paint(cv.soft(cv.ellipse(0, af.MOUTH_Z - 6.8 * mm, w * 0.46 * mm, 3.0 * mm), 0.0004), rgb("#cf6a62"), 1.0, clip)
        cv.paint(cv.shape(brush(np.vstack([outer, outer[:1]]), 0.42 * mm)), line)
        return
    lift = lift + (0.7 if expr == "closed" else 0.0)
    seam = P([(-w, lift), (-w * 0.74, 0.2 + lift * 0.15), (-w * 0.36, -0.35), (0, -0.95), (w * 0.36, -0.35), (w * 0.74, 0.2 + lift * 0.15), (w, lift)])
    bow = P([(-w * 0.86, lift * 0.7), (-w * 0.44, up * 0.86), (-w * 0.17, up), (0, up * 0.74), (w * 0.17, up), (w * 0.44, up * 0.86), (w * 0.86, lift * 0.7)])
    low = P([(w * 0.80, -0.2), (w * 0.48, -dn * 0.80), (0, -dn - 0.6), (-w * 0.48, -dn * 0.80), (-w * 0.80, -0.2)])
    cv.paint(cv.soft(cv.shape(np.vstack([bow, seam[::-1]])), 0.0005), mix(tone, rgb(L["line"]), 0.24), M["op"])
    cv.paint(cv.soft(cv.shape(np.vstack([seam[6:-6], low])), 0.0007), tone, M["op"])
    cv.paint(cv.soft(cv.ellipse(-0.0010, af.MOUTH_Z - dn * 0.62 * mm, w * 0.27 * mm, 0.16 * dn * mm), 0.0005), rgb(M["shine"]), M.get("gloss", 0.65))
    cv.paint(cv.shape(brush(seam, spindle(M.get("seam", 0.52) * mm, 0.45))), line, 0.95)
    for sx in (1, -1):
        q = o + np.array((sx * (w + 0.6), lift * 0.8)) * mm
        cv.paint(cv.glow(q[0], q[1], 0.0034, 0.0030), rgb(L["shade"]), 0.55)
    y = -dn - 3.4
    cv.paint(cv.soft(cv.shape(brush(P([(-w * 0.42, y + 0.8), (0, y), (w * 0.42, y + 0.8)]), spindle(1.0 * mm))), 0.0007), rgb(L["shade"]), 0.55)


def _neck(cv, L):
    """Cuello: la sombra de la mandíbula con borde nítido, en el tono de su propia piel."""
    (z0, z1), W, m = af.NECK_ROWS, af.FACE_X[1] - af.FACE_X[0], af.NECK_PAD
    shade, deep, edge = mix(cv.skin, rgb(L["neck"][0]), 0.55), mix(cv.skin, rgb(L["neck"][1]), 0.60), mix(cv.skin, rgb(L["shade"]), 0.42)
    for part in (0, 1):
        xa, xb = af.FACE_X[0] + W * 0.5 * part, af.FACE_X[0] + W * 0.5 * (part + 1)

        def base(x, z, part=part, xa=xa):
            phi, v = np.broadcast_arrays(np.abs(((x - xa) / (W * 0.5) - m * 0.5) / (1 - m) * 180), 0.5 * part + ((z - z0) / (z1 - z0) - m) / (1 - 2 * m) * 0.5)
            col = mix(cv.skin, shade, (smooth(0.575, 0.605, v + 0.05 * np.cos(np.radians(phi) * 2.0)) * 0.88)[..., None])
            col = mix(col, deep, (smooth(0.76, 0.92, v) * 0.52)[..., None])
            col = mix(col, edge, (smooth(0.984, 0.999, v) * smooth(100, 84, phi))[..., None])
            return mix(col, shade, (smooth(100, 150, phi) * 0.70)[..., None]).astype(np.float32)

        cv.paint(cv.shape([(xa, z0 - 0.0010), (xb, z0 - 0.0010), (xb, z1 + 0.0010), (xa, z1 + 0.0010)]), base)


def cell_for(L, hairline):
    """Función que pinta una expresión con el aspecto `L`."""

    def cell(expr, colors, facing, shadow=None, size=af.CELL, ss=af.SUPER):
        cv = af.Face(colors, size, ss)
        _skin(cv, L, facing)
        if shadow is not None:
            cv.paint(pt.Patch(0, 0, shadow(cv)), rgb(L["shade"]), L.get("shadow_op", 0.60))
        if "marks" in L:
            L["marks"](cv, L, expr)
        _nose(cv, L)
        effort = expr == "effort"
        for side in (1, -1):
            if expr == "closed":
                _closed(cv, L, side)
            else:
                low = _eye(cv, L, side, af.EFFORT_TOP if effort else af.LID_TOP, af.EFFORT_LOW if effort else af.LID_LOW, 0.7 if effort else 1.0)
                fall = max(q[1] for q in af.LID_TOP) - max(q[1] for q in af.EFFORT_TOP)
                drop = np.array([(0, -fall * np.sin(np.pi * k / 12) ** 0.7) for k in range(13)]) if effort else 0.0
                _lids(cv, L, side, np.array(af.LASH_LOW) + drop, np.array(af.LASH_TOP) + drop, low)
            _brow(cv, L, side, expr)
        _mouth(cv, L, expr)
        hairline.paint(cv, *(rgb(q) for q in L["hair"]), rgb(L["shade"]), **L.get("roots", {}))
        if "over" in L:
            L["over"](cv, L, expr)
        af._ear(cv, L["ear"])
        _neck(cv, L)
        return cv.result(cv.skin)

    return cell


def crease(cv, side, pts, half, color, op, soft=0.0):
    """Arruga o pliegue fino en unidades del ojo."""
    m = cv.shape(cv.at(side, brush(spline(pts, 8), spindle(half, 0.7))))
    cv.paint(cv.soft(m, soft) if soft else m, rgb(color), op)
