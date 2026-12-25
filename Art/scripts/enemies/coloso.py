"""Coloso de Bruma (SK_Coloso): gigante encorvado de unos 2,3 m, de roca y bruma, con una máscara clara de ceño
fruncido y ojos de brasa, hombreras y brazales de piedra, puños enormes con nudillos de brasa, un núcleo
encendido en el pecho y jirones de bruma que suben de los hombros.

Comportamiento "brute": avanza despacio, levanta los dos brazos (se ve venir) y golpea el suelo delante.
"""

import math

from mathutils import Matrix, Vector

import creature as cr
import shapes as shp
import stonework as st
from enemy_kit import BODY, BROW, EMBER, GLINT, GLOW, PUPIL, ROCK, TOP, WISP, WISP_TIP, blend, part, ramp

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
STONE_NORMALS = True
REGION_COLORS = {st.MOSS: "#5a9a60"}      # el musgo de las ruinas; en el juego lo da el material del Coloso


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


# Torso: perfil (z, radio) en su eje, inclinado hacia delante. Las piedras lo recubren y el núcleo oscuro asoma en las
# juntas.
TORSO = [(0.0, 0.10), (0.02, 0.20), (0.10, 0.30), (0.28, 0.36), (0.48, 0.42), (0.66, 0.48), (0.80, 0.47), (0.92, 0.36),
         (0.99, 0.18), (1.02, 0.06)]
TORSO_RY = 0.68
TORSO_MAT = Matrix.Translation((0.0, 0.08, 0.98)) @ Matrix.Rotation(math.radians(16), 4, "X")
MASK_AT = (0.0, -0.45, 1.92)


def _torso_stones(b):
    """Cuatro piedras encajadas alrededor de la brasa del pecho y una pieza de cadera."""
    axes = [TORSO_MAT.to_3x3().col[k] for k in range(3)]
    at = TORSO_MAT.translation
    gap = 0.012
    ember = Vector((0.0, -0.31, 0.565))
    for sx in (1, -1):
        angles = [(a if sx > 0 else 180 - a) for a in (-78, -46, -14, 22, 62)]
        side = ((-sx, 0, 0), -gap)
        for z0, z1, chip, seed in ((0.585, 1.0, (-0.62 * sx, -0.50, -0.62), 30), (0.27, 0.555, (-0.62 * sx, -0.50, 0.62), 40)):
            planes = st.shell_planes(TORSO, TORSO_RY, z0, min(z1, 0.96), angles, 3 if z0 > 0.5 else 2, 0.004)
            planes += [side, ((0, 0, 1), z1), ((0.05 * sx, 0, -1), -z0)]
            n = Vector(chip).normalized()          # esquina saltada: deja sitio a la brasa
            planes.append((tuple(n), n.dot(ember) - 0.095))
            st.chisel(b, planes, at, BODY, axes, bevel=1.7, seed=seed + sx)
    planes = st.shell_planes(TORSO, TORSO_RY, 0.02, 0.24, range(-90, 270, 45), 2, 0.0)
    planes += [((0, 0, 1), 0.245), ((0, 0, -1), 0.0)]
    st.chisel(b, planes, at, ROCK, axes, bevel=1.7, seed=50)


def _mask(b):
    """Máscara de piedra clara: quilla central, frente y pómulos en planos, mandíbula en cuña y una esquina rota."""
    planes = []
    for s in (1, -1):
        planes += [((0.36 * s, -0.93, 0.02), 0.080), ((0.24 * s, -0.86, 0.45), 0.128), ((0.30 * s, -0.90, -0.30), 0.112),
                   ((1.0 * s, -0.22, 0.04), 0.168), ((0.80 * s, -0.10, 0.62), 0.232 if s > 0 else 0.212),
                   ((0.80 * s, -0.22, -0.55), 0.198)]
    planes += [((0.04, 0.0, 1.0), 0.238), ((0.0, -0.30, -0.95), 0.226), ((0.0, 1.0, 0.0), 0.07),
               ((-0.55, -0.45, 0.70), 0.212)]
    planes = [(tuple(Vector(n).normalized()), d / Vector(n).length) for n, d in planes]
    st.chisel(b, planes, MASK_AT, WISP, bevel=1.1, seed=5, edge=WISP_TIP, under=None)


def build(b):
    with part(b, lambda co: blend("pelvis", "spine", ramp(co.z, 1.20, 1.45))):
        cr.revolve(b, [(z, r * 0.90) for z, r in [(0.0, 0.0)] + TORSO[1:-1] + [(1.0, 0.0)]],
                   lambda *_: (BROW, 1.0), segs=20, rows=12, ry_scale=TORSO_RY, matrix=TORSO_MAT)
        _torso_stones(b)
    with part(b, "head"):
        # Capucha de piedra detrás de la máscara.
        st.boulder(b, (0, -0.30, 1.91), (0.215, 0.165, 0.215), BODY, seed=61, count=16)
        _mask(b)
        surf = cr.Surface(b)
        # Nariz en cuña y cejas de piedra que sombrean los ojos.
        st.chisel(b, [((s * 0.9, -0.42, 0.0), 0.022) for s in (1, -1)] + [((0, -0.93, 0.36), 0.040), ((0, -0.5, -0.86), 0.072),
                      ((0, 0.4, 0.9), 0.085), ((0, 1, 0), 0.05)], (0, -0.535, 1.925), WISP, bevel=0.7, seed=6, edge=WISP_TIP, under=None)
        for sx in (1, -1):
            p, n = surf.front(0.080 * sx, 1.945)
            side, upt, nn = cr.eye_frame(n)
            shp.ellipsoid(b, p - nn * 0.004 + upt * 0.004, (0.068, 0.050, 0.010), BROW, frame=(side, upt, nn), rings=6, segs=12)
            cr.eye(b, p, n, (0.052, 0.034, 0.016), GLOW, PUPIL, GLINT, look=(-0.004 * sx, 0.0), segs=14)
            p0, p1 = surf.front(0.018 * sx, 1.985, 0.006)[0], surf.front(0.150 * sx, 2.045, 0.004)[0]
            st.block(b, (p0 + p1) / 2, ((p1 - p0).length * 100 + 2, 5.0, 4.0), BROW, seed=8 + sx,
                     axes=[(p1 - p0).normalized(), (p1 - p0).normalized().cross(Vector((0, 0, -1))).normalized() * (1 if sx > 0 else -1),
                           ((p1 - p0).normalized().cross((p1 - p0).normalized().cross(Vector((0, 0, -1))).normalized()) * -1)],
                     bevel=0.7, chips=1, edge=None, under=None)
        # Dos surcos en las mejillas y una grieta que baja de la esquina rota: se lee como máscara, no como cara.
        front = (0, 1, 0)
        for sx in (1, -1):
            st.crack(b, st.crack_path(surf, [(0.098 * sx, 0, 1.880), (0.088 * sx, 0, 1.820), (0.052 * sx, 0, 1.735)], front,
                                      steps=4, jag=0.0), width=0.024)
        st.crack(b, st.crack_path(surf, [(-0.125, 0, 2.095), (-0.080, 0, 2.080), (-0.055, 0, 2.040)], front, seed=3, steps=2,
                                  jag=0.008), width=0.013)
    with part(b, "spine"):
        # Brasa del pecho, hundida en la junta de las cuatro piedras.
        surf = cr.Surface(b)
        p = TORSO_MAT @ Vector((0.0, -0.285, 0.57))
        shp.ellipsoid(b, p, (0.105, 0.055, 0.115), EMBER, frame=cr.eye_frame(TORSO_MAT.to_3x3() @ Vector((0, -1, 0.05))),
                      rings=8, segs=14)
        for sx in (1, -1):
            st.block(b, (0.60 * sx, 0.02, 1.915), (57, 53, 35), ROCK, seed=3 + sx, chips=5, chip=0.34, bevel=2.2, lean=0.09,
                     taper=0.10)
        for i, z in enumerate((1.42, 1.66, 1.88)):
            p, n = surf.cast((0.0, 2.0, z), (0, -1, 0))
            side, upt, nn = cr.eye_frame(n)
            st.block(b, p, (42 - 6 * i, 28, 22), ROCK, seed=21 + i, axes=(side, upt, nn), chips=4, chip=0.3, bevel=1.8)
        # Jirones de bruma que suben de los hombros y la espalda.
        for x, h in ((-0.46, 0.9), (0.46, 0.9), (-0.2, 1.0), (0.22, 1.05), (0.0, 1.15)):
            base = Vector((x, 0.12, 1.92 if abs(x) > 0.3 else 1.86))
            cr.tube(b, [base, base + Vector((x * 0.10, 0.08, 0.12 * h)), base + Vector((x * 0.20, 0.22, 0.17 * h)),
                        base + Vector((x * 0.26, 0.34, 0.12 * h)), base + Vector((x * 0.27, 0.38, 0.05 * h))],
                    lambda t: 0.085 * (1 - t) + 0.012,
                    TOP, sides=10, samples=12)
    for sx, s in ((1, "l"), (-1, "r")):
        shoulder, elbow, wrist = (0.60 * sx, 0.0, 1.84), (0.86 * sx, -0.12, 1.22), (0.88 * sx, -0.22, 0.62)
        hip, knee, ankle = (0.30 * sx, 0.08, 1.06), (0.33 * sx, 0.02, 0.54), (0.34 * sx, 0.04, 0.16)
        k = 0 if sx > 0 else 100
        # Núcleos oscuros: se doblan en las articulaciones y asoman en las juntas.
        with part(b, _arm_weights(s)):
            cr.tube(b, [shoulder, elbow, wrist], (0.135, 0.15), BROW, sides=10, samples=12, tip=0.2)
        with part(b, _leg_weights(s)):
            cr.tube(b, [hip, knee, ankle], (0.165, 0.13), BROW, sides=10, samples=10, tip=0.2)
        with part(b, f"upperarm_{s}"):
            st.limb(b, shoulder, elbow, 0.19, 0.17, BODY, 0.02, 0.52, seed=70 + k, bevel=1.8)
            st.limb(b, shoulder, elbow, 0.19, 0.17, ROCK, 0.55, 0.97, seed=71 + k, bevel=1.8, turn=0.4)
        with part(b, f"lowerarm_{s}"):
            st.limb(b, elbow, wrist, 0.165, 0.205, BODY, 0.01, 0.93, seed=72 + k, bevel=2.0, chips=3)
            st.block(b, (0.985 * sx, -0.17, 0.92), (20, 32, 42), ROCK, seed=7 + sx, chips=4, chip=0.3, bevel=1.8)
        with part(b, f"hand_{s}"):
            st.boulder(b, (0.88 * sx, -0.265, 0.455), (0.24, 0.24, 0.205), ROCK, seed=74 + k, count=16, bevel=2.0,
                       extra=[((0, -0.25, -0.97), 0.180)])
            shp.ellipsoid(b, (0.88 * sx, -0.46, 0.49), (0.16, 0.06, 0.075), EMBER, rings=6, segs=12)
            for j in range(3):
                st.block(b, ((0.88 + (j - 1) * 0.105) * sx, -0.475, 0.575), (9.5, 9.5, 9.0), ROCK, seed=50 + j + k, chips=2,
                         bevel=1.0)
        with part(b, f"thigh_{s}"):
            st.limb(b, hip, knee, 0.215, 0.185, BODY, -0.05, 0.86, seed=80 + k, bevel=1.9)
        with part(b, f"calf_{s}"):
            st.block(b, (0.335 * sx, -0.075, 0.545), (27, 22, 24), ROCK, seed=13 + sx, chips=4, chip=0.3, bevel=1.7)
            st.limb(b, knee, ankle, 0.185, 0.175, BODY, 0.10, 1.02, seed=81 + k, bevel=1.9)
        with part(b, f"foot_{s}"):
            st.chisel(b, [((0, 0, -1), 0.0), ((0, -0.10, 1), 0.185), ((0, -0.62, 0.78), 0.225), ((0, -1, 0.05), 0.35),
                          ((0, 1, 0.1), 0.18), ((1, 0, 0.10), 0.20), ((-1, 0, 0.10), 0.20), ((0.75, -0.75, 0.1), 0.335),
                          ((-0.75, -0.75, 0.1), 0.325)],
                      (0.34 * sx, 0.0, 0.0), ROCK, bevel=1.8, seed=83 + k)
            surf = cr.Surface(b)
            for j in (-1, 1):                       # dedos: dos surcos tallados
                hits = [surf.cast((0.34 * sx + 0.065 * j, -0.9, z), (0, 1, 0)) for z in (0.02, 0.07, 0.12)]
                st.crack(b, hits, width=0.016, taper=False)
    _weathering(b)


def _weathering(b):
    """Grietas y musgo sobre las piedras ya puestas."""
    surf = cr.Surface(b)
    front = (0, 1, 0)
    with part(b, "spine"):
        st.crack(b, st.crack_path(surf, [(-0.30, 0, 1.74), (-0.24, 0, 1.64), (-0.28, 0, 1.54)], front, seed=21, jag=0.018), 0.016)
        st.crack(b, st.crack_path(surf, [(0.13, 0, 1.66), (0.24, 0, 1.60), (0.36, 0, 1.63)], front, seed=22, jag=0.018), 0.016)
        for sx, pts in ((-1, [(-0.78, 0, 2.03), (-0.70, 0, 1.93), (-0.74, 0, 1.84)]), (1, [(0.52, 0, 2.02), (0.60, 0, 1.94), (0.57, 0, 1.84)])):
            st.crack(b, st.crack_path(surf, pts, front, seed=24 + sx, jag=0.02), 0.018)
        for (x, y), rad, seed in (((-0.62, -0.09), (0.22, 0.17), 1), ((-0.47, 0.13), (0.12, 0.10), 2), ((0.68, -0.02), (0.16, 0.19), 3),
                                  ((0.50, -0.16), (0.09, 0.07), 4)):
            st.moss(b, surf, (x, y, 2.0), rad, 0.030, seed)
    with part(b, "head"):
        st.moss(b, surf, (0.06, -0.31, 2.1), (0.14, 0.12), 0.016, 5, drop=0.12)
    for sx, s in ((1, "l"), (-1, "r")):
        with part(b, f"lowerarm_{s}"):
            st.moss(b, surf, (1.01 * sx, -0.17, 1.13), (0.07, 0.12), 0.022, 6 + sx, above=0.03)
        with part(b, f"foot_{s}"):
            st.moss(b, surf, (0.27 * sx, -0.22, 0.2), (0.085, 0.09), 0.018, 10 + sx)
    with part(b, "upperarm_r"):
        st.crack(b, st.crack_path(surf, [(-0.66, 0, 1.70), (-0.72, 0, 1.62), (-0.69, 0, 1.54)], front, seed=31, jag=0.018), 0.016)
    with part(b, "lowerarm_l"):
        st.crack(b, st.crack_path(surf, [(0.80, 0, 1.08), (0.87, 0, 0.98), (0.84, 0, 0.86)], front, seed=32, jag=0.018), 0.016)
    with part(b, "thigh_l"):
        st.crack(b, st.crack_path(surf, [(0.24, 0, 0.92), (0.32, 0, 0.84), (0.29, 0, 0.74)], front, seed=33, jag=0.018), 0.016)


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
