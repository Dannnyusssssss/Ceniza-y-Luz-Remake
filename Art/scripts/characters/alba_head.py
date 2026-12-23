"""Cabeza de Alba esculpida por curvas: perfil, vista de frente, línea de mandíbula que sube del mentón a la oreja, cuello
que nace detrás de la mandíbula, orejas con relieve y ojos con volumen (globo hundido, borde del párpado y pestañas).

Está en el espacio de diseño y a su tamaño final (no usa la escala común de `head.py`). Toda la piel de la cabeza y del
cuello, hasta la gargantilla, va en la ranura Face: es una sola superficie sin luz y sin cortes.
"""

import math

import bmesh
import numpy as np
from mathutils import Vector
from mathutils.geometry import delaunay_2d_cdt

import alba_face as af
import cage as cg
import common as c

TOP_Z = 1.6935
CHIN_Z = 1.4300
CENTER_Y = 0.020          # plano de las orejas

# Perfil sin nariz ni labios: (z, y).
FRONT = [(1.4300, -0.0620), (1.4330, -0.0672), (1.4375, -0.0708), (1.4440, -0.0734), (1.4520, -0.0754), (1.4610, -0.0776), (1.4710, -0.0800), (1.4820, -0.0820),
         (1.4950, -0.0830), (1.5100, -0.0829), (1.5250, -0.0824), (1.5400, -0.0832), (1.5580, -0.0856), (1.5760, -0.0874), (1.5950, -0.0868), (1.6200, -0.0822),
         (1.6430, -0.0718), (1.6620, -0.0566), (1.6770, -0.0376), (1.6870, -0.0172), (1.6920, 0.0010), (1.6935, 0.0190)]
# Nuca y parte de atrás del cráneo: por debajo de las orejas entra hacia el cuello.
BACK = [(1.4050, 0.0500), (1.4300, 0.0550), (1.4450, 0.0600), (1.4650, 0.0690), (1.4850, 0.0815), (1.5050, 0.0970), (1.5250, 0.1105), (1.5480, 0.1215), (1.5750, 0.1285), (1.6100, 0.1275),
        (1.6430, 0.1150), (1.6620, 0.1005), (1.6770, 0.0820), (1.6870, 0.0610), (1.6920, 0.0415), (1.6935, 0.0230)]
# Cuadratura de la sección por delante: redonda en la mandíbula, plana a la altura de los ojos, con la sien marcada.
SQUARE = [(1.4300, 1.95), (1.4480, 2.10), (1.4600, 2.34), (1.4720, 2.62), (1.4850, 2.88), (1.4980, 3.10), (1.5130, 3.26), (1.5300, 3.36), (1.5500, 3.20), (1.5750, 2.80), (1.6100, 2.45), (1.6500, 2.20), (1.6935, 2.00)]
# Línea de la mandíbula, del mentón al lóbulo: (x, y, z). El ancho de la parte de abajo de la cara sale de ella.
JAW = [(0.0000, -0.0620, 1.4300), (0.0058, -0.0614, 1.4305), (0.0116, -0.0590, 1.4326), (0.0182, -0.0546, 1.4360), (0.0262, -0.0478, 1.4402), (0.0352, -0.0384, 1.4454), (0.0438, -0.0272, 1.4512),
       (0.0512, -0.0150, 1.4576), (0.0574, -0.0026, 1.4644), (0.0621, 0.0084, 1.4714), (0.0656, 0.0168, 1.4782), (0.0676, 0.0200, 1.4830)]
# Semiancho de la oreja hacia arriba: (z, x).
WIDTH_UP = [(1.4950, 0.0742), (1.5080, 0.0790), (1.5230, 0.0824), (1.5400, 0.0846), (1.5600, 0.0866), (1.5800, 0.0878), (1.5980, 0.0878), (1.6200, 0.0852),
            (1.6430, 0.0782), (1.6620, 0.0664), (1.6770, 0.0508), (1.6870, 0.0330), (1.6920, 0.0160), (1.6935, 0.0010)]
# Relieves: (|x|, z, ancho en x, alto hacia arriba, alto hacia abajo, altura).
RELIEF = [
    (0.0480, 1.5270, 0.0290, 0.0200, 0.0165, -0.0030),   # cuencas
    (0.0520, 1.4870, 0.0250, 0.0190, 0.0200, 0.0036),    # mejillas llenas
    (0.0760, 1.5330, 0.0120, 0.0230, 0.0190, -0.0012),   # sien
    (0.0000, 1.5130, 0.0062, 0.0190, 0.0120, 0.0024),    # puente
    (0.0000, 1.5010, 0.0060, 0.0088, 0.0040, 0.0082),    # punta de la nariz
    (0.0062, 1.4990, 0.0042, 0.0044, 0.0030, 0.0016),    # aletas
    (0.0000, 1.4725, 0.0200, 0.0100, 0.0100, 0.0020),    # volumen de la boca
    (0.0000, 1.4738, 0.0090, 0.0030, 0.0024, 0.0011),    # labio de arriba
    (0.0000, 1.4706, 0.0125, 0.0013, 0.0013, -0.0012),   # línea de la boca
    (0.0000, 1.4676, 0.0085, 0.0028, 0.0030, 0.0018),    # labio de abajo
    (0.0000, 1.4600, 0.0130, 0.0045, 0.0050, -0.0014),   # surco bajo el labio
    (0.0000, 1.4405, 0.0130, 0.0095, 0.0080, 0.0018),    # mentón
]
# Cuello: (z, semiancho, y delante, y detrás).
NECK = [(1.3980, 0.0410, -0.0295, 0.0500), (1.4065, 0.0388, -0.0268, 0.0498), (1.4200, 0.0372, -0.0240, 0.0520), (1.4350, 0.0368, -0.0215, 0.0558), (1.4500, 0.0384, -0.0190, 0.0612),
        (1.4650, 0.0420, -0.0165, 0.0686), (1.4800, 0.0474, -0.0140, 0.0778), (1.4950, 0.0545, -0.0110, 0.0880), (1.5150, 0.0640, -0.0080, 0.1000)]

FRONT_PHI = [k * 1.5 for k in range(41)] + [62.2, 64.6, 67.2, 70, 73, 76, 79, 82, 85, 87.5]
BACK_ANG = [90, 93, 97, 102, 108, 115, 123, 132, 142, 153, 166, 180]
ROW_STEP = 0.0023         # alto de las filas de la cara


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


class _Fast:
    """La misma curva, tabulada: se consulta muchas veces."""

    def __init__(self, table, n=2400):
        self.x = np.linspace(table[0][0], table[-1][0], n)
        self.y = curve(table, self.x)

    def __call__(self, z):
        return float(np.interp(z, self.x, self.y))


def _jaw_widths():
    """Semiancho de la sección que pasa por cada punto de la mandíbula, y el ángulo al que cae."""
    wide, turn = [], [(0.0, JAW[0][2])]
    for x, y, z in JAW[1:]:
        e = _square(z)
        k = min(max((CENTER_Y - y) / (CENTER_Y - _front(z)), 0.0), 1.0)
        s = min(max((1 - k ** e), 1e-6) ** (1 / e), 1.0)
        wide.append((z, x / s))
        turn.append((math.degrees(math.asin(s)), z))
    return [(JAW[0][2], wide[0][1] * 0.90)] + wide, turn


# Curvas y tablas que calcula `use`.
_front = _back = _square = _width = _edge = WIDTH = None
_UNROLL = {}               # tablas ya calculadas de `_unrolled`
# Borde de abajo por detrás del lóbulo: (ángulo, altura). Sube hacia la nuca.
EDGE_BACK = [(90.0, 1.4835), (98.0, 1.4865), (110.0, 1.4905), (130.0, 1.4945), (155.0, 1.4970), (180.0, 1.4975)]


def use(**tables):
    """Cambia las medidas de la cabeza (las tablas de este archivo) y rehace las curvas que salen de ellas. Devuelve las de antes.
    Los gemelos comparten la construcción y cada uno trae sus tablas."""
    g = globals()
    before = {k: g[k] for k in tables}
    g.update(tables)
    g["_front"], g["_back"], g["_square"] = _Fast(FRONT), _Fast(BACK), _Fast(SQUARE)
    low, turn = _jaw_widths()
    g["WIDTH"] = low + [q for q in WIDTH_UP if q[0] > low[-1][0] + 0.004]
    g["_width"] = _Fast(WIDTH)
    # Altura del borde de abajo por ángulo: del mentón al lóbulo y, por detrás de la oreja, hacia la nuca.
    g["_edge"] = _Fast([q for q in turn if q[0] < 88.0] + EDGE_BACK)
    _UNROLL.clear()
    return before


# Coordenadas de la textura. En el centro son (x, z); a partir de la sien la x avanza también con la profundidad, para que el
# lado de la cara no se estire de perfil, y al final se comprime para que quepa todo hasta la oreja.
SIDE_FROM, SIDE_TO, SIDE_GAIN = 0.060, 0.080, 0.55
KNEE, LIMIT = 0.0790, 0.0899


use()


def _surface(phi, z):
    """Punto del cráneo y la cara a una altura. phi en grados: 0 delante, 90 oreja, 180 nuca (con signo)."""
    w, yf, yb = _width(z), _front(z), _back(z)
    a = math.radians(abs(phi))
    sx = 1 if phi >= 0 else -1
    if abs(phi) <= 90:
        e = _square(z)
        s = math.sin(a)
        x, y = w * s, CENTER_Y - (CENTER_Y - yf) * max(0.0, 1 - s ** e) ** (1 / e)
    else:
        e = 2.15
        s, k = math.sin(a), -math.cos(a)
        x, y = w * abs(s) ** (2 / e), CENTER_Y + (yb - CENTER_Y) * k ** (2 / e)
    return Vector((sx * x, y, z))


def _relief(p):
    if p.y > 0.02:
        return 0.0
    h = 0.0
    for x, z, sx, up, down, a in RELIEF:
        dz = p.z - z
        h += a * math.exp(-((abs(p.x) - x) / sx) ** 2 - (dz / (up if dz > 0 else down)) ** 2)
    return h


def skin_point(phi, z):
    """Superficie de la cara con sus relieves."""
    p = _surface(phi, z)
    n = Vector((p.x / 0.0098, (p.y - CENTER_Y) / 0.0110, 0.0))
    return p + n.normalized() * _relief(p) if n.length > 1e-6 else p


def _unrolled(z, step=1.0):
    """Tabla (phi, x desenrollada) a la altura z, de 0 a 90 grados."""
    key = round(z, 4)
    if key not in _UNROLL:
        out, x, prev = [(0.0, 0.0)], 0.0, _surface(0.0, z)
        for k in range(1, int(90 / step) + 1):
            q = _surface(k * step, z)
            g = SIDE_GAIN * min(max((q.x - SIDE_FROM) / (SIDE_TO - SIDE_FROM), 0.0), 1.0)
            x += math.hypot(q.x - prev.x, g * (q.y - prev.y))
            out.append((k * step, x))
            prev = q
        t = np.array(out)
        end = t[-1, 1]
        if end > KNEE:
            over = t[:, 1] > KNEE
            t[over, 1] = KNEE + (LIMIT - KNEE) * (t[over, 1] - KNEE) / (end - KNEE)
        _UNROLL[key] = t
    return _UNROLL[key]


def unrolled_x(phi, z):
    t = _unrolled(z)
    return math.copysign(float(np.interp(abs(phi), t[:, 0], t[:, 1])), phi)


def phi_at(tx, z):
    """Ángulo al que cae una x de la textura."""
    t = _unrolled(z)
    return math.copysign(float(np.interp(abs(tx), t[:, 1], t[:, 0])), tx)


def front_to_tex(x, z=1.530):
    """x vista de frente -> x de la textura (para proyectar la sombra del pelo)."""
    t = np.array([(_surface(a, z).x, unrolled_x(a, z)) for a in np.linspace(0, 90, 61)])
    return np.sign(x) * np.interp(np.abs(x), t[:, 0], t[:, 1])


def facing_table(nx=91, nz=80):
    """Cuánto mira cada punto de la textura hacia delante y un poco hacia arriba (1 de frente, 0 de lado): (xs, zs, valores)."""
    light = Vector((0.0, -0.93, 0.36)).normalized()
    xs, zs = np.linspace(0.0, LIMIT, nx), np.linspace(CHIN_Z + 0.0004, 1.6000, nz)
    out = np.zeros((nz, nx))
    for i, z in enumerate(zs):
        for j, x in enumerate(xs):
            phi = phi_at(x, z)
            a, b_ = _surface(min(phi + 1.2, 90.0), z), _surface(max(phi - 1.2, -90.0), z)
            c_, d = _surface(phi, min(z + 0.003, TOP_Z)), _surface(phi, max(z - 0.003, CHIN_Z))
            n = (a - b_).cross(c_ - d)
            out[i, j] = max(n.normalized().dot(light), 0.0) if n.length > 0 else 1.0
    return xs, np.array([tex_z(z) for z in zs]), out


def tex_z(z):
    low = af.FACE_Z[0] + 0.0016
    if z < 1.4400:
        return 1.4400 - (1.4400 - z) * ((1.4400 - low) / (1.4400 - CHIN_Z))
    return min(z, af.FOREHEAD_Z)


def face_uv(tx, z, cells=4):
    (x0, x1), (z0, z1) = af.FACE_X, af.FACE_Z
    return ((tx - x0) / (x1 - x0) / cells, (tex_z(z) - z0) / (z1 - z0))


def neck_point(phi, z):
    t = NECK
    zs = [q[0] for q in t]
    rx, yf, yb = (float(np.interp(z, zs, [q[k] for q in t])) for k in (1, 2, 3))
    a = math.radians(phi)
    yc = yf + (yb - yf) * 0.46
    k = math.cos(a)
    return Vector((rx * math.sin(a), yc - k * ((yc - yf) if k > 0 else (yb - yc)), z))


def _rows():
    """Alturas de las filas de la cara como fracción del recorrido (0 borde de abajo, 1 lo alto)."""
    z = [CHIN_Z]
    while z[-1] < TOP_Z - 0.0045:
        z.append(z[-1] + ROW_STEP * (1.0 if z[-1] < 1.556 else min(1 + (z[-1] - 1.556) / 0.016, 3.6)))
    z[-1] = TOP_Z - 0.0012
    return [(q - CHIN_Z) / (TOP_Z - CHIN_Z) for q in z]


def choker_z(phi):
    """Altura de la gargantilla: sube un poco hacia la nuca. Ahí se corta el cuello de la cabeza y empieza el del cuerpo."""
    return 1.4065 + 0.0100 * (1 - math.cos(math.radians(phi))) / 2


def _neck_weights(z):
    k = cg.smoothstep(1.4320, 1.4900, z)
    return {"head": 0.06 + 0.94 * k, "neck": 0.94 * (1 - k)}


def build(name="head"):
    """Cabeza, cuello, ojos y orejas, con UV de la cara y todo en la ranura Face (atributo de región Skin)."""
    b = c.Builder()
    head = {"head": 1.0}
    phis = [-p for p in reversed(FRONT_PHI[1:])] + FRONT_PHI
    phis = [-a for a in reversed(BACK_ANG[:-1])] + phis + BACK_ANG
    n = len(phis)
    ks = _rows()
    V, TX = [], []
    for k in ks:
        row, tx = [], []
        for phi in phis:
            z0 = _edge(abs(phi))
            z = z0 + (TOP_Z - z0) * k
            p = skin_point(phi, z)
            if abs(phi) > 90:
                # Por detrás de la oreja el cráneo baja directamente al cuello, sin borde.
                t = cg.smoothstep(1.545, z0, z) * cg.smoothstep(92, 112, abs(phi))
                p = p.lerp(neck_point(phi, z), 0.75 * t)
            row.append(b.vert(p, head if abs(phi) <= 90 else _back_weights(p.z)))
            tx.append(unrolled_x(phi, z) if abs(phi) <= 90 else math.copysign(LIMIT, phi))
        V.append(row)
        TX.append(tx)

    eyes = {side: _Eye(side) for side in (1, -1)}
    holes = {1: set(), -1: set()}
    for i in range(len(ks) - 1):
        for j in range(n):
            m = (j + 1) % n
            f = (V[i][j], V[i][m], V[i + 1][m], V[i + 1][j])
            t = (TX[i][j], TX[i][m], TX[i + 1][m], TX[i + 1][j])
            if j != n - 1:
                cut = next((s for s, e in eyes.items() if any(e.near(q, v.co.z) for q, v in zip(t, f))), None)
                if cut is not None:
                    holes[cut].add((i, j))
                    continue
            b.face(f, c.SKIN, 1.0, uvs=_skin_uvs(f, t, phis[j], phis[m]))
    top = b.vert((0.0, 0.0195, TOP_Z), head)
    for j in range(n):
        b.face((V[-1][j], V[-1][(j + 1) % n], top), c.SKIN, 1.0, uvs=[face_uv(0.0, 1.65)] * 3)
    for side, eye in eyes.items():
        eye.fill(b, V, TX, holes[side])
    _under(b, V[0], V[1], phis, TX[0])
    for sx in (1, -1):
        _ear(b, sx, head)
    bmesh.ops.recalc_face_normals(b.bm, faces=b.bm.faces)
    for eye in eyes.values():
        eye.lashes(b)
    # Lo alto del cráneo no se ve nunca: lo tapa el casquete del pelo.
    hidden = [f for f in b.bm.faces if min(v.co.z for v in f.verts) > (1.648 if f.calc_center_median().y < 0.02 else 1.590)]
    bmesh.ops.delete(b.bm, geom=hidden, context="FACES")
    return b.to_object(name)


def _back_weights(z):
    return _neck_weights(z) if z < 1.4900 else {"head": 1.0}


def _skin_uvs(f, t, a, b):
    """UV de una cara de la cabeza: por delante, la celda de la cara; por detrás de las orejas, piel en sombra."""
    if max(abs(a), abs(b)) <= 90.5:
        return [face_uv(q, v.co.z) for q, v in zip(t, f)]
    if abs(a) == 180 and b * a < 0:
        a = -a
    return [af.neck_uv_at(p, 0.985, 1) for p in (a, b, b, a)]


def _under(b, edge, above, phis, tx):
    """Bajo la mandíbula y cuello: el borde se redondea, el plano de debajo sube hacia el cuello y este baja a la gargantilla."""
    n = len(phis)
    steps = (0.0, 0.10, 0.22, 0.36, 0.50, 0.64, 0.78, 0.90, 1.0)
    rings = []
    for j, phi in enumerate(phis):
        a = abs(phi)
        J = edge[j].co.copy()
        side, back = cg.smoothstep(20, 75, a), cg.smoothstep(88, 116, a)
        zk = J.z + cg.lerp(cg.lerp(-0.0030, -0.0230, side), -0.0300, back)
        K = neck_point(phi, zk)
        flat = Vector((K.x - J.x, K.y - J.y, 0.0))
        reach = flat.length
        inward = flat.normalized() if reach > 1e-6 else Vector((0, 1, 0))
        slope = cg.lerp(cg.lerp(0.13, 0.40, side), 0.0, back)
        down = (J - above[j].co).normalized()
        c1 = J + (inward + Vector((0, 0, slope))).normalized() * (0.62 * reach) if back < 1 else J + down * 0.010
        if 0 < back < 1:
            c1 = c1.lerp(J + down * 0.010, back)
        c2 = K + Vector((0, 0, cg.lerp(0.0135, 0.0100, back)))
        col = []
        for t in steps[1:]:
            q = J * (1 - t) ** 3 + c1 * (3 * (1 - t) ** 2 * t) + c2 * (3 * (1 - t) * t * t) + K * t ** 3
            w = {}
            wk = _neck_weights(min(q.z, 1.4900))
            free = cg.smoothstep(0.10, 0.95, t) * (1 - back) + back
            for name, v in (("head", 1 - free + free * wk["head"]), ("neck", free * wk["neck"])):
                if v > 1e-4:
                    w[name] = v
            col.append((q, w, cg.lerp(1.0, 0.86, t)))
        low = choker_z(phi) - 0.0050
        for t in (0.16, 0.34, 0.54, 0.76, 1.0):
            z = cg.lerp(zk, low, t)
            q = neck_point(phi, z)
            col.append((q, _neck_weights(z), cg.lerp(0.86, af.neck_v(low), t)))
        rings.append(col)
    prev, pv = list(edge), [1.0] * n
    for r in range(len(rings[0])):
        cur = [b.vert(rings[j][r][0], rings[j][r][1]) for j in range(n)]
        cv = [rings[j][r][2] for j in range(n)]
        for j in range(n):
            m = (j + 1) % n
            pa, pb = phis[j], phis[m]
            if j == n - 1:
                pa, pb = 180.0, 180.0 - 0.01
            b.face((cur[j], cur[m], prev[m], prev[j]), c.SKIN, 1.0, uvs=[af.neck_uv_at(pa, cv[j], 1), af.neck_uv_at(pb, cv[m], 1), af.neck_uv_at(pb, pv[m], 1), af.neck_uv_at(pa, pv[j], 1)])
        prev, pv = cur, cv


# ---------------------------------------------------------------------------
# Ojos
# ---------------------------------------------------------------------------

class _Eye:
    """Un ojo: hueco en la piel con la forma del párpado, borde con grosor, globo hundido y pestañas con volumen."""

    RIM_TOP, RIM_LOW = 0.0021, 0.0008       # grosor del borde del párpado
    BOWL = 0.0030                           # lo que se hunde el globo hacia el centro

    def __init__(self, side):
        self.side = side
        self.loop = af.lid_loop()                                             # unidades del ojo, desde el lagrimal por arriba
        self.line = af.eye_to_tex(side, self.loop)                            # (x de textura, z)
        grow = af.eye_to_tex(side, af.lid_loop(grow=3.4))
        self.box = np.array(grow)
        c0 = self.line.mean(0)
        d = 0.004
        p = [self.skin(*(c0 + q)) for q in ((-d, 0), (d, 0), (0, -d), (0, d))]
        n = (p[1] - p[0]).cross(p[3] - p[2]).normalized()
        self.normal = -n if n.y > 0 else n

    @staticmethod
    def skin(tx, z):
        return skin_point(phi_at(tx, z), z)

    def near(self, tx, z):
        """¿Cae dentro del contorno del párpado, con su margen?"""
        q = self.box
        if not (q[:, 0].min() <= tx <= q[:, 0].max() and q[:, 1].min() <= z <= q[:, 1].max()):
            return False
        x1, z1 = q[:, 0], q[:, 1]
        x2, z2 = np.roll(x1, -1), np.roll(z1, -1)
        k = (z1 > z) != (z2 > z)
        return bool((k & (tx < (x2 - x1) * (z - z1) / np.where(z2 == z1, 1e-12, z2 - z1) + x1)).sum() % 2)

    def fill(self, b, V, TX, cells):
        """Cose la piel entre la rejilla y el párpado, y pone el borde y el globo."""
        head = {"head": 1.0}
        # Contorno del hueco de la rejilla.
        count = {}
        for i, j in cells:
            ring = [(i, j), (i, j + 1), (i + 1, j + 1), (i + 1, j)]
            for p, q in zip(ring, ring[1:] + ring[:1]):
                count[(p, q)] = count.get((p, q), 0) + 1
        nxt = {p: q for (p, q) in count if (q, p) not in count}
        start = next(iter(nxt))
        outer = [start]
        while nxt[outer[-1]] != start:
            outer.append(nxt[outer[-1]])
        if len(outer) != len(nxt):
            raise RuntimeError("El hueco del ojo no es un solo contorno")
        pts = [(TX[i][j], V[i][j].co.z) for i, j in outer]
        verts = [V[i][j] for i, j in outer]
        lid = [tuple(q) for q in self.line]
        rim = [b.vert(self.skin(*q), head) for q in lid]
        extra = []
        for g in (1.15, 2.3):                                                 # anillos intermedios, para que la piel siga la curva
            ring = af.eye_to_tex(self.side, af.lid_loop(grow=g))[::2]
            extra += [tuple(q) for q in ring]
        P2 = pts + lid + extra
        no, nl = len(pts), len(lid)
        edges = [(k, (k + 1) % no) for k in range(no)] + [(no + k, no + (k + 1) % nl) for k in range(nl)]
        co, _e, faces, orig, _oe, _of = delaunay_2d_cdt([Vector((x * 100, z * 100)) for x, z in P2], edges, [], 1, 1e-6)
        inner = np.array(lid)
        ids = []
        for k, q in enumerate(co):
            o = orig[k][0] if orig[k] else -1
            if 0 <= o < no:
                ids.append(verts[o])
            elif no <= o < no + nl:
                ids.append(rim[o - no])
            else:
                ids.append(b.vert(self.skin(q.x / 100, q.y / 100), head))
        for f in faces:
            m = sum((co[k] for k in f), Vector((0, 0))) / len(f) / 100
            if _inside(inner, m.x, m.y):
                continue
            b.face([ids[k] for k in f], c.SKIN, 1.0, uvs=[face_uv(co[k].x / 100, co[k].y / 100) for k in f])

        # Borde del párpado y globo: anillos hacia el centro.
        top = af.lid_top_share(self.loop)                                      # 1 en el párpado de arriba, 0 en el de abajo
        mid = af.eye_to_tex(self.side, [af.IRIS_C])[0]
        rings, uvs = [rim], [lid]
        for scale, press in ((0.995, 1.0), (0.93, 1.0), (0.80, 1.0), (0.62, 1.0), (0.42, 1.0), (0.21, 1.0)):
            row, uv = [], []
            for (x, z), t in zip(lid, top):
                q = (mid[0] + (x - mid[0]) * scale, mid[1] + (z - mid[1]) * scale)
                deep = (self.RIM_LOW + (self.RIM_TOP - self.RIM_LOW) * t) * press + self.BOWL * (1 - scale ** 2) ** 0.75
                row.append(b.vert(self.skin(*q) - self.normal * deep, head))
                uv.append(q if scale < 0.99 else (x, z))
            rings.append(row)
            uvs.append(uv)
        for (r0, u0), (r1, u1) in zip(zip(rings, uvs), zip(rings[1:], uvs[1:])):
            for k in range(nl):
                m = (k + 1) % nl
                b.face((r0[k], r0[m], r1[m], r1[k]), c.IRIS, 1.0, uvs=[face_uv(*q) for q in (u0[k], u0[m], u1[m], u1[k])])
        heart = b.vert(self.skin(*mid) - self.normal * (self.BOWL + 0.5 * (self.RIM_LOW + self.RIM_TOP)), head)
        for k in range(nl):
            m = (k + 1) % nl
            b.face((rings[-1][k], rings[-1][m], heart), c.IRIS, 1.0, uvs=[face_uv(*uvs[-1][k]), face_uv(*uvs[-1][m]), face_uv(*mid)])

    def lashes(self, b):
        """Pestaña de arriba: visera curva que sale del párpado, con pelos en el borde y mechones afilados en los extremos."""
        head = {"head": 1.0}
        lo, hi = af.lash_band()                                               # unidades del ojo: borde del párpado y borde de arriba
        side = self.side
        m = len(lo)
        out = lambda q: self._out(q)
        T = [k / (m - 1) for k in range(m)]
        grow = [0.34 + 0.26 * math.sin(math.pi * t) + 0.40 * math.exp(-((t - 0.80) / 0.16) ** 2) for t in T]     # sobresale más hacia fuera
        rows = []
        for s in (0.0, 0.28, 0.62, 1.0):                                      # de arriba (pegada a la piel) al borde libre
            row = []
            for k in range(m):
                q = hi[k] * (1 - s) + lo[k] * s
                x, z = af.eye_to_tex(side, [q])[0]
                p = self.skin(x, z)
                lift = 0.0003 + (0.0050 * s ** 1.25) * grow[k]
                row.append((b.vert(p + out(q) * lift, head), (x, z)))
            rows.append(row)
        under = []                                                            # cara de abajo: vuelve al párpado
        for k in range(m):
            x, z = af.eye_to_tex(side, [lo[k] + (0, 0.6)])[0]
            under.append((b.vert(self.skin(x, z) + out(lo[k]) * 0.0001, head), (x, z)))
        rows.append(under)
        for r0, r1 in zip(rows, rows[1:]):
            for k in range(m - 1):
                f = [r0[k], r0[k + 1], r1[k + 1], r1[k]]
                if side > 0:
                    f = f[::-1]
                b.face([q[0] for q in f], c.EYES, 1.0, uvs=[face_uv(*q[1]) for q in f])
        start = len(b.bm.faces)
        # Pelos cortos en el borde libre: casi no se ven de frente y dibujan la pestaña de perfil.
        for u, ln, lean in af.LASH_EDGE:
            t = (u - lo[0][0]) / (lo[-1][0] - lo[0][0])
            k = min(int(t * (m - 1)), m - 2)
            f = t * (m - 1) - k
            q = lo[k] * (1 - f) + lo[k + 1] * f
            x, z = af.eye_to_tex(side, [q + (0, 0.8)])[0]
            d = out(q)
            root = self.skin(x, z) + d * (0.0046 * float(np.interp(t, T, grow)))
            way = (d * 1.0 + Vector((side * lean, 0, 0.34))).normalized()
            self._hair(b, root - way * 0.0012, way, Vector((0, 0, 1)), ln, 0.00055, head, lambda v, x=x, z=z: face_uv(x, z), curl=0.35)
        # Mechones de los extremos, siempre oscuros.
        for pts, w, fixed in af.LASH_TUFTS:
            P = []
            for k, (u, v, e) in enumerate(pts):
                x, z = af.eye_to_tex(side, [(u, v)])[0]
                P.append(self.skin(x, z) + out((u, v)) * (0.0004 + e * af.UNIT))
            self._blade(b, P, w * af.UNIT, head, fixed)
        b.bm.faces.ensure_lookup_table()
        bmesh.ops.recalc_face_normals(b.bm, faces=b.bm.faces[start:])

    def _out(self, q):
        """Hacia dónde sale la pestaña en un punto: de frente en el centro y hacia fuera en el rabillo."""
        k = min(max((q[0] - 5) / 45, -0.7), 1.2)
        return (self.normal + Vector((self.side * 0.38 * k, 0.05 * k, 0.05))).normalized()

    def _blade(self, b, P, width, w, fixed, n=9):
        """Mechón afilado a lo largo de una curva, con sección de rombo."""
        path = [_quad(P, k / (n - 1)) for k in range(n)]
        rings = []
        for k in range(n - 1):
            t = k / (n - 1)
            tan = (path[min(k + 1, n - 1)] - path[max(k - 1, 0)]).normalized()
            a = tan.cross(self.normal).normalized()
            nn = a.cross(tan).normalized()
            r = width * min(0.55 + t / 0.22 * 0.45, 1.0) * (1 - t) ** 0.72
            rings.append([b.vert(path[k] + a * (r * x) + nn * (r * 0.38 * y), w) for x, y in ((1, 0), (0, 1), (-1, 0), (0, -1))])
        tip = b.vert(path[-1], w)
        uv = lambda k: af.lash_uv(self.side, k / (n - 1), fixed)
        for k in range(n - 2):
            for j in range(4):
                m = (j + 1) % 4
                f = (rings[k][j], rings[k][m], rings[k + 1][m], rings[k + 1][j])
                b.face(f, c.EYES, 1.0, uvs=[uv(k), uv(k), uv(k + 1), uv(k + 1)])
        for j in range(4):
            b.face((rings[-1][j], rings[-1][(j + 1) % 4], tip), c.EYES, 1.0, uvs=[uv(n - 2), uv(n - 2), uv(n - 1)])
        b.face(rings[0][::-1], c.EYES, 1.0, uvs=[uv(0)] * 4)

    def _hair(self, b, root, way, up, length, width, w, uv, curl=0.3, n=5):
        a = way.cross(up).normalized()
        rings = []
        for k in range(n - 1):
            t = k / (n - 1)
            p = root + way * (length * t) + up * (length * curl * t * t)
            r = width * (1 - t) ** 0.8
            rings.append([b.vert(p + a * r, w), b.vert(p + up * r * 0.8, w), b.vert(p - a * r, w), b.vert(p - up * r * 0.8, w)])
        tip = b.vert(root + way * length + up * (length * curl), w)
        for k in range(n - 2):
            for j in range(4):
                m = (j + 1) % 4
                b.face((rings[k][j], rings[k][m], rings[k + 1][m], rings[k + 1][j]), c.EYES, 1.0, uvs=[uv(0)] * 4)
        for j in range(4):
            b.face((rings[-1][j], rings[-1][(j + 1) % 4], tip), c.EYES, 1.0, uvs=[uv(0)] * 3)


def _quad(P, t):
    return P[0] * (1 - t) ** 2 + P[1] * (2 * t * (1 - t)) + P[2] * t * t


def _inside(loop, x, z):
    x1, z1 = loop[:, 0], loop[:, 1]
    x2, z2 = np.roll(x1, -1), np.roll(z1, -1)
    k = (z1 > z) != (z2 > z)
    return bool((k & (x < (x2 - x1) * (z - z1) / np.where(z2 == z1, 1e-12, z2 - z1) + x1)).sum() % 2)


# ---------------------------------------------------------------------------
# Orejas
# ---------------------------------------------------------------------------

# Contorno en su plano, en centímetros: (hacia atrás, hacia arriba), desde el arranque del hélix y por detrás hasta el lóbulo.
EAR_OUTLINE = [(-0.95, 1.30), (-0.72, 2.20), (-0.10, 2.85), (0.70, 2.92), (1.32, 2.42), (1.62, 1.60), (1.60, 0.70), (1.36, -0.15), (1.00, -0.95), (0.62, -1.72), (0.22, -2.42), (-0.24, -2.86),
               (-0.68, -2.82), (-0.95, -2.30), (-1.04, -1.50), (-1.06, -0.55), (-1.04, 0.40)]
EAR_ORIGIN = Vector((0.0800, 0.0245, 1.5060))
EAR_SIZE = 0.0094         # metros por centímetro del dibujo
EAR_TILT = 11.0           # grados que se inclina hacia atrás
EAR_OPEN = 27.0           # grados que se separa de la cabeza


def ear_relief(u, v):
    """Altura del relieve (cm) en el plano de la oreja: hélix, antihélix, concha, trago y lóbulo. (u, v) en cm."""
    ridge = lambda pts, w, h: h * math.exp(-(_near(pts, u, v) / w) ** 2)
    h = 0.0
    h += ridge(EAR_HELIX, 0.24, 0.34)
    h += ridge(EAR_ANTI, 0.30, 0.20)
    h -= 0.36 * math.exp(-((u + 0.12) / 0.52) ** 2 - ((v + 0.20) / 0.78) ** 2)
    h -= 0.22 * math.exp(-((u - 0.15) / 0.55) ** 2 - ((v - 1.55) / 0.62) ** 2)
    h += 0.24 * math.exp(-((u + 0.86) / 0.24) ** 2 - ((v + 0.42) / 0.36) ** 2)
    h += 0.14 * math.exp(-((u + 0.25) / 0.48) ** 2 - ((v + 2.10) / 0.55) ** 2)
    return h


EAR_HELIX = [(-0.55, 0.75), (-0.78, 1.45), (-0.50, 2.25), (0.05, 2.62), (0.68, 2.62), (1.14, 2.20), (1.36, 1.52), (1.34, 0.72), (1.12, -0.10), (0.80, -0.85)]
EAR_ANTI = [(0.10, 1.95), (0.52, 1.30), (0.66, 0.60), (0.56, -0.15), (0.28, -0.90), (-0.22, -1.25)]


def _near(pts, u, v):
    """Distancia a una línea quebrada."""
    p = np.array(pts, float)
    a, d = p[:-1], p[1:] - p[:-1]
    q = np.array((u, v)) - a
    t = np.clip((q * d).sum(1) / (d * d).sum(1), 0, 1)
    return float(np.sqrt(((q - d * t[:, None]) ** 2).sum(1)).min())


def _ear(b, sx, w):
    """Oreja: lámina con relieve, canto redondeado y cara de atrás; UV en su recorte de la textura."""
    t, o = math.radians(EAR_TILT), math.radians(EAR_OPEN)
    back = Vector((sx * math.sin(o), math.cos(o), 0.0))
    out = Vector((sx * math.cos(o), -math.sin(o), 0.10)).normalized()
    up = Vector((0, 0, 1)) * math.cos(t) + back * math.sin(t)
    back = back * math.cos(t) - Vector((0, 0, 1)) * math.sin(t)
    up = (up - out * up.dot(out)).normalized()
    back = (back - out * back.dot(out)).normalized()
    O = Vector((EAR_ORIGIN.x * sx, EAR_ORIGIN.y, EAR_ORIGIN.z))
    import paint as pt
    line = pt.spline(EAR_OUTLINE, 5, closed=True)
    seg = len(line)
    mid = np.array((0.12, 0.10))

    def place(u, v, h):
        """La parte de delante se hunde en la cabeza: ahí la oreja nace de la mejilla."""
        sink = cg.smoothstep(-0.45, -1.10, u)
        return O + (back * u + up * v + out * (h + 0.42 - 0.95 * sink)) * EAR_SIZE

    uv = lambda u, v: af.ear_uv(sx, u, v)
    prof = [0.0, 0.16, 0.32, 0.47, 0.60, 0.71, 0.80, 0.88, 0.94, 0.98]
    rings = []
    for s in prof[1:]:
        rings.append([(q[0], q[1], ear_relief(*q)) for q in (mid + (line[k] - mid) * s for k in range(seg))])
    rim = [(line[k][0], line[k][1], 0.10) for k in range(seg)]
    rear = [[(*(mid + (line[k] - mid) * s), h) for k in range(seg)] for s, h in ((0.97, -0.12), (0.80, -0.36), (0.50, -0.60))]
    sheets = rings + [rim] + rear
    verts = [[b.vert(place(*q), w) for q in r] for r in sheets]
    heart = b.vert(place(mid[0], mid[1], ear_relief(*mid)), w)
    face = lambda f, q: b.face(f, c.SKIN, 1.0, uvs=q)
    for k in range(seg):
        m = (k + 1) % seg
        face((verts[0][k], verts[0][m], heart), [uv(*rings[0][k][:2]), uv(*rings[0][m][:2]), uv(*mid)])
        for r in range(len(verts) - 1):
            a, d = sheets[r], sheets[r + 1]
            if r < len(rings):
                q = [uv(*d[k][:2]), uv(*d[m][:2]), uv(*a[m][:2]), uv(*a[k][:2])]
            else:
                q = [af.neck_uv_at(100 * sx, 0.985, 1)] * 4
            face((verts[r + 1][k], verts[r + 1][m], verts[r][m], verts[r][k]), q)
    tail = b.vert(place(mid[0], mid[1], -0.70), w)
    for k in range(seg):
        face((verts[-1][(k + 1) % seg], verts[-1][k], tail), [af.neck_uv_at(100 * sx, 0.985, 1)] * 3)
