"""El logotipo de Ceniza y Luz.

La C es más grande y su trazo inferior no se cierra: se convierte en la hebra de luz, que recoge la segunda palabra y
sube hasta la chispa. Al otro lado, la última A se deshace en ceniza; las motas viajan hasta la chispa y se encienden
por el camino. Las letras van talladas a dos aguas y las ilumina la propia chispa.
"""

import numpy as np

import sdf

W, H = 640, 200
CREMA, LUZ, TINTA = sdf.srgb("#FFF6E4"), sdf.srgb("#FFD27A"), sdf.srgb("#14101F")
ASH, SHADE = sdf.srgb("#CFC3D6"), sdf.srgb("#B79FB4")
GOLD_SHADE, SPARK_CORE = sdf.srgb("#D98F45"), sdf.srgb("#FFFBEF")
SPARK = np.array((590.0, 97.0))
JOIN = 70.0  # donde el trazo de la C pasa a ser hebra
REACH = 16.0  # hasta dónde se conoce la distancia fuera de una letra (sombra y resplandor)

# letra, x de la izquierda de su tinta, línea base, altura de mayúscula, palabra
LETTERS = (("C", 12, 119, 108, "ash"), ("E", 115, 96, 80, "ash"), ("N", 188, 96, 80, "ash"), ("I", 271, 96, 80, "ash"),
           ("Z", 305, 96, 80, "ash"), ("A", 375, 96, 80, "ash"),
           ("y", 189.6, 159.9, 67.5, "and"), ("L", 257, 177, 70, "light"), ("U", 322, 177, 70, "light"), ("Z", 394, 177, 70, "light"))


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0.0, 1.0)
    return t * t * (3 - 2 * t)


class Picture:
    """Lienzo acumulado con color premultiplicado."""

    def __init__(self, ss):
        self.cv = sdf.Canvas(W, H, ss)
        self.rgb = np.zeros((*self.cv.x.shape, 3), np.float32)
        self.a = np.zeros(self.cv.x.shape, np.float32)

    def over(self, alpha, color, at=None):
        at = at or (slice(None), slice(None))
        keep = 1 - alpha
        self.rgb[at] = np.asarray(color, np.float32) * alpha[..., None] + self.rgb[at] * keep[..., None]
        self.a[at] = alpha + self.a[at] * keep

    def result(self):
        rgb, a = self.cv.reduce(self.rgb), self.cv.reduce(self.a)
        rgb = np.where(a[..., None] > 1e-4, rgb / np.maximum(a, 1e-4)[..., None], TINTA)
        return np.dstack((rgb, a))


def carve(cv, d, light, dark):
    """Talla a dos aguas: cada vertiente recibe más o menos luz según mire o no hacia la chispa."""
    gy, gx = np.gradient(d)
    n = np.maximum(np.hypot(gx, gy), 1e-6)
    lx, ly = SPARK[0] - cv.x, SPARK[1] + 60 - cv.y
    m = np.hypot(lx, ly)
    facing = (gx * lx + gy * ly) / (n * m)
    t = smooth(-0.75, 0.55, facing)[..., None]
    return dark * (1 - t) + light * t


def stroke_at(cv, d, x):
    """Centro y grosor del trazo inferior de la C en la vertical `x`."""
    ys = cv.y[:, 0][(d[:, int(x * cv.k) - cv.ix[0]] < 0) & (cv.y[:, 0] > 90)]
    return float(ys.mean()), float(ys.max() - ys.min())


def thread_path(start, slope):
    a = sdf.bezier(start, start + 40 * np.array((1, slope)), (124, 187), (204, 188.5), 60)
    b = sdf.bezier((204, 188.5), (340, 191), (452, 191), (514, 165), 80)[1:]
    c = sdf.bezier((514, 165), (553, 148.5), (577, 130), tuple(SPARK + (-1, 9)), 50)[1:]
    pts = np.vstack((a, b, c))
    s = np.concatenate(([0], np.cumsum(np.hypot(*np.diff(pts, axis=0).T))))
    return pts, s / s[-1]


def shatter(cv, d, rng):
    """Parte la última A en lascas. Devuelve lo que queda entero y las lascas sueltas (ventana, distancia, avance)."""
    x0, x1, y0, y1 = 371, 461, 12, 100
    step = 6.2
    seeds = np.array([(x + rng.uniform(-2.2, 2.2), y + rng.uniform(-2.2, 2.2))
                      for x in np.arange(x0, x1, step) for y in np.arange(y0, y1, step)])
    # Se deshace primero el borde derecho de la pata gruesa, y más cuanto más arriba.
    edge = 421 + (seeds[:, 1] - 16) * 0.44
    go = np.clip((seeds[:, 0] - edge + 9) / 15 + rng.uniform(-0.25, 0.25, len(seeds)), 0, 1.2)
    go[seeds[:, 0] < 410] = 0
    best, owner = np.full(cv.x.shape, np.inf, np.float32), np.zeros(cv.x.shape, int)
    for i, (sx, sy) in enumerate(seeds):
        q = (cv.x - sx) ** 2 + (cv.y - sy) ** 2
        near = q < best
        best[near], owner[near] = q[near], i
    whole = np.where(go[owner] <= 0.12, d, 1.0)
    pieces = []
    for i in np.flatnonzero(go > 0.12):
        s, g = seeds[i], go[i]
        move = np.array((2.0 + 30 * g ** 2.2, -1.0 - 13 * g ** 1.8)) * rng.uniform(0.6, 1.25, 2)
        ang, size = rng.uniform(-1, 1) * g * 1.3, 1 - 0.38 * min(g, 1)
        near = seeds[np.argsort(((seeds - s) ** 2).sum(axis=1))[1:12]]
        pieces.append((s, move, ang, size, near, g))
    return whole, pieces


def piece_distance(big, sample, piece):
    s, move, ang, size, near, _ = piece
    c = s + move
    cv = sdf.Canvas(W, H, big.ss, (c[0] - 9, c[1] - 9, c[0] + 9, c[1] + 9))
    co, si = np.cos(ang), np.sin(ang)
    dx, dy = (cv.x - c[0]) / size, (cv.y - c[1]) / size
    qx, qy = co * dx + si * dy + s[0], -si * dx + co * dy + s[1]
    cell = np.full(cv.x.shape, -9.0, np.float32)
    for o in near:
        n = (o - s) / np.linalg.norm(o - s)
        m = (o + s) / 2
        cell = np.maximum(cell, (qx - m[0]) * n[0] + (qy - m[1]) * n[1])
    return cv, np.maximum(cell + 0.3, sample(qx, qy)) * size


def flake(cv, x, y, r, ang, rng):
    """Mota de ceniza: una lasca de cuatro o cinco lados desiguales."""
    n = int(rng.integers(4, 6))
    t = ang + np.sort(rng.uniform(-0.35, 0.35, n) + np.arange(n) * 2 * np.pi / n)
    k = rng.uniform(0.65, 1.15, n) * r
    return sdf.polygon(cv, np.stack((x + np.cos(t) * k * 1.25, y + np.sin(t) * k * 0.85), axis=1))


def draw(outlines, ss=3):
    pic = Picture(ss)
    big = pic.cv
    rng = np.random.default_rng(611)
    letters, near_all, near_light = [], np.full(big.x.shape, REACH, np.float32), np.full(big.x.shape, REACH, np.float32)
    pieces, last = [], len([q for q in LETTERS if q[4] == "ash"]) - 1
    for i, (char, x, base, cap, word) in enumerate(LETTERS):
        rings = outlines.get(char)
        left = min(r[:, 0].min() for r in rings)
        rings = [(r - (left, 0)) * cap + (x, base) for r in rings]
        pts = np.vstack(rings)
        lo, hi = pts.min(axis=0) - REACH, pts.max(axis=0) + REACH
        cv = sdf.Canvas(W, H, ss, (*lo, *hi))
        d = sdf.polygon(cv, rings[0], rings[1:])
        if char == "C":  # el remate de abajo desaparece: ahí nace la hebra
            join = [stroke_at(cv, d, JOIN - g) for g in (0.5, 6.5)]
            d = np.maximum(d, np.minimum(cv.x - JOIN, cv.y - 78))
        solid = d
        if i == last:
            whole, pieces = shatter(cv, d, rng)

            def sample(qx, qy, cv=cv, d=d):
                ix = np.clip(np.round(qx * cv.k - 0.5 - cv.ix[0]).astype(int), 0, d.shape[1] - 1)
                iy = np.clip(np.round(qy * cv.k - 0.5 - cv.iy[0]).astype(int), 0, d.shape[0] - 1)
                return d[iy, ix]
            solid = whole
        letters.append((cv, d, solid, word))
        near_all[cv.slices] = np.minimum(near_all[cv.slices], np.where(solid < 0.9, d, np.maximum(d, 0.9)) if i == last else d)
        if word == "light":
            near_light[cv.slices] = np.minimum(near_light[cv.slices], d)

    (y1, thick), (y0, _) = join
    path, s = thread_path(np.array((JOIN - 0.5, y1)), (y1 - y0) / 6)
    radius = 0.5 * (4.0 + 1.7 * np.sin(np.pi * np.clip(s * 1.15, 0, 1)) - 3.6 * smooth(0.62, 1.0, s)
                    + (thick - 4.0) * smooth(0.09, 0.0, s))
    thread = sdf.ribbon(big, path[::2], radius[::2])
    echo = path + np.stack((np.zeros(len(s)), 5.5 * np.sin(np.pi * smooth(0.3, 0.95, s)) * -1), axis=1)
    pick = (s > 0.42) & (s < 0.93)
    second = sdf.ribbon(big, echo[pick][::2], (0.75 * np.sin(np.pi * (s[pick] - 0.42) / 0.51))[::2] - 0.05)
    spark = sdf.rhombus(big, *SPARK, 10, 18, 0.1)
    light = np.minimum(thread, spark)

    # Motas que van de la A a la chispa: ceniza al salir, brasa al llegar.
    flakes = []
    stream = sdf.bezier((456, 62), (494, 14), (558, 16), tuple(SPARK + (0, -20)), 200)
    for i in range(46):
        t = (i + rng.uniform(0, 1)) / 46
        spread = (1 - t) ** 0.7 * 19 + 1.5
        p = stream[int(t * 199)] + rng.normal(0, 0.55, 2) * spread
        p[1] = max(p[1], 9)
        r = (3.3 * (1 - t) ** 0.8 + 0.8) * rng.uniform(0.6, 1.2)
        flakes.append((p, r, t))

    # Sombra propia: despega el dibujo de cualquier fondo sin ponerle caja.
    near = np.minimum(np.minimum(near_all, light), second)
    border = np.minimum(np.minimum(big.x, W - big.x), np.minimum(big.y, H - big.y))
    fade = smooth(0, 9, border)  # nada llega cortado al borde de la imagen
    pic.over(0.55 * np.exp(-(np.maximum(near, 0) / 6.5) ** 2) * (near < REACH) * fade, TINTA)
    pic.over(0.30 * np.exp(-np.maximum(np.minimum(light, near_light + 1.5), 0) / 5.0) * fade, LUZ)
    halo = np.hypot(big.x - SPARK[0], big.y - SPARK[1])
    pic.over(0.42 * np.exp(-(halo / 17) ** 2) * fade, LUZ)

    for cv, d, solid, word in letters:
        if word == "light":
            up = smooth(108, 182, cv.y)[..., None]
            color = carve(cv, d, sdf.srgb("#FFE6AE") * (1 - up) + LUZ * up, LUZ * 0.45 + GOLD_SHADE * 0.55)
        else:
            color = carve(cv, d, CREMA, CREMA * 0.35 + SHADE * 0.65)
            if word == "ash":  # la C se calienta hacia la hebra y la palabra se enfría hacia la A
                warm = (smooth(70, 124, cv.y) * smooth(112, 60, cv.x))[..., None]
                color = color * (1 - warm) + LUZ * warm
        pic.over(cv.cover(solid), color, cv.slices)
    for piece in pieces:
        cv, d = piece_distance(big, sample, piece)
        g = min(piece[5], 1)
        pic.over(cv.cover(d), CREMA * (1 - 0.6 * g) + ASH * 0.6 * g, cv.slices)
    shapes = []
    for p, r, t in flakes:
        cv = sdf.Canvas(W, H, ss, (p[0] - 9, p[1] - 9, p[0] + 9, p[1] + 9))
        shapes.append((cv, flake(cv, *p, r, rng.uniform(0, 6.3), rng), float(smooth(0.35, 0.75, t))))
    for cv, d, _ in shapes:
        pic.over(0.5 * np.exp(-(np.maximum(d, 0) / 2.6) ** 2) * fade[cv.slices], TINTA, cv.slices)
    for cv, d, hot in shapes:
        pic.over(cv.cover(d), ASH * (1 - hot) + LUZ * hot, cv.slices)

    pic.over(big.cover(second), LUZ)
    u = smooth(60, 560, big.x)[..., None]
    pic.over(big.cover(thread), LUZ * (1 - u) + sdf.srgb("#FFE9B8") * u)
    pic.over(big.cover(spark), LUZ)
    # Cuatro facetas, cada una con su luz, y un corazón casi blanco.
    left, top = big.x < SPARK[0], big.y < SPARK[1]
    tone = np.where(left, np.where(top, 1.0, 0.35), np.where(top, 0.55, 0.0))[..., None]
    pic.over(big.cover(spark + 1.4), GOLD_SHADE * 0.35 + LUZ * 0.65 + (SPARK_CORE - GOLD_SHADE * 0.35 - LUZ * 0.65) * tone)
    pic.over(big.cover(sdf.rhombus(big, *SPARK, 4, 7.5)), SPARK_CORE)
    return pic.result()
