"""Criaturas de bruma pintadas (Brumilla, Acechador y Tirador): esqueleto, poses, clips, exportación y comprobaciones.

Lo llama build.py. Cada módulo define NAME, SIZE (lado de las texturas), HEIGHT (alto permitido en cm), LEGACY (huesos que no pueden
faltar), bones() -> [(hueso, cabeza, cola, padre)] en metros de diseño, build() -> Beast, REST (canales en reposo), solve(canales) -> Pose,
clips(tiempos, fila) -> {clip: Clip} y strike(sitios) -> cuánto avanza el golpe en cada fotograma (cm).

Los tiempos salen de Data/Enemies.csv y Data/Balance.csv. La raíz nunca se mueve y el golpe se ve en el fotograma `Impact`.
"""

import math
import os

import bpy
import numpy as np
from mathutils import Quaternion, Vector

import beast_paint as bp
import coloso_rig as cr
import common as c
import enemy_kit as ek
import stone_paint as sp
import stone_sculpt as ss
from beast_kit import X
from coloso_moves import EASE, deg

SLOTS = ["Body", "Glow"]
LOOK = ((0.42, 0.38, 0.62), (0.76, 0.72, 0.90), (1.14, 1.11, 1.12), (0.72, 0.74, 1.0))


def rig(module):
    """Huesos en centímetros: [(hueso, cabeza, cola, padre)]."""
    return [(n, tuple(X(h)), tuple(X(t)), p) for n, h, t, p in module.bones()]


class Pose:
    """Coloca huesos en el espacio del modelo (cm) y los traduce a valores relativos al padre. Los padres se colocan antes que los hijos."""

    def __init__(self, bones):
        self.rest = {n: (Vector(h), Vector(t), p) for n, h, t, p in bones}
        self.turn, self.at, self.size, self.out = {"root": Quaternion()}, {"root": Vector()}, {"root": 1.0}, {}

    def put(self, name, turn=None, at=None, move=None, size=None, squash=None):
        """`turn` = giro en los ejes del modelo (por defecto, el del padre); `at` = sitio de la cabeza (por defecto, el que le da el padre);
        `move` = desplazamiento desde ahí en los ejes del padre; `size` = tamaño total; `squash` = escala por ejes del modelo
        (o un número: estirón a lo largo del hueso), solo en huesos sin hijos."""
        head, _t, up = self.rest[name]
        q, base = self.turn[up], self.size[up]
        carried = self.at[up] + q @ ((head - self.rest[up][0]) * base)
        place = Vector(at) if at is not None else carried
        if move is not None:
            place = place + q @ Vector(move)
        own = q if turn is None else turn
        full = base if size is None else size
        self.turn[name], self.at[name], self.size[name] = own, place, full
        self.out[name] = (q.inverted() @ own, (q.inverted() @ (place - carried)) / base, full / base, squash)
        return self

    def turned(self, name, by):
        """Giro del hueso si se le añade `by` (en los ejes de su padre)."""
        return self.turn[self.rest[name][2]] @ by

    def run(self, names, points, size=None):
        """Cadena de huesos por una línea de puntos (cm): cada hueso va de un punto al siguiente sin torcerse de más."""
        for i, name in enumerate(names):
            head, tail, up = self.rest[name]
            q = self.turn[up]
            a, b = Vector(points[i]), Vector(points[i + 1])
            self.put(name, (q @ (tail - head)).rotation_difference(b - a) @ q, at=a, size=size)
        return self


class Clip:
    """`keys` = [(fotograma, canales, suavizado)] o `wave(ángulo)` para un ciclo. `tremble(f, canales)` retoca cada fotograma."""

    def __init__(self, rest, frames, keys=None, wave=None, tremble=None, impact=None):
        self.rest, self.frames, self.keys, self.wave, self.tremble, self.impact, self.loop = rest, frames, keys, wave, tremble, impact, wave is not None

    def channels(self, f):
        if self.wave:
            return {k: np.asarray(v, float) for k, v in {**self.rest, **self.wave(2 * math.pi * (f % self.frames) / self.frames)}.items()}
        out = {name: self._read(name, f) for name in self.rest}
        if self.tremble:
            self.tremble(f, out)
        return out

    def _read(self, name, f):
        value = lambda key: np.asarray(key[1].get(name, self.rest[name]), float)
        k = self.keys
        if f <= k[0][0]:
            return value(k[0])
        for a, b in zip(k, k[1:]):
            if f <= b[0]:
                u = EASE[b[2] if len(b) > 2 else "io"]((f - a[0]) / (b[0] - a[0]))
                return value(a) * (1 - u) + value(b) * u
        return value(k[-1])


def apply(arm, pose, prev=None):
    for pb in arm.pose.bones:
        q, loc, size, squash = pose.out.get(pb.name, (Quaternion(), Vector(), 1.0, None))
        r = pb.bone.matrix_local.to_quaternion()
        q = r.inverted() @ q @ r
        if prev is not None:
            if pb.name in prev and prev[pb.name].dot(q) < 0:
                q.negate()
            prev[pb.name] = q.copy()
        scale = (size,) * 3
        if squash is not None:
            if isinstance(squash, float):
                scale = (size, size * squash, size)
            else:
                axes = r.to_matrix()
                scale = [size * squash[max(range(3), key=lambda m: abs(axes[m][i]))] for i in range(3)]
        pb.rotation_quaternion, pb.location, pb.scale = q, r.inverted() @ loc, scale


def bake(arm, module, name, clip):
    action = bpy.data.actions.new(name)
    action.use_fake_user = True
    arm.animation_data_create()
    arm.animation_data.action = action
    prev, path = {}, []
    for f in range(clip.frames + 1):
        pose = module.solve(clip.channels(f))
        path.append(pose)
        apply(arm, pose, prev)
        for pb in arm.pose.bones:
            for channel in ("rotation_quaternion", "location", "scale"):
                pb.keyframe_insert(channel, frame=f, group=pb.name)
    if clip.impact:
        action.pose_markers.new("Impact").frame = clip.impact[0]
        action.pose_markers.new("ActiveEnd").frame = clip.impact[1]
    if action.slots and arm.animation_data.action_slot is None:
        arm.animation_data.action_slot = action.slots[0]
    return action, path


def outward(obj):
    """Volumen encerrado por cada isla de la malla: si alguno es negativo, esa pieza está del revés."""
    me = obj.data
    group = list(range(len(me.vertices)))

    def find(i):
        while group[i] != i:
            group[i] = group[group[i]]
            i = group[i]
        return i

    for e in me.edges:
        group[find(e.vertices[0])] = find(e.vertices[1])
    volume = {}
    for p in me.polygons:
        a, b, d = (me.vertices[i].co for i in p.vertices)
        k = find(p.vertices[0])
        volume[k] = volume.get(k, 0.0) + a.dot(b.cross(d)) / 6
    return sum(v < 0 for v in volume.values()), len(volume)


def make(module, repo, folder, report):
    c.reset_scene()
    errors = report["errors"]
    beast = module.build()
    obj = beast.to_object(f"SK_{module.NAME}", SLOTS, getattr(module, "DENSITY", None))
    report["triangles_by_part"] = tally(beast)
    paths, info = sp.bake(beast, obj, module.SIZE, folder, module.NAME, getattr(module, "HEARTHS", ()), painters=bp.PAINTERS, reach=getattr(module, "REACH", 14.0), over=getattr(module, "OVER", 1))
    report["textures"] = [{"file": os.path.basename(p), "size": [s, s], "mb": round(os.path.getsize(p) / 1e6, 2)} for p, s in zip(paths, (module.SIZE, module.SIZE // 2, module.SIZE))]
    report["uv"], report["vertex_split"], report["open_edges"] = info, ss.split_count(obj), cr.holes(obj.data)
    wrong, parts = outward(obj)
    report["inside_out_parts"] = [wrong, parts]
    if report["open_edges"] or wrong:
        errors.append(f"{report['open_edges']} aristas abiertas y {wrong} piezas del revés")
    arm = cr.armature(rig(module))
    ek.bind(obj, arm)
    return arm, obj


def tally(beast):
    out = {}
    for p in beast.part:
        kind = beast.parts[p]["kind"]
        out[kind] = out.get(kind, 0) + 1
    return out


def animate(module, repo, arm, obj, report):
    errors = report["errors"]
    row = ek.read_enemies(os.path.join(repo, "Data", "Enemies.csv"))[module.NAME]
    t = ek.timing(row, ek.read_balance(os.path.join(repo, "Data", "Balance.csv")))
    table = module.clips(t, row)
    want = {"Windup": t["windup_s"], "Attack": t["attack_s"], "Stagger": t["stagger_s"], "Spawn": t["spawn_s"]}
    names, bones = set(module.REST), rig(module)
    actions, clips = {}, {}
    rest = module.solve(Clip(module.REST, 1, [(0, {})]).channels(0)).out
    for name in ek.CLIP_ORDER:
        clip = table[name]
        for key in clip.keys or ():
            if set(key[1]) - names:
                raise RuntimeError(f"{name}: canales desconocidos {set(key[1]) - names}")
        actions[name], path = bake(arm, module, f"A_{module.NAME}_{name}", clip)
        out = clips[name] = {"frames": clip.frames, "seconds": round(clip.frames / ek.FPS, 3), "loop": clip.loop}
        if name in want:
            out["csv_seconds"] = round(want[name], 3)
            if clip.frames != ek.frames_of(want[name]):
                errors.append(f"{name}: {clip.frames} fotogramas no cuadran con {want[name]} s")
        out["mesh_lowest_cm"] = round(ek.mesh_lowest(arm, obj, actions[name], clip.frames, 1), 1)
        if out["mesh_lowest_cm"] < -4.0:
            errors.append(f"{name}: la malla baja a {out['mesh_lowest_cm']} cm")
        if name == "Attack":                                   # el golpe se ve desde el primer instante en que hace daño
            out.update(impact_frame=clip.impact[0], active_end_frame=clip.impact[1])
            reach = [module.strike(p) for p in path[:clip.impact[1] + 1]]
            out["strike_cm"] = [round(v, 1) for v in reach]
            before = module.strike(module.solve(table["Windup"].channels(table["Windup"].frames)))
            out["strike_before_cm"] = round(before, 1)
            if clip.impact[0] != t["impact"]:
                errors.append(f"Attack: Impact en f{clip.impact[0]} y los datos piden f{t['impact']}")
            if reach[clip.impact[0]] - before < 0.8 * (max(reach) - before):
                errors.append(f"Attack: en el impacto el golpe lleva {out['strike_cm'][clip.impact[0]]} cm de {out['strike_cm']}")
        if name in ("Attack", "Stagger", "Spawn"):
            last = path[-1].out
            if max(last[b][0].rotation_difference(rest[b][0]).angle for b in rest) > 0.02:
                errors.append(f"{name}: no acaba en la postura de reposo")
        if name == "Move" and hasattr(module, "slip"):
            out["foot_slip_cm"] = round(module.slip(path, float(row["Speed"])), 2)
    if len(bones) != len(arm.data.bones):
        errors.append("faltan huesos en el esqueleto")
    ek.set_action(arm, None)
    ek.rest_pose(arm)
    report["clips"] = clips
    return actions, table


def verify(module, path, names, errors):
    ek.import_fbx(path)
    meshes = [o for o in bpy.data.objects if o.type == "MESH"]
    arm = next((o for o in bpy.data.objects if o.type == "ARMATURE"), None)
    got = [b.name for b in arm.data.bones] if arm else []
    out = {"triangles": sum(len(p.vertices) - 2 for m in meshes for p in m.data.polygons), "bones": len(got), "bone_names": got, "materials": sorted({s.material.name.split(".")[0] for m in meshes for s in m.material_slots})}
    co = np.array([m.matrix_world @ v.co for m in meshes for v in m.data.vertices])
    size = co.max(axis=0) - co.min(axis=0)
    out["size_cm"] = {**dict(zip("xyz", (round(float(v), 1) for v in size))), "zmin": round(float(co[:, 2].min()), 1)}
    counts = [sum(g.weight > 1e-4 for g in v.groups) for m in meshes for v in m.data.vertices]
    glow = [(m.matrix_world @ p.center).x for m in meshes for p in m.data.polygons if m.material_slots[p.material_index].material.name.startswith("Glow")]
    parents = {b.name: b.parent.name if b.parent else None for b in arm.data.bones} if arm else {}
    for bad, text in ((len(meshes) != 1, f"{len(meshes)} mallas"), (got != names, "huesos distintos de los previstos"), (any(parents.get(b, 0) != p for b, p in module.LEGACY.items()), "falta un hueso de los de siempre o cambia de padre"),
                      (out["materials"] != sorted(SLOTS), f"materiales {out['materials']}"), (out["triangles"] > ek.BUDGET["triangles"], f"{out['triangles']} triángulos"), (len(got) > ek.BUDGET["bones"], f"{len(got)} huesos"),
                      (min(counts) < 1 or max(counts) > 4, "vértices sin peso o con más de 4 huesos"), (any(m.data.color_attributes for m in meshes), "color de vértice que nadie usa"),
                      (not module.HEIGHT[0] < size[2] < module.HEIGHT[1], f"alto {size[2]:.1f} cm"), (not module.FLOOR[0] < co[:, 2].min() < module.FLOOR[1], f"punto más bajo a {co[:, 2].min():.1f} cm"), (max(glow) < 5, "los ojos no miran a +X")):
        if bad:
            errors.append(f"{os.path.basename(path)}: {text}")
    return out


def dress(module, obj, folder, outline=None):
    """Material de las vistas previas (no se exporta)."""
    import guardian_preview as gv
    import preview as pv

    gv.LOOKS["Mist"] = LOOK
    images = []
    for tag in ("Color", "Masks", "Normal"):
        image = bpy.data.images.load(os.path.join(folder, f"T_{module.NAME}_{tag}.png"))
        image.colorspace_settings.name = "sRGB" if tag == "Color" else "Non-Color"
        images.append(image)
    for i, slot in enumerate(("Mist", "Glow")):
        mat = obj.data.materials[i] = obj.data.materials[i].copy()  # varios modelos en la misma foto comparten nombre de ranura
        gv.material(mat, images, slot)
    pv.add_outline(obj, outline or module.OUTLINE, color=(0.022, 0.014, 0.045))
    bpy.data.materials[pv.OUTLINE_MATERIAL].use_backface_culling_shadow = True


def previews(module, arm, obj, actions, table, folder, out_dir):
    import guardian_preview as gv

    dress(module, obj, folder)
    ek.set_action(arm, actions["Idle"])
    bpy.context.scene.frame_set(0)
    target, dist = module.VIEW
    tag = module.NAME.lower()
    paths = [gv.shot(os.path.join(out_dir, f"{tag}-{n}.png"), a, target, dist, (760, 860), lens=80, elevation=6) for n, a in (("front", 0), ("threequarter", 35), ("side", 90), ("back", 205))]
    small = lambda path, angle, target, dist, size, elevation_deg, lens: gv.shot(path, angle, target, dist, size, lens=lens, elevation=elevation_deg, samples=12)
    paths.append(ek.contact_sheet(os.path.join(out_dir, f"{tag}-clips.png"), arm, actions, {n: {"frames": k.frames, **({"impact": k.impact} if k.impact else {})} for n, k in table.items()},
                                  (42, target, dist * 1.25, 8), shoot=small))
    return paths


def run(args, spec, repo, out_root, report, bld):
    """Punto de entrada de build.py."""
    module = __import__(spec["module_name"])
    errors = report.setdefault("errors", [])
    folder, blend = os.path.join(out_root, "Art", "export"), os.path.join(out_root, spec["blend"])
    mesh = f"SK_{module.NAME}"
    if args.mode == "previews":
        bpy.ops.wm.open_mainfile(filepath=blend)
        row = ek.read_enemies(os.path.join(repo, "Data", "Enemies.csv"))[module.NAME]
        table = module.clips(ek.timing(row, ek.read_balance(os.path.join(repo, "Data", "Balance.csv"))), row)
        report["previews"] = previews(module, bpy.data.objects["Armature"], bpy.data.objects[mesh], {n: bpy.data.actions[f"A_{module.NAME}_{n}"] for n in ek.CLIP_ORDER}, table, folder, os.path.abspath(args.previews))
        report["ok"] = True
        return
    if args.mode != "generate":
        raise RuntimeError(f"{module.NAME} se construye entero desde los scripts: usa el modo generate")
    os.makedirs(folder, exist_ok=True)
    arm, obj = make(module, repo, folder, report)
    actions, table = animate(module, repo, arm, obj, report)
    c.save_blend(blend)
    names = [b.name for b in arm.data.bones]
    mesh_path = os.path.join(folder, f"{mesh}.fbx")
    c.export_fbx(mesh_path, [arm, obj])
    paths = {}
    for name, action in actions.items():
        paths[name] = os.path.join(folder, f"A_{module.NAME}_{name}.fbx")
        ek.export_anim_fbx(paths[name], arm, action, table[name].frames)
    if args.previews:
        report["previews"] = previews(module, arm, obj, actions, table, folder, os.path.abspath(args.previews))
    report.update(verify(module, mesh_path, names, errors))
    for name, path in paths.items():
        out, errs = ek.verify_clip(path, names, table[name].frames)
        report["clips"][name].update(out)
        errors += errs
    report["ok"] = not errors
