"""Talismanes que se equipan y aviso de contraataque, con el mismo trazo y tamaño que los objetos de `items.py`.

Cada uno tiene un contorno que no se repite en ningún otro objeto, así que se reconocen también en gris y a 48 píxeles:
abanico, peñasco, horquilla, sello con ecos, cristal partido y hoja con su giro. El de Brasa está en `items.py`.
"""

import numpy as np

import sdf
from items import BRUMA, CREMA, CRYSTAL, EMBER, GOLD, HEART, LEAF, LINEA, LUZ, SHADE, SIZE, TINTA, Drawing, mirrored
from pieces import cut
from sdf import circle, polygon, rhombus, ribbon

CIENAGA, CIENAGA_SHADE = sdf.srgb("#93DDBB"), sdf.srgb("#4C9C86")
MARSH = (CIENAGA, CIENAGA_SHADE)


def arc(cx, cy, r, start, end, n=40):
    """Puntos de un arco; los grados crecen en el sentido del reloj desde la derecha."""
    a = np.radians(np.linspace(start, end, n))
    return np.stack((cx + r * np.cos(a), cy + r * np.sin(a)), axis=1)


def spark_amulet():
    """Amuleto de Chispa: collar abierto del que cuelgan en abanico cuatro rombos de luz, uno por carga."""
    g = Drawing()
    cv = g.cv
    collar = arc(48, 29, 25, 205, -25, 60)
    for angle in (155, 113, 67, 25):
        a = np.radians(angle)
        x, y = 48 + 37 * np.cos(a), 33 + 41 * np.sin(a)
        g.flat(ribbon(cv, ((48 + 24 * np.cos(a), 29 + 24 * np.sin(a)), (x, y)), (2.4, 2.4)), LINEA)
        g.carved(rhombus(cv, x, y + 1, 8, 13.5, 0.05), (CREMA, LUZ))
    g.carved(ribbon(cv, collar, 2.2 + 3.6 * np.sin(np.pi * np.linspace(0, 1, 60)) ** 0.8), GOLD)
    for x in (collar[0], collar[-1]):
        g.carved(circle(cv, *x, 5), GOLD)
    return g.image()


def firm_stone():
    """Piedra de Firmeza: peñasco ancho y bien asentado, con sus caras a la vista y la gota de la poción engastada."""
    g = Drawing()
    cv = g.cv
    rock = polygon(cv, ((19, 34), (31, 14), (54, 9), (70, 19), (78, 36), (91, 56), (89, 80), (78, 87), (15, 87), (5, 76), (7, 54)))
    g.flat(rock, BRUMA)
    for points, color in ((((19, 34), (31, 14), (54, 9), (46, 29), (30, 40)), CREMA), (((54, 9), (70, 19), (78, 36), (62, 38), (46, 29)), BRUMA * 0.5 + CREMA * 0.5),
                          (((7, 54), (19, 34), (30, 40), (22, 66), (5, 76)), CREMA * 0.8 + LINEA * 0.2),
                          (((78, 36), (91, 56), (89, 80), (72, 66), (62, 38)), LINEA),
                          (((5, 76), (22, 66), (72, 66), (89, 80), (78, 87), (15, 87)), SHADE)):
        g.flat(np.maximum(rock, polygon(cv, points)), color, False)
    drop = np.vstack((sdf.bezier((47, 27), (50, 40), (64, 46), (64, 59), 16), sdf.bezier((64, 59), (64, 79), (30, 79), (30, 59), 24)[1:],
                      sdf.bezier((30, 59), (30, 46), (44, 40), (47, 27), 16)[1:-1]))
    d = polygon(cv, drop)
    g.flat(d - 3, TINTA, False)
    g.carved(d, GOLD, 99, False)
    g.flat(d + 4, TINTA, False)
    g.carved(d + 6, HEART, 5, False)
    return g.image()


def seeker_pendant():
    """Colgante del Buscador: horquilla de zahorí colgada por el tallo, con un brote y la chispa que ha encontrado."""
    g = Drawing()
    cv = g.cv
    g.carved(cut(circle(cv, 48, 12, 8.5), circle(cv, 48, 12, 4)), GOLD)
    n = 40
    for s in (-1, 1):
        prong = sdf.bezier((48, 24), (48 + s * 16, 40), (48 + s * 34, 48), (48 + s * 27, 82), n)
        tip = sdf.bezier((48 + s * 27, 82), (48 + s * 27, 87), (48 + s * 33, 90), (48 + s * 39, 87), 12)
        g.carved(ribbon(cv, np.vstack((prong, tip[1:])), np.concatenate((np.linspace(5.6, 4.4, n), np.linspace(4.3, 1.2, 11)))), LEAF)
    g.carved(ribbon(cv, ((48, 19), (48, 36)), (3.6, 6.2)), LEAF)
    for s, y in ((-1, 34), (1, 30)):
        g.carved(ribbon(cv, ((48 + s * 9, y + 2), (48 + s * 19, y - 3), (48 + s * 31, y - 12)), (1.6, 5.6, 0.6)), LEAF)
    g.carved(rhombus(cv, 48, 66, 13, 20, 0.12), (CREMA, LUZ))
    return g.image()


def echo_seal():
    """Sello del Eco: sello de seis lados con su tajo, y dos ecos sueltos de su canto que se alejan y se adelgazan."""
    g = Drawing()
    cv = g.cv
    x, y = 35, 61

    def hexagon(r):
        a = np.radians(np.arange(6) * 60 - 45)
        return polygon(cv, np.stack((x + r * np.cos(a), y + r * np.sin(a)), axis=1))
    toward = np.degrees(np.arctan2(cv.y - y, cv.x - x))
    for r, width, reach, color in ((45, 6.4, 56, CIENAGA), (58, 4.4, 42, BRUMA)):
        side = np.radians(np.abs(toward + 45) - reach) * np.hypot(cv.x - x, cv.y - y)
        g.flat(np.maximum(sdf.inner_stroke(hexagon(r), width), side), color)
    seal = hexagon(30)
    g.carved(seal, MARSH, 6)
    g.flat(seal + 7, TINTA, False)
    g.carved(ribbon(cv, sdf.bezier((21, 74), (32, 72), (45, 62), (48, 47), 24), 0.7 + 5.0 * np.sin(np.pi * np.linspace(0, 1, 24)) ** 0.8),
             (CREMA, LUZ), 99, False)
    return g.image()


def rupture_shard():
    """Fragmento de Ruptura: un cristal partido en zigzag, las dos mitades desplazadas y la luz de la grieta entre ellas."""
    g = Drawing()
    cv = g.turned(24)

    def at(points, dx=0.0, dy=0.0):
        return [(48 + (x + dx - 48) * 0.88, 48 + (y + dy - 48) * 0.88) for x, y in points]
    crack = [(26, 60), (39, 45), (47, 55), (57, 38), (70, 44)]
    top = polygon(cv, at([(26, 34), (47, 2), (69, 24)] + crack[::-1], 5, -5))
    low = polygon(cv, at(crack + [(70, 66), (50, 92), (28, 78)], -5, 6))
    g.flat(ribbon(cv, at(crack), (1.0, 3.6, 4.0, 3.6, 1.0)), LUZ)
    for half in (top, low):
        g.flat(half - 1.5, TINTA)
        g.carved(half, CRYSTAL, 9)
    shine = polygon(cv, at(((30, 36), (47, 5), (45, 44), (39, 42), (28, 56)), 5, -5))
    g.flat(np.maximum(top + 3, shine), CREMA * 0.55 + CRYSTAL[0] * 0.45, False)
    for x, y, r in ((80, 50, 6), (15, 47, 6)):
        g.carved(rhombus(cv, x, y, r, r * 1.5), (CREMA, CRYSTAL[0]))
    return g.image()


def counter():
    """Contraataque: el golpe estalla a la izquierda, da la vuelta y sale convertido en la Hoja."""
    g = Drawing()
    cv = g.cv
    turn = np.vstack((sdf.bezier((27, 36), (18, 66), (28, 86), (47, 86), 40), sdf.bezier((47, 86), (61, 86), (70, 76), (70, 62), 30)[1:]))
    g.carved(ribbon(cv, turn, np.linspace(1.2, 7.4, len(turn))), EMBER)
    blade = polygon(cv, mirrored(((70, 6), (75, 13), (81, 25), (79, 36), (77, 62)), 140)[1:])
    g.flat(blade - 2, TINTA)
    g.carved(blade, (CREMA, BRUMA * 0.5 + LINEA * 0.5))
    g.flat(ribbon(cv, ((70, 20), (70, 32), (70, 54)), (0.6, 1.9, 2.0)), LUZ, False)
    guard = ribbon(cv, sdf.bezier((52, 48), (57, 65), (83, 65), (88, 48), 30), 0.8 + 3.6 * np.sin(np.pi * np.linspace(0, 1, 30)))
    g.flat(guard - 2, TINTA)
    g.carved(guard, GOLD)
    for tip, width in (((10, 44), 5.5), ((6, 22), 6.5), ((23, 5), 7.0), ((42, 14), 5.5)):
        out = np.subtract(tip, (26, 31)) / np.hypot(*np.subtract(tip, (26, 31)))
        base, side = np.add((26, 31), out * 5), np.array((-out[1], out[0])) * width / 2
        belly = base + (np.asarray(tip) - base) * 0.4
        g.carved(polygon(cv, (base, belly + side, tip, belly - side)), (CREMA, LUZ))
    return g.image()


def build():
    """Devuelve {nombre: (imagen, tamaño lógico, None)}, como las demás piezas."""
    images = {"AmuletoChispa": spark_amulet(), "PiedraFirmeza": firm_stone(), "ColganteBuscador": seeker_pendant(),
              "SelloEco": echo_seal(), "FragmentoRuptura": rupture_shard(), "Contraataque": counter()}
    return {"Objeto" + name: (image, (SIZE, SIZE), None) for name, image in images.items()}
