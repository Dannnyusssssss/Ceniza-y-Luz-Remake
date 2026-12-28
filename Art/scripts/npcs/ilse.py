"""Ilse, la guardiana del santuario (SK_Ilse): mujer mayor y serena, de cara larga, pómulos marcados y ojos pequeños de párpado caído.

Pelo blanco lila partido al medio, trenza en corona, trenza larga sobre el hombro izquierdo y una aguja de media luna. La ropa está en
`ilse_outfit.py`. Los colores de piel, pelo e iris parten de su fila de Data/Npcs.csv. La altura en el juego es la de HeightScale.
"""

import math

import numpy as np
from mathutils import Vector

import cage as cg
import folk_face as ff
import folk_kit as fk
import ilse_outfit as OUTFIT
import npc_kit as kit
import oren_hair
from paint import rgb, spindle, spline, brush

TAG, MESH_NAME, HEAD_SCALE, PAINTED = "Ilse", "SK_Ilse", 0.985, True
KEEP = {"hands": 0.29, "boots": 0.45, "robe": 0.70, "cape": 0.68}

HEAD = {
    "FRONT": [(1.4300, -0.0640), (1.4330, -0.0700), (1.4380, -0.0742), (1.4450, -0.0764), (1.4530, -0.0770), (1.4620, -0.0780), (1.4720, -0.0800), (1.4830, -0.0818), (1.4950, -0.0826), (1.5100, -0.0824),
              (1.5250, -0.0814), (1.5400, -0.0814), (1.5580, -0.0850), (1.5760, -0.0868), (1.5950, -0.0860), (1.6200, -0.0812), (1.6430, -0.0708), (1.6620, -0.0558), (1.6770, -0.0372), (1.6870, -0.0170),
              (1.6920, 0.0010), (1.6935, 0.0190)],
    "SQUARE": [(1.4300, 2.00), (1.4460, 2.15), (1.4620, 2.32), (1.4780, 2.45), (1.4940, 2.60), (1.5100, 2.80), (1.5260, 2.95), (1.5400, 2.95), (1.5600, 2.80), (1.5800, 2.60), (1.6100, 2.40), (1.6500, 2.20), (1.6935, 2.00)],
    "JAW": [(0.0000, -0.0640, 1.4300), (0.0070, -0.0632, 1.4304), (0.0140, -0.0604, 1.4322), (0.0212, -0.0554, 1.4356), (0.0288, -0.0478, 1.4404), (0.0374, -0.0380, 1.4460), (0.0460, -0.0266, 1.4522),
            (0.0548, -0.0146, 1.4596), (0.0612, -0.0028, 1.4688), (0.0658, 0.0078, 1.4796), (0.0688, 0.0160, 1.4908), (0.0705, 0.0200, 1.4990)],
    "WIDTH_UP": [(1.5090, 0.0730), (1.5200, 0.0757), (1.5320, 0.0776), (1.5470, 0.0800), (1.5620, 0.0820), (1.5800, 0.0838), (1.5980, 0.0844), (1.6200, 0.0828), (1.6430, 0.0766), (1.6620, 0.0654),
                 (1.6770, 0.0502), (1.6870, 0.0328), (1.6920, 0.0160), (1.6935, 0.0010)],
    "EDGE_BACK": [(90.0, 1.4995), (98.0, 1.5010), (110.0, 1.5020), (130.0, 1.5020), (155.0, 1.5010), (180.0, 1.5005)],
    "RELIEF": [
        (0.0400, 1.5440, 0.0230, 0.0170, 0.0140, -0.0050),   # cuencas hondas
        (0.0530, 1.5180, 0.0170, 0.0105, 0.0125, 0.0062),    # pómulo alto
        (0.0740, 1.5560, 0.0120, 0.0240, 0.0190, -0.0026),   # sien
        (0.0000, 1.5290, 0.0060, 0.0260, 0.0200, 0.0092),    # puente recto y largo
        (0.0000, 1.4990, 0.0076, 0.0125, 0.0056, 0.0122),    # punta fina
        (0.0084, 1.4965, 0.0048, 0.0056, 0.0036, 0.0044),    # aletas
        (0.0300, 1.5690, 0.0230, 0.0060, 0.0070, 0.0022),    # arco de la ceja
        (0.0000, 1.4700, 0.0190, 0.0100, 0.0100, 0.0016),    # volumen de la boca
        (0.0000, 1.4688, 0.0120, 0.0011, 0.0011, -0.0010),   # línea de la boca
        (0.0000, 1.4652, 0.0090, 0.0026, 0.0030, 0.0014),    # labio de abajo, fino
        (0.0000, 1.4575, 0.0130, 0.0045, 0.0050, -0.0018),   # surco bajo el labio
        (0.0000, 1.4400, 0.0120, 0.0090, 0.0080, 0.0030),    # mentón
        (0.0190, 1.4660, 0.0060, 0.0100, 0.0110, -0.0012),   # comisura
    ],
    "NECK": [(1.3980, 0.0430, -0.0310, 0.0520), (1.4065, 0.0412, -0.0286, 0.0520), (1.4200, 0.0398, -0.0258, 0.0540), (1.4350, 0.0394, -0.0232, 0.0575), (1.4500, 0.0408, -0.0204, 0.0625), (1.4650, 0.0440, -0.0176, 0.0695),
             (1.4800, 0.0490, -0.0148, 0.0785), (1.4950, 0.0555, -0.0114, 0.0885), (1.5150, 0.0640, -0.0080, 0.1000)],
    "EAR_ORIGIN": Vector((0.0752, 0.0245, 1.5170)), "EAR_SIZE": 0.0098, "EAR_OPEN": 22.0,
    "FRONT_PHI": [0, 3, 6, 9, 12, 15, 18, 21, 24, 27, 31, 35, 40, 45, 50, 55, 60, 66, 72, 79, 87.5],
    "BACK_ANG": [90, 97, 106, 118, 134, 156, 180],
    "ROW_STEP": 0.0043,
}
FACE = {**ff.eye("oren", 1.12, 1.06, tilt=-0.060, thick=1.10, top=0.90), "EYE_X": 0.0384, "EYE_Z": 1.5400, "MOUTH_Z": 1.4688, "NOSE_Z": 1.4970, "IRIS_R": 13.4}
HAIRLINE = ff.Hairline([(0.0, 1.6205), (0.012, 1.6245), (0.027, 1.6260), (0.042, 1.6190), (0.0545, 1.6040), (0.0635, 1.5860), (0.0690, 1.5670), (0.0725, 1.5490), (0.0780, 1.5330)], [38, 34, 28, 20, 12, 4, 0, 10, 40])


def _marks(cv, L, expr):
    """Los años: líneas finas en la frente, el rabillo, bajo el ojo y junto a la boca."""
    for dz, w, op in ((0.0530, 0.020, 0.30), (0.0455, 0.025, 0.42), (0.0385, 0.015, 0.30)):
        t = np.linspace(-1, 1, 14)
        line = np.stack([w * t, ff.tex_z(L["eye_z"] + dz + 0.0016 * np.cos(t * 2.6))], 1)
        cv.paint(cv.shape(brush(line, spindle(0.00034))), rgb(L["line"]), op)
    for side in (1, -1):
        for pts, w in (([(38, -4), (44, -3.4), (51, -0.4)], 0.50), ([(38.5, -9), (45, -10.6), (52, -10.6)], 0.50), ([(37, -13.5), (42, -17), (48, -19)], 0.42)):
            ff.crease(cv, side, pts, w, L["line"], 0.60)
        ff.crease(cv, side, [(-23, -15.5), (-10, -20.5), (6, -22.0), (21, -19.0)], 0.44, L["line"], 0.50)
        ff.crease(cv, side, [(-25, -19), (-12, -25), (2, -27.5)], 0.36, L["line"], 0.34)
        ff.crease(cv, side, [(-22, -13), (-8, -17.4), (8, -18.6), (20, -16)], 1.5, L["lite"], 0.42, 0.0006)
        # Surco de la sonrisa, suave, y sombra bajo el pómulo.
        fold = np.array([(0.0162, 1.5000), (0.0212, 1.4935), (0.0252, 1.4850), (0.0268, 1.4765)]) * (side, 1)
        cv.paint(cv.shape(brush(spline(fold, 8), spindle(0.00040))), rgb(L["line"]), 0.38)
        cv.paint(cv.soft(cv.shape(brush(spline(fold + (side * 0.0016, 0), 8), spindle(0.0015))), 0.0009), rgb(L["shade"]), 0.28)
        cv.paint(cv.glow(side * 0.0520, 1.4850, 0.0190, 0.0125, 0.6 * side, 1.4), rgb(L["shade"]), 0.30)


LOOK = {
    "eye_z": FACE["EYE_Z"], "marks": _marks,
    "shade": "#cf9486", "blush": "#e58c82", "lite": "#fff0de", "line": "#8a4f4c", "ink": "#3b2c42",
    "cheek": (14, -44, 0.0190, 0.0110, 0.24), "bone": (17, -33, 0.0135, 0.0050, 0.50),
    "white": ("#fbf6f4", "#f3ecef", "#d6cad8", "#9c8aa6"), "corner": "#d79a94",
    "iris": [(-1.0, "#c4b6f0"), (-0.66, "#9f8fdc"), (-0.30, "#7f6ec2"), (0.05, "#5f509c"), (0.40, "#443874"), (1.0, "#2c2450")], "ring": "#2a2148", "fiber": "#d9ccff",
    "nose": (0.80, 1.06, 0.95, 0.20), "ala": 0.00046,
    "fold": (4.0, 5.0, 0.52, 0.66), "lid": "#d79c96", "lower": 0.66, "lid_shadow": 5.0,
    "tips": (((29, 4.5), (35, 1.0), (40.5, -5.5), 1.7),),
    "closed": [(-30, -4.5), (-20, -8.8), (-6, -11.0), (8, -11.0), (22, -9.2), (35, -8.6)], "closed_w": 1.1, "closed_tips": (((30, -9), (36, -9.6), (41, -12.5), 1.3),),
    "brow": {"neutral": [(-30, 30), (-14, 37.5), (6, 41.5), (27, 38.5), (47, 27.5)], "effort": [(-29, 24), (-13, 31), (6, 37), (27, 36), (46, 28)], "closed": [(-30, 33), (-14, 40), (6, 43.5), (27, 40), (47, 29)],
             "half": 3.0, "hairs": 38, "long": 6.5, "wild": 0.9, "hair": 0.50, "color": "#a294ae", "light": "#c4b9d0", "fill": 0.72, "taper": 0.45},
    "mouth": {"wide": 14.0, "top": 1.9, "low": 3.9, "lift": 2.0, "color": "#c97f7e", "op": 0.66, "shine": "#f6c9bf", "gloss": 0.50, "seam": 0.48},
    "neck": ("#c98d86", "#a9707a"), "ear": ("#9a5a58", "#dc9d90", "#bb756e"),
    "hair": ("#8c7d96", "#b3a4bb", "#dfd3e3"), "roots": {"n": 330, "wisps": 60, "length": (0.007, 0.013)}, "shadow_op": 0.46,
}
HAIR_COLORS = (([(0.00, "#a097b4"), (0.08, "#bbb3cb"), (0.18, "#d5cee1"), (0.34, "#e2dced"), (0.56, "#d9d3e5"), (0.78, "#e1dbeb"), (0.92, "#e9e5f1"), (1.00, "#f3f0f8")], "#8d83a4", "#f1edf8", "#f6f2fc", "#ffffff"),
               ("#ece7f5", "#fbf9ff"), {"scalp": [(0.0, "#a89fbb"), (1.0, "#b2a9c4")], "ribbon": [(0.0, "#c2923f"), (0.5, "#f0cf80"), (1.0, "#a87a30")]})


def variants(rows):
    return [(TAG, kit.palette(rows[TAG]))]


def construct(variants, export_dir):
    return fk.construct(__import__("ilse"), variants, export_dir)


def _panel(h, sx):
    """Media melena: de la raya al recogido de la nuca, en una sola lámina de mechones; el primero sigue la línea del pelo y tapa la
    punta de la oreja. Las dos mitades se hunden y se cruzan un poco en la raya y en la nuca, así no queda hueco."""
    n, V, L = 10, Vector, cg.lerp
    end = lambda u: V((0.012 + sx * L(0.030, -0.004, u), L(0.106, 0.124, u), L(1.478, 1.524, u)))
    edge = [HAIRLINE.spot(s, sx, o, i) for s, o, i in ((0.10, 0.0014, 0.0030), (0.24, 0.0026, 0.0030), (0.42, 0.0036, 0.0036), (0.60, 0.0046, 0.0040), (0.76, 0.0056, 0.0030), (0.90, 0.0066, -0.0010))]
    root = HAIRLINE.spot(0.0, sx, 0.0, 0.0030)
    G = [[V((-sx * 0.0030, root.y, root.z))] + edge + [fk.D(sx * 92, -13, 0.0105), fk.D(sx * 107, -29, 0.0115), fk.D(sx * 132, -42, 0.0110), end(0)]]
    for k in range(1, n + 1):
        u = k / n
        top = oren_hair.over(0.0, 33 + 82 * u ** 0.92, 0.0034 + 0.0030 * u)
        top.x = -sx * 0.0030
        G.append([top, oren_hair.over(sx * L(0.50, 0.12, u), L(40, 124, u), 0.0085 + 0.004 * u), fk.D(sx * L(58, 183, u ** 1.15), L(12, 56, u ** 0.8), 0.0125 + 0.002 * u),
                  fk.D(sx * L(92, 183, u ** 1.05), L(-9, 36, u ** 0.85), 0.0145 + 0.001 * u), fk.D(sx * L(134, 182, u), L(-37, 12, u), 0.0150), end(u)])
    h.comb(G, 0.0062, steps=18, sub=4, root=0.12, end=0.10, swell=lambda k, t: 0.60 + 0.40 * math.sin(k * 2.7 + 1) ** 2)


def _chest(q):
    s, n = cg.smoothstep(1.40, 1.50, q.z), 0.4 * cg.smoothstep(1.34, 1.42, q.z)
    return {"head": s, "neck": n * (1 - s), "spine_03": (1 - s) * (1 - n)}


def build_hair():
    """(pelo, piezas del recorte del cuerpo, siluetas para la sombra)."""
    V = Vector
    h = fk.FolkHair([(0, 1.6420), (22, 1.6420), (42, 1.6270), (56, 1.6050), (68, 1.5850), (80, 1.5700), (96, 1.5560), (112, 1.5350), (134, 1.5080), (180, 1.4920)])
    for sx in (1, -1):
        _panel(h, sx)
    head = lambda q: {"head": 1.0}
    h.braid([fk.D(-120, -2, .016), fk.D(-97, 32, .0185), fk.D(-78, 60, .0185), fk.D(-20, 81, .0185), fk.D(28, 81, .0185), fk.D(78, 60, .0185), fk.D(98, 32, .0185), fk.D(120, -4, .016)], 0.0120, 32, head, tip=1.0)
    # Rodete de la nuca, del que sale la trenza larga.
    o = V((0.012, 0.128, 1.500))
    h.braid([o + V((math.cos(t) * 0.030, 0.004 + 0.010 * math.sin(t * 0.5), math.sin(t) * 0.026)) for t in np.linspace(2.4, 2.4 + 2 * math.pi * 0.96, 9)], 0.0165, 13, head, tip=0.9, center=V((0.012, 0.085, 1.500)))
    way = [(0.030, 0.126, 1.486), (0.082, 0.106, 1.446), (0.126, 0.044, 1.416), (0.124, -0.070, 1.384), (0.106, -0.134, 1.296), (0.098, -0.146, 1.180), (0.096, -0.142, 1.060), (0.092, -0.148, 0.965)]
    h.braid(way, lambda t: 0.0268 * (1 - 0.42 * t), 32, _chest)
    for k in range(7):                                                                   # penacho de la punta
        a = 2 * math.pi * k / 7
        d = V((math.cos(a) * 0.010, math.sin(a) * 0.007, 0))
        h.rope([V((0.092, -0.148, 0.950)) + d * 0.6, V((0.094, -0.151, 0.920)) + d * 1.3, V((0.091 + 0.004 * math.sin(k * 2.1), -0.149, 0.885)) + d * 1.0, V((0.088, -0.146, 0.852 + 0.010 * math.sin(k * 1.7)))],
               lambda t: 0.0074 * (1 - t) ** 0.7 + 0.0004, lambda q: {"spine_03": 1.0}, sides=5, samples=8)
    return h.done(), [OUTFIT.moon_pin()], []
