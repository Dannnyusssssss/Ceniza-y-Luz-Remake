"""Textura del pelo de Alba: tiras de mechones pintados (carmesí, púrpura y ceniza) con vetas, separaciones y brillo en
anillo, más las muestras de las rosas, las hojas, la cinta y el metal que van prendidos en el pelo.

Cada mechón de malla usa una tira: U a lo ancho y V de la raíz (0) a la punta (1). El anillo de brillo está siempre a la
misma V (`RING`), así todos los mechones que pasan por la coronilla lo llevan a la misma altura.
"""

import numpy as np

import paint as pt
from paint import bezier, brush, mix, needle, rgb, spindle, spline

SIZE = 2048
RING = 0.17
GUTTER = 0.0035

# Tiras: nombre -> [(u0, u1), ...]
_W = 0.108
STRIPS = {
    "crimson": [(k * _W, (k + 1) * _W) for k in range(6)],
    "violet": [(0.648, 0.728), (0.728, 0.808)],
    "ash": [(0.808, 0.880)],
}
# Muestras (u0, v0, u1, v1).
SWATCH = {
    "petal": (0.884, 0.000, 0.998, 0.190), "petal_red": (0.884, 0.196, 0.998, 0.386), "leaf": (0.884, 0.392, 0.998, 0.622),
    "ribbon": (0.884, 0.628, 0.998, 0.758), "gold": (0.884, 0.764, 0.998, 0.834), "gem": (0.884, 0.840, 0.998, 0.900), "scalp": (0.884, 0.906, 0.998, 0.998),
}
PALETTE = {
    # degradado raíz -> punta, separaciones, vetas claras, brillo
    "crimson": ([(0.00, "#40051c"), (0.08, "#6e0b2e"), (0.22, "#9c1040"), (0.45, "#c2154b"), (0.68, "#e0204f"), (0.86, "#f8436c"), (1.00, "#ff86aa")],
                "#3a0412", "#ff4f88", "#ffb0da"),
    "violet": ([(0.00, "#14051b"), (0.12, "#2a0a38"), (0.35, "#4a1060"), (0.62, "#6d1b86"), (0.85, "#9432ac"), (1.00, "#cb6ad6")],
               "#10031a", "#b14fc8", "#f0b4f4"),
    "ash": ([(0.00, "#15101a"), (0.12, "#28222f"), (0.35, "#3d3b47"), (0.62, "#525c5f"), (0.85, "#7b8a88"), (1.00, "#b4c1bb")],
            "#120d16", "#6c7c7b", "#94a5a3"),
}


def strip_uv(strip, s, v):
    """s de -1 a 1 a lo ancho del mechón."""
    u0, u1 = strip
    g = GUTTER * 0.55
    return (u0 + g + (u1 - u0 - 2 * g) * (s + 1) * 0.5, min(max(v, 0.002), 0.998))


def swatch_uv(name, a, b):
    u0, v0, u1, v1 = SWATCH[name]
    g = 0.004
    return (u0 + g + (u1 - u0 - 2 * g) * min(max(a, 0.0), 1.0), v0 + g + (v1 - v0 - 2 * g) * min(max(b, 0.0), 1.0))


def _gradient(stops, t):
    ts, cs = [s[0] for s in stops], np.stack([rgb(s[1]) for s in stops])
    return np.stack([np.interp(t, ts, cs[:, k]) for k in range(3)], axis=-1).astype(np.float32)


def _strand_strip(cv, rng, u0, u1, kind, seed_ring, gain=1.0):
    S = SIZE
    stops, dark, light, shine = PALETTE[kind]
    x0, x1 = u0 * S, u1 * S
    w = x1 - x0
    area = cv.shape([(x0, 0), (x1, 0), (x1, S), (x0, S)])
    clip = cv.full(area)

    def base(x, y):
        s = (x - x0) / w * 2 - 1
        t = np.broadcast_to(y / S, (y.shape[0], x.shape[1]))
        # Las vetas anchas adelantan o retrasan el degradado: no queda una banda recta.
        wob = 0.035 * np.sin(s * 5.1 + seed_ring) + 0.022 * np.sin(s * 11.7 + 2.1 * seed_ring)
        col = _gradient(stops, np.clip(t + wob * np.sin(np.pi * t), 0, 1))
        side = np.abs(s) ** 4.0 * 0.24
        return mix(col, rgb(dark), side[..., None] * np.ones_like(t)[..., None])

    cv.paint(area, base)
    P = lambda s, v: (x0 + w * (s + 1) * 0.5, v * S)

    def fibre(s, v0, v1, width, color, op, wander=0.05, shape=None):
        n = 14
        v = np.linspace(v0, v1, n)
        ph, fr = rng.uniform(0, 6.28), rng.uniform(1.2, 2.6)
        xs = s + wander * np.sin(v * fr * 6.28 + ph) * np.clip((v - v0) * 4, 0, 1)
        line = np.stack([x0 + w * (xs + 1) * 0.5, v * S], axis=1)
        cv.paint(cv.shape(brush(line, shape or spindle(width, 0.6))), color, op, clip)

    # Planos: franjas anchas algo más claras u oscuras, como hebras agrupadas.
    # Un lado del mechón en luz y el otro en sombra: volumen aunque no le dé la luz.
    lit = 1 if rng.random() < 0.5 else -1
    shadow_side = [(-1, -0.30)] if lit > 0 else [(0.30, 1)]
    for s0, s1 in shadow_side:
        cv.paint(cv.soft(cv.shape([(P(s0, 0)[0], 0), (P(s1, 0)[0], 0), (P(s1, 0)[0], S), (P(s0, 0)[0], S)]), w * 0.11), rgb(dark), 0.34, clip)
    # Planos anchos y suaves que siguen el mechón.
    for _ in range(5):
        s, half = rng.uniform(-0.75, 0.75), rng.uniform(0.14, 0.30)
        v0 = rng.uniform(-0.05, 0.40)
        clear = rng.random() < 0.55
        n = 14
        v = np.linspace(v0, min(v0 + rng.uniform(0.5, 0.95), 1.05), n)
        xs = s + 0.05 * np.sin(v * 9 + rng.uniform(0, 6))
        line = np.stack([x0 + w * (xs + 1) * 0.5, v * S], axis=1)
        cv.paint(cv.soft(cv.shape(brush(line, spindle(half * w * 0.5, 0.7))), w * 0.030), rgb(light if clear else dark), 0.26 if clear else 0.30, clip)
    # Pocas hebras dibujadas: líneas finas, largas y afiladas.
    for k in range(11):
        s = rng.uniform(-0.92, 0.92)
        v0 = rng.uniform(-0.05, 0.70)
        clear = k % 3 == 0
        fibre(s, v0, min(v0 + rng.uniform(0.25, 0.70), 1.03), rng.uniform(0.7, 1.5), rgb(light if clear else dark), rng.uniform(0.28, 0.52), 0.05)
    # Separación principal, de la raíz a la punta.
    for s in np.array([-0.40, 0.34]) + rng.uniform(-0.16, 0.16, 2):
        fibre(s, rng.uniform(-0.04, 0.10), rng.uniform(0.80, 1.05), 2.0, rgb(dark), 0.60, 0.06, lambda t: 1.9 * (0.30 + 0.70 * np.sin(np.pi * min(t * 0.9 + 0.1, 1.0))))

    # Anillo de brillo: banda en zigzag, con el borde de abajo en picos largos y el de arriba en picos cortos; las vetas la peinan.
    def band(teeth, up, down, shift):
        s = np.linspace(-1.02, 1.02, teeth * 2 + 1)
        s[1:-1] += rng.uniform(-0.30, 0.30, teeth * 2 - 1) * (s[1] - s[0])
        mid = RING + shift + 0.016 * np.sin(s * 2.6 + seed_ring)
        tall = np.where(np.arange(len(s)) % 2 == 1, 1.0, 0.0)
        top = mid - up * (0.25 + 0.75 * tall * rng.uniform(0.35, 1.0, len(s)))
        low = mid + down * (0.12 + 0.88 * tall * rng.uniform(0.25, 1.0, len(s)))
        side = lambda v: np.stack([x0 + w * (s + 1) * 0.5, v * S], axis=1)
        curve = lambda q: np.concatenate([bezier(tuple(p0), (p0[0] * 0.5 + p1[0] * 0.5, p0[1] * 0.82 + p1[1] * 0.18), tuple(p1), n=7)[:-1] for p0, p1 in zip(q, q[1:])] + [q[-1:]])
        return np.concatenate([curve(side(top)), curve(side(low))[::-1]])

    n = 7 if kind == "crimson" else 5
    outer = band(n, 0.040, 0.074, 0.0)
    cv.paint(cv.soft(cv.shape(outer), 11.0), rgb(light), 0.42 * gain, clip)
    cv.paint(cv.soft(cv.shape(outer), 2.2), rgb(shine), 0.42 * gain, clip)
    cv.paint(cv.soft(cv.shape(band(n + 2, 0.018, 0.040, -0.004)), 1.6), rgb(shine), 0.52 * gain, clip)
    cv.paint(cv.soft(cv.shape(band(n + 1, 0.007, 0.018, -0.004)), 1.2), rgb("#fff0f8"), 0.58 * gain ** 2, clip)
    for _ in range(9):
        fibre(rng.uniform(-0.95, 0.95), RING - rng.uniform(0.04, 0.09), RING + rng.uniform(0.06, 0.16), rng.uniform(1.0, 2.6), rgb(stops[3][1]), rng.uniform(0.45, 0.80), 0.02)
    # Segundo brillo, más suave y roto, hacia media melena.
    for _ in range(3):
        s, mid = rng.uniform(-0.7, 0.7), rng.uniform(0.44, 0.62)
        ln = rng.uniform(0.06, 0.15)
        v = np.linspace(mid - ln, mid + ln, 12)
        line = np.stack([x0 + w * (s + 0.03 * np.sin(v * 12) + 1) * 0.5, v * S], axis=1)
        cv.paint(cv.soft(cv.shape(brush(line, spindle(rng.uniform(5.0, 11.0), 0.8))), 1.6), rgb(shine), 0.38 if kind == "crimson" else 0.24, clip)
    # Puntas encendidas y contorno lateral.
    for _ in range(4):
        s = rng.uniform(-0.8, 0.8)
        fibre(s, rng.uniform(0.68, 0.84), 1.03, 3.0, rgb(shine), 0.36, 0.03, lambda t: 4.2 * min(t * 1.6, 1.0))
    for s in (-1, 1):
        x = P(s, 0)[0]
        cv.paint(cv.shape([(x - 4, 0), (x + 4, 0), (x + 4, S), (x - 4, S)]), rgb(dark), 0.40, clip)


def _box(name):
    u0, v0, u1, v1 = SWATCH[name]
    return u0 * SIZE, v0 * SIZE, u1 * SIZE, v1 * SIZE


def paint_petal(cv, rng, box, stops, vein, rim):
    """Pétalo: b = 0 en la base (oscura) y 1 en el borde; vetas en abanico y filo claro."""
    x0, y0, x1, y1 = box
    w, h = x1 - x0, y1 - y0
    area = cv.shape([(x0, y0), (x1, y0), (x1, y1), (x0, y1)])
    clip = cv.full(area)

    def base(x, y):
        a, b = (x - x0) / w * 2 - 1, (y - y0) / h
        t = np.broadcast_to(b, (y.shape[0], x.shape[1])) - 0.10 * np.abs(a) ** 2
        return _gradient(stops, np.clip(t, 0, 1))

    cv.paint(area, base)
    for k in range(17):
        a = -0.92 + 1.84 * k / 16
        line = bezier((x0 + w * (0.5 + a * 0.18), y0 + h * 0.02), (x0 + w * (0.5 + a * 0.40), y0 + h * 0.5), (x0 + w * (0.5 + a * 0.50), y0 + h * rng.uniform(0.80, 0.97)), n=14)
        cv.paint(cv.shape(brush(line, spindle(rng.uniform(0.8, 1.9)))), rgb(vein), 0.34, clip)
    cv.paint(cv.soft(cv.shape([(x0, y1 - h * 0.060), (x1, y1 - h * 0.060), (x1, y1 + 4), (x0, y1 + 4)]), 6.0), rgb(rim), 0.50, clip)
    cv.paint(cv.shape([(x0, y1 - h * 0.022), (x1, y1 - h * 0.022), (x1, y1 + 4), (x0, y1 + 4)]), rgb(rim), 0.80, clip)


def paint_leaf(cv, rng, box):
    x0, y0, x1, y1 = box
    w, h = x1 - x0, y1 - y0
    area = cv.shape([(x0, y0), (x1, y0), (x1, y1), (x0, y1)])
    clip = cv.full(area)
    stops = [(0.0, "#141c1c"), (0.35, "#24332f"), (0.75, "#3b514b"), (1.0, "#5b736a")]

    def base(x, y):
        a, b = np.abs((x - x0) / w * 2 - 1), np.broadcast_to((y - y0) / h, (y.shape[0], x.shape[1]))
        half = ((x - x0) / w > 0.5) * 0.16
        return _gradient(stops, np.clip(0.25 + 0.45 * b + 0.25 * a - half, 0, 1))

    cv.paint(area, base)
    for k in range(8):
        v = 0.08 + 0.105 * k
        for sd in (-1, 1):
            line = bezier((x0 + w * 0.5, y0 + h * v), (x0 + w * (0.5 + sd * 0.22), y0 + h * (v + 0.07)), (x0 + w * (0.5 + sd * 0.50), y0 + h * (v + 0.20)), n=14)
            cv.paint(cv.shape(brush(line, needle(2.6, 0.6))), rgb("#0c1212"), 0.55, clip)
            cv.paint(cv.shape(brush(line + (0, 4.0), needle(1.3, 0.6))), rgb("#86a096"), 0.40, clip)
    cv.paint(cv.shape(brush(np.array([(x0 + w * 0.5, y0), (x0 + w * 0.5, y1)]), 3.6)), rgb("#0c1212"), 0.8, clip)
    cv.paint(cv.shape(brush(np.array([(x0 + w * 0.5 + 4, y0), (x0 + w * 0.5 + 4, y1)]), 1.4)), rgb("#9db5aa"), 0.7, clip)


def paint_satin(cv, box, stops, bands):
    x0, y0, x1, y1 = box
    w, h = x1 - x0, y1 - y0
    area = cv.shape([(x0, y0), (x1, y0), (x1, y1), (x0, y1)])
    clip = cv.full(area)
    cv.paint(area, lambda x, y: _gradient(stops, np.broadcast_to((x - x0) / w, (y.shape[0], x.shape[1]))))
    for a, half, col, op in bands:
        x = x0 + w * a
        cv.paint(cv.soft(cv.shape([(x - half * w, y0), (x + half * w, y0), (x + half * w, y1), (x - half * w, y1)]), 2.0), rgb(col), op, clip)


def paint_texture(path, name):
    cv = pt.Canvas(SIZE, SIZE, (0, SIZE), (0, SIZE), ss=1)
    rng = np.random.default_rng(5)
    for kind, strips in STRIPS.items():
        for k, (u0, u1) in enumerate(strips):
            # Unos mechones brillan más que otros: el anillo queda roto, no una banda continua.
            _strand_strip(cv, rng, u0, u1, kind, 1.3 * k + 0.4, (1.0, 0.66, 0.90, 0.46, 0.82, 0.60)[k % 6])
    paint_petal(cv, rng, _box("petal"), [(0.0, "#16041f"), (0.28, "#34094c"), (0.58, "#58107e"), (0.84, "#7c1ca6"), (1.0, "#a63ac8")], "#240632", "#ea9cf0")
    paint_petal(cv, rng, _box("petal_red"), [(0.0, "#2c0410"), (0.30, "#5f0a22"), (0.62, "#a01234"), (0.88, "#d5254c"), (1.0, "#f4536f")], "#40071a", "#ff9fb4")
    paint_leaf(cv, rng, _box("leaf"))
    paint_satin(cv, _box("ribbon"), [(0.0, "#1d0a34"), (0.25, "#4a1b80"), (0.5, "#6d2cb4"), (0.75, "#421873"), (1.0, "#1a0930")], [(0.40, 0.05, "#a76bee", 0.75), (0.03, 0.03, "#e9b85a", 0.9), (0.97, 0.03, "#e9b85a", 0.9)])
    paint_satin(cv, _box("gold"), [(0.0, "#7a4a1a"), (0.25, "#c98f36"), (0.45, "#f6d98c"), (0.6, "#dca544"), (1.0, "#80501e")], [(0.45, 0.03, "#fff6d8", 0.9)])
    paint_satin(cv, _box("gem"), [(0.0, "#7a0520"), (0.4, "#ff2b55"), (0.6, "#ff7d9b"), (1.0, "#8c0828")], [(0.35, 0.05, "#fff2f5", 0.95)])
    paint_satin(cv, _box("scalp"), [(0.0, "#3d0414"), (1.0, "#4b061a")], [])
    color, a = cv.result(rgb("#5a0a24"))
    out = np.concatenate([color, np.ones_like(a)[..., None]], axis=-1)
    return pt.save_image(name, out, path)
