"""Acechador (SK_Acechador): cazador de bruma bajo y alargado, a cuatro patas, de pecho hondo y hombros anchos, con orejas
largas en punta, ojos rasgados de luz con ceño, gorguera de mechones que se abre a los lados del cuello, crin que fluye
hacia atrás y una cola larga con una brasa en la punta.

Comportamiento "circler": rodea al jugador a la carrera, se agazapa (pecho al suelo, codos abiertos, grupa y cola
arriba; ojos y punta de la cola brillan) y embiste.
"""

import math

from mathutils import Euler, Matrix, Vector

import creature as cr
import shapes as shp
from enemy_kit import BELLY, BODY, BROW, EMBER, GLINT, GLOW, PUPIL, TOP, WISP, WISP_TIP, blend, part, ramp

NAME = "Acechador"
BONES = [
    ("root", (0, 0, 0), (0, -0.15, 0), None, False),
    ("hips", (0, 0.30, 0.58), (0, 0.02, 0.58), "root", True),
    ("spine", (0, 0.02, 0.58), (0, -0.28, 0.63), "hips", True),
    ("neck", (0, -0.28, 0.65), (0, -0.42, 0.80), "spine", True),
    ("head", (0, -0.42, 0.83), (0, -0.66, 0.81), "neck", True),
    ("tail_01", (0, 0.36, 0.60), (0, 0.60, 0.72), "hips", True),
    ("tail_02", (0, 0.60, 0.72), (0, 0.78, 0.92), "tail_01", True),
    ("tail_03", (0, 0.78, 0.92), (0, 0.87, 1.10), "tail_02", True),
]
for _s, _x in (("l", 1), ("r", -1)):
    BONES += [
        (f"front_upper_{_s}", (0.09 * _x, -0.25, 0.55), (0.10 * _x, -0.23, 0.31), "spine", True),
        (f"front_lower_{_s}", (0.10 * _x, -0.23, 0.31), (0.10 * _x, -0.28, 0.05), f"front_upper_{_s}", True),
        (f"back_upper_{_s}", (0.09 * _x, 0.28, 0.56), (0.10 * _x, 0.41, 0.28), "hips", True),
        (f"back_lower_{_s}", (0.10 * _x, 0.41, 0.28), (0.10 * _x, 0.32, 0.05), f"back_upper_{_s}", True),
    ]
# Todo el cuerpo se construye y se aplasta en vertical con este factor (más bajo y alargado: aire de cazador).
ZS = 0.88
BONES = [(n, (h[0], h[1], h[2] * ZS), (tl[0], tl[1], tl[2] * ZS), p, d) for n, h, tl, p, d in BONES]
VIEW = (40, (-10, 0, 50), 340, 14)


def _torso_weights(co):
    return blend("hips", "spine", ramp(co.y, 0.12, -0.12))


def _neck_weights(co):
    if co.z < 0.72:
        return blend("spine", "neck", ramp(co.z, 0.63, 0.71))
    return blend("neck", "head", ramp(co.z, 0.78, 0.85))


def _tail_weights(co):
    if co.y < 0.60:
        return blend("hips", "tail_01", ramp(co.y, 0.36, 0.44))
    if co.y < 0.80:
        return blend("tail_01", "tail_02", ramp(co.y, 0.56, 0.66))
    return blend("tail_02", "tail_03", ramp(co.y, 0.76, 0.84))


def _leg_weights(top, upper, lower, knee):
    def fn(co):
        if co.z > knee + 0.10:
            return blend(top, upper, ramp(co.z, 0.57, 0.47))
        return blend(upper, lower, ramp(co.z, knee + 0.04, knee - 0.03))
    return fn


def _limb(b, points, radii):
    """Pata de sección variable: `radii` es el radio en cada punto del recorrido."""
    n = len(radii) - 1

    def radius(t):
        k = min(int(t * n), n - 1)
        u = t * n - k
        return radii[k] + (radii[k + 1] - radii[k]) * (u * u * (3 - 2 * u))

    cr.tube(b, points, radius, lambda t: BODY if t < 0.74 else BELLY, sides=12, samples=15, tip=0.3)


def _paw(b, x, y, k):
    """Zarpa baja y alargada: palma y tres dedos."""
    shp.ellipsoid(b, (x, y + 0.012, 0.032), (0.040 * k, 0.052 * k, 0.030), BELLY, rings=6, segs=10)
    for i in (-1, 0, 1):
        shp.ellipsoid(b, (x + 0.026 * i * k, y - (0.043 - 0.009 * abs(i)) * k, 0.0215), (0.0155 * k, 0.032 * k, 0.0195), BODY,
                      rings=5, segs=8)


def build(b):
    def torso_region(_s, _z, a):
        s = math.sin(a)
        if s > 0.45:
            return TOP, 1.0
        if s < -0.5:
            return BELLY, 0.92
        return BODY, 1.0

    # Cintura estrecha y pecho hondo y ancho: de frente manda el pecho.
    with part(b, _torso_weights):
        mat = Matrix.Translation((0.0, 0.37, 0.58)) @ Matrix.Rotation(math.radians(86), 4, "X")
        cr.revolve(b, [(0.0, 0.0), (0.015, 0.08), (0.07, 0.115), (0.20, 0.104), (0.34, 0.092), (0.47, 0.122),
                       (0.59, 0.156), (0.69, 0.135), (0.745, 0.070), (0.76, 0.0)],
                   torso_region, segs=24, rows=26, ry_scale=1.32, matrix=mat)
    with part(b, _neck_weights):
        cr.tube(b, [(0, -0.24, 0.62), (0, -0.35, 0.74), (0, -0.43, 0.84)], (0.118, 0.066), BODY, sides=16, samples=9)
    # Gorguera: mechones de bruma que se abren a los lados del cuello y enmarcan la cabeza.
    for sx in (1, -1):
        for i, (deg, length, r, bone) in enumerate(((52, 0.150, 0.044, "neck"), (18, 0.175, 0.050, "neck"),
                                                    (-16, 0.170, 0.050, "neck"), (-48, 0.150, 0.046, "spine"),
                                                    (-76, 0.110, 0.038, "spine"))):
            a = math.radians(deg)
            out = Vector((math.cos(a) * sx, 0.10, math.sin(a)))
            base = Vector((0.0, -0.325 - 0.012 * (i % 2), 0.715)) + Vector((out.x * 0.060, 0, out.z * 0.065))
            with part(b, bone):
                cr.tube(b, [base, base + out * length * 0.45 + Vector((0, 0.01, 0)),
                            base + out * length * 0.85 + Vector((0, 0.05, -0.006)),
                            base + out * length + Vector((0, 0.10, 0.012))], lambda t, r=r: r * (1 - t) ** 0.8 + 0.004,
                        lambda t: TOP if t < 0.42 else WISP, sides=8, samples=9, flat=0.5)

    def head_region(_s, z, a):
        if z > 0.27:
            return BROW, 1.0
        s = math.sin(a)
        if s > 0.4:
            return TOP, 1.0
        if s < -0.5:
            return BELLY, 0.92
        return BODY, 1.0

    with part(b, "head"):
        mat = Matrix.Translation((0.0, -0.36, 0.86)) @ Matrix.Rotation(math.radians(97), 4, "X")
        cr.revolve(b, [(0.0, 0.0), (0.015, 0.065), (0.06, 0.100), (0.12, 0.094), (0.19, 0.064), (0.26, 0.037),
                       (0.30, 0.016), (0.305, 0.0)], head_region, segs=24, rows=20, ry_scale=0.82, matrix=mat)
        surf = cr.Surface(b)
        for sx in (1, -1):
            p, n = surf.toward((0.40 * sx, -0.64, 0.95), (0.0, -0.49, 0.875))
            w, h, d = 0.038, 0.026, 0.015
            center = cr.eye(b, p, n, (w, h, d), GLOW, PUPIL, GLINT, slit=True, segs=14)
            side, upt, nn = cr.eye_frame(n)
            fwd = -side * sx
            pts = [center + fwd * w * 1.15 + upt * h * 0.95, center + upt * h * 1.55, center - fwd * w * 1.25 + upt * h * 1.6]
            cr.tube(b, [q + nn * d * 0.9 for q in pts], (0.009, 0.007), BROW, sides=6, samples=8, flat=0.6)
            # Orejas largas en punta, aplanadas de delante atrás.
            cr.tube(b, [(0.058 * sx, -0.42, 0.89), (0.105 * sx, -0.40, 0.99), (0.150 * sx, -0.355, 1.075)],
                    lambda t: 0.048 * (1 - t) + 0.004, lambda t: TOP if t < 0.6 else WISP, sides=10, samples=10,
                    flat=0.45)
            # Mechón de la mejilla: ensancha la cara por detrás de los ojos.
            cr.tube(b, [(0.070 * sx, -0.41, 0.850), (0.125 * sx, -0.395, 0.835), (0.170 * sx, -0.350, 0.850)],
                    lambda t: 0.034 * (1 - t) + 0.004, lambda t: BODY if t < 0.5 else WISP, sides=8, samples=7, flat=0.55)
    # Crin: mechones que nacen del cuello y del lomo y fluyen hacia atrás.
    for i, y in enumerate((-0.40, -0.31, -0.21, -0.10, 0.02, 0.14, 0.25)):
        bone = "neck" if y < -0.28 else ("spine" if y < 0.05 else "hips")
        base, _n = surf.cast((0, y, 2.0), (0, 0, -1))
        r = 0.05 - 0.004 * i
        with part(b, bone):
            cr.tube(b, [base - _n * 0.02, base + _n * 0.05 + Vector((0, 0.06, 0)), base + Vector((0, 0.16, 0.06)),
                        base + Vector((0, 0.25, 0.02))], lambda t, r=r: r * (1 - t) + 0.006,
                    lambda t: TOP if t < 0.45 else WISP, sides=8, samples=10, flat=0.55)
    # Patas con masa: hombro y muslo anchos que se afinan en la caña, codo y corvejón con mechón, zarpas con dedos.
    for sx, s in ((1, "l"), (-1, "r")):
        with part(b, _leg_weights("spine", f"front_upper_{s}", f"front_lower_{s}", 0.31)):
            _limb(b, [(0.085 * sx, -0.235, 0.66), (0.128 * sx, -0.235, 0.54), (0.140 * sx, -0.215, 0.40),
                      (0.138 * sx, -0.215, 0.31), (0.130 * sx, -0.255, 0.17), (0.130 * sx, -0.275, 0.06)],
                  (0.070, 0.092, 0.066, 0.046, 0.032, 0.036))
            cr.tube(b, [(0.142 * sx, -0.195, 0.33), (0.155 * sx, -0.145, 0.345), (0.165 * sx, -0.095, 0.375)],
                    lambda t: 0.030 * (1 - t) + 0.004, lambda t: BODY if t < 0.45 else WISP, sides=6, samples=6, flat=0.6)
        with part(b, f"front_lower_{s}"):
            _paw(b, 0.130 * sx, -0.300, 1.0)
        with part(b, _leg_weights("hips", f"back_upper_{s}", f"back_lower_{s}", 0.28)):
            _limb(b, [(0.070 * sx, 0.255, 0.65), (0.112 * sx, 0.270, 0.52), (0.122 * sx, 0.345, 0.40),
                      (0.118 * sx, 0.410, 0.285), (0.116 * sx, 0.370, 0.17), (0.116 * sx, 0.325, 0.06)],
                  (0.070, 0.098, 0.066, 0.036, 0.029, 0.034))
            cr.tube(b, [(0.120 * sx, 0.420, 0.285), (0.126 * sx, 0.465, 0.305), (0.130 * sx, 0.505, 0.345)],
                    lambda t: 0.027 * (1 - t) + 0.004, lambda t: BODY if t < 0.45 else WISP, sides=6, samples=6, flat=0.6)
        with part(b, f"back_lower_{s}"):
            _paw(b, 0.116 * sx, 0.295, 0.92)
    # Cola larga: un mechón grueso que sube y dos finos que se abren; brasa en la punta.
    with part(b, _tail_weights):
        cr.tube(b, [(0, 0.34, 0.60), (0, 0.52, 0.68), (0, 0.68, 0.80), (0, 0.80, 0.95), (0, 0.85, 1.06)],
                lambda t: 0.072 * (1 - t) + 0.022, lambda t: BODY if t < 0.65 else WISP, sides=12, samples=16)
        for sx in (1, -1):
            cr.tube(b, [(0, 0.62, 0.76), (0.04 * sx, 0.76, 0.86), (0.07 * sx, 0.86, 0.98)],
                    lambda t: 0.035 * (1 - t) + 0.005, WISP_TIP, sides=8, samples=8)
        shp.ellipsoid(b, (0, 0.86, 1.09), (0.036, 0.036, 0.046), EMBER, rings=8, segs=12)
    for v in b.bm.verts:
        v.co.z *= ZS


def _legs(fu=0.0, fl=0.0, bu=0.0, bl=0.0):
    pose = {}
    for s in ("l", "r"):
        pose[f"front_upper_{s}"] = {"rot": (fu, 0, 0)}
        pose[f"front_lower_{s}"] = {"rot": (fl, 0, 0)}
        pose[f"back_upper_{s}"] = {"rot": (bu, 0, 0)}
        pose[f"back_lower_{s}"] = {"rot": (bl, 0, 0)}
    return pose


def _p(hips=None, spine=0.0, neck=0.0, head=0.0, tail=(0.0, 0.0, 0.0), tail_yaw=0.0, legs=None, head_yaw=0.0):
    pose = {"hips": hips or {}, "spine": {"rot": (spine, 0, 0)}, "neck": {"rot": (neck, 0, 0)},
            "head": {"rot": (head, 0, head_yaw)}}
    for k, name in enumerate(("tail_01", "tail_02", "tail_03")):
        pose[name] = {"rot": (tail[k], 0, tail_yaw * (k + 1) / 3)}
    pose.update(legs or {})
    return pose


# Aviso (agazapado). Los huesos se resuelven fotograma a fotograma para que las zarpas pisen donde toca: el pecho baja
# entre los codos abiertos, la grupa y la cola quedan arriba y la cabeza sigue mirando al frente.
def _turn(rot):
    return Euler([math.radians(a) for a in rot], "XYZ").to_matrix().to_4x4()


def _world(pose, name):
    """Matriz de un hueso en la pose, en ejes de diseño."""
    chain = []
    parents = {n: (Vector(h), p) for n, h, _t, p, _d in BONES}
    while name:
        chain.append(name)
        name = parents[name][1]
    m = Matrix.Identity(4)
    for n in reversed(chain):
        head, s = parents[n][0], pose.get(n, {})
        m = m @ Matrix.Translation(head + Vector(s.get("loc", (0, 0, 0)))) @ _turn(s.get("rot", (0, 0, 0))) @ Matrix.Translation(-head)
    return m


def _plant(pose, upper, lower, target, pole):
    """Gira los dos huesos de una pata para que su extremo llegue a `target` con el codo hacia `pole`."""
    rest = {n: (Vector(h), Vector(tl), p) for n, h, tl, p, _d in BONES}
    a, mid, parent = rest[upper]
    foot = rest[lower][1]
    base = _world(pose, parent)
    top = base @ a
    d = Vector(target) - top
    l1, l2 = (mid - a).length, (foot - mid).length
    dist = min(d.length, (l1 + l2) * 0.999)
    axis = d.normalized()
    along = (l1 * l1 - l2 * l2 + dist * dist) / (2 * dist)
    side = (Vector(pole) - axis * Vector(pole).dot(axis)).normalized()
    elbow = top + axis * along + side * math.sqrt(max(0.0, l1 * l1 - along * along))
    end = top + axis * dist
    r0 = base.to_3x3()
    r1 = (r0 @ (mid - a)).rotation_difference(elbow - top).to_matrix() @ r0
    r2 = (foot - mid).rotation_difference(end - elbow).to_matrix()
    for name, m in ((upper, r0.inverted() @ r1), (lower, r1.inverted() @ r2)):
        pose[name] = {"rot": tuple(math.degrees(v) for v in m.to_euler("XYZ"))}


def _crouch(frames):
    rest = {n: Vector(tl) for n, _h, tl, _p, _d in BONES}
    head = {n: Vector(h) for n, h, _tl, _p, _d in BONES}

    def body(down, hold=0.0, sway=0.0):
        return _p({"loc": (0, 0.035 * down + 0.02 * hold, 0.030 * down), "rot": (26 * down, 0, 5 * sway)}, spine=23 * down,
                  neck=-16 * down, head=-31 * down, tail=(23 * down, 14 * down, 10 * down), tail_yaw=16 * sway)

    def pole(sx, down):
        return Vector((0.9 * sx * down, 0.45, 0.8 * down)) if down > 0 else Vector((0, 1, 0))

    # Dónde pisa cada mano al final: casi debajo de su codo, para que la zarpa quede plana.
    stand = {}
    for s, sx in (("l", 1), ("r", -1)):
        upper, lower = f"front_upper_{s}", f"front_lower_{s}"
        paw = rest[lower].copy()
        for _ in range(40):
            pose = body(1.0, 0.5)
            _plant(pose, upper, lower, paw, pole(sx, 1.0))
            goal = _world(pose, upper) @ head[lower] + (rest[lower] - head[lower]) * 0.8
            paw += Vector((goal.x - paw.x, goal.y - paw.y, 0.0)) * 0.3
        stand[s] = paw - rest[lower]
    keys = []
    for f in range(frames + 1):
        down = ramp(f, 0, 0.55 * frames)                          # baja en la primera mitad y aguanta
        hold = ramp(f, 0.5 * frames, frames)
        sway = math.sin((f / frames - 0.5) * 4 * math.pi) * ramp(f, 0.5 * frames, 0.65 * frames)
        pose = body(down, hold, sway)
        for s, sx in (("l", 1), ("r", -1)):
            # Un paso hacia fuera: la zarpa se levanta antes de moverse y se posa después (no patina).
            t0, t1 = (0.0, 0.42) if sx > 0 else (0.10, 0.54)
            step = max(0.0, min(1.0, (f / frames - t0) / (t1 - t0)))
            paw = (rest[f"front_lower_{s}"] + stand[s] * ramp(step, 0.12, 0.88)
                   + Vector((0, 0, 0.055 * math.sin(math.pi * step) ** 0.7)))
            _plant(pose, f"front_upper_{s}", f"front_lower_{s}", paw, pole(sx, down))
            _plant(pose, f"back_upper_{s}", f"back_lower_{s}", rest[f"back_lower_{s}"], (0.12 * sx * down, 1, 0))
        keys.append((f / frames, pose))
    return keys


def clips(t):
    idle = []
    for k in range(9):
        ph = 2 * math.pi * k / 8
        idle.append((k / 8, _p({"loc": (0, 0, 0.008 * math.sin(ph))}, spine=1.5 * math.sin(ph), neck=3 * math.sin(ph + 1),
                               head_yaw=12 * math.sin(ph), tail=(4 * math.sin(ph), 6, 4),
                               tail_yaw=14 * math.sin(ph + 0.8))))
    gather = _p({"loc": (0, 0, 0.0)}, spine=-4, neck=6, tail=(-18, -6, 4), tail_yaw=0,
                legs=_legs(fu=28, fl=-12, bu=-32, bl=24))
    stretch = _p({"loc": (0, 0, 0.04)}, spine=3, neck=-4, tail=(-24, -8, 0), legs=_legs(fu=-38, fl=18, bu=36, bl=-12))
    move = [
        (0.0, gather),
        (0.25, _p({"loc": (0, 0, 0.06)}, spine=0, neck=2, tail=(-22, -4, 6), tail_yaw=8, legs=_legs(fu=-8, fl=4, bu=4, bl=10))),
        (0.5, stretch),
        (0.75, _p({"loc": (0, 0, -0.015)}, spine=-2, neck=4, tail=(-20, -8, 2), tail_yaw=-8, legs=_legs(fu=10, fl=-4, bu=-8, bl=6))),
        (1.0, gather),
    ]
    windup = _crouch(t["windup"])
    n, active = t["attack"], t["active"]
    attack = [
        (0.0, _p({"loc": (0, -0.08, 0.06)}, spine=-6, neck=-18, head=8, tail=(-15, -5, 0), legs=_legs(fu=-55, fl=15, bu=48, bl=-10))),
        (max(1, active // 2) / n, _p({"loc": (0, -0.18, 0.10)}, spine=-4, neck=-22, head=12, tail=(-20, -6, 0),
                                     legs=_legs(fu=-70, fl=20, bu=55, bl=-15))),
        (active / n, _p({"loc": (0, -0.14, 0.03)}, spine=4, neck=6, head=6, tail=(-6, 4, 6),
                        legs=_legs(fu=-22, fl=34, bu=-14, bl=24))),
        (0.5, _p({"loc": (0, -0.08, 0.0)}, neck=4, head_yaw=16, tail=(4, 6, 4), tail_yaw=10)),
        (0.66, _p({"loc": (0, -0.04, 0.0)}, neck=4, head_yaw=-14, tail=(4, 6, 4), tail_yaw=-10)),
        (0.82, _p(head_yaw=6, tail=(2, 4, 2))),
        (1.0, _p()),
    ]
    stagger = [
        (0.0, _p()),
        (0.3, _p({"loc": (0, 0.06, 0.0)}, spine=-10, neck=-25, head=-10, tail=(22, 10, 6), legs=_legs(fu=12, bu=-12))),
        (1.0, _p()),
    ]
    spawn = [
        (0.0, _p({"loc": (0, 0, -0.47), "scale": (0.05, 0.05, 0.05)})),
        (0.5, _p({"loc": (0, 0, -0.03), "scale": (0.9, 0.9, 0.9)}, neck=10, tail=(10, 4, 0))),
        (0.75, _p({"scale": (1.04, 1.04, 1.04)}, neck=-6, tail=(-4, 0, 0))),
        (1.0, _p()),
    ]
    return {
        "Idle": {"frames": 60, "loop": True, "keys": idle},
        "Move": {"frames": 16, "loop": True, "keys": move},
        "Windup": {"frames": t["windup"], "loop": False, "keys": windup},
        "Attack": {"frames": n, "loop": False, "keys": attack, "impact": (0, active)},
        "Stagger": {"frames": t["stagger"], "loop": False, "keys": stagger},
        "Spawn": {"frames": t["spawn"], "loop": False, "keys": spawn},
    }
