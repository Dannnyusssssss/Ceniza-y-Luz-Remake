"""Brumilla (SK_Brumilla): bolita de bruma de unos 95 cm con faldón de volutas, ojos grandes de luz, dos colmillos, collar de lascas de
ceniza, bracitos de humo con tres dedos, cola en gancho y una llama de siete mechones que en reposo cae hacia atrás.

Comportamiento "charger": se acerca a saltitos; para avisar se aplasta como un cojín, alza los brazos, abre la boca y se le eriza la llama;
después salta con las garras por delante. Se construye con `beast_kit` y la monta `beast_rig`.
"""

import math
import sys

import numpy as np
from mathutils import Vector

import beast_kit as bk
from beast_kit import X, ball, chain, ease
from beast_rig import Clip, Pose, rig
from coloso_moves import deg

NAME, SIZE, HEIGHT, FLOOR, OUTLINE = "Brumilla", 1024, (85.0, 105.0), (-1.5, 1.5), 0.42
VIEW = ((0, 0, 47), 330)
REACH, OVER = 11.0, 2
DENSITY = {"eye": 1.7, "maw": 1.2, "ivory": 1.2, "dark": 1.0, "wisp": 0.95, "ash": 1.1}
LEGACY = {"root": None, "body": "root", "tuft": "body", "arm_l": "body", "arm_r": "body", "foot_l": "root", "foot_r": "root"}
SIDES = (("l", 1), ("r", -1))
# Llama: separación, alto y grueso de cada mechón, y cuántos huesos lleva.
FLAME = ((0.0, 0.40, 0.075, 3), (-0.10, 0.33, 0.062, 3), (0.105, 0.30, 0.062, 3), (-0.19, 0.22, 0.050, 2), (0.20, 0.21, 0.050, 2), (0.04, 0.26, 0.052, 2), (-0.05, 0.24, 0.050, 2))
JOINTS = {3: (0.0, 0.40, 0.70, 1.0), 2: (0.0, 0.52, 1.0)}
EYE, MOUTH = (0.112, -0.272, 0.395), (0.0, -0.292, 0.235)
MIST = ("#1c1434", "#44376c", "#7360a4", "#b4a0dc")
TIPS = ("#5b4790", "#9379c8", "#c3abea", "#f3e6ff")


def curl(k, w=0.0):
    """Los cuatro puntos del mechón `k` (m), caído (0) o erizado (1), con el cuerpo sin aplastar."""
    x, h, _r, _n = FLAME[k]
    yb = 0.02 + 0.055 * (k > 4)
    o = np.array([x * 0.75, yb, 0.55 - 0.9 * abs(x) ** 1.3])
    fall = o + np.array([(0, 0, 0), (x * 0.3, 0.01, h * 0.55), (x * 0.9, 0.09, h * 0.92), (x * 1.2, 0.20, h * 0.88), (x * 1.0, 0.27, h * 0.62)])
    e = np.array([x * 3.4, 0.06 + yb, 1.0])
    e /= np.linalg.norm(e)
    rise = o + np.array([e * h * q + (x * 0.15 * q, 0, 0) for q in (0, 0.37, 0.74, 1.11, 1.50)])
    return o, fall, rise


def knots(points, n):
    return bk.catmull(points, np.array(JOINTS[n]))


def modelled(k):
    """La llama se modela a medio erizar: así ni la caída ni el aviso le doblan mucho los huesos."""
    _o, fall, rise = curl(k)
    s = np.linspace(0, 1, 7)
    return bk.catmull(fall, s) * 0.45 + bk.catmull(rise, s) * 0.55


def names(k):
    return [f"flame_{k + 1}_{i + 1:02d}" for i in range(FLAME[k][3])]


ARM = {0: ((0.27, -0.03, 0.30), (0.400, -0.07, 0.235), (0.400, -0.185, 0.235)), 1: ((0.27, -0.03, 0.30), (0.44, -0.03, 0.26), (0.52, -0.10, 0.46))}
TAIL = ((0, 0.24, 0.16), (0, 0.36, 0.12), (0.05, 0.46, 0.20), (0.02, 0.47, 0.32))


def bones():
    out = [("root", (0, 0, 0), (0, -0.15, 0), None), ("body", (0, 0, 0.04), (0, 0, 0.55), "root"), ("tuft", (0, 0.02, 0.55), (0, 0.06, 0.70), "body")]
    for n, s in SIDES:
        a, b, c_ = (np.array(p) * (s, 1, 1) for p in ARM[0])
        out += [(f"arm_{n}", tuple(a), tuple(b), "body"), (f"foot_{n}", (0.15 * s, -0.05, 0.05), (0.15 * s, -0.20, 0.04), "root"), (f"hand_{n}", tuple(b), tuple(c_), f"arm_{n}")]
    # El vientre no tiene hijos: es el único que se aplasta, y lo demás se recoloca encima.
    out.append(("belly", (0, 0, 0), (0, 0, 0.30), "body"))
    for n, s in SIDES:
        out += [(f"eye_{n}", (EYE[0] * s, *EYE[1:]), (EYE[0] * s, EYE[1], EYE[2] + 0.08), "body"), (f"brow_{n}", (EYE[0] * s, EYE[1] - 0.02, EYE[2] + 0.09), (EYE[0] * s, EYE[1] - 0.02, EYE[2] + 0.15), f"eye_{n}")]
    out += [("mouth", MOUTH, (0, MOUTH[1], MOUTH[2] + 0.06), "body"), ("smile", (0, -0.292, 0.262), (0, -0.292, 0.32), "body"), ("fangs", (0, -0.30, 0.262), (0, -0.30, 0.22), "body")]
    out += [("tail_01", TAIL[0], TAIL[1], "body"), ("tail_02", TAIL[1], TAIL[3], "tail_01")]
    for k in range(len(FLAME)):
        p, up = knots(modelled(k), FLAME[k][3]), "tuft"
        for i, name in enumerate(names(k)):
            out.append((name, tuple(p[i]), tuple(p[i + 1]), up))
            up = name
    order = list(LEGACY)
    return sorted(out, key=lambda b: order.index(b[0]) if b[0] in order else len(order))


# ---------------------------------------------------------------------------
# Malla
# ---------------------------------------------------------------------------

def face_calm(q):
    """1 lejos de la cara, casi 0 en ella: la bruma no compite con los ojos ni con la boca."""
    near = np.exp(-((q[:, 0] / 0.20) ** 4 + ((q[:, 2] - 0.36) / 0.155) ** 4)) * ease(-0.05, -0.16, q[:, 1])
    return 1 - 0.88 * near


def build():
    b = bk.Beast()
    blobs = [ball((0, 0, z), (r, r * 0.94, r * 0.88)) for z, r in ((0.20, 0.235), (0.28, 0.300), (0.40, 0.275), (0.51, 0.200), (0.60, 0.115))]
    for k in range(9):                                         # faldón de volutas
        a = 2 * math.pi * k / 9 + 0.2
        blobs.append(ball((math.sin(a) * 0.235, -math.cos(a) * 0.225, 0.105 + 0.018 * (k % 2)), (0.092, 0.092, 0.080)))
    blobs += [ball((s * 0.165, -0.215, 0.300), (0.080, 0.055, 0.070)) for s in (1, -1)]
    out = lambda a: bk.towards((math.sin(a), -math.cos(a), 0.10))
    swirls = [(X((math.sin(a) * 0.235, -math.cos(a) * 0.225, 0.105 + 0.018 * (k % 2))), 8.8, out(a), 1 if k % 2 else -1) for k, a in enumerate(2 * math.pi * k / 9 + 0.2 for k in range(9))]
    skin = b.skin(blobs, 3600, "belly", voxel=0.8, smooth=6, ramp=MIST, depth=0.30, power=1.0, broad=11.0, swirls=swirls, patchy=0.75,
                  tone=lambda q, n: 0.40 + 0.20 * ease(0.34, 0.60, q[:, 2]) - 0.16 * ease(0.22, 0.05, q[:, 2]),
                  amp=face_calm,
                  tints=[(lambda q, n: ease(0.17, 0.05, q[:, 2]) * ease(-0.5, 0.5, n[:, 2] + 0.6), "#6a78c4", 0.45),
                         (lambda q, n: np.exp(-(((np.abs(q[:, 0]) - 0.185) / 0.050) ** 2 + ((q[:, 2] - 0.315) / 0.030) ** 2)) * ease(-0.1, -0.2, q[:, 1]), "#b0568f", 0.55)])
    b.parts[-1]["licks"] = bk.licks(skin, lambda q: 5.0 - 1.6 * ease(0.40, 0.62, q[:, 2]) - 1.4 * ease(0.16, 0.05, q[:, 2]),
                                    lambda q, n: np.stack([0.75 * np.sin(q[:, 2] * 16 + 2 * np.arctan2(q[:, 0], -q[:, 1])), 0.10 + 0 * q[:, 0], np.ones(len(q))], axis=1), long=3.5, seed=4, curl=0.45)
    for n, s in SIDES:
        p, nrm = skin.cast((s * EYE[0], -2, EYE[2]), (0, 1, 0), -0.012)
        b.lens(p, nrm, (0.080, 0.097, 0.026), f"eye_{n}", kind="dark", slot="Body", rings=7, segs=22)
        b.lens(p + nrm * 1.3, nrm, (0.066, 0.080, 0.026), f"eye_{n}", look=(-0.14 * s, -0.05), pupil=(0.36, 0.60), rings=9, segs=26)
        x = bk.unit(np.cross((0, 0, 1.0), nrm))
        y = np.cross(nrm, x)
        at = lambda u, v, d: (p + nrm * d + x * u * 6.6 + y * v * 8.0)
        pts = [at(-1.25 * s, 0.95, 2.6), at(-0.2 * s, 1.52, 2.4), at(1.30 * s, 1.62, 1.6)]
        b.lock([(q[1] / 100, -q[0] / 100, q[2] / 100) for q in pts], [(0, 0.012), (0.3, 0.026), (0.7, 0.020), (1, 0.004)], f"brow_{n}", out=(nrm[1], -nrm[0], nrm[2]), kind="dark", flat=0.6, rows=10, sides=8)
    line = [skin.cast((x, -2, z), (0, 1, 0), 0.001)[0] for x, z in ((-0.080, 0.292), (-0.040, 0.262), (0, 0.252), (0.040, 0.262), (0.080, 0.292))]
    b.lock([(q[1] / 100, -q[0] / 100, q[2] / 100) for q in line], [(0, 0.004), (0.2, 0.008), (0.8, 0.008), (1, 0.004)], "smile", kind="dark", flat=1.0, rows=14, sides=6, blunt=True, ramp=("#0d0714", "#150b1f", "#1f1230", "#2a1a3c"))
    p, nrm = skin.cast((0, -2, MOUTH[2]), (0, 1, 0), -0.002)
    b.lens(p, nrm, (0.100, 0.064, 0.022), "mouth", kind="maw", rings=7, segs=24, ghost=True)
    for s in (1, -1):
        p, nrm = skin.cast((s * 0.042, -2, 0.262), (0, 1, 0), 0.010)
        q = np.array([p[1], -p[0], p[2]]) / 100
        b.lock([q + (0, 0.004, 0.010), q + (0, -0.010, -0.022), q + (s * 0.004, -0.012, -0.050)], [(0, 0.0145), (0.35, 0.0135), (0.8, 0.005), (1, 0.001)], "fangs", kind="ivory", flat=0.9, rows=8, sides=8, seed=s)
    for k, (_x, _h, r, n) in enumerate(FLAME):
        own = names(k)
        lean = np.array([0.35 * _x, 1.0, 0.25])
        b.lock(modelled(k), r, chain(*zip(own, JOINTS[n])), out=lean, flat=0.62, base=MIST, tip=TIPS, cut=0.50, sides=10, rows=16 if n == 3 else 12, light=0.06, lines=5)
    for k in range(8):                                         # collar de lascas, sin ninguna ante la boca
        a = math.radians(-112 + 32 * k)
        p, nrm = skin.cast((math.sin(a) * 2, -math.cos(a) * 2, 0.150), (-math.sin(a), math.cos(a), 0), 0.006)
        face = np.array([nrm[1], -nrm[0], nrm[2] + 0.25])
        spin = math.radians(28 * (-1) ** k + 9 * k)
        along = np.array([-math.cos(a) * math.sin(spin), -math.sin(a) * math.sin(spin), math.cos(spin)])
        q = np.array([p[1], -p[0], p[2]]) / 100
        b.flake(q, (0.040 + 0.006 * (k % 2), 0.046 + 0.010 * (k % 3 == 0), 0.017), "belly", along, face, seed=11 + k, kind="ash" if k % 3 else "char", taper=0.15, tris=110)
    for n, s in SIDES:                                         # bracitos de humo con tres dedos
        flip = np.array([s, 1, 1])
        a, m, h = (np.array(p) * flip for p in ARM[0])
        b.lock([a - (0.03 * s, 0, 0), m, h], [(0, 0.062), (0.5, 0.050), (1, 0.038)], chain((f"arm_{n}", 0), (f"hand_{n}", 0.55)), kind="wisp", flat=0.95, base=MIST, tip=(MIST[1], MIST[2], MIST[2], MIST[3]), cut=0.45, sides=10, rows=12, blunt=True, carve=0.8)
        e = np.array([-0.25 * s, -0.75, 0.35]) / 0.864
        side = np.cross((0, 0, 1.0), e)
        side /= np.linalg.norm(side)
        for i in (-1, 0, 1):
            d = e + side * i * 0.75
            d /= np.linalg.norm(d)
            b.lock([h - e * 0.02, h + d * 0.055, h + d * 0.115 + e * 0.01], 0.031, f"hand_{n}", out=(0, 0, 1), flat=0.8, base=MIST, tip=TIPS, cut=0.38, sides=8, rows=9, lines=3)
        f = np.array([s * 0.150, -0.120, 0.045])
        b.lens(X(f), (1, 0, 0), (0.075, 0.050, 0.110), f"foot_{n}", kind="dark", slot="Body", rings=7, segs=14, ramp=("#140d28", "#2a2048", "#443668", "#6d5b98"))
        for i in (-1, 0, 1):
            q = f + (0.044 * i, -0.095, -0.006)
            b.lock([q + (0, 0.035, 0.004), q + (0, 0.0, 0.004), q + (0, -0.034, -0.012)], [(0, 0.017), (0.5, 0.021), (1, 0.008)], f"foot_{n}", kind="ivory", flat=1.0, sides=7, rows=5, ramp=("#3a2f3e", "#6e6070", "#a2939a", "#d6c8c4"), gloss=0.35)
    b.lock(TAIL, 0.070, chain(("tail_01", 0), ("tail_02", 0.45)), out=(1, 0, 0), flat=0.8, base=MIST, tip=TIPS, cut=0.50, sides=10, rows=14)
    return b


# ---------------------------------------------------------------------------
# Poses: cm (adelante, a su izquierda, arriba) y grados (alabeo, cabeceo, guiñada)
# ---------------------------------------------------------------------------

REST = {"move": (0, 0, 0), "turn": (0, 0, 0), "grow": (1.0,), "squash": (1.0, 1.0), "flare": (0.0,), "sweep": (0, 0), "raise": (0, 0), "hands": (0, 0, 0), "eyes": (1.0,), "frown": (0.0,), "mouth": (0.0,), "tail": (0, 0), "foot_l": (0, 0, 0), "foot_r": (0, 0, 0)}
_BONES = rig(sys.modules[__name__])


def solve(p):
    pose = Pose(_BONES)
    q, g, move = deg(*p["turn"]), float(p["grow"][0]), Vector(p["move"])
    wide, high = p["squash"]
    place = lambda d: move + q @ Vector(X(np.asarray(d, float)) * g)
    fit = lambda d: np.asarray(d, float) * (wide, wide, high)
    head = np.array(pose.rest["body"][0]) * g
    pose.put("body", q, at=move + q @ Vector(head), size=g)
    pose.put("belly", at=place((0, 0, 0)), squash=(wide, wide, high))
    pose.put("tuft", q, at=place(fit((0, 0.02, 0.55))))
    flare, (back, aside) = float(p["flare"][0]), p["sweep"]
    for k in range(len(FLAME)):
        o, fall, rise = curl(k)
        n = FLAME[k][3]
        line = knots(fall, n) * (1 - flare) + knots(rise, n) * flare - o
        s = np.array(JOINTS[n])
        turn = np.radians(np.outer(s**1.2, (back, aside)))     # el vaivén crece hacia la punta
        y, z = line[:, 1] * np.cos(turn[:, 0]) + line[:, 2] * np.sin(turn[:, 0]), line[:, 2] * np.cos(turn[:, 0]) - line[:, 1] * np.sin(turn[:, 0])
        line = np.stack([line[:, 0] * np.cos(turn[:, 1]) + z * np.sin(turn[:, 1]), y, z * np.cos(turn[:, 1]) - line[:, 0] * np.sin(turn[:, 1])], axis=1)
        pose.run(names(k), [place(fit(o) + d) for d in line])
    frown, opened, eyes = float(p["frown"][0]), float(p["mouth"][0]), float(p["eyes"][0])
    lean = deg(0, -14 * (1 - high) / 0.3, 0)                   # la piel aplastada mira más hacia arriba
    for i, (n, s) in enumerate(SIDES):
        pose.put(f"eye_{n}", q @ lean, at=place(fit((EYE[0] * s, *EYE[1:])) + np.array([0, -0.045, 0.045]) * (1 - high)), size=g * eyes)
        pose.put(f"brow_{n}", pose.turn[f"eye_{n}"] @ deg(20 * s * frown, 0, 0), move=(1.0 * frown, 0, -1.4 * frown))
        w = float(p["raise"][i])
        a, m, h = (np.array(u) * (1 - w) + np.array(v) * w for u, v in zip(ARM[0], ARM[1]))
        a, shift = fit(a), (fit(a) - a) * (1 - w)
        m, h = m + shift, h + shift
        fwd, out, up = p["hands"] / 100.0
        h = h + (out, -fwd, up)
        m = m + (out * 0.5, -fwd * 0.45, up * 0.4)
        flip = np.array([s, 1, 1])
        pose.run([f"arm_{n}", f"hand_{n}"], [place(v * flip) for v in (a, m, h)])
        dx, dz, tip = p[f"foot_{n}"]
        spread = 1 + 0.6 * (wide - 1)
        pose.put(f"foot_{n}", deg(0, tip, 0), at=Vector(np.array(pose.rest[f"foot_{n}"][0]) * g * (spread, spread, 1)) + Vector((dx, 0, dz)), size=g)
    pose.put("mouth", q @ lean, at=place(fit(MOUTH)), squash=[max(0.02, v) for v in (opened, 0.3 + 0.7 * opened, opened)])
    pose.put("smile", q @ lean, at=place(fit((0, -0.292, 0.262))), squash=(1, 1, 1) if opened < 0.15 else (0.02, 0.02, 0.02))
    pose.put("fangs", q @ lean, at=place(fit((0, -0.30, 0.262 + 0.020 * opened))), size=g * (1 + 0.10 * opened))
    wag, lift = p["tail"]
    turn = q @ deg(0, lift, wag)
    pose.put("tail_01", turn, at=place(fit(TAIL[0])))
    pose.put("tail_02", turn @ deg(0, lift * 0.8, wag * 0.9))
    return pose


def strike(pose):
    """Avance de las garras (cm)."""
    return sum((pose.at[f"hand_{n}"] + pose.turn[f"hand_{n}"] @ (pose.rest[f"hand_{n}"][1] - pose.rest[f"hand_{n}"][0])).x for n, _s in SIDES) / 2


WARN = {"squash": (1.24, 0.70), "flare": (1.0,), "raise": (1, 1), "eyes": (1.08,), "frown": (1.0,), "mouth": (1.0,), "tail": (0, -18)}


def clips(t, row):
    s, c = math.sin, math.cos

    def idle(a):                                               # respira y la llama ondea
        b = 0.5 - 0.5 * c(a)
        return {"squash": (1 + 0.03 * b, 1 - 0.045 * b), "sweep": (7 * s(a - 0.5), 5 * s(a + 0.8)), "raise": (0.07 * s(a + 0.6), 0.07 * s(a + 0.2)), "hands": (0, 0, 1.2 * s(a)), "tail": (12 * s(a + 0.4), 4 * s(a))}

    def move(a):                                               # saltitos: se encoge al caer y se estira al subir
        u = a / (2 * math.pi)
        air = max(0.0, s(math.pi * min(1.0, max(0.0, (u - 0.14) / 0.72))))
        v = c(2 * math.pi * (u - 0.10))
        land = max(0.0, c(2 * math.pi * u)) ** 3
        return {"move": (0, 0, 15 * air), "turn": (0, 4 + 5 * v * air, 0), "squash": (1.0 + 0.11 * land - 0.05 * air, 1.0 - 0.15 * land + 0.07 * air), "sweep": (16 * v, 0), "raise": (0.10 + 0.22 * air, 0.10 + 0.22 * air), "hands": (3 * v, 0, 3 * air - 2 * land),
                "tail": (0, 14 * v), "foot_l": (2 * v, 12.5 * air, 18 * v * air), "foot_r": (2 * v, 12.5 * air, 18 * v * air)}

    n = t["windup"]
    leap = {"move": (13, 0, 12), "turn": (0, 24, 0), "squash": (0.90, 1.12), "flare": (0.25,), "sweep": (34, 0), "raise": (0.30, 0.30), "hands": (19, -9, 9), "eyes": (1.06,), "frown": (1.0,), "mouth": (1.0,), "tail": (0, 26), "foot_l": (4, 9, 34), "foot_r": (4, 9, 34)}
    dip = {"squash": (1.10, 0.88), "sweep": (-10, 0), "raise": (0.25, 0.25), "frown": (0.6,), "mouth": (0.0,)}

    def shiver(f, out):                                        # tiembla mientras aguanta
        k = min(1.0, max(0.0, (f - 8) / 2)) * min(1.0, max(0.0, (n - 1 - f) / 2))
        out["turn"] = out["turn"] + k * np.array([1.6 * s(f * 2.2), 0, 0])
        out["sweep"] = out["sweep"] + k * np.array([3 * s(f * 1.9), 4 * s(f * 2.5)])

    windup = Clip(REST, n, [(0, {}), (3, dip, "out"), (8, WARN, "back"), (n - 2, {**WARN, "squash": (1.27, 0.67)}), (n, {**WARN, "squash": (1.12, 0.86), "turn": (0, 6, 0), "sweep": (8, 0)}, "in")], tremble=shiver)

    n, act = t["attack"], t["active"]
    peak = {**leap, "move": (19, 0, 21), "turn": (0, 30, 0), "hands": (22, -8, 5), "sweep": (42, 0), "foot_l": (8, 17, 42), "foot_r": (8, 17, 42)}
    land = {"move": (14, 0, 0), "turn": (0, 9, 0), "squash": (1.20, 0.76), "sweep": (-16, 0), "raise": (0.1, 0.1), "hands": (10, 3, -3), "frown": (0.8,), "mouth": (0.6,), "tail": (0, -10), "foot_l": (9, 0, 0), "foot_r": (9, 0, 0)}
    dizzy = lambda k, roll: {"move": (9 * k, 0, 0), "turn": (roll, 0, 0), "squash": (1 - 0.03 * k, 1 + 0.04 * k), "sweep": (0, roll), "raise": (0.12, 0.12), "tail": (roll, 0), "foot_l": (6 * k, 0, 0), "foot_r": (6 * k, 0, 0)}
    attack = Clip(REST, n, [(0, leap), (min(4, act - 2), peak, "out"), (act, land, "in"), (round(0.44 * n), dizzy(1.0, 10)), (round(0.64 * n), dizzy(0.6, -8)), (round(0.82 * n), dizzy(0.2, 4)), (n, {})], impact=(t["impact"], act))
    n = t["stagger"]
    hit = {"move": (-6, 0, 5), "turn": (4, -20, 0), "squash": (1.12, 0.86), "flare": (0.35,), "sweep": (-34, 8), "raise": (0.55, 0.45), "hands": (-4, 4, 0), "eyes": (0.92,), "mouth": (0.7,), "tail": (10, 20), "foot_l": (2, 3, -16), "foot_r": (0, 5, -20)}
    stagger = Clip(REST, n, [(0, {}), (3, hit, "out"), (n, {})])
    n = t["spawn"]
    puddle = {"grow": (0.35,), "squash": (1.75, 0.10), "raise": (0, 0), "sweep": (30, 0), "eyes": (0.05,), "foot_l": (0, -2, 0), "foot_r": (0, -2, 0)}
    spring = {"move": (0, 0, 5), "squash": (0.86, 1.16), "flare": (0.7,), "sweep": (-8, 0), "raise": (0.8, 0.8), "mouth": (0.8,), "foot_l": (0, 4, 12), "foot_r": (0, 4, 12)}
    spawn = Clip(REST, n, [(0, puddle), (round(0.25 * n), {**puddle, "grow": (0.75,), "squash": (1.45, 0.24), "eyes": (0.5,)}), (round(0.5 * n), spring, "out"), (round(0.72 * n), {"squash": (1.12, 0.87), "sweep": (12, 0)}), (n, {})])
    return {"Idle": Clip(REST, 60, wave=idle), "Move": Clip(REST, 18, wave=move), "Windup": windup, "Attack": attack, "Stagger": stagger, "Spawn": spawn}
