"""Coloso de Bruma: malla, texturas, esqueleto, clips, exportación y comprobaciones (lo llama build.py con `--model Coloso`).

Los tiempos salen de Data/Enemies.csv y Data/Balance.csv. La malla lleva normales por vértice y ningún color de vértice: el motor solo parte
los vértices en los cortes de la UV. Se exporta un único nivel de detalle; todas las piezas son cerradas y Unreal puede reducirla al importar.
"""

import os

import bpy
import numpy as np
from mathutils import Quaternion, Vector

import coloso as body
import coloso_moves as moves
import common as c
import enemy_kit as ek
import stone_paint as sp
import stone_sculpt as ss

MESH, SIZE = "SK_Coloso", 2048
LEGACY = ("root", "pelvis", "spine", "head", "upperarm_l", "lowerarm_l", "hand_l", "upperarm_r", "lowerarm_r", "hand_r", "thigh_l", "calf_l", "foot_l", "thigh_r", "calf_r", "foot_r")


def armature(bones=None):
    data = bpy.data.armatures.new("Armature")
    arm = bpy.data.objects.new("Armature", data)
    bpy.context.scene.collection.objects.link(arm)
    for o in bpy.context.view_layer.objects:
        o.select_set(False)
    bpy.context.view_layer.objects.active = arm
    arm.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    for name, head, tail, parent in bones or body.bones():
        eb = data.edit_bones.new(name)
        eb.head, eb.tail = Vector(head), Vector(tail)
        d = (eb.tail - eb.head).normalized()
        eb.align_roll(Vector((0, 0, 1)) if abs(d.z) < 0.9 else Vector((1, 0, 0)))
        if parent:
            eb.parent = data.edit_bones[parent]
    bpy.ops.object.mode_set(mode="OBJECT")
    for pb in arm.pose.bones:
        pb.rotation_mode = "QUATERNION"
    return arm


def pose(arm, solved, prev=None):
    for pb in arm.pose.bones:
        q, loc, scale = solved.get(pb.name, (Quaternion(), Vector(), 1.0))
        r = pb.bone.matrix_local.to_quaternion()
        q = r.inverted() @ q @ r
        if prev is not None:
            if pb.name in prev and prev[pb.name].dot(q) < 0:
                q.negate()
            prev[pb.name] = q.copy()
        pb.rotation_quaternion, pb.location, pb.scale = q, r.inverted() @ loc, (scale,) * 3


def bake(arm, name, clip):
    action = bpy.data.actions.new(name)
    action.use_fake_user = True
    arm.animation_data_create()
    arm.animation_data.action = action
    prev, path = {}, []
    for f in range(clip.frames + 1):
        solved, where = moves.solve(clip.channels(f))
        path.append({k: tuple(v) for k, v in where.items()})
        pose(arm, solved, prev)
        for pb in arm.pose.bones:
            for channel in ("rotation_quaternion", "location", "scale"):
                pb.keyframe_insert(channel, frame=f, group=pb.name)
    if clip.impact:
        action.pose_markers.new("Impact").frame = clip.impact[0]
        action.pose_markers.new("ActiveEnd").frame = clip.impact[1]
    if action.slots and arm.animation_data.action_slot is None:
        arm.animation_data.action_slot = action.slots[0]
    return action, path


def timing(repo):
    row = ek.read_enemies(os.path.join(repo, "Data", "Enemies.csv"))[body.NAME]
    return row, ek.timing(row, ek.read_balance(os.path.join(repo, "Data", "Balance.csv")))


def holes(mesh):
    """Aristas con una sola cara: cero en una malla de piezas cerradas."""
    used = np.zeros(len(mesh.edges), int)
    np.add.at(used, [e for p in mesh.polygons for e in (mesh.loops[i].edge_index for i in p.loop_indices)], 1)
    return int((used == 1).sum())


def make(repo, folder, report):
    c.reset_scene()
    errors = report["errors"]
    arm, quarry = armature(), body.build()
    obj = quarry.to_object(MESH, body.SLOTS)
    paths, info = sp.bake(quarry, obj, SIZE, folder, body.NAME, [(body.HEART + (8, 0, 0), 34, 0.9)])
    report["textures"] = [{"file": os.path.basename(p), "size": [s, s], "mb": round(os.path.getsize(p) / 1e6, 2)} for p, s in zip(paths, (SIZE, SIZE // 2, SIZE))]
    report["uv"] = info
    report["vertex_split"] = ss.split_count(obj)
    report["open_edges"] = holes(obj.data)
    if report["open_edges"]:
        errors.append(f"{report['open_edges']} aristas abiertas")
    ek.bind(obj, arm)
    row, t = timing(repo)
    table = moves.clips(t, float(row["SlamReach"]))
    want = {"Windup": t["windup_s"], "Attack": t["attack_s"], "Stagger": t["stagger_s"], "Spawn": t["spawn_s"]}
    actions, clips = {}, {}
    ends = moves.solve(moves.GUARD)[0]
    for name in ek.CLIP_ORDER:
        clip = table[name]
        actions[name], path = bake(arm, f"A_{body.NAME}_{name}", clip)
        out = clips[name] = {"frames": clip.frames, "seconds": round(clip.frames / ek.FPS, 3), "loop": clip.loop}
        if name in want:
            out["csv_seconds"] = round(want[name], 3)
            if clip.frames != ek.frames_of(want[name]):
                errors.append(f"{name}: {clip.frames} fotogramas no cuadran con {want[name]} s")
        if clip.impact:
            out.update(impact_frame=clip.impact[0], active_end_frame=clip.impact[1])
        out["mesh_lowest_cm"] = round(ek.mesh_lowest(arm, obj, actions[name], clip.frames, 1), 1)
        if out["mesh_lowest_cm"] < -4.0:
            errors.append(f"{name}: la malla baja a {out['mesh_lowest_cm']} cm")
        if name == "Attack":                                   # dónde caen los puños frente al círculo que hace daño
            reach, radius = float(row["SlamReach"]), float(row["HitRadius"])
            hit = [path[clip.impact[0]][f"fist_{n}"] for n in ("l", "r")]
            low = [fists_low(arm, obj, actions[name], f) for f in range(clip.impact[0] + 1)]
            out["fists_above_ground_cm"] = low
            if abs(low[-1]) > 4.0:
                errors.append(f"Attack: en el fotograma {clip.impact[0]} los puños están a {low[-1]} cm del suelo")
            out["fists_cm"] = [[round(v, 1) for v in p] for p in hit]
            out["damage_disc_cm"] = [reach, radius]
            if any(abs(p[0] - reach) > 12 for p in hit):
                errors.append(f"Attack: los puños caen a {out['fists_cm']} y el daño está centrado a {reach} cm")
        if name == "Move":
            out["foot_slip_cm"] = round(slip(path, clip.frames, float(row["Speed"])), 2)
        still = moves.solve(clip.channels(clip.frames))[0]
        if name in ("Attack", "Stagger", "Spawn") and max(still[b][0].rotation_difference(ends[b][0]).angle for b in ends) > 0.02:
            errors.append(f"{name}: no acaba en la postura de guardia")
    ek.set_action(arm, None)
    ek.rest_pose(arm)
    report["clips"] = clips
    return arm, obj, actions, table


def fists_low(arm, obj, action, frame):
    """Altura del punto más bajo de los dos puños en un fotograma (cm)."""
    ek.set_action(arm, action)
    bpy.context.scene.frame_set(frame)
    hands = {g.index for g in obj.vertex_groups if g.name in ("hand_l", "hand_r")}
    mine = [v.index for v in obj.data.vertices if any(g.group in hands and g.weight > 0.5 for g in v.groups)]
    ev = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
    me = ev.to_mesh()
    low = min((ev.matrix_world @ me.vertices[i].co).z for i in mine)
    ev.to_mesh_clear()
    return round(low, 1)


def slip(path, frames, speed):
    """Lo que se separa un pie apoyado del suelo que corre a la velocidad del juego (cm por fotograma, el peor)."""
    worst = 0.0
    for n in ("foot_l", "foot_r"):
        for f in range(frames):
            a, b = path[f][n], path[f + 1][n]
            if a[2] < 17.3 and b[2] < 17.3:
                worst = max(worst, abs(b[0] - a[0] + speed / ek.FPS))
    return worst


def verify(path, names, errors):
    ek.import_fbx(path)
    meshes = [o for o in bpy.data.objects if o.type == "MESH"]
    arm = next((o for o in bpy.data.objects if o.type == "ARMATURE"), None)
    got = [b.name for b in arm.data.bones] if arm else []
    out = {"triangles": sum(len(p.vertices) - 2 for m in meshes for p in m.data.polygons), "bones": len(got), "materials": sorted({s.material.name.split(".")[0] for m in meshes for s in m.material_slots})}
    co = np.array([m.matrix_world @ v.co for m in meshes for v in m.data.vertices])
    size = co.max(axis=0) - co.min(axis=0)
    out["size_cm"] = {**dict(zip("xyz", (round(float(v), 1) for v in size))), "zmin": round(float(co[:, 2].min()), 1)}
    counts = [sum(g.weight > 1e-4 for g in v.groups) for m in meshes for v in m.data.vertices]
    colors = sum(len(m.data.color_attributes) for m in meshes)
    for bad, text in ((len(meshes) != 1, f"{len(meshes)} mallas"), (got != names, "huesos distintos de los previstos"), (any(b not in got for b in LEGACY), "falta un hueso de los de siempre"), (out["materials"] != sorted(body.SLOTS), f"materiales {out['materials']}"),
                      (out["triangles"] > ek.BUDGET["triangles"], f"{out['triangles']} triángulos"), (len(got) > ek.BUDGET["bones"], f"{len(got)} huesos"), (min(counts) < 1 or max(counts) > 4, "vértices sin peso o con más de 4 huesos"),
                      (colors > 0, "color de vértice que nadie usa"), (not 215 < size[2] < 265, f"alto {size[2]:.1f} cm"), (abs(co[:, 2].min()) > 2, "no apoya en el suelo")):
        if bad:
            errors.append(f"{os.path.basename(path)}: {text}")
    return out


def dress(obj, folder):
    """Material de las vistas previas (no se exporta)."""
    import guardian_preview as gv
    import preview as pv

    gv.LOOKS["Stone"] = ((0.42, 0.40, 0.62), (0.74, 0.73, 0.88), (1.10, 1.08, 1.06), (0.70, 0.76, 0.95))
    images = []
    for tag in ("Color", "Masks", "Normal"):
        image = bpy.data.images.load(os.path.join(folder, f"T_{body.NAME}_{tag}.png"))
        image.colorspace_settings.name = "sRGB" if tag == "Color" else "Non-Color"
        images.append(image)
    gv.material(obj.data.materials[0], images, "Stone")
    gv.material(obj.data.materials[1], images, "Glow")
    pv.add_outline(obj, 0.6, color=(0.020, 0.015, 0.040))
    bpy.data.materials[pv.OUTLINE_MATERIAL].use_backface_culling_shadow = True


def previews(arm, obj, actions, table, folder, out_dir):
    import guardian_preview as gv

    dress(obj, folder)
    ek.set_action(arm, None)
    ek.rest_pose(arm)
    paths = [gv.shot(os.path.join(out_dir, f"coloso-{tag}.png"), a, (0, 0, 122), 900, (760, 860), lens=80) for tag, a in (("front", 0), ("threequarter", 35), ("side", 90), ("back", 205))]
    small = lambda path, angle, target, dist, size, elevation_deg, lens: gv.shot(path, angle, target, dist, size, lens=lens, elevation=elevation_deg, samples=12)
    paths.append(ek.contact_sheet(os.path.join(out_dir, "coloso-clips.png"), arm, actions, {n: {"frames": k.frames, **({"impact": k.impact} if k.impact else {})} for n, k in table.items()}, (52, (50, 0, 160), 1150, 6), shoot=small))
    return paths


def run(args, spec, repo, out_root, report, bld):
    """Punto de entrada de build.py."""
    errors = report.setdefault("errors", [])
    folder = os.path.join(out_root, "Art", "export")
    blend = os.path.join(out_root, spec["blend"])
    if args.mode == "previews":
        bpy.ops.wm.open_mainfile(filepath=blend)
        row, t = timing(repo)
        report["previews"] = previews(bpy.data.objects["Armature"], bpy.data.objects[MESH], {n: bpy.data.actions[f"A_{body.NAME}_{n}"] for n in ek.CLIP_ORDER}, moves.clips(t, float(row["SlamReach"])), folder, os.path.abspath(args.previews))
        report["ok"] = True
        return
    if args.mode != "generate":
        raise RuntimeError("El Coloso se construye entero desde los scripts: usa el modo generate")
    os.makedirs(folder, exist_ok=True)
    arm, obj, actions, table = make(repo, folder, report)
    c.save_blend(blend)
    names = [b.name for b in arm.data.bones]
    mesh_path = os.path.join(folder, f"{MESH}.fbx")
    c.export_fbx(mesh_path, [arm, obj])
    paths = {}
    for name, action in actions.items():
        paths[name] = os.path.join(folder, f"A_{body.NAME}_{name}.fbx")
        ek.export_anim_fbx(paths[name], arm, action, table[name].frames)
    if args.previews:
        report["previews"] = previews(arm, obj, actions, table, folder, os.path.abspath(args.previews))
    report.update(verify(mesh_path, names, errors))
    for name, path in paths.items():
        out, errs = ek.verify_clip(path, names, table[name].frames)
        report["clips"][name].update(out)
        errors += errs
    report["ok"] = not errors
