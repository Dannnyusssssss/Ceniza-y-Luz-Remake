"""Pelo y barba de Oren: melena corta peinada hacia atrás y recogida en un moñito en la nuca, patillas que se unen a una barba
cerrada, y bigote de puntas vueltas hacia arriba.

Usa los mechones de los gemelos (`alba_hair.Hair.leaf`, `ciro_hair.lock`) y una textura propia de ocho mechones castaños.
"""

import math

import bmesh
import numpy as np
from mathutils import Vector

import alba_hair as base
import alba_hair_paint as hp
import alba_head as ah
import cage as cg
import ciro_hair as ch
import common as c
import paint as pt
from oren_face import beard_line
from paint import rgb

_W = 0.110
STRIPS = [(k * _W, (k + 1) * _W) for k in range(8)]
HEAD = {"head": 1.0}
HEART = base.HEART


class OrenHair(ch.CiroHair):
    def strip(self, kind):
        self.count[kind] += 1
        return STRIPS[(self.count[kind] * 3) % len(STRIPS)]

    def leaf(self, *args, **kw):
        """La textura corre entera de la raíz a la punta: el brillo queda cerca del nacimiento."""
        super().leaf(*args, **{**kw, "v": lambda t: 0.05 + 0.93 * t})


def over(x, t, off):
    """Punto de la cabeza en el plano que va de la frente (t = 0) a la nuca (t = 180), a `x` del centro."""
    a = math.radians(t)
    d = Vector((x, -math.cos(a), math.sin(a))).normalized()
    return HEART + d * (base._shell.radius(d) + off)


def _top(h):
    """De la línea del pelo hacia atrás, con volumen delante."""
    for k, (x, lift) in enumerate(((-0.62, 0.013), (0.60, 0.014), (-0.50, 0.016), (0.47, 0.016), (-0.36, 0.019), (0.33, 0.020), (0.19, 0.022), (-0.22, 0.021), (-0.08, 0.024), (0.06, 0.027))):
        start = 32 - 10 * abs(x) + 1.5 * math.sin(k * 2.9)
        bend = 0.05 * math.sin(k * 2.2)
        pts = [over(x * 0.94, start, 0.0035), over(x * 0.98, start + 14, 0.70 * lift), over(x + bend, 66, lift), over(x * 0.95 + bend, 96, lift * 0.86), over(x * 0.78, 128, 0.015), over(x * 0.46, 158, 0.012), over(x * 0.16, 186, 0.014)]
        ch.lock(h, pts, [17, 29, 35, 38, 34, 24, 8], 0.0080, 0.94 + 0.03 * (k % 3), steps=12, across=3)


def _sides(h):
    """Sienes y lados: pegados, por encima de la oreja y hasta el recogido."""
    D = base.shell
    for sx in (1, -1):
        # Nuca corta bajo el recogido.
        for a, z in ((101, 1.500), (111, 1.489), (121, 1.480), (132, 1.473), (144, 1.468), (156, 1.464), (169, 1.462)):
            ch.lock(h, [D(sx * a, 14, 0.004), D(sx * (a + 1), 0, 0.0075), D(sx * (a + 3), -16, 0.010), Vector((math.sin(math.radians(a)) * sx * 0.060, 0.022 - math.cos(math.radians(a)) * 0.062, z))], [8, 28, 30, 0], 0.0050, 0.80 + 0.04 * (a % 2), steps=7, across=3)
        # Patilla: de la sien a la barba, por delante de la oreja.
        for a, z0, z1, w in ((88, 1.574, 1.496, 17), (80, 1.578, 1.488, 19), (71, 1.570, 1.482, 17)):
            q = [ah.skin_point(sx * (a + da), cg.lerp(z0, z1, t)) for da, t in ((0, 0.0), (0, 0.35), (-1, 0.7), (-3, 1.0))]
            ch.lock(h, [p + base._radial(p) * o for p, o in zip(q, (0.0002, 0.0032, 0.0062, 0.0100))], [3, w, w * 1.15, 0], 0.0042, 0.90, steps=7, across=3, face=(sx, -0.25, 0))
        rows = (([(66, -2, .003), (84, 9, .010), (108, 6, .015), (138, -6, .013), (168, -17, .014)], 0.90), ([(60, 10, .003), (80, 21, .012), (108, 18, .017), (140, 2, .015), (170, -14, .016)], 0.96),
                ([(54, 20, .003), (76, 34, .014), (108, 32, .019), (142, 12, .017), (172, -11, .018)], 1.0),
                ([(45, 25, .003), (68, 46, .016), (108, 46, .021), (146, 22, .018), (174, -8, .019)], 0.96))
        for q, tone in rows:
            ch.lock(h, [D(sx * a, e, o) for a, e, o in q], [12, 32, 38, 32, 10], 0.0070, tone, steps=11, across=4)


def _knot(h):
    """Recogido de la nuca: anillo de cinta y un penacho corto que cae."""
    b = h.b
    o = Vector((0.0, 0.142, 1.5320))
    axis = Vector((0.0, 0.88, -0.32)).normalized()
    x = Vector((1, 0, 0))
    y = axis.cross(x)
    prev = None
    n = 14
    for r, t in ((0.0100, -0.026), (0.0200, -0.014), (0.0155, 0.000), (0.0150, 0.008)):                      # base que sale de la cabeza
        row = [b.vert(o + axis * t + x * (math.cos(2 * math.pi * k / n) * r) + y * (math.sin(2 * math.pi * k / n) * r * 0.9), HEAD) for k in range(n)]
        if prev:
            for k in range(n):
                m = (k + 1) % n
                b.face((prev[k], prev[m], row[m], row[k]), c.HAIR, 0.92, uvs=[hp.strip_uv(STRIPS[2], -0.8 + 1.6 * abs(2 * q / n - 1), v) for q, v in ((k, .3), (k + 1, .3), (k + 1, .5), (k, .5))])
        prev = row
    rows = []
    for s, r in ((-0.0055, 0.0150), (-0.0050, 0.0190), (0.0, 0.0200), (0.0050, 0.0190), (0.0055, 0.0150)):       # cinta
        rows.append([b.vert(o + axis * (s + 0.003) + x * (math.cos(2 * math.pi * k / n) * r) + y * (math.sin(2 * math.pi * k / n) * r * 0.9), HEAD) for k in range(n)])
    for r0, r1 in zip(rows, rows[1:]):
        for k in range(n):
            m = (k + 1) % n
            b.face((r0[k], r0[m], r1[m], r1[k]), c.HAIR, 1.0, uvs=[hp.swatch_uv("ribbon", 0.5, 0.5)] * 4)
    for k, (dx, dz, w) in enumerate(((0.030, -0.052, 26), (-0.028, -0.058, 26), (0.004, -0.074, 30), (0.016, -0.066, 24), (-0.016, -0.050, 24))):
        tip = o + axis * 0.026 + Vector((dx, 0.004, dz))
        ch.lock(h, [o - axis * 0.004, o + axis * 0.016 + Vector((dx * 0.35, 0, -0.004)), o + axis * 0.030 + Vector((dx * 0.8, 0, dz * 0.45)), tip], [12, w, w * 0.9, 0], 0.0070, 0.96, steps=7, across=3)


def _beard(h):
    """Volumen base pegado a la mandíbula y, encima, mechones que caen y acaban en puntas."""
    b = h.b
    phis = np.linspace(-86, 86, 33)
    ts = (0.0, 0.12, 0.30, 0.50, 0.70, 0.86, 1.0)
    low = lambda a: float(np.interp(abs(a), [0, 14, 30, 48, 66, 84], [0.0290, 0.0275, 0.0215, 0.0130, 0.0060, 0.0]))
    grid = []
    for a in phis:
        z0 = float(ah._edge(min(abs(a), 88)))
        x = abs(ah._surface(a, max(z0 + 0.02, 1.470)).x)
        top = float(beard_line(x)) + 0.002
        col = []
        jaw = ah.skin_point(a, z0 + 0.0005)
        for t in ts:
            if t <= 0.70:
                z = cg.lerp(top, z0 + 0.0010, t / 0.70)
                p = ah.skin_point(a, z)
                n = base._radial(p)
                p = p + n * (-0.0012 + 0.0150 * math.sin(min(t / 0.70, 1.0) * math.pi * 0.5) ** 0.9 * float(np.interp(abs(a), [0, 60, 84], [1.0, 0.75, 0.35])))
            else:
                k = (t - 0.70) / 0.30
                n = base._radial(jaw)
                q0 = jaw + n * (0.0138 * float(np.interp(abs(a), [0, 60, 84], [1.0, 0.75, 0.35])))
                q1 = Vector((jaw.x * 0.86, jaw.y + 0.0220, z0 - low(a)))
                p = q0.lerp(q1, k) + Vector((n.x, n.y, 0)) * (0.0060 * math.sin(math.pi * k)) + Vector((0, 0, -0.004 * math.sin(math.pi * k)))
            col.append(p)
        # Cierre por debajo, hacia el cuello.
        col.append(Vector((jaw.x * 0.70, jaw.y + 0.034, z0 - low(a) * 0.35)))
        grid.append(col)
    V = [[b.vert(p, HEAD) for p in col] for col in grid]
    m = len(V[0])
    for i in range(len(V) - 1):
        s0 = STRIPS[(i // 4) % 8]
        u0, u1 = -0.9 + 1.8 * (i % 4) / 4, -0.9 + 1.8 * (i % 4 + 1) / 4
        for j in range(m - 1):
            v0, v1 = 0.10 + 0.80 * j / (m - 1), 0.10 + 0.80 * (j + 1) / (m - 1)
            b.face((V[i][j], V[i + 1][j], V[i + 1][j + 1], V[i][j + 1]), c.HAIR, 0.78 if j < m - 2 else 0.5, uvs=[hp.strip_uv(s0, u0, v0), hp.strip_uv(s0, u1, v0), hp.strip_uv(s0, u1, v1), hp.strip_uv(s0, u0, v1)])
    # Mechones: los de los lados primero; los del mentón encima.
    for k, a in enumerate((82, -82, 71, -71, 60, -60, 49, -49, 38, -38, 27, -27, 17, -17, 7, -8)):
        z0 = float(ah._edge(abs(a)))
        x = abs(ah._surface(a, max(z0 + 0.02, 1.470)).x)
        top = float(beard_line(x))
        p0 = ah.skin_point(a, top - 0.001)
        p1 = ah.skin_point(a, cg.lerp(top, z0, 0.50))
        jaw = ah.skin_point(a, z0 + 0.0005)
        n = base._radial(jaw)
        wild = 0.0055 * math.sin(k * 2.7)
        tip = Vector((jaw.x * 0.72 + 0.003 * math.sin(k * 1.9), jaw.y + 0.006 - 0.004 * (abs(a) < 25), z0 - low(a) * 1.18 - 0.006 + wild))
        pts = [p0 - base._radial(p0) * 0.0006, p1 + base._radial(p1) * 0.0115, jaw + n * 0.0150 + Vector((0, 0, -0.004)), tip]
        ch.lock(h, pts, [8, 26 + 4 * math.sin(k * 1.3), 27, 0], 0.0060, 0.92 + 0.04 * (k % 3), steps=8, across=3, face=(math.sin(math.radians(a)), -math.cos(math.radians(a)), -0.15))
    # Mosca bajo el labio.
    ch.lock(h, [ch.F(0, 31, 0.001), ch.F(0, 24, 0.0100), ch.F(0, 12, 0.0165)], [8, 15, 0], 0.0040, 1.0, steps=5, across=3)


def _moustache(h):
    for sx in (1, -1):
        for q, w, tone in (([(1, 62, .0015), (13, 58.5, .0115), (27, 50, .0145), (38, 46.0, .0150)], [10, 15, 14, 0], 0.88), ([(0.5, 65.5, .0020), (12, 63, .0125), (27, 55, .0165), (39, 51.5, .0175), (47, 57.5, .0165)], [9, 15, 14, 9, 0], 1.0)):
            ch.lock(h, [ch.F(sx * x, z, o) for x, z, o in q], w, 0.0068, tone, steps=10, across=4)


def _pencil(h):
    """Lápiz de carbón sobre la oreja izquierda: el de las cuentas."""
    b = h.b
    p0, p1 = Vector((0.0985, -0.040, 1.5600)), Vector((0.1010, 0.062, 1.5900))
    d = (p1 - p0).normalized()
    x = d.cross(Vector((0, 0, 1))).normalized()
    y = d.cross(x)
    ln = (p1 - p0).length
    prev = None
    for t, r, sw in ((0.0, 0.0004, "gem"), (0.055, 0.0013, "gem"), (0.055, 0.0013, "gold"), (0.150, 0.0038, "gold"), (0.150, 0.0038, "petal"), (0.90, 0.0038, "petal"), (0.90, 0.0040, "gold"), (1.0, 0.0040, "gold")):
        row = [b.vert(p0 + d * (ln * t) + x * (math.cos(math.pi * k / 3) * r) + y * (math.sin(math.pi * k / 3) * r), HEAD) for k in range(6)]
        if prev and prev[1] == sw:
            for k in range(6):
                m = (k + 1) % 6
                b.face((prev[0][k], prev[0][m], row[m], row[k]), c.HAIR, 1.0, uvs=[hp.swatch_uv(sw, 0.2 + 0.1 * k, 0.5)] * 4)
        prev = (row, sw)
    b.face(prev[0], c.HAIR, 1.0, uvs=[hp.swatch_uv("gold", 0.5, 0.5)] * 6)


def _outward(bm, skip):
    """Cada mechón es una pieza cerrada: si su volumen sale negativo, sus caras miran hacia dentro y se les da la vuelta."""
    seen = set(skip)
    for f0 in list(bm.faces):
        if f0 in seen:
            continue
        part, stack = [], [f0]
        seen.add(f0)
        while stack:
            f = stack.pop()
            part.append(f)
            for e in f.edges:
                for g in e.link_faces:
                    if g not in seen:
                        seen.add(g)
                        stack.append(g)
        o = part[0].verts[0].co.copy()
        volume = 0.0
        for f in part:
            q = [v.co - o for v in f.verts]
            volume += sum(q[0].dot(q[k].cross(q[k + 1])) for k in range(1, len(q) - 1))
        if volume < 0:
            bmesh.ops.reverse_faces(bm, faces=part)


def build():
    """(objeto del pelo, siluetas del peinado para su sombra en la frente)."""
    base._shell = base._Shell()
    h = OrenHair()
    scalp = base._scalp(h)
    _beard(h)
    _moustache(h)
    _sides(h)
    _top(h)
    _knot(h)
    _pencil(h)
    skip = set(scalp)
    bmesh.ops.recalc_face_normals(h.b.bm, faces=[f for f in h.b.bm.faces if f not in skip])
    _outward(h.b.bm, skip)
    obj = h.b.to_object("hair")
    obj.data.attributes.new(base.LOCK, "FLOAT", "POINT").data.foreach_set("value", [1.0] * len(obj.data.vertices))
    return obj, h.front


# ---------------------------------------------------------------------------
# Textura
# ---------------------------------------------------------------------------

BROWN = ([(0.00, "#1d110c"), (0.08, "#2c1a13"), (0.18, "#472d20"), (0.34, "#54372a"), (0.56, "#4c3024"), (0.78, "#5a3a28"), (0.92, "#6f4a31"), (1.00, "#80563a")], "#170c08", "#8a5c3e", "#b07a4e", "#d8a877")


def _sheen(cv, rng, u0, u1, seed):
    """Brillo cálido en vetas suaves que siguen el pelo."""
    S = hp.SIZE
    x0, w = u0 * S, (u1 - u0) * S
    clip = cv.full(cv.shape([(x0 + 3, 0), (x0 + w - 3, 0), (x0 + w - 3, S), (x0 + 3, S)]))
    cv.paint(cv.glow(x0 + w * (0.50 + 0.16 * np.sin(seed * 2.3)), (hp.RING + 0.03) * S, w * 0.56, 0.10 * S, 0.0, 1.3), rgb("#9a6a48"), 0.36, clip)
    for s in np.linspace(0.18, 0.82, 5) + rng.uniform(-0.05, 0.05, 5):
        mid, half = hp.RING + rng.uniform(-0.012, 0.020), rng.uniform(0.045, 0.095)
        t = np.linspace(-1, 1, 16)
        line = np.stack([x0 + w * (s + 0.02 * t), (mid + half * t) * S], axis=1)
        cv.paint(cv.soft(cv.shape(hp.brush(line, hp.spindle(w * rng.uniform(0.026, 0.052), 0.9))), 4.0), rgb("#c08a5c"), 0.42, clip)


def paint_texture(path, name, size=1024):
    S = hp.SIZE
    hp.PALETTE["brown"] = BROWN
    cv = pt.Canvas(S, S, (0, S), (0, S), ss=1)
    rng = np.random.default_rng(31)
    for k, (u0, u1) in enumerate(STRIPS):
        hp._strand_strip(cv, rng, u0, u1, "brown", 1.3 * k + 0.4, 0.0)
        _sheen(cv, rng, u0, u1, k + 0.7)
    for sw, stops in (("scalp", [(0.0, "#22140e"), (1.0, "#2b1a12")]), ("ribbon", [(0.0, "#7a3f22"), (1.0, "#a35a34")]), ("gem", [(0.0, "#1b1917"), (1.0, "#33302c")]), ("gold", [(0.0, "#c9995a"), (0.5, "#f0cf96"), (1.0, "#b98549")]),
                      ("petal", [(0.0, "#2f5a58"), (0.5, "#4f8a82"), (1.0, "#274b4a")])):
        u0, v0, u1, v1 = hp.SWATCH[sw]
        hp.paint_satin(cv, (u0 * S, v0 * S, u1 * S, v1 * S), stops, [])
    color, a = cv.result(rgb("#4a2f22"))
    f = S // size
    color = color.reshape(size, f, size, f, 3).mean((1, 3))
    return pt.save_image(name, np.concatenate([color, np.ones(color.shape[:2] + (1,), np.float32)], axis=-1), path)
