"""Ropa de Ilse: túnica violeta hasta el suelo con paño claro, esclavina en pico, estola con rombos, mangas de campana, fajín dorado y
el farolillo del santuario. Malla y pintura comparten las funciones de pliegue, así la luz pintada cae donde está el relieve."""

import math

import numpy as np

import alba_cloth_paint as cp
import alba_outfit as ao
import body as bd
import cage as cg
import ciro_cloth_paint as cc
import common as c
import creature as cr
import folk_kit as fk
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
    "robe": (1.50, 1.225, 0.74), "cape": (1.30, 0.36, 0.86), "sleeve": (0.62, 0.43, 0.92), "stole": (0.066, 0.66, 1.5), "sash": (0.80, 0.046, 1.2), "collar": (0.42, 0.075, 1.3), "lining": (0.12, 0.12, 0.8),
    "arm": (0.22, 0.16, 0.8), "hand": (0.24, 0.19, 1.25), "nail": (0.020, 0.024, 1.2), "boot": (0.34, 0.30, 0.55), "sole": (0.55, 0.030, 0.6), "gold": (0.05, 0.12, 0.9), "brass": (0.05, 0.12, 0.9), "glow": (0.06, 0.06, 1.0),
    "stone": (0.05, 0.05, 1.0), "moon": (0.44, 0.045, 1.2),
}
ATLAS = Atlas(SIZE, CHARTS)

INK = "#1a1230"
VIOLET = [(0.0, "#33285c"), (0.35, "#50418a"), (0.65, "#6d5aa8"), (1.0, "#9c8bd2")]
NIGHT = [(0.0, "#1f1838"), (0.35, "#322858"), (0.65, "#463a74"), (1.0, "#7263a6")]
PALE = [(0.0, "#9488b0"), (0.35, "#c3b8da"), (0.65, "#e2daf0"), (1.0, "#fbf8ff")]
GOLD = [(0.0, "#7a4f1e"), (0.40, "#bf8f3c"), (0.72, "#e9c46f"), (1.0, "#fff0ba")]
BOOT = [(0.0, "#1c1320"), (0.35, "#33262f"), (0.65, "#4a3a44"), (1.0, "#7a6570")]

TOP, HEM = 1.300, 0.075
PANEL = 0.058                    # semiancho del paño claro, en vueltas
_wrap = lambda a: (np.asarray(a) + np.pi) % (2 * np.pi) - np.pi


def robe_fold(a, z):
    """Relieve de la túnica: tablas que nacen en el fajín y se abren; el paño de delante cae casi liso."""
    low, side = smooth(1.00, 0.30, z), 0.14 + 0.86 * smooth(0.30, 0.75, np.abs(_wrap(a)))
    wave = np.sin(11 * a + 0.8 * np.sin(2 * a) + 0.5 * np.sin(z * 5))
    fine = np.sin(23 * a + 1.3 * np.sin(3 * a))
    h = 0.0175 * low * side * np.sign(wave) * np.abs(wave) ** 0.8 + 0.0035 * fine * side * np.exp(-((z - 0.955) / 0.075) ** 2)
    return h + 0.0028 * side * np.sin(z * 95 + 3 * np.sin(2 * a)) * smooth(1.06, 1.10, z) * smooth(1.30, 1.20, z)


def cape_fold(a, t):
    return 0.0082 * t * np.sin(9 * a + 0.6 * np.sin(2 * a)) + 0.0022 * t * np.sin(21 * a + 1.0)


def sleeve_fold(s, a):
    t = np.clip((s - 0.10) / 0.38, 0, 1)
    return 0.0110 * t ** 1.3 * np.sin(7 * a + 1.1 * np.sin(a)) + 0.0036 * np.sin(s * 95 + 2.2 * np.cos(a)) * np.exp(-((s - 0.235) / 0.060) ** 2)


def params():
    p = bd.alba_params()
    p.update(sleeve_end=9.0, bracer=(9.0, 9.0), boot_top=9.0)
    return p


# ---------------------------------------------------------------------------
# Malla
# ---------------------------------------------------------------------------

def _girth(p, z):
    """Semianchos de la túnica a una altura."""
    k = sm(0, 1, (1.045 - z) / 0.97)
    rx, rf, rb, yc = section(p, max(z, 0.90))
    return cg.lerp(rx, 0.262, k) + 0.012, cg.lerp(rf, 0.225, k) + 0.012, cg.lerp(rb, 0.262, k) + 0.012, cg.lerp(yc, 0.012, k)


def robe(p):
    b = c.Builder()
    zs = np.concatenate([np.linspace(TOP, 1.060, 6, endpoint=False), np.linspace(1.060, 0.900, 8, endpoint=False), np.linspace(0.900, HEM, 20)])
    P = [around(z, *_girth(p, z), 76, lambda a, z=z: robe_fold(a, z)) for z in zs]
    reg = lambda i, j: c.ACCENT if zs[i] < 0.205 and zs[i] > 0.165 else c.OUTFIT
    cloth(b, P, lambda i, j: uv("robe", j / 76, (zs[i] - HEM) / (TOP - HEM)), reg, fk.skirt_weights, lining=(24, "lining", c.OUTFIT_DARK, 0.45), thick=0.005)
    return fk.seal(b, "robe")


def cape(p):
    b, ts, cols = c.Builder(), np.concatenate([np.linspace(0, 0.10, 4, endpoint=False), np.linspace(0.10, 1, 14)]), 76
    P = []
    for t in ts:
        rx, r = cg.lerp(0.060, 0.266, t ** 0.44), cg.lerp(0.056, 0.150, t ** 0.62)
        z = lambda a, t=t: 1.436 - 0.030 * sm(0, .25, t) - t * (0.225 + 0.115 * max(0, math.cos(a)) ** 6 + 0.105 * max(0, -math.cos(a)) ** 6 - 0.030 * abs(math.sin(a)) ** 2)
        P.append(around(z, rx, r, r * 1.02, 0.008, cols, lambda a, t=t: cape_fold(a, t), e=2.0 + 1.3 * sm(.1, .5, t)))
    cloth(b, P, lambda i, j: uv("cape", j / cols, 1 - ts[i]), lambda i, j: c.ACCENT if i == len(ts) - 3 else c.OUTFIT_DARK, fk.shoulder_weights(.10, .19), lining=(8, "lining", c.OUTFIT_DARK, 0.45), thick=0.0045)
    P = [around(lambda a, z=z: z - 0.008 * math.cos(a), 0.0505 + r, 0.0490 + r, 0.0540 + r, 0.010, 40) for z, r in ((1.4360, 0.0040), (1.4500, 0.0100), (1.4520, 0.0140), (1.4470, 0.0165), (1.4360, 0.0155), (1.4260, 0.0150), (1.4130, 0.0170))]
    cloth(b, P, lambda i, j: uv("collar", j / 40, 1 - i / 6), c.ACCENT, lambda q: {"spine_03": 0.5, "neck": 0.5})
    return fk.seal(b, "cape")


def _on_robe(p, x, z, off):
    rx, rf, _rb, yc = _girth(p, z)
    return V((x, yc - (rf + off) * math.sqrt(max(0.0, 1 - (x / (rx + off)) ** 2)), z))


def stole(p):
    """Dos tiras largas que cuelgan del fajín, acabadas en pico, con rombos cosidos."""
    b, us, zs = c.Builder(), (-.5, -.36, -.12, .12, .36, .5), np.linspace(1.125, 0.455, 24)
    wf = lambda q: bd.spine_weights(q.z) if q.z > .98 else fk.skirt_weights(q)
    for sx in (1, -1):
        rows = []
        for z in zs:
            t = max((1.045 - z) / 0.97, 0.0)
            row = [_on_robe(p, sx * (0.066 + 0.030 * t) + u * 0.062, z, 0.016 + 0.008 * float(z > 1.0) + 0.0030 * math.cos(u * 5) + 0.0030 * math.sin(z * 21 + sx)) for u in us]
            rows.append([q - V((0, 0, 0.030 * (1 - 2 * abs(u)) * sm(0.52, 0.455, z))) for q, u in zip(row, us)])
        cloth(b, rows, lambda i, j: uv("stole", us[j] + 0.5, 1 - i / 23), c.ACCENT, wf, closed=False, out=lambda q: V((0, -1, 0)), lining=(10, "lining", c.ACCENT, 0.6), thick=0.0030)
        for i in (8, 13, 18):
            q = (rows[i][2] + rows[i][3]) / 2 + V((0, -0.0010, 0))
            ball(b, q, (0.0105, 0.0042, 0.0180), "stone", c.OUTFIT_DARK, wf(q), rings=4, segs=4, spot=(0.5, 0.5))
            cord(b, [q + V((x * 0.0135, -0.0012, z * 0.0225)) for x, z in ((1, 0), (0, 1), (-1, 0), (0, -1))], 0.0014, wf, sides=4, closed=True, chart="gold")
        cord(b, [rows[-1][2].lerp(rows[-1][3], 0.5) + V((0, 0, d)) for d in (0.004, -0.010, -0.034)], lambda t: 0.0022 + 0.0030 * t, wf, sides=6, chart="gold")
    return fk.seal(b, "stole")


def sash(p):
    b = c.Builder()
    rx, rf, rb, yc = section(p, 1.030)
    prof = ((0.024, 0.012), (0.0245, 0.0185), (0.012, 0.0215), (0.0, 0.0220), (-0.012, 0.0215), (-0.0245, 0.0185), (-0.024, 0.012))
    P = [around(1.030 + h, rx + o, rf + o, rb + o, yc, 48) for h, o in prof]
    wf = lambda q: bd.spine_weights(1.030)
    cloth(b, P, lambda i, j: uv("sash", j / 48, 1 - i / 6), c.ACCENT, wf)
    q = V((0, yc - rf - 0.0215, 1.030))
    ao.dome(b, q, (0.0135, 0.0165, 0.0070), (V((1, 0, 0)), V((0, 0, 1)), V((0, -1, 0))), wf(q), chart="glow", region=c.ACCENT, rings=4, segs=14)
    cord(b, [q + V((math.cos(a) * 0.0150, -0.0010, math.sin(a) * 0.0180)) for a in np.linspace(0, 2 * math.pi, 18, endpoint=False)], 0.0024, wf, sides=5, closed=True, chart="gold")
    return fk.seal(b, "sash")


PROF = [(0.045, .022, 0), (0.090, .032, 0), (0.135, .043, 0), (0.180, .050, 0), (0.225, .053, 0), (0.262, .058, .002), (0.300, .067, .008), (0.340, .078, .019), (0.380, .089, .033), (0.415, .099, .047), (0.445, .1065, .059), (0.468, .1115, .068), (0.484, .1145, .074)]


def sleeves(p):
    b = c.Builder()
    for sx in (1, -1):
        fk.sleeve(b, p, sx, PROF, "sleeve", lambda i, j: c.ACCENT if i == 9 else c.OUTFIT, cols=32, fold=lambda s, a: float(sleeve_fold(s, a)), lining=(5, "lining", c.OUTFIT_DARK, 0.42), s_range=(0.045, 0.484))
        fk.forearm(b, p, sx, 0.300)
    return fk.seal(b, "sleeves")


def lantern():
    """Farolillo del santuario, colgado del fajín a la cadera izquierda."""
    b, w = c.Builder(), {"pelvis": 1.0}
    o, up = V((0.178, -0.168, 0.735)), V((0, 0, 1))
    cord(b, cr.catmull([(0.112, -0.092, 1.022), (0.130, -0.118, 0.985), (0.158, -0.146, 0.905), o + up * 0.090], 12), 0.0026, lambda q: w, sides=5, chart="gold")
    lathe(b, o, [(0.044, 0.0), (0.044, 0.031), (0.050, 0.033), (0.056, 0.028), (0.062, 0.016), (0.074, 0.012), (0.080, 0.007), (0.084, 0.0)], up, "brass", c.ACCENT, w, segs=14)
    lathe(b, o, [(-0.062, 0.0), (-0.060, 0.022), (-0.054, 0.036), (-0.046, 0.037), (-0.042, 0.031), (-0.041, 0.0)], up, "brass", c.ACCENT, w, segs=14)
    lathe(b, o, [(-0.040, 0.010), (-0.030, 0.020), (0.0, 0.0245), (0.030, 0.020), (0.043, 0.010)], up, "glow", c.ACCENT, w, segs=14)
    cord(b, [o + V((math.sin(a) * 0.011, 0, 0.092 + math.cos(a) * 0.011)) for a in np.linspace(0, 2 * math.pi, 12, endpoint=False)], 0.0018, lambda q: w, sides=5, closed=True, chart="brass")
    for k in range(6):
        e = V((math.cos(k * math.pi / 3), math.sin(k * math.pi / 3), 0))
        cord(b, [o + e * r + up * z for z, r in ((0.046, 0.029), (0.020, 0.0335), (-0.015, 0.0345), (-0.044, 0.033))], 0.0020, lambda q: w, sides=4, chart="brass")
    ball(b, o - up * 0.070, (0.0065, 0.0065, 0.0090), "brass", c.ACCENT, w, rings=4, segs=8)
    return fk.seal(b, "lantern")


def moon_pin():
    """Aguja de media luna detrás del recogido, con una gota de luz arriba y dos cuentas en los cuernos."""
    b, w = c.Builder(), {"head": 1.0}
    o, R, y = V((0, 0.098, 1.600)), 0.150, V((0, 1, 0))
    A = np.radians(np.linspace(-112, 112, 41))
    prev = None
    for k, a in enumerate(A):
        t = k / 40
        e, r = V((math.sin(a), 0, math.cos(a))), 0.0016 + 0.0132 * math.sin(math.pi * t) ** 1.5
        prof = ((1.0, 0.0), (0.55, 0.62), (-0.35, 0.80), (-1.0, 0.0), (-0.35, -0.80), (0.55, -0.62))           # canto afilado por fuera
        row = [b.vert(o + e * (R + r * u) + y * (min(r, 0.0085) * v), w) for u, v in prof]
        if prev:
            for j in range(6):
                m, q = (j + 1) % 6, lambda j: 0.5 + 0.48 * (1 if j in (0, 6) else prof[j % 6][0])
                b.face((prev[j], prev[m], row[m], row[j]), c.ACCENT, 1.0, uvs=[uv("moon", (k - 1) / 40, q(j)), uv("moon", (k - 1) / 40, q(j + 1)), uv("moon", k / 40, q(j + 1)), uv("moon", k / 40, q(j))])
        else:
            b.face(row, c.ACCENT, 1.0, uvs=[uv("moon", 0, 0.5)] * 6)
        prev = row
    b.face(prev[::-1], c.ACCENT, 1.0, uvs=[uv("moon", 1, 0.5)] * 6)
    for a in (A[0], A[-1]):
        e = V((math.sin(a), 0, math.cos(a)))
        ball(b, o + e * R - V((0, 0, 0.004)), (0.0062, 0.0062, 0.0088), "gold", c.ACCENT, w, rings=6, segs=10)
    top = o + V((0, 0, R + 0.036))
    lathe(b, top, [(-0.026, 0.0), (-0.018, 0.0055), (-0.012, 0.0080), (-0.006, 0.0090)], V((0, 0, 1)), "gold", c.ACCENT, w, segs=12)
    ball(b, top + V((0, 0, 0.004)), (0.0105, 0.0088, 0.0270), "glow", c.ACCENT, w, rings=8, segs=12)
    for sx in (1, -1):                                                                        # patas de la aguja: entran en el rodete
        cord(b, [o + V((sx * 0.052, 0, 0.139)), o + V((sx * 0.040, 0.004, 0.085)), o + V((sx * 0.026, 0.006, 0.020))], 0.0030, lambda q: w, sides=5, chart="gold")
    return fk.seal(b, "pin")


def pieces(p):
    return [robe(p), cape(p), stole(p), sash(p), sleeves(p), lantern(), fk.hands(p, (1.0, 1.0, 1.0)), oo.boots(p)]


# ---------------------------------------------------------------------------
# Pintura
# ---------------------------------------------------------------------------

def _slope(fn, u, v, eu, ev):
    return (fn(u + eu, v) - fn(u - eu, v)) / 2, (fn(u, v + ev) - fn(u, v - ev)) / 2


def _star(ch, a, b, r, color, op=1.0, turn=0.0):
    """Lucero de cuatro puntas, bordado; `r` en milímetros."""
    q = ch.px([(a, b)])[0]
    t = np.arange(8) * np.pi / 4 + turn
    R = np.where(np.arange(8) % 2 == 0, r, r * 0.30) * ch.k
    ch.cv.paint(ch.cv.shape(q + np.stack([np.sin(t) * R * 0.8, np.cos(t) * R], 1)), rgb(color), op, ch.clip)


def _crescent(ch, a, b, r, color, op=1.0, turn=0.0):
    q = ch.px([(a, b)])[0]
    t = np.linspace(-2.2, 2.2, 22)
    o, i = np.stack([np.sin(t), -np.cos(t)], 1), np.stack([np.sin(t) * 0.92, -np.cos(t) * 0.62 + 0.24], 1)[::-1]
    m = np.vstack([o, i]) @ np.array([[np.cos(turn), np.sin(turn)], [-np.sin(turn), np.cos(turn)]])
    ch.cv.paint(ch.cv.shape(q + m * r * ch.k), rgb(color), op, ch.clip)


def _thread(ch, n, color, op=0.14):
    """Trama fina de lana."""
    for _ in range(n):
        a, b, ln = ch.rng.random(), ch.rng.random(), ch.rng.uniform(4, 11) / 1000
        ch.line([(a, b), (a, b + ln / ch.hm / 2), (a, b + ln / ch.hm)], 0.20, color, op, n=2)


def _robe(ch):
    Z = lambda b: HEM + (TOP - HEM) * b
    w = lambda z: (z - HEM) / (TOP - HEM)

    def tone(a, b):
        t, z = a * 2 * np.pi, Z(b)
        du, dv = _slope(robe_fold, t, z, 0.02, 0.003)
        return np.clip(0.58 - 34 * du - 60 * dv + 9 * robe_fold(t, z), 0, 1)

    ch.fill(lambda a, b: grad(VIOLET, tone(a, b)))
    D, L = VIOLET[0][1], VIOLET[3][1]
    ch.tint(lambda a, b: smooth(-0.006, -0.015, robe_fold(a * 2 * np.pi, Z(b))), INK, 0.42)
    ch.tint(lambda a, b: smooth(0.40, 0.0, b) * 0.5, "#3a2a6c", 0.45)                      # más hondo hacia el bajo
    ch.tint(lambda a, b: np.exp(-((b - w(1.000)) / 0.016) ** 2), INK, 0.60)
    _thread(ch, 1500, L, 0.12)
    for k in range(26):                                                                    # frunces bajo el fajín
        a = (k + 0.5) / 26
        if min(a, 1 - a) > PANEL + 0.012:
            _wedge(ch, a, w(1.004), 0.004 * math.sin(k * 2.1), -0.07 - 0.03 * math.sin(k * 1.7), 3.0, INK, L, 0.50)
    # Paño claro de delante, con brocado de luceros, y su galón (a = 0 es el centro: se pinta a los dos lados de la costura).
    edge = lambda b: PANEL * (0.80 + 0.28 * smooth(w(1.03), 0.10, b))
    side = lambda a: np.minimum(a, 1 - a)
    ch.tint(lambda a, b: smooth(0.0008, -0.0008, side(a) - edge(b)) * (b < w(1.045)), PALE[2][1], 1.0)
    pale = lambda a, b: smooth(0.0008, -0.0008, side(a) - edge(b)) * (b < w(1.045))
    ch.tint(lambda a, b: pale(a, b) * smooth(0.52, 0.30, tone(a, b)), PALE[0][1], 0.70)
    ch.tint(lambda a, b: pale(a, b) * smooth(0.60, 0.78, tone(a, b)), PALE[3][1], 0.85)
    ch.tint(lambda a, b: pale(a, b) * smooth(0.55, 1.0, side(a) / edge(b)), PALE[1][1], 0.70)
    ch.tint(lambda a, b: pale(a, b) * smooth(0.30, 0.12, b), "#b7a4d8", 0.35)
    for k in range(15):
        for col in (-1, 0, 1):
            b_, a_ = 0.135 + 0.043 * k + 0.0215 * (col % 2), (col * 0.026) % 1.0
            for q in ({a_, a_ - 1.0, a_ + 1.0} if col == 0 else {a_}):
                _star(ch, q, b_, 7.0, "#b3a0d6", 0.80)
                _star(ch, q, b_, 2.4, PALE[3][1], 0.9, np.pi / 4)
    bs = np.linspace(0.06, w(1.045), 30)
    for s in (0, 1):
        ch.gold([(abs(s - edge(b)), b) for b in bs], 5.2)
        ch.line([(abs(s - edge(b) - (0.0052 if s == 0 else 0.0052)), b) for b in bs], 0.5, INK, 0.55)
    # Cenefa del bajo: banda oscura, dos galones y medias lunas con luceros.
    ch.tint(lambda a, b: smooth(0.0785, 0.0770, b), NIGHT[1][1], 1.0)
    ch.tint(lambda a, b: smooth(0.0785, 0.0770, b) * smooth(0.55, 0.85, tone(a, b)), NIGHT[3][1], 0.75)
    ch.tint(lambda a, b: smooth(0.0785, 0.0770, b) * smooth(0.45, 0.25, tone(a, b)), NIGHT[0][1], 0.80)
    for b_, h in ((0.080, 7.5), (0.008, 3.2)):
        ch.gold([(a, b_) for a in np.linspace(-0.02, 1.02, 40)], h)
    for k in range(24):
        a = (k + 0.5) / 24
        (_crescent if k % 2 else _star)(ch, a, 0.043, 13.0 if k % 2 else 12.0, GOLD[2][1], 0.95)
    # Costuras de los costados.
    for a in (0.25, 0.75):
        ch.seam([(a, 0.09), (a, 0.4), (a, w(1.0))], dark=INK, light=L, stitch=True)


def _cape(ch):
    F = lambda a, b: cape_fold(a * 2 * np.pi, 1 - b)

    def tone(a, b):
        du, _ = _slope(lambda u, v: cape_fold(u, v), a * 2 * np.pi, 1 - b, 0.03, 0.01)
        # Los hombros reciben luz: a = 0 y 0.5 son delante y detrás.
        return np.clip(0.50 - 60 * du + 14 * F(a, b) + 0.16 * smooth(0.95, 0.70, b) * smooth(0.35, 0.60, b), 0, 1)

    ch.fill(lambda a, b: grad(NIGHT, tone(a, b)))
    D, L = NIGHT[0][1], NIGHT[3][1]
    _thread(ch, 900, L, 0.14)
    ch.tint(lambda a, b: smooth(0.86, 0.98, b), INK, 0.60)
    ch.tint(lambda a, b: smooth(-0.004, -0.009, F(a, b)), INK, 0.45)
    for k in range(18):
        _wedge(ch, (k + 0.3) / 18, 0.90, 0.010 * math.sin(k * 2.7), -0.26 - 0.10 * math.sin(k * 1.9), 3.0, INK, L, 0.42)
    # Banda del borde con galón ancho y punto de luceros; en el pico, el emblema: media luna que guarda una llama.
    ch.tint(lambda a, b: smooth(0.062, 0.058, b), VIOLET[1][1], 0.9)
    for b_, h in ((0.105, 6.0), (0.030, 2.6)):
        ch.gold([(a, b_) for a in np.linspace(-0.02, 1.02, 40)], h)
    for k in range(38):
        _star(ch, (k + 0.5) / 38, 0.185, 5.0, GOLD[2][1], 0.85)
    for a in (0.0, 1.0, 0.5):
        _crescent(ch, a, 0.36, 24.0, GOLD[1][1])
        _crescent(ch, a, 0.363, 21.0, GOLD[3][1], 0.75)
        q = ch.px([(a, 0.40)])[0]
        for s, col in ((1.0, GOLD[1][1]), (0.62, GOLD[3][1])):
            drop = np.array([(0, 17), (5.5, 5), (5, -4), (0, -9), (-5, -4), (-5.5, 5)]) * s * ch.k
            ch.cv.paint(ch.cv.shape(q + pt.spline(drop, 6, closed=True)), rgb(col), 1.0, ch.clip)


def _sleeve(ch):
    """a = 0.5 fuera, 0.75 delante; b = 0 en el hombro y 1 en la boca."""
    S = lambda b: 0.045 + 0.439 * b

    def tone(a, b):
        t, s = (a - 0.5) * 2 * np.pi, S(b)
        du, dv = _slope(lambda u, v: sleeve_fold(v, u), t, s, 0.03, 0.003)
        return np.clip(0.56 - 48 * du + 70 * dv + 13 * sleeve_fold(s, t) + 0.10 * np.cos(t), 0, 1)

    ch.fill(lambda a, b: grad(VIOLET, tone(a, b)))
    L = VIOLET[3][1]
    _thread(ch, 700, L, 0.13)
    ch.tint(lambda a, b: smooth(0.30, 0.46, np.abs(a - 0.5)), INK, 0.35)
    ch.tint(lambda a, b: smooth(0.30, 0.0, b), INK, 0.40)
    for k in range(12):
        _wedge(ch, (k + 0.5) / 12, 0.44 + 0.03 * math.sin(k * 2.1), 0.03 * math.sin(k * 1.3), 0.20 + 0.08 * math.sin(k * 2.9), 3.6, INK, L, 0.42)
    ch.tint(lambda a, b: smooth(0.872, 0.876, b), NIGHT[1][1], 1.0)
    ch.tint(lambda a, b: smooth(0.872, 0.876, b) * smooth(0.55, 0.85, tone(a, b)), NIGHT[3][1], 0.7)
    for b_, h in ((0.868, 6.0), (0.985, 3.6)):
        ch.gold([(a, b_) for a in np.linspace(-0.02, 1.02, 30)], h)
    for k in range(14):
        (_crescent if k % 2 else _star)(ch, (k + 0.5) / 14, 0.928, 9.0, GOLD[2][1], 0.95)


def _stole(ch):
    ch.fill(lambda a, b: grad(PALE, np.clip(0.62 + 0.10 * np.sin(b * 17 + 1) * (a - 0.5) * 2 + 0.16 * np.cos((a - 0.5) * 3), 0, 1)))
    _thread(ch, 260, PALE[0][1], 0.22)
    ch.tint(lambda a, b: smooth(0.70, 0.80, b) * smooth(0.95, 0.85, b), PALE[0][1], 0.35)
    for a in (0.075, 0.925):
        ch.gold([(a, 0.0), (a, 0.5), (a, 1.0)], 4.2)
        ch.seam([(a + (0.10 if a < 0.5 else -0.10), 0.02), (a + (0.10 if a < 0.5 else -0.10), 0.5), (a + (0.10 if a < 0.5 else -0.10), 0.98)], dark="#8f80ae", light=PALE[3][1])
    ch.gold([(0.0, 0.030), (0.5, 0.030), (1.0, 0.030)], 6.0)
    for k in range(5):
        b_ = 0.10 + 0.218 * k if k < 4 else 0.94
        _star(ch, 0.5, b_ - 0.0, 9.0, GOLD[1][1], 0.95)
        _star(ch, 0.5, b_ - 0.0, 5.0, GOLD[3][1], 0.95)
    for b_ in np.linspace(0.07, 0.97, 28):
        q = ch.px([(0.5, b_)])[0]
        ch.cv.paint(ch.cv.ellipse(q[0], q[1], 1.1 * ch.k, 1.1 * ch.k, n=10), rgb("#a493c6"), 0.8, ch.clip)


def _sash(ch):
    ch.fill(lambda a, b: grad(GOLD, np.clip(0.52 + 0.24 * np.sin(b * 9.4 + 0.4 * np.sin(a * 31)) + 0.08 * np.sin(a * 60), 0, 1)))
    for b_ in (0.30, 0.52, 0.74):
        ch.line([(a, b_ + 0.03 * math.sin(a * 40 + b_ * 9)) for a in np.linspace(0, 1, 40)], 0.6, GOLD[0][1], 0.70)
    for k in range(40):
        a = k / 40
        ch.line([(a, 0.12), (a + 0.006, 0.5), (a, 0.88)], spindle(0.7), GOLD[0][1], 0.35)
    ch.tint(lambda a, b: smooth(0.12, 0.0, b), GOLD[0][1], 0.7)


def _collar(ch):
    ch.fill(lambda a, b: grad(PALE, np.clip(0.60 + 0.12 * np.sin(a * 40) * (1 - b) + 0.12 * b, 0, 1)))
    ch.gold([(0, 0.66), (0.5, 0.66), (1, 0.66)], 3.4)
    ch.tint(lambda a, b: smooth(0.30, 0.0, b), PALE[0][1], 0.75)
    ch.tint(lambda a, b: smooth(0.84, 0.94, b), PALE[0][1], 0.55)
    ch.seam([(0, 0.48), (0.5, 0.48), (1, 0.48)], dark="#8f80ae", light=PALE[3][1], stitch=True)


def _arm(ch, skin):
    ch.fill(lambda a, b: np.broadcast_to(rgb(skin), a.shape + (3,)))
    ch.tint(lambda a, b: smooth(0.75, 0.10, b), "#a5686c", 0.75)


def paint_boot(ch, stops, lace):
    """Bota lisa de cordones (a = 0.5 delante; b = 1 arriba)."""
    _base(ch, stops, 0.56, 0.05)
    D, L = stops[0][1], stops[3][1]
    ch.tint(lambda a, b: smooth(0.86, 1.0, b), D, 0.75)
    ch.tint(lambda a, b: smooth(0.24, 0.40, np.abs(a - 0.5)) * smooth(0.30, 0.45, b), D, 0.40)
    for sg in (-1, 1):
        ch.seam([(0.5 + sg * 0.085, 1.0), (0.5 + sg * 0.080, 0.72), (0.5 + sg * 0.060, 0.47), (0.5, 0.43)], dark=D, light=L, stitch=True)
        ch.seam([(0.5 + sg * 0.47, 0.60), (0.5 + sg * 0.36, 0.55), (0.5 + sg * 0.29, 0.42), (0.5 + sg * 0.27, 0.28)], dark=D, light=L, stitch=True)
        for k in range(5):
            b = 0.52 + 0.075 * k
            for half, col in ((1.5, INK), (0.95, lace)):
                ch.line([(0.5 - sg * 0.070, b), (0.5, b + 0.030), (0.5 + sg * 0.072, b + 0.062)], half, col, 0.95)
    ch.seam([(0.18, 0.215), (0.34, 0.240), (0.5, 0.250), (0.66, 0.240), (0.82, 0.215)], dark=D, light=L, stitch=True)
    ch.line([(0.40, 0.17), (0.43, 0.12), (0.46, 0.08)], spindle(3.4), L, 0.65, soft=1.0)
    ch.line([(0.40, 0.40), (0.41, 0.34), (0.42, 0.29)], spindle(3.4), L, 0.50, soft=0.9)
    for b in (0.42, 0.39, 0.36):
        for a, s in ((0.30, 1), (0.70, -1)):
            _wedge(ch, a, b, 0.08 * s, 0.010 * math.sin(b * 90 + a * 5), 2.6, D, L, 0.50)


def paint_glow(ch, core="#fffbe0", mid="#ffdf8a", edge="#e09a3e"):
    ch.fill(lambda a, b: grad([(0.0, core), (0.45, mid), (1.0, edge)], np.clip(np.hypot(a - 0.45, b - 0.52) * 1.9, 0, 1)))


def paint_texture(path, name, skin):
    cv = pt.Canvas(SIZE, SIZE, (0, SIZE), (0, SIZE), ss=2)
    rng = np.random.default_rng(21)
    ch = lambda n: Chart(cv, n, rng)
    for n, fn in (("robe", _robe), ("cape", _cape), ("sleeve", _sleeve), ("stole", _stole), ("sash", _sash), ("collar", _collar), ("sole", cc._sole), ("glow", paint_glow)):
        fn(ch(n))
    _arm(ch("arm"), skin)
    cp._hand(ch("hand"), skin)
    hand = ch("hand")
    for a in (0.18, 0.26, 0.33):                                                           # tendones suaves del dorso
        hand.line([(a, 0.14), (a + 0.01, 0.30), (a + 0.015, 0.46)], spindle(2.0), "#c98a86", 0.35, soft=1.2)
    ch("nail").fill(lambda a, b: grad([(0.0, "#dba39a"), (0.8, "#efc6ba"), (0.92, "#fbeee4"), (1.0, "#fbeee4")], b))
    paint_boot(ch("boot"), BOOT, "#b9a6c4")
    cc._shine(ch("gold"), GOLD)
    cc._shine(ch("brass"), [(0.0, "#5e3d1c"), (0.45, "#a87836"), (0.75, "#dcae5c"), (1.0, "#8a5f2a")])
    ch("moon").fill(lambda a, b: grad(GOLD, np.clip(0.30 + 0.62 * b + 0.10 * np.sin(a * 21), 0, 1)))
    ch("moon").line([(0.06, 0.62), (0.5, 0.62), (0.94, 0.62)], spindle(1.0), GOLD[0][1], 0.7)
    for k in range(9):
        _star(ch("moon"), 0.18 + 0.08 * k, 0.36, 5.0, "#fff8d8", 0.9)
    ch("stone").fill(lambda a, b: grad([(0.0, "#2c2350"), (0.5, "#46397a"), (1.0, "#8f7fd0")], np.clip(0.5 + 0.8 * (b - 0.5) - 0.5 * (a - 0.5), 0, 1)))
    ch("lining").fill(lambda a, b: grad([(0.0, "#3b2f66"), (1.0, "#5b4b92")], np.clip(0.4 + 0.2 * np.sin(a * 60), 0, 1)))
    color, a = cv.result(rgb("#50418a"))
    return pt.save_image(name, np.concatenate([color, np.ones_like(a)[..., None]], axis=-1), path)
