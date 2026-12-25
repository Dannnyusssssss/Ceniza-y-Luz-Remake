"""Cantería para las criaturas de piedra: bloques tallados con cantos vivos, grietas y musgo.

Los bloques son poliedros convexos biselados (la misma talla que las ruinas, `props/scenery_kit.py`). Medidas en metros
del espacio de diseño, como el resto de `creature`. Todo se construye con las regiones de `enemy_kit`: el bisel que
mira arriba va en la región clara (canto gastado) y la cara de abajo, en la oscura.

Normales: el enemigo que use estas piezas declara `STONE_NORMALS = True` y `enemy_kit.finish_mesh` da a cada cara
ancha su propia normal (el bisel absorbe el giro). Una piedra de pocas caras con las normales promediadas recibe luz
en caras que le dan la espalda al sol, y ahí la sombra propia dibuja un rayado.
"""

import math

import bmesh
import numpy as np
from mathutils import Matrix, Vector

import scenery_kit as sk
from enemy_kit import BELLY, BLUSH, BROW, TOP

MOSS = BLUSH          # región 12: ninguna criatura de piedra lleva rubor
CM = 100.0


def chisel(b, planes, center, region, axes=None, bevel=1.6, seed=0, edge=TOP, wear=0.8, under=BELLY, shade=1.0):
    """Poliedro convexo de `planes` [(normal, distancia en m)] con los cantos biselados (`bevel` en cm).

    `edge` = región del canto gastado (los biseles que miran arriba, con probabilidad `wear`); `under` = la de las
    caras que miran al suelo. Con None siguen la de la piedra.
    """
    r = np.random.RandomState(seed)
    ax = Matrix(axes).transposed() if axes is not None else Matrix.Identity(3)
    center = Vector(center)
    # Las aristas más cortas que el bisel lo anularían en toda la pieza: se funden antes.
    bm = sk.convex([(n, d * CM) for n, d in planes], weld=2.3 * bevel)
    res = bmesh.ops.bevel(bm, geom=bm.edges[:], offset=bevel, offset_type="OFFSET", segments=1, profile=0.5,
                          affect="EDGES", clamp_overlap=True)
    bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=0.12)
    bmesh.ops.dissolve_degenerate(bm, edges=bm.edges[:], dist=0.05)
    bm.normal_update()
    bevels = {f for f in res["faces"] if f.is_valid}
    verts = {v: b.vert(center + ax @ (v.co / CM)) for v in bm.verts}
    for f in bm.faces:
        up = (ax @ f.normal).z
        reg = region
        if f in bevels:
            if edge is not None and up > 0.15 and r.rand() < wear:
                reg = edge
        elif under is not None and up < -0.75:
            reg = under
        b.face([verts[v] for v in f.verts], reg, shade)
    bm.free()


def frame(direction, front=(0, -1, 0)):
    """Ejes (x, y, z) con z a lo largo de `direction` e -y lo más parecido posible a `front`."""
    z = Vector(direction).normalized()
    y = -(Vector(front) - z * Vector(front).dot(z)).normalized()
    return y.cross(z).normalized(), y, z


def block(b, center, size, region, seed=0, axes=None, chips=3, chip=0.2, lean=0.05, taper=0.0, **kw):
    """Sillar gastado de lados `size` (cm): seis caras apenas inclinadas y algunas esquinas saltadas."""
    r = np.random.RandomState(seed)
    planes = [(n, d / CM) for n, d in sk.block_planes(size, r, chips, chip, lean, taper)]
    chisel(b, planes, center, region, axes, seed=seed, **kw)


def boulder(b, center, radii, region, seed=0, axes=None, count=15, rough=0.12, extra=(), **kw):
    """Peña de caras amplias dentro del elipsoide `radii`; `extra` añade planos (una base plana, un corte)."""
    r = np.random.RandomState(seed)
    chisel(b, sk.rock_planes(radii, r, count, 0.90, rough) + list(extra), center, region, axes, seed=seed, **kw)


def limb(b, p0, p1, r0, r1, region, t0=0.0, t1=1.0, seed=0, sides=7, chips=2, turn=0.0, **kw):
    """Tambor tallado entre dos puntos del eje de un miembro (`t0`-`t1` = tramo que ocupa)."""
    r = np.random.RandomState(seed)
    p0, p1 = Vector(p0), Vector(p1)
    axes = frame(p1 - p0)
    length = (p1 - p0).length
    c0, c1 = t0 * length, t1 * length
    mid = 0.5 * (c0 + c1)
    slope = (r1 - r0) / length
    rm = r0 + slope * mid
    planes = []
    for k in range(sides):
        a = 2 * math.pi * (k + r.uniform(-0.16, 0.16)) / sides + turn
        n = Vector((math.cos(a), math.sin(a), -slope)).normalized()
        planes.append((tuple(n), rm * math.cos(math.atan(slope)) * r.uniform(0.92, 1.0)))
    half = 0.5 * (c1 - c0)
    for s in (-1, 1):
        planes.append((tuple(Vector((r.uniform(-0.08, 0.08), r.uniform(-0.08, 0.08), s)).normalized()), half))
    for _ in range(chips):
        a = r.uniform(0, 2 * math.pi)
        s = -1 if r.rand() < 0.5 else 1
        n = Vector((math.cos(a), math.sin(a), s * r.uniform(0.6, 1.0))).normalized()
        planes.append((tuple(n), (math.hypot(n.x, n.y) * rm + abs(n.z) * half) * r.uniform(0.86, 0.92)))
    chisel(b, planes, p0 + axes[2] * mid, region, axes, seed=seed, **kw)


def shell_planes(profile, ry, z0, z1, angles, levels, inset=0.0):
    """Planos tangentes a un cuerpo de revolución (perfil [(z, r)], sección aplastada `ry` en Y) entre dos alturas."""
    zs, rs = [p[0] for p in profile], [p[1] for p in profile]

    def radius(z):
        return float(np.interp(z, zs, rs))

    planes = []
    for i in range(levels):
        z = z0 + (z1 - z0) * (i + 0.5) / levels
        dr = (radius(z + 0.05) - radius(z - 0.05)) / 0.1
        for k, deg in enumerate(angles):
            a = math.radians(deg + (7 if i % 2 else -7))
            p = Vector((math.cos(a) * radius(z), math.sin(a) * radius(z) * ry, z))
            n = Vector((math.cos(a), math.sin(a) / ry, -dr)).normalized()
            planes.append((tuple(n), n.dot(p) - inset))
    return planes


def crack(b, hits, width=0.014, region=BROW, lift=0.0022, taper=True):
    """Grieta: cinta oscura apoyada en la superficie. `hits` = [(punto, normal)] de `creature.Surface`."""
    n = len(hits)
    rows = []
    for i, (p, no) in enumerate(hits):
        t = hits[min(i + 1, n - 1)][0] - hits[max(i - 1, 0)][0]
        side = t.cross(no).normalized()
        s = i / (n - 1)
        w = 0.5 * width * (max(0.12, math.sin(math.pi * min(1.0, 0.25 + 0.75 * s))) if taper else 1.0)
        rows.append([b.vert(p - side * w - no * 0.002), b.vert(p + no * lift), b.vert(p + side * w - no * 0.002)])
    for r0, r1 in zip(rows, rows[1:]):
        for k in range(2):
            b.face((r0[k], r0[k + 1], r1[k + 1], r1[k]), region)


def crack_path(surf, points, direction, seed=0, steps=3, jag=0.012):
    """Quiebra una línea de puntos y la proyecta (rayos en `direction`) sobre la piedra."""
    r = np.random.RandomState(seed)
    d = Vector(direction).normalized()
    pts = [Vector(p) for p in points]
    line = [pts[0]]
    for a, c in zip(pts, pts[1:]):
        for k in range(1, steps + 1):
            q = a.lerp(c, k / steps)
            if k < steps:
                q = q + Vector(r.uniform(-jag, jag, 3))
            line.append(q)
    return [surf.cast(q - d * 2.0, d) for q in line]


def moss(b, surf, center, radius, thick=0.022, seed=0, spokes=12, drop=0.10, lobes=0.24, above=0.5):
    """Mata de musgo que se amolda a la piedra vista desde arriba: el borde se hunde en ella y cuelga un poco.

    `above` = desde qué altura sobre `center` se mira hacia abajo (lo que queda más arriba no cuenta).
    """
    r = np.random.RandomState(seed)
    rx, ry = (radius, radius) if not isinstance(radius, (tuple, list)) else radius
    phase = r.uniform(0, 2 * math.pi, 3)
    down = Vector((0, 0, -1))
    c = Vector(center)

    def ground(x, y):
        hit = surf.bvh.ray_cast(Vector((x, y, c.z + above)), down)
        return hit[0].z if hit[0] is not None else -9.0

    z0 = ground(c.x, c.y)
    top = b.vert((c.x, c.y, z0 + thick))
    rings = []
    reach = []
    for j in range(spokes):
        a = 2 * math.pi * j / spokes
        k = 1.0 + lobes * (0.6 * math.sin(2 * a + phase[0]) + 0.5 * math.sin(3 * a + phase[1])
                           + 0.5 * math.sin(5 * a + phase[2]))
        while k > 0.2 and abs(ground(c.x + math.cos(a) * rx * k, c.y + math.sin(a) * ry * k) - z0) > drop:
            k -= 0.06
        reach.append(k)
    for frac, lift in ((0.55, 0.92), (0.88, 0.55), (1.0, -0.35)):
        ring = []
        for j in range(spokes):
            a = 2 * math.pi * j / spokes
            x, y = c.x + math.cos(a) * rx * reach[j] * frac, c.y + math.sin(a) * ry * reach[j] * frac
            z = ground(x, y)
            ring.append(b.vert((x, y, (z if z > -5 else z0) + thick * lift)))
        rings.append(ring)
    for j in range(spokes):
        j2 = (j + 1) % spokes
        b.face((top, rings[0][j], rings[0][j2]), MOSS)
        for r0, r1 in zip(rings, rings[1:]):
            b.face((r0[j], r1[j], r1[j2], r0[j2]), MOSS)
