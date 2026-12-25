"""Tirador de Ceniza (SK_Tirador): espíritu de bruma alto que flota, con forma de botella, un cañón de brasa
que sale del pecho (boca con aro claro y el fondo encendido), dos bracitos de humo que lo sujetan, un collar de
placas de ceniza, dos ojos con ceño y jirones de bruma debajo en lugar de piernas.

Comportamiento "shooter": se mantiene lejos, se arquea hacia atrás, sube el cañón y se hincha (el fondo del cañón
brilla) y dispara una bola de brasa lenta (SM_TiradorProjectile) desde el hueso `muzzle`, que no deforma.
"""

import math

from mathutils import Matrix, Vector

import creature as cr
import shapes as shp
from enemy_kit import BODY, BROW, EMBER, GLINT, GLOW, PUPIL, ROCK, TOP, WISP, WISP_TIP, blend, part, ramp

NAME = "Tirador"
BONES = [
    ("root", (0, 0, 0), (0, -0.15, 0), None, False),
    ("body", (0, 0, 0.55), (0, 0, 1.08), "root", True),
    ("chest", (0, 0, 1.08), (0, 0, 1.40), "body", True),
    ("head", (0, 0, 1.40), (0, 0, 1.76), "chest", True),
    ("snout", (0, -0.14, 1.24), (0, -0.50, 1.24), "chest", True),
    ("muzzle", (0, -0.52, 1.24), (0, -0.64, 1.24), "snout", False),
    ("arm_l", (0.24, -0.04, 1.18), (0.12, -0.30, 1.12), "chest", True),
    ("arm_r", (-0.24, -0.04, 1.18), (-0.12, -0.30, 1.12), "chest", True),
    ("trail_01", (0, 0.0, 0.55), (0, 0.04, 0.33), "body", True),
    ("trail_02", (0, 0.04, 0.33), (0, 0.08, 0.12), "trail_01", True),
]
VIEW = (35, (0, 0, 98), 430, 10)


def _body_weights(co):
    z = co.z
    if z < 0.80:
        return blend("trail_01", "body", ramp(z, 0.46, 0.62))
    if z < 1.25:
        return blend("body", "chest", ramp(z, 1.00, 1.15))
    return blend("chest", "head", ramp(z, 1.36, 1.46))


def _trail_weights(co):
    if co.z > 0.42:
        return blend("body", "trail_01", ramp(co.z, 0.56, 0.46))
    return blend("trail_01", "trail_02", ramp(co.z, 0.38, 0.28))


def build(b):
    def body_region(_s, z, _a):
        if z < 0.62:
            return WISP_TIP if z < 0.5 else TOP, 1.0
        if z > 1.46:
            return TOP, 1.0
        return BODY, 1.0

    with part(b, _body_weights):
        cr.revolve(b, [(0.42, 0.0), (0.46, 0.07), (0.56, 0.17), (0.72, 0.25), (0.92, 0.285), (1.10, 0.27), (1.26, 0.235),
                       (1.38, 0.20), (1.48, 0.205), (1.60, 0.19), (1.70, 0.13), (1.76, 0.05), (1.775, 0.0)],
                   body_region, segs=32, rows=34, ry_scale=0.92)
        surf = cr.Surface(b)
        for sx in (1, -1):
            p, n = surf.front(0.078 * sx, 1.565)
            cr.eye(b, p, n, (0.05, 0.058, 0.024), GLOW, PUPIL, GLINT, look=(-0.004 * sx, -0.006), segs=16)
        cr.brows(b, surf, [[(0.03 * sx, 1.625), (0.08 * sx, 1.65), (0.13 * sx, 1.655)] for sx in (1, -1)], BROW)
    with part(b, "chest"):
        # Collar de placas de ceniza.
        for k in range(9):
            a = 2 * math.pi * (k + 0.5) / 9
            out = Vector((math.cos(a), math.sin(a) * 0.92, 0.0))
            p = out * 0.205 + Vector((0, 0, 1.40))
            tang = Vector((-out.y, out.x, 0)).normalized()
            up = Vector((0, 0, 1))
            cr.rock(b, p, (0.075, 0.06, 0.035), ROCK, seed=60 + k, frame=(tang, up, out.normalized()), rough=0.12)
    with part(b, lambda co: blend("chest", "snout", ramp(-co.y, 0.12, 0.22))):
        # Cañón: perfil de revolución hacia delante que se dobla hacia dentro en la boca (fondo encendido).
        def snout_region(s, _z, _a):
            if s < 0.52:
                return BODY, 1.0
            if s < 0.80:
                return WISP, 1.0
            return EMBER, 1.0

        mat = Matrix.Translation((0.0, -0.10, 1.24)) @ Matrix.Rotation(math.radians(90), 4, "X")
        cr.revolve(b, [(0.0, 0.0), (0.005, 0.115), (0.14, 0.105), (0.28, 0.10), (0.38, 0.12), (0.41, 0.135),
                       (0.425, 0.12), (0.42, 0.09), (0.405, 0.0)], snout_region, segs=24, rows=26, matrix=mat)
        for y in (-0.25, -0.35):
            loop = [Vector((math.cos(a) * 0.098, y, 1.24 + math.sin(a) * 0.098)) for a in
                    (2 * math.pi * k / 20 for k in range(20))]
            shp.tube_band(b, loop, (0, 1, 0), 0.03, 0.016, ROCK, lambda q: None, sides=6)
    for sx, bone in ((1, "arm_l"), (-1, "arm_r")):
        with part(b, lambda co, bone=bone: blend("chest", bone, ramp(-co.y, 0.0, 0.10))):
            cr.tube(b, [(0.24 * sx, -0.02, 1.20), (0.23 * sx, -0.17, 1.12), (0.13 * sx, -0.29, 1.13)],
                    (0.055, 0.034), lambda t: BODY if t < 0.5 else TOP, sides=10, samples=10)
            shp.ellipsoid(b, (0.11 * sx, -0.31, 1.14), (0.045, 0.05, 0.042), TOP, rings=6, segs=10)
    with part(b, _trail_weights):
        cr.tube(b, [(0, 0.0, 0.50), (0, 0.05, 0.36), (0.03, 0.05, 0.24), (0, 0.11, 0.12)], lambda t: 0.11 * (1 - t) + 0.012, TOP, sides=12, samples=12)
        for sx in (1, -1):
            cr.tube(b, [(0.10 * sx, 0.0, 0.53), (0.15 * sx, 0.06, 0.34), (0.16 * sx, 0.15, 0.19)],
                    lambda t: 0.07 * (1 - t) + 0.008, TOP, sides=10, samples=10)
    with part(b, "head"):
        for sx in (1, -1):
            cr.tube(b, [(0.05 * sx, 0.02, 1.71), (0.085 * sx, 0.07, 1.82), (0.08 * sx, 0.16, 1.88), (0.05 * sx, 0.20, 1.83)],
                    lambda t: 0.045 * (1 - t) + 0.007, TOP, sides=10, samples=12)


def _p(body=None, chest=None, head=0.0, snout=0.0, trail=(0.0, 0.0), arms=0.0):
    pose = {"body": body or {}, "chest": chest or {}, "head": {"rot": (head, 0, 0)}, "snout": {"rot": (snout, 0, 0)},
            "trail_01": {"rot": (trail[0], 0, 0)}, "trail_02": {"rot": (trail[1], 0, 0)},
            "arm_l": {"rot": (arms, 0, 0)}, "arm_r": {"rot": (arms, 0, 0)}}
    return pose


def clips(t):
    idle = []
    for k in range(9):
        ph = 2 * math.pi * k / 8
        idle.append((k / 8, _p({"loc": (0, 0, 0.04 * math.sin(ph))}, head=2 * math.sin(ph + 1),
                               trail=(8 * math.sin(ph - 1.2), 10 * math.sin(ph - 2.0)), arms=3 * math.sin(ph))))
    move = []
    for k in range(5):
        ph = 2 * math.pi * k / 4
        move.append((k / 4, _p({"loc": (0, 0, 0.025 * math.sin(ph)), "rot": (9, 0, 0)}, snout=-6,
                               trail=(26 + 6 * math.sin(ph - 1), 18 + 8 * math.sin(ph - 2)))))
    # Aviso: primero se encoge hacia delante y luego se arquea atrás, con el cañón arriba y el pecho hinchado.
    def swell(k, roll=0.0):
        """`k` = cuánto se ha hinchado (0-1); la cabeza baja la barbilla para seguir mirando al frente."""
        def same(v):
            return (1 + (v - 1) * k,) * 3

        # Los huesos con hijos escalan por igual en los tres ejes: así el clip sale del FBX idéntico (sin sesgo).
        pose = _p({"rot": (-25 * k, roll, 0), "loc": (0, 0.12 * k, -0.120 * k), "scale": same(1.36)},
                  {"rot": (-3 * k, 0, 0), "scale": same(1.02)}, head=20 * k, snout=5 * k, trail=(-46 * k, -48 * k))
        # La cabeza no se hincha; el cañón se acorta y abre la boca; los codos salen a los lados.
        pose["head"]["scale"] = same(0.74)
        pose["trail_01"]["scale"] = same(0.76)
        pose["snout"]["scale"] = (1 - 0.10 * k, 1 - 0.28 * k, 1 - 0.10 * k)
        for s, sx in (("l", 1), ("r", -1)):
            pose[f"arm_{s}"] = {"rot": (-8 * k, 0, 16 * sx * k), "scale": (1, 1 - 0.06 * k, 1)}
        return pose

    windup = [
        (0.0, _p()),
        (0.16, _p({"rot": (7, 0, 0), "loc": (0, -0.01, -0.03), "scale": (0.96, 0.98, 0.96)}, {"scale": (0.96, 1.0, 0.96)}, head=-3,
                  snout=6, trail=(8, 8), arms=4)),
        (0.55, swell(0.94)),
        (0.82, swell(1.0, roll=1.5)),
        (1.0, swell(1.04, roll=-1.5)),
    ]
    n, active = t["attack"], t["active"]
    attack = [
        (0.0, _p({"rot": (-14, 0, 0), "loc": (0, 0.06, 0.02)}, {"scale": (0.92, 0.98, 0.92)}, head=-6, snout=-12,
                 trail=(-14, -10), arms=10)),
        (max(active, 1) / n, _p({"rot": (-16, 0, 0), "loc": (0, 0.08, 0.03)}, {"scale": (0.94, 0.98, 0.94)}, head=-8,
                                snout=-14, trail=(-16, -12), arms=12)),
        (0.3, _p({"rot": (-6, 0, 0), "loc": (0, 0.04, 0.0)}, head=-2, snout=-4, trail=(10, 12), arms=4)),
        (0.55, _p({"rot": (2, 0, 0), "loc": (0, 0.01, -0.02)}, trail=(-4, 6))),
        (0.8, _p({"loc": (0, 0, 0.01)}, trail=(3, -3))),
        (1.0, _p()),
    ]
    stagger = [
        (0.0, _p()),
        (0.3, _p({"rot": (-15, 0, 0), "loc": (0, 0.06, 0.0)}, head=-10, snout=-8, trail=(-15, -10), arms=12)),
        (1.0, _p()),
    ]
    spawn = [
        (0.0, _p({"loc": (0, 0, -0.50), "scale": (0.05, 0.05, 0.05)})),
        (0.5, _p({"loc": (0, 0, -0.04), "scale": (0.9, 0.9, 0.9)}, trail=(12, 10))),
        (0.75, _p({"loc": (0, 0, 0.03), "scale": (1.04, 1.04, 1.04)}, trail=(-6, -4))),
        (1.0, _p()),
    ]
    return {
        "Idle": {"frames": 60, "loop": True, "keys": idle},
        "Move": {"frames": 30, "loop": True, "keys": move},
        "Windup": {"frames": t["windup"], "loop": False, "keys": windup},
        "Attack": {"frames": n, "loop": False, "keys": attack, "impact": (0, active)},
        "Stagger": {"frames": t["stagger"], "loop": False, "keys": stagger},
        "Spawn": {"frames": t["spawn"], "loop": False, "keys": spawn},
    }
