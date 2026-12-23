"""Textura del cuerpo de Ciro (T_Ciro_Body): un recorte por prenda, pintado en sus medidas reales con luz plana, sombras de borde
nítido y costuras. La malla (`ciro_outfit.py`) usa el mismo reparto (`ATLAS`)."""

import contextlib
import math

import numpy as np

import alba_cloth_paint as cp
import paint as pt
from alba_cloth_paint import Chart, grad
from atlas import Atlas
from paint import rgb, smooth, spindle, spline

SIZE = 2048
# nombre: (ancho m, alto m, densidad)
CHARTS = {
    "shirt": (0.84, 0.474, 0.92), "sleeve": (0.38, 0.212, 1.10), "vest_f": (0.17, 0.50, 1.45), "vest_b": (0.22, 0.50, 1.25), "under": (0.05, 0.05, 0.5), "scarf": (0.76, 0.24, 1.05),
    "pants_l": (0.44, 0.47, 1.0), "pants_r": (0.44, 0.47, 1.0), "hip": (0.40, 0.175, 0.9), "pocket": (0.080, 0.126, 1.3), "knee": (0.120, 0.138, 1.4), "arm": (0.24, 0.26, 0.9), "hand": (0.24, 0.19, 1.3), "nail": (0.020, 0.024, 1.4),
    "plate": (0.28, 0.115, 1.2), "strap": (0.30, 0.030, 1.5), "strap_d": (0.30, 0.030, 1.3), "tab": (0.075, 0.026, 1.5), "belt": (0.45, 0.044, 1.6), "buckle": (0.061, 0.061, 2.2), "stud": (0.035, 0.035, 1.2),
    "gold": (0.05, 0.12, 0.9), "silver": (0.05, 0.12, 0.9), "steel": (0.05, 0.12, 0.7), "pale": (0.03, 0.03, 0.6), "leather": (0.08, 0.08, 1.0), "pouch": (0.056, 0.074, 1.4), "flap": (0.060, 0.042, 1.4),
    "bracer": (0.26, 0.20, 1.2), "guard": (0.130, 0.215, 1.6), "guard_hand": (0.080, 0.082, 1.6), "boot": (0.36, 0.50, 1.15), "cuff": (0.40, 0.085, 1.2), "sole": (0.55, 0.030, 0.8),
}
ATLAS = Atlas(SIZE, CHARTS)


@contextlib.contextmanager
def in_use():
    """Pone el reparto de Ciro en las herramientas comunes mientras dura el bloque."""
    before = cp.use(CHARTS, ATLAS)
    try:
        yield
    finally:
        cp.use(*before)


INK = "#0f1424"
TEAL = [(0.0, "#1c545e"), (0.35, "#26727b"), (0.65, "#328f95"), (1.0, "#5fbcbb")]
PALE = [(0.0, "#4f9a9c"), (0.45, "#7cc6c4"), (1.0, "#b4e6e0")]
BLUE = [(0.0, "#1d2947"), (0.35, "#2a3f6b"), (0.65, "#3b5787"), (1.0, "#6084b2")]
SCARF = [(0.0, "#202e53"), (0.35, "#2e4775"), (0.65, "#3c6093"), (1.0, "#6790bb")]
SLATE = [(0.0, "#1a1c29"), (0.35, "#292c3d"), (0.65, "#373b4e"), (1.0, "#565c74")]
HIDE = [(0.0, "#291c18"), (0.35, "#4a372d"), (0.65, "#694f40"), (1.0, "#9a7a60")]
HIDE_D = [(0.0, "#221716"), (0.40, "#3f2c28"), (0.70, "#573f36"), (1.0, "#7d5e4e")]


def _base(ch, stops, tone=0.60, wave=0.05):
    """Color plano con una variación grande y suave."""
    ch.fill(lambda a, b: grad(stops, np.clip(tone + wave * np.sin(a * 5.1 + 1.3) * np.cos(b * 4.3 + 0.4), 0, 1)))


def _cel(ch, pts, color, op=0.55, soft=0.35):
    """Mancha de sombra o de luz con borde nítido."""
    ch.poly((ch.px(spline(np.asarray(pts, float), 8, closed=True)) - (ch.x, ch.y)) / (ch.w, ch.h), color, op, soft)


def _wedge(ch, a, b, da, db, w, dark, light, op=0.60):
    """Arruga en cuña: sombra afilada que nace en (a, b) y una luz al lado."""
    ch.line([(a, b), (a + da * 0.5, b + db * 0.5 + 0.004), (a + da, b + db)], lambda t: w * (1 - t) ** 0.8 * (0.35 + 0.65 * min(t / 0.12, 1)), dark, op, soft=0.45)
    ch.line([(a, b), (a + da * 0.45, b + db * 0.45 + 0.004), (a + da * 0.9, b + db * 0.9)], lambda t: w * 0.45 * (1 - t) ** 0.8, light, op * 0.62, soft=0.5, shift=w * 1.25)


def _metal(ch, pts, half, op=1.0):
    """Vivo de plata pintado."""
    ch.line(pts, half + 0.55, INK, 0.85 * op, n=6)
    ch.line(pts, half, "#7f8da3", op, n=6)
    ch.line(pts, half * 0.55, "#c3cedb", op, n=6, shift=half * 0.25)


def _shirt(ch):
    """a = 0.5 delante, 0 y 1 detrás."""
    _base(ch, TEAL, 0.62, 0.05)
    D, L = "#1b5561", "#6cc6c6"
    ch.tint(lambda a, b: smooth(0.80, 0.90, b + 0.04 * np.cos((a - 0.5) * 18)), D, 0.75)          # bajo el embozo
    ch.tint(lambda a, b: np.exp(-((b - 0.150) / 0.040) ** 2), D, 0.65)                             # y bajo el cinturón
    ch.tint(lambda a, b: smooth(0.055, 0.10, np.abs(a - 0.5)) * smooth(0.05, 0.3, b), D, 0.30)
    for q in ((0.462, 0.64, 0.060, -0.115, 5.0), (0.470, 0.50, 0.045, -0.105, 3.6), (0.545, 0.375, -0.075, -0.045, 5.0), (0.452, 0.330, 0.085, -0.012, 5.0), (0.545, 0.300, -0.050, 0.015, 3.6), (0.540, 0.56, -0.026, -0.070, 3.0),
              (0.545, 0.085, -0.060, -0.020, 3.0), (0.10, 0.10, -0.05, -0.04, 3.0), (0.90, 0.10, 0.05, -0.04, 3.0)):
        _wedge(ch, *q, D, L)
    # Abertura del cuello en pico con su vivo claro.
    z = lambda h: (h - 0.898) / 0.474
    both = lambda q: [(0.5 + a, b) for a, b in q] + [(0.5 - a, b) for a, b in q[::-1]]
    out, ins = [(0.0, z(1.258)), (0.030, z(1.296)), (0.036, z(1.372) + 0.02)], [(0.0, z(1.282)), (0.0125, z(1.300)), (0.017, z(1.372) + 0.02)]
    ch.poly(both(out), INK, 0.95)
    ch.poly(both([(a * 0.95, b + 0.005) for a, b in out]), PALE[1][1])
    ch.poly(both([(a * 1.10, b - 0.004) for a, b in ins]), INK, 0.95)
    ch.poly(both(ins), "#20283f")
    ch.line([(0.0, 0.014), (0.5, 0.014), (1.0, 0.014)], 0.45, D, 0.9)


def _sleeve(ch):
    """b = 1 en el hombro, 0 en el bajo; a = 0 fuera, 0.25 delante."""
    _base(ch, TEAL, 0.64, 0.05)
    D, L = "#1b5561", "#6cc6c6"
    ch.tint(lambda a, b: smooth(0.30, 0.42, a) * smooth(0.70, 0.58, a), D, 0.70)              # cara de dentro
    ch.tint(lambda a, b: np.exp(-((a - 0.03) / 0.07) ** 2) + np.exp(-((a - 1.03) / 0.07) ** 2), L, 0.42)
    for a in (0.10, 0.22, 0.33, 0.68, 0.79, 0.90):
        _wedge(ch, a, 0.17, 0.02 * (1 if a < 0.5 else -1), 0.42 + 0.12 * math.sin(a * 20), 4.4, D, L, 0.62)
    for a, s in ((0.36, -1), (0.64, 1)):
        _wedge(ch, a, 0.86, 0.16 * s, -0.10, 4.0, D, L, 0.55)
        _wedge(ch, a, 0.72, 0.14 * s, -0.14, 3.2, D, L, 0.50)
    ch.poly([(-0.1, -0.05), (1.1, -0.05), (1.1, 0.145), (-0.1, 0.145)], PALE[1][1])
    ch.tint(lambda a, b: smooth(0.30, 0.42, a) * smooth(0.70, 0.58, a) * smooth(0.15, 0.14, b), PALE[0][1], 0.75)
    ch.tint(lambda a, b: (np.exp(-((a - 0.06) / 0.05) ** 2) + np.exp(-((a - 0.86) / 0.03) ** 2)) * smooth(0.15, 0.14, b), PALE[2][1], 0.85)
    ch.line([(0, 0.148), (1, 0.148)], 0.55, INK, 0.90)
    ch.line([(0, 0.105), (1, 0.105)], 0.32, "#2d6f74", 0.85)


def _vest_common(ch, D, L):
    # Bajo claro con dos filos.
    ch.tint(lambda a, b: np.exp(-((b - 0.240) / 0.045) ** 2), D, 0.62)
    ch.poly([(-0.1, -0.05), (1.1, -0.05), (1.1, 0.050), (-0.1, 0.050)], PALE[1][1])
    ch.tint(lambda a, b: smooth(0.052, 0.050, b) * (0.5 + 0.5 * np.sin(a * 14 + 1)) ** 3, PALE[2][1], 0.8)
    _metal(ch, [(-0.05, 0.053), (0.5, 0.053), (1.05, 0.053)], 1.1)
    ch.line([(-0.05, 0.014), (0.5, 0.014), (1.05, 0.014)], 0.35, "#2d6f74", 0.8)


def _vest_f(ch):
    """a = 0 en la abertura, 1 en la costura del lado; b = 1 arriba."""
    _base(ch, BLUE, 0.60, 0.06)
    D, L = "#1a2850", "#5c8fce"
    ch.tint(lambda a, b: smooth(0.62, 0.95, a) * smooth(1.0, 0.7, b), D, 0.55)
    ch.tint(lambda a, b: smooth(0.82, 0.92, b + 0.06 * a), D, 0.60)
    _cel(ch, [(0.30, 0.76), (0.52, 0.72), (0.62, 0.62), (0.45, 0.60), (0.30, 0.64)], L, 0.22, 6.0)
    # Panel de la cintura: costura en diagonal y dos vivos celestes.
    ch.poly([(0.15, 0.560), (0.62, 0.655), (1.1, 0.700), (1.1, -0.1), (0.15, -0.1)], D, 0.42)
    for pts in ([(0.15, 0.560), (0.40, 0.610), (0.62, 0.655)], [(0.62, 0.655), (0.53, 0.56), (0.52, 0.42), (0.58, 0.28)]):
        ch.line(pts, 2.0, INK, 0.85)
        ch.line(pts, 1.35, "#4f8ccb", 1.0)
    ch.line([(0.62, 0.655), (0.80, 0.690), (1.0, 0.705)], 0.45, INK, 0.9)
    for q in ((0.95, 0.40, -0.36, -0.05, 4.2), (0.92, 0.335, -0.34, 0.030, 4.0), (0.22, 0.350, 0.30, -0.030, 3.2), (0.90, 0.52, -0.25, 0.05, 3.0), (0.30, 0.290, 0.30, 0.020, 3.4)):
        _wedge(ch, *q, INK, L, 0.52)
    _vest_common(ch, INK, L)
    # Galón de la abertura: claro, con filo de plata por dentro y canto por fuera.
    ch.poly([(-0.1, -0.05), (0.145, -0.05), (0.145, 1.05), (-0.1, 1.05)], PALE[1][1])
    ch.tint(lambda a, b: (a < 0.145) * (np.exp(-((b - 0.66) / 0.10) ** 2) + np.exp(-((b - 0.40) / 0.05) ** 2)), PALE[2][1], 0.75)
    ch.tint(lambda a, b: (a < 0.145) * (smooth(0.82, 0.90, b) + np.exp(-((b - 0.245) / 0.045) ** 2)), PALE[0][1], 0.75)
    _metal(ch, [(0.150, 0.053), (0.150, 0.5), (0.150, 1.02)], 1.7)
    ch.line([(0.060, 0.014), (0.060, 0.5), (0.060, 1.02)], 0.38, "#2d6f74", 0.85)
    ch.line([(0.006, 0.0), (0.006, 0.5), (0.006, 1.0)], 0.7, "#8fa0b3", 0.9)


def _vest_b(ch):
    """a = 0 en el centro de la espalda, 1 en el costado."""
    _base(ch, BLUE, 0.64, 0.05)
    D, L = "#1d2f5c", "#6397d2"
    ch.tint(lambda a, b: smooth(0.60, 0.98, a), D, 0.62)
    ch.tint(lambda a, b: smooth(0.84, 0.93, b + 0.05 * a), D, 0.60)
    _cel(ch, [(0.0, 0.80), (0.30, 0.82), (0.55, 0.76), (0.42, 0.68), (0.0, 0.70)], L, 0.16, 8.0)
    # Canesú con pespunte.
    yoke = [(-0.02, 0.665), (0.22, 0.665), (0.44, 0.590), (0.80, 0.665), (1.02, 0.700)]
    ch.poly([*yoke, (1.1, -0.1), (-0.1, -0.1)], D, 0.26)
    q = ch.px(yoke)
    ch.line(q, 0.55, INK, 0.92, raw=True, n=2)
    for (a0, b0), (a1, b1) in zip(yoke, yoke[1:]):
        m = max(int(math.hypot((a1 - a0) * ch.wm, (b1 - b0) * ch.hm) / 0.0075), 1)
        for k in range(m):
            t0, t1 = (k + 0.2) / m, (k + 0.75) / m
            ch.line([(a0 + (a1 - a0) * t, b0 + (b1 - b0) * t + 0.012) for t in (t0, (t0 + t1) / 2, t1)], 0.36, INK, 0.9, n=3)
    ch.line([(0.0, 0.665), (0.0, 0.4), (0.0, 0.05)], 0.60, INK, 0.9)
    _metal(ch, [(0.44, 0.585), (0.44, 0.45), (0.415, 0.30), (0.43, 0.05)], 2.0)
    for pts in ([(0.80, 0.66), (0.72, 0.58), (0.70, 0.45), (0.68, 0.28)],):
        ch.line(pts, 2.0, INK, 0.85)
        ch.line(pts, 1.35, "#4f8ccb", 1.0)
    for q in ((0.05, 0.345, 0.32, 0.030, 4.2), (0.38, 0.300, -0.30, -0.010, 4.0), (0.92, 0.36, -0.30, -0.030, 4.0), (0.95, 0.44, -0.28, -0.045, 3.2), (0.30, 0.42, -0.20, -0.050, 2.8)):
        _wedge(ch, *q, INK, L, 0.50)
    # Bajo el cinturón se abre y deja ver la camiseta.
    ch.poly([(-0.1, -0.02), (0.43, -0.02), (0.395, 0.205), (-0.1, 0.205)], TEAL[2][1])
    for q in ((0.02, 0.19, 0.20, -0.055, 4.0), (0.36, 0.16, -0.16, -0.055, 3.6), (0.05, 0.10, 0.18, 0.010, 2.8)):
        _wedge(ch, *q, "#1b5561", "#6cc6c6", 0.60)
    ch.poly([(-0.1, 0.160), (0.45, 0.180), (0.45, 0.225), (-0.1, 0.225)], INK, 0.55, 2.0)
    _metal(ch, [(0.43, 0.0), (0.415, 0.10), (0.395, 0.22)], 1.4)
    _vest_common(ch, INK, L)


SCARF_FALL = (0.34, 0.12, 0.02, -0.02, 0.05, 0.18, 0.30, 0.42, 0.55, 0.70, 0.86, 0.97, 1.02, 0.98)      # caída de cada fila de la malla


def scarf_phase(a, f):
    """Fase de los pliegues del embozo: `a` vuelta (0 delante) y `f` caída. La usan la malla y la pintura."""
    return f * 3.1 + 0.55 * np.cos(2 * np.pi * a) + 0.30 * np.sin(4 * np.pi * a + 0.5)


def _scarf(ch):
    """b = 1 dentro del cuello, 0 en el bajo; a = 0 delante, 0.5 detrás."""
    D, L = "#182750", "#6fa2d8"
    xs = np.arange(len(SCARF_FALL))
    fall = lambda b: np.interp((1 - b) * xs[-1], xs, SCARF_FALL)

    def fold(a, b):
        out = smooth(0.74, 0.60, b) * smooth(0.0, 0.10, b)
        return np.sin(2 * np.pi * scarf_phase(a, fall(b))) * out

    ch.fill(lambda a, b: grad(SCARF, np.clip(0.60 + 0.20 * fold(a, b) + 0.04 * np.sin(a * 37), 0, 1)))
    ch.tint(lambda a, b: smooth(0.76, 0.86, b), INK, 0.62)
    # Valle: sombra de borde nítido, más ancha a tramos; cresta con luz.
    wide = lambda a: 0.10 * np.sin(a * 2 * np.pi * 5 + 1.0) + 0.07 * np.sin(a * 2 * np.pi * 11)
    ch.tint(lambda a, b: smooth(-0.62, -0.72, fold(a, b) + wide(a)), D, 0.62)
    ch.tint(lambda a, b: smooth(0.74, 0.84, fold(a, b) + 1.4 * wide(a + 0.13)), L, 0.42)
    for a, b, da, db in ((0.02, 0.50, 0.06, 0.05), (0.09, 0.32, -0.05, -0.08), (0.97, 0.36, -0.06, -0.07), (0.16, 0.44, -0.05, 0.06), (0.86, 0.48, 0.05, 0.05), (0.47, 0.45, 0.07, 0.06), (0.55, 0.30, -0.06, -0.06), (0.35, 0.38, 0.05, 0.07)):
        _wedge(ch, a, b, da, db, 3.4, D, L, 0.50)
    ch.line([(0, 0.055), (0.5, 0.055), (1, 0.055)], 0.35, INK, 0.65)


def _pants(ch, left):
    """a = 0.5 delante, crece hacia fuera; b = 0 abajo."""
    z = lambda h: (h - 0.330) / 0.470
    _base(ch, SLATE, 0.62, 0.05)
    D, L = "#171926", "#6d7694"
    ch.tint(lambda a, b: smooth(0.40, 0.26, a) * smooth(0.10, 0.20, a), D, 0.36)
    ch.tint(lambda a, b: np.exp(-((a - 0.55) / 0.07) ** 2) * smooth(0.45, 0.6, b), L, 0.24)
    # Costuras: raya, lateral, entrepierna y pieza curva.
    ch.line([(0.545, 1.0), (0.54, 0.7), (0.545, 0.45)], 0.42, INK, 0.85)
    ch.line([(0.52, z(0.44)), (0.515, z(0.40)), (0.51, z(0.36))], 0.42, INK, 0.85)
    for a in (0.75, 0.25, 0.02):
        ch.seam([(a, 1.0), (a, 0.5), (a, 0.0)], op=0.75, light=L)
    if left:
        ch.seam([(0.30, z(0.605)), (0.42, z(0.615)), (0.52, z(0.660)), (0.60, z(0.700)), (0.66, z(0.720))], light=L)
    else:
        ch.seam([(0.80, z(0.730)), (0.70, z(0.715)), (0.62, z(0.705)), (0.56, z(0.655)), (0.46, z(0.610)), (0.32, z(0.590))], light=L, stitch=True)
        ch.seam([(0.80, z(0.745)), (0.70, z(0.730)), (0.60, z(0.718))], light=L)
    # Arrugas: ingle, corva, rodilla y recogido sobre la bota.
    for q in ((0.26, z(0.775), 0.20, 0.030, 5.0), (0.24, z(0.755), 0.22, -0.020, 5.0), (0.27, z(0.735), 0.18, -0.055, 4.0), (0.80, z(0.62), -0.13, -0.045, 4.0), (0.22, z(0.62), 0.16, -0.050, 4.4),
              (0.72, z(0.560), -0.14, 0.050, 4.4), (0.30, z(0.555), 0.13, 0.045, 4.4), (0.97, z(0.545), -0.12, -0.030, 4.0), (0.05, z(0.520), 0.13, 0.035, 4.4), (0.95, z(0.505), -0.13, 0.030, 4.4)):
        _wedge(ch, *q, D, L, 0.58)
    for k in range(9):
        a = 0.06 + 0.11 * k
        _wedge(ch, a, z(0.385 + 0.012 * (k % 2)), 0.05 * (1 if k % 2 else -1), 0.105 + 0.03 * math.sin(k * 2.1), 4.6, D, L, 0.62)
        _wedge(ch, a + 0.04, z(0.455 - 0.010 * (k % 3)), 0.07 * (-1 if k % 2 else 1), -0.050, 3.8, D, L, 0.52)
    ch.tint(lambda a, b: smooth(z(0.400), z(0.375), b), D, 0.75)


def _hip(ch):
    """a = 0 delante, 1 detrás; b = altura."""
    _base(ch, SLATE, 0.60, 0.04)
    D, L = "#171926", "#6d7694"
    ch.tint(lambda a, b: smooth(0.42, 0.75, b), D, 0.80)
    ch.line([(0.0, 1.0), (0.0, 0.5), (0.0, 0.0)], 0.6, INK, 0.9)
    ch.line([(0.060, 1.0), (0.060, 0.45), (0.040, 0.24), (0.0, 0.16)], 0.45, INK, 0.9)
    for a in (0.29, 0.72):
        ch.seam([(a, 1.0), (a, 0.5), (a, 0.0)], op=0.75, light=L)
    for q in ((0.02, 0.10, 0.18, 0.16, 5.0), (0.03, 0.04, 0.20, 0.02, 5.0), (0.10, 0.34, 0.15, 0.05, 3.6), (0.97, 0.10, -0.20, 0.14, 5.0), (0.95, 0.04, -0.20, 0.03, 4.4)):
        _wedge(ch, *q, D, L, 0.55)


def _pocket(ch):
    _base(ch, SLATE, 0.70, 0.05)
    ch.tint(lambda a, b: smooth(0.45, 1.0, a), "#171926", 0.35)
    _cel(ch, [(0.12, 0.86), (0.45, 0.86), (0.36, 0.40), (0.14, 0.34)], "#6d7694", 0.30, 1.0)
    ch.seam([(0.09, 0.80), (0.5, 0.80), (0.91, 0.80)], light="#6d7694")
    ch.seam([(0.10, 0.94), (0.11, 0.30)], light="#6d7694", op=0.7)
    ch.seam([(0.90, 0.94), (0.89, 0.30)], light="#6d7694", op=0.7)
    for a in (0.20, 0.80):
        ch.line([(a - 0.05, 0.845), (a, 0.845), (a + 0.05, 0.845)], 1.0, INK, 0.85)


def _knee(ch):
    """Placa facetada: planos en tres tonos y remaches."""
    ch.fill(lambda a, b: grad([(0.0, "#2c303f"), (0.5, "#474d60"), (1.0, "#646c82")], np.clip(0.30 + 0.45 * b, 0, 1)))
    ch.poly([(0.22, 0.98), (0.64, 0.98), (0.56, 0.58), (0.20, 0.50)], "#7c859c", 0.62, 0.3)
    ch.poly([(0.56, 0.58), (0.64, 0.98), (0.98, 0.66), (0.98, 0.42), (0.74, 0.44)], "#3a4052", 0.75, 0.3)
    ch.poly([(0.20, 0.50), (0.56, 0.58), (0.74, 0.44), (0.66, 0.02), (0.30, 0.02)], "#343949", 0.70, 0.3)
    ch.poly([(0.0, 0.52), (0.20, 0.50), (0.30, 0.02), (0.10, 0.24)], "#272b39", 0.80, 0.3)
    for a, b in ((0.20, 0.78), (0.80, 0.78), (0.86, 0.38), (0.68, 0.12)):
        ch.line([(a - 0.030, b), (a, b), (a + 0.030, b)], 2.2, INK, 0.9)
        ch.line([(a - 0.022, b + 0.006), (a + 0.0, b + 0.006), (a + 0.018, b + 0.006)], 1.2, "#8f98ae", 0.9)


def _arm(ch, skin):
    """b = 0 bajo la manga, 1 junto al brazal; a = 0.5 fuera."""
    ch.fill(lambda a, b: np.broadcast_to(rgb(skin), a.shape + (3,)))
    d = lambda a: np.abs(a - 0.5) * 2
    ch.tint(lambda a, b: smooth(0.52, 0.66, d(a) + 0.05 * np.sin(b * 7)), "#e3a088", 0.72)
    ch.tint(lambda a, b: smooth(0.40, 0.22, b + 0.05 * np.cos(a * 12)), "#d98f7a", 0.72)
    ch.tint(lambda a, b: np.exp(-(d(a) / 0.20) ** 2) * smooth(0.35, 0.5, b), "#fff0e2", 0.55)
    _wedge(ch, 0.70, 0.66, 0.05, 0.10, 2.6, "#c97f6c", "#fff0e2", 0.45)
    _wedge(ch, 0.30, 0.66, -0.05, 0.10, 2.6, "#c97f6c", "#fff0e2", 0.45)


def _plate(ch):
    """Hombrera: a de delante a atrás, b hacia fuera."""
    ch.fill(lambda a, b: grad([(0.0, "#1b2039"), (0.4, "#2b3358"), (0.75, "#3d4a78"), (1.0, "#5d72a4")], np.clip(0.38 + 0.40 * np.exp(-((a - 0.5) / 0.20) ** 2) + 0.10 * b, 0, 1)))
    ch.poly([(0.40, 0.0), (0.52, 0.0), (0.56, 0.9), (0.43, 0.9)], "#8fa6d2", 0.45, 1.5)
    ch.line([(0.02, 0.80), (0.5, 0.80), (0.98, 0.80)], 0.45, INK, 0.9)
    ch.line([(0.02, 0.83), (0.5, 0.83), (0.98, 0.83)], 0.35, "#6f82b2", 0.7)


def _strap(ch, stops, stitch=True):
    """Correa: a a lo largo; costuras paralelas y vetas."""
    _base(ch, stops, 0.62, 0.0)
    ch.tint(lambda a, b: smooth(0.30, 0.10, b), INK, 0.55)
    ch.tint(lambda a, b: smooth(0.78, 0.92, b), stops[-1][1], 0.55)
    for k in range(3):
        a = (k + ch.rng.uniform(0.2, 0.6)) / 3
        ch.line([(a, 0.56), (a + 0.07, 0.60), (a + 0.14, 0.56)], spindle(4.0), stops[-1][1], 0.30, soft=2.2)
    if stitch:
        for b in (0.22, 0.78):
            ch.line([(-0.01, b), (1.01, b)], 0.32, stops[0][1], 0.95)


def _belt(ch):
    _strap(ch, HIDE)
    for a in (0.12, 0.37, 0.62, 0.87):
        p = ch.px([(a, 0.5)])[0]
        for r, col in ((2.4, HIDE[3][1]), (1.8, "#140c0a")):
            ch.cv.paint(ch.cv.ellipse(p[0], p[1], r * ch.k, r * ch.k, n=18), rgb(col), 1.0, ch.clip)


def _tab(ch):
    _base(ch, BLUE, 0.66, 0.05)
    ch.tint(lambda a, b: smooth(0.35, 0.12, b), "#1a2850", 0.6)
    for b in (0.16, 0.84):
        ch.line([(-0.02, b), (1.02, b)], 0.38, INK, 0.85)
    ch.line([(0.05, 0.62), (0.5, 0.66), (0.95, 0.62)], spindle(1.8), "#79a8dd", 0.6, soft=0.6)


BRONZE = [(0.0, "#352a1a"), (0.35, "#73603a"), (0.65, "#a8925c"), (1.0, "#e6d8a2")]


def _buckle(ch):
    """Medallón de bronce: aro, cruz de cuatro brazos y centro."""
    r = lambda a, b: np.hypot(a - 0.5, b - 0.5) * 2
    ch.fill(lambda a, b: grad(BRONZE, np.clip(0.48 + 0.45 * ((b - 0.5) - (a - 0.5) * 0.7), 0, 1)))
    ch.tint(lambda a, b: smooth(0.70, 0.66, r(a, b)) * smooth(0.28, 0.32, r(a, b)), "#2c2417", 0.80)
    for k in range(4):
        t = math.pi / 2 * k + math.pi / 4
        d, m = np.array([math.cos(t), math.sin(t)]), np.array([-math.sin(t), math.cos(t)])
        o = np.array([0.5, 0.5])
        ch.poly([o + d * 0.10 + m * 0.045, o + d * 0.345 + m * 0.095, o + d * 0.345 - m * 0.095, o + d * 0.10 - m * 0.045], BRONZE[2][1], 1.0)
        ch.line([o + d * 0.10 + m * 0.040, o + d * 0.22 + m * 0.060, o + d * 0.33 + m * 0.085], 0.5, BRONZE[3][1], 0.9)
    for rad, w in ((0.355, 0.7), (0.44, 0.6)):
        q = [(0.5 + rad * math.cos(t), 0.5 + rad * math.sin(t)) for t in np.linspace(0, 2 * math.pi, 60)]
        ch.line(ch.px(q), w, "#241c10", 0.9, raw=True)


def _shine(ch, stops):
    ch.fill(lambda a, b: grad(stops, np.clip(a + 0.05 * np.sin(b * 12), 0, 1)))


def _stud(ch):
    ch.fill(lambda a, b: grad([(0.0, "#4d586c"), (0.45, "#8793a8"), (0.75, "#b9c4d2"), (1.0, "#e8eef4")], np.clip(0.35 + 0.55 * b - 0.25 * a, 0, 1)))
    ch.poly([(0.10, 0.55), (0.5, 0.95), (0.62, 0.95), (0.22, 0.42)], "#ffffff", 0.45, 0.3)
    ch.poly([(0.55, 0.05), (0.95, 0.45), (0.95, 0.05)], "#3c465a", 0.45, 0.3)


def _pouch(ch, flap):
    _base(ch, HIDE, 0.60 if not flap else 0.68, 0.06)
    ch.tint(lambda a, b: smooth(0.6, 1.0, a) + (0 if flap else smooth(0.35, 0.60, b)), HIDE[0][1], 0.55)
    ch.line([(0.18, 0.80), (0.24, 0.5), (0.20, 0.2)], spindle(3.0), HIDE[3][1], 0.55, soft=0.8)
    m = 0.09
    for pts in ([(m, m), (m, 0.95)], [(1 - m, m), (1 - m, 0.95)], [(m, m), (1 - m, m)]):
        ch.line([pts[0], tuple((np.array(pts[0]) + pts[1]) / 2), pts[1]], 0.35, HIDE[0][1], 0.95)


def _bracer(ch):
    """Manguito de cuero azul muy oscuro con bandas."""
    ch.fill(lambda a, b: grad([(0.0, "#141a33"), (0.4, "#222c52"), (0.75, "#33467a"), (1.0, "#5876b4")], np.clip(0.42 + 0.26 * np.cos((a - 0.05) * 4 * np.pi) + 0.05 * np.sin(b * 9), 0, 1)))
    ch.poly([(-0.1, 0.86), (1.1, 0.86), (1.1, 1.1), (-0.1, 1.1)], "#3b5c9e", 0.75)
    for b in (0.86, 0.90, 0.20):
        ch.line([(0, b), (0.5, b), (1, b)], 0.5, INK, 0.9)
    for a in (0.16, 0.32, 0.50, 0.68, 0.84):
        ch.line([(a, 0.20), (a, 0.5), (a, 0.86)], 0.40, INK, 0.75)


def _guard(ch, small=False):
    """Placa azul con reflejo vertical y, en la grande, un pico de metal."""
    ch.fill(lambda a, b: grad(BLUE, np.clip(0.46 + 0.42 * np.exp(-((a - 0.40) / 0.13) ** 2) - 0.30 * smooth(0.62, 0.95, a), 0, 1)))
    ch.poly([(0.36, 0.06), (0.43, 0.04), (0.50, 0.96), (0.40, 0.96)], "#86b0e4", 0.50, 0.8)
    ch.poly([(0.66, 0.05), (0.74, 0.08), (0.80, 0.80), (0.70, 0.62)], "#192750", 0.50, 0.5)
    if not small:
        ch.poly([(0.05, 0.80), (0.5, 0.52), (0.95, 0.80), (0.95, 1.05), (0.05, 1.05)], "#3f69ac", 0.45)
        _metal(ch, [(0.07, 0.80), (0.28, 0.67), (0.49, 0.535), (0.50, 0.530), (0.51, 0.535), (0.72, 0.67), (0.93, 0.80)], 1.0)


def _boot(ch):
    """a = 0.5 delante; b = 1 arriba, 0 en la punta."""
    _base(ch, HIDE, 0.56, 0.05)
    D, L = HIDE[0][1], HIDE[3][1]
    d = lambda a: np.abs(a - 0.5)
    ch.tint(lambda a, b: smooth(0.24, 0.40, d(a)) * smooth(0.30, 0.45, b), D, 0.42)
    for a in (0.40, 0.70):
        ch.line([(a, 0.90), (a - 0.012, 0.70), (a + 0.006, 0.52)], spindle(5.0), L, 0.46, soft=1.0)
        ch.line([(a, 0.86), (a - 0.010, 0.72), (a + 0.004, 0.58)], spindle(1.6), "#caa27c", 0.45, soft=0.4)
    for a in (0.445, 0.555, 0.25, 0.75):                          # costuras de la caña
        ch.line([(a, 1.0), (a, 0.7), (a, 0.40)], 0.45, D, 0.95)
    ch.line([(0.435, 1.0), (0.435, 0.7), (0.435, 0.40)], 0.35, D, 0.6)
    ch.line([(0.565, 1.0), (0.565, 0.7), (0.565, 0.40)], 0.35, D, 0.6)
    ch.seam([(0.0, 1.0), (0.0, 0.5), (0.0, 0.1)], dark=D, light=L)
    ch.seam([(1.0, 1.0), (1.0, 0.5), (1.0, 0.1)], dark=D, light=L)
    for k, b in enumerate((0.50, 0.475, 0.45, 0.425, 0.40)):      # arrugas del tobillo
        for a, s in ((0.30, 1), (0.70, -1), (0.12, 1), (0.88, -1), (0.50, 1)):
            _wedge(ch, a + 0.02 * math.sin(k * 2 + a * 9), b, 0.09 * s, 0.014 * math.sin(k * 3 + a * 5), 3.0, D, L, 0.50)
    # Contrafuerte y puntera.
    for sg in (-1, 1):
        ch.seam([(0.5 + sg * 0.47, 0.42), (0.5 + sg * 0.36, 0.39), (0.5 + sg * 0.29, 0.31), (0.5 + sg * 0.27, 0.22)], dark=D, light=L, stitch=True)
    cap = [(0.18, 0.165), (0.34, 0.180), (0.5, 0.195), (0.66, 0.180), (0.82, 0.165)]
    ch.seam(cap, dark=D, light=L, stitch=True)
    ch.poly([(0.36, 0.150), (0.44, 0.160), (0.50, 0.100), (0.44, 0.060), (0.38, 0.090)], "#caa27c", 0.30, 5.0)
    ch.line([(0.41, 0.145), (0.43, 0.110), (0.46, 0.080)], spindle(1.8), "#f0d2ac", 0.45, soft=1.0)
    ch.line([(0.44, 0.30), (0.45, 0.25), (0.46, 0.215)], spindle(3.6), L, 0.50, soft=0.8)
    ch.tint(lambda a, b: smooth(0.94, 0.985, b), D, 0.75)


def _cuff(ch):
    _base(ch, HIDE, 0.66, 0.07)
    D, L = HIDE[0][1], HIDE[3][1]
    ch.tint(lambda a, b: smooth(0.25, 0.0, b), D, 0.35)
    for a, da in ((0.10, 0.03), (0.24, -0.02), (0.38, 0.03), (0.52, -0.03), (0.67, 0.02), (0.80, -0.03), (0.92, 0.02)):
        _wedge(ch, a, 0.95, da, -0.60, 3.6, D, L, 0.45)
        ch.line([(a + 0.05, 0.85), (a + 0.055, 0.5), (a + 0.045, 0.2)], spindle(4.6), L, 0.34, soft=1.2)
    ch.line([(0.015, 0.12), (0.5, 0.12), (0.985, 0.12)], 0.42, D, 0.95)
    for a in (0.016, 0.984):
        ch.line([(a, 0.12), (a, 0.5), (a, 1.0)], 0.42, D, 0.95)


def _sole(ch):
    ch.fill(lambda a, b: grad([(0.0, "#101114"), (0.5, "#25262b"), (0.85, "#3f4148"), (1.0, "#1a1a1e")], b))
    for k in range(60):
        a = k / 60
        ch.line([(a, 0.0), (a, 0.14), (a, 0.28)], 0.6, "#08080a", 0.7)


def paint_texture(path, name, skin):
    cv = pt.Canvas(SIZE, SIZE, (0, SIZE), (0, SIZE), ss=2)      # se pinta al doble y se reduce: líneas finas limpias
    rng = np.random.default_rng(12)
    with in_use():
        ch = lambda n: Chart(cv, n, rng)
        for n, fn in (("shirt", _shirt), ("sleeve", _sleeve), ("vest_f", _vest_f), ("vest_b", _vest_b), ("scarf", _scarf), ("hip", _hip), ("pocket", _pocket), ("knee", _knee), ("plate", _plate), ("belt", _belt), ("tab", _tab),
                      ("buckle", _buckle), ("stud", _stud), ("bracer", _bracer), ("guard", _guard), ("boot", _boot), ("cuff", _cuff), ("sole", _sole)):
            fn(ch(n))
        _pants(ch("pants_l"), True)
        _pants(ch("pants_r"), False)
        _guard(ch("guard_hand"), True)
        _arm(ch("arm"), skin)
        cp._hand(ch("hand"), skin)
        cp._nail(ch("nail"))
        _strap(ch("strap"), HIDE)
        _strap(ch("strap_d"), HIDE_D)
        _pouch(ch("pouch"), False)
        _pouch(ch("flap"), True)
        _shine(ch("gold"), BRONZE)
        _shine(ch("silver"), [(0.0, "#3a4457"), (0.25, "#76839a"), (0.55, "#b4c0ce"), (0.75, "#eef4f8"), (1.0, "#8b97aa")])
        _shine(ch("steel"), [(0.0, "#1c2130"), (0.5, "#40475a"), (0.8, "#79839b"), (1.0, "#4a5165")])
        _shine(ch("leather"), HIDE)
        ch("under").fill(lambda a, b: np.broadcast_to(rgb("#1d2b52"), a.shape + (3,)))
        ch("pale").fill(lambda a, b: np.broadcast_to(rgb(PALE[1][1]), a.shape + (3,)))
    color, a = cv.result(rgb("#26407a"))
    return pt.save_image(name, np.concatenate([color, np.ones_like(a)[..., None]], axis=-1), path)
