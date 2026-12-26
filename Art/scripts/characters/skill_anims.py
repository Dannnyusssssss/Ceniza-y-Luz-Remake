"""A_Air y A_Pulse: los clips de habilidad de los gemelos sobre el esqueleto común. 30 fps, sin mover la raíz.

A_Air (cuerpo entero) sirve para el Impulso y para el tiempo en el aire: entrada (0 a LOOP_FROM), tramo que se sostiene en bucle
(LOOP_FROM a LOOP_TO, con el mismo fotograma en los dos extremos) y salida hasta el primer fotograma de A_Idle.
A_Pulse es una capa del torso, desde CUT_BONE hacia arriba: la mano izquierda lanza y la Hoja sigue en la derecha. El brazo ya está
extendido en SHOT_FRAME; la cadera no gira respecto al reposo, para que la capa funcione igual al andar o correr.
Van en su propio .blend (skill_anims.blend): los demás clips ni se tocan ni se vuelven a exportar.
"""

import math
import os

import bpy
from mathutils import Vector

import anim
import common as c
import nature as nat
import preview as pv
import rig as rg
import secondary
import skeleton as sk

AIR_FRAMES, AIR_FULL, LOOP_FROM, LOOP_TO = 24, 2, 6, 18
PULSE_FRAMES, SHOT_FRAME, SHOT_HOLD = 12, 1, 3
CUT_BONE = "spine_01"
AIR_WIND = 9.0                                                 # m/s: algo más que la carrera; el pelo y la capa se van hacia atrás
LAPS = 4                                                       # vueltas de simulación hasta que el tramo en bucle se repite solo
SECONDARY = ("hair_", "cape_", "scarf_", "skirt_")
PALM_IN_HAND = 0.060                                           # m de la muñeca al centro de la palma

AIR_POSE = dict(
    pelvis=(0.0, -0.030, -0.170), hips=(35.0, 0.0, 9.0),
    spine1=(6.0, 0.0, -5.0), spine2=(5.0, 0.0, -7.0), spine3=(3.0, 0.0, -8.0), neck=(-17.0, 0.0, 4.0), head=(-22.0, 0.0, 6.0),
    clav_l=(0.0, 0.0, -8.0), clav_r=(0.0, 0.0, -8.0),
    foot_r=(-0.085, -0.120, 0.260, -34.0, -3.0, 6.0), knee_r=(-0.12, 0.0, 0.0),
    foot_l=(0.095, 0.720, 0.330, -78.0, 5.0, 12.0), knee_l=(0.12, 0.0, 0.0),
    hand_l=(0.200, -0.400, 1.400), elbow_l=(0.8, 0.2, -0.5), palm_l=(-0.55, -0.25, -0.75), curl_l=0.30, wrist_l=0.0,
    hand_r=(-0.310, 0.130, 1.060), elbow_r=(-0.7, 0.6, 0.1), blade=(-0.62, 0.64, -0.46))


def rest_pose(rig):
    """La pose del primer fotograma de A_Idle, donde enlazan los dos clips."""
    return anim.idle(rig, 0, 90)


def mix(a, b, t):
    return {k: tuple(x + (y - x) * t for x, y in zip(rg._as_tuple(a[k]), rg._as_tuple(b[k]))) for k in a}


def air_keys(rig):
    rest = rest_pose(rig)
    full = {**rest, **AIR_POSE}
    push = mix(rest, full, 0.45)                               # el primer fotograma ya empuja: el Impulso sale a toda velocidad
    push["foot_l"] = (0.110, 0.240, 0.0, -38.0, 5.0, 34.0)
    push["foot_r"] = (-0.105, -0.080, 0.120, 0.0, -8.0, 4.0)
    land = mix(full, rest, 0.62)                               # la pierna derecha recibe el peso y la izquierda llega después
    land.update(pelvis=(0.0, -0.010, -0.105), hips=(12.0, 0.0, -3.0), foot_r=(-0.112, -0.060, 0.0, 0.0, -14.0, 0.0),
                foot_l=(0.110, 0.150, 0.080, -28.0, 5.0, 10.0))
    return [(0, push), (AIR_FULL, {**full, "_hold": True}), (LOOP_FROM, {**full, "_hold": True}), (LOOP_TO, {**full, "_hold": True}),
            (LOOP_TO + 3, land), (AIR_FRAMES, rest)]


def air_params(keys, frame):
    p = rg.interpolate(keys, frame)
    if LOOP_FROM < frame < LOOP_TO:                            # flota sin quedarse congelado; sale de cero y vuelve a cero
        u = 2 * math.pi * (frame - LOOP_FROM) / (LOOP_TO - LOOP_FROM)
        s, late = math.sin(u), math.sin(u) * math.cos(u * 0.5)
        move = lambda key, *d: p.__setitem__(key, tuple(a + b for a, b in zip(p[key], d + (0.0,) * 3)))
        move("pelvis", 0.0, 0.0, 0.010 * s)
        move("hips", 1.2 * s, 0.0, 0.0)
        move("head", -1.0 * s, 0.0, 0.0)
        move("hand_l", 0.0, -0.008 * late, 0.014 * s)
        move("hand_r", -0.006 * late, 0.010 * s, 0.010 * s)
        move("foot_l", 0.0, 0.014 * s, 0.012 * late)
        move("foot_r", 0.0, -0.010 * s, 0.010 * late)
    return p


def pulse_keys(rig):
    rest = rest_pose(rig)
    legs = {k: rest[k] for k in ("pelvis", "hips", "foot_l", "foot_r", "knee_l", "knee_r")}  # la capa no las usa: quietas
    shot = {**rest, **legs, "spine1": (3.0, 0.0, -8.0), "spine2": (3.0, 0.0, -11.0), "spine3": (2.0, 0.0, -12.0),
            "neck": (-3.0, 0.0, 16.0), "head": (-3.0, 0.0, 22.0), "clav_l": (0.0, 0.0, -14.0), "clav_r": (0.0, 0.0, -6.0),
            "hand_l": (0.470, -0.330, 1.225), "elbow_l": (0.7, 0.1, -0.7), "palm_l": (0.0, -0.30, -0.95), "wrist_l": -62.0, "curl_l": 0.0,
            "hand_r": (-0.370, 0.000, 1.110), "blade": (-0.86, -0.36, -0.36), "elbow_r": (-0.6, 0.7, 0.0)}
    draw = mix(rest, shot, 0.62)
    draw["hand_l"] = (0.300, -0.250, 1.200)
    kick = mix(shot, rest, 0.16)                               # retroceso corto: el brazo cede y la palma sube
    kick.update(hand_l=(0.400, -0.290, 1.275), spine3=(-1.0, 0.0, -8.0), wrist_l=-70.0)
    back = mix(shot, rest, 0.72)
    back["wrist_l"] = -12.0
    return [(0, draw), (SHOT_FRAME, {**shot, "_hold": True}), (SHOT_HOLD, {**shot, "_hold": True}), (SHOT_HOLD + 2, kick),
            (SHOT_HOLD + 6, back), (PULSE_FRAMES, rest)]


# ---------------------------------------------------------------------------
# Resolución con el movimiento secundario
# ---------------------------------------------------------------------------

def solve(rig, params):
    out = [rig.solve(p) for p in params]
    return [list(x) for x in zip(*out)]


def simulate(rig, Ds, poss, speed, settle):
    """Como en los demás clips; `settle` = fotogramas finales que se funden con el estado asentado."""
    keep, secondary.END_BLEND = secondary.END_BLEND, settle / len(Ds)
    try:
        secondary.simulate(rig, Ds, poss, speed=speed)
    finally:
        secondary.END_BLEND = keep


def chain_bones(rig):
    return [n for n in rig.H if n.startswith(SECONDARY)]


def refresh(rig, D, pos, names):
    for n in names:
        pos[n] = rig.fk_pos(n, D, pos)


def solve_air(rig):
    keys = air_keys(rig)
    lap = LOOP_TO - LOOP_FROM
    order = list(range(LOOP_FROM)) + list(range(LOOP_FROM, LOOP_TO)) * LAPS + list(range(LOOP_TO, AIR_FRAMES + 1))
    Ds, poss, fins = solve(rig, [air_params(keys, f) for f in order])
    wind = [AIR_WIND * anim.smoothstep(-1.0, 3.0, f) * (1.0 - anim.smoothstep(LOOP_TO, AIR_FRAMES - 1, f)) for f in order]
    simulate(rig, Ds, poss, wind, AIR_FRAMES - LOOP_TO)
    last = LOOP_FROM + lap * (LAPS - 1)                        # la última vuelta ya se repite; la entrada se funde con ella
    pick = list(range(LOOP_FROM)) + list(range(last, last + lap)) + list(range(last + lap, len(order)))
    outD, outP, outF = [Ds[i] for i in pick], [poss[i] for i in pick], [fins[i] for i in pick]
    drift = max((outP[LOOP_TO][n] - outP[LOOP_FROM][n]).length for n in outP[0])
    names = chain_bones(rig)
    local = lambda D, n: D[rig.parent[n]].inverted() @ D[n]
    target = {n: local(outD[LOOP_FROM], n) for n in names}
    for f in range(LOOP_FROM):
        w = anim.smoothstep(0.0, LOOP_FROM, f)
        rel = {n: local(outD[f], n).slerp(target[n], w) for n in names}
        for n in names:
            outD[f][n] = outD[f][rig.parent[n]] @ rel[n]
        refresh(rig, outD[f], outP[f], names)
    outD[LOOP_TO], outP[LOOP_TO], outF[LOOP_TO] = outD[LOOP_FROM], outP[LOOP_FROM], outF[LOOP_FROM]
    return outD, outP, outF, drift


def solve_pulse(rig):
    keys = pulse_keys(rig)
    Ds, poss, fins = solve(rig, [rg.interpolate(keys, f) for f in range(PULSE_FRAMES + 1)])
    simulate(rig, Ds, poss, 0.0, 5)
    return Ds, poss, fins


def upper_bones(rig):
    out = []
    for n in rig.H:                                            # los padres van antes que los hijos
        if n == CUT_BONE or rig.parent[n] in out:
            out.append(n)
    return out


def layered(rig, low, up):
    """`up` (A_Pulse) desde CUT_BONE sobre `low`, en espacio local de cada hueso: lo mismo que hace la capa en el juego."""
    (D, pos, fin), (Du, _pu, finu) = low, up
    D, pos = {k: q.copy() for k, q in D.items()}, {k: v.copy() for k, v in pos.items()}
    for n in upper_bones(rig):
        if n in Du:
            par = rig.parent[n]
            D[n] = D[par] @ (Du[par].inverted() @ Du[n])
            pos[n] = rig.fk_pos(n, D, pos)
    return D, pos, finu


def palm_center(D, pos, rig):
    return pos["hand_l"] + D["hand_l"] @ (rig.d0_l.normalized() * PALM_IN_HAND)


# ---------------------------------------------------------------------------
# Horneado, medidas y comprobación
# ---------------------------------------------------------------------------

def bake(arm, rig, name, solved):
    action = bpy.data.actions.new(name)
    action.use_fake_user = True
    arm.animation_data_create()
    arm.animation_data.action = action
    prev = {}
    for f, (D, pos, fin) in enumerate(zip(*solved)):
        sk.apply_pose(arm, rig.to_pose(D, pos, fin))
        for pb in arm.pose.bones:
            q = pb.rotation_quaternion.copy()
            if pb.name in prev and prev[pb.name].dot(q) < 0:
                q.negate()
                pb.rotation_quaternion = q
            prev[pb.name] = q
            pb.keyframe_insert("rotation_quaternion", frame=f, group=pb.name)
            if pb.name in ("pelvis", "root"):
                pb.keyframe_insert("location", frame=f, group=pb.name)
    return action


def worst_of(rig, frames):
    worst = {}
    for D, pos in frames:
        for kind, value in secondary.violations(rig, D, pos).items():
            worst[kind] = round(max(worst.get(kind, 0.0), value), 2)
    return worst


def lowest(rig, Ds, poss):
    foot = min(q.z for D, pos in zip(Ds, poss) for s in ("l", "r") for q in
               (pos[f"foot_{s}"] + D[f"foot_{s}"] @ rig.contact[s]["heel"], pos[f"foot_{s}"] + D[f"foot_{s}"] @ rig.contact[s]["ball"],
                pos[f"foot_{s}"] + D[f"foot_{s}"] @ rig.contact[s]["ball_joint"] + D[f"ball_{s}"] @ rig.contact[s]["toe"]))
    return round(foot * 100, 2), round(min(anim.blade_tip(rig, D, p).z for D, p in zip(Ds, poss)) * 100, 1)


def cm(v):
    """(delante, a su izquierda, arriba) en cm."""
    return [round(-v.y * 100, 1), round(v.x * 100, 1), round(v.z * 100, 1)]


def build(rig, repo):
    """Resuelve los dos clips y los mide. Devuelve (resueltos, medidas, errores)."""
    errors, info = [], {}
    rest = rig.solve(rest_pose(rig))
    solved = {}
    for name, frames, solver in (("A_Air", AIR_FRAMES, solve_air), ("A_Pulse", PULSE_FRAMES, solve_pulse)):
        rig.clamped, rig.blade_forearm_min = 0, 180.0
        got = solver(rig)
        Ds, poss, fins = got[:3]
        solved[name] = (Ds, poss, fins)
        foot, tip = lowest(rig, Ds, poss)
        end = max((poss[-1][n] - rest[1][n]).length for n in rest[1])
        m = {"frames": frames, "seconds": round(frames / 30.0, 3), "foot_lowest_cm": foot, "blade_tip_lowest_cm": tip,
             "end_to_idle_cm": round(end * 100, 3), "ik_out_of_reach_frames": rig.clamped,
             "blade_forearm_min_deg": round(rig.blade_forearm_min, 1), "secondary_violations": worst_of(rig, zip(Ds, poss))}
        if name == "A_Air":
            m.update(loop=[LOOP_FROM, LOOP_TO], loop_drift_before_closing_cm=round(got[3] * 100, 3),
                     loop_seam_cm=round(max((poss[LOOP_TO][n] - poss[LOOP_FROM][n]).length for n in poss[0]) * 100, 4),
                     loop_foot_lowest_cm=lowest(rig, Ds[AIR_FULL:LOOP_TO + 1], poss[AIR_FULL:LOOP_TO + 1])[0])
            if got[3] > 0.01:
                errors.append(f"A_Air: el tramo en bucle no se repite ({got[3] * 100:.2f} cm)")
        else:
            m.update(shot_frame=SHOT_FRAME, cut_bone=CUT_BONE, hand="hand_l",
                     palm_forward_left_up_cm={f: cm(palm_center(Ds[f], poss[f], rig)) for f in (0, SHOT_FRAME, SHOT_HOLD, 5, 9)})
            hand = m["palm_forward_left_up_cm"][SHOT_FRAME]
            if hand[0] < 45.0 or abs(hand[1]) > 20.0 or abs(hand[2] - 110.0) > 12.0:
                errors.append(f"A_Pulse: la palma del disparo no está delante y a unos 110 cm: {hand}")
        if foot < -0.6 or tip < 0.0:
            errors.append(f"{name}: bajo el suelo (pie {foot} cm, punta de la Hoja {tip} cm)")
        if rig.clamped or end > 0.005:
            errors.append(f"{name}: IK sin alcance en {rig.clamped} casos; final a {end * 100:.2f} cm del reposo")
        errors += [f"{name}: {k} = {v}" for k, v in m["secondary_violations"].items()]
        info[name] = m
    # A_Pulse como capa sobre los ciclos ya publicados, en todas las fases del paso.
    table = anim.clip_table(anim.read_balance(os.path.join(repo, "Data", "Balance.csv")))
    info["A_Pulse"]["layered"] = {}
    for low in ("A_Idle", "A_Walk", "A_Run", "A_Air"):
        base = solved["A_Air"] if low == "A_Air" else anim.solve_clip(rig, table[low])
        steps = range(LOOP_FROM, LOOP_TO) if low == "A_Air" else range(0, table[low]["frames"], 6 if low == "A_Idle" else 1)
        frames, hands = [], []
        for f0 in steps:
            for g in range(PULSE_FRAMES + 1):
                n = len(base[0]) - 1
                f = LOOP_FROM + (f0 - LOOP_FROM + g) % (LOOP_TO - LOOP_FROM) if low == "A_Air" else (f0 + g) % n
                D, pos, _fin = layered(rig, [x[f] for x in base], [x[g] for x in solved["A_Pulse"]])
                frames.append((D, pos))
                if g == SHOT_FRAME:
                    hands.append(cm(palm_center(D, pos, rig)))
        info["A_Pulse"]["layered"][low] = {"violations": worst_of(rig, frames), "blade_tip_lowest_cm": lowest(rig, *zip(*frames))[1],
                                           "palm_min": [min(h[i] for h in hands) for i in range(3)],
                                           "palm_max": [max(h[i] for h in hands) for i in range(3)]}
    return solved, info, errors


def bone_points(arm):
    return [(arm.matrix_world @ pb.head).copy() for pb in arm.pose.bones] + [(arm.matrix_world @ pb.tail).copy() for pb in arm.pose.bones]


def check_fbx(bld, repo, out_root, name, frames, points):
    """Reimporta el FBX: huesos y orden de los gemelos, duración, raíz quieta y la misma pose que se horneó."""
    errors = []
    names = {m: bld.fbx_bone_names(os.path.join(repo, bld.MODELS[m]["fbx"])) for m in ("Alba", "Ciro")}
    path = os.path.join(out_root, "Art", "export", f"{name}.fbx")
    bld.import_fbx(path)
    arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    first, last = arm.animation_data.action.frame_range
    order = [b.name for b in arm.data.bones]
    roots, off = [], 0.0
    half = len(order)
    for f in range(frames + 1):
        bpy.context.scene.frame_set(int(first) + f)
        bpy.context.view_layer.update()
        roots.append(arm.pose.bones["root"].matrix.translation.copy())
        off = max(off, max((a - b).length for a, b in zip(bone_points(arm)[:half], points[f][:half])))
    root = max((p - roots[0]).length for p in roots)
    errors += [f"{name}.fbx: huesos distintos de SK_{m}" for m, ref in names.items() if order != ref]
    if abs(last - first - frames) > 0.5:
        errors.append(f"{name}.fbx dura {last - first} fotogramas")
    if root > 0.01:
        errors.append(f"{name}.fbx mueve la raíz")
    if off > 0.1:
        errors.append(f"{name}.fbx: algún hueso se aparta {off:.2f} cm de la pose horneada")
    return {"bones": half, "frames": round(last - first, 1), "root_motion": root > 0.01, "max_pose_error_cm": round(off, 4),
            "kb": round(os.path.getsize(path) / 1024, 1)}, errors


# ---------------------------------------------------------------------------
# Hojas de poses
# ---------------------------------------------------------------------------

VIEWS = ((90, 5), (0, 5), (180, 14))                           # de lado, de frente y desde la cámara de juego


def sheet(cells, out_path):
    """`cells`: filas de rutas de imágenes del mismo tamaño."""
    import numpy as np

    rows = []
    for row in cells:
        line = []
        for p in row:
            img = bpy.data.images.load(p)
            w, h = img.size
            px = np.array(img.pixels[:], dtype=np.float32).reshape(h, w, 4)
            px[:, -2:, :3] = 0.1
            line.append(px)
            bpy.data.images.remove(img)
            os.remove(p)
        rows.append(np.concatenate(line, axis=1))
    full = np.concatenate(rows[::-1], axis=0)
    out = bpy.data.images.new("sheet", full.shape[1], full.shape[0], alpha=False)
    out.pixels.foreach_set(full.ravel())
    out.filepath_raw, out.file_format = out_path, "PNG"
    out.save()
    bpy.data.images.remove(out)
    return out_path


def previews(bld, repo, out_root, out_dir):
    c.reset_scene()
    chars = {who: bld.append_character(out_root, who) for who in ("Alba", "Ciro")}
    for who, (_arm, mesh) in chars.items():
        bld._prepare_character_preview(mesh, bld.palette_for_repo_cache[who], f"T_{who}_Face")
    blade = bld._blade_preview_object(bld.palette_for_repo_cache["Alba"])
    me = bpy.data.meshes.new("previewFloor")
    me.from_pydata([(-300, -300, 0), (300, -300, 0), (300, 300, 0), (-300, 300, 0)], [], [(0, 1, 2, 3)])
    fm = bpy.data.materials.new("previewFloorMat")
    fm.node_tree.nodes.clear()
    glow, out = fm.node_tree.nodes.new("ShaderNodeEmission"), fm.node_tree.nodes.new("ShaderNodeOutputMaterial")
    glow.inputs["Color"].default_value = (0.20, 0.19, 0.21, 1.0)
    fm.node_tree.links.new(glow.outputs[0], out.inputs[0])
    me.materials.append(fm)
    bpy.context.scene.collection.objects.link(bpy.data.objects.new("previewFloor", me))
    with bpy.data.libraries.load(os.path.join(out_root, bld.MODELS["SkillAnims"]["blend"]), link=False) as (src, dst):
        dst.actions = ["A_Air", "A_Pulse"]
    actions = {a.name: a for a in dst.actions}
    p, _joints, grip, layout = bld.char_rig_data("Alba")
    rig = rg.Rig(layout, p, grip)
    table = anim.clip_table(anim.read_balance(os.path.join(repo, "Data", "Balance.csv")))
    run, pulse = anim.solve_clip(rig, table["A_Run"]), solve_pulse(rig)
    paths = []
    for who, (arm, mesh) in chars.items():
        for other, (_a, m) in chars.items():
            m.hide_render = other != who

        def shots(tag, frames, pose_at, views=VIEWS):
            cells = []
            for angle, elev in views:
                row = []
                for f in frames:
                    pose_at(f)
                    bpy.context.view_layer.update()
                    blade.matrix_world = arm.matrix_world @ arm.pose.bones["weapon_r"].matrix
                    row.append(pv.shoot(os.path.join(out_dir, f"_{who}{angle}_{f}.png"), angle, (0, 0, 82), 520, size=(236, 330),
                                        elevation_deg=elev, lens=72))
                cells.append(row)
            paths.append(sheet(cells, os.path.join(out_dir, f"{who.lower()}-{tag}.png")))

        def from_action(name):
            bld.set_action(arm, actions[name])
            return lambda f: bpy.context.scene.frame_set(f)

        def from_layer(f):
            low = [x[(f + 2) % 16] for x in run]
            sk.apply_pose(arm, rig.to_pose(*layered(rig, low, [x[f] for x in pulse])))

        shots("air", (0, 1, 2, 6, 12, 18, 21, 24), from_action("A_Air"))
        shots("pulse", (0, 1, 2, 3, 5, 7, 9, 12), from_action("A_Pulse"))
        arm.animation_data.action = None
        shots("pulse-en-carrera", (0, 1, 2, 3, 5, 7, 9, 12), from_layer)
    return paths


# ---------------------------------------------------------------------------

def run(args, spec, repo, out_root, report, bld):
    blend = os.path.join(out_root, spec["blend"])
    errors = []
    lengths = {"A_Air": AIR_FRAMES, "A_Pulse": PULSE_FRAMES}
    if args.mode != "previews":
        if args.mode == "generate":
            arm, rig = bld.anim_setup(repo)
            solved, report["clips"], errors = build(rig, repo)
            for name in lengths:
                bake(arm, rig, name, solved[name])
        else:
            bpy.ops.wm.open_mainfile(filepath=blend)
            arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")
        points = {}
        for name, frames in lengths.items():
            with nat.lean_fbx():
                bld.export_anim_fbx(os.path.join(out_root, "Art", "export", f"{name}.fbx"), arm, bpy.data.actions[name], frames, simplify=0.01)
            points[name] = []
            for f in range(frames + 1):
                bpy.context.scene.frame_set(f)
                points[name].append(bone_points(arm))
        if args.mode == "generate":
            arm.animation_data.action = None
            sk.rest_pose(arm)
            c.save_blend(blend)
        report["fbx_check"] = {}
        for name, frames in lengths.items():
            report["fbx_check"][name], errs = check_fbx(bld, repo, out_root, name, frames, points[name])
            errors += errs
        table = {n: {"frames": f} for n, f in lengths.items()}
        report.setdefault("clips", {n: {} for n in lengths})
        ground = dict(bld.MODELS["Anims"])
        bld.MODELS["Anims"]["blend"] = spec["blend"]           # la malla de los dos gemelos con estos clips, contra el suelo
        try:
            bld.ground_check(out_root, table, report, errors)
        finally:
            bld.MODELS["Anims"].update(ground)
    if args.previews:
        report["previews"] = previews(bld, repo, out_root, os.path.abspath(args.previews))
    report["errors"] = errors
    report["ok"] = not errors
