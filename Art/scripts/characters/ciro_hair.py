"""Pelo de Ciro: corto, en mechones anchos que salen de un remolino adelantado y acaban en puntas; flequillo partido sobre los
ojos, dos aletas a cada lado, nuca en picos y un mechón suelto en lo alto.

Cada mechón es una hoja (`alba_hair.Hair.leaf`) dada por su línea central y su ancho. La línea se apunta como se ve en la vista de
frente (`F`), como dirección desde el centro de la cabeza (`D`) o como punto suelto (`V`).
"""

import math

import bmesh
import numpy as np
from mathutils import Vector

import alba_hair as base
import alba_head as ah
import cage as cg
import ciro_hair_paint as cp
import common as c

WHORL = (19.0, 57.0)      # remolino: ángulo (0 delante, + su izquierda) y elevación
base.REGION["blue"] = c.HAIR


class CiroHair(base.Hair):
    def __init__(self):
        super().__init__()
        self.count["blue"] = 0

    def strip(self, kind):
        self.count[kind] += 1
        return cp.STRIPS[(self.count[kind] * 3) % len(cp.STRIPS)]


def D(a, e, off):
    """Dirección desde el centro de la cabeza (grados) y separación del cráneo."""
    return base.shell(a, e, off)


def F(px, py, off, y=None):
    """Punto visto de frente: milímetros desde el centro (+ su izquierda) y altura sobre el mentón. Sin `y`, sobre el cráneo."""
    x, z = px / 1000, ah.CHIN_Z + py / 1000
    if y is not None:
        return Vector((x, y / 1000, z))
    lo, hi = 0.0, 90.0
    for _ in range(18):
        m = (lo + hi) / 2
        if base.on_head(m, z, off).x < abs(x):
            lo = m
        else:
            hi = m
    q = base.on_head(lo, z, off)
    return Vector((math.copysign(max(abs(x), q.x) if lo > 89 else abs(x), x), q.y, z))


def lock(h, pts, widths, thick=0.0065, tone=1.0, shadow=False, steps=24, across=6, gap=0.0008, face=None):
    """Mechón por su línea central (desde el remolino) y su ancho en milímetros (repartido a lo largo). `face`: hacia dónde mira la hoja."""
    pts = [Vector(q) for q in pts]
    widths = np.interp(np.linspace(0, 1, len(pts)), np.linspace(0, 1, len(widths)), widths)
    left, right, off = [], [], []
    for i, (p, w) in enumerate(zip(pts, widths)):
        t = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized()
        n = Vector(face) if face else base._radial(p)
        s = t.cross(n).normalized() * (w / 2000)
        for out, q in ((left, p + s), (right, p - s)):
            d = q - base.HEART
            out.append((math.degrees(math.atan2(d.x, -d.y)), math.degrees(math.asin(d.z / d.length))))
        d = p - base.HEART
        off.append(d.length - base._shell.radius(d))
    for k in range(1, len(pts)):                               # el ángulo no salta de 180 a -180 dentro de un mechón
        for q in (left, right):
            q[k] = (q[k - 1][0] + (q[k][0] - q[k - 1][0] + 180) % 360 - 180, q[k][1])
    h.leaf(left, right, off, thick, "blue", tone, steps=steps, across=across, shadow=shadow, gap=gap)


def sweep(a, e, o0, o1, n=4):
    """Del remolino a una dirección por el camino más corto sobre la cabeza."""
    unit = lambda x, y: Vector((math.sin(math.radians(x)) * math.cos(math.radians(y)), -math.cos(math.radians(x)) * math.cos(math.radians(y)), math.sin(math.radians(y))))
    d0, d1 = unit(*WHORL), unit(a, e)
    w = max(d0.angle(d1), 1e-3)
    out = []
    for k in range(n):
        t = 0.04 + 0.96 * k / (n - 1)
        d = ((d0 * math.sin((1 - t) * w) + d1 * math.sin(t * w)) / math.sin(w)).normalized()
        out.append(base.HEART + d * (base._shell.radius(d) + cg.lerp(o0, o1, cg.smoothstep(0.0, 0.7, t))))
    return out


ROOT = lambda k=0: D(WHORL[0] + 3 * math.sin(k * 2.4), WHORL[1] - 2.5, 0.012)


def N(phi, z, off):
    """Punto a `off` del cuello."""
    q = ah.neck_point((phi + 180) % 360 - 180, z)
    return q + Vector((q.x, q.y - 0.0115, 0.0)).normalized() * off


def _back(h):
    """Nuca y parte de atrás, de abajo arriba. La oreja queda al aire: por delante de los 118 grados nada baja de ella."""
    for a in range(120, 241, 24):                              # relleno oscuro pegado al cráneo
        lock(h, sweep(a, 18, 0.008, 0.014) + [D(a, -8, 0.014), D(a, -28, 0.010), N(a, 1.492, 0.006), N(a, 1.462, 0.004)], [10, 40, 56, 62, 60, 54, 40, 0], 0.004, 0.62)
    # Nuca: picos que se cierran hacia el cuello.
    for k, a in enumerate((117, 129, 142, 155, 168, 180, 193, 206, 219, 232, 243)):
        side = (a - 180) / 63
        z = 1.449 + 0.007 * math.cos(k * 2.1) + 0.010 * abs(side) ** 3
        lock(h, sweep(a, 10, 0.012, 0.020) + [D(a, -14, 0.0205), D(a, -34, 0.0140), N(a - 2 * side, 1.484, 0.0190), N(a - 3 * side + 4 * math.sin(k * 1.7), z, 0.0190 + 0.005 * (k % 2) + 0.006 * abs(side))], [8, 24, 34, 38, 38, 34, 26, 0], 0.0060, 0.90)
    # Capa media: puntas a distinta altura en la parte baja del cráneo.
    for k, a in enumerate((122, 138, 153, 168, 186, 203, 219, 236)):
        side = (a - 180) / 62
        e = -31.0 + 7.0 * math.sin(k * 2.6 + 0.6) + 4 * abs(side)
        lock(h, sweep(a, 22, 0.014, 0.027) + [D(a, 2, 0.030), D(a + 2, -14, 0.027), D(a + 5 * math.sin(k * 1.9), e, 0.027)], [8, 32, 44, 48, 48, 36, 0], 0.0070, 0.97)
    # Capa de arriba: masas anchas desde el remolino.
    for k, a in enumerate((114, 137, 160, 184, 208, 231, 250)):
        e = -7.0 + 7.0 * math.sin(k * 2.2 + 1.0)
        lock(h, sweep(a, 34, 0.015, 0.031) + [D(a, 16, 0.036), D(a + 3 * math.sin(k * 1.3), e, 0.034 + 0.002 * (k % 2))], [8, 38, 52, 54, 42, 0], 0.0075)


def _flicks(h):
    """Sienes y aletas: puntas que se despegan hacia fuera a los lados y detrás."""
    for sx in (1, -1):
        for a, e, y, z, w in ((47, 12, -0.052, 1.540, 34), (62, 6, -0.030, 1.514, 34), (78, 2, -0.010, 1.528, 34), (93, 3, 0.022, 1.543, 36), (110, 2, 0.050, 1.540, 36)):             # tapan la sien y mueren sobre la oreja
            lock(h, sweep(sx * a, 30, 0.013, 0.021) + [D(sx * a, 14, 0.022), D(sx * a, e - 8, 0.017), Vector((sx * 0.0935, y, z))], [8, 28, 40, 42, w, 24, 0], 0.0055, 0.92)
        lock(h, sweep(sx * 124, 22, 0.014, 0.028) + [D(sx * 125, 2, 0.032), D(sx * 125, -14, 0.030), Vector((sx * 0.108, 0.078, 1.505))], [8, 28, 38, 42, 38, 0], 0.0065, 0.94)
        lock(h, sweep(sx * 122, 10, 0.012, 0.022) + [D(sx * 122, -12, 0.024), D(sx * 121, -32, 0.026), Vector((sx * 0.0800, 0.046, 1.4640))], [8, 26, 34, 38, 34, 0], 0.0060, 0.92)          # bajo la oreja
        lock(h, sweep(sx * 102, 28, 0.015, 0.030) + [D(sx * 108, 12, 0.034), D(sx * 111, 0, 0.0380), Vector((sx * 0.147, 0.058, 1.5365))], [8, 30, 42, 46, 40, 0], 0.0075)
        lock(h, sweep(sx * 80, 36, 0.016, 0.031) + [D(sx * 84, 22, 0.036), D(sx * 87, 10, 0.040), Vector((sx * (0.148 if sx > 0 else 0.143), 0.022, 1.5830 if sx > 0 else 1.5700))], [8, 32, 46, 48, 38, 0], 0.0075)
        lock(h, sweep(sx * 140, 14, 0.015, 0.031) + [D(sx * 143, 0, 0.034), D(sx * 145, -7, 0.039), Vector((sx * 0.090, 0.158, 1.5330))], [8, 34, 46, 46, 38, 0], 0.0070)
        lock(h, sweep(sx * 154, 30, 0.016, 0.034) + [D(sx * 156, 18, 0.038), D(sx * 158, 10, 0.043), Vector((sx * 0.064, 0.178, 1.5930))], [8, 34, 48, 46, 36, 0], 0.0070)
    # Punta larga de arriba, hacia su derecha y atrás.
    lock(h, [D(8, 66, 0.014), D(-34, 72, 0.030), D(-88, 62, 0.040), D(-106, 50, 0.049), Vector((-0.130, 0.076, 1.6950))], [8, 40, 54, 44, 0], 0.0085)


def _front(h):
    """Flequillo, patillas y sienes."""
    # Fondo en sombra: entre dos puntas se ve pelo, no frente.
    for px in (-62, -36, -10, 14, 38, 62):
        lock(h, [ROOT(), F(px * 0.55 + 12, 232, 0.017), F(px * 0.9 + 3, 190, 0.016), F(px, 158, 0.0125), F(px * 1.02, 137, 0.0095)], [8, 26, 32, 28, 0], 0.0035, 0.66)
    L = [  # (puntos de frente: x, altura sobre el mentón, separación), anchos
        # sienes: por delante de la oreja
        ([(-27, 256, .017), (-69, 214, .021), (-84.5, 165, .021), (-85, 119, .014), (-65, 78, .0085)], [8, 30, 38, 36, 30, 0], 1.0),
        ([(57, 242, .018), (77.5, 196, .021), (89.5, 154, .021), (86, 119, .014), (65.5, 72, .0085)], [8, 30, 38, 36, 28, 0], 1.0),
        # flequillo, de los lados al centro
        ([(-17, 249, .018), (-52, 210, .022), (-69, 168, .022), (-77, 123, .0125)], [8, 28, 36, 30, 0], 1.0),
        ([(60, 230, .020), (73, 186, .022), (75, 152, .0195), (74, 119, .0125)], [8, 28, 32, 26, 0], 1.0),
        ([(46, 238, .021), (60, 196, .024), (67.5, 161, .021), (62, 137, .0165)], [8, 30, 32, 24, 0], 1.0),
        ([(-3, 241, .021), (-31, 200, .025), (-45, 161, .023), (-54.5, 126, .0145)], [8, 30, 36, 30, 0], 1.0),
        ([(10, 235, .022), (-13, 196, .027), (-19, 161, .025), (-24.5, 129, .017)], [8, 28, 32, 26, 0], 1.0),
        ([(34, 231, .023), (29, 189, .027), (23, 154, .024), (12, 122, .0165)], [8, 28, 30, 25, 0], 1.0),
        ([(18, 235, .025), (4, 189, .031), (-8, 147, .028), (-23, 99.5, .0165)], [8, 32, 42, 37, 0], 1.0),
    ]
    for k, (pts, w, tone) in enumerate(L):
        lock(h, [ROOT(k)] + [F(*q) for q in pts], w, 0.0062, tone, shadow=True)
    # Hebra que cruza el flequillo.
    lock(h, [F(22, 232, .034), F(14, 200, .036), F(-6, 188, .036), F(-22, 184, .034)], [3, 9, 8, 0], 0.0022)


def _ahoge(h):
    """Mechón suelto de lo alto: sube desde el remolino y se curva hacia su derecha."""
    P = [Vector((0.027, -0.060, 1.676)), Vector((0.0365, -0.079, 1.7120)), Vector((0.0310, -0.074, 1.7300)), Vector((0.0130, -0.064, 1.7410)), Vector((-0.0115, -0.054, 1.7440))]
    b, strip = h.b, h.strip("blue")
    n, ring = 16, 8
    path = [base._catmull(P, k / n) for k in range(n + 1)]
    uv = lambda s, t: base.hp.strip_uv(strip, s, 0.10 + 0.85 * t)
    rows = []
    for k, p in enumerate(path[:-1]):
        t = (path[min(k + 1, n)] - path[max(k - 1, 0)]).normalized()
        x = t.cross(Vector((0, -1, 0))).normalized()
        y = t.cross(x)
        r = 0.0098 * (1 - k / n) ** 0.75 * (0.62 + 0.38 * min(k / 4, 1))
        rows.append([b.vert(p + x * (math.cos(2 * math.pi * j / ring) * r) + y * (math.sin(2 * math.pi * j / ring) * r * 0.62), {"head": 1.0}) for j in range(ring)])
    tip = b.vert(path[-1], {"head": 1.0})
    for k in range(n):
        for j in range(ring):
            m = (j + 1) % ring
            s0, s1 = math.cos(2 * math.pi * j / ring), math.cos(2 * math.pi * (j + 1) / ring)
            if k == n - 1:
                b.face((rows[k][j], rows[k][m], tip), c.HAIR, 1.0, uvs=[uv(s0, k / n), uv(s1, k / n), uv(0, 1)])
            else:
                b.face((rows[k][j], rows[k][m], rows[k + 1][m], rows[k + 1][j]), c.HAIR, 1.0, uvs=[uv(s0, k / n), uv(s1, k / n), uv(s1, (k + 1) / n), uv(s0, (k + 1) / n)])


def build():
    """(objeto del pelo, siluetas del flequillo para su sombra)."""
    base._shell = base._Shell()                                # el cráneo de Ciro
    h = CiroHair()
    scalp = base._scalp(h)
    _back(h)
    _flicks(h)
    _front(h)
    _ahoge(h)
    skip = set(scalp)
    bmesh.ops.recalc_face_normals(h.b.bm, faces=[f for f in h.b.bm.faces if f not in skip])
    obj = h.b.to_object("hair")
    obj.data.attributes.new(base.LOCK, "FLOAT", "POINT").data.foreach_set("value", [1.0] * len(obj.data.vertices))
    return obj, h.front
