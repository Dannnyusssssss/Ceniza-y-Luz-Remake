"""Guardián de Cristal: esqueleto, clips, niveles de detalle, exportación y comprobaciones (lo llama build.py con `--model Guardian`).

Los tiempos salen de Data/Guardian.json. Un clip se escribe con pocas poses clave en canales con sentido (`left` = giro, alzado del brazo,
de la hoja y de la punta, y torsión) y de ahí se calcula fotograma a fotograma: los tramos lejanos llegan con retraso, así los pétalos y la
cola se arrastran solos. La raíz nunca se mueve.
"""

import json
import math
import os

import bpy
import numpy as np
from mathutils import Euler, Quaternion, Vector

import common as c
import enemy_kit as ek
import guardian_body as gb
import guardian_paint as gp
from guardian_kit import unit

BUDGET = {"triangles": 40000, "materials": 4, "bones": 40}     # malla y coraza juntas
SIZES = {"SK_Guardian": 2048, "SK_GuardianArmor": 1024, "SM_GuardianSpike": 1024, "SM_GuardianShard": 256}
# El cuerpo y la coraza se exportan solo en LOD 0: Unreal reduce al importar (50 % y 22 %) y así no se guardan mallas repetidas.
LODS = {"SK_Guardian": (), "SK_GuardianArmor": (), "SM_GuardianSpike": (0.40,), "SM_GuardianShard": (0.40,)}
SKINNED = ("SK_Guardian", "SK_GuardianArmor")
SHORT = {"front": "front", "left": "left", "right": "right", "backleft": "bl", "backright": "br"}
DELAY = {"head": 2, "neck": 1, "core": 0, "petal_01": 0, "petal_02": 2, "petal_03": 4, "tail_01": 2, "tail_02": 4, "tail_03": 6, "tail_04": 8}


# ---------------------------------------------------------------------------
# Esqueleto
# ---------------------------------------------------------------------------

def bones():
    """[(nombre, cabeza, cola, padre)] en cm."""
    z = np.array([0.0, 0.0, 1.0])
    out = [("root", (0, 0, 0), (0, 0, 20), None), ("body", (0, 0, 212), (0, 0, 236), "root"), ("hips", (-8, 0, 186), (-8, 0, 150), "body"), ("chest", (-8, 0, 186), (-8, 0, 280), "body"),
           ("neck", (-14, 0, 292), (-17, 0, 303), "chest"), ("head", (-17, 0, 303), (6, 0, 385), "neck"), ("core", gb.CORE, gb.CORE + gb.AIM * 22, "chest")]
    for i in range(4):
        out.append((f"tail_{i + 1:02d}", gb.TAIL[i], gb.TAIL[i + 1], f"tail_{i:02d}" if i else "hips"))
    for name in gb.PETALS:
        q = gb.petal_joints(name)
        for i in range(3):
            out.append((f"petal_{name}_{i + 1:02d}", q[i], q[i + 1], f"petal_{name}_{i:02d}" if i else "chest"))
    for i, (_n, deg, rz, _h, bone, _l) in enumerate(gb.VALVES):
        r, h = np.interp(0.4, (0, 1), (rz[0][0], rz[-1][0])), (rz[0][1] + rz[-1][1]) / 2
        p = gb.heading(deg) * max(r, 40) + z * h
        out.append((f"armor_{i + 1:02d}", p, p + gb.heading(deg) * 20, bone))
    return out


def armature():
    data = bpy.data.armatures.new("Armature")
    arm = bpy.data.objects.new("Armature", data)
    bpy.context.scene.collection.objects.link(arm)
    for o in bpy.context.view_layer.objects:
        o.select_set(False)
    bpy.context.view_layer.objects.active = arm
    arm.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    for name, head, tail, parent in bones():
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


# ---------------------------------------------------------------------------
# Canales y curvas
# ---------------------------------------------------------------------------

def key(f, ease="io", **pose):
    """Pose clave en el fotograma `f`. Lo que no se nombra va a cero (o a escala 1)."""
    return f, ease, pose


EASE = {"io": lambda u: u * u * (3 - 2 * u), "in": lambda u: u**3, "out": lambda u: 1 - (1 - u) ** 3, "lin": lambda u: u,
        "back": lambda u: 1 + 2.4 * (u - 1) ** 3 + 1.4 * (u - 1) ** 2}
WIDTH = {"body": 6, "chest": 3, "hips": 3, "neck": 3, "head": 3, "core": 1, "tail": 2, "armor": 1, **{q: 5 for q in SHORT.values()}}


def rest(name):
    return (1.0,) if name == "core" else (0.0,) * WIDTH[name]


def value(keys, name, f):
    """Valor de un canal en el fotograma `f` (puede ser fraccionario)."""
    get = lambda k: np.array(k[2].get(name, rest(name)), float)
    if f <= keys[0][0]:
        return get(keys[0])
    for a, b in zip(keys, keys[1:]):
        if f <= b[0]:
            return get(a) + (get(b) - get(a)) * EASE[b[1]]((f - a[0]) / (b[0] - a[0]))
    return get(keys[-1])


class Clip:
    def __init__(self, frames, keys=None, wave=None, extra=None, loop=False, impact=None, still_end=True, floor=0.0):
        self.frames, self.keys, self.wave, self.extra, self.loop, self.impact, self.still_end, self.floor = frames, keys, wave, extra, loop, impact, still_end, floor

    def lag(self, f, d):
        """Retraso que se apaga en los extremos: el clip empieza y acaba clavado en su pose."""
        n = self.frames
        fade = min(1.0, f / 8.0) * (min(1.0, (n - f) / 10.0) if self.still_end else 1.0)
        return f - d * fade

    def read(self, name, f, d=0):
        if self.wave:
            return np.array(self.wave(name, 2 * math.pi * (f - d) / self.frames), float)
        return value(self.keys, name, self.lag(f, d))


def turn(rx=0.0, ry=0.0, rz=0.0):
    return Euler([math.radians(q) for q in (rx, ry, rz)], "XYZ").to_quaternion()


def pose_at(clip, f):
    """{hueso: (giro, posición, escala)} en los ejes del modelo."""
    out = {}
    b = clip.read("body", f)
    out["body"] = (turn(*b[3:]), Vector(b[:3]), 1.0)
    for name in ("chest", "hips", "neck", "head"):
        out[name] = (turn(*clip.read(name, f, DELAY.get(name, 0))), Vector(), 1.0)
    out["core"] = (Quaternion(), Vector(), float(clip.read("core", f)[0]))
    for i in range(1, 5):
        bend, swing = clip.read("tail", f, DELAY[f"tail_{i:02d}"])
        out[f"tail_{i:02d}"] = (turn(swing, bend, 0), Vector(), 1.0)
    for name, short in SHORT.items():
        d = gb.heading(gb.PETALS[name][0])
        across = Vector(np.cross((0, 0, 1), d))
        p = gb.petal_joints(name)
        for i in range(3):
            yaw, *lift, twist = clip.read(short, f, DELAY[f"petal_{i + 1:02d}"])
            q = Quaternion(across, -math.radians(lift[i]))
            if i < 2:
                q = q @ Quaternion(Vector(unit(p[i + 1] - p[i])), math.radians(twist * (0.22, 0.78)[i]))
            if i == 0:
                q = Quaternion((0, 0, 1), math.radians(yaw)) @ q
            out[f"petal_{name}_{i + 1:02d}"] = (q, Vector(), 1.0)
    flare = float(clip.read("armor", f)[0])
    for i, v in enumerate(gb.VALVES):
        out[f"armor_{i + 1:02d}"] = valve(i, flare)
    if clip.extra:
        clip.extra(f, out)
    return out


def valve(i, away, rise=0.0, tilt=0.0, scale=1.0):
    """Una valva apartada `away` cm de su sitio, subida `rise` y vencida hacia fuera `tilt` grados."""
    d = gb.heading(gb.VALVES[i][1])
    return Quaternion(Vector(np.cross((0, 0, 1), d)), math.radians(tilt)), Vector(d * away + np.array([0, 0, rise])), scale


def bake(arm, name, clip):
    action = bpy.data.actions.new(name)
    action.use_fake_user = True
    arm.animation_data_create()
    arm.animation_data.action = action
    prev = {}
    for f in range(clip.frames + 1):
        pose = pose_at(clip, 0 if clip.loop and f == clip.frames else f)
        for pb in arm.pose.bones:
            q, loc, scale = pose.get(pb.name, (Quaternion(), Vector(), 1.0))
            r = pb.bone.matrix_local.to_quaternion()
            q = r.inverted() @ q @ r
            if pb.name in prev and prev[pb.name].dot(q) < 0:
                q.negate()
            prev[pb.name] = q.copy()
            pb.rotation_quaternion, pb.location, pb.scale = q, r.inverted() @ loc, (max(scale, 0.001),) * 3
            for path in ("rotation_quaternion", "location", "scale"):
                pb.keyframe_insert(path, frame=f, group=pb.name)
    if clip.impact:
        action.pose_markers.new("Impact").frame = clip.impact[0]
        action.pose_markers.new("ActiveEnd").frame = clip.impact[1]
    if action.slots and arm.animation_data.action_slot is None:
        arm.animation_data.action_slot = action.slots[0]
    return action


# ---------------------------------------------------------------------------
# Clips
# ---------------------------------------------------------------------------

def mirror(p):
    """Pose de un pétalo para su simétrico: cambian de signo el giro y la torsión."""
    return (-p[0], p[1], p[2], p[3], -p[4])


def pair(front, back):
    return {"left": front, "right": mirror(front), "bl": back, "br": mirror(back)}


BUD = {**pair((-4, 26, 90, 50, 0), (4, 26, 92, 52, 0)), "front": (0, 55, 91, 32, 0)}  # todo cerrado alrededor de la cabeza


def shake(out, f, amount, bone="body", rate=2.6):
    """Temblor corto (grados), sin repetirse igual."""
    q, loc, s = out[bone]
    out[bone] = (turn(amount * math.sin(f * rate), amount * 0.8 * math.sin(f * rate * 1.31 + 1), 0) @ q, loc, s)


def ramp(x, a, b):
    u = min(1.0, max(0.0, (x - a) / (b - a)))
    return u * u * (3 - 2 * u)


def clips(t):
    n = ek.frames_of
    atk = t["attacks"]
    span = lambda q: (n(atk[q]["windup"]), n(atk[q]["windup"] + atk[q]["active"]), n(atk[q]["windup"] + atk[q]["active"] + atk[q]["recover"]))

    # --- Reposo: respira; una ola lenta pasa de un pétalo al siguiente.
    def idle(name, a):
        s = math.sin
        turnp = {"front": 0.0, "left": 0.9, "right": 1.5, "bl": 2.3, "br": 2.9}
        if name in turnp:
            q = a - turnp[name]
            return (2.0 * s(q), 4.0 * s(q), 5.0 * s(q), 5.5 * s(q), 0)
        return {"body": (2 * s(a + 0.8), 3 * s(a), 7 * s(a), 0.8 * s(a), 1.4 * s(a - 0.7), 0), "chest": (0, 1.2 * s(a - 0.6), 1.5 * s(a)), "hips": (1.5 * s(a - 0.9), 0, 0), "neck": (0, 1.0 * s(a - 1.0), 0),
                "head": (1.0 * s(a - 1.2), 1.6 * s(a - 1.0), 2.0 * s(a - 0.4)), "core": (1 + 0.035 * s(2 * a),), "tail": (3.0 * s(a), 4.5 * s(a - 0.6)), "armor": (1.4 * s(a - 0.5),)}[name]

    # --- Avance: nada, con una brazada de pétalos por ciclo y el cuerpo vencido hacia delante.
    def move(name, a):
        s = math.sin
        beat = s(a) + 0.28 * s(2 * a)                          # baja deprisa y sube despacio
        if name == "front":
            return (0, 16 + 6 * s(a - 0.4), 6 + 8 * s(a - 0.6), 8 + 8 * s(a - 0.8), 0)
        side = {"left": 1, "right": -1, "bl": 1, "br": -1}.get(name)
        if side:
            back = name in ("bl", "br")
            q = beat if not back else math.sin(a - 0.7) + 0.28 * math.sin(2 * a - 1.4)
            return (side * (10 if back else 20) - side * 7 * q, -9 + 13 * q, 4 + 17 * q, 6 + 17 * q, 0)
        return {"body": (4 * s(a + 1.2), 0, 8 * s(a - 1.9), 0, 13 + 2.5 * s(a - 1.4), 0), "chest": (0, 3 + 2 * s(a - 1.0), 0), "hips": (0, 7 + 3 * s(a - 0.4), 0), "neck": (0, -6, 0), "head": (0, -7 - 2 * s(a - 1.0), 0),
                "core": (1 + 0.03 * s(a),), "tail": (9 + 4.5 * s(a), 2.5 * s(a - 1.0)), "armor": (2 + 1.5 * s(a - 1.0),)}[name]

    # --- Despertar: capullo cerrado que tiembla, se encoge y se abre de golpe.
    N = n(t["awaken"])
    bowed = dict(BUD, body=(0, 0, 2, 0, 6, 0), neck=(0, 10, 0), head=(0, 22, 0), core=(0.45,), tail=(-7, 0))
    tight = dict(bowed, body=(0, 0, -9, 0, 10, 0), core=(0.35,), **pair((-6, 32, 92, 54, 0), (6, 32, 94, 56, 0)))
    wide = dict(pair((8, 6, 46, 30, 0), (6, 10, 44, 30, 0)), front=(0, 34, 22, 14, 0), body=(8, 0, 26, 0, -10, 0), chest=(0, -6, 0), head=(0, -14, 0), core=(1.35,), tail=(14, 0))

    def stir(f, out):
        shake(out, f, 1.5 * ramp(f, 2, 14) * (1 - ramp(f, 20, 25)))

    awaken = Clip(N, [key(0, **bowed), key(12, **bowed), key(21, **tight), key(29, "out", **wide), key(36, **pair((0, -7, -10, -6, 0), (0, -6, -9, -5, 0)), body=(0, 0, -7, 0, 4, 0), core=(1.05,), tail=(-4, 0)),
                      key(46, **pair((0, 2, 3, 2, 0), (0, 2, 3, 2, 0)), body=(0, 0, 2, 0, -1, 0)), key(N)], extra=stir)

    # --- Barrido: los dos pétalos de su derecha se estiran a un lado; los de la izquierda se recogen. Luego gira entero sobre sí mismo.
    hit, end, N = span("sweep")
    gather = dict(right=(8, -44, 72, 34, -30), br=(52, -20, 72, 34, -30), left=(16, 28, -20, -14, 0), bl=(-4, 24, -14, -10, 0), front=(-22, 6, 12, 6, 0), chest=(6, 2, -8), hips=(0, 0, 14), head=(4, 4, 24), tail=(2, 7), armor=(5,), core=(1.1,))
    cocked = dict(gather, right=(2, -40, 76, 40, -34), br=(46, -14, 76, 40, -34), chest=(9, 0, -12), head=(6, 2, 32), core=(1.18,))
    lash = dict(gather, right=(24, -46, 74, 38, -24), br=(58, -36, 74, 38, -24), chest=(-3, 9, 10), hips=(0, 0, -16), head=(0, 6, 4), tail=(6, -12), armor=(8,))
    away = dict(right=(10, -26, 40, 20, -10), br=(24, -18, 38, 20, -10), left=(8, 8, 10, 6, 0), bl=(4, 8, 8, 6, 0), front=(-10, 10, 10, 6, 0), chest=(0, 3, 4), hips=(0, 0, -8), tail=(5, -9), armor=(4,))
    sweep = Clip(N, [key(0), key(14, "out", **gather, body=(-18, 10, -8, 6, -2, -24)), key(hit - 5, "io", **cocked, body=(-26, 14, -12, 9, -4, -33)), key(hit, "in", **cocked, body=(-10, 8, -14, 6, 2, -28)),
                     key(hit + 6, "lin", **lash, body=(52, 0, -18, -4, 9, 62)), key(end, "lin", **lash, body=(48, 0, -16, -2, 7, 150)), key(end + 16, "out", **away, body=(14, 0, -4, 0, 2, 316)),
                     key(end + 28, "io", **pair((0, -4, -5, -3, 0), (0, -4, -4, -3, 0)), body=(0, 0, 3, 0, 0, 357)), key(N, body=(0, 0, 0, 0, 0, 360))], impact=(hit, end))

    # --- Púas: alza los pétalos como patas y los clava en el suelo; ahí se quedan, temblando, hasta que brotan.
    hit, end, N = span("spikes")
    rear = dict(pair((0, 24, 20, 26, 0), (0, 22, 20, 26, 0)), front=(0, 30, 24, 16, 0), body=(-10, 0, 40, 0, -9, 0), head=(0, 12, 0), tail=(12, 0), core=(1.05,), armor=(4,))
    stab = dict(pair((-6, -47, -10, 31, 0), (6, -47, -12, 30, 0)), front=(0, 16, 30, 24, 0), body=(6, 0, -10, 0, 10, 0), chest=(0, 6, 0), neck=(0, 6, 0), head=(0, 12, 0), tail=(14, 0), core=(1.15,), armor=(9,))
    press = dict(stab, body=(8, 0, -17, 0, 13, 0), core=(1.25,), **pair((-6, -45, -7, 33, 0), (6, -45, -9, 32, 0)))
    drive = dict(press, body=(10, 0, -34, 0, 17, 0), core=(1.4,), tail=(20, 0), armor=(14,), **pair((-6, -37, 0, 34, 0), (6, -37, -2, 33, 0)))

    def strain(f, out):
        shake(out, f, 0.9 * ramp(f, 24, hit) * (1 - ramp(f, hit, hit + 3)))

    spikes = Clip(N, [key(0), key(11, "out", **rear), key(16, "io", **rear), key(22, "in", **stab), key(hit - 2, "io", **press), key(hit + 1, "out", **drive), key(end, "io", **drive),
                      key(end + 12, "out", **pair((0, 8, 20, 12, 0), (0, 8, 18, 12, 0)), body=(-4, 0, 16, 0, -4, 0), tail=(-4, 0), armor=(2,)), key(N)], extra=strain, impact=(hit, end), floor=-45.0)

    # --- Fragmentos: abanico completo de cara al jugador y un latigazo hacia delante.
    hit, end, N = span("shards")
    fan = dict(pair((16, -40, 74, 38, 66), (-46, 17, 72, 38, 66)), front=(0, -8, -10, -6, 0), body=(-14, 0, 18, 0, -9, 0), chest=(0, -6, 0), head=(0, 8, 0), tail=(12, 0), core=(1.2,), armor=(12,))
    drawn = dict(fan, body=(-30, 0, 22, 0, -15, 0), core=(1.35,), **pair((28, -34, 78, 42, 74), (-36, 22, 78, 42, 74)))
    flick = dict(pair((-20, -34, 58, 26, 58), (-66, 0, 56, 24, 58)), front=(0, 26, 20, 8, 0), body=(34, 0, 4, 0, 14, 0), chest=(0, 8, 0), head=(0, -6, 0), tail=(-10, 0), core=(1.0,), armor=(6,))
    shards = Clip(N, [key(0), key(13, "out", **fan), key(hit - 4, "io", **drawn), key(hit + 1, "in", **flick), key(end, "out", **dict(flick, body=(38, 0, 0, 0, 16, 0))),
                      key(end + 15, "io", **pair((2, -8, -6, -5, 0), (2, -6, -5, -4, 0)), body=(-3, 0, -5, 0, -2, 0), tail=(3, 0)), key(N)], impact=(hit, end))

    # --- Coraza: se cierra en capullo, las valvas llegan de una en una y encajan; al trabarse da un golpe y vuelve a abrir los pétalos.
    N = n(t["shielding"])
    order = [9, 0, 4, 2, 1, 3, 7, 8, 5, 6, 10, 11]
    half = dict(pair((-4, 16, 70, 40, 0), (4, 16, 72, 42, 0)), front=(0, -4, -8, -4, 0))

    def gathering(f, out):
        for turn_, i in enumerate(order):
            u = min(1.0, max(0.0, (f - 9 - 1.7 * turn_) / 10.0))
            k = EASE["back"](u)
            flare = 7 * math.sin(math.pi * min(1.0, max(0.0, (f - 38) / 7.0)))
            out[f"armor_{i + 1:02d}"] = valve(i, 165 * (1 - k) + flare, 55 * (1 - k), 60 * (1 - k), 0.001 + ramp(u, 0, 0.7))

    shield = Clip(N, [key(0), key(11, "out", **half, body=(0, 0, 10, 0, 0, 0), head=(0, 10, 0), core=(1.3,)), key(34, **half, body=(0, 0, 16, 0, 0, 14), head=(0, 14, 0), core=(1.1,), tail=(-6, 0)),
                      key(39, "in", **half, body=(0, 0, -10, 0, 4, 0), head=(0, 6, 0), core=(1.0,)), key(46, "out", **pair((4, 4, 12, 8, 0), (4, 4, 12, 8, 0)), body=(0, 0, 8, 0, -3, 0), tail=(5, 0)), key(N)], extra=gathering)

    # --- Rotura: la coraza salta en doce trozos, el cuerpo se vence y queda colgando con el núcleo a la vista.
    N = n(t["stagger"])
    limp = dict(pair((4, -36, -16, 2, 10), (-2, -30, -16, 2, 8)), front=(8, -6, -8, -4, 0), body=(-26, 0, -9, 5, -9, 6), chest=(4, -7, 5), hips=(0, 8, 0), neck=(4, 10, 0), head=(9, 20, -6), tail=(10, 4), core=(0.86,))
    sway = dict(limp, body=(-22, 4, -12, -4, -7, -3), chest=(-3, -5, -4), head=(-8, 24, 6), tail=(8, -6), core=(0.94,), **pair((2, -39, -18, 0, 8), (0, -34, -18, 0, 8)))

    def burst(f, out):
        for i, v in enumerate(gb.VALVES):
            r = np.random.RandomState(600 + i)
            s = f / 30.0
            fast = 1 - math.exp(-3.4 * s)
            fall = r.uniform(120, 200) * s - 330 * s * s
            out[f"armor_{i + 1:02d}"] = valve(i, r.uniform(120, 190) * fast, max(fall, -v[2][-1][1] * 0.85), r.uniform(120, 320) * fast * (1 if i % 2 else -1), 1 - ramp(f, 12, 32))

    stagger = Clip(N, [key(0), key(5, "out", **pair((14, 10, 44, 30, 0), (6, 12, 40, 26, 0)), front=(0, 40, 30, 14, 0), body=(-46, 0, 12, 0, -20, 0), chest=(0, -10, 0), head=(0, -18, 0), tail=(-14, 0), core=(1.3,)),
                       key(20, "io", **limp), key(38, "io", **sway), key(56, "io", **limp), key(72, "io", **sway), key(86, "io", **pair((0, 5, 9, 5, 0), (0, 5, 9, 5, 0)), body=(0, 0, 8, 0, 3, 0), head=(0, -4, 0), core=(1.08,)), key(N)], extra=burst)

    # --- Golpe recibido: corto, para sonar encima de cualquier otro.
    hurt = Clip(12, [key(0), key(3, "out", **pair((5, 6, 12, 8, 0), (3, 6, 10, 7, 0)), front=(0, 10, 10, 5, 0), body=(-15, 0, 3, 3, -8, 3), chest=(0, -4, 0), head=(4, -9, 0), core=(1.16,), armor=(5,), tail=(-6, 2)), key(12)])

    # --- Derrota: se le apaga el núcleo, los pétalos se sueltan uno tras otro y el cuerpo baja ya vacío (la ceniza la pone el material).
    N = n(t["dissolve"])
    done = dict(pair((2, -24, -22, -8, 6), (0, -20, -22, -8, 6)), front=(0, -10, -10, -6, 0), body=(-18, 0, -14, 4, -8, 4), chest=(3, 10, 3), neck=(0, 12, 0), head=(6, 24, 0), tail=(6, 0))
    drop = {"backright": 20, "left": 27, "front": 34, "right": 41, "backleft": 48}

    def crumble(f, out):
        shake(out, f, 1.7 * ramp(f, 4, 12) * (1 - ramp(f, 26, 40)))
        beat = 1 + 0.16 * math.sin(f * 0.55) * (1 - ramp(f, 20, 40))   # menos de tres latidos por segundo
        out["core"] = (Quaternion(), Vector(), max(0.001, beat * (1.15 - 0.15 * ramp(f, 30, 50)) * (1 - 0.62 * ramp(f, 48, 66))))
        for name, start in drop.items():
            s = max(0.0, f - start) / 30.0
            d = gb.heading(gb.PETALS[name][0])
            q, _l, _s = out[f"petal_{name}_01"]
            tip = Quaternion(Vector(np.cross((0, 0, 1), d)), math.radians(38 * s))
            out[f"petal_{name}_01"] = (tip @ q, Vector(d * 60 * s + np.array([0, 0, -50 * s * s])), 1 - ramp(s, 0.25, 0.95))
        for i in range(len(gb.VALVES)):
            out[f"armor_{i + 1:02d}"] = valve(i, 0, scale=1 - ramp(f, 0, 8))

    defeat = Clip(N, [key(0), key(5, "out", **pair((10, 10, 30, 20, 0), (6, 10, 28, 18, 0)), front=(0, 30, 20, 10, 0), body=(-30, 0, 14, 0, -16, 0), chest=(0, -8, 0), head=(0, -20, 0), tail=(-12, 0)), key(24, "io", **done),
                      key(46, "io", **dict(done, body=(-20, 0, -8, -3, -4, 0))), key(N, "in", **dict(done, body=(-14, 0, -30, 5, 8, 6), head=(8, 34, 0), tail=(2, 0)))], extra=crumble, still_end=False, floor=-25.0)

    return {"Idle": Clip(90, wave=idle, loop=True), "Move": Clip(36, wave=move, loop=True), "Awaken": awaken, "Sweep": sweep, "Spikes": spikes, "Shards": shards, "Shield": shield, "Stagger": stagger, "Hurt": hurt, "Defeat": defeat}


def expected(t):
    a = lambda q: sum(t["attacks"][q][k] for k in ("windup", "active", "recover"))
    return {"Awaken": t["awaken"], "Sweep": a("sweep"), "Spikes": a("spikes"), "Shards": a("shards"), "Shield": t["shielding"], "Stagger": t["stagger"], "Defeat": t["dissolve"]}


# ---------------------------------------------------------------------------
# Niveles de detalle y exportación
# ---------------------------------------------------------------------------

def lod(obj, name, ratio, arm):
    """Copia aligerada: conserva UV, pesos y ranuras; las normales se recogen de la original."""
    me = obj.data.copy()
    out = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(out)
    for g in obj.vertex_groups:
        out.vertex_groups.new(name=g.name)
    for o in bpy.context.view_layer.objects:
        o.select_set(False)
    out.select_set(True)
    bpy.context.view_layer.objects.active = out
    m = out.modifiers.new("Less", "DECIMATE")
    m.ratio, m.use_collapse_triangulate = ratio, True
    bpy.ops.object.modifier_apply(modifier=m.name)
    m = out.modifiers.new("Normals", "DATA_TRANSFER")
    m.object, m.use_loop_data, m.data_types_loops, m.loop_mapping = obj, True, {"CUSTOM_NORMAL"}, "POLYINTERP_NEAREST"
    bpy.ops.object.modifier_apply(modifier=m.name)
    if arm:
        ek.bind(out, arm)
    return out


def verify(path, name, names, errors):
    """Reimporta un FBX: triángulos, materiales, huesos, pesos y medidas."""
    ek.import_fbx(path)
    meshes = [o for o in bpy.data.objects if o.type == "MESH"]
    arm = next((o for o in bpy.data.objects if o.type == "ARMATURE"), None)
    tag = os.path.basename(path)
    tris = sum(len(p.vertices) - 2 for m in meshes for p in m.data.polygons)
    mats = sorted({s.material.name.split(".")[0] for m in meshes for s in m.material_slots if s.material})
    co = np.array([m.matrix_world @ v.co for m in meshes for v in m.data.vertices])
    if len(meshes) != 1:
        errors.append(f"{tag}: {len(meshes)} mallas")
    if mats != sorted(gb.SLOTS[name]):
        errors.append(f"{tag}: materiales {mats}")
    if any(not m.data.uv_layers for m in meshes):
        errors.append(f"{tag}: sin UV")
    if name in SKINNED:
        got = [b.name for b in arm.data.bones] if arm else []
        if got != names:
            errors.append(f"{tag}: huesos distintos de los previstos")
        loose = sum(not any(g.weight > 1e-4 for g in v.groups) for m in meshes for v in m.data.vertices)
        over = sum(sum(g.weight > 1e-4 for g in v.groups) > 4 for m in meshes for v in m.data.vertices)
        if loose or over:
            errors.append(f"{tag}: {loose} vértices sin peso y {over} con más de 4 huesos")
    elif arm:
        errors.append(f"{tag}: no debe llevar esqueleto")
    return {"triangles": tris, "materials": mats, "min_cm": [round(float(q), 1) for q in co.min(axis=0)], "max_cm": [round(float(q), 1) for q in co.max(axis=0)]}


def seam(arm, obj, action, frames):
    """Cuánto se separan el primer y el último fotograma de un ciclo (cm)."""
    ek.set_action(arm, action)
    got = []
    for f in (0, frames):
        bpy.context.scene.frame_set(f)
        ev = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
        got.append(np.array([v.co[:] for v in ev.data.vertices]))
    return float(np.abs(got[0] - got[1]).max())


def make(repo, folder, report, textures=True):
    """Construye mallas, texturas, esqueleto y clips en la escena vacía."""
    with open(os.path.join(repo, "Data", "Guardian.json"), encoding="utf-8") as f:
        t = json.load(f)
    c.reset_scene()
    arm, objs, errors = armature(), {}, report.setdefault("errors", [])
    for name in gb.BUILD:
        k = gb.BUILD[name]()
        objs[name] = k.to_object(name, gb.SLOTS[name], density=gb.DENSITY)
        base = name.split("_")[1]
        body = name == "SK_Guardian"
        if textures:
            paths, info = gp.bake(k, objs[name], SIZES[name], folder, base, gb.CORE if body else None, gb.AIM if body else None)
            report.setdefault("textures", []).extend({"file": os.path.basename(p), "size": [s, s], "mb": round(os.path.getsize(p) / 1e6, 2)} for p, s in zip(paths, (SIZES[name], SIZES[name] // 2, SIZES[name])))
        if name in SKINNED:
            ek.bind(objs[name], arm)
    actions, info = {}, {}
    table = clips(t)
    want = expected(t)
    for name, clip in table.items():
        actions[name] = bake(arm, f"A_Guardian_{name}", clip)
        info[name] = {"frames": clip.frames, "seconds": round(clip.frames / 30, 3), "loop": clip.loop}
        if name in want:
            info[name]["csv_seconds"] = round(want[name], 3)
            if abs(clip.frames - want[name] * 30) > 1.0:
                errors.append(f"{name}: {clip.frames} fotogramas no cuadran con {want[name]} s")
        if clip.impact:
            info[name].update(impact_frame=clip.impact[0], active_end_frame=clip.impact[1])
        low = ek.mesh_lowest(arm, objs["SK_Guardian"], actions[name], clip.frames, 3)
        info[name]["mesh_lowest_cm"] = round(low, 1)
        if low < clip.floor:
            errors.append(f"{name}: la malla baja a {low:.1f} cm")
        if clip.loop:
            gap = seam(arm, objs["SK_Guardian"], actions[name], clip.frames)
            if gap > 0.05:
                errors.append(f"{name}: el ciclo no cierra ({gap:.2f} cm)")
    ek.set_action(arm, None)
    ek.rest_pose(arm)
    report["clips"] = info
    return arm, objs, actions, table


def run(args, spec, repo, out_root, report, bld):
    """Punto de entrada de build.py."""
    errors = report.setdefault("errors", [])
    folder = os.path.join(out_root, "Art", "export")
    blend = os.path.join(out_root, spec["blend"])
    if args.mode == "previews":
        bpy.ops.wm.open_mainfile(filepath=blend)
        import guardian_preview as gv

        report["previews"] = gv.sheet({name: bpy.data.objects[name] for name in gb.BUILD}, folder, os.path.abspath(args.previews))
        report["ok"] = True
        return
    if args.mode != "generate":
        raise RuntimeError("El Guardián se construye entero desde los scripts: usa el modo generate")
    os.makedirs(folder, exist_ok=True)
    arm, objs, actions, table = make(repo, folder, report)
    c.save_blend(blend)
    names = [b.name for b in arm.data.bones]
    files = {}
    for name, obj in objs.items():
        rig = arm if name in SKINNED else None
        for level, ratio in enumerate((None, *LODS[name])):
            tag = name + (f"_LOD{level}" if level else "")
            piece = lod(obj, tag, ratio, rig) if level else obj
            files[tag] = (os.path.join(folder, tag + ".fbx"), name)
            c.export_fbx(files[tag][0], ([rig] if rig else []) + [piece])
    paths = {}
    for name, action in actions.items():
        paths[name] = os.path.join(folder, f"A_Guardian_{name}.fbx")
        ek.export_anim_fbx(paths[name], arm, action, table[name].frames)
    if args.previews:
        ek.set_action(arm, None)
        ek.rest_pose(arm)
        import guardian_preview as gv

        report["previews"] = gv.sheet(objs, folder, os.path.abspath(args.previews))
    report["props"] = {tag: verify(path, name, names, errors) for tag, (path, name) in files.items()}
    total = sum(report["props"][q]["triangles"] for q in SKINNED)
    slots = {m for q in SKINNED for m in report["props"][q]["materials"]}
    report.update(total_triangles=total, bones=len(names))
    if total > BUDGET["triangles"] or len(names) > BUDGET["bones"] or len(slots) > BUDGET["materials"]:
        errors.append(f"fuera de presupuesto: {total} triángulos, {len(names)} huesos, {len(slots)} materiales")
    for name, path in paths.items():
        out, errs = ek.verify_clip(path, names, table[name].frames)
        report["clips"][name].update(out)
        errors += errs
    report["ok"] = not errors
