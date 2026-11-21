"""Ropa de Alba hecha con geometría: cuello alto con gema, mangas, ribetes, cinturón, falda tableada, capa y botas.

Todo en espacio de diseño y ajustado a los perfiles del cuerpo (`body.alba_params`). Cada pieza lleva sus pesos.
"""

import math

import bmesh
from mathutils import Vector

import body as bd
import cage as cg
import common as c
from shapes import ellipsoid, tube_band

INNER = 0.80


def torso_section(p, z):
    """Semiancho, semifondos y centro del tronco a una altura (interpolando la tabla de anillos)."""
    rows = p["torso"]
    for a, b in zip(rows, rows[1:]):
        if a[0] <= z <= b[0]:
            t = (z - a[0]) / (b[0] - a[0])
            return tuple(cg.lerp(x, y, t) for x, y in zip(a[1:], b[1:]))
    return rows[0][1:] if z < rows[0][0] else rows[-1][1:]


# ---------------------------------------------------------------------------
# Cuello alto y gema
# ---------------------------------------------------------------------------

def collar(p):
    b = c.Builder()
    cols = 26
    gap = math.radians(16)  # abertura delantera
    # Ángulos medidos desde +X hacia +Y; delante es 270 grados.
    angles = [math.radians(270) + gap + (2 * math.pi - 2 * gap) * k / (cols - 1) for k in range(cols)]
    rows = [
        # (z delante, z detrás, semiancho, semifondo delante, semifondo detrás, centro y)
        (1.362, 1.372, 0.075, 0.064, 0.064, 0.008),
        (1.383, 1.400, 0.065, 0.056, 0.057, 0.010),
        (1.396, 1.428, 0.063, 0.055, 0.056, 0.011),
    ]
    grid = []
    for zf, zb, rx, ryf, ryb, yc in rows:
        row = []
        for a in angles:
            back = (math.sin(a) + 1) / 2
            z = cg.lerp(zf, zb, back)
            ry = ryb if math.sin(a) > 0 else ryf
            q = Vector((math.cos(a) * rx, yc + math.sin(a) * ry, z))
            row.append(b.vert(q, bd.spine_weights(min(z, 1.36))))
        grid.append(row)
    for r0, r1 in zip(grid, grid[1:]):
        for k in range(cols - 1):
            b.face((r0[k], r0[k + 1], r1[k + 1], r1[k]), c.ACCENT)
    bmesh.ops.recalc_face_normals(b.bm, faces=b.bm.faces)
    # Que las caras miren hacia fuera del cuello.
    for f in b.bm.faces:
        cen = f.calc_center_median()
        if f.normal.dot(Vector((cen.x, cen.y - 0.01, 0))) < 0:
            f.normal_flip()
    # Gema con engarce.
    w = {"spine_03": 1.0}
    gem_c = Vector((0.0, -0.066, 1.372))
    ellipsoid(b, gem_c, (0.0085, 0.0045, 0.0105), c.BLADE, w)
    tube_band(b, [gem_c + Vector((math.cos(a) * 0.0095, 0.002, math.sin(a) * 0.0118)) for a in
                  (2 * math.pi * k / 14 for k in range(14))], (0, 1, 0), 0.004, 0.0022, c.ACCENT, lambda q: w)
    obj = b.to_object("collar")
    return obj


# ---------------------------------------------------------------------------
# Mangas, brazales y botas
# ---------------------------------------------------------------------------

def _arm_section(p, s):
    rows = p["arm"]
    vals = cg.sample_profile([(r[0], r[1], r[2], r[3], r[4]) for r in rows], s)
    return vals


def sleeves_and_trims(p, puff=True):
    b = c.Builder()
    for sx in (1, -1):
        pts = bd.arm_points(p, sx)
        # Manga corta abullonada: anillos que se separan del brazo hasta el bajo.
        rings = []
        s_list = [0.050, 0.070, 0.092, 0.112, 0.128]
        for i, s in enumerate(s_list):
            center, _ = cg.polyline_point(pts, s)
            d, ax, ay = bd._arm_frame(pts, s, sx)
            inner = ay if sx > 0 else -ay
            rf, r_in, r_out, e = _arm_section(p, s)
            k = i / (len(s_list) - 1)
            off = (0.0035 + 0.0105 * k ** 0.8) if puff else (0.0045 + 0.0035 * k)
            lobes = (lambda a, k=k: 1.0 + 0.045 * k * math.cos(6 * a)) if puff else None
            ring_pts = cg.ring(center, ax, inner, rf + off, r_in + off * 0.8, 16, ry_neg=r_out + off, radial=lobes)
            rings.append([b.vert(q, bd.arm_weights(s, p, sx)) for q in ring_pts])
        cg.connect_rings(b, rings, lambda i, j: (c.OUTFIT, 1.0))
        # Ribete en el bajo de la manga.
        hem = [v.co.copy() for v in rings[-1]]
        d = (pts[1] - pts[0]).normalized()
        tube_band(b, hem, d, 0.010, 0.0042, c.ACCENT, lambda q, sx=sx: bd.arm_weights(0.128, p, sx), offset=-0.001)
        # Ribete del brazal (arriba) y puño en la muñeca.
        for s, h, th in ((p["bracer"][0], 0.009, 0.0035), (p["bracer"][1] - 0.006, 0.007, 0.003)):
            center, _ = cg.polyline_point(pts, s)
            dd, ax, ay = bd._arm_frame(pts, s, sx)
            inner = ay if sx > 0 else -ay
            rf, r_in, r_out, e = _arm_section(p, s)
            loop = cg.ring(center, ax, inner, rf, r_in, 16, ry_neg=r_out)
            tube_band(b, loop, dd, h, th, c.ACCENT, lambda q, s=s, sx=sx: bd.arm_weights(s, p, sx), offset=0.0005)
        # Puño de la bota: una vuelta ancha y algo abierta.
        lpts = bd.leg_points(p, sx)
        s_top = p["boot_top"]
        center, _ = cg.polyline_point(lpts, s_top)
        a0, _ = cg.polyline_point(lpts, s_top - 0.02)
        a1, _ = cg.polyline_point(lpts, s_top + 0.02)
        dd = (a1 - a0).normalized()
        ax, ay = cg.frame_along(dd, (sx, 0, 0))
        front = ay if ay.y < 0 else -ay
        loop = cg.ring(center + dd * 0.006, ax, front, 0.0525, 0.049, 20, ry_neg=0.0565)
        tube_band(b, loop, dd, 0.026, 0.0075, c.BOOTS, lambda q, sx=sx: bd.leg_weights(s_top, p, sx), shade=0.92)
        tube_band(b, [q + (q - center).normalized() * 0.0 for q in loop], dd, 0.006, 0.004, c.ACCENT,
                  lambda q, sx=sx: bd.leg_weights(s_top, p, sx), offset=0.0072)
    bmesh.ops.recalc_face_normals(b.bm, faces=b.bm.faces)
    return b.to_object("trims")


# ---------------------------------------------------------------------------
# Cinturón y falda
# ---------------------------------------------------------------------------

def belt(p, z=1.003, offset=0.007):
    b = c.Builder()
    rx, ryf, ryb, yc, e = torso_section(p, z)
    loop = cg.ring((0, yc, z), (1, 0, 0), (0, 1, 0), rx + offset, ryb + offset, 32, exponent=e, ry_neg=ryf + offset)
    tube_band(b, loop, (0, 0, 1), 0.030, 0.0075, c.BOOTS, lambda q: bd.spine_weights(q.z))
    # Hebilla redondeada delante, con una gema pequeña.
    front_y = yc - ryf - offset - 0.009
    w = bd.spine_weights(z)
    buckle = [Vector((math.cos(a) * 0.020, front_y, z + math.sin(a) * 0.017)) for a in (2 * math.pi * k / 16 for k in range(16))]
    tube_band(b, buckle, (0, 1, 0), 0.006, 0.0045, c.ACCENT, lambda q: w)
    ellipsoid(b, (0.0, front_y - 0.001, z), (0.0085, 0.004, 0.0075), c.ACCENT, w, shade=0.85)
    bmesh.ops.recalc_face_normals(b.bm, faces=b.bm.faces)
    return b.to_object("belt")


SKIRT_TOP = 1.008
SKIRT_HEIGHTS = [1.008, 0.975, 0.935, 0.890, 0.845, 0.800, 0.760, 0.728, 0.712]
SKIRT_HEM_FRONT, SKIRT_HEM_BACK = 0.712, 0.690


def skirt_point(p, a, t, zig=0.0):
    """Punto de la falda (sin pliegue si zig = 0) en el ángulo `a` (desde +X hacia +Y) y la fracción `t` de alto."""
    rx0, ryf0, ryb0, yc0, e0 = torso_section(p, SKIRT_TOP)
    flare = 1.0 + 0.80 * t ** 0.6
    amp = 0.010 * min(t * 2.2, 1.0)
    back = (math.sin(a) + 1) / 2
    ry = (ryb0 if math.sin(a) > 0 else ryf0) + 0.011
    x, y = cg.superellipse(a, rx0 + 0.011, ry, e0)
    radial = Vector((x, y, 0))
    q = Vector((0, yc0 + 0.010 * t + 0.010 * t * back, 0)) + radial * flare + radial.normalized() * (amp * zig)
    z_end = cg.lerp(SKIRT_HEM_FRONT, SKIRT_HEM_BACK, back)
    q.z = cg.lerp(SKIRT_TOP, z_end, t)
    return q


def skirt_weights(q):
    """Arriba sigue a la pelvis; hacia el bajo, a los dos paneles skirt_* más cercanos en ángulo."""
    import skeleton as sk

    k = cg.smoothstep(0.995, 0.925, q.z)
    phi = math.degrees(math.atan2(q.x, -(q.y - 0.012)))  # 0 delante, + hacia su izquierda
    centers = []
    for s, sx in (("l", 1), ("r", -1)):
        for panel, deg in sk.SKIRT_PANELS.items():
            centers.append((deg * sx, f"skirt_{panel}_{s}"))
    centers.sort()
    ring = centers + [(centers[0][0] + 360.0, centers[0][1])]
    if phi < centers[0][0]:
        phi += 360.0
    w = {"pelvis": 1.0 - k}
    for (a0, n0), (a1, n1) in zip(ring, ring[1:]):
        if a0 <= phi <= a1:
            t = cg.smoothstep(0.0, 1.0, (phi - a0) / (a1 - a0))
            w[n0] = w.get(n0, 0.0) + k * (1 - t)
            w[n1] = w.get(n1, 0.0) + k * t
            break
    return w


def skirt(p):
    b = c.Builder()
    pleats = 18
    cols = pleats * 3
    heights = SKIRT_HEIGHTS
    grid = []
    for i, z0 in enumerate(heights):
        t = (SKIRT_TOP - z0) / (SKIRT_TOP - heights[-1])
        row = []
        for j in range(cols):
            a = 2 * math.pi * j / cols
            zig = (1.0, -0.35, -0.35)[j % 3]
            q = skirt_point(p, a, t, zig)
            row.append(b.vert(q, skirt_weights(q)))
        grid.append(row)
    for i in range(len(grid) - 1):
        for j in range(cols):
            j2 = (j + 1) % cols
            region = c.ACCENT if i == len(grid) - 2 else c.OUTFIT_DARK
            b.face((grid[i][j], grid[i][j2], grid[i + 1][j2], grid[i + 1][j]), region)
    bmesh.ops.recalc_face_normals(b.bm, faces=b.bm.faces)
    for f in b.bm.faces:
        cen = f.calc_center_median()
        if f.normal.dot(Vector((cen.x, cen.y, 0))) < 0:
            f.normal_flip()
    obj = b.to_object("skirt")
    c.solidify(obj, 0.0035, offset=-1.0, inner_shade=INNER)
    return obj


# ---------------------------------------------------------------------------
# Capa
# ---------------------------------------------------------------------------

def cape_weights(q):
    """Arriba sigue al pecho (y a la clavícula por los lados); abajo, a las cadenas cape_l / _c / _r."""
    az = math.degrees(math.atan2(q.x, q.y - 0.02))
    left = cg.smoothstep(10, 50, az)
    right = cg.smoothstep(10, 50, -az)
    center = max(0.0, 1 - left - right)
    total = {}
    top = cg.smoothstep(1.345, 1.290, q.z)  # 0 arriba (pecho), 1 ya en la cadena
    if top < 1.0:
        base = 1 - top
        side = min(abs(q.x) / 0.14, 1.0) * 0.45
        total["spine_03"] = base * (1 - side)
        if side > 0:
            total["clavicle_l" if q.x > 0 else "clavicle_r"] = base * side
    for name, k in (("l", left), ("c", center), ("r", right)):
        if k <= 0 or top <= 0:
            continue
        chain = [f"cape_{name}_01", f"cape_{name}_02", f"cape_{name}_03"]
        edges = [1.165, 0.995]
        z = q.z
        if z > edges[0] + 0.04:
            ws = {chain[0]: 1.0}
        elif z > edges[0] - 0.04:
            t = cg.smoothstep(edges[0] + 0.04, edges[0] - 0.04, z)
            ws = {chain[0]: 1 - t, chain[1]: t}
        elif z > edges[1] + 0.04:
            ws = {chain[1]: 1.0}
        elif z > edges[1] - 0.04:
            t = cg.smoothstep(edges[1] + 0.04, edges[1] - 0.04, z)
            ws = {chain[1]: 1 - t, chain[2]: t}
        else:
            ws = {chain[2]: 1.0}
        for n, w in ws.items():
            total[n] = total.get(n, 0) + w * k * top
    return total


CAPE_ROWS = [
    # (z del centro, semiancho, fondo detrás, centro y, ángulo máximo desde la espalda en grados)
    (1.392, 0.072, 0.052, 0.012, 100),
    (1.380, 0.118, 0.070, 0.008, 96),
    (1.352, 0.158, 0.080, 0.006, 90),
    (1.300, 0.168, 0.088, 0.004, 82),
    (1.215, 0.166, 0.096, 0.002, 76),
    (1.120, 0.164, 0.102, 0.004, 72),
    (1.020, 0.174, 0.114, 0.008, 70),
    (0.930, 0.188, 0.134, 0.012, 66),
    (0.860, 0.198, 0.152, 0.014, 63),
    (0.815, 0.202, 0.162, 0.016, 61),
    (0.795, 0.203, 0.164, 0.016, 61),
]


def cape(p):
    b = c.Builder()
    cols = 31
    grid = []
    n_rows = len(CAPE_ROWS)
    for i, (z, rx, ry, yc, amax) in enumerate(CAPE_ROWS):
        row = []
        v = i / (n_rows - 1)
        for j in range(cols):
            u = -1 + 2 * j / (cols - 1)
            ang = math.radians(amax) * u
            # Pliegues que crecen hacia el bajo.
            fold = 1 + 0.060 * cg.smoothstep(0.25, 1.0, v) * math.cos(ang * 5.5 + 0.4)
            # El bajo sube hacia los lados (corte redondeado).
            lift = (0.10 * abs(u) ** 2.4) * cg.smoothstep(0.45, 1.0, v)
            q = Vector((math.sin(ang) * rx * fold, yc + math.cos(ang) * ry * fold, z + lift))
            row.append(b.vert(q, cape_weights(q)))
        grid.append(row)
    for i in range(n_rows - 1):
        for j in range(cols - 1):
            region = c.OUTFIT_DARK if i == n_rows - 2 else c.CLOTH
            b.face((grid[i][j], grid[i][j + 1], grid[i + 1][j + 1], grid[i + 1][j]), region)
    bmesh.ops.recalc_face_normals(b.bm, faces=b.bm.faces)
    for f in b.bm.faces:
        cen = f.calc_center_median()
        if f.normal.dot(Vector((cen.x, cen.y - 0.01, 0))) < 0:
            f.normal_flip()
    # Broches dorados en las esquinas de arriba (pieza aparte: no lleva grosor).
    bc = c.Builder()
    for sx in (1, -1):
        j = cols - 1 if sx > 0 else 0
        corner = (grid[1][j].co + grid[2][j].co) / 2
        w = {"spine_03": 0.6, "clavicle_l" if sx > 0 else "clavicle_r": 0.4}
        normal = Vector((corner.x, corner.y - 0.0, 0.25)).normalized()
        ax = Vector((0, 0, 1)).cross(normal).normalized()
        ay = normal.cross(ax)
        ellipsoid(bc, corner + normal * 0.006, (0.011, 0.011, 0.0045), c.ACCENT, w, frame=(ax, ay, normal))
    obj = b.to_object("cape")
    c.solidify(obj, 0.0045, offset=-1.0, inner_shade=INNER)
    clasps = bc.to_object("capeClasps")
    return obj, clasps
