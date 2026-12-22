"""Manos de Alba: palma estrecha en la muñeca y dedos finos que se afilan, con nudillos marcados y el pulgar con su base.

Usa las mismas articulaciones que el cuerpo común (`body.finger_joints`), así que los huesos y las animaciones no cambian:
solo cambia la forma de la malla.
"""

import body as bd
import cage as cg
import common as c

SIDES = 7
# Parte de la mano en la tabla del brazo: (s, semiancho, palma, dorso, exponente).
PALM = [(0.494, 0.0225, 0.0165, 0.0165, 2.2), (0.517, 0.0285, 0.0158, 0.0162, 2.7), (0.546, 0.0338, 0.0148, 0.0152, 3.0), (0.572, 0.0350, 0.0122, 0.0132, 3.0)]
# Dedo: (hueso, radio en la base, cuánto se alarga la última falange).
FINGERS = {"index": ("index", 0.0080, 0.0045), "middle": ("middle", 0.0084, 0.0055), "ring": ("middle", 0.0079, 0.0050), "pinky": ("middle", 0.0069, 0.0045), "thumb": ("thumb", 0.0112, 0.0030)}
# Anillos: (falange, posición en ella, radio relativo).
RINGS = [(0, 0.00, 1.05), (0, 0.38, 0.96), (0, 0.74, 0.95), (1, 0.00, 1.01), (1, 0.50, 0.90), (2, 0.00, 0.93), (2, 0.45, 0.85)]


def arm_table(rows):
    """La tabla del brazo con la mano afinada."""
    return [r for r in rows if r[0] < 0.49] + PALM


def _finger(b, joints, bones, radius, extra, lateral, back):
    last = (joints[3] - joints[2]).normalized()
    pts = [joints[0], joints[1], joints[2], joints[3] + last * extra]
    first = (pts[1] - pts[0]).normalized()
    rows = [(pts[0] - first * back, 0.94, {bones[0]: 1.0})]
    for k, t, r in RINGS:
        if t < 0.1 and k > 0:
            w = {bones[k - 1]: 0.5, bones[k]: 0.5}
        elif t > 0.7:
            w = {bones[k]: 0.82, bones[k + 1]: 0.18}
        else:
            w = {bones[k]: 1.0}
        rows.append((pts[k].lerp(pts[k + 1], t), r, w))
    # Punta redondeada, algo afilada.
    for d, r in ((0.95, 0.72), (0.30, 0.47)):
        rows.append((pts[3] - last * radius * d, r, {bones[2]: 1.0}))
    rings = []
    for i, (q, r, w) in enumerate(rows):
        a, z = rows[max(i - 1, 0)][0], rows[min(i + 1, len(rows) - 1)][0]
        ax, ay = cg.frame_along(z - a, lateral)
        rings.append([b.vert(v, w) for v in cg.ring(q, ax, ay, radius * r * 1.03, radius * r * 0.97, SIDES)])
    cg.connect_rings(b, rings, lambda _i, _j: (c.SKIN, 1.0))
    cg.cap_fan(b, rings[-1], pts[3], c.SKIN, weights={bones[2]: 1.0})
    cg.cap_fan(b, list(reversed(rings[0])), rows[0][0] - first * 0.003, c.SKIN, weights={bones[0]: 1.0})


def build(b, p, sx):
    """Dedos de una mano (la palma sale del brazo con `arm_table`). Devuelve las articulaciones comunes."""
    joints = bd.finger_joints(p, sx)
    _d, front, _palm, _k = bd.hand_frame(p, sx)
    for name, (bone, radius, extra) in FINGERS.items():
        bones = [bd.side_name(f"{bone}_0{k}", sx) for k in (1, 2, 3)]
        _finger(b, joints[name], bones, radius, extra, front, 0.006 if name == "thumb" else 0.015)
    return joints
