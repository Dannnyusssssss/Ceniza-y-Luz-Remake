"""Coloso de Bruma: poses y clips. Las manos y los pies se colocan en el espacio y los codos y rodillas se resuelven solos, así los pies no
patinan y los puños caen donde se hace el daño (a `SlamReach` cm por delante, con radio `HitRadius`).

Un clip se escribe con pocas poses clave en canales con sentido; lo que no se nombra se queda en la postura de guardia (`GUARD`):
pelvis (x, y, z, alabeo, cabeceo, guiñada), spine y head (alabeo, cabeceo, guiñada), jaw (abertura), core (tamaño de la brasa),
shoulder_* (alzado, giro al frente), arm_* (alzado al frente, apertura hacia fuera, estirado de 0 a 1, codo hacia fuera), fist_* (cabeceo,
alabeo), foot_* (x, y, z, punta) y mist (curva, vaivén, tamaño). Centímetros y grados; la raíz nunca se mueve.
"""

import math

import numpy as np
from mathutils import Euler, Matrix, Quaternion, Vector

import coloso as body

FPS = 30
SIDES = (("l", 1), ("r", -1))
GUARD = {"pelvis": (0, 0, -6, 0, 5, 0), "spine": (0, 5, 0), "head": (0, -7, 0), "jaw": (0,), "core": (1.0,), "mist": (0, 0, 1.0)}
for _n, _s in SIDES:
    GUARD.update({f"shoulder_{_n}": (0, 0), f"arm_{_n}": (6, 2, 0.95, 0), f"fist_{_n}": (0, 0), f"foot_{_n}": (0, 0, 0, 0)})
EASE = {"io": lambda u: u * u * (3 - 2 * u), "in": lambda u: u**2.4, "out": lambda u: 1 - (1 - u) ** 2.6, "lin": lambda u: u, "back": lambda u: 1 + 2.4 * (u - 1) ** 3 + 1.4 * (u - 1) ** 2}

_BONES = {n: (Vector(h), Vector(t), p) for n, h, t, p in body.bones()}
_SOLE = 17.0                                                   # alto del tobillo con el pie apoyado
_FIST_LOW = 17.6                                               # del centro del puño al suelo cuando apoya


def deg(rx=0.0, ry=0.0, rz=0.0):
    return Euler([math.radians(q) for q in (rx, ry, rz)], "XYZ").to_quaternion()


def _frame(along, bend):
    x = along.normalized()
    y = (bend - x * bend.dot(x)).normalized()
    return Matrix((x, y, x.cross(y))).transposed()


def _limb(start, end, pole, a, b):
    """Articulación media de un miembro de tramos `a` y `b` que va de `start` a `end`, doblado hacia `pole`."""
    v = end - start
    d = min(max(v.length, abs(a - b) + 1.0), (a + b) * 0.9985)
    x = v.normalized()
    y = (pole - x * pole.dot(x)).normalized()
    c = (a * a + d * d - b * b) / (2 * a * d)
    return start + x * (a * c) + y * (a * math.sqrt(max(0.0, 1 - c * c))), start + x * d


def _turned(rest_dir, rest_bend, new_dir, new_bend):
    return (_frame(new_dir, new_bend) @ _frame(rest_dir, rest_bend).inverted()).to_quaternion()


def solve(p):
    """{hueso: (giro, posición, escala)} en los ejes del modelo y relativo a su padre, y dónde quedan los puños y los pies."""
    turn, at, out = {"root": Quaternion()}, {"root": Vector()}, {}

    def put(name, q, loc=Vector(), scale=1.0):
        head, _t, up = _BONES[name]
        base = _BONES[up][0]
        turn[name], at[name] = q, at[up] + turn[up] @ (head - base + loc)
        out[name] = (turn[up].inverted() @ q, loc, scale)

    v = p["pelvis"]
    put("pelvis", deg(*v[3:]), Vector(v[:3]))
    put("spine", turn["pelvis"] @ deg(*p["spine"]))
    put("head", turn["spine"] @ deg(*p["head"]))
    put("jaw", turn["head"] @ deg(0, p["jaw"][0], 0))
    put("core", turn["spine"], scale=p["core"][0])
    bend, sway, size = p["mist"]
    for n, k in (("l", 1.0), ("c", 0.8), ("r", 1.15)):
        put(f"mist_{n}_01", turn["spine"] @ deg(sway * k, bend * k, 0), scale=size)
        put(f"mist_{n}_02", turn[f"mist_{n}_01"] @ deg(sway * 1.3 * k, bend * 1.4 * k, 0))
    for n, s in SIDES:
        rise, front = p[f"shoulder_{n}"]
        put(f"clavicle_{n}", turn["spine"] @ deg(rise * s, 0, front * -s))
        upper, lower, hand = (_BONES[f"{q}_{n}"][0] for q in ("upperarm", "lowerarm", "hand"))
        a, b = (lower - upper).length, (hand - lower).length
        shoulder = at[f"clavicle_{n}"] + turn[f"clavicle_{n}"] @ (upper - _BONES[f"clavicle_{n}"][0])
        lift, wide, reach, flare = p[f"arm_{n}"]
        rest = (hand - upper).normalized()
        pole = (lower - upper) - rest * (lower - upper).dot(rest)
        swing = deg(0, -lift, 0) @ deg(wide * s, 0, 0)
        aim = swing @ rest
        out_pole = swing @ (Quaternion(rest, math.radians(flare * s)) @ pole)
        elbow, wrist = _limb(shoulder, shoulder + aim * (reach * (a + b)), out_pole, a, b)
        put(f"upperarm_{n}", _turned(lower - upper, pole, elbow - shoulder, out_pole))
        put(f"lowerarm_{n}", _turned(hand - lower, pole, wrist - elbow, out_pole))
        put(f"hand_{n}", turn[f"lowerarm_{n}"] @ deg(p[f"fist_{n}"][1] * s, p[f"fist_{n}"][0], 0))
        hip, knee, ankle = (_BONES[f"{q}_{n}"][0] for q in ("thigh", "calf", "foot"))
        a, b = (knee - hip).length, (ankle - knee).length
        top = at["pelvis"] + turn["pelvis"] @ (hip - _BONES["pelvis"][0])
        dx, dy, dz, tip = p[f"foot_{n}"]
        goal = ankle + Vector((dx, dy * s, dz))
        front = Vector((1.0, 0.22 * s, 0.0))                   # las rodillas apuntan un poco hacia fuera
        kn, an = _limb(top, goal, front, a, b)
        put(f"thigh_{n}", _turned(knee - hip, front, kn - top, front))
        put(f"calf_{n}", _turned(ankle - knee, front, an - kn, front))
        put(f"foot_{n}", deg(0, tip, 0))
    where = {f"fist_{n}": at[f"hand_{n}"] + turn[f"hand_{n}"] @ (Vector(body.side(body.FIST, s)) - _BONES[f"hand_{n}"][0]) for n, s in SIDES}
    where.update({f"foot_{n}": at[f"foot_{n}"] for n, _s in SIDES})
    return out, where


def reach_for(pose, target):
    """Ajusta alzado, apertura y estirado de los dos brazos para que el centro de cada puño caiga en `target` = (x, |y|, z)."""
    pose = dict(pose)
    for n, s in SIDES:
        goal = Vector((target[0], target[1] * s, target[2]))
        u = np.array(pose.get(f"arm_{n}", GUARD[f"arm_{n}"]), float)

        def miss(w):
            q = {**GUARD, **pose, f"arm_{n}": (*w, u[3])}
            return np.array(solve(q)[1][f"fist_{n}"] - goal)

        w = u[:3].copy()
        for _ in range(40):                                    # Gauss-Newton con derivadas por diferencias
            e = miss(w)
            if np.linalg.norm(e) < 0.05:
                break
            step = np.array([0.5, 0.5, 0.005])
            j = np.stack([(miss(w + step * np.eye(3)[i]) - e) / step[i] for i in range(3)], axis=1)
            move = np.linalg.solve(j.T @ j + 1e-3 * np.eye(3), -j.T @ e)
            w = w + np.clip(move, (-15, -15, -0.15), (15, 15, 0.15))
            w[2] = min(max(w[2], 0.30), 0.998)
        pose[f"arm_{n}"] = (*w, u[3])
    return pose


def both(**pose):
    """Duplica los canales sin lado: `arm=...` vale para `arm_l` y `arm_r`."""
    out = {}
    for k, v in pose.items():
        for name in ((f"{k}_l", f"{k}_r") if k in ("shoulder", "arm", "fist", "foot") else (k,)):
            out[name] = v
    return out


def key(f, pose=None, ease="io"):
    return f, {**GUARD, **(pose or {})}, ease


class Clip:
    def __init__(self, frames, keys=None, wave=None, shake=None, impact=None):
        self.frames, self.keys, self.wave, self.shake, self.impact, self.loop = frames, keys, wave, shake, impact, wave is not None

    def channels(self, f):
        if self.wave:
            return {**GUARD, **self.wave(2 * math.pi * (f % self.frames) / self.frames)}
        out = {}
        for name in GUARD:
            late = 2.5 * min(1, f / 6) * min(1, (self.frames - f) / 6) if name == "mist" else 0.0
            out[name] = self._read(name, f - late)
        if self.shake:
            self.shake(f, out)
        return out

    def _read(self, name, f):
        k = self.keys
        if f <= k[0][0]:
            return np.array(k[0][1][name], float)
        for a, b in zip(k, k[1:]):
            if f <= b[0]:
                u = EASE[b[2]]((f - a[0]) / (b[0] - a[0]))
                return np.array(a[1][name], float) * (1 - u) + np.array(b[1][name], float) * u
        return np.array(k[-1][1][name], float)


# ---------------------------------------------------------------------------
# Poses principales
# ---------------------------------------------------------------------------

STEP = (40.0, 4.0, 0.0, 0.0)                                   # el paso adelante con el que descarga el golpe


def raised(high=1.0):
    """Los dos brazos en alto, pecho abierto y cabeza atrás: el aviso."""
    return {**both(shoulder=(38, 0), arm=(166, 6, 0.96, 0), fist=(-14, 0)), "pelvis": (-8, 0, -13 + 3 * high, 0, -6, 0), "spine": (0, -13 - 3 * high, 0), "head": (0, 10, 0), "jaw": (20,), "core": (1.22,), "mist": (16, 0, 1.15)}


def slam(reach):
    """Los puños en el suelo, delante. `reach` = a qué distancia hace daño."""
    pose = {**both(shoulder=(4, 8), arm=(42, -14, 0.96, 38), fist=(4, 0)), "pelvis": (34, 0, -37, 0, 20, 0), "spine": (0, 24, 0), "head": (0, -30, 0), "jaw": (12,), "core": (0.86,), "mist": (-24, 0, 1.0), "foot_l": STEP, "foot_r": (-14, 6, 11, 16)}
    return reach_for(pose, (reach, 27.0, _FIST_LOW))


def clips(t, reach=170.0):
    s, c = math.sin, math.cos

    def idle(a):                                               # respira hondo; la brasa late con él
        w = {"pelvis": (0, 1.6 * s(a), -6 - 1.6 * s(a - 0.3), 0.7 * s(a), 5, 0), "spine": (-0.9 * s(a), 5 - 2.4 * s(a), 0.8 * s(a - 0.8)), "head": (0.6 * s(a - 0.6), -7 + 2.2 * s(a - 0.5), 1.8 * s(a - 1.1)), "jaw": (2.5 + 2.5 * s(a - 0.4),), "core": (1 + 0.05 * s(a),),
             "mist": (3.5 * s(a - 0.9), 3 * s(a - 0.3), 1 + 0.03 * s(a - 1.2))}
        for n, sg in SIDES:
            w[f"shoulder_{n}"] = (1.8 * s(a), 0)
            w[f"arm_{n}"] = (6 + 1.8 * s(a - 0.9), 2 + 1.0 * s(a - 0.5), 0.95 - 0.006 * s(a), 0)
            w[f"fist_{n}"] = (2.5 * s(a - 1.3), 0)
        return w

    def move(a):                                               # paso pesado: el pie apoyado va hacia atrás a la velocidad del juego
        w = {"pelvis": (4, 5.0 * s(a), -18 + 2.4 * c(2 * a + 0.6), 3.0 * s(a), 9, -5 * c(a)), "spine": (-4.0 * s(a), 9 + 1.6 * c(2 * a - 0.5), 9 * c(a)), "head": (1.5 * s(a - 0.3), -13 - 1.2 * c(2 * a - 0.9), -4 * c(a)), "jaw": (4 + 2 * c(2 * a),), "core": (1 + 0.05 * c(2 * a),), "mist": (-7 + 4 * c(2 * a - 0.8), 5 * s(a - 0.8), 1.0)}
        for n, sg in SIDES:
            u = (a / (2 * math.pi) + (0.0 if sg > 0 else 0.5)) % 1.0
            half = 0.52                                        # parte del ciclo con el pie en el suelo
            long = 150.0 * 36 / FPS * half
            if u < half:
                foot = (long / 2 - long * u / half, 0, 0, 0)
                heel = max(0.0, (u / half - 0.80) / 0.20)
                foot = (foot[0], 0, 9 * heel**2, 16 * heel**2)
            else:
                v = (u - half) / (1 - half)
                e = v * v * (3 - 2 * v)
                foot = (-long / 2 + long * e, 2.5 * s(math.pi * v), 9 * (1 - v) ** 2 + 17 * s(math.pi * v), 16 * (1 - v) ** 2 - 14 * s(math.pi * v) * v)
            w[f"foot_{n}"] = foot
            b = a + (0.0 if sg > 0 else math.pi)
            w[f"arm_{n}"] = (16 - 24 * c(b - 0.35), 3 + 2 * s(b), 0.93 + 0.02 * c(b), 0)
            w[f"shoulder_{n}"] = (2.5 * c(2 * a), -5 * c(b))
            w[f"fist_{n}"] = (-7 * c(b - 1.0), 0)
        return w

    n = t["windup"]
    up, top = raised(0.0), raised(1.0)
    load = {**both(shoulder=(6, 0), arm=(-8, 12, 0.90, 0), fist=(8, 0)), "pelvis": (-4, 0, -24, 0, 12, 0), "spine": (0, 16, 0), "head": (0, -12, 0), "core": (0.9,), "mist": (-10, 0, 1.0)}
    lift = {**both(shoulder=(22, 0), arm=(88, 20, 0.93, 0), fist=(-6, 0)), "pelvis": (-6, 0, -12, 0, 0, 0), "spine": (0, -4, 0), "head": (0, -2, 0), "jaw": (10,), "core": (1.1,), "mist": (4, 0, 1.1), "foot_l": (20, 3, 15, -8)}
    up, top = {**up, "foot_l": STEP}, {**top, "foot_l": STEP}
    tip = {**both(shoulder=(30, 4), arm=(140, 4, 0.985, 0), fist=(-10, 0)), "pelvis": (8, 0, -12, 0, 4, 0), "spine": (0, 2, 0), "head": (0, -8, 0), "jaw": (22,), "core": (1.25,), "mist": (10, 0, 1.1), "foot_l": STEP}

    def strain(f, out):                                        # tiembla con las piedras en alto
        k = min(1.0, max(0.0, (f - 18) / 4)) * min(1.0, max(0.0, (n - 3 - f) / 2))
        out["spine"] = out["spine"] + k * np.array([1.0 * s(f * 2.1), 0.7 * s(f * 2.9), 0])
        for q, sg in SIDES:
            out[f"arm_{q}"] = out[f"arm_{q}"] + k * np.array([1.4 * s(f * 2.5 + sg), 0.8 * s(f * 1.9 + sg), 0, 0])

    windup = Clip(n, [key(0), key(6, load, "out"), key(13, lift), key(19, up, "out"), key(n - 4, top), key(n, tip, "in")], shake=strain)

    n, act = t["attack"], t["active"]
    down = slam(reach)
    mid = {**both(shoulder=(16, 8), arm=(88, -4, 0.985, 0), fist=(-4, 0)), "pelvis": (24, 0, -24, 0, 13, 0), "spine": (0, 16, 0), "head": (0, -20, 0), "jaw": (22,), "core": (1.25,), "mist": (4, 0, 1.0), "foot_l": STEP, "foot_r": (-8, 4, 5, 7)}
    bounce = reach_for({**down, "pelvis": (33, 0, -34, 0, 19, 0), "spine": (0, 22, 0), "mist": (20, 0, 1.1)}, (reach - 2, 28.0, _FIST_LOW + 5))
    rest = reach_for({**down, "pelvis": (31, 0, -37, 0, 20, 0), "spine": (0, 27, 0), "head": (0, -20, 0), "jaw": (6,), "core": (0.80,), "mist": (4, 0, 1.0)}, (reach - 4, 29.0, _FIST_LOW))
    haul = {**both(shoulder=(6, 4), arm=(34, 2, 0.86, 0), fist=(10, 0)), "pelvis": (14, 0, -25, 0, 14, 0), "spine": (0, 18, 0), "head": (0, -14, 0), "jaw": (3,), "core": (0.9,), "mist": (-6, 0, 1.0), "foot_l": (38, 4, 0, 0), "foot_r": (-6, 3, 4, 5)}
    back = {**both(shoulder=(2, 0), arm=(12, 5, 0.92, 0), fist=(4, 0)), "pelvis": (2, -3, -13, -2, 8, 0), "spine": (0, 9, 0), "head": (0, -9, 0), "foot_l": (18, 3, 10, -4), "mist": (3, 0, 1.0)}
    k = n / 47.0
    attack = Clip(n, [key(0, tip), key(1, mid, "lin"), key(2, down, "lin"), key(act, bounce, "out"), key(act + 3, rest), key(round(19 * k), rest), key(round(30 * k), haul), key(round(38 * k), back), key(n)], impact=(t["impact"], act))

    n = t["stagger"]
    hit = {**both(shoulder=(10, -6), arm=(-14, 16, 0.90, 0), fist=(-10, 0)), "pelvis": (-13, 0, -11, 3, -7, 6), "spine": (3, -12, 5), "head": (4, -14, 6), "jaw": (14,), "core": (0.78,), "mist": (22, 6, 1.1), "foot_r": (-10, 2, 0, 0)}
    stagger = Clip(n, [key(0), key(3, hit, "out"), key(6, {**hit, "pelvis": (-10, 0, -13, 2, -3, 4), "spine": (2, -4, 3), "head": (2, -8, 3), "core": (0.9,)}), key(n)])

    n = t["spawn"]
    heap = {**both(shoulder=(-4, 12), arm=(46, -8, 0.62, 0), fist=(20, 0)), "pelvis": (-4, 0, -46, 0, 26, 0), "spine": (0, 40, 0), "head": (0, 12, 0), "core": (0.25,), "mist": (-30, 0, 0.15), "foot_l": (6, 8, 0, 0), "foot_r": (-6, 8, 0, 0)}
    push = {**both(shoulder=(2, 4), arm=(30, 2, 0.80, 0), fist=(12, 0)), "pelvis": (2, 0, -30, 0, 16, 0), "spine": (0, 26, 0), "head": (0, 2, 0), "core": (0.8,), "mist": (-8, 0, 0.8), "foot_l": (6, 8, 0, 0), "foot_r": (-6, 8, 0, 0)}
    open_ = {**both(shoulder=(16, -6), arm=(4, 16, 0.95, 0), fist=(-8, 0)), "pelvis": (-3, 0, -5, 0, -2, 0), "spine": (0, -7, 0), "head": (0, -14, 0), "jaw": (20,), "core": (1.25,), "mist": (16, 0, 1.2), "foot_l": (3, 4, 0, 0), "foot_r": (-3, 4, 0, 0)}
    spawn = Clip(n, [key(0, heap), key(round(0.25 * n), {**heap, "core": (0.5,), "head": (0, 10, 0), "mist": (-26, 0, 0.4)}), key(round(0.5 * n), push, "in"), key(round(0.75 * n), open_, "out"), key(n)])
    return {"Idle": Clip(72, wave=idle), "Move": Clip(36, wave=move), "Windup": windup, "Attack": attack, "Stagger": stagger, "Spawn": spawn}
