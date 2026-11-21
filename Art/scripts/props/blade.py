"""La Hoja de Luz (SM_Blade).

Se construye directamente en los ejes del hueso `weapon_r`: origen en el centro de la empuñadura (donde la
cierra la mano), hoja a lo largo de +X, filos y guarda en ±Z (Z+ = filo que sigue a los nudillos) y caras
planas en ±Y. Metros aquí; se exporta en centímetros sin rotación, así se acopla a `weapon_r` sin desplazamiento.

Diseño propio: hoja recta de doble filo que se ensancha un poco antes de la punta (perfil de hoja vegetal),
con vaceo central; guarda en media luna abierta hacia la hoja con un disco en el centro que guarda una gema de
luz por cada cara; empuñadura con tira enrollada en espiral; pomo en forma de gota de llama.
Materiales: "Blade" (hoja y gemas, región 10, emisivo en el juego) y "Hilt" (empuñadura 11 y guarda 12).
"""

import math

import bmesh
import bpy
from mathutils import Matrix, Vector

import cage as cg
import common as c
import shapes as shp

GRIP_FROM, GRIP_TO = -0.085, 0.058
GUARD_X = 0.072
BLADE_FROM, BLADE_TIP = 0.080, 0.840


def _blade(b):
    # Perfil a lo largo: (x, semiancho, grosor del nervio).
    profile = [
        (BLADE_FROM, 0.021, 0.0060),
        (0.120, 0.0235, 0.0058),
        (0.300, 0.0215, 0.0054),
        (0.520, 0.0205, 0.0050),
        (0.660, 0.0228, 0.0048),
        (0.740, 0.0220, 0.0044),
        (0.790, 0.0165, 0.0036),
        (0.818, 0.0095, 0.0026),
        (0.832, 0.0040, 0.0016),
    ]
    xs = []
    for a, bb in zip(profile, profile[1:]):
        n = max(1, int(round((bb[0] - a[0]) / 0.04)))
        for k in range(n):
            xs.append(a[0] + (bb[0] - a[0]) * k / n)
    xs.append(profile[-1][0])
    # Sección: filo, bisel, vaceo central; se recorre la cara +Y y vuelve por la -Y.
    across = [(1.0, 0.0), (0.62, 0.62), (0.30, 0.95), (0.16, 0.70), (0.0, 0.62)]
    rings = []
    for x in xs:
        w, t = cg.sample_profile(profile, x)
        fuller = 1.0 if 0.10 < x < 0.56 else (0.0 if x > 0.60 or x < 0.09 else 0.5)
        pts = []
        half = []
        for zf, yf in across:
            yy = yf
            if zf < 0.2:
                yy = cg.lerp(0.95 - 0.12 * zf, yf, fuller)
            half.append((zf, yy))
        side_pos = half + [(-zf, yy) for zf, yy in reversed(half[:-1])]
        for zf, yf in side_pos:
            pts.append(Vector((x, yf * t, zf * w)))
        for zf, yf in reversed(side_pos[1:-1]):
            pts.append(Vector((x, -yf * t, zf * w)))
        rings.append([b.vert(q) for q in pts])
    cg.connect_rings(b, rings, lambda i, j: (c.BLADE, 1.0))
    cg.cap_fan(b, rings[-1], Vector((BLADE_TIP, 0, 0)), c.BLADE)
    cg.cap_fan(b, list(reversed(rings[0])), Vector((BLADE_FROM - 0.004, 0, 0)), c.BLADE)


def _tube(b, points, radii, region, sides=10, wrap=None, cap=True):
    pts = [Vector(p) for p in points]
    rings = []
    prev = None
    for i, p in enumerate(pts):
        a = pts[max(i - 1, 0)]
        bb = pts[min(i + 1, len(pts) - 1)]
        d = (bb - a).normalized()
        ax, ay = cg.frame_along(d, prev if prev is not None else Vector((0, 1, 0)))
        prev = ax
        r = radii[i]
        ring_pts = []
        for k in range(sides):
            ang = 2 * math.pi * k / sides
            rr = r * (wrap(i, ang) if wrap else 1.0)
            ring_pts.append(p + ax * (math.cos(ang) * rr) + ay * (math.sin(ang) * rr))
        rings.append([b.vert(q) for q in ring_pts])
    cg.connect_rings(b, rings, lambda i, j: (region, 1.0))
    if cap:
        cg.cap_fan(b, list(reversed(rings[0])), pts[0] - (pts[1] - pts[0]).normalized() * radii[0] * 0.3, region)
        cg.cap_fan(b, rings[-1], pts[-1] + (pts[-1] - pts[-2]).normalized() * radii[-1] * 0.3, region)
    return rings


def _hilt(b):
    # Empuñadura con una tira en espiral (relieve por geometría).
    n = 34
    xs = [GRIP_FROM + (GRIP_TO - GRIP_FROM) * k / (n - 1) for k in range(n)]
    radii = [0.0140 + 0.0012 * math.sin(math.pi * k / (n - 1)) for k in range(n)]
    wrap = lambda i, ang: 1.0 + 0.085 * max(0.0, math.cos(ang * 1 + xs[i] / 0.0095 * math.pi))
    _tube(b, [(x, 0, 0) for x in xs], radii, c.HILT, sides=14, wrap=wrap)
    # Virolas doradas en los extremos.
    for x in (GRIP_FROM - 0.004, GRIP_TO + 0.004):
        _tube(b, [(x - 0.005, 0, 0), (x, 0, 0), (x + 0.005, 0, 0)], [0.0158, 0.0172, 0.0158], c.GUARD, sides=14)
    # Pomo en gota de llama: bulbo redondo que termina en punta hacia atrás.
    px = GRIP_FROM - 0.010
    prof = [(0.000, 0.010), (-0.008, 0.019), (-0.020, 0.022), (-0.032, 0.018), (-0.044, 0.010), (-0.054, 0.004),
            (-0.060, 0.0012)]
    _tube(b, [(px + dx, 0, 0) for dx, _r in prof], [r for _dx, r in prof], c.GUARD, sides=14)
    shp.ellipsoid(b, (px - 0.021, 0.0, 0.0), (0.006, 0.0225, 0.006), c.BLADE)
    # Guarda en media luna: se curva hacia la hoja y acaba en puntas de llama.
    arc = []
    radii = []
    for k in range(-8, 9):
        u = k / 8
        z = 0.092 * u
        x = GUARD_X - 0.004 + 0.030 * abs(u) ** 1.8
        arc.append((x, 0.0, z))
        radii.append(0.0115 * (1 - 0.55 * abs(u) ** 1.3) + 0.002)
    radii[0] = radii[-1] = 0.0012
    _tube(b, arc, radii, c.GUARD, sides=12, wrap=lambda i, ang: 1.0 - 0.35 * abs(math.sin(ang)))
    # Disco central con una gema de luz por cada cara.
    shp.ellipsoid(b, (GUARD_X, 0.0, 0.0), (0.016, 0.0115, 0.026), c.GUARD, segs=16, rings=8)
    for sy in (1, -1):
        shp.ellipsoid(b, (GUARD_X + 0.001, 0.0100 * sy, 0.0), (0.0085, 0.0035, 0.0145), c.BLADE, segs=14, rings=6)


def build(name="SM_Blade"):
    """Devuelve el objeto de la Hoja en espacio de exportación (cm), con materiales Blade y Hilt."""
    b = c.Builder()
    _blade(b)
    _hilt(b)
    bmesh.ops.recalc_face_normals(b.bm, faces=b.bm.faces)
    obj = b.to_object(name)
    obj.data.transform(Matrix.Scale(c.EXPORT_SCALE, 4))
    blade_mat = bpy.data.materials.get("Blade") or bpy.data.materials.new("Blade")
    hilt_mat = bpy.data.materials.get("Hilt") or bpy.data.materials.new("Hilt")
    obj.data.materials.append(blade_mat)
    obj.data.materials.append(hilt_mat)
    regions = c.face_values(obj, c.REGION_ATTRIBUTE)
    for poly in obj.data.polygons:
        poly.material_index = 0 if regions[poly.index] == c.BLADE else 1
    return obj
