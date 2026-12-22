"""Textura del pelo de Alba: tiras de mechones pintados (carmesí, púrpura y ceniza) con vetas, separaciones y brillo en
anillo, más las muestras de las rosas, las hojas, la cinta y el metal que van prendidos en el pelo.

Cada mechón de malla usa una tira: U a lo ancho y V de la raíz (0) a la punta (1). El anillo de brillo está siempre a la
misma V (`RING`), así todos los mechones que pasan por la coronilla lo llevan a la misma altura.
"""

import numpy as np

import paint as pt
from paint import bezier, brush, needle, rgb, spindle, spline

SIZE = 2048
RING = 0.17
GUTTER = 0.0035

# Tiras: nombre -> [(u0, u1), ...]
_W = 0.096
STRIPS = {
    "crimson": [(k * _W, (k + 1) * _W) for k in range(6)],
    "fade": [(0.576, 0.654)],                      # ceniza arriba y carmesí en la punta
    "violet": [(0.654, 0.726), (0.726, 0.798)],
    "ash": [(0.798, 0.880)],
}
# Muestras (u0, v0, u1, v1).
SWATCH = {
    "petal": (0.884, 0.000, 0.998, 0.190), "petal_red": (0.884, 0.196, 0.998, 0.386), "leaf": (0.884, 0.392, 0.998, 0.622),
    "ribbon": (0.884, 0.628, 0.998, 0.758), "gold": (0.884, 0.764, 0.998, 0.834), "gem": (0.884, 0.840, 0.998, 0.900), "scalp": (0.884, 0.906, 0.998, 0.998),
}
PALETTE = {
    # degradado raíz -> punta, líneas, luz suave, brillo del anillo y su centro
    "crimson": ([(0.00, "#4c0720"), (0.07, "#6d0b2b"), (0.16, "#96103c"), (0.30, "#a81040"), (0.52, "#b51243"), (0.74, "#c9184b"), (0.90, "#dc2759"), (1.00, "#ee4673")],
                "#42051a", "#e2386e", "#ee2f96", "#ff9ade"),
    "fade": ([(0.00, "#221c26"), (0.08, "#2f2a35"), (0.17, "#474553"), (0.34, "#3f3f4b"), (0.46, "#4d2f48"), (0.60, "#7a1843"), (0.80, "#ab1546"), (1.00, "#d02a5a")],
             "#1b0a18", "#8a5a80", "#b45fd2", "#e6b4ff"),
    "violet": ([(0.00, "#170822"), (0.10, "#260c39"), (0.30, "#3b1258"), (0.58, "#52197a"), (0.82, "#7128a0"), (1.00, "#9c4cc8")],
               "#12041d", "#8a45bb", "#a94fe0", "#e2b0ff"),
    "ash": ([(0.00, "#19161e"), (0.10, "#262630"), (0.30, "#33393f"), (0.58, "#3b4c4c"), (0.82, "#506a66"), (1.00, "#7e9a92")],
            "#0f1115", "#64807b", "#8a7fb0", "#c9d6e0"),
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


def _strand_strip(cv, rng, u0, u1, kind, seed, gain=1.0):
    """Un mechón pintado: color plano con degradado, un plano de sombra a un lado, pocas líneas finas y largas que siguen el pelo y
    el anillo de brillo en picos."""
    S = SIZE
    stops, dark, light, shine, core = PALETTE[kind]
    x0, x1 = u0 * S, u1 * S
    w = x1 - x0
    area = cv.shape([(x0, 0), (x1, 0), (x1, S), (x0, S)])
    clip = cv.full(area)

    def base(x, y):
        s = (x - x0) / w * 2 - 1
        t = np.broadcast_to(y / S, (y.shape[0], x.shape[1]))
        wob = 0.030 * np.sin(s * 3.1 + seed)               # el degradado no queda en una banda recta
        return _gradient(stops, np.clip(t + wob * np.sin(np.pi * t), 0, 1))

    cv.paint(area, base)
    X = lambda s: x0 + w * (s + 1) * 0.5

    def run(s0, s1, v0, v1, bow=0.0, n=18):
        """Línea que baja por el mechón de `s0` a `s1`, algo combada."""
        t = np.linspace(0, 1, n)
        return np.stack([X(s0 + (s1 - s0) * t + bow * np.sin(np.pi * t)), (v0 + (v1 - v0) * t) * S], axis=1)

    # Plano de sombra a un lado, con borde nítido, y otro de luz suave.
    lit = 1 if rng.random() < 0.5 else -1
    edge = run(-0.34 * lit, -0.52 * lit, -0.02, 1.02, 0.16 * rng.uniform(-1, 1))
    wall = np.array([(X(-1.1 * lit), 1.02 * S), (X(-1.1 * lit), -0.02 * S)])
    cv.paint(cv.soft(cv.shape(np.vstack([edge, wall])), 1.6), rgb(dark), 0.30, clip)
    glow = run(rng.uniform(0.15, 0.45) * lit, rng.uniform(0.25, 0.55) * lit, 0.22, 0.98, 0.08)
    cv.paint(cv.soft(cv.shape(brush(glow, spindle(w * 0.15, 0.8))), w * 0.045), rgb(light), 0.34, clip)
    # Gajos: franjas estrechas algo más oscuras que nacen en una línea.
    for _ in range(2):
        s = rng.uniform(-0.7, 0.7)
        v0 = rng.uniform(0.0, 0.35)
        line = run(s, s + rng.uniform(-0.16, 0.16), v0, min(v0 + rng.uniform(0.45, 0.75), 1.03), rng.uniform(-0.07, 0.07))
        cv.paint(cv.soft(cv.shape(brush(line, spindle(w * rng.uniform(0.045, 0.080), 0.7))), 1.2), rgb(dark), 0.24, clip)
    # Líneas: pocas, largas y afiladas.
    for s in np.linspace(-0.50, 0.50, 3) + rng.uniform(-0.18, 0.18, 3):
        v0 = rng.uniform(-0.05, 0.22)
        line = run(s, s + rng.uniform(-0.12, 0.12), v0, rng.uniform(0.70, 1.03), rng.uniform(-0.08, 0.08))
        thick = rng.uniform(1.0, 1.9)
        cv.paint(cv.shape(brush(line, lambda t, k=thick: k * (0.25 + 0.75 * np.sin(np.pi * min(t * 0.85 + 0.12, 1.0))))), rgb(dark), 0.78, clip)
    for _ in range(3):
        s, v0 = rng.uniform(-0.9, 0.9), rng.uniform(0.10, 0.70)
        cv.paint(cv.shape(brush(run(s, s + rng.uniform(-0.1, 0.1), v0, min(v0 + rng.uniform(0.18, 0.42), 1.02)), spindle(rng.uniform(0.6, 1.1)))), rgb(dark), 0.55, clip)
    for _ in range(2):
        s, v0 = rng.uniform(-0.8, 0.8), rng.uniform(0.25, 0.70)
        cv.paint(cv.shape(brush(run(s, s + rng.uniform(-0.08, 0.08), v0, min(v0 + rng.uniform(0.15, 0.35), 1.02)), spindle(rng.uniform(0.7, 1.3)))), rgb(light), 0.45, clip)

    # Anillo de brillo: banda fina con picos hacia abajo, en magenta; en el centro, un filo claro. Unas masas lo llevan más roto que otras.
    def band(teeth, up, down, shift, a=-1.02, b=1.02):
        s = np.linspace(a, b, teeth * 2 + 1)
        s[1:-1] += rng.uniform(-0.28, 0.28, teeth * 2 - 1) * (s[1] - s[0])
        mid = RING + shift + 0.010 * np.sin(s * 2.4 + seed)
        tall = np.where(np.arange(len(s)) % 2 == 1, 1.0, 0.0)
        top = mid - up * (0.20 + 0.80 * tall * rng.uniform(0.3, 1.0, len(s)))
        low = mid + down * (0.10 + 0.90 * tall * rng.uniform(0.25, 1.0, len(s)))
        side = lambda v: np.stack([X(s), v * S], axis=1)
        curve = lambda q: np.concatenate([bezier(tuple(p0), (p0[0] * 0.5 + p1[0] * 0.5, p0[1] * 0.82 + p1[1] * 0.18), tuple(p1), n=7)[:-1] for p0, p1 in zip(q, q[1:])] + [q[-1:]])
        return np.concatenate([curve(side(top)), curve(side(low))[::-1]])

    n = 5 if kind == "crimson" else 4
    cv.paint(cv.soft(cv.shape(band(n, 0.060, 0.090, 0.0)), 16.0), rgb(light), 0.40 * gain, clip)
    a, b = sorted((rng.uniform(-1.02, -0.5), rng.uniform(0.4, 1.02))) if gain < 0.7 else (-1.02, 1.02)
    cv.paint(cv.soft(cv.shape(band(n, 0.016, 0.044, 0.0, a, b)), 0.8), rgb(shine), 0.80 * gain, clip)
    cv.paint(cv.soft(cv.shape(band(n + 1, 0.004, 0.012, -0.002, a * 0.9, b * 0.9)), 0.8), rgb(core), 0.45 * gain, clip)
    # Contorno lateral.
    for s in (-1, 1):
        cv.paint(cv.shape([(X(s) - 3.2, 0), (X(s) + 3.2, 0), (X(s) + 3.2, S), (X(s) - 3.2, S)]), rgb(dark), 0.55, clip)


def _box(name):
    u0, v0, u1, v1 = SWATCH[name]
    return u0 * SIZE, v0 * SIZE, u1 * SIZE, v1 * SIZE


def paint_petal(cv, rng, box, stops, line, rim):
    """Pétalo: b = 0 en la base (oscura) y 1 en el borde. Color plano con poco degradado, un plano de sombra de borde nítido, dos
    pliegues finos y un filo claro delgado."""
    x0, y0, x1, y1 = box
    w, h = x1 - x0, y1 - y0
    area = cv.shape([(x0, y0), (x1, y0), (x1, y1), (x0, y1)])
    clip = cv.full(area)
    P = lambda a, b: (x0 + w * a, y0 + h * b)

    def base(x, y):
        a, b = (x - x0) / w * 2 - 1, (y - y0) / h
        t = np.broadcast_to(b, (y.shape[0], x.shape[1])) - 0.10 * np.abs(a) ** 2
        return _gradient(stops, np.clip(t, 0, 1))

    cv.paint(area, base)
    shade = spline([P(-0.05, 0.70), P(0.16, 0.60), P(0.36, 0.64), P(0.62, 0.50), P(0.84, 0.58), P(1.05, 0.44)], 10)
    cv.paint(cv.soft(cv.shape(np.vstack([shade, [P(1.05, -0.05), P(-0.05, -0.05)]])), 2.0), rgb(stops[0][1]), 0.40, clip)
    for a0, a1, v0, v1, half in ((0.30, 0.16, 0.30, 0.86, 1.6), (0.70, 0.80, 0.42, 0.93, 1.3)):
        cv.paint(cv.shape(brush(bezier(P(0.5 + (a0 - 0.5) * 0.4, v0), P(a0, (v0 + v1) / 2), P(a1, v1), n=16), spindle(half, 0.6))), rgb(line), 0.60, clip)
    cv.paint(cv.soft(cv.shape([P(-0.02, 0.900), P(1.02, 0.900), P(1.02, 1.04), P(-0.02, 1.04)]), 9.0), rgb(rim), 0.16, clip)
    cv.paint(cv.shape([P(-0.02, 0.984), P(1.02, 0.984), P(1.02, 1.04), P(-0.02, 1.04)]), rgb(rim), 0.62, clip)
    for a in (0.0, 1.0):
        cv.paint(cv.soft(cv.shape([P(a - 0.030, -0.02), P(a + 0.030, -0.02), P(a + 0.030, 0.98), P(a - 0.030, 0.98)]), 2.0), rgb(line), 0.45, clip)


def paint_leaf(cv, rng, box):
    """Hoja plana en dos tonos: una mitad en luz y otra en sombra con borde quebrado, nervio oscuro y tres venas por lado."""
    x0, y0, x1, y1 = box
    w, h = x1 - x0, y1 - y0
    area = cv.shape([(x0, y0), (x1, y0), (x1, y1), (x0, y1)])
    clip = cv.full(area)
    stops = [(0.0, "#16211f"), (0.30, "#26393a"), (0.70, "#34504b"), (1.0, "#456a61")]
    P = lambda a, b: (x0 + w * a, y0 + h * b)
    cv.paint(area, lambda x, y: _gradient(stops, np.clip(0.30 + 0.62 * np.broadcast_to((y - y0) / h, (y.shape[0], x.shape[1])), 0, 1)))
    dark = spline([P(0.50, -0.05), P(0.52, 0.18), P(0.66, 0.34), P(0.58, 0.52), P(0.76, 0.66), P(0.66, 0.84), P(0.80, 1.05)], 8)
    cv.paint(cv.soft(cv.shape(np.vstack([dark, [P(1.05, 1.05), P(1.05, -0.05)]])), 1.6), rgb("#101a1b"), 0.48, clip)
    lit = spline([P(-0.05, 0.52), P(0.16, 0.60), P(0.30, 0.80), P(0.22, 1.05)], 8)
    cv.paint(cv.soft(cv.shape(np.vstack([lit, [P(-0.05, 1.05)]])), 1.6), rgb("#7ba396"), 0.38, clip)
    for k in range(3):
        v = 0.16 + 0.22 * k
        for sd in (-1, 1):
            line = bezier(P(0.5, v), P(0.5 + sd * 0.20, v + 0.06), P(0.5 + sd * 0.46, v + 0.24), n=14)
            cv.paint(cv.shape(brush(line, needle(1.7, 0.6))), rgb("#0b1212"), 0.50, clip)
    cv.paint(cv.shape(brush(np.array([P(0.5, 0), P(0.5, 1)]), 2.6)), rgb("#0b1212"), 0.80, clip)
    cv.paint(cv.shape([P(-0.02, 0), P(0.022, 0), P(0.022, 1), P(-0.02, 1)]), rgb("#a9c4ba"), 0.45, clip)


def paint_satin(cv, box, stops, bands):
    x0, y0, x1, y1 = box
    w = x1 - x0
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
            _strand_strip(cv, rng, u0, u1, kind, 1.3 * k + 0.4, (0.86, 0.42, 0.70, 0.30, 0.78, 0.50)[k % 6])
    paint_petal(cv, rng, _box("petal"), [(0.0, "#12021a"), (0.28, "#2c0440"), (0.52, "#4a0866"), (0.78, "#620b80"), (1.0, "#761092")], "#0e0116", "#d673e2")
    paint_petal(cv, rng, _box("petal_red"), [(0.0, "#2c0410"), (0.30, "#5f0a22"), (0.62, "#a01234"), (0.88, "#d5254c"), (1.0, "#f4536f")], "#2a0410", "#ff9fb4")
    paint_leaf(cv, rng, _box("leaf"))
    paint_satin(cv, _box("ribbon"), [(0.0, "#1d0a34"), (0.25, "#4a1b80"), (0.5, "#6d2cb4"), (0.75, "#421873"), (1.0, "#1a0930")], [(0.40, 0.05, "#a76bee", 0.75), (0.03, 0.03, "#e9b85a", 0.9), (0.97, 0.03, "#e9b85a", 0.9)])
    paint_satin(cv, _box("gold"), [(0.0, "#7a4a1a"), (0.25, "#c98f36"), (0.45, "#f6d98c"), (0.6, "#dca544"), (1.0, "#80501e")], [(0.45, 0.03, "#fff6d8", 0.9)])
    paint_satin(cv, _box("gem"), [(0.0, "#7a0520"), (0.4, "#ff2b55"), (0.6, "#ff7d9b"), (1.0, "#8c0828")], [(0.35, 0.05, "#fff2f5", 0.95)])
    paint_satin(cv, _box("scalp"), [(0.0, "#3d0414"), (1.0, "#4b061a")], [])
    color, a = cv.result(rgb("#5a0a24"))
    out = np.concatenate([color, np.ones_like(a)[..., None]], axis=-1)
    return pt.save_image(name, out, path)
