"""Brumilla (SK_Brumilla): bolita de bruma de unos 87 cm con dos ojos grandes de luz, cejas traviesas, sonrisa
con dos colmillitos, bracitos de humo, patitas y tres mechones como llamas que se doblan hacia atrás.

Comportamiento "charger": se acerca a saltitos, se aplasta para avisar (los ojos brillan) y salta hacia delante.
"""

import math

import creature as cr
import enemy_kit as ek
import shapes as shp
from enemy_kit import BELLY, BLUSH, BROW, FANG, GLINT, GLOW, PUPIL, WISP, WISP_TIP, blend, part, ramp

NAME = "Brumilla"
BONES = [
    ("root", (0, 0, 0), (0, -0.15, 0), None, False),
    ("body", (0, 0, 0.04), (0, 0, 0.62), "root", True),
    ("tuft", (0, 0.02, 0.60), (0, 0.12, 0.82), "body", True),
    ("arm_l", (0.25, -0.02, 0.29), (0.42, -0.11, 0.21), "body", True),
    ("arm_r", (-0.25, -0.02, 0.29), (-0.42, -0.11, 0.21), "body", True),
    ("foot_l", (0.13, -0.02, 0.10), (0.13, -0.15, 0.04), "root", True),
    ("foot_r", (-0.13, -0.02, 0.10), (-0.13, -0.15, 0.04), "root", True),
]
# Vista previa: ángulo 3/4, objetivo (cm, espacio de exportación), distancia y elevación.
VIEW = (35, (0, 0, 42), 260, 12)


def build(b):
    profile = [(0.035, 0.0), (0.04, 0.16), (0.07, 0.26), (0.14, 0.31), (0.25, 0.325), (0.36, 0.31), (0.46, 0.27),
               (0.55, 0.20), (0.61, 0.12), (0.64, 0.04), (0.645, 0.0)]

    def region(_s, z, _a):
        if z < 0.13:
            return BELLY, 0.92
        if z > 0.50:
            return ek.TOP, 1.0
        return ek.BODY, 1.0

    with part(b, "body"):
        cr.revolve(b, profile, region, segs=40, rows=32, ry_scale=0.9,
                   radial=lambda a, s: 1.0 + 0.025 * math.sin(5 * a) * math.sin(math.pi * s))
        surf = cr.Surface(b)
        for sx in (1, -1):
            p, n = surf.front(0.115 * sx, 0.37)
            cr.eye(b, p, n, (0.068, 0.085, 0.034), GLOW, PUPIL, GLINT, look=(-0.006 * sx, -0.004))
            p, n = surf.front(0.20 * sx, 0.29, 0.002)
            shp.ellipsoid(b, p, (0.045, 0.024, 0.012), BLUSH, frame=cr.eye_frame(n), rings=4, segs=10)
        cr.brows(b, surf, [[(0.045 * sx, 0.452), (0.11 * sx, 0.485), (0.18 * sx, 0.50)] for sx in (1, -1)], BROW)
        cr.mouth(b, surf, [(-0.05, 0.275), (-0.02, 0.258), (0.02, 0.258), (0.05, 0.275)], PUPIL,
                 fangs=((-0.022, 0.258), (0.022, 0.258)), fang_region=FANG)
    # Bracitos de humo que se enroscan hacia delante.
    for sx, bone in ((1, "arm_l"), (-1, "arm_r")):
        with part(b, lambda co, bone=bone: blend("body", bone, ramp(abs(co.x), 0.24, 0.33))):
            cr.tube(b, [(0.26 * sx, -0.02, 0.29), (0.35 * sx, -0.05, 0.25), (0.42 * sx, -0.11, 0.21),
                        (0.44 * sx, -0.17, 0.25), (0.41 * sx, -0.19, 0.29)],
                    lambda t: 0.055 * (1 - t) + 0.010, lambda t: WISP if t < 0.55 else WISP_TIP, sides=10, samples=16)
    for sx, bone in ((1, "foot_l"), (-1, "foot_r")):
        with part(b, bone):
            shp.ellipsoid(b, (0.13 * sx, -0.08, 0.045), (0.075, 0.10, 0.05), BELLY, rings=8, segs=14)
    # Tres mechones como llamas.
    with part(b, lambda co: blend("body", "tuft", ramp(co.z, 0.60, 0.70))):
        for x, h in ((-0.10, 0.85), (0.0, 1.0), (0.105, 0.8)):
            cr.tube(b, [(x * 0.8, 0.0, 0.57), (x * 1.1, 0.0, 0.57 + 0.12 * h), (x * 1.6, 0.06, 0.57 + 0.22 * h),
                        (x * 2.0, 0.15, 0.57 + 0.27 * h), (x * 2.1, 0.22, 0.57 + 0.21 * h),
                        (x * 1.9, 0.22, 0.57 + 0.15 * h)],
                    lambda t: 0.046 * (1 - t) + 0.007, lambda t: WISP if t < 0.45 else WISP_TIP, sides=10, samples=18)


def _sq(w, h):
    """Aplastar / estirar el cuerpo (Y del hueso = vertical)."""
    return (w, h, w)


def _arms(raise_deg=0.0, fwd_deg=0.0):
    return {"arm_l": {"rot": (0, -raise_deg, -fwd_deg)}, "arm_r": {"rot": (0, raise_deg, fwd_deg)}}


def _feet(z=0.0, pitch=0.0, y=0.0):
    return {f: {"loc": (0, y, z), "rot": (pitch, 0, 0)} for f in ("foot_l", "foot_r")}


def _pose(body=None, tuft=None, arms=None, feet=None):
    pose = {}
    if body:
        pose["body"] = body
    if tuft is not None:
        pose["tuft"] = {"rot": (tuft, 0, 0)}
    pose.update(arms or {})
    pose.update(feet or {})
    return pose


def clips(t):
    idle = []
    for k in range(9):
        ph = 2 * math.pi * k / 8
        br = 0.5 - 0.5 * math.cos(ph)
        idle.append((k / 8, _pose({"scale": _sq(1 + 0.03 * br, 1 - 0.04 * br)}, tuft=-8 * math.sin(ph),
                                  arms=_arms(10 * math.sin(ph + 0.6), 6 * math.sin(ph)))))
    move = [
        (0.0, _pose({"scale": _sq(1.10, 0.86)}, 6, _arms(-15), _feet())),
        (0.25, _pose({"scale": _sq(0.94, 1.10), "loc": (0, 0, 0.08), "rot": (8, 0, 0)}, -15, _arms(25, 10),
                     _feet(0.05, -20))),
        (0.5, _pose({"scale": _sq(0.98, 1.04), "loc": (0, 0, 0.15), "rot": (6, 0, 0)}, -5, _arms(15, 5),
                    _feet(0.12, -10))),
        (0.75, _pose({"scale": _sq(0.96, 1.06), "loc": (0, 0, 0.06), "rot": (2, 0, 0)}, 10, _arms(-5),
                     _feet(0.04, 10))),
        (1.0, _pose({"scale": _sq(1.10, 0.86)}, 6, _arms(-15), _feet())),
    ]
    crouch = {"scale": _sq(1.20, 0.76), "rot": (-12, 0, 0), "loc": (0, 0.03, 0)}
    windup = [
        (0.0, _pose()),
        (0.55, _pose(crouch, 22, _arms(35, -20))),
        (0.8, _pose({**crouch, "scale": _sq(1.22, 0.74), "rot": (-14, 3, 0)}, 25, _arms(40, -25))),
        (1.0, _pose({**crouch, "scale": _sq(1.24, 0.73), "rot": (-14, -3, 0)}, 25, _arms(40, -25))),
    ]
    n = t["attack"]
    active = t["active"]
    attack = [
        (0.0, _pose({"scale": _sq(0.88, 1.18), "rot": (26, 0, 0), "loc": (0, -0.08, 0.10)}, -20, _arms(20, 35),
                    _feet(0.06, -20, -0.04))),
        (min(4, active) / n, _pose({"scale": _sq(0.90, 1.15), "rot": (32, 0, 0), "loc": (0, -0.16, 0.20)}, -30,
                                   _arms(25, 50), _feet(0.12, -25, -0.10))),
        (active / n, _pose({"scale": _sq(1.15, 0.84), "rot": (10, 0, 0), "loc": (0, -0.12, 0.0)}, 15, _arms(-20, 10),
                           _feet(0.0, 0, -0.10))),
        (0.48, _pose({"scale": _sq(0.96, 1.05), "rot": (0, 10, 0), "loc": (0, -0.07, 0.0)}, -5, _arms(5),
                     _feet(0.0, 0, -0.06))),
        (0.68, _pose({"rot": (0, -8, 0), "loc": (0, -0.03, 0.0)}, 6, _arms(-5), _feet(0.0, 0, -0.03))),
        (0.86, _pose({"rot": (0, 4, 0)}, -3)),
        (1.0, _pose()),
    ]
    stagger = [
        (0.0, _pose()),
        (0.3, _pose({"scale": _sq(1.14, 0.84), "rot": (-20, 0, 0), "loc": (0, 0.05, 0.05)}, 30, _arms(30, -20))),
        (1.0, _pose()),
    ]
    tiny = {"scale": (0.05, 0.05, 0.05)}
    spawn = [
        (0.0, _pose(tiny, 0, None, {f: tiny for f in ("foot_l", "foot_r")})),
        (0.4, _pose({"scale": _sq(0.85, 1.15)}, -15, _arms(20), {f: {"scale": (0.9, 0.9, 0.9)} for f in ("foot_l", "foot_r")})),
        (0.65, _pose({"scale": _sq(1.12, 0.88)}, 10, _arms(-10))),
        (0.85, _pose({"scale": _sq(0.97, 1.04)}, -4)),
        (1.0, _pose()),
    ]
    return {
        "Idle": {"frames": 60, "loop": True, "keys": idle},
        "Move": {"frames": 18, "loop": True, "keys": move},
        "Windup": {"frames": t["windup"], "loop": False, "keys": windup},
        "Attack": {"frames": n, "loop": False, "keys": attack, "impact": (0, active)},
        "Stagger": {"frames": t["stagger"], "loop": False, "keys": stagger},
        "Spawn": {"frames": t["spawn"], "loop": False, "keys": spawn},
    }
