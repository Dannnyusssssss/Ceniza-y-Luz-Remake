"""Ropa de Ciro: camiseta verde azulada de manga corta, chaleco azul abierto con galones, embozo azul con pliegues, hombreras y
correas, cinturón de cuero con bolsas, brazales de placas, pantalón de trabajo con rodilleras y botas de cuero con vuelta.

Cada pieza lleva UV en su recorte de la textura (`ciro_cloth_paint.py`) y usa las herramientas de costura de `alba_outfit.py`. Los
huesos y sus pesos son los de siempre; los faldones del chaleco van con los paneles `skirt_*`.
"""

import math

import bmesh
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

import alba_hands
import alba_outfit as ao
import body as bd
import cage as cg
import ciro_cloth_paint as cp
import common as c
from alba_head import curve
from alba_outfit import cord, finish, sheet, uv

BOOT_TOP = 0.372
# Pierna con pantalón: (distancia desde la cadera, semiancho, delante, detrás). Se ahueca bajo la rodilla y se recoge en la bota.
LEG = [(0.112, 0.0800, 0.0790, 0.0860), (0.190, 0.0755, 0.0760, 0.0780), (0.270, 0.0700, 0.0690, 0.0690), (0.335, 0.0655, 0.0630, 0.0630), (0.374, 0.0620, 0.0590, 0.0590), (0.404, 0.0610, 0.0600, 0.0590), (0.434, 0.0640, 0.0600, 0.0640),
       (0.452, 0.0675, 0.0610, 0.0695), (0.470, 0.0650, 0.0590, 0.0675), (0.484, 0.0540, 0.0490, 0.0570), (0.500, 0.0470, 0.0420, 0.0510), (0.560, 0.0440, 0.0400, 0.0480)]
TORSO_LOW = [(0.800, 0.1500, 0.0800, 0.0880, 0.012, 2.3), (0.850, 0.1530, 0.0820, 0.0950, 0.014, 2.4), (0.905, 0.1470, 0.0780, 0.0880, 0.012, 2.4)]
WAIST = 0.989             # altura del cinturón
OUT = lambda q: Vector((q.x, q.y - 0.004, 0.0))


def params(p):
    q = dict(p)
    q["leg"] = LEG
    q["foot"] = None
    q["torso"] = TORSO_LOW + p["torso"][3:11] + [(1.3790, 0.0600, 0.0480, 0.0500, 0.0115, 2.0), (1.4040, 0.0470, 0.0420, 0.0430, 0.0115, 2.0), (1.4250, 0.0440, 0.0390, 0.0450, 0.0130, 2.0), (1.4450, 0.0440, 0.0380, 0.0500, 0.0160, 2.0)]
    q["arm"] = alba_hands.arm_table(p["arm"])
    return q


# ---------------------------------------------------------------------------
# Herramientas
# ---------------------------------------------------------------------------

class Surface:
    """Consulta de lo que ya está puesto: rayos desde fuera, para apoyar encima correas y placas."""

    def __init__(self, objects):
        verts, faces = [], []
        for o in objects:
            k = len(verts)
            verts += [v.co.copy() for v in o.data.vertices]
            faces += [tuple(i + k for i in q.vertices) for q in o.data.polygons]
        self.bvh = BVHTree.FromPolygons(verts, faces)

    def hit(self, center, d, reach=0.30):
        d = d.normalized()
        return self.bvh.ray_cast(center + d * reach, -d, reach)[0]


def strap(b, pts, normals, width, thick, wf, chart="strap", region=c.BOOTS, closed=False, tile=0.30, tone=1.0, shift=0.0):
    """Correa plana con cantos: sigue los puntos y mira hacia sus normales. La textura corre a lo largo (`tile` metros por vuelta)."""
    P, N = [Vector(q) for q in pts], [Vector(q).normalized() for q in normals]
    n = len(P)
    rings, length = [], [0.0]
    for a, d in zip(P, P[1:] + P[:1]):
        length.append(length[-1] + (d - a).length)
    if closed:
        tile = length[-1] / max(round(length[-1] / tile), 1)
    prof = [(-1.0, 0.0, 0.0), (-1.0, 0.62, 0.06), (-0.88, 1.0, 0.12), (0.88, 1.0, 0.88), (1.0, 0.62, 0.94), (1.0, 0.0, 1.0)]
    for i, (q, nn) in enumerate(zip(P, N)):
        a, d = (P[i - 1], P[(i + 1) % n]) if closed or 0 < i < n - 1 else ((P[0], P[1]) if i == 0 else (P[-2], P[-1]))
        t = (d - a).normalized()
        nn = (nn - t * nn.dot(t)).normalized()
        s = nn.cross(t)
        w = wf(q)
        rings.append([b.vert(q + s * (x * width / 2) + nn * (h * thick), w) for x, h, _v in prof])
    for i in range(n if closed else n - 1):
        r0, r1 = rings[i], rings[(i + 1) % n]
        u0 = ((length[i] + shift) / tile) % 1.0
        u1 = u0 + (length[i + 1] - length[i]) / tile
        if u1 > 1.0:
            u0, u1 = max(u0 - (u1 - 1.0), 0.0), 1.0
        for k in range(len(prof) - 1):
            va, vb = prof[k][2], prof[k + 1][2]
            b.face((r0[k], r1[k], r1[k + 1], r0[k + 1]), region, tone, uvs=[uv(chart, u0, va), uv(chart, u1, va), uv(chart, u1, vb), uv(chart, u0, vb)])
    if not closed:
        for r, rev in ((rings[0], False), (rings[-1], True)):
            b.face(r[::-1] if rev else r, region, 0.7, uvs=[uv(chart, 0.5, 0.05)] * len(prof))


def plate(b, outline, place, wf, chart, region, thick=0.003, bulge=0.004, rings=5, power=2.0, rim=None, rim_chart="silver", detail=6, box=None):
    """Placa con la silueta `outline` [(u, v)]: `place(u, v, alto)` la pone en su sitio; abombada hacia el centro y con canto.
    `rim`: radio del filo de metal."""
    pts = []
    for (u0, v0), (u1, v1) in zip(outline, outline[1:] + outline[:1]):
        pts += [(cg.lerp(u0, u1, k / detail), cg.lerp(v0, v1, k / detail)) for k in range(detail)]
    q = np.array(pts)
    lo, hi = (q.min(0), q.max(0)) if box is None else (np.array(box[0]), np.array(box[1]))
    mid = (q.min(0) + q.max(0)) / 2
    T = lambda r: [uv(chart, *((x - lo) / (hi - lo))) for x in r]
    n = len(q)
    vert = lambda x, h: (lambda s: b.vert(s, wf(s)))(place(float(x[0]), float(x[1]), h))
    base = [vert(x, 0.0) for x in q]
    rows, spots = [[vert(x, thick) for x in q]], [q]
    for i in range(1, rings):
        s = 1 - i / rings
        r = mid + (q - mid) * s
        rows.append([vert(x, thick + bulge * (1 - s ** power)) for x in r])
        spots.append(r)
    heart = vert(mid, thick + bulge)
    for k in range(n):
        m = (k + 1) % n
        b.face((base[k], base[m], rows[0][m], rows[0][k]), region, 0.85, uvs=[T(q[[k]])[0], T(q[[m]])[0], T(q[[m]])[0], T(q[[k]])[0]])
        for (r0, s0), (r1, s1) in zip(zip(rows, spots), zip(rows[1:], spots[1:])):
            b.face((r0[k], r0[m], r1[m], r1[k]), region, 1.0, uvs=T([s0[k], s0[m], s1[m], s1[k]]))
        b.face((rows[-1][k], rows[-1][m], heart), region, 1.0, uvs=T([spots[-1][k], spots[-1][m], mid]))
    if rim:
        cord(b, [place(float(x), float(y), thick) for x, y in q], rim, wf, sides=6, closed=True, chart=rim_chart)


def flat_on(o, right, up, n):
    """Colocación plana en metros sobre un punto."""
    return lambda u, v, h: o + right * u + up * v + n * h


def rounded(w, h, r=0.25, n=5):
    """Rectángulo de esquinas redondas, en metros."""
    k = min(w, h) * r
    out = []
    for cx, cy, a0 in ((w / 2 - k, h / 2 - k, 0), (-w / 2 + k, h / 2 - k, 90), (-w / 2 + k, -h / 2 + k, 180), (w / 2 - k, -h / 2 + k, 270)):
        out += [(cx + k * math.cos(math.radians(a0 + 90 * i / n)), cy + k * math.sin(math.radians(a0 + 90 * i / n))) for i in range(n + 1)]
    return out


def disc(r, n=28):
    return [(r * math.cos(2 * math.pi * k / n), r * math.sin(2 * math.pi * k / n)) for k in range(n)]


def buckle(b, o, right, up, n, w, h, wf, r=0.0016):
    """Hebilla de marco con su púa."""
    loop = [o + right * x + up * y + n * 0.0030 for x, y in rounded(w, h, 0.22, 3)]
    cord(b, loop, r, wf, sides=6, closed=True, chart="silver")
    cord(b, [o + right * x + n * 0.0036 for x in (-w / 2, 0.0, w * 0.42)], r * 0.75, wf, sides=5, chart="silver")


# ---------------------------------------------------------------------------
# Cuerpo base
# ---------------------------------------------------------------------------

LEG_Z = (0.330, 0.800)


def base_body(p):
    """Cuerpo con el pantalón holgado; sin pies (van en la bota)."""
    q = params(p)
    b = c.Builder()
    loops, _neck = bd.build_torso(b, q)
    joints = {}
    for sx in (1, -1):
        bd.build_arm(b, q, sx, loops[("arm", sx)])
        joints[sx] = bd.finger_joints(q, sx)
        bd.build_leg(b, q, sx, loops[("leg", sx)])
    bmesh.ops.recalc_face_normals(b.bm, faces=b.bm.faces)
    ao._outward(b.bm)
    obj = b.to_object("body")
    c.subdivide(obj, 2)
    return obj, joints


def _folds(q, sx):
    """Relieve de las arrugas del pantalón a una altura y un ángulo (0 delante, + hacia fuera)."""
    a = math.atan2((q.x - 0.093 * sx) * sx, -q.y)
    z = q.z
    low = cg.smoothstep(0.480, 0.420, z) * cg.smoothstep(0.385, 0.405, z)
    h = low * 0.0050 * math.sin(z * 150 + 2.2 * math.sin(a * 2 + sx) + 1.3 * math.cos(a))
    back = max(0.0, -math.cos(a)) * math.exp(-((z - 0.500) / 0.045) ** 2)
    h += back * 0.0045 * math.sin(z * 190 + 1.5 * a)
    h += 0.0030 * math.exp(-((z - 0.585) / 0.035) ** 2) * math.sin(z * 120 + 2.6 * a)
    hip = cg.smoothstep(0.70, 0.80, z) * cg.smoothstep(0.90, 0.82, z) * max(0.0, math.cos(a + 0.7))
    return h + hip * 0.0035 * math.sin((z - 0.35 * a * 0.09) * 130 + a * 3)


def dress_body(obj, p):
    """Zonas y UV: brazos de piel, hombros de camiseta y pantalón con arrugas. Quita lo que no se ve nunca."""
    me = obj.data
    move = {}
    for v in me.vertices:
        if v.co.z < 0.90:
            sx = 1 if v.co.x > 0 else -1
            r = Vector((v.co.x - 0.090 * sx * cg.smoothstep(0.90, 0.78, v.co.z), v.co.y, 0.0))
            if r.length > 1e-4:
                k = cg.smoothstep(0.0, 0.03, abs(v.co.x)) if v.co.z > 0.76 else 1.0
                move[v.index] = r.normalized() * (_folds(v.co, sx) * k)
    for i, d in move.items():
        me.vertices[i].co += d
    bm = bmesh.new()
    bm.from_mesh(me)
    gone = []
    for f in bm.faces:
        q = f.calc_center_median()
        arm = q.z > 0.80 and abs(q.x) > 0.17
        s = ao._arm_s(p, 1 if q.x > 0 else -1, q)
        if (arm and s > 0.345) or (abs(q.x) < 0.10 and q.z > 1.392) or (not arm and 0.955 < q.z < 1.14) or q.z < BOOT_TOP - 0.020:
            gone.append(f)
    bmesh.ops.delete(bm, geom=gone, context="FACES")
    bm.to_mesh(me)
    bm.free()
    regions = c.face_values(obj, c.REGION_ATTRIBUTE)
    layer = me.uv_layers.active or me.uv_layers.new(name=c.UV_NAME)
    wrap = lambda a: (a + math.pi) % (2 * math.pi) - math.pi
    for poly in me.polygons:
        q = poly.center
        sx = 1 if q.x > 0 else -1
        co = [me.vertices[i].co for i in poly.vertices]
        if q.z > 0.95:
            s = ao._arm_s(p, sx, q)
            if abs(q.x) > 0.17 and s > 0.125:
                regions[poly.index] = c.SKIN
                pts = bd.arm_points(p, sx)

                def turn(v, sx=sx, pts=pts):
                    sv = ao._arm_s(p, sx, v)
                    d, ax, ay = bd._arm_frame(pts, sv, sx)
                    r = v - cg.polyline_point(pts, sv)[0]
                    return math.atan2(r.dot(ax), r.dot(-ay if sx > 0 else ay)), sv

                ac = turn(q)[0]
                for li, v in zip(poly.loop_indices, co):
                    a, sv = turn(v)
                    layer.data[li].uv = uv("arm", 0.5 + (ac + wrap(a - ac)) / (2 * math.pi) * 0.96, (sv - 0.10) / 0.26)
                continue
            regions[poly.index] = c.OUTFIT
            for li in poly.loop_indices:
                layer.data[li].uv = uv("shirt", 0.7, 0.60)
            continue
        regions[poly.index] = c.PANTS
        if q.z > 0.79:
            for li, v in zip(poly.loop_indices, co):
                phi = abs(math.degrees(math.atan2(v.x, -(v.y - 0.010))))
                layer.data[li].uv = uv("hip", phi / 180.0, (v.z - 0.785) / 0.175)
            continue
        cx = 0.090 * sx
        ac = math.atan2((q.x - cx) * sx, -q.y)
        for li, v in zip(poly.loop_indices, co):
            a = ac + wrap(math.atan2((v.x - cx) * sx, -v.y) - ac)
            layer.data[li].uv = uv("pants_l" if sx > 0 else "pants_r", 0.5 + a / (2 * math.pi) * 0.96, (v.z - LEG_Z[0]) / (LEG_Z[1] - LEG_Z[0]))
    me.attributes[c.REGION_ATTRIBUTE].data.foreach_set("value", regions)


# ---------------------------------------------------------------------------
# Camiseta y chaleco
# ---------------------------------------------------------------------------

def tail_weights(q):
    """Faldones: rígidos con la cadera hasta debajo del cinturón y sueltos hacia el bajo."""
    if q.z > 0.955:
        return bd.spine_weights(q.z)
    return ao.skirt_weights(Vector((q.x, q.y, q.z + 0.035)))


def body_weights(q):
    """Tronco: columna y, arriba a los lados, algo de la clavícula, como el cuerpo."""
    w = tail_weights(q)
    side = cg.smoothstep(0.070, 0.135, abs(q.x)) * cg.smoothstep(1.20, 1.30, q.z)
    if side <= 0:
        return w
    s = "l" if q.x > 0 else "r"
    out = {n: v * (1 - 0.42 * side) for n, v in w.items()}
    out[f"clavicle_{s}"] = out.get(f"clavicle_{s}", 0) + 0.34 * side
    out[f"upperarm_{s}"] = 0.08 * side
    return out


def loose(phi, z):
    """Holgura de la tela sobre el cuerpo: se abolsa sobre el cinturón y se abre en el bajo."""
    h = 0.0050 + 0.0110 * math.exp(-((z - 1.052) / 0.028) ** 2) + 0.0030 * cg.smoothstep(1.10, 1.20, z)
    h += 0.0125 * cg.smoothstep(0.965, 0.880, z)
    a = math.radians(phi)
    h += 0.0022 * math.exp(-((z - 1.062) / 0.045) ** 2) * math.sin(a * 9 + z * 60)
    return h - 0.0030 * math.exp(-((z - WAIST) / 0.022) ** 2)


V_CUT = 1.264             # fondo de la abertura del cuello


def shirt(p, T):
    b = c.Builder()
    cols, rows = 108, 40
    zs = np.linspace(1.372, 0.898, rows)
    P = [[T.point(360 * j / cols - 180, z, loose(360 * j / cols - 180, z) - 0.0035) for j in range(cols)] for z in zs]
    U = lambda i, j: uv("shirt", j / cols, (zs[i] - 0.898) / 0.474)
    sheet(b, P, body_weights, U, c.OUTFIT, closed=True, out=OUT, back=(0.0024, lambda i, j: uv("shirt", 0.7, 0.6), c.OUTFIT, 0.55), rim="pale")
    # Mangas: cortas y anchas, con el bajo vuelto.
    for sx in (1, -1):
        axis = lambda q, sx=sx: q - cg.polyline_point(bd.arm_points(p, sx), ao._arm_s(p, sx, q))[0]
        cols, ss = 64, np.linspace(0.004, 0.212, 26)
        G, W = np.zeros((len(ss), cols, 3)), {}
        for i, s in enumerate(ss):
            off = float(np.interp(s, [0.0, 0.022, 0.050, 0.10, 0.16, 0.212], [-0.0170, -0.0030, 0.0070, 0.0135, 0.0200, 0.0250]))
            for j in range(cols):
                a = 2 * math.pi * j / cols
                fold = 0.0030 * cg.smoothstep(0.03, 0.15, s) * math.sin(3 * a + 9 * s + 0.6) + 0.0016 * math.sin(5 * a - 22 * s) * cg.smoothstep(0.02, 0.1, s)
                q, r, _d = ao._arm_point(p, sx, s, a, 0.0)
                hang = 0.007 * max(0.0, -r.z) * cg.smoothstep(0.05, 0.2, s)
                G[i, j] = tuple(q + r * (off + fold + hang))
                W[tuple(round(v, 6) for v in Vector(G[i, j]))] = bd.arm_weights(s, p, sx)
        wf = lambda q, W=W: W[tuple(round(v, 6) for v in q)]
        sheet(b, G, wf, lambda i, j: uv("sleeve", j / cols, 1 - i / (len(ss) - 1)), c.OUTFIT, closed=True, out=axis, back=(0.0026, lambda i, j: uv("shirt", 0.7, 0.6), c.OUTFIT, 0.50), rim="pale")
    return finish(b, "shirt")


def hem(phi):
    a = abs((phi + 180) % 360 - 180)
    return float(np.interp(a, [0, 18, 50, 90, 130, 180], [0.868, 0.872, 0.894, 0.902, 0.886, 0.872]))


def _open_angle(T, z):
    """Ángulo del borde delantero del chaleco: a 46 mm del centro."""
    lo, hi = 0.0, 60.0
    for _ in range(16):
        m = (lo + hi) / 2
        lo, hi = (m, hi) if T.point(m, z, 0.012).x < 0.0455 else (lo, m)
    return lo


def _arm_angle(z, back=False):
    """Hasta dónde llega el paño por el lado: la costura abajo y la sisa arriba."""
    return float(np.interp(z, [1.175, 1.200, 1.235, 1.290, 1.366], [90, 84, 72, 63, 56 if not back else 58]))


VEST_Z = (0.868, 1.368)


def vest(p, T):
    b = c.Builder()
    inner = (0.0032, lambda i, j: uv("under", 0.5, 0.5), c.OUTFIT_DARK, 0.62)
    rows = 46
    for sx in (1, -1):
        for back in (False, True):
            cols = 25
            P, tex = np.zeros((rows, cols, 3)), {}
            for i in range(rows):
                for j in range(cols):
                    u = j / (cols - 1)
                    v = i / (rows - 1)
                    z0 = cg.lerp(0.880, VEST_Z[1], v)
                    end = _arm_angle(z0, back)
                    phi = cg.lerp(_open_angle(T, z0), end, u) if not back else cg.lerp(180.0, 180.0 - end, u)
                    z = cg.lerp(hem(phi), VEST_Z[1], v)
                    q = T.point(phi, z, loose(phi, z) + 0.0045 + 0.0025 * cg.smoothstep(0.98, 0.88, z))
                    P[i, j] = (q.x * sx, q.y, q.z)
                    tex[i, j] = uv("vest_b" if back else "vest_f", u, v)
            sheet(b, P, body_weights, lambda i, j, tex=tex: tex[i, j], c.OUTFIT_DARK, out=OUT, back=inner, edge=c.OUTFIT_DARK, rim="under")
            # Vivo de plata en la sisa.
            top = [i for i in range(rows) if P[i, -1, 2] > 1.185]
            cord(b, [Vector(P[i, -1]) + OUT(Vector(P[i, -1])).normalized() * 0.0012 for i in top], 0.0024, body_weights, sides=6, chart="silver", region=c.ACCENT)
    # Pasadores del pecho: lengüeta azul con dos rombos de metal.
    for sx in (1, -1):
        for x, w, h, chart, reg, lift in ((0.0660, 0.040, 0.0170, "tab", c.CLOTH, 0.0), (0.0440, 0.0170, 0.0270, "stud", c.ACCENT, 0.0014), (0.0880, 0.0170, 0.0270, "stud", c.ACCENT, 0.0014)):
            o = _chest(T, x * sx, 1.243, 0.0145 + lift)
            n = _chest_normal(T, x * sx, 1.243)
            r = Vector((0, 0, 1)).cross(n).normalized()
            k = 1 if x > 0.066 else -1
            shape = rounded(w, h, 0.15, 2) if chart == "tab" else [(k * sx * a * w / 2 * _sgn(r, sx), v * h / 2) for a, v in ((1.0, 0), (0.1, 1), (-0.8, 1), (-0.8, -1), (0.1, -1))]
            plate(b, shape, flat_on(o, r, n.cross(r), n), body_weights, chart, reg, 0.0026, 0.0010, rings=3, rim=0.0011 if chart == "stud" else None)
    return finish(b, "vest")


def _sgn(r, sx):
    return 1 if r.x * 1 > 0 else -1


def _chest(T, x, z, off):
    lo, hi = 0.0, 80.0
    for _ in range(16):
        m = (lo + hi) / 2
        lo, hi = (m, hi) if T.point(m, z, off).x < abs(x) else (lo, m)
    q = T.point(lo, z, off + loose(lo, z) - 0.006)
    return Vector((math.copysign(q.x, x), q.y, q.z))


def _chest_normal(T, x, z):
    a, d = _chest(T, x + 0.006, z, 0.012), _chest(T, x - 0.006, z, 0.012)
    n = (a - d).cross(Vector((0, 0, 1))).normalized()
    return n if n.y < 0 else -n


# ---------------------------------------------------------------------------
# Embozo
# ---------------------------------------------------------------------------

def scarf(S):
    """Bufanda cerrada en tubo: cuello alto que dobla, y vueltas que caen en pico delante y detrás."""
    b = c.Builder()
    cols, rows = 144, 44
    ang = [-20, 0, 25, 60, 90, 130, 180, 200]
    rim = lambda a: float(curve(list(zip(ang, [1.4195, 1.4180, 1.4230, 1.4360, 1.4480, 1.4560, 1.4590, 1.4591])), a))
    low = lambda a: float(curve(list(zip(ang, [1.3060, 1.3030, 1.3130, 1.3420, 1.3580, 1.3420, 1.3130, 1.3129])), a))
    # (fracción entre el borde de arriba (0) y el bajo (1), semiancho, delante, detrás)
    prof = np.array([(0.34, .0600, .0480, .0560), (0.12, .0680, .0560, .0640), (0.02, .0760, .0640, .0710), (-0.02, .0830, .0715, .0780), (0.05, .0890, .0775, .0850), (0.18, .0940, .0820, .0920), (0.30, .0990, .0850, .0990),
                     (0.42, .1060, .0890, .1020), (0.55, .1140, .0935, .1070), (0.70, .1210, .0970, .1110), (0.86, .1250, .0990, .1125), (0.97, .1245, .0980, .1110), (1.02, .1200, .0945, .1070), (0.98, .1120, .0880, .1000)])
    x = np.linspace(0, len(prof) - 1, rows)
    C = np.stack([curve(np.stack([np.arange(len(prof)), prof[:, k]], 1), x) if k else np.interp(x, np.arange(len(prof)), prof[:, 0]) for k in range(4)], 1)
    P = np.zeros((rows, cols, 3))
    for j in range(cols):
        phi = 2 * math.pi * j / cols
        a = abs((math.degrees(phi) + 180) % 360 - 180)
        for i in range(rows):
            f, rx, rf, rb = C[i]
            z = cg.lerp(rim(a), low(a), f)
            on = cg.smoothstep(3.5, 6.0, x[i]) * cg.smoothstep(13.0, 11.6, x[i])
            # Pliegues: caen en diagonal desde los hombros hacia el centro.
            t = float(cp.scarf_phase(j / cols, f))
            fold = on * (0.0068 * math.sin(2 * math.pi * t) + 0.0028 * math.sin(4 * math.pi * t + 2 * math.sin(phi)))
            q = Vector((math.sin(phi) * (rx + fold), 0.012 - math.cos(phi) * ((rf if math.cos(phi) > 0 else rb) + fold), z + 0.0035 * on * math.cos(2 * math.pi * t)))
            P[i, j] = tuple(q)
    # Descansa sobre los hombros: sube lo que quedaría dentro de la ropa.
    lift = np.zeros((rows, cols))
    for i in range(rows):
        if x[i] < 5:
            continue
        for j in range(cols):
            q = Vector(P[i, j])
            top = S.bvh.ray_cast(Vector((q.x, q.y, 1.50)), Vector((0, 0, -1)))[0]
            if top is not None:
                lift[i, j] = max(0.0, top.z + 0.0060 - q.z) if top.z < 1.415 else 0.0
    lift = np.maximum(lift, lift.max(0) * np.interp(x, [4, 9], [0.0, 0.85])[:, None])           # cada vuelta sube entera
    for _ in range(30):
        blur = (np.roll(lift, 1, 1) + np.roll(lift, -1, 1) + np.vstack([lift[:1], lift[:-1]]) + np.vstack([lift[1:], lift[-1:]]) + 2 * lift) / 6
        lift = np.maximum(lift, blur)
    P[:, :, 2] += lift

    def wf(q):
        up = cg.smoothstep(1.345, 1.440, q.z)
        side = cg.smoothstep(0.075, 0.135, abs(q.x)) * (1 - up)
        s = "l" if q.x > 0 else "r"
        return {"neck": 0.55 * up, "spine_03": 1 - 0.55 * up - 0.35 * side, f"clavicle_{s}": 0.35 * side}

    sheet(b, P, wf, lambda i, j: uv("scarf", j / cols, 1 - i / (rows - 1)), c.CLOTH, closed=True, out=lambda q: Vector((q.x, q.y - 0.012, 0.02)))
    return finish(b, "scarf")


# ---------------------------------------------------------------------------
# Hombreras y correas
# ---------------------------------------------------------------------------

def shoulders(S):
    b = c.Builder()
    AX = lambda x: Vector((x, 0.006, 1.300 - 0.30 * max(0.0, abs(x) - 0.150)))
    for sx in (1, -1):
        s = "l" if sx > 0 else "r"

        def wf(q, s=s):
            """Por dentro va con el tronco y por fuera cae con el brazo."""
            k = cg.smoothstep(0.095, 0.195, abs(q.x))
            return {"spine_03": 0.40 * (1 - k), f"clavicle_{s}": 0.60 - 0.12 * k, f"upperarm_{s}": 0.52 * k}

        na, nx = 41, 13
        xs, angs = np.linspace(0.080, 0.190, nx), np.radians(np.linspace(-88, 88, na))       # - delante, + detrás
        R = np.zeros((na, nx))
        for i, a in enumerate(angs):
            for j, x in enumerate(xs):
                d = Vector((0, math.sin(a), math.cos(a)))
                h = S.hit(AX(x * sx), d, 0.20)
                R[i, j] = (h - AX(x * sx)).dot(d) if h is not None else np.nan
        R = np.where(np.isnan(R), np.nanmean(R), R)
        for _ in range(4):
            E = np.pad(R, 1, mode="edge")
            R = np.maximum(R, (E[:-2, 1:-1] + E[2:, 1:-1] + E[1:-1, :-2] + E[1:-1, 2:]) / 4)

        def at(a, x, off, R=R, sx=sx):
            i = np.interp(a, angs, np.arange(na))
            j = np.interp(x, xs, np.arange(nx))
            i0, j0 = min(int(i), na - 2), min(int(j), nx - 2)
            fi, fj = i - i0, j - j0
            r = (R[i0, j0] * (1 - fi) + R[i0 + 1, j0] * fi) * (1 - fj) + (R[i0, j0 + 1] * (1 - fi) + R[i0 + 1, j0 + 1] * fi) * fj
            d = Vector((0, math.sin(a), math.cos(a)))
            return AX(x * sx) + d * (r + off)

        # Placa: de delante a atrás por encima del hombro, con el borde de fuera algo levantado.
        P = np.zeros((na, nx, 3))
        for i in range(na):
            t = angs[i]
            k = abs(t) / angs[-1]
            for j in range(nx):
                u = j / (nx - 1)
                reach = 0.190 - 0.024 * k ** 2
                P[i, j] = tuple(at(t * (1 - 0.20 * (1 - u)), cg.lerp(0.080, reach, u), 0.0068 + 0.0040 * u))
        sheet(b, P, wf, lambda i, j: uv("plate", i / (na - 1), j / (nx - 1)), c.OUTFIT_DARK, out=lambda q: Vector((0, q.y, q.z - 1.28)), back=(0.0030, lambda i, j: uv("under", 0.5, 0.5), c.OUTFIT_DARK, 0.5), rim="silver")
        edge = [Vector(P[0, j]) for j in range(nx)] + [Vector(P[i, -1]) for i in range(1, na)] + [Vector(P[-1, j]) for j in range(nx - 2, -1, -1)]
        cord(b, edge, 0.0034, wf, sides=6, chart="silver", region=c.ACCENT)
        # Correa de cuero por encima y, a cada lado, lengüeta azul con punta de metal.
        A = np.radians(np.linspace(-70, 70, 34))
        nrm = lambda a: Vector((0.0, math.sin(a), math.cos(a)))
        strap(b, [at(a, 0.114, 0.0110) for a in A], [nrm(a) for a in A], 0.034, 0.0036, wf)
        for sg in (-1, 1):
            f = lambda k, off, sg=sg: at(math.radians(sg * k), 0.110, off)
            o0, o1 = f(62, 0.0165), f(87, 0.0165)
            down = Vector((0, 0, -1)) * 0.96 + Vector((-0.10 * sx, 0, 0))
            hang = [o0, o0.lerp(o1, 0.5) + Vector((0, sg * 0.002, 0)), o1, o1 + down * 0.012, o1 + down * 0.022]
            nn = Vector((0, sg, 0.12))
            strap(b, hang, [nn.lerp(nrm(math.radians(sg * 62)), 0.6), nn, nn, nn, nn], 0.0235, 0.0036, wf, chart="tab", region=c.CLOTH, tile=0.075)
            r = Vector((0, 0, 1)).cross(nn).normalized()
            up = -down.normalized()
            tip = o1 + down * 0.022 + nn.normalized() * 0.0008
            plate(b, [(-0.0155, 0.011), (0.0155, 0.011), (0.0155, -0.004), (0.0, -0.021), (-0.0155, -0.004)], flat_on(tip, r, up, nn.normalized()), wf, "stud", c.ACCENT, 0.0044, 0.0012, rings=3, rim=0.0014)
            top = o0 + nn.normalized() * 0.0014
            plate(b, [(0.0, 0.015), (0.0145, 0.004), (0.0145, -0.006), (-0.0145, -0.006), (-0.0145, 0.004)], flat_on(top, r, (nrm(math.radians(sg * 62)).cross(r) * (1 if nrm(math.radians(sg * 62)).cross(r).z > 0 else -1)).normalized(), nrm(math.radians(sg * 62))), wf, "tab",
                  c.CLOTH, 0.0040, 0.0010, rings=3, rim=0.0016)
    return finish(b, "shoulders")


# ---------------------------------------------------------------------------
# Cinturón, correas de la cadera y bolsas
# ---------------------------------------------------------------------------

def belt(p, S, legs):
    b = c.Builder()
    w = bd.spine_weights(0.96)
    wf = lambda q: w

    def ring(phi, z, off, S=S):
        a = math.radians(phi)
        d = Vector((math.sin(a), -math.cos(a), 0))
        o = Vector((0, 0.004, z))
        h = S.hit(o, d, 0.30)
        r = (h - o).length if h is not None else 0.14
        return o + d * (r + off), d

    def path(fn, a0, a1, n, off, closed=False, S=S):
        ph = np.linspace(a0, a1, n, endpoint=not closed)
        q = [ring(float(a), fn(float(a)), 0.0, S) for a in ph]
        r = np.array([(x - Vector((0, 0.004, x.z))).length for x, _d in q])
        for _ in range(6):
            r = np.maximum(r, (np.roll(r, 1) + np.roll(r, -1)) / 2) if closed else np.maximum(r, np.convolve(np.pad(r, 1, mode="edge"), [0.5, 0, 0.5], "valid"))
        return [Vector((0, 0.004, x.z)) + d * (float(k) + off) for (x, d), k in zip(q, r)], [d for _x, d in q]

    P, N = path(lambda a: WAIST, 0, 360, 96, 0.0030, True)
    strap(b, P, N, 0.0370, 0.0052, wf, chart="belt", closed=True, tile=0.45)
    at = lambda phi, h=0.0: (P[int(round(phi / 360 * 96)) % 96] + N[int(round(phi / 360 * 96)) % 96] * (0.0052 + h), N[int(round(phi / 360 * 96)) % 96])
    Z = Vector((0, 0, 1))
    for phi in (34, 53, 307, 326, 146, 214):                    # trabillas
        o, n = at(phi)
        strap(b, [o + Z * z - n * d for z, d in ((-0.0225, 0.007), (-0.0205, 0.0004), (0.0, -0.0002), (0.0205, 0.0004), (0.0225, 0.007))], [n] * 5, 0.0110, 0.0030, wf, tile=0.2)
    # Hebilla redonda de bronce con dos alas.
    o, n = at(0)
    X = Vector((1, 0, 0))
    for sg in (1, -1):
        plate(b, [(sg * 0.020, 0.022), (sg * 0.038, 0.019), (sg * 0.044, 0.007), (sg * 0.040, 0.0), (sg * 0.044, -0.007), (sg * 0.038, -0.019), (sg * 0.020, -0.022)], flat_on(o, X, Z, n), wf, "gold", c.ACCENT, 0.0040, 0.0020, rings=3, rim=0.0016, rim_chart="gold")
    plate(b, disc(0.0305), flat_on(o + n * 0.0020, X, Z, n), wf, "buckle", c.ACCENT, 0.0060, 0.0030, rings=5, rim=0.0030, rim_chart="gold", detail=2)
    cord(b, [o + n * 0.0100 + X * x + Z * z for x, z in disc(0.0190, 36)], 0.0014, wf, sides=5, closed=True)
    ao.dome(b, o + n * 0.0104, (0.0082, 0.0082, 0.0058), (X, Z, n), w, chart="gold", region=c.ACCENT)
    # Punta del cinturón.
    o, n = at(60)
    r = Z.cross(n).normalized()
    plate(b, [(-0.010, 0.0175), (0.006, 0.0175), (0.020, 0.0), (0.006, -0.0175), (-0.010, -0.0175)], flat_on(o - n * 0.0004, r, Z, n), wf, "leather", c.BOOTS, 0.0024, 0.0004, rings=3, rim=0.0015, rim_chart="gold")
    # Correas cruzadas por debajo.
    low = lambda a: WAIST - 0.0185 - 0.0300 * math.sin(math.radians(min(max((a - 4) / 172 * 180, 0), 180))) ** 0.55
    for sg in (1, -1):
        Q, M = path(lambda a: low(abs(a)), sg * 4, sg * 176, 60, 0.0022 + (0.0012 if sg > 0 else 0))
        strap(b, Q, M, 0.0200, 0.0040, wf)
        for k in (17, 43):
            t = (Q[k + 1] - Q[k - 1]).normalized()
            up = M[k].cross(t).normalized()
            plate(b, rounded(0.0100, 0.0250, 0.15, 2), flat_on(Q[k] + M[k] * 0.0022, t, up, M[k]), wf, "stud", c.ACCENT, 0.0036, 0.0006, rings=3, rim=0.0010)
        # Lazo que cuelga sobre el muslo: sale de debajo del faldón, baja por delante y vuelve por detrás.
        s = "l" if sg > 0 else "r"
        wl = lambda q, s=s: {"pelvis": 0.45, f"thigh_{s}": 0.55}
        drop = lambda a: 0.905 - 0.118 * math.sin(math.radians((a - 42) / 96 * 180)) ** 0.55
        Q, M = path(lambda a: drop(abs(a)), sg * 42, sg * 138, 50, 0.0030, S=legs)
        strap(b, Q, M, 0.0230, 0.0040, wl)
        # Bolsas.
        for phi, wd, ht, dp in ((84, 0.048, 0.074, 0.028), (126, 0.056, 0.070, 0.032)):
            o, n = at(phi if sg > 0 else 360 - phi)
            r = Z.cross(n).normalized()
            c0 = o - n * 0.006 + Z * (-0.024)
            _pouch(b, c0, r, Z, n, wd, ht, dp, wf)
    return finish(b, "belt")


def _pouch(b, o, r, up, n, w, h, d, wf):
    """Bolsa de cuero: caja redondeada con solapa y botón."""
    shape = rounded(w, h, 0.20, 4)
    prev = None
    for k, (depth, grow, v) in enumerate(((0.0, 0.94, 0.0), (0.18, 1.0, 0.0), (0.78, 1.0, 0.0), (0.94, 0.95, 0.0), (1.0, 0.86, 0.0))):
        row = [(o + r * (x * grow) + up * (y * grow - 0.10 * d * (1 - depth)) + n * (depth * d), (0.5 + x * grow / w, 0.5 + y * grow / h)) for x, y in shape]
        row = [(b.vert(q, wf(q)), t) for q, t in row]
        if prev:
            for i in range(len(row)):
                m = (i + 1) % len(row)
                side = k < 3
                b.face((prev[i][0], prev[m][0], row[m][0], row[i][0]), c.BOOTS, 0.86 if side else 1.0, uvs=[uv("leather", 0.3 + 0.2 * (i % 2), 0.4)] * 4 if side else [uv("pouch", *t) for t in (prev[i][1], prev[m][1], row[m][1], row[i][1])])
        prev = row
    b.face([q for q, _t in prev], c.BOOTS, 1.0, uvs=[uv("pouch", *t) for _q, t in prev])
    # Solapa.
    fl = [(-w * 0.53, h * 0.52), (w * 0.53, h * 0.52), (w * 0.53, h * 0.10), (w * 0.44, -h * 0.02), (-w * 0.44, -h * 0.02), (-w * 0.53, h * 0.10)]
    plate(b, fl, flat_on(o + n * (d * 0.985), r, up, n), wf, "flap", c.BOOTS, 0.0030, 0.0012, rings=3)
    ao.dome(b, o + n * (d + 0.0040) + up * (h * 0.09), (0.0038, 0.0038, 0.0026), (r, up, n), wf(o), chart="gold", region=c.ACCENT, rings=3, segs=10)
    strap(b, [o + up * (h * 0.50) + n * (-0.002 + d * t) + up * (0.006 * math.sin(math.pi * t)) for t in np.linspace(0, 1, 6)], [up] * 6, w * 0.98, 0.0022, wf, chart="leather", tile=0.2)


# ---------------------------------------------------------------------------
# Brazales
# ---------------------------------------------------------------------------

def bracers(p):
    b = c.Builder()
    for sx in (1, -1):
        pt = lambda s, a, off, sx=sx: ao._arm_point(p, sx, s, a, off)[0]
        wf = lambda q, sx=sx: bd.arm_weights(ao._arm_s(p, sx, q), p, sx)
        axis = lambda q, sx=sx: q - cg.polyline_point(bd.arm_points(p, sx), ao._arm_s(p, sx, q))[0]
        cols = 48
        prof = [(0.3060, 0.0030), (0.3030, 0.0100), (0.3080, 0.0125), (0.3300, 0.0110), (0.3600, 0.0092), (0.4000, 0.0080), (0.4400, 0.0076), (0.4700, 0.0080), (0.4920, 0.0090), (0.4955, 0.0080), (0.4940, 0.0030)]
        P = [[pt(s, 2 * math.pi * j / cols, off) for j in range(cols)] for s, off in prof]
        sheet(b, P, wf, lambda i, j: uv("bracer", j / cols, 1 - (prof[i][0] - 0.303) / 0.193), c.OUTFIT_DARK, closed=True, out=axis)
        for s, off in ((0.3420, 0.0102), (0.4520, 0.0076)):
            A = [2 * math.pi * k / 40 for k in range(40)]
            strap(b, [pt(s, a, off) for a in A], [axis(pt(s, a, off)) for a in A], 0.0150, 0.0030, wf, closed=True, tile=0.2)
        # Placa grande sobre el dorso, acabada en pico hacia la mano, y la pequeña de la muñeca.
        T = math.radians(74)
        big = lambda u, v, h: pt(cg.lerp(0.4760, 0.2660, v), u * T * (1 - 0.10 * (1 - v)), 0.0135 + 0.0050 * cg.smoothstep(0.55, 1.0, v) + h)
        plate(b, [(0.0, 1.0), (0.42, 0.955), (0.80, 0.82), (0.92, 0.68), (0.86, 0.50), (0.80, 0.20), (0.74, 0.115), (0.0, 0.0), (-0.74, 0.115), (-0.80, 0.20), (-0.86, 0.50), (-0.92, 0.68), (-0.80, 0.82), (-0.42, 0.955)], big, wf, "guard", c.OUTFIT_DARK,
              0.0030, 0.0040, rings=7, rim=0.0030, box=((-1, 0), (1, 1)))
        small = lambda u, v, h: pt(cg.lerp(0.5440, 0.4640, v), u * math.radians(62), 0.0088 + h)
        plate(b, [(0.72, 1.0), (0.94, 0.42), (0.60, 0.20), (0.0, 0.0), (-0.60, 0.20), (-0.94, 0.42), (-0.72, 1.0)], small, wf, "guard_hand", c.OUTFIT_DARK, 0.0026, 0.0026, rings=5, rim=0.0024, box=((-1, 0), (1, 1)))
        for u, v in ((0.70, 0.66), (-0.70, 0.66), (0.62, 0.20), (-0.62, 0.20)):                  # remaches
            o = big(u, v, 0.0044)
            n = axis(o).normalized()
            t = Vector((0, 0, 1)).cross(n).normalized()
            ao.dome(b, o, (0.0030, 0.0030, 0.0020), (t, n.cross(t), n), wf(o), chart="silver", region=c.ACCENT, rings=3, segs=8)
    return finish(b, "bracers")


# ---------------------------------------------------------------------------
# Rodilleras, correas y bolsillo del pantalón
# ---------------------------------------------------------------------------

def leg_gear(p, S):
    b = c.Builder()
    knee = p["knee"]

    def ring(sx, z, off, n=44, tilt=0.0):
        P, N = [], []
        ctr = Vector((cg.polyline_point(bd.leg_points(p, sx), p["hip"].z - z)[0].x, cg.polyline_point(bd.leg_points(p, sx), p["hip"].z - z)[0].y, z))
        for k in range(n):
            a = 2 * math.pi * k / n
            d = Vector((math.sin(a) * sx, -math.cos(a), 0))
            o = ctr + Vector((0, 0, tilt * math.sin(a)))
            h = S.bvh.ray_cast(o, d, 0.12)[0]
            P.append((h if h is not None else o + d * 0.065) + d * off)
            N.append(d)
        r = np.array([(q - Vector((ctr.x, ctr.y, q.z))).length for q in P])
        for _ in range(4):
            r = np.maximum(r, (np.roll(r, 1) + np.roll(r, -1)) / 2)
        return [Vector((ctr.x, ctr.y, q.z)) + d * float(k) for q, d, k in zip(P, N, r)], N

    for sx in (1, -1):
        s = "l" if sx > 0 else "r"
        wl = lambda q, sx=sx: bd.leg_weights(p["hip"].z - q.z, p, sx)
        P, N = ring(sx, 0.4900, 0.0022)
        strap(b, P, N, 0.0230, 0.0034, wl, chart="strap_d", closed=True)
        wk = {f"calf_{s}": 0.5, f"thigh_{s}": 0.5}
        o = Vector((knee.x * sx, 0, 0.5000))
        hexa = [(-0.40, 1.0), (0.40, 1.0), (0.92, 0.36), (0.96, 0.0), (0.72, -0.62), (0.36, -1.0), (-0.36, -1.0), (-0.72, -0.62), (-0.96, 0.0), (-0.92, 0.36)]

        def pad(u, v, h, o=o, sx=sx):
            a = u * 0.92
            z = o.z + v * 0.0690
            rx, ry = 0.0640, 0.0700
            q = Vector((o.x + math.sin(a) * rx, -0.004 - math.cos(a) * ry, z))
            d = Vector((math.sin(a), -math.cos(a), 0.10 * v)).normalized()
            return q + d * (0.0030 + h - 0.0040 * v * v)

        plate(b, hexa, pad, lambda q, wk=wk: wk, "knee", c.OUTFIT_DARK, 0.0050, 0.0110, rings=7, power=1.25, rim=0.0024, rim_chart="steel")
    # Correa del muslo izquierdo con hebilla y bolsillo de parche.
    wl = lambda q: bd.leg_weights(p["hip"].z - q.z, p, 1)
    P, N = ring(1, 0.6860, 0.0022, tilt=0.003)
    strap(b, P, N, 0.0300, 0.0036, wl, chart="strap_d", closed=True)
    k = int(round(52 / 360 * 44))
    buckle(b, P[k] + N[k] * 0.0036, Vector((0, 0, 1)).cross(N[k]).normalized(), Vector((0, 0, 1)), N[k], 0.0165, 0.0350, wl, 0.0020)
    ctr = cg.polyline_point(bd.leg_points(p, 1), p["hip"].z - 0.686)[0]

    def pocket(u, v, h):
        a = math.radians(96) + u / 0.078
        d = Vector((math.sin(a), -math.cos(a), 0))
        z = 0.6830 + v
        hit = S.bvh.ray_cast(Vector((ctr.x, ctr.y, z)), d, 0.12)[0]
        r = (hit - Vector((ctr.x, ctr.y, z))).length if hit is not None else 0.074
        return Vector((ctr.x, ctr.y, z)) + d * (max(r, 0.0725) + 0.0045 + h)

    plate(b, [(-0.040, 0.062), (0.040, 0.062), (0.038, -0.030), (0.0, -0.064), (-0.038, -0.030)], pocket, wl, "pocket", c.PANTS, 0.0040, 0.0030, rings=5, rim=0.0014, rim_chart="steel")
    return finish(b, "legGear")


# ---------------------------------------------------------------------------
# Botas
# ---------------------------------------------------------------------------

SHAFT = [  # (z, semiancho, delante, detrás)
    (0.396, 0.0550, 0.0500, 0.0600), (0.350, 0.0530, 0.0475, 0.0600), (0.310, 0.0515, 0.0465, 0.0600), (0.280, 0.0495, 0.0455, 0.0580), (0.250, 0.0475, 0.0445, 0.0545), (0.215, 0.0455, 0.0440, 0.0500), (0.185, 0.0445, 0.0440, 0.0465),
    (0.165, 0.0455, 0.0455, 0.0460), (0.150, 0.0440, 0.0460, 0.0440)]
FOOT = [  # (y y z de arriba, y y z de abajo/detrás, semiancho)
    (-0.0330, 0.1340, 0.0590, 0.1280, 0.0445), (-0.0390, 0.1200, 0.0630, 0.1000, 0.0445), (-0.0490, 0.1080, 0.0670, 0.0720, 0.0450), (-0.0608, 0.0985, 0.0670, 0.0480, 0.0460), (-0.0715, 0.0905, 0.0590, 0.0310, 0.0475), (-0.0822, 0.0845, 0.0390, 0.0245, 0.0482),
    (-0.0933, 0.0800, 0.0110, 0.0235, 0.0491), (-0.1045, 0.0778, -0.0210, 0.0235, 0.0496), (-0.1159, 0.0755, -0.0550, 0.0235, 0.0488), (-0.1266, 0.0700, -0.0830, 0.0235, 0.0458), (-0.1357, 0.0610, -0.1069, 0.0240, 0.0404), (-0.1422, 0.0490, -0.1258, 0.0250, 0.0311), (-0.1459, 0.0370, -0.1390, 0.0260, 0.0172)]
SOLE = [(0.0735, 0.0060), (0.0705, 0.0215), (0.0610, 0.0340), (0.0420, 0.0415), (0.0240, 0.0432), (0.0120, 0.0437), (0.0020, 0.0440), (-0.0120, 0.0443), (-0.0320, 0.0448), (-0.0560, 0.0468), (-0.0860, 0.0466), (-0.1090, 0.0412), (-0.1250, 0.0322), (-0.1370, 0.0220), (-0.1450, 0.0110), (-0.1470, 0.0026)]


def _toe_out(y):
    """Las puntas miran apenas hacia dentro."""
    return -0.002 * cg.smoothstep(0.0, -0.15, y)


def boots(p):
    b = c.Builder()
    ball = p["ball"].y

    def weights(q, sx):
        if q.z > 0.14:
            return bd.leg_weights(p["hip"].z - q.z, p, sx)
        t = cg.smoothstep(ball + 0.025, ball - 0.020, q.y)
        k = cg.smoothstep(0.080, 0.140, q.z) * 0.5 if q.y > -0.050 else 0.0
        return {bd.side_name("foot", sx): (1 - t) * (1 - k), bd.side_name("ball", sx): t * (1 - k), bd.side_name("calf", sx): k}

    zs = np.concatenate([np.linspace(0.396, 0.220, 15), np.linspace(0.212, 0.150, 10)])
    T = np.array(SHAFT)[::-1]
    rings = []
    for z in zs:
        rx, rf, rb = (float(curve(T[:, [0, k]], z)) for k in (1, 2, 3))
        ctr = cg.polyline_point(bd.leg_points(p, 1), p["hip"].z - z)[0]
        rings.append((Vector((0, ctr.y - rf, z)), Vector((0, ctr.y + rb, z)), rx, ctr.x))
    F = np.array(FOOT)
    for t in np.linspace(0, len(FOOT) - 1, 30):
        q = [float(curve(np.stack([np.arange(len(FOOT)), F[:, k]], 1), t)) for k in range(5)]
        rings.append((Vector((0, q[0], q[1])), Vector((0, q[2], q[3])), q[4], p["ankle"].x + _toe_out((q[0] + q[2]) / 2)))
    acc = [0.0]
    for (f0, b0, _w, _x), (f1, b1, _w1, _x1) in zip(rings, rings[1:]):
        acc.append(acc[-1] + ((f1 - f0).length + (b1 - b0).length) / 2)
    total = acc[-1] + 0.004
    sides, n = 44, len(rings)
    for sx in (1, -1):
        wf = lambda q, sx=sx: weights(q, sx)
        P = np.zeros((n, sides, 3))
        for i, (f, bk, hw, cx) in enumerate(rings):
            low = cg.smoothstep(0.125, 0.055, (f.z + bk.z) / 2)
            ctr = f.lerp(bk, cg.lerp(0.47, 0.60, low))
            e = cg.lerp(2.0, 2.5, low)
            for j in range(sides):
                a = 2 * math.pi * j / sides + math.pi
                x, y = cg.superellipse(a + math.pi / 2, hw, 1.0, e)
                q = ctr + ((f - ctr) * y if y > 0 else (bk - ctr) * -y)
                ank = math.exp(-((q.z - 0.180) / 0.030) ** 2) * (1 - low)
                k = 1 + ank * 0.060 * math.sin(q.z * 230 + 1.8 * math.cos(a) + 0.8 * math.sin(2 * a))        # arrugas del tobillo
                P[i, j] = ((cx - x * k) * sx, ctr.y + (q.y - ctr.y) * k, q.z)
        out = lambda q, sx=sx: Vector((q.x - 0.099 * sx, q.y - 0.005, 0.0)) if q.z > 0.14 else Vector((q.x - 0.102 * sx, 0, q.z - 0.035))
        U = lambda i, j: uv("boot", 0.02 + 0.96 * j / sides, 1 - acc[i] / total)
        sheet(b, P, wf, U, c.BOOTS, closed=True, out=out)
        tq = Vector(((p["ankle"].x + _toe_out(-0.15)) * sx, -0.1445, 0.0270))
        tip, last = b.vert(tq, wf(tq)), [b.vert(P[-1, j], wf(Vector(P[-1, j]))) for j in range(sides)]
        for j in range(sides):
            b.face((last[j], last[(j + 1) % sides], tip), c.BOOTS, 1.0, uvs=[uv("boot", 0.02 + 0.96 * j / sides, 0.01), uv("boot", 0.02 + 0.96 * (j + 1) / sides, 0.01), uv("boot", 0.5, 0.0)])
        # Vuelta: cuero doblado, abierto por delante.
        shaft = lambda a, z, off, sx=sx: _shaft_point(p, T, sx, a, z, off)
        cols, rows = 65, 12
        G = np.zeros((rows, cols, 3))
        for j in range(cols):
            a = math.radians(cg.lerp(13, 347, j / (cols - 1)))
            near = math.exp(-(min(j, cols - 1 - j) / 6.0) ** 2)
            for i in range(rows):
                v = i / (rows - 1)
                fold = cg.smoothstep(0.0, 0.18, v)
                z = 0.3850 + 0.012 * math.sin(math.pi * min(v / 0.22, 1.0)) - (0.066 + 0.012 * near) * v
                G[i, j] = tuple(shaft(a + 0.10 * near * v * (1 if j < cols / 2 else -1) * -1, z, 0.0030 + 0.0125 * fold + 0.0060 * v ** 2 + 0.0020 * math.sin(3 * a + 1) * v))
        U = lambda i, j: uv("cuff", j / (cols - 1), 1 - i / (rows - 1))
        sheet(b, G, wf, U, c.BOOTS, out=lambda q, sx=sx: Vector((q.x - 0.099 * sx, q.y, 0)), back=(0.0034, lambda i, j: uv("leather", 0.2, 0.3), c.BOOTS, 0.6), rim="leather", edge=c.BOOTS)
        body = BVHTree.FromPolygons([tuple(q) for r in P for q in r], [(i * sides + j, i * sides + (j + 1) % sides, (i + 1) * sides + (j + 1) % sides, (i + 1) * sides + j) for i in range(n - 1) for j in range(sides)])
        # Correas: bajo la vuelta y sobre el empeine, las dos con hebilla por fuera.
        for z0, tilt, wd, at in ((0.2880, 0.0, 0.0230, 84), (0.1060, 0.030, 0.0230, 66)):
            Q, M = [], []
            for k in range(48):
                a = 2 * math.pi * k / 48
                o = Vector((p["ankle"].x * sx, -0.002 if z0 > 0.2 else 0.004, z0 - tilt * (1 - math.cos(a)) / 2 + (0.012 * math.cos(a) if tilt else 0)))
                d = Vector((math.sin(a) * sx, -math.cos(a), (0.75 * max(math.cos(a), 0) if tilt else 0.0))).normalized()
                h, nn, _i, _d = body.ray_cast(o, d, 0.16)
                Q.append((h if h is not None else o + d * 0.05) + d * 0.0012)
                M.append(d)
            for _ in range(2):
                Q = [(Q[k - 1] + Q[k] * 2 + Q[(k + 1) % 48]) / 4 for k in range(48)]
            Q = [q + m * 0.0014 for q, m in zip(Q, M)]
            strap(b, Q, M, wd, 0.0034, wf, closed=True)
            k = int(round(at / 360 * 48))
            t = (Q[k + 1] - Q[k - 1]).normalized()
            buckle(b, Q[k] + M[k] * 0.0034, t, M[k].cross(t).normalized(), M[k], 0.0235, 0.0290, wf, 0.0019)
        _sole(b, p, sx, wf)
    return finish(b, "boots")


def _shaft_point(p, T, sx, a, z, off):
    """Superficie de la caña; a = 0 delante, + hacia fuera."""
    k = min(max(z, 0.150), 0.396)
    rx, rf, rb = (float(curve(T[:, [0, m]], k)) for m in (1, 2, 3))
    ctr = cg.polyline_point(bd.leg_points(p, sx), p["hip"].z - z)[0]
    return Vector((ctr.x + math.sin(a) * (rx + off) * sx, ctr.y - math.cos(a) * ((rf if math.cos(a) > 0 else rb) + off), z))


def _sole(b, p, sx, wf):
    """Suela gruesa con tacón. Las tapas son una rejilla de caras parecidas, sin tiras largas ni escalones casi verticales: así la
    reducción de los LOD no saca vértices por debajo del suelo."""
    zb = lambda y: 0.0095 * cg.smoothstep(0.013, 0.002, y) * cg.smoothstep(-0.057, -0.022, y)
    outline = [(y, hw) for y, hw in SOLE] + [(y, -hw) for y, hw in reversed(SOLE)]
    m, h = len(outline), len(SOLE)
    rows = []
    for k, grow in ((0.0, 0.965), (0.10, 1.0), (0.90, 1.0), (1.0, 0.965)):
        row = []
        for y, w in outline:
            q = Vector(((p["ankle"].x + _toe_out(y) + w * grow) * sx, y, cg.lerp(zb(y), 0.0275, k)))
            row.append(b.vert(q, wf(q)))
        rows.append(row)
    for lv, (r0, r1) in enumerate(zip(rows, rows[1:])):
        for j in range(m):
            k = (j + 1) % m
            b.face((r0[j], r0[k], r1[k], r1[j]), c.EYES, 0.95, uvs=[uv("sole", j / m, lv / 3), uv("sole", (j + 1) / m, lv / 3), uv("sole", (j + 1) / m, (lv + 1) / 3), uv("sole", j / m, (lv + 1) / 3)])
    cols = 7
    for r, rev in ((rows[0], False), (rows[-1], True)):
        G = []
        for i in range(h):
            q0, q1 = r[i], r[m - 1 - i]
            inner = [q0.co.lerp(q1.co, k / cols) for k in range(1, cols)]
            G.append([q0] + [b.vert(q, wf(q)) for q in inner] + [q1])
        for g0, g1 in zip(G, G[1:]):
            for k in range(cols):
                q = (g0[k], g1[k], g1[k + 1], g0[k + 1])
                b.face(q[::-1] if rev else q, c.EYES, 0.7, uvs=[uv("sole", 0.5, 0.5)] * 4)


def pieces(p, body):
    """Todas las prendas, en el orden en que se apoyan unas en otras."""
    T = ao.Torso(params(p))
    a = shirt(p, T)
    v = vest(p, T)
    over = Surface([body, a, v])
    pads = shoulders(over)
    neck = scarf(Surface([body, a, v, pads]))
    return [a, v, pads, neck, belt(p, over, Surface([body])), bracers(p), alba_hands.hands(p), leg_gear(p, Surface([body])), boots(p)]
