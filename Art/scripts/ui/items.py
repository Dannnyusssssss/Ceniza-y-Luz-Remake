"""Objetos del inventario y de la tienda, habilidades y corazón del indicador de vida.

Los objetos van en color (el juego los tiñe de blanco, o de un gris para apagarlos), con las formas en corte y las aristas
talladas del logotipo y un contorno oscuro que los separa de cualquier fondo. Cada uno tiene su propia silueta: se
distinguen también en escala de grises. Medidas en píxeles lógicos.
"""

import copy

import numpy as np

import sdf
from pieces import cut, union
from sdf import Canvas, bar, circle, leaf, polygon, rhombus, ribbon

SIZE = 96
OUTLINE = 3.0
TINTA, PANEL_ALTO, LINEA = sdf.srgb("#14101F"), sdf.srgb("#2C2444"), sdf.srgb("#9385B8")
CREMA, BRUMA, SHADE = sdf.srgb("#FFF6E4"), sdf.srgb("#D9CEE6"), sdf.srgb("#6F6194")
LUZ, GOLD_SHADE = sdf.srgb("#FFD27A"), sdf.srgb("#D98F45")
LUMBRE, EMBER_SHADE = sdf.srgb("#FFB877"), sdf.srgb("#E0683C")
ROSE, ROSE_SHADE = sdf.srgb("#FF9FAE"), sdf.srgb("#C9566F")
BOSQUE, BOSQUE_SHADE = sdf.srgb("#CDE67E"), sdf.srgb("#7FA046")
PRISMA, PRISMA_SHADE = sdf.srgb("#C3B4FF"), sdf.srgb("#8471CF")

GOLD, STEEL, HEART = (LUZ, GOLD_SHADE), (CREMA, LINEA), (ROSE, ROSE_SHADE)
CRYSTAL, LEAF, EMBER = (PRISMA, PRISMA_SHADE), (BOSQUE, BOSQUE_SHADE), (LUMBRE, EMBER_SHADE)


class Drawing:
    """Capas de color de abajo arriba; el contorno oscuro rodea la unión de todas las que hacen silueta."""

    def __init__(self, w=SIZE, h=SIZE):
        self.cv, self.layers, self.shape = Canvas(w, h), [], None

    def turned(self, degrees):
        """Las mismas muestras vistas con el dibujo girado (en el sentido del reloj) sobre el centro."""
        cv, a = copy.copy(self.cv), np.radians(degrees)
        x, y = self.cv.x - self.cv.w / 2, self.cv.y - self.cv.h / 2
        cv.x = x * np.cos(a) + y * np.sin(a) + self.cv.w / 2
        cv.y = -x * np.sin(a) + y * np.cos(a) + self.cv.h / 2
        return cv

    def flat(self, d, color, outer=True):
        self.layers.append((d, color))
        if outer:
            self.shape = d if self.shape is None else union(self.shape, d)

    def carved(self, d, pair, width=99.0, outer=True):
        """Talla a dos aguas con la luz arriba a la izquierda; pasado `width` desde el borde queda una cara plana."""
        light, dark = pair
        gy, gx = np.gradient(d)
        facing = -(0.55 * gx + 0.83 * gy) / np.maximum(np.hypot(gx, gy), 1e-6)
        t = np.clip((facing + 0.55) / 1.1, 0, 1)
        t = t * t * (3 - 2 * t)
        t = np.where(d < -width, 0.72, t)[..., None]
        self.flat(d, dark * (1 - t) + light * t, outer)

    def image(self):
        rgb = np.zeros((*self.cv.x.shape, 3), np.float32)
        a = np.zeros(self.cv.x.shape, np.float32)
        for d, color in [(self.shape - OUTLINE, TINTA)] + self.layers:
            c = self.cv.cover(d)
            rgb = color * c[..., None] + rgb * (1 - c)[..., None]
            a = c + a * (1 - c)
        rgb, a = self.cv.reduce(rgb), self.cv.reduce(a)
        return np.dstack((np.where(a[..., None] > 1e-4, rgb / np.maximum(a, 1e-4)[..., None], TINTA), a))


def mirrored(points, axis=SIZE):
    """Cierra un contorno simétrico a partir de su mitad derecha, de arriba abajo."""
    right = np.asarray(points, float)
    return np.vstack((right, ((axis, 0) + right[::-1] * (-1, 1))))


def heart_points(cx, cy, s):
    """El corazón de la interfaz (el mismo contorno de IconoCorazon), centrado en `cx` y con (32, 32) en `cy`."""
    right = np.vstack((sdf.bezier((32, 19), (35, 9.5), (45, 7), (52, 11), 20), sdf.bezier((52, 11), (62, 17), (62, 30), (54, 38), 20)[1:],
                       ((32, 58),)))
    left = (64, 0) + right[::-1] * (-1, 1)
    return (np.vstack((right, left[1:-1])) - 32) * s + (cx, cy)


# Objetos ---------------------------------------------------------------------------

def potion():
    """Frasco tallado en facetas, tapón en corte, y dentro la luz que cura."""
    g = Drawing()
    cv = g.cv
    g.carved(leaf(cv, 39, 7, 57, 22, 6, 3), GOLD)
    g.flat(polygon(cv, ((41, 26), (55, 26), (55, 42), (41, 42))), BRUMA)
    body = polygon(cv, mirrored(((55, 35), (75, 53), (80, 67), (72, 83), (62, 89))))
    g.carved(body, (CREMA, LINEA))
    g.flat(body + 5, PANEL_ALTO, False)
    level = 56 + (cv.x - 48) * 0.10
    liquid = np.maximum(body + 5, level - cv.y)
    shade = np.where((cv.x + cv.y * 0.5 > 92)[..., None], ROSE_SHADE * 0.6 + ROSE * 0.4, ROSE)
    g.flat(liquid, np.where((cv.y - level < 5)[..., None], CREMA * 0.45 + ROSE * 0.55, shade), False)
    g.flat(rhombus(cv, 48, 72, 6.5, 10, 0.1), CREMA, False)
    g.carved(leaf(cv, 35, 23, 61, 31, 4, 3), (CREMA, LINEA))
    return g.image()


def temple(level=0):
    """Yunque con la chispa del golpe. Con nivel, debajo van cinco engastes y se encienden los que tocan."""
    g = Drawing()
    cv = g.cv
    s, top = (0.80, 5) if level else (1.0, 6)

    def at(points):
        return [(48 + (x - 48) * s, top + (y - 6) * s) for x, y in points]
    horn = [tuple(p) for p in sdf.bezier((7, 45), (14, 53), (22, 58), (34, 59), 12)]
    body = polygon(cv, at([(7, 45), (26, 41), (89, 41), (89, 53), (71, 57), (63, 67), (74, 78), (74, 88), (24, 88), (24, 78),
                           (36, 68)] + horn[::-1][:-1]))
    g.carved(body, STEEL, 5 * s)
    g.flat(np.maximum(body + 2.2, cv.y - at(((0, 47),))[0][1]), CREMA, False)
    (x, y), = at(((52, 20),))
    g.carved(rhombus(cv, x, y, 8.5 * s, 14 * s, 0.1), GOLD)
    for a, b in (((36, 29), (26, 20)), ((68, 29), (78, 20))):
        a, b = at((a, b))
        g.flat(ribbon(cv, (a, b), (2.9 * s, 1.0 * s)), LUZ)
    for i in range(5 if level else 0):
        d = rhombus(cv, 48 + (i - 2) * 16.5, 83, 6.8, 7.8)
        if i < level:
            g.carved(d, (CREMA * 0.3 + LUZ * 0.7, LUZ * 0.7 + GOLD_SHADE * 0.3))
        else:
            g.flat(d, LINEA)
            g.flat(d + 2.0, TINTA, False)
    return g.image()


def talisman():
    """Medallón colgado de su cordón, con una brasa que arde dentro."""
    g = Drawing()
    cv = g.cv
    side = np.vstack((sdf.bezier((48, 34), (62, 30), (78, 20), (70, 10), 24), sdf.bezier((70, 10), (66, 6), (56, 6.5), (48, 6.5), 12)[1:]))
    for loop in (side, (96, 0) + side * (-1, 1)):
        g.flat(ribbon(cv, loop, np.full(len(loop), 2.3)), BRUMA)
    medal = polygon(cv, mirrored(((48, 28), (69, 39), (76, 57), (67, 77), (48, 90)))[:-1])
    g.carved(medal, GOLD)
    g.flat(medal + 7.5, TINTA, False)
    flame = np.vstack((sdf.bezier((51, 40), (51, 50), (64, 54), (60, 67), 18), sdf.bezier((60, 67), (57, 77), (39, 77), (36, 66), 18)[1:],
                       sdf.bezier((36, 66), (34, 58), (40, 55), (41, 50), 12)[1:], sdf.bezier((41, 50), (43, 52), (44, 54), (45, 56), 6)[1:],
                       sdf.bezier((45, 56), (49, 51), (50, 46), (51, 40), 12)[1:-1]))
    g.carved(polygon(cv, flame), EMBER, 3, False)
    g.flat(rhombus(cv, 48, 66, 4.2, 7, 0.1), CREMA, False)
    return g.image()


def heart_fragment():
    """Un cuarto de corazón de cristal en su sitio y el hueco de los otros tres."""
    g = Drawing()
    cv = g.cv
    heart = polygon(cv, heart_points(48, 47, 1.42))
    g.flat(heart, LINEA)
    g.flat(heart + 3, PANEL_ALTO, False)
    split = union(bar(cv, (48, 20), (48, 90), 2.4), bar(cv, (6, 46), (90, 46), 2.4))
    g.flat(np.maximum(heart + 2, split), LINEA, False)
    corner = polygon(cv, ((-9, -9), (49, -9), (49, 27), (45, 35), (49, 41), (49, 47), (38, 47), (31, 43), (24, 47), (-9, 47)))
    piece = np.maximum(heart, corner)
    g.flat(np.maximum(piece - 3, heart), TINTA, False)
    g.carved(piece, HEART, 7)
    g.flat(ribbon(cv, sdf.bezier((18, 40), (18, 28), (25, 25), (31, 24), 16), np.linspace(2.6, 1.6, 16)), CREMA, False)
    return g.image()


def key_glade():
    """Llave del claro: anilla de latón con su núcleo y un brote de dos hojas en el cuello."""
    g = Drawing()
    cv = g.turned(40)
    k = lambda *p: [(48 + (x - 48) * 1.18, 48 + (y - 48) * 1.18) for x, y in p]  # noqa: E731
    shaft = polygon(cv, k((44.5, 34), (51.5, 34), (51.5, 86), (48, 90), (44.5, 86)))
    teeth = union(polygon(cv, k((48, 64), (61, 64), (61, 70), (48, 70))), polygon(cv, k((48, 75), (66, 75), (66, 79), (63, 82), (48, 82))))
    g.carved(union(shaft, teeth), GOLD)
    (x, y), = k((48, 21))
    ring = circle(cv, x, y, 20)
    g.carved(cut(ring, circle(cv, x, y, 12.5)), GOLD)
    g.carved(rhombus(cv, x, y, 5.5, 9, 0.1), (CREMA, LUZ))
    for s in (-1, 1):
        path = [(48 + s * (px - 48), py) for px, py in k((49, 50), (54, 47.5), (60, 43), (66, 36))]
        g.carved(ribbon(cv, path, (1.6, 5.2, 4.6, 0.6)), LEAF)
    return g.image()


def seal_light():
    """Sello de canto dentado: la luz del centro abre a los lados dos cortinas de Bruma."""
    g = Drawing()
    cv = g.cv
    a = np.arange(32) * np.pi / 16 + np.pi / 32
    r = np.where(np.arange(32) % 4 < 2, 41.5, 35.5)
    disc = polygon(cv, np.stack((48 + r * np.cos(a), 48 + r * np.sin(a)), axis=1))
    g.carved(disc, CRYSTAL, 6)
    face = circle(cv, 48, 48, 28.5)
    g.flat(face, TINTA, False)
    for s in (-1, 1):
        for x, w in ((14, 2.4), (21, 2.0)):
            half = 24 if x == 14 else 16
            path = sdf.bezier((48 + s * (x - 5), 48 - half), (48 + s * (x + 6), 48 - half / 3),
                              (48 + s * (x - 5), 48 + half / 3), (48 + s * (x + 4), 48 + half), 24)
            g.flat(ribbon(cv, path, w * np.sin(np.pi * np.linspace(0.08, 0.92, 24)) ** 0.6), BRUMA if x == 14 else LINEA, False)
    g.carved(rhombus(cv, 48, 48, 8.5, 19, 0.12), (CREMA, LUZ), 99, False)
    return g.image()


def sparks():
    """Chispas: las tres lascas del icono de la moneda, talladas."""
    g = Drawing()
    origin = np.array((25.0, 74.0))

    def shard(angle, start, length, width):
        u = np.array((np.sin(np.radians(angle)), -np.cos(np.radians(angle))))
        n = np.array((-u[1], u[0])) * width / 2
        a, b = origin + u * start, origin + u * (start + length)
        belly = a + (b - a) * 0.36
        return polygon(g.cv, (a, belly + n, b, belly - n))
    for args in ((41, 9, 76, 25), (-7, 12, 46, 17), (89, 12, 46, 17)):
        g.carved(shard(*args), GOLD)
    g.carved(rhombus(g.cv, *(origin + (-5, 5)), 8, 8), (CREMA, LUZ))
    return g.image()


# Equipo ---------------------------------------------------------------------------------

def blade():
    """La Hoja de Luz como su modelo: hoja que se ensancha antes de la punta, media luna abierta, gema y pomo en gota."""
    g = Drawing()
    cv = g.turned(45)
    grip = bar(cv, (48, 72), (48, 92), 7)
    g.flat(grip, LINEA)
    for y in (77, 83, 89):
        g.flat(np.maximum(grip, bar(cv, (42, y + 2.5), (54, y - 2.5), 2)), TINTA, False)
    edge = polygon(cv, mirrored(((48, -9), (53, -1), (56.5, 9), (56, 17), (54, 30), (54.5, 66)))[:-1])
    g.carved(edge, (CREMA, BRUMA * 0.55 + LINEA * 0.45))
    g.flat(ribbon(cv, ((48, 14), (48, 26), (48, 64)), (0.6, 1.9, 2.2)), GOLD_SHADE * 0.5 + LUZ * 0.5, False)
    moon = sdf.bezier((29, 54), (34, 73), (62, 73), (67, 54), 30)
    g.carved(ribbon(cv, moon, 0.8 + 3.6 * np.sin(np.pi * np.linspace(0, 1, 30))), GOLD)
    g.flat(circle(cv, 48, 68, 6.6), GOLD_SHADE)
    g.flat(rhombus(cv, 48, 68, 4, 5), CREMA, False)
    g.carved(ribbon(cv, ((48, 94), (48, 97), (48, 104)), (4.6, 5, 0.8)), GOLD)
    return g.image()


def pulse():
    """Pulso: la luz del centro y dos ondas que se abren, afiladas en los cortes."""
    g = Drawing()
    cv = g.cv
    for radius, width, turn, color in ((37, 3.4, 45, LUZ), (23, 3.2, 0, CREMA)):
        for k in range(4):
            a = np.radians(turn + k * 90 + np.linspace(-38, 38, 28))
            path = np.stack((48 + radius * np.cos(a), 48 + radius * np.sin(a)), axis=1)
            g.flat(ribbon(cv, path, 0.6 + (width - 0.6) * np.cos(np.linspace(-np.pi / 2, np.pi / 2, 28)) ** 0.7), color)
    g.carved(rhombus(cv, 48, 48, 8.5, 13, 0.1), GOLD)
    return g.image()


def dash():
    """Impulso: una punta de cristal lanzada con dos lascas abiertas a los lados y tres estelas desiguales."""
    g = Drawing()
    cv = g.cv
    for y, a, b, w in ((48, 7, 50, 3.8), (28, 20, 45, 2.8), (68, 11, 45, 2.8)):
        g.flat(ribbon(cv, ((a, y), (b, y)), (0.7, w)), CREMA)
    g.carved(polygon(cv, ((91, 48), (66, 37), (45, 48), (66, 59))), (CREMA, PRISMA))
    for s in (-1, 1):
        g.carved(polygon(cv, [(x, 48 + s * y) for x, y in ((80, 15), (64, 23), (40, 36), (54, 16))]), CRYSTAL)
    return g.image()


# Corazón del indicador de vida ---------------------------------------------------------------

HEART_SIZE = 48
HEART_SCALE, HEART_Y = 0.68, 24.9


def hud_heart():
    """Relleno (blanco) y contorno (claro por dentro, oscuro por fuera), con los cuartos en la mitad exacta del lienzo."""
    cv = Canvas(HEART_SIZE, HEART_SIZE)
    d = polygon(cv, heart_points(24, HEART_Y, HEART_SCALE))
    fill = sdf.tintable(cv.reduce(cv.cover(d - 0.6)))  # entra bajo la línea clara: no deja rendija
    light, dark = cv.cover(cut(d - 2.3, d)), cv.cover(cut(d - 4.6, d))
    rgb = CREMA * light[..., None] + TINTA * (dark * (1 - light))[..., None]
    rgb, a = cv.reduce(rgb), cv.reduce(np.maximum(light, dark))
    return fill, np.dstack((np.where(a[..., None] > 1e-4, rgb / np.maximum(a, 1e-4)[..., None], TINTA), a))


def build():
    """Devuelve {nombre: (imagen, tamaño lógico, None)}, como las demás piezas."""
    images = {"Pocion": potion(), "Temple": temple()}
    images.update({f"Temple{n}": temple(n) for n in range(2, 6)})
    images.update({"Talisman": talisman(), "FragmentoCorazon": heart_fragment(), "LlaveClaro": key_glade(), "SelloLuz": seal_light(),
                   "Chispas": sparks(), "HojaLuz": blade(), "Pulso": pulse(), "Impulso": dash()})
    out = {"Objeto" + name: (image, (SIZE, SIZE), None) for name, image in images.items()}
    fill, line = hud_heart()
    out["CorazonRelleno"], out["CorazonContorno"] = (fill, (HEART_SIZE,) * 2, None), (line, (HEART_SIZE,) * 2, None)
    return out
