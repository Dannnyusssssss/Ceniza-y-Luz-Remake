"""Muñeco de práctica (SM_Dummy): malla fija, unos 190 cm, frente en +X al exportar, origen en el suelo en el
centro del poste (el juego lo balancea desde ahí).

Diseño propio: poste de madera sobre una base de cuatro patas con tacos, saco de paja atado con dos cuerdas y
con una diana pintada delante, travesaño de brazos con manojos de paja atados en las puntas, cabeza de saco
con un cuello de cuerda y puntas de paja que asoman arriba y bajo el saco.
Una sola ranura ("Body"); la región va en el canal R del color de vértice como en el resto de modelos, pero el
significado de cada región es propio del muñeco (tabla REGIONS; los colores los pone su material en el motor).
"""

import math

import bmesh
from mathutils import Vector

import cage as cg
import common as c
import shapes as shp

# Región -> parte del muñeco (y color sugerido para su material).
REGIONS = {
    c.OUTFIT: ("Paja", "#e3c27a"),
    c.OUTFIT_DARK: ("Paja oscura", "#c39a52"),
    c.BOOTS: ("Cuerda", "#7b4e2f"),
    c.HILT: ("Madera", "#8a5a3b"),
    c.PANTS: ("Madera oscura", "#6b4430"),
    c.CLOTH: ("Diana (rojo)", "#c8553d"),
    c.ACCENT: ("Diana (claro)", "#f3e6c8"),
}
MATERIALS = ("Body",)
BODY_C = Vector((0.0, 0.0, 1.06))
BODY_R = Vector((0.27, 0.215, 0.40))


def _tube(b, points, radii, region, sides=10, cap=True, shade=1.0):
    pts = [Vector(p) for p in points]
    rings = []
    for i, p in enumerate(pts):
        if i == 0:
            d = pts[1] - pts[0]
        elif i == len(pts) - 1:
            d = pts[-1] - pts[-2]
        else:
            d = pts[i + 1] - pts[i - 1]
        hint = Vector((0, 0, 1)) if abs(d.normalized().z) < 0.9 else Vector((1, 0, 0))
        ax, ay = cg.frame_along(d, hint)
        rings.append([b.vert(q) for q in cg.ring(p, ax, ay, radii[i], radii[i], sides)])
    cg.connect_rings(b, rings, lambda i, j: (region, shade))
    if cap:
        cg.cap_fan(b, rings[-1], pts[-1] + (pts[-1] - pts[-2]).normalized() * radii[-1] * 0.25, region, shade)
        cg.cap_fan(b, list(reversed(rings[0])), pts[0] - (pts[1] - pts[0]).normalized() * radii[0] * 0.25, region, shade)


def _tufts(b, center, radius, direction, count, length, region, seed=0.0):
    """Puntas de paja (conos de 4 lados) en corona."""
    for i in range(count):
        a = 2 * math.pi * i / count + seed + 0.25 * (i % 2)
        out = Vector((math.cos(a), math.sin(a), 0.0))
        base = Vector(center) + out * radius
        ln = length * (0.75 + 0.35 * ((i * 7) % 3) / 2)
        tip = base + (out * 0.45 + Vector(direction)).normalized() * ln
        d = (tip - base).normalized()
        ax, ay = cg.frame_along(d, Vector((0, 0, 1)) if abs(d.z) < 0.9 else Vector((1, 0, 0)))
        ring = [b.vert(q) for q in cg.ring(base, ax, ay, 0.016, 0.010, 4)]
        top = b.vert(tip)
        for k in range(4):
            b.face((ring[k], ring[(k + 1) % 4], top), region)
        b.face(list(reversed(ring)), region)


def _sack(b):
    """Saco de paja: anillos de elipsoide algo abultados, con costuras más oscuras abajo."""
    rings = []
    rows = 14
    segs = 24
    for i in range(1, rows):
        el = math.pi * i / rows - math.pi / 2
        z = BODY_C.z + math.sin(el) * BODY_R.z
        r = math.cos(el)
        pts = []
        for j in range(segs):
            a = 2 * math.pi * j / segs
            lump = 1.0 + 0.035 * math.sin(3 * a + i * 0.9) * r
            pts.append(Vector((math.cos(a) * BODY_R.x * r * lump, math.sin(a) * BODY_R.y * r * lump, z)))
        rings.append([b.vert(q) for q in pts])

    def region(i, j):
        if i <= 2:
            return c.OUTFIT_DARK, 1.0
        return (c.OUTFIT_DARK if j % 6 == 0 else c.OUTFIT), 1.0

    cg.connect_rings(b, rings, region)
    cg.cap_fan(b, rings[-1], BODY_C + Vector((0, 0, BODY_R.z)), c.OUTFIT)
    cg.cap_fan(b, list(reversed(rings[0])), BODY_C - Vector((0, 0, BODY_R.z)), c.OUTFIT_DARK)


def sack_point(x, z, offset):
    """Punto sobre la cara delantera (-Y) del saco, separado `offset` hacia fuera."""
    k = 1 - (x / BODY_R.x) ** 2 - ((z - BODY_C.z) / BODY_R.z) ** 2
    y = -BODY_R.y * math.sqrt(max(k, 0.0))
    p = Vector((x, y, z))
    n = Vector((x / BODY_R.x ** 2, y / BODY_R.y ** 2, (z - BODY_C.z) / BODY_R.z ** 2)).normalized()
    return p + n * offset


def _target(b):
    """Diana sobre el pecho, curvada con el saco: anillos alternos rojo / claro."""
    zc = 1.10
    radii = [0.0, 0.035, 0.075, 0.115, 0.150]
    regions = [c.CLOTH, c.ACCENT, c.CLOTH, c.ACCENT]
    segs = 24
    center = b.vert(sack_point(0.0, zc, 0.012))
    loops = []
    for r in radii[1:]:
        loops.append([b.vert(sack_point(math.cos(2 * math.pi * k / segs) * r, zc + math.sin(2 * math.pi * k / segs) * r,
                                        0.012)) for k in range(segs)])
    for k in range(segs):
        k2 = (k + 1) % segs
        b.face((center, loops[0][k], loops[0][k2]), regions[0])
        for li, (la, lb) in enumerate(zip(loops, loops[1:])):
            b.face((la[k], lb[k], lb[k2], la[k2]), regions[li + 1])
    # Canto: baja hasta el saco para que no se vea hueco de lado.
    outer = loops[-1]
    inner = [b.vert(sack_point(math.cos(2 * math.pi * k / segs) * radii[-1], zc + math.sin(2 * math.pi * k / segs) * radii[-1],
                               -0.004)) for k in range(segs)]
    for k in range(segs):
        k2 = (k + 1) % segs
        b.face((outer[k2], outer[k], inner[k], inner[k2]), c.ACCENT, 0.85)


def build(name="SM_Dummy"):
    b = c.Builder()
    # Poste y base de cuatro patas con tacos.
    _tube(b, [(0, 0, 0.02), (0, 0, 0.80), (0, 0, 1.62)], [0.058, 0.054, 0.050], c.HILT, sides=10)
    for i in range(4):
        a = math.pi / 4 + i * math.pi / 2
        d = Vector((math.cos(a), math.sin(a), 0.0))
        _tube(b, [d * 0.04 + Vector((0, 0, 0.13)), d * 0.20 + Vector((0, 0, 0.055)), d * 0.34 + Vector((0, 0, 0.035))],
              [0.040, 0.036, 0.032], c.PANTS, sides=6)
        shp.ellipsoid(b, d * 0.35 + Vector((0, 0, 0.030)), (0.045, 0.045, 0.030), c.PANTS, rings=4, segs=8)
    shp.tube_band(b, [Vector((math.cos(a) * 0.060, math.sin(a) * 0.060, 0.15)) for a in
                      (2 * math.pi * k / 12 for k in range(12))], (0, 0, 1), 0.04, 0.012, c.PANTS, lambda q: None)
    # Saco de paja, cuerdas y diana.
    _sack(b)
    for z in (0.84, 1.30):
        k = math.sqrt(max(1 - ((z - BODY_C.z) / BODY_R.z) ** 2, 0.0))
        loop = [Vector((math.cos(a) * BODY_R.x * k * 0.99, math.sin(a) * BODY_R.y * k * 0.99, z))
                for a in (2 * math.pi * j / 24 for j in range(24))]
        shp.tube_band(b, loop, (0, 0, 1), 0.026, 0.016, c.BOOTS, lambda q: None, sides=6)
    _tufts(b, (0, 0, 0.70), 0.15, (0, 0, -1), 10, 0.11, c.OUTFIT_DARK, seed=0.2)
    # Travesaño de brazos con manojos de paja atados.
    _tube(b, [(-0.58, 0.0, 1.235), (0.0, 0.0, 1.255), (0.58, 0.0, 1.235)], [0.042, 0.046, 0.042], c.HILT, sides=8)
    for sx in (1, -1):
        hand = Vector((0.60 * sx, 0.0, 1.235))
        shp.ellipsoid(b, hand, (0.080, 0.068, 0.074), c.OUTFIT, rings=6, segs=12)
        loop = [Vector((0.53 * sx, math.cos(a) * 0.058, 1.235 + math.sin(a) * 0.058)) for a in
                (2 * math.pi * k / 12 for k in range(12))]
        shp.tube_band(b, loop, (1, 0, 0), 0.022, 0.012, c.BOOTS, lambda q: None, sides=6)
        _tufts_x(b, hand + Vector((0.06 * sx, 0, 0)), sx)
    # Cabeza de saco, cuello de cuerda y puntas de paja arriba.
    shp.ellipsoid(b, (0.0, 0.0, 1.680), (0.150, 0.140, 0.165), c.OUTFIT, rings=10, segs=16)
    shp.tube_band(b, [Vector((math.cos(a) * 0.072, math.sin(a) * 0.070, 1.525)) for a in
                      (2 * math.pi * k / 14 for k in range(14))], (0, 0, 1), 0.030, 0.016, c.BOOTS, lambda q: None,
                  sides=6)
    _tufts(b, (0.0, 0.0, 1.825), 0.045, (0, 0.1, 1), 7, 0.085, c.OUTFIT_DARK, seed=0.5)
    bmesh.ops.recalc_face_normals(b.bm, faces=b.bm.faces)
    _target(b)  # orientada a mano (lámina abierta)
    obj = b.to_object(name)
    c.ensure_attributes(obj)
    mat = __import__("bpy").data.materials.get("Body") or __import__("bpy").data.materials.new("Body")
    obj.data.materials.append(mat)
    c.transform_to_export(obj)
    c.unwrap_faces(obj, material_index=0)
    return obj


def _tufts_x(b, center, sx):
    """Puntas de paja que salen del manojo de la mano hacia fuera (eje X)."""
    for i in range(7):
        a = 2 * math.pi * i / 7
        base = center + Vector((0.0, math.cos(a) * 0.035, math.sin(a) * 0.035))
        tip = base + Vector((0.07 * sx, math.cos(a) * 0.03, math.sin(a) * 0.03))
        d = (tip - base).normalized()
        ax, ay = cg.frame_along(d, Vector((0, 0, 1)))
        ring = [b.vert(q) for q in cg.ring(base, ax, ay, 0.014, 0.009, 4)]
        top = b.vert(tip)
        for k in range(4):
            b.face((ring[k], ring[(k + 1) % 4], top), c.OUTFIT_DARK)
        b.face(list(reversed(ring)), c.OUTFIT_DARK)
