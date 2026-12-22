"""Traje de Alba, "Rosa de Brasa": corsé y vestido negro ciruela, capelina de pétalos sobre los hombros, gargantilla con
gema, falda de pétalos solapados que se encienden hacia el bajo, capa de cinco puntas, guantes con brazal y botas altas.

Cada prenda es una superficie continua con su revés, su grosor y un ribete que sigue el borde, y lleva UV en su recorte de
la textura del cuerpo (`alba_cloth_paint.py`). Usa los huesos y las funciones de peso de siempre (`outfit.skirt_weights`,
`outfit.cape_weights`, `body.*_weights`), así las animaciones y el movimiento secundario no cambian.
"""

import math

import bmesh
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree

import alba_cloth_paint as cp
import alba_hands
import alba_face as af
import body as bd
import cage as cg
import common as c
import outfit as of
from alba_head import curve
from alba_rose import SMALL, leaf, rose
from shapes import ellipsoid

FRONT = math.radians(270)
uv = cp.ATLAS.uv


# ---------------------------------------------------------------------------
# Herramientas de costura
# ---------------------------------------------------------------------------

def grid_normals(P, closed=False):
    """Normales por vértice de una rejilla (filas, columnas, 3)."""
    du = (np.roll(P, -1, 1) - np.roll(P, 1, 1)) if closed else np.gradient(P, axis=1)
    dv = np.gradient(P, axis=0)
    n = np.cross(du, dv)
    ln = np.linalg.norm(n, axis=2, keepdims=True)
    return n / np.maximum(ln, 1e-12)


def sheet(b, P, wf, uvf, region, tone=None, closed=False, out=None, back=None, edge=None):
    """Tela sobre una rejilla de puntos. `uvf(i, j)`: UV del vértice (j puede llegar a `columnas` si es cerrada);
    `out`: dirección de fuera (función del punto); `back` = (grosor, uvf, región, tono) añade el revés y el canto."""
    P = np.asarray(P, float)
    rows, cols = P.shape[:2]
    N = grid_normals(P, closed)
    if out is not None:
        ref = np.array([[tuple(out(Vector(P[i, j]))) for j in range(cols)] for i in range(rows)])
        if (N * ref).sum() < 0:
            N, flip = -N, True
        else:
            flip = False
    else:
        flip = False
    tone = tone or (lambda i, j: 1.0)
    front = [[b.vert(P[i, j], wf(Vector(P[i, j]))) for j in range(cols)] for i in range(rows)]

    def faces(V, uvs, reg, tn, rev):
        for i in range(rows - 1):
            for j in range(cols if closed else cols - 1):
                k = (j + 1) % cols
                ids = [(i, j, j), (i, k, j + 1), (i + 1, k, j + 1), (i + 1, j, j)]
                if rev:
                    ids = ids[::-1]
                b.face([V[q][m] for q, m, _ in ids], reg(i, j) if callable(reg) else reg, tn(i, j), uvs=[uvs(q, w) for q, _m, w in ids])

    faces(front, uvf, region, tone, flip)
    if back is not None:
        thick, uvb, regb, toneb = back
        Q = P - N * thick
        rear = [[b.vert(Q[i, j], wf(Vector(P[i, j]))) for j in range(cols)] for i in range(rows)]
        tb = toneb if callable(toneb) else (lambda i, j: toneb)
        faces(rear, uvb, regb, tb, not flip)
        # Canto: une los dos lados por el borde.
        loops = []
        if closed:
            loops = [[(0, j) for j in range(cols)], [(rows - 1, j) for j in range(cols)]]
        else:
            loops = [[(0, j) for j in range(cols)] + [(i, cols - 1) for i in range(1, rows)] + [(rows - 1, j) for j in range(cols - 2, -1, -1)] + [(i, 0) for i in range(rows - 2, 0, -1)]]
        g = uv("gold", 0.3, 0.5)
        for n_l, loop in enumerate(loops):
            for (i0, j0), (i1, j1) in zip(loop, loop[1:] + loop[:1]):
                vs = [front[i0][j0], front[i1][j1], rear[i1][j1], rear[i0][j0]]
                fwd = (not flip) if (not closed or n_l == 1) else flip
                b.face(vs[::-1] if fwd else vs, c.ACCENT if edge is None else edge, 0.9, uvs=[g] * 4)
    return front, N if not flip else N


def cord(b, pts, radius, wf, sides=4, closed=False, region=c.ACCENT, chart="gold", tile=0.12, tone=1.0, flat=1.0, hint=None, a_range=(0.0, 1.0)):
    """Cordón a lo largo de una línea, con marcos de giro mínimo (sin codos ni vueltas). `radius`: número o función de t."""
    P = [Vector(q) for q in pts]
    n = len(P)
    tans = []
    for i in range(n):
        a, d = (P[i - 1], P[(i + 1) % n]) if closed or 0 < i < n - 1 else ((P[0], P[1]) if i == 0 else (P[-2], P[-1]))
        tans.append((d - a).normalized())
    h = Vector(hint) if hint is not None else (Vector((0, 0, 1)) if abs(tans[0].z) < 0.9 else Vector((0, 1, 0)))
    x = (h - tans[0] * h.dot(tans[0])).normalized()
    frames = [x]
    for i in range(1, n):
        q = frames[-1].copy()
        q.rotate(tans[i - 1].rotation_difference(tans[i]))
        frames.append((q - tans[i] * q.dot(tans[i])).normalized())
    if hint is not None:
        frames = [(Vector(hint) - t * Vector(hint).dot(t)).normalized() for t in tans]
    length, acc = [0.0], 0.0
    for p, q in zip(P, P[1:]):
        acc += (q - p).length
        length.append(acc)
    rings = []
    for i, p in enumerate(P):
        y = tans[i].cross(frames[i])
        r = radius(length[i] / max(acc, 1e-9)) if callable(radius) else radius
        w = wf(p)
        rings.append([b.vert(p + frames[i] * (math.cos(2 * math.pi * k / sides) * r * flat) + y * (math.sin(2 * math.pi * k / sides) * r), w) for k in range(sides)])
    span = n if closed else n - 1
    a0, a1 = a_range
    if closed:
        # Cierra sin torsión: empareja el último anillo con el giro del primero.
        best = min(range(sides), key=lambda o: sum((rings[-1][k].co - rings[0][(k + o) % sides].co).length for k in range(sides)))
    for i in range(span):
        r0, r1 = rings[i], rings[(i + 1) % n]
        off = best if closed and i == n - 1 else 0
        v0, v1 = (length[i] / tile) % 1.0, 0.0
        v1 = v0 + (P[(i + 1) % n] - p_i(P, i)).length / tile
        if v1 > 1.0:
            v0, v1 = v0 - (v1 - 1.0), 1.0
        for k in range(sides):
            m = (k + 1) % sides
            ua, ub = abs(2 * k / sides - 1), abs(2 * (k + 1) / sides - 1)
            b.face((r0[k], r0[m], r1[(m + off) % sides], r1[(k + off) % sides]), region, tone,
                   uvs=[uv(chart, cg.lerp(a0, a1, ua), max(v0, 0)), uv(chart, cg.lerp(a0, a1, ub), max(v0, 0)), uv(chart, cg.lerp(a0, a1, ub), v1), uv(chart, cg.lerp(a0, a1, ua), v1)])
    if not closed:
        for r, rev in ((rings[0], True), (rings[-1], False)):
            b.face(list(reversed(r)) if rev else r, region, tone, uvs=[uv(chart, 0.5, 0.5)] * sides)


def p_i(P, i):
    return P[i]


def dome(b, center, radii, frame, weights, chart="gem", region=c.BLADE, rings=5, segs=14):
    """Gema en cabujón: casquete liso con UV plana en su recorte."""
    ax, ay, az = frame
    o = Vector(center)
    prev = None
    for i in range(rings + 1):
        el = 0.5 * math.pi * i / rings
        r, h = math.cos(el), math.sin(el)
        if i == rings:
            top = b.vert(o + az * radii[2], weights)
            for k in range(segs):
                b.face((prev[k], prev[(k + 1) % segs], top), region, 1.0, uvs=[UVd(prev[k]), UVd(prev[(k + 1) % segs]), uv(chart, 0.5, 0.5)])
            break
        row = [b.vert(o + ax * (math.cos(2 * math.pi * k / segs) * r * radii[0]) + ay * (math.sin(2 * math.pi * k / segs) * r * radii[1]) + az * (h * radii[2]), weights) for k in range(segs)]
        UVd = lambda v: uv(chart, 0.5 + 0.47 * (v.co - o).dot(ax) / radii[0], 0.5 + 0.47 * (v.co - o).dot(ay) / radii[1])
        if prev:
            for k in range(segs):
                q = (prev[k], prev[(k + 1) % segs], row[(k + 1) % segs], row[k])
                b.face(q, region, 1.0, uvs=[UVd(v) for v in q])
        prev = row


def finish(b, name):
    bmesh.ops.recalc_face_normals(b.bm, faces=b.bm.faces)
    return b.to_object(name)


# ---------------------------------------------------------------------------
# Superficies del cuerpo
# ---------------------------------------------------------------------------

class Torso:
    """Tronco como superficie suave: phi en grados (0 delante, 90 su izquierda, 180 espalda) y altura."""

    def __init__(self, p):
        rows = np.array([list(r) for r in p["torso"]], float)
        self.t = [np.stack([rows[:, 0], rows[:, k]], axis=1) for k in range(1, 6)]

    def section(self, z):
        return tuple(float(curve(t, z)) for t in self.t)

    def point(self, phi, z, off=0.0):
        rx, rf, rb, yc, e = self.section(z)
        a = math.radians(phi)
        s, k = math.sin(a), math.cos(a)
        x = math.copysign(abs(s) ** (2 / e), s) * (rx + off)
        y = -math.copysign(abs(k) ** (2 / e), k) * ((rf if k > 0 else rb) + off)
        return Vector((x, yc + y, z))


class Fitted(Torso):
    """Tronco medido sobre la malla del cuerpo (rayos desde fuera): la prenda queda a ras, sin huecos."""

    def __init__(self, p, skin, z0, z1, nz=24, na=72):
        super().__init__(p)
        self.zs = np.linspace(z0, z1, nz)
        self.na = na
        R = np.zeros((nz, na))
        for i, z in enumerate(self.zs):
            for j in range(na):
                a = 2 * math.pi * j / na
                d = Vector((math.sin(a), -math.cos(a), 0.0))
                hit = skin.bvh.ray_cast(d * 0.205 + Vector((0, 0, z)), -d)
                R[i, j] = d.dot(hit[0]) if hit[0] is not None else self.point(math.degrees(a), z).length
        for _ in range(2):
            R = (np.roll(R, 1, 1) + R * 2 + np.roll(R, -1, 1)) / 4
        self.R = R

    def point(self, phi, z, off=0.0):
        if not hasattr(self, "R"):
            return super().point(phi, z, off)
        x = (phi % 360) / 360 * self.na
        j, t = int(x) % self.na, x - int(x)
        col = self.R[:, j] * (1 - t) + self.R[:, (j + 1) % self.na] * t
        r = float(np.interp(z, self.zs, col)) + off
        a = math.radians(phi)
        return Vector((math.sin(a) * r, -math.cos(a) * r, z))


class Skin:
    """Consulta del cuerpo ya construido: punto más cercano y pesos, para que la tela se apoye y se mueva con él."""

    def __init__(self, obj):
        me = obj.data
        self.bvh = BVHTree.FromPolygons([v.co.copy() for v in me.vertices], [tuple(p.vertices) for p in me.polygons])
        self.kd = KDTree(len(me.vertices))
        for v in me.vertices:
            self.kd.insert(v.co, v.index)
        self.kd.balance()
        names = {g.index: g.name for g in obj.vertex_groups}
        self.w = [{names[g.group]: g.weight for g in v.groups if g.weight > 1e-4} for v in me.vertices]

    def outside(self, q, clear):
        loc, n, _i, _d = self.bvh.find_nearest(q)
        d = (q - loc).dot(n)
        return loc + n * clear if d < clear else q

    def weights(self, q, k=6):
        out, total = {}, 0.0
        for _co, i, d in self.kd.find_n(q, k):
            f = 1.0 / (d + 0.004) ** 2
            total += f
            for n, w in self.w[i].items():
                out[n] = out.get(n, 0.0) + w * f
        return {n: w / total for n, w in out.items()}


class Guard:
    """Aparta el pelo de la ropa: mira cada punto desde fuera (delante, detrás y arriba) y lo saca hasta la holgura."""

    def __init__(self, objects):
        verts, faces, self.weights = [], [], []
        for o in objects:
            k = len(verts)
            names = [g.name for g in o.vertex_groups]
            verts += [v.co.copy() for v in o.data.vertices]
            self.weights += [{names[g.group]: g.weight for g in v.groups if g.weight > 1e-3} for v in o.data.vertices]
            faces += [tuple(i + k for i in q.vertices) for q in o.data.polygons]
        self.verts, self.faces = verts, faces
        self.bvh = BVHTree.FromPolygons(verts, faces)

    def under(self, p):
        """Distancia a la tela más cercana y sus pesos en ese punto: el pelo apoyado en ella se mueve con ella."""
        hit, _n, i, d = self.bvh.find_nearest(p)
        out, total = {}, 0.0
        for j in self.faces[i]:
            k = 1.0 / ((self.verts[j] - hit).length + 1e-4)
            total += k
            for name, w in self.weights[j].items():
                out[name] = out.get(name, 0.0) + w * k
        return d, {n: w / total for n, w in out.items()}

    def _need(self, p, clear, d, depth):
        """Desplazamiento que saca un punto de la ropa en la dirección `d` (o cero)."""
        hit, n, _i, _d = self.bvh.ray_cast(p + d * 0.45, -d)
        if hit is None:
            return Vector()
        n = -n if n.dot(d) < 0 else n
        gap = (p - hit).dot(d)
        if not -depth < gap < clear:
            return Vector()
        # Mitad en la dirección de la mirada y mitad en la normal de la tela: resbala en vez de atravesar.
        m = (d + n).normalized()
        return m * ((clear - gap) * d.dot(m))

    def push(self, pts, clear=0.010, behind=False):
        """Puntos de un mechón, de la raíz a la punta. Los de atrás (`behind`) salen hacia atrás, los del pecho hacia delante y los
        cortos que rozan el hombro, hacia arriba; hacia la punta el empuje se conserva, como pelo que cuelga."""
        low = [p for p in pts if p.z < 1.400]
        if not low:
            return pts
        if behind:
            d, depth = Vector((0, 1, 0)), 0.150
        elif min(p.z for p in low) > 1.300:
            d, depth = Vector((0, 0, 1)), 0.060
        else:
            d, depth = Vector((0, -1, 0)), 0.110
        moves = [self._need(p, clear, d, depth) if p.z < 1.405 else Vector() for p in pts]
        if not any(m.length > 0 for m in moves):
            return pts
        s = np.concatenate([[0.0], np.cumsum([(b_ - a).length for a, b_ in zip(pts, pts[1:])])])
        size = np.array([m.length for m in moves])
        M = np.array([tuple(m) for m in moves])
        out = []
        for i in range(len(pts)):
            gap = s[i] - s
            w = np.exp(-(gap / np.where(gap > 0, 0.260, 0.070)) ** 2)
            top = float((w * size).max())
            v = (M * w[:, None]).sum(0)
            ln = float(np.linalg.norm(v))
            out.append(Vector(v / ln * top) if ln > 1e-9 else Vector())
        return [p + m * cg.smoothstep(1.445, 1.395, p.z) for p, m in zip(pts, out)]


def drape(skin, P, clear, rounds=30, closed=True, pin_rows=1):
    """Relaja una rejilla de tela y la mantiene a `clear(fila)` del cuerpo."""
    P = np.array(P, float)
    rows, cols = P.shape[:2]
    for it in range(rounds):
        A = P.copy()
        L, R = np.roll(P, 1, 1), np.roll(P, -1, 1)
        if not closed:
            L[:, 0], R[:, -1] = P[:, 0], P[:, -1]
        up, dn = np.vstack([P[:1], P[:-1]]), np.vstack([P[1:], P[-1:]])
        A[1:-1] = (L + R + up + dn)[1:-1] / 4
        A[-1] = P[-1] * 0.5 + (L[-1] + R[-1]) * 0.25
        A[:pin_rows] = P[:pin_rows]
        P = P * 0.35 + A * 0.65
        for i in range(pin_rows, rows):
            k = clear(i / (rows - 1))
            for j in range(cols):
                P[i, j] = tuple(skin.outside(Vector(P[i, j]), k))
    return P


def table_curve(rows, phi, closed=True):
    """Curva 3D por ángulo a partir de una tabla de medio lado [(phi, x, y, z)], simétrica en X."""
    t = np.array(rows, float)
    a = abs((phi + 180) % 360 - 180)
    q = [float(np.interp(a, t[:, 0], t[:, k])) for k in (1, 2, 3)]
    # Suaviza la tabla (media de tres muestras) para que no se noten los tramos.
    for d in (-7.0, 7.0):
        aa = abs(a + d)
        aa = 360 - aa if aa > 180 else aa
        s = -1 if a + d < 0 or a + d > 180 else 1
        r = [float(np.interp(aa, t[:, 0], t[:, k])) for k in (1, 2, 3)]
        q = [q[0] + r[0] * s, q[1] + r[1], q[2] + r[2]]
    sx = 1 if (phi + 180) % 360 - 180 >= 0 else -1
    return Vector((q[0] / 3 * sx, q[1] / 3, q[2] / 3))


# ---------------------------------------------------------------------------
# Cuerpo base: proporciones propias, UV y zonas
# ---------------------------------------------------------------------------

BOOT_TOP_Z = 0.606
LEG = [(0.112, 0.0725, 0.0735, 0.0790), (0.190, 0.0670, 0.0700, 0.0710), (0.270, 0.0600, 0.0615, 0.0595), (0.335, 0.0542, 0.0535, 0.0512), (0.374, 0.0502, 0.0495, 0.0470),
       (0.404, 0.0482, 0.0500, 0.0452), (0.434, 0.0470, 0.0474, 0.0470), (0.470, 0.0474, 0.0444, 0.0520), (0.515, 0.0480, 0.0428, 0.0552), (0.560, 0.0470, 0.0414, 0.0542), (0.610, 0.0438, 0.0394, 0.0488),
       (0.665, 0.0398, 0.0370, 0.0422), (0.715, 0.0364, 0.0350, 0.0372), (0.755, 0.0344, 0.0340, 0.0346), (0.790, 0.0338, 0.0340, 0.0345)]


def params(p):
    """Parámetros del cuerpo con la pierna más torneada y la mano más fina (las articulaciones no cambian)."""
    q = dict(p)
    q["leg"] = LEG[:5] + LEG[5:8]          # por debajo ya es la bota
    q["foot"] = None
    q["arm"] = alba_hands.arm_table(p["arm"])
    return q


def base_body(p):
    """Cuerpo sin pies ni pantorrillas (van dentro de las botas)."""
    q = params(p)
    b = c.Builder()
    loops, _neck = bd.build_torso(b, q)
    joints = {}
    for sx in (1, -1):
        bd.build_arm(b, q, sx, loops[("arm", sx)])
        joints[sx] = alba_hands.build(b, q, sx)
        bd.build_leg(b, q, sx, loops[("leg", sx)])
    bmesh.ops.recalc_face_normals(b.bm, faces=b.bm.faces)
    obj = b.to_object("body")
    c.subdivide(obj, 1)
    # Lo que queda dentro de la bota no hace falta (y su tapa va con el pie: asomaría al doblar la rodilla).
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    hidden = [f for f in bm.faces if max(v.co.z for v in f.verts) < BOOT_TOP_Z - 0.050]
    bmesh.ops.delete(bm, geom=hidden, context="FACES")
    bm.to_mesh(obj.data)
    bm.free()
    return obj, joints


NECKLINE = 1.306          # por encima, piel (cuello y clavículas); la capelina tapa el borde
GLOVE_FROM = 0.196        # distancia desde el hombro a la que empieza el guante


def _arm_uv(p, sx, q):
    pts = bd.arm_points(p, sx)
    s = _arm_s(p, sx, q)
    center, _ = cg.polyline_point(pts, s)
    _d, ax, ay = bd._arm_frame(pts, s, sx)
    out = -ay if sx > 0 else ay
    r = q - center
    return math.atan2(r.dot(ax), r.dot(out)), s          # 0 = lado de fuera, + hacia delante


def _arm_s(p, sx, q):
    pts = bd.arm_points(p, sx)
    d1, d2 = (pts[1] - pts[0]), (pts[2] - pts[1])
    s1 = (q - pts[0]).dot(d1.normalized())
    s2 = d1.length + (q - pts[1]).dot(d2.normalized())
    k = cg.smoothstep(d1.length - 0.02, d1.length + 0.02, (s1 + s2) / 2)
    return s1 * (1 - k) + s2 * k


ARM_S = (0.140, 0.500)
THIGH_Z = (0.540, 0.800)
TORSO_Z = (0.980, 1.340)


def dress_body(obj, p):
    """Zonas y UV del cuerpo: piel arriba, vestido, medias, brazos y guantes. Devuelve los índices de las caras de piel."""
    me = obj.data
    regions = c.face_values(obj, c.REGION_ATTRIBUTE)
    layer = me.uv_layers.active or me.uv_layers.new(name=c.UV_NAME)
    skin = []
    hand = {sx: bd.hand_frame(p, sx) for sx in (1, -1)}
    s_hand = 0.497
    wrap = lambda a: (a + math.pi) % (2 * math.pi) - math.pi
    for poly in me.polygons:
        q = poly.center
        sx = 1 if q.x > 0 else -1
        s = _arm_s(p, sx, q)
        co = [me.vertices[i].co for i in poly.vertices]
        if q.z > 0.80 and abs(q.x) > (0.150 if q.z > 1.22 else 0.17) and s > 0.035:
            if s > s_hand - 0.004 or regions[poly.index] == c.SKIN and s > s_hand - 0.03 and abs((q - bd.arm_points(p, sx)[2]).length) > 0.02 and s > s_hand - 0.008:
                # Mano: proyección en el plano de la palma, dorso y palma por separado.
                d, front, palm, kn = hand[sx]
                top = poly.normal.dot(palm) < 0
                regions[poly.index] = c.EYES
                for li, v in zip(poly.loop_indices, co):
                    r = v - kn
                    a = 0.5 * min(max((r.dot(front) + 0.060) / 0.120, 0.01), 0.99) + (0.0 if top else 0.5)
                    layer.data[li].uv = uv("hand", a, (r.dot(d) + 0.100) / 0.190)
                continue
            ac, _s = _arm_uv(p, sx, q)
            regions[poly.index] = c.SKIN if s < GLOVE_FROM else c.EYES
            for li, v in zip(poly.loop_indices, co):
                a, sv = _arm_uv(p, sx, v)
                a = ac + wrap(a - ac)
                layer.data[li].uv = uv("arm", 0.5 + a / (2 * math.pi) * 0.94, (sv - ARM_S[0]) / (ARM_S[1] - ARM_S[0]))
            continue
        if q.z > 0.79:
            if q.z > NECKLINE:
                regions[poly.index] = c.SKIN
                skin.append(poly.index)
                pc = math.atan2(q.x, -(q.y - 0.010))
                for li, v in zip(poly.loop_indices, co):
                    a = pc + wrap(math.atan2(v.x, -(v.y - 0.010)) - pc) if math.hypot(v.x, v.y - 0.010) > 1e-5 else pc
                    layer.data[li].uv = af.neck_uv(math.degrees(a), v.z, 1 if q.z > af.NECK_CUT else 0)
                continue
            regions[poly.index] = c.OUTFIT if q.z > 1.0 else c.PANTS
            for li, v in zip(poly.loop_indices, co):
                phi = abs(math.degrees(math.atan2(v.x, -(v.y - 0.002))))
                layer.data[li].uv = uv("torso", phi / 180.0, (v.z - TORSO_Z[0]) / (TORSO_Z[1] - TORSO_Z[0]))
            continue
        regions[poly.index] = c.PANTS
        cx, cy = 0.090 * sx, 0.0
        ac = math.atan2((q.x - cx) * sx, -(q.y - cy))
        for li, v in zip(poly.loop_indices, co):
            a = ac + wrap(math.atan2((v.x - cx) * sx, -(v.y - cy)) - ac)
            layer.data[li].uv = uv("thigh", 0.5 + a / (2 * math.pi) * 0.94, (v.z - THIGH_Z[0]) / (THIGH_Z[1] - THIGH_Z[0]))
    me.attributes[c.REGION_ATTRIBUTE].data.foreach_set("value", regions)
    return skin


# ---------------------------------------------------------------------------
# Gargantilla
# ---------------------------------------------------------------------------

def choker(p, skin):
    b = c.Builder()
    T = Fitted(p, skin, 1.388, 1.432, nz=16, na=48)
    wz = lambda q: {"neck": 0.92, "head": 0.08}
    cols = 48
    z0 = lambda phi: 1.4065 + 0.0100 * (1 - math.cos(math.radians(phi))) / 2            # sube hacia la nuca
    prof = [(-0.0064, -0.0060), (-0.0060, 0.0022), (0.0, 0.0030), (0.0060, 0.0022), (0.0064, -0.0060)]
    P = [[T.point(360 * j / cols, z0(360 * j / cols) + dz, off) for j in range(cols)] for dz, off in prof]
    sheet(b, P, wz, lambda i, j: uv("leather", 0.5, 0.10 + 0.20 * i), c.BOOTS, closed=True, out=lambda q: Vector((q.x, q.y - 0.011, 0)))
    f = T.point(0, 1.4045, 0.0030)
    n = Vector((0, -1, -0.10)).normalized()
    # Aro y gema redonda.
    cord(b, [f + Vector((math.cos(a) * 0.0028, -0.0030 - 0.0022 * (1 - math.sin(a)) * 0.5, -0.0060 + math.sin(a) * 0.0034)) for a in (2 * math.pi * k / 12 for k in range(12))], 0.0008, wz, sides=4, closed=True)
    g = f + Vector((0, -0.0058, -0.0168))
    ellipsoid_uv(b, g, 0.0074, wz(g), "gem", depth=0.70)
    cord(b, [g + Vector((math.cos(a) * 0.0036, math.sin(a) * 0.0036, 0.0066)) for a in (2 * math.pi * k / 10 for k in range(10))], 0.0011, wz, sides=4, closed=True)
    return finish(b, "choker")


def ellipsoid_uv(b, center, r, weights, chart, region=c.BLADE, rings=8, segs=14, stretch=1.0, depth=1.0):
    """Bola con UV vista de frente (la cara de atrás repite la de delante)."""
    o = Vector(center)
    rows = []
    for i in range(1, rings):
        el = math.pi * i / rings - math.pi / 2
        rows.append([b.vert(o + Vector((math.cos(el) * math.cos(2 * math.pi * k / segs) * r, math.cos(el) * math.sin(2 * math.pi * k / segs) * r * depth, math.sin(el) * r * stretch)), weights) for k in range(segs)])
    lo, hi = b.vert(o - Vector((0, 0, r * stretch)), weights), b.vert(o + Vector((0, 0, r * stretch)), weights)
    U = lambda v: uv(chart, 0.5 + 0.46 * (v.co.x - o.x) / r, 0.5 + 0.46 * (v.co.z - o.z) / (r * stretch))
    for k in range(segs):
        m = (k + 1) % segs
        for f in ((lo, rows[0][m], rows[0][k]), (rows[-1][k], rows[-1][m], hi)):
            b.face(f, region, 1.0, uvs=[U(v) for v in f])
        for r0, r1 in zip(rows, rows[1:]):
            f = (r0[k], r0[m], r1[m], r1[k])
            b.face(f, region, 1.0, uvs=[U(v) for v in f])


# ---------------------------------------------------------------------------
# Capelina de pétalos
# ---------------------------------------------------------------------------

CAP_INNER = [(0, 0.0, -0.0615, 1.3215), (22, 0.044, -0.0605, 1.3230), (45, 0.086, -0.0505, 1.3330), (68, 0.121, -0.0290, 1.3490), (90, 0.1360, 0.0060, 1.3580), (112, 0.121, 0.0400, 1.3600),
             (135, 0.088, 0.0610, 1.3560), (158, 0.046, 0.0700, 1.3520), (180, 0.0, 0.0730, 1.3500)]
CAP_HEM = [(0, 0.0, -0.1290, 1.2060), (20, 0.066, -0.1270, 1.2050), (40, 0.138, -0.1130, 1.2120), (56, 0.206, -0.0830, 1.2360), (72, 0.258, -0.0450, 1.2560), (90, 0.2790, 0.0060, 1.2660), (108, 0.258, 0.0580, 1.2600),
           (124, 0.210, 0.0980, 1.2480), (142, 0.144, 0.1260, 1.2290), (160, 0.072, 0.1400, 1.2200), (180, 0.0, 0.1440, 1.2170)]


def _lobe(s, tip=0.10):
    """Borde de pétalo: 0 en las uniones, 1 en el centro con una punta suave. s de -1 a 1."""
    s = min(abs(s), 1.0)
    return (1 - s ** 2.6) ** 0.62 * (1 - tip) + tip * math.exp(-(s / 0.20) ** 2)


def _scallop(s):
    """Onda de pétalo para bordes continuos: valle en pico y centro redondo con una punta suave."""
    s = min(abs(s), 1.0)
    return math.cos(math.pi * s / 2) ** 0.80 * 0.93 + 0.07 * math.exp(-(s / 0.20) ** 2)


def capelet(p, skin):
    """Dos vueltas de pétalos que nacen del escote, se apoyan en los hombros y caen hasta medio pecho."""
    cols, rows = 130, 12
    base = []
    for i in range(rows):
        v = i / (rows - 1)
        row = []
        for j in range(cols):
            phi = 360 * j / cols
            a, z = table_curve(CAP_INNER, phi), table_curve(CAP_HEM, phi)
            mid = (a + z) / 2
            side = abs(math.sin(math.radians(phi))) ** 1.5
            mid += Vector((0.020 * math.copysign(side, z.x) if side > 1e-6 else 0.0, 0.0, 0.034 * side + 0.012))
            row.append((a * (1 - v) ** 2 + mid * 2 * v * (1 - v) + z * v * v))
        base.append(row)
    G = drape(skin, base, lambda v: 0.0035 + 0.0085 * v ** 0.8, rounds=26)
    N = grid_normals(G, True)
    ref = np.array([[tuple(Vector((q[0], q[1] - 0.005, 0.12))) for q in r] for r in G])
    if (N * ref).sum() < 0:
        N = -N

    def at(fi, j, off):
        """Punto a una fila fraccionaria y a `off` de la tela base."""
        fi = min(max(fi, 0.0), rows - 1.0)
        i = min(int(fi), rows - 2)
        t = fi - i
        n = N[i, j] * (1 - t) + N[i + 1, j] * t
        return G[i, j] * (1 - t) + G[i + 1, j] * t + n / np.linalg.norm(n) * off

    b = c.Builder()
    cache = {}

    def wf(q):
        key = (round(q.x, 5), round(q.y, 5), round(q.z, 5))
        if key not in cache:
            w = skin.weights(q, 8)
            # Los hombros mandan menos que en la piel: la tela resbala un poco.
            k = {}
            for n, v in w.items():
                if n.startswith("upperarm"):
                    k[n] = k.get(n, 0) + v * 0.72
                    m = n.replace("upperarm", "clavicle")
                    k[m] = k.get(m, 0) + v * 0.28
                elif n in ("neck", "spine_02"):
                    k["spine_03"] = k.get("spine_03", 0) + v
                else:
                    k[n] = k.get(n, 0) + v
            cache[key] = k
        return cache[key]

    def settle(P, rounds=14):
        """Pesos de una vuelta suavizados sobre la rejilla: entre el pecho y el brazo la tela se dobla en curva y el forro no asoma."""
        raw = [[wf(Vector(q)) for q in r] for r in P]
        names = sorted({n for r in raw for w in r for n in w})
        W = np.array([[[w.get(n, 0.0) for n in names] for w in r] for r in raw])
        for _ in range(rounds):
            A = np.concatenate([W[:1], W, W[-1:]])
            W = 0.4 * W + 0.15 * (A[:-2] + A[2:] + np.roll(W, 1, 1) + np.roll(W, -1, 1))
        for i, r in enumerate(P):
            for j, q in enumerate(r):
                cache[(round(float(q[0]), 5), round(float(q[1]), 5), round(float(q[2]), 5))] = {n: float(v) for n, v in zip(names, W[i, j]) if v > 1e-4}
        return W, names

    out = lambda q: Vector((q.x, q.y - 0.005, 0.10))
    lobes = 10
    for tier, (length, shift, off0, off1, chart, reg) in enumerate(((1.0, 0.5, 0.0010, 0.0035, "cap2", c.PANTS), (0.74, 0.0, 0.0040, 0.0125, "cap1", c.OUTFIT))):
        R = 9
        P = np.zeros((R, cols, 3))
        for j in range(cols):
            s = ((j / cols * lobes + shift) % 1.0) * 2 - 1
            lb = _scallop(s)
            hem = length * (0.72 + 0.28 * lb)
            for i in range(R):
                v = (i / (R - 1)) ** 0.9
                bulge = (0.0105 * (1 - s * s) - 0.0030) * cg.smoothstep(0.12, 0.85, v)
                curl = 0.0040 * cg.smoothstep(0.72, 1.0, v) ** 2
                P[i, j] = at(v * hem * (rows - 1), j, off0 + (off1 - off0) * v + bulge + curl)
        # Suaviza la unión entre pétalos para que el pliegue no sea un corte.
        P[1:] = P[1:] * 0.8 + (np.roll(P, 1, 1) + np.roll(P, -1, 1))[1:] * 0.1
        W, names = settle(P)
        U = lambda i, j, chart=chart, shift=shift: uv(chart, *_cap_uv(j / cols, i / (R - 1), shift, lobes))
        sheet(b, P, wf, U, reg, closed=False if False else True, out=out, back=(0.0024, lambda i, j: uv("lining", (j / cols * 5) % 1.0 if j < cols else 0.999, i / (R - 1) * 0.5), c.CLOTH, 0.86))
        cord(b, [Vector(q) for q in P[-1]], 0.0017, wf, sides=4, closed=True)
    # Ribete del escote.
    collar = [Vector(G[0, j]) + Vector(N[0, j]) * 0.0040 for j in range(0, cols, 2)]
    for k, q in enumerate(collar):
        cache[(round(q.x, 5), round(q.y, 5), round(q.z, 5))] = {n: float(v) for n, v in zip(names, W[0, k * 2]) if v > 1e-4}
    cord(b, collar, 0.0024, wf, sides=4, closed=True)
    return finish(b, "capelet"), G


def _cap_uv(t, v, shift, lobes):
    """La textura de la capelina tiene dos pétalos: se repite alrededor."""
    k = (t * lobes + shift)
    base = math.floor(k + 1e-6)
    f = k - base
    return ((base % 2) + min(max(f, 0.0), 1.0)) / 2, v


# ---------------------------------------------------------------------------
# Corsé y cinturón
# ---------------------------------------------------------------------------

CORSET_LOW = 0.996


def corset_top(phi):
    a = abs((phi + 180) % 360 - 180)
    return 1.158 - 0.024 * math.exp(-(a / 11.0) ** 2) + 0.014 * math.exp(-((a - 32) / 20.0) ** 2) - 0.012 * cg.smoothstep(70, 150, a)


def corset(p, skin):
    T = Fitted(p, skin, 0.985, 1.185)
    b = c.Builder()
    wz = lambda q: bd.spine_weights(q.z)
    cols, rows = 96, 10
    P = [[T.point(360 * j / cols, cg.lerp(CORSET_LOW, corset_top(360 * j / cols), i / (rows - 1)), 0.0050 + 0.0010 * math.sin(math.pi * i / (rows - 1))) for j in range(cols)] for i in range(rows)]

    def U(i, j):
        phi = 360 * j / cols
        return uv("corset", (phi if phi <= 180 else 360 - phi) / 180.0, i / (rows - 1))

    out = lambda q: Vector((q.x, q.y, 0))
    sheet(b, P, wz, U, c.OUTFIT, closed=True, out=out, back=(0.0030, lambda i, j: uv("leather", 0.5, 0.5), c.OUTFIT_DARK, 0.7))
    top = [T.point(360 * j / cols, corset_top(360 * j / cols), 0.0052) for j in range(cols)]
    cord(b, top, 0.0024, wz, closed=True)
    # Ballenas: cordones finos por las costuras pintadas.
    for a in cp.CORSET_SEAMS:
        for sg in (1, -1):
            phi = a * 180 * sg
            cord(b, [T.point(phi, cg.lerp(CORSET_LOW + 0.012, corset_top(phi) - 0.002, k / 9), 0.0062) for k in range(10)], 0.0012, wz, sides=4)
    # Cordón cruzado del centro.
    zs = np.linspace(1.026, 1.122, 7)
    F = lambda x, z, off: Vector((x, T.point(math.degrees(math.asin(min(max(x / 0.12, -1), 1))), z, off).y, z))
    for k in range(len(zs) - 1):
        for sg in (1, -1):
            pts = [F(0.0105 * sg * (1 - 2 * t), cg.lerp(zs[k], zs[k + 1], t), 0.0072 + 0.0016 * math.sin(math.pi * t) + (0.0009 if sg > 0 else 0.0)) for t in np.linspace(0, 1, 6)]
            cord(b, pts, 0.0011, wz, sides=4, region=c.CLOTH, chart="ribbon", a_range=(0.35, 0.65))
    for z in zs:
        for sg in (1, -1):
            o = F(0.0108 * sg, z, 0.0064)
            cord(b, [o + Vector((math.cos(a) * 0.0024, 0, math.sin(a) * 0.0024)) for a in (2 * math.pi * k / 8 for k in range(8))], 0.0008, wz, sides=4, closed=True)
    return finish(b, "corset")


BELT_Z = 1.007


def belt(p, skin):
    T = Fitted(p, skin, 0.970, 1.045)
    b = c.Builder()
    w = bd.spine_weights(BELT_Z)
    wz = lambda q: w
    cols = 96
    prof = [(-0.0165, 0.0080), (-0.0160, 0.0178), (-0.0085, 0.0192), (0.0, 0.0196), (0.0085, 0.0188), (0.0160, 0.0166), (0.0165, 0.0050)]
    tilt = lambda phi: -0.0060 * math.cos(math.radians(phi)) + 0.0015
    P = [[T.point(360 * j / cols, BELT_Z + dz + tilt(360 * j / cols), off) for j in range(cols)] for dz, off in prof]
    sheet(b, P, wz, lambda i, j: uv("belt", (j / cols * 2) % 1.0 if j % (cols // 2) or j == 0 else 0.999, (prof[i][0] + 0.0165) / 0.033), c.BOOTS, closed=True, out=lambda q: Vector((q.x, q.y, 0)))
    for dz, off in ((-0.0156, 0.0182), (0.0156, 0.0170)):
        cord(b, [T.point(360 * j / cols, BELT_Z + dz + tilt(360 * j / cols), off) for j in range(cols)], 0.0018, wz, closed=True)
    # Broche: rosa dorada con gema carmesí.
    o = T.point(0, BELT_Z + tilt(0), 0.0205)
    n = Vector((0, -1, 0.05)).normalized()
    gold = lambda a, v: uv("gold", 0.15 + 0.70 * v, a * 0.5)
    rose(b, o - n * 0.001, n, 0.0185, w, region=c.ACCENT, whorls=[(5, 0.42, 66, 0.62, 44, 0.20), (6, 0.46, 82, 0.72, 38, 0.30)], cols=5, rows=4, uv=gold)
    dome(b, o + n * 0.0010, (0.0092, 0.0092, 0.0062), (Vector((1, 0, 0)), n.cross(Vector((1, 0, 0))) * -1, n), w)
    cord(b, [o + n * 0.0014 + Vector((math.cos(a) * 0.0096, 0, math.sin(a) * 0.0096)) for a in (2 * math.pi * k / 18 for k in range(18))], 0.0013, wz, sides=4, closed=True)
    return finish(b, "belt")


# ---------------------------------------------------------------------------
# Falda de pétalos
# ---------------------------------------------------------------------------

def skirt_base(p, phi, t):
    return of.skirt_point(p, FRONT + math.radians(phi), t)


def underskirt(p):
    """Volante interior: ondas suaves, oscuro con el bajo carmesí."""
    b = c.Builder()
    folds, per = 18, 8
    cols, rows = folds * per, 9
    P = np.zeros((rows, cols, 3))
    for i in range(rows):
        t = 0.93 * i / (rows - 1)
        for j in range(cols):
            phi = 360 * j / cols
            q = skirt_base(p, phi, t)
            r = Vector((q.x, q.y - 0.012, 0)).normalized()
            wave = math.sin(2 * math.pi * j / per) + 0.25 * math.sin(4 * math.pi * j / per + 0.8)
            q += r * (-0.0100 + (0.0010 + 0.0085 * t) * wave)
            q.z -= 0.004 * math.cos(2 * math.pi * j / per) * t ** 3
            P[i, j] = tuple(q)
    U = lambda i, j: uv("under", ((j / per) % 2) / 2 if j < cols else 0.999, 1 - i / (rows - 1))
    sheet(b, P, of.skirt_weights, U, c.PANTS, closed=True, out=lambda q: Vector((q.x, q.y - 0.012, 0)), back=(0.0022, lambda i, j: uv("lining", (j / cols * 4) % 1.0 if j < cols else 0.999, 0.4 * i / (rows - 1)), c.CLOTH, 0.62))
    return finish(b, "underskirt")


def petal_columns(cols, wide=0.150, tall=0.300, bend=0.055):
    """Columnas repartidas por el contorno del pétalo: más donde el borde gira, para que no se vean esquinas."""
    u = np.linspace(-1, 1, 801)
    y = -tall * np.array([0.52 + 0.48 * _lobe(q, 0.08) for q in u])
    d = np.stack([np.gradient(u * wide), np.gradient(y)], axis=1)
    ds = np.linalg.norm(d, axis=1)
    ang = np.unwrap(np.arctan2(d[:, 1], d[:, 0]))
    k = np.concatenate([[0], np.cumsum((ds + bend * np.abs(np.gradient(ang)))[1:])])
    return np.interp(np.linspace(0, k[-1], cols), k, u)


def _petal(p, az, half, length, off, flare, drift=0.0, rows=11, cols=21, curl=0.030, wavy=0.0035, seed=0.0):
    """Rejilla de un pétalo de la falda: el bajo dibuja la punta, así no hay caras pellizcadas."""
    P = np.zeros((rows, cols, 3))
    U = petal_columns(cols)
    for j in range(cols):
        u = float(U[j])
        L = length * (0.52 + 0.48 * _lobe(u, 0.08))
        for i in range(rows):
            v = (i / (rows - 1)) ** 0.92
            t = v * L
            open_ = 0.80 + 0.20 * cg.smoothstep(0.0, 0.6, v)
            phi = az * (1 + drift * t) + half * u * open_
            q = skirt_base(p, phi, t)
            r = Vector((q.x, q.y - 0.012, 0)).normalized()
            k = cg.smoothstep(0.015, 0.110, t)
            h = t / length
            lift = off * k + 0.0135 * (1 - u * u) * math.sin(math.pi * min(h * 0.92, 1.0)) + flare * h ** 2.4
            lift += curl * max(0.0, h - 0.68) ** 2 / 0.10 * (1 - u * u)
            lift += wavy * math.sin(5.2 * u + seed) * h * h
            q += r * lift
            q.z += 0.012 * cg.smoothstep(0.78, 1.0, h) ** 2
            P[i, j] = tuple(q)
    return P


def petal_skirt(p):
    b = c.Builder()
    out = lambda q: Vector((q.x, q.y - 0.012, 0.10))
    inner = [(0, 34, 1.00, 0.0030, 0.010, 0.0), (61, 35, 1.00, -0.0020, 0.010, 0.0), (-61, 35, 1.00, -0.0020, 0.010, 0.0), (122, 35, 1.00, 0.0010, 0.012, 0.0), (-122, 35, 1.00, 0.0010, 0.012, 0.0), (180, 33, 1.02, -0.0030, 0.012, 0.0)]
    outer = [(180, 33, 0.90, 0.0165, 0.022, 0.0), (134, 32, 0.86, 0.0090, 0.022, 0.0), (-134, 32, 0.86, 0.0090, 0.022, 0.0), (86, 32, 0.80, 0.0165, 0.024, 0.0), (-86, 32, 0.80, 0.0165, 0.024, 0.0), (38, 31, 0.72, 0.0245, 0.026, 0.30), (-38, 31, 0.72, 0.0245, 0.026, 0.30)]
    for layer, chart, reg in ((inner, "petal_in", c.PANTS), (outer, "petal", c.OUTFIT)):
        for k, (az, half, ln, off, flare, drift) in enumerate(layer):
            P = _petal(p, az, half, ln, off, flare, drift, seed=1.7 * k)
            rows, cols = P.shape[:2]
            us = [0.5 + 0.5 * float(q) for q in petal_columns(cols)]
            mirror = az < 0
            U = lambda i, j: uv(chart, 1 - us[j] if mirror else us[j], 1 - i / (rows - 1))
            V = lambda i, j: uv("lining", us[j], 1 - i / (rows - 1))
            sheet(b, P, of.skirt_weights, U, reg, out=out, back=(0.0026, V, c.CLOTH, 0.92))
            edge = [Vector(P[i, 0]) for i in range(2, rows)] + [Vector(P[-1, j]) for j in range(1, cols - 1)] + [Vector(P[i, -1]) for i in range(rows - 1, 1, -1)]
            cord(b, edge, 0.0018 if layer is outer else 0.0014, of.skirt_weights, sides=4)
    return finish(b, "petals")


def hip_rose(p):
    """Rosa púrpura en la cadera izquierda con hojas, cintas que cuelgan y cadenas finas hasta el broche."""
    b = c.Builder()
    T = Torso(p)
    w = bd.spine_weights(BELT_Z)
    phi = 50
    o = T.point(phi, BELT_Z - 0.006, 0.0300)
    n = Vector((math.sin(math.radians(phi)), -math.cos(math.radians(phi)), 0.16)).normalized()
    up = (Vector((0, 0, 1)) - n * n.z).normalized()
    sd = n.cross(up)
    lf = lambda a, v: uv("leaf", a, v)
    for ang, ln, wd in ((58, 0.046, 0.0125), (112, 0.050, 0.0135), (150, 0.040, 0.0110), (232, 0.044, 0.0120), (292, 0.048, 0.0130), (330, 0.036, 0.0105)):
        d = up * math.cos(math.radians(ang)) + sd * math.sin(math.radians(ang))
        leaf(b, o + d * 0.016 - n * 0.007, o + d * (0.018 + ln) - n * 0.005, n, wd, w, uv=lf, teeth=6)
    rose(b, o, n, 0.0300, w, uv=lambda a, v: uv("rose_v", a, v), spin=0.4, cols=6, rows=5)
    q = o + up * -0.022 + sd * 0.028
    rose(b, q - n * 0.006, n + (sd - up) * 0.3, 0.0140, w, whorls=SMALL, cols=5, rows=5, uv=lambda a, v: uv("rose_r", a, v), region=c.CLOTH, spin=1.0)
    # Cintas: caen por encima de los pétalos.
    for dphi, ln, wd, ph in ((4.0, 0.74, 0.0115, 0.0), (-6.0, 0.56, 0.0100, 1.9)):
        rows = 18
        P = np.zeros((rows, 3, 3))
        for i in range(rows):
            v = i / (rows - 1)
            t = 0.02 + ln * v
            for j, u in enumerate((-1, 0, 1)):
                wid = wd * (0.55 + 0.45 * min(v / 0.15, 1.0))
                ang = phi + dphi * (1 + 1.6 * v) + 7.0 * math.sin(5.6 * v + ph) * min(v * 1.8, 1.0)
                s = skirt_base(p, ang, t)
                r = Vector((s.x, s.y - 0.012, 0)).normalized()
                tan = Vector((-r.y, r.x, 0))
                cut = 0.014 * abs(u) if i == rows - 1 else 0.0
                P[i, j] = tuple(s + r * (0.0410 + 0.028 * v ** 1.6 + 0.004 * math.sin(6.5 * v + ph) + 0.003 * u * math.sin(5 * v + ph)) + tan * (u * wid) + Vector((0, 0, -cut)))
        sheet(b, P, of.skirt_weights, lambda i, j: uv("ribbon", j / 2, 1 - i / (rows - 1)), c.PANTS, out=lambda q: Vector((q.x, q.y, 0)), back=(0.0012, lambda i, j: uv("ribbon", j / 2, 1 - i / (rows - 1)), c.PANTS, 0.72), edge=c.PANTS)
    # Cadenas finas, dos vueltas a cada lado.
    for a0, a1, sag in ((8, 40, 0.055), (8, 40, 0.095), (-8, -74, 0.085), (-8, -74, 0.135)):
        pts = []
        m = 40
        for k in range(m + 1):
            t = k / m
            h = 4 * t * (1 - t)
            s = skirt_base(p, cg.lerp(a0, a1, t), 0.030 + sag * h)
            r = Vector((s.x, s.y - 0.012, 0)).normalized()
            pts.append(s + r * (0.0190 + 0.0165 * min(h * 1.6, 1.0) + 0.03 * sag * h))
        cord(b, pts, lambda t: 0.0010 + 0.0007 * (math.sin(t * m * math.pi) ** 2), of.skirt_weights, sides=4)
    return finish(b, "hipRose")


# ---------------------------------------------------------------------------
# Capa
# ---------------------------------------------------------------------------

CAPE_ROWS = [
    # (z, semiancho, fondo detrás, centro y, ángulo máximo desde la espalda)
    (1.330, 0.118, 0.078, 0.006, 74), (1.300, 0.140, 0.092, 0.004, 78), (1.262, 0.156, 0.101, 0.003, 78), (1.215, 0.163, 0.106, 0.002, 76), (1.160, 0.166, 0.109, 0.003, 74), (1.100, 0.169, 0.114, 0.005, 72),
    (1.040, 0.176, 0.123, 0.008, 70), (0.985, 0.185, 0.135, 0.010, 69), (0.935, 0.194, 0.148, 0.012, 68), (0.890, 0.202, 0.160, 0.014, 67), (0.850, 0.209, 0.170, 0.015, 66), (0.815, 0.215, 0.179, 0.016, 66), (0.785, 0.220, 0.186, 0.016, 66),
]
TAILS = 5


def cape(p):
    """Capa en cinco pétalos: negra por fuera, encendida hacia el bajo, con forro carmesí."""
    b = c.Builder()
    per = 14
    cols, n = TAILS * per + 1, 19
    T = np.array(CAPE_ROWS)
    vs = np.linspace(0, 1, len(T))
    P = np.zeros((n, cols, 3))
    for j in range(cols):
        u = -1 + 2 * j / (cols - 1)
        s = ((j / per) % 1.0) * 2 - 1 if j < cols - 1 else 1.0
        lb = _scallop(s) * 0.75 + _lobe(s, 0.10) * 0.25
        L = 1 - 0.23 * (1 - lb) - 0.13 * abs(u) ** 1.8
        for i in range(n):
            v = (i / (n - 1)) * L
            z, rx, ry, yc, amax = (float(curve(np.stack([vs, T[:, k]], axis=1), v)) for k in range(5))
            ang = math.radians(amax) * u
            deep = cg.smoothstep(0.10, 0.85, v)
            fold = 1 + (0.004 + 0.062 * deep) * (0.75 * (1 - s * s) - 0.38) + 0.030 * cg.smoothstep(0.78, 1.0, i / (n - 1)) * deep
            P[i, j] = (math.sin(ang) * rx * fold, yc + math.cos(ang) * ry * fold, z)
    P[1:, 1:-1] = P[1:, 1:-1] * 0.6 + (P[1:, :-2] + P[1:, 2:]) * 0.2
    U = lambda i, j: uv("cape", abs(-1 + 2 * j / (cols - 1)), 1 - i / (n - 1))
    V = lambda i, j: uv("cape_in", abs(-1 + 2 * j / (cols - 1)), 1 - i / (n - 1))
    sheet(b, P, of.cape_weights, U, c.OUTFIT_DARK, out=lambda q: Vector((q.x, q.y, 0)), back=(0.0028, V, c.CLOTH, 0.92))
    edge = [Vector(P[i, 0]) for i in range(n)] + [Vector(P[-1, j]) for j in range(1, cols - 1)] + [Vector(P[i, -1]) for i in range(n - 1, -1, -1)]
    cord(b, edge, 0.0021, of.cape_weights, sides=4)
    return finish(b, "cape")


# ---------------------------------------------------------------------------
# Brazos
# ---------------------------------------------------------------------------

def _arm_point(p, sx, s, a, off):
    """Punto de la superficie del brazo; a = 0 fuera, + hacia delante (radianes)."""
    pts = bd.arm_points(p, sx)
    center, _ = cg.polyline_point(pts, s)
    d, ax, ay = bd._arm_frame(pts, s, sx)
    out = -ay if sx > 0 else ay
    rf, r_in, r_out, _e = of._arm_section(p, s)
    r = out * (math.cos(a) * ((r_out if math.cos(a) > 0 else r_in) + off)) + ax * (math.sin(a) * (rf + off))
    return center + r, r.normalized(), d


def arms(p):
    b = c.Builder()
    for sx in (1, -1):
        W = lambda s, sx=sx: bd.arm_weights(s, p, sx)
        ws = lambda q, sx=sx: bd.arm_weights(_arm_s(p, sx, q), p, sx)
        # Corona del guante: pétalos que se abren hacia el hombro.
        cols, rows = 60, 6
        P = np.zeros((rows, cols, 3))
        lob = 5
        for j in range(cols):
            a = 2 * math.pi * j / cols
            s_ = ((j / cols * lob + 0.5) % 1.0) * 2 - 1
            tall = 0.022 + 0.026 * _scallop(s_)
            for i in range(rows):
                v = i / (rows - 1)
                P[i, j] = tuple(_arm_point(p, sx, 0.214 - v * tall, a, 0.0022 + 0.0100 * v ** 1.5)[0])
        axis = lambda q, sx=sx: q - cg.polyline_point(bd.arm_points(p, sx), _arm_s(p, sx, q))[0]
        U = lambda i, j: uv("cap1", *_cap_uv(j / cols, 0.45 + 0.55 * i / (rows - 1), 0.5, 2 * lob // 2))
        sheet(b, P, ws, U, c.OUTFIT, closed=True, out=axis, back=(0.0020, lambda i, j: uv("lining", (j / cols * 2) % 1.0 if j < cols else 0.999, 0.45 * i / (rows - 1)), c.CLOTH, 0.88))
        cord(b, [Vector(q) for q in P[-1]], 0.0014, ws, sides=4, closed=True)
        for s, r in ((0.2145, 0.0024), (0.2210, 0.0013)):
            cord(b, [_arm_point(p, sx, s, 2 * math.pi * k / 32, 0.0012)[0] for k in range(32)], r, ws, sides=4, closed=True)
        # Brazal: placa de pétalo en el dorso del antebrazo, pegada a la forma del brazo.
        lo, hi = 0.348, 0.486
        cols, rows = 17, 13
        P = np.zeros((rows, cols, 3))
        for j in range(cols):
            u = -math.cos(math.pi * j / (cols - 1))
            top = lo + 0.048 * (1 - _lobe(u, 0.22))
            bot = hi - 0.016 * (1 - _lobe(u, 0.0))
            for i in range(rows):
                v = i / (rows - 1)
                s = cg.lerp(bot, top, v)
                off = 0.0042 + 0.0030 * (1 - u * u) + 0.0060 * cg.smoothstep(0.62, 1.0, v) ** 2
                P[i, j] = tuple(_arm_point(p, sx, s, 0.12 + 1.45 * u, off)[0])
        us = [0.5 - 0.5 * math.cos(math.pi * j / (cols - 1)) for j in range(cols)]
        sheet(b, P, ws, lambda i, j: uv("bracer", us[j], i / (rows - 1)), c.OUTFIT_DARK, out=axis, back=(0.0030, lambda i, j: uv("leather", 0.3, 0.3), c.OUTFIT_DARK, 0.7))
        loop = [Vector(P[0, j]) for j in range(cols)] + [Vector(P[i, -1]) for i in range(1, rows)] + [Vector(P[-1, j]) for j in range(cols - 2, -1, -1)] + [Vector(P[i, 0]) for i in range(rows - 2, 0, -1)]
        cord(b, loop, 0.0019, ws, sides=4, closed=True)
        q, r, d = _arm_point(p, sx, 0.424, 0.12, 0.0080)
        t = d.cross(r).normalized()
        dome(b, q, (0.0068, 0.0110, 0.0050), (t, d, r), W(0.424))
        cord(b, [q + t * (math.cos(a) * 0.0074) + d * (math.sin(a) * 0.0116) for a in (2 * math.pi * k / 18 for k in range(18))], 0.0012, ws, sides=4, closed=True)
        # Correas del brazal y puño.
        for s, r in ((0.392, 0.0042), (0.452, 0.0040)):
            cord(b, [_arm_point(p, sx, s, 2 * math.pi * k / 32, 0.0008)[0] for k in range(32)], r, ws, sides=6, closed=True, region=c.BOOTS, chart="leather", flat=0.45, hint=None)
        cord(b, [_arm_point(p, sx, 0.488, 2 * math.pi * k / 32, 0.0016)[0] for k in range(32)], 0.0024, ws, sides=4, closed=True)
        if sx > 0:
            q, r, d = _arm_point(p, sx, 0.218, 0.65, 0.0075)
            lf = lambda a, v: uv("leaf", a, v)
            t = d.cross(r).normalized()
            for ang, ln in ((0.6, 0.026), (2.2, 0.024), (4.1, 0.026)):
                dv = t * math.cos(ang) + d * math.sin(ang)
                leaf(b, q + dv * 0.006 - r * 0.003, q + dv * (0.008 + ln) - r * 0.003, r, 0.0070, W(0.218), uv=lf, teeth=5)
            rose(b, q, r, 0.0165, W(0.218), whorls=SMALL, cols=5, rows=5, uv=lambda a, v: uv("rose_v", a, v))
    return finish(b, "arms")


# ---------------------------------------------------------------------------
# Botas
# ---------------------------------------------------------------------------

# Pie: (y y z de arriba/delante, y y z de abajo/detrás, semiancho). De la caña a la punta.
FOOT = [
    (-0.0158, 0.1120, 0.0538, 0.1120, 0.0342), (-0.0196, 0.1005, 0.0556, 0.0890, 0.0338), (-0.0262, 0.0905, 0.0592, 0.0655, 0.0340), (-0.0352, 0.0812, 0.0606, 0.0430, 0.0344), (-0.0458, 0.0722, 0.0560, 0.0250, 0.0346),
    (-0.0572, 0.0640, 0.0400, 0.0165, 0.0352), (-0.0690, 0.0566, 0.0140, 0.0145, 0.0366), (-0.0815, 0.0500, -0.0150, 0.0130, 0.0388), (-0.0945, 0.0442, -0.0450, 0.0112, 0.0408), (-0.1075, 0.0390, -0.0750, 0.0100, 0.0412),
    (-0.1200, 0.0344, -0.1010, 0.0095, 0.0386), (-0.1318, 0.0302, -0.1225, 0.0095, 0.0326), (-0.1425, 0.0262, -0.1385, 0.0098, 0.0238), (-0.1505, 0.0218, -0.1490, 0.0110, 0.0132),
]
SOLE = [(0.0612, 0.0040), (0.0585, 0.0155), (0.0490, 0.0246), (0.0300, 0.0298), (0.0125, 0.0300), (0.0105, 0.0298), (-0.0180, 0.0296), (-0.0450, 0.0336), (-0.0560, 0.0358), (-0.0720, 0.0384), (-0.0920, 0.0392), (-0.1120, 0.0366),
        (-0.1300, 0.0298), (-0.1430, 0.0205), (-0.1520, 0.0108), (-0.1555, 0.0024)]


def _foot_center(p, y):
    """Los pies miran un poco hacia dentro en la punta."""
    return p["ankle"].x - 0.0045 * cg.smoothstep(-0.04, -0.15, y)


def boot_rings(p, off=0.0030):
    """[(delante, detrás, semiancho, centro x)] de la caña a la punta, para la pierna izquierda."""
    leg = np.array(LEG)
    out = []
    for z in (BOOT_TOP_Z, 0.592, 0.570, 0.545, 0.520, 0.497, 0.478, 0.460, 0.440, 0.416, 0.388, 0.358, 0.326, 0.294, 0.262, 0.230, 0.200, 0.174, 0.150, 0.130):
        s = p["hip"].z - z
        rx, rf, rb = (float(curve(leg[:, [0, k]], min(s, 0.790))) for k in (1, 2, 3))
        pt, _ = cg.polyline_point(bd.leg_points(p, 1), s)
        out.append((Vector((0, pt.y - rf - off, z)), Vector((0, pt.y + rb + off, z)), rx + off, pt.x))
    for yf, zf, yb, zb, hw in FOOT:
        out.append((Vector((0, yf, zf)), Vector((0, yb, zb)), hw, _foot_center(p, (yf + yb) / 2)))
    return out


def boots(p):
    b = c.Builder()
    rings = boot_rings(p)
    n = len(rings)
    sides = 28
    # Largo acumulado (media de los dos perfiles) para la V de la textura.
    acc = [0.0]
    for (f0, b0, _w, _x), (f1, b1, _w1, _x1) in zip(rings, rings[1:]):
        acc.append(acc[-1] + ((f1 - f0).length + (b1 - b0).length) / 2)
    total = acc[-1] + 0.006
    ball_y = p["ball"].y

    def weights(q, sx):
        if q.z > 0.13:
            return bd.leg_weights(p["hip"].z - q.z, p, sx)
        t = cg.smoothstep(ball_y + 0.025, ball_y - 0.020, q.y)
        calf = cg.smoothstep(0.075, 0.130, q.z) * 0.5 if q.y > -0.045 else 0.0
        return {bd.side_name("foot", sx): (1 - t) * (1 - calf), bd.side_name("ball", sx): t, bd.side_name("calf", sx): calf}

    for sx in (1, -1):
        wf = lambda q, sx=sx: weights(q, sx)
        P = np.zeros((n, sides, 3))
        for i, (f, bk, hw, cx) in enumerate(rings):
            low = cg.smoothstep(0.115, 0.050, (f.z + bk.z) / 2)            # 1 en el pie
            m = cg.lerp(0.47, 0.58, low)                                   # altura del punto más ancho
            ctr = f.lerp(bk, m)
            top, bot = f - ctr, bk - ctr
            e = cg.lerp(2.0, 2.35, low)
            for j in range(sides):
                a = 2 * math.pi * j / sides + math.pi                      # empieza detrás (costura)
                x, y = cg.superellipse(a + math.pi / 2, hw, 1.0, e)
                q = ctr + (top * y if y > 0 else bot * -y)
                peak = 0.0
                if i == 0:
                    ang = (a + math.pi) % (2 * math.pi) - math.pi
                    peak = 0.030 * math.exp(-(ang / 0.55) ** 2) + 0.008 * math.cos(ang * 3) ** 2
                P[i, j] = ((cx - x) * sx, q.y, q.z + peak)
        out = lambda q, sx=sx: Vector((q.x - 0.095 * sx, q.y - 0.005, 0.0)) if q.z > 0.13 else Vector((q.x - 0.097 * sx, 0, q.z - 0.03))
        U = lambda i, j: uv("boot", 0.03 + 0.94 * j / sides, 1 - acc[i] / total)
        sheet(b, P, wf, U, c.BOOTS, closed=True, out=out)
        tip = b.vert(((_foot_center(p, -0.155)) * sx, -0.1545, 0.0160), wf(Vector((0, -0.155, 0.016))))
        last = [b.vert(P[-1, j], wf(Vector(P[-1, j]))) for j in range(sides)]
        for j in range(sides):
            k = (j + 1) % sides
            vs = (last[j], last[k], tip)
            b.face(vs, c.BOOTS, 1.0, uvs=[uv("boot", 0.03 + 0.94 * j / sides, 0.008), uv("boot", 0.03 + 0.94 * (j + 1) / sides, 0.008), uv("boot", 0.03 + 0.94 * (j + 0.5) / sides, 0.0)])
        # Vuelta de la caña: borde carmesí que se abre, con ribete.
        cuff = np.zeros((5, sides * 2, 3))
        for j in range(sides * 2):
            a = 2 * math.pi * j / (sides * 2)
            s0 = p["hip"].z - BOOT_TOP_Z
            pk = 0.034 * math.exp(-(((a + math.pi) % (2 * math.pi) - math.pi) / 0.50) ** 2) + 0.012 * abs(math.cos(a * 2.5)) ** 0.7
            for i in range(5):
                v = i / 4
                s = s0 + 0.012 - v * (0.014 + pk)
                q, _r, _d = _leg_point(p, sx, s, a, 0.0036 + 0.0080 * v ** 1.4)
                cuff[i, j] = tuple(q)
        axis = lambda q, sx=sx: q - cg.polyline_point(bd.leg_points(p, sx), p["hip"].z - q.z)[0]
        sheet(b, cuff, wf, lambda i, j: uv("boot", 0.03 + 0.94 * ((j / (sides * 2) + 0.5) % 1.0), 0.955 + 0.045 * i / 4), c.BOOTS, closed=True, out=axis,
              back=(0.0022, lambda i, j: uv("lining", (j / (sides * 2) * 2) % 1.0 if j < sides * 2 else 0.999, 0.3 * i / 4), c.CLOTH, 0.9))
        cord(b, [Vector(q) for q in cuff[-1]], 0.0018, wf, sides=4, closed=True)
        cord(b, [_leg_point(p, sx, p["hip"].z - BOOT_TOP_Z + 0.013, 2 * math.pi * k / 40, 0.0040)[0] for k in range(40)], 0.0020, wf, sides=4, closed=True)
        _knee_guard(b, p, sx, wf)
        _straps(b, p, sx, wf)
        _sole(b, p, sx, wf)
    return finish(b, "boots")


def _leg_point(p, sx, s, a, off):
    """Superficie de la pierna; a = 0 delante, + hacia fuera."""
    leg = np.array(LEG)
    pts = bd.leg_points(p, sx)
    center, _ = cg.polyline_point(pts, s)
    rx, rf, rb = (float(curve(leg[:, [0, k]], min(max(s, 0.112), 0.790))) for k in (1, 2, 3))
    co, si = math.cos(a), math.sin(a)
    r = Vector((si * (rx + off) * sx, -co * ((rf if co > 0 else rb) + off), 0.0))
    return center + r, r.normalized(), Vector((0, 0, -1))


def _knee_guard(b, p, sx, wf):
    """Rodillera: pétalo de cuero lacado con filo dorado y gema, a ras de la rodilla."""
    ks = (p["knee"] - p["hip"]).length
    wk = {bd.side_name("calf", sx): 0.55, bd.side_name("thigh", sx): 0.45}
    w = lambda q: wk
    cols, rows = 17, 13
    P = np.zeros((rows, cols, 3))
    for j in range(cols):
        u = -math.cos(math.pi * j / (cols - 1))
        top = ks - 0.020 - 0.056 * _lobe(u, 0.30)
        bot = ks + 0.014 + 0.036 * _lobe(u, 0.30)
        for i in range(rows):
            v = i / (rows - 1)
            s = cg.lerp(bot, top, v)
            off = 0.0062 + 0.0060 * (1 - u * u) * math.sin(math.pi * (0.10 + 0.80 * v)) + 0.0050 * cg.smoothstep(0.70, 1.0, v) ** 2
            P[i, j] = tuple(_leg_point(p, sx, s, 0.98 * u, off)[0])
    us = [0.5 - 0.5 * math.cos(math.pi * j / (cols - 1)) for j in range(cols)]
    out = lambda q: Vector(((q.x - 0.095 * sx) * 0.6, -1, 0))
    sheet(b, P, w, lambda i, j: uv("knee", us[j], i / (rows - 1)), c.OUTFIT_DARK, out=out, back=(0.0030, lambda i, j: uv("leather", 0.3, 0.3), c.OUTFIT_DARK, 0.7))
    loop = [Vector(P[0, j]) for j in range(cols)] + [Vector(P[i, -1]) for i in range(1, rows)] + [Vector(P[-1, j]) for j in range(cols - 2, -1, -1)] + [Vector(P[i, 0]) for i in range(rows - 2, 0, -1)]
    cord(b, loop, 0.0020, w, sides=4, closed=True)
    q, r, d = _leg_point(p, sx, ks - 0.004, 0.0, 0.0126)
    t = Vector((1, 0, 0))
    dome(b, q, (0.0078, 0.0112, 0.0055), (t, Vector((0, 0, 1)), r), wk)
    cord(b, [q + t * (math.cos(a) * 0.0084) + Vector((0, 0, math.sin(a) * 0.0118)) for a in (2 * math.pi * k / 18 for k in range(18))], 0.0013, w, sides=4, closed=True)


def _straps(b, p, sx, wf):
    """Correas: dos bajo la rodilla y una en el tobillo con hebilla."""
    for s, r in ((0.462, 0.0046), (0.752, 0.0050)):
        cord(b, [_leg_point(p, sx, s, 2 * math.pi * k / 36, 0.0036)[0] for k in range(36)], r, wf, sides=6, closed=True, region=c.BOOTS, chart="leather", flat=1.0)
        q, r_, d = _leg_point(p, sx, s, math.radians(62), 0.0092)
        t = Vector((0, 0, 1)).cross(r_).normalized()
        cord(b, [q + t * x + Vector((0, 0, z)) for x, z in ((-0.0072, -0.0070), (0.0072, -0.0070), (0.0072, 0.0070), (-0.0072, 0.0070))], 0.0014, wf, sides=4, closed=True)
        cord(b, [q + t * x for x in (-0.0072, 0.0, 0.0060)], 0.0010, wf, sides=4)


def _sole(b, p, sx, wf):
    """Suela con tacón bajo: se apoya en el talón y en la planta, con el arco levantado."""
    def zb(y):
        return 0.0 if y > 0.0115 else 0.0105 * cg.smoothstep(0.0115, 0.0105, y) * cg.smoothstep(-0.056, -0.018, y)

    def zt(y):
        return 0.0150 + 0.0075 * cg.smoothstep(0.012, 0.050, y) - 0.0020 * cg.smoothstep(-0.03, -0.10, y)

    side = []
    for y, hw in SOLE:
        side.append((y, hw))
    outline = [(y, hw) for y, hw in side] + [(y, -hw) for y, hw in reversed(side)]
    X = lambda y, w: (_foot_center(p, y) + w) * sx
    levels = [(0.0, 0.955), (0.12, 1.0), (0.86, 1.0), (1.0, 0.94)]
    rings = []
    for k, grow in levels:
        ring = []
        for y, w in outline:
            z = cg.lerp(zb(y), zt(y), k)
            q = Vector((X(y, w * grow), y * (1.0 if abs(w) > 0.006 else 1.0), z))
            ring.append(b.vert(q, wf(q)))
        rings.append(ring)
    m = len(outline)
    a_of = lambda j: uv("sole", 0.05, j / m)
    for lv, (r0, r1) in enumerate(zip(rings, rings[1:])):
        for j in range(m):
            k = (j + 1) % m
            b.face((r0[j], r0[k], r1[k], r1[j]), c.EYES, 0.95, uvs=[uv("sole", 0.10 + 0.25 * (lv + e) / 3, (j + f) / m) for e, f in ((0, 0), (0, 1), (1, 1), (1, 0))])
    h = len(SOLE)
    for i in range(h - 1):
        for r, rev in ((rings[0], False), (rings[-1], True)):
            q = (r[i], r[i + 1], r[m - 2 - i], r[m - 1 - i])
            b.face(q[::-1] if rev else q, c.EYES, 0.7, uvs=[uv("sole", 0.7, 0.5)] * 4)


def pieces(p, skin):
    cap, cap_grid = capelet(p, skin)
    return [choker(p, skin), cap, corset(p, skin), belt(p, skin), underskirt(p), petal_skirt(p), hip_rose(p), cape(p), arms(p), boots(p)]
