"""Proyectil del Tirador (SM_TiradorProjectile): bola de brasa de unos 32 cm de radio con un punto más caliente
delante y dos coronas de lenguas que se quedan atrás (claras, color de acento, y de brasa). Malla fija, origen en
el centro, vuela hacia +X. Pocos triángulos: se ve de lejos y puede haber varias a la vez.
"""

import math

from mathutils import Vector

import creature as cr
import shapes as shp
from enemy_kit import EMBER, GLINT, WISP, WISP_TIP

NAME = "Projectile"
BONES = []
VIEW = (35, (0, 0, 0), 230, 10)


def build(b):
    shp.ellipsoid(b, (0, 0, 0), (0.26, 0.26, 0.26), EMBER, rings=10, segs=16)
    shp.ellipsoid(b, (0, -0.235, 0.0), (0.075, 0.04, 0.075), GLINT, rings=5, segs=10)
    # Lenguas barridas hacia atrás (+Y en diseño = -X al exportar): claras (ranura Body) y de brasa (Glow).
    for k in range(8):
        a = 2 * math.pi * k / 8 + 0.2
        ring = Vector((math.cos(a), 0.0, math.sin(a)))
        inner = k % 2 == 1
        base = ring * (0.15 if inner else 0.20) + Vector((0, 0.10, 0))
        length = 0.30 if inner else 0.24
        cr.tube(b, [base, base + ring * 0.03 + Vector((0, length * 0.55, 0)), base - ring * 0.04 + Vector((0, length, 0))],
                lambda t: 0.075 * (1 - t) + 0.006, EMBER if inner else (lambda t: WISP if t < 0.5 else WISP_TIP),
                sides=6, samples=7)


def clips(_t):
    return {}
