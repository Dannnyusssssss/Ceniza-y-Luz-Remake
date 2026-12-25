"""Rig de animación por código para el esqueleto común de los gemelos.

Una pose se describe con pocos parámetros legibles (espacio de diseño: metros, Z arriba, el personaje mira a -Y,
+X es su izquierda) y aquí se resuelve en giros de huesos:
- `pelvis`: desplazamiento (x, y, z) de la pelvis; `hips`, `spine1..3`, `neck`, `head`, `clav_l/r`:
  (cabeceo, alabeo, guiñada) en grados, cada uno relativo a su padre. Cabeceo + = inclinarse hacia delante,
  alabeo + = hacia su izquierda, guiñada + = girar la cara hacia su izquierda.
- Piernas por IK con el pie apoyado de verdad: `foot_l/r` = (x, y, alto sobre el suelo, cabeceo + = punta
  arriba, guiñada, giro de los dedos + = arriba). El tobillo se coloca para que el punto más bajo del pie (talón,
  bola o punta) quede a ese alto. `knee_l/r`: hacia dónde apunta la rodilla. `legfk_l/r` + `legfk_w`: piernas por
  FK relativas a la pelvis (muslo cabeceo/alabeo, flexión de rodilla, cabeceo del pie), mezcladas con la IK.
- Brazos por IK en el espacio del pecho (las posiciones se dan como si el pecho estuviera en reposo):
  `hand_r` (muñeca), `blade` (dirección de la Hoja), `elbow_r` (polo del codo), `roll_r` (giro de la mano sobre
  la hoja); `hand_l`, `elbow_l`, `palm_l` (hacia dónde mira la palma) y `curl_l` (0 abierta, 1 puño).
La mano derecha cierra el puño sobre la empuñadura (la Hoja va en `weapon_r`), salvo que la pose traiga `palm_r` y
`curl_r`: entonces cuelga suelta como la izquierda (personajes sin Hoja).
"""

import math

from mathutils import Quaternion, Vector

import body as bd
import skeleton as sk

LEGS = {"l": ("thigh_l", "calf_l", "foot_l", "ball_l"), "r": ("thigh_r", "calf_r", "foot_r", "ball_r")}
ARMS = {"l": ("clavicle_l", "upperarm_l", "lowerarm_l", "hand_l"), "r": ("clavicle_r", "upperarm_r", "lowerarm_r", "hand_r")}


def euler_q(v):
    pitch, roll, yaw = (tuple(v) + (0.0, 0.0, 0.0))[:3]
    return (Quaternion((0, 0, 1), math.radians(yaw)) @ Quaternion((1, 0, 0), math.radians(pitch))
            @ Quaternion((0, 1, 0), math.radians(roll)))


def rot_x(deg):
    return Quaternion((1, 0, 0), math.radians(deg))


def sc(v):
    return float(v[0]) if isinstance(v, (tuple, list)) else float(v)


def vec(v):
    return Vector(tuple(v)[:3])


class Rig:
    def __init__(self, layout, params, grip):
        self.L = layout
        self.p = params
        self.H = {n: layout[n][0].copy() for n in sk.BONE_NAMES}
        self.T = {n: layout[n][1].copy() for n in sk.BONE_NAMES}
        self.parent = {n: layout[n][2] for n in sk.BONE_NAMES}
        self.len = {n: (self.T[n] - self.H[n]).length for n in sk.BONE_NAMES}
        _c, self.blade0, self.palm0_r = grip
        self.d0_r = bd.hand_frame(params, -1)[0]
        self.d0_l, _f, self.palm0_l, _k = bd.hand_frame(params, 1)
        self.hand_frames = {sx: bd.hand_frame(params, sx) for sx in (1, -1)}
        # Puntos de apoyo del pie respecto al tobillo (y la punta respecto a la bola).
        self.contact = {}
        for s, sx in (("l", 1), ("r", -1)):
            ankle = self.H[f"foot_{s}"]
            ball = self.H[f"ball_{s}"]
            heel = Vector((ankle.x, params["foot"][0][0] - 0.004, 0.0))
            ball_bottom = Vector((ankle.x, ball.y + 0.004, 0.0))
            toe = Vector((ankle.x, params["foot_tip"] + 0.010, 0.006))
            self.contact[s] = {"heel": heel - ankle, "ball": ball_bottom - ankle, "ball_joint": ball - ankle,
                               "toe": toe - ball}
        self.clamped = 0

    # -- Cinemática directa --------------------------------------------------
    def fk_pos(self, name, D, pos):
        par = self.parent[name]
        if par is None:
            return self.H[name].copy()
        return pos[par] + D[par] @ (self.H[name] - self.H[par])

    def world_of(self, name, D):
        par = self.parent[name]
        while name not in D and par is not None:
            name, par = par, self.parent[par]
        return D.get(name, Quaternion())

    def chest_point(self, P, D, pos, local):
        c = "spine_03"
        return pos[c] + D[c] @ (vec(local) - self.H[c])

    # -- Piernas -------------------------------------------------------------
    def foot_rotation(self, f):
        _x, _y, _lift, pitch, yaw, toe = f
        qf = Quaternion((0, 0, 1), math.radians(yaw)) @ rot_x(-pitch)
        qb = qf @ rot_x(-toe)
        return qf, qb

    def ankle_target(self, s, f):
        x, y, lift, _pitch, _yaw, _toe = f
        qf, qb = self.foot_rotation(f)
        c = self.contact[s]
        zs = [(qf @ c["heel"]).z, (qf @ c["ball"]).z, (qf @ c["ball_joint"] + qb @ c["toe"]).z]
        return Vector((x, y, max(lift, 0.0) - min(zs))), qf, qb

    def two_bone(self, root, target, l1, l2, pole):
        d_vec = target - root
        d = d_vec.length
        lo, hi = abs(l1 - l2) + 0.02, (l1 + l2) * 0.997
        if d > hi:
            self.clamped += 1
        d = min(max(d, lo), hi)
        n = d_vec.normalized()
        a = (l1 * l1 - l2 * l2 + d * d) / (2 * d)
        h = math.sqrt(max(l1 * l1 - a * a, 0.0))
        pp = Vector(pole)
        perp = (pp - n * pp.dot(n))
        if perp.length < 1e-6:
            perp = Vector((0, -1, 0)) - n * n.y
        perp.normalize()
        knee = root + n * a + perp * h
        end = root + n * d
        return knee, end

    # -- Resolución completa -------------------------------------------------
    def solve(self, P):
        """Devuelve (deltas en mundo por hueso, posiciones de las cabezas, giros de los dedos)."""
        D = {"root": Quaternion()}
        pos = {"root": self.H["root"].copy()}
        D["pelvis"] = euler_q(P.get("hips", (0, 0, 0)))
        pos["pelvis"] = self.H["pelvis"] + vec(P.get("pelvis", (0, 0, 0)))
        chain = [("spine_01", "spine1"), ("spine_02", "spine2"), ("spine_03", "spine3"), ("neck", "neck"),
                 ("head", "head")]
        for bone, key in chain:
            par = self.parent[bone]
            D[bone] = D[par] @ euler_q(P.get(key, (0, 0, 0)))
            pos[bone] = self.fk_pos(bone, D, pos)
        # Piernas.
        fkw = min(max(sc(P.get("legfk_w", 0.0)), 0.0), 1.0)
        for s, (thigh, calf, foot, ball) in LEGS.items():
            pos[thigh] = self.fk_pos(thigh, D, pos)
            hip = pos[thigh]
            f = tuple(P[f"foot_{s}"])
            target, qf, qb = self.ankle_target(s, f)
            yaw = math.radians(f[4])
            fwd = Vector((math.sin(yaw), -math.cos(yaw), 0.0))
            pole = vec(P.get(f"knee_{s}", (0.0, 0.0, 0.0))) + fwd
            knee, ankle = self.two_bone(hip, target, self.len[thigh], self.len[calf], pole)
            qt, qc = sk.limb_deltas(self.L, thigh, calf, knee - hip, ankle - knee)
            if fkw > 1e-4:
                tp, tr, kb, fp = (tuple(P.get(f"legfk_{s}", (0, 0, 0, 0))) + (0, 0, 0, 0))[:4]
                q_t = D["pelvis"] @ euler_q((-tp, tr, 0))
                q_c = q_t @ rot_x(kb)
                q_f = q_c @ rot_x(-fp)
                qt, qc = qt.slerp(q_t, fkw), qc.slerp(q_c, fkw)
                qf = qf.slerp(q_f, fkw)
                qb = qb.slerp(q_f @ rot_x(-f[5]), fkw)
            D[thigh], D[calf], D[foot], D[ball] = qt, qc, qf, qb
            pos[calf] = self.fk_pos(calf, D, pos)
            pos[foot] = self.fk_pos(foot, D, pos)
            pos[ball] = self.fk_pos(ball, D, pos)
        # Brazos.
        chest_q = D["spine_03"]
        for s, (clav, upper, lower, hand) in ARMS.items():
            D[clav] = chest_q @ euler_q(P.get(f"clav_{s}", (0, 0, 0)))
            pos[clav] = self.fk_pos(clav, D, pos)
            pos[upper] = self.fk_pos(upper, D, pos)
            shoulder = pos[upper]
            wrist_t = self.chest_point(P, D, pos, P[f"hand_{s}"])
            pole = chest_q @ vec(P.get(f"elbow_{s}", (0.0, 0.5, -0.5)))
            elbow, wrist = self.two_bone(shoulder, wrist_t, self.len[upper], self.len[lower], pole)
            qu, ql = sk.limb_deltas(self.L, upper, lower, elbow - shoulder, wrist - elbow)
            f = (wrist - elbow).normalized()
            if s == "r" and "palm_r" not in P:
                b = (chest_q @ vec(P.get("blade", (0, -1, 0)))).normalized()
                # La mano gira para que los dedos sigan al antebrazo; si la Hoja casi sigue la línea del
                # antebrazo esa referencia se pierde: se mezcla con "nudillos hacia abajo" del pecho.
                hint = chest_q @ Vector((0.0, 0.0, -1.0))
                k = min(max((abs(f.dot(b)) - 0.55) / 0.35, 0.0), 1.0)
                fx = (f - b * f.dot(b)) * (1.0 - k) + (hint - b * hint.dot(b)) * k
                if fx.length < 1e-4:
                    fx = Vector((0.0, 0.0, -1.0)) - b * (-b.z)
                self.blade_forearm_min = min(getattr(self, "blade_forearm_min", 180.0), math.degrees(f.angle(b)))
                qh = sk.frame_quat(self.blade0, self.d0_r - self.blade0 * self.d0_r.dot(self.blade0), b, fx)
                qh = Quaternion(b, math.radians(sc(P.get("roll_r", 0.0)))) @ qh
            else:
                palm = chest_q @ vec(P.get(f"palm_{s}", (-1.0, 0.0, -0.3)))
                bend = math.radians(sc(P.get(f"wrist_{s}", 0.0)))
                d_t = (f * math.cos(bend) + (palm - f * palm.dot(f)).normalized() * math.sin(bend)).normalized()
                d0, _f, palm0, _k = self.hand_frames[1 if s == "l" else -1]
                qh = sk.frame_quat(d0, palm0, d_t, palm)
            # Parte del giro de la muñeca pasa al antebrazo (reparte la torsión, sin huesos de giro).
            rel = ql.inverted() @ qh
            tw = sk.twist_part(rel, sk.rest_dir(self.L, lower))
            ql = ql @ Quaternion(tw.axis, tw.angle * 0.5)
            D[upper], D[lower], D[hand] = qu, ql, qh
            pos[lower] = self.fk_pos(lower, D, pos)
            pos[hand] = self.fk_pos(hand, D, pos)
        D["weapon_r"] = D["hand_r"]
        pos["weapon_r"] = self.fk_pos("weapon_r", D, pos)
        return D, pos, self.finger_pose(P)

    def finger_pose(self, P):
        """Giros relativos de los dedos: puño en la derecha (sobre la empuñadura); la izquierda, según curl_l."""
        pose = {}
        fist = "curl_r" not in P
        for sx, s in ((-1, "r"), (1, "l")):
            d, front, palm, _k = self.hand_frames[sx]
            axis = d.cross(palm)
            grip = sx < 0 and fist
            k_l = min(max(sc(P.get(f"curl_{s}", 0.3)), 0.0), 1.0)
            if grip:
                curls = (78, 88, 55)
            else:
                curls = tuple(cg_lerp(a, b, k_l) for a, b in zip((8, 10, 8), (70, 85, 55)))
            for f in ("index", "middle"):
                for k in range(3):
                    extra = 6 if (f == "middle" and grip) else (4 if f == "middle" else 0)
                    pose[f"{f}_0{k + 1}_{s}"] = sk.curl(axis, curls[k] + extra)
            t_dir = (self.L[f"thumb_02_{s}"][1] - self.L[f"thumb_02_{s}"][0]).normalized()
            if grip:
                wrap_axis = t_dir.cross(-front)
                pose[f"thumb_01_{s}"] = sk.curl(front.cross(palm), 24) @ sk.curl(wrap_axis, 22)
                pose[f"thumb_02_{s}"] = sk.curl(wrap_axis, 34)
                pose[f"thumb_03_{s}"] = sk.curl(wrap_axis, 26)
            else:
                t_axis = t_dir.cross(palm)
                for k, a in enumerate((6 + 20 * k_l, 8 + 30 * k_l, 6 + 25 * k_l)):
                    pose[f"thumb_0{k + 1}_{s}"] = sk.curl(t_axis, a)
        return pose

    def to_pose(self, D, pos, fingers):
        """Diccionario para skeleton.apply_pose (giros relativos al padre y la traslación de la pelvis)."""
        pose, _world = sk.world_to_relative(self.L, D)
        pose.update(fingers)
        pose["@loc:pelvis"] = tuple(pos["pelvis"] - self.H["pelvis"])
        return pose

    def tail(self, name, D, pos):
        return pos[name] + self.world_of(name, D) @ (self.T[name] - self.H[name])


def cg_lerp(a, b, t):
    return a + (b - a) * t


# ---------------------------------------------------------------------------
# Interpolación de claves (curvas suaves, no lineales)
# ---------------------------------------------------------------------------

def _as_tuple(v):
    if isinstance(v, (int, float)):
        return (float(v),)
    return tuple(float(x) for x in v)


def interpolate(keys, frame, loop_length=None):
    """`keys` = [(frame, pose)] ordenadas. Hermite cúbica por parámetro con tangentes de Catmull-Rom.

    Sin bucle, las tangentes de los extremos son cero (entrada y salida suaves). Una clave con "_hold" = True
    tiene tangente cero (se detiene un instante: anticipación, impacto o asentamiento).
    """
    frames = [k[0] for k in keys]
    poses = [{n: _as_tuple(v) for n, v in k[1].items()} for k in keys]
    n = len(keys)
    if loop_length:
        frame = frame % loop_length
    i = 0
    while i < n - 1 and frame > frames[i + 1]:
        i += 1
    if not loop_length and frame >= frames[-1]:
        return {k: v for k, v in poses[-1].items() if not k.startswith("_")}
    j = i + 1
    if loop_length and j >= n:
        f0, f1 = frames[i], frames[0] + loop_length
        j = 0
    else:
        f0, f1 = frames[i], frames[j]
    t = 0.0 if f1 == f0 else (frame - f0) / (f1 - f0)

    def neighbor(idx, step):
        k = idx + step
        if loop_length:
            off = 0.0
            if k < 0:
                k += n
                off = -loop_length
            elif k >= n:
                k -= n
                off = loop_length
            return frames[k] + off, poses[k]
        if k < 0 or k >= n:
            return None
        return frames[k], poses[k]

    def tangent(idx, fr, pose, name):
        if pose.get("_hold"):
            return None
        prev = neighbor(idx, -1)
        nxt = neighbor(idx, 1)
        if prev is None or nxt is None:
            return None
        (fp, pp), (fn, pn) = prev, nxt
        return tuple((b - a) / (fn - fp) for a, b in zip(pp[name], pn[name]))

    out = {}
    pa, pb = poses[i], poses[j]
    h00 = 2 * t ** 3 - 3 * t ** 2 + 1
    h10 = t ** 3 - 2 * t ** 2 + t
    h01 = -2 * t ** 3 + 3 * t ** 2
    h11 = t ** 3 - t ** 2
    span = f1 - f0
    for name in pa:
        if name.startswith("_"):
            continue
        a, b = pa[name], pb[name]
        ma = tangent(i, f0, pa, name) or (0.0,) * len(a)
        mb = tangent(j, f1, pb, name) or (0.0,) * len(a)
        out[name] = tuple(h00 * x + h10 * span * u + h01 * y + h11 * span * w for x, y, u, w in zip(a, b, ma, mb))
    return out
