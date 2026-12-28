"""Textura del cuerpo de Oren (T_Oren_Body): un recorte por prenda, pintado en sus medidas reales. La malla (`oren_outfit.py`) usa el
mismo reparto (`ATLAS`) y las mismas funciones de pliegue, así la luz pintada cae donde está el relieve."""

import contextlib
import math

import numpy as np

import alba_cloth_paint as cp
import ciro_cloth_paint as cc
import paint as pt
from alba_cloth_paint import Chart, grad
from atlas import Atlas
from ciro_cloth_paint import _base, _wedge
from paint import rgb, smooth, spindle, spline

SIZE = 2048
CHARTS = {
    "shirt": (0.92, 0.42, 1.0), "sleeve": (0.38, 0.31, 1.15), "roll": (0.34, 0.075, 1.0), "arm": (0.24, 0.215, 1.0), "hand": (0.24, 0.19, 1.25), "nail": (0.020, 0.024, 1.2), "band": (0.21, 0.050, 1.4),
    "apron": (0.52, 0.80, 1.35), "lining": (0.10, 0.10, 0.6), "pocket": (0.250, 0.150, 1.5), "chest": (0.105, 0.085, 1.6), "note": (0.05, 0.06, 1.4), "kerchief": (0.60, 0.105, 1.35), "knot": (0.10, 0.09, 1.3), "tie": (0.30, 0.030, 1.4),
    "pants_l": (0.50, 0.68, 0.95), "pants_r": (0.50, 0.68, 0.95), "hip": (0.42, 0.20, 0.9), "hem": (0.46, 0.050, 1.0), "boot": (0.34, 0.30, 1.15), "sole": (0.55, 0.030, 0.8), "belt": (0.45, 0.040, 1.3), "strap": (0.30, 0.030, 1.3),
    "leather": (0.08, 0.08, 1.0), "pouch": (0.13, 0.12, 1.3), "flap": (0.14, 0.085, 1.4), "purse": (0.20, 0.09, 1.2), "pages": (0.09, 0.03, 1.4), "cover": (0.06, 0.06, 1.0), "gold": (0.05, 0.12, 0.9), "steel": (0.05, 0.12, 0.7), "silver": (0.05, 0.12, 0.7), "piping": (0.04, 0.12, 0.7),
}
ATLAS = Atlas(SIZE, CHARTS)

INK = "#24130d"
SHIRT = [(0.0, "#6e3216"), (0.35, "#a5531f"), (0.65, "#c9722e"), (1.0, "#efa257")]
CANVAS = [(0.0, "#a08a66"), (0.35, "#cbb689"), (0.65, "#e6d5a6"), (1.0, "#fbf0cc")]
RUST = [(0.0, "#40190f"), (0.35, "#642f1b"), (0.65, "#844328"), (1.0, "#b56c45")]
PANTS = [(0.0, "#1f1b1a"), (0.35, "#322d2a"), (0.65, "#443d37"), (1.0, "#6a5f55")]
LEATHER = [(0.0, "#20130e"), (0.35, "#3f2a1f"), (0.65, "#5c3f2e"), (1.0, "#93694a")]
HIDE = [(0.0, "#3a2013"), (0.35, "#6b4025"), (0.65, "#8f5a34"), (1.0, "#c98f5a")]          # bolsa y cinturón, más claros que las botas

# Alturas del delantal: peto, cintura, cadera y bajo.
TOP, WAIST, HIP, HEM = 1.292, 1.004, 0.880, 0.500
SHIRT_Z = (0.965, 1.385)
SLEEVE = (0.015, 0.325)


@contextlib.contextmanager
def in_use():
    """Pone el reparto de Oren en las herramientas comunes mientras dura el bloque."""
    before = cp.use(CHARTS, ATLAS)
    try:
        yield
    finally:
        cp.use(*before)


# ---------------------------------------------------------------------------
# Pliegues compartidos con la malla (numpy, metros)
# ---------------------------------------------------------------------------

def apron_fold(a, z):
    """Relieve del delantal: `a` de 0 (su derecha) a 1; tablas que nacen en la cintura y se abren hacia el bajo."""
    low = smooth(WAIST - 0.02, 0.62, z)
    wave = np.cos(2 * np.pi * (3.6 * a + 0.22 * np.sin(5.0 * a + 0.8) + 0.10 * np.sin(7.0 * z)))
    fine = np.cos(2 * np.pi * (11.0 * a + 0.5 * np.sin(6 * a)))
    h = 0.0125 * low * (np.sign(wave) * np.abs(wave) ** 0.8) * (0.70 + 0.30 * np.sin(9 * a + 1.0))
    h = h + 0.0026 * fine * np.exp(-((z - (WAIST - 0.030)) / 0.030) ** 2) + 0.0018 * fine * np.exp(-((z - (WAIST + 0.030)) / 0.022) ** 2)
    bib = smooth(WAIST + 0.02, WAIST + 0.07, z) * smooth(TOP - 0.01, TOP - 0.06, z)
    return h + 0.0026 * bib * np.sin((z - 1.1) * 62 + 5.0 * np.abs(a - 0.5) + 0.6)


ROLLS = [(0.080, 0.018, 0.6, 0.0036, 0.028), (0.124, -0.020, -0.8, 0.0064, 0.026), (0.170, 0.022, 1.7, 0.0066, 0.025), (0.212, -0.016, 2.9, 0.0074, 0.021), (0.246, 0.012, 0.2, 0.0070, 0.017), (0.274, -0.008, 1.4, 0.0062, 0.014)]


def sleeve_fold(s, a):
    """Pliegues en rollo de la manga a `s` metros del hombro y ángulo `a` (0 fuera, + delante)."""
    h = 0.0
    for s0, tilt, turn, tall, wide in ROLLS:
        x = (s - (s0 + tilt * np.cos(a - turn))) / wide
        h = h + tall * np.exp(-(x / np.where(x > 0, 0.42, 1.0)) ** 2) * (0.55 + 0.45 * np.cos(a - turn * 1.7 + 0.6))
    return h * smooth(0.030, 0.075, s) * smooth(0.312, 0.292, s)


def shirt_fold(phi, z):
    """Tronco de la camisa (phi en radianes, 0 delante): se abolsa sobre la cintura y tira en diagonal desde la axila."""
    side = np.abs(np.arctan2(np.sin(phi), np.cos(phi)))
    h = 0.0105 * np.exp(-((z - 1.038) / 0.024) ** 2) * (0.8 + 0.2 * np.sin(phi * 9))
    k = np.exp(-((side - 1.75) / 0.75) ** 2) * smooth(1.05, 1.12, z) * smooth(1.33, 1.24, z)
    h = h + 0.0042 * k * np.sin((z + 0.075 * np.abs(side - 1.6)) * 135)
    back = smooth(2.2, 2.9, side)
    return h + 0.0032 * back * np.sin((z - 0.05 * np.cos(phi * 2)) * 85) * smooth(1.04, 1.10, z) * smooth(1.36, 1.28, z) + 0.0024 * np.sin(phi * 13) * np.exp(-((z - 1.075) / 0.035) ** 2)


def pants_fold(a, z):
    """Pantalón de faena: `a` alrededor de la pierna (0 delante, + fuera); arrugas en la corva, la rodilla y sobre la bota."""
    low = smooth(0.330, 0.240, z) * smooth(0.150, 0.180, z)
    h = 0.0068 * low * np.sin(z * 105 + 1.9 * np.sin(a) + 0.8 * np.cos(2 * a))
    back = np.clip(-np.cos(a), 0, 1) * np.exp(-((z - 0.480) / 0.060) ** 2)
    h = h + 0.0056 * back * np.sin(z * 150 + 1.4 * a) + 0.0036 * np.exp(-((z - 0.545) / 0.045) ** 2) * np.sin(z * 105 + 2.2 * a)
    return h + 0.0036 * smooth(0.66, 0.76, z) * smooth(0.86, 0.80, z) * np.clip(np.cos(a + 0.7), 0, 1) * np.sin(z * 110 + a * 3)


def _lit(fn, u, v, eu, ev):
    """Pendientes del relieve en los dos sentidos (sin unidades)."""
    return (fn(u + eu, v) - fn(u - eu, v)) / 2, (fn(u, v + ev) - fn(u, v - ev)) / 2


# ---------------------------------------------------------------------------
# Prendas
# ---------------------------------------------------------------------------

def _weave(ch, color, op, step=2.6):
    """Trama de lona: hilos cortos y sueltos."""
    n = int(ch.wm * ch.hm * 1e6 / 120)
    for _ in range(n):
        a, b = ch.rng.random(), ch.rng.random()
        ln = ch.rng.uniform(3, 8) / 1000
        if ch.rng.random() < 0.5:
            ch.line([(a, b), (a + ln / ch.wm / 2, b), (a + ln / ch.wm, b)], 0.18, color, op, n=2)
        else:
            ch.line([(a, b), (a, b + ln / ch.hm / 2), (a, b + ln / ch.hm)], 0.18, color, op, n=2)


def _shirt(ch):
    """a = 0.5 delante; b = altura."""
    z0, z1 = SHIRT_Z

    def tone(a, b):
        phi, z = (a - 0.5) * 2 * np.pi, z0 + (z1 - z0) * b
        _du, dv = _lit(shirt_fold, phi, z, 0.02, 0.003)
        return grad(SHIRT, np.clip(0.60 - 95 * dv + 10 * shirt_fold(phi, z) + 0.04 * np.sin(a * 23), 0, 1))

    ch.fill(tone)
    D, L = SHIRT[0][1], SHIRT[3][1]
    ch.tint(lambda a, b: smooth(0.24, 0.05, b), D, 0.60)
    ch.tint(lambda a, b: smooth(0.90, 0.985, b), D, 0.60)                       # bajo el pañuelo
    ch.tint(lambda a, b: smooth(0.10, 0.0, np.abs(a - 0.25)) * 0.6 + smooth(0.10, 0.0, np.abs(a - 0.75)) * 0.6, D, 0.42)
    # Canesú de la espalda y costuras de los hombros.
    for s in (-1, 1):
        w = lambda x, s=s: (0.5 + s * (0.5 - x)) % 1.0
        ch.seam([(w(0.0), 0.70), (w(0.06), 0.70), (w(0.125), 0.72)], dark=D, light=L, stitch=True)
        for q in ((w(0.17), 0.66, s * 0.075, -0.16, 4.6), (w(0.19), 0.54, s * 0.080, -0.10, 4.2), (w(0.33), 0.62, -s * 0.065, -0.17, 4.6), (w(0.31), 0.50, -s * 0.06, -0.12, 4.0), (w(0.05), 0.20, s * 0.05, 0.12, 4.2), (w(0.12), 0.18, s * 0.05, 0.14, 4.6), (w(0.22), 0.18, s * 0.02, 0.16, 4.4), (w(0.30), 0.19, -s * 0.02, 0.14, 4.0)):
            _wedge(ch, *q, D, L, 0.55)
    ch.line([(0.5, 0.0), (0.5, 0.5), (0.5, 1.0)], 0.5, D, 0.8)


def _sleeve(ch):
    """b = 0 en el hombro, 1 en la vuelta; a = 0.5 fuera, 0.75 delante; la costura queda por dentro."""
    s0, s1 = SLEEVE

    def tone(a, b):
        s, t = s0 + (s1 - s0) * b, (a - 0.5) * 2 * np.pi
        _du, dv = _lit(lambda x, y: sleeve_fold(y, x), t, s, 0.02, 0.002)
        return grad(SHIRT, np.clip(0.56 + 125 * dv + 26 * sleeve_fold(s, t) + 0.10 * np.cos(t), 0, 1))

    ch.fill(tone)
    D, L = SHIRT[0][1], SHIRT[3][1]
    ch.tint(lambda a, b: smooth(0.32, 0.44, np.abs(a - 0.5)), D, 0.50)          # cara de dentro
    for s_, tilt, turn, tall, wide in ROLLS:
        t = np.linspace(-np.pi - 0.2, np.pi + 0.2, 50)
        for off, half, col, op, soft in ((wide * 0.55, 1.0, D, 0.80, 0.5), (wide * 0.66, 3.0, D, 0.45, 1.8), (-wide * 0.10, 1.2, L, 0.55, 0.8)):
            pts = np.stack([t / (2 * np.pi) + 0.5, (s_ + tilt * np.cos(t - turn) + off - s0) / (s1 - s0)], axis=1)
            weight = lambda q, turn=turn: max(0.0, 0.55 + 0.45 * math.cos((-np.pi - 0.2 + (2 * np.pi + 0.4) * q) - turn * 1.7 + 0.6))
            ch.line(ch.px(pts), lambda q, half=half, weight=weight: half * weight(q) ** 1.5, col, op, soft=soft, raw=True)
    ch.tint(lambda a, b: smooth(0.90, 1.0, b), D, 0.55)


def _roll(ch):
    """Vuelta de la manga: dos dobleces."""
    ch.fill(lambda a, b: grad(SHIRT, np.clip(0.52 + 0.36 * np.sin(np.pi * np.clip(b * 2 % 1.0, 0, 1)) + 0.10 * np.cos(a * 2 * np.pi) + 0.05 * np.sin(a * 60 + 5 * b), 0, 1)))
    ch.line([(0, 0.5), (0.25, 0.515), (0.5, 0.49), (0.75, 0.51), (1, 0.5)], 0.9, INK, 0.75, soft=0.3)
    for k in range(13):
        a = (k + 0.5) / 13
        _wedge(ch, a, 0.53 if k % 2 else 0.95, 0.02 * (1 if k % 3 else -1), 0.34 if k % 2 else -0.36, 2.4, SHIRT[0][1], SHIRT[3][1], 0.5)


def _apron(ch):
    """Delantal de lona: sigue las tablas de la malla; ribete óxido, costuras, remiendo y la llamita de Lumbre bordada en el peto."""
    Z = lambda b: HEM + (TOP - HEM) * b

    def tone(a, b):
        du, _dv = _lit(apron_fold, a, Z(b), 0.006, 0.004)
        _du, dv = _lit(apron_fold, a, Z(b), 0.006, 0.003)
        return grad(CANVAS, np.clip(0.60 - 120 * du - 60 * dv + 12 * apron_fold(a, Z(b)), 0, 1))

    ch.fill(tone)
    D, L = "#8a6f4a", CANVAS[3][1]
    ch.tint(lambda a, b: smooth(-0.0056, -0.0078, apron_fold(a, Z(b))), D, 0.50)
    ch.tint(lambda a, b: smooth(0.0066, 0.0084, apron_fold(a, Z(b))), L, 0.55)
    _weave(ch, D, 0.20)
    w = lambda z: (z - HEM) / (TOP - HEM)
    ch.tint(lambda a, b: np.exp(-((b - w(WAIST - 0.022)) / 0.022) ** 2) + 0.7 * np.exp(-((b - w(WAIST + 0.022)) / 0.012) ** 2), D, 0.75)
    for k in range(17):
        a = 0.04 + 0.92 * k / 16
        _wedge(ch, a, w(WAIST - 0.016), 0.012 * math.sin(k * 2.1), -0.10 - 0.05 * math.sin(k * 1.7), 2.6, D, L, 0.60)
        if 1 < k < 15:
            _wedge(ch, a, w(WAIST + 0.016), 0.010 * math.sin(k * 1.3 + 1), 0.055 + 0.02 * math.sin(k * 2.9), 2.2, D, L, 0.45)
    # Harina, tinta y uso: manchas suaves cerca del bajo y del bolsillo.
    for a, b, r, col, op in ((0.30, 0.08, 34, "#a88a5c", 0.35), (0.72, 0.14, 28, "#a88a5c", 0.30), (0.55, 0.05, 40, "#94784e", 0.30)):
        q = ch.px([(a, b)])[0]
        ch.cv.paint(ch.cv.glow(q[0], q[1], r * ch.k, r * ch.k * 0.6, 0.2, 1.5), rgb(col), op, ch.clip)
    # Remiendo cosido, abajo a su izquierda.
    P = [(0.735, 0.185), (0.845, 0.200), (0.835, 0.285), (0.728, 0.272)]
    ch.poly(P, RUST[2][1], 0.92)
    ch.poly([(0.735, 0.185), (0.790, 0.192), (0.782, 0.279), (0.728, 0.272)], RUST[3][1], 0.35, 1.0)
    for (a0, b0), (a1, b1) in zip(P, P[1:] + P[:1]):
        for k in range(6):
            t = (k + 0.5) / 6
            a, b = a0 + (a1 - a0) * t, b0 + (b1 - b0) * t
            m = np.array([(b1 - b0) * ch.hm, -(a1 - a0) * ch.wm])
            m = m / np.linalg.norm(m) * 0.0032
            ch.line([(a - m[0] / ch.wm, b - m[1] / ch.hm), (a, b), (a + m[0] / ch.wm, b + m[1] / ch.hm)], 0.55, CANVAS[3][1], 0.95, n=2)
    # Llama bordada en el peto: gota doble y tres rayos.
    c0 = (0.5, w(1.232))
    E = lambda q: [(c0[0] + 3.4 * x / 1000 / ch.wm, c0[1] + 1.25 * y / 1000 / ch.hm) for x, y in q]         # el peto es más estrecho que el recorte
    drop = E([(0, 25), (6, 14), (11, 3), (9, -7), (0, -12), (-9, -7), (-11, 3), (-5, 12)])
    ch.poly((ch.px(spline(np.array(drop), 8, closed=True)) - (ch.x, ch.y)) / (ch.w, ch.h), RUST[1][1], 1.0)
    core = E([(0, 9), (4.5, 1), (4, -5), (0, -8), (-4, -5), (-4.5, 1)])
    ch.poly((ch.px(spline(np.array(core), 8, closed=True)) - (ch.x, ch.y)) / (ch.w, ch.h), SHIRT[3][1], 1.0)
    for x in (-1, 1):
        ch.line(E([(x * 17, -10), (x * 20, 0), (x * 16, 12)]), spindle(1.5), RUST[2][1], 1.0)
        ch.line(E([(x * 24, -6), (x * 26.5, 1), (x * 24, 8)]), spindle(1.1), RUST[2][1], 0.95)
    ch.line(E([(-20, -19), (0, -22), (20, -19)]), spindle(1.4), RUST[2][1], 1.0)
    # Ribete: banda óxido en todo el borde (la malla añade el vivo).
    for q, wd in (([(0.0, -0.01), (0.5, -0.01), (1.0, -0.01)], 13), ([(0.0, 1.0), (0.5, 1.0), (1.0, 1.0)], 12), ([(0.0, 0.0), (0.0, 0.5), (0.0, 1.0)], 9), ([(1.0, 0.0), (1.0, 0.5), (1.0, 1.0)], 9)):
        ch.line(q, wd, RUST[1][1], 1.0)
        ch.line(q, wd * 0.62, RUST[2][1], 0.9)
    for q in ([(0.022, 0.024), (0.5, 0.024), (0.978, 0.024)], [(0.022, 0.980), (0.5, 0.980), (0.978, 0.980)], [(0.022, 0.024), (0.022, 0.5), (0.022, 0.980)], [(0.978, 0.024), (0.978, 0.5), (0.978, 0.980)]):
        ch.seam(q, dark="#7d5f3c", light=L, stitch=True)


def _pocket(ch, chest=False):
    ch.fill(lambda a, b: grad(CANVAS, np.clip(0.62 + 0.10 * np.sin(a * 7 + 1) * (1 - b) + 0.10 * b - 0.22 * np.exp(-((a - 0.5) / 0.03) ** 2) * (0 if chest else 1), 0, 1)))
    D, L = "#8a6f4a", CANVAS[3][1]
    _weave(ch, D, 0.20)
    top = 0.80 if chest else 0.86
    ch.poly([(-0.1, top), (1.1, top), (1.1, 1.1), (-0.1, 1.1)], RUST[2][1])
    ch.tint(lambda a, b: smooth(top + 0.02, 1.0, b), RUST[3][1], 0.35)
    ch.line([(0, top), (0.5, top), (1, top)], 0.7, INK, 0.8)
    m = 0.045 if not chest else 0.07
    ch.seam([(m, top - 0.03), (m, 0.4), (m * 1.2, m), (0.5, m * 0.9), (1 - m * 1.2, m), (1 - m, 0.4), (1 - m, top - 0.03)], dark="#7d5f3c", light=L, stitch=True)
    if not chest:
        for a in (0.488, 0.512):
            ch.seam([(a, 0.05), (a, 0.45), (a, top)], dark="#7d5f3c", light=L)
        for a, s in ((0.10, 1), (0.40, -1), (0.60, 1), (0.90, -1)):
            _wedge(ch, a, 0.80, 0.07 * s, -0.40, 3.4, D, L, 0.55)
            _wedge(ch, a + 0.04 * s, 0.10, 0.08 * s, 0.30, 3.0, D, L, 0.45)
    else:
        _wedge(ch, 0.18, 0.74, 0.20, -0.36, 2.4, D, L, 0.5)
        _wedge(ch, 0.86, 0.72, -0.16, -0.40, 2.4, D, L, 0.5)


def _kerchief(ch):
    """Pañuelo óxido: pliegues a lo largo, lunares crudos y cenefa. a = 0 delante."""
    f = lambda a, b: np.sin(2 * np.pi * (b * 2.6 + 0.35 * np.cos(2 * np.pi * a) + 0.12 * np.sin(6 * np.pi * a)))
    ch.fill(lambda a, b: grad(RUST, np.clip(0.60 + 0.24 * f(a, b), 0, 1)))
    ch.tint(lambda a, b: smooth(-0.66, -0.80, f(a, b)), INK, 0.55)
    ch.tint(lambda a, b: smooth(0.74, 0.86, f(a, b)), "#cf875c", 0.50)
    for i in range(4):
        for k in range(22):
            q = ch.px([((k + 0.5 * (i % 2) + 0.25) / 22, 0.14 + 0.24 * i)])[0]
            ch.cv.paint(ch.cv.ellipse(q[0], q[1], 2.6 * ch.k, 2.3 * ch.k, n=14), rgb(CANVAS[2][1]), 0.92, ch.clip)


def _knot(ch):
    _base(ch, RUST, 0.62, 0.08)
    for q in ((0.5, 0.95, -0.30, -0.70, 5.0), (0.5, 0.95, 0.28, -0.74, 5.0), (0.5, 0.92, 0.02, -0.80, 4.0)):
        _wedge(ch, *q, INK, "#cf875c", 0.6)
    for a, b in ((0.22, 0.30), (0.42, 0.18), (0.62, 0.32), (0.80, 0.20), (0.34, 0.55), (0.70, 0.58)):
        q = ch.px([(a, b)])[0]
        ch.cv.paint(ch.cv.ellipse(q[0], q[1], 2.6 * ch.k, 2.6 * ch.k, n=14), rgb(CANVAS[2][1]), 0.92, ch.clip)
    ch.line([(0.0, 0.07), (0.5, 0.07), (1.0, 0.07)], 1.2, CANVAS[1][1], 0.9)


def _strap(ch, stops, stitch=True):
    _base(ch, stops, 0.62, 0.0)
    ch.tint(lambda a, b: smooth(0.30, 0.10, b), INK, 0.50)
    ch.tint(lambda a, b: smooth(0.78, 0.92, b), stops[-1][1], 0.55)
    for k in range(4):
        a = (k + ch.rng.uniform(0.2, 0.6)) / 4
        ch.line([(a, 0.5), (a + 0.05, 0.56), (a + 0.10, 0.5)], spindle(3.6), stops[-1][1], 0.30, soft=1.8)
    if stitch:
        for b in (0.20, 0.80):
            for k in range(26):
                ch.line([((k + 0.2) / 26, b), ((k + 0.5) / 26, b), ((k + 0.75) / 26, b)], 0.42, CANVAS[1][1], 0.80, n=2)


def _pants(ch, left):
    """a = 0.5 delante, crece hacia fuera; b = 0 abajo."""
    z = lambda b: 0.120 + 0.680 * b

    def tone(a, b):
        t = (a - 0.5) * 2 * np.pi / 0.96
        du, dv = _lit(pants_fold, t, z(b), 0.04, 0.003)
        return grad(PANTS, np.clip(0.58 - 110 * dv + 22 * pants_fold(t, z(b)) + 0.08 * np.cos(t - 0.5), 0, 1))

    ch.fill(tone)
    D, L = "#171312", "#83766a"
    ch.tint(lambda a, b: smooth(0.40, 0.26, a) * smooth(0.10, 0.20, a), D, 0.40)
    for a in (0.75, 0.25):
        ch.seam([(a, 1.0), (a, 0.5), (a, 0.0)], dark=D, light=L, stitch=a > 0.5)
    h = lambda v: (v - 0.120) / 0.680
    for q in ((0.26, h(0.775), 0.20, 0.022, 5.0), (0.24, h(0.750), 0.22, -0.016, 5.0), (0.27, h(0.725), 0.18, -0.045, 4.0), (0.80, h(0.60), -0.13, -0.035, 4.0), (0.22, h(0.60), 0.16, -0.040, 4.4), (0.72, h(0.52), -0.14, 0.040, 4.4), (0.30, h(0.515), 0.13, 0.035, 4.4),
              (0.97, h(0.505), -0.12, -0.022, 4.0), (0.05, h(0.480), 0.13, 0.028, 4.4), (0.95, h(0.455), -0.13, 0.022, 4.4), (0.36, h(0.40), 0.10, -0.06, 4.0), (0.66, h(0.41), -0.10, -0.07, 4.0)):
        _wedge(ch, *q, D, L, 0.55)
    for k in range(8):
        _wedge(ch, 0.06 + 0.125 * k, h(0.200 + 0.030 * (k % 2)), 0.07 * (1 if k % 2 else -1), 0.055 + 0.02 * math.sin(k * 2.1), 4.4, D, L, 0.58)
    # Rodilla remendada, solo la derecha.
    if not left:
        P = [(0.37, h(0.425)), (0.63, h(0.430)), (0.635, h(0.535)), (0.365, h(0.530))]
        ch.poly(P, "#5b4a3a", 0.95)
        ch.poly([(0.40, h(0.45)), (0.52, h(0.45)), (0.50, h(0.52)), (0.39, h(0.515))], "#7a6650", 0.45, 2.0)
        ch.seam(P + P[:1], dark=D, light="#b09a78", stitch=True)
    ch.tint(lambda a, b: smooth(0.075, 0.03, b), D, 0.6)


def _hip(ch):
    """a = 0 delante, 1 detrás; b = altura."""
    _base(ch, PANTS, 0.58, 0.04)
    D, L = "#171312", "#83766a"
    ch.tint(lambda a, b: smooth(0.70, 1.0, b), D, 0.60)
    for a in (0.0, 0.47):
        ch.seam([(a, 1.0), (a, 0.5), (a, 0.0)], dark=D, light=L)
    ch.seam([(0.60, 0.80), (0.60, 0.30), (0.72, 0.18), (0.84, 0.30), (0.84, 0.80)], dark=D, light=L, stitch=True)       # bolsillo de atrás
    for q in ((0.02, 0.10, 0.18, 0.16, 5.0), (0.03, 0.04, 0.20, 0.02, 5.0), (0.10, 0.34, 0.15, 0.05, 3.6), (0.97, 0.10, -0.20, 0.14, 5.0), (0.95, 0.04, -0.20, 0.03, 4.4)):
        _wedge(ch, *q, D, L, 0.50)


def _hem(ch):
    ch.fill(lambda a, b: grad([(0.0, "#3a332d"), (0.5, "#6a5d4e"), (1.0, "#948571")], np.clip(0.50 + 0.35 * np.sin(np.pi * b) + 0.08 * np.cos(a * 6 * np.pi), 0, 1)))
    ch.seam([(0, 0.24), (0.5, 0.24), (1, 0.24)], dark="#241e1a", light="#b09a78", stitch=True)
    for k in range(9):
        _wedge(ch, 0.05 + k / 9, 0.92, 0.02, -0.55, 2.6, "#2c2621", "#b0a08a", 0.45)


def _arm(ch, skin):
    """Antebrazo: b = 0 junto a la vuelta, 1 en la muñeca; a = 0.5 fuera."""
    ch.fill(lambda a, b: np.broadcast_to(rgb(skin), a.shape + (3,)))
    d = lambda a: np.abs(a - 0.5) * 2
    ch.tint(lambda a, b: smooth(0.50, 0.66, d(a) + 0.05 * np.sin(b * 7)), "#b5745a", 0.66)
    ch.tint(lambda a, b: smooth(0.22, 0.06, b + 0.03 * np.cos(a * 12)), "#94553d", 0.80)
    ch.tint(lambda a, b: np.exp(-(d(a) / 0.18) ** 2) * smooth(0.15, 0.3, b), "#f6c79c", 0.50)
    ch.line([(0.42, 0.26), (0.45, 0.50), (0.47, 0.82)], spindle(3.4), "#b5745a", 0.50, soft=1.6)
    ch.line([(0.60, 0.30), (0.58, 0.55), (0.55, 0.85)], spindle(3.0), "#b5745a", 0.45, soft=1.6)
    for _ in range(70):                                                          # vello corto
        a, b = 0.5 + ch.rng.normal(0, 0.13), ch.rng.uniform(0.22, 0.92)
        ch.line([(a, b), (a + 0.008, b + 0.012), (a + 0.012, b + 0.028)], spindle(0.26), "#6b3d29", 0.38, n=3)


def _band(ch):
    """Muñequera de cuero (mitad de abajo) y trenza de hilo (mitad de arriba)."""
    ch.fill(lambda a, b: grad(HIDE, np.clip(0.50 + 0.30 * np.cos((a - 0.05) * 4 * np.pi) + 0.05 * np.sin(b * 9), 0, 1)))
    for b in (0.07, 0.43):
        ch.line([(0, b), (0.5, b), (1, b)], 0.45, CANVAS[1][1], 0.85)
    ch.poly([(-0.1, 0.5), (1.1, 0.5), (1.1, 1.1), (-0.1, 1.1)], RUST[1][1])
    for k in range(26):
        a = k / 26
        ch.poly([(a, 0.54), (a + 0.022, 0.75), (a + 0.036, 0.75), (a + 0.014, 0.54)], CANVAS[2][1] if k % 2 else SHIRT[2][1], 1.0)
        ch.poly([(a + 0.022, 0.75), (a, 0.96), (a + 0.014, 0.96), (a + 0.036, 0.75)], SHIRT[2][1] if k % 2 else CANVAS[2][1], 1.0)


def _boot(ch):
    """a = 0.5 delante; b = 1 arriba, 0 en la punta."""
    _base(ch, LEATHER, 0.56, 0.05)
    D, L = LEATHER[0][1], LEATHER[3][1]
    d = lambda a: np.abs(a - 0.5)
    ch.tint(lambda a, b: smooth(0.24, 0.40, d(a)) * smooth(0.30, 0.45, b), D, 0.40)
    ch.tint(lambda a, b: smooth(0.86, 1.0, b), D, 0.75)
    # Lengüeta con cordones cruzados.
    for sg in (-1, 1):
        ch.seam([(0.5 + sg * 0.085, 1.0), (0.5 + sg * 0.080, 0.72), (0.5 + sg * 0.060, 0.47), (0.5, 0.43)], dark=D, light=L, stitch=True)
    for k in range(5):
        b = 0.52 + 0.075 * k
        for sg in (-1, 1):
            ch.line([(0.5 - sg * 0.070, b), (0.5, b + 0.030), (0.5 + sg * 0.072, b + 0.062)], 1.5, INK, 0.9)
            ch.line([(0.5 - sg * 0.070, b), (0.5, b + 0.030), (0.5 + sg * 0.072, b + 0.062)], 0.95, CANVAS[1][1], 1.0)
    # Puntera y contrafuerte.
    ch.poly([(0.10, -0.1), (0.90, -0.1), (0.82, 0.215), (0.66, 0.240), (0.5, 0.250), (0.34, 0.240), (0.18, 0.215)], LEATHER[2][1], 0.55)
    ch.seam([(0.18, 0.215), (0.34, 0.240), (0.5, 0.250), (0.66, 0.240), (0.82, 0.215)], dark=D, light=L, stitch=True)
    for sg in (-1, 1):
        ch.seam([(0.5 + sg * 0.47, 0.60), (0.5 + sg * 0.36, 0.55), (0.5 + sg * 0.29, 0.42), (0.5 + sg * 0.27, 0.28)], dark=D, light=L, stitch=True)
    ch.line([(0.40, 0.17), (0.43, 0.12), (0.46, 0.08)], spindle(3.4), "#d6a77c", 0.55, soft=1.0)
    ch.line([(0.40, 0.40), (0.41, 0.34), (0.42, 0.29)], spindle(3.4), L, 0.50, soft=0.9)
    for k, b in enumerate((0.42, 0.39, 0.36)):
        for a, s in ((0.30, 1), (0.70, -1)):
            _wedge(ch, a, b, 0.08 * s, 0.010 * math.sin(k * 3 + a * 5), 2.6, D, L, 0.50)


def _bag(ch, flap):
    _base(ch, HIDE, 0.60 if not flap else 0.66, 0.06)
    D, L = HIDE[0][1], HIDE[3][1]
    ch.tint(lambda a, b: smooth(0.6, 1.05, a) + (0 if flap else smooth(0.40, 0.70, b)), D, 0.50)
    m = 0.07
    ch.seam([(m, 0.97), (m, 0.45), (m * 1.4, m * 1.2), (0.5, m), (1 - m * 1.4, m * 1.2), (1 - m, 0.45), (1 - m, 0.97)], dark=D, light=CANVAS[1][1], stitch=True)
    ch.line([(0.18, 0.80), (0.24, 0.5), (0.20, 0.2)], spindle(4.4), L, 0.50, soft=1.2)
    ch.line([(0.70, 0.75), (0.76, 0.55), (0.72, 0.3)], spindle(2.6), L, 0.35, soft=1.2)
    if flap:                                                                     # llama repujada
        q = [(0.5, 0.80), (0.555, 0.60), (0.57, 0.45), (0.5, 0.32), (0.43, 0.45), (0.45, 0.62)]
        ch.poly((ch.px(spline(np.array(q), 8, closed=True)) - (ch.x, ch.y)) / (ch.w, ch.h), D, 0.70)
        ch.line([(0.5, 0.66), (0.525, 0.50), (0.5, 0.40)], 0.8, L, 0.7)


def _purse(ch):
    """Monedero de tela: pliegues que suben al cordón."""
    ch.fill(lambda a, b: grad(RUST, np.clip(0.58 + 0.16 * np.sin(a * 2 * np.pi * 9 + 1.5 * np.sin(b * 3)) * smooth(0.25, 0.85, b), 0, 1)))
    ch.tint(lambda a, b: smooth(-0.7, -0.9, np.sin(a * 2 * np.pi * 9 + 1.5 * np.sin(b * 3))) * smooth(0.35, 0.7, b), INK, 0.6)
    ch.tint(lambda a, b: smooth(0.25, 0.0, b), INK, 0.4)


def paint_texture(path, name, skin):
    cv = pt.Canvas(SIZE, SIZE, (0, SIZE), (0, SIZE), ss=2)
    rng = np.random.default_rng(12)
    with in_use():
        ch = lambda n: Chart(cv, n, rng)
        for n, fn in (("shirt", _shirt), ("sleeve", _sleeve), ("roll", _roll), ("apron", _apron), ("pocket", _pocket), ("kerchief", _kerchief), ("knot", _knot), ("hip", _hip), ("hem", _hem), ("band", _band), ("boot", _boot), ("sole", cc._sole), ("purse", _purse)):
            fn(ch(n))
        _pocket(ch("chest"), True)
        _pants(ch("pants_l"), True)
        _pants(ch("pants_r"), False)
        _arm(ch("arm"), skin)
        cp._hand(ch("hand"), skin)
        ch("nail").fill(lambda a, b: grad([(0.0, "#c98a70"), (0.35, "#dda488"), (0.80, "#e6b498"), (0.92, "#f3dcc4"), (1.0, "#f3dcc4")], b))
        _strap(ch("tie"), RUST)
        _strap(ch("strap"), HIDE)
        _strap(ch("belt"), LEATHER)
        _bag(ch("pouch"), False)
        _bag(ch("flap"), True)
        cc._shine(ch("gold"), cc.BRONZE)
        cc._shine(ch("steel"), [(0.0, "#2a2624"), (0.5, "#5a534e"), (0.8, "#98908a"), (1.0, "#5f5853")])
        cc._shine(ch("silver"), cc.BRONZE)
        cc._shine(ch("piping"), RUST)
        cc._shine(ch("leather"), HIDE)
        cc._shine(ch("cover"), [(0.0, "#1f3f3e"), (0.5, "#2f5a58"), (1.0, "#4f8a82")])
        ch("lining").fill(lambda a, b: grad(CANVAS, np.clip(0.22 + 0.05 * np.sin(a * 9), 0, 1)))
        note = ch("note")
        note.fill(lambda a, b: grad([(0.0, "#d9c79a"), (1.0, "#fff7df")], np.clip(0.75 + 0.2 * b - 0.3 * a, 0, 1)))
        for k in range(6):
            note.line([(0.12, 0.20 + 0.12 * k), (0.45, 0.205 + 0.12 * k), (0.70 + 0.15 * math.sin(k * 2.3), 0.20 + 0.12 * k)], 0.45, "#6b4a35", 0.8)
        pages = ch("pages")
        pages.fill(lambda a, b: grad([(0.0, "#c9b484"), (1.0, "#fff5d8")], np.clip(0.62 + 0.3 * np.sin(b * 60), 0, 1)))
    color, a = cv.result(rgb("#8a6040"))
    return pt.save_image(name, np.concatenate([color, np.ones_like(a)[..., None]], axis=-1), path)
