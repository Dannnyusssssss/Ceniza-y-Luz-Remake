"""Rosas y hojas de Alba: capullo de pétalos enrollados, corona de pétalos anchos con punta y el borde vuelto, y hojas ovaladas de
pocos dientes que se apoyan en el pelo."""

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


# Vueltas de dentro a fuera: (pétalos, radio de la base, apertura en grados, largo, medio arco en grados, vuelta del borde, punta).
FULL = [(2, 0.022, 1, 0.47, 165, 0.00, 0.00), (3, 0.062, 4, 0.53, 98, 0.02, 0.01), (3, 0.132, 9, 0.60, 86, 0.08, 0.02), (4, 0.205, 19, 0.65, 68, 0.26, 0.05),
        (5, 0.265, 36, 0.70, 57, 0.46, 0.08), (5, 0.285, 61, 0.84, 54, 0.44, 0.14)]
SMALL = [(2, 0.030, 2, 0.44, 150, 0.00, 0.00), (3, 0.100, 9, 0.54, 90, 0.08, 0.02), (4, 0.190, 32, 0.68, 66, 0.40, 0.06), (5, 0.230, 62, 0.86, 54, 0.46, 0.12)]


def rose(b, center, normal, radius, weights, swatch="petal", region=c.CLOTH, whorls=FULL, spin=0.0, cols=9, rows=8, uv=None):
    """Todos los pétalos de una vuelta siguen el mismo perfil y cada uno monta por un lado sobre el vecino: no se cortan entre
    ellos. `uv(a, b)`: textura del pétalo (a a lo ancho, b de la base al borde); por defecto, la muestra del pelo."""
    n, ax, ay = _frame(normal)
    o = Vector(center)
    uv = uv or (lambda a, v: hp.swatch_uv(swatch, a, v))
    place = lambda d, rho, z: o + d * (rho * radius) + n * (z * radius)
    steps = 24
    for wi, whorl in enumerate(whorls):
        count, r0, opening, length, wrap, lip = whorl[:6]
        peak = whorl[6] if len(whorl) > 6 else 0.045
        prof = [(r0, -0.10, math.radians(opening * 0.35))]
        for q in range(steps):
            s = (q + 0.5) / steps
            ang = math.radians(opening * (0.35 + 0.75 * s) + 95 * lip * max(0.0, (s - 0.66) / 0.34) ** 1.5)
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
                    # El borde cae hacia los lados y hace punta en el centro; en los de fuera, la punta manda.
                    rim = 0.90 + peak - (0.17 + 0.9 * peak) * abs(u) ** (2.4 - 6.0 * peak) - 0.05 * u * (1 - u * u) + 0.020 * math.sin(5.0 * u + 2.1 * k + wi)
                    rho, z, ang = sample(v * rim)
                    side = 0.030 * u - 0.020 * (1 - u * u) * math.sin(math.pi * v)      # un lado monta sobre el vecino; el centro, abombado
                    th = mid + u * half * (0.78 + 0.22 * math.sin(math.pi * 0.5 * min(v * 1.3, 1.0)))
                    d = ax * math.cos(th) + ay * math.sin(th)
                    fr.append(place(d, rho - side * math.cos(ang), z + side * math.sin(ang)))
                    e = 0.022 * (1 - 0.6 * v)
                    bk.append(place(d, rho - side * math.cos(ang) + e * math.cos(ang), z + side * math.sin(ang) - e * math.sin(ang)))
                front.append(fr)
                back.append(bk)
            vf = [[b.vert(p, weights) for p in r] for r in front]
            vb = [[b.vert(p, weights) for p in r] for r in back]
            q = lambda i, j: uv(j / (cols - 1), i / (rows - 1))
            depth = (0.70 + 0.30 * wi / max(len(whorls) - 1, 1)) * (1.0 - 0.10 * ((k * 2 + wi) % 3))
            for i in range(rows - 1):
                for j in range(cols - 1):
                    ids = [(i, j), (i, j + 1), (i + 1, j + 1), (i + 1, j)]
                    b.face([vf[a][m] for a, m in ids], region, depth, uvs=[q(a, m) for a, m in ids])
                    b.face([vb[a][m] for a, m in reversed(ids)], region, 0.92 * depth, uvs=[q(a, m) for a, m in reversed(ids)])
                for j, flip in ((0, False), (cols - 1, True)):
                    ids = [vf[i][j], vf[i + 1][j], vb[i + 1][j], vb[i][j]]
                    ts = [q(i, j), q(i + 1, j), q(i + 1, j), q(i, j)]
                    b.face(ids[::-1] if flip else ids, region, depth, uvs=ts[::-1] if flip else ts)
            for j in range(cols - 1):
                b.face([vf[-1][j], vf[-1][j + 1], vb[-1][j + 1], vb[-1][j]], region, 1.0, uvs=[uv(0.5, 0.985)] * 4)
    # Fondo oscuro: entre los pétalos no se ve lo que hay detrás.
    r0 = whorls[-1][1] * 2.1
    ring = [b.vert(place(ax * math.cos(t) + ay * math.sin(t), r0, 0.05), weights) for t in (2 * math.pi * k / 12 for k in range(12))]
    top = b.vert(place(ax, 0.0, 0.14), weights)
    for k in range(12):
        b.face([ring[k], ring[(k + 1) % 12], top], region, 0.55, uvs=[uv(0.5, 0.04)] * 3)


def leaf(b, base, tip, normal, width, weights, region=c.EYES, bend=0.25, teeth=4, uv=None, rest=None, cup=0.42):
    """Hoja ovalada y ancha con punta, doblada por el nervio y arqueada, con unos pocos dientes suaves cerca de la punta. `rest(fila)`:
    cuánto hay que levantar una fila de puntos para que se apoye en lo que tiene debajo."""
    base, tip = Vector(base), Vector(tip)
    n = Vector(normal).normalized()
    along = (tip - base).normalized()
    n = (n - along * n.dot(along)).normalized()
    side = along.cross(n)
    ln = (tip - base).length
    uv = uv or (lambda a, v: hp.swatch_uv("leaf", a, v))
    rows = 25
    lines = []
    for i in range(rows):
        v = i / (rows - 1)
        # Silueta: panza hacia el primer tercio y punta larga; los dientes son escalones que miran a la punta.
        w = width * (math.sin(math.pi * min(v, 1.0) ** 0.72) ** 0.82 if 0 < v < 1 else 0.0)
        saw = (v * (teeth + 1)) % 1.0
        w *= 1 + (0.085 * (1 - saw) - 0.045) * cg.smoothstep(0.30, 0.55, v) * cg.smoothstep(1.0, 0.86, v)
        w = max(w, 0.0004)
        o = base + along * (ln * v) + n * (bend * ln * (0.25 * math.sin(math.pi * v) - 0.45 * v * v)) + side * (0.035 * ln * math.sin(math.pi * v))
        lines.append([o - side * w + n * (w * cup), o - side * (w * 0.5) + n * (w * cup * 0.42), o, o + side * (w * 0.5) + n * (w * cup * 0.42), o + side * w + n * (w * cup)])
    if rest is not None:
        up = [rest(r) for r in lines]
        reach = 10                                  # el apoyo se reparte: la hoja se arquea, no se quiebra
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


ROSE_AT = (55.0, 3.0)         # dónde va la rosa grande: ángulo y elevación sobre la cabeza
ROSE_R = 0.0520
# Hojas bajo la rosa: (base, punta) en ángulo y elevación sobre la cabeza, medio ancho en metros y dientes.
LEAVES = [((49, 13), (35.0, 28.0), 0.0135, 3), ((47, 9), (26.5, 22.5), 0.0150, 3), ((46, 4), (25.5, 3.0), 0.0110, 2), ((47, 0), (36.0, -10.0), 0.0080, 2),
          ((54, -3), (49.0, -19.5), 0.0090, 3), ((60, -2), (76.0, -13.0), 0.0150, 4), ((65, 7), (90.0, 5.0), 0.0140, 3)]


def hair_ornament(h):
    """Rosa grande con hojas en la sien izquierda, apoyada sobre el pelo."""
    from alba_hair import HEART, shell

    w = {"head": 1.0}
    b = h.b
    tree = BVHTree.FromBMesh(b.bm)

    def above(p, clear=0.0022):
        """Lo que hay que mover un punto hacia fuera para que quede `clear` por encima del pelo (negativo: le sobra)."""
        d = (p - HEART).normalized()
        hit = tree.ray_cast(HEART + d * 0.40, -d)[0]
        return 0.0 if hit is None else (hit - HEART).length + clear - (p - HEART).length

    rest = lambda row: max(0.0, max(above(q) for q in row))
    around = lambda q, x, y, r: [q + (x * math.cos(t) + y * math.sin(t)) * r for t in (math.pi / 4 * k for k in range(8))]
    a0, e0 = ROSE_AT
    o = shell(a0, e0, 0.036)
    radial = (o - HEART).normalized()
    n, up, sd = _frame(radial + Vector((0.0, -0.42, 0.40)))              # mira adelante y algo hacia arriba
    o += n * (max(above(q, 0.0010) for q in around(o, up, sd, 0.016)) - 0.0075)          # el asiento se hunde un poco entre los mechones
    for base, tip, half, teeth in LEAVES:
        p0, p1 = shell(*base, 0.036), shell(*tip, 0.036)
        mid = (p0 + p1) / 2
        p0 += (p0 - HEART).normalized() * (above(p0) + 0.004)
        p1 += (p1 - HEART).normalized() * (above(p1) + 0.0015)
        leaf(b, p0, p1, mid - HEART, half, w, bend=0.10, teeth=teeth, rest=rest, cup=0.22)
    rose(b, o + n * 0.0010, n, ROSE_R, w, spin=0.55, cols=17, rows=11)
