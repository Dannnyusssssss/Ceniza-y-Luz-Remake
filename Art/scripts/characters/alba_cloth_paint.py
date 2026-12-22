"""Textura del cuerpo de Alba (T_Alba_Body): cada prenda tiene su recorte y se pinta en sus propias medidas.

Negro ciruela con pliegues y brillos fríos, bajos que se encienden de vino a carmesí, forros carmesí, segunda capa
púrpura, bordado de rosas en oro y metales con su degradado. La malla (`alba_outfit.py`) usa el mismo reparto (`ATLAS`),
así que el dibujo sigue los bordes y las costuras de cada pieza.
"""

import math

import numpy as np

import alba_hair_paint as hp
import paint as pt
from atlas import Atlas
from paint import bezier, brush, mix, needle, rgb, smooth, spindle, spline

SIZE = 2048
# nombre: (ancho m, alto m, densidad)
CHARTS = {
    "torso": (0.36, 0.36, 1.05), "corset": (0.36, 0.20, 1.55), "boot": (0.34, 0.72, 1.05), "thigh": (0.42, 0.26, 0.60), "arm": (0.22, 0.36, 1.25), "hand": (0.24, 0.19, 1.25),
    "cap1": (0.30, 0.10, 1.60), "cap2": (0.30, 0.13, 1.40), "petal": (0.27, 0.27, 1.75), "petal_in": (0.25, 0.32, 1.45), "lining": (0.27, 0.27, 1.10), "under": (0.20, 0.28, 1.10),
    "cape": (0.33, 0.60, 1.15), "cape_in": (0.33, 0.60, 0.80), "bracer": (0.17, 0.15, 1.80), "knee": (0.12, 0.15, 1.70), "sole": (0.10, 0.10, 0.80), "belt": (0.40, 0.036, 1.60),
    "gold": (0.05, 0.12, 1.60), "gem": (0.05, 0.05, 1.80), "rose_v": (0.09, 0.10, 1.50), "rose_r": (0.09, 0.10, 1.20), "leaf": (0.09, 0.14, 1.20), "ribbon": (0.05, 0.30, 1.20), "leather": (0.08, 0.08, 1.0),
}
ATLAS = Atlas(SIZE, CHARTS)
CORSET_SEAMS = (0.075, 0.20, 0.33, 0.47, 0.62, 0.79)          # costuras del corsé (0 delante, 1 espalda)
RNG = 7

INK = "#0d0512"
BLACK = [(0.0, "#130818"), (0.35, "#22122a"), (0.70, "#33203c"), (1.0, "#4a3055")]
COLD = "#8f6d9e"           # brillo frío del negro
EMBER = "#a3163f"          # luz carmesí rebotada
GOLD = [(0.0, "#6b3d14"), (0.35, "#b57c2c"), (0.62, "#e2b155"), (0.85, "#fbe3a0"), (1.0, "#fffbe6")]


def grad(stops, t):
    ts, cs = [s[0] for s in stops], np.stack([rgb(s[1]) for s in stops])
    return np.stack([np.interp(t, ts, cs[:, k]) for k in range(3)], axis=-1).astype(np.float32)


class Chart:
    """Recorte de una pieza. Puntos en (a, b) de 0 a 1; grosores en milímetros reales."""

    def __init__(self, cv, name, rng):
        self.cv, self.rng = cv, rng
        self.x, self.y, self.w, self.h = ATLAS.rects[name]
        self.wm, self.hm = CHARTS[name][:2]
        self.k = self.w / self.wm / 1000.0                      # píxeles por milímetro
        x0, x1, y0, y1 = self.x - 5, self.x + self.w + 5, self.y - 5, self.y + self.h + 5
        self.area = cv.shape([(x0, y0), (x1, y0), (x1, y1), (x0, y1)])
        self.clip = lambda X, Y: ((X >= x0) & (X <= x1) & (Y >= y0) & (Y <= y1)).astype(np.float32)
        self.aspect = self.wm / self.hm

    def px(self, ab):
        q = np.atleast_2d(np.asarray(ab, float))
        return np.stack([self.x + q[:, 0] * self.w, self.y + q[:, 1] * self.h], axis=1)

    def fill(self, fn, opacity=1.0):
        def color(X, Y):
            a, b = np.broadcast_arrays((X - self.x) / self.w, (Y - self.y) / self.h)
            return fn(a, b)
        self.cv.paint(self.area, color, opacity)

    def tint(self, fn, color, opacity=1.0):
        """Mancha de color con máscara `fn(a, b)`."""
        def mask(X, Y):
            a, b = np.broadcast_arrays((X - self.x) / self.w, (Y - self.y) / self.h)
            return np.clip(fn(a, b), 0, 1).astype(np.float32)
        self.cv.paint(self.area, rgb(color), opacity, mask)

    def poly(self, ab, color, opacity=1.0, soft=0.0):
        m = self.cv.shape(self.px(ab))
        if soft:
            m = self.cv.soft(m, soft * self.k)
        self.cv.paint(m, rgb(color) if isinstance(color, str) else color, opacity, self.clip)

    def line(self, pts, half, color, opacity=1.0, soft=0.0, n=10, raw=False, shift=0.0):
        """Trazo suave por unos puntos (a, b). `half`: semigrosor en mm (número o función de t); `shift`: mm hacia un lado."""
        q = np.asarray(pts, float) if raw else self.px(pts)
        q = q if len(q) > 24 else spline(q, n)
        if shift:
            d = np.gradient(q, axis=0)
            d /= np.maximum(np.linalg.norm(d, axis=1, keepdims=True), 1e-9)
            q = q + np.stack([-d[:, 1], d[:, 0]], axis=1) * shift * self.k
        w = (lambda t: half(t) * self.k) if callable(half) else half * self.k
        m = self.cv.shape(brush(q, w))
        if soft:
            m = self.cv.soft(m, soft * self.k)
        self.cv.paint(m, rgb(color) if isinstance(color, str) else color, opacity, self.clip)

    # Recursos de dibujo ---------------------------------------------------------------------------
    def fold(self, pts, width, depth=0.55, lit=0.30, light=COLD, dark=INK, side=1):
        """Pliegue: valle oscuro difuso y cresta clara a un lado."""
        self.line(pts, spindle(width, 0.7), dark, depth, soft=width * 0.42)
        self.line(pts, spindle(width * 0.22, 0.7), dark, depth * 0.9, soft=0.25)
        self.line(pts, spindle(width * 0.55, 0.8), light, lit, soft=width * 0.28, shift=side * width * 1.05)

    def sheen(self, pts, width, color=COLD, op=0.75):
        """Brillo de satén o cuero: núcleo nítido y halo."""
        self.line(pts, spindle(width * 2.4, 0.8), color, op * 0.34, soft=width * 1.1)
        self.line(pts, spindle(width, 0.75), color, op, soft=width * 0.10 + 0.12)

    def seam(self, pts, dark=INK, light=COLD, op=0.9, stitch=False):
        self.line(pts, 0.42, dark, op)
        self.line(pts, 0.28, light, 0.45, shift=0.75)
        if stitch:
            q = spline(self.px(pts), 24)
            s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))])
            step = 3.4 * self.k
            for t in np.arange(step, s[-1] - step, step * 1.7):
                seg = np.stack([np.interp([t, t + step * 0.5, t + step], s, q[:, k]) for k in (0, 1)], axis=1)
                self.line(seg, 0.24, light, 0.75, raw=True, n=3, shift=-2.0)

    def gold(self, pts, half, op=1.0, raw=False, closed=False):
        """Galón dorado: filo oscuro, cuerpo y luz descentrada."""
        self.line(pts, half + 0.35, "#2a1008", 0.75 * op, raw=raw)
        self.line(pts, half, "#c08a34", op, raw=raw)
        self.line(pts, half * 0.52, "#f3cf7c", op * 0.95, raw=raw, shift=half * 0.28)
        self.line(pts, half * 0.20, "#fff6d2", op * 0.90, raw=raw, shift=half * 0.34)

    def rose(self, a, b, r, stops, line="#3a1a10", op=1.0, turn=0.0, flat=False):
        """Rosita bordada: pétalos en vueltas, de fuera a dentro. r en mm."""
        c = self.px([(a, b)])[0]
        R = r * self.k
        for ring, (n, dist, size) in enumerate(((6, 0.62, 0.50), (5, 0.42, 0.44), (4, 0.24, 0.36), (3, 0.10, 0.26))):
            tone = grad(stops, np.array([0.25 + 0.22 * ring]))[0]
            for k in range(n):
                th = turn + 2 * np.pi * (k / n + 0.31 * ring)
                o = c + np.array([np.cos(th), np.sin(th)]) * R * dist
                t = np.linspace(0, 2 * np.pi, 22, endpoint=False)
                rad = R * size * (1 + 0.10 * np.cos(t * 2))
                q = o + np.stack([np.cos(t + th) * rad * 0.80, np.sin(t + th) * rad * 1.05], axis=1)
                self.cv.paint(self.cv.shape(q + (0, -0.25 * self.k)), rgb(line), 0.85 * op, self.clip)
                q2 = o + (q - o) * (1 - 0.30 * self.k / max(R * size, 1.0))
                self.cv.paint(self.cv.shape(q2), tone, op, self.clip)
                lip = o + np.stack([np.cos(t[-4:] + th + 0.6) * rad[-4:] * 0.60, np.sin(t[-4:] + th + 0.6) * rad[-4:] * 0.80], axis=1)
                self.cv.paint(self.cv.shape(brush(lip, spindle(max(R * 0.05, 0.5)))), rgb(stops[-1][1]), 0.6 * op, self.clip)

    def leaf(self, p, ang, ln, color, vein, op=1.0):
        """Hojita de bordado desde `p` (píxeles), en la dirección `ang`, largo en mm."""
        L = ln * self.k
        d, m = np.array([np.cos(ang), np.sin(ang)]), np.array([-np.sin(ang), np.cos(ang)])
        t = np.linspace(0, 1, 12)
        w = L * 0.26 * np.sin(np.pi * t ** 0.85)
        mid = p + d * (t * L)[:, None] + m * (0.10 * L * np.sin(np.pi * t))[:, None]
        self.cv.paint(self.cv.shape(np.vstack([mid + m * w[:, None], (mid - m * w[:, None])[::-1]])), rgb(color), op, self.clip)
        self.cv.paint(self.cv.shape(brush(mid, spindle(max(0.16 * self.k, 0.35)))), rgb(vein), op * 0.8, self.clip)

    def vine(self, pts, color="#d9a94f", shade="#7a4a1a", leaf_mm=7.0, stem=0.45, gap=8.0, op=0.95, wave=2.2, period=26.0, raw=False):
        """Tallo ondulado con hojas alternas; devuelve los puntos del tallo (para poner rosas)."""
        q = np.asarray(pts, float) if raw else spline(self.px(pts), 24)
        s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))])
        u = np.linspace(0, s[-1], max(int(s[-1] / 2.5), 12))
        q = np.stack([np.interp(u, s, q[:, k]) for k in (0, 1)], axis=1)
        d = np.gradient(q, axis=0)
        d /= np.maximum(np.linalg.norm(d, axis=1, keepdims=True), 1e-9)
        nrm = np.stack([-d[:, 1], d[:, 0]], axis=1)
        q = q + nrm * (wave * self.k * np.sin(2 * np.pi * u / (period * self.k)))[:, None]
        self.cv.paint(self.cv.shape(brush(q + (0, -0.3 * self.k), (stem + 0.25) * self.k)), rgb(shade), op * 0.8, self.clip)
        self.cv.paint(self.cv.shape(brush(q, stem * self.k)), rgb(color), op, self.clip)
        side = 1
        for t in np.arange(gap * 0.5 * self.k, s[-1] - 1, gap * self.k):
            i = int(np.searchsorted(u, t))
            i = min(max(i, 1), len(q) - 2)
            ang = math.atan2(q[i + 1, 1] - q[i - 1, 1], q[i + 1, 0] - q[i - 1, 0]) + side * 0.95
            ln = leaf_mm * (0.8 + 0.35 * self.rng.random())
            self.leaf(q[i] + (0, -0.3 * self.k), ang, ln, shade, shade, op * 0.8)
            self.leaf(q[i], ang, ln, color, shade, op)
            side = -side
        return q

    def embers(self, n, a, b, size=(0.35, 1.1), op=0.9):
        """Brasas: puntitos encendidos con halo."""
        for _ in range(n):
            u, v = self.rng.uniform(*a), b[0] + (b[1] - b[0]) * self.rng.random() ** 1.8
            p = self.px([(u, v)])[0]
            r = self.rng.uniform(*size) * self.k
            self.cv.paint(self.cv.glow(p[0], p[1], r * 5, r * 5, 0, 2.0), rgb("#ff4d5a"), op * 0.55, self.clip)
            self.cv.paint(self.cv.ellipse(p[0], p[1], r, r, n=12), rgb("#ffd9a8"), op, self.clip)


# ---------------------------------------------------------------------------
# Prendas
# ---------------------------------------------------------------------------

ROSE_GOLD = [(0.0, "#8a5520"), (0.4, "#c98f36"), (0.75, "#f0c971"), (1.0, "#fff0c0")]
ROSE_WINE = [(0.0, "#6b0f2e"), (0.4, "#b01a46"), (0.75, "#ef4668"), (1.0, "#ffb0b8")]


def _black(ch, warm=0.0, top=1.0):
    ch.fill(lambda a, b: grad(BLACK, 0.18 + 0.50 * b))


def _torso(ch):
    """Vestido: a = 0 centro del pecho, 1 espalda; b: altura."""
    ch.fill(lambda a, b: grad(BLACK, np.clip(0.20 + 0.62 * np.exp(-((b - 0.60) / 0.22) ** 2 - ((a - 0.18) / 0.20) ** 2) + 0.12 * np.exp(-((a - 0.75) / 0.18) ** 2), 0, 1)))
    # Pliegues desde el escote del corsé hacia el hombro y la axila.
    for x0, y0, x1, y1, w in ((0.05, 0.50, 0.10, 0.98, 5.0), (0.14, 0.52, 0.22, 0.99, 6.0), (0.25, 0.53, 0.36, 0.98, 6.0), (0.35, 0.50, 0.47, 0.92, 6.5), (0.56, 0.48, 0.52, 0.90, 6.0), (0.70, 0.48, 0.66, 0.98, 7.0), (0.86, 0.48, 0.84, 0.98, 7.0)):
        ch.fold([(x0, y0), ((x0 + x1) / 2 - 0.012, (y0 + y1) / 2), (x1, y1)], w, 0.48, 0.30)
    ch.sheen([(0.17, 0.54), (0.185, 0.68), (0.20, 0.82)], 3.0, op=0.45)
    ch.gold([(0.028, 0.40), (0.030, 0.70), (0.036, 1.0)], 0.9)
    ch.line([(0.012, 0.40), (0.012, 1.0)], 0.35, "#7a4a1a", 0.8)
    for b in (0.60, 0.70, 0.80, 0.90):
        p = ch.px([(0.0, b)])[0]
        for r, col in ((3.4, "#2a1008"), (3.0, "#c08a34"), (2.2, "#f3cf7c")):
            ch.cv.paint(ch.cv.ellipse(p[0], p[1], r * ch.k, r * ch.k), rgb(col), 1.0, ch.clip)
        ch.cv.paint(ch.cv.ellipse(p[0] + 0.6 * ch.k, p[1] + 1.0 * ch.k, 0.8 * ch.k, 0.6 * ch.k), rgb("#fffbe6"), 1.0, ch.clip)
    ch.tint(lambda a, b: smooth(0.42, 0.30, b), INK, 0.55)


def _corset(ch):
    """a = 0 centro, 1 espalda. Paños alternos de satén y brocado entre ballenas."""
    seams = (0.0,) + CORSET_SEAMS + (1.0,)
    ch.fill(lambda a, b: grad(BLACK, 0.45 + 0.25 * b))
    for k, (s0, s1) in enumerate(zip(seams, seams[1:])):
        w = s1 - s0
        if k == 0:
            stops = [(0.0, "#4d0a24"), (0.5, "#8c1339"), (1.0, "#5c0c2b")]
            ch.poly([(-0.02, -0.03), (s1, -0.03), (s1, 1.03), (-0.02, 1.03)], "#6f0f31")
            for i in range(9):                                 # frunces de la lengüeta
                b = 0.06 + 0.108 * i
                ch.line([(-0.01, b), (0.03, b - 0.012), (0.075, b + 0.006)], spindle(1.9), "#38061a", 0.60, soft=0.8)
                ch.line([(-0.01, b + 0.030), (0.03, b + 0.020), (0.07, b + 0.036)], spindle(1.1), "#e04467", 0.42, soft=0.6)
            continue
        brocade = k % 2 == 0
        base = [(0.0, "#1c0e23"), (0.45, "#3a2345"), (0.75, "#4d3259"), (1.0, "#2a1833")] if not brocade else [(0.0, "#1d0a28"), (0.45, "#3f1652"), (0.75, "#55206c"), (1.0, "#2c0f3a")]
        area = ch.cv.shape(ch.px([(s0, -0.03), (s1, -0.03), (s1, 1.03), (s0, 1.03)]))

        def tone(X, Y, s0=s0, w=w, base=base):
            a, b = np.broadcast_arrays((X - ch.x) / ch.w, (Y - ch.y) / ch.h)
            t = np.clip((a - s0) / w, 0, 1)
            return grad(base, np.clip(0.12 + 0.74 * np.sin(np.pi * np.clip(t * 0.95 + 0.02, 0, 1)) ** 0.8 * (0.62 + 0.38 * b), 0, 1))

        ch.cv.paint(area, tone, 1.0, ch.clip)
        if brocade:
            for i in range(5):
                for j in range(2):
                    aa = s0 + w * (0.30 + 0.42 * j)
                    bb = 0.10 + 0.19 * i + 0.095 * j
                    ch.rose(aa, bb, 4.4, [(0.0, "#4d1a63"), (0.5, "#6a2a86"), (1.0, "#a35cc0")], line="#260a33", op=0.75, turn=i + j)
                    for sg in (-1, 1):
                        ch.leaf(ch.px([(aa, bb)])[0] + np.array([sg * 4.0 * ch.k, -1.0 * ch.k]), math.pi / 2 - sg * 1.2, 5.0, "#5f2478", "#260a33", 0.75)
        else:
            ch.sheen([(s0 + w * 0.56, 0.12), (s0 + w * 0.52, 0.48), (s0 + w * 0.60, 0.93)], 2.6, "#b793c6", 0.62)
            ch.sheen([(s0 + w * 0.30, 0.40), (s0 + w * 0.27, 0.66), (s0 + w * 0.32, 0.90)], 1.0, "#a583b4", 0.45)
        for a in (s0, s1):
            ch.line([(a, -0.02), (a, 1.02)], 2.4, INK, 0.62, soft=1.1)
    ch.line([(CORSET_SEAMS[0] - 0.012, -0.02), (CORSET_SEAMS[0] - 0.012, 1.02)], 0.4, "#f0b24f", 0.7)
    ch.tint(lambda a, b: smooth(0.90, 1.0, b) * 0.8 + smooth(0.10, 0.0, b), INK, 0.70)


def _hem_glow(ch, stops, lo=0.0):
    ch.fill(lambda a, b: grad(stops, np.clip(b + 0.030 * np.sin(a * 21.0) + 0.018 * np.sin(a * 47.0 + 1.0), 0, 1)))


def _petal(ch):
    """Pétalo de la falda: b = 0 en el bajo, 1 en la cintura. Se enciende hacia la punta."""
    _hem_glow(ch, [(0.0, "#c9264a"), (0.07, "#a3163f"), (0.20, "#6d1034"), (0.38, "#3f1230"), (0.60, "#291531"), (1.0, "#150a1b")])
    for x, w, d in ((0.10, 7.5, 0.55), (0.24, 8.5, 0.60), (0.385, 6.5, 0.48), (0.615, 6.5, 0.48), (0.76, 8.5, 0.60), (0.90, 7.5, 0.55)):
        top = 0.5 + (x - 0.5) * 0.72
        ch.fold([(top, 1.02), ((top + x) / 2, 0.62), (x, 0.20), (x + (x - 0.5) * 0.05, 0.02)], w, d, 0.34, side=1 if x < 0.5 else -1)
    # Nervio central y vetas de pétalo.
    ch.sheen([(0.5, 0.96), (0.497, 0.60), (0.5, 0.20)], 3.4, op=0.42)
    for k in range(13):
        x = 0.06 + 0.88 * k / 12
        ch.line([(0.5 + (x - 0.5) * 0.62, 0.66), (0.5 + (x - 0.5) * 0.86, 0.36), (x, 0.03)], spindle(0.42), "#ff7a86", 0.20)
        ch.line([(0.5 + (x - 0.5) * 0.62 + 0.03, 0.58), (0.5 + (x - 0.5) * 0.86 + 0.03, 0.34), (x + 0.03, 0.05)], spindle(0.55), "#2a0614", 0.32)
    # Bordado: tallo de rosas siguiendo el bajo.
    q = ch.vine([(-0.02, 0.215), (0.25, 0.175), (0.5, 0.165), (0.75, 0.175), (1.02, 0.215)], leaf_mm=8.5, stem=0.55, gap=9.0, wave=3.2, period=44)
    for a, b, r in ((0.17, 0.190, 6.2), (0.5, 0.190, 8.8), (0.83, 0.190, 6.2)):
        ch.rose(a, b, r, ROSE_GOLD, turn=a * 7)
    ch.gold([(-0.02, 0.072), (0.5, 0.072), (1.02, 0.072)], 0.75)
    ch.line([(-0.02, 0.098), (0.5, 0.098), (1.02, 0.098)], 0.30, "#e2b155", 0.8)
    for a in (0.030, 0.970):
        ch.gold([(a, 0.02), (a, 0.5), (a, 1.0)], 0.60, 0.9)
    ch.embers(38, (0.05, 0.95), (0.10, 0.62))
    ch.tint(lambda a, b: smooth(0.86, 1.0, b), INK, 0.75)
    ch.tint(lambda a, b: np.maximum(smooth(0.05, 0.0, a), smooth(0.95, 1.0, a)) * smooth(0.1, 0.5, b), INK, 0.60)


def _petal_in(ch):
    """Segunda capa, púrpura; en el centro lleva la rosa grande."""
    _hem_glow(ch, [(0.0, "#c86ad2"), (0.06, "#a03ab4"), (0.18, "#75209060"[:7]), (0.42, "#4e1366"), (0.72, "#2f0b40"), (1.0, "#170620")])
    for x, w, d in ((0.09, 7.0, 0.50), (0.235, 7.5, 0.55), (0.37, 6.0, 0.42), (0.63, 6.0, 0.42), (0.765, 7.5, 0.55), (0.91, 7.0, 0.50)):
        top = 0.5 + (x - 0.5) * 0.72
        ch.fold([(top, 1.02), ((top + x) / 2, 0.60), (x, 0.22), (x, 0.0)], w, d, 0.36, light="#d07ae2", dark="#14041c", side=1 if x < 0.5 else -1)
    ch.sheen([(0.44, 0.92), (0.43, 0.66), (0.44, 0.50)], 2.6, "#d98cec", 0.40)
    for k in range(15):
        x = 0.05 + 0.90 * k / 14
        ch.line([(0.5 + (x - 0.5) * 0.70, 0.50), (0.5 + (x - 0.5) * 0.88, 0.26), (x, 0.02)], spindle(0.40), "#f0a6f4", 0.24)
    # Encaje del bajo: arcos con puntos.
    n = 15
    for k in range(n):
        a = (k + 0.5) / n
        t = np.linspace(0, np.pi, 14)
        arc = np.stack([a + 0.5 / n * np.cos(t), 0.035 + 0.030 * np.sin(t)], axis=1)
        ch.line(arc, 0.42, "#f3c9f2", 0.85)
        p = ch.px([(a, 0.047)])[0]
        ch.cv.paint(ch.cv.ellipse(p[0], p[1], 1.0 * ch.k, 1.0 * ch.k, n=16), rgb("#fbe3a0"), 0.95, ch.clip)
    ch.gold([(-0.02, 0.090), (0.5, 0.090), (1.02, 0.090)], 0.70)
    # Rosa bordada con tallo.
    for sg in (-1, 1):
        ch.vine([(0.5 + sg * 0.05, 0.245), (0.5 + sg * 0.17, 0.215), (0.5 + sg * 0.30, 0.250), (0.5 + sg * 0.42, 0.205)], leaf_mm=8.0, stem=0.5, gap=8.5, wave=2.0, period=34)
        ch.rose(0.5 + sg * 0.31, 0.262, 5.2, ROSE_WINE, line="#2a0614", turn=sg)
    ch.rose(0.5, 0.250, 13.5, ROSE_WINE, line="#2a0614", turn=0.3)
    ch.embers(18, (0.08, 0.92), (0.10, 0.60), op=0.7)
    ch.tint(lambda a, b: smooth(0.62, 1.0, b), "#0d0312", 0.60)
    ch.tint(lambda a, b: np.maximum(smooth(0.07, 0.0, a), smooth(0.93, 1.0, a)), "#0d0312", 0.55)


def _lining(ch, stops=None, cape=False):
    ch.fill(lambda a, b: grad([(0.0, "#d2284f"), (0.12, "#ab173f"), (0.40, "#860f33"), (0.75, "#5c0925"), (1.0, "#3a0518")], b))
    for k in range(9):
        x = 0.04 + 0.92 * k / 8
        ch.fold([(0.5 + (x - 0.5) * 0.7, 1.0), (0.5 + (x - 0.5) * 0.86, 0.5), (x, 0.0)], 5.0 if k % 2 else 3.6, 0.42, 0.36, light="#ff6f86", dark="#2e0312")
    for k in range(14):
        x = ch.rng.uniform(0.04, 0.96)
        ch.line([(0.5 + (x - 0.5) * 0.8, 0.75), (x, 0.05)], spindle(0.4), "#ff8d9c", 0.20)
    ch.gold([(-0.02, 0.045), (1.02, 0.045)], 0.55, 0.85)


def _cape(ch):
    """Mitad de la capa: a = 0 espalda, 1 borde; b = 0 en el bajo."""
    _hem_glow(ch, [(0.0, "#c9264a"), (0.045, "#a3163f"), (0.13, "#6d1034"), (0.26, "#3f1230"), (0.45, "#28152f"), (0.80, "#1b0e22"), (1.0, "#110716")])
    for a in (0.2, 0.6):
        ch.fold([(a, 0.92), (a * 1.01, 0.5), (a, 0.0)], 13.0, 0.68, 0.30, side=1)
        ch.fold([(a, 0.80), (a * 0.99, 0.45), (a, 0.0)], 8.0, 0.55, 0.30, side=-1)
    for a, w in ((0.085, 6.0), (0.315, 6.5), (0.49, 6.5), (0.71, 6.0), (0.90, 6.0)):
        ch.fold([(a, 0.70), (a + 0.008, 0.38), (a, 0.05)], w, 0.40, 0.28)
    for a in (0.0, 0.4, 0.8):
        ch.sheen([(a + 0.012, 0.86), (a + 0.006, 0.55), (a + 0.012, 0.24)], 3.4, op=0.40)
        ch.gold([(a, 0.0), (a, 0.16), (a, 0.34)], 0.55, 0.9)
    for k in range(26):
        a = (k + 0.5) / 26
        ch.line([(a, 0.20), (a, 0.02)], spindle(0.42), "#ff7a86", 0.20)
    ch.vine([(-0.02, 0.098), (0.2, 0.092), (0.4, 0.098), (0.6, 0.092), (0.8, 0.098), (1.02, 0.092)], leaf_mm=9.0, stem=0.6, gap=9.0, wave=4.0, period=66)
    for a, r in ((0.0, 9.5), (0.2, 6.0), (0.4, 9.0), (0.6, 6.0), (0.8, 8.5)):
        ch.rose(a, 0.103, r, ROSE_GOLD, turn=a * 9)
    ch.gold([(-0.02, 0.036), (1.02, 0.036)], 0.80)
    ch.line([(-0.02, 0.048), (1.02, 0.048)], 0.32, "#e2b155", 0.8)
    ch.embers(60, (0.0, 1.0), (0.06, 0.60))
    ch.tint(lambda a, b: smooth(0.80, 1.0, b), INK, 0.6)


def _cape_in(ch):
    ch.fill(lambda a, b: grad([(0.0, "#d2284f"), (0.10, "#a8163e"), (0.35, "#7d0e30"), (0.70, "#520822"), (1.0, "#2e0414")], b))
    for a in (0.0, 0.4, 0.8):
        ch.fold([(a, 0.90), (a, 0.45), (a, 0.0)], 14.0, 0.60, 0.42, light="#ff6f86", dark="#2e0312")
    for a in (0.10, 0.30, 0.50, 0.70, 0.92):
        ch.fold([(a, 0.75), (a + 0.01, 0.4), (a, 0.02)], 7.0, 0.40, 0.36, light="#ff6f86", dark="#2e0312", side=-1)
    # Damasco tono sobre tono.
    for i in range(9):
        for j in range(4):
            a, b = (j + 0.5 * (i % 2) + 0.25) / 4, 0.12 + 0.092 * i
            ch.rose(a, b, 9.0, [(0.0, "#6d0d2b"), (0.5, "#8f1539"), (1.0, "#c22d53")], line="#4a0820", op=0.40, turn=i * 1.3 + j)
    ch.gold([(-0.02, 0.030), (1.02, 0.030)], 0.70, 0.9)


def _cap(ch, violet):
    """Capelina: dos pétalos por recorte; b = 1 en el borde de fuera."""
    stops = ([(0.0, "#160620"), (0.40, "#33103f"), (0.66, "#5a1a74"), (0.86, "#8a2ca4"), (1.0, "#c465d2")] if violet
             else [(0.0, "#130818"), (0.35, "#26142f"), (0.66, "#3b1f42"), (0.84, "#651338"), (1.0, "#b81f47")])
    light, dark = ("#dc93ea", "#14041c") if violet else (COLD, INK)
    ch.fill(lambda a, b: grad(stops, np.clip(b + 0.03 * np.sin(a * 60), 0, 1)))
    for a in (0.0, 0.5, 1.0):
        ch.line([(a, 0.10), (a, 0.60), (a, 1.05)], lambda t: 1.0 + 8.0 * t, dark, 0.62, soft=3.4)
        ch.line([(a, 0.45), (a, 1.05)], needle(0.8, -0.0), dark, 0.75)
    for c0 in (0.25, 0.75):
        ch.sheen([(c0 - 0.012, 0.12), (c0 - 0.016, 0.50), (c0 - 0.004, 0.86)], 2.8, light, 0.55)
        for k in range(9):
            u = -0.20 + 0.40 * k / 8
            ch.line([(c0 + u * 0.55, 0.30), (c0 + u * 0.82, 0.62), (c0 + u, 0.93)], spindle(0.42), light if k % 2 else dark, 0.40 if k % 2 else 0.5)
        if not violet:
            p = ch.px([(c0, 0.74)])[0]
            for ang in (0.35, math.pi - 0.35, 1.05, math.pi - 1.05, -0.45, math.pi + 0.45):
                ch.leaf(p, ang, 10.5, "#d9a94f", "#7a4a1a", 0.95)
            ch.rose(c0, 0.74, 5.6, ROSE_GOLD, turn=c0)
    ch.gold([(-0.02, 0.925), (1.02, 0.925)], 0.62)
    if violet:
        ch.line([(-0.02, 0.895), (1.02, 0.895)], 0.28, "#f3c9f2", 0.8)
    ch.tint(lambda a, b: smooth(0.22, 0.0, b), dark, 0.75)


def _under(ch):
    """Volante: dos ondas por recorte; b = 0 en el bajo."""
    ch.fill(lambda a, b: grad([(0.0, "#a8163e"), (0.06, "#7a1038"), (0.16, "#3f1038"), (0.45, "#260f30"), (1.0, "#0f0615")], b))
    ch.tint(lambda a, b: 0.5 - 0.5 * np.cos(4 * np.pi * (a - 0.12)), INK, 0.62)
    for a in (0.125, 0.625):
        ch.sheen([(a, 0.75), (a, 0.40), (a, 0.12)], 3.2, op=0.38)
    for k in range(16):
        a = (k + 0.5) / 16
        t = np.linspace(0, np.pi, 10)
        ch.line(np.stack([a + 0.5 / 16 * np.cos(t), 0.020 + 0.018 * np.sin(t)], axis=1), 0.36, "#ff9aa6", 0.75)
    ch.gold([(-0.02, 0.060), (1.02, 0.060)], 0.55, 0.9)


def _boot(ch):
    """Bota: a = 0.5 delante, 0 y 1 costura de atrás; b = 1 arriba, 0 punta."""
    ch.fill(lambda a, b: grad(BLACK, np.clip(0.10 + 0.50 * np.exp(-((np.abs(a - 0.5) - 0.05) / 0.17) ** 2) * (0.75 + 0.25 * np.sin(b * 9)), 0, 1)))
    # Luz carmesí rebotada por los lados de atrás.
    ch.tint(lambda a, b: np.exp(-((np.abs(a - 0.5) - 0.335) / 0.030) ** 2) * smooth(0.0, 0.1, b), EMBER, 0.26)
    for sg in (-1, 1):                                          # gemelo, visto por detrás
        ch.sheen([(0.5 + sg * 0.425, 0.90), (0.5 + sg * 0.420, 0.80), (0.5 + sg * 0.428, 0.74)], 2.2, "#9a78aa", 0.45)
        ch.sheen([(0.5 + sg * 0.430, 0.66), (0.5 + sg * 0.410, 0.53), (0.5 + sg * 0.436, 0.36)], 3.0 if sg > 0 else 2.0, "#9a78aa", 0.52)
    # Brillos largos del cuero.
    ch.sheen([(0.405, 0.93), (0.398, 0.84), (0.404, 0.76)], 3.0, "#b594c6", 0.72)
    ch.sheen([(0.395, 0.66), (0.378, 0.52), (0.402, 0.34)], 3.8, "#b594c6", 0.80)
    ch.sheen([(0.425, 0.60), (0.415, 0.50), (0.428, 0.42)], 1.2, "#d8c2e2", 0.75)
    ch.sheen([(0.640, 0.62), (0.655, 0.50), (0.630, 0.36)], 2.4, "#9a78aa", 0.55)
    ch.sheen([(0.610, 0.92), (0.618, 0.84), (0.608, 0.76)], 2.0, "#9a78aa", 0.50)
    # Arrugas del empeine y de la corva.
    for b, bow in ((0.262, 0.012), (0.246, 0.014), (0.229, 0.012), (0.213, 0.010)):
        ch.fold([(0.36, b + bow), (0.5, b - bow * 0.6), (0.64, b + bow)], 2.6, 0.50, 0.34)
    for b in (0.735, 0.715, 0.694):
        for sg in (0, 1):
            ch.fold([(0.02 + sg * 0.82, b), (0.09 + sg * 0.82, b - 0.010), (0.16 + sg * 0.82, b + 0.004)], 2.4, 0.42, 0.28)
    # Delantera con cordones carmesí.
    lo, hi = 0.292, 0.628
    ch.poly([(0.452, lo), (0.548, lo), (0.556, hi), (0.444, hi)], "#1a0d20", 0.95)
    for k in range(13):
        b = lo + (hi - lo) * (k + 0.5) / 13
        ch.line([(0.455, b), (0.5, b - 0.004), (0.545, b)], spindle(1.4), "#4a3055", 0.45, soft=0.7)
    for sg in (-1, 1):
        ch.seam([(0.5 + sg * 0.050, lo), (0.5 + sg * 0.056, hi)], stitch=False)
        ch.gold([(0.5 + sg * 0.061, lo - 0.004), (0.5 + sg * 0.067, hi + 0.004)], 0.55)
    steps = np.linspace(lo + 0.012, hi - 0.012, 11)
    for i, (b0, b1) in enumerate(zip(steps, steps[1:])):
        for sg in ((1, -1) if i % 2 else (-1, 1)):
            pts = [(0.5 - sg * 0.050, b0), (0.5, (b0 + b1) / 2 - 0.001), (0.5 + sg * 0.050, b1)]
            ch.line(pts, 1.65, "#2a0310", 0.85, shift=-0.35)
            ch.line(pts, 1.25, "#b51a42", 1.0)
            ch.line(pts, 0.40, "#ff8296", 0.80, shift=0.35)
    for b in steps:
        for sg in (-1, 1):
            p = ch.px([(0.5 + sg * 0.050, b)])[0]
            for r, col in ((2.0, "#2a1008"), (1.6, "#d9a94f"), (0.8, "#1a0a10")):
                ch.cv.paint(ch.cv.ellipse(p[0], p[1], r * ch.k, r * ch.k, n=18), rgb(col), 1.0, ch.clip)
    # Costuras: atrás, contrafuerte y puntera.
    for a in (0.0, 1.0):
        ch.seam([(a, 0.0), (a, 1.0)])
    for sg in (-1, 1):
        ch.seam([(0.5 + sg * 0.485, 0.235), (0.5 + sg * 0.36, 0.222), (0.5 + sg * 0.27, 0.175), (0.5 + sg * 0.245, 0.120)], stitch=True)
        # Filigrana dorada en el lado del pie y en la caña.
        ch.vine([(0.5 + sg * 0.235, 0.150), (0.5 + sg * 0.17, 0.195), (0.5 + sg * 0.13, 0.245)], leaf_mm=6.5, stem=0.42, gap=7.0, wave=1.4, period=24)
        ch.vine([(0.5 + sg * 0.215, 0.30), (0.5 + sg * 0.235, 0.42), (0.5 + sg * 0.225, 0.53)], leaf_mm=7.0, stem=0.42, gap=8.0, wave=3.0, period=40)
        ch.rose(0.5 + sg * 0.232, 0.545, 5.0, ROSE_GOLD, turn=sg)
    ch.gold([(0.0, 0.092), (0.25, 0.092), (0.40, 0.092), (0.5, 0.108), (0.60, 0.092), (0.75, 0.092), (1.0, 0.092)], 0.85)
    ch.sheen([(0.42, 0.080), (0.46, 0.050), (0.49, 0.028)], 2.2, "#d8c2e2", 0.80)
    ch.sheen([(0.57, 0.150), (0.56, 0.125), (0.545, 0.112)], 1.4, "#b594c6", 0.60)
    # Vuelta de arriba.
    ch.tint(lambda a, b: smooth(0.945, 0.958, b), "#1a0d20", 0.75)
    ch.tint(lambda a, b: smooth(0.950, 0.935, b) * smooth(0.90, 0.938, b), INK, 0.65)


def _thigh(ch):
    """Medias opacas: a = 0.5 delante."""
    ch.fill(lambda a, b: grad([(0.0, "#150a1c"), (0.5, "#2c1a3a"), (1.0, "#4b3160")], np.clip(0.06 + 0.86 * np.exp(-((np.abs(a - 0.5) - 0.03) / 0.17) ** 2), 0, 1)))
    ch.tint(lambda a, b: 0.5 + 0.5 * np.sin(a * 2 * np.pi * 54), INK, 0.16)
    ch.sheen([(0.42, 0.95), (0.41, 0.5), (0.42, 0.05)], 4.5, "#9d7fb0", 0.38)
    ch.tint(lambda a, b: smooth(0.45, 1.0, b), INK, 0.72)
    ch.tint(lambda a, b: np.exp(-((np.abs(a - 0.5) - 0.33) / 0.035) ** 2), EMBER, 0.20)


def _arm(ch, skin):
    """Brazo: b = 0 junto al hombro, 1 en la muñeca. Piel hasta el guante."""
    cut = (0.196 - 0.140) / 0.36
    s0 = rgb(skin)
    shade, deep = mix(s0, rgb("#d9788f"), 0.42), mix(s0, rgb("#a84a72"), 0.60)
    ch.fill(lambda a, b: mix(mix(s0, shade, (smooth(0.10, 0.36, np.abs(a - 0.50)) * 0.85)[..., None]), deep, (np.maximum(smooth(0.085, -0.01, b) * 0.85, smooth(cut - 0.045, cut + 0.01, b) * 0.65))[..., None]).astype(np.float32))
    glove = ch.cv.shape(ch.px([(-0.05, cut), (1.05, cut), (1.05, 1.03), (-0.05, 1.03)]))

    def color(X, Y):
        a, b = np.broadcast_arrays((X - ch.x) / ch.w, (Y - ch.y) / ch.h)
        return grad(BLACK, np.clip(0.12 + 0.62 * np.exp(-((np.abs(a - 0.52)) / 0.17) ** 2), 0, 1))

    ch.cv.paint(glove, color, 1.0, ch.clip)
    ch.tint(lambda a, b: np.exp(-((np.abs(a - 0.5) - 0.38) / 0.05) ** 2) * (b > cut), EMBER, 0.24)
    ch.sheen([(0.455, 0.26), (0.445, 0.40), (0.455, 0.56)], 3.0, "#b594c6", 0.72)
    ch.sheen([(0.60, 0.30), (0.61, 0.42), (0.60, 0.52)], 1.5, "#9a78aa", 0.50)
    ch.sheen([(0.44, 0.92), (0.44, 0.96), (0.45, 1.0)], 2.0, "#b594c6", 0.60)
    for b, d in ((0.285, 0.010), (0.318, -0.012), (0.350, 0.012), (0.382, -0.008)):      # arrugas del codo
        ch.fold([(0.22, b + d), (0.42, b - d), (0.62, b + d), (0.80, b)], 3.0, 0.46, 0.34)
    for a in (0.0, 1.0):
        ch.seam([(a, cut), (a, 1.0)])
    ch.tint(lambda a, b: smooth(cut + 0.09, cut + 0.01, b) * (b > cut), INK, 0.60)


def _hand(ch):
    """Guante: mitad izquierda, dorso; derecha, palma. b crece hacia los dedos."""
    ch.fill(lambda a, b: grad(BLACK, np.where(a < 0.5, 0.42 + 0.10 * np.sin(b * 5), 0.20)))
    f = lambda off: 0.5 * (off + 0.060) / 0.120
    kn = 0.100 / 0.190
    for off, r in ((0.025, 1.0), (0.008, 1.05), (-0.008, 1.0), (-0.023, 0.9)):
        a = f(off)
        ch.sheen([(a + 0.004, kn + 0.03), (a + 0.004, kn + 0.18), (a + 0.004, 0.95)], 1.3 * r, "#b594c6", 0.52)
        ch.line([(a, kn - 0.20), (a, kn - 0.02)], spindle(0.55), INK, 0.75)
        p = ch.px([(a, kn + 0.01)])[0]
        ch.cv.paint(ch.cv.glow(p[0], p[1], 5.0 * ch.k, 6.5 * ch.k), rgb(COLD), 0.34, ch.clip)
    for off in (0.0165, 0.0, -0.0155):
        a = f(off)
        ch.line([(a, kn), (a, 1.0)], 1.1, INK, 0.85, soft=0.4)
    c0 = f(0.001)
    p = ch.px([(c0, kn - 0.24)])[0]
    for ang in (0.5, 1.2, math.pi - 0.5, math.pi - 1.2, -0.6, math.pi + 0.6):
        ch.leaf(p, ang, 9.0, "#d9a94f", "#7a4a1a", 0.95)
    ch.rose(c0, kn - 0.24, 5.0, ROSE_GOLD)
    ch.tint(lambda a, b: smooth(0.16, 0.0, b), INK, 0.5)


def _plate(ch, gem_b, warm=False):
    """Placa lacada: filo dorado paralelo al borde, reflejo diagonal y filigrana alrededor de la gema."""
    ch.fill(lambda a, b: grad([(0.0, "#160a1c"), (0.45, "#2f1a39"), (0.8, "#573663"), (1.0, "#7a5488")], np.clip(0.20 + 0.62 * np.exp(-((a - 0.36) / 0.20) ** 2) * (0.6 + 0.4 * b), 0, 1)))
    ch.tint(lambda a, b: np.exp(-((a - 0.90) / 0.07) ** 2), EMBER, 0.55)
    ch.poly([(0.20, 0.10), (0.30, 0.06), (0.44, 0.94), (0.33, 0.98)], "#c9acd6", 0.34, soft=0.8)
    ch.poly([(0.335, 0.10), (0.365, 0.09), (0.495, 0.92), (0.465, 0.94)], "#e6d6ee", 0.36, soft=0.5)
    m = 0.085
    ch.gold([(m, 0.07), (m, 0.5), (m, 0.94)], 0.65)
    ch.gold([(1 - m, 0.07), (1 - m, 0.5), (1 - m, 0.94)], 0.65)
    ch.gold([(m, 0.072), (0.5, 0.072), (1 - m, 0.072)], 0.65)
    ch.gold([(m, 0.928), (0.5, 0.928), (1 - m, 0.928)], 0.65)
    for sx in (-1, 1):
        for up in (-1, 1):
            ch.vine([(0.5 + sx * 0.03, gem_b + up * 0.17), (0.5 + sx * 0.12, gem_b + up * 0.22), (0.5 + sx * 0.23, gem_b + up * 0.17), (0.5 + sx * 0.30, gem_b + up * 0.06)], leaf_mm=5.6, stem=0.42, gap=5.2, wave=0.0)
    ch.rose(0.5, gem_b + 0.33, 4.6, ROSE_GOLD)
    ch.rose(0.5, gem_b - 0.29, 3.6, ROSE_GOLD, turn=0.5)
    p = ch.px([(0.5, gem_b)])[0]
    ch.cv.paint(ch.cv.soft(ch.cv.ellipse(p[0], p[1], 11 * ch.k, 15 * ch.k), 2.2 * ch.k), rgb(INK), 0.65, ch.clip)


def _belt(ch):
    ch.fill(lambda a, b: grad([(0.0, "#0f0614"), (0.5, "#2c1a35"), (0.72, "#5b3f68"), (0.80, "#33203c"), (1.0, "#150a1b")], b))
    for b in (0.20, 0.80):
        ch.line([(-0.01, b), (1.01, b)], 0.34, "#d9a94f", 0.9)
    n = 8
    for k in range(n):
        a = (k + 0.5) / n
        p = ch.px([(a, 0.5)])[0]
        for ang in (0.0, math.pi):
            for d in (-0.45, 0.45):
                ch.leaf(p, ang + d, 9.0, "#d9a94f", "#7a4a1a", 0.95)
        ch.rose(a, 0.5, 5.4, ROSE_GOLD, turn=k)


def _gold(ch):
    ch.fill(lambda a, b: grad([(0.0, "#5a3010"), (0.22, "#a06a24"), (0.48, "#dcaa4e"), (0.66, "#fbe6ac"), (0.78, "#e8bb62"), (1.0, "#a87430")], np.clip(a + 0.05 * np.sin(b * 2 * np.pi * 2), 0, 1)))
    for b in (0.18, 0.62):
        ch.line([(0.70, b - 0.09), (0.68, b), (0.70, b + 0.09)], spindle(3.2), "#ffffff", 0.85, soft=0.5)


def _gem(ch):
    ch.fill(lambda a, b: grad([(0.0, "#ffa9b4"), (0.30, "#ff4668"), (0.62, "#d1123e"), (0.88, "#72041f"), (1.0, "#3a0210")], np.clip(np.hypot(a - 0.56, b - 0.30) / 0.72, 0, 1)))
    ch.tint(lambda a, b: smooth(0.40, 0.50, np.hypot(a - 0.5, b - 0.5)), "#3a0210", 0.85)
    ch.line([(0.24, 0.64), (0.30, 0.76), (0.44, 0.83)], spindle(3.4), "#ffffff", 0.95, soft=0.25)
    p = ch.px([(0.60, 0.80)])[0]
    ch.cv.paint(ch.cv.ellipse(p[0], p[1], 1.6 * ch.k, 1.3 * ch.k), rgb("#ffffff"), 0.9, ch.clip)
    ch.line([(0.34, 0.24), (0.52, 0.16), (0.70, 0.26)], spindle(2.4), "#ffc2cc", 0.75, soft=0.5)


def _sole(ch):
    ch.fill(lambda a, b: grad([(0.0, "#0b040e"), (0.12, "#1a0d1f"), (0.26, "#45304e"), (0.34, "#241429"), (0.45, "#120716"), (1.0, "#0d0510")], a))


def _leather(ch):
    ch.fill(lambda a, b: grad([(0.0, "#0e0612"), (0.35, "#24142b"), (0.60, "#67487a"), (0.72, "#3a2345"), (1.0, "#150a1b")], b))


def paint_texture(path, name, skin="#fce0d6"):
    cv = pt.Canvas(SIZE, SIZE, (0, SIZE), (0, SIZE), ss=1)
    rng = np.random.default_rng(RNG)
    ch = lambda n: Chart(cv, n, rng)
    _torso(ch("torso"))
    _corset(ch("corset"))
    _petal(ch("petal"))
    _petal_in(ch("petal_in"))
    _lining(ch("lining"))
    _cape(ch("cape"))
    _cape_in(ch("cape_in"))
    _cap(ch("cap1"), False)
    _cap(ch("cap2"), True)
    _under(ch("under"))
    _boot(ch("boot"))
    _thigh(ch("thigh"))
    _arm(ch("arm"), skin)
    _hand(ch("hand"))
    _plate(ch("bracer"), 0.45)
    _plate(ch("knee"), 0.43)
    _belt(ch("belt"))
    _gold(ch("gold"))
    _gem(ch("gem"))
    _sole(ch("sole"))
    _leather(ch("leather"))
    box = lambda n: (ATLAS.rects[n][0] - 4, ATLAS.rects[n][1] - 4, ATLAS.rects[n][0] + ATLAS.rects[n][2] + 4, ATLAS.rects[n][1] + ATLAS.rects[n][3] + 4)
    hp.paint_petal(cv, rng, box("rose_v"), [(0.0, "#1a0420"), (0.28, "#3e0748"), (0.58, "#640c78"), (0.86, "#8f1698"), (1.0, "#c02cb4")], "#28052f", "#f08ae0")
    hp.paint_petal(cv, rng, box("rose_r"), [(0.0, "#2c0410"), (0.30, "#5f0a22"), (0.62, "#a01234"), (0.88, "#d5254c"), (1.0, "#f4536f")], "#40071a", "#ff9fb4")
    hp.paint_leaf(cv, rng, box("leaf"))
    hp.paint_satin(cv, box("ribbon"), [(0.0, "#1c0726"), (0.25, "#4e1366"), (0.45, "#7a2496"), (0.62, "#a848c2"), (0.80, "#5a1a74"), (1.0, "#1c0726")],
                   [(0.56, 0.05, "#e6a6f0", 0.60), (0.05, 0.03, "#e2b155", 0.9), (0.95, 0.03, "#e2b155", 0.9)])
    color, a = cv.result(rgb("#22122a"))
    return pt.save_image(name, np.concatenate([color, np.ones_like(a)[..., None]], axis=-1), path)
