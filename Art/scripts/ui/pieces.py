"""Piezas teñibles de la interfaz: paneles y placas de nueve cortes, hebras, iconos e indicaciones de entrada.

Todas son blancas (la forma va en la transparencia) y el juego les pone el color. Medidas en píxeles lógicos.
"""

import numpy as np

import sdf
from sdf import Canvas, bar, circle, inner_stroke, leaf, polygon, ribbon, rhombus, segment, tintable

STROKE = 5.0  # trazo de los iconos de 64


def union(*d):
    return np.minimum.reduce(d)


def cut(d, *holes):
    for h in holes:
        d = np.maximum(d, -h)
    return d


def mask(cv, d):
    return tintable(cv.reduce(cv.cover(d)))


# Nueve cortes ---------------------------------------------------------------

def nine_slice(w, h, top_right, bottom_left, border):
    cv = Canvas(w, h)
    d = leaf(cv, 0, 0, w, h, top_right, bottom_left)
    # Los lados rectos llegan justo al borde de la imagen: al repetirse no dejan una línea más clara.
    return mask(cv, d), mask(cv, inner_stroke(d, border))


def key(w, h):
    """Tecla: contorno de 2,5 con el canto de abajo más grueso, para que se lea como una pieza que se pulsa."""
    cv = Canvas(w, h)
    d = leaf(cv, 1, 1, w - 1, h - 1, 8, 4)
    inside = leaf(cv, 3.5, 3.5, w - 3.5, h - 7, 7, 3)
    return mask(cv, d), mask(cv, cut(d, inside))


# Hebras y gestos --------------------------------------------------------------

def thread(w, h, core, taper, halo=0.22, ends=(True, True)):
    cv = Canvas(w, h)
    t = np.ones_like(cv.x)
    if ends[0]:
        t = np.minimum(t, np.clip(cv.x / taper, 0, 1))
    if ends[1]:
        t = np.minimum(t, np.clip((w - cv.x) / taper, 0, 1))
    grow = np.sin(t * np.pi / 2)
    dy = np.abs(cv.y - h / 2)
    line = cv.cover(dy - core / 2 * grow) * np.clip(grow * 3, 0, 1)
    edge = np.clip((h / 2 - dy) / 3, 0, 1)
    glow = halo * np.exp(-np.maximum(dy - core / 2, 0) / 2.2) * grow ** 1.5 * edge
    return tintable(cv.reduce(np.maximum(line, glow)))


def halo_of(cv, d, strength, reach):
    border = np.minimum(np.minimum(cv.x, cv.w - cv.x), np.minimum(cv.y, cv.h - cv.y))
    return strength * np.exp(-np.maximum(d, 0) / reach) * np.clip(border / 9, 0, 1) ** 1.5


def ember():
    """Punta de brasa: una gota tumbada que sigue al trazo, con el corazón claro y dos pavesas."""
    cv = Canvas(48, 32)
    x = np.linspace(2, 32, 40)
    r = 0.6 + 6.2 * np.clip((x - 2) / 27, 0, 1) ** 2.1
    body = ribbon(cv, np.stack((x, 16 - 1.2 * np.sin((x - 2) / 30 * np.pi)), axis=1), r)
    sparks = union(rhombus(cv, 42.5, 9.5, 1.7, 2.3), rhombus(cv, 37.5, 5.5, 1.1, 1.6))
    d = union(body, sparks)
    heart = np.clip(np.hypot((cv.x - 31) / 1.3, cv.y - 16) / 6.0, 0, 1)
    grey = 1 - 0.16 * heart ** 2
    a = np.maximum(cv.cover(d), halo_of(cv, body, 0.38, 3.2))
    return tintable(cv.reduce(a), cv.reduce(grey.astype(np.float32)))


def firefly():
    """Luciérnaga posada: abdomen de luz, cabeza pequeña y dos alas abiertas; descansa en el borde de abajo."""
    cv = Canvas(48, 48)
    y = np.linspace(22, 37, 24)
    r = 5.5 * np.sin(np.pi * np.clip((y - 18) / 23, 0, 1)) ** 0.7
    body = ribbon(cv, np.stack((np.full(24, 24.0), y), axis=1), r)
    head = circle(cv, 24, 16.2, 2.7)
    wings = []
    for s in (-1, 1):
        path = sdf.bezier((24 + s * 3, 21), (24 + s * 9, 15), (24 + s * 15, 12), (24 + s * 17.5, 10.5), 24)
        wings.append(ribbon(cv, path, 3.3 * np.sin(np.pi * np.linspace(0.06, 0.97, 24)) ** 0.8))
        wings.append(segment(cv, (24 + s * 1.2, 14.5), (24 + s * 4.5, 8), 1.0))
    a = np.maximum(cv.cover(union(body, head)), 0.62 * cv.cover(cut(union(*wings), body - 1.2)))
    a = np.maximum(a, halo_of(cv, body, 0.42, 4.2))
    return tintable(cv.reduce(a))


def facet():
    """Un segmento de la hebra de Cueva de Prisma: cristal alargado con tres caras de distinta luz."""
    cv = Canvas(128, 16)
    a, b = (2, 9), (126, 7)
    top, low = ((22, 4.2), (100, 3.2)), ((34, 12.6), (110, 11.6))
    d = polygon(cv, (a, *top, b, low[1], low[0]))
    ridge = ((30, 7.4), (104, 7.8))
    grey = np.full(cv.x.shape, 0.80, np.float32)
    grey[polygon(cv, (a, top[0], top[1], b, ridge[1], ridge[0])) < 0] = 1.0
    grey[polygon(cv, (ridge[1], b, low[1])) < 0] = 0.66
    grey[polygon(cv, (a, ridge[0], low[0])) < 0] = 0.92
    return tintable(cv.reduce(cv.cover(d)), cv.reduce(grey))


def spark(hollow):
    cv = Canvas(32, 32)
    d = rhombus(cv, 16, 16, 9.5, 14.5, 0.1)
    if hollow:
        return mask(cv, inner_stroke(d, 3))
    grey = np.ones(cv.x.shape, np.float32)
    # Facetas apenas marcadas: en gris sigue siendo una sola forma clara.
    grey[(cv.x > 16) & (cv.y > 16)] = 0.80
    grey[(cv.x > 16) & (cv.y <= 16)] = 0.90
    grey[(cv.x <= 16) & (cv.y > 16)] = 0.93
    grey[rhombus(cv, 16, 16, 4, 6.5) < 0] = 1.0
    return tintable(cv.reduce(cv.cover(d)), cv.reduce(grey))


# Iconos -------------------------------------------------------------------------

def icon_lock():
    cv = Canvas(64, 64)
    body = leaf(cv, 11, 28, 53, 59, 9, 5)
    hole = union(rhombus(cv, 32, 41, 5, 6.5), bar(cv, (32, 43), (32, 52), 3.6))
    arch = np.vstack(((20.5, 30), sdf.bezier((20.5, 18), (20.5, 3.5), (43.5, 3.5), (43.5, 18), 30), (43.5, 30)))
    return mask(cv, union(cut(body, hole), ribbon(cv, arch, np.full(len(arch), 3.0))))


def icon_warning():
    cv = Canvas(64, 64)
    pts = ((28.5, 6), (35.5, 6), (61, 52), (57.5, 58), (6.5, 58), (3, 52))
    d = inner_stroke(polygon(cv, pts), STROKE)
    mark = polygon(cv, ((28.6, 21), (35.4, 21), (33.8, 39), (30.2, 39)))
    return mask(cv, union(d, mark, rhombus(cv, 32, 46.5, 4.6, 4.6)))


def icon_heart():
    cv = Canvas(64, 64)
    right = np.vstack((sdf.bezier((32, 19), (35, 9.5), (45, 7), (52, 11), 20), sdf.bezier((52, 11), (62, 17), (62, 30), (54, 38), 20)[1:],
                       ((32, 58),)))
    left = (64, 0) + right[::-1] * (-1, 1)
    d = polygon(cv, np.vstack((right, left[1:-1])))
    glint = ribbon(cv, sdf.bezier((14.5, 27), (14.5, 20), (18.5, 17), (22.5, 16.5), 16), np.linspace(2.2, 1.4, 16))
    return mask(cv, cut(d, glint))


def icon_coin():
    """La Chispa: tres lascas de luz desiguales que saltan del mismo golpe, ladeadas, con su mota encendida."""
    cv = Canvas(64, 64)
    origin = np.array((17.0, 49.0))

    def shard(angle, start, length, width):
        u = np.array((np.sin(np.radians(angle)), -np.cos(np.radians(angle))))
        n = np.array((-u[1], u[0])) * width / 2
        a, b = origin + u * start, origin + u * (start + length)
        belly = a + (b - a) * 0.36
        return polygon(cv, (a, belly + n, b, belly - n))
    return mask(cv, union(shard(41, 5, 53, 17), shard(-7, 7, 32, 11), shard(89, 7, 32, 11), rhombus(cv, *(origin + (-4, 4)), 5.5, 5.5)))


def arrow(direction):
    cv = Canvas(64, 64)
    x, y = cv.x - 32, cv.y - 32
    turn = {"right": (x, y), "left": (-x, y), "down": (y, -x), "up": (-y, x)}[direction]
    cv.x, cv.y = turn[0] + 32, turn[1] + 32
    head = union(bar(cv, (36.5, 10.5), (58, 32), 7), bar(cv, (36.5, 53.5), (58, 32), 7))
    head = np.maximum(head, cv.x - 58)
    tail = ribbon(cv, ((7, 32), (24, 32), (55, 32)), (2.0, 3.3, 3.3))
    return mask(cv, union(head, tail))


def icon_minus():
    cv = Canvas(64, 64)
    return mask(cv, leaf(cv, 10, 28, 54, 36, 5, 5))


def icon_saved():
    """Guardado: la hoja del juego con su esquina en corte y la marca de hecho saliendo de ella."""
    cv = Canvas(64, 64)
    sheet = inner_stroke(leaf(cv, 8, 6, 50, 58, 15, 7), STROKE)
    tick = union(bar(cv, (20.5, 33), (32, 44.5), 6.2), bar(cv, (30, 46.4), (60, 16.4), 6.2))
    tick = np.maximum(tick, cv.y - 46.9)
    gap = union(bar(cv, (18, 30.5), (32, 44.5), 13), bar(cv, (30, 46.4), (64, 12.4), 13))
    return mask(cv, union(cut(sheet, np.maximum(gap, 40 - cv.x)), tick))


# Entrada --------------------------------------------------------------------------

LINE = 4.0


def mouse(part=None):
    cv = Canvas(64, 64)
    outline = np.vstack((sdf.bezier((13, 26), (13, 1), (51, 1), (51, 26), 40), sdf.bezier((51, 38), (51, 65), (13, 65), (13, 38), 40)))
    body = polygon(cv, outline)
    d = inner_stroke(body, LINE)
    wheel = ribbon(cv, ((32, 15.5), (32, 22.5)), (3.2, 3.2))
    split = np.maximum(body, np.abs(cv.y - 30) - 1.5)
    seam = np.maximum(np.maximum(body, np.abs(cv.x - 32) - 1.5), cv.y - 30)
    keep = wheel - 2.6
    d = union(d, cut(split, keep), cut(seam, keep))
    if part in ("left", "right"):
        side = cv.x - 32 if part == "left" else 32 - cv.x
        press = np.maximum(np.maximum(body, side), cv.y - 30)
        d = union(d, cut(press, keep))
    if part == "wheel":  # la rueda llena y dos puntas que indican el giro
        d = union(d, wheel - 1.4)
        for y, s in ((37, 1), (51.5, -1)):
            d = union(d, bar(cv, (26.5, y + s * 4.6), (32.9, y - s * 0.9), 3.4), bar(cv, (37.5, y + s * 4.6), (31.1, y - s * 0.9), 3.4))
        return mask(cv, d)
    d = union(d, wheel)
    return mask(cv, d)


def with_fill(cv, d):
    return mask(cv, d), mask(cv, inner_stroke(d, LINE))


def pad_button():
    cv = Canvas(64, 64)
    return with_fill(cv, circle(cv, 32, 32, 28))


def trigger():
    """Gatillo: alto, con la caída curva del dedo a un lado."""
    cv = Canvas(64, 64)
    pts = np.vstack((sdf.bezier((5, 50), (9, 30), (15, 5), (38, 5), 30), sdf.bezier((38, 5), (52, 5), (59, 13), (59, 27), 24)[1:],
                     ((59, 53), (53, 59), (11, 59), (5, 54))))
    return with_fill(cv, polygon(cv, pts))


def shoulder():
    """Botón de hombro: bajo y ancho, con una esquina que cae."""
    cv = Canvas(64, 64)
    pts = np.vstack((((4, 49),), sdf.bezier((4, 32), (4, 20), (14, 14), (26, 14), 24), ((54, 14), (60, 20), (60, 44), (55, 49))))
    return with_fill(cv, polygon(cv, pts))


def dpad(direction=None):
    cv = Canvas(64, 64)
    a, b, m = 22.5, 41.5, 4
    c = 3.0
    pts = []
    arm = ((a, a), (a, m + c), (a + c, m), (b - c, m), (b, m + c), (b, b))
    for k in range(4):
        for x, y in arm[:-1]:
            for _ in range(k):
                x, y = 64 - y, x
            pts.append((x, y))
    body = polygon(cv, pts)
    d = inner_stroke(body, LINE - 0.4)
    if direction:
        x, y = cv.x - 32, cv.y - 32
        along, across = {"up": (-y, x), "down": (y, x), "left": (-x, y), "right": (x, y)}[direction]
        press = np.maximum(np.maximum(body, np.abs(across) - 9.6), 8.0 - along)
        d = union(d, press)
    return mask(cv, d)


def stick():
    """Palanca vista desde arriba: el hueco, el capuchón y cuatro puntas. El centro queda libre para una letra."""
    cv = Canvas(64, 64)
    cap = inner_stroke(circle(cv, 32, 32, 19), LINE)
    ticks = []
    for k in range(4):
        c, s = ((0, -1), (1, 0), (0, 1), (-1, 0))[k]
        tip, base = (32 + c * 30, 32 + s * 30), (32 + c * 23, 32 + s * 23)
        n = (-s * 7.5, c * 7.5)
        ticks.append(polygon(cv, (tip, (base[0] + n[0], base[1] + n[1]), (base[0] - n[0], base[1] - n[1]))))
    return mask(cv, union(cap, *ticks))


def menu_button():
    cv = Canvas(64, 64)
    d = inner_stroke(ribbon(cv, ((24, 32), (40, 32)), (20, 20)), LINE)
    lines = [bar(cv, (22, y), (42, y), 3.6) for y in (24, 32, 40)]
    return mask(cv, union(d, *lines))


def build():
    """Devuelve {nombre: (imagen, tamaño lógico, márgenes izquierda/arriba/derecha/abajo o None)}."""
    out = {}

    def add(name, image, margins=None):
        h, w = image.shape[:2]
        out[name] = (image, (w // sdf.PX, h // sdf.PX), margins)

    fill, border = nine_slice(64, 64, 28, 12, 2)
    add("PanelRelleno", fill, (16, 32, 32, 16))
    add("PanelBorde", border, (16, 32, 32, 16))
    fill, border = nine_slice(48, 48, 16, 8, 3)
    add("PlacaRelleno", fill, (12, 20, 20, 12))
    add("PlacaContorno", border, (12, 20, 20, 12))
    add("Chispa", spark(False))
    add("ChispaHueca", spark(True))
    add("Hebra", thread(512, 16, 2.4, 170), (170, 0, 170, 0))
    add("HebraMitad", thread(256, 16, 2.4, 200, ends=(True, False)), (200, 0, 8, 0))
    add("PuntaBrasa", ember())
    add("Luciernaga", firefly())
    add("SegmentoPrisma", facet())
    for name, image in (("Candado", icon_lock()), ("Aviso", icon_warning()), ("Corazon", icon_heart()), ("Moneda", icon_coin()),
                        ("FlechaArriba", arrow("up")), ("FlechaAbajo", arrow("down")), ("FlechaIzquierda", arrow("left")),
                        ("FlechaDerecha", arrow("right")), ("Menos", icon_minus()), ("Guardado", icon_saved())):
        add("Icono" + name, image)
    for name, w in (("Tecla", 48), ("TeclaAncha", 96)):
        fill, border = key(w, 48)
        add(name + "Relleno", fill, (12, 14, 14, 14))
        add(name + "Borde", border, (12, 14, 14, 14))
    for name, part in (("Raton", None), ("RatonIzquierdo", "left"), ("RatonDerecho", "right"), ("RatonRueda", "wheel")):
        add(name, mouse(part))
    for name, pair in (("Boton", pad_button()), ("Gatillo", trigger()), ("Hombro", shoulder())):
        add("Mando" + name + "Relleno", pair[0])
        add("Mando" + name + "Borde", pair[1])
    for name, way in (("", None), ("Arriba", "up"), ("Abajo", "down"), ("Izquierda", "left"), ("Derecha", "right")):
        add("MandoCruceta" + name, dpad(way))
    add("MandoStick", stick())
    add("MandoMenu", menu_button())
    return out
