"""Primitivas pequeñas compartidas: bandas que abrazan un contorno y elipsoides (gemas, broches, botones)."""

import math

from mathutils import Vector

import common as c


def tube_band(b, loop, axis, height, thickness, region, weights_fn, offset=0.0, sides=6, shade=1.0):
    """Banda cerrada (sección elíptica) que abraza un contorno: ribetes, puños y cinturones."""
    axis = Vector(axis).normalized()
    center = sum(loop, Vector()) / len(loop)
    sections = []
    for p in loop:
        r = p - center
        r = (r - axis * r.dot(axis)).normalized()
        sec = []
        for k in range(sides):
            a = 2 * math.pi * k / sides
            q = p + r * (offset + thickness * (0.5 + 0.5 * math.cos(a))) + axis * (height * 0.5 * math.sin(a))
            sec.append(b.vert(q, weights_fn(p)))
        sections.append(sec)
    n = len(loop)
    faces = []
    for i in range(n):
        a, bb = sections[i], sections[(i + 1) % n]
        for k in range(sides):
            k2 = (k + 1) % sides
            faces.append(b.face((a[k], a[k2], bb[k2], bb[k]), region, shade))
    return faces


def ellipsoid(b, center, radii, region, weights=None, frame=None, rings=6, segs=10, shade=1.0):
    """Elipsoide pequeño (gemas, botones)."""
    center = Vector(center)
    ax, ay, az = frame or (Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1)))
    top = b.vert(center + az * radii[2], weights)
    bottom = b.vert(center - az * radii[2], weights)
    grid = []
    for i in range(1, rings):
        el = math.pi * i / rings - math.pi / 2
        row = []
        for j in range(segs):
            a = 2 * math.pi * j / segs
            q = center + ax * (math.cos(el) * math.cos(a) * radii[0]) + ay * (math.cos(el) * math.sin(a) * radii[1]) + az * (math.sin(el) * radii[2])
            row.append(b.vert(q, weights))
        grid.append(row)
    faces = []
    for j in range(segs):
        j2 = (j + 1) % segs
        faces.append(b.face((bottom, grid[0][j2], grid[0][j]), region, shade))
        faces.append(b.face((grid[-1][j], grid[-1][j2], top), region, shade))
    for r0, r1 in zip(grid, grid[1:]):
        for j in range(segs):
            j2 = (j + 1) % segs
            faces.append(b.face((r0[j], r0[j2], r1[j2], r1[j]), region, shade))
    return faces
