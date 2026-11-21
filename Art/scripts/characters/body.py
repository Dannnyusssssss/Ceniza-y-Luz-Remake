"""Cuerpo de los gemelos: jaula de anillos subdividida, con la ropa ajustada pintada por regiones.

Espacio de diseño (metros, mira hacia -Y, +X = su izquierda). El tronco tiene 20 vértices por anillo con dos
huecos laterales de 12 (hombros) y la base se parte en dos bucles de 12 (caderas); brazos y piernas son anillos
de 12 que se unen a esos huecos. Manos (palma en el mismo loft del brazo) y dedos sueltos que entran en la
palma; pies como pieza aparte en la que entra la caña de la bota.
"""

import math

from mathutils import Vector

import cage as cg
import common as c

N_TORSO = 20
N_LIMB = 12
N_FINGER = 6


def mirror(p, sx):
    return Vector((p[0] * sx, p[1], p[2]))


def side_name(base, sx):
    return f"{base}_{'l' if sx > 0 else 'r'}"


# ---------------------------------------------------------------------------
# Proporciones
# ---------------------------------------------------------------------------

def alba_params():
    p = {
        "shoulder": Vector((0.158, 0.004, 1.348)),
        "elbow": Vector((0.333, 0.014, 1.158)),
        "wrist": Vector((0.488, -0.008, 0.988)),
        "hip": Vector((0.087, 0.006, 0.872)),
        "knee": Vector((0.095, -0.006, 0.468)),
        "ankle": Vector((0.099, 0.020, 0.088)),
        "ball": Vector((0.099, -0.075, 0.022)),
        "toe": Vector((0.099, -0.150, 0.018)),
        # Anillos del tronco: (z, semiancho, semifondo delante, semifondo detrás, centro en Y, exponente).
        "torso": [
            (0.800, 0.150, 0.074, 0.084, 0.012, 2.2),
            (0.850, 0.160, 0.080, 0.100, 0.015, 2.3),
            (0.905, 0.156, 0.078, 0.096, 0.013, 2.3),
            (0.960, 0.138, 0.071, 0.080, 0.006, 2.2),
            (1.010, 0.117, 0.064, 0.068, 0.002, 2.1),
            (1.060, 0.116, 0.067, 0.067, -0.002, 2.1),
            (1.110, 0.123, 0.080, 0.070, -0.006, 2.2),
            (1.165, 0.129, 0.092, 0.072, -0.008, 2.3),
            (1.225, 0.131, 0.084, 0.073, -0.006, 2.4),
            (1.290, 0.141, 0.068, 0.072, 0.000, 2.7),
            (1.350, 0.148, 0.050, 0.060, 0.006, 3.0),
            (1.388, 0.054, 0.043, 0.047, 0.010, 2.0),
            (1.428, 0.040, 0.038, 0.041, 0.012, 2.0),
            (1.470, 0.037, 0.036, 0.039, 0.014, 2.0),
            (1.520, 0.035, 0.035, 0.037, 0.014, 2.0),
        ],
        "hole_row": 8,  # anillos 8, 9 y 10: axila, medio y hombro
        "crotch": Vector((0.0, 0.012, 0.774)),
        # Brazo: (s desde el hombro, semiancho delante-detrás, radio interior, radio exterior, exponente).
        "arm": [
            (0.055, 0.052, 0.040, 0.050, 2.0),
            (0.095, 0.047, 0.038, 0.046, 2.0),
            (0.140, 0.041, 0.035, 0.040, 2.0),
            (0.195, 0.036, 0.033, 0.035, 2.0),
            (0.236, 0.033, 0.031, 0.032, 2.0),
            (0.262, 0.031, 0.030, 0.033, 2.0),
            (0.290, 0.032, 0.031, 0.031, 2.0),
            (0.335, 0.034, 0.031, 0.030, 2.0),
            (0.370, 0.034, 0.029, 0.029, 2.0),
            (0.380, 0.035, 0.030, 0.030, 2.0),
            (0.430, 0.030, 0.025, 0.025, 2.0),
            (0.478, 0.027, 0.021, 0.021, 2.0),
            (0.494, 0.024, 0.018, 0.018, 2.2),
            (0.517, 0.032, 0.016, 0.017, 3.0),
            (0.546, 0.037, 0.015, 0.016, 3.2),
            (0.572, 0.038, 0.013, 0.014, 3.2),
        ],
        "arm_cap": 0.585,
        "sleeve_end": 0.120,  # hasta aquí la manga corta (región Outfit)
        "bracer": (0.375, 0.494),  # brazal (OutfitDark)
        # Pierna: (s desde la cadera, semiancho, semifondo delante, semifondo detrás).
        "leg": [
            (0.112, 0.073, 0.074, 0.080),
            (0.190, 0.068, 0.071, 0.071),
            (0.270, 0.061, 0.062, 0.060),
            (0.335, 0.053, 0.052, 0.050),
            (0.374, 0.048, 0.048, 0.046),
            (0.404, 0.046, 0.049, 0.045),
            (0.434, 0.045, 0.045, 0.048),
            (0.490, 0.047, 0.042, 0.055),
            (0.536, 0.045, 0.040, 0.050),
            (0.540, 0.051, 0.047, 0.055),
            (0.600, 0.050, 0.047, 0.053),
            (0.680, 0.046, 0.044, 0.046),
            (0.745, 0.043, 0.041, 0.043),
            (0.790, 0.040, 0.038, 0.040),
            (0.820, 0.032, 0.030, 0.032),
        ],
        "boot_top": 0.538,
        # Pie (bota): (y, z del centro, semiancho, alto hacia arriba, alto hacia abajo).
        "foot": [
            (0.058, 0.046, 0.026, 0.028, 0.044),
            (0.046, 0.062, 0.038, 0.060, 0.062),
            (0.018, 0.066, 0.043, 0.068, 0.066),
            (-0.024, 0.052, 0.044, 0.046, 0.052),
            (-0.070, 0.040, 0.046, 0.032, 0.040),
            (-0.110, 0.032, 0.043, 0.026, 0.032),
            (-0.138, 0.028, 0.036, 0.021, 0.028),
            (-0.154, 0.026, 0.022, 0.014, 0.024),
        ],
        "foot_tip": -0.160,
        "palm_axis_front": Vector((0.0, -1.0, 0.0)),
    }
    return p


def ciro_params():
    """Ciro: mismas articulaciones que Alba (el esqueleto y las animaciones son comunes) y otro volumen:
    tronco más recto y algo más ancho de pecho, cintura menos marcada, caderas más estrechas y brazos algo más
    gruesos."""
    p = alba_params()
    p["torso"] = [
        (0.800, 0.140, 0.072, 0.080, 0.012, 2.2),
        (0.850, 0.147, 0.076, 0.090, 0.014, 2.3),
        (0.905, 0.143, 0.074, 0.086, 0.012, 2.3),
        (0.960, 0.133, 0.070, 0.075, 0.006, 2.2),
        (1.010, 0.124, 0.066, 0.067, 0.002, 2.2),
        (1.060, 0.127, 0.069, 0.067, -0.002, 2.2),
        (1.110, 0.133, 0.075, 0.070, -0.005, 2.3),
        (1.165, 0.139, 0.080, 0.073, -0.006, 2.4),
        (1.225, 0.143, 0.081, 0.074, -0.005, 2.5),
        (1.290, 0.150, 0.070, 0.073, 0.000, 2.8),
        (1.350, 0.153, 0.052, 0.061, 0.006, 3.0),
        (1.388, 0.057, 0.045, 0.049, 0.010, 2.0),
        (1.428, 0.043, 0.040, 0.043, 0.012, 2.0),
        (1.470, 0.039, 0.037, 0.040, 0.014, 2.0),
        (1.520, 0.036, 0.036, 0.038, 0.014, 2.0),
    ]
    p["arm"] = [(s, rf * 1.07, ri * 1.07, ro * 1.07, e) if s < 0.49 else (s, rf, ri, ro, e)
                for s, rf, ri, ro, e in p["arm"]]
    p["leg"] = [(s, rx * (0.97 if s < 0.45 else 1.0), f * (0.97 if s < 0.45 else 1.0), bk * (0.97 if s < 0.45 else 1.0))
                for s, rx, f, bk in p["leg"]]
    return p


# ---------------------------------------------------------------------------
# Pesos
# ---------------------------------------------------------------------------

SPINE = [
    # (z donde empieza a pasar al siguiente, z donde ya es del siguiente, hueso de abajo, hueso de arriba)
    (0.975, 1.035, "pelvis", "spine_01"),
    (1.095, 1.135, "spine_01", "spine_02"),
    (1.190, 1.240, "spine_02", "spine_03"),
    (1.370, 1.405, "spine_03", "neck"),
    (1.470, 1.505, "neck", "head"),
]


def spine_weights(z):
    if z <= SPINE[0][0]:
        return {"pelvis": 1.0}
    for i, (z0, z1, lo, hi) in enumerate(SPINE):
        if z < z0:
            return {lo: 1.0}
        if z <= z1:
            t = cg.smoothstep(z0, z1, z)
            return {lo: 1.0 - t, hi: t}
    return {"head": 1.0}


def arm_weights(s, p, sx):
    upper = (p["elbow"] - p["shoulder"]).length
    fore = (p["wrist"] - p["elbow"]).length
    w = {}
    if s < 0.09:
        t = cg.smoothstep(0.03, 0.09, s)
        w = {side_name("clavicle", sx): 0.3 * (1 - t), side_name("upperarm", sx): 0.7 + 0.3 * t}
    elif s < upper - 0.03:
        w = {side_name("upperarm", sx): 1.0}
    elif s < upper + 0.03:
        t = cg.smoothstep(upper - 0.03, upper + 0.03, s)
        w = {side_name("upperarm", sx): 1 - t, side_name("lowerarm", sx): t}
    elif s < upper + fore - 0.02:
        w = {side_name("lowerarm", sx): 1.0}
    elif s < upper + fore + 0.015:
        t = cg.smoothstep(upper + fore - 0.02, upper + fore + 0.015, s)
        w = {side_name("lowerarm", sx): 1 - t, side_name("hand", sx): t}
    else:
        w = {side_name("hand", sx): 1.0}
    return w


def leg_weights(s, p, sx):
    upper = (p["knee"] - p["hip"]).length
    lower = (p["ankle"] - p["knee"]).length
    if s < 0.16:
        t = cg.smoothstep(0.08, 0.16, s)
        return {"pelvis": 0.3 * (1 - t), side_name("thigh", sx): 0.7 + 0.3 * t}
    if s < upper - 0.035:
        return {side_name("thigh", sx): 1.0}
    if s < upper + 0.035:
        t = cg.smoothstep(upper - 0.035, upper + 0.035, s)
        return {side_name("thigh", sx): 1 - t, side_name("calf", sx): t}
    if s < upper + lower - 0.03:
        return {side_name("calf", sx): 1.0}
    t = cg.smoothstep(upper + lower - 0.03, upper + lower + 0.02, s)
    return {side_name("calf", sx): 1 - t, side_name("foot", sx): t}


# ---------------------------------------------------------------------------
# Tronco
# ---------------------------------------------------------------------------

def _torso_region(z):
    return c.OUTFIT if z >= 1.0 else c.PANTS


def build_torso(b, p):
    rows = p["torso"]
    h = p["hole_row"]
    holes = {1: [18, 19, 0, 1, 2], -1: [8, 9, 10, 11, 12]}
    interior = {(h + 1, j) for sx in (1, -1) for j in holes[sx][1:-1]}
    verts = []
    for i, (z, rx, ry_f, ry_b, yc, e) in enumerate(rows):
        pts = cg.ring((0, yc, z), (1, 0, 0), (0, 1, 0), rx, ry_b, N_TORSO, exponent=e, ry_neg=ry_f)
        row = []
        for j, q in enumerate(pts):
            if (i, j) in interior:
                row.append(None)
                continue
            w = spine_weights(z)
            # Alrededor de los hombros el tronco sigue algo a la clavícula.
            for sx in (1, -1):
                if h <= i <= h + 2 and j in holes[sx]:
                    w = {"spine_03": 0.55, side_name("clavicle", sx): 0.35, side_name("upperarm", sx): 0.10}
                elif h - 1 <= i <= h + 3 and q.x * sx > 0.08:
                    w = dict(w)
                    for k in list(w):
                        w[k] *= 0.75
                    w[side_name("clavicle", sx)] = w.get(side_name("clavicle", sx), 0) + 0.25
            row.append(b.vert(q, w))
        verts.append(row)
    hole_faces = {(r, j) for r in (h, h + 1) for sx in (1, -1) for j in holes[sx][:-1]}
    for i in range(len(rows) - 1):
        for j in range(N_TORSO):
            if (i, j) in hole_faces:
                continue
            j2 = (j + 1) % N_TORSO
            region = _torso_region((rows[i][0] + rows[i + 1][0]) / 2)
            if i >= 11:
                region = c.SKIN
            b.face((verts[i][j], verts[i][j2], verts[i + 1][j2], verts[i + 1][j]), region)
    loops = {}
    for sx in (1, -1):
        cols = holes[sx]
        loops[("arm", sx)] = (
            [verts[h][j] for j in cols] + [verts[h + 1][cols[-1]]]
            + [verts[h + 2][j] for j in reversed(cols)] + [verts[h + 1][cols[0]]]
        )
    crotch = b.vert(p["crotch"], {"pelvis": 1.0})
    bottom = verts[0]
    loops[("leg", 1)] = [bottom[j] for j in (15, 16, 17, 18, 19, 0, 1, 2, 3, 4, 5)] + [crotch]
    loops[("leg", -1)] = [bottom[j] for j in range(5, 16)] + [crotch]
    return loops, verts[-1]


# ---------------------------------------------------------------------------
# Brazos, manos y dedos
# ---------------------------------------------------------------------------

def _arm_frame(points, s, sx):
    a, _ = cg.polyline_point(points, s - 0.02)
    bpt, _ = cg.polyline_point(points, s + 0.02)
    d = (bpt - a).normalized()
    ax, ay = cg.frame_along(d, (0, -1, 0))
    return d, ax, ay


def arm_points(p, sx):
    hand_dir = (p["wrist"] - p["elbow"]).normalized()
    return [mirror(p["shoulder"], sx), mirror(p["elbow"], sx), mirror(p["wrist"], sx),
            mirror(p["wrist"] + hand_dir * 0.2, sx)]


def build_arm(b, p, sx, hole):
    pts = arm_points(p, sx)
    upper = (p["elbow"] - p["shoulder"]).length
    rings = []
    for s, rf, r_in, r_out, e in p["arm"]:
        center, _ = cg.polyline_point(pts, s)
        d, ax, ay = _arm_frame(pts, s, sx)
        # `ay` apunta hacia el lado del cuerpo (axila) en el brazo izquierdo; en el derecho se invierte.
        inner = ay if sx > 0 else -ay
        ring_pts = cg.ring(center, ax, inner, rf, r_in, N_LIMB, exponent=e, ry_neg=r_out)
        rings.append((s, [b.vert(q, arm_weights(s, p, sx)) for q in ring_pts]))
    lo, hi = p["bracer"]

    def region(i, _j):
        s0, s1 = rings[i][0], rings[i + 1][0]
        mid = (s0 + s1) / 2
        if mid < p["sleeve_end"]:
            return c.OUTFIT, 1.0
        if lo <= mid <= hi:
            return c.OUTFIT_DARK, 1.0
        return c.SKIN, 1.0

    cg.connect_rings(b, [r for _s, r in rings], region)
    cg.bridge(b, hole, rings[0][1], c.OUTFIT)
    tip, _ = cg.polyline_point(pts, p["arm_cap"])
    cg.cap_fan(b, rings[-1][1], tip, c.SKIN, weights={side_name("hand", sx): 1.0})
    return pts


FINGERS = [
    # (nombre, desplazamiento a lo ancho de la palma (+ = delante), longitudes de falanges, radio, hueso)
    ("index", 0.025, (0.028, 0.017, 0.015), 0.0090, "index"),
    ("middle", 0.008, (0.030, 0.019, 0.016), 0.0094, "middle"),
    ("ring", -0.008, (0.028, 0.017, 0.015), 0.0089, "middle"),
    ("pinky", -0.023, (0.022, 0.014, 0.013), 0.0080, "middle"),
]


def hand_frame(p, sx):
    """Ejes de la mano en reposo: d (hacia los dedos), front (lado del pulgar), palm (normal de la palma)."""
    pts = arm_points(p, sx)
    s_knuckle = (p["elbow"] - p["shoulder"]).length + (p["wrist"] - p["elbow"]).length + 0.082
    d, ax, ay = _arm_frame(pts, s_knuckle - 0.03, sx)
    palm = ay if sx > 0 else -ay
    knuckle_center, _ = cg.polyline_point(pts, s_knuckle)
    return d, ax, palm, knuckle_center


def finger_joints(p, sx):
    """Articulaciones de cada dedo y del pulgar en reposo: {nombre: [base, j1, j2, punta]}."""
    d, front, palm, knuckle = hand_frame(p, sx)
    joints = {}
    for name, offset, lengths, _r, _bone in FINGERS:
        drop = -0.006 if name == "pinky" else (-0.002 if name in ("index", "ring") else 0.0)
        base = knuckle + front * offset + d * drop
        # Los dedos en reposo, algo curvados hacia la palma.
        pts = [base]
        direction = d.copy()
        for k, length in enumerate(lengths):
            direction = (direction + palm * (0.10 + 0.07 * k)).normalized()
            pts.append(pts[-1] + direction * length)
        joints[name] = pts
    wrist = mirror(p["wrist"], sx)
    t0 = wrist + d * 0.018 + front * 0.020 + palm * 0.006
    t1 = t0 + (d * 0.55 + front * 0.65 + palm * 0.35).normalized() * 0.031
    t2 = t1 + (d * 0.85 + front * 0.30 + palm * 0.42).normalized() * 0.022
    t3 = t2 + (d * 0.85 + front * 0.10 + palm * 0.52).normalized() * 0.018
    joints["thumb"] = [t0, t1, t2, t3]
    return joints


def _tube_along(b, joints, radii, bone_names, region=c.SKIN, sides=N_FINGER, start_back=0.012, tip_round=0.6):
    """Dedo: anillos a lo largo de las articulaciones, con nudillos algo más gruesos y punta redonda."""
    d0 = (joints[1] - joints[0]).normalized()
    samples = [(joints[0] - d0 * start_back, 0, 0.0)]
    for k in range(3):
        a, bb = joints[k], joints[k + 1]
        for t in ((0.0, 0.5) if k else (0.0, 0.5)):
            samples.append((a.lerp(bb, t), k, t))
    last_dir = (joints[3] - joints[2]).normalized()
    samples.append((joints[3] - last_dir * radii[3] * 0.9, 2, 0.9))
    samples.append((joints[3] - last_dir * radii[3] * 0.25, 2, 1.0))
    rings = []
    prev_x = None
    for idx, (pt, k, t) in enumerate(samples):
        if idx == 0:
            tangent = (samples[1][0] - samples[0][0]).normalized()
        elif idx == len(samples) - 1:
            tangent = (samples[-1][0] - samples[-2][0]).normalized()
        else:
            tangent = (samples[idx + 1][0] - samples[idx - 1][0]).normalized()
        hint = prev_x if prev_x is not None else Vector((0, 0, 1)).cross(tangent)
        ax, ay = cg.frame_along(tangent, hint)
        prev_x = ax
        r = cg.lerp(radii[k], radii[k + 1], t)
        if idx == len(samples) - 2:
            r *= 0.92
        if idx == len(samples) - 1:
            r *= tip_round
        bone = bone_names[min(k, 2)]
        # Pesos: cerca de cada articulación se mezclan la falange anterior y la siguiente.
        if t < 0.2 and k > 0:
            w = {bone_names[k - 1]: 0.5, bone: 0.5}
        else:
            w = {bone: 1.0}
        if idx == 0:
            w = {bone_names[0]: 1.0}
        ring_pts = cg.ring(pt, ax, ay, r * 1.08, r * 0.92, sides)
        rings.append([b.vert(q, w) for q in ring_pts])
    cg.connect_rings(b, rings, lambda i, j: (region, 1.0))
    cg.cap_fan(b, rings[-1], joints[3], region, weights={bone_names[2]: 1.0})
    cg.cap_fan(b, list(reversed(rings[0])), samples[0][0] - d0 * 0.003, region, weights={bone_names[0]: 1.0})


def build_hand_fingers(b, p, sx):
    joints = finger_joints(p, sx)
    for name, _offset, _lengths, r, bone in FINGERS:
        names = [side_name(f"{bone}_0{k}", sx) for k in (1, 2, 3)]
        radii = (r * 1.08, r * 1.0, r * 0.92, r * 0.85)
        _tube_along(b, joints[name], radii, names)
    names = [side_name(f"thumb_0{k}", sx) for k in (1, 2, 3)]
    _tube_along(b, joints["thumb"], (0.0120, 0.0112, 0.0102, 0.0094), names, start_back=0.004)
    return joints


# ---------------------------------------------------------------------------
# Piernas y pies
# ---------------------------------------------------------------------------

def leg_points(p, sx):
    return [mirror(p["hip"], sx), mirror(p["knee"], sx), mirror(p["ankle"], sx),
            mirror(p["ankle"] + Vector((0, 0, -0.2)), sx)]


def build_leg(b, p, sx, hole):
    pts = leg_points(p, sx)
    rings = []
    for s, rx, ry_f, ry_b in p["leg"]:
        a, _ = cg.polyline_point(pts, s - 0.02)
        bb, _ = cg.polyline_point(pts, s + 0.02)
        center, _ = cg.polyline_point(pts, s)
        d = (bb - a).normalized()
        ax, ay = cg.frame_along(d, (sx, 0, 0))
        # `ay` = d x ax: con la pierna hacia abajo apunta hacia delante (-Y) en la izquierda.
        front = ay if ay.y < 0 else -ay
        ring_pts = cg.ring(center, ax, front, rx, ry_f, N_LIMB, ry_neg=ry_b)
        rings.append((s, [b.vert(q, leg_weights(s, p, sx)) for q in ring_pts]))

    def region(i, _j):
        mid = (rings[i][0] + rings[i + 1][0]) / 2
        return (c.BOOTS if mid >= p["boot_top"] else c.PANTS), 1.0

    cg.connect_rings(b, [r for _s, r in rings], region)
    cg.bridge(b, hole, rings[0][1], c.PANTS)
    end, _ = cg.polyline_point(pts, p["leg"][-1][0] + 0.01)
    cg.cap_fan(b, rings[-1][1], end, c.BOOTS, weights={side_name("foot", sx): 1.0})


def build_foot(b, p, sx):
    rings = []
    ball_y = p["ball"].y
    for y, zc, hw, up, down in p["foot"]:
        center = mirror(Vector((p["ankle"].x, y, zc)), sx)
        pts = cg.ring(center, (1, 0, 0), (0, 0, 1), hw, up, N_LIMB, exponent=2.6, ry_neg=down)
        # Suela plana.
        pts = [Vector((q.x, q.y, max(q.z, 0.0))) for q in pts]
        t = cg.smoothstep(ball_y + 0.025, ball_y - 0.02, y)
        w = {side_name("foot", sx): 1 - t, side_name("ball", sx): t}
        rings.append([b.vert(q, w) for q in pts])

    def region(_i, j):
        # La fila de abajo (suela) algo más oscura.
        return c.BOOTS, (0.70 if j in (8, 9) else 1.0)

    cg.connect_rings(b, rings, region)
    tip = mirror(Vector((p["ankle"].x, p["foot_tip"], 0.024)), sx)
    cg.cap_fan(b, rings[-1], tip, c.BOOTS, weights={side_name("ball", sx): 1.0})
    heel = mirror(Vector((p["ankle"].x, p["foot"][0][0] + 0.006, 0.046)), sx)
    cg.cap_fan(b, list(reversed(rings[0])), heel, c.BOOTS, weights={side_name("foot", sx): 1.0})


# ---------------------------------------------------------------------------
# Cuerpo completo
# ---------------------------------------------------------------------------

def build_body(p, name="body"):
    """Construye la jaula, la subdivide y devuelve el objeto (en espacio de diseño) y datos útiles."""
    import bmesh

    b = c.Builder()
    loops, neck_top = build_torso(b, p)
    joints = {}
    for sx in (1, -1):
        build_arm(b, p, sx, loops[("arm", sx)])
        joints[sx] = build_hand_fingers(b, p, sx)
        build_leg(b, p, sx, loops[("leg", sx)])
        build_foot(b, p, sx)
    bmesh.ops.recalc_face_normals(b.bm, faces=b.bm.faces)
    obj = b.to_object(name)
    c.subdivide(obj, 1)
    return obj, joints
