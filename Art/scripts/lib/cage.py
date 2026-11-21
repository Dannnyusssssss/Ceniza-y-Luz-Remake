"""Jaulas de baja resolución hechas de anillos (modelado por cajas, pero en código).

El cuerpo se arma con anillos de vértices a lo largo de cada parte (tronco, brazos, piernas) y se une por
huecos con el mismo número de vértices; después se subdivide (Catmull-Clark). Así la topología queda en
cuadriláteros, con bucles donde hacen falta (tres alrededor de codos y rodillas) y pesos limpios: los pesos se
ponen en la jaula y la subdivisión los interpola.
"""

import math

from mathutils import Vector


def superellipse(angle, rx, ry, exponent=2.0):
    c, s = math.cos(angle), math.sin(angle)
    e = 2.0 / exponent
    x = math.copysign(abs(c) ** e, c) * rx
    y = math.copysign(abs(s) ** e, s) * ry
    return x, y


def ring(center, axis_x, axis_y, rx, ry, count, phase=0.0, exponent=2.0, ry_neg=None, rx_neg=None, radial=None):
    """Anillo de `count` puntos en el plano (axis_x, axis_y).

    `ry_neg`/`rx_neg`: semieje en el lado negativo (secciones asimétricas, como pecho y espalda).
    `radial(angle)`: multiplicador del radio por ángulo (pliegues, músculos).
    """
    center, axis_x, axis_y = Vector(center), Vector(axis_x).normalized(), Vector(axis_y).normalized()
    pts = []
    for j in range(count):
        a = phase + 2.0 * math.pi * j / count
        sx = rx if math.cos(a) >= 0 or rx_neg is None else rx_neg
        sy = ry if math.sin(a) >= 0 or ry_neg is None else ry_neg
        x, y = superellipse(a, sx, sy, exponent)
        k = radial(a) if radial else 1.0
        pts.append(center + axis_x * (x * k) + axis_y * (y * k))
    return pts


def frame_along(direction, hint):
    """Ejes (x, y) perpendiculares a `direction`, con x lo más cerca posible de `hint`."""
    d = Vector(direction).normalized()
    x = Vector(hint)
    x = (x - d * x.dot(d)).normalized()
    y = d.cross(x).normalized()
    return x, y


def loft(builder, rings, region_fn, closed=True, weights_fn=None):
    """Crea los vértices de cada anillo y las caras entre anillos consecutivos.

    `region_fn(i_ring, j)` devuelve (región, tono) para la cara que empieza en el anillo i y la columna j.
    `weights_fn(i_ring, j, co)` devuelve los pesos de cada vértice.
    Devuelve la lista de anillos de BMVerts.
    """
    vrings = []
    for i, pts in enumerate(rings):
        vrings.append([builder.vert(p, weights_fn(i, j, p) if weights_fn else None) for j, p in enumerate(pts)])
    connect_rings(builder, vrings, region_fn, closed)
    return vrings


def connect_rings(builder, vrings, region_fn, closed=True, start=0):
    for i in range(len(vrings) - 1):
        a, b = vrings[i], vrings[i + 1]
        n = len(a)
        span = n if closed else n - 1
        for j in range(span):
            j2 = (j + 1) % n
            region, shade = region_fn(start + i, j)
            builder.face((a[j], a[j2], b[j2], b[j]), region, shade)


def best_match(loop_a, loop_b):
    """Reordena `loop_b` (mismo tamaño) para que su vértice k quede frente al vértice k de `loop_a`."""
    n = len(loop_a)
    best = None
    for direction in (1, -1):
        for offset in range(n):
            cost = 0.0
            for k in range(n):
                cost += (loop_a[k].co - loop_b[(offset + direction * k) % n].co).length_squared
            if best is None or cost < best[0]:
                best = (cost, direction, offset)
    _cost, direction, offset = best
    return [loop_b[(offset + direction * k) % n] for k in range(n)]


def bridge(builder, loop_a, loop_b, region, shade=1.0):
    """Une dos bucles cerrados del mismo tamaño con una fila de cuadriláteros."""
    if len(loop_a) != len(loop_b):
        raise ValueError(f"Bucles de distinto tamaño: {len(loop_a)} y {len(loop_b)}")
    loop_b = best_match(loop_a, loop_b)
    n = len(loop_a)
    for k in range(n):
        k2 = (k + 1) % n
        r = region(k) if callable(region) else region
        builder.face((loop_a[k], loop_a[k2], loop_b[k2], loop_b[k]), r, shade)
    return loop_b


def cap_fan(builder, loop, center, region, shade=1.0, weights=None):
    """Tapa un bucle con un vértice central (triángulos; la subdivisión los vuelve cuadriláteros)."""
    c = builder.vert(center, weights)
    n = len(loop)
    for k in range(n):
        builder.face((loop[k], loop[(k + 1) % n], c), region, shade)
    return c


def smoothstep(e0, e1, x):
    t = min(max((x - e0) / (e1 - e0), 0.0), 1.0)
    return t * t * (3 - 2 * t)


def lerp(a, b, t):
    return a + (b - a) * t


def sample_profile(profile, s):
    """Interpola linealmente una tabla [(s, valor...)] en `s` (valores escalares o tuplas)."""
    if s <= profile[0][0]:
        return profile[0][1:]
    for a, b in zip(profile, profile[1:]):
        if s <= b[0]:
            t = (s - a[0]) / (b[0] - a[0])
            return tuple(lerp(x, y, t) for x, y in zip(a[1:], b[1:]))
    return profile[-1][1:]


def polyline_point(points, s):
    """Punto y tangente de una polilínea a una distancia `s` desde el inicio (extrapola en los extremos)."""
    pts = [Vector(p) for p in points]
    acc = 0.0
    for a, b in zip(pts, pts[1:]):
        seg = (b - a).length
        if s <= acc + seg or b is pts[-1]:
            t = (s - acc) / seg
            return a.lerp(b, t), (b - a).normalized()
        acc += seg
    return pts[-1], (pts[-1] - pts[-2]).normalized()


def polyline_length(points):
    pts = [Vector(p) for p in points]
    return sum((b - a).length for a, b in zip(pts, pts[1:]))
