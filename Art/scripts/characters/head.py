"""Cabeza de los gemelos (anillos horizontales con perfil anime) y la zona de la cara con textura.

La cara es parte de la misma malla: sus caras llevan el material "Face" y una UV plana frontal que apunta a
la celda 0 del atlas de expresiones (el juego desplaza U en 1/4 para cambiar de expresión).
"""

import math

import bmesh
import bpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree

import cage as cg
import common as c
import facepaint

N_HEAD = 32
# Perfil: (z, semiancho, y de la cara (delante), y de la nuca (detrás), exponente delante, exponente detrás).
HEAD_PROFILE = [
    (1.432, 0.016, -0.044, -0.030, 2.0, 2.0),
    (1.438, 0.030, -0.052, -0.014, 2.1, 2.0),
    (1.449, 0.047, -0.060, 0.010, 2.3, 2.0),
    (1.465, 0.062, -0.066, 0.036, 2.5, 2.0),
    (1.484, 0.073, -0.070, 0.062, 2.7, 2.1),
    (1.506, 0.081, -0.073, 0.086, 2.9, 2.2),
    (1.530, 0.086, -0.075, 0.101, 3.0, 2.3),
    (1.557, 0.088, -0.074, 0.110, 2.9, 2.3),
    (1.587, 0.089, -0.070, 0.113, 2.6, 2.3),
    (1.616, 0.086, -0.061, 0.109, 2.4, 2.2),
    (1.642, 0.078, -0.047, 0.097, 2.2, 2.1),
    (1.661, 0.062, -0.028, 0.077, 2.0, 2.0),
    (1.673, 0.036, -0.008, 0.047, 2.0, 2.0),
]
HEAD_TOP = Vector((0.0, 0.020, 1.678))
HEAD_BOTTOM = Vector((0.0, -0.038, 1.429))
# Elipsoide para las normales de la cara (sombreado limpio por bandas).
NORMAL_CENTER = Vector((0.0, 0.030, 1.552))
NORMAL_RADII = Vector((0.090, 0.105, 0.120))


# Cabeza y pelo se construyen en este tamaño y luego se agrandan juntos (cabeza más grande, estilo juvenil):
# escala alrededor de la base del cráneo y un pequeño descenso para que la altura total no pase de 170 cm.
HEAD_SCALE = 1.07
HEAD_PIVOT = Vector((0.0, 0.020, 1.440))
HEAD_DROP = 0.012


def head_matrix():
    from mathutils import Matrix

    return (Matrix.Translation((0.0, 0.0, -HEAD_DROP)) @ Matrix.Translation(HEAD_PIVOT)
            @ Matrix.Scale(HEAD_SCALE, 4) @ Matrix.Translation(-HEAD_PIVOT))


def head_point(z, angle, row):
    _z, hw, fy, by, ef, eb = row
    cy = (fy + by) / 2
    ry_f, ry_b = cy - fy, by - cy
    cos_a, sin_a = math.cos(angle), math.sin(angle)
    e = ef if sin_a < 0 else eb
    ex = 2.0 / e
    x = math.copysign(abs(cos_a) ** ex, cos_a) * hw
    y = math.copysign(abs(sin_a) ** ex, sin_a) * (ry_b if sin_a >= 0 else ry_f)
    p = Vector((x, cy + y, z))
    if sin_a < 0:
        # Nariz: un relieve pequeño que se lea de perfil.
        bump = math.exp(-((p.x / 0.0075) ** 2 + ((p.z - 1.501) / 0.011) ** 2))
        p.y -= 0.0045 * bump
    return p


def build_head(name="head"):
    b = c.Builder()
    rings = []
    for row in HEAD_PROFILE:
        pts = [head_point(row[0], 2 * math.pi * j / N_HEAD, row) for j in range(N_HEAD)]
        rings.append([b.vert(q, {"head": 1.0}) for q in pts])
    cg.connect_rings(b, rings, lambda i, j: (c.SKIN, 1.0))
    cg.cap_fan(b, rings[-1], HEAD_TOP, c.SKIN, weights={"head": 1.0})
    cg.cap_fan(b, list(reversed(rings[0])), HEAD_BOTTOM, c.SKIN, weights={"head": 1.0})
    bmesh.ops.recalc_face_normals(b.bm, faces=b.bm.faces)
    obj = b.to_object(name)
    c.subdivide(obj, 1)
    return obj


def is_face_poly(center):
    (x0, x1), (z0, z1) = facepaint.FACE_RANGE
    return center.y < -0.025 and abs(center.x) < x1 - 0.004 and z0 + 0.004 < center.z < z1 - 0.004


def assign_face(obj, face_material_index, cells=facepaint.CELLS):
    """Pone el material de la cara y la UV plana (celda 0) en las caras frontales de la cabeza."""
    (x0, x1), (z0, z1) = facepaint.FACE_RANGE
    mesh = obj.data
    uv = mesh.uv_layers.get(c.UV_NAME) or mesh.uv_layers.new(name=c.UV_NAME)
    for poly in mesh.polygons:
        if is_face_poly(poly.center):
            poly.material_index = face_material_index
            for li in poly.loop_indices:
                co = mesh.vertices[mesh.loops[li].vertex_index].co
                uv.data[li].uv = ((co.x - x0) / (x1 - x0) / cells, (co.z - z0) / (z1 - z0))


def face_normal_for(co):
    """Normal del elipsoide de la cara para un punto (espacio de diseño)."""
    d = Vector(co) - NORMAL_CENTER
    n = Vector((d.x / NORMAL_RADII.x ** 2, d.y / NORMAL_RADII.y ** 2, d.z / NORMAL_RADII.z ** 2))
    return n.normalized()


class HeadSurface:
    """Consultas sobre la superficie de la cabeza (para colocar el pelo)."""

    CENTER = Vector((0.0, 0.020, 1.566))

    def __init__(self, head):
        self.tree = BVHTree.FromObject(head, bpy.context.evaluated_depsgraph_get())

    def along(self, direction, margin=0.0):
        d = Vector(direction).normalized()
        hit, _n, _i, _dist = self.tree.ray_cast(self.CENTER + d * 0.4, -d)
        if hit is None:
            hit = self.CENTER + d * 0.095
        return hit + d * margin

    def at(self, azimuth, elevation, margin=0.0):
        """Ángulos en radianes: acimut desde la nuca (+Y) hacia su izquierda (+X); elevación desde el ecuador."""
        d = Vector((math.sin(azimuth) * math.cos(elevation), math.cos(azimuth) * math.cos(elevation), math.sin(elevation)))
        return self.along(d, margin)

    def front_y(self, x, z):
        hit, _n, _i, _d = self.tree.ray_cast(Vector((x, -1.0, z)), Vector((0, 1, 0)))
        return hit.y if hit is not None else -0.07
