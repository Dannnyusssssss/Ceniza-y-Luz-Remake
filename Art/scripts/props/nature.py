"""Naturaleza de Lumbre: árbol, matas de hierba y colinas de fondo (SM_*, mallas fijas, todo geometría opaca).

Diseño propio:
- SM_TreeA (+ _LOD1, _LOD2, _LOD3): árbol de copa ancha. Tronco estriado que se abre en raíces, cuatro ramas y una guía
  que sostienen nueve masas de follaje separadas, con huecos entre ellas. Cada masa es un núcleo opaco abollado cubierto
  de abanicos de hojas. Los cuatro LOD llevan las mismas piezas y las mismas hojas en el mismo sitio; solo cambia cuántos
  triángulos gasta cada una, así que nada aparece ni desaparece al cambiar de uno a otro.
- `Species` reúne las medidas de una especie: trees.py hace con ella SM_TreeB y SM_TreeC.
- SM_GrassA, SM_GrassB (+ _LOD1): matas de briznas anchas agrupadas en mechones (A alta, B baja y abierta).
- SM_HillsA: arco de 150 grados con cinco lomas en tres planos, con bosque que nace y muere en la ladera. El origen es
  el centro del arco, en el suelo: la malla se coloca en el centro de la zona, no en el horizonte.

Se construye ya en el espacio de exportación: centímetros, +Z arriba, +X adelante (hacia donde miran las colinas).
Color de vértice en bytes sin conversión: R = peso del viento, G = azar por hoja o brizna (en colinas, el plano),
B = oclusión suave (en la hierba, altura: 0 en la base y 1 en la punta), A = 1.
Las normales son propias: las de las hojas salen de la masa y de la copa enteras, no de cada hoja.
"""

import contextlib
import hashlib
import math
import os

import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

import common as c
import preview as pv

TREE_BUDGET = (12000, 6600, 3300, 1500)  # triángulos por LOD de un árbol
BUDGET = {"SM_TreeA": 12000, "SM_TreeA_LOD1": 6600, "SM_TreeA_LOD2": 3300, "SM_TreeA_LOD3": 1500, "SM_GrassA": 220, "SM_GrassA_LOD1": 80,
          "SM_GrassB": 220, "SM_GrassB_LOD1": 80, "SM_HillsA": 6000}
SLOTS = {"SM_TreeA": ("Bark", "Leaves"), "SM_TreeA_LOD1": ("Bark", "Leaves"), "SM_TreeA_LOD2": ("Bark", "Leaves"),
         "SM_TreeA_LOD3": ("Bark", "Leaves"),
         "SM_GrassA": ("Grass",), "SM_GrassA_LOD1": ("Grass",), "SM_GrassB": ("Grass",), "SM_GrassB_LOD1": ("Grass",),
         "SM_HillsA": ("Hills",)}
NAMES = tuple(BUDGET)
LEAF_GAP = (6.0, 6.0, 22.0, 16.0)       # cm por LOD: separación máxima entre el arranque de una hoja y el núcleo
MAX_NORMAL_ERROR = 1.0                  # grados, media, tras exportar y volver a importar
UP = np.array([0.0, 0.0, 1.0])


# ---------------------------------------------------------------------------
# Matemáticas y acumulador de malla
# ---------------------------------------------------------------------------

def unit(v):
    v = np.asarray(v, dtype=float)
    n = np.linalg.norm(v, axis=-1, keepdims=True)
    return v / np.maximum(n, 1e-9)


def smooth(a, b, x):
    t = np.clip((np.asarray(x, dtype=float) - a) / (b - a), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def tangents(n):
    ref = UP if abs(n[2]) < 0.95 else np.array([1.0, 0.0, 0.0])
    u = unit(np.cross(ref, n))
    return u, np.cross(n, u)


class Mesh:
    """Vértices con normal, color y UV propios (las costuras duplican vértices)."""

    def __init__(self):
        self.co, self.no, self.col, self.uv, self.faces, self.mat = [], [], [], [], [], []
        self.tips, self.leaves, self.cores = [], [], []  # para las comprobaciones del árbol

    def add(self, co, no, col, uv, faces, mat=0, orient=False):
        base = len(self.co)
        co, no = np.asarray(co, dtype=float), unit(no)
        for tri in faces:
            tri = tuple(tri)
            if orient:                  # la cara delantera mira hacia donde apunta la normal propia
                a, b, d = co[tri[0]], co[tri[1]], co[tri[2]]
                if np.dot(np.cross(b - a, d - a), no[list(tri)].sum(axis=0)) < 0:
                    tri = tri[::-1]
            self.faces.append(tuple(base + i for i in tri))
            self.mat.append(mat)
        self.co.extend(co)
        self.no.extend(no)
        self.col.extend(np.asarray(col, dtype=float))
        self.uv.extend(np.asarray(uv, dtype=float))

    def triangles(self):
        return sum(len(f) - 2 for f in self.faces)

    def to_object(self, name):
        me = bpy.data.meshes.new(name)
        me.from_pydata([tuple(p) for p in self.co], [], self.faces)
        for slot in SLOTS[name]:
            me.materials.append(bpy.data.materials.get(slot) or bpy.data.materials.new(slot))
        me.polygons.foreach_set("material_index", self.mat)
        me.polygons.foreach_set("use_smooth", [True] * len(me.polygons))
        idx = np.empty(len(me.loops), dtype=np.int64)
        me.loops.foreach_get("vertex_index", idx)
        uv = me.uv_layers.new(name=c.UV_NAME)
        uv.data.foreach_set("uv", np.asarray(self.uv)[idx].ravel())
        attr = me.color_attributes.new(c.COLOR_ATTRIBUTE, "BYTE_COLOR", "CORNER")
        rgb = np.round(np.clip(np.asarray(self.col), 0.0, 1.0) * 255.0) / 255.0
        attr.data.foreach_set("color_srgb", np.column_stack([rgb, np.ones(len(rgb))])[idx].ravel())
        me.color_attributes.active_color = attr
        me.update()
        me.normals_split_custom_set_from_vertices([tuple(n) for n in self.no])
        me.update()
        obj = bpy.data.objects.new(name, me)
        bpy.context.scene.collection.objects.link(obj)
        return obj


def geodesic(freq):
    """Esfera de triángulos parecidos: icosaedro con cada cara partida en freq x freq."""
    g = (1 + math.sqrt(5)) / 2
    base = unit(np.array([(-1, g, 0), (1, g, 0), (-1, -g, 0), (1, -g, 0), (0, -1, g), (0, 1, g), (0, -1, -g), (0, 1, -g),
                          (g, 0, -1), (g, 0, 1), (-g, 0, -1), (-g, 0, 1)], dtype=float))
    faces = [(0, 11, 5), (0, 5, 1), (0, 1, 7), (0, 7, 10), (0, 10, 11), (1, 5, 9), (5, 11, 4), (11, 10, 2), (10, 7, 6),
             (7, 1, 8), (3, 9, 4), (3, 4, 2), (3, 2, 6), (3, 6, 8), (3, 8, 9), (4, 9, 5), (2, 4, 11), (6, 2, 10),
             (8, 6, 7), (9, 8, 1)]
    verts, index, out = [], {}, []

    def vid(p):
        p = unit(p)
        key = tuple(np.round(p, 5) + 0.0)
        if key not in index:
            index[key] = len(verts)
            verts.append(p)
        return index[key]

    for a, b, d in faces:
        pa, pb, pd = base[a], base[b], base[d]
        grid = {}
        for i in range(freq + 1):
            for j in range(freq + 1 - i):
                grid[i, j] = vid(pa + (pb - pa) * i / freq + (pd - pa) * j / freq)
        for i in range(freq):
            for j in range(freq - i):
                out.append((grid[i, j], grid[i + 1, j], grid[i, j + 1]))
                if i + j < freq - 1:
                    out.append((grid[i + 1, j], grid[i + 1, j + 1], grid[i, j + 1]))
    return np.array(verts), out


def ringed(sides=8, polar=(38, 78, 122)):
    """Esfera barata para el LOD lejano (48 triángulos con los valores por defecto)."""
    verts = [np.array([0.0, 0.0, 1.0])]
    for k, deg in enumerate(polar):
        th = math.radians(deg)
        for j in range(sides):
            a = 2 * math.pi * (j + 0.5 * (k % 2)) / sides
            verts.append(np.array([math.sin(th) * math.cos(a), math.sin(th) * math.sin(a), math.cos(th)]))
    verts.append(np.array([0.0, 0.0, -1.0]))
    ring = lambda k, j: 1 + k * sides + j % sides
    faces = [(0, ring(0, j), ring(0, j + 1)) for j in range(sides)]
    for k in range(len(polar) - 1):
        for j in range(sides):
            if k % 2 == 0:
                faces += [(ring(k, j), ring(k + 1, j), ring(k, j + 1)), (ring(k, j + 1), ring(k + 1, j), ring(k + 1, j + 1))]
            else:
                faces += [(ring(k, j), ring(k + 1, j), ring(k + 1, j + 1)), (ring(k, j), ring(k + 1, j + 1), ring(k, j + 1))]
    last = len(polar) - 1
    faces += [(ring(last, j), len(verts) - 1, ring(last, j + 1)) for j in range(sides)]
    return np.array(verts), faces


# ---------------------------------------------------------------------------
# Árbol
# ---------------------------------------------------------------------------

CORE = 0.82                             # el núcleo queda bajo las hojas

# Masas: centro, semiejes (cm) y abolladuras (cantidad). La primera la sostiene la guía del tronco.
MASSES = [
    ((-25, 15, 556), (140, 138, 114), 8),
    ((30, -196, 452), (152, 142, 120), 8),
    ((-25, 208, 486), (144, 150, 118), 8),
    ((180, 45, 438), (136, 142, 104), 7),
    ((-186, -40, 470), (140, 146, 112), 7),
    ((112, -316, 340), (110, 106, 80), 6),
    ((84, 300, 398), (86, 88, 66), 5),
    ((50, 128, 612), (96, 94, 78), 5),
    ((62, -112, 588), (104, 100, 82), 5),
]


class Mass:
    """Volumen de follaje: elipsoide con la panza aplanada y unas pocas abolladuras grandes."""

    def __init__(self, rng, center, radii, lobes):
        self.c, self.r = np.array(center, float), np.array(radii, float)
        d = unit(rng.normal(size=(lobes, 3)) * (1.0, 1.0, 0.75) + (0, 0, 0.35))
        self.lobes = [(d[i], rng.uniform(0.18, 0.36), rng.uniform(6.0, 11.0)) for i in range(lobes)]
        self.seed = rng.randint(1 << 30)

    def scale(self, d, amount=1.0):
        s = np.full(len(d), 0.88)
        for axis, amp, sharp in self.lobes:
            s = s + amount * amp * np.exp(sharp * (d @ axis - 1.0))
        return s

    def point(self, d, k=1.0, amount=1.0):
        d = np.atleast_2d(d)
        q = d * self.scale(d, amount)[:, None] * k
        flat = 0.62 + 0.38 * smooth(-0.35, 0.25, d[:, 2])
        return self.c + q * self.r * np.column_stack([np.ones((len(d), 2)), flat])

    def depth(self, p):
        """1 = en la superficie; menos, dentro."""
        q = (np.atleast_2d(p) - self.c) / self.r
        q[:, 2] = np.where(q[:, 2] < 0, q[:, 2] / 0.66, q[:, 2])
        n = np.linalg.norm(q, axis=1)
        return n / self.scale(q / np.maximum(n, 1e-6)[:, None])

    def normal(self, d):
        """Normal de la forma suave (abolladuras algo rebajadas), mezclada con la de la copa entera."""
        d = np.atleast_2d(d)
        out = np.empty_like(d)
        eps = 0.02
        for i, x in enumerate(d):
            u, v = tangents(x)
            q = self.point(unit(np.array([x + u * eps, x - u * eps, x + v * eps, x - v * eps])), amount=0.75)
            n = np.cross(q[0] - q[1], q[2] - q[3])
            out[i] = n if np.dot(n, x) > 0 else -n
        crown = unit((self.point(d) - SP.crown_c) / SP.crown_r ** 2)
        return unit(unit(out) * 0.74 + crown * 0.26 + UP * 0.10)


def wind(p):
    """Peso del viento según el lugar: 0 en el tronco y las uniones, hasta 0,75 en el borde de la copa."""
    p = np.atleast_2d(p)
    d = np.linalg.norm((p - (0, 0, SP.sway[0])) * (1.0, 1.0, 0.8), axis=1)
    return 0.75 * smooth(60.0, SP.sway[1], d) * smooth(SP.sway[2], SP.sway[3], p[:, 2])


def occlusion(masses, own, d, p):
    """Sombra pintada: panza de cada masa, pliegues entre masas e interior de la copa."""
    d, p = np.atleast_2d(d), np.atleast_2d(p)
    b = 0.62 + 0.38 * smooth(-0.75, 0.25, d[:, 2])
    crease = np.full(len(p), 9.0)
    for m in masses:
        if m is not own:
            crease = np.minimum(crease, m.depth(p))
    b *= 0.68 + 0.32 * smooth(0.95, 1.40, crease)
    e = np.linalg.norm((p - SP.crown_c) / SP.crown_r, axis=1)
    b *= 0.72 + 0.28 * smooth(0.30, 0.80, e)
    return np.clip(b, 0.45, 1.0)


def bezier(pts, t):
    pts = [np.array(q, float) for q in pts]
    while len(pts) > 1:
        pts = [a + (b - a) * t for a, b in zip(pts, pts[1:])]
    return pts[0]


def trunk_path(z):
    """Eje del tronco: una S suave que acaba en la masa de arriba."""
    t = z / 100.0
    return np.array([20.0 * math.sin(t * 1.05) - 1.5 * t, 24.0 * math.sin(t * 1.0 + 0.4) - 9.3 + 3.0 * t, z])


def add_tube(mesh, centers, radii, sides, u_len, shade, first_dir=None, profile=None):
    """Tubo con costura de UV: U recorre `u_len` metros (entero de medio metro: repite sin salto) y V va a lo largo."""
    centers = np.array(centers, float)
    n = len(centers)
    co, nor, col, uv, faces = [], [], [], [], []
    x_axis = np.array([1.0, 0.0, 0.0])
    length = 0.0
    grid = np.empty((n, sides + 1, 3))
    for i in range(n):
        d = unit(centers[min(i + 1, n - 1)] - centers[max(i - 1, 0)])
        if i == 0 and first_dir is not None:
            d = np.array(first_dir, float)
        x_axis = unit(x_axis - d * np.dot(x_axis, d))
        y_axis = np.cross(d, x_axis)
        if i:
            length += np.linalg.norm(centers[i] - centers[i - 1])
        for j in range(sides + 1):
            a = 2 * math.pi * (j % sides) / sides
            r = profile(a, centers[i][2]) if profile else radii[i]
            grid[i, j] = centers[i] + (x_axis * math.cos(a) + y_axis * math.sin(a)) * r
            uv.append((u_len * j / sides, length / 100.0))
    for i in range(n):
        for j in range(sides + 1):
            k = j % sides
            along = grid[min(i + 1, n - 1), j] - grid[max(i - 1, 0), j]
            around = grid[i, (k + 1) % sides] - grid[i, (k - 1) % sides]
            m = np.cross(around, along)
            nor.append(m if np.dot(m, grid[i, j] - centers[i]) > 0 else -m)
    co = grid.reshape(-1, 3)
    w = wind(co)
    b = shade(co)
    col = np.column_stack([w, np.full(len(co), 0.5), b])
    for i in range(n - 1):
        for j in range(sides):
            a0, a1 = i * (sides + 1) + j, i * (sides + 1) + j + 1
            b0, b1 = a0 + sides + 1, a1 + sides + 1
            faces += [(a0, a1, b1), (a0, b1, b0)]
    mesh.add(co, nor, col, uv, faces, mat=0, orient=True)


def bark_shade(p):
    return np.clip(1.0 - 0.45 * smooth(*SP.dark, p[:, 2]) - 0.25 * (1 - smooth(-5.0, 25.0, p[:, 2])), 0.45, 1.0)


def trunk_profile(a, z):
    """Radio del tronco: estrías que giran al subir y cinco raíces que se abren en la base."""
    r = 34.0 - 7.0 * smooth(20, 200, z) - 23.5 * smooth(215, 470, z)
    flute = math.cos(5 * a - z * 0.011 + 0.4 * math.sin(a))
    r *= 1.0 + 0.075 * flute * (1.0 - smooth(200, 330, z))
    lobe = max(0.0, 0.5 + 0.5 * flute) ** 1.5 * (0.78 + 0.22 * math.sin(2 * a + 1.0))
    return r + math.exp(-max(z, -6.0) / 30.0) * (9.0 + 13.0 * lobe)


# Ramas: masa que sostiene, altura de salida en el tronco y radio inicial.
BRANCHES = [(1, 205, 17.0), (2, 232, 17.0), (3, 222, 15.0), (4, 262, 15.0)]
# Ramas menores: (rama madre o -1 = tronco, punto de la madre, masa, desvío respecto a su centro, radio).
TWIGS = [(0, 0.50, 5, (0, 0, 6), 7.5), (1, 0.52, 6, (0, 0, 6), 7.5), (-1, 415, 7, (0, 0, 6), 7.0), (-1, 395, 8, (0, 0, 6), 7.0)]
SPURS = [(0, 0.60, 1, (-55, 42, 4), 5.0), (2, 0.58, 3, (-12, -58, 4), 4.5), (3, 0.55, 4, (15, 58, 4), 4.5),
         (1, 0.60, 2, (55, -42, 4), 4.5)]
# Raíces: rumbo, alcance (cm) y radio inicial.
ROOTS = [(0.25, 104, 15.0), (1.55, 84, 13.0), (2.75, 108, 15.5), (3.95, 82, 13.0), (5.25, 110, 15.0)]


def catmull(pts, count):
    """Curva que pasa por los puntos."""
    q = [np.array(x, float) for x in pts]
    q = [2 * q[0] - q[1]] + q + [2 * q[-1] - q[-2]]
    out = []
    for s in np.linspace(0, len(pts) - 1, count):
        i = min(int(s), len(pts) - 2)
        t = s - i
        a, b, d, e = q[i:i + 4]
        out.append(0.5 * (2 * b + (d - a) * t + (2 * a - 5 * b + 4 * d - e) * t ** 2 + (3 * b - a - 3 * d + e) * t ** 3))
    return out


class Species:
    """Medidas de una especie. `path(z)` es el eje del tronco y `profile(a, z)` su radio; el resto, tablas como las de arriba."""

    def __init__(self, name, seed, masses, branches, twigs, spurs, roots, path, profile, rings, crown_c, crown_r, **extra):
        self.name, self.seed, self.masses, self.branches, self.twigs, self.spurs, self.roots = name, seed, masses, branches, twigs, spurs, roots
        self.path, self.profile, self.rings, self.top = path, profile, rings, float(rings[0][-1])
        self.crown_c, self.crown_r = np.array(crown_c, float), np.array(crown_r, float)
        self.guide = 250.0                                     # desde esta altura el tronco puede entrar en la copa
        self.sway = (300.0, 400.0, 200.0, 330.0)               # viento: centro, alcance y alturas entre las que empieza
        self.dark = (230.0, 400.0)                             # corteza: alturas entre las que se oscurece bajo la copa
        self.low, self.high = 410.0, (450.0, 560.0)            # masas bajas (más hojas) y cima (menos)
        self.root_z = (74.0, 30.0)                             # alturas en que las raíces dejan el tronco
        self.root_r = 1.0
        self.tip_depth = 30.0                                  # cm: la punta de cada rama queda al menos así de honda en su masa
        self.wiggle = 0.0                                      # cm: ramas retorcidas
        self.height = (600.0, 750.0)
        self.__dict__.update(extra)


def limb(k, t):
    """Punto de la rama `k` en `t` (0 = tronco, 1 = punta)."""
    p = bezier(branch_curve(k), t)
    if SP.wiggle:
        side = np.array([math.cos(1.7 * k + 0.6), math.sin(1.7 * k + 0.6), 0.55])
        p = p + side * SP.wiggle * math.sin(2 * math.pi * (1.35 * t + 0.13 * k)) * math.sin(math.pi * t) * smooth(0.02, 0.25, t)
    return p


def branch_curve(k):
    mi, z0, _r0 = SP.branches[k]
    ce, ra = np.array(SP.masses[mi][0], float), np.array(SP.masses[mi][1], float)
    start = SP.path(z0)
    end = ce - (0, 0, ra[2] * 0.06)
    out = unit((end - start) * (1, 1, 0))
    knee = start + out * 0.52 * np.linalg.norm((end - start)[:2]) + (0, 0, (end - start)[2] * 0.22)
    side = np.cross(out, UP) * (18 if k % 2 else -18)
    return [start, knee + side, end - out * 28 - (0, 0, ra[2] * 0.55), end]


# Caras por LOD: tronco, raíces, ramas y ramas menores; y anillos de cada una (los del tronco van en la especie).
WOOD_SIDES = ((24, 7, 12, 6), (14, 5, 7, 4), (9, 4, 5, 3), (6, 3, 3, 3))
WOOD_RINGS = ((8, 11, 6), (5, 8, 4), (3, 5, 3), (3, 4, 2))


def girth(sides):
    """Un prisma de pocas caras se ve más delgado que el tubo de muchas al que sustituye."""
    return {3: 1.20, 4: 1.10, 5: 1.06}.get(sides, 1.0)


def add_wood(mesh, lod):
    """Tronco, raíces y ramas: las mismas en los cuatro LOD. Devuelve los ejes de lo que entra en la copa, con su radio."""
    trunk_n, root_n, branch_n, twig_n = WOOD_SIDES[lod]
    root_m, branch_m, twig_m = WOOD_RINGS[lod]
    zs = SP.rings[lod]
    add_tube(mesh, [SP.path(z) for z in zs], None, trunk_n, 2.0, bark_shade, first_dir=UP, profile=SP.profile)
    axes = [([SP.path(z) for z in np.linspace(SP.guide, SP.top, 60)], 9.0)]
    mesh.tips.append(("tronco", SP.path(SP.top)))
    for i, (a, reach, r0) in enumerate(SP.roots):              # raíces que salen del tronco, serpentean y se meten en el suelo
        d = np.array([math.cos(a), math.sin(a), 0.0])
        bend = np.array([-d[1], d[0], 0.0]) * reach * (0.13 if i % 2 else -0.13)
        z0, z1 = SP.root_z
        path = catmull([SP.path(z0) + d * 10 * SP.root_r, SP.path(z1) + d * 25 * SP.root_r, d * reach * 0.52 + bend + (0, 0, 7),
                        d * reach * 0.82 - bend * 0.3 + (0, 0, 2), d * reach * 1.12 - bend * 2.0 - (0, 0, 9)], root_m)
        ts = np.linspace(0, 1, root_m)
        add_tube(mesh, path, [r0 * (1.10 - 0.72 * t) * girth(root_n) for t in ts], root_n, 0.5, bark_shade)
    for k, (mi, _z, r0) in enumerate(SP.branches):
        ts = np.linspace(0, 1, branch_m)
        radii = [(1.8 + (r0 - 1.8) * (1 - t) ** 1.25 + 6.0 * math.exp(-t * 11)) * girth(branch_n) for t in ts]
        add_tube(mesh, [limb(k, t) for t in ts], radii, branch_n, 1.0, bark_shade)
        axes.append(([limb(k, t) for t in np.linspace(0, 1, 60)], 7.0))
        mesh.tips.append((f"rama {k + 1}", limb(k, 1.0)))
    for k, (parent, at, mi, shift, r0) in enumerate(SP.twigs + SP.spurs):
        start = SP.path(at) if parent < 0 else limb(parent, at)
        end = np.array(SP.masses[mi][0], float) + shift
        mid = start + (end - start) * 0.72 - (0, 0, 0.26 * np.linalg.norm(end - start))  # llega desde abajo, sin rozar la panza
        ts = np.linspace(0, 1, twig_m)
        add_tube(mesh, [bezier([start, mid, end], t) for t in ts], [r0 * (1 - 0.80 * t) * girth(twig_n) for t in ts], twig_n, 0.5, bark_shade)
        axes.append(([bezier([start, mid, end], t) for t in np.linspace(0, 1, 60)], 4.0))
        mesh.tips.append((f"rama menor {k + 1}", end))
    return axes


def collars(masses, axes, per_joint):
    """Grupos de hojas que cuelgan alrededor de cada punto donde una rama entra en una masa (o sale de ella)."""
    out = []
    rng = np.random.RandomState(612)
    for path, radius in axes:
        for m in masses:
            inside = [m.depth(q)[0] < 0.88 for q in path]
            for i in range(1, len(path)):
                if inside[i] == inside[i - 1]:
                    continue
                p = path[i]
                if any(o is not m and o.depth(p)[0] < 0.85 for o in masses):
                    continue
                q = (p - m.c) / m.r
                q[2] = q[2] / 0.66 if q[2] < 0 else q[2]
                d0 = unit(q)
                u, v = tangents(d0)
                turn = rng.uniform(0, 6.28)
                for k in range(per_joint):
                    a = turn + 2 * math.pi * k / per_joint
                    d = unit(d0 + (u * math.cos(a) + v * math.sin(a)) * (radius + 7.0) / float(m.r.mean()))
                    out.append((m, d, *rng.rand(4), rng.randint(1 << 30), True))
    return out


def outline(points):
    """Contorno de hoja con su área: los LOD la conservan para que la copa tape lo mismo."""
    q = np.array(points, float)
    return q, 0.5 * abs(float(np.dot(q[:, 0], np.roll(q[:, 1], -1)) - np.dot(q[:, 1], np.roll(q[:, 0], -1))))


# Hoja por LOD: contorno (través, largo) en fracciones y triángulos. En el LOD 3 cada abanico entero es una sola pieza.
LEAF = {0: ([(0, 0), (0.46, 0.30), (0.36, 0.66), (0.05, 1), (-0.29, 0.70), (-0.50, 0.36)],
            [(0, 1, 5), (1, 2, 5), (2, 4, 5), (2, 3, 4)]),
        1: ([(0, 0), (0.48, 0.46), (0.05, 1), (-0.48, 0.50)], [(0, 1, 3), (1, 2, 3)]),
        2: ([(0.42, 0.24), (0.05, 1), (-0.46, 0.28)], [(0, 1, 2)])}
LEAVES_PER_TUFT = 5
TUFTS = 2600                            # candidatos; se usan los primeros que caben en el LOD 0


def tuft_points(masses, count):
    """Puntos de los abanicos, comunes a todos los LOD: (masa, dirección, azar, rumbo, altura, tamaño, semilla, si cuelga).

    Van ordenados por «el más lejano de los ya elegidos»: los primeros N cubren la copa por igual para cualquier N. Lo que
    casi no ve la cámara (arriba y dentro) lleva menos puntos.
    """
    out, pos, weight = [], [], []
    area = [(m.r[0] * m.r[1] * m.r[2]) ** (2 / 3) for m in masses]
    golden = math.pi * (3 - math.sqrt(5))
    for m, a in zip(masses, area):
        rng = np.random.RandomState(m.seed)
        n = int(round(count * a / sum(area)))
        for i in range(n):
            z = 1 - 2 * (i + 0.5) / n
            phi = i * golden
            d = np.array([math.sqrt(1 - z * z) * math.cos(phi), math.sqrt(1 - z * z) * math.sin(phi), z])
            d = unit(d + rng.normal(size=3) * 0.4 / math.sqrt(n))
            tone, angle, lift, size = rng.rand(4)
            p = m.point(d, 0.95)[0]
            if any(o is not m and o.depth(p)[0] < 0.93 for o in masses):
                continue
            inner = float(np.dot(unit((p - SP.crown_c) * (1, 1, 0.6)), d))
            out.append((m, d, tone, angle, lift, size, rng.randint(1 << 30), False))
            pos.append(p)
            low = 1.35 if m.c[2] < SP.low else 1.0                 # las dos masas bajas quedan junto a la cámara
            weight.append(low * (1.0 - 0.38 * float(smooth(0.60, 0.95, d[2]) * smooth(*SP.high, p[2]))) * (0.70 + 0.30 * float(smooth(-0.7, 0.0, inner))))
    pos, weight = np.array(pos), np.array(weight)
    order = [int(np.argmax(pos[:, 0]))]
    dist = np.linalg.norm(pos - pos[order[0]], axis=1)
    while len(order) < len(out):
        k = int(np.argmax(dist * weight))
        order.append(k)
        dist = np.minimum(dist, np.linalg.norm(pos - pos[k], axis=1))
        dist[order] = -1.0
    return [out[k] for k in order]


def seat(m, p, limit):
    """Lleva el arranque de una hoja a menos de `limit` cm de la superficie del núcleo de su masa (el del LOD 0)."""
    hit = np.array(m.core.find_nearest(Vector(p))[0])
    gap = p - hit
    dist = float(np.linalg.norm(gap))
    return p if dist <= limit else hit + gap * (limit / dist)


def add_leaves(mesh, masses, tufts, lod):
    """Grupos de hojas solapadas como tejas sobre la masa, que apuntan ladera abajo y hacia fuera.

    Todos los LOD recorren las mismas hojas con el mismo azar: 4, 2 y 1 triángulo por hoja; en el LOD 3, 3 por grupo.
    """
    shape, tris = LEAF[min(lod, 2)]
    shape, area = outline(shape)
    fit = outline(LEAF[0][0])[1] / area                        # mismo largo y misma área que la hoja del LOD 0
    count = LEAVES_PER_TUFT
    for m, d, tone, angle, lift, size, seed, hang in tufts:
        rng = np.random.RandomState(seed)
        n = m.normal(d)[0]
        geo = unit((m.point(d)[0] - m.c) / m.r ** 2)
        down = -UP - geo * np.dot(-UP, geo)
        steep = np.linalg.norm(down)
        u, v = tangents(geo)
        a = angle * 2 * math.pi
        # Arriba, cualquier rumbo; en los lados, ladera abajo con algo de desorden.
        fall = unit(down * 1.5 + (u * math.cos(a) + v * math.sin(a)) * (0.55 + 1.3 * (1 - steep)))
        side = np.cross(geo, fall)
        top = float(smooth(0.35, 0.85, d[2]))             # arriba salen más de pie y pegadas al núcleo: de canto no flotan
        root = m.point(d, 0.83 + 0.07 * lift - 0.06 * top)[0] - fall * 8.0
        b = float(occlusion(masses, m, d, root)[0])
        w = float(wind(root)[0])
        group = []
        for k in range(count):
            s = 2.0 * k / (count - 1) - 1.0
            az = s * math.radians(48) + rng.normal() * 0.22
            tilt = math.radians(rng.uniform(20, 46)) + 0.42 * top
            if hang:
                tilt = math.radians(rng.uniform(44, 70))
            along = unit((fall * math.cos(az) + side * math.sin(az)) * math.cos(tilt) + geo * math.sin(tilt))
            face = unit(geo - along * np.dot(geo, along))
            across = np.cross(face, along)
            length = 31.0 * (0.80 + 0.32 * size) * (1.0 - 0.12 * abs(s)) * rng.uniform(0.9, 1.08)
            length = min(length, 30.0)
            width = length * 0.67
            base = root + (fall * math.cos(az) + side * math.sin(az)) * 3.0 + geo * (2.0 * (1 - abs(s)))
            # Dos filas: ni estrella ni abanico perfecto.
            base = base + side * (s * 15.0 + rng.normal() * 3.0) + fall * ((8.0 if k % 2 else -9.0) + rng.normal() * 3.0)
            base = seat(m, base, 4.5)
            y = shape[:, 1:2]
            sway = 1.0 if rng.rand() < 0.5 else -1.0      # hojas a izquierda y a derecha, con la punta vencida
            x = (shape[:, 0:1] * width * fit + 0.13 * length * y ** 2) * sway
            co = base + across * x + along * (y * length) - face * (y ** 2 * length * 0.36) - UP * (y ** 2 * length * 0.10)
            leaf_tone = np.clip(0.5 + (0.62 * tone + 0.38 * rng.rand() - 0.5), 0, 1)
            if lod == 3:
                group.append((co, base, leaf_tone))
                continue
            wv = np.clip(w + 0.25 * smooth(0.1, 0.75, w) * y[:, 0] + 0.02, 0, 1)
            bv = np.clip(b * (0.88 + 0.12 * y[:, 0]), 0.45, 1)
            nv = n * 0.92 + unit(co - m.c) * 0.08         # casi una normal por hoja: la banda se corta con forma de hoja
            mesh.leaves.append((len(mesh.co), len(co)))
            mesh.add(co, nv, np.column_stack([wv, np.full(len(co), leaf_tone), bv]),
                     np.column_stack([shape[:, 0] + 0.5, shape[:, 1]]), tris, mat=1, orient=True)
        if group:                                         # contorno del grupo: arranque, tres puntas y los dos costados
            tips = [g[0][1] for g in group]
            co = np.array([np.mean([g[1] for g in group], axis=0) - fall * 4.0, tips[0], tips[2], tips[4]])
            y = np.array([0.0, 1.0, 1.0, 1.0])
            mesh.leaves.append((len(mesh.co), len(co)))
            mesh.add(co, n * 0.92 + unit(co - m.c) * 0.08,
                     np.column_stack([np.clip(w + 0.25 * smooth(0.1, 0.75, w) * y + 0.02, 0, 1), np.full(4, np.mean([g[2] for g in group])),
                                      np.clip(b * (0.88 + 0.12 * y), 0.45, 1)]),
                     [(0.5, 0), (0, 1), (0.5, 1), (1, 1)], [(0, 1, 2), (0, 2, 3)], mat=1, orient=True)


def add_cores(mesh, masses, lod):
    fine, fine_faces = geodesic(3)
    verts, faces = {0: lambda: (fine, fine_faces), 1: lambda: (fine, fine_faces), 2: lambda: geodesic(2), 3: ringed}[lod]()
    for m in masses:
        rng = np.random.RandomState(m.seed + 1)
        full = m.c + (m.point(fine, CORE) - m.c) * rng.uniform(0.93, 1.06, len(fine))[:, None]
        m.core = BVHTree.FromPolygons([tuple(q) for q in full], fine_faces)
        p = full
        if lod > 1:                      # menos puntos, pero sobre la superficie del núcleo completo (algo hacia fuera: la cuerda come volumen)
            dirs = verts.copy()
            free = np.ones(len(dirs), bool)
            for axis, _amp, _sharp in sorted(m.lobes, key=lambda q: -q[1]):  # un vértice se acerca a cada abolladura: si no, se pierde entre dos
                i = int(np.argmax(np.where(free, dirs @ axis, -2.0)))
                dirs[i], free[i] = unit(dirs[i] * 0.35 + axis * 0.65), False
            rays = unit(m.point(dirs, CORE) - m.c)
            p = np.array([m.c + (np.array(m.core.ray_cast(Vector(m.c), Vector(q))[0]) - m.c) * (1.09 if lod == 2 else 1.10) for q in rays])
        hidden = np.zeros(len(p), bool)
        for o in masses:
            if o is not m:
                hidden |= o.depth(p) < (0.80 if lod < 2 else 0.62)  # las caras grandes asoman aunque sus puntas queden dentro
        keep = [f for f in faces if not all(hidden[i] for i in f)]
        used = sorted({i for f in keep for i in f})
        remap = {i: j for j, i in enumerate(used)}
        d, p = (dirs if lod > 1 else verts)[used], p[used]
        b = np.clip(occlusion(masses, m, d, p) * 0.86, 0.45, 1)
        uv = np.column_stack([np.arctan2(d[:, 1], d[:, 0]) / (2 * math.pi) + 0.5, d[:, 2] * 0.5 + 0.5])
        mesh.cores.append((len(mesh.faces), len(keep)))
        mesh.add(p, m.normal(d), np.column_stack([wind(p), np.full(len(p), 0.45), b]), uv,
                 [tuple(remap[i] for i in f) for f in keep], mat=1, orient=True)


TREE_A = Species("SM_TreeA", 4507, MASSES, BRANCHES, TWIGS, SPURS, ROOTS, trunk_path, trunk_profile,
                 ((-14, -2, 8, 18, 32, 52, 80, 115, 160, 210, 262, 315, 370, 425, 485, 552), (-14, 2, 16, 34, 80, 160, 240, 340, 440, 552),
                  (-14, 10, 34, 90, 210, 330, 552), (-14, 12, 70, 230, 390, 552)), (0.0, 0.0, 430.0), (370.0, 385.0, 265.0))
SP = TREE_A                             # especie en curso
_LEAFY = {}


def tree(lod, species=TREE_A):
    """Un LOD de la especie. Los grupos de hojas son los que caben en el LOD 0, y los demás usan los mismos."""
    global SP
    SP = species
    rng = np.random.RandomState(SP.seed)
    masses = [Mass(rng, *row) for row in SP.masses]
    mesh = Mesh()
    axes = add_wood(mesh, lod)
    add_cores(mesh, masses, lod)
    if SP.name not in _LEAFY:
        base = mesh if lod == 0 else Mesh()
        if lod:
            axes = add_wood(base, 0)
            add_cores(base, masses, 0)
        room = TREE_BUDGET[0] - 20 - base.triangles()
        points = collars(masses, axes, 4) + tuft_points(masses, TUFTS)
        at = {id(m): i for i, m in enumerate(masses)}
        _LEAFY[SP.name] = [(at[id(q[0])], *q[1:]) for q in points[:room // (len(LEAF[0][1]) * LEAVES_PER_TUFT)]]
    add_leaves(mesh, masses, [(masses[q[0]], *q[1:]) for q in _LEAFY[SP.name]], lod)
    mesh.masses, mesh.species, mesh.lod = masses, SP, lod
    return mesh


def check_tree(name, mesh):
    """Puntas de rama hundidas en una masa y hojas apoyadas en el núcleo, medido sobre la malla terminada."""
    errors = []
    dirs, _faces = geodesic(14)
    shells = [(m, m.point(dirs)) for m in mesh.masses]
    depths = {}
    for label, tip in mesh.tips:
        depths[label] = max((float(np.linalg.norm(shell - tip, axis=1).min()) if m.depth(tip)[0] < 1 else -1.0) for m, shell in shells)
        if depths[label] < mesh.species.tip_depth:
            errors.append(f"{name}: la punta de «{label}» está a {depths[label]:.0f} cm de profundidad (mínimo {mesh.species.tip_depth:.0f}; -1 = fuera)")
    faces = [mesh.faces[i] for start, count in mesh.cores for i in range(start, start + count)]
    core = BVHTree.FromPolygons([tuple(q) for q in mesh.co], faces)
    gaps = []
    for start, count in mesh.leaves:     # vértices y centros de los lados de la hoja
        q = np.array(mesh.co[start:start + count])
        gaps.append(min(core.find_nearest(Vector(x))[3] for x in np.vstack([q, (q + np.roll(q, -1, axis=0)) / 2])))
    limit = LEAF_GAP[mesh.lod]
    loose = sum(g > limit for g in gaps)
    if loose:
        errors.append(f"{name}: {loose} hojas separadas más de {limit:.0f} cm del núcleo (máximo {max(gaps):.1f})")
    return {"branch_tips": len(depths), "min_tip_depth_cm": round(min(depths.values()), 1), "leaves": len(gaps),
            "max_leaf_gap_cm": round(max(gaps), 1), "loose_leaves": loose}, errors


# ---------------------------------------------------------------------------
# Hierba
# ---------------------------------------------------------------------------

GRASS = {
    # mechones, briznas largas y cortas por mechón, alto, abertura, ancho en la base, radio de la mata
    "SM_GrassA": {"seed": 81, "locks": 7, "tall": 4, "short": 3, "height": (31, 42), "spread": 0.50, "width": (3.4, 4.6), "radius": 19},
    "SM_GrassB": {"seed": 93, "locks": 8, "tall": 3, "short": 3, "height": (24, 32), "spread": 0.78, "width": (4.0, 5.4), "radius": 22},
}


def add_blade(mesh, root, heading, height, lean, width, tone, rings):
    """Brizna ancha con la punta afilada: sube recta y se vence hacia fuera."""
    out = np.array([math.cos(heading), math.sin(heading), 0.0])
    across = np.array([-out[1], out[0], 0.0])
    co, nor, col, uv = [], [], [], []
    ts = [0.0, 0.42, 0.75, 1.0][:rings + 1] if rings == 3 else [0.0, 0.52, 1.0]
    for t in ts:
        z = height * (t - 0.40 * lean * t ** 3)
        p = root + out * (lean * height * t ** 2) + UP * (z - 4.0 * (1 - t) ** 3)
        w = width * float(np.interp(t, (0, 0.40, 0.75, 1), (0.80, 1.10, 0.74, 0))) * 0.5
        n = unit(UP + (out * 0.28 + unit(root * (1, 1, 0) + 1e-6) * 0.16) * t)  # en la base, la del suelo: misma luz
        for s in ((-1, 1) if t < 1 else (0,)):
            co.append(p + across * w * s)
            nor.append(n)
            col.append((t ** 1.6, tone, t))
            uv.append((0.5 + 0.5 * s, t))
    faces = []
    last = len(ts) - 1
    for i in range(last - 1):
        faces += [(2 * i, 2 * i + 1, 2 * i + 3), (2 * i, 2 * i + 3, 2 * i + 2)]
    faces.append((2 * last - 2, 2 * last - 1, 2 * last))
    mesh.add(co, nor, col, uv, faces, orient=True)


def grass(name, lod):
    g = GRASS[name]
    rng = np.random.RandomState(g["seed"])
    mesh = Mesh()
    for k in range(g["locks"]):
        a = 2 * math.pi * (k - 1) / (g["locks"] - 1) + rng.uniform(-0.35, 0.35)
        dist = 0.0 if k == 0 else g["radius"] * rng.uniform(0.55, 1.0)
        center = np.array([math.cos(a) * dist, math.sin(a) * dist, 0.0])
        lock_h = rng.uniform(*g["height"]) * (1.0 if k == 0 else rng.uniform(0.80, 1.0))
        tone = rng.rand()
        blades = g["tall"] + g["short"]
        for i in range(blades):
            tall = i < g["tall"]
            r = rng.rand(7)
            fan = (i / g["tall"] if tall else (i - g["tall"] + 0.5) / g["short"]) * 2 * math.pi
            heading = (a if k else 0.0) + (fan if k == 0 else (((fan / math.pi) - 1.0) * 1.35)) + (r[0] - 0.5) * 0.5
            height = lock_h * (0.86 + 0.14 * r[1] if tall else 0.52 + 0.16 * r[1])
            lean = g["spread"] * (0.45 + 0.75 * r[2] if tall else 0.95 + 0.45 * r[2])
            width = g["width"][0] + (g["width"][1] - g["width"][0]) * r[3]
            off = np.array([math.cos(heading), math.sin(heading), 0.0]) * (1.5 + 2.5 * r[4])
            shade = 0.6 * tone + 0.4 * r[5]
            if lod == 0:
                add_blade(mesh, center + off, heading, height, lean, width, shade, 3 if tall else 2)
            elif i in (0, 2, g["tall"]) or (k == 0 and i == 1):
                add_blade(mesh, center + off, heading, height, lean, width * 1.55, shade, 2)
    return mesh


# ---------------------------------------------------------------------------
# Colinas
# ---------------------------------------------------------------------------

HILL_ARC = 150.0                        # grados, centrado en +X
# Lomas, de cerca a lejos. Cada una: plano (canal G), radio (cm), alto medio, variación, media anchura de las copas, cuánto
# bosque lleva, oscuridad del pie, fondo de la ladera (sin llegar a la loma de delante) y si baja el faldón.
HILL_LAYERS = [
    (0, 8300, 430, 190, (190, 360), 0.80, 0.78, 700, True),
    (0, 9100, 880, 340, (240, 430), 0.30, 0.62, 650, False),
    (1, 12300, 1250, 420, (290, 520), 0.35, 0.78, 1700, True),
    (1, 13300, 2050, 660, (330, 580), -0.15, 0.64, 800, False),
    (2, 18000, 3050, 1500, (420, 700), -0.85, 0.74, 3800, True),
]


def ridge_line(rng, plane, height, vary):
    """Perfil de la loma sin árboles: ondas largas y desiguales; en el plano lejano, cumbres con laderas tendidas."""
    waves = [(rng.uniform(1.6, 2.6), rng.uniform(0, 6.28), 0.50), (rng.uniform(3.6, 5.2), rng.uniform(0, 6.28), 0.34),
             (rng.uniform(7.5, 10.5), rng.uniform(0, 6.28), 0.16)]
    peaks = []
    if plane == 2:
        for k in range(6):                                     # rumbo, alto y anchura a cada lado
            peaks.append((-1.15 + 2.3 * (k + rng.uniform(0.25, 0.75)) / 6, rng.uniform(0.40, 1.30), rng.uniform(0.15, 0.36), rng.uniform(0.15, 0.36)))

    def line(a):
        h = height + vary * sum(w * math.sin(f * a + ph + 0.5 * math.sin(1.7 * f * a)) for f, ph, w in waves) * (0.45 if peaks else 1.0)
        # Cumbre: punta suave y ladera cóncava; la más alta en cada punto manda, sin aristas.
        tops = [(p * math.exp(-(math.sqrt(1 + ((a - c0) / (0.30 * (left if a < c0 else right))) ** 2) - 1) * 0.42)) for c0, p, left, right in peaks]
        return h + (vary * (sum(t ** 5 for t in tops) ** 0.2 - 0.45) if tops else 0.0)

    return line


def hills():
    """Cinco lomas en tres planos. La silueta es una función continua del rumbo: el bosque nace y muere en la hierba."""
    mesh = Mesh()
    half = math.radians(HILL_ARC / 2)
    for index, (plane, radius, height, vary, crown, cover, foot, deep, skirt) in enumerate(HILL_LAYERS):
        rng = np.random.RandomState(340 + index)
        base = ridge_line(rng, plane, height, vary)
        groves = [(rng.uniform(2.2, 3.4), rng.uniform(0, 6.28)), (rng.uniform(5.0, 7.5), rng.uniform(0, 6.28))]

        def wood(a):
            """Cuánto bosque hay en ese rumbo, de 0 a 1."""
            (f0, p0), (f1, p1) = groves
            return float(smooth(-0.35, 0.55, math.sin(f0 * a + p0) + 0.55 * math.sin(f1 * a + p1) + cover))

        crowns, x = [], -half * radius                         # copas: centro, media anchura y alto
        while x < half * radius:
            w = rng.uniform(*crown) * (1.35 if rng.rand() < 0.2 else 1.0)
            c0 = x + w * 0.80
            # Hacia el borde del bosque, árboles cada vez más bajos.
            crowns.append((c0, w * 1.12, w * rng.uniform(0.75, 1.20) * wood(c0 / radius) ** 1.3))
            x += 1.60 * w
        steps = (0.0, 0.18, 0.38, 0.62, 0.82) if plane == 0 else (0.0, 0.24, 0.5, 0.76)
        cuts = []
        for c0, w, h in crowns:
            lo, hi = c0 - w * 0.714, c0 + w * 0.714
            cuts += [lo + (hi - lo) * s for s in (steps if h > 20.0 else (0.0, 0.5))]  # en la hierba bastan dos
        cuts = [q for q in cuts if abs(q) < half * radius] + [half * radius]
        cuts[0] = -half * radius

        def trees(x):
            near = [h * max(0.0, 1 - ((x - c0) / w) ** 2) ** 0.60 for c0, w, h in crowns if abs(x - c0) < w]
            return sum(v ** 5 for v in near) ** 0.2 if near else 0.0

        co, nor, col, uv, faces = [], [], [], [], []
        nr = 5 if skirt else 4
        for x in cuts:
            a = x / radius
            keep = float(smooth(half, half * 0.85, abs(a)))    # los extremos bajan al suelo ya detrás de la copia vecina
            sink = 400.0 * float(smooth(half * 0.90, half, abs(a)))
            w, t = wood(a), trees(x)
            line = base(a)
            size = (crown[0] + crown[1]) / 2
            top = (line + t) * keep - sink
            slope = (base(a + 0.02) - base(a - 0.02)) / (0.04 * radius) * keep
            toward, tang = np.array([-math.cos(a), -math.sin(a), 0.0]), np.array([-math.sin(a), math.cos(a), 0.0])
            ray = -toward
            light = float(np.clip(t / size, 0, 1))             # copa: clara arriba, oscura en el hueco entre dos
            rows = [(radius, top, 0.92 * (1 - w) + w * (0.70 + 0.30 * light), UP + toward * 0.35),
                    (radius - size * (0.25 + 0.55 * w * light), (line + 0.25 * t) * keep - sink - size * 0.22, 0.88 * (1 - w) + w * 0.62, UP * 0.6 + toward * 0.8),
                    (radius - deep * 0.6, line * 0.55 * keep - sink, 0.5 * (0.88 + foot), UP * 0.6 + toward * 0.8),
                    (radius - deep, -300.0 - sink, foot, UP * 0.4 + toward)]
            if skirt:
                rows.append((radius - deep - 500.0, -2900.0, foot, UP * 0.4 + toward))
            for r, z, b, n in rows[::-1]:
                co.append(ray * r + UP * z)
                nor.append(n - tang * slope * 0.9)
                col.append((0.0, plane / 2.0, b))
                uv.append((x / 1000.0, z / 1000.0))
        for i in range(len(cuts) - 1):
            for k in range(nr - 1):
                p0, p1 = i * nr + k, (i + 1) * nr + k
                faces += [(p0, p1, p1 + 1), (p0, p1 + 1, p0 + 1)]
        mesh.add(co, nor, col, uv, faces, orient=True)
    return mesh


BUILDERS = {"SM_TreeA": lambda: tree(0), "SM_TreeA_LOD1": lambda: tree(1), "SM_TreeA_LOD2": lambda: tree(2), "SM_TreeA_LOD3": lambda: tree(3),
            "SM_GrassA": lambda: grass("SM_GrassA", 0), "SM_GrassA_LOD1": lambda: grass("SM_GrassA", 1),
            "SM_GrassB": lambda: grass("SM_GrassB", 0), "SM_GrassB_LOD1": lambda: grass("SM_GrassB", 1), "SM_HillsA": hills}


# ---------------------------------------------------------------------------
# Comprobaciones
# ---------------------------------------------------------------------------

def arrays(obj):
    """Posición, normal, color y UV por esquina, en el espacio de la escena."""
    me = obj.data
    n = len(me.loops)
    vi = np.empty(n, dtype=np.int64)
    me.loops.foreach_get("vertex_index", vi)
    co = np.empty(len(me.vertices) * 3)
    me.vertices.foreach_get("co", co)
    no = np.empty(n * 3)
    me.corner_normals.foreach_get("vector", no)
    col = np.empty(n * 4)
    me.color_attributes[0].data.foreach_get("color_srgb", col)
    uv = np.empty(n * 2)
    me.uv_layers[0].data.foreach_get("uv", uv)
    mw = np.array(obj.matrix_world)
    rot = np.linalg.inv(mw[:3, :3]).T
    return {"co": (co.reshape(-1, 3) @ mw[:3, :3].T + mw[:3, 3])[vi], "no": unit(no.reshape(-1, 3) @ rot.T),
            "col": col.reshape(-1, 4), "uv": uv.reshape(-1, 2)}


def digest(data):
    """Huella de la geometría: dos ejecuciones deben dar la misma."""
    h = hashlib.sha256()
    for key in ("co", "no", "col", "uv"):
        h.update(np.round(data[key], 3).astype(np.float32).tobytes())
    return h.hexdigest()[:16]


def angle_stats(a, b):
    ang = np.degrees(np.arccos(np.clip((a * b).sum(axis=1), -1, 1)))
    return round(float(ang.mean()), 3), round(float(ang.max()), 3)


def silhouette(obj, axis, cell=6.0, low=(-600.0, -60.0), size=(1200, 960)):
    """Máscara de la silueta en una rejilla (proyección ortográfica a lo largo de `axis`)."""
    me = obj.data
    co = np.empty(len(me.vertices) * 3)
    me.vertices.foreach_get("co", co)
    p = np.delete(co.reshape(-1, 3), axis, axis=1)
    p = (p - low) / cell
    mask = np.zeros((int(size[1] / cell), int(size[0] / cell)), bool)
    for poly in me.polygons:
        t = p[list(poly.vertices)]
        lo, hi = np.floor(t.min(axis=0)).astype(int), np.ceil(t.max(axis=0)).astype(int) + 1
        gx, gy = np.meshgrid(np.arange(lo[0], hi[0]) + 0.5, np.arange(lo[1], hi[1]) + 0.5)
        e = [(t[(i + 1) % 3][0] - t[i][0]) * (gy - t[i][1]) - (t[(i + 1) % 3][1] - t[i][1]) * (gx - t[i][0]) for i in range(3)]
        inside = np.logical_or((e[0] >= 0) & (e[1] >= 0) & (e[2] >= 0), (e[0] <= 0) & (e[1] <= 0) & (e[2] <= 0))
        mask[lo[1]:hi[1], lo[0]:hi[0]] |= inside
    return mask


def lod_match(objs, base="SM_TreeA", cell=6.0):
    """Coincidencia de siluetas de cada LOD con el anterior (intersección / unión) y relación de áreas, de frente y de lado."""
    out = {}
    co = arrays(objs[base])["co"]
    lo, hi = co.min(axis=0) - 40, co.max(axis=0) + 40
    for lod in range(1, len(TREE_BUDGET)):
        vals = []
        for axis in (0, 1):
            keep = [i for i in range(3) if i != axis]
            opts = {"cell": cell, "low": tuple(lo[keep]), "size": tuple((hi - lo)[keep])}
            a, b = (silhouette(objs[base + (f"_LOD{i}" if i else "")], axis, **opts) for i in (lod - 1, lod))
            vals.append([round(float((a & b).sum() / (a | b).sum()), 3), round(float(b.sum() / a.sum()), 3)])
        out[f"{base}_LOD{lod}"] = {"iou_front_side": [v[0] for v in vals], "area_front_side": [v[1] for v in vals]}
    return out


def exported(bld, folder, names):
    """Geometría de los FBX que ya existen: {nombre: datos}. Vacía la escena, así que va antes de construir."""
    out = {}
    for n in names:
        path = os.path.join(folder, f"{n}.fbx")
        if os.path.isfile(path):
            bld.import_fbx(path)
            meshes = [o for o in bpy.data.objects if o.type == "MESH"]
            if len(meshes) == 1:
                out[n] = dict(arrays(meshes[0]), slots=[ms.material.name.split(".")[0] for ms in meshes[0].material_slots])
    return out


@contextlib.contextmanager
def lean_fbx():
    """Mientras dura, los FBX salen redondeados por debajo de lo que se ve y comprimidos al máximo (pesan cerca de la mitad)."""
    from io_scene_fbx import encode_bin
    import types
    import zlib

    encode_bin.zlib = types.SimpleNamespace(compress=lambda data, _level: zlib.compress(data, 9))
    elem = encode_bin.FBXElem
    write, write_keys, write_index = elem.add_float64_array, elem.add_float32_array, elem.add_int32_array
    held = {}                                                  # normales y UV a la espera de sus índices: se escriben con ellos

    def lean(self, data):
        """Redondeo por debajo de lo que se ve (0,1 grados, 0,1 cm de UV, 0,016 cm): el archivo comprime mucho mejor."""
        a = np.array(data, dtype=np.float64)
        if a.size > 16:
            step = 256.0 if self.id == b"Normals" else 1024.0 if np.abs(a).max() < 40.0 else 64.0
            data = np.round(a * step) / step + 0.0
            if self.id in (b"Normals", b"UV"):
                held[self.id + b"Index"] = (self, data.reshape(-1, 3 if self.id == b"Normals" else 2))
                return
        write(self, data)

    def lean_index(self, data):
        """Une los valores que el redondeo deja iguales y los numera por orden de aparición."""
        if self.id in held:
            owner, values = held.pop(self.id)
            full = values[np.array(data, dtype=np.int64)]
            uniq, first, back = np.unique(full, axis=0, return_index=True, return_inverse=True)
            order = np.argsort(first)
            rank = np.empty(len(order), dtype=np.int32)
            rank[order] = np.arange(len(order), dtype=np.int32)
            write(owner, uniq[order].ravel())
            data = rank[back.ravel()]
        write_index(self, data)

    def lean_keys(self, data):
        """Claves de animación: 0,002 grados o cm."""
        write_keys(self, np.round(np.array(data, dtype=np.float32) * 512.0) / np.float32(512.0) + np.float32(0.0))

    elem.add_float64_array, elem.add_float32_array, elem.add_int32_array = lean, lean_keys, lean_index
    try:
        yield
        if held:
            raise RuntimeError("FBX sin índices de normales o UV")
    finally:
        elem.add_float64_array, elem.add_float32_array, elem.add_int32_array = write, write_keys, write_index
        encode_bin.zlib = zlib


def export_changed(folder, objs, before):
    """Exporta solo las mallas cuya geometría cambió: un FBX nuevo e igual ensuciaría el historial. Devuelve las escritas."""
    done = []
    for n, o in objs.items():
        new, old = arrays(o), before.get(n)
        if old is not None and old["slots"] == [m.name.split(".")[0] for m in o.data.materials] and len(old["co"]) == len(new["co"]):
            size = max(1.0, np.abs(new["co"]).max() / 1000)
            if (np.abs(old["co"] - new["co"]).max() < 0.02 * size and np.abs(old["col"] - new["col"]).max() < 1.01 / 255
                    and np.abs(old["uv"] - new["uv"]).max() < 1e-3 and angle_stats(old["no"], new["no"])[0] < 0.2):
                continue
        with lean_fbx():
            c.export_fbx(os.path.join(folder, f"{n}.fbx"), [o])
        done.append(n)
    return done


def verify_one(bld, name, path, src, sink=(-20.0, -2.0)):
    """Reimporta el FBX y lo compara con la malla de origen. `sink`: límites de la base bajo el suelo (None = no apoya en él)."""
    bld.import_fbx(path)
    meshes = [o for o in bpy.data.objects if o.type == "MESH"]
    errors = []
    if len(meshes) != 1 or any(o.type == "ARMATURE" for o in bpy.data.objects):
        return {}, [f"{name}: el FBX debe tener una sola malla y ningún esqueleto"]
    obj = meshes[0]
    tris = c.triangle_count(obj)
    mats = [ms.material.name.split(".")[0] for ms in obj.material_slots]
    if tris > BUDGET[name]:
        errors.append(f"{name}: {tris} triángulos > {BUDGET[name]}")
    if mats != list(SLOTS[name]):
        errors.append(f"{name}: ranuras {mats}")
    got = arrays(obj)
    if len(got["co"]) != len(src["co"]) or np.abs(got["co"] - src["co"]).max() > 0.02 * max(1.0, np.abs(src["co"]).max() / 1000):
        return {"triangles": tris, "materials": mats}, errors + [f"{name}: la geometría reimportada no coincide"]
    mean, worst = angle_stats(got["no"], src["no"])
    if mean > MAX_NORMAL_ERROR:
        errors.append(f"{name}: las normales cambian {mean} grados de media")
    # Diferencia con las normales que tendría la malla sin las propias: prueba que no se han recalculado.
    me = obj.data
    fn = np.empty(len(me.polygons) * 3)
    me.polygons.foreach_get("normal", fn)
    face_of = np.repeat(np.arange(len(me.polygons)), [p.loop_total for p in me.polygons])
    rot = np.linalg.inv(np.array(obj.matrix_world)[:3, :3]).T
    flat_mean, _ = angle_stats(got["no"], unit(fn.reshape(-1, 3) @ rot.T)[face_of])
    if np.abs(got["col"] - src["col"]).max() > 1.01 / 255:
        errors.append(f"{name}: el color de vértice no sobrevive")
    if np.abs(got["uv"] - src["uv"]).max() > 1e-3:
        errors.append(f"{name}: la UV no sobrevive")
    lo, hi = got["co"].min(axis=0), got["co"].max(axis=0)
    if sink and not name.startswith("SM_Hills"):
        if not sink[0] <= lo[2] <= sink[1]:
            errors.append(f"{name}: la base debe hundirse un poco en el suelo ({lo[2]:.1f} cm)")
        if name.startswith("SM_TreeA") and not TREE_A.height[0] <= hi[2] <= TREE_A.height[1]:
            errors.append(f"{name}: alto {hi[2]:.0f} cm")
        if name.startswith("SM_Grass") and not 18.0 <= hi[2] <= 35.5:
            errors.append(f"{name}: alto {hi[2]:.0f} cm")
    rng = got["col"]
    return {"triangles": tris, "materials": mats, "bones": 0, "size_cm": [round(float(x), 1) for x in hi - lo],
            "min_cm": [round(float(x), 1) for x in lo], "max_cm": [round(float(x), 1) for x in hi],
            "normal_error_deg": {"mean": mean, "max": worst}, "normal_vs_face_deg": flat_mean,
            "color_min": [round(float(x), 2) for x in rng.min(axis=0)], "color_max": [round(float(x), 2) for x in rng.max(axis=0)],
            "digest": digest(src)}, errors


# ---------------------------------------------------------------------------
# Vistas previas: bandas con sol lateral cálido y sombra tintada (nada de esto se exporta)
# ---------------------------------------------------------------------------

SUN = unit(np.array([0.30, -0.80, 0.55]))  # dirección hacia el sol
GROUND = "#8fa04a"
PALETTE = {"Leaves": ("#8aa53f", "#b9b84a"), "Bark": ("#80583f", "#80583f"), "Grass": ("#a9b552", "#c3bf5c")}
HILL_TINTS = ("#8ba35c", "#93a98a", "#a9b5b0")


def _lin(h):
    return np.array(c.hex_to_linear(h))


def preview_paint(obj):
    """Atributos de vista previa: color final por esquina y normal propia (sin el volteo de las caras traseras)."""
    me = obj.data
    data = arrays(obj)
    col = data["col"]
    slots = [m.name.split(".")[0] for m in me.materials]
    out = np.ones((len(col), 4))
    for poly in me.polygons:
        slot = slots[poly.material_index]
        idx = list(poly.loop_indices)
        g, b = col[idx, 1:2], col[idx, 2:3]
        if slot == "Hills":
            out[idx, :3] = _lin(HILL_TINTS[int(round(float(g[0, 0]) * 2))]) * (0.55 + 0.45 * b)
        elif slot == "Grass":
            tip = _lin(PALETTE["Grass"][0]) * (1 - g) + _lin(PALETTE["Grass"][1]) * g
            out[idx, :3] = _lin(GROUND) * (1 - b) + tip * b
        else:
            lo, hi = PALETTE[slot]
            out[idx, :3] = (_lin(lo) * (1 - g) + _lin(hi) * g) * b
    for name in ("Preview", "PreviewN"):
        old = me.attributes.get(name)
        if old:
            me.attributes.remove(old)
    me.attributes.new("Preview", "FLOAT_COLOR", "CORNER").data.foreach_set("color", out.ravel())
    me.attributes.new("PreviewN", "FLOAT_VECTOR", "CORNER").data.foreach_set("vector", data["no"].ravel())


def banded(mat, flat=None, lit=True):
    """min(N·L, sombra arrojada) -> tres bandas con borde corto x color. Sin `lit`, el color tal cual."""
    nt = mat.node_tree
    nt.nodes.clear()
    new, link = nt.nodes.new, nt.links.new
    out, emit = new("ShaderNodeOutputMaterial"), new("ShaderNodeEmission")
    if flat:
        color = new("ShaderNodeRGB")
        color.outputs[0].default_value = (*c.hex_to_linear(flat), 1)
        color_out = color.outputs[0]
        nrm_out = new("ShaderNodeNewGeometry").outputs["Normal"]
    else:
        color, nrm = new("ShaderNodeAttribute"), new("ShaderNodeAttribute")
        color.attribute_name, nrm.attribute_name = "Preview", "PreviewN"
        color_out, nrm_out = color.outputs["Color"], nrm.outputs["Vector"]
    dot = new("ShaderNodeVectorMath")
    dot.operation = "DOT_PRODUCT"
    dot.inputs[1].default_value = tuple(SUN)
    link(nrm_out, dot.inputs[0])
    diff, to_rgb = new("ShaderNodeBsdfDiffuse"), new("ShaderNodeShaderToRGB")
    diff.inputs["Normal"].default_value = tuple(SUN)
    sun_n = new("ShaderNodeCombineXYZ")
    for i in range(3):
        sun_n.inputs[i].default_value = float(SUN[i])
    link(sun_n.outputs[0], diff.inputs["Normal"])
    link(diff.outputs[0], to_rgb.inputs[0])
    shadow = new("ShaderNodeMath")
    shadow.operation = "MULTIPLY_ADD"                     # sombra: deja la luz justo por debajo de la banda media
    shadow.inputs[1].default_value = 1.4
    shadow.inputs[2].default_value = -0.15
    link(to_rgb.outputs[0], shadow.inputs[0])
    low = new("ShaderNodeMath")
    low.operation = "MINIMUM"
    link(dot.outputs["Value"], low.inputs[0])
    link(shadow.outputs[0], low.inputs[1])
    ramp = new("ShaderNodeValToRGB")
    els = ramp.color_ramp.elements
    els[0].position, els[0].color = 0.10, (0.30, 0.40, 0.56, 1)
    els[1].position, els[1].color = 0.14, (0.66, 0.68, 0.66, 1)
    for pos, col in ((0.50, (0.66, 0.68, 0.66, 1)), (0.54, (1.12, 1.0, 0.80, 1))):
        els.new(pos).color = col
    link(low.outputs[0], ramp.inputs[0])
    mix = new("ShaderNodeVectorMath")
    mix.operation = "MULTIPLY"
    link(color_out, mix.inputs[0])
    link(ramp.outputs[0], mix.inputs[1])
    link(mix.outputs[0] if lit else color_out, emit.inputs["Color"])
    link(emit.outputs[0], out.inputs["Surface"])
    mat.use_backface_culling = False


def _instance(src, loc, yaw=0.0, scale=1.0):
    o = bpy.data.objects.new("pv_inst", src.data)
    o.location, o.rotation_euler, o.scale = loc, (0, 0, yaw), scale if isinstance(scale, tuple) else (scale,) * 3
    o.visible_shadow = not src.name.startswith("SM_Grass")  # como se recomienda en el juego: la hierba no arroja sombra
    bpy.context.scene.collection.objects.link(o)
    return o


def _figure(loc):
    """Referencia de 170 cm: cuerpo y cabeza sencillos."""
    out = []
    for z, rx, rz, tint in ((60, 17, 60, "#3a2c38"), (112, 21, 34, "#5b2a36"), (152, 13, 18, "#a02f3e")):
        bpy.ops.mesh.primitive_uv_sphere_add(segments=20, ring_count=12, radius=1, location=(loc[0], loc[1], loc[2] + z))
        o = bpy.context.object
        o.scale = (rx, rx, rz)
        mat = bpy.data.materials.new("pvFig")
        banded(mat, tint)
        o.data.materials.append(mat)
        out.append(o)
    return out


def _stage():
    sun, cam = pv.setup_stage((0.62, 0.66, 0.62))
    sun.rotation_euler = Vector(SUN).to_track_quat("Z", "Y").to_euler()
    sun.data.energy = math.pi
    sun.data.angle = math.radians(1.0)
    bg = bpy.context.scene.world.node_tree.nodes["Background"]
    bg.inputs["Color"].default_value = (*c.hex_to_linear("#e9cf9f"), 1)
    nt = bpy.context.scene.world.node_tree                 # cielo: crema en el horizonte, azul suave arriba
    if not nt.nodes.get("pvRamp"):
        path, geo = nt.nodes.new("ShaderNodeLightPath"), nt.nodes.new("ShaderNodeTexCoord")
        sep, ramp, mix = nt.nodes.new("ShaderNodeSeparateXYZ"), nt.nodes.new("ShaderNodeValToRGB"), nt.nodes.new("ShaderNodeMath")
        ramp.name = "pvRamp"
        ramp.color_ramp.elements[0].color = (*c.hex_to_linear("#f3d9a8"), 1)
        ramp.color_ramp.elements[1].position = 0.55
        ramp.color_ramp.elements[1].color = (*c.hex_to_linear("#86b4cc"), 1)
        nt.links.new(geo.outputs["Generated"], sep.inputs[0])
        nt.links.new(sep.outputs["Z"], ramp.inputs[0])
        nt.links.new(ramp.outputs[0], bg.inputs["Color"])
        mix.operation = "MULTIPLY"                         # el cielo se ve, pero no ilumina
        mix.inputs[1].default_value = 1.0
        nt.links.new(path.outputs["Is Camera Ray"], mix.inputs[0])
        nt.links.new(mix.outputs[0], bg.inputs["Strength"])
    cam.data.clip_end = 60000.0
    return cam


def _photo(path, eye, target, lens, size=(1600, 900)):
    cam = _stage()
    scene = bpy.context.scene
    cam.location = eye
    cam.rotation_euler = (Vector(target) - Vector(eye)).to_track_quat("-Z", "Y").to_euler()
    cam.data.lens = lens
    scene.render.resolution_x, scene.render.resolution_y = size
    scene.render.resolution_percentage = 100
    scene.render.filepath = path
    os.makedirs(os.path.dirname(path), exist_ok=True)
    bpy.ops.render.render(write_still=True)
    return path


def previews(out_dir, objs):
    for o in objs.values():
        preview_paint(o)
        o.hide_render = True
    for name in ("Bark", "Leaves", "Grass", "Hills"):
        banded(bpy.data.materials[name], lit=name != "Hills")
    ground_me = bpy.data.meshes.new("pvGround")
    ground_me.from_pydata([(-6000, -6000, 0), (6000, -6000, 0), (6000, 6000, 0), (-6000, 6000, 0)], [], [(0, 1, 2, 3)])
    ground_mat = bpy.data.materials.new("pvGround")
    banded(ground_mat, GROUND)
    ground_me.materials.append(ground_mat)
    ground = bpy.data.objects.new("pvGround", ground_me)
    bpy.context.scene.collection.objects.link(ground)
    paths = []
    shot = lambda name, *a, **k: paths.append(_photo(os.path.join(out_dir, name + ".png"), *a, **k))

    def clear(items):
        for o in items:
            bpy.data.objects.remove(o)

    tree0 = objs["SM_TreeA"]
    items = [_instance(tree0, (0, 0, 0))] + _figure((180, -130, 0))
    shot("tree-15m", (1500, 250, 210), (0, 0, 350), 32)
    shot("tree-15m-back", (-1100, 1000, 210), (0, 0, 350), 32)
    shot("tree-5m", (500, 60, 190), (0, 0, 330), 20)
    shot("tree-sky", (330, -200, 150), (0, 40, 470), 20)
    shot("tree-base", (330, -40, 130), (0, 0, 60), 32)
    clear(items)
    items = [_instance(objs["SM_TreeA" + (f"_LOD{i}" if i else "")], (0, 900 * i - 1350, 0)) for i in range(4)]
    shot("tree-lods", (3300, 0, 300), (0, 0, 340), 32, size=(2000, 800))
    shot("tree-lods-far", (7000, 0, 400), (0, 0, 340), 32, size=(2000, 800))
    clear(items)
    items = []
    for n, x, y in (("SM_GrassA", 0, -75), ("SM_GrassB", 0, 25), ("SM_GrassA_LOD1", 0, 125), ("SM_GrassB_LOD1", 0, 215)):
        items.append(_instance(objs[n], (x, y, 0)))
    shot("grass-close", (260, 70, 90), (0, 70, 10), 28)
    clear(items)
    # Escena de juego: cámara a 5 m del personaje, hierba repartida por matojos, árboles y colinas.
    rng = np.random.RandomState(7)
    items = _figure((0, 0, 0)) + [_instance(objs["SM_HillsA"], (0, 0, 0))]
    patches = rng.uniform((-500, -1600), (2600, 1600), size=(120, 2))
    for px, py in patches:
        for _ in range(rng.randint(5, 14)):
            x, y = px + rng.normal() * 110, py + rng.normal() * 110
            if abs(y) < 150:
                continue
            far = x > 900
            n = ("SM_GrassA" if rng.rand() < 0.5 else "SM_GrassB") + ("_LOD1" if far else "")
            items.append(_instance(objs[n], (x, y, 0), rng.uniform(0, 6.28), rng.uniform(0.8, 1.15)))
    for x, y, s in ((700, 620, 1.0), (1700, -900, 0.95), (2500, 1300, 1.05), (3000, -300, 0.9), (3400, 600, 1.0),
                    (3100, -1700, 1.0), (3700, -900, 1.05), (3600, 1900, 0.95)):
        n = "SM_TreeA" if x < 1500 else "SM_TreeA_LOD1" if x < 3000 else "SM_TreeA_LOD2"
        items.append(_instance(objs[n], (x, y, 0), rng.uniform(0, 6.28), s))
    shot("scene-game", (-500, 0, 235), (300, 0, 130), 20, size=(1920, 1080))
    shot("scene-low", (-160, -260, 45), (500, 120, 60), 24, size=(1920, 1080))
    clear(items)
    items = [_instance(objs["SM_HillsA"], (0, 0, 0))]
    shot("hills", (0, 0, 230), (1000, 0, 420), 18, size=(1920, 800))
    shot("hills-edge", (-2000, 0, 300), (0, 1500, 500), 18, size=(1920, 800))
    clear(items)
    return paths


# ---------------------------------------------------------------------------

def run(args, spec, repo, out_root, report, bld):
    blend = os.path.join(out_root, spec["blend"])
    export_dir = os.path.join(out_root, "Art", "export")
    errors = []
    if args.mode == "generate":
        before = exported(bld, export_dir, NAMES)
        c.reset_scene()
        meshes = {n: BUILDERS[n]() for n in NAMES}
        report["attachment"] = {}
        for n in NAMES:
            if n.startswith("SM_TreeA"):
                report["attachment"][n], errs = check_tree(n, meshes[n])
                errors += errs
        objs = {n: m.to_object(n) for n, m in meshes.items()}
        c.save_blend(blend)
    else:
        if not os.path.isfile(blend):
            raise RuntimeError(f"No existe {blend}")
        before = {}
        bpy.ops.wm.open_mainfile(filepath=blend)
        objs = {n: bpy.data.objects[n] for n in NAMES}
    source = {n: arrays(o) for n, o in objs.items()}
    if args.mode != "previews":
        report["written"] = export_changed(export_dir, objs, before)
        report["lod_match"] = lod_match(objs)
    if args.previews:
        report["previews"] = previews(os.path.abspath(args.previews), objs)
    if args.mode != "previews":
        report["props"] = {}
        for n in NAMES:
            info, errs = verify_one(bld, n, os.path.join(export_dir, f"{n}.fbx"), source[n])
            report["props"][n] = info
            errors += errs
    report["errors"] = errors
    report["ok"] = not errors
