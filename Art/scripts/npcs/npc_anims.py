"""A_NpcIdle: reposo de los vecinos y del mercader sobre el esqueleto común. 30 fps, en bucle, sin mover la raíz.

De pie, con los brazos sueltos y las manos abiertas (sin la postura de llevar la Hoja): una respiración tranquila, el peso que pasa
despacio de una pierna a otra y la cabeza que acompaña. Los pies no se mueven del sitio.
Va en su propio .blend (npc_anims.blend): los clips de los gemelos ni se tocan ni se vuelven a exportar.
"""

import math
import os

import bpy

import anim
import common as c
import nature as nat
import npc_kit
import preview as pv
import skeleton as sk

FRAMES = 150
CLIP = "A_NpcIdle"
MESHES = (("oren", "Oren"), ("villager", "Villager"))           # módulo y modelo de las vistas previas

BASE = {
    "pelvis": (0.0, 0.004, -0.016), "hips": (0.0, 0.0, 0.0),
    "spine1": (1.0, 0.0, 0.0), "spine2": (1.0, 0.0, 0.0), "spine3": (1.0, 0.0, 0.0), "neck": (0.0, 0.0, 0.0), "head": (-1.0, 0.0, 0.0),
    "clav_l": (0.0, 0.0, 0.0), "clav_r": (0.0, 0.0, 0.0),
    "foot_l": (0.092, -0.020, 0.0, 0.0, 12.0, 0.0), "foot_r": (-0.092, 0.015, 0.0, 0.0, -14.0, 0.0),
    "knee_l": (0.10, 0.0, 0.0), "knee_r": (-0.10, 0.0, 0.0),
    "hand_l": (0.246, -0.062, 0.890), "elbow_l": (0.10, 1.0, 0.0), "palm_l": (-0.90, 0.40, 0.0), "curl_l": 0.24, "wrist_l": 4.0,
    "hand_r": (-0.250, -0.048, 0.890), "elbow_r": (-0.10, 1.0, 0.0), "palm_r": (0.90, 0.40, 0.0), "curl_r": 0.28, "wrist_r": 4.0,
}


def idle(_rig, frame):
    u = 2 * math.pi * frame / FRAMES
    breath = math.sin(u - 0.25 * math.sin(u))                  # llena algo más deprisa de lo que vacía
    shift = math.tanh(1.7 * math.sin(u + 1.1)) / math.tanh(1.7)  # se queda un rato sobre cada pierna
    late = math.tanh(1.7 * math.sin(u + 0.8)) / math.tanh(1.7)   # el tronco llega después que la cadera
    look = math.sin(u + 2.4) + 0.35 * math.sin(2 * u + 0.5)
    p = {k: v for k, v in BASE.items()}
    move = lambda key, *d: p.__setitem__(key, tuple(a + b for a, b in zip(BASE[key], d)))
    move("pelvis", 0.027 * shift, 0.0, -0.004 * (1 - abs(shift)) + 0.0015 * breath)
    move("hips", 0.0, -2.8 * shift, 2.0 * shift)
    move("spine1", 0.0, 1.4 * late, -0.7 * late)
    move("spine2", -0.9 * breath, 1.1 * late, -0.7 * late)
    move("spine3", -1.5 * breath, 0.5 * late, -0.4 * late)
    move("neck", 0.9 * breath, -0.5 * late, 1.0 * look)
    move("head", 1.2 * breath, -0.8 * late, 2.6 * look)
    move("clav_l", 0.0, 1.5 * breath, 0.0)
    move("clav_r", 0.0, -1.5 * breath, 0.0)
    move("hand_l", 0.004 * breath + 0.003 * late, 0.005 * math.sin(u + 0.2), 0.005 * breath)
    move("hand_r", -0.004 * breath + 0.003 * late, 0.005 * math.sin(u - 0.3), 0.005 * breath)
    p["curl_l"] = BASE["curl_l"] + 0.03 * math.sin(u + 0.4)
    p["curl_r"] = BASE["curl_r"] + 0.03 * math.sin(u + 1.5)
    return p


TABLE = {CLIP: {"frames": FRAMES, "loop": True, "fn": idle, "speed": 0.0}}


def measure(rig, Ds, poss):
    """Pies clavados, alcance de los brazos y cierre del bucle, en el espacio de diseño."""
    spots, step = {}, 0.0
    for D, pos in zip(Ds, poss):
        for s in ("l", "r"):
            for part in ("heel", "ball"):
                spots.setdefault((s, part), []).append(pos[f"foot_{s}"] + D[f"foot_{s}"] @ rig.contact[s][part])
    slide = max(max((q - pts[0]).length for q in pts) for pts in spots.values())
    low = min(q.z for pts in spots.values() for q in pts)
    for a, b in zip(poss, poss[1:]):
        step = max(step, max((b[n] - a[n]).length for n in ("head", "hand_l", "hand_r", "pelvis")))
    seam = max((poss[0][n] - poss[-1][n]).length for n in poss[0])
    travel = max((q["pelvis"] - poss[0]["pelvis"]).length for q in poss)
    return {"frames": FRAMES, "seconds": round(FRAMES / 30.0, 2), "foot_slide_cm": round(slide * 100, 3), "foot_lowest_cm": round(low * 100, 3),
            "loop_seam_cm": round(seam * 100, 4), "max_speed_cm_s": round(step * 3000, 1), "pelvis_travel_cm": round(travel * 100, 1),
            "ik_out_of_reach_frames": rig.clamped}


def previews(bld, repo, out_root, out_dir):
    """Oren y un vecino con el clip: ocho fotogramas de frente y uno de lado, de espaldas y a tres cuartos."""
    paths = []
    export_dir = os.path.join(repo, "Art", "export")
    rows = npc_kit.read_npcs(repo)
    for module, model in MESHES:
        mod = __import__(module)
        c.reset_scene()
        with bpy.data.libraries.load(os.path.join(repo, bld.MODELS[model]["blend"]), link=False) as (src, dst):
            dst.objects = [n for n in src.objects if n in ("Armature", mod.MESH_NAME)]
        for o in dst.objects:
            bpy.context.scene.collection.objects.link(o)
        arm, mesh = next(o for o in dst.objects if o.type == "ARMATURE"), next(o for o in dst.objects if o.type == "MESH")
        mesh.modifiers["Armature"].object = arm
        with bpy.data.libraries.load(os.path.join(out_root, bld.MODELS["NpcAnims"]["blend"]), link=False) as (src, dst):
            dst.actions = [CLIP]
        variants = mod.variants(rows)
        names = npc_kit.texture_names(mod, variants)
        load = lambda n: bpy.data.images.load(os.path.join(export_dir, f"{n}.png"))
        images = {"Face": load(names[0])}
        if mod.PAINTED:
            images.update(Body=load(names[-2]), Hair=load(names[-1]))
        npc_kit._prepare_preview(mod, mesh, variants[0][1], images["Face"], images)
        pv.add_outline(mesh, 0.30)
        bld.set_action(arm, dst.actions[0])
        cells = []
        for f, angle in [(int(FRAMES * i / 6), 0) for i in range(6)] + [(40, 40), (40, 90), (40, 180)]:
            bpy.context.scene.frame_set(f)
            cells.append(pv.shoot(os.path.join(out_dir, f"_npc{f}_{angle}.png"), angle, (0, 0, 87), 520, size=(300, 560)))
        paths.append(pv.compose_horizontal(cells, os.path.join(out_dir, f"npcidle_{module}.png")))
    return paths


def run(args, spec, repo, out_root, report, bld):
    blend = os.path.join(out_root, spec["blend"])
    errors = []
    if args.mode == "generate":
        arm, rig = bld.anim_setup(repo)
        action, Ds, poss = anim.bake(arm, rig, CLIP, TABLE[CLIP])
        info = measure(rig, Ds, poss)
        import secondary

        worst = {}
        for D, pos in zip(Ds, poss):
            for kind, value in secondary.violations(rig, D, pos).items():
                worst[kind] = round(max(worst.get(kind, 0.0), value), 2)
        info["secondary_violations"] = worst
        for key, limit in (("foot_slide_cm", 0.1), ("loop_seam_cm", 0.001), ("ik_out_of_reach_frames", 0), ("max_speed_cm_s", 12.0)):
            if info[key] > limit:
                errors.append(f"{CLIP}: {key} = {info[key]} (máximo {limit})")
        if info["foot_lowest_cm"] < -0.1:
            errors.append(f"{CLIP}: un pie atraviesa el suelo ({info['foot_lowest_cm']} cm)")
        report["clips"] = {CLIP: info}
        with nat.lean_fbx():
            bld.export_anim_fbx(os.path.join(out_root, "Art", "export", f"{CLIP}.fbx"), arm, action, FRAMES, simplify=0.01, step=2.0)
        for bag in (b for layer in action.layers for strip in layer.strips for b in strip.channelbags):
            for curve in bag.fcurves:                          # en el .blend basta una clave de cada tres, y una en lo que no se mueve
                values = [k.co[1] for k in curve.keyframe_points]
                still = max(values) - min(values) < 1e-6
                for i in range(len(values) - 1, 0, -1):
                    if still or i % 3:
                        curve.keyframe_points.remove(curve.keyframe_points[i], fast=True)
                curve.update()
        arm.animation_data.action = None
        sk.rest_pose(arm)
        c.save_blend(blend)
    elif args.mode == "export":
        bpy.ops.wm.open_mainfile(filepath=blend)
        arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")
        with nat.lean_fbx():
            bld.export_anim_fbx(os.path.join(out_root, "Art", "export", f"{CLIP}.fbx"), arm, bpy.data.actions[CLIP], FRAMES, simplify=0.01, step=2.0)
    if args.previews:
        report["previews"] = previews(bld, repo, out_root, os.path.abspath(args.previews))
    if args.mode != "previews":
        report["fbx_check"], errs = check_fbx(bld, repo, out_root)
        errors += errs
    report["errors"] = errors
    report["ok"] = not errors


def check_fbx(bld, repo, out_root):
    """Reimporta el FBX: mismos huesos y orden que SK_Alba, duración y raíz quieta."""
    errors = []
    names = {m: bld.fbx_bone_names(os.path.join(repo, bld.MODELS[m]["fbx"])) for m in ("Alba", "Oren", "Villager")}
    bld.import_fbx(os.path.join(out_root, "Art", "export", f"{CLIP}.fbx"))
    arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    first, last = arm.animation_data.action.frame_range
    bones = [b.name for b in arm.data.bones]
    spots = []
    for f in range(int(first), int(last) + 1, 5):
        bpy.context.scene.frame_set(f)
        spots.append(arm.pose.bones["root"].matrix.translation.copy())
    moves = max((p - spots[0]).length for p in spots) > 0.01
    for m, ref in names.items():
        if bones != ref:
            errors.append(f"{CLIP}.fbx: huesos distintos de SK_{m}")
    if abs(last - first - FRAMES) > 0.5:
        errors.append(f"{CLIP}.fbx dura {last - first} fotogramas")
    if moves:
        errors.append(f"{CLIP}.fbx mueve la raíz")
    return {"bones": len(bones), "frames": round(last - first, 1), "root_motion": moves}, errors
