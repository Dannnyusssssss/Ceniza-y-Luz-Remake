"""Pelo en mechones de malla con volumen (sección de lente que se afina hasta la punta).

Cada mechón lleva UV (U a lo ancho, V de la raíz a la punta) para que el juego pueda poner brillos en banda, y
tono 0.85 en la cara interior. Los pesos van a la cabeza y a las cadenas hair_*.
"""

import math

import bmesh
from mathutils import Vector

import cage as cg
import common as c
import shapes as shp

INNER_SHADE = 0.85


def catmull(points, t):
    n = len(points) - 1
    x = min(max(t, 0.0), 1.0) * n
    i = min(int(x), n - 1)
    u = x - i
    p0 = points[max(i - 1, 0)]
    p1, p2 = points[i], points[i + 1]
    p3 = points[min(i + 2, n)]
    return 0.5 * ((2 * p1) + (-p0 + p2) * u + (2 * p0 - 5 * p1 + 4 * p2 - p3) * u * u + (-p0 + 3 * p1 - 3 * p2 + p3) * u * u * u)


def lock(b, points, widths, thickness, outward, weights_fn, curl=0.25, steps=12, across=5, twist=0.0,
         region=c.HAIR):
    """Mechón: `widths` = semiancho en cada punto de control (0 al final = punta afilada).

    `outward(p)`: dirección de la cara visible. `weights_fn(t, p)`: pesos de cada anillo (t de 0 a 1).
    """
    pts = [Vector(p) for p in points]
    ts = [i / steps for i in range(steps + 1)]
    # Más anillos cerca de la punta para que se afile con suavidad.
    ts = sorted(set(ts + [1 - 0.5 / steps]))
    centers = [catmull(pts, t) for t in ts]

    def width_at(t):
        x = t * (len(widths) - 1)
        i = min(int(x), len(widths) - 2)
        return cg.lerp(widths[i], widths[i + 1], x - i)

    rings = []
    for idx, (t, p) in enumerate(zip(ts, centers)):
        if idx == 0:
            tangent = centers[1] - centers[0]
        elif idx == len(ts) - 1:
            tangent = centers[-1] - centers[-2]
        else:
            tangent = centers[idx + 1] - centers[idx - 1]
        tangent.normalize()
        n = Vector(outward(p))
        n = (n - tangent * n.dot(tangent)).normalized()
        a = tangent.cross(n).normalized()
        if twist:
            ang = twist * t
            a, n = a * math.cos(ang) + n * math.sin(ang), n * math.cos(ang) - a * math.sin(ang)
        w = width_at(t)
        th = thickness * (0.35 + 0.65 * min(w / max(widths[0], 1e-6), 1.0))
        weights = weights_fn(t, p)
        if w <= 1e-5:
            rings.append(([b.vert(p, weights)], t))
            continue
        outer, inner = [], []
        for j in range(across):
            s = -1 + 2 * j / (across - 1)
            base = p + a * (s * w) - n * (curl * w * s * s)
            bulge = 1 - s * s
            outer.append(base + n * (th * bulge))
            inner.append(base - n * (th * 0.35 * bulge))
        ring_pts = outer + list(reversed(inner[1:-1]))
        rings.append(([b.vert(q, weights) for q in ring_pts], t))
    count_outer = across - 1
    for (ra, ta), (rb, tb) in zip(rings, rings[1:]):
        count = len(ra)
        for k in range(count):
            shade = 1.0 if k < count_outer else INNER_SHADE
            u0, u1 = (k / count_outer, (k + 1) / count_outer) if k < count_outer else (1 - (k - count_outer) / count_outer, 1 - (k + 1 - count_outer) / count_outer)
            if len(rb) == 1:
                b.face((ra[k], ra[(k + 1) % count], rb[0]), region, shade,
                       uvs=[(u0, ta), (u1, ta), ((u0 + u1) / 2, tb)])
            else:
                b.face((ra[k], ra[(k + 1) % count], rb[(k + 1) % count], rb[k]), region, shade,
                       uvs=[(u0, ta), (u1, ta), (u1, tb), (u0, tb)])
    if len(rings[0][0]) > 2:
        b.face(list(reversed(rings[0][0])), region, INNER_SHADE)
    if len(rings[-1][0]) > 2:
        b.face(rings[-1][0], region, 1.0)


# ---------------------------------------------------------------------------
# Pesos
# ---------------------------------------------------------------------------

def chain_weights(z, chain, z_head, cuts, blend=0.035):
    """Pesos a lo largo de una cadena por altura: cabeza por encima de `z_head`, luego cada hueso de `chain`."""
    bones = ["head"] + chain
    edges = [z_head] + cuts  # paso de bones[k] a bones[k+1] en edges[k]
    for k, e in enumerate(edges):
        if k + 1 >= len(bones):
            break
        if z > e + blend:
            return {bones[k]: 1.0}
        if z > e - blend:
            t = cg.smoothstep(e + blend, e - blend, z)
            return {bones[k]: 1 - t, bones[k + 1]: t}
    return {bones[min(len(edges), len(bones) - 1)]: 1.0}


def back_weights(azimuth_deg, z):
    """Mezcla lateral entre las cadenas hair_back_l / _c / _r según el ángulo desde la nuca."""
    left = cg.smoothstep(12, 55, azimuth_deg)
    right = cg.smoothstep(12, 55, -azimuth_deg)
    center = max(0.0, 1.0 - left - right)
    total = {}
    for side, k in (("l", left), ("c", center), ("r", right)):
        if k <= 0:
            continue
        chain = [f"hair_back_{side}_01", f"hair_back_{side}_02", f"hair_back_{side}_03"]
        for name, w in chain_weights(z, chain, 1.455, [1.300, 1.150]).items():
            total[name] = total.get(name, 0.0) + w * k
    return total


# ---------------------------------------------------------------------------
# Peinado de Alba
# ---------------------------------------------------------------------------

def hair_cap(b, surface, nape_el, front_el, side_el, margin=0.0085, thickness=0.0065):
    """Casquete pegado al cráneo, recortado en la cara y en la nuca."""
    tmp = bmesh.new()
    bmesh.ops.create_uvsphere(tmp, u_segments=36, v_segments=24, radius=1.0)

    def limit(az):
        # az: 0 en la nuca, 180 en la cara.
        a = abs(az)
        if a < 90:
            return cg.lerp(nape_el, side_el, cg.smoothstep(0, 90, a))
        return cg.lerp(side_el, front_el, cg.smoothstep(90, 150, a))

    keep = []
    for f in tmp.faces:
        d = f.calc_center_median().normalized()
        el = math.degrees(math.asin(max(-1.0, min(1.0, d.z))))
        az = math.degrees(math.atan2(d.x, d.y))
        if el > limit(az):
            keep.append(f)
    vmap = {}
    for f in keep:
        for v in f.verts:
            if v not in vmap:
                p = surface.along(v.co.normalized(), margin)
                vmap[v] = b.vert(p, {"head": 1.0})
    faces = []
    for f in keep:
        vs = [vmap[v] for v in f.verts]
        n = (vs[1].co - vs[0].co).cross(vs[2].co - vs[1].co)
        if n.dot(vs[0].co - surface.CENTER) < 0:
            vs.reverse()
        faces.append(b.face(vs, c.HAIR, 1.0))
    tmp.free()
    return faces


def alba_hair(surface):
    """Pelo de Alba (espacio de diseño), con pesos: largo y suelto por la espalda, media coleta con lazo,
    flequillo corto y abierto con raya a un lado y mechones que enmarcan las mejillas sin taparlas."""
    b = c.Builder()
    shells = set(hair_cap(b, surface, nape_el=-38, front_el=34, side_el=-14))
    head_w = lambda t, p: {"head": 1.0}

    # Flequillo corto y barrido desde una raya a su izquierda: deja ver la frente y las cejas.
    part_x = 0.030
    fringe = [
        # (x de la punta, z de la punta, semiancho, separación extra)
        (-0.086, 1.578, 0.012, 0.000), (-0.067, 1.594, 0.013, 0.001), (-0.048, 1.584, 0.014, 0.002),
        (-0.028, 1.602, 0.013, 0.002), (-0.008, 1.592, 0.013, 0.002), (0.012, 1.606, 0.012, 0.001),
        (0.054, 1.602, 0.012, 0.001), (0.072, 1.590, 0.012, 0.001), (0.086, 1.574, 0.011, 0.000),
        # Fila de debajo, más corta: da volumen entre las puntas.
        (-0.058, 1.606, 0.014, -0.002), (-0.018, 1.612, 0.014, -0.002), (0.064, 1.610, 0.013, -0.002),
    ]
    for x_tip, z_tip, w, lift in fringe:
        side = 1 if x_tip >= part_x else -1
        root_x = part_x + 0.012 * side
        p0 = surface.along((root_x, -0.020, 0.105), -0.004)
        mid_x = root_x + (x_tip - root_x) * 0.45
        p1 = surface.along((mid_x, -0.075, 0.085), 0.012 + lift)
        z2 = (z_tip + 1.640) / 2
        x2 = root_x + (x_tip - root_x) * 0.85
        p2 = Vector((x2, surface.front_y(x2, z2) - 0.011 - lift, z2))
        # Punta abierta: se separa un poco de la frente y hacia fuera.
        p3 = Vector((x_tip + 0.006 * side, surface.front_y(x_tip, z_tip) - 0.010 - lift, z_tip))
        outward = lambda p: (p - surface.CENTER).normalized() + Vector((0, -0.4, 0.1))
        lock(b, [p0, p1, p2, p3], [w * 0.85, w * 1.1, w * 0.9, 0.0], 0.0085, outward, head_w, curl=0.32, steps=10,
             twist=0.25 * side)

    # Mechones que enmarcan las mejillas: caen por delante de las orejas y abren las puntas hacia fuera.
    for sx, side in ((1, "l"), (-1, "r")):
        chain = [f"hair_side_{side}_01", f"hair_side_{side}_02"]
        wf = lambda t, p, chain=chain: chain_weights(p.z, chain, 1.530, [1.465])
        for az, x_off, y_off, z_end, w0 in ((112, 0.000, -0.004, 1.428, 0.019), (100, 0.012, 0.016, 1.400, 0.018)):
            pts = [
                surface.at(math.radians(az - 14) * sx, math.radians(48), -0.004),
                surface.at(math.radians(az) * sx, math.radians(12), 0.013),
                Vector(((0.094 + x_off) * sx, -0.036 + y_off, 1.512)),
                Vector(((0.093 + x_off) * sx, -0.044 + y_off, 1.468)),
                Vector(((0.104 + x_off) * sx, -0.040 + y_off, z_end)),
            ]
            out = lambda p, sx=sx: Vector((sx, -0.7, 0.0))
            lock(b, pts, [w0 * 0.9, w0 * 1.2, w0 * 1.15, w0 * 0.85, 0.0], 0.0100, out, wf, curl=0.36, steps=12,
                 twist=0.25 * sx)

    # Pelo largo de atrás: dos capas detrás de los hombros, con ondas y puntas hacia fuera.
    def curtain(az, z, layer):
        a = math.radians(az)
        width = cg.lerp(0.128, 0.142, cg.smoothstep(1.44, 1.30, z)) - 0.010 * layer
        depth = cg.lerp(0.100, 0.150, cg.smoothstep(1.44, 1.00, z)) - 0.012 * layer
        yc = cg.lerp(0.024, 0.016, cg.smoothstep(1.44, 1.0, z))
        return Vector((math.sin(a) * width, yc + math.cos(a) * depth, z))

    for layer, (count, spread, z_end) in enumerate(((13, 86, 1.050), (9, 74, 1.095))):
        for i in range(count):
            az = -spread + 2 * spread * i / (count - 1)
            jitter = 0.03 * math.sin(i * 2.7 + layer * 1.3)
            a = math.radians(az)
            side_k = abs(az) / spread
            end = z_end + jitter + 0.16 * side_k ** 2.0
            radial = Vector((math.sin(a), math.cos(a), 0.0))
            wave = 0.010 * math.sin(i * 1.7 + layer)
            pts = [
                surface.at(a * 0.9, math.radians(60), -0.010),
                surface.at(a, math.radians(28), 0.014 - 0.005 * layer),
                surface.at(a, math.radians(-8), 0.017 - 0.005 * layer),
                curtain(az, 1.40, layer),
                curtain(az * 1.02, (1.40 + end) / 2 + 0.03, layer) + Vector((wave, 0, 0)),
                curtain(az * 1.05, end + 0.03, layer) + Vector((-wave, 0, 0)),
                curtain(az * 1.10, end, layer) + radial * 0.022 + Vector((0, 0, 0.012)),
            ]
            w = 0.034 - 0.004 * layer
            widths = [w * 0.75, w, w * 1.08, w * 1.12, w * 1.05, w * 0.8, 0.0]
            outward = lambda p, a=a: Vector((math.sin(a), math.cos(a), 0.12))
            wf = lambda t, p, az=az: back_weights(az, p.z)
            lock(b, pts, widths, 0.011 - 0.002 * layer, outward, wf, curl=0.28, steps=16, twist=0.15 * math.sin(i))

    # Media coleta: mechones de arriba recogidos hacia un lazo en la parte de atrás de la cabeza.
    bow = surface.at(0.0, math.radians(24), 0.020)
    for az, el, w0 in ((40, 50, 0.022), (-40, 50, 0.022), (75, 30, 0.020), (-75, 30, 0.020), (105, 18, 0.017),
                       (-105, 18, 0.017), (0, 62, 0.022)):
        a = math.radians(az)
        r0 = surface.at(a, math.radians(el), 0.004)
        r1 = surface.at(a * 0.55, math.radians(el * 0.75 + 6), 0.017)
        r2 = bow + (r1 - bow) * 0.25 + Vector((0, 0.004, 0))
        out = lambda p: (p - surface.CENTER).normalized()
        lock(b, [r0, r1, r2, bow], [w0 * 0.9, w0, w0 * 0.6, w0 * 0.3], 0.0075, out, head_w, curl=0.25, steps=10)
    # Cola corta que sale del lazo y cae sobre el pelo suelto.
    for k, (dx, z_end, w0) in enumerate(((0.0, 1.340, 0.024), (0.020, 1.375, 0.018), (-0.020, 1.385, 0.018))):
        pts = [bow + Vector((dx * 0.3, 0.004, 0.0)), bow + Vector((dx * 0.8, 0.022, -0.050)),
               Vector((dx, 0.150, 1.460)), Vector((dx * 1.4, 0.152, (1.46 + z_end) / 2)), Vector((dx * 1.8, 0.150, z_end))]
        out = lambda p: Vector((0, 1, 0.1))
        lock(b, pts, [w0 * 0.6, w0, w0 * 1.05, w0 * 0.8, 0.0], 0.0090, out,
             lambda t, p: back_weights(0.0, p.z), curl=0.3, steps=12, twist=0.2)
    # Lazo (región Cloth, el color de la capa): nudo, dos lazadas y dos cintas cortas.
    back = (bow - surface.CENTER).normalized()
    side_ax = Vector((1, 0, 0))
    up_ax = back.cross(side_ax).normalized()
    if up_ax.z < 0:
        up_ax = -up_ax
    knot = bow + back * 0.008
    shp.ellipsoid(b, knot, (0.012, 0.012, 0.007), c.CLOTH, {"head": 1.0}, frame=(side_ax, up_ax, back))
    for sx in (1, -1):
        lobe = knot + side_ax * (0.030 * sx) + up_ax * 0.007 - back * 0.002
        ax = (side_ax * sx + up_ax * 0.35).normalized()
        ay = back.cross(ax).normalized()
        shp.ellipsoid(b, lobe, (0.028, 0.017, 0.0065), c.CLOTH, {"head": 1.0}, frame=(ax, ay, back), segs=12)
        tail = [knot, knot + Vector((0.010 * sx, 0.004, -0.020)), knot + Vector((0.020 * sx, 0.006, -0.048)),
                knot + Vector((0.024 * sx, 0.004, -0.068))]
        lock(b, tail, [0.007, 0.009, 0.010, 0.0], 0.0022, lambda p: Vector((0, 1, 0)), head_w, curl=0.05, steps=8,
             across=4, region=c.CLOTH)

    bmesh.ops.recalc_face_normals(b.bm, faces=[f for f in b.bm.faces if f not in shells])
    obj = b.to_object("hair")
    # Las caras del lazo y sus cintas van al material del cuerpo (Body), por región; el resto, a Hair.
    return obj


# ---------------------------------------------------------------------------
# Peinado de Ciro
# ---------------------------------------------------------------------------

def ciro_hair(surface):
    """Pelo de Ciro (espacio de diseño), con pesos: corto y en capas, puntas anchas hacia atrás y algo hacia
    arriba, flequillo barrido hacia su derecha que deja la frente y las cejas a la vista, patillas delante de las
    orejas (hair_side_*), un remolino en la coronilla (hair_top_01) y puntas cortas en la nuca (hair_back_*)."""
    b = c.Builder()
    shells = set(hair_cap(b, surface, nape_el=-44, front_el=36, side_el=-12, margin=0.0105))
    head_w = lambda t, p: {"head": 1.0}
    radial = lambda p: (p - surface.CENTER).normalized()

    # Flequillo: mechones anchos y cortos que nacen detrás de la línea del pelo y se barren hacia su derecha.
    fringe = [
        # (x de la punta, z de la punta, semiancho)
        (0.080, 1.596, 0.013), (0.058, 1.608, 0.015), (0.034, 1.616, 0.016), (0.008, 1.612, 0.016),
        (-0.020, 1.606, 0.016), (-0.048, 1.596, 0.015), (-0.074, 1.584, 0.014), (-0.090, 1.566, 0.011),
    ]
    for i, (x_tip, z_tip, w) in enumerate(fringe):
        root_x = x_tip * 0.45 + 0.030
        p0 = surface.along((root_x, 0.010, 0.110), -0.004)
        p1 = surface.along((root_x * 0.7 + x_tip * 0.3, -0.070, 0.090), 0.014)
        z2 = (z_tip + 1.645) / 2
        x2 = root_x + (x_tip - root_x) * 0.75
        p2 = Vector((x2, surface.front_y(x2, z2) - 0.012, z2))
        p3 = Vector((x_tip - 0.010, surface.front_y(x_tip, z_tip) - 0.009, z_tip))
        out = lambda p: (p - surface.CENTER).normalized() + Vector((0, -0.45, 0.1))
        lock(b, [p0, p1, p2, p3], [w * 0.8, w * 1.15, w * 0.85, 0.0], 0.0095, out, head_w, curl=0.30, steps=10,
             twist=-0.2)

    # Coronilla: puntas anchas en capas que salen hacia atrás y algo hacia arriba (silueta), sin abrirse a los lados.
    for i, deg in enumerate((-118, -88, -58, -28, 0, 28, 58, 88, 118)):
        a = math.radians(deg)
        out_dir = Vector((math.sin(a), math.cos(a), 0.0))
        side = abs(deg) / 118.0
        length = 0.058 + 0.012 * math.cos(i * 1.9) - 0.010 * side
        root = surface.at(a * 0.55, math.radians(74), -0.012)
        mid = surface.at(a, math.radians(46 - 6 * side), 0.019)
        tip_dir = out_dir * (0.30 - 0.12 * side) + Vector((0, 0.75, 0.50 - 0.85 * side))
        tip = mid + tip_dir.normalized() * length
        lock(b, [root, mid, tip], [0.024, 0.029, 0.0], 0.017, radial, head_w, curl=0.18, steps=8,
             twist=0.3 * math.sin(i * 2.3))
    # Segunda fila, más baja: cae hacia atrás y abajo pegada a la cabeza (tapa el borde del casquete).
    for i, deg in enumerate((-108, -78, -48, -18, 18, 48, 78, 108)):
        a = math.radians(deg)
        out_dir = Vector((math.sin(a), math.cos(a), 0.0))
        root = surface.at(a, math.radians(40), -0.010)
        mid = surface.at(a, math.radians(8), 0.016)
        tip = mid + (out_dir * 0.25 + Vector((0, 0.45, -0.85))).normalized() * (0.044 + 0.008 * (i % 2))
        lock(b, [root, mid, tip], [0.025, 0.029, 0.0], 0.014, radial, head_w, curl=0.16, steps=8)

    # Remolino en la coronilla, algo adelantado (hueso hair_top_01): dos puntas que suben y se curvan atrás.
    for dx, h, w0 in ((0.010, 0.050, 0.016), (-0.014, 0.040, 0.013)):
        base = surface.along((dx, -0.010, 0.10), -0.006)
        p1 = base + Vector((dx * 0.5, -0.004, 0.022))
        p2 = base + Vector((dx * 1.2, 0.012, h))
        p3 = base + Vector((dx * 1.6, 0.040, h * 1.05))
        wf = lambda t, p: {"head": 1.0 - cg.smoothstep(0.0, 0.35, t), "hair_top_01": cg.smoothstep(0.0, 0.35, t)}
        lock(b, [base, p1, p2, p3], [w0 * 0.9, w0, w0 * 0.7, 0.0], 0.009, lambda p: Vector((0, -0.3, 1)), wf,
             curl=0.2, steps=10)

    # Patillas delante de las orejas (cadenas hair_side_*): cortas, con la punta hacia la mejilla.
    for sx, side in ((1, "l"), (-1, "r")):
        chain = [f"hair_side_{side}_01", f"hair_side_{side}_02"]
        wf = lambda t, p, chain=chain: chain_weights(p.z, chain, 1.540, [1.480])
        for az, dz, w0 in ((116, 0.0, 0.017), (100, 0.020, 0.016)):
            pts = [
                surface.at(math.radians(az - 10) * sx, math.radians(44), -0.004),
                surface.at(math.radians(az) * sx, math.radians(10), 0.012),
                Vector((0.093 * sx, -0.030 + 0.012 * (az < 110), 1.512 + dz)),
                Vector((0.089 * sx, -0.040 + 0.012 * (az < 110), 1.478 + dz)),
            ]
            lock(b, pts, [w0 * 0.9, w0 * 1.15, w0 * 0.8, 0.0], 0.0095, lambda p, sx=sx: Vector((sx, -0.6, 0.0)), wf,
                 curl=0.3, steps=10, twist=0.2 * sx)

    # Nuca: puntas cortas hacia abajo (siguen un poco a las cadenas hair_back_*).
    for i, deg in enumerate((-64, -38, -13, 13, 38, 64)):
        a = math.radians(deg)
        out_dir = Vector((math.sin(a), math.cos(a), 0.0))
        root = surface.at(a, math.radians(10), -0.008)
        mid = surface.at(a, math.radians(-30), 0.013)
        tip = mid + (out_dir * 0.25 + Vector((0, 0.05, -1.0))).normalized() * (0.050 + 0.012 * (i % 2))
        wf = lambda t, p, deg=deg: back_weights(deg, p.z)
        lock(b, [root, mid, tip], [0.024, 0.026, 0.0], 0.012, lambda p, od=out_dir: od + Vector((0, 0, 0.1)), wf,
             curl=0.2, steps=8)

    bmesh.ops.recalc_face_normals(b.bm, faces=[f for f in b.bm.faces if f not in shells])
    return b.to_object("hair")
