"""Ropa de Ciro: chaleco abierto sobre la camisa, bufanda de dos vueltas con dos colas, cinturón y mangas rectas.

Espacio de diseño (metros, mira a -Y). El chaleco sale de la propia malla del cuerpo ya subdividida (mismas
caras desplazadas hacia fuera), así hereda los pesos; la bufanda cuelga de las cadenas scarf_l / scarf_r.
"""

import math

import bmesh
import bpy
from mathutils import Vector

import cage as cg
import common as c
import hair
from shapes import ellipsoid, tube_band

VEST_Z = (0.940, 1.358)
VEST_OPEN = 0.040  # semiancho de la abertura delantera (se ve la camisa)
VEST_OFFSET = 0.0065
VEST_THICK = 0.0030


def _is_arm(v, groups):
    w = 0.0
    for g in v.groups:
        name = groups[g.group]
        if name.startswith(("upperarm", "lowerarm", "hand", "thumb", "index", "middle")):
            w += g.weight
    return w > 0.30


def vest(body_obj):
    """Chaleco: copia de las caras del tronco entre VEST_Z, sin la abertura delantera, separada y con grosor.

    La camisa de debajo (región Outfit) queda a la vista en la abertura; el borde lleva el ribete (Accent).
    """
    groups = {g.index: g.name for g in body_obj.vertex_groups}
    me = body_obj.data
    arm_vert = [_is_arm(v, groups) for v in me.vertices]
    bm = bmesh.new()
    bm.from_mesh(me)
    bm.verts.ensure_lookup_table()
    bm.faces.ensure_lookup_table()

    def keep(f):
        cen = f.calc_center_median()
        if not (VEST_Z[0] < cen.z < VEST_Z[1]):
            return False
        if any(arm_vert[v.index] for v in f.verts):
            return False
        if cen.y < 0 and abs(cen.x) < VEST_OPEN + 0.012 * cg.smoothstep(1.20, 1.34, cen.z):
            return False
        return True

    remove = [f for f in bm.faces if not keep(f)]
    bm.normal_update()
    normals = {v.index: v.normal.copy() for v in bm.verts}
    for v in bm.verts:
        v.co += normals[v.index] * VEST_OFFSET
    bmesh.ops.delete(bm, geom=remove, context="FACES")
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
    region = bm.faces.layers.int.get(c.REGION_ATTRIBUTE)
    shade = bm.faces.layers.float.get(c.SHADE_ATTRIBUTE)
    boundary = {v for e in bm.edges if e.is_boundary for v in e.verts}
    for f in bm.faces:
        f[region] = c.ACCENT if any(v in boundary for v in f.verts) else c.OUTFIT_DARK
        f[shade] = 1.0
    mesh = bpy.data.meshes.new("vest")
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new("vest", mesh)
    bpy.context.scene.collection.objects.link(obj)
    for idx in sorted(groups):
        obj.vertex_groups.new(name=groups[idx])
    for p in mesh.polygons:
        p.use_smooth = True
    c.solidify(obj, VEST_THICK, offset=-1.0, inner_shade=0.78)
    return obj


def mark_shirt(body_obj):
    """Bajo el chaleco el cuerpo es camisa (Outfit): si algo asoma entre capas, asoma la camisa."""
    regions = c.face_values(body_obj, c.REGION_ATTRIBUTE)
    me = body_obj.data
    for poly in me.polygons:
        if regions[poly.index] == c.PANTS and VEST_Z[0] + 0.02 < poly.center.z < 1.0:
            regions[poly.index] = c.OUTFIT
    me.attributes[c.REGION_ATTRIBUTE].data.foreach_set("value", regions)


def scarf(layout):
    """Bufanda: dos vueltas gruesas al cuello, nudo detrás a su izquierda y dos colas sobre la espalda."""
    b = c.Builder()
    wraps = [
        # (z delante, z detrás, semiancho, semifondo, alto, grosor, pesos)
        (1.362, 1.392, 0.074, 0.068, 0.036, 0.020, {"spine_03": 0.75, "neck": 0.25}),
        (1.392, 1.428, 0.062, 0.058, 0.030, 0.017, {"spine_03": 0.30, "neck": 0.70}),
    ]
    for k, (zf, zb, rx, ry, h, th, w) in enumerate(wraps):
        loop = []
        for j in range(28):
            a = 2 * math.pi * j / 28
            back = (math.sin(a) + 1) / 2
            loop.append(Vector((math.cos(a) * rx, 0.010 + math.sin(a) * ry, cg.lerp(zf, zb, back))))
        tube_band(b, loop, (0, 0, 1), h, th, c.CLOTH, lambda q, w=w: w, sides=8, shade=1.0 if k == 0 else 0.92)
    # Nudo detrás, a su izquierda.
    knot = Vector((0.034, 0.078, 1.392))
    ellipsoid(b, knot, (0.022, 0.016, 0.020), c.CLOTH, {"spine_03": 0.7, "neck": 0.3}, shade=0.95)
    # Colas: siguen los huesos scarf_*; la del lado izquierdo, algo más larga.
    for s, w0, cut in (("l", 0.024, 1.0), ("r", 0.021, 0.86)):
        names = [f"scarf_{s}_0{k}" for k in (1, 2, 3, 4)]
        pts = [layout[names[0]][0]] + [layout[n][1] for n in names]
        pts[0] = knot + Vector((-0.010 if s == "r" else 0.004, 0.006, -0.006))
        if cut < 1.0:
            end = cg.polyline_point(pts, cg.polyline_length(pts) * cut)[0]
            pts = pts[:-1] + [end]

        def wf(t, p, names=names, pts=pts):
            # Peso por altura a lo largo de la cadena (con mezcla en cada articulación).
            zs = [1.385, 1.300, 1.215, 1.130]
            if p.z > zs[0] - 0.01:
                return {"spine_03": 0.6, names[0]: 0.4}
            for k in range(1, 4):
                if p.z > zs[k] + 0.03:
                    return {names[k - 1]: 1.0}
                if p.z > zs[k] - 0.03:
                    tt = cg.smoothstep(zs[k] + 0.03, zs[k] - 0.03, p.z)
                    return {names[k - 1]: 1 - tt, names[k]: tt}
            return {names[3]: 1.0}

        first = len(b.bm.faces)
        hair.lock(b, pts, [w0 * 0.8, w0 * 1.05, w0 * 1.15, w0 * 1.2, w0 * 1.2], 0.0045,
                  lambda p: Vector((0.25 if p.x > 0 else -0.25, 1.0, 0.1)), wf, curl=0.10, steps=14, across=5,
                  region=c.CLOTH)
        # Las colas acaban rectas (no en punta): se cierra con una franja de color de acento cerca del final.
        b.bm.faces.ensure_lookup_table()
        uv = b.uv
        for f in list(b.bm.faces)[first:]:
            vs = [lp[uv].uv.y for lp in f.loops]
            if vs and 0.80 <= sum(vs) / len(vs) <= 0.88:
                f[b.region] = c.ACCENT
    bmesh.ops.recalc_face_normals(b.bm, faces=b.bm.faces)
    return b.to_object("scarf")
