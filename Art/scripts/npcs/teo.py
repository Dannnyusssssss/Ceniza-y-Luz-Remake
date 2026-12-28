"""Teo, el aprendiz (SK_Teo): chico de cara redonda, nariz corta y ancha, cejas pobladas, pecas y orejas salientes.

Pelo cobrizo corto y revuelto, en capas. La ropa y la mochila están en `teo_outfit.py`. Los colores de piel, pelo e iris parten de su
fila de Data/Npcs.csv. La altura en el juego es la de HeightScale.
"""

import math

import numpy as np
from mathutils import Vector

import cage as cg
import ciro_hair as ch
import folk_face as ff
import folk_kit as fk
import npc_kit as kit
import teo_outfit as OUTFIT
from paint import rgb

TAG, MESH_NAME, HEAD_SCALE, PAINTED = "Teo", "SK_Teo", 1.10, True
KEEP = {"hands": 0.26, "boots": 0.44, "pack": 0.70, "vest": 0.80, "legs": 0.72}

HEAD = {
    # Perfil: frente algo abombada, nariz corta y mentón pequeño.
    "FRONT": [(1.4300, -0.0600), (1.4330, -0.0648), (1.4375, -0.0684), (1.4440, -0.0712), (1.4520, -0.0740), (1.4610, -0.0768), (1.4710, -0.0796), (1.4820, -0.0816), (1.4950, -0.0824), (1.5100, -0.0820),
              (1.5250, -0.0814), (1.5400, -0.0826), (1.5580, -0.0858), (1.5760, -0.0882), (1.5950, -0.0880), (1.6200, -0.0832), (1.6430, -0.0724), (1.6620, -0.0570), (1.6770, -0.0378), (1.6870, -0.0172),
              (1.6920, 0.0010), (1.6935, 0.0190)],
    "SQUARE": [(1.4300, 2.05), (1.4480, 2.20), (1.4600, 2.38), (1.4720, 2.55), (1.4850, 2.70), (1.4980, 2.85), (1.5130, 3.00), (1.5300, 3.10), (1.5500, 3.00), (1.5750, 2.75), (1.6100, 2.45), (1.6500, 2.20), (1.6935, 2.00)],
    "JAW": [(0.0000, -0.0600, 1.4300), (0.0080, -0.0594, 1.4304), (0.0162, -0.0570, 1.4320), (0.0250, -0.0526, 1.4346), (0.0346, -0.0460, 1.4382), (0.0444, -0.0370, 1.4428), (0.0536, -0.0262, 1.4486),
            (0.0612, -0.0144, 1.4552), (0.0672, -0.0024, 1.4624), (0.0716, 0.0084, 1.4700), (0.0744, 0.0166, 1.4774), (0.0758, 0.0200, 1.4830)],
    "WIDTH_UP": [(1.4950, 0.0796), (1.5080, 0.0822), (1.5230, 0.0842), (1.5400, 0.0856), (1.5600, 0.0870), (1.5800, 0.0878), (1.5980, 0.0876), (1.6200, 0.0850), (1.6430, 0.0780), (1.6620, 0.0664), (1.6770, 0.0508),
                 (1.6870, 0.0330), (1.6920, 0.0160), (1.6935, 0.0010)],
    "RELIEF": [
        (0.0450, 1.5230, 0.0270, 0.0190, 0.0165, -0.0030),   # cuencas
        (0.0500, 1.4860, 0.0250, 0.0190, 0.0210, 0.0058),    # mofletes
        (0.0760, 1.5330, 0.0120, 0.0230, 0.0190, -0.0010),   # sien
        (0.0000, 1.5110, 0.0080, 0.0130, 0.0100, 0.0014),    # puente bajo
        (0.0000, 1.4990, 0.0092, 0.0090, 0.0052, 0.0088),    # punta corta y redonda, algo respingona
        (0.0100, 1.4968, 0.0058, 0.0056, 0.0040, 0.0040),    # aletas anchas
        (0.0000, 1.4690, 0.0210, 0.0100, 0.0100, 0.0018),    # volumen de la boca
        (0.0000, 1.4660, 0.0130, 0.0012, 0.0012, -0.0011),   # línea de la boca
        (0.0000, 1.4628, 0.0095, 0.0028, 0.0030, 0.0015),    # labio de abajo
        (0.0000, 1.4560, 0.0140, 0.0045, 0.0050, -0.0014),   # surco bajo el labio
        (0.0000, 1.4395, 0.0150, 0.0095, 0.0080, 0.0014),    # mentón
    ],
    "EAR_ORIGIN": Vector((0.0838, 0.0245, 1.5150)), "EAR_SIZE": 0.0106, "EAR_OPEN": 44.0,
    "FRONT_PHI": [0, 3, 6, 9, 12, 15, 18, 21, 24, 27, 31, 35, 40, 45, 50, 55, 60, 66, 72, 79, 87.5],
    "BACK_ANG": [90, 97, 106, 118, 134, 156, 180],
    "ROW_STEP": 0.0052,
}
FACE = {**ff.eye("alba", 0.82, 0.80, tilt=0.010, thick=0.42), "EYE_X": 0.0440, "EYE_Z": 1.5190, "MOUTH_Z": 1.4660, "NOSE_Z": 1.4985, "IRIS_R": 21.0}
HAIRLINE = ff.Hairline([(0.0, 1.6200), (0.016, 1.6215), (0.032, 1.6190), (0.046, 1.6110), (0.0580, 1.5970), (0.0660, 1.5800), (0.0712, 1.5620), (0.0742, 1.5440), (0.0765, 1.5290), (0.0800, 1.5170)], [92, 86, 76, 60, 34, 14, 4, -10, -40, -60])


def _freckles(cv, L, expr):
    """Pecas en las mejillas y la nariz, más juntas en el centro."""
    rng = np.random.default_rng(12)
    for k in range(64):
        side = 1 if k % 2 else -1
        x = side * abs(rng.normal(0.026, 0.0135))
        z = 1.4990 + rng.normal(0, 0.0052) - 0.10 * abs(abs(x) - 0.012)
        if abs(x) > 0.056 or (abs(x) < 0.012 and z < 1.497):
            continue
        r = rng.uniform(0.00042, 0.00090)
        cv.paint(cv.soft(cv.ellipse(x, z, r * rng.uniform(1.0, 1.35), r, rng.uniform(-0.5, 0.5)), 0.00016), rgb("#b8683c"), rng.uniform(0.45, 0.78))


LOOK = {
    "eye_z": FACE["EYE_Z"], "marks": _freckles,
    "shade": "#dd9a80", "blush": "#f0846c", "lite": "#fff0da", "line": "#8c4630", "ink": "#4a2418",
    "cheek": (8, -46, 0.0200, 0.0120, 0.46), "bone": (14, -38, 0.0110, 0.0045, 0.40),
    "white": ("#fffaf2", "#f8f1ea", "#dcd0ca", "#a88f88"), "corner": "#e8a090",
    "iris": [(-1.0, "#a6ecb0"), (-0.66, "#74cf8c"), (-0.30, "#4eb070"), (0.05, "#34885a"), (0.40, "#205f40"), (1.0, "#143f2c")], "ring": "#12372a", "fiber": "#d2ffc8",
    "nose": (0.96, 0.78, 0.42, 0.42), "ala": 0.00044,
    "fold": (7.0, 3.0, 0.22, 0.55), "lower": 0.62, "lid_shadow": 4.0,
    "closed": [(-31, -11), (-20, -16), (-6, -18.4), (9, -18), (23, -14.5), (35, -9.0)], "closed_w": 1.4,
    "brow": {"neutral": [(-31, 34), (-14, 41), (6, 44.5), (27, 42), (45, 33)], "effort": [(-30, 27), (-13, 34.5), (6, 40), (27, 40.5), (45, 34)], "closed": [(-31, 38), (-14, 45), (6, 48), (27, 45), (45, 36)],
             "half": 5.2, "hairs": 46, "long": 9.5, "wild": 2.6, "color": "#9c4a1e", "light": "#d47a38", "fill": 0.80, "taper": 0.36, "start": 0.72},
    "mouth": {"wide": 14.5, "top": 1.5, "low": 3.2, "lift": 3.4, "color": "#d8806a", "op": 0.42, "shine": "#ffd8c4", "gloss": 0.42, "seam": 0.50},
    "neck": ("#d08c74", "#aa6858"), "ear": ("#a4543c", "#eaa488", "#cf7f68"),
    "hair": ("#98481b", "#b85f28", "#e39a58"), "roots": {"n": 420, "wisps": 70, "length": (0.006, 0.012), "deep": 0.026}, "shadow_op": 0.62,
}
HAIR_COLORS = (([(0.00, "#8a3e16"), (0.10, "#a85220"), (0.24, "#c5682a"), (0.42, "#cf7431"), (0.62, "#c56a2b"), (0.80, "#d47d3a"), (0.92, "#e2944e"), (1.00, "#eeaa66")], "#7a3412", "#f0b070", "#f6bd7e", "#ffe0b0"),
               ("#eda55f", "#ffd9a4"), {"scalp": [(0.0, "#a04d1f"), (1.0, "#aa5524")], "ribbon": [(0.0, "#74330f"), (1.0, "#82401a")]})


def variants(rows):
    return [(TAG, kit.palette(rows[TAG]))]


def construct(variants, export_dir):
    return fk.construct(__import__("teo"), variants, export_dir)


def build_hair():
    """(pelo, piezas del recorte del cuerpo, siluetas para la sombra): capas de mechones cortos que salen del remolino."""
    h = fk.FolkHair([(0, 1.6330), (20, 1.6330), (36, 1.6260), (48, 1.6100), (58, 1.5920), (68, 1.5740), (80, 1.5560), (94, 1.5480), (108, 1.5300), (130, 1.5060), (180, 1.5000)])
    D, L, rng = fk.D, cg.lerp, np.random.default_rng(4)

    def lay(a, e0, e1, off, w, tw=0.0, thick=0.0085, tone=1.0, shadow=False, steps=7):
        ch.lock(h, [D(a - tw * .3, e0 + 15, .005 + off * .15), D(a, L(e0, e1, .33), off * .72), D(a + tw * .5, L(e0, e1, .72), off * .94), D(a + tw, e1, off)], [w * .45, w * .95, w, w * .62, 0], thick, tone, steps=steps, across=4, shadow=shadow)

    # Nuca y lados, pegados al cráneo.
    for k in range(13):
        a = 112 + 136 * k / 12
        lay(a, 2, -39 + 5 * math.sin(k * 2.1), 0.0135, 31, 6 * math.sin(k * 1.7), 0.0055, 0.90)
    for sx in (1, -1):                                                    # patilla corta, por delante de la oreja
        for a, e0, e1, w in ((58, 30, -8, 28), (67, 26, -19, 30), (77, 22, -27, 30), (88, 20, -15, 30), (99, 18, -9, 32)):
            lay(sx * a, e0, e1, 0.0105, w, sx * 3, 0.0050, 0.95)
    # Capa de en medio.
    for k in range(13):
        a = 62 + 236 * k / 12
        lay(a, 38, -7 + 7 * math.sin(k * 2.6) + (12 if min(a, 360 - a) < 105 else 0), 0.0270 + 0.003 * (k % 2), 40, 11 * math.sin(k * 1.9 + 1))
    # Flequillo: puntas desiguales a media frente.
    for a, e1, w, tw, off in ((-52, 13, 32, -8, .019), (-37, 7, 34, -9, .021), (-22, 13, 34, -10, .022), (-8, 6, 36, -9, .023), (7, 14, 34, -8, .022), (20, 7, 36, 7, .023), (34, 12, 34, 9, .021), (49, 9, 32, 9, .019)):
        lay(a, 50, e1, off, w, tw, 0.0075, 0.98, shadow=True, steps=9)
    for k in range(12):
        a = -180 + 30 * k + 9
        front = abs(a) < 62
        lay(a, 64, (30 if front else 20) + 7 * math.sin(k * 2.3), 0.0385 + 0.004 * (k % 2), 46, 13 * math.sin(k * 1.4 + 2), 0.0090, 1.0)
    for k in range(8):
        lay(-180 + 45 * k + 20, 82, 48 + 6 * math.sin(k * 2.9), 0.0450, 42, 15 * math.sin(k * 1.8), 0.0090, 1.02)
    # Remolino: puntas que se levantan.
    for a, e, off, w in ((10, 82, .078, 26), (-44, 74, .068, 24), (72, 70, .061, 22), (160, 70, .073, 26), (-130, 64, .065, 24), (30, 60, .054, 24)):
        ch.lock(h, [D(a, e, .012), D(a, e - 3, .038), D(a + 8, e - 14, off * .88), D(a + 14, e - 30, off)], [18, w, w * .7, 0], .0090, 1.02, steps=9, across=4)
    return h.done(), [], h.front
