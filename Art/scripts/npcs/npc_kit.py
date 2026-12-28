"""Personajes no jugables con el esqueleto común de los gemelos (Oren y el aldeano base).

Cada personaje es un módulo (`oren.py`, `villager.py`) que describe su cuerpo, peinado, ropa y cara; aquí está lo
común: colores desde `Data/Npcs.csv`, unión con el esqueleto de 79 huesos (misma lista, orden y pose de referencia
que Alba y Ciro, así que reutilizan sus clips), oclusión en el canal G, atlas de la cara, texturas pintadas, vistas
previas y comprobaciones.

Módulo de personaje: MESH_NAME, HEAD_SCALE, FACE_STYLE, PAINTED (True = texturas pintadas de cuerpo y pelo),
`variants(rows)` -> [(nombre, paleta)], `params()`, `dress_body(body_obj, p)`, `hair(surface)`,
`pieces(p, layout)` y, opcional, `draw_beard(canvas, colors, style)`.
"""

import csv
import math
import os
import re

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

import alba
import body as bd
import cage as cg
import common as c
import facepaint
import head as hd
import outfit as of
import paint as pt
import preview as pv
import skeleton as sk
from shapes import tube_band

COLUMNS = {
    c.SKIN: "SkinColor", c.HAIR: "HairColor", c.EYES: "EyesColor", c.IRIS: "IrisColor", c.OUTFIT: "OutfitColor",
    c.OUTFIT_DARK: "OutfitDarkColor", c.ACCENT: "AccentColor", c.PANTS: "PantsColor", c.BOOTS: "BootsColor",
}
REGIONS = set(COLUMNS)
MATERIALS = ("Body", "Hair", "Face")
NECK_PIVOT = Vector((0.0, 0.016, 1.455))
_HEX = re.compile(r"^#[0-9a-fA-F]{6}$")
_NAME = re.compile(r"^[A-Za-z][A-Za-z0-9]{0,31}$")


# ---------------------------------------------------------------------------
# Datos
# ---------------------------------------------------------------------------

def read_npcs(repo):
    """Filas de Data/Npcs.csv por nombre, con nombres y colores validados."""
    path = os.path.join(repo, "Data", "Npcs.csv")
    if not os.path.isfile(path):
        raise RuntimeError("Falta Data/Npcs.csv")
    rows = {}
    with open(path, newline="", encoding="utf-8-sig") as f:
        for r in csv.DictReader(f):
            name = (r.get("Name") or "").strip()
            if not _NAME.match(name):
                raise ValueError(f"Nombre no válido en Npcs.csv: {name!r}")
            for col in COLUMNS.values():
                if not _HEX.match((r.get(col) or "").strip()):
                    raise ValueError(f"Color no válido en Npcs.csv ({name}.{col}): {r.get(col)!r}")
            rows[name] = {k: (v or "").strip() for k, v in r.items()}
    return rows


def palette(row):
    """Paleta de 13 regiones (las que no usa un personaje no jugable quedan en gris)."""
    pal = ["#808080"] * 13
    for region, col in COLUMNS.items():
        pal[region] = row[col]
    return pal


def height_scale(row):
    try:
        v = float(row.get("HeightScale", "1"))
    except ValueError:
        return 1.0
    return v if 0.5 <= v <= 1.5 else 1.0


# ---------------------------------------------------------------------------
# Ayudas de construcción (espacio de diseño: metros, mira a -Y)
# ---------------------------------------------------------------------------

def torso_point(p, z, a, offset=0.0):
    """Punto de la sección del tronco a la altura z; `a` = ángulo (-90 grados = delante)."""
    rx, ryf, ryb, yc, e = of.torso_section(p, z)
    x, y = cg.superellipse(a, rx + offset, (ryb if math.sin(a) >= 0 else ryf) + offset, e)
    return Vector((x, yc + y, z))


def torso_band(b, p, z, height, thickness, region, offset=0.006, count=32, shade=1.0):
    loop = [torso_point(p, z, 2 * math.pi * j / count, offset) for j in range(count)]
    return tube_band(b, loop, (0, 0, 1), height, thickness, region, lambda q: bd.spine_weights(q.z), shade=shade)


def _arm_radii(p, s):
    rows = p["arm"]
    for r0, r1 in zip(rows, rows[1:]):
        if r0[0] <= s <= r1[0]:
            t = (s - r0[0]) / (r1[0] - r0[0])
            return [cg.lerp(x, y, t) for x, y in zip(r0[1:], r1[1:])]
    return list(rows[-1][1:])


def arm_band(b, p, sx, s, height, thickness, region, offset=0.004, count=14, shade=1.0):
    """Puño o vuelta de manga alrededor del brazo a la distancia `s` del hombro."""
    pts = bd.arm_points(p, sx)
    center, _ = cg.polyline_point(pts, s)
    d, ax, ay = bd._arm_frame(pts, s, sx)
    inner = ay if sx > 0 else -ay
    rf, ri, ro, e = _arm_radii(p, s)
    loop = cg.ring(center, ax, inner, rf + offset, ri + offset, count, exponent=e, ry_neg=ro + offset)
    w = bd.arm_weights(s, p, sx)
    return tube_band(b, loop, d, height, thickness, region, lambda q: w, shade=shade)


def recolor_torso(body_obj, z_from, z_to, region):
    """Cambia la región de las caras del tronco entre dos alturas (túnicas, camisas por fuera)."""
    regions = c.face_values(body_obj, c.REGION_ATTRIBUTE)
    me = body_obj.data
    for poly in me.polygons:
        if regions[poly.index] in (c.OUTFIT, c.PANTS) and z_from <= poly.center.z < z_to and abs(poly.center.x) < 0.20:
            regions[poly.index] = region
    me.attributes[c.REGION_ATTRIBUTE].data.foreach_set("value", regions)


def orient_outward(bm, axis=Vector((0, -1, 0))):
    """Lámina abierta: todas las caras con la misma orientación y hacia `axis` en promedio."""
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.normal_update()
    mean = sum((f.normal for f in bm.faces), Vector())
    if mean.dot(axis) < 0:
        bmesh.ops.reverse_faces(bm, faces=bm.faces)


def twin_rig():
    """Esqueleto exactamente igual al de Ciro: los huesos de la falda dependen del volumen del tronco, así que se
    calculan siempre con los parámetros de Ciro (el volumen propio de cada personaje solo cambia la malla)."""
    rp = bd.ciro_params()
    joints = {sx: bd.finger_joints(rp, sx) for sx in (1, -1)}
    grip = alba.grip_frame(rp)
    return sk.bone_layout(rp, joints, grip), grip, rp


def _scale_about(pivot, k):
    return Matrix.Translation(pivot) @ Matrix.Scale(k, 4) @ Matrix.Translation(-pivot)


# ---------------------------------------------------------------------------
# Unión con el esqueleto común
# ---------------------------------------------------------------------------

def assemble(mod):
    """Cuerpo, cabeza, pelo y ropa en una malla con las ranuras Body, Hair y Face, pesada al esqueleto común."""
    p = mod.params()
    body_obj, _joints = bd.build_body(p)
    mod.dress_body(body_obj, p)
    layout, grip, _rp = twin_rig()
    head_obj = hd.build_head()
    surface = hd.HeadSurface(head_obj)
    hair_obj = mod.hair(surface)
    pieces = mod.pieces(p, layout)

    mats = [bpy.data.materials.get(n) or bpy.data.materials.new(n) for n in MATERIALS]
    for obj in [body_obj, head_obj, hair_obj, *pieces]:
        c.ensure_attributes(obj)
        obj.data.materials.clear()
        for m in mats:
            obj.data.materials.append(m)
        regions = c.face_values(obj, c.REGION_ATTRIBUTE)
        for poly in obj.data.polygons:
            poly.material_index = 1 if (obj is hair_obj and regions[poly.index] == c.HAIR) else 0
    hd.assign_face(head_obj, 2)
    # Cabeza algo más pequeña que la de los gemelos (proporción de adulto), escalada desde la base del cuello.
    xf = _scale_about(NECK_PIVOT, mod.HEAD_SCALE) @ hd.head_matrix()
    head_obj.data.transform(xf)
    hair_obj.data.transform(xf)
    flag = head_obj.data.attributes.new("faceNormal", "FLOAT", "POINT")
    flag.data.foreach_set("value", [1.0] * len(head_obj.data.vertices))
    neck = body_obj.data.attributes.new("faceNormal", "FLOAT", "POINT")
    neck.data.foreach_set("value", [2.0 if v.co.z > 1.383 else 0.0 for v in body_obj.data.vertices])

    mesh = c.join([body_obj, head_obj, hair_obj, *pieces], mod.MESH_NAME)
    alba._face_normals(mesh)
    shade = alba._occlusion(mesh)
    c.transform_to_export(mesh)
    c.unwrap_faces(mesh, material_index=0)

    armature = sk.create_armature(layout, grip[1])
    for name in sk.BONE_NAMES:
        if name not in sk.NON_DEFORM and mesh.vertex_groups.get(name) is None:
            mesh.vertex_groups.new(name=name)
    alba._clean_weights(mesh)
    sk.bind(mesh, armature)
    c.write_region_colors(mesh)
    alba._finish_colors(mesh, shade)
    return {"mesh": mesh, "armature": armature, "materials": mats, "layout": layout, "grip": grip, "params": p}


# ---------------------------------------------------------------------------
# Texturas
# ---------------------------------------------------------------------------

def draw_face(path, name, pal, mod):
    """Atlas de la cara con el estilo propio del personaje (y la barba pintada, si la tiene)."""
    original = facepaint.style_for
    facepaint.style_for = lambda who: mod.FACE_STYLE if who == name else original(who)
    try:
        image = facepaint.draw_atlas(path, name, pal, name)
    finally:
        facepaint.style_for = original
    if hasattr(mod, "draw_beard"):
        cell = image.size[1]
        px = np.array(image.pixels[:], np.float32).reshape(cell, cell * facepaint.CELLS, 4)
        cv = facepaint.Canvas(cell, *facepaint.FACE_RANGE)
        mod.draw_beard(cv, pal, mod.FACE_STYLE)
        rgb, a = cv.result(np.zeros(3))
        for k in range(facepaint.CELLS):
            sl = px[:, k * cell:(k + 1) * cell]
            a0 = sl[..., 3]
            na = a + a0 * (1 - a)
            mixed = (rgb * a[..., None] + sl[..., :3] * (a0 * (1 - a))[..., None]) / np.maximum(na, 1e-4)[..., None]
            sl[..., :3] = np.where(na[..., None] > 1e-4, mixed, sl[..., :3])
            sl[..., 3] = na
        image.pixels.foreach_set(px.ravel())
        image.save()
    return image


def paint_hair_strip(path, name, hair_hex, size=1024, seed=7):
    """Tira del pelo (U a lo ancho del mechón, V de la raíz a la punta): raíz oscura, anillo de brillo con
    bordes en zigzag, hebras de pincel y bordes del mechón algo más oscuros. Todos los mechones la comparten."""
    rng = np.random.default_rng(seed)
    base = pt.rgb(hair_hex)
    light = pt.mix(base, np.array([1.0, 0.93, 0.80], np.float32), 0.42)
    dark = base * 0.62
    cv = pt.Canvas(size, size, (0.0, 1.0), (0.0, 1.0))
    def gradient(x, y):
        root = pt.smooth(0.0, 0.30, y)[..., None]
        tip = pt.smooth(0.70, 1.0, y)[..., None]
        col = dark + (base - dark) * root + (light - base) * 0.35 * tip
        return np.broadcast_to(col, (y.shape[0], x.shape[1], 3))

    cv.paint(cv.everywhere(), gradient)
    # Hebras: trazos largos casi verticales, unos más claros y otros más oscuros.
    for _ in range(140):
        x0 = rng.uniform(0.0, 1.0)
        y0, y1 = rng.uniform(-0.05, 0.5), rng.uniform(0.55, 1.05)
        bend = rng.uniform(-0.04, 0.04)
        line = pt.bezier((x0, y0), (x0 + bend, (y0 + y1) / 2), (x0 + bend * 0.5, y1))
        tone = pt.mix(dark, light, rng.uniform(0.0, 0.85))
        cv.paint(cv.shape(pt.brush(line, pt.spindle(rng.uniform(0.004, 0.012)))), tone, opacity=rng.uniform(0.18, 0.40))
    # Anillo de brillo (siempre a la misma altura del mechón), con dientes hacia la raíz y hacia la punta.
    xs = np.linspace(-0.02, 1.02, 27)
    top = [(x, 0.40 + (0.045 if i % 2 else 0.0) + rng.uniform(-0.01, 0.01)) for i, x in enumerate(xs)]
    bottom = [(x, 0.30 - (0.035 if i % 2 else 0.0) + rng.uniform(-0.01, 0.01)) for i, x in enumerate(xs)]
    band = cv.soft(cv.shape(top + bottom[::-1]), 0.006)
    cv.paint(band, light, opacity=0.55)
    # Bordes del mechón (U cerca de 0 y de 1) más oscuros: da volumen.
    cv.paint(cv.everywhere(), dark, clip=lambda x, y: (1 - pt.smooth(0.0, 0.22, np.minimum(x, 1 - x))) * 0.45 + 0 * y)
    rgb, _a = cv.result(base)
    rgba = np.concatenate([rgb, np.ones(rgb.shape[:2] + (1,), np.float32)], axis=2)
    return pt.save_image(name, rgba, path)


def bake_body(mesh, pal, path, name, size=2048):
    """Textura pintada de la ranura Body: color de la región con variaciones de pincel (manchas suaves y trazos
    verticales de los pliegues) y algo más clara en lo que mira hacia arriba; se hornea con Cycles sobre la UV de la
    malla. La oclusión no va aquí: está en el canal G y la aplica el material."""
    scene = bpy.context.scene
    me = mesh.data.copy()
    tmp = bpy.data.objects.new("bakeBody", me)
    scene.collection.objects.link(tmp)
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.material_index != 0], context="FACES")
    bm.to_mesh(me)
    bm.free()
    regions = c.face_values(tmp, c.REGION_ATTRIBUTE)
    lin = [c.hex_to_linear(h) for h in pal]
    attr = me.color_attributes.new("Paint", "FLOAT_COLOR", "CORNER")
    values = np.zeros(len(me.loops) * 4, np.float32)
    for poly in me.polygons:
        col = (*lin[regions[poly.index]], 1.0)
        for li in poly.loop_indices:
            values[li * 4:li * 4 + 4] = col
    attr.data.foreach_set("color", values)
    mat = bpy.data.materials.new("bakePaint")
    me.materials.clear()
    me.materials.append(mat)
    for poly in me.polygons:
        poly.material_index = 0
    image = bpy.data.images.new(name, size, size, alpha=False)
    image.colorspace_settings.name = "sRGB"

    nt = mat.node_tree
    nt.nodes.clear()
    n = nt.nodes.new
    out = n("ShaderNodeOutputMaterial")
    emit = n("ShaderNodeEmission")
    paint_attr = n("ShaderNodeAttribute")
    paint_attr.attribute_name = "Paint"
    geo = n("ShaderNodeNewGeometry")
    blot = n("ShaderNodeTexNoise")
    blot.inputs["Scale"].default_value = 0.16
    blot.inputs["Detail"].default_value = 4.0
    stretch = n("ShaderNodeVectorMath")
    stretch.operation = "MULTIPLY"
    stretch.inputs[1].default_value = (1.0, 1.0, 0.12)
    strokes = n("ShaderNodeTexNoise")
    strokes.inputs["Scale"].default_value = 0.45
    strokes.inputs["Detail"].default_value = 2.0
    sep = n("ShaderNodeSeparateXYZ")
    up = n("ShaderNodeMapRange")
    up.inputs["From Min"].default_value = -1.0
    up.inputs["From Max"].default_value = 1.0
    up.inputs["To Min"].default_value = 0.88
    up.inputs["To Max"].default_value = 1.08
    blot_k = n("ShaderNodeMapRange")
    blot_k.inputs["From Min"].default_value = 0.25
    blot_k.inputs["From Max"].default_value = 0.75
    blot_k.inputs["To Min"].default_value = 0.95
    blot_k.inputs["To Max"].default_value = 1.04
    stroke_k = n("ShaderNodeMapRange")
    stroke_k.inputs["From Min"].default_value = 0.30
    stroke_k.inputs["From Max"].default_value = 0.70
    stroke_k.inputs["To Min"].default_value = 0.95
    stroke_k.inputs["To Max"].default_value = 1.04
    m1 = n("ShaderNodeMath")
    m1.operation = "MULTIPLY"
    m2 = n("ShaderNodeMath")
    m2.operation = "MULTIPLY"
    scale = n("ShaderNodeVectorMath")
    scale.operation = "SCALE"
    tex = n("ShaderNodeTexImage")
    tex.image = image
    link = nt.links.new
    link(geo.outputs["Position"], blot.inputs["Vector"])
    link(geo.outputs["Position"], stretch.inputs[0])
    link(stretch.outputs["Vector"], strokes.inputs["Vector"])
    link(geo.outputs["Normal"], sep.inputs["Vector"])
    link(sep.outputs["Z"], up.inputs["Value"])
    link(blot.outputs["Fac"], blot_k.inputs["Value"])
    link(strokes.outputs["Fac"], stroke_k.inputs["Value"])
    link(up.outputs["Result"], m1.inputs[0])
    link(blot_k.outputs["Result"], m1.inputs[1])
    link(m1.outputs["Value"], m2.inputs[0])
    link(stroke_k.outputs["Result"], m2.inputs[1])
    link(paint_attr.outputs["Color"], scale.inputs[0])
    link(m2.outputs["Value"], scale.inputs["Scale"])
    link(scale.outputs["Vector"], emit.inputs["Color"])
    link(emit.outputs["Emission"], out.inputs["Surface"])
    nt.nodes.active = tex

    engine = scene.render.engine
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 1
    scene.render.bake.margin = 12
    scene.render.bake.use_clear = True
    for o in bpy.context.view_layer.objects:
        o.select_set(False)
    tmp.select_set(True)
    bpy.context.view_layer.objects.active = tmp
    bpy.ops.object.bake(type="EMIT")
    scene.render.engine = engine
    os.makedirs(os.path.dirname(path), exist_ok=True)
    image.filepath_raw = path
    image.file_format = "PNG"
    image.save()
    bpy.data.objects.remove(tmp)
    bpy.data.meshes.remove(me)
    bpy.data.materials.remove(mat)
    return image


def _material_with_image(mat, image):
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfDiffuse")
    tex = nt.nodes.new("ShaderNodeTexImage")
    tex.image = image
    nt.links.new(tex.outputs["Color"], bsdf.inputs["Color"])
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])


def texture_names(mod, variants):
    names = [f"T_{mod.TAG}_Face" if len(variants) == 1 else f"T_{mod.TAG}_Face_{v}" for v, _pal in variants]
    if mod.PAINTED:
        names += [f"T_{mod.TAG}_Body", f"T_{mod.TAG}_Hair"]
    return names


def build_character(mod, variants, export_dir):
    """Construye la malla, el esqueleto y las texturas. `variants`: [(nombre, paleta)]; la primera es la base.
    Un módulo con `construct` hace su propia malla y sus texturas (Oren); los demás usan el cuerpo y la cabeza comunes."""
    if hasattr(mod, "construct"):
        return mod.construct(variants, export_dir)
    result = assemble(mod)
    mesh, mats = result["mesh"], result["materials"]
    path = lambda n: os.path.join(export_dir, f"{n}.png")
    names = texture_names(mod, variants)
    faces = [draw_face(path(n), n, pal, mod) for n, (_v, pal) in zip(names, variants)]
    base_pal = variants[0][1]
    images = {"Face": faces[0]}
    if mod.PAINTED:
        images["Body"] = bake_body(mesh, base_pal, path(names[-2]), names[-2])
        images["Hair"] = paint_hair_strip(path(names[-1]), names[-1], base_pal[c.HAIR])
        for m in mats:
            _material_with_image(m, images[m.name.split(".")[0]])
    else:
        alba._source_materials(mats, faces[0])
    result.update(textures=[path(n) for n in names], faces=faces, images=images)
    return result


# ---------------------------------------------------------------------------
# Vistas previas
# ---------------------------------------------------------------------------

def _prepare_preview(mod, mesh, pal, face_image, images):
    pv.write_preview_colors(mesh, pal)
    for m in mesh.data.materials:
        key = m.name.split(".")[0]
        if key == "Face":
            pv.toon_face_material(m, face_image, pal[c.SKIN])
        elif mod.PAINTED and images.get(key) is not None:
            pv.toon_painted_material(m, images[key])
        elif not m.name.startswith(pv.OUTLINE_MATERIAL):
            pv.toon_vertex_material(m)


def _anim_frames(bld, out_root, arm, names):
    path = os.path.join(out_root, bld.MODELS["Anims"]["blend"])
    if not os.path.isfile(path):
        return {}
    with bpy.data.libraries.load(path, link=False) as (src, dst):
        dst.actions = [n for n in src.actions if n in names]
    return {a.name: a for a in dst.actions}


def previews(mod, bld, out_dir, out_root, arm, mesh, variants, faces, images, scale):
    tag = mod.TAG.lower()
    paths = []
    sk.rest_pose(arm)
    _prepare_preview(mod, mesh, variants[0][1], faces[0], images)
    pv.add_outline(mesh, 0.30)
    for view, angle in (("front", 0), ("threequarter", 35), ("side", 90), ("back", 180)):
        paths.append(pv.shoot(os.path.join(out_dir, f"{tag}-{view}.png"), angle, (0, 0, 87), 560, size=(720, 1000)))
    face_mat = next(m for m in mesh.data.materials if m.name.startswith("Face"))
    strip = []
    for k in range(3):
        pv.set_expression(face_mat, k)
        strip.append(pv.shoot(os.path.join(out_dir, f"_face{k}.png"), 18, (0, 0, 151.5), 76, size=(600, 600)))
    pv.set_expression(face_mat, 0)
    paths.append(pv.compose_horizontal(strip, os.path.join(out_dir, f"{tag}-face-expressions.png")))
    layout, grip, rp = twin_rig()
    sk.apply_pose(arm, alba.relaxed_pose({"layout": layout, "grip": grip, "params": rp}))
    paths.append(pv.shoot(os.path.join(out_dir, f"{tag}-relaxed.png"), 28, (0, 0, 87), 560, size=(720, 1000)))
    sk.rest_pose(arm)
    # Ropa con los clips compartidos (ver que el delantal o la túnica no se atraviesan al andar y correr).
    actions = _anim_frames(bld, out_root, arm, ("A_Walk", "A_Run"))
    cells = []
    for name, frames in (("A_Walk", (0, 6, 11, 17)), ("A_Run", (0, 4, 8, 12))):
        if name not in actions:
            continue
        bld.set_action(arm, actions[name])
        for f in frames:
            bpy.context.scene.frame_set(f)
            cells.append(pv.shoot(os.path.join(out_dir, f"_cell{name}{f}.png"), 70, (0, 0, 85), 520, size=(360, 560)))
    if cells:
        paths.append(pv.compose_horizontal(cells, os.path.join(out_dir, f"{tag}-walk-run.png")))
    if arm.animation_data:
        arm.animation_data.action = None
    sk.rest_pose(arm)
    if len(variants) > 1:
        shots = []
        for k, (v, pal) in enumerate(variants):
            _prepare_preview(mod, mesh, pal, faces[k], images)
            shots.append(pv.shoot(os.path.join(out_dir, f"_var{k}.png"), 25, (0, 0, 87), 560, size=(720, 1000)))
        paths.append(pv.compose_horizontal(shots, os.path.join(out_dir, f"{tag}-variants.png")))
        _prepare_preview(mod, mesh, variants[0][1], faces[0], images)
    # Junto a Alba, con la escala de cada uno en el juego.
    if os.path.isfile(os.path.join(out_root, bld.MODELS["Alba"]["blend"])):
        a_arm, a_mesh = bld.append_character(out_root, "Alba")
        bld._prepare_character_preview(a_mesh, bld.palette_for_repo_cache["Alba"], "T_Alba_Face")
        a_arm.location = (0, 55, 0)
        arm.location = (0, -35, 0)
        arm.scale = (scale, scale, scale)
        bpy.context.view_layer.update()
        paths.append(pv.shoot(os.path.join(out_dir, f"{tag}-with-alba.png"), 12, (0, 10, 92), 640, size=(1100, 1000)))
        arm.location = (0, 0, 0)
        arm.scale = (1, 1, 1)
    return paths


# ---------------------------------------------------------------------------
# Comprobaciones
# ---------------------------------------------------------------------------

def _rest(bld, path):
    bld.import_fbx(path)
    arm = next((o for o in bpy.data.objects if o.type == "ARMATURE"), None)
    if arm is None:
        return [], {}
    return [b.name for b in arm.data.bones], {b.name: (b.head_local.copy(), b.tail_local.copy()) for b in arm.data.bones}


def skeleton_check(bld, fbx, out_root, report):
    """Misma lista, orden y pose de referencia que SK_Ciro (y por tanto que Alba): reutiliza los clips A_*."""
    ref_path = os.path.join(out_root, bld.MODELS["Ciro"]["fbx"])
    errors = report.setdefault("errors", [])
    if not os.path.isfile(ref_path):
        errors.append("falta SK_Ciro.fbx para comparar el esqueleto común")
    else:
        mine, mine_rest = _rest(bld, fbx)
        ref, ref_rest = _rest(bld, ref_path)
        report["same_skeleton_as_twins"] = mine == ref
        if mine != ref:
            errors.append("la lista u orden de huesos no es la de los gemelos")
        diff = 0.0
        for k, (h, t) in mine_rest.items():
            if k in ref_rest:
                diff = max(diff, (h - ref_rest[k][0]).length, (t - ref_rest[k][1]).length)
        report["rest_pose_max_diff_cm"] = round(diff, 3)
        if diff > 0.05:
            errors.append(f"la pose de referencia difiere de la de los gemelos ({diff:.2f} cm)")
    report["ok"] = not errors


def run(args, spec, repo, out_root, report, bld):
    mod = __import__(spec["module_name"])
    rows = read_npcs(repo)
    variants = mod.variants(rows)
    scale = height_scale(rows[variants[0][0]]) if variants[0][0] in rows else 1.0
    blend = os.path.join(out_root, spec["blend"])
    fbx = os.path.join(out_root, spec["fbx"])
    export_dir = os.path.join(out_root, "Art", "export")
    names = texture_names(mod, variants)
    if args.mode == "generate":
        c.reset_scene()
        result = build_character(mod, variants, export_dir)
        c.save_blend(blend)
        c.export_fbx(fbx, [result["armature"], result["mesh"]])
        arm, mesh, faces, images = result["armature"], result["mesh"], result["faces"], result["images"]
    else:
        if not os.path.isfile(blend):
            raise RuntimeError(f"No existe {blend}")
        bpy.ops.wm.open_mainfile(filepath=blend)
        arm, meshes = bld.scene_objects()
        mesh = next(m for m in meshes if m.name == mod.MESH_NAME)
        if args.mode == "export":
            c.export_fbx(fbx, [arm, mesh])
        load = lambda n: bpy.data.images.get(n) or bpy.data.images.load(os.path.join(export_dir, f"{n}.png"))
        faces = [load(n) for n in names[:len(variants)]]
        images = {"Face": faces[0]}
        if mod.PAINTED:
            images.update(Body=load(names[-2]), Hair=load(names[-1]))
    report["variants"] = [v for v, _pal in variants]
    if args.previews:
        report["previews"] = previews(mod, bld, os.path.abspath(args.previews), out_root, arm, mesh, variants, faces,
                                      images, scale)
    if args.mode != "previews":
        report.update(bld.verify(args.model, fbx, [os.path.join(export_dir, f"{n}.png") for n in names], out_root))
        skeleton_check(bld, fbx, out_root, report)
    else:
        report["ok"] = True
