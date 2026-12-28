"""Tirador de Ceniza (SK_Tirador): espíritu de bruma alto que flota, con cabeza de horno (chimenea inclinada, penacho y placas en
abanico), gorguera de lascas, un cañón de barro cocido con boca de seis pétalos que sujeta con los dos brazos, fuelle de costillas en los
costados, manto roto a la espalda y jirones en lugar de piernas.

Comportamiento "shooter": se mantiene lejos; para avisar se arquea atrás, hincha el fuelle, levanta el cañón y abre los pétalos; el
retroceso del disparo coincide con la salida de la bola de brasa (SM_TiradorProjectile) desde `muzzle`, que no deforma.
"""

import math
import sys

import numpy as np
from mathutils import Vector

import beast_kit as bk
from beast_kit import X, ball, chain, ease, towards
from beast_rig import Clip, Pose, rig
from coloso_moves import deg
from guardian_kit import catmull, unit

NAME, SIZE, HEIGHT, FLOOR, OUTLINE = "Tirador", 1024, (185.0, 225.0), (2.0, 20.0), 0.5
VIEW = ((4, 0, 108), 530)
REACH, OVER = 15.0, 2
DENSITY = {"eye": 2.4, "ivory": 1.0, "dark": 1.2, "wisp": 0.85, "ash": 1.15, "char": 1.15, "clay": 1.15, "fire": 0.9, "vent": 0.8}
SIDES = (("l", 1), ("r", -1))
LEGACY = {"root": None, "body": "root", "chest": "body", "head": "chest", "snout": "chest", "muzzle": "snout", "arm_l": "chest", "arm_r": "chest", "trail_01": "body", "trail_02": "trail_01"}
MIST = ("#1c1230", "#46355f", "#725b93", "#b599c6")
TIPS = ("#5b467f", "#9074ad", "#c9a8d9", "#f8e6f8")

# Cada medida va por parejas: en reposo y en el aviso (m).
LINE = (np.array([(0, 0.02, 0.62), (0, 0.01, 1.06), (0, 0.00, 1.40), (0, -0.01, 1.74)]), np.array([(0, -0.04, 0.62), (0, 0.085, 1.02), (0, 0.155, 1.345), (0, 0.205, 1.67)]))
BELLY, CHEST, HEAD = ((0, 0, 0.88), (0, 0.03, 0.86)), ((0, 0.01, 1.18), (0, 0.13, 1.16)), (0, -0.01, 1.56)
BARREL, LENGTH, LIP, PITCH = ((0, -0.12, 1.20), (0, -0.08, 1.18)), (0.44, 0.36), (0.118, 0.165), (0, 24)
SHOULDER, ELBOW = ((0.24, -0.01, 1.28), (0.35, 0.11, 1.26)), ((0.335, -0.12, 0.985), (0.52, -0.04, 1.06))
TRAIL = (np.array([(0, 0.02, 0.60), (0, 0.06, 0.42), (0, 0.13, 0.26), (0, 0.22, 0.10)]), np.array([(0, -0.04, 0.60), (0, -0.075, 0.43), (0, -0.18, 0.28), (0, -0.34, 0.155)]))
CLOAK = (np.array([(0, 0.18, 1.29), (0, 0.31, 0.96), (0, 0.42, 0.69)]), np.array([(0, 0.35, 1.27), (0, 0.53, 0.93), (0, 0.72, 0.68)]))
CROWN, TILT = (0, 0.025, 1.645), (16, 34)
PLATES = ((180, 0.20), (142, 0.19), (218, 0.19), (106, 0.155), (254, 0.155))
PLUME = ((0.0, 0.34, 0.052), (0.045, 0.25, 0.040), (-0.045, 0.22, 0.038))
PETALS = [2 * math.pi * k / 6 + 0.52 for k in range(6)]
FWD, UP, SIDE = np.array([0, -1.0, 0]), np.array([0, 0, 1.0]), np.array([1.0, 0, 0])
JOINTS = np.array([0.0, 0.5, 1.0])


def lean(v, degrees):
    """Inclina hacia atrás (diseño)."""
    a = math.radians(degrees)
    v = np.asarray(v, float)
    return np.array([v[0], v[1] * math.cos(a) + v[2] * math.sin(a), v[2] * math.cos(a) - v[1] * math.sin(a)])


def plate(k, w):
    """Placa `k` del abanico: base y rumbo en los ejes de la chimenea."""
    a, _h = math.radians(PLATES[k][0]), PLATES[k][1]
    e = np.array([math.sin(a), -math.cos(a), 0])
    return e * 0.108 + (0, 0, 0.015), unit(UP + e * (0.42 + 0.53 * w))


def petal(k, w):
    """Pétalo `k`: hacia fuera y rumbo, en los ejes del cañón en reposo."""
    e = SIDE * math.cos(PETALS[k]) + UP * math.sin(PETALS[k])
    return e, unit(FWD * (1.0 - 0.45 * w) + e * (0.10 + 0.85 * w))


def plume(k, w, n=None):
    """Mechón del penacho desde la boca de la chimenea (reposo: cae atrás; aviso: tieso)."""
    x, ln, _r = PLUME[k]
    fall = np.array([(0, 0, 0), (x, 0.04, ln * 0.40), (x * 2.2, 0.16, ln * 0.62), (x * 2.6, 0.30, ln * 0.50)])
    rise = np.array([(0, 0, 0), (x, 0.05, ln * 0.55), (x * 2.4, 0.13, ln * 1.05), (x * 3.4, 0.22, ln * 1.55)])
    s = np.linspace(0, 1, 7) if n is None else n
    return catmull(fall, s) * (1 - w) + catmull(rise, s) * w


def bones():
    L, b = LINE[0], np.array(BARREL[0])
    out = [("root", (0, 0, 0), (0, -0.15, 0), None)] + [(n, tuple(L[i]), tuple(L[i + 1]), p) for i, (n, p) in enumerate((("body", "root"), ("chest", "body"), ("head", "chest")))]
    out += [("snout", tuple(b), tuple(b + FWD * 0.38), "chest"), ("muzzle", tuple(b + FWD * 0.46), tuple(b + FWD * 0.58), "snout")]
    hand = b + FWD * 0.20 - UP * 0.045
    for n, s in SIDES:
        f = np.array([s, 1, 1])
        out += [(f"arm_{n}", tuple(np.array(SHOULDER[0]) * f), tuple(np.array(ELBOW[0]) * f), "chest"), (f"hand_{n}", tuple(np.array(ELBOW[0]) * f), tuple(hand + SIDE * s * 0.118), f"arm_{n}")]
    out += [(f"trail_{i + 1:02d}", tuple(TRAIL[0][i]), tuple(TRAIL[0][i + 1]), "body" if i == 0 else f"trail_{i:02d}") for i in range(3)]
    out += [(f"cloak_{i + 1:02d}", tuple(CLOAK[0][i]), tuple(CLOAK[0][i + 1]), "chest" if i == 0 else "cloak_01") for i in range(2)]
    # Vientre, fuelle y labio del cañón no tienen hijos: son los que se hinchan por ejes.
    out += [("belly", BELLY[0], tuple(np.array(BELLY[0]) + (0, 0, 0.12)), "body"), ("bellows", CHEST[0], tuple(np.array(CHEST[0]) + (0, 0, 0.12)), "chest"), ("lip", tuple(b + FWD * 0.40), tuple(b + FWD * 0.50), "snout"),
            ("ember", tuple(b + FWD * 0.31), tuple(b + FWD * 0.40), "snout"), ("crown", CROWN, tuple(np.array(CROWN) + lean(UP * 0.2, TILT[0])), "head")]
    out += [(f"brow_{n}", (0.070 * s, HEAD[1] - 0.128, HEAD[2] + 0.052), (0.070 * s, HEAD[1] - 0.128, HEAD[2] + 0.11), "head") for n, s in SIDES]
    for k in range(5):
        q, f = (lean(v, TILT[0]) for v in plate(k, 0))
        out.append((f"plate_{k + 1}", tuple(np.array(CROWN) + q), tuple(np.array(CROWN) + q + f * PLATES[k][1]), "crown"))
    for k in range(6):
        e, f = petal(k, 0)
        q = b + FWD * LENGTH[0] + e * (LIP[0] - 0.006)
        out.append((f"petal_{k + 1}", tuple(q), tuple(q + f * 0.12), "snout"))
    top = np.array(CROWN) + lean(UP * 0.17, TILT[0])
    for k in range(3):
        p = top + plume(k, 0.55, JOINTS)
        out += [(f"plume_{k + 1}_01", tuple(p[0]), tuple(p[1]), "crown"), (f"plume_{k + 1}_02", tuple(p[1]), tuple(p[2]), f"plume_{k + 1}_01")]
    order = list(LEGACY)
    return sorted(out, key=lambda q: order.index(q[0]) if q[0] in order else len(order))


# ---------------------------------------------------------------------------
# Malla
# ---------------------------------------------------------------------------

def build():
    b = bk.Beast()
    base, belly, chest, head = (0, 0.02, 0.62), BELLY[0], np.array(CHEST[0]), np.array(HEAD)
    blobs = [ball(base, (0.165, 0.160, 0.17)), ball(belly, (0.225, 0.210, 0.23)), ball(chest, (0.225, 0.200, 0.21)), ball((chest + head) / 2, (0.135, 0.130, 0.16)), ball(head, (0.150, 0.150, 0.155))]
    blobs += [ball(chest + (s * 0.19, 0.01, 0.10), (0.095, 0.090, 0.090)) for s in (1, -1)]
    blobs += [ball(head + (s * 0.085, -0.085, -0.095), (0.055, 0.050, 0.040)) for s in (1, -1)]                                   # pómulos
    skeleton = [(n, tuple(X((0, 0, z0))), tuple(X((0, 0, z1)))) for n, z0, z1 in (("body", 0.50, 0.70), ("belly", 0.76, 1.00), ("bellows", 1.07, 1.29), ("chest", 1.36, 1.42), ("head", 1.47, 1.70))]
    face = lambda q: np.exp(-((q[:, 0] / 0.13) ** 4 + ((q[:, 2] - 1.50) / 0.085) ** 4)) * ease(-0.04, -0.10, q[:, 1])
    seams = lambda q, n: (1 - ease(0.0, 0.010, np.abs(((q[:, 2] - 0.80) / 0.085 + 0.12 * np.sin(np.arctan2(q[:, 0], -q[:, 1]) * 3)) % 1.0 - 0.5) * 0.085)) * ease(0.74, 0.80, q[:, 2]) * ease(1.24, 1.16, q[:, 2])
    skin = b.skin(blobs, 5200, skeleton, voxel=1.0, smooth=6, ramp=MIST, depth=0.30, power=1.0, broad=15.0, patchy=0.45,
                  tone=lambda q, n: 0.38 + 0.16 * ease(0.1, 0.9, n[:, 2]) * (q[:, 2] > 0.8) + 0.10 * ease(1.35, 1.62, q[:, 2]) - 0.18 * ease(0.86, 0.60, q[:, 2]),
                  amp=lambda q: 1 - 0.85 * face(q),
                  tints=[(seams, "#1a0f28", 0.60), (lambda q, n: ease(1.02, 1.16, q[:, 2]) * ease(1.40, 1.30, q[:, 2]) * ease(-0.05, -0.16, q[:, 1]), "#8a4a52", 0.35)])
    b.parts[-1]["open"] = 0.32
    b.parts[-1]["licks"] = bk.licks(skin, lambda q: 3.9 - 1.3 * ease(1.40, 1.50, q[:, 2]), lambda q, n: np.stack([0.30 * np.sin(q[:, 2] * 13 + 1.5 * np.arctan2(q[:, 0], -q[:, 1])), 0.12 + 0 * q[:, 0], -np.ones(len(q))], axis=1), long=3.8, seed=21, curl=0.35)
    D = lambda p: np.array([p[1], -p[0], p[2]]) / 100.0

    # Cabeza de horno
    up = lean(UP, TILT[0])
    pipe = [(-0.05, 0), (-0.04, 0.125), (0.03, 0.112), (0.12, 0.088), (0.185, 0.090), (0.195, 0.104), (0.222, 0.108), (0.230, 0.096), (0.19, 0.070), (0.10, 0.055), (0.08, 0)]
    b.lathe(pipe, CROWN, up, "crown", up=(0, 1, 0), segs=24, rows=28, wobble=0.035, seed=1, lip=7, length_cm=23.0, deep=20.0, bands=((3.0, 5.0), (19.0, 22.6)), soot=0.55, open=0.45, ramp=("#241634", "#4d3a5c", "#7d6480", "#c4a8b4"))
    b.coal(np.array(CROWN) + up * 0.125, (0.058, 0.058, 0.034), "crown", seed=2, rest=0.75, tris=110, aim=(0.3, 0, 1))
    for k, (_a, h) in enumerate(PLATES):
        q, f = (lean(v, TILT[0]) for v in plate(k, 0))
        a = math.radians(PLATES[k][0])
        b.flake(np.array(CROWN) + q + f * h * 0.55, (0.050, h * 0.62, 0.017), f"plate_{k + 1}", f, lean((math.sin(a), -math.cos(a), 0), TILT[0]), seed=200 + k, kind="ash" if k % 2 else "char", taper=0.30, tris=120, chips=6)
    for n, s in SIDES:
        b.flake(head + (s * 0.070, -0.128, 0.052), (0.036, 0.076, 0.017), f"brow_{n}", (s, 0.42, 0.26), (0, -0.6, 1), seed=211 + s, kind="char", taper=0.10, tris=90)
        p, nrm = skin.cast(head + (s * 0.064, -1, -0.050), (0, 1, 0), -0.010)
        b.lens(p, nrm, (0.063, 0.056, 0.020), "head", kind="dark", slot="Body", rings=7, segs=20)
        b.lens(p + nrm * 1.0, nrm, (0.050, 0.044, 0.020), "head", pupil=(0.36, 0.52), look=(-0.12 * s, -0.04), rings=8, segs=24, ramp=("#d8691e", "#ffb038", "#ffd668", "#fff6cc"))
    top = np.array(CROWN) + lean(UP * 0.17, TILT[0])
    for k, (x, _ln, r) in enumerate(PLUME):
        b.lock(top + plume(k, 0.55), r, chain((f"plume_{k + 1}_01", 0), (f"plume_{k + 1}_02", 0.5), soft=0.22), out=(x * 3, 1, 0.2), flat=0.75, base=MIST, tip=TIPS, cut=0.42, sides=9, rows=14)

    # Cañón de barro: aros, pétalos y brasa
    o = np.array(BARREL[0])
    tube = [(0, 0), (0.0, 0.135), (0.05, 0.150), (0.088, 0.128), (0.092, 0.138), (0.114, 0.136), (0.118, 0.114), (0.188, 0.104), (0.192, 0.117), (0.214, 0.117), (0.218, 0.103), (0.282, 0.102), (0.286, 0.115), (0.308, 0.115), (0.312, 0.103), (0.36, 0.105),
            (0.425, 0.118), (0.440, 0.118), (0.450, 0.106), (0.39, 0.080), (0.25, 0.064), (0.22, 0)]
    b.lathe(tube, o, FWD, lambda z: {"snout": 1 - float(ease(0.25, 0.39, z)), "lip": float(ease(0.25, 0.39, z))} if 0.25 < z < 0.39 else {("lip" if z > 0.3 else "snout"): 1.0}, segs=26, rows=52, wobble=0.012, seed=3, lip=18, length_cm=45.0, deep=40.0,
            bands=((9.0, 11.6), (19.0, 21.6), (28.4, 31.0)))
    b.lens(X(o + FWD * 0.31), towards(FWD), (0.062, 0.062, 0.054), "ember", kind="fire", rings=12, segs=20)
    for k in range(6):
        e, f = petal(k, 0)
        q = o + FWD * LENGTH[0] + e * (LIP[0] - 0.006)
        st = b.flake(q + f * 0.058, (0.050, 0.080, 0.016), f"petal_{k + 1}", f, e, seed=70 + k, kind="ash" if k % 2 else "char", taper=0.28, tris=120, chips=6)
        st.fissure(towards(-e), towards(f), 9.0, width=0.34, step=1.6, rest=0.25, warn=1.0, seed=k)

    # Gorguera y hombros
    for k in range(11):
        a = 2 * math.pi * k / 11
        e = np.array([math.sin(a), -math.cos(a), 0])
        f = unit(e * 0.75 + UP * 0.75)
        q = chest * 0.56 + head * 0.44 + (e[0] * 0.185, e[1] * 0.165, -0.01)
        b.flake(q + f * 0.045, (0.056, 0.080 + 0.020 * (k % 2), 0.018), "chest", f, e, seed=90 + k, kind="ash" if k % 3 else "char", taper=0.25, tris=110, chips=6)
    for n, s in SIDES:
        for k in range(4):                                     # costillas del fuelle
            z, pts = 1.14 - 0.085 * k, []
            for t in np.linspace(-45, 48, 8):
                t = math.radians(t)
                pts.append(D(skin.cast((s * math.cos(t) * 2, chest[1] - math.sin(t) * 2, z - 0.03 * math.sin(t)), (-math.cos(t) * s, math.sin(t), 0), 0.001)[0]))
            b.lock(pts, [(0, 0.002), (0.2, 0.010), (0.5, 0.014), (0.8, 0.010), (1, 0.002)], "bellows" if k < 2 else "belly", out=(s, 0, 0), kind="vent", flat=0.8, sides=7, rows=14)
            b.parts[-1]["out"] = towards((s, 0, 0))
        f = np.array([s, 1, 1])
        sh, el, hd = np.array(SHOULDER[0]) * f, np.array(ELBOW[0]) * f, o + FWD * 0.20 - UP * 0.045 + SIDE * s * 0.118
        b.lock([sh - (s * 0.075, 0, -0.015), sh, el, hd], [(0, 0.040), (0.12, 0.068), (0.55, 0.050), (0.9, 0.037), (1, 0.036)], chain((f"arm_{n}", 0), (f"hand_{n}", 0.57)), out=(0, 0, 1), flat=0.95, base=MIST, tip=(MIST[1], MIST[2], MIST[2], MIST[3]), cut=0.55, sides=10, rows=16, blunt=True, carve=0.8, ghost=True)
        for i in range(3):                                     # dedos que abrazan el cañón
            wrap = [o + FWD * (0.185 + 0.030 * i + 0.012 * j) + (SIDE * s * math.cos(a) + UP * math.sin(a)) * r for j, (a, r) in enumerate(((-0.42, 0.124), (0.05, 0.136), (0.55, 0.137), (1.00 - 0.12 * i, 0.126)))]
            b.lock(wrap, 0.026, "snout", out=(s, 0, 0), flat=0.8, base=MIST, tip=TIPS, cut=0.45, sides=7, rows=8, lines=3)
        b.flake(sh + (s * 0.035, -0.010, 0.060), (0.075, 0.092, 0.024), "bellows", (s * 0.8, 0.1, -0.45), (s * 0.55, 0, 0.85), seed=120 + s, kind="ash", taper=0.15, tris=130, chips=6)
        b.flake(sh + (s * 0.055, 0.015, 0.018), (0.058, 0.080, 0.020), "bellows", (s * 0.6, 0.15, -0.8), (s * 0.9, 0, 0.5), seed=124 + s, kind="char", taper=0.20, tris=100)
        b.lock([el + (0, 0.02, 0), el + (s * 0.05, 0.08, -0.02), el + (s * 0.08, 0.17, 0.03)], 0.042, f"arm_{n}", out=(0, 0, 1), flat=0.6, base=MIST, tip=TIPS, cut=0.48, sides=8, rows=9)

    # Jirones y manto roto
    links = chain(("trail_01", 0), ("trail_02", 0.38), ("trail_03", 0.70), soft=0.17)
    for k in range(9):
        a = 2 * math.pi * k / 9
        e, ln = np.array([math.sin(a), -math.cos(a), 0]), 0.42 + 0.12 * math.sin(k * 2.3)
        q = np.array(base) + e * 0.115 - (0, 0, 0.02)
        b.lock([q + (0, 0, 0.05) - e * 0.03, q, q + e * 0.05 + (0, 0.03, -ln * 0.38), q + e * 0.055 + (0, 0.10, -ln * 0.75), q + e * 0.02 + (0, 0.21, -ln)], 0.080, links, out=e, flat=0.55, power=0.7, base=MIST, tip=TIPS, cut=0.60, sides=8, rows=14, light=-0.05 + 0.05 * (k % 2), lines=6)
    links = chain(("cloak_01", 0), ("cloak_02", 0.5), soft=0.22)
    for k in range(5):
        t = (k - 2) / 2
        q = chest + (t * 0.20, 0.165 - 0.04 * abs(t), 0.12)
        b.lock([q - (0, 0.03, -0.03), q + (t * 0.06, 0.09, -0.16), q + (t * 0.12, 0.15, -0.40 + 0.05 * abs(t)), q + (t * 0.14, 0.24, -0.62 + 0.10 * abs(t))], 0.092, links, out=(t * 0.4, 1, 0.2), flat=0.30, power=0.62, base=MIST, tip=TIPS, cut=0.66, sides=8, rows=14, light=0.03 * (k % 2), lines=7)
    return b


# ---------------------------------------------------------------------------
# Poses: cm (adelante, a su izquierda, arriba) y grados (alabeo, cabeceo, guiñada)
# ---------------------------------------------------------------------------

REST = {"move": (0, 0, 0), "turn": (0, 0, 0), "grow": (1.0,), "arch": (0.0,), "swell": (0.0,), "nod": (0, 0), "aim": (0, 0), "short": (0.0,), "bloom": (0.0,), "coal": (1.0,), "plume": (0.0,), "sway": (0, 0), "fan": (0.0,), "frown": (0.0,), "arms": (0.0,), "trail": (0.0,), "waft": (0, 0), "cloak": (0.0,), "flap": (0, 0)}
_BONES = rig(sys.modules[__name__])


def solve(p):
    pose = Pose(_BONES)
    one = lambda k: float(p[k][0])
    mix = lambda pair, w: np.asarray(pair[0], float) * (1 - w) + np.asarray(pair[1], float) * w
    g, q, move, pivot = one("grow"), deg(*p["turn"]), Vector(p["move"]), Vector(X((0, 0, 0.75)))
    place = lambda d: move + (pivot + q @ (Vector(X(np.asarray(d, float))) - pivot)) * g
    vec = lambda v: Vector(towards(v)) * 100.0 * g
    w, air = one("arch"), one("swell")
    pose.run(["body", "chest", "head"], [place(v) for v in mix(LINE, w)], size=g)
    roll, pitch = p["nod"]
    pose.put("head", pose.turn["head"] @ deg(roll, pitch, 0))
    pose.put("belly", at=place(mix(BELLY, w)), squash=(1 + 0.29 * air, 1 + 0.22 * air, 1 + 0.04 * air))
    pose.put("bellows", at=place(mix(CHEST, w)), squash=(1 + 0.45 * air, 1 + 0.47 * air, 1 + 0.12 * air))
    # Cañón
    tip, push = p["aim"]
    aim = q @ deg(0, -(w * PITCH[1] + tip), 0)
    o = place(mix(BARREL, w)) + aim @ Vector((push * g, 0, 0))
    k, bloom = one("short"), one("bloom")
    long, wide = LENGTH[0] + (LENGTH[1] - LENGTH[0]) * k, LIP[0] + (LIP[1] - LIP[0]) * bloom
    pose.put("snout", aim, at=o)
    pose.put("muzzle", at=o + aim @ vec(FWD * (long + 0.02)))
    pose.put("lip", at=o + aim @ vec(FWD * (long - 0.04)), squash=(1, wide / LIP[0], wide / LIP[0]))
    pose.put("ember", at=o + aim @ vec(FWD * (long - 0.13 + 0.12 * bloom)), size=g * one("coal"))
    for i in range(6):
        e, f0 = petal(i, 0)
        f1 = petal(i, bloom)[1]
        pose.put(f"petal_{i + 1}", aim @ Vector(towards(f0)).rotation_difference(Vector(towards(f1))), at=o + aim @ vec(FWD * long + e * (wide - 0.006)))
    a = one("arms")
    for n, s in SIDES:
        f = np.array([s, 1, 1])
        hand = o + aim @ vec(FWD * 0.20 - UP * 0.045 + SIDE * s * 0.118)
        pose.run([f"arm_{n}", f"hand_{n}"], [place(mix(SHOULDER, max(a, air)) * f), place(mix(ELBOW, a) * f) + aim @ Vector((push * 0.4 * g, 0, 0)), hand])
        elbow, (head, tail, _up) = pose.at[f"hand_{n}"], pose.rest[f"hand_{n}"]
        pose.put(f"hand_{n}", pose.turn[f"hand_{n}"], at=elbow, squash=(hand - elbow).length / ((tail - head).length * g))   # la muñeca nunca suelta el cañón
    # Chimenea, placas y penacho
    fan, crown = one("fan"), "crown"
    pose.put(crown, pose.turn["head"] @ deg(0, -(TILT[1] - TILT[0]) * fan * 0.6, 0), size=g * (1 + 0.10 * fan))
    for i in range(5):
        f0, f1 = (Vector(towards(lean(plate(i, v)[1], TILT[0]))) for v in (0, fan))
        pose.put(f"plate_{i + 1}", pose.turned(f"plate_{i + 1}", f0.rotation_difference(f1)))
    back, aside = np.radians(p["sway"])
    for i in range(3):
        line = plume(i, one("plume"), JOINTS)
        base = pose.at[crown] + pose.turn[crown] @ (pose.rest[f"plume_{i + 1}_01"][0] - pose.rest[crown][0]) * pose.size[crown]
        pts = [base]
        for j in (1, 2):
            d = q @ deg(math.degrees(aside) * j * 0.6, -math.degrees(back) * j * 0.6, 0) @ vec(line[j] - line[j - 1])
            pts.append(pts[-1] + d)
        pose.run([f"plume_{i + 1}_01", f"plume_{i + 1}_02"], pts)
    frown = one("frown")
    for n, s in SIDES:
        pose.put(f"brow_{n}", pose.turned(f"brow_{n}", deg(16 * s * frown, 0, 0)), move=(0.4 * frown, 0, -1.2 * frown))
    # Jirones y manto
    for names, pair, w, sway in ((["trail_01", "trail_02", "trail_03"], TRAIL, one("trail"), p["waft"]), (["cloak_01", "cloak_02"], CLOAK, one("cloak"), p["flap"])):
        line = mix(pair, w)
        root = place(line[0]) if names[0] == "trail_01" else place(np.asarray(pair[0][0]) * (1 - one("arch")) + np.asarray(pair[1][0]) * one("arch"))
        pts = [root]
        for j in range(1, len(line)):
            d = deg(sway[1] * (0.5 + 0.4 * j), sway[0] * (0.5 + 0.4 * j), 0) @ (q @ vec(line[j] - line[j - 1]))
            pts.append(pts[-1] + d)
        pose.run(names, pts)
    return pose


def strike(pose):
    """Retroceso del cañón (cm hacia atrás): el golpe del Tirador es el culatazo del disparo."""
    return -pose.at["muzzle"].x


WARN = {"arch": (1.0,), "swell": (1.0,), "short": (1.0,), "bloom": (1.0,), "coal": (1.75,), "plume": (1.0,), "fan": (1.0,), "frown": (1.0,), "arms": (1.0,), "trail": (1.0,), "cloak": (1.0,), "nod": (0, 4)}


def clips(t, row):
    s, c = math.sin, math.cos

    def idle(a):                                               # flota y respira por el fuelle
        b = 0.5 - 0.5 * c(a - 0.6)
        return {"move": (0, 0, 4 * s(a)), "turn": (1.2 * s(a - 0.8), 0, 0), "swell": (0.12 * b,), "nod": (2 * s(a - 1.2), 2 * s(a + 1)), "aim": (2 * s(a - 0.4), 0.6 * s(a)), "coal": (1 + 0.06 * s(a),), "sway": (7 * s(a - 1.0), 5 * s(a + 0.5)), "bloom": (0.05 * b,),
                "waft": (7 * s(a - 1.2), 5 * s(a - 0.4)), "flap": (-4 * b, 4 * s(a - 0.9)), "arms": (0.05 * b,)}

    def move(a):                                               # se desliza inclinado, con los jirones detrás
        return {"move": (0, 2 * s(a), 2.5 * s(2 * a)), "turn": (3 * s(a), 9 + 1.5 * s(2 * a), 0), "nod": (-2 * s(a), -8), "aim": (6 + 2 * s(2 * a - 0.6), 0), "sway": (16 + 6 * s(2 * a - 1.0), 6 * s(a - 0.5)), "waft": (21 + 6 * s(2 * a - 1.2), 9 * s(a - 1.0)), "flap": (13 + 5 * s(2 * a - 1.0), 6 * s(a - 0.7))}

    n = t["windup"]
    gather = {"move": (3, 0, -5), "turn": (0, 9, 0), "swell": (-0.12,), "nod": (0, 6), "aim": (-12, -4), "sway": (-10, 0), "waft": (-10, 0), "frown": (0.6,), "bloom": (-0.05,), "coal": (0.85,)}

    def strain(f, out):                                        # tiembla de presión mientras aguanta
        k = min(1.0, max(0.0, (f - 13) / 3))
        out["turn"] = out["turn"] + k * np.array([0.9 * s(f * 2.3), 0, 0])
        out["aim"] = out["aim"] + k * np.array([1.2 * s(f * 2.0), 0])
        out["sway"] = out["sway"] + k * np.array([3 * s(f * 1.7), 3 * s(f * 2.2)])
        out["swell"] = out["swell"] + k * 0.03 * s(f * 1.6)

    windup = Clip(REST, n, [(0, {}), (4, gather, "out"), (13, WARN, "back"), (n, {**WARN, "swell": (1.08,), "coal": (1.95,), "move": (-2, 0, 1), "aim": (3, 0)})], tremble=strain)

    n, act = t["attack"], t["active"]
    kick = {"move": (-13, 0, 3), "turn": (0, -13, 0), "arch": (0.55,), "swell": (-0.22,), "nod": (0, 8), "aim": (13, -15), "short": (1.7,), "bloom": (1.25,), "coal": (0.70,), "plume": (0.6,), "sway": (-34, 0), "fan": (0.8,), "frown": (1.0,), "arms": (0.55,), "trail": (0.35,), "waft": (-26, 0), "cloak": (0.2,), "flap": (-16, 0)}
    hold = {**kick, "move": (-16, 0, 4), "turn": (0, -15, 0), "aim": (16, -14), "short": (1.45,), "coal": (0.60,), "sway": (-20, 0), "waft": (-30, 0)}
    spent = {"move": (-4, 0, -7), "turn": (0, 7, 0), "swell": (-0.20,), "nod": (0, 12), "aim": (-20, -2), "bloom": (0.45,), "coal": (0.60,), "sway": (18, 0), "fan": (0.2,), "waft": (12, 0), "flap": (6, 0)}
    pant = {"move": (-2, 0, -4), "turn": (0, 4, 0), "swell": (0.16,), "nod": (0, 6), "aim": (-13, 0), "bloom": (0.2,), "coal": (0.75,), "sway": (-6, 4), "waft": (-6, 4)}
    attack = Clip(REST, n, [(0, kick), (act, hold, "out"), (round(0.26 * n), {**spent, "move": (-9, 0, -2), "turn": (0, -3, 0), "aim": (0, -5)}), (round(0.42 * n), spent), (round(0.64 * n), pant), (round(0.84 * n), {"move": (0, 0, 1), "aim": (-3, 0), "sway": (4, 0), "waft": (3, 0), "coal": (0.95,)}), (n, {})], impact=(t["impact"], act))
    n = t["stagger"]
    hit = {"move": (-9, 0, 2), "turn": (5, -17, 5), "swell": (-0.15,), "nod": (6, -14), "aim": (17, -4), "bloom": (0.35,), "sway": (-26, 8), "fan": (0.5,), "arms": (0.45,), "waft": (-22, 6), "flap": (-14, 0), "plume": (0.4,)}
    stagger = Clip(REST, n, [(0, {}), (3, hit, "out"), (n, {})])
    n = t["spawn"]
    wisp = {"grow": (0.20,), "move": (0, 0, 4), "turn": (0, 0, -120), "swell": (-0.3,), "aim": (-55, -10), "coal": (0.2,), "sway": (30, 0), "waft": (30, 20), "flap": (10, 10)}
    swirl = {"grow": (0.72,), "move": (0, 0, 6), "turn": (0, 6, -45), "swell": (-0.2,), "aim": (-40, -6), "nod": (0, 14), "coal": (0.5,), "sway": (24, 10), "waft": (20, 20), "flap": (10, 14)}
    puff = {"grow": (1.03,), "move": (0, 0, 5), "turn": (0, -6, 8), "swell": (0.45,), "arch": (0.25,), "nod": (0, -6), "aim": (6, 0), "bloom": (0.5,), "coal": (1.3,), "plume": (0.7,), "sway": (-10, -6), "fan": (0.6,), "arms": (0.35,), "waft": (-8, -10), "flap": (-4, -8)}
    spawn = Clip(REST, n, [(0, wisp), (round(0.35 * n), swirl, "out"), (round(0.68 * n), puff, "out"), (n, {})])
    return {"Idle": Clip(REST, 60, wave=idle), "Move": Clip(REST, 30, wave=move), "Windup": windup, "Attack": attack, "Stagger": stagger, "Spawn": spawn}
