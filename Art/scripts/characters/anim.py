"""Animaciones compartidas de los gemelos (A_*) sobre el esqueleto común. 30 fps, sin root motion.

Cada clip es una función fotograma -> parámetros de pose (ver rig.py): los ciclos (Idle, Walk, Run) se
calculan con curvas periódicas; el resto, con claves interpoladas por Hermite cúbica (entrada y salida suaves,
detenciones en anticipación e impacto). Después se hornea el movimiento secundario (secondary.py).
Tiempos de Data/Balance.csv: Combo1/2/3.Duration, HitFrom, HitTo y Dodge.Duration; velocidades
Player.WalkSpeed y Player.RunSpeed (los pies apoyados retroceden exactamente a esa velocidad).
"""

import csv
import math

from mathutils import Quaternion, Vector

import rig as rg

FPS = 30

BASE = {
    "pelvis": (0.0, 0.010, -0.040),
    "hips": (2.0, 0.0, -10.0),
    "spine1": (2.0, 0.0, 3.0), "spine2": (2.0, 0.0, 3.0), "spine3": (1.0, 0.0, 3.0),
    "neck": (-2.0, 0.0, 1.0), "head": (-3.0, 2.0, 1.0),
    "clav_l": (0.0, 0.0, 0.0), "clav_r": (0.0, 0.0, 0.0),
    "foot_l": (0.115, -0.085, 0.0, 0.0, 6.0, 0.0),
    "foot_r": (-0.120, 0.105, 0.0, 0.0, -24.0, 0.0),
    "knee_l": (0.25, 0.0, 0.0), "knee_r": (-0.35, 0.0, 0.0),
    "hand_r": (-0.215, -0.170, 1.005), "blade": (0.18, -0.90, 0.40), "elbow_r": (-0.6, 0.5, -0.5), "roll_r": 0.0,
    "hand_l": (0.235, -0.090, 1.035), "elbow_l": (0.6, 0.6, -0.4), "palm_l": (-0.7, -0.1, -0.5), "curl_l": 0.35,
    "wrist_l": 0.0,
    "legfk_w": 0.0, "legfk_l": (0.0, 0.0, 0.0, 0.0), "legfk_r": (0.0, 0.0, 0.0, 0.0),
    "snap": 0.0,
}


def read_balance(path):
    with open(path, encoding="utf-8", newline="") as f:
        return {row["Name"]: float(row["Value"]) for row in csv.DictReader(f)}


def pose(**changes):
    p = dict(BASE)
    p.update(changes)
    return p


def frames_for(seconds):
    return int(round(seconds * FPS))


def smoothstep(e0, e1, x):
    t = min(max((x - e0) / (e1 - e0), 0.0), 1.0)
    return t * t * (3 - 2 * t)


def add(a, b, k=1.0):
    return tuple(x + y * k for x, y in zip(a, b))


# ---------------------------------------------------------------------------
# Reposo
# ---------------------------------------------------------------------------

def idle(rig, frame, n):
    u = 2 * math.pi * frame / n
    br = math.sin(u)  # respiración: una por ciclo
    sway = math.sin(u + 0.6)
    p = dict(BASE)
    p["pelvis"] = add(BASE["pelvis"], (0.006 * sway, 0.0, 0.003 * br))
    p["hips"] = add(BASE["hips"], (0.0, -1.2 * sway, 0.0))
    p["spine2"] = add(BASE["spine2"], (-1.0 * br, 0.5 * sway, 0.0))
    p["spine3"] = add(BASE["spine3"], (-1.6 * br, 0.6 * sway, 0.0))
    p["neck"] = add(BASE["neck"], (0.8 * br, 0.0, 0.0))
    p["head"] = add(BASE["head"], (1.2 * br, -0.5 * sway, 1.5 * math.sin(u * 2 + 1.0) * 0.5))
    p["clav_l"] = (0.0, 1.2 * br, 0.0)
    p["clav_r"] = (0.0, -1.2 * br, 0.0)
    p["hand_r"] = add(BASE["hand_r"], (0.0, -0.004 * br, 0.008 * br))
    p["blade"] = add(BASE["blade"], (0.0, 0.0, 0.03 * br))
    p["hand_l"] = add(BASE["hand_l"], (0.002 * br, 0.0, 0.006 * br))
    return p


# ---------------------------------------------------------------------------
# Ciclos de desplazamiento (pies sin patinar)
# ---------------------------------------------------------------------------

WALK = {"frames": 22, "speed_key": "Player.WalkSpeed", "duty": 0.33, "pelvis_z": -0.055, "bob": 0.013, "lean": 5.0,
        "yaw": 8.0, "roll": 3.0, "sway": 0.010, "width": 0.092, "heel": 16.0, "toeoff": -32.0, "lift": 0.10,
        "kick": 0.85, "center": 0.06, "arm": 0.10, "spine_lean": 2.0,
        "hand_l": (0.205, -0.050, 1.040), "hand_r": (-0.225, -0.060, 0.960), "blade": (0.10, -0.95, 0.05),
        "arm_r": 0.05, "elbow_l": (0.5, 0.8, -0.3)}
RUN = {"frames": 16, "speed_key": "Player.RunSpeed", "duty": 0.22, "pelvis_z": -0.078, "bob": 0.026, "lean": 11.0,
       "yaw": 11.0, "roll": 3.5, "sway": 0.008, "width": 0.080, "heel": 8.0, "toeoff": -42.0, "lift": 0.20,
       "kick": 0.62, "center": 0.10, "arm": 0.17, "spine_lean": 3.5,
       "hand_l": (0.180, -0.030, 1.110), "hand_r": (-0.215, 0.010, 1.030), "blade": (-0.18, 0.78, -0.60),
       "arm_r": 0.09, "elbow_l": (0.4, 1.0, -0.2)}


def foot_on_ground(rig, s, ground, pitch, yaw, toe, lift):
    """Pie con el punto de apoyo (talón si la punta sube, bola si el talón sube) en su sitio del suelo.

    `ground` = posición (x, y) del tobillo con el pie plano: el pie rueda sin deslizar alrededor del apoyo."""
    pivot = "heel" if pitch > 0 else "ball"
    qf, _qb = rig.foot_rotation((0, 0, 0, pitch, yaw, toe))
    flat, _ = rig.foot_rotation((0, 0, 0, 0.0, yaw, 0.0))
    rel = rig.contact[s][pivot]
    target = Vector(ground) + (flat @ rel).to_2d()
    ankle = target - (qf @ rel).to_2d()
    return (ankle.x, ankle.y, lift, pitch, yaw, toe)


def gait(rig, frame, cfg, speed):
    n = cfg["frames"]
    T = n / FPS
    stride = speed * T
    duty = cfg["duty"]
    travel = stride * duty
    y_contact = -travel * 0.5 + cfg["center"] * 0.5
    u0 = frame / n
    p = dict(BASE)
    feet = {}
    for s, sx, ph in (("l", 1, 0.0), ("r", -1, 0.5)):
        u = (u0 - ph) % 1.0
        x = cfg["width"] * sx
        yaw = 4.0 * sx
        if u < duty:
            st = u / duty
            ground = (x, y_contact + travel * st)
            pitch = cfg["heel"] * (1 - smoothstep(0.0, 0.30, st)) + cfg["toeoff"] * smoothstep(0.55, 1.0, st)
            toe = max(0.0, -pitch)
            feet[s] = foot_on_ground(rig, s, ground, pitch, yaw, toe, 0.0)
        else:
            sw = (u - duty) / (1 - duty)
            start = foot_on_ground(rig, s, (x, y_contact + travel), cfg["toeoff"], yaw, -cfg["toeoff"], 0.0)
            end = foot_on_ground(rig, s, (x, y_contact), cfg["heel"], yaw, 0.0, 0.0)
            Tsw = (1 - duty) * T
            m0 = speed * Tsw
            m1 = speed * Tsw * 0.35
            h00 = 2 * sw ** 3 - 3 * sw ** 2 + 1
            h10 = sw ** 3 - 2 * sw ** 2 + sw
            h01 = -2 * sw ** 3 + 3 * sw ** 2
            h11 = sw ** 3 - sw ** 2
            y = h00 * start[1] + h10 * m0 + h01 * end[1] + h11 * m1
            xx = start[0] + (end[0] - start[0]) * sw - 0.010 * sx * math.sin(math.pi * sw)
            lift = cfg["lift"] * math.sin(math.pi * min(sw ** cfg["kick"], 1.0)) ** 1.2
            pitch = cfg["toeoff"] + (cfg["heel"] - cfg["toeoff"]) * smoothstep(0.15, 0.95, sw)
            toe = -cfg["toeoff"] * (1 - smoothstep(0.0, 0.35, sw))
            feet[s] = (xx, y, lift, pitch, yaw, toe)
    p["foot_l"], p["foot_r"] = feet["l"], feet["r"]
    p["knee_l"], p["knee_r"] = (0.10, 0.0, 0.0), (-0.10, 0.0, 0.0)
    c = math.cos(2 * math.pi * u0)
    mid = 2 * math.pi * (u0 - duty / 2)
    p["pelvis"] = (cfg["sway"] * math.cos(mid), 0.012, cfg["pelvis_z"] - cfg["bob"] * math.cos(2 * mid))
    p["hips"] = (cfg["lean"], -cfg["roll"] * math.cos(mid), -cfg["yaw"] * c)
    p["spine1"] = (cfg["spine_lean"], cfg["roll"] * 0.4 * math.cos(mid), cfg["yaw"] * 0.4 * c)
    p["spine2"] = (cfg["spine_lean"] * 0.5, cfg["roll"] * 0.3 * math.cos(mid), cfg["yaw"] * 0.6 * c)
    p["spine3"] = (0.0, cfg["roll"] * 0.2 * math.cos(mid), cfg["yaw"] * 0.7 * c)
    lean_total = cfg["lean"] + cfg["spine_lean"] * 1.5
    p["neck"] = (-lean_total * 0.45, 0.0, -cfg["yaw"] * 0.4 * c)
    p["head"] = (-lean_total * 0.45 - 2.0 * math.cos(2 * mid), -cfg["roll"] * 0.3 * math.cos(mid), -cfg["yaw"] * 0.3 * c)
    # Brazos: el izquierdo va atrás cuando la pierna izquierda va delante (u = 0); el de la Hoja, al revés.
    a = cfg["arm"]
    hl = cfg["hand_l"]
    p["hand_l"] = (hl[0] - 0.02 * c, hl[1] + a * c, hl[2] - 0.45 * a * c + 0.03 * (1 - c * c))
    p["elbow_l"] = cfg["elbow_l"]
    p["palm_l"] = (-0.8, 0.1, -0.3)
    p["curl_l"] = 0.55
    hr = cfg["hand_r"]
    ar = cfg["arm_r"]
    p["hand_r"] = (hr[0], hr[1] - ar * c, hr[2] + 0.35 * ar * c)
    p["blade"] = add(cfg["blade"], (0.0, 0.0, 0.10 * c))
    p["elbow_r"] = (-0.5, 0.8, -0.3)
    p["clav_l"] = (-2.0 * c, 0.0, 0.0)
    p["clav_r"] = (2.0 * c, 0.0, 0.0)
    return p


# ---------------------------------------------------------------------------
# Esquiva: voltereta hacia delante, recogido y de nuevo en guardia
# ---------------------------------------------------------------------------

BALL_REST = Vector((0.0, -0.12, 0.98))  # centro de la bola recogida, en el espacio del cuerpo en reposo


def dodge_keys(n):
    k = n / 13.0
    tuck_arms = dict(hand_l=(0.12, -0.24, 1.00), palm_l=(-0.4, 0.3, -0.8), curl_l=0.8, elbow_l=(0.7, 0.3, -0.5),
                     hand_r=(-0.17, -0.22, 1.02), blade=(-0.55, 0.30, -0.78), elbow_r=(-0.8, 0.2, -0.4))
    tuck_legs = dict(legfk_w=1.0, legfk_l=(118.0, 4.0, 140.0, 25.0), legfk_r=(112.0, -4.0, 135.0, 25.0))
    keys = [
        (0, pose(ballc=(0.0, -0.06, 0.93), roll=0.0, ballmix=0.0)),
        (2 * k, pose(ballc=(0.0, -0.14, 0.62), roll=38.0, ballmix=1.0, spine1=(12, 0, 0), spine2=(12, 0, 0),
                     spine3=(10, 0, 0), neck=(10, 0, 0), head=(14, 0, 0), legfk_w=0.25,
                     legfk_l=(60.0, 3.0, 70.0, 10.0), legfk_r=(30.0, -3.0, 40.0, 10.0),
                     hand_l=(0.16, -0.30, 1.08), palm_l=(0.0, 0.2, -1.0), curl_l=0.5, hand_r=(-0.20, -0.26, 1.05),
                     blade=(-0.45, 0.10, -0.89))),
        (4 * k, pose(ballc=(0.0, -0.16, 0.37), roll=120.0, ballmix=1.0, snap=1.0, spine1=(22, 0, 0), spine2=(22, 0, 0),
                     spine3=(16, 0, 0), neck=(14, 0, 0), head=(22, 0, 0), **tuck_legs, **tuck_arms)),
        (6 * k, pose(ballc=(0.0, -0.16, 0.355), roll=205.0, ballmix=1.0, snap=1.0, spine1=(24, 0, 0), spine2=(24, 0, 0),
                     spine3=(18, 0, 0), neck=(16, 0, 0), head=(24, 0, 0), **tuck_legs, **tuck_arms)),
        (8 * k, pose(ballc=(0.0, -0.15, 0.37), roll=290.0, ballmix=1.0, snap=1.0, spine1=(22, 0, 0), spine2=(22, 0, 0),
                     spine3=(16, 0, 0), neck=(12, 0, 0), head=(18, 0, 0), **tuck_legs, **tuck_arms)),
        (10 * k, pose(ballc=(0.0, -0.08, 0.60), roll=352.0, ballmix=1.0, spine1=(12, 0, 0), spine2=(10, 0, 0),
                      spine3=(6, 0, 0), neck=(0, 0, 0), head=(-4, 0, 0), legfk_w=0.0,
                      pelvis=(0.0, 0.0, -0.20), hand_l=(0.22, -0.22, 1.05), palm_l=(-0.4, 0.0, -0.9), curl_l=0.4)),
        (n, pose(ballc=(0.0, -0.06, 0.93), roll=360.0, ballmix=0.0)),
    ]
    return keys


def dodge_post(rig, P):
    """La pelvis se coloca para que el centro de la bola recogida siga `ballc` mientras el cuerpo gira."""
    roll = P.pop("roll")[0]
    mix = min(max(P.pop("ballmix")[0], 0.0), 1.0)
    ballc = Vector(P.pop("ballc"))
    hips = P["hips"]
    P["hips"] = (hips[0] + roll, hips[1], hips[2] * (1 - mix))
    q = rg.euler_q(P["hips"])
    pel = ballc + q @ (rig.H["pelvis"] - BALL_REST) - rig.H["pelvis"]
    base = Vector(P["pelvis"])
    off = base.lerp(pel, mix)
    P["pelvis"] = tuple(off)
    return P


# ---------------------------------------------------------------------------
# Ataques (anticipación antes de HitFrom, el corte entre HitFrom y HitTo, seguimiento después)
# ---------------------------------------------------------------------------

def attack1_keys(n, hit_from, hit_to):
    a, b = hit_from, hit_to
    mid = (a + b) / 2
    return [
        (0, pose()),
        (a * 0.70, pose(_hold=True, pelvis=(0.0, 0.025, -0.050), hips=(0, 0, -30), spine1=(1, 0, -8), spine2=(0, 0, -8),
                        spine3=(-2, 0, -8), head=(-3, 0, 12), hand_r=(-0.28, 0.06, 1.20), blade=(-0.42, 0.86, 0.22),
                        elbow_r=(-0.4, 0.3, -0.85), hand_l=(0.20, -0.26, 1.13), palm_l=(-0.2, -0.3, -0.9), curl_l=0.2,
                        foot_l=(0.115, -0.110, 0.025, 4.0, 6.0, 0.0))),
        (a, pose(pelvis=(0.0, 0.010, -0.060), hips=(0, 0, -20), spine1=(2, 0, -6), spine2=(2, 0, -5), spine3=(0, 0, -4),
                 head=(-3, 0, 8), hand_r=(-0.33, -0.12, 1.19), blade=(-0.97, 0.02, 0.20), elbow_r=(-0.4, 0.4, -0.8),
                 hand_l=(0.20, -0.22, 1.10), palm_l=(-0.2, -0.3, -0.9), curl_l=0.2,
                 foot_l=(0.118, -0.140, 0.012, 2.0, 6.0, 0.0))),
        (mid, pose(pelvis=(0.0, -0.010, -0.075), hips=(4, 0, 4), spine1=(4, 0, 5), spine2=(3, 0, 6), spine3=(1, 0, 5),
                   head=(-4, 0, -6), hand_r=(-0.06, -0.44, 1.18), blade=(0.24, -0.95, 0.16), elbow_r=(-0.5, 0.3, -0.8),
                   hand_l=(0.22, -0.08, 1.06), palm_l=(-0.5, 0.2, -0.8), curl_l=0.3,
                   foot_l=(0.120, -0.150, 0.0, 0.0, 6.0, 0.0))),
        (b, pose(pelvis=(0.0, -0.012, -0.075), hips=(4, 0, 16), spine1=(4, 0, 7), spine2=(3, 0, 7), spine3=(1, 0, 6),
                 head=(-4, 0, -14), hand_r=(0.22, -0.34, 1.12), blade=(0.96, -0.18, -0.06), elbow_r=(-0.4, 0.4, -0.8),
                 hand_l=(0.24, 0.00, 1.04), palm_l=(-0.6, 0.3, -0.7), curl_l=0.35, foot_l=(0.120, -0.150, 0.0, 0.0, 6.0, 0.0))),
        (b + (n - b) * 0.33, pose(_hold=True, pelvis=(0.0, -0.005, -0.068), hips=(3, 0, 24), spine1=(3, 0, 8),
                                  spine2=(2, 0, 8), spine3=(1, 0, 7), head=(-4, 0, -18), hand_r=(0.27, -0.14, 1.05),
                                  blade=(0.56, 0.74, -0.30), elbow_r=(-0.3, 0.4, -0.85), hand_l=(0.25, 0.02, 1.03),
                                  palm_l=(-0.7, 0.2, -0.6), foot_l=(0.120, -0.150, 0.0, 0.0, 6.0, 0.0))),
        (b + (n - b) * 0.72, pose(foot_l=(0.117, -0.110, 0.014, 2.0, 6.0, 0.0), hand_r=(-0.10, -0.24, 1.03),
                                  blade=(0.45, -0.75, 0.30))),
        (n, pose()),
    ]


def attack2_keys(n, hit_from, hit_to):
    a, b = hit_from, hit_to
    mid = (a + b) / 2
    return [
        (0, pose()),
        (a * 0.70, pose(_hold=True, pelvis=(0.0, 0.010, -0.050), hips=(0, 0, 14), spine1=(2, 0, 8), spine2=(2, 0, 8),
                        spine3=(1, 0, 7), head=(-3, 0, -14), hand_r=(0.13, -0.14, 1.04), blade=(0.52, 0.66, -0.52),
                        elbow_r=(-0.3, -0.5, -0.6), hand_l=(0.25, 0.02, 1.08), palm_l=(-0.7, 0.3, -0.5), curl_l=0.3,
                        foot_r=(-0.120, 0.120, 0.020, 3.0, -24.0, 0.0))),
        (a, pose(pelvis=(0.0, 0.000, -0.060), hips=(2, 0, 10), spine1=(2, 0, 6), spine2=(2, 0, 6), spine3=(1, 0, 5),
                 head=(-3, 0, -10), hand_r=(0.10, -0.27, 1.06), blade=(0.94, -0.12, -0.30), elbow_r=(-0.3, -0.3, -0.8),
                 hand_l=(0.25, 0.00, 1.08), palm_l=(-0.7, 0.3, -0.5), curl_l=0.3,
                 foot_r=(-0.122, 0.135, 0.008, 1.0, -26.0, 0.0))),
        ((a + mid) / 2, pose(pelvis=(0.0, -0.005, -0.068), hips=(3, 0, 2), spine1=(3, 0, 0), spine2=(3, 0, 0),
                             spine3=(1, 0, 0), head=(-4, 0, -2), hand_r=(0.04, -0.40, 1.10), blade=(0.55, -0.82, 0.12),
                             elbow_r=(-0.2, 0.3, -0.9), roll_r=0.0, hand_l=(0.24, -0.08, 1.09), palm_l=(-0.5, 0.1, -0.8),
                             curl_l=0.25, foot_r=(-0.123, 0.138, 0.004, 0.5, -27.0, 0.0))),
        (mid, pose(pelvis=(0.0, -0.010, -0.072), hips=(4, 0, -8), spine1=(4, 0, -6), spine2=(3, 0, -6), spine3=(1, 0, -5),
                   head=(-4, 0, 8), hand_r=(-0.06, -0.45, 1.14), blade=(-0.16, -0.96, 0.20), elbow_r=(-0.5, 0.3, -0.8),
                   hand_l=(0.22, -0.18, 1.10), palm_l=(-0.3, -0.2, -0.9), curl_l=0.2,
                   foot_r=(-0.124, 0.140, 0.0, 0.0, -28.0, 0.0))),
        (b, pose(pelvis=(0.0, -0.010, -0.070), hips=(3, 0, -22), spine1=(3, 0, -8), spine2=(2, 0, -8), spine3=(0, 0, -7),
                 head=(-4, 0, 16), hand_r=(-0.29, -0.31, 1.22), blade=(-0.92, -0.06, 0.38), elbow_r=(-0.5, 0.3, -0.8),
                 hand_l=(0.20, -0.22, 1.12), palm_l=(-0.2, -0.2, -0.9), curl_l=0.2,
                 foot_r=(-0.124, 0.140, 0.0, 0.0, -28.0, 0.0))),
        (b + (n - b) * 0.33, pose(_hold=True, pelvis=(0.0, -0.005, -0.064), hips=(2, 0, -30), spine1=(2, 0, -9),
                                  spine2=(1, 0, -9), spine3=(-1, 0, -8), head=(-4, 0, 22), hand_r=(-0.30, -0.10, 1.26),
                                  blade=(-0.52, 0.62, 0.58), elbow_r=(-0.6, 0.2, -0.75), hand_l=(0.20, -0.20, 1.10),
                                  palm_l=(-0.2, -0.2, -0.9), foot_r=(-0.124, 0.140, 0.0, 0.0, -28.0, 0.0))),
        (b + (n - b) * 0.72, pose(foot_r=(-0.122, 0.118, 0.012, 2.0, -25.0, 0.0), hand_r=(-0.24, -0.22, 1.06),
                                  blade=(-0.20, -0.85, 0.48))),
        (n, pose()),
    ]


def attack3_keys(n, hit_from, hit_to):
    a, b = hit_from, hit_to
    lunge_l = (0.125, -0.290, 0.0, 0.0, 4.0, 0.0)
    lunge_r = (-0.120, 0.125, 0.0, -18.0, -22.0, 18.0)
    return [
        (0, pose()),
        (a * 0.40, pose(pelvis=(0.0, 0.020, -0.030), hips=(-2, 0, -4), spine1=(-2, 0, 0), spine2=(-3, 0, 0),
                        spine3=(-3, 0, 0), hand_r=(-0.14, -0.10, 1.40), blade=(0.05, -0.20, 0.98),
                        elbow_r=(-0.8, 0.0, -0.4), hand_l=(0.20, -0.18, 1.30), palm_l=(-0.3, -0.4, -0.6), curl_l=0.2,
                        foot_l=(0.118, -0.150, 0.045, 6.0, 5.0, 0.0))),
        (a, pose(_hold=True, pelvis=(0.0, 0.020, -0.020), hips=(-5, 0, -4), spine1=(-4, 0, 0), spine2=(-5, 0, 0),
                 spine3=(-5, 0, 0), neck=(-2, 0, 0), head=(-6, 0, 0), hand_r=(-0.10, 0.02, 1.62),
                 blade=(0.02, 0.66, 0.75), elbow_r=(-0.8, 0.2, 0.1), hand_l=(0.17, -0.12, 1.46),
                 palm_l=(-0.3, -0.5, -0.4), curl_l=0.15, foot_l=(0.122, -0.230, 0.050, 8.0, 4.0, 0.0))),
        (a + (b - a) * 0.30, pose(pelvis=(0.0, -0.020, -0.060), hips=(2, 0, -2), spine1=(2, 0, 0), spine2=(1, 0, 0),
                                  spine3=(0, 0, 0), head=(-6, 0, 0), hand_r=(-0.08, -0.20, 1.62),
                                  blade=(0.0, -0.30, 0.95), elbow_r=(-0.8, 0.3, -0.2), hand_l=(0.20, -0.04, 1.30),
                                  palm_l=(-0.4, -0.2, -0.8), curl_l=0.3, foot_l=(0.124, -0.280, 0.020, 6.0, 4.0, 0.0))),
        (a + (b - a) * 0.62, pose(pelvis=(0.0, -0.060, -0.115), hips=(10, 0, 0), spine1=(6, 0, 0), spine2=(5, 0, 0),
                                  spine3=(3, 0, 0), head=(-10, 0, 0), hand_r=(-0.05, -0.47, 1.12),
                                  blade=(0.0, -0.88, -0.45), elbow_r=(-0.7, 0.4, -0.5), hand_l=(0.22, 0.06, 1.12),
                                  palm_l=(-0.6, 0.3, -0.7), curl_l=0.4, foot_l=lunge_l, foot_r=lunge_r)),
        (b, pose(_hold=True, pelvis=(0.0, -0.070, -0.135), hips=(13, 0, 0), spine1=(7, 0, 0), spine2=(6, 0, 0),
                 spine3=(4, 0, 0), head=(-12, 0, 0), hand_r=(-0.05, -0.42, 1.04), blade=(0.02, -0.89, -0.42),
                 elbow_r=(-0.7, 0.4, -0.5), hand_l=(0.23, 0.08, 1.08), palm_l=(-0.7, 0.3, -0.6), curl_l=0.4,
                 foot_l=lunge_l, foot_r=lunge_r)),
        (b + (n - b) * 0.35, pose(_hold=True, pelvis=(0.0, -0.065, -0.128), hips=(12, 0, 0), spine1=(6, 0, 0),
                                  spine2=(5, 0, 0), spine3=(3, 0, 0), head=(-11, 0, 0), hand_r=(-0.06, -0.41, 1.00),
                                  blade=(0.04, -0.90, -0.40), elbow_r=(-0.7, 0.4, -0.5), hand_l=(0.23, 0.08, 1.08),
                                  palm_l=(-0.7, 0.3, -0.6), curl_l=0.4, foot_l=lunge_l, foot_r=lunge_r)),
        (b + (n - b) * 0.70, pose(pelvis=(0.0, -0.010, -0.060), foot_l=(0.120, -0.180, 0.030, 3.0, 5.0, 0.0),
                                  hand_r=(-0.15, -0.28, 1.02), blade=(0.12, -0.92, 0.20))),
        (n, pose()),
    ]


# ---------------------------------------------------------------------------
# Daño y caída (sin violencia gráfica: retroceso, y al caer, de rodillas y de lado)
# ---------------------------------------------------------------------------

def hurt_keys(n):
    k = n / 15.0
    recoil = dict(pelvis=(0.0, 0.050, -0.065), hips=(-8, 0, -6), spine1=(-5, 0, 0), spine2=(-6, 0, 0),
                  spine3=(-6, 2, 0), neck=(-4, 0, 0), head=(-8, 5, 8), hand_r=(-0.25, -0.06, 1.06),
                  blade=(0.20, -0.80, 0.56), elbow_r=(-0.7, 0.3, -0.5), hand_l=(0.25, -0.20, 1.16),
                  palm_l=(-0.2, -0.9, -0.3), curl_l=0.15, elbow_l=(0.8, 0.2, -0.5), foot_r=(-0.125, 0.170, 0.0, 0.0, -24.0, 0.0))
    return [
        (0, pose()),
        (2 * k, pose(**{**recoil, "foot_r": (-0.122, 0.140, 0.030, 2.0, -24.0, 0.0)})),
        (4 * k, pose(_hold=True, **recoil)),
        (8 * k, pose(**{**recoil, "pelvis": (0.0, 0.035, -0.055), "hips": (-4, 0, -6), "spine3": (-3, 1, 0),
                        "head": (-4, 3, 5)})),
        (n, pose(foot_r=(-0.125, 0.170, 0.0, 0.0, -24.0, 0.0))),
    ]


def fall_keys(n):
    k = n / 60.0
    kneel_legs = dict(legfk_w=1.0, legfk_l=(14.0, 4.0, 108.0, -40.0), legfk_r=(10.0, -4.0, 112.0, -40.0))
    side_legs = dict(legfk_w=1.0, legfk_l=(38.0, 2.0, 62.0, 5.0), legfk_r=(26.0, -6.0, 48.0, 5.0))
    return [
        (0, pose()),
        (7 * k, pose(pelvis=(0.0, 0.040, -0.070), hips=(-6, 0, -6), spine2=(-5, 0, 0), spine3=(-5, 2, 0),
                     head=(-7, 4, 6), hand_l=(0.28, -0.06, 1.14), palm_l=(0.0, -0.9, -0.3),
                     foot_r=(-0.125, 0.160, 0.0, 0.0, -24.0, 0.0))),
        (18 * k, pose(pelvis=(0.0, 0.020, -0.300), hips=(14, 0, -4), spine1=(10, 0, 0), spine2=(10, 0, 0),
                      spine3=(8, 0, 0), neck=(6, 0, 0), head=(12, 0, 0), knee_l=(0.3, 0, 0), knee_r=(-0.3, 0, 0),
                      foot_r=(-0.125, 0.160, 0.0, 0.0, -24.0, 0.0), hand_r=(-0.25, -0.12, 0.96),
                      blade=(-0.30, -0.62, -0.72), hand_l=(0.23, -0.16, 0.96), palm_l=(-0.4, -0.2, -0.9))),
        (28 * k, pose(_hold=True, snap=1.0, pelvis=(0.0, 0.040, -0.430), hips=(12, 0, 0), spine1=(10, 0, 0), spine2=(10, 0, 0),
                      spine3=(9, 0, 0), neck=(8, 0, 0), head=(16, 0, 0), **kneel_legs, hand_r=(-0.26, -0.14, 0.94),
                      blade=(-0.35, -0.55, -0.76), hand_l=(0.24, -0.18, 0.92), palm_l=(-0.4, -0.2, -0.9),
                      curl_l=0.5)),
        (40 * k, pose(snap=1.0, pelvis=(0.10, 0.040, -0.640), hips=(10, 58, 0), spine1=(8, 6, 0), spine2=(6, 6, 0),
                      spine3=(4, 4, 0), neck=(0, -8, 0), head=(4, -12, 8), **side_legs, hand_r=(-0.20, -0.28, 1.05),
                      blade=(-0.20, -0.90, -0.10), hand_l=(0.20, -0.30, 1.18), palm_l=(-0.2, -0.2, -0.9),
                      curl_l=0.4)),
        (50 * k, pose(_hold=True, snap=1.0, pelvis=(0.14, 0.040, -0.770), hips=(8, 84, 0), spine1=(6, 4, 0), spine2=(4, 4, 0),
                      spine3=(2, 2, 0), neck=(-2, -14, 0), head=(0, -18, 6), **side_legs, hand_r=(-0.16, -0.30, 1.08),
                      blade=(-0.10, -0.95, 0.20), hand_l=(0.16, -0.34, 1.22), palm_l=(-0.2, 0.0, -1.0),
                      curl_l=0.4)),
        (n, pose(snap=1.0, pelvis=(0.14, 0.040, -0.775), hips=(8, 85, 0), spine1=(6, 4, 0), spine2=(4, 4, 0), spine3=(2, 2, 0),
                 neck=(-2, -15, 0), head=(0, -19, 6), **side_legs, hand_r=(-0.16, -0.30, 1.08),
                 blade=(-0.10, -0.95, 0.20), hand_l=(0.16, -0.34, 1.22), palm_l=(-0.2, 0.0, -1.0), curl_l=0.4)),
    ]


# ---------------------------------------------------------------------------
# Registro de clips
# ---------------------------------------------------------------------------

def clip_table(balance):
    c1 = frames_for(balance["Combo1.Duration"])
    c2 = frames_for(balance["Combo2.Duration"])
    c3 = frames_for(balance["Combo3.Duration"])
    dg = frames_for(balance["Dodge.Duration"])

    def hit(name):
        return balance[f"{name}.HitFrom"] * FPS, balance[f"{name}.HitTo"] * FPS

    return {
        "A_Idle": {"frames": 90, "loop": True, "fn": lambda r, f: idle(r, f, 90), "speed": 0.0},
        "A_Walk": {"frames": WALK["frames"], "loop": True, "speed": balance[WALK["speed_key"]] / 100.0,
                   "fn": lambda r, f: gait(r, f, WALK, balance[WALK["speed_key"]] / 100.0)},
        "A_Run": {"frames": RUN["frames"], "loop": True, "speed": balance[RUN["speed_key"]] / 100.0,
                  "fn": lambda r, f: gait(r, f, RUN, balance[RUN["speed_key"]] / 100.0)},
        "A_Dodge": {"frames": dg, "loop": False, "keys": dodge_keys(dg), "post": dodge_post, "speed": 0.0, "ground": True,
                    "seconds": balance["Dodge.Duration"]},
        "A_Attack1": {"frames": c1, "loop": False, "keys": attack1_keys(c1, *hit("Combo1")), "speed": 0.0,
                      "seconds": balance["Combo1.Duration"], "hit": hit("Combo1")},
        "A_Attack2": {"frames": c2, "loop": False, "keys": attack2_keys(c2, *hit("Combo2")), "speed": 0.0,
                      "seconds": balance["Combo2.Duration"], "hit": hit("Combo2")},
        "A_Attack3": {"frames": c3, "loop": False, "keys": attack3_keys(c3, *hit("Combo3")), "speed": 0.0,
                      "seconds": balance["Combo3.Duration"], "hit": hit("Combo3")},
        "A_Hurt": {"frames": 15, "loop": False, "keys": hurt_keys(15), "speed": 0.0, "ground": True},
        "A_Fall": {"frames": 60, "loop": False, "keys": fall_keys(60), "speed": 0.0, "ground": True},
    }


def clip_params(rig, clip, frame):
    if "fn" in clip:
        return clip["fn"](rig, frame)
    P = rg.interpolate(clip["keys"], frame)
    if "post" in clip:
        P = clip["post"](rig, P)
    return P


def ground_points(rig, D, pos):
    """Esferas que aproximan el cuerpo (y la punta de la Hoja) para apoyarlo en el suelo."""
    pts = [(pos["head"] + D["head"] @ Vector((0.0, 0.020, 0.115)), 0.168), (pos["pelvis"], 0.110),
           (pos["spine_01"], 0.100), (pos["spine_03"], 0.100), (rig.tail("spine_03", D, pos), 0.085)]
    # Espalda con el grosor de la capa (al rodar o quedar tendido, la capa va entre la espalda y el suelo).
    for bone in ("spine_02", "spine_03"):
        pts.append((pos[bone] + D[bone] @ Vector((0.0, 0.050, 0.0)), 0.100))
    for s in ("l", "r"):
        pts += [(pos[f"upperarm_{s}"], 0.060), (pos[f"lowerarm_{s}"], 0.045), (pos[f"hand_{s}"], 0.035),
                (rig.tail(f"hand_{s}", D, pos), 0.030), (pos[f"thigh_{s}"], 0.090), (pos[f"calf_{s}"], 0.058),
                (pos[f"foot_{s}"], 0.050), (rig.tail(f"ball_{s}", D, pos), 0.016)]
        cc = rig.contact[s]
        qf, qb = D[f"foot_{s}"], D[f"ball_{s}"]
        ank = pos[f"foot_{s}"]
        pts += [(ank + qf @ cc["heel"], 0.0), (ank + qf @ cc["ball"], 0.0),
                (ank + qf @ cc["ball_joint"] + qb @ cc["toe"], 0.0)]
    return pts


def blade_tip(rig, D, pos):
    return pos["weapon_r"] + D["hand_r"] @ (rig.blade0 * 0.83)


def solve_clip(rig, clip):
    """Resuelve todos los fotogramas (0..frames, el último igual al primero en los ciclos) con el secundario."""
    import secondary

    n = clip["frames"]
    count = n if clip["loop"] else n + 1
    Ds, poss, fingers = [], [], []
    for f in range(count):
        P = clip_params(rig, clip, f)
        snap = min(max(rg.sc(P.pop("snap", 0.0)), 0.0), 1.0)
        D, pos, fin = rig.solve(P)
        for _it in range(10 if clip.get("ground") else 0):
            # Nada bajo el suelo; con `snap`, además, el punto más bajo apoya en él (rodar, quedar tendido).
            # Se repite: al mover la pelvis cambian las piernas que aún mezclan IK y FK.
            low = min(p.z - r for p, r in ground_points(rig, D, pos))
            dz = -low if low < 0 else -low * snap
            dz = max(dz, -blade_tip(rig, D, pos).z + 0.01)  # la Hoja tampoco entra en el suelo
            if abs(dz) < 5e-5:
                break
            P["pelvis"] = add(P["pelvis"], (0.0, 0.0, dz))
            D, pos, fin = rig.solve(P)
        Ds.append(D)
        poss.append(pos)
        fingers.append(fin)
    secondary.simulate(rig, Ds, poss, speed=clip.get("speed", 0.0), loop=clip["loop"])
    if clip["loop"]:
        Ds.append(Ds[0])
        poss.append(poss[0])
        fingers.append(fingers[0])
    return Ds, poss, fingers


def bake(armature, rig, name, clip):
    """Crea la acción `name` en el esqueleto con una clave por fotograma en todos los huesos."""
    import bpy
    import skeleton as sk

    Ds, poss, fingers = solve_clip(rig, clip)
    action = bpy.data.actions.new(name)
    action.use_fake_user = True
    armature.animation_data_create()
    armature.animation_data.action = action
    prev = {}
    for f, (D, pos, fin) in enumerate(zip(Ds, poss, fingers)):
        sk.apply_pose(armature, rig.to_pose(D, pos, fin))
        for pb in armature.pose.bones:
            q = pb.rotation_quaternion.copy()
            if pb.name in prev and prev[pb.name].dot(q) < 0:
                q.negate()
                pb.rotation_quaternion = q
            prev[pb.name] = q
            pb.keyframe_insert("rotation_quaternion", frame=f, group=pb.name)
            if pb.name in ("pelvis", "root"):
                pb.keyframe_insert("location", frame=f, group=pb.name)
    return action, Ds, poss
