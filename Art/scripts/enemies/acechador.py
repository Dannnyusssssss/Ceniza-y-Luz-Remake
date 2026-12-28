"""Acechador (SK_Acechador): cazador de bruma a cuatro patas, largo y bajo, de pecho hondo y pelaje peinado hacia atrás, con crin de
mechones de punta helada, lascas de ceniza en el lomo, ojos rasgados y una cola de látigo que acaba en horquilla con una brasa.

Comportamiento "circler": rodea al jugador a la carrera; para avisar clava el pecho en el suelo con la grupa en alto, abre la crin en
abanico alrededor de la cabeza y arquea la cola por encima del lomo; después embiste con las zarpas por delante.
"""

import math
import sys

import numpy as np
from mathutils import Vector

import beast_kit as bk
from beast_kit import X, ball, chain, ease, limb
from beast_rig import Clip, Pose, rig
from coloso_moves import _limb, _turned, deg
from guardian_kit import catmull, unit

NAME, SIZE, HEIGHT, FLOOR, OUTLINE = "Acechador", 1024, (125.0, 145.0), (-1.5, 1.5), 0.45
VIEW = ((-8, 0, 58), 560)
REACH, OVER = 13.0, 2
DENSITY = {"eye": 2.6, "ivory": 1.2, "dark": 1.4, "wisp": 0.85, "ash": 1.1, "char": 1.1, "ember": 1.0}
SIDES = (("l", 1), ("r", -1))
LEGACY = {"root": None, "hips": "root", "spine": "hips", "neck": "spine", "head": "neck", "tail_01": "hips", "tail_02": "tail_01", "tail_03": "tail_02",
          **{f"{q}_upper_{n}": p for n, _s in SIDES for q, p in (("front", "spine"), ("back", "hips"))}, **{f"{q}_lower_{n}": f"{q}_upper_{n}" for n, _s in SIDES for q in ("front", "back")}}
FUR = ("#120c22", "#2c2346", "#4a3d6e", "#8d80b8")
BLUE = ("#26305a", "#42588c", "#6d8dbd", "#a9cbe6")
ICE = ("#3f6d99", "#66b3d4", "#a2eefa", "#effeff")

# Articulaciones en reposo y en el aviso (m): cadera, mitad del lomo, base del cuello, nuca y hocico.
LINE = {0: np.array([(0, 0.36, 0.56), (0, 0.08, 0.595), (0, -0.28, 0.65), (0, -0.55, 0.80), (0, -0.835, 0.752)]), 1: np.array([(0, 0.37, 0.665), (0, 0.06, 0.50), (0, -0.33, 0.345), (0, -0.62, 0.300), (0, -0.905, 0.245)])}
FRONT = {"top": (0.125, -0.21, 0.58), "joint": (0.150, -0.10, 0.36), "end": (0.140, -0.205, 0.075), "toe": (0.140, -0.33, 0.030)}
BACK = {"top": (0.105, 0.36, 0.52), "joint": (0.135, 0.27, 0.36), "hock": (0.130, 0.47, 0.25), "end": (0.130, 0.43, 0.045)}
PAW = {0: {"front": np.array(FRONT["end"]), "back": np.array(BACK["end"])}, 1: {"front": np.array((0.235, -0.52, 0.075)), "back": np.array((0.150, 0.44, 0.045))}}
A = np.array([0, 0.48, 0.58])
TAIL = {0: np.array([(0, 0, 0), (0, 0.20, 0.02), (0, 0.42, 0.10), (0, 0.60, 0.28), (0, 0.66, 0.46)]), 1: np.array([(0, 0, 0), (0, 0.22, 0.16), (0, 0.26, 0.46), (0, 0.06, 0.72), (0, -0.24, 0.78)])}
TAIL_BONES = [f"tail_{i:02d}" for i in range(1, 5)]
FAN = [math.radians(-104 + 208 * k / 12) for k in range(13)]
NECK = np.array([0, -0.40, 0.735])                             # centro del anillo de la crin en reposo


def tail_model():
    return TAIL[0] * 0.6 + TAIL[1] * 0.4 + A


def mane(a, inner=0.0):
    """Mechón de la crin en el ángulo `a` (0 arriba): base, rumbo y curva en reposo, y rumbo y curva en el aviso (ejes de diseño)."""
    s, c = math.sin(a), math.cos(a)
    along = unit(LINE[0][3] - LINE[0][2])                      # el cuello en reposo
    up = np.cross(np.array([1.0, 0, 0]), along)
    up = up if up[2] > 0 else -up
    ring = np.array([s, 0, 0]) * 0.062 + up * c * 0.070
    base = NECK + ring - along * (0.02 - inner)
    lie = unit(np.array([s * (0.55 + 0.35 * abs(s)), 1.0 - 0.35 * abs(s), 0.30 * c + 0.05]))
    rise = unit(np.array([s, 0.34 + inner, c * 0.95]))
    out = np.array([s, 0.0, c])
    tip = lambda d, v: unit(v - d * (v @ d))
    return base, lie, tip(lie, out), rise, tip(rise, np.array([0, -1.0, 0]))


def bones():
    L = LINE[0]
    out = [("root", (0, 0, 0), (0, -0.15, 0), None)] + [(n, tuple(L[i]), tuple(L[i + 1]), p) for i, (n, p) in enumerate((("hips", "root"), ("spine", "hips"), ("neck", "spine"), ("head", "neck")))]
    T = tail_model()
    out += [(TAIL_BONES[i], tuple(T[i]), tuple(T[i + 1]), "hips" if i == 0 else TAIL_BONES[i - 1]) for i in range(4)]
    for n, s in SIDES:
        f = lambda leg, k: tuple(np.array(leg[k]) * (s, 1, 1))
        out += [(f"front_upper_{n}", f(FRONT, "top"), f(FRONT, "joint"), "spine"), (f"front_lower_{n}", f(FRONT, "joint"), f(FRONT, "end"), f"front_upper_{n}"),
                (f"back_upper_{n}", f(BACK, "top"), f(BACK, "joint"), "hips"), (f"back_lower_{n}", f(BACK, "joint"), f(BACK, "hock"), f"back_upper_{n}"),
                (f"front_paw_{n}", f(FRONT, "end"), f(FRONT, "toe"), f"front_lower_{n}"), (f"back_paw_{n}", f(BACK, "hock"), f(BACK, "end"), f"back_lower_{n}"),
                (f"ear_{n}", (0.055 * s, -0.545, 0.855), (0.19 * s, -0.47, 1.05), "head")]
    end = T[4]
    out.append(("lantern", tuple(end), tuple(end + (0, 0, 0.06)), "tail_04"))
    for k, a in enumerate(FAN):
        base, lie, _c, _r, _q = mane(a)
        out.append((f"mane_{k + 1:02d}", tuple(base), tuple(base + lie * 0.30), "neck"))
    order = list(LEGACY)
    return sorted(out, key=lambda b: order.index(b[0]) if b[0] in order else len(order))


# ---------------------------------------------------------------------------
# Malla
# ---------------------------------------------------------------------------

def build():
    b = bk.Beast()
    hip, chest, neck, head = (np.array(q) for q in ((0, 0.36, 0.56), (0, -0.20, 0.60), (0, -0.42, 0.74), (0, -0.60, 0.80)))
    mid = (hip + chest) / 2 + (0, 0, 0.015)
    blobs = limb([hip, mid, chest], (0.125, 0.098, 0.165), 27) + [ball(chest + (0, -0.02, -0.035), (0.150, 0.185, 0.165)), ball(hip + (0, 0.03, 0.01), (0.128, 0.140, 0.120))]
    blobs += limb([chest + (0, -0.08, 0.05), neck, head + (0, 0.05, 0)], (0.120, 0.092, 0.080), 27) + [ball(head + (0, 0.02, 0.015), (0.092, 0.110, 0.080))]
    blobs += limb([head + (0, -0.04, -0.012), head + (0, -0.15, -0.032), head + (0, -0.235, -0.048)], (0.062, 0.046, 0.027), 24)
    blobs += limb([hip + (0, 0.07, 0.02), hip + (0, 0.13, 0.020), hip + (0, 0.19, 0.022)], (0.104, 0.080, 0.058), 9)  # arranque de la cola
    for s in (1, -1):
        blobs += [ball(chest + (s * 0.105, 0.03, 0.075), (0.070, 0.105, 0.110)), ball(hip + (s * 0.085, 0.01, -0.03), (0.075, 0.125, 0.120))]
        blobs += [ball(head + (s * 0.052, -0.045, 0.040), (0.030, 0.050, 0.022))]                                                  # arco de la ceja
        flip = np.array([s, 1, 1])
        blobs += limb([np.array(FRONT["top"]) * flip, np.array(FRONT["joint"]) * flip, np.array((0.140, -0.200, 0.18)) * flip, np.array((0.140, -0.215, 0.045)) * flip], (0.080, 0.055, 0.036, 0.037), 39)
        blobs += limb([np.array(BACK[k]) * flip for k in ("top", "joint", "hock", "end")], (0.098, 0.066, 0.036, 0.035), 39)
        for q, k in ((np.array((s * 0.140, -0.215, 0.045)), 1.0), (np.array(BACK["end"]) * flip, 0.92)):
            blobs.append(ball(q + (0, -0.02, -0.005), (0.052 * k, 0.068 * k, 0.036)))
            blobs += [ball(q + (0.036 * i, -0.078 + 0.012 * abs(i), -0.018), (0.020, 0.036, 0.022)) for i in (-1, 0, 1)]

    leg = lambda q: ease(0.46, 0.34, q[:, 2]) * (np.abs(q[:, 0]) > 0.05)
    face = lambda q: ease(-0.60, -0.68, q[:, 1]) * ease(0.6, 0.66, q[:, 2])
    lips = lambda q, n: np.exp(-((q[:, 2] - (0.738 - 0.10 * (q[:, 1] + 0.70))) / 0.0045) ** 2) * ease(-0.66, -0.69, q[:, 1]) * ease(0.012, 0.02, np.abs(q[:, 0]))
    bridge = lambda q, n: ease(0.028, 0.010, np.abs(q[:, 0])) * ease(0.3, 0.8, n[:, 2]) * ease(-0.55, -0.63, q[:, 1])
    socks = lambda q, n: ease(0.24, 0.10, q[:, 2])
    skeleton = [(n, h, t) for n, h, t, _p in rig(sys.modules[__name__]) if n.split("_")[0] in ("hips", "spine", "neck", "head", "front", "back")]
    skin = b.skin(blobs, 9000, skeleton, voxel=0.8, smooth=5, ramp=FUR, depth=0.34, power=1.0, broad=12.0, sheen=0.10,
                  tone=lambda q, n: 0.40 + 0.16 * ease(0.15, 0.85, n[:, 2]) - 0.14 * ease(-0.10, -0.75, n[:, 2]) - 0.10 * ease(0.25, 0.05, q[:, 2]),
                  amp=lambda q: 1 - 0.55 * face(q) - 0.45 * leg(q) - 0.35 * ease(0.09, 0.04, q[:, 2]),
                  tints=[(lambda q, n: ease(0.35, 0.95, n[:, 2]) * ease(0.50, 0.62, q[:, 2]), "#4d6396", 0.42), (socks, "#17112b", 0.55), (bridge, "#6c83b4", 0.45), (lips, "#090512", 0.85)])
    b.parts[-1]["licks"] = bk.licks(skin, lambda q: 2.7 - 1.1 * leg(q) - 1.5 * face(q) - 0.5 * ease(0.14, 0.06, q[:, 2]),
                                    lambda q, n: np.stack([0.15 * np.sin(q[:, 1] * 21), 1.0 - 0.70 * leg(q), -0.22 - 1.1 * leg(q) + 0.25 * ease(0.62, 0.72, q[:, 2])], axis=1), long=3.1, seed=9, curl=0.30, tries=16000)
    D = lambda p: np.array([p[1], -p[0], p[2]]) / 100.0

    # Cabeza
    for n, s in SIDES:
        p, nrm = skin.cast(head + (s * 0.5, -0.52, 0.16), (-s * 0.455, 0.455, -0.150), -0.006)
        x = unit(np.cross((0, 0, 1.0), nrm))
        y = np.cross(nrm, x)
        b.lens(p, nrm, (0.053, 0.033, 0.015), "head", kind="dark", slot="Body", rings=7, segs=20)
        b.lens(p + nrm * 0.75, nrm, (0.043, 0.0245, 0.015), "head", pupil=(0.15, 0.80), look=(-0.10 * s, 0.0), glint=(-0.34, 0.34, 0.17), rings=8, segs=24)
        pts = [p + nrm * d + x * u * 4.1 + y * v * 2.4 for u, v, d in ((-1.75 * s, -0.35, 1.2), (-0.5 * s, 1.15, 1.7), (1.55 * s, 2.0, 0.8))]
        b.lock([D(q) for q in pts], [(0, 0.004), (0.3, 0.012), (0.7, 0.010), (1, 0.002)], "head", out=D(nrm * 100), kind="dark", flat=0.7, rows=9, sides=7)
        o = head + (s * 0.055, 0.055, 0.055)
        e = unit(np.array([s * 0.62, 0.25, 0.85]))
        b.lock([o, o + e * 0.12, o + e * 0.215 + (0, 0.05, 0), o + e * 0.30 + (0, 0.10, -0.01)], 0.058, f"ear_{n}", out=(0, -1, 0.2), flat=0.36, base=FUR, tip=ICE, cut=0.60, sides=10, rows=12, lines=4)
        for a, ln in ((18, 0.15), (-18, 0.17), (-52, 0.13)):
            a = math.radians(a)
            d = unit(np.array([math.cos(a) * s, 0.45, math.sin(a)]))
            o = head + (s * 0.050, 0.05, -0.01)
            b.lock([o, o + d * ln * 0.5, o + d * ln + (0, 0.05, 0.015)], 0.038, "head", out=(0, -1, 0), flat=0.5, base=FUR, tip=BLUE, cut=0.45, sides=8, rows=8, lines=3)
        for back, size in ((0.0, 1.0), (0.055, 0.65)):
            o = head + (s * (0.020 + 0.20 * back), -0.212 + back, -0.066 + 0.12 * back)
            b.lock([o + (0, 0, 0.014), o + (s * 0.004, -0.004, -0.018 * size), o + (s * 0.002, 0.004, -0.046 * size)], [(0, 0.0095 * size), (0.4, 0.0085 * size), (1, 0.001)], "head", kind="ivory", flat=0.9, rows=6, sides=7)
    b.lens(X(head + (0, -0.262, -0.036)), (1, 0, 0.35), (0.021, 0.015, 0.014), "head", kind="dark", slot="Body", rings=6, segs=12, gloss=0.7)

    # Garras
    for n, s in SIDES:
        for q, bone, k in ((np.array((s * 0.140, -0.215, 0.045)), f"front_paw_{n}", 1.0), (np.array(BACK["end"]) * (s, 1, 1), f"back_paw_{n}", 0.92)):
            for i in (-1, 0, 1):
                o = q + (0.036 * i, -0.104 + 0.012 * abs(i), -0.014)
                b.lock([o, o + (0, -0.030, 0.005), o + (0, -0.060, -0.018)], [(0, 0.012 * k), (0.5, 0.010 * k), (1, 0.001)], bone, kind="ivory", flat=0.9, rows=6, sides=7, ramp=("#2a2536", "#5b5568", "#9a94a6", "#e2dde4"))

    # Crin: trece mechones con hueso propio, doce cortos detrás y los que siguen por el lomo.
    for k, a in enumerate(FAN):
        base, e, cv, _r, _q = mane(a)
        ln = 0.40 * (1 - 0.22 * abs(math.sin(a)) ** 3)
        b.lock([base - e * 0.03, base + e * ln * 0.45, base + e * ln * 0.8 + cv * 0.018, base + e * ln + cv * 0.055], 0.058, f"mane_{k + 1:02d}", out=cv, flat=0.42, base=FUR, tip=ICE, cut=0.56 + 0.06 * (k % 2), sides=8, rows=11, sheen=0.30, light=0.04)
    for k in range(12):
        a = (FAN[k] + FAN[k + 1]) / 2
        base, e, cv, _r, _q = mane(a, 0.10)
        ln = 0.29 * (1 - 0.22 * abs(math.sin(a)) ** 3)
        b.lock([base - e * 0.03, base + e * ln * 0.45, base + e * ln * 0.8 + cv * 0.015, base + e * ln + cv * 0.045], 0.050, f"mane_{k + 1 + (k < 6):02d}", out=cv, flat=0.45, base=FUR, tip=ICE if k % 2 else BLUE, cut=0.60, sides=8, rows=9, sheen=0.25)
    way = catmull([chest + (0, 0.02, 0.13), mid + (0, 0, 0.08), mid + (0, 0.10, 0.075)], np.linspace(0, 1, 7))
    for k, o in enumerate(way):
        s, ln = (1, -1)[k % 2], 0.20 - 0.012 * k
        p, nrm = skin.cast(o + (s * 0.055, 0, 0.5), (0, 0, -1), -0.012)
        o, up = D(p), D(nrm * 100)
        b.lock([o, o + (s * 0.012, ln * 0.35, 0.035), o + (s * 0.020, ln * 0.75, 0.030), o + (s * 0.018, ln, 0.004)], 0.044 - 0.002 * k, chain(("spine" if k < 3 else "hips", 0)), out=up, flat=0.45, base=FUR, tip=BLUE if k % 3 else ICE, cut=0.50, sides=7, rows=8, lines=4)

    # Lascas del lomo, encendidas por dentro en el aviso.
    way = catmull([chest + (0, 0.02, 0), mid, hip, hip + (0, 0.10, -0.01)], np.linspace(0, 1, 8))
    for k, q in enumerate(way):
        p, nrm = skin.cast(q + (0, 0, 0.6), (0, 0, -1), 0.012)
        h = 0.088 - 0.007 * k
        e = unit(D(nrm * 100) + (0, 0.55, 0))
        st = b.flake(D(p) + e * h * 0.35, (0.042, h * 0.92, 0.019), "spine" if k < 3 else "hips", e, (1, 0, 0), seed=30 + k, kind="ash" if k % 2 else "char", taper=0.35, tris=110, chips=6)
        for look in (1, -1):
            st.fissure(bk.towards((look, 0.1 * (k % 3 - 1), -0.5)), bk.towards(e), h * 95, width=0.30, step=1.4, rest=0.12, warn=1.0, seed=k * 2 + look)

    # Cola con horquilla y brasa
    T = tail_model()
    ln = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(T, axis=0), axis=1))])
    joints = [(TAIL_BONES[i], (ln[i] + 0.09 * (i > 0)) / (ln[-1] + 0.09)) for i in range(4)]
    b.lock([T[0] - (0, 0.09, 0.0), *T], [(0, 0.052), (0.14, 0.064), (0.5, 0.040), (0.85, 0.024), (1, 0.024)], chain(*joints, soft=0.13), out=(1, 0, 0), flat=0.9, base=FUR, tip=BLUE, cut=0.55, sides=12, rows=24, blunt=True, lines=6, carve=0.8, ghost=True)
    q, d = T[4], unit(T[4] - T[3])
    for x, l2, r in ((0, 0.20, 0.040), (1, 0.17, 0.034), (-1, 0.17, 0.034)):
        e = unit(d + np.array([x * 0.75, 0, 0]))
        b.lock([q - d * 0.02, q + e * l2 * 0.5, q + e * l2 * 0.9 + d * 0.02, q + unit(e * 0.8 + d * 0.5) * l2 * 1.25], r, "tail_04", out=np.cross(d, (1.0, 0, 0)), flat=0.6, base=BLUE, tip=ICE, cut=0.35, sides=8, rows=10, sheen=0.30)
    b.coal(q + d * 0.03, 0.040, "lantern", seed=5, rest=0.8, tris=160, aim=(1.0, 0.0, 0.3))
    return b


# ---------------------------------------------------------------------------
# Poses: cm (adelante, a su izquierda, arriba) y grados
# ---------------------------------------------------------------------------

REST = {"crouch": (0.0,), "grow": (1.0,), "hip": (0, 0, 0), "chest": (0, 0, 0), "head": (0, 0, 0), "look": (0, 0), "flare": (0.0,), "ruffle": (0, 0), "ears": (0.0,), "tail": (0, 0), "arch": (0.0,), "lamp": (1.0,),
        "front_l": (0, 0, 0, 0), "front_r": (0, 0, 0, 0), "back_l": (0, 0, 0, 0), "back_r": (0, 0, 0, 0)}
_BONES = rig(sys.modules[__name__])
_NECK_REST = Vector(bk.towards(LINE[0][3] - LINE[0][2]))
_NECK_WARN = _NECK_REST.rotation_difference(Vector(bk.towards(LINE[1][3] - LINE[1][2])))


def solve(p):
    pose = Pose(_BONES)
    w, g = float(p["crouch"][0]), float(p["grow"][0])
    at = lambda d: Vector(X(d)) * g
    line = [Vector(q) for q in X(LINE[0] * (1 - w) + LINE[1] * w)]
    hip, chest, head = (Vector(p[k]) for k in ("hip", "chest", "head"))
    for i, off in enumerate((hip, (hip + chest) / 2, chest, chest + head, chest + head)):
        line[i] += off
    yaw, pitch = p["look"]
    line[4] = line[3] + deg(0, pitch, yaw) @ (line[4] - line[3])
    pose.run(["hips", "spine", "neck", "head"], [q * g for q in line], size=g)
    # Cola: de una curva a la otra, con vaivén que crece hacia la punta
    k = float(p["arch"][0])
    shape = TAIL[0] * (1 - k) + TAIL[1] * k
    lift, wag = p["tail"]
    pts, here = [pose.at["hips"] + pose.turn["hips"] @ (at(A) - at(LINE[0][0]))], None
    for i in range(4):
        q = deg(0, 0, wag * (0.5 + 0.35 * i)) @ deg(0, lift * (0.6 + 0.25 * i), 0)
        pts.append(pts[-1] + q @ at(shape[i + 1] - shape[i]))
    pose.run(TAIL_BONES, pts)
    pose.put("lantern", size=g * float(p["lamp"][0]))
    for n, s in SIDES:
        for leg, spec, pole in (("front", FRONT, Vector((-1.0, 0.0 + 1.1 * s * w, 0.10 + 0.5 * w))), ("back", BACK, Vector((1.0, 0.22 * s, 0.0)))):
            fwd, out, up, tip = p[f"{leg}_{n}"]
            goal = at((PAW[0][leg] * (1 - w) + PAW[1][leg] * w) * (s, 1, 1)) + Vector((fwd, out * s, up)) * g
            upper, lower, paw = (f"{leg}_{q}_{n}" for q in ("upper", "lower", "paw"))
            foot = deg(0, tip, 0)
            r0, r1, r2 = (pose.rest[q][0] for q in (upper, lower, paw))
            if leg == "back":                                  # el corvejón va rígido con la zarpa
                goal = goal - foot @ (pose.rest[paw][1] - r2) * g
            top = pose.at[pose.rest[upper][2]] + pose.turn[pose.rest[upper][2]] @ (r0 - pose.rest[pose.rest[upper][2]][0]) * g
            a, b = (r1 - r0).length * g, (r2 - r1).length * g
            joint, end = _limb(top, goal, pole, a, b)
            straight = (r2 - r0).normalized()
            bend = (r1 - r0) - straight * (r1 - r0).dot(straight)
            pose.put(upper, _turned(r1 - r0, bend, joint - top, pole), at=top)
            pose.put(lower, _turned(r2 - r1, bend, end - joint, pole), at=joint)
            pose.put(paw, foot, at=end)
        k = float(p["ears"][0])
        e0, e1 = Vector(bk.towards(unit(np.array([s * 0.62, 0.45, 0.85])))), Vector(bk.towards(unit(np.array([s * 0.62, 1.0, 0.18]))))
        pose.put(f"ear_{n}", pose.turned(f"ear_{n}", e0.rotation_difference(e0 * (1 - k) + e1 * k)))
    # Crin: tumbada hacia atrás o abierta en abanico (rumbos medidos desde el cuello)
    f, (lift, sway) = float(p["flare"][0]), p["ruffle"]
    for k, a in enumerate(FAN):
        _b, lie, c0, rise, c1 = (Vector(bk.towards(v)) for v in mane(a))
        inv = _NECK_WARN.inverted()
        mix = lambda u, v: (u * (1 - f) + (inv @ v) * f).normalized()
        d, c = mix(lie, rise), mix(c0, c1)
        turn = deg(0, lift * math.cos(a), sway) @ _turned(lie, c0, d, c)
        pose.put(f"mane_{k + 1:02d}", pose.turned(f"mane_{k + 1:02d}", turn), size=g * (0.76 + 0.30 * f))
    return pose


def strike(pose):
    """Avance de las zarpas delanteras (cm)."""
    return sum((pose.at[f"front_paw_{n}"] + pose.turn[f"front_paw_{n}"] @ (pose.rest[f"front_paw_{n}"][1] - pose.rest[f"front_paw_{n}"][0])).x for n, _s in SIDES) / 2


def slip(path, speed):
    """Lo que se separa una zarpa apoyada del suelo que corre a la velocidad del juego (cm por fotograma, la peor)."""
    worst = 0.0
    for name, low in (("front_paw", 8.3), ("back_paw", 25.8)):
        for n, _s in SIDES:
            for a, b in zip(path, path[1:]):
                a, b = a.at[f"{name}_{n}"], b.at[f"{name}_{n}"]
                if a.z < low and b.z < low:
                    worst = max(worst, abs(b.x - a.x + speed / 30.0))
    return worst


def both(front=None, back=None):
    return {**({f"front_{n}": front for n, _s in SIDES} if front else {}), **({f"back_{n}": back for n, _s in SIDES} if back else {})}


WARN = {"crouch": (1.0,), "flare": (1.0,), "ears": (1.0,), "arch": (1.0,), "lamp": (1.6,)}


def clips(t, row):
    s, c = math.sin, math.cos

    def idle(a):
        return {"hip": (0, 1.2 * s(a), 0.5 * s(2 * a)), "chest": (0, 0.8 * s(a - 0.4), 1.0 * s(a)), "head": (0.6 * s(a), 2.0 * s(a - 0.6), 1.2 * s(a - 0.5)), "look": (13 * s(a - 0.7), 2.5 * s(2 * a)), "ruffle": (4 * s(a - 0.6), 0), "ears": (0.12 + 0.12 * s(2 * a + 1),),
                "tail": (6 * s(a - 0.5), 13 * s(a + 0.8)), "lamp": (1 + 0.05 * s(a),)}

    speed, frames = float(row["Speed"]), 16

    def move(a):                                               # galope: empujan las de atrás, cazan suelo las de delante
        u = a / (2 * math.pi)
        out = {"hip": (0, 0, -7 + 4.5 * s(a + 0.6)), "chest": (4, 0, -9 + 5.0 * s(a + 3.4)), "head": (5, 0, -4 + 3.0 * s(a + 0.6)), "look": (0, 5 * s(a + 0.3)), "ears": (0.75,), "ruffle": (-7 + 7 * s(a + 2.4), 0), "tail": (-22 + 12 * s(a - 0.6), 5 * s(a))}
        half = 0.20                                            # parte del ciclo con cada zarpa en el suelo
        long = speed * frames / 30.0 * half
        for name, start, fore in (("front_l", 0.00, 8.0), ("front_r", 0.12, 8.0), ("back_l", 0.50, 2.0), ("back_r", 0.60, 2.0)):
            v = (u - start) % 1.0
            if v < half:
                out[name] = (fore + long / 2 - long * v / half, 0, 0, 0)
                continue
            v = (v - half) / (1 - half)
            e = v * v * (3 - 2 * v)
            x = fore - long / 2 - 9 * s(math.pi * min(1, v * 1.8)) * (v < 0.55) + long * e
            fold = 60 if name.startswith("front") else 34
            out[name] = (x, 0, (19 if name.startswith("front") else 16) * s(math.pi * v) ** 0.8, fold * s(math.pi * min(1.0, v * 1.15)) * (1 - 0.4 * v))
        return out

    n = t["windup"]
    step = {**both(front=(0, 2, 7, 20)), "crouch": (0.45,), "flare": (0.35,), "ears": (0.8,), "arch": (0.5,), "lamp": (1.2,)}

    def sway(f, out):
        k = min(1.0, max(0.0, (f - 5) / 2))
        out["tail"] = out["tail"] + k * np.array([0, 9 * s(f * 1.15)])
        out["hip"] = out["hip"] + k * np.array([0, 1.8 * s(f * 1.15), 0])
        out["ruffle"] = out["ruffle"] + k * np.array([2.5 * s(f * 2.6), 0])

    windup = Clip(REST, n, [(0, {}), (2, step, "in"), (5, WARN, "back"), (n - 2, {**WARN, "chest": (-2, 0, -1), "hip": (-3, 0, 2)}), (n, {**WARN, "chest": (5, 0, 3), "hip": (3, 0, 0), "flare": (0.85,), "arch": (0.8,)}, "in")], tremble=sway)

    n, act = t["attack"], t["active"]
    leap = {"hip": (12, 0, 9), "chest": (26, 0, 17), "head": (10, 0, -6), "look": (0, 4), "flare": (0.45,), "ears": (1.0,), "arch": (0.1,), "tail": (-18, 0), "lamp": (1.4,), "front_l": (76, 3, 46, -38), "front_r": (70, 3, 40, -34), "back_l": (-34, 0, 9, 46), "back_r": (-26, 0, 6, 38)}
    peak = {**leap, "hip": (18, 0, 17), "chest": (32, 0, 21), "front_l": (84, 3, 44, -30), "front_r": (79, 3, 37, -26), "back_l": (-40, 0, 22, 62), "back_r": (-33, 0, 17, 54), "tail": (-26, 0)}
    land = {"hip": (14, 0, 6), "chest": (14, 0, -13), "head": (4, 0, -9), "look": (0, 8), "flare": (0.25,), "ears": (0.7,), "tail": (14, 0), "front_l": (31, 2, 0, 0), "front_r": (24, 2, 0, 0), "back_l": (4, 0, 7, 18), "back_r": (-4, 0, 4, 12)}
    skid = {"hip": (4, 0, -4), "chest": (6, 0, -7), "head": (2, 0, -5), "look": (20, 4), "ears": (0.4,), "ruffle": (6, 12), "tail": (4, -16), "front_l": (15, 1, 0, 0), "front_r": (11, 1, 0, 0), "back_l": (4, 0, 0, 0), "back_r": (2, 0, 0, 0)}
    shake = {"hip": (1, 0, -1), "chest": (2, 0, -2), "look": (-18, 2), "ears": (0.3,), "ruffle": (6, -12), "tail": (2, 14), "front_l": (4, 0, 0, 0), "front_r": (3, 0, 0, 0)}
    attack = Clip(REST, n, [(0, leap), (act // 2, peak, "out"), (act, land, "in"), (round(0.50 * n), skid, "out"), (round(0.70 * n), shake), (round(0.86 * n), {"look": (7, 0), "ears": (0.1,)}), (n, {})], impact=(t["impact"], act))
    n = t["stagger"]
    hit = {"hip": (-9, 2, -5), "chest": (-13, 5, 6), "head": (-5, 5, 9), "look": (18, -24), "flare": (0.30,), "ears": (0.9,), "tail": (22, 14), "front_l": (4, 4, 11, 28), "front_r": (-4, 3, 0, 0), "back_l": (-3, 2, 0, 0), "back_r": (-5, 2, 0, 0)}
    stagger = Clip(REST, n, [(0, {}), (3, hit, "out"), (n, {})])
    n = t["spawn"]
    heap = {"grow": (0.45,), "hip": (-14, 0, -38), "chest": (-6, 0, -47), "head": (4, 0, -18), "ears": (1.0,), "tail": (-34, 0), "lamp": (0.4,), **both(front=(10, 16, 0, 0), back=(4, 14, 0, 0))}
    rise = {"grow": (0.98,), "hip": (-3, 0, -13), "chest": (0, 0, -20), "head": (0, 0, -14), "ears": (0.8,), "flare": (0.3,), "tail": (-10, 0), "lamp": (1.0,), **both(front=(5, 6, 0, 0), back=(2, 5, 0, 0))}
    proud = {"hip": (0, 0, 1), "chest": (1, 0, 3), "head": (-2, 0, 7), "look": (0, -12), "flare": (0.45,), "tail": (12, 0), "lamp": (1.3,)}
    spawn = Clip(REST, n, [(0, heap), (round(0.25 * n), {**heap, "grow": (0.75,), "head": (6, 0, -12)}), (round(0.5 * n), rise, "in"), (round(0.74 * n), proud, "out"), (n, {})])
    return {"Idle": Clip(REST, 60, wave=idle), "Move": Clip(REST, frames, wave=move), "Windup": windup, "Attack": attack, "Stagger": stagger, "Spawn": spawn}
