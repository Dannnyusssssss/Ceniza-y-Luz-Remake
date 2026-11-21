"""Coloso de Bruma (SK_Coloso): gigante encorvado de unos 2,3 m, de roca y bruma, con una máscara clara de ceño
fruncido y ojos de brasa, hombreras y brazales de piedra, puños enormes con nudillos de brasa, un núcleo
encendido en el pecho y jirones de bruma que suben de los hombros.

Comportamiento "brute": avanza despacio, levanta los dos brazos (se ve venir) y golpea el suelo delante.
"""

import math

from mathutils import Matrix, Vector

import creature as cr
import shapes as shp
from enemy_kit import BELLY, BODY, BROW, EMBER, GLINT, GLOW, PUPIL, ROCK, TOP, WISP, blend, part, ramp

NAME = "Coloso"
BONES = [
    ("root", (0, 0, 0), (0, -0.3, 0), None, False),
    ("pelvis", (0, 0.10, 1.00), (0, 0.04, 1.32), "root", True),
    ("spine", (0, 0.04, 1.32), (0, -0.08, 1.85), "pelvis", True),
    ("head", (0, -0.30, 1.86), (0, -0.36, 2.12), "spine", True),
]
for _s, _x in (("l", 1), ("r", -1)):
    BONES += [
        (f"upperarm_{_s}", (0.62 * _x, 0.0, 1.80), (0.86 * _x, -0.12, 1.22), "spine", True),
        (f"lowerarm_{_s}", (0.86 * _x, -0.12, 1.22), (0.88 * _x, -0.22, 0.66), f"upperarm_{_s}", True),
        (f"hand_{_s}", (0.88 * _x, -0.22, 0.66), (0.88 * _x, -0.30, 0.32), f"lowerarm_{_s}", True),
        (f"thigh_{_s}", (0.30 * _x, 0.08, 1.02), (0.33 * _x, 0.02, 0.54), "pelvis", True),
        (f"calf_{_s}", (0.33 * _x, 0.02, 0.54), (0.34 * _x, 0.04, 0.14), f"thigh_{_s}", True),
        (f"foot_{_s}", (0.34 * _x, 0.04, 0.14), (0.34 * _x, -0.24, 0.05), f"calf_{_s}", True),
    ]
VIEW = (35, (0, 0, 118), 620, 10)


def _arm_weights(s):
    def fn(co):
        z = co.z
        if z > 1.64:
            return blend("spine", f"upperarm_{s}", ramp(z, 1.86, 1.70))
        if z > 1.10:
            return blend(f"upperarm_{s}", f"lowerarm_{s}", ramp(z, 1.30, 1.15))
        return blend(f"lowerarm_{s}", f"hand_{s}", ramp(z, 0.74, 0.60))
    return fn


def _leg_weights(s):
    def fn(co):
        z = co.z
        if z > 0.80:
            return blend("pelvis", f"thigh_{s}", ramp(z, 1.06, 0.92))
        if z > 0.30:
            return blend(f"thigh_{s}", f"calf_{s}", ramp(z, 0.60, 0.48))
        return blend(f"calf_{s}", f"foot_{s}", ramp(z, 0.20, 0.12))
    return fn


def build(b):
    def torso_region(_s, z, _a):
        if z > 0.84:
            return TOP, 1.0
        if z < 0.15:
            return BELLY, 0.92
        return BODY, 1.0

    with part(b, lambda co: blend("pelvis", "spine", ramp(co.z, 1.20, 1.45))):
        mat = Matrix.Translation((0.0, 0.08, 0.98)) @ Matrix.Rotation(math.radians(16), 4, "X")
        cr.revolve(b, [(0.0, 0.0), (0.02, 0.20), (0.10, 0.30), (0.28, 0.36), (0.48, 0.42), (0.66, 0.48), (0.80, 0.47),
                       (0.92, 0.36), (0.99, 0.18), (1.02, 0.0)], torso_region, segs=32, rows=26, ry_scale=0.68,
                   matrix=mat)
    with part(b, "head"):
        shp.ellipsoid(b, (0, -0.34, 1.92), (0.18, 0.17, 0.17), BODY, rings=12, segs=18)
        # Máscara clara, algo más ancha arriba, con ojos de brasa, cejas y boca en ceño.
        shp.ellipsoid(b, (0, -0.46, 1.92), (0.17, 0.08, 0.24), WISP, rings=12, segs=20)
        # Cresta vertical en la frente y dos surcos en las mejillas: se lee como máscara, no como cara.
        cr.tube(b, [(0, -0.535, 2.11), (0, -0.545, 2.03), (0, -0.54, 1.99)], (0.018, 0.010), WISP, sides=6, samples=6,
                flat=0.6)
        surf = cr.Surface(b)
        for sx in (1, -1):
            p, n = surf.front(0.075 * sx, 1.955)
            cr.eye(b, p, n, (0.052, 0.034, 0.016), GLOW, PUPIL, GLINT, look=(-0.004 * sx, 0.0), segs=14)
        cr.brows(b, surf, [[(0.025 * sx, 1.995), (0.075 * sx, 2.022), (0.135 * sx, 2.035)] for sx in (1, -1)], BROW,
                 radius=0.02)
    with part(b, "spine"):
        # Núcleo de brasa entre dos placas del pecho.
        surf = cr.Surface(b)
        p, n = surf.front(0.0, 1.46, -0.01)
        shp.ellipsoid(b, p, (0.11, 0.05, 0.15), EMBER, frame=cr.eye_frame(n), rings=8, segs=14)
        for sx in (1, -1):
            p, n = surf.front(0.25 * sx, 1.50)
            side, upt, nn = cr.eye_frame(n)
            cr.rock(b, p, (0.13, 0.19, 0.07), ROCK, seed=17 + sx, frame=(side, upt, nn))
            p, n = surf.front(0.30 * sx, 1.22)
            side, upt, nn = cr.eye_frame(n)
            cr.rock(b, p, (0.11, 0.10, 0.06), ROCK, seed=41 + sx, frame=(side, upt, nn))
            cr.rock(b, (0.60 * sx, 0.02, 1.92), (0.30, 0.27, 0.18), ROCK, seed=3 + sx, rings=6, segs=10)
        for i, z in enumerate((1.42, 1.66, 1.88)):
            p, n = surf.cast((0.0, 2.0, z), (0, -1, 0))
            side, upt, nn = cr.eye_frame(n)
            cr.rock(b, p, (0.22 - 0.03 * i, 0.15, 0.12), ROCK, seed=21 + i, frame=(side, upt, nn), rings=5, segs=9)
        # Jirones de bruma que suben de los hombros y la espalda.
        for x, h in ((-0.46, 0.9), (0.46, 0.9), (-0.2, 1.0), (0.22, 1.05), (0.0, 1.15)):
            base = Vector((x, 0.12, 1.92 if abs(x) > 0.3 else 1.86))
            cr.tube(b, [base, base + Vector((x * 0.10, 0.08, 0.12 * h)), base + Vector((x * 0.20, 0.22, 0.17 * h)),
                        base + Vector((x * 0.26, 0.34, 0.12 * h)), base + Vector((x * 0.27, 0.38, 0.05 * h))],
                    lambda t: 0.085 * (1 - t) + 0.012,
                    TOP, sides=10, samples=12)
    for sx, s in ((1, "l"), (-1, "r")):
        with part(b, _arm_weights(s)):
            cr.tube(b, [(0.60 * sx, 0.0, 1.84), (0.86 * sx, -0.12, 1.22)], (0.18, 0.15), BODY, sides=16, samples=8, tip=0.4)
            cr.tube(b, [(0.86 * sx, -0.12, 1.24), (0.88 * sx, -0.22, 0.62)], (0.16, 0.20), BODY, sides=16, samples=8, tip=0.3)
        with part(b, f"lowerarm_{s}"):
            cr.rock(b, (0.98 * sx, -0.17, 0.94), (0.12, 0.20, 0.26), ROCK, seed=7 + sx)
        with part(b, f"hand_{s}"):
            cr.rock(b, (0.88 * sx, -0.27, 0.45), (0.24, 0.24, 0.21), ROCK, seed=11 + sx, rings=7, segs=12, rough=0.10)
            shp.ellipsoid(b, (0.88 * sx, -0.46, 0.49), (0.16, 0.06, 0.075), EMBER, rings=6, segs=12)
            for k in range(3):
                cr.rock(b, ((0.88 + (k - 1) * 0.10) * sx, -0.47, 0.57), (0.055, 0.05, 0.05), ROCK, seed=50 + k + sx)
        with part(b, _leg_weights(s)):
            cr.tube(b, [(0.30 * sx, 0.08, 1.06), (0.33 * sx, 0.02, 0.54)], (0.21, 0.18), BODY, sides=16, samples=8, tip=0.4)
            cr.tube(b, [(0.33 * sx, 0.02, 0.56), (0.34 * sx, 0.04, 0.16)], (0.18, 0.16), BODY, sides=16, samples=8, tip=0.3)
            cr.rock(b, (0.34 * sx, -0.13, 0.54), (0.13, 0.10, 0.12), ROCK, seed=13 + sx)
        with part(b, f"foot_{s}"):
            shp.ellipsoid(b, (0.34 * sx, -0.08, 0.095), (0.20, 0.27, 0.095), BELLY, rings=8, segs=16)


def _legs(a=0.0, side=None):
    """Rodillas dobladas `a` grados (pies planos) en las dos piernas o en una."""
    pose = {}
    for s in (("l", "r") if side is None else (side,)):
        pose[f"thigh_{s}"] = {"rot": (-a, 0, 0)}
        pose[f"calf_{s}"] = {"rot": (2 * a, 0, 0)}
        pose[f"foot_{s}"] = {"rot": (-a, 0, 0)}
    return pose


def _arms(up=0.0, elbow=0.0, out=0.0):
    pose = {}
    for s, sx in (("l", 1), ("r", -1)):
        pose[f"upperarm_{s}"] = {"rot": (up, -out * sx, 0)}
        pose[f"lowerarm_{s}"] = {"rot": (elbow, 0, 0)}
    return pose


def _p(pelvis=None, spine=0.0, head=0.0, arms=None, legs=None, spine_roll=0.0, spine_yaw=0.0):
    pose = {"pelvis": pelvis or {}, "spine": {"rot": (spine, spine_roll, spine_yaw)}, "head": {"rot": (head, 0, 0)}}
    pose.update(arms or {})
    pose.update(legs or {})
    return pose


def clips(t):
    idle = []
    for k in range(9):
        ph = 2 * math.pi * k / 8
        br = 0.5 - 0.5 * math.cos(ph)
        idle.append((k / 8, _p({"loc": (0, 0, 0.01 * br)}, spine=2 * br, head=-2 * br, arms=_arms(-3 * br, -4 * br, 2 * br),
                               spine_roll=1.5 * math.sin(ph))))
    contact_l = _p({"loc": (0, 0, 0.0)}, spine=6, spine_roll=-3, spine_yaw=4, arms=None)
    contact_l.update({"thigh_l": {"rot": (-16, 0, 0)}, "foot_l": {"rot": (10, 0, 0)}, "thigh_r": {"rot": (16, 0, 0)},
                      "calf_r": {"rot": (8, 0, 0)}, "foot_r": {"rot": (-24, 0, 0)}, "upperarm_l": {"rot": (10, 0, 0)}, "upperarm_r": {"rot": (-10, 0, 0)}})
    pass_r = _p({"loc": (0, 0, 0.03)}, spine=6, spine_roll=0, spine_yaw=0)
    pass_r.update({"thigh_l": {"rot": (0, 0, 0)}, "thigh_r": {"rot": (-22, 0, 0)}, "calf_r": {"rot": (45, 0, 0)},
                   "foot_r": {"rot": (-21, 0, 0)}})

    def mirror(pose):
        out = {}
        for k, v in pose.items():
            name = k[:-2] + ("_r" if k.endswith("_l") else "_l") if k[-2:] in ("_l", "_r") else k
            rot = v.get("rot", (0, 0, 0))
            out[name] = dict(v, rot=(rot[0], -rot[1], -rot[2]))
        return out

    move = [(0.0, contact_l), (0.25, pass_r), (0.5, mirror(contact_l)), (0.75, mirror(pass_r)), (1.0, contact_l)]
    raised = _p({"loc": (0, 0.02, -0.05)}, spine=-14, head=-10, arms=_arms(-150, -25, 8), legs=_legs(19))
    windup = [
        (0.0, _p()),
        (0.25, _p({"loc": (0, 0.0, -0.02)}, spine=-4, arms=_arms(-60, -30, 4), legs=_legs(10))),
        (0.7, raised),
        (0.85, _p({"loc": (0, 0.02, -0.05)}, spine=-15, head=-10, arms=_arms(-152, -26, 8), legs=_legs(19), spine_roll=1.5)),
        (1.0, _p({"loc": (0, 0.02, -0.05)}, spine=-15, head=-10, arms=_arms(-152, -26, 8), legs=_legs(19), spine_roll=-1.5)),
    ]
    n, active = t["attack"], t["active"]
    slam = _p({"loc": (0, -0.04, -0.14)}, spine=34, head=-22, arms=_arms(-28, -8, 6), legs=_legs(33))
    attack = [
        (0.0, _p({"loc": (0, 0.0, -0.08)}, spine=10, head=-14, arms=_arms(-95, -20, 8), legs=_legs(25))),
        (active / n, slam),
        (0.32, slam),
        (0.55, _p({"loc": (0, 0.0, -0.09)}, spine=20, head=-12, arms=_arms(-18, -10, 4), legs=_legs(26), spine_roll=3)),
        (0.8, _p({"loc": (0, 0.0, -0.03)}, spine=6, head=-4, arms=_arms(-4, -5, 2), legs=_legs(12), spine_roll=-2)),
        (1.0, _p()),
    ]
    stagger = [
        (0.0, _p()),
        (0.35, _p({"loc": (0, 0.03, 0.0)}, spine=-8, head=-12, arms=_arms(8, -10, 6))),
        (1.0, _p()),
    ]
    spawn = [
        (0.0, _p({"loc": (0, 0, -0.92), "scale": (0.05, 0.05, 0.05)})),
        (0.5, _p({"loc": (0, 0, -0.05), "scale": (0.92, 0.92, 0.92)}, spine=12, arms=_arms(-10, -10, 4), legs=_legs(20))),
        (0.78, _p({"scale": (1.03, 1.03, 1.03)}, spine=-4, head=-6)),
        (1.0, _p()),
    ]
    return {
        "Idle": {"frames": 72, "loop": True, "keys": idle},
        "Move": {"frames": 36, "loop": True, "keys": move},
        "Windup": {"frames": t["windup"], "loop": False, "keys": windup},
        "Attack": {"frames": n, "loop": False, "keys": attack, "impact": (0, active)},
        "Stagger": {"frames": t["stagger"], "loop": False, "keys": stagger},
        "Spawn": {"frames": t["spawn"], "loop": False, "keys": spawn},
    }
