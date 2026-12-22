"""Cabeza de Alba esculpida por curvas: perfil (frente, puente, nariz, labios, mentón), vista de frente (sienes,
mejillas, mentón fino), línea de mandíbula que sube hasta la oreja, cuencas, pómulos y orejas.

Está en el espacio de diseño y a su tamaño final (no usa la escala común de `head.py`). Toda la piel de la cabeza va
en la ranura Face: la cara es una sola superficie sin luz, sin cortes de sombra en las mejillas.
"""

import math

import bmesh
import numpy as np
from mathutils import Vector

import alba_face as af
import common as c

TOP_Z = 1.6935
CHIN_Z = 1.4265
CENTER_Y = 0.020          # plano de las orejas

# Vista de frente: (z, semiancho). Mejillas llenas y mentón fino.
WIDTH = [(1.4265, 0.0120), (1.4300, 0.0225), (1.4360, 0.0334), (1.4450, 0.0474), (1.4560, 0.0614), (1.4680, 0.0740), (1.4810, 0.0842),
         (1.4950, 0.0911), (1.5100, 0.0944), (1.5250, 0.0957), (1.5450, 0.0966), (1.5700, 0.0978), (1.5950, 0.0974), (1.6200, 0.0938),
         (1.6430, 0.0855), (1.6620, 0.0722), (1.6770, 0.0550), (1.6870, 0.0355), (1.6920, 0.0170), (1.6935, 0.0010)]
# Perfil: (z, y de la cara sin nariz ni labios).
FRONT = [(1.4265, -0.0670), (1.4300, -0.0752), (1.4360, -0.0796), (1.4450, -0.0812), (1.4560, -0.0820), (1.4680, -0.0838), (1.4810, -0.0850),
         (1.4950, -0.0854), (1.5100, -0.0850), (1.5250, -0.0846), (1.5450, -0.0858), (1.5700, -0.0880), (1.5950, -0.0882), (1.6200, -0.0836),
         (1.6430, -0.0728), (1.6620, -0.0572), (1.6770, -0.0378), (1.6870, -0.0172), (1.6920, 0.0010), (1.6935, 0.0190)]
BACK = [(1.4265, 0.0600), (1.4450, 0.0800), (1.4680, 0.1010), (1.4950, 0.1190), (1.5250, 0.1310), (1.5700, 0.1378), (1.6100, 0.1350),
        (1.6430, 0.1205), (1.6620, 0.1045), (1.6770, 0.0845), (1.6870, 0.0625), (1.6920, 0.0420), (1.6935, 0.0230)]
# Línea de la mandíbula: (ángulo desde el frente, x, y, z).
JAW = [(0, 0.0000, -0.0676, 1.4266), (8, 0.0090, -0.0670, 1.4271), (18, 0.0206, -0.0622, 1.4300), (30, 0.0345, -0.0528, 1.4366), (42, 0.0480, -0.0398, 1.4458),
       (54, 0.0600, -0.0245, 1.4560), (66, 0.0700, -0.0085, 1.4664), (78, 0.0780, 0.0070, 1.4760), (90, 0.0832, 0.0225, 1.4820), (108, 0.0800, 0.0460, 1.4815),
       (130, 0.0650, 0.0740, 1.4775), (155, 0.0355, 0.0945, 1.4745), (180, 0.0000, 0.1000, 1.4735)]
# Relieves sobre la superficie: (|x|, z, ancho en x, ancho en z, altura).
RELIEF = [
    (0.0500, 1.5265, 0.0300, 0.0190, -0.0036),   # cuencas
    (0.0880, 1.5300, 0.0150, 0.0210, -0.0018),   # sien
    (0.0610, 1.4850, 0.0290, 0.0190, 0.0030),    # pómulos llenos
    (0.0000, 1.5160, 0.0085, 0.0150, 0.0022),    # puente
    (0.0000, 1.4965, 0.0074, 0.0084, 0.0074),    # punta de la nariz
    (0.0000, 1.4720, 0.0180, 0.0090, 0.0014),    # volumen de la boca
    (0.0000, 1.4715, 0.0070, 0.0026, 0.0009),    # labio de arriba
    (0.0000, 1.4690, 0.0110, 0.0015, -0.0013),   # línea de la boca
    (0.0000, 1.4660, 0.0080, 0.0028, 0.0013),    # labio de abajo
    (0.0000, 1.4600, 0.0130, 0.0046, -0.0015),   # surco bajo el labio
    (0.0000, 1.4380, 0.0150, 0.0090, 0.0018),    # mentón
]
FRONT_PHI = [0, 1.7, 3.5, 5.6, 8.2, 11.4, 15, 19.2, 24, 29.4, 35.2, 41.4, 47.8, 54.4, 61, 67.6, 74.2, 81]
BACK_ANG = [90, 99, 110, 122, 135, 149, 164, 180]
ROWS_Z = [1.4265, 1.4278, 1.4304, 1.4342, 1.4388, 1.4438, 1.4488, 1.4534, 1.4575, 1.4612, 1.4642, 1.4668, 1.4690, 1.4713, 1.4740, 1.4775, 1.4815,
          1.4855, 1.4890, 1.4922, 1.4952, 1.4983, 1.5018, 1.5062, 1.5115, 1.5180, 1.5250, 1.5330, 1.5420, 1.5520, 1.5630, 1.5750, 1.5880, 1.6010, 1.6140,
          1.6270, 1.6395, 1.6510, 1.6615, 1.6710, 1.6790, 1.6850, 1.6895, 1.6922]


def curve(table, z):
    """Interpolación cúbica monótona a trozos (sin rebotes) de una tabla [(z, valor)]."""
    t = np.asarray(table, float)
    x, y = t[:, 0], t[:, 1]
    h = np.diff(x)
    d = np.diff(y) / h
    m = np.empty(len(x))
    m[0], m[-1] = d[0], d[-1]
    same = d[:-1] * d[1:] > 0
    w1, w2 = 2 * h[1:] + h[:-1], h[1:] + 2 * h[:-1]
    with np.errstate(divide="ignore", invalid="ignore"):
        m[1:-1] = np.where(same, (w1 + w2) / (w1 / d[:-1] + w2 / d[1:]), 0.0)
    z = np.clip(z, x[0], x[-1])
    i = np.clip(np.searchsorted(x, z) - 1, 0, len(h) - 1)
    s = (z - x[i]) / h[i]
    return ((1 + 2 * s) * (1 - s) ** 2 * y[i] + s * (1 - s) ** 2 * h[i] * m[i] + s * s * (3 - 2 * s) * y[i + 1] + s * s * (s - 1) * h[i] * m[i + 1])


def width_at(z):
    return float(curve(WIDTH, z))


# Coordenadas de la textura. En el centro son (x, z); hacia los lados la x avanza también con la profundidad, para que
# el rabillo del ojo no se estire de perfil, y al final se comprime para que quepa toda la cara hasta la oreja.
SIDE_FROM, SIDE_TO, SIDE_GAIN = 0.045, 0.078, 0.62
KNEE, LIMIT = 0.0878, 0.0899


def _unrolled(z, step=1.5):
    """[(phi, x desenrollada)] a la altura z, de 0 a 90 grados."""
    out, p, prev = [(0.0, 0.0)], 0.0, _surface(0.0, z)
    phi = 0.0
    while phi < 90.0 - 1e-6:
        phi = min(phi + step, 90.0)
        q = _surface(phi, z)
        k = SIDE_GAIN * min(max((q.x - SIDE_FROM) / (SIDE_TO - SIDE_FROM), 0.0), 1.0)
        p += math.hypot(q.x - prev.x, k * (q.y - prev.y))
        out.append((phi, p))
        prev = q
    return out


_UNROLL = {}


def unrolled_x(phi, z):
    key = round(z, 4)
    if key not in _UNROLL:
        _UNROLL[key] = np.array(_unrolled(z))
    t = _UNROLL[key]
    p = float(np.interp(abs(phi), t[:, 0], t[:, 1]))
    end = t[-1, 1]
    if p > KNEE and end > KNEE:
        p = KNEE + (LIMIT - KNEE) * (p - KNEE) / (end - KNEE)
    return math.copysign(min(p, LIMIT), phi)


def front_to_tex(x, z=1.530):
    """x vista de frente -> x de la textura (para proyectar la sombra del pelo)."""
    t = np.array([(_surface(a, z).x, unrolled_x(a, z)) for a in np.linspace(0, 90, 61)])
    return np.sign(x) * np.interp(np.abs(x), t[:, 0], t[:, 1])


def contour_table(n=60):
    """Dónde empieza a girar la cara hacia el lado, en coordenadas de la textura: [(z, x)]."""
    zs = np.linspace(CHIN_Z, 1.65, n)
    return np.array([(tex_z(z), abs(unrolled_x(78.0, z))) for z in zs])


def tex_z(z):
    if z < 1.4460:
        return 1.4460 - (1.4460 - z) * (0.0142 / (1.4460 - CHIN_Z))
    return min(z, af.FOREHEAD_Z)


def face_uv(tx, z, cells=4):
    (x0, x1), (z0, z1) = af.FACE_X, af.FACE_Z
    return ((tx - x0) / (x1 - x0) / cells, (tex_z(z) - z0) / (z1 - z0))


def _surface(phi, z):
    """Punto del cráneo y la cara a una altura. phi en grados: 0 delante, 90 oreja, 180 nuca (con signo)."""
    w, yf, yb = width_at(z), float(curve(FRONT, z)), float(curve(BACK, z))
    a = math.radians(abs(phi))
    sx = 1 if phi >= 0 else -1
    if abs(phi) <= 90:
        e = 2.32 + 0.62 * math.exp(-((z - 1.530) / 0.045) ** 2)      # cara más plana a la altura de los ojos
        s = math.sin(a)
        x, y = w * s, CENTER_Y - (CENTER_Y - yf) * max(0.0, 1 - s ** e) ** (1 / e)
    else:
        e = 2.15
        s, k = math.sin(a), -math.cos(a)
        x, y = w * abs(s) ** (2 / e), CENTER_Y + (yb - CENTER_Y) * k ** (2 / e)
    return Vector((sx * x, y, z))


def _relief(p):
    if p.y > 0.03:
        return 0.0
    h = 0.0
    for x, z, sx, sz, a in RELIEF:
        h += a * math.exp(-((abs(p.x) - x) / sx) ** 2 - ((p.z - z) / sz) ** 2)
    return h


def _jaw(phi):
    a = abs(phi)
    t = np.array(JAW)
    q = [float(curve(np.stack([t[:, 0], t[:, k]], axis=1), a)) for k in (1, 2, 3)]
    return Vector((math.copysign(q[0], phi) if phi else 0.0, q[1], q[2]))


def head_grid():
    phis = [-p for p in reversed(FRONT_PHI[1:])] + FRONT_PHI
    phis = [-a for a in reversed(BACK_ANG[:-1])] + phis + BACK_ANG
    rows = []
    for i, zr in enumerate(ROWS_Z):
        row = []
        for phi in phis:
            jaw = _jaw(phi)
            k = (zr - CHIN_Z) / (TOP_Z - CHIN_Z)
            z = jaw.z + (TOP_Z - jaw.z) * k
            p = _surface(phi, z)
            # La fila de abajo es exactamente la línea de la mandíbula; el ajuste se apaga hacia arriba.
            fix = jaw - _surface(phi, jaw.z)
            p += Vector((fix.x, fix.y, 0.0)) * max(0.0, 1 - k / 0.16) ** 2
            n = Vector((p.x / 0.0098, (p.y - CENTER_Y) / 0.0110, 0.0))
            if n.length > 1e-6:
                p += n.normalized() * _relief(p)
            row.append((p, unrolled_x(phi, z) if abs(phi) <= 90 else math.copysign(LIMIT, phi)))
        rows.append(row)
    return phis, rows


def build(name="head"):
    """Cabeza y orejas, con UV de la cara y todo en la ranura Face (atributo de región Skin)."""
    b = c.Builder()
    w = {"head": 1.0}
    phis, rows = head_grid()
    n = len(phis)
    verts = [[b.vert(p, w) for p, _t in row] for row in rows]
    # La costura de la UV queda en la nuca, bajo el pelo (180 grados repite con el otro signo).
    tx = [[t for _p, t in row] for row in rows]
    for i, (r0, r1) in enumerate(zip(verts, verts[1:])):
        for j in range(n):
            k = (j + 1) % n
            f = (r0[j], r0[k], r1[k], r1[j])
            t = (tx[i][j], tx[i][k], tx[i + 1][k], tx[i + 1][j])
            if j == n - 1:
                t = (LIMIT,) * 4
            b.face(f, c.SKIN, 1.0, uvs=[face_uv(q, v.co.z) for q, v in zip(t, f)])
    top = b.vert((0.0, 0.0195, TOP_Z), w)
    for j in range(n):
        f = (verts[-1][j], verts[-1][(j + 1) % n], top)
        b.face(f, c.SKIN, 1.0, uvs=[face_uv(0.0, 1.65)] * 3)
    # Bajo la mandíbula: se recoge hasta dentro del cuello, en sombra.
    prev = verts[0]
    shade = lambda p: face_uv(p.x * 0.55, CHIN_Z)
    for t, dz in ((0.10, -0.0006), (0.30, 0.0015), (0.56, 0.0050), (0.82, 0.0110), (1.0, 0.0240)):
        ring = []
        for j, phi in enumerate(phis):
            a = math.radians(phi)
            jaw = rows[0][j][0]
            neck = Vector((math.sin(a) * 0.030, 0.018 - math.cos(a) * 0.030, 1.4400 + 0.026 * (1 - math.cos(a)) * 0.5))
            q = jaw.lerp(neck, t)
            q.z = jaw.z * (1 - t) + neck.z * t + dz * (1 if abs(phi) < 100 else 0.4)
            ring.append(b.vert(q, w))
        for j in range(n):
            k = (j + 1) % n
            f = (ring[j], ring[k], prev[k], prev[j])
            b.face(f, c.SKIN, 1.0, uvs=[shade(v.co) for v in f])
        prev = ring
    end = b.vert((0.0, 0.018, 1.470), w)
    for j in range(n):
        f = (prev[(j + 1) % n], prev[j], end)
        b.face(f, c.SKIN, 1.0, uvs=[shade(v.co) for v in f])
    for sx in (1, -1):
        _ear(b, sx, w)
    bmesh.ops.recalc_face_normals(b.bm, faces=b.bm.faces)
    # Lo alto del cráneo no se ve nunca: lo tapa el casquete del pelo.
    hidden = [f for f in b.bm.faces if min(v.co.z for v in f.verts) > (1.648 if f.calc_center_median().y < 0.02 else 1.590)]
    bmesh.ops.delete(b.bm, geom=hidden, context="FACES")
    return b.to_object(name)


# Oreja: (ángulo del borde en grados desde arriba, radio) en su plano, con el hélix vuelto hacia fuera.
EAR_CENTER = Vector((0.0935, 0.0240, 1.5080))
EAR_H, EAR_W = 0.0270, 0.0165


def _ear(b, sx, w):
    """Oreja como lámina con volumen: borde (hélix) grueso, hueco dentro y lóbulo; UV en su parche de la textura."""
    out = Vector((sx * 0.80, -0.36, 0.05)).normalized()                       # hacia donde mira
    up = (Vector((0, 0.24, 1)) - out * out.dot(Vector((0, 0.24, 1)))).normalized()
    back = up.cross(out) * (1 if sx > 0 else -1)
    if back.y < 0:
        back = -back
    o = Vector((EAR_CENTER.x * sx, EAR_CENTER.y, EAR_CENTER.z))
    segs = 24
    outline = []
    for k in range(segs):
        a = 2 * math.pi * k / segs                                         # 0 arriba, crece hacia atrás
        s, co = math.sin(a), math.cos(a)
        r_w = EAR_W * (1.02 if s > 0 else 0.62)
        r_h = EAR_H * (1.0 if co > 0 else 1.04)
        narrow = 1 - 0.34 * max(0.0, -co) ** 1.6                           # se estrecha hacia el lóbulo
        outline.append((s * r_w * narrow, co * r_h))
    # Anillos del centro al borde y de vuelta por detrás: (escala, separación del plano).
    prof = [(0.30, -0.0050), (0.58, -0.0042), (0.76, 0.0000), (0.88, 0.0034), (0.97, 0.0036), (1.00, 0.0010), (0.95, -0.0026), (0.80, -0.0060), (0.55, -0.0110)]
    (x0, x1), (z0, z1) = af.EAR_PATCH

    def uv(q, i):
        d = q - o
        u, v = 0.42 + d.dot(back) / (2.35 * EAR_W), 0.5 + d.dot(up) / (2.2 * EAR_H)
        if i >= 5:
            u, v = 0.02, 0.5
        tx = sx * (x0 + (x1 - x0) * min(max(u, 0.0), 1.0))
        tz = z0 + (z1 - z0) * min(max(v, 0.0), 1.0)
        return ((tx - af.FACE_X[0]) / (af.FACE_X[1] - af.FACE_X[0]) / 4, (tz - af.FACE_Z[0]) / (af.FACE_Z[1] - af.FACE_Z[0]))

    rings = []
    for scale, lift in prof:
        ring = []
        for eb, eu in outline:
            front = max(0.0, -eb / EAR_W)                                  # por delante se funde con la cabeza
            ring.append(b.vert(o + back * (eb * scale) + up * (eu * scale) + out * (lift + 0.0055 - 0.0130 * front ** 1.3), w))
        rings.append(ring)
    center = b.vert(o + out * 0.0005, w)
    for k in range(segs):
        f = (rings[0][k], rings[0][(k + 1) % segs], center)
        b.face(f, c.SKIN, 1.0, uvs=[uv(v.co, 0) for v in f])
    for i, (r0, r1) in enumerate(zip(rings, rings[1:])):
        for k in range(segs):
            m = (k + 1) % segs
            f = (r1[k], r1[m], r0[m], r0[k])
            b.face(f, c.SKIN, 1.0, uvs=[uv(v.co, i + (0 if i < 5 else 1)) for v in f])
    back_c = b.vert(o - out * 0.0120, w)
    for k in range(segs):
        f = (rings[-1][(k + 1) % segs], rings[-1][k], back_c)
        b.face(f, c.SKIN, 1.0, uvs=[uv(v.co, 9) for v in f])
