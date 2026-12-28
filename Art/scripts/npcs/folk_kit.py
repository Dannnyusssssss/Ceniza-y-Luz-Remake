"""Vecinos de Lumbre (Ilse, Teo y Mara): lo que comparten. Peinado por láminas que nacen de la piel, telas con revés, cinta y trenza,
textura del pelo, y la unión con el esqueleto común.

Cada vecino es un módulo (`ilse.py`, `teo.py`, `mara.py`) con su cara, su pelo y su paleta, y otro (`*_outfit.py`) con su ropa: malla y
pintura. Las herramientas son las de los gemelos y las de Oren; aquí no se cambia ninguna tabla suya, se ponen y se quitan.
"""

import contextlib
import math
import os

import bmesh
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

import alba
import alba_cloth_paint as cp
import alba_face
import alba_hair as base
import alba_hair_paint as hp
import alba_head as ah
import alba_outfit as ao
import body as bd
import cage as cg
import ciro
import common as c
import creature as cr
import folk_face as ff
import npc_kit as kit
import oren_hair
import oren_outfit as oo
import paint as pt
from alba_outfit import uv
from paint import rgb

V = Vector
D = base.shell                       # dirección desde el centro de la cabeza: (ángulo, elevación, separación)
CALM = "calm"                        # atributo: 1 donde el pelo toca la piel (ahí no lleva contorno)
sm = cg.smoothstep


# ---------------------------------------------------------------------------
# Pelo
# ---------------------------------------------------------------------------

class FolkHair(oren_hair.OrenHair):
    """Mechones sobre una textura de ocho tiras; `skip` guarda las caras abiertas, que ya miran hacia donde deben."""

    def __init__(self, low):
        base._shell = base._Shell()
        super().__init__()
        self.skip, self.quiet = set(), []
        self._scalp(low)

    def _scalp(self, low):
        """Casquete pegado al cráneo; `low` = altura del borde por ángulo [(grados, z)]. Queda siempre dentro del pelo pintado en la piel."""
        b, phis = self.b, [k * 10 for k in range(-18, 18)]
        zs = lambda phi: float(np.interp(abs(phi), *zip(*low)))
        rows = [[b.vert(base.on_head(phi, cg.lerp(zs(phi), 1.6925, 1 - (1 - k / 9) ** 1.5), 0.0030 * min(k / 3, 1.0) + 0.0004), {"head": 1.0}) for phi in phis] for k in range(10)]
        top = b.vert((0, 0.0195, ah.TOP_Z + 0.0035), {"head": 1.0})
        n, q = len(phis), hp.swatch_uv("scalp", 0.5, 0.2)
        made = [b.face((r0[j], r0[(j + 1) % n], r1[(j + 1) % n], r1[j]), c.HAIR, 0.66, uvs=[q] * 4) for r0, r1 in zip(rows, rows[1:]) for j in range(n)]
        made += [b.face((rows[-1][j], rows[-1][(j + 1) % n], top), c.HAIR, 0.66, uvs=[q] * 3) for j in range(n)]
        self._keep(made)

    def _keep(self, faces, out=None):
        """Orienta una lámina abierta hacia fuera de la cabeza."""
        self.b.bm.normal_update()
        for f in faces:
            m = f.calc_center_median()
            if f.normal.dot(out(m) if out else m - V((0, 0.02, 1.57))) < 0:
                f.normal_flip()
        self.skip.update(faces)

    def comb(self, guides, thick, tone=1.0, steps=14, sub=4, root=0.16, end=0.0, closed=False, v=(0.05, 0.98), swell=None, weights=None, out=None):
        """Lámina de pelo peinado: cada tramo entre dos guías es un mechón abombado que comparte borde con el de al lado, así no quedan
        huecos. `root`: parte del recorrido en la que toma cuerpo desde la piel; `end`: en la que lo pierde al acabar."""
        b, weights = self.b, weights or (lambda q: {"head": 1.0})
        G = [[V(q) for q in g] for g in guides]
        n = len(G) if closed else len(G) - 1
        ts = [k / steps for k in range(steps + 1)]
        L = [[base._catmull(g, t) for g in G] for t in ts]
        rows = []
        for t, line in zip(ts, L):
            env = min(1.0, sm(0, max(root, 1e-4), t) + (0 if root else 1)) * (sm(1.0, 1.0 - end, t) if end else 1.0)
            row = []
            for k in range(n):
                for s in range(sub):
                    u = s / sub
                    if closed:
                        q = [line[(k + i) % n] for i in (-1, 0, 1, 2)]
                    else:
                        q = [line[min(max(k + i, 0), n)] for i in (-1, 0, 1, 2)]
                    p = 0.5 * (2 * q[1] + (q[2] - q[0]) * u + (2 * q[0] - 5 * q[1] + 4 * q[2] - q[3]) * u * u + (3 * q[1] - q[0] - 3 * q[2] + q[3]) * u ** 3)
                    e = 2 * u - 1
                    lift = thick * env * (1 - abs(e) ** 2.2) * (swell(k, t) if swell else 1.0) * min(1.0, (q[2] - q[1]).length / 0.010)
                    row.append(b.vert(p + (out or base._radial)(p) * lift, weights(p)))
                    if s == 0:
                        self.quiet.append(row[-1])                       # surco entre mechones: contorno fino
            if not closed:
                row.append(b.vert(line[-1], weights(line[-1])))
            rows.append(row)
        made, m = [], len(rows[0])
        strips = [self.strip("blue") for _ in range(n)]
        for i in range(steps):
            v0, v1 = (cg.lerp(v[0], v[1], t) for t in (ts[i], ts[i + 1]))
            for k in range(n):
                for s in range(sub):
                    j = k * sub + s
                    j1 = (j + 1) % m
                    e0, e1 = 2 * s / sub - 1, 2 * (s + 1) / sub - 1
                    ids, t = [rows[i][j], rows[i][j1], rows[i + 1][j1], rows[i + 1][j]], [(e0, v0), (e1, v0), (e1, v1), (e0, v1)]
                    if (ids[0].co - ids[1].co).length < 1e-6:
                        ids, t = ids[1:], t[1:]
                    elif (ids[2].co - ids[3].co).length < 1e-6:
                        ids, t = ids[:3], t[:3]
                    made.append(b.face(ids, c.HAIR, tone, uvs=[hp.strip_uv(strips[k], *q) for q in t]))
        self._keep(made, out or base._radial)
        return rows

    def braid(self, pts, r, count, weights, tip=0.55, rings=6, segs=9, center=V((0, 0.02, 1.56)), twist=0.72):
        """Trenza: lóbulos alternos que se montan; cada uno lleva una tira de la textura a lo largo."""
        b, q = self.b, cr.catmull(pts, count + 1)
        for i in range(count):
            t, o = (q[i + 1] - q[i]).normalized(), (q[i] + q[i + 1]) / 2
            out = o - V((center.x, center.y, o.z if o.z < 1.45 else center.z))
            out = (out - t * out.dot(t)).normalized()
            s, sg = t.cross(out).normalized(), 1 if i % 2 else -1
            k = (r(i / max(count - 1, 1)) if callable(r) else r * (1 - (1 - tip) * i / count))
            ax = (t * 0.80 + s * sg * twist).normalized()
            ay = (out - ax * out.dot(ax)).normalized()
            az = ax.cross(ay)
            c0, w, strip = o + s * (sg * k * 0.40), weights(o), self.strip("blue")
            prev, first = None, len(b.bm.faces)
            tail, head_ = b.vert(c0 - ax * k * 1.55 - out * k * 0.25, w), b.vert(c0 + ax * k * 1.55 - out * k * 0.10, w)
            for a in range(1, rings):
                e = -math.cos(math.pi * a / rings)
                h = math.sqrt(1 - e * e) ** 0.86 * (1 - 0.16 * e)
                row = [b.vert(c0 + ax * (e * k * 1.55) + (ay * math.cos(2 * math.pi * j / segs) + az * math.sin(2 * math.pi * j / segs)) * (h * k * 0.80) - out * (k * 0.12 * e * e), w) for j in range(segs)]
                for j in range(segs):
                    m = (j + 1) % segs
                    s0, s1 = math.sin(2 * math.pi * j / segs), math.sin(2 * math.pi * (j + 1) / segs)
                    sh = 1.0 if math.cos(2 * math.pi * (j + 0.5) / segs) > -0.2 else 0.62
                    va, vb = 0.16 + 0.70 * (a - 1) / rings, 0.16 + 0.70 * a / rings
                    if prev is None:
                        b.face((tail, row[m], row[j]), c.HAIR, sh, uvs=[hp.strip_uv(strip, 0, va), hp.strip_uv(strip, s1, vb), hp.strip_uv(strip, s0, vb)])
                    else:
                        b.face((prev[j], prev[m], row[m], row[j]), c.HAIR, sh, uvs=[hp.strip_uv(strip, s0, va), hp.strip_uv(strip, s1, va), hp.strip_uv(strip, s1, vb), hp.strip_uv(strip, s0, vb)])
                prev = row
            for j in range(segs):
                b.face((prev[j], prev[(j + 1) % segs], head_), c.HAIR, 0.92, uvs=[hp.strip_uv(strip, 0, 0.80)] * 2 + [hp.strip_uv(strip, 0, 0.88)])

    def rope(self, pts, radius, weights, sides=6, samples=14, tone=1.0, v=(0.10, 0.96), flat=1.0, quiet=False):
        """Mechón redondo: rizos, puntas y hebras. `quiet`: con el contorno fino, para la pelusa."""
        b, q = self.b, cr.catmull(pts, samples)
        tans, frames = cr._frames(q)
        strip, n = self.strip("blue"), len(q)
        rows = []
        for i, p in enumerate(q):
            r = max(radius(i / (n - 1)) if callable(radius) else radius, 0.0004)
            x, y = frames[i]
            w = weights(p)
            rows.append([b.vert(p + x * (math.cos(2 * math.pi * j / sides) * r) + y * (math.sin(2 * math.pi * j / sides) * r * flat), w) for j in range(sides)])
        if quiet:
            self.quiet += [v_ for row in rows for v_ in row]
        U = lambda j: abs(2 * ((j % sides) / sides) - 1) * 1.8 - 0.9
        for i in range(n - 1):
            v0, v1 = cg.lerp(*v, i / (n - 1)), cg.lerp(*v, (i + 1) / (n - 1))
            for j in range(sides):
                m = (j + 1) % sides
                b.face((rows[i][j], rows[i][m], rows[i + 1][m], rows[i + 1][j]), c.HAIR, tone, uvs=[hp.strip_uv(strip, U(j), v0), hp.strip_uv(strip, U(j + 1), v0), hp.strip_uv(strip, U(j + 1), v1), hp.strip_uv(strip, U(j), v1)])
        for row, p, t, vv in ((rows[0][::-1], q[0] - tans[0] * 0.0004, 0, v[0]), (rows[-1], q[-1] + tans[-1] * 0.0008, 1, v[1])):
            tip = b.vert(p, weights(p))
            for j in range(sides):
                b.face((row[j], row[(j + 1) % sides], tip), c.HAIR, tone, uvs=[hp.strip_uv(strip, 0, vv)] * 3)

    def done(self):
        """Objeto del pelo, con las piezas cerradas mirando hacia fuera."""
        bm = self.b.bm
        bmesh.ops.recalc_face_normals(bm, faces=[f for f in bm.faces if f not in self.skip])
        oren_hair._outward(bm, self.skip)
        bm.verts.index_update()
        soft = {v.index for v in self.quiet if v.is_valid}
        obj = self.b.to_object("hair")
        obj.data.attributes.new(CALM, "FLOAT", "POINT").data.foreach_set("value", [0.80 if k in soft else 0.0 for k in range(len(obj.data.vertices))])
        obj.data.attributes.new(base.LOCK, "FLOAT", "POINT").data.foreach_set("value", [1.0] * len(obj.data.vertices))
        return obj


def paint_hair(path, name, colors, sheen, swatches, seed=31, size=1024):
    """Ocho mechones y las muestras. `colors` = degradado, líneas, luz, brillo y su centro; `sheen` = halo y vetas."""
    S = hp.SIZE
    hp.PALETTE[name] = colors
    cv = pt.Canvas(S, S, (0, S), (0, S), ss=1)
    rng = np.random.default_rng(seed)
    for k, (u0, u1) in enumerate(oren_hair.STRIPS):
        hp._strand_strip(cv, rng, u0, u1, name, 1.3 * k + 0.4, 0.0)
        x0, w = u0 * S, (u1 - u0) * S
        clip = cv.full(cv.shape([(x0 + 3, 0), (x0 + w - 3, 0), (x0 + w - 3, S), (x0 + 3, S)]))
        for ring in (hp.RING + 0.04, 0.55):
            cv.paint(cv.glow(x0 + w * (0.50 + 0.16 * np.sin(k * 2.3 + ring)), ring * S, w * 0.56, 0.11 * S, 0.0, 1.3), rgb(sheen[0]), 0.34, clip)
            for s in np.linspace(0.16, 0.84, 6) + rng.uniform(-0.05, 0.05, 6):
                mid, half = ring + rng.uniform(-0.016, 0.024), rng.uniform(0.045, 0.100)
                t = np.linspace(-1, 1, 16)
                line = np.stack([x0 + w * (s + 0.02 * t), (mid + half * t) * S], axis=1)
                cv.paint(cv.soft(cv.shape(hp.brush(line, hp.spindle(w * rng.uniform(0.018, 0.042), 0.9))), 3.0), rgb(sheen[1]), 0.40, clip)
        for _ in range(26):                                          # pelos sueltos: líneas muy finas de la raíz a la punta
            s, v0 = rng.uniform(0.04, 0.96), rng.uniform(-0.05, 0.60)
            t = np.linspace(0, 1, 14)
            line = np.stack([x0 + w * (s + rng.uniform(-0.05, 0.05) * t), (v0 + rng.uniform(0.25, 0.55) * t) * S], axis=1)
            cv.paint(cv.shape(hp.brush(line, hp.spindle(rng.uniform(0.9, 1.7)))), rgb(colors[1] if rng.random() < 0.55 else colors[2]), 0.42, clip)
    for sw, stops in swatches.items():
        u0, v0, u1, v1 = hp.SWATCH[sw]
        hp.paint_satin(cv, (u0 * S, v0 * S, u1 * S, v1 * S), stops, [])
    color, _a = cv.result(rgb(colors[0][2][1]))
    f = S // size
    color = color.reshape(size, f, size, f, 3).mean((1, 3))
    return pt.save_image(name, np.concatenate([color, np.ones(color.shape[:2] + (1,), np.float32)], axis=-1), path)


# ---------------------------------------------------------------------------
# Tela
# ---------------------------------------------------------------------------

def around(z, rx, ryf, ryb, yc, cols, fold=None, a0=0.0, a1=360.0, closed=True, e=2.0):
    """Fila de una prenda alrededor del cuerpo: 0 delante y + hacia su izquierda. `z` y `fold` pueden depender del ángulo (radianes);
    `fold` es un relieve en metros. Los puntos van a la misma distancia sobre el contorno, para que la pintura no se estire."""
    def at(t):
        sn, cs = np.sin(t), np.cos(t)
        cs = np.where(np.abs(cs) < 1e-9, 0.0, cs)
        sn, k = np.sign(sn) * np.abs(sn) ** (2 / e), np.sign(cs) * np.abs(cs) ** (2 / e)
        return np.stack([sn * rx, yc - k * np.where(k > 0, ryf, ryb)], -1)

    fine = np.linspace(0, math.pi, 721)
    way = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(at(fine), axis=0), axis=1))])
    row = []
    for j in range(cols):
        a = math.radians(a0 + (a1 - a0) * j / (cols if closed else cols - 1))
        turn = (a + math.pi) % (2 * math.pi) - math.pi
        t = math.copysign(float(np.interp(abs(turn) / math.pi * way[-1], way, fine)), turn)
        q = V((*at(np.float64(t)), 0))
        if fold:
            q += V((math.sin(a), -math.cos(a), 0)) * float(fold(a))
        row.append(V((q.x, q.y, z(a) if callable(z) else z)))
    return row


def cloth(b, P, uvf, region, wf, closed=True, out=None, lining=None, thick=0.0035, tone=None):
    """Tela sobre una rejilla (filas de arriba abajo). `uvf(i, j)`. `lining` = (fila en la que empieza el revés, recorte, región, tono):
    por encima no se ve y no se hace. Devuelve las normales."""
    P = np.asarray([[tuple(q) for q in r] for r in P], float)
    R, C = P.shape[:2]
    N = ao.grid_normals(P, closed)
    out = out or (lambda q: V((q.x, q.y - 0.004, 0.0)))
    ref = np.array([[tuple(out(V(P[i, j]))) for j in range(C)] for i in range(R)])
    rev = (N * ref).sum() < 0
    N = -N if rev else N
    A = [[b.vert(P[i, j], wf(V(P[i, j]))) for j in range(C)] for i in range(R)]
    span = range(C if closed else C - 1)

    def quad(vs, want, reg, sh, uvs):
        n = (vs[1].co - vs[0].co).cross(vs[2].co - vs[0].co) + (vs[2].co - vs[0].co).cross(vs[3].co - vs[0].co)
        if n.dot(V(want)) < 0:
            vs, uvs = vs[::-1], uvs[::-1]
        b.face(vs, reg, sh, uvs=uvs)

    reg = region if callable(region) else (lambda i, j: region)
    tone = tone or (lambda i, j: 1.0)
    for i in range(R - 1):
        for j in span:
            m = (j + 1) % C
            quad([A[i][j], A[i][m], A[i + 1][m], A[i + 1][j]], N[i, j] + N[i + 1, m], reg(i, j), tone(i, j), [uvf(i, j), uvf(i, j + 1), uvf(i + 1, j + 1), uvf(i + 1, j)])
    if lining:
        r0, chart, regb, shade = lining
        B = {i: [b.vert(P[i, j] - N[i, j] * thick, wf(V(P[i, j]))) for j in range(C)] for i in range(r0, R)}
        T = lambda i, j: uv(chart, j / (C if closed else C - 1), (R - 1 - i) / max(R - 1 - r0, 1))
        for i in range(r0, R - 1):
            for j in span:
                m = (j + 1) % C
                quad([B[i][j], B[i][m], B[i + 1][m], B[i + 1][j]], -(N[i, j] + N[i + 1, m]), regb, shade, [T(i, j), T(i, j + 1), T(i + 1, j + 1), T(i + 1, j)])
        for j in span:
            m = (j + 1) % C
            quad([A[-1][j], A[-1][m], B[R - 1][m], B[R - 1][j]], P[-1, j] - P[-2, j], reg(R - 2, j), 0.9, [uvf(R - 1, j), uvf(R - 1, j + 1), uvf(R - 1, j + 1), uvf(R - 1, j)])
        if not closed:
            for j, k in ((0, 1), (C - 1, C - 2)):
                for i in range(r0, R - 1):
                    quad([A[i][j], A[i + 1][j], B[i + 1][j], B[i][j]], P[i, j] - P[i, k], reg(i, min(j, C - 2)), 0.9, [uvf(i, j), uvf(i + 1, j), uvf(i + 1, j), uvf(i, j)])
    return N


def section(p, z):
    """Semianchos del tronco a una altura: lados, delante, detrás y centro."""
    T = np.array(p["torso"])
    return [float(np.interp(z, T[:, 0], T[:, k])) for k in (1, 2, 3, 4)]


def skirt_weights(q):
    """Falda larga: de la cadera a los muslos, cada mitad con el suyo; nunca con la pantorrilla."""
    side, k = 0.5 + 0.5 * max(-1.0, min(1.0, q.x / 0.09)), 0.55 * sm(0.80, 0.45, q.z)
    return {"pelvis": 1 - k, "thigh_l": k * side, "thigh_r": k * (1 - side)} if q.z < 0.98 else bd.spine_weights(q.z)


def shoulder_weights(near, far, top=1.12, pull=0.40):
    """Capa o mantón: el pecho en el centro y, hacia los lados, algo de clavícula y de brazo."""
    def f(q):
        k, s = sm(near, far, abs(q.x)) * sm(top, top + 0.13, q.z), "l" if q.x > 0 else "r"
        return {"spine_03": 1 - (0.35 + pull) * k, f"clavicle_{s}": 0.35 * k, f"upperarm_{s}": pull * k}
    return f


def sleeve(b, p, sx, prof, chart, region, cols=28, fold=None, lining=None, s_range=None, wf=None):
    """Manga por perfil [(distancia al hombro, radio, caída)]; `fold(s, a)` relieve en metros (a: 0 fuera, + delante)."""
    pts = bd.arm_points(p, sx)
    s0, s1 = s_range or (prof[0][0], prof[-1][0])
    P = []
    for s, r, drop in prof:
        ctr = cg.polyline_point(pts, s)[0]
        _d, ax, ay = bd._arm_frame(pts, s, sx)
        side = -ay if sx > 0 else ay
        row = []
        for j in range(cols):
            a = 2 * math.pi * j / cols - math.pi
            e = side * math.cos(a) + ax * math.sin(a)
            row.append(ctr + e * (r + (float(fold(s, a)) if fold else 0.0)) + V((0, 0, -drop * max(0.0, -e.z))))
        P.append(row)
    acc = np.concatenate([[0], np.cumsum([abs(a[0] - b_[0]) + abs(a[1] - b_[1]) for a, b_ in zip(prof, prof[1:])])])
    acc = acc / acc[-1]
    axis = lambda q: q - cg.polyline_point(pts, ao._arm_s(p, sx, q))[0]
    v = (lambda i: (prof[i][0] - s0) / (s1 - s0)) if s_range else (lambda i: acc[i])
    cloth(b, P, lambda i, j: uv(chart, j / cols, v(i)), region, wf or (lambda q: bd.arm_weights(ao._arm_s(p, sx, q), p, sx)), out=axis, lining=lining)
    return P


def forearm(b, p, sx, s0, chart="arm", cols=16, girth=1.0):
    """Antebrazo a la vista, con la sección de los gemelos: la última fila entra en la muñeca, así no queda escalón."""
    pts, T = bd.arm_points(p, sx), np.array(p["arm"])
    rows = [*np.linspace(s0, 0.500, 9), 0.506]
    P = []
    for i, s in enumerate(rows):
        rf, inner, outer = (float(np.interp(s, T[:, 0], T[:, k])) * girth * (0.86 if i == len(rows) - 1 else 1.0) for k in (1, 2, 3))
        ctr = cg.polyline_point(pts, s)[0]
        _d, ax, ay = bd._arm_frame(pts, s, sx)
        side = -ay if sx > 0 else ay
        P.append([ctr + side * (math.cos(a) * (outer if math.cos(a) > 0 else inner)) + ax * (math.sin(a) * rf) for a in (2 * math.pi * j / cols - math.pi for j in range(cols))])
    axis = lambda q: q - cg.polyline_point(pts, ao._arm_s(p, sx, q))[0]
    cloth(b, P, lambda i, j: uv(chart, j / cols, i / (len(rows) - 1)), c.SKIN, lambda q: bd.arm_weights(ao._arm_s(p, sx, q), p, sx), out=axis)


def limb(b, p, sx, zs, radius, chart, region, cols=22, fold=None, v=None, out_scale=1.04, lining=None):
    """Tubo alrededor de la pierna, de arriba abajo: calzones, medias, vueltas. `radius(z)` o lista."""
    pts = bd.leg_points(p, sx)
    P = []
    for i, z in enumerate(zs):
        ctr = cg.polyline_point(pts, max(p["hip"].z - z, 0.0))[0]
        r = radius(z) if callable(radius) else radius[i]
        P.append([V((ctr.x + math.sin(a) * sx * (r + (float(fold(a, z)) if fold else 0.0)), ctr.y - math.cos(a) * (r + (float(fold(a, z)) if fold else 0.0)) * out_scale, z)) for a in (2 * math.pi * j / cols - math.pi for j in range(cols))])
    v = v or (lambda i: 1 - i / (len(zs) - 1))
    wf = lambda q: bd.leg_weights(max(p["hip"].z - q.z, 0.0), p, sx)
    cloth(b, P, lambda i, j: uv(chart, j / cols, v(i)), region, wf, out=lambda q: V((q.x - cg.polyline_point(pts, max(p["hip"].z - q.z, 0))[0].x, q.y - 0.004, 0)), lining=lining)


def ball(b, o, radii, chart, region, w, frame=None, rings=6, segs=10, spot=None):
    """Cuenta o bulto cerrado, con UV alrededor en su recorte (o en un punto fijo, `spot`)."""
    ax, ay, az = frame or (V((1, 0, 0)), V((0, 1, 0)), V((0, 0, 1)))
    o, wf = V(o), (w if callable(w) else (lambda q: w))
    T = lambda j, i: uv(chart, *(spot or (j / segs, i / rings)))
    ends = [b.vert(o + az * (radii[2] * s), wf(o)) for s in (-1, 1)]
    G = []
    for i in range(1, rings):
        e = math.pi * i / rings - math.pi / 2
        G.append([b.vert(q, wf(q)) for q in (o + ax * (math.cos(e) * math.cos(2 * math.pi * j / segs) * radii[0]) + ay * (math.cos(e) * math.sin(2 * math.pi * j / segs) * radii[1]) + az * (math.sin(e) * radii[2]) for j in range(segs))])
    for j in range(segs):
        m = (j + 1) % segs
        b.face((ends[0], G[0][m], G[0][j]), region, 1.0, uvs=[T(j, 0), T(j + 1, 1), T(j, 1)])
        b.face((G[-1][j], G[-1][m], ends[1]), region, 1.0, uvs=[T(j, rings - 1), T(j + 1, rings - 1), T(j, rings)])
        for i in range(rings - 2):
            b.face((G[i][j], G[i][m], G[i + 1][m], G[i + 1][j]), region, 1.0, uvs=[T(j, i + 1), T(j + 1, i + 1), T(j + 1, i + 2), T(j, i + 2)])


def lathe(b, o, prof, axis, chart, region, w, segs=16, x=None, vspan=(0.0, 1.0)):
    """Torno: perfil [(altura, radio)] a lo largo de `axis`."""
    axis = V(axis).normalized()
    x = (V(x) if x else axis.orthogonal()).normalized()
    x = (x - axis * x.dot(axis)).normalized()
    y, o = axis.cross(x), V(o)
    wf = w if callable(w) else (lambda q: w)
    acc = np.concatenate([[0], np.cumsum([math.hypot(p1[0] - p0[0], p1[1] - p0[1]) for p0, p1 in zip(prof, prof[1:])])])
    vv = [cg.lerp(*vspan, float(k)) for k in acc / acc[-1]]
    rows = [[b.vert(q, wf(q)) for q in (o + axis * h + x * (math.cos(2 * math.pi * j / segs) * max(r, 0.0003)) + y * (math.sin(2 * math.pi * j / segs) * max(r, 0.0003)) for j in range(segs))] for h, r in prof]
    for i in range(len(rows) - 1):
        for j in range(segs):
            m = (j + 1) % segs
            b.face((rows[i][j], rows[i][m], rows[i + 1][m], rows[i + 1][j]), region, 1.0, uvs=[uv(chart, j / segs, vv[i]), uv(chart, (j + 1) / segs, vv[i]), uv(chart, (j + 1) / segs, vv[i + 1]), uv(chart, j / segs, vv[i + 1])])
    for row, rev, k in ((rows[0], True, 0), (rows[-1], False, -1)):
        if prof[k][1] > 0.0004:
            b.face(row[::-1] if rev else row, region, 1.0, uvs=[uv(chart, 0.5 + 0.4 * math.cos(2 * math.pi * j / segs), vv[k]) for j in range(segs)])


def seal(b, name):
    """Cierra la pieza: cada isla cerrada mira hacia fuera; las láminas abiertas ya vienen orientadas."""
    bm = b.bm
    seen = set()
    for f0 in list(bm.faces):
        if f0 in seen:
            continue
        part, stack, shut = [], [f0], True
        seen.add(f0)
        while stack:
            f = stack.pop()
            part.append(f)
            for e in f.edges:
                shut = shut and len(e.link_faces) == 2
                for g in e.link_faces:
                    if g not in seen:
                        seen.add(g)
                        stack.append(g)
        if not shut:
            continue
        bmesh.ops.recalc_face_normals(bm, faces=part)
        o = part[0].verts[0].co.copy()
        if sum((f.verts[0].co - o).dot((f.verts[k].co - o).cross(f.verts[k + 1].co - o)) for f in part for k in range(1, len(f.verts) - 1)) < 0:
            bmesh.ops.reverse_faces(bm, faces=part)
    return b.to_object(name)


def hands(p, scale):
    """Manos de los gemelos con menos rejilla, a la medida de cada uno (largo, ancho, grueso)."""
    old, oo.HAND_SCALE = oo.HAND_SCALE, scale
    try:
        return oo.hands(p)
    finally:
        oo.HAND_SCALE = old


@contextlib.contextmanager
def charts(sizes, atlas):
    """Pone un reparto de textura en las herramientas comunes mientras dura el bloque."""
    before = cp.use(sizes, atlas)
    try:
        yield
    finally:
        cp.use(*before)


# ---------------------------------------------------------------------------
# Montaje
# ---------------------------------------------------------------------------

def _reduce(obj, ratio):
    mod = obj.modifiers.new("reduce", "DECIMATE")
    mod.ratio, mod.use_collapse_triangulate = ratio, True
    c.apply_modifier(obj, mod.name)


def _mark_calm(hair, head, reach=0.0034):
    """Marca el pelo que nace de la piel o la roza."""
    tree = BVHTree.FromPolygons([v.co.copy() for v in head.data.vertices], [tuple(q.vertices) for q in head.data.polygons])
    far = lambda q: (tree.find_nearest(q)[3] or 1.0)
    values = [1.0 - sm(reach * 0.6, reach, far(v.co)) if v.co.z > 1.44 else 0.0 for v in hair.data.vertices]
    data = hair.data.attributes[CALM].data
    data.foreach_set("value", [max(v, q.value) for v, q in zip(values, data)])


def _quiet_roots(mesh):
    """Canal B: sin contorno en las raíces, para que el pelo salga de la piel sin borde de casco."""
    me = mesh.data
    calm = np.zeros(len(me.vertices), np.float32)
    me.attributes[CALM].data.foreach_get("value", calm)
    col = me.color_attributes[c.COLOR_ATTRIBUTE]
    values = np.zeros(len(col.data) * 4, np.float32)
    col.data.foreach_get("color_srgb", values)
    values = values.reshape(-1, 4)
    loops = np.zeros(len(me.loops), np.int32)
    me.loops.foreach_get("vertex_index", loops)
    values[:, 2] = np.maximum(values[:, 2], np.round(calm[loops] * 255) / 255)
    col.data.foreach_set("color_srgb", values.ravel())
    me.attributes.remove(me.attributes[CALM])


def construct(mod, variants, export_dir):
    """Malla con el esqueleto común y sus tres texturas."""
    palette = variants[0][1]
    path = lambda name: os.path.join(export_dir, f"{name}.png")
    names, wear = kit.texture_names(mod, variants), mod.OUTFIT
    with ff.in_use(mod.HEAD, mod.FACE), charts(wear.CHARTS, wear.ATLAS):
        p = wear.params()
        clothes = wear.pieces(p)
        head = ah.build()
        hair, extras, outlines = mod.build_hair()
        face = alba_face.draw_atlas(path(names[0]), names[0], palette, ah.facing_table(), ff.hair_shadow(outlines), cell=ff.cell_for(mod.LOOK, mod.HAIRLINE))
        body = wear.paint_texture(path(names[1]), names[1], palette[c.SKIN])
    images = {"Face": face, "Body": body, "Hair": paint_hair(path(names[2]), names[2], *mod.HAIR_COLORS)}
    _mark_calm(hair, head)
    size = kit._scale_about(kit.NECK_PIVOT, mod.HEAD_SCALE)
    for obj in (head, hair, *extras):
        obj.data.transform(size)
    parts = [head, hair, *extras, *clothes]
    for obj in parts:
        ciro._tidy(obj)
        key = obj.name.split(".")[0]
        if key in mod.KEEP:
            _reduce(obj, mod.KEEP[key])
        print("INFO", obj.name, c.triangle_count(obj))
    slots = {id(hair): 1, id(head): 2}
    layout, grip, rp = kit.twin_rig()
    out = alba.finish(mod.MESH_NAME, parts, lambda obj, _poly: slots.get(id(obj), 0), rp, grip, layout, (images["Body"], images["Hair"], face), [path(n) for n in names])
    _quiet_roots(out["mesh"])
    out.update(faces=[face], images=images, materials=[m for m in out["mesh"].data.materials])
    return out
