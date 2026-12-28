"""Ropa de Mara: vestido rosa con la falda de telar en franjas, mantón crudo al bies con flecos, cinta tejida, agujas en el recogido y, en
la cintura, los carretes y la lanzadera."""

import math

import numpy as np

import alba_cloth_paint as cp
import alba_outfit as ao
import body as bd
import cage as cg
import ciro_cloth_paint as cc
import ciro_outfit as co
import common as c
import folk_kit as fk
import ilse_outfit
import oren_outfit as oo
import paint as pt
from alba_cloth_paint import Chart, grad
from alba_outfit import cord, uv
from atlas import Atlas
from ciro_cloth_paint import _base, _wedge
from folk_kit import V, around, ball, cloth, lathe, section, sm
from paint import rgb, smooth, spindle

SIZE = 2048
CHARTS = {
    "skirt": (1.62, 0.80, 0.92), "bodice": (0.86, 0.42, 0.55), "shawl": (1.30, 0.42, 0.94), "sleeve": (0.42, 0.35, 0.82), "cuff": (0.38, 0.05, 0.9), "arm": (0.22, 0.17, 0.80), "sock": (0.40, 0.32, 0.45), "band": (0.66, 0.045, 1.6),
    "hand": (0.24, 0.19, 1.15), "nail": (0.020, 0.024, 1.0), "boot": (0.34, 0.30, 0.75), "sole": (0.55, 0.030, 0.5), "lining": (0.12, 0.12, 0.8), "belt": (0.84, 0.062, 0.85), "silver": (0.05, 0.12, 0.8), "fringe": (0.03, 0.10, 1.0),
    "brooch": (0.05, 0.05, 1.6), "wood": (0.06, 0.24, 0.9), "spool0": (0.15, 0.090, 0.7), "spool1": (0.15, 0.090, 0.7), "spool2": (0.15, 0.090, 0.7), "rose": (0.05, 0.05, 0.8),
}
ATLAS = Atlas(SIZE, CHARTS)

INK = "#2a0f1a"
ROSE = [(0.0, "#6e2439"), (0.35, "#a13f5d"), (0.65, "#c05874"), (1.0, "#e58fa2")]
PLUM = [(0.0, "#481a2b"), (0.35, "#6b2840"), (0.65, "#86385a"), (1.0, "#b9688a")]
CREAM = [(0.0, "#b3946c"), (0.35, "#e0c298"), (0.65, "#f3dcb8"), (1.0, "#fff4dc")]
OCHRE = [(0.0, "#94591a"), (0.35, "#cc8930"), (0.65, "#e6aa4a"), (1.0, "#ffd88c")]
TEAL = [(0.0, "#1f5450"), (0.35, "#3a817b"), (0.65, "#56a39c"), (1.0, "#93d0c6")]
HIDE = [(0.0, "#2c1812"), (0.35, "#4f3022"), (0.65, "#6c4632"), (1.0, "#a17555")]
WOOD = [(0.0, "#5e3a1c"), (0.40, "#96622f"), (0.70, "#bb8648"), (1.0, "#e6bc82")]
BRONZE = [(0.0, "#61380f"), (0.40, "#b0742c"), (0.70, "#dca452"), (1.0, "#ffe2a4")]
KNIT = [(0.0, "#241a20"), (0.35, "#3b2b34"), (0.65, "#51404a"), (1.0, "#7a6672")]
SKIRT_Z, BODICE_Z = (0.270, 1.050), (0.990, 1.410)


def skirt_fold(a, t):
    """Tablas de la falda: nacen fruncidas en la cintura y se abren hacia el bajo."""
    k = smooth(0.06, 0.62, t)
    return 0.0165 * k * np.sin(13 * a + 0.5 * np.sin(2 * a)) + 0.0026 * np.sin(27 * a + 1) * np.exp(-((t - 0.09) / 0.09) ** 2)


def shawl_fold(a, t):
    return 0.0075 * t * np.sin(8 * a + 5 * t) + 0.0028 * t * np.sin(17 * a - 3 * t + 1)


def sleeve_fold(s, a):
    return 0.0050 * np.sin(s * 56 + 2.3 * np.cos(a - 0.4)) * smooth(0.03, 0.10, s) * smooth(0.35, 0.30, s) + 0.0024 * np.sin(8 * a) * smooth(0.24, 0.32, s)


def bodice_fold(a, z):
    return 0.0026 * np.sin(z * 44 + 2.0 * np.sin(2 * a + 1)) * smooth(1.33, 1.24, z) + 0.0024 * np.sin(15 * a) * smooth(1.12, 1.05, z)


def params():
    p = bd.alba_params()
    p.update(sleeve_end=9.0, bracer=(9.0, 9.0), boot_top=9.0)
    p["torso"] = [(z, x * 1.10, f * 1.10, bk * 1.10, y, e) if z < 1.37 else (z, x, f, bk, y, e) for z, x, f, bk, y, e in p["torso"]]
    return p


# ---------------------------------------------------------------------------
# Malla
# ---------------------------------------------------------------------------

def skirt(p):
    b, ts, C = c.Builder(), np.concatenate([np.linspace(0, .16, 5, endpoint=False), np.linspace(.16, 1, 16)]), 72
    P = []
    for t in ts:
        z = cg.lerp(SKIRT_Z[1], SKIRT_Z[0], t)
        rx, rf, rb, yc = section(p, max(z, .90))
        k = sm(0, 1, t) ** .85
        P.append(around(lambda a, z=z, t=t: z + .055 * t * max(0, math.cos(a - .5)), cg.lerp(rx, .285, k) + .012, cg.lerp(rf, .245, k) + .012, cg.lerp(rb, .285, k) + .012, cg.lerp(yc, .012, k), C, lambda a, t=t: skirt_fold(a, t)))
    cloth(b, P, lambda i, j: uv("skirt", j / C, 1 - ts[i]), c.OUTFIT, fk.skirt_weights, lining=(14, "lining", c.OUTFIT_DARK, 0.42), thick=0.005)
    return fk.seal(b, "skirt")


def bodice(p):
    b, zs, C = c.Builder(), np.linspace(BODICE_Z[1], BODICE_Z[0], 11), 34
    P = []
    for z in zs:
        k = sm(1.300, 1.402, z)
        rx, rf, rb, yc = section(p, min(z, 1.33))
        P.append(around(lambda a, z=z, k=k: z - 0.004 * k * max(0.0, math.cos(a)), cg.lerp(rx, .0385, k ** 1.3) + .010, cg.lerp(rf, .0370, k) + .010, cg.lerp(rb, .0410, k) + .010, cg.lerp(yc, .010, k), C, lambda a, z=z: bodice_fold(a, z), e=2.3))
    wf = lambda q: bd.spine_weights(q.z)
    cloth(b, P, lambda i, j: uv("bodice", j / C, 1 - i / 10), c.OUTFIT, wf)
    cord(b, P[0], 0.0042, wf, sides=6, closed=True, chart="fringe", region=c.ACCENT, tile=0.10)
    return fk.seal(b, "bodice")


SLEEVE = [(0.000, .0030, 0), (0.0005, .0220, 0), (0.004, .0370, 0), (0.014, .0460, 0), (0.030, .0510, 0), (0.060, .0535, 0), (0.100, .0545, 0), (0.140, .0545, 0), (0.180, .0550, 0), (0.220, .0560, 0), (0.255, .0580, .002), (0.290, .0610, .004), (0.320, .0620, .004), (0.340, .0560, .001), (0.350, .0500, 0)]
CUFF = [(0.344, .0480, 0), (0.346, .0570, 0), (0.354, .0600, 0), (0.366, .0600, 0), (0.374, .0560, 0), (0.373, .0470, 0), (0.362, .0400, 0)]


def sleeves(p):
    b = c.Builder()
    for sx in (1, -1):
        fk.sleeve(b, p, sx, SLEEVE, "sleeve", c.OUTFIT, cols=24, fold=lambda s, a: float(sleeve_fold(s, a)), s_range=(0.0, 0.350))
        fk.sleeve(b, p, sx, CUFF, "cuff", c.ACCENT, cols=24)
        fk.forearm(b, p, sx, 0.345)
    return fk.seal(b, "sleeves")


def _edge(a):
    return 1.115 + .165 * math.sin(a - .35)


def shawl(p):
    """Mantón al bies: cubre el hombro derecho y cae en punta; con flecos y un broche."""
    b, C, ts = c.Builder(), 70, np.linspace(0, 1, 14)
    P = []
    for t in ts:
        P.append(around(lambda a, t=t: cg.lerp(1.416, _edge(a), t) - .050 * max(0, math.cos(a)) * (1 - t) + 0.010 * math.sin(math.pi * min(t * 4, 1)), cg.lerp(.061, .266, min(1, t * 1.7) ** .40) - .050 * sm(.55, 1, t),
                        cg.lerp(.057, .150, t ** .50), cg.lerp(.058, .144, t ** .50), .006, C, lambda a, t=t: shawl_fold(a, t), e=2.0 + 1.2 * sm(.1, .5, t)))
    wf = fk.shoulder_weights(.11, .20)
    N = cloth(b, P, lambda i, j: uv("shawl", j / C, 1 - ts[i]), c.ACCENT, wf, lining=(5, "lining", c.ACCENT, 0.5), thick=0.0050)
    cord(b, [V(q) + V(N[0, j]) * 0.001 for j, q in enumerate(P[0])], 0.0050, wf, sides=5, closed=True, chart="fringe", region=c.ACCENT, tile=0.10)
    for j in range(C):                                                                     # flecos finos, cada uno con su caída
        q, w = V(P[-1][j]), wf(V(P[-1][j]))
        e, ln = V((q.x, q.y, 0)).normalized(), .070 + .016 * math.sin(j * 2.4) * math.sin(j * 0.7 + 1)
        side = e.cross(V((0, 0, 1))) * (.0045 * math.sin(j * 1.9))
        pts = [q + V((0, 0, .008)), q + e * .005 - V((0, 0, .012)), q + e * .006 + side - V((0, 0, ln * .60)), q + e * .003 + side * .4 - V((0, 0, ln))]
        cord(b, pts, lambda t: (0.0030, 0.0042, 0.0033, 0.0016)[min(int(t * 3 + .5), 3)], lambda q, w=w: w, sides=4, chart="fringe", region=c.ACCENT, tile=0.20)
    # Broche de bronce con su piedra.
    q, n = V((-.080, -.1080, 1.300)), V((-.20, -1, .10)).normalized()
    x = V((1, 0, 0))
    x = (x - n * x.dot(n)).normalized()
    fr, w = (x, n.cross(x), n), {"spine_03": 1.0}
    ao.dome(b, q, (.0235, .0235, .0085), fr, w, chart="brooch", region=c.BOOTS, rings=4, segs=18)
    ao.dome(b, q + n * .0062, (.0105, .0105, .0085), fr, w, chart="rose", region=c.OUTFIT, rings=4, segs=12)
    return fk.seal(b, "shawl")


def legs(p):
    b = c.Builder()
    for sx in (1, -1):
        zs = [.500, .440, .390, .340, .290, .245, .215, .192, .178]
        fk.limb(b, p, sx, zs, [.0520, .0510, .0530, .0560, .0555, .0540, .0560, .0555, .0520], "sock", c.PANTS, cols=20, fold=lambda a, z: 0.0024 * math.sin(z * 120 + a) * sm(.26, .22, z))
    return fk.seal(b, "legs")


def belt(p):
    b = c.Builder()
    rx, rf, rb, yc = section(p, 1.030)
    n = 56
    P = around(1.030, rx + .0215, rf + .0215, rb + .0215, yc, n)
    wf = lambda q: bd.spine_weights(1.030)
    co.strap(b, P, [V((q.x, q.y - yc, 0)) for q in P], 0.058, 0.0055, wf, chart="belt", region=c.BOOTS, closed=True, tile=0.84)
    co.buckle(b, P[0] + V((0, -.0045, 0)), V((1, 0, 0)), V((0, 0, 1)), V((0, -1, 0)), 0.056, 0.070, wf, r=0.0032)
    # Carretes: madera, hilo y el cordón del que cuelgan.
    w = {"pelvis": 1.0}
    wp = lambda q: w
    for k, a in enumerate((38, 57, 76)):
        a = math.radians(a)
        q = V((math.sin(a) * (rx + .066), yc - math.cos(a) * (rf + .066), .955 - .010 * (k % 2)))
        top = V((math.sin(a) * (rx + .027), yc - math.cos(a) * (rf + .027), 1.006))
        cord(b, [top, top.lerp(q + V((0, 0, .044)), .5) + V((0, 0, .006)), q + V((0, 0, .044))], 0.0026, wp, sides=5, chart="fringe", region=c.ACCENT)
        lathe(b, q, [(-.044, 0), (-.0435, .023), (-.0345, .0245), (-.0310, .0170)], V((0, 0, 1)), "wood", c.BOOTS, w, segs=14)
        lathe(b, q, [(-.0310, .0165), (-.0270, .0215), (0, .0240), (.0270, .0215), (.0310, .0165)], V((0, 0, 1)), f"spool{k}", c.OUTFIT, w, segs=14)
        lathe(b, q, [(.0310, .0170), (.0345, .0245), (.0435, .023), (.044, 0)], V((0, 0, 1)), "wood", c.BOOTS, w, segs=14)
    # Lanzadera, a la cadera derecha.
    q = V((-.190, -.092, .915))
    cord(b, [q + V((0, 0, .095)), q + V((.002, -.003, .050)), q + V((.004, -.006, 0)), q + V((.002, -.003, -.050)), q + V((0, 0, -.095))], lambda t: .0035 + .0200 * math.sin(math.pi * t), wp, sides=10, chart="wood", region=c.BOOTS, flat=.55, tile=.19)
    cord(b, [V((-.152, -.066, 1.012)), V((-.172, -.082, 1.016)), q + V((0, 0, .090))], 0.0024, wp, sides=5, chart="fringe", region=c.ACCENT)
    return fk.seal(b, "belt")


def band():
    """Cinta de telar en la frente, por encima de las raíces."""
    b, C = c.Builder(), 52
    P = []
    for t, off in ((0.0, .0125), (0.02, .0172), (0.25, .0192), (0.5, .0196), (0.75, .0192), (0.98, .0172), (1.0, .0125)):
        row = []
        for j in range(C):
            a = 360 * j / C
            cs = math.cos(math.radians(a))
            row.append(fk.D((a + 180) % 360 - 180, 33 + 9 * cs - 17 * (1 - cs) - 12 * (t - .5), off - 0.0014 * (1 - cs) / 2))
        P.append(row)
    cloth(b, P, lambda i, j: uv("band", j / C, 1 - (0.0, 0.02, 0.25, 0.5, 0.75, 0.98, 1.0)[i]), c.ACCENT, lambda q: {"head": 1.0}, out=lambda q: V((q.x, q.y - .02, 0)))
    return fk.seal(b, "band")


def needles(ctr):
    """Dos agujas de tejer cruzadas en el recogido, con su bola."""
    b, w = c.Builder(), {"head": 1.0}
    for t, up in ((38, .075), (-34, .060)):
        d, q = V((math.sin(math.radians(t)), .05, math.cos(math.radians(t)))).normalized(), ctr + V((0, .010, 0))
        cord(b, [q + d * s for s in (-.108, -.100, 0, .150, .150 + up)], lambda k: 0.0014 if k < 0.05 else 0.0048, lambda q: w, sides=7, chart="wood", region=c.BOOTS, tile=.30)
        ball(b, q + d * (.155 + up), (.0112, .0112, .0112), "brooch", c.ACCENT, w, rings=6, segs=10, spot=(0.40, 0.62))
    return fk.seal(b, "needles")


def pieces(p):
    return [skirt(p), bodice(p), sleeves(p), shawl(p), legs(p), belt(p), fk.hands(p, (0.98, 1.03, 1.04)), oo.boots(p)]


# ---------------------------------------------------------------------------
# Pintura
# ---------------------------------------------------------------------------

def _slope(fn, u, v, eu, ev):
    return (fn(u + eu, v) - fn(u - eu, v)) / 2, (fn(u, v + ev) - fn(u, v - ev)) / 2


def _loom(ch, step, op=0.10, color=INK):
    """Pasadas del telar: líneas finas seguidas."""
    for b in np.arange(step / ch.hm / 2, 1, step / ch.hm):
        ch.line([(0, b), (0.5, b), (1, b)], 0.22, color, op, n=2)


def _slubs(ch, n, dark, light, op=0.22):
    for k in range(n):
        a, b, ln = ch.rng.random(), ch.rng.random(), ch.rng.uniform(4, 14) / 1000
        ch.line([(a, b), (a + ln / ch.wm / 2, b), (a + ln / ch.wm, b)], 0.35, dark if k % 2 else light, op, n=2)


def _diamond(ch, a, b, w, h, color, op=1.0):
    """Rombo; medidas en milímetros."""
    q = ch.px([(a, b)])[0]
    ch.cv.paint(ch.cv.shape(q + np.array([(0, h), (w, 0), (0, -h), (-w, 0)]) * ch.k), rgb(color), op, ch.clip)


def _skirt(ch):
    """Las franjas del telar siguen las tablas: cada color se aclara y se oscurece con el mismo pliegue."""
    def tone(a, b):
        t = 1 - b
        du, _ = _slope(skirt_fold, a * 2 * np.pi, t, 0.02, 0.01)
        return np.clip(0.56 - 46 * du + 9 * skirt_fold(a * 2 * np.pi, t), 0, 1)

    ch.fill(lambda a, b: grad(ROSE, tone(a, b)))
    B = lambda t: 1 - t

    def stripe(t0, t1, stops, mask=None):
        edge = 0.0012
        on = lambda a, b: smooth(B(t1) - edge, B(t1) + edge, b) * smooth(B(t0) + edge, B(t0) - edge, b) * (mask(a, b) if mask else 1.0)
        for lo, hi, k in ((None, None, 2), (0.50, 0.24, 0), (0.60, 0.86, 3)):
            ch.tint(lambda a, b, lo=lo, hi=hi: on(a, b) * (1.0 if lo is None else smooth(lo, hi, tone(a, b))), stops[k][1], 1.0 if lo is None else 0.85)

    N = 40                                                                                # módulos del dibujo en la vuelta
    cell = lambda a: (a * N) % 1.0
    stripe(.346, .385, CREAM)
    stripe(.423, .462, CREAM)
    stripe(.577, .615, OCHRE)
    stripe(.692, .731, OCHRE)
    stripe(.615, .692, PLUM)
    for row in (0, 1):
        stripe(.615 + .0385 * row, .6535 + .0385 * row, TEAL, lambda a, b, row=row: ((np.floor(a * N * 2) + row) % 2 < 0.5).astype(float))
    stripe(.808, 1.0, PLUM)
    n = 26
    for i, half in enumerate((0.18, 0.34, 0.50)):                                         # almenas crudas
        stripe(.808 + .0385 * i, .8465 + .0385 * i, CREAM, lambda a, b, half=half: (np.abs((a * n) % 1.0 - 0.5) < half + (0.001 if half == 0.5 else 0)).astype(float))
    stripe(.945, .958, OCHRE)
    for k in range(N):                                                                    # rombos entre las dos franjas crudas y bajo el ajedrez
        _diamond(ch, (k + 0.5) / N, B(.404), 7.5, 9.5, OCHRE[2][1] if k % 2 else TEAL[2][1], 0.95)
        _diamond(ch, (k + 0.5) / N, B(.404), 3.2, 4.2, CREAM[2][1], 0.95)
        _diamond(ch, (k + 0.5) / N, B(.770), 8.5, 11.0, CREAM[1][1], 0.92)
        _diamond(ch, (k + 0.5) / N, B(.770), 4.6, 6.2, PLUM[2][1], 0.95)
        _diamond(ch, (k + 0.0) / N, B(.770), 2.4, 3.2, OCHRE[2][1], 0.95)
        _diamond(ch, (k + 0.5) / N, B(.520), 3.0, 4.0, ROSE[3][1], 0.70)
        _diamond(ch, (k + 0.0) / N, B(.500), 2.0, 2.6, CREAM[1][1], 0.70)
    for t in (.346, .385, .423, .462, .577, .615, .692, .731, .808, .923):
        ch.line([(a, B(t)) for a in np.linspace(0, 1, 60)], 0.45, INK, 0.45)
    _loom(ch, 2.6, 0.13)
    _slubs(ch, 900, INK, ROSE[3][1], 0.16)
    ch.tint(lambda a, b: smooth(-0.006, -0.0155, skirt_fold(a * 2 * np.pi, 1 - b)), INK, 0.40)
    ch.tint(lambda a, b: smooth(0.90, 0.985, b), INK, 0.62)
    for k in range(27):
        _wedge(ch, (k + 0.5) / 27, 0.945, 0.004 * math.sin(k * 2.1), -0.10 - 0.05 * math.sin(k * 1.7), 3.4, INK, ROSE[3][1], 0.46)
    for a in (0.25, 0.75):
        ch.line([(a, 0.0), (a, 0.5), (a, 0.97)], 0.5, INK, 0.5)
    ch.seam([(a, 0.014) for a in np.linspace(0, 1, 50)], dark=INK, light=PLUM[3][1], stitch=True)


def _bodice(ch):
    """a = 0 delante."""
    def tone(a, b):
        t, z = a * 2 * np.pi, BODICE_Z[0] + (BODICE_Z[1] - BODICE_Z[0]) * b
        du, dv = _slope(bodice_fold, t, z, 0.03, 0.003)
        return grad(ROSE, np.clip(0.56 - 60 * du - 90 * dv + 12 * bodice_fold(t, z), 0, 1))

    ch.fill(tone)
    _slubs(ch, 300, INK, ROSE[3][1], 0.20)
    ch.tint(lambda a, b: smooth(0.24, 0.10, b), INK, 0.55)
    ch.tint(lambda a, b: smooth(0.62, 0.86, b), INK, 0.42)                                 # sombra del mantón
    for a in (0.25, 0.75):
        ch.seam([(a, 0.0), (a, 0.4), (a, 0.75)], dark=INK, light=ROSE[3][1], stitch=True)


def _shawl(ch):
    F = lambda a, b: shawl_fold(a * 2 * np.pi, 1 - b)

    def tone(a, b):
        du, _ = _slope(shawl_fold, a * 2 * np.pi, 1 - b, 0.03, 0.01)
        return np.clip(0.60 - 58 * du + 14 * F(a, b), 0, 1)

    ch.fill(lambda a, b: grad(CREAM, tone(a, b)))

    def stripe(b0, b1, stops):
        on = lambda a, b: smooth(b0 - .0015, b0 + .0015, b) * smooth(b1 + .0015, b1 - .0015, b)
        for lo, hi, k in ((None, None, 2), (0.52, 0.28, 0), (0.64, 0.88, 3)):
            ch.tint(lambda a, b, lo=lo, hi=hi: on(a, b) * (1.0 if lo is None else smooth(lo, hi, tone(a, b))), stops[k][1], 1.0 if lo is None else 0.80)

    stripe(.045, .110, PLUM)
    stripe(.175, .245, OCHRE)
    stripe(.315, .385, PLUM)
    n = 46
    for k in range(n):
        a = (k + 0.5) / n
        _diamond(ch, a, .280, 7.0, 8.0, TEAL[2][1] if k % 2 else ROSE[2][1], 0.95)
        _diamond(ch, a, .280, 2.8, 3.4, CREAM[3][1], 0.95)
        _diamond(ch, a, .350, 5.0, 6.0, CREAM[1][1], 0.92)
        _diamond(ch, a, .078, 4.4, 5.4, OCHRE[2][1], 0.92)
        _diamond(ch, a + 0.5 / n, .440, 3.0, 4.6, PLUM[2][1], 0.85)
        _diamond(ch, a + 0.5 / n, .142, 2.6, 3.4, ROSE[2][1], 0.85)
    for b_ in (.045, .110, .175, .245, .315, .385):
        ch.line([(a, b_) for a in np.linspace(0, 1, 60)], 0.45, INK, 0.45)
    _loom(ch, 2.8, 0.16, CREAM[0][1])
    _slubs(ch, 700, CREAM[0][1], CREAM[3][1], 0.40)
    ch.tint(lambda a, b: smooth(-0.003, -0.0078, F(a, b)), CREAM[0][1], 0.55)
    ch.tint(lambda a, b: smooth(0.90, 1.0, b), CREAM[0][1], 0.60)
    for k in range(17):
        _wedge(ch, (k + 0.4) / 17, 0.93, 0.012 * math.sin(k * 2.3), -0.20 - 0.10 * math.sin(k * 1.9), 3.6, CREAM[0][1], CREAM[3][1], 0.55)
    for k in range(70):                                                               # nudos de los flecos
        q = ch.px([(k / 70, 0.012)])[0]
        ch.cv.paint(ch.cv.ellipse(q[0], q[1], 2.8 * ch.k, 2.4 * ch.k, n=14), rgb(CREAM[0][1]), 0.8, ch.clip)


def _sleeve(ch):
    """a = 0.5 fuera; b = 0 en el hombro."""
    def tone(a, b):
        t, s = (a - 0.5) * 2 * np.pi, 0.350 * b
        du, dv = _slope(lambda u, v: sleeve_fold(v, u), t, s, 0.04, 0.003)
        return grad(ROSE, np.clip(0.56 - 36 * du + 66 * dv + 14 * sleeve_fold(s, t), 0, 1))

    ch.fill(tone)
    D, L = ROSE[0][1], ROSE[3][1]
    _loom(ch, 2.8, 0.12)
    _slubs(ch, 260, INK, L, 0.20)
    ch.tint(lambda a, b: smooth(0.30, 0.46, np.abs(a - 0.5)), D, 0.55)
    ch.tint(lambda a, b: smooth(0.93, 1.0, b), INK, 0.60)
    for k in range(9):
        _wedge(ch, (k + 0.5) / 9, 0.95, 0.02 * math.sin(k * 1.9), -0.15 - 0.06 * math.sin(k * 2.6), 3.8, D, L, 0.52)
    for q in ((0.62, 0.44, 0.10, 0.12, 4.4), (0.40, 0.50, -0.12, 0.10, 4.2), (0.52, 0.62, 0.14, 0.08, 4.0), (0.34, 0.68, 0.12, 0.07, 3.8)):
        _wedge(ch, *q, D, L, 0.48)


def _cuff(ch):
    ch.fill(lambda a, b: grad(CREAM, np.clip(0.60 + 0.24 * np.sin(b * 10), 0, 1)))
    _slubs(ch, 120, CREAM[0][1], CREAM[3][1], 0.4)
    for k in range(20):
        _diamond(ch, (k + 0.5) / 20, 0.52, 5.0, 6.0, PLUM[2][1] if k % 2 else OCHRE[2][1], 0.95)
    ch.tint(lambda a, b: smooth(0.16, 0.0, b) + smooth(0.86, 1.0, b), CREAM[0][1], 0.75)


def _arm(ch, skin):
    ch.fill(lambda a, b: np.broadcast_to(rgb(skin), a.shape + (3,)))
    ch.tint(lambda a, b: smooth(0.30, 0.04, b), "#7a4331", 0.85)
    ch.tint(lambda a, b: smooth(0.26, 0.44, np.abs(a - 0.5)) * smooth(0.95, 0.70, b), "#a2654a", 0.50)
    ch.line([(0.50, 0.40), (0.51, 0.58), (0.51, 0.78)], spindle(2.8), "#e4aa82", 0.45, soft=1.6)


def _band(ch):
    """Cinta de telar: cuadros rosa y ocre entre dos orillos crudos, con un hilo turquesa."""
    ch.fill(lambda a, b: grad(CREAM, np.clip(0.62 + 0.10 * np.sin(a * 90), 0, 1)))
    n = 28
    for k in range(n):
        s = OCHRE if k % 2 else ROSE
        ch.poly([(k / n, 0.24), ((k + 1) / n, 0.24), ((k + 1) / n, 0.76), (k / n, 0.76)], s[2][1])
        ch.poly([(k / n, 0.24), ((k + 1) / n, 0.24), ((k + 1) / n, 0.36), (k / n, 0.36)], s[0][1], 0.45)
        _diamond(ch, (k + 0.5) / n, 0.5, 5.0, 7.0, CREAM[2][1] if k % 2 else PLUM[2][1], 0.95)
    for b_ in (0.24, 0.76):
        ch.line([(a, b_) for a in np.linspace(0, 1, 40)], 1.1, TEAL[1][1], 0.95)
    for k in range(110):
        ch.line([(k / 110, 0.03), (k / 110, 0.5), (k / 110, 0.97)], 0.18, INK, 0.16, n=2)
    ch.tint(lambda a, b: smooth(0.12, 0.0, b) + smooth(0.90, 1.0, b), CREAM[0][1], 0.65)


def _sock(ch):
    ch.fill(lambda a, b: grad(KNIT, np.clip(0.54 + 0.20 * np.sin(a * 2 * np.pi * 26) + 0.12 * np.sin(b * 40), 0, 1)))
    ch.tint(lambda a, b: smooth(0.55, 0.85, b), INK, 0.60)


def _belt(ch):
    _base(ch, HIDE, 0.58, 0.06)
    for k in range(60):
        a, b, t = ch.rng.random(), ch.rng.random(), ch.rng.uniform(0, 6.3)
        ch.line([(a, b), (a + 0.008 * math.cos(t), b + 0.10 * math.sin(t))], spindle(0.45), HIDE[3][1] if k % 3 else HIDE[0][1], 0.32, n=2)
    ch.tint(lambda a, b: smooth(0.20, 0.04, b), INK, 0.60)
    ch.tint(lambda a, b: smooth(0.84, 0.95, b), HIDE[3][1], 0.45)
    for b_ in (0.13, 0.87):
        ch.seam([(a, b_) for a in np.linspace(0, 1, 40)], dark=HIDE[0][1], light=CREAM[1][1], stitch=True)
    for k in range(26):                                                                    # repujado: rombos y puntos
        a = (k + 0.5) / 26
        _diamond(ch, a, 0.5, 8.5, 11.0, HIDE[0][1], 0.85)
        _diamond(ch, a, 0.52, 5.5, 7.5, HIDE[2][1], 0.90)
        _diamond(ch, (k + 1.0) / 26, 0.5, 2.0, 2.6, HIDE[0][1], 0.85)


def _fringe(ch):
    ch.fill(lambda a, b: grad(CREAM, np.clip(0.58 + 0.30 * np.sin(b * 30 + a * 2 * np.pi), 0, 1)))
    for k in range(12):
        ch.line([(0, k / 12), (0.5, k / 12 + 0.04), (1, k / 12 + 0.08)], 0.5, CREAM[0][1], 0.65)


def _brooch(ch):
    r = lambda a, b: np.hypot(a - 0.5, b - 0.5)
    ch.fill(lambda a, b: grad(BRONZE, np.clip(0.62 + 0.30 * np.sin(r(a, b) * 40) + 0.35 * (b - a), 0, 1)))
    for k in range(12):
        t = 2 * np.pi * k / 12
        q = ch.px([(0.5 + 0.36 * math.cos(t), 0.5 + 0.36 * math.sin(t))])[0]
        ch.cv.paint(ch.cv.ellipse(q[0], q[1], 1.7 * ch.k, 1.7 * ch.k, n=12), rgb(BRONZE[0][1]), 0.9, ch.clip)
        ch.cv.paint(ch.cv.ellipse(q[0] - 0.4 * ch.k, q[1] + 0.4 * ch.k, 0.9 * ch.k, 0.9 * ch.k, n=10), rgb(BRONZE[3][1]), 0.9, ch.clip)


def _spool(ch, stops):
    ch.fill(lambda a, b: grad(stops, np.clip(0.55 + 0.30 * np.sin(b * 2 * np.pi * 11 + 0.5 * np.sin(a * 2 * np.pi)) + 0.16 * np.cos((a - 0.3) * 2 * np.pi), 0, 1)))
    ch.tint(lambda a, b: smooth(0.12, 0.0, b) + smooth(0.88, 1.0, b), stops[0][1], 0.75)
    ch.line([(0.15, 0.20), (0.30, 0.50), (0.42, 0.85)], 0.6, stops[3][1], 0.85)


def _wood(ch):
    ch.fill(lambda a, b: grad(WOOD, np.clip(0.60 + 0.18 * np.cos((a - 0.3) * 2 * np.pi) + 0.06 * np.sin(b * 23), 0, 1)))
    for k in range(9):
        a = (k + 0.4) / 9
        ch.line([(a, 0.02), (a + 0.03 * math.sin(k), 0.5), (a, 0.98)], 0.4, WOOD[0][1], 0.50)


def paint_texture(path, name, skin):
    cv = pt.Canvas(SIZE, SIZE, (0, SIZE), (0, SIZE), ss=2)
    rng = np.random.default_rng(47)
    ch = lambda n: Chart(cv, n, rng)
    for n, fn in (("skirt", _skirt), ("bodice", _bodice), ("shawl", _shawl), ("sleeve", _sleeve), ("cuff", _cuff), ("band", _band), ("sock", _sock), ("belt", _belt), ("fringe", _fringe), ("brooch", _brooch), ("wood", _wood), ("sole", cc._sole)):
        fn(ch(n))
    for k, stops in enumerate((OCHRE, ROSE, TEAL)):
        _spool(ch(f"spool{k}"), stops)
    _arm(ch("arm"), skin)
    cp._hand(ch("hand"), skin)
    ch("hand").tint(lambda a, b: smooth(0.17, 0.10, b), skin, 1.0)                        # muñeca a la vista: sin la sombra del puño
    ch("hand").tint(lambda a, b: smooth(0.5, 0.56, a) * smooth(0.30, 0.45, b), "#e0ab88", 0.45)      # palma más clara
    ch("nail").fill(lambda a, b: grad([(0.0, "#a5604a"), (0.8, "#cf9478"), (0.92, "#f2d6c0"), (1.0, "#f2d6c0")], b))
    ilse_outfit.paint_boot(ch("boot"), HIDE, CREAM[1][1])
    cc._shine(ch("silver"), BRONZE)
    ch("rose").fill(lambda a, b: grad([(0.0, "#5c1830"), (0.5, "#b8506a"), (1.0, "#ffc4cc")], np.clip(0.45 + 1.0 * (b - 0.5) - 0.6 * (a - 0.5), 0, 1)))
    ch("lining").fill(lambda a, b: grad([(0.0, "#6b2840"), (1.0, "#8d4460")], np.clip(0.4 + 0.2 * np.sin(a * 60), 0, 1)))
    color, a = cv.result(rgb(ROSE[1][1]))
    return pt.save_image(name, np.concatenate([color, np.ones_like(a)[..., None]], axis=-1), path)
