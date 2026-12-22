"""Rosas y hojas de Alba: pétalos en espiral con el borde vuelto, y hojas dentadas con nervio."""

import math

from mathutils import Vector
from mathutils.bvhtree import BVHTree

import alba_hair_paint as hp
import cage as cg
import common as c


def _frame(normal, up=(0, 0, 1)):
    n = Vector(normal).normalized()
    a = Vector(up) - n * Vector(up).dot(n)
    if a.length < 1e-4:
        a = Vector((1, 0, 0)) - n * n.x
    a.normalize()
    return n, a, n.cross(a)


# Vueltas de dentro a fuera: (pétalos, radio de la base, apertura en grados, largo, medio arco en grados, vuelta del borde).
FULL = [(3, 0.035, 4, 0.50, 100, 0.00), (3, 0.070, 12, 0.56, 84, 0.18), (4, 0.110, 24, 0.64, 70, 0.38), (5, 0.155, 40, 0.76, 58, 0.55), (5, 0.195, 58, 0.88, 52, 0.60), (6, 0.225, 78, 0.94, 45, 0.45)]
SMALL = [(3, 0.050, 8, 0.50, 100, 0.05), (4, 0.110, 34, 0.70, 68, 0.45), (5, 0.170, 68, 0.94, 52, 0.55)]


def rose(b, center, normal, radius, weights, swatch="petal", region=c.CLOTH, whorls=FULL, spin=0.0, cols=7, rows=6, uv=None):
    """Capullo cerrado en el centro y pétalos cada vez más abiertos, con el borde vuelto hacia fuera. Todos los pétalos de una
    vuelta siguen el mismo perfil y cada uno monta por un lado sobre el vecino: no se cortan entre ellos.
    `uv(a, b)`: textura del pétalo (a a lo ancho, b de la base al borde); por defecto, la muestra del pelo."""
    n, ax, ay = _frame(normal)
    o = Vector(center)
    uv = uv or (lambda a, v: hp.swatch_uv(swatch, a, v))
    place = lambda d, rho, z: o + d * (rho * radius) + n * (z * radius)
    steps = 20
    for wi, (count, r0, opening, length, wrap, lip) in enumerate(whorls):
        prof = [(r0, -0.10, math.radians(opening * 0.35))]
        for q in range(steps):
            s = (q + 0.5) / steps
            ang = math.radians(opening * (0.35 + 0.75 * s) + 95 * lip * max(0.0, (s - 0.68) / 0.32) ** 1.4)
            rho, z, _ = prof[-1]
            prof.append((rho + math.sin(ang) * length / steps, z + math.cos(ang) * length / steps, ang))

        def sample(s):
            x = min(max(s, 0.0), 1.0) * steps
            i = min(int(x), steps - 1)
            return [p0 + (p1 - p0) * (x - i) for p0, p1 in zip(prof[i], prof[i + 1])]

        for k in range(count):
            mid = spin + 2 * math.pi * (k / count + 0.381966 * wi)
            half = math.radians(wrap)
            front, back = [], []
            for i in range(rows):
                v = i / (rows - 1)
                fr, bk = [], []
                for j in range(cols):
                    u = -1 + 2 * j / (cols - 1)
                    # El borde baja en redondo hacia los lados y hace una punta suave en el centro.
                    rim = 0.955 - 0.21 * abs(u) ** 2.6 + 0.045 * math.exp(-(u / 0.26) ** 2)
                    rho, z, ang = sample(v * rim)
                    side = 0.028 * u - 0.016 * (1 - u * u) * math.sin(math.pi * v)      # un lado monta sobre el vecino; el centro, abombado
                    th = mid + u * half * (0.80 + 0.20 * math.sin(math.pi * 0.5 * min(v * 1.3, 1.0)))
                    d = ax * math.cos(th) + ay * math.sin(th)
                    fr.append(place(d, rho - side * math.cos(ang), z + side * math.sin(ang)))
                    e = 0.024 * (1 - 0.6 * v)
                    bk.append(place(d, rho - side * math.cos(ang) + e * math.cos(ang), z + side * math.sin(ang) - e * math.sin(ang)))
                front.append(fr)
                back.append(bk)
            vf = [[b.vert(p, weights) for p in r] for r in front]
            vb = [[b.vert(p, weights) for p in r] for r in back]
            q = lambda i, j: uv(j / (cols - 1), i / (rows - 1))
            depth = 0.80 + 0.20 * wi / max(len(whorls) - 1, 1)
            for i in range(rows - 1):
                for j in range(cols - 1):
                    ids = [(i, j), (i, j + 1), (i + 1, j + 1), (i + 1, j)]
                    b.face([vf[a][m] for a, m in ids], region, depth, uvs=[q(a, m) for a, m in ids])
                    b.face([vb[a][m] for a, m in reversed(ids)], region, 0.86 * depth, uvs=[q(a, m) for a, m in reversed(ids)])
                for j, flip in ((0, False), (cols - 1, True)):
                    ids = [vf[i][j], vf[i + 1][j], vb[i + 1][j], vb[i][j]]
                    ts = [q(i, j), q(i + 1, j), q(i + 1, j), q(i, j)]
                    b.face(ids[::-1] if flip else ids, region, depth, uvs=ts[::-1] if flip else ts)
            for j in range(cols - 1):
                b.face([vf[-1][j], vf[-1][j + 1], vb[-1][j + 1], vb[-1][j]], region, 1.0, uvs=[uv(0.5, 0.985)] * 4)
    # Fondo oscuro: entre los pétalos no se ve lo que hay detrás.
    r0 = whorls[-1][1] * 1.25
    ring = [b.vert(place(ax * math.cos(t) + ay * math.sin(t), r0, 0.02), weights) for t in (2 * math.pi * k / 12 for k in range(12))]
    top = b.vert(place(ax, 0.0, 0.10), weights)
    for k in range(12):
        b.face([ring[k], ring[(k + 1) % 12], top], region, 0.55, uvs=[uv(0.5, 0.04)] * 3)


def leaf(b, base, tip, normal, width, weights, region=c.EYES, bend=0.25, teeth=7, uv=None, rest=None):
    """Hoja dentada, doblada por el nervio y arqueada hacia la punta. `rest(fila)`: cuánto hay que levantar una fila de puntos para
    que se apoye en lo que tiene debajo."""
    base, tip = Vector(base), Vector(tip)
    n = Vector(normal).normalized()
    along = (tip - base).normalized()
    n = (n - along * n.dot(along)).normalized()
    side = along.cross(n)
    ln = (tip - base).length
    uv = uv or (lambda a, v: hp.swatch_uv("leaf", a, v))
    rows = teeth * 2 + 1
    lines = []
    for i in range(rows):
        v = i / (rows - 1)
        w = width * (math.sin(math.pi * min(v * 0.92 + 0.05, 1.0)) ** 0.75) * (1.0 if i % 2 else 0.84)
        if i == rows - 1:
            w = 0.0004
        o = base + along * (ln * v) + n * (bend * ln * (0.25 * math.sin(math.pi * v) - 0.45 * v * v))
        shift = along * (ln * 0.022 if i % 2 else 0.0)
        lines.append([o - side * w + shift + n * (w * 0.42), o - side * (w * 0.5) + n * (w * 0.17), o, o + side * (w * 0.5) + n * (w * 0.17), o + side * w + shift + n * (w * 0.42)])
    if rest is not None:
        up = [rest(r) for r in lines]
        reach = 5                                   # el apoyo se reparte: la hoja se arquea, no se quiebra
        up = [max(up[j] * (1 - ((i - j) / reach) ** 2) for j in range(max(0, i - reach + 1), min(rows, i + reach))) for i in range(rows)]
        lines = [[q + n * u for q in r] for r, u in zip(lines, up)]
    top = [[b.vert(q, weights) for q in r] for r in lines]
    bot = [[b.vert(q - n * 0.0011, weights) for q in r] for r in lines]
    across = (0.0, 0.25, 0.5, 0.75, 1.0)
    q = lambda i, j: uv(across[j], i / (rows - 1))
    for i in range(rows - 1):
        for j in range(4):
            ids = [(i, j), (i, j + 1), (i + 1, j + 1), (i + 1, j)]
            b.face([top[a][m] for a, m in ids], region, 1.0, uvs=[q(a, m) for a, m in ids])
            b.face([bot[a][m] for a, m in reversed(ids)], region, 0.68, uvs=[q(a, m) for a, m in reversed(ids)])
        for j in (0, 4):
            ids = [top[i][j], top[i + 1][j], bot[i + 1][j], bot[i][j]]
            b.face(ids if j == 0 else ids[::-1], region, 0.8, uvs=[q(i, j)] * 4)


def hair_ornament(h):
    """Rosa grande con hojas en la sien izquierda y dos pequeñas al lado, apoyadas sobre el pelo."""
    from alba_hair import on_head

    w = {"head": 1.0}
    b = h.b
    tree = BVHTree.FromBMesh(b.bm)
    heart = Vector((0, 0.022, 1.570))

    def above(p, clear=0.0022):
        """Lo que hay que mover un punto hacia fuera para que quede `clear` por encima del pelo (negativo: le sobra)."""
        d = (p - heart).normalized()
        hit = tree.ray_cast(heart + d * 0.40, -d)[0]
        return 0.0 if hit is None else (hit - heart).length + clear - (p - heart).length

    rest = lambda row: max(0.0, max(above(q) for q in row))
    around = lambda q, x, y, r: [q + (x * math.cos(t) + y * math.sin(t)) * r for t in (math.pi / 3 * k for k in range(6))]
    o = on_head(57, 1.640, 0.034)
    n = (on_head(57, 1.640, 0.06) - on_head(57, 1.640, 0.0)).normalized() + Vector((0.0, -0.42, 0.06))
    n, up, sd = _frame(n)
    o += n * max(above(q, 0.0010) for q in around(o, up, sd, 0.016))
    # Hojas de abajo y de la derecha: salen de detrás de la rosa.
    for ang, ln, wd, tilt in ((152, 0.040, 0.0115, 0.10), (220, 0.056, 0.0145, 0.15), (246, 0.044, 0.0115, 0.30)):
        d = up * math.cos(math.radians(ang)) + sd * math.sin(math.radians(ang))
        leaf(b, o + d * 0.020 - n * 0.004, o + d * (0.026 + ln) - n * (0.006 + 0.010 * tilt), n, wd, w, rest=rest)
    # Las del lado del flequillo se apoyan encima del pelo, siguiendo la curva de la cabeza.
    for (pa, za), (pt_, zt), off, wd in (((44, 1.654), (19, 1.668), 0.040, 0.0150), ((44, 1.632), (22, 1.617), 0.040, 0.0130)):
        base, tip = on_head(pa, za, off - 0.004), on_head(pt_, zt, off)
        mid = on_head((pa + pt_) / 2, (za + zt) / 2, off)
        leaf(b, base, tip, mid - heart, wd, w, bend=0.06, rest=rest)
    rose(b, o - n * 0.0025, n, 0.0385, w, spin=0.35, cols=8, rows=7)
    for dv, r, tilt in ((up * -0.050 + sd * -0.004, 0.0165, 0.55), (up * 0.046 + sd * -0.004, 0.0150, 0.60)):
        q = o + dv
        q += (q - heart).normalized() * max(above(e, 0.0012) for e in around(q, up, sd, r * 0.45))
        rose(b, q, n + dv.normalized() * tilt, r, w, whorls=SMALL, cols=6, rows=5, spin=1.1)
