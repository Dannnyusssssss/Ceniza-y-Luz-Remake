"""Ropa de Oren: camisa ancha con las mangas remangadas, delantal de lona con peto, tablas y bolsillos, tirantes cruzados a la
espalda, pañuelo al cuello, pantalón de faena con vuelta y botas de cordones; y sus cosas de mercader: libro de cuentas en la bolsa,
monedero y una balanza de mano colgada del cinturón.

Usa las herramientas de costura de los gemelos (`alba_outfit.py`, `ciro_outfit.py`). La camisa y el pantalón son la propia superficie
del cuerpo: no hay piel escondida debajo que pueda asomar. Los huesos son los de siempre.
"""

import math

import bmesh
import numpy as np
from mathutils import Matrix, Vector
from mathutils.kdtree import KDTree

import alba_hair as ah_curve
import alba_hands
import alba_outfit as ao
import body as bd
import cage as cg
import ciro_outfit as co
import common as c
import oren_cloth_paint as cp
from alba_head import curve
from alba_outfit import cord, finish, sheet, uv
from ciro_outfit import flat_on, plate, strap

Z = Vector((0, 0, 1))
TORSO = [(0.800, .1580, .0880, .0940, .012, 2.3), (0.850, .1660, .1000, .1050, .012, 2.4), (0.905, .1660, .1100, .1010, .010, 2.4), (0.960, .1640, .1180, .0930, .006, 2.3), (1.010, .1610, .1200, .0870, .002, 2.3),
         (1.060, .1630, .1200, .0850, -.002, 2.3), (1.110, .1670, .1170, .0870, -.005, 2.4), (1.165, .1710, .1100, .0910, -.006, 2.5), (1.225, .1710, .1000, .0930, -.005, 2.6), (1.290, .1690, .0860, .0890, .000, 2.8),
         (1.350, .1610, .0640, .0730, .006, 3.0), (1.388, .0700, .0560, .0600, .010, 2.0), (1.428, .0500, .0440, .0480, .012, 2.0), (1.470, .0460, .0420, .0450, .014, 2.0), (1.520, .0420, .0400, .0430, .014, 2.0)]
SLEEVE = [(0.055, .0660, .0520, .0640, 2.0), (0.095, .0640, .0520, .0620, 2.0), (0.140, .0610, .0500, .0580, 2.0), (0.195, .0580, .0480, .0560, 2.0), (0.236, .0570, .0470, .0550, 2.0), (0.262, .0570, .0480, .0560, 2.0),
          (0.292, .0530, .0470, .0530, 2.0), (0.316, .0460, .0420, .0460, 2.0), (0.330, .0400, .0360, .0400, 2.0)]
FOREARM = [(0.270, .0350, .0330, .0350, 2.0), (0.320, .0405, .0365, .0385, 2.0), (0.360, .0395, .0355, .0370, 2.0), (0.400, .0350, .0310, .0320, 2.0), (0.440, .0300, .0250, .0260, 2.0), (0.480, .0270, .0205, .0210, 2.0), (0.510, .0262, .0195, .0200, 2.0)]
LEG = [(0.112, .0880, .0880, .0940), (0.190, .0850, .0860, .0880), (0.270, .0800, .0790, .0800), (0.335, .0760, .0730, .0740), (0.374, .0730, .0700, .0705), (0.404, .0725, .0700, .0700), (0.434, .0720, .0695, .0715), (0.490, .0710, .0670, .0730),
       (0.560, .0680, .0640, .0700), (0.640, .0650, .0620, .0670), (0.700, .0640, .0620, .0650), (0.745, .0600, .0600, .0620)]
LEG_Z = (0.120, 0.800)
TAG_SLEEVE = c.ACCENT      # marca provisional de las caras del brazo
HAND_SCALE = (1.04, 1.15, 1.18)                       # largo, ancho y grueso: manos de trabajador


def params():
    p = bd.ciro_params()
    p.update(torso=TORSO, arm=SLEEVE, arm_cap=0.340, leg=LEG, sleeve_end=9.0, bracer=(9.0, 9.0), boot_top=9.0)
    return p


# ---------------------------------------------------------------------------
# Camisa y pantalón: la superficie del cuerpo
# ---------------------------------------------------------------------------

def base_body(p):
    b = c.Builder()
    loops, _neck = bd.build_torso(b, p)
    trunk = len(b.bm.faces)
    for sx in (1, -1):
        bd.build_arm(b, p, sx, loops[("arm", sx)])
        bd.build_leg(b, p, sx, loops[("leg", sx)])
    b.bm.faces.ensure_lookup_table()
    for f in b.bm.faces[trunk:]:
        if f.calc_center_median().z > 0.95:
            f[b.region] = TAG_SLEEVE
    bmesh.ops.recalc_face_normals(b.bm, faces=b.bm.faces)
    ao._outward(b.bm)
    obj = b.to_object("body")
    c.subdivide(obj, 2)
    return obj


def _turn(p, sx, q):
    """(distancia al hombro, ángulo alrededor del brazo: 0 fuera, + delante)."""
    s = ao._arm_s(p, sx, q)
    pts = bd.arm_points(p, sx)
    _d, ax, ay = bd._arm_frame(pts, s, sx)
    r = q - cg.polyline_point(pts, s)[0]
    return s, math.atan2(r.dot(ax), r.dot(-ay if sx > 0 else ay))


def _leg_angle(q, sx):
    return math.atan2((q.x - 0.092 * sx) * sx, -q.y)


def dress_body(obj, p):
    """Pliegues de la malla, recorte de lo que no se ve y UV de cada zona."""
    me = obj.data
    regions = c.face_values(obj, c.REGION_ATTRIBUTE)
    arm = set()
    for poly in me.polygons:
        if regions[poly.index] == TAG_SLEEVE:
            arm.update(poly.vertices)
    move = []
    for v in me.vertices:
        q, sx = v.co, 1 if v.co.x > 0 else -1
        if v.index in arm:
            s, a = _turn(p, sx, q)
            h = float(cp.sleeve_fold(s, a)) + 0.004 * max(0.0, math.cos(a + math.pi)) * cg.smoothstep(0.08, 0.2, s)
        elif q.z > 0.97:
            near = cg.smoothstep(0.125, 0.160, abs(q.x)) * cg.smoothstep(1.17, 1.23, q.z)
            h = float(cp.shirt_fold(math.atan2(q.x, -(q.y - 0.002)), q.z)) * (1 - near)
        elif q.z < 0.86:
            h = float(cp.pants_fold(_leg_angle(q, sx), q.z)) * (cg.smoothstep(0.0, 0.03, abs(q.x)) if q.z > 0.76 else 1.0)
        else:
            h = 0.0
        move.append(v.normal * h)
    for v, d in zip(me.vertices, move):
        v.co += d
    bm = bmesh.new()
    bm.from_mesh(me)
    layer = bm.faces.layers.int[c.REGION_ATTRIBUTE]
    gone = []
    for f in bm.faces:
        q = f.calc_center_median()
        if f[layer] == TAG_SLEEVE:
            if ao._arm_s(p, 1 if q.x > 0 else -1, q) > 0.324:
                gone.append(f)
        elif q.z > 1.398 or q.z < 0.128:
            gone.append(f)
    bmesh.ops.delete(bm, geom=gone, context="FACES")
    bm.to_mesh(me)
    bm.free()
    regions = c.face_values(obj, c.REGION_ATTRIBUTE)
    layer = me.uv_layers.active or me.uv_layers.new(name=c.UV_NAME)
    wrap = lambda a: (a + math.pi) % (2 * math.pi) - math.pi
    for poly in me.polygons:
        q, sx = poly.center, 1 if poly.center.x > 0 else -1
        co_ = [me.vertices[i].co for i in poly.vertices]
        if regions[poly.index] == TAG_SLEEVE:
            regions[poly.index] = c.OUTFIT
            ac = _turn(p, sx, q)[1]
            s0, s1 = cp.SLEEVE
            for li, v in zip(poly.loop_indices, co_):
                s, a = _turn(p, sx, v)
                layer.data[li].uv = uv("sleeve", 0.5 + (ac + wrap(a - ac)) / (2 * math.pi), (s - s0) / (s1 - s0))
        elif q.z > 0.985:
            regions[poly.index] = c.OUTFIT
            turn = lambda v: math.atan2(v.x, -(v.y - 0.002))
            ac = turn(q)
            for li, v in zip(poly.loop_indices, co_):
                layer.data[li].uv = uv("shirt", 0.5 + (ac + wrap(turn(v) - ac)) / (2 * math.pi), (v.z - cp.SHIRT_Z[0]) / (cp.SHIRT_Z[1] - cp.SHIRT_Z[0]))
        elif q.z > 0.79:
            regions[poly.index] = c.PANTS
            for li, v in zip(poly.loop_indices, co_):
                phi = abs(math.degrees(math.atan2(v.x, -(v.y - 0.010))))
                layer.data[li].uv = uv("hip", phi / 180.0, (v.z - 0.785) / 0.205)
        else:
            regions[poly.index] = c.PANTS
            ac = _leg_angle(q, sx)
            for li, v in zip(poly.loop_indices, co_):
                a = ac + wrap(_leg_angle(v, sx) - ac)
                layer.data[li].uv = uv("pants_l" if sx > 0 else "pants_r", 0.5 + a / (2 * math.pi) * 0.96, (v.z - LEG_Z[0]) / (LEG_Z[1] - LEG_Z[0]))
    me.attributes[c.REGION_ATTRIBUTE].data.foreach_set("value", regions)


class Cling:
    """Pesos de la prenda que hay debajo: lo que va apoyado se mueve con ella."""

    def __init__(self, obj):
        me = obj.data
        names = [g.name for g in obj.vertex_groups]
        self.w = [{names[g.group]: g.weight for g in v.groups if g.weight > 1e-4} for v in me.vertices]
        self.tree = KDTree(len(me.vertices))
        for v in me.vertices:
            self.tree.insert(v.co, v.index)
        self.tree.balance()

    def __call__(self, q):
        out = {}
        for _p, i, d in self.tree.find_n(q, 6):
            k = 1 / (d + 0.004)
            for n, w in self.w[i].items():
                out[n] = out.get(n, 0.0) + w * k
        total = sum(out.values())
        return dict(sorted(((n, w / total) for n, w in out.items()), key=lambda t: -t[1])[:4])


# ---------------------------------------------------------------------------
# Delantal
# ---------------------------------------------------------------------------

class Apron:
    """Superficie del delantal: `at(a, z, alto)`, con `a` de 0 (su derecha) a 1."""

    NA, NZ = 73, 44

    def __init__(self, S):
        self.zs = np.linspace(cp.HIP - 0.17, cp.TOP + 0.02, self.NZ)
        self.ph = np.radians(np.linspace(-90, 90, self.NA))
        R = np.zeros((self.NZ, self.NA))
        for i, z in enumerate(self.zs):
            for j, a in enumerate(self.ph):
                o, d = Vector((0, 0.004, z)), Vector((math.sin(a), -math.cos(a), 0))
                h = S.hit(o, d, 0.30)
                R[i, j] = (h - o).dot(d) if h is not None else 0.0
        low = self.zs < cp.HIP
        R[low] = np.maximum(R[low], R[low].max(0))                       # por debajo de la cadera cuelga recto por delante de los muslos
        for _ in range(8):
            E = np.pad(R, 1, mode="edge")
            R = np.maximum(R, (E[:-2, 1:-1] + E[2:, 1:-1] + E[1:-1, :-2] + E[1:-1, 2:]) / 4)
        for _ in range(3):
            E = np.pad(R, 1, mode="edge")
            R = (E[:-2, 1:-1] + E[2:, 1:-1] + E[1:-1, :-2] + E[1:-1, 2:] + 4 * R) / 8
        self.R = R

    def half(self, z):
        if z >= cp.WAIST:
            return math.radians(cg.lerp(66, 36, cg.smoothstep(cp.WAIST, cp.TOP - 0.050, z)))
        return math.radians(cg.lerp(66, 76, cg.smoothstep(cp.WAIST, cp.HIP, z)))

    def at(self, a, z, off=0.0):
        phi = (2 * a - 1) * self.half(z)
        zz = max(z, self.zs[0])
        x, y = np.interp(phi, self.ph, np.arange(self.NA)), np.interp(zz, self.zs, np.arange(self.NZ))
        i, j = min(int(y), self.NZ - 2), min(int(x), self.NA - 2)
        fy, fx = y - i, x - j
        R = self.R
        r = (R[i, j] * (1 - fx) + R[i, j + 1] * fx) * (1 - fy) + (R[i + 1, j] * (1 - fx) + R[i + 1, j + 1] * fx) * fy
        drop = max(0.0, cp.HIP - z)
        r += 0.0055 + 0.0085 * cg.smoothstep(cp.WAIST, cp.WAIST - 0.10, z) + 0.055 * drop + float(cp.apron_fold(np.float64(a), z)) + off
        r -= 0.0030 * math.exp(-((z - cp.WAIST) / 0.012) ** 2)
        return Vector((math.sin(phi) * r, 0.004 - math.cos(phi) * r - 0.030 * drop, z))

    def frame(self, a, z):
        """Ejes en un punto: a lo ancho, hacia arriba y hacia fuera."""
        r = (self.at(a + 0.02, z) - self.at(a - 0.02, z)).normalized()
        u = (self.at(a, z + 0.008) - self.at(a, z - 0.008)).normalized()
        n = r.cross(u).normalized()
        n = n if n.y < 0 else -n
        return r, n.cross(r) if n.cross(r).z > 0 else -n.cross(r), n


def apron_weights(cling):
    """Arriba sigue a la camisa; por debajo de la cintura pasa a la cadera y a los muslos (cada mitad al suyo)."""
    def f(q):
        if q.z >= 1.02:
            return cling(q)
        if q.z >= 0.95:
            return bd.spine_weights(q.z)
        t = cg.smoothstep(0.95, 0.78, q.z) * 0.85
        left = cg.smoothstep(-0.07, 0.07, q.x)
        return {"pelvis": 1 - t, "thigh_l": t * left, "thigh_r": t * (1 - left)}
    return f


def _patch(b, A, a0, a1, z0, z1, wf, chart, rows, cols, bulge, mouth):
    """Bolsillo cosido: pegado por los bordes, abultado en medio y con la boca algo abierta."""
    P = np.zeros((rows + 1, cols, 3))
    U = {}
    for i in range(rows + 1):
        v = min(i / (rows - 1), 1.0)
        for j in range(cols):
            u = j / (cols - 1)
            side = min(u, 1 - u)
            edge = min(cg.smoothstep(0.0, 0.09, side), cg.smoothstep(0.0, 0.10, v))
            off = 0.0008 + 0.0030 * edge + bulge * math.sin(math.pi * u) ** 0.7 * math.sin(math.pi * min(0.10 + 0.72 * v, 1.0)) + mouth * v ** 3 * math.sin(math.pi * u) ** 0.8
            if i == rows:
                off = 0.0006
            P[i, j] = tuple(A.at(cg.lerp(a0, a1, u), cg.lerp(z0, z1, v) - (0.006 if i == rows else 0), off))
            U[i, j] = uv(chart, u, v if i < rows else 0.80)
    sheet(b, P, wf, lambda i, j: U[i, j], c.ACCENT, tone=lambda i, j: 0.45 if i == rows - 1 else 1.0, out=co.OUT)


def apron(S, cling):
    A = Apron(S)
    b = c.Builder()
    wf = apron_weights(cling)
    rows, cols = 35, 37
    zs = np.concatenate([np.linspace(cp.HEM, 0.955, 17, endpoint=False), np.linspace(0.955, 1.050, 7, endpoint=False), np.linspace(1.050, cp.TOP, rows - 24)])
    P = [[A.at(j / (cols - 1), z) for j in range(cols)] for z in zs]
    V = lambda z: (z - cp.HEM) / (cp.TOP - cp.HEM)
    sheet(b, P, wf, lambda i, j: uv("apron", j / (cols - 1), V(zs[i])), c.ACCENT, out=co.OUT, back=(0.0034, lambda i, j: uv("lining", 0.5, 0.5), c.ACCENT, 0.62), rim="piping", edge=c.OUTFIT_DARK)
    # Contra la camisa el revés no se ve.
    b.bm.normal_update()
    hidden = [f for f in b.bm.faces if f.calc_center_median().z > 1.03 and f.normal.dot(co.OUT(f.calc_center_median())) < 0 and f[b.region] == c.ACCENT]
    bmesh.ops.delete(b.bm, geom=hidden, context="FACES")
    edge = [Vector(P[0][j]) for j in range(cols)] + [Vector(P[i][-1]) for i in range(1, rows)] + [Vector(P[-1][j]) for j in range(cols - 2, -1, -1)] + [Vector(P[i][0]) for i in range(rows - 2, 0, -1)]
    cord(b, edge, 0.0027, wf, sides=4, closed=True, chart="piping", region=c.OUTFIT_DARK, a_range=(0.45, 0.85))
    _patch(b, A, 0.215, 0.785, 0.700, 0.860, wf, "pocket", 9, 19, 0.0120, 0.0110)
    _patch(b, A, 0.575, 0.865, 1.085, 1.172, wf, "chest", 6, 9, 0.0050, 0.0040)
    # Nota doblada que asoma del bolsillo del peto.
    r, u, n = A.frame(0.70, 1.170)
    o = A.at(0.70, 1.168, 0.0036)
    t = math.radians(-9)
    r, u = r * math.cos(t) + u * math.sin(t), u * math.cos(t) - r * math.sin(t)
    plate(b, [(-0.019, -0.022), (0.019, -0.022), (0.019, 0.021), (0.010, 0.029), (-0.019, 0.029)], flat_on(o, r, u, n), wf, "note", c.ACCENT, 0.0014, 0.0008, rings=2, detail=1)
    return finish(b, "apron"), A


def _drape(S, pts, off, n):
    """Línea apoyada en la ropa: puntos y normales."""
    P, N = [], []
    for k in range(n):
        q = ah_curve._catmull([Vector(x) for x in pts], k / (n - 1))
        h, nn, _i, _d = S.bvh.find_nearest(q)
        nn = nn if nn.dot(q - Vector((0, 0.004, min(q.z, 1.30)))) > 0 else -nn
        P.append(h)
        N.append(nn)
    for _ in range(3):
        P = [P[0]] + [(P[k - 1] + P[k] * 2 + P[k + 1]) / 4 for k in range(1, n - 1)] + [P[-1]]
        N = [N[0]] + [(N[k - 1] + N[k] * 2 + N[k + 1]).normalized() for k in range(1, n - 1)] + [N[-1]]
    return [q + m * off for q, m in zip(P, N)], N


def ties(S, A, cling):
    """Tirantes cruzados a la espalda, cinta de la cintura y lazo."""
    b = c.Builder()
    for sx, lift in ((1, 0.0020), (-1, 0.0055)):
        corner = A.at(0.5 + sx * 0.455, cp.TOP - 0.004)
        q = [corner, (0.086 * sx, -0.076, 1.330), (0.088 * sx, -0.030, 1.376), (0.086 * sx, 0.020, 1.386), (0.076 * sx, 0.064, 1.352), (0.040 * sx, 0.090, 1.260), (-0.012 * sx, 0.092, 1.160), (-0.062 * sx, 0.086, 1.060), (-0.084 * sx, 0.080, 1.004)]
        P, N = _drape(S, q, lift, 34)
        P[0] = corner + Vector((0, -0.0006, -0.014))
        P[1] = P[1].lerp((P[0] + P[2]) / 2, 0.6) + Vector((0, -0.0025, 0))
        strap(b, P, N, 0.026, 0.0030, cling, chart="tie", region=c.OUTFIT_DARK, tile=0.30)
        o = corner + Vector((-0.004 * sx, 0, -0.012))
        r, u, n = A.frame(0.5 + sx * 0.42, cp.TOP - 0.014)
        ao.dome(b, o + n * 0.0040, (0.0075, 0.0075, 0.0036), (r, u, n), cling(o), chart="gold", region=c.ACCENT, rings=3, segs=10)
    body = co.Surface([S.body, A.obj])
    wf = lambda q: bd.spine_weights(cp.WAIST)

    def ring(z, off, tilt):
        P, N = [], []
        for k in range(44):
            a = 2 * math.pi * k / 44
            d, o = Vector((math.sin(a), -math.cos(a), 0)), Vector((0, 0.004, z + tilt * math.cos(a)))
            h = body.hit(o, d, 0.30)
            P.append((h - o).dot(d))
            N.append(d)
        r = np.array(P)
        for _ in range(6):
            r = np.maximum(r, (np.roll(r, 1) + np.roll(r, -1)) / 2)
        return [Vector((0, 0.004, z + tilt * math.cos(2 * math.pi * k / 44))) + d * (float(r[k]) + off) for k, d in enumerate(N)], N

    for z, off, tilt in ((cp.WAIST - 0.004, 0.0010, 0.003), (cp.WAIST + 0.007, 0.0034, -0.004)):
        P, N = ring(z, off, tilt)
        strap(b, P, N, 0.0235, 0.0030, wf, chart="tie", region=c.OUTFIT_DARK, closed=True)
    o = P[22] + Vector((0, 0.004, 0))
    w = bd.spine_weights(cp.WAIST)
    wb = lambda q: w
    for sx in (1, -1):
        loop = [(0.0, 0.004, 0.0), (0.024, 0.003, 0.007), (0.052, 0.005, 0.006), (0.071, 0.011, -0.002), (0.072, 0.019, -0.006), (0.054, 0.026, -0.006), (0.026, 0.022, 0.000), (0.0, 0.014, 0.0)]
        Q = [o + ah_curve._catmull([Vector((x * sx, y, z)) for x, y, z in loop], k / 13) for k in range(14)]
        M = [Vector(((q.x - o.x) - 0.040 * sx, (q.y - o.y) - 0.014, 0)).normalized() for q in Q]
        strap(b, Q, M, 0.030, 0.0022, wb, chart="tie", region=c.OUTFIT_DARK)
        strap(b, Q[::-1], [-m for m in M[::-1]], 0.029, 0.0006, wb, chart="tie", region=c.OUTFIT_DARK, tone=0.6)
        tail = [o + Vector(q) for q in ((0.002 * sx, 0.012, -0.004), (0.014 * sx, 0.016, -0.045), (0.022 * sx, 0.020, -0.095), (0.036 * sx, 0.022, -0.150 - 0.02 * sx))]
        Q = [ah_curve._catmull(tail, k / 8) for k in range(9)]
        wt = lambda q: {"pelvis": 1.0} if q.z < 0.96 else bd.spine_weights(q.z)
        strap(b, Q, [Vector((0.12 * sx * math.sin(k * 0.9), 1, 0.05)) for k in range(9)], 0.028, 0.0024, wt, chart="tie", region=c.OUTFIT_DARK)
    ao.dome(b, o + Vector((0, 0.006, 0)), (0.0135, 0.0175, 0.0170), (Vector((-1, 0, 0)), Z, Vector((0, 1, 0))), w, chart="knot", region=c.OUTFIT_DARK, rings=4, segs=12)
    return finish(b, "ties")


# ---------------------------------------------------------------------------
# Pañuelo, mangas, brazos
# ---------------------------------------------------------------------------

def kerchief(cling):
    b = c.Builder()
    cols = 44
    prof = [(-0.012, 1.366), (-0.0095, 1.388), (0.0, 1.4080), (0.005, 1.4125), (0.013, 1.4120), (0.0215, 1.4040), (0.0285, 1.3930), (0.0345, 1.3800), (0.0385, 1.3660), (0.0370, 1.3540), (0.0270, 1.3470)]
    rows = len(prof)
    P = np.zeros((rows, cols, 3))
    for j in range(cols):
        phi = 2 * math.pi * j / cols
        front = 0.5 + 0.5 * math.cos(phi)
        for i, (r, z) in enumerate(prof):
            v = 1 - i / (rows - 1)
            f = math.sin(2 * math.pi * (v * 2.6 + 0.35 * math.cos(phi) + 0.12 * math.sin(3 * phi))) * 0.0030 * (2 < i < rows - 1)
            r = r + f + 0.004 * front * i / rows
            P[i, j] = (math.sin(phi) * (0.0580 + r * 1.25), 0.012 - math.cos(phi) * ((0.0500 if math.cos(phi) > 0 else 0.0560) + r), z - 0.020 * front + 0.008 * (1 - front))

    def wf(q):
        up = cg.smoothstep(1.370, 1.420, q.z)
        side = cg.smoothstep(0.070, 0.120, abs(q.x)) * (1 - up) * 0.3
        s = "l" if q.x > 0 else "r"
        return {"neck": 0.55 * up, "spine_03": 1 - 0.55 * up - side, f"clavicle_{s}": side}

    sheet(b, P, wf, lambda i, j: uv("kerchief", j / cols, 1 - i / (rows - 1)), c.OUTFIT_DARK, closed=True, out=lambda q: Vector((q.x, q.y - 0.012, 0.02)))
    w = {"spine_03": 1.0}
    o = Vector((0.006, -0.0720, 1.3470))
    n = Vector((0.0, -1.0, 0.18)).normalized()
    for turn, ln, lift in ((-24, 0.082, 0.0), (16, 0.070, 0.0022)):
        t = math.radians(turn)
        d = Vector((math.sin(t), -0.34, -math.cos(t))).normalized()
        r = d.cross(n).normalized()
        place = lambda u, v, h, d=d, r=r, lift=lift: o + r * u + d * v + n * (h + lift + 0.0035 * math.sin(v * 60) + 0.10 * v)
        plate(b, [(-0.008, 0.0), (0.008, 0.0), (0.021, ln * 0.55), (0.004, ln), (-0.019, ln * 0.62)], place, lambda q: w, "knot", c.OUTFIT_DARK, 0.0022, 0.0030, rings=3, detail=3, box=((-0.021, ln), (0.021, 0.0)))
    ao.dome(b, o + n * 0.0010, (0.0150, 0.0125, 0.0115), (Vector((1, 0, 0)), Z, n), w, chart="kerchief", region=c.OUTFIT_DARK, rings=4, segs=12)
    return finish(b, "kerchief")


def arms(p):
    """Vuelta de la manga, antebrazo y lo que lleva en las muñecas."""
    b = c.Builder()
    skin = dict(p, arm=FOREARM)
    for sx in (1, -1):
        pts = bd.arm_points(p, sx)
        axis = lambda q, sx=sx, pts=pts: q - cg.polyline_point(pts, ao._arm_s(p, sx, q))[0]
        wf = lambda q, sx=sx: bd.arm_weights(ao._arm_s(p, sx, q), p, sx)

        def ring(s, a, r, sx=sx, pts=pts):
            _q, n, _d = ao._arm_point(skin, sx, s, a, 0.0)
            return cg.polyline_point(pts, s)[0] + n * r

        cols = 28
        prof = [(.3020, .0470), (.2900, .0555), (.2950, .0635), (.3070, .0665), (.3170, .0635), (.3200, .0590), (.3240, .0635), (.3340, .0625), (.3400, .0560), (.3360, .0440), (.3280, .0370)]
        G = [[ring(s + 0.0022 * math.sin(2 * t + 1.0 + sx), t, r + 0.0016 * math.sin(5 * t + 2 * i) * (0 < i < 9)) for t in (2 * math.pi * (j + 0.5) / cols - math.pi for j in range(cols))] for i, (s, r) in enumerate(prof)]
        sheet(b, G, wf, lambda i, j: uv("roll", j / cols, i / (len(prof) - 1)), c.OUTFIT, closed=True, out=axis)
        cols, ss = 20, (0.300, 0.322, 0.344, 0.368, 0.394, 0.420, 0.446, 0.470, 0.492)
        G = [[ao._arm_point(skin, sx, s, 2 * math.pi * j / cols - math.pi, 0.0)[0] for j in range(cols)] for s in ss]
        sheet(b, G, wf, lambda i, j: uv("arm", j / cols, (ss[i] - 0.300) / 0.196), c.SKIN, closed=True, out=axis)
        # Muñequera de cuero a la derecha y trenza de hilo a la izquierda: tapan la unión con la mano.
        prof = [(.4480, .0000), (.4470, .0040), (.4500, .0056), (.4700, .0050), (.4900, .0056), (.4935, .0040), (.4930, -.0040)]
        lo = 0.0 if sx < 0 else 0.5
        G = [[ao._arm_point(skin, sx, s, 2 * math.pi * j / cols - math.pi, off + (0.0012 * math.cos(13 * 2 * math.pi * j / cols) if sx > 0 and 1 < i < 5 else 0))[0] for j in range(cols)] for i, (s, off) in enumerate(prof)]
        sheet(b, G, wf, lambda i, j, lo=lo: uv("band", j / cols, lo + 0.02 + 0.46 * i / (len(prof) - 1)), c.BOOTS if sx < 0 else c.OUTFIT_DARK, closed=True, out=axis)
        if sx < 0:
            o, n, d = ao._arm_point(skin, sx, 0.470, 0.5, 0.0052)
            co.buckle(b, o, d.cross(n).normalized(), d, n, 0.020, 0.028, wf, 0.0016)
    return finish(b, "arms")


def hands(p):
    """Manos de los gemelos, con menos rejilla y más anchas y gruesas (los huesos no cambian)."""
    step, alba_hands.STEP = alba_hands.STEP, 0.0036
    try:
        obj = alba_hands.hands(p)
        frames = {sx: alba_hands._Hand(p, sx) for sx in (1, -1)}
    finally:
        alba_hands.STEP = step
    for v in obj.data.vertices:
        h = frames[1 if v.co.x > 0 else -1]
        r = v.co - h.w1
        axes = (h.d, h.front, h.palm)
        v.co = h.w1 + sum((e * (r.dot(e) * k) for e, k in zip(axes, HAND_SCALE)), Vector())
    return obj


# ---------------------------------------------------------------------------
# Vuelta del pantalón y botas
# ---------------------------------------------------------------------------

def hems(p):
    b = c.Builder()
    cols = 30
    prof = [(.1720, -.0010), (.1770, .0055), (.1740, .0115), (.1530, .0135), (.1330, .0125), (.1265, .0070), (.1300, -.0060)]
    for sx in (1, -1):
        wf = lambda q, sx=sx: bd.leg_weights(min(p["hip"].z - q.z, 0.745), p, sx)
        G = []
        for i, (z, off) in enumerate(prof):
            ctr = cg.polyline_point(bd.leg_points(p, sx), p["hip"].z - z)[0]
            row = []
            for j in range(cols):
                a = 2 * math.pi * j / cols - math.pi
                r = Vector((math.sin(a) * sx * 0.0630, -math.cos(a) * (0.0620 if math.cos(a) > 0 else 0.0650), 0))
                row.append(Vector((ctr.x, ctr.y, z + 0.0030 * math.sin(a * 2 + sx))) + r + r.normalized() * (off + float(cp.pants_fold(a, max(z, 0.170))) + 0.0012 * math.sin(4 * a + i)))
            G.append(row)
        sheet(b, G, wf, lambda i, j: uv("hem", j / cols, 1 - i / (len(prof) - 1)), c.PANTS, closed=True, out=lambda q, sx=sx: Vector((q.x - 0.098 * sx, q.y - 0.008, 0)))
    return finish(b, "hems")


def boots(p):
    b = c.Builder()
    ball = p["ball"].y

    def weights(q, sx):
        t = cg.smoothstep(ball + 0.025, ball - 0.020, q.y) if q.z < 0.14 else 0.0
        k = cg.smoothstep(0.110, 0.165, q.z) if q.y > -0.060 else 0.0
        return {bd.side_name("foot", sx): (1 - t) * (1 - k), bd.side_name("ball", sx): t * (1 - k), bd.side_name("calf", sx): k}

    T = np.array(co.SHAFT)[::-1]
    rings = []
    for z in np.linspace(0.196, 0.150, 5):
        rx, rf, rb = (float(curve(T[:, [0, k]], z)) for k in (1, 2, 3))
        ctr = cg.polyline_point(bd.leg_points(p, 1), p["hip"].z - z)[0]
        rings.append((Vector((0, ctr.y - rf, z)), Vector((0, ctr.y + rb, z)), rx, ctr.x))
    F = np.array(co.FOOT)
    for t in np.linspace(0, len(co.FOOT) - 1, 17):
        q = [float(curve(np.stack([np.arange(len(co.FOOT)), F[:, k]], 1), t)) for k in range(5)]
        rings.append((Vector((0, q[0], q[1])), Vector((0, q[2], q[3])), q[4] * 1.03, p["ankle"].x + co._toe_out((q[0] + q[2]) / 2)))
    acc = [0.0]
    for (f0, b0, _w, _x), (f1, b1, _w1, _x1) in zip(rings, rings[1:]):
        acc.append(acc[-1] + ((f1 - f0).length + (b1 - b0).length) / 2)
    total = acc[-1] + 0.004
    sides, n = 26, len(rings)
    for sx in (1, -1):
        wf = lambda q, sx=sx: weights(q, sx)
        P = np.zeros((n, sides, 3))
        for i, (f, bk, hw, cx) in enumerate(rings):
            low = cg.smoothstep(0.125, 0.055, (f.z + bk.z) / 2)
            ctr, e = f.lerp(bk, cg.lerp(0.47, 0.60, low)), cg.lerp(2.0, 2.5, low)
            for j in range(sides):
                a = 2 * math.pi * j / sides + math.pi
                x, y = cg.superellipse(a + math.pi / 2, hw, 1.0, e)
                q = ctr + ((f - ctr) * y if y > 0 else (bk - ctr) * -y)
                cap = 0.0022 * cg.smoothstep(-0.086, -0.094, q.y) * (q.z > 0.030)                 # puntera algo más alta
                P[i, j] = ((cx - x * (1 + cap * 10)) * sx, q.y, q.z + cap)
        out = lambda q, sx=sx: Vector((q.x - 0.099 * sx, q.y - 0.005, 0.0)) if q.z > 0.14 else Vector((q.x - 0.102 * sx, 0, q.z - 0.035))
        sheet(b, P, wf, lambda i, j: uv("boot", 0.02 + 0.96 * j / sides, 1 - acc[i] / total), c.BOOTS, closed=True, out=out)
        tq = Vector(((p["ankle"].x + co._toe_out(-0.15)) * sx, -0.1445, 0.0270))
        tip, last = b.vert(tq, wf(tq)), [b.vert(P[-1, j], wf(Vector(P[-1, j]))) for j in range(sides)]
        for j in range(sides):
            b.face((last[j], last[(j + 1) % sides], tip), c.BOOTS, 1.0, uvs=[uv("boot", 0.02 + 0.96 * j / sides, 0.01), uv("boot", 0.02 + 0.96 * (j + 1) / sides, 0.01), uv("boot", 0.5, 0.0)])
        # Lazo de los cordones.
        o = Vector((p["ankle"].x * sx, -0.0545, 0.1190))
        for sg in (1, -1):
            loop = [o, o + Vector((0.014 * sg, -0.010, 0.004)), o + Vector((0.026 * sg, -0.014, -0.004)), o + Vector((0.022 * sg, -0.013, -0.013)), o + Vector((0.004 * sg, -0.004, -0.003))]
            cord(b, [ah_curve._catmull(loop, k / 8) for k in range(9)], 0.0017, wf, sides=4, chart="lining")
            cord(b, [ah_curve._catmull([o, o + Vector((0.008 * sg, -0.014, -0.012)), o + Vector((0.017 * sg, -0.022, -0.030))], k / 4) for k in range(5)], 0.0016, wf, sides=4, chart="lining")
        co._sole(b, p, sx, wf)
    return finish(b, "boots")


# ---------------------------------------------------------------------------
# Cinturón y cosas de mercader
# ---------------------------------------------------------------------------

def _box(b, o, axes, size, wf, charts, region):
    """Caja: `charts` = (tapas, cantos)."""
    x, y, z = (a * (s / 2) for a, s in zip(axes, size))
    V = {(i, j, k): b.vert(o + x * i + y * j + z * k, wf(o)) for i in (-1, 1) for j in (-1, 1) for k in (-1, 1)}
    for ax in range(3):
        for s in (-1, 1):
            q = []
            for u, v in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                k = [0, 0, 0]
                k[ax], k[(ax + 1) % 3], k[(ax + 2) % 3] = s, u, v
                q.append(V[tuple(k)])
            b.face(q if s > 0 else q[::-1], region, 1.0, uvs=[uv(charts[0] if ax == 2 else charts[1], a, c_) for a, c_ in ((0.05, 0.05), (0.95, 0.05), (0.95, 0.95), (0.05, 0.95))])


def gear(p, S):
    b = c.Builder()
    zb = 0.950
    w = {"pelvis": 1.0}
    wf = lambda q: w

    def spot(phi, z, off):
        a = math.radians(phi)
        d, o = Vector((math.sin(a), -math.cos(a), 0)), Vector((0, 0.004, z))
        h = S.hit(o, d, 0.30)
        return o + d * ((h - o).length + off), d

    ph = np.linspace(58, 302, 40)
    P, N = zip(*[spot(a, zb, 0.0010) for a in ph])
    strap(b, P, N, 0.036, 0.0046, wf, chart="belt", tile=0.45)
    for a in (100, 180, 236):                                                       # trabillas
        o, n = spot(a, zb, 0.0054)
        strap(b, [o + Z * z - n * d for z, d in ((-0.0215, 0.006), (-0.0200, 0.0004), (0.0200, 0.0004), (0.0215, 0.006))], [n] * 4, 0.011, 0.0026, wf, chart="belt", tile=0.3)
    # Bolsa de cuero, a la derecha y atrás, con el libro de cuentas asomando.
    o, n = spot(249, zb, 0.0060)
    r = Z.cross(n).normalized()
    c0 = o + Z * -0.052 + n * 0.0040
    wb = {"pelvis": 0.85, "thigh_r": 0.15}
    ws = lambda q: wb
    co._pouch(b, c0, r, Z, n, 0.138, 0.112, 0.044, ws)
    for sg in (-1, 1):
        q = c0 + r * (0.038 * sg)
        strap(b, [q + Z * z + n * d for z, d in ((0.030, 0.052), (0.058, 0.040), (0.066, 0.014), (0.068, -0.004), (0.040, -0.008))], [n, (n + Z).normalized(), Z, (Z - n).normalized(), -n], 0.017, 0.0026, ws, chart="strap")
    for sg in (-1, 1):
        q = c0 + r * (0.038 * sg) + n * 0.0510 + Z * 0.004
        strap(b, [q + Z * z for z in (0.022, 0.010, -0.004, -0.020)], [n] * 4, 0.013, 0.0024, ws, chart="strap")
        co.buckle(b, q + Z * -0.004 + n * 0.002, r, Z, n, 0.019, 0.015, ws, 0.0013)
    t = math.radians(8)
    ru, uu = r * math.cos(t) + Z * math.sin(t), Z * math.cos(t) - r * math.sin(t)
    book = c0 + n * 0.016 + Z * 0.036 + r * 0.004
    _box(b, book, (ru, uu, n), (0.084, 0.112, 0.016), ws, ("pages", "pages"), c.ACCENT)
    for d in (0.0092, -0.0092):
        _box(b, book + n * d, (ru, uu, n), (0.090, 0.118, 0.0024), ws, ("cover", "cover"), c.OUTFIT_DARK)
    # Monedero de tela a la izquierda.
    o, n = spot(66, zb - 0.010, 0.0220)
    ctr = o + Z * -0.052
    prof = [(-0.040, 0.0005), (-0.037, 0.018), (-0.024, 0.030), (-0.004, 0.0335), (0.016, 0.0270), (0.029, 0.0140), (0.034, 0.0105), (0.041, 0.0150), (0.050, 0.0215), (0.046, 0.0120), (0.042, 0.0005)]
    wp = {"pelvis": 0.8, "thigh_l": 0.2}
    G = [[ctr + Vector((math.sin(2 * math.pi * j / 18), -0.85 * math.cos(2 * math.pi * j / 18), 0)) * (r0 * (1 + 0.08 * math.cos(9 * 2 * math.pi * j / 18) * (i > 3))) + Z * z for j in range(18)] for i, (z, r0) in enumerate(prof)]
    sheet(b, G, lambda q: wp, lambda i, j: uv("purse", j / 18, i / (len(prof) - 1)), c.OUTFIT_DARK, closed=True, out=lambda q: Vector((q.x - ctr.x, q.y - ctr.y, 0.0)))
    cord(b, [ctr + Vector((math.sin(a) * 0.0125, -math.cos(a) * 0.0108, 0.034)) for a in np.linspace(0, 2 * math.pi, 12, endpoint=False)], 0.0024, lambda q: wp, sides=4, closed=True, chart="gold")
    cord(b, [ctr + Z * 0.036 - n * 0.008, ctr + Z * 0.056 - n * 0.013, ctr + Z * 0.072 - n * 0.020], 0.0022, lambda q: wp, sides=4, chart="leather", region=c.BOOTS)
    # Balanza de mano, plegada, a la izquierda y atrás: gancho, brazo y dos platillos.
    o, n = spot(118, zb, 0.0130)
    r = Z.cross(n).normalized()
    wg = {"pelvis": 0.8, "thigh_l": 0.2}
    wh = lambda q: wg
    top = o + Z * -0.030
    cord(b, [o + Z * 0.004, o + n * 0.007 + Z * -0.008, top], 0.0018, wh, sides=4, chart="gold")
    cord(b, [top + r * x + Z * (0.006 * (1 - (x / 0.042) ** 2) - 0.004) for x in np.linspace(-0.042, 0.042, 7)], lambda t: 0.0016 + 0.0016 * math.sin(math.pi * t), wh, sides=6, chart="gold")
    for sg in (-1, 1):
        a = top + r * (0.040 * sg) - Z * 0.003
        dish = a + Z * (-0.060 - 0.006 * sg) + n * 0.004
        R = 0.0235
        for k in range(3):
            t = 2 * math.pi * k / 3 + 0.4
            cord(b, [a, dish + r * (math.cos(t) * R) + n * (math.sin(t) * R)], 0.0007, wh, sides=3, chart="lining")
        prof = [(0.0, 1.0), (-0.0045, 0.86), (-0.0085, 0.58), (-0.0100, 0.0)]
        G = [[dish + r * (math.cos(2 * math.pi * j / 14) * R * k) + n * (math.sin(2 * math.pi * j / 14) * R * k) + Z * z for j in range(14)] for z, k in prof[:3]]
        for q, chart, tone in ((G, "gold", 1.0), ([[x + Z * 0.0012 for x in g] for g in G], "gold", 0.55)):
            vs = [[b.vert(x, wg) for x in g] for g in q]
            for g0, g1 in zip(vs, vs[1:]):
                for j in range(14):
                    m = (j + 1) % 14
                    f = (g0[j], g1[j], g1[m], g0[m])
                    b.face(f if tone == 1.0 else f[::-1], c.ACCENT, tone, uvs=[uv(chart, 0.35 + 0.3 * abs(2 * j / 14 - 1), 0.5)] * 4)
            f = vs[-1]
            b.face(f if tone == 1.0 else f[::-1], c.ACCENT, tone, uvs=[uv(chart, 0.5, 0.5)] * 14)
    return finish(b, "gear")


def pieces(p, body):
    S = co.Surface([body])
    S.body = body
    cling = Cling(body)
    front, A = apron(S, cling)
    A.obj = front
    return [front, ties(S, A, cling), kerchief(cling), arms(p), hands(p), hems(p), boots(p), gear(p, S)]
