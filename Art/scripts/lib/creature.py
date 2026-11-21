"""Piezas para las criaturas de la Bruma: cuerpos de revolución, tubos curvos con punta, ojos con brillo y
puntos sobre la superficie (por rayo). Espacio de diseño de `common` (m, Z arriba, la criatura mira a -Y).

Todo se construye sobre un `common.Builder`: cada cara lleva región y tono como en el resto de modelos.
"""

import math

import bmesh
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

import cage as cg
import shapes as shp


def catmull(points, samples):
    """Curva Catmull-Rom que pasa por `points`, muestreada en `samples` puntos (extremos incluidos)."""
    pts = [Vector(p) for p in points]
    if len(pts) == 2:
        return [pts[0].lerp(pts[1], i / (samples - 1)) for i in range(samples)]
    ext = [pts[0] * 2 - pts[1]] + pts + [pts[-1] * 2 - pts[-2]]
    segs = len(pts) - 1
    out = []
    for i in range(samples):
        t = i / (samples - 1) * segs
        k = min(int(t), segs - 1)
        u = t - k
        p0, p1, p2, p3 = ext[k], ext[k + 1], ext[k + 2], ext[k + 3]
        out.append(0.5 * ((2 * p1) + (-p0 + p2) * u + (2 * p0 - 5 * p1 + 4 * p2 - p3) * u * u
                          + (-p0 + 3 * p1 - 3 * p2 + p3) * u * u * u))
    return out


def _value(spec, t):
    """`spec` puede ser un número, un par (inicio, fin) o una función de t en [0, 1]."""
    if callable(spec):
        return spec(t)
    if isinstance(spec, (tuple, list)):
        return spec[0] + (spec[1] - spec[0]) * t
    return spec


def revolve(b, profile, region_fn, segs=32, rows=28, ry_scale=1.0, matrix=None, radial=None):
    """Cuerpo de revolución cerrado alrededor del eje Z local.

    `profile`: [(z, r)] de un polo al otro (el primero y el último con r = 0); z no tiene por qué crecer
    (sirve para campanas con el fondo hundido). `region_fn(s, z, angle)` -> (región, tono), con s en [0, 1] a lo
    largo del perfil. `radial(angle, s)` multiplica el radio (lóbulos, festones). `matrix` coloca la pieza.
    """
    pts = catmull([(z, r, 0.0) for z, r in profile], rows)
    mat = matrix or Matrix.Identity(4)
    n = len(pts)
    rings = []
    for i in range(1, n - 1):
        z, r = pts[i].x, max(pts[i].y, 0.002)
        s = i / (n - 1)
        ring = []
        for j in range(segs):
            a = 2 * math.pi * j / segs
            k = radial(a, s) if radial else 1.0
            ring.append(b.vert(mat @ Vector((math.cos(a) * r * k, math.sin(a) * r * k * ry_scale, z))))
        rings.append(ring)

    def region(i, j):
        s = (i + 1.5) / (n - 1)
        z = 0.5 * (pts[i + 1].x + pts[i + 2].x)
        return region_fn(s, z, 2 * math.pi * (j + 0.5) / segs)

    cg.connect_rings(b, rings, region)
    reg0, sh0 = region_fn(0.0, pts[0].x, 0.0)
    reg1, sh1 = region_fn(1.0, pts[-1].x, 0.0)
    cg.cap_fan(b, list(reversed(rings[0])), mat @ Vector((0, 0, pts[0].x)), reg0, sh0)
    cg.cap_fan(b, rings[-1], mat @ Vector((0, 0, pts[-1].x)), reg1, sh1)
    return rings


def _frames(pts):
    """Tangentes y ejes de sección por transporte paralelo (el tubo no se retuerce)."""
    n = len(pts)
    tangents = []
    for i in range(n):
        d = pts[min(i + 1, n - 1)] - pts[max(i - 1, 0)]
        tangents.append(d.normalized())
    t0 = tangents[0]
    x, _ = cg.frame_along(t0, Vector((0, 0, 1)) if abs(t0.z) < 0.9 else Vector((1, 0, 0)))
    frames = []
    for i, t in enumerate(tangents):
        if i > 0:
            x = tangents[i - 1].rotation_difference(t) @ x
            x = (x - t * x.dot(t)).normalized()
        frames.append((x, t.cross(x).normalized()))
    return tangents, frames


def tube(b, points, radius, region, sides=10, samples=14, flat=1.0, cap_start=True, shade=1.0, tip=1.5):
    """Tubo suave por los puntos dados; `radius` y `region` como en `_value` (región: número o función de t).

    Termina en punta (abanico) para mechones, cuernos y zarcillos; `tip` alarga esa punta (x radio final).
    """
    pts = catmull(points, samples)
    tangents, frames = _frames(pts)
    n = len(pts)
    rings = []
    radii = []
    for i, p in enumerate(pts):
        r = max(_value(radius, i / (n - 1)), 0.0015)
        radii.append(r)
        x, y = frames[i]
        rings.append([b.vert(q) for q in cg.ring(p, x, y, r, r * flat, sides)])

    def reg(t):
        return region(t) if callable(region) else region

    cg.connect_rings(b, rings, lambda i, j: (reg((i + 0.5) / (n - 1)), shade))
    cg.cap_fan(b, rings[-1], pts[-1] + tangents[-1] * (radii[-1] * tip + 0.002), reg(1.0), shade)
    if cap_start:
        cg.cap_fan(b, list(reversed(rings[0])), pts[0] - tangents[0] * radii[0] * 0.6, reg(0.0), shade)
    return pts


class Surface:
    """Puntos sobre una malla ya construida (rayos contra una copia fija de la malla en ese momento)."""

    def __init__(self, b):
        b.bm.normal_update()
        bmesh.ops.recalc_face_normals(b.bm, faces=b.bm.faces)
        self.bvh = BVHTree.FromBMesh(b.bm)

    def cast(self, origin, direction):
        d = Vector(direction).normalized()
        loc, nor, _idx, _dist = self.bvh.ray_cast(Vector(origin), d)
        if loc is None:
            raise RuntimeError(f"El rayo desde {tuple(origin)} no toca la superficie")
        nor = nor.normalized()
        if nor.dot(d) > 0:
            nor = -nor
        return loc, nor

    def front(self, x, z, offset=0.0):
        """Punto de la cara delantera (-Y) a la altura z y desplazamiento lateral x."""
        loc, nor = self.cast((x, -5.0, z), (0, 1, 0))
        return loc + nor * offset, nor

    def toward(self, origin, target, offset=0.0):
        loc, nor = self.cast(origin, Vector(target) - Vector(origin))
        return loc + nor * offset, nor


def eye_frame(normal, up=(0, 0, 1)):
    n = Vector(normal).normalized()
    side = Vector(up).cross(n).normalized()
    return side, n.cross(side).normalized(), n


def eye(b, point, normal, size, glow, pupil, glint, slit=False, look=(0.0, 0.0), sink=0.35, segs=18):
    """Ojo de luz: lente que brilla (región `glow`), pupila oscura y un brillo blanco arriba a la izquierda."""
    w, h, d = size
    side, upt, n = eye_frame(normal)
    center = Vector(point) - n * d * sink
    shp.ellipsoid(b, center, (w, h, d), glow, frame=(side, upt, n), rings=10, segs=segs)
    pw, ph = (w * 0.20, h * 0.74) if slit else (w * 0.50, h * 0.62)
    pc = center + n * d * 0.78 + side * look[0] + upt * look[1]
    shp.ellipsoid(b, pc, (pw, ph, d * 0.30), pupil, frame=(side, upt, n), rings=6, segs=12)
    gc = center + n * d * 1.02 - side * w * 0.30 + upt * h * 0.38
    shp.ellipsoid(b, gc, (w * 0.17, h * 0.15, d * 0.22), glint, frame=(side, upt, n), rings=4, segs=8)
    return center


def brows(b, surf, strokes, region, radius=0.013, lift=0.008):
    """Cejas sobre la cara delantera: cada trazo es [(x, z), ...] (extremo interior más bajo = ceño travieso)."""
    for pts in strokes:
        tube(b, [surf.front(x, z, lift)[0] for x, z in pts], (radius, radius * 0.8), region, sides=6, samples=8,
             flat=0.6)


def mouth(b, surf, pts, region, fangs=(), fang_region=None, radius=0.009, fang=(0.010, 0.022)):
    """Boca en línea sobre la cara delantera, con colmillitos opcionales que cuelgan."""
    tube(b, [surf.front(x, z, 0.004)[0] for x, z in pts], radius, region, sides=6, samples=10)
    for x, z in fangs:
        p, n = surf.front(x, z, 0.004)
        tube(b, [p + Vector((0, 0, 0.004)), p + Vector((0, 0, -fang[1])) + n * 0.004], (fang[0], 0.002),
             fang_region, sides=5, samples=3)


def rock(b, center, radii, region, seed=0, frame=None, rings=5, segs=8, rough=0.16):
    """Piedra: elipsoide de pocas caras con bultos deterministas (placas de roca, nudillos)."""
    center = Vector(center)
    ax, ay, az = frame or (Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1)))

    def bump(i, j):
        h = math.sin(seed * 12.9898 + i * 78.233 + j * 37.719) * 43758.5453
        return 1.0 + rough * ((h - math.floor(h)) - 0.5) * 2

    top = b.vert(center + az * radii[2] * bump(99, 0))
    bottom = b.vert(center - az * radii[2] * bump(98, 0))
    grid = []
    for i in range(1, rings):
        el = math.pi * i / rings - math.pi / 2
        row = []
        for j in range(segs):
            a = 2 * math.pi * j / segs
            k = bump(i, j)
            row.append(b.vert(center + ax * (math.cos(el) * math.cos(a) * radii[0] * k)
                              + ay * (math.cos(el) * math.sin(a) * radii[1] * k) + az * (math.sin(el) * radii[2] * k)))
        grid.append(row)
    for j in range(segs):
        j2 = (j + 1) % segs
        b.face((bottom, grid[0][j2], grid[0][j]), region)
        b.face((grid[-1][j], grid[-1][j2], top), region)
    for r0, r1 in zip(grid, grid[1:]):
        for j in range(segs):
            j2 = (j + 1) % segs
            b.face((r0[j], r0[j2], r1[j2]), region)
            b.face((r0[j], r1[j2], r1[j]), region)


def disc(b, center, radius, region, segs=32):
    """Disco plano horizontal (sombra de contacto en las vistas previas)."""
    center = Vector(center)
    ring = [b.vert(center + Vector((math.cos(2 * math.pi * k / segs) * radius[0],
                                    math.sin(2 * math.pi * k / segs) * radius[1], 0.0))) for k in range(segs)]
    cg.cap_fan(b, ring, center, region)
