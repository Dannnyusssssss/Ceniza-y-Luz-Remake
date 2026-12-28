"""Tubería común de los enemigos (SK_<Nombre>, A_<Nombre>_<Clip>) y del proyectil (SM_TiradorProjectile).

Cada módulo de enemigo define:
  NAME, BONES = [(hueso, cabeza, cola, padre, deforma)] en espacio de diseño (m, mira a -Y),
  build(b) -> rellena un `common.Builder` (con pesos por pieza, ver `part`),
  clips(timing) -> {clip: {"frames", "loop", "keys": [(fracción, pose)], "impact"?: (desde, hasta)}}.
Una pose es {hueso: {"rot": (cabeceo, alabeo, guiñada) grados, "loc": (x, y, z) m, "scale": (x, y, z)}} en ejes
de diseño y relativa al padre: cabeceo + = la punta del hueso hacia delante (-Y) en huesos que suben y hacia
atrás en huesos que bajan (giro sobre +X), alabeo + = hacia su izquierda (+X), guiñada + = girar hacia su
izquierda. La escala va en los ejes locales del hueso (Y a lo largo del hueso).

Colores: Data/Enemies.csv (BodyColor, AccentColor, GlowColor) -> paleta de regiones (`enemy_palette`). Las caras de
las regiones que brillan (Eyes, Boots y el brillo blanco Skin) van en la ranura "Glow"; el resto en "Body".
"""

import csv
import math
import os
from contextlib import contextmanager

import bmesh
import bpy
from mathutils import Euler, Vector

import common as c
import preview as pv

FPS = c.FPS
# Significado de cada región en los enemigos (índices comunes del color de vértice).
BODY, BELLY, TOP, WISP, WISP_TIP = c.OUTFIT, c.OUTFIT_DARK, c.ACCENT, c.CLOTH, c.PANTS
GLOW, PUPIL, GLINT, EMBER, ROCK, FANG, BROW, BLUSH = (c.EYES, c.IRIS, c.SKIN, c.BOOTS, c.HAIR, c.BLADE, c.HILT,
                                                      c.GUARD)
GLOW_REGIONS = {c.SKIN, c.EYES, c.BOOTS}
MATERIALS = ("Body", "Glow")
CLIP_ORDER = ("Idle", "Move", "Windup", "Attack", "Stagger", "Spawn")
BUDGET = {"triangles": 25000, "materials": 4, "bones": 40, "texture": 2048}
PROP_BUDGET = {"triangles": 5000, "materials": 2, "bones": 0, "texture": 0}


# ---------------------------------------------------------------------------
# Datos
# ---------------------------------------------------------------------------

def read_enemies(path):
    with open(path, encoding="utf-8", newline="") as f:
        rows = {r["Name"]: r for r in csv.DictReader(f)}
    for name, row in rows.items():
        for col in ("BodyColor", "AccentColor", "GlowColor"):
            v = row[col].strip()
            if len(v) != 7 or not v.startswith("#"):
                raise ValueError(f"Color no válido en Enemies.csv ({name}.{col}): {v}")
            int(v[1:], 16)
    return rows


def read_balance(path):
    with open(path, encoding="utf-8", newline="") as f:
        return {r["Name"]: float(r["Value"]) for r in csv.DictReader(f)}


def frames_of(seconds):
    return int(math.floor(seconds * FPS + 0.5))


def timing(row, balance):
    """Duraciones en fotogramas: Windup, Attack = Active + Recover (impacto a ImpactDelay del inicio de Active), Stagger, Spawn."""
    windup, active, recover = float(row["Windup"]), float(row["Active"]), float(row["Recover"])
    return {
        "windup_s": windup, "attack_s": active + recover, "active_s": active, "impact": frames_of(float(row["ImpactDelay"])),
        "stagger_s": balance["Enemy.Stagger"], "spawn_s": balance["Enemy.SpawnTime"],
        "windup": frames_of(windup), "attack": frames_of(active + recover), "active": frames_of(active),
        "stagger": frames_of(balance["Enemy.Stagger"]), "spawn": frames_of(balance["Enemy.SpawnTime"]),
    }


def _mix(a, b, t):
    return tuple(x + (y - x) * t for x, y in zip(a, b))


def _hex(rgb):
    return "#" + "".join(f"{max(0, min(255, round(v * 255))):02x}" for v in rgb)


def enemy_palette(row, module=None):
    """Color de cada región a partir de las tres columnas (mezclas en sRGB; documentado en docs/ART.md).

    Solo para las vistas previas. `module.REGION_COLORS` {región: color} cambia las que el enemigo usa para otra cosa.
    """
    body = c.hex_to_srgb(row["BodyColor"])
    accent = c.hex_to_srgb(row["AccentColor"])
    glow = c.hex_to_srgb(row["GlowColor"])
    white = (1.0, 1.0, 1.0)
    pal = ["#808080"] * 13
    pal[c.OUTFIT] = _hex(body)
    pal[c.OUTFIT_DARK] = _hex(tuple(v * 0.62 for v in body))
    pal[c.ACCENT] = _hex(_mix(body, white, 0.22))
    pal[c.CLOTH] = _hex(accent)
    pal[c.PANTS] = _hex(_mix(accent, white, 0.35))
    pal[c.HAIR] = _hex(tuple(v * 0.78 for v in body))
    pal[c.HILT] = _hex(tuple(v * 0.45 for v in body))
    pal[c.GUARD] = _hex(_mix(body, c.hex_to_srgb("#c070a0"), 0.35))
    pal[c.EYES] = _hex(glow)
    pal[c.BOOTS] = _hex(glow)
    pal[c.SKIN] = "#fff8e6"
    pal[c.IRIS] = "#1a1226"
    pal[c.BLADE] = "#e8dfcf"
    for region, color in getattr(module, "REGION_COLORS", {}).items():
        pal[region] = color
    return pal


# ---------------------------------------------------------------------------
# Malla y pesos
# ---------------------------------------------------------------------------

@contextmanager
def part(b, weights):
    """Todo lo que se construye dentro lleva estos pesos: un hueso o una función co -> {hueso: peso}."""
    start = len(b.bm.verts)
    yield
    b.bm.verts.ensure_lookup_table()
    for i in range(start, len(b.bm.verts)):
        v = b.bm.verts[i]
        b.set_weights(v, weights(v.co) if callable(weights) else {weights: 1.0})


def blend(a, b_, t):
    """Pesos entre dos huesos (t = 0 todo `a`, 1 todo `b_`)."""
    t = max(0.0, min(1.0, t))
    return {a: 1.0 - t, b_: t}


def ramp(x, x0, x1):
    t = max(0.0, min(1.0, (x - x0) / (x1 - x0)))
    return t * t * (3 - 2 * t)


def stone_normals(obj):
    """Normales con peso por área: la cara ancha manda en sus vértices y el bisel absorbe el giro (piedra tallada)."""
    me = obj.data
    total = [Vector((0.0, 0.0, 0.0)) for _ in me.vertices]
    for poly in me.polygons:
        for i in poly.vertices:
            total[i] += poly.normal * poly.area ** 2
    me.normals_split_custom_set_from_vertices([n.normalized() for n in total])
    me.update()


def finish_mesh(b, name, stone=False):
    bmesh.ops.recalc_face_normals(b.bm, faces=b.bm.faces)
    if stone:
        bmesh.ops.triangulate(b.bm, faces=[f for f in b.bm.faces if len(f.verts) > 4])
    obj = b.to_object(name)
    c.ensure_attributes(obj)
    for mname in MATERIALS:
        obj.data.materials.append(bpy.data.materials.get(mname) or bpy.data.materials.new(mname))
    regions = c.face_values(obj, c.REGION_ATTRIBUTE)
    for poly in obj.data.polygons:
        poly.material_index = 1 if regions[poly.index] in GLOW_REGIONS else 0
    c.transform_to_export(obj)
    for k in range(len(MATERIALS)):
        c.unwrap_faces(obj, material_index=k)
    c.write_region_colors(obj)
    if stone:
        stone_normals(obj)
    return obj


# ---------------------------------------------------------------------------
# Esqueleto y poses
# ---------------------------------------------------------------------------

def make_armature(bones):
    data = bpy.data.armatures.new("Armature")
    arm = bpy.data.objects.new("Armature", data)
    bpy.context.scene.collection.objects.link(arm)
    view_layer = bpy.context.view_layer
    for o in view_layer.objects:
        o.select_set(False)
    view_layer.objects.active = arm
    arm.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    for name, head, tail, parent, deform in bones:
        eb = data.edit_bones.new(name)
        eb.head = c.to_export(head)
        eb.tail = c.to_export(tail)
        d = (eb.tail - eb.head).normalized()
        eb.align_roll(Vector((0, 0, 1)) if abs(d.z) < 0.9 else Vector((1, 0, 0)))
        eb.use_deform = deform
        if parent:
            eb.parent = data.edit_bones[parent]
            eb.use_connect = False
    bpy.ops.object.mode_set(mode="OBJECT")
    for pb in arm.pose.bones:
        pb.rotation_mode = "QUATERNION"
    return arm


def bind(mesh, arm):
    mesh.parent = arm
    mod = mesh.modifiers.new("Armature", "ARMATURE")
    mod.object = arm


def rest_pose(arm):
    for pb in arm.pose.bones:
        pb.rotation_quaternion = (1, 0, 0, 0)
        pb.location = (0, 0, 0)
        pb.scale = (1, 1, 1)


def _channels(pose, names):
    """Pose -> lista plana de 9 valores por hueso (giro, posición, escala)."""
    out = []
    for n in names:
        s = pose.get(n, {})
        out += list(s.get("rot", (0.0, 0.0, 0.0))) + list(s.get("loc", (0.0, 0.0, 0.0))) + list(s.get("scale", (1.0, 1.0, 1.0)))
    return out


def _sample(keys, names, t, loop):
    """Interpola las poses clave (Catmull-Rom; en ciclo, envuelve) en t ∈ [0, 1]."""
    times = [k[0] for k in keys]
    vals = [_channels(k[1], names) for k in keys]
    n = len(keys)
    if t <= times[0]:
        return vals[0]
    if t >= times[-1]:
        return vals[-1]
    i = max(j for j in range(n - 1) if times[j] <= t)
    u = (t - times[i]) / max(times[i + 1] - times[i], 1e-6)

    def at(j):
        if loop:
            # el último fotograma clave repite el primero: se salta al envolver
            return vals[j % (n - 1)]
        return vals[max(0, min(n - 1, j))]

    p0, p1, p2, p3 = at(i - 1), vals[i], vals[i + 1], at(i + 2)
    return [0.5 * ((2 * b) + (-a + c2) * u + (2 * a - 5 * b + 4 * c2 - d) * u * u + (-a + 3 * b - 3 * c2 + d) * u ** 3)
            for a, b, c2, d in zip(p0, p1, p2, p3)]


def apply_channels(arm, names, vals):
    for k, n in enumerate(names):
        pb = arm.pose.bones[n]
        v = vals[k * 9:(k + 1) * 9]
        r = pb.bone.matrix_local.to_quaternion()
        qd = Euler([math.radians(a) for a in v[0:3]], "XYZ").to_quaternion()
        qe = c.EXPORT_ROT @ qd @ c.EXPORT_ROT.inverted()
        pb.rotation_quaternion = r.inverted() @ qe @ r
        pb.location = r.inverted() @ (c.EXPORT_ROT @ Vector(v[3:6]) * c.EXPORT_SCALE)
        pb.scale = v[6:9]


def apply_pose(arm, pose):
    names = [pb.name for pb in arm.pose.bones]
    apply_channels(arm, names, _channels(pose, names))


def bake_clip(arm, action_name, clip):
    """Una clave por fotograma en todos los huesos (0..frames; en ciclo el último repite el primero)."""
    names = [pb.name for pb in arm.pose.bones]
    action = bpy.data.actions.new(action_name)
    action.use_fake_user = True
    arm.animation_data_create()
    arm.animation_data.action = action
    frames = clip["frames"]
    prev = {}
    for f in range(frames + 1):
        vals = _sample(clip["keys"], names, f / frames, clip["loop"])
        apply_channels(arm, names, vals)
        for pb in arm.pose.bones:
            q = pb.rotation_quaternion.copy()
            if pb.name in prev and prev[pb.name].dot(q) < 0:
                q.negate()
                pb.rotation_quaternion = q
            prev[pb.name] = q
            pb.keyframe_insert("rotation_quaternion", frame=f, group=pb.name)
            pb.keyframe_insert("location", frame=f, group=pb.name)
            pb.keyframe_insert("scale", frame=f, group=pb.name)
    if "impact" in clip:
        action.pose_markers.new("Impact").frame = int(clip["impact"][0])
        action.pose_markers.new("ActiveEnd").frame = int(clip["impact"][1])
    if action.slots and arm.animation_data.action_slot is None:
        arm.animation_data.action_slot = action.slots[0]
    return action


def set_action(arm, action):
    arm.animation_data_create()
    arm.animation_data.action = action
    if action and action.slots and arm.animation_data.action_slot is None:
        arm.animation_data.action_slot = action.slots[0]


# ---------------------------------------------------------------------------
# Exportación y comprobación
# ---------------------------------------------------------------------------

def export_anim_fbx(path, arm, action, frames):
    scene = bpy.context.scene
    set_action(arm, action)
    scene.frame_start, scene.frame_end = 0, frames
    for o in bpy.context.view_layer.objects:
        o.select_set(False)
    arm.select_set(True)
    bpy.context.view_layer.objects.active = arm
    os.makedirs(os.path.dirname(path), exist_ok=True)
    bpy.ops.export_scene.fbx(
        filepath=path, use_selection=True, object_types={"ARMATURE"}, apply_unit_scale=True,
        apply_scale_options="FBX_SCALE_NONE", global_scale=1.0, axis_forward="-Z", axis_up="Y",
        bake_space_transform=False, add_leaf_bones=False, primary_bone_axis="Y", secondary_bone_axis="X",
        armature_nodetype="NULL", use_armature_deform_only=False, bake_anim=True, bake_anim_use_all_bones=True,
        bake_anim_use_nla_strips=False, bake_anim_use_all_actions=False, bake_anim_force_startend_keying=True,
        bake_anim_step=1.0, bake_anim_simplify_factor=0.0, use_custom_props=False, path_mode="STRIP",
    )
    c.strip_source_path(path)


def import_fbx(path):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.scale_length = 0.01
    bpy.ops.import_scene.fbx(filepath=path, use_custom_normals=True, colors_type="SRGB")


def mesh_lowest(arm, mesh, action, frames, step=None):
    set_action(arm, action)
    lows = []
    for f in range(0, frames + 1, step or max(1, frames // 10)):
        bpy.context.scene.frame_set(f)
        dg = bpy.context.evaluated_depsgraph_get()
        ev = mesh.evaluated_get(dg)
        me = ev.to_mesh()
        mw = ev.matrix_world
        lows.append(min((mw @ v.co).z for v in me.vertices))
        ev.to_mesh_clear()
    return min(lows)


def verify_mesh(spec, fbx_path):
    """Reimporta el FBX de la malla: triángulos, ranuras, regiones, huesos, pesos, tamaño y orientación."""
    import_fbx(fbx_path)
    arms = [o for o in bpy.data.objects if o.type == "ARMATURE"]
    meshes = [o for o in bpy.data.objects if o.type == "MESH"]
    errors = []
    budget = spec["budget"]
    rep = {"fbx": fbx_path}
    rep["triangles"] = sum(sum(len(p.vertices) - 2 for p in m.data.polygons) for m in meshes)
    mats = sorted({ms.material.name.split(".")[0] for m in meshes for ms in m.material_slots if ms.material})
    rep["materials"] = mats
    if mats != sorted(MATERIALS):
        errors.append(f"materiales {mats}, se esperaban {sorted(MATERIALS)}")
    if rep["triangles"] > budget["triangles"]:
        errors.append(f"{rep['triangles']} triángulos > {budget['triangles']}")
    if len(mats) > budget["materials"]:
        errors.append("demasiados materiales")
    invalid = corners = 0
    used = set()
    glow_x = []
    for m in meshes:
        attr = m.data.color_attributes.get(c.COLOR_ATTRIBUTE) or (m.data.color_attributes[0] if m.data.color_attributes else None)
        if attr is None:
            errors.append(f"{m.name}: sin color de vértice")
            continue
        vals = [0.0] * (len(attr.data) * 4)
        attr.data.foreach_get("color_srgb", vals)
        for k in range(0, len(vals), 4):
            raw = vals[k] * 255.0
            idx = round(raw / 16.0)
            corners += 1
            if abs(raw - idx * 16) > 0.51 or not 0 <= idx <= 12:
                invalid += 1
            else:
                used.add(idx)
        for poly in m.data.polygons:
            if round(vals[poly.loop_indices[0] * 4] * 255 / 16) == c.EYES:
                glow_x.append((m.matrix_world @ poly.center).x)
        slot_glow = [ms.material.name.startswith("Glow") for ms in m.material_slots]
        wrong = 0
        for poly in m.data.polygons:
            region = round(vals[poly.loop_indices[0] * 4] * 255 / 16)
            if slot_glow[poly.material_index] != (region in GLOW_REGIONS):
                wrong += 1
        if wrong:
            errors.append(f"{wrong} caras en la ranura equivocada (Glow solo para regiones que brillan)")
    rep["corners"] = corners
    rep["invalid_region_corners"] = invalid
    rep["regions_used"] = sorted(used)
    if invalid:
        errors.append(f"{invalid} esquinas con región no válida")
    if spec["kind"] == "enemy":
        if len(arms) != 1:
            errors.append(f"{len(arms)} esqueletos")
            rep["bones"] = 0
        else:
            names = [bn.name for bn in arms[0].data.bones]
            rep["bones"] = len(names)
            rep["bone_order"] = names
            expected = [bn[0] for bn in spec["module"].BONES]
            if sorted(names) != sorted(expected):
                errors.append(f"huesos {names}, se esperaban {expected}")
            if len(names) > budget["bones"]:
                errors.append("demasiados huesos")
            unweighted = over = 0
            for m in meshes:
                for v in m.data.vertices:
                    ws = [g for g in v.groups if g.weight > 1e-4]
                    unweighted += not ws
                    over += len(ws) > 4
            rep["unweighted_vertices"] = unweighted
            rep["vertices_over_4_influences"] = over
            if unweighted:
                errors.append(f"{unweighted} vértices sin peso")
            if over:
                errors.append(f"{over} vértices con más de 4 huesos")
    else:
        rep["bones"] = len(arms)
        if arms:
            errors.append("el proyectil no debe llevar esqueleto")
    coords = [m.matrix_world @ v.co for m in meshes for v in m.data.vertices]
    lo = Vector((min(p.x for p in coords), min(p.y for p in coords), min(p.z for p in coords)))
    hi = Vector((max(p.x for p in coords), max(p.y for p in coords), max(p.z for p in coords)))
    size = hi - lo
    rep["size_cm"] = {"x": round(size.x, 1), "y": round(size.y, 1), "z": round(size.z, 1), "zmin": round(lo.z, 1)}
    h0, h1 = spec["height"]
    if not h0 <= size.z <= h1:
        errors.append(f"alto {size.z:.1f} cm fuera de {h0}-{h1}")
    z0, z1 = spec["zmin"]
    if not z0 <= lo.z <= z1:
        errors.append(f"punto más bajo a {lo.z:.1f} cm (se esperaba {z0}-{z1})")
    if spec["kind"] == "enemy":
        center = (lo.x + hi.x) / 2
        facing = "+X" if glow_x and sum(glow_x) / len(glow_x) > center else "?"
        rep["facing"] = facing
        if facing != "+X":
            errors.append("los ojos no miran hacia +X")
    rep["errors"] = errors
    return rep


def verify_clip(path, bone_names, expected_frames):
    import_fbx(path)
    errors = []
    arm = next((o for o in bpy.data.objects if o.type == "ARMATURE"), None)
    names = [bn.name for bn in arm.data.bones] if arm else []
    act = arm.animation_data.action if arm and arm.animation_data else None
    fr = act.frame_range if act else (0, 0)
    length = fr[1] - fr[0]
    root_moves = False
    if act:
        bpy.context.scene.frame_set(int(fr[0]))
        r0 = arm.pose.bones["root"].matrix.translation.copy()
        for f in range(int(fr[0]), int(fr[1]) + 1, 2):
            bpy.context.scene.frame_set(f)
            if (arm.pose.bones["root"].matrix.translation - r0).length > 0.01:
                root_moves = True
    if names != bone_names:
        errors.append(f"{os.path.basename(path)}: huesos distintos de la malla")
    if abs(length - expected_frames) > 1.0:
        errors.append(f"{os.path.basename(path)} dura {length} fotogramas, se esperaban {expected_frames}")
    if root_moves:
        errors.append(f"{os.path.basename(path)} mueve la raíz")
    return {"fbx_frames": round(length, 2), "root_motion": root_moves}, errors


# ---------------------------------------------------------------------------
# Vistas previas
# ---------------------------------------------------------------------------

def prepare_preview(obj, palette, outline):
    pv.write_preview_colors(obj, palette)
    pv.toon_vertex_material(obj.data.materials[0])
    pv.toon_vertex_material(obj.data.materials[1], emission=1.2)
    pv.add_outline(obj, outline)


def contact_sheet(out_path, arm, actions, clips, view, cell=(300, 340), shoot=None):
    """Una fila por clip con 6 fotogramas; la banda inferior se pinta naranja en la ventana de impacto. `shoot` = otra cámara."""
    import numpy as np

    angle, target, dist, elev = view
    rows = []
    for name in CLIP_ORDER:
        clip = clips[name]
        set_action(arm, actions[name])
        n = clip["frames"]
        picks = sorted({int(round(n * k / 5)) for k in range(6)})
        keep = set()
        if "impact" in clip:
            keep = {clip["impact"][0], max(1, clip["impact"][1] // 2), clip["impact"][1]}
            picks = sorted(set(picks) | keep)
            while len(picks) > 6:
                picks.remove(next(p for p in reversed(picks[:-1]) if p not in keep))
        cells = []
        for f in picks:
            bpy.context.scene.frame_set(f)
            path = os.path.join(os.path.dirname(out_path), f"_cell{f}.png")
            (shoot or pv.shoot)(path, angle, target, dist, size=cell, elevation_deg=elev, lens=60)
            img = bpy.data.images.load(path)
            w, h = img.size
            px = np.empty(w * h * 4, dtype=np.float32)
            img.pixels.foreach_get(px)
            px = px.reshape(h, w, 4)
            band = (0.35, 0.35, 0.38)
            if "impact" in clip and clip["impact"][0] <= f <= clip["impact"][1]:
                band = (0.95, 0.55, 0.15)
            px[:10, :, :3] = band
            px[:, -2:, :3] = 0.1
            cells.append(px)
            bpy.data.images.remove(img)
            os.remove(path)
        rows.append(np.concatenate(cells, axis=1))
    sheet = np.concatenate(list(reversed(rows)), axis=0)
    h, w = sheet.shape[:2]
    out = bpy.data.images.new("sheet", w, h, alpha=False)
    out.pixels.foreach_set(sheet.ravel())
    out.filepath_raw = out_path
    out.file_format = "PNG"
    out.save()
    bpy.data.images.remove(out)
    set_action(arm, None)
    rest_pose(arm)
    return out_path


# ---------------------------------------------------------------------------
# Punto de entrada (lo llama build.py)
# ---------------------------------------------------------------------------

def generate(spec, repo, out_root, report):
    mod = spec["module"]
    c.reset_scene()
    rows = read_enemies(os.path.join(repo, "Data", "Enemies.csv"))
    row = rows[spec["row"]]
    b = c.Builder()
    mod.build(b)
    mesh = finish_mesh(b, spec["mesh"], getattr(mod, "STONE_NORMALS", False))
    result = {"mesh": mesh, "armature": None, "actions": {}, "clips": {}, "palette": enemy_palette(row, mod)}
    if spec["kind"] != "enemy":
        return result
    arm = make_armature(mod.BONES)
    bind(mesh, arm)
    t = timing(row, read_balance(os.path.join(repo, "Data", "Balance.csv")))
    clips = mod.clips(t)
    expected = {"Windup": t["windup_s"], "Attack": t["attack_s"], "Stagger": t["stagger_s"], "Spawn": t["spawn_s"]}
    errors = []
    info = {}
    for name in CLIP_ORDER:
        clip = clips[name]
        if name in expected and clip["frames"] != frames_of(expected[name]):
            errors.append(f"{name}: {clip['frames']} fotogramas no cuadran con {expected[name]} s")
        action = bake_clip(arm, f"A_{spec['row']}_{name}", clip)
        result["actions"][name] = action
        entry = {"frames": clip["frames"], "seconds": round(clip["frames"] / FPS, 3), "loop": clip["loop"]}
        if name in expected:
            entry["csv_seconds"] = round(expected[name], 3)
        if "impact" in clip:
            entry["impact_frame"] = clip["impact"][0]
            entry["active_end_frame"] = clip["impact"][1]
        low = mesh_lowest(arm, mesh, action, clip["frames"])
        entry["mesh_lowest_cm"] = round(low, 1)
        if low < spec["zmin"][0] - 3.0:
            errors.append(f"{name}: la malla baja a {low:.1f} cm")
        info[name] = entry
    set_action(arm, None)
    rest_pose(arm)
    result["armature"] = arm
    result["clips"] = clips
    report["clips"] = info
    report.setdefault("errors", []).extend(errors)
    return result


def export_all(spec, out_root, result):
    mesh, arm = result["mesh"], result["armature"]
    fbx = os.path.join(out_root, spec["fbx"])
    if arm:
        set_action(arm, None)
        rest_pose(arm)
    c.export_fbx(fbx, ([arm] if arm else []) + [mesh])
    paths = {}
    for name, action in result["actions"].items():
        path = os.path.join(out_root, "Art", "export", f"A_{spec['row']}_{name}.fbx")
        export_anim_fbx(path, arm, action, result["clips"][name]["frames"])
        paths[name] = path
    if arm:
        set_action(arm, None)
        rest_pose(arm)
    return fbx, paths


def load_blend(spec, out_root, repo):
    """Abre el .blend (retocado a mano o para vistas previas) y recupera malla, esqueleto, acciones y clips."""
    blend = os.path.join(out_root, spec["blend"])
    if not os.path.isfile(blend):
        raise RuntimeError(f"No existe {blend}")
    bpy.ops.wm.open_mainfile(filepath=blend)
    mesh = bpy.data.objects[spec["mesh"]]
    arm = bpy.data.objects.get("Armature")
    rows = read_enemies(os.path.join(repo, "Data", "Enemies.csv"))
    row = rows[spec["row"]]
    result = {"mesh": mesh, "armature": arm, "actions": {}, "clips": {}, "palette": enemy_palette(row, spec["module"])}
    if spec["kind"] == "enemy":
        clips = spec["module"].clips(timing(row, read_balance(os.path.join(repo, "Data", "Balance.csv"))))
        result["clips"] = clips
        for name in CLIP_ORDER:
            result["actions"][name] = bpy.data.actions[f"A_{spec['row']}_{name}"]
    return result


def previews(spec, result, out_dir):
    mod = spec["module"]
    mesh, arm = result["mesh"], result["armature"]
    prepare_preview(mesh, result["palette"], spec["outline"])
    tag = spec["module_name"]
    angle_t, target, dist, elev = mod.VIEW
    paths = [pv.shoot(os.path.join(out_dir, f"{tag}-{v}.png"), a, target, dist, size=(720, 860), elevation_deg=elev,
                      lens=60) for v, a in (("front", 0), ("threequarter", angle_t), ("side", 90))]
    if arm:
        paths.append(contact_sheet(os.path.join(out_dir, f"{tag}-clips.png"), arm, result["actions"], result["clips"],
                                   mod.VIEW))
    return paths


def run(args, spec, repo, out_root, report):
    errors = []
    report["errors"] = errors
    blend = os.path.join(out_root, spec["blend"])
    if args.mode == "generate":
        result = generate(spec, repo, out_root, report)
        errors = report["errors"]
        c.save_blend(blend)
        fbx, clip_paths = export_all(spec, out_root, result)
    else:
        result = load_blend(spec, out_root, repo)
        fbx = os.path.join(out_root, spec["fbx"])
        clip_paths = {n: os.path.join(out_root, "Art", "export", f"A_{spec['row']}_{n}.fbx") for n in result["actions"]}
        if args.mode == "export":
            fbx, clip_paths = export_all(spec, out_root, result)
        report["clips"] = {n: {"frames": cl["frames"], "seconds": round(cl["frames"] / FPS, 3), "loop": cl["loop"]}
                           for n, cl in result["clips"].items()}
    if args.previews:
        report["previews"] = previews(spec, result, os.path.abspath(args.previews))
    if args.mode == "previews":
        report["ok"] = not errors
        return
    rep = verify_mesh(spec, fbx)
    errors += rep.pop("errors")
    report.update(rep)
    bone_names = rep.get("bone_order", [])
    for name, path in clip_paths.items():
        out, errs = verify_clip(path, bone_names, result["clips"][name]["frames"])
        report["clips"].setdefault(name, {}).update(out)
        errors += errs
    report["errors"] = errors
    report["ok"] = not errors
