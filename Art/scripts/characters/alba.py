"""Alba: modelo completo (cuerpo, cabeza con cara, pelo largo, ropa y capa), esqueleto común y postura de combate.

Salida (espacio de exportación): una malla `SK_Alba` con las ranuras Body, Hair y Face, y el esqueleto
`Armature`. Alba lleva texturas pintadas en las tres ranuras (`T_Alba_Body`, `T_Alba_Hair`, `T_Alba_Face`) y conserva
en el color de vértice la región (canal R, ver common.py) y el tono con la oclusión ya calculada (canal G), así que
también se ve bien con el material de colores planos. El canal B marca lo que no lleva contorno (globo del ojo y
pestañas). `assemble` es la unión de Ciro, que sigue con colores planos.
"""

import math
import os

import bmesh
import bpy
import numpy as np
from mathutils import Quaternion, Vector
from mathutils.bvhtree import BVHTree

import alba_cloth_paint
import alba_face
import alba_hair
import alba_hair_paint
import alba_head
import alba_outfit
import alba_rose
import body as bd
import common as c
import facepaint
import head as hd
import skeleton as sk

MESH_NAME = "SK_Alba"
FACE_TEXTURE = "T_Alba_Face"
BODY_TEXTURE = "T_Alba_Body"
HAIR_TEXTURE = "T_Alba_Hair"
MATERIALS = ("Body", "Hair", "Face")
GRIP_TILT = 12.0  # grados que la hoja se inclina hacia los dedos respecto a la línea de los nudillos


def grip_frame(p):
    """Centro de la empuñadura, dirección de la hoja y normal de la palma de la mano derecha (en reposo)."""
    d, front, palm, knuckle = bd.hand_frame(p, -1)
    center = knuckle + palm * 0.0255 - d * 0.013
    t = math.radians(GRIP_TILT)
    blade = (front * math.cos(t) + d * math.sin(t)).normalized()
    palm = (palm - blade * palm.dot(blade)).normalized()
    return center, blade, palm


def _materials():
    return [bpy.data.materials.get(n) or bpy.data.materials.new(n) for n in MATERIALS]


def build(ctx):
    """Alba: cuerpo vestido, cabeza esculpida y pelo de mechones, con sus tres texturas."""
    palette = ctx["palette"]
    p = bd.alba_params()
    body_obj, joints = alba_outfit.base_body(p)
    bare = alba_outfit.dress_body(body_obj, p)
    skin = alba_outfit.Skin(body_obj)
    clothes = alba_outfit.pieces(p, skin)
    head_obj = alba_head.build()
    guard = alba_outfit.Guard([body_obj, *clothes])
    hair_obj = alba_hair.build(push=guard.push, rest=guard.under, extras=alba_rose.hair_ornament)
    fringe = alba_hair.build.front

    bare = set(bare)
    grip = grip_frame(p)
    layout = sk.bone_layout(p, joints, grip)
    path = lambda name: os.path.join(ctx["export_dir"], f"{name}.png")
    face = alba_face.draw_atlas(path(FACE_TEXTURE), FACE_TEXTURE, palette, alba_head.facing_table(), alba_face.fringe_shadow(fringe))
    body = alba_cloth_paint.paint_texture(path(BODY_TEXTURE), BODY_TEXTURE, palette[c.SKIN])
    hair = alba_hair_paint.paint_texture(path(HAIR_TEXTURE), HAIR_TEXTURE)
    slot = lambda obj, poly: 1 if obj is hair_obj else 2 if obj is head_obj or (obj is body_obj and poly.index in bare) else 0
    return finish(MESH_NAME, [body_obj, head_obj, hair_obj, *clothes], slot, p, grip, layout, (body, hair, face), [path(FACE_TEXTURE), path(BODY_TEXTURE), path(HAIR_TEXTURE)])


def finish(name, objects, slot, p, grip, layout, images, textures):
    """Une las piezas en una malla con el esqueleto común, oclusión en el tono, pesos limpios y los tres materiales pintados.
    `slot(objeto, cara)`: ranura (0 Body, 1 Hair, 2 Face); `images`: texturas en ese orden."""
    mats = _materials()
    for obj in objects:
        c.ensure_attributes(obj)
        obj.data.materials.clear()
        for m in mats:
            obj.data.materials.append(m)
        for poly in obj.data.polygons:
            poly.material_index = slot(obj, poly)
    mesh = c.join(objects, name)
    shade = _occlusion(mesh)
    _soft_normals(mesh)
    c.transform_to_export(mesh)
    armature = sk.create_armature(layout, grip[1])
    for bone in sk.BONE_NAMES:
        if bone not in sk.NON_DEFORM and mesh.vertex_groups.get(bone) is None:
            mesh.vertex_groups.new(name=bone)
    _limit_weights(mesh)
    sk.bind(mesh, armature)
    c.write_region_colors(mesh)
    _finish_colors(mesh, shade)
    _painted_materials(mats, *images)
    return {
        "mesh": mesh,
        "armature": armature,
        "export_objects": [armature, mesh],
        "textures": textures,
        "layout": layout,
        "grip": grip,
        "params": p,
        "face_material": mats[2],
        "face_image": images[2],
    }


def _occlusion(mesh, rays=28, reach=0.085, strength=0.62):
    """Oclusión ambiental por vértice con la pose de reposo: 1 al aire libre, menos en huecos y solapes."""
    me = mesh.data
    tree = BVHTree.FromPolygons([v.co.copy() for v in me.vertices], [tuple(q.vertices) for q in me.polygons])
    # Direcciones repartidas en la semiesfera (espiral de Fibonacci con peso de coseno).
    dirs = []
    for k in range(rays):
        r, a = math.sqrt((k + 0.5) / rays), k * 2.399963
        dirs.append((r * math.cos(a), r * math.sin(a), math.sqrt(max(1 - r * r, 0.0))))
    out = np.ones(len(me.vertices), np.float32)
    for v in me.vertices:
        n = v.normal
        x = n.orthogonal().normalized()
        y = n.cross(x)
        o = v.co + n * 0.0022
        hit = 0.0
        for dx, dy, dz in dirs:
            loc, _n, _i, d = tree.ray_cast(o, x * dx + y * dy + n * dz, reach)
            if loc is not None:
                hit += 1 - d / reach
        out[v.index] = 1 - strength * min(hit / rays * 1.25, 1.0)
    # Se suaviza entre vecinos: sin motas en los pétalos y las láminas que casi se tocan.
    pairs = np.zeros(len(me.edges) * 2, np.int32)
    me.edges.foreach_get("vertices", pairs)
    a, b = pairs[0::2], pairs[1::2]
    links = np.maximum(np.bincount(pairs, minlength=len(out)), 1)
    for _ in range(3):
        mean = (np.bincount(a, out[b], len(out)) + np.bincount(b, out[a], len(out))) / links
        out = 0.45 * out + 0.55 * mean
    return out.astype(np.float32)


def _finish_colors(mesh, shade):
    """Multiplica el canal G (tono) por la oclusión de cada vértice y pone B = 1 donde no va contorno."""
    me = mesh.data
    col = me.color_attributes[c.COLOR_ATTRIBUTE]
    values = np.zeros(len(col.data) * 4, np.float32)
    col.data.foreach_get("color_srgb", values)
    values = values.reshape(-1, 4)
    loops = np.zeros(len(me.loops), np.int32)
    me.loops.foreach_get("vertex_index", loops)
    values[:, 1] = np.round(np.clip(values[:, 1] * shade[loops], 0, 1) * 255) / 255
    regions = c.face_values(mesh, c.REGION_ATTRIBUTE)
    for q in me.polygons:
        if q.material_index == 2 and regions[q.index] in (c.IRIS, c.EYES):
            values[q.loop_start:q.loop_start + q.loop_total, 2] = 1.0
    col.data.foreach_set("color_srgb", values.ravel())


def _soft_normals(mesh):
    """Normales suaves; las del pelo se mezclan con las del volumen del peinado: la luz lo recorre en zonas amplias, no hebra a
    hebra."""
    me = mesh.data
    lock = np.zeros(len(me.vertices), np.float32)
    me.attributes[alba_hair.LOCK].data.foreach_get("value", lock)
    normals = []
    for v in me.vertices:
        n = me.vertex_normals[v.index].vector.copy()
        if lock[v.index] > 0.5:
            volume = alba_hair.volume_normal(v.co)
            k = 0.60 * min(max((n.dot(volume) + 0.10) / 0.50, 0.0), 1.0)
            n = (n * (1 - k) + volume * k).normalized()
        normals.append(tuple(n))
    me.normals_split_custom_set_from_vertices(normals)
    me.attributes.remove(me.attributes[alba_hair.LOCK])


def _limit_weights(mesh, max_influences=4):
    """Como `_clean_weights`, directamente sobre la capa de deformación (la malla de Alba tiene más vértices)."""
    bm = bmesh.new()
    bm.from_mesh(mesh.data)
    layer = bm.verts.layers.deform.verify()
    for v in bm.verts:
        dv = v[layer]
        keep = sorted(((w, g) for g, w in dv.items() if w > 1e-4), reverse=True)[:max_influences]
        total = sum(w for w, _g in keep) or 1.0
        dv.clear()
        for w, g in keep:
            dv[g] = w / total
    normals = np.zeros(len(mesh.data.loops) * 3, np.float32)
    mesh.data.corner_normals.foreach_get("vector", normals)
    bm.to_mesh(mesh.data)
    bm.free()
    mesh.data.normals_split_custom_set(normals.reshape(-1, 3).tolist())


def _painted_materials(mats, body, hair, face):
    """Materiales del .blend con las texturas (los reales están en Unreal)."""
    for m, image in zip(mats, (body, hair, face)):
        nt = m.node_tree
        nt.nodes.clear()
        out = nt.nodes.new("ShaderNodeOutputMaterial")
        bsdf = nt.nodes.new("ShaderNodeBsdfDiffuse")
        tex = nt.nodes.new("ShaderNodeTexImage")
        tex.image = image
        nt.links.new(tex.outputs["Color"], bsdf.inputs["Color"])
        nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])


def assemble(ctx, mesh_name, face_texture, character, p, body_obj, joints, hair_fn, pieces_fn, hair_body=()):
    """Une cuerpo, cabeza, pelo y ropa en una malla con el esqueleto común, pesos limpios y el atlas de la cara.

    `pieces_fn(layout)` devuelve las piezas de ropa (en espacio de diseño, con pesos). `hair_body`: regiones del
    pelo que van a la ranura Body (lazos, cintas)."""
    palette = ctx["palette"]
    mats = _materials()
    grip = grip_frame(p)
    layout = sk.bone_layout(p, joints, grip)
    head_obj = hd.build_head()
    surface = hd.HeadSurface(head_obj)
    hair_obj = hair_fn(surface)
    pieces = pieces_fn(layout)

    for obj in [body_obj, head_obj, hair_obj, *pieces]:
        c.ensure_attributes(obj)
        obj.data.materials.clear()
        for m in mats:
            obj.data.materials.append(m)
        regions = c.face_values(obj, c.REGION_ATTRIBUTE)
        for poly in obj.data.polygons:
            poly.material_index = 1 if (obj is hair_obj and regions[poly.index] == c.HAIR) else 0
    hd.assign_face(head_obj, 2)
    head_xf = hd.head_matrix()
    head_obj.data.transform(head_xf)
    hair_obj.data.transform(head_xf)
    flag = head_obj.data.attributes.new("faceNormal", "FLOAT", "POINT")
    flag.data.foreach_set("value", [1.0] * len(head_obj.data.vertices))
    # El cuello (piel por encima del cuello alto) también lleva normales suavizadas hacia delante.
    neck = body_obj.data.attributes.new("faceNormal", "FLOAT", "POINT")
    neck.data.foreach_set("value", [2.0 if v.co.z > 1.383 else 0.0 for v in body_obj.data.vertices])

    mesh = c.join([body_obj, head_obj, hair_obj, *pieces], mesh_name)
    _face_normals(mesh)
    c.transform_to_export(mesh)
    c.unwrap_faces(mesh, material_index=0)

    armature = sk.create_armature(layout, grip[1])
    for name in sk.BONE_NAMES:
        if name not in sk.NON_DEFORM and mesh.vertex_groups.get(name) is None:
            mesh.vertex_groups.new(name=name)
    _clean_weights(mesh)
    sk.bind(mesh, armature)
    c.write_region_colors(mesh)

    texture_path = os.path.join(ctx["export_dir"], f"{face_texture}.png")
    image = facepaint.draw_atlas(texture_path, face_texture, palette, character)
    _source_materials(mats, image)
    return {
        "mesh": mesh,
        "armature": armature,
        "export_objects": [armature, mesh],
        "textures": [texture_path],
        "layout": layout,
        "grip": grip,
        "params": p,
        "face_material": mats[2],
        "face_image": image,
    }


def _face_normals(mesh):
    """Normales de la cara tomadas de un elipsoide (bandas de sombra limpias); el resto, las suaves."""
    me = mesh.data
    attr = me.attributes["faceNormal"]
    values = [0.0] * len(me.vertices)
    attr.data.foreach_get("value", values)
    normals = []
    forward = Vector((0.0, -1.0, 0.12)).normalized()
    inv = hd.head_matrix().inverted()
    for v in me.vertices:
        front = min(max((0.03 - v.co.y) / 0.08, 0.0), 1.0)
        if 0.5 < values[v.index] < 1.5:
            # Cara: elipsoide inclinado hacia delante, más en la mitad de abajo (barbilla sin sombra).
            low = min(max((1.54 - v.co.z) / 0.10, 0.0), 1.0)
            k = front * (0.35 + 0.35 * low)
            n = hd.face_normal_for(inv @ v.co) * (1 - k) + forward * k
            normals.append(tuple(n.normalized()))
        elif values[v.index] > 1.5:
            n = me.vertex_normals[v.index].vector * (1 - 0.65 * front) + forward * (0.65 * front)
            normals.append(tuple(n.normalized()))
        else:
            normals.append(tuple(me.vertex_normals[v.index].vector))
    me.normals_split_custom_set_from_vertices(normals)
    me.attributes.remove(me.attributes["faceNormal"])


def _clean_weights(mesh, max_influences=4):
    """Como mucho 4 huesos por vértice, normalizados (lo que espera Unreal por defecto)."""
    names = {g.index: g.name for g in mesh.vertex_groups}
    for v in mesh.data.vertices:
        ws = sorted(((g.weight, g.group) for g in v.groups if g.weight > 1e-4), reverse=True)
        keep = ws[:max_influences]
        total = sum(w for w, _g in keep) or 1.0
        for g in list(v.groups):
            mesh.vertex_groups[g.group].remove([v.index])
        for w, gi in keep:
            mesh.vertex_groups[names[gi]].add([v.index], w / total, "REPLACE")


def _source_materials(mats, image):
    """Materiales del .blend: muestran el color de vértice tal cual (los reales están en Unreal)."""
    for m in mats:
        nt = m.node_tree
        nt.nodes.clear()
        out = nt.nodes.new("ShaderNodeOutputMaterial")
        bsdf = nt.nodes.new("ShaderNodeBsdfDiffuse")
        if m.name == "Face":
            tex = nt.nodes.new("ShaderNodeTexImage")
            tex.image = image
            nt.links.new(tex.outputs["Color"], bsdf.inputs["Color"])
        else:
            attr = nt.nodes.new("ShaderNodeAttribute")
            attr.attribute_name = c.COLOR_ATTRIBUTE
            nt.links.new(attr.outputs["Color"], bsdf.inputs["Color"])
        nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])


# ---------------------------------------------------------------------------
# Postura de combate (solo para la vista previa)
# ---------------------------------------------------------------------------

def combat_pose(result):
    L = result["layout"]
    _g_center, blade0, palm0 = result["grip"]
    D = {}
    drop = 0.065
    D["pelvis"] = Quaternion((0, 0, 1), math.radians(14)) @ Quaternion((1, 0, 0), math.radians(4))
    D["spine_01"] = Quaternion((0, 0, 1), math.radians(6)) @ Quaternion((1, 0, 0), math.radians(8))
    D["spine_02"] = Quaternion((0, 0, 1), math.radians(-2)) @ Quaternion((1, 0, 0), math.radians(10))
    D["spine_03"] = Quaternion((0, 0, 1), math.radians(-8)) @ Quaternion((1, 0, 0), math.radians(8))
    D["neck"] = Quaternion((0, 0, 1), math.radians(-10)) @ Quaternion((1, 0, 0), math.radians(-2))
    D["head"] = Quaternion((0, 0, 1), math.radians(-12)) @ Quaternion((1, 0, 0), math.radians(-6)) @ Quaternion((0, 1, 0), math.radians(-4))
    # Piernas: la izquierda delante, la derecha atrás; rodillas flexionadas.
    D["thigh_l"], D["calf_l"] = sk.limb_deltas(L, "thigh_l", "calf_l", (0.13, -0.42, -0.90), (0.02, 0.16, -0.99))
    D["thigh_r"], D["calf_r"] = sk.limb_deltas(L, "thigh_r", "calf_r", (-0.12, 0.30, -0.95), (-0.03, 0.42, -0.91))
    D["foot_l"] = sk.frame_quat(sk.rest_dir(L, "foot_l"), Vector((0, 0, 1)), Vector((0.30, -0.88, -0.36)), Vector((0, 0, 1)))
    D["foot_r"] = sk.frame_quat(sk.rest_dir(L, "foot_r"), Vector((0, 0, 1)), Vector((-0.55, -0.72, -0.42)), Vector((0, 0, 1)))
    D["ball_l"] = D["foot_l"]
    D["ball_r"] = sk.frame_quat(sk.rest_dir(L, "ball_r"), Vector((0, 0, 1)), Vector((-0.55, -0.80, 0.0)), Vector((0, 0, 1)))
    # Brazo de la espada: mano delante de la cadera derecha, hoja hacia delante y arriba.
    D["clavicle_r"] = Quaternion((0, 1, 0), math.radians(6)) @ D["spine_03"]
    D["upperarm_r"], D["lowerarm_r"] = sk.limb_deltas(L, "upperarm_r", "lowerarm_r", (-0.10, -0.48, -0.87), (0.36, -0.88, -0.30))
    blade_t = Vector((0.12, -0.80, 0.58)).normalized()
    palm_t = Vector((0.92, 0.10, 0.05))
    D["hand_r"] = sk.frame_quat(blade0, palm0, blade_t, palm_t)
    # Pasa parte del giro de la muñeca al antebrazo (sin huesos de giro, reparte la torsión).
    rel = D["lowerarm_r"].inverted() @ D["hand_r"]
    tw = sk.twist_part(rel, sk.rest_dir(L, "lowerarm_r"))
    D["lowerarm_r"] = D["lowerarm_r"] @ Quaternion(tw.axis, tw.angle * 0.5)
    # Brazo libre: adelantado, mano abierta con la palma hacia abajo.
    D["clavicle_l"] = Quaternion((0, 1, 0), math.radians(-4)) @ D["spine_03"]
    D["upperarm_l"], D["lowerarm_l"] = sk.limb_deltas(L, "upperarm_l", "lowerarm_l", (0.36, -0.66, -0.66), (0.12, -0.99, 0.02))
    d_l = sk.rest_dir(L, "hand_l")
    _d, _front, palm_l, _k = bd.hand_frame(result["params"], 1)
    D["hand_l"] = sk.frame_quat(d_l, palm_l, Vector((0.05, -0.97, 0.22)), Vector((-0.20, -0.75, -0.62)))
    rel = D["lowerarm_l"].inverted() @ D["hand_l"]
    tw = sk.twist_part(rel, sk.rest_dir(L, "lowerarm_l"))
    D["lowerarm_l"] = D["lowerarm_l"] @ Quaternion(tw.axis, tw.angle * 0.5)
    # La capa cuelga hacia atrás (en mundo), libre del tronco inclinado y de la pierna de atrás.
    for s, yaw in (("l", 4), ("c", 0), ("r", -4)):
        for k, back in ((1, 6), (2, 10), (3, 14)):
            D[f"cape_{s}_0{k}"] = Quaternion((0, 0, 1), math.radians(yaw)) @ Quaternion((1, 0, 0), math.radians(back))
        # El pelo de atrás cae por encima de la capa.
        for k, back in ((1, 12), (2, 20), (3, 26)):
            D[f"hair_back_{s}_0{k}"] = Quaternion((0, 0, 1), math.radians(yaw - 10)) @ Quaternion((1, 0, 0), math.radians(back))
    pose, _world = sk.world_to_relative(L, D)
    # Dedos: puño cerrado en la derecha (alrededor de la empuñadura), relajados en la izquierda.
    for sx, s, curls in ((-1, "r", (78, 88, 55)), (1, "l", (12, 14, 10))):
        d, front, palm, _k = bd.hand_frame(result["params"], sx)
        axis = d.cross(palm)
        for f in ("index", "middle"):
            for k in range(3):
                pose[f"{f}_0{k + 1}_{s}"] = sk.curl(axis, curls[k] + (6 if f == "middle" and sx < 0 else 0))
        # Pulgar: se cierra sobre la palma (hacia los dedos) y luego se curva por encima de la empuñadura.
        t_dir = (L[f"thumb_02_{s}"][1] - L[f"thumb_02_{s}"][0]).normalized()
        t_axis = t_dir.cross(palm)
        if sx < 0:
            wrap_axis = t_dir.cross(-front)
            pose[f"thumb_01_{s}"] = sk.curl(front.cross(palm), 24) @ sk.curl(wrap_axis, 22)
            pose[f"thumb_02_{s}"] = sk.curl(wrap_axis, 34)
            pose[f"thumb_03_{s}"] = sk.curl(wrap_axis, 26)
        else:
            for k, a in enumerate((6, 8, 6)):
                pose[f"thumb_0{k + 1}_{s}"] = sk.curl(t_axis, a)
    pose["@loc:pelvis"] = (0.0, 0.010, -drop)
    return pose


def relaxed_pose(result):
    """De pie y relajada: brazos caídos, cabeza algo inclinada (para ver la expresión con naturalidad)."""
    L = result["layout"]
    D = {}
    D["pelvis"] = Quaternion((0, 0, 1), math.radians(-5)) @ Quaternion((0, 1, 0), math.radians(-2))
    D["spine_02"] = Quaternion((0, 0, 1), math.radians(-2)) @ Quaternion((0, 1, 0), math.radians(1))
    D["spine_03"] = Quaternion((0, 0, 1), math.radians(2)) @ Quaternion((0, 1, 0), math.radians(2))
    D["neck"] = Quaternion((0, 1, 0), math.radians(4)) @ D["spine_03"]
    D["head"] = Quaternion((0, 0, 1), math.radians(6)) @ Quaternion((0, 1, 0), math.radians(10)) @ Quaternion((1, 0, 0), math.radians(3))
    for sx, s in ((1, "l"), (-1, "r")):
        D[f"upperarm_{s}"], D[f"lowerarm_{s}"] = sk.limb_deltas(
            L, f"upperarm_{s}", f"lowerarm_{s}", (0.30 * sx, 0.04, -0.95), (0.16 * sx, -0.20, -0.97))
    D["thigh_l"], D["calf_l"] = sk.limb_deltas(L, "thigh_l", "calf_l", (0.06, -0.06, -1.0), (0.0, 0.08, -1.0))
    pose, _world = sk.world_to_relative(L, D)
    for sx, s in ((1, "l"), (-1, "r")):
        d, front, palm, _k = bd.hand_frame(result["params"], sx)
        axis = d.cross(palm)
        for f in ("index", "middle"):
            for k, a in enumerate((14, 18, 12)):
                pose[f"{f}_0{k + 1}_{s}"] = sk.curl(axis, a + (4 if f == "middle" else 0))
    pose["@loc:pelvis"] = (0.0, 0.0, -0.004)
    return pose
