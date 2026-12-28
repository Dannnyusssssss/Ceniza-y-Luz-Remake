"""Mara, la tejedora (SK_Mara): mujer adulta de cara ancha y cálida, pómulos altos, nariz ancha, labios llenos y cejas espesas.

Pelo muy rizado en un recogido alto con dos agujas de tejer y una cinta de telar en la frente. La ropa está en `mara_outfit.py`. Los
colores de piel, pelo e iris parten de su fila de Data/Npcs.csv. La altura en el juego es la de HeightScale.
"""

import math

import numpy as np
from mathutils import Vector

import cage as cg
import common as c
import folk_face as ff
import folk_kit as fk
import mara_outfit as OUTFIT
import npc_kit as kit
from paint import rgb

TAG, MESH_NAME, HEAD_SCALE, PAINTED = "Mara", "SK_Mara", 0.985, True
KEEP = {"hands": 0.24, "boots": 0.40}

HEAD = {
    # Perfil: frente redonda, nariz de puente bajo y labios que sobresalen.
    "FRONT": [(1.4300, -0.0626), (1.4330, -0.0684), (1.4375, -0.0722), (1.4440, -0.0750), (1.4520, -0.0768), (1.4610, -0.0788), (1.4710, -0.0808), (1.4820, -0.0822), (1.4950, -0.0828), (1.5100, -0.0824),
              (1.5250, -0.0818), (1.5400, -0.0828), (1.5580, -0.0860), (1.5760, -0.0884), (1.5950, -0.0878), (1.6200, -0.0828), (1.6430, -0.0720), (1.6620, -0.0566), (1.6770, -0.0376), (1.6870, -0.0172),
              (1.6920, 0.0010), (1.6935, 0.0190)],
    "SQUARE": [(1.4300, 2.10), (1.4480, 2.30), (1.4600, 2.50), (1.4720, 2.70), (1.4850, 2.90), (1.4980, 3.05), (1.5130, 3.15), (1.5300, 3.20), (1.5500, 3.05), (1.5750, 2.75), (1.6100, 2.45), (1.6500, 2.20), (1.6935, 2.00)],
    "JAW": [(0.0000, -0.0626, 1.4300), (0.0083, -0.0620, 1.4303), (0.0166, -0.0594, 1.4318), (0.0253, -0.0546, 1.4346), (0.0344, -0.0474, 1.4390), (0.0434, -0.0378, 1.4446), (0.0517, -0.0264, 1.4514),
            (0.0585, -0.0144, 1.4592), (0.0637, -0.0026, 1.4674), (0.0677, 0.0082, 1.4760), (0.0706, 0.0164, 1.4850), (0.0722, 0.0200, 1.4910)],
    "WIDTH_UP": [(1.5010, 0.0764), (1.5120, 0.0807), (1.5250, 0.0838), (1.5400, 0.0850), (1.5600, 0.0859), (1.5800, 0.0865), (1.5980, 0.0859), (1.6200, 0.0841), (1.6430, 0.0770), (1.6620, 0.0664), (1.6770, 0.0508),
                 (1.6870, 0.0330), (1.6920, 0.0160), (1.6935, 0.0010)],
    "RELIEF": [
        (0.0445, 1.5340, 0.0260, 0.0180, 0.0150, -0.0044),   # cuencas
        (0.0560, 1.5100, 0.0190, 0.0125, 0.0160, 0.0066),    # pómulos altos y llenos
        (0.0470, 1.4760, 0.0180, 0.0120, 0.0140, -0.0012),   # bajo el pómulo
        (0.0760, 1.5450, 0.0120, 0.0230, 0.0190, -0.0014),   # sien
        (0.0000, 1.5200, 0.0080, 0.0200, 0.0150, 0.0040),    # puente bajo y ancho
        (0.0000, 1.5000, 0.0105, 0.0100, 0.0056, 0.0104),    # punta redonda
        (0.0132, 1.4972, 0.0062, 0.0062, 0.0040, 0.0062),    # aletas anchas
        (0.0000, 1.4705, 0.0230, 0.0110, 0.0110, 0.0026),    # volumen de la boca
        (0.0000, 1.4752, 0.0125, 0.0034, 0.0028, 0.0026),    # labio de arriba
        (0.0000, 1.4712, 0.0155, 0.0013, 0.0013, -0.0014),   # línea de la boca
        (0.0000, 1.4660, 0.0120, 0.0036, 0.0036, 0.0036),    # labio de abajo, lleno
        (0.0000, 1.4570, 0.0150, 0.0045, 0.0050, -0.0024),   # surco bajo el labio
        (0.0000, 1.4400, 0.0160, 0.0095, 0.0080, 0.0026),    # mentón
    ],
    "EAR_ORIGIN": Vector((0.0814, 0.0245, 1.5190)), "EAR_SIZE": 0.0094, "EAR_OPEN": 20.0,
    "FRONT_PHI": [0, 3, 6, 9, 12, 15, 18, 21, 24, 27, 31, 35, 40, 45, 50, 55, 60, 66, 72, 79, 87.5],
    "BACK_ANG": [90, 97, 106, 118, 134, 156, 180],
    "ROW_STEP": 0.0057,
}
FACE = {**ff.eye("alba", 0.87, 0.655, tilt=0.055, thick=0.50), "EYE_X": 0.0430, "EYE_Z": 1.5320, "MOUTH_Z": 1.4702, "NOSE_Z": 1.4990, "IRIS_R": 17.8}
HAIRLINE = ff.Hairline([(0.0, 1.6190), (0.014, 1.6200), (0.029, 1.6165), (0.043, 1.6080), (0.0560, 1.5955), (0.0650, 1.5790), (0.0692, 1.5610), (0.0720, 1.5460), (0.0755, 1.5360), (0.0800, 1.5290)], [92, 84, 74, 62, 44, 26, 12, 4, -20, -50])


def _marks(cv, L, expr):
    """Luz del pómulo y del arco de la ceja, y dos lunares pequeños."""
    for side in (1, -1):
        cv.paint(cv.glow(side * 0.0400, 1.5075, 0.0200, 0.0085, 0.25 * side, 1.4), rgb("#e2a67c"), 0.55)
        cv.paint(cv.glow(side * 0.0480, 1.4800, 0.0200, 0.0110, 0.6 * side, 1.4), rgb(L["shade"]), 0.14)
        fold = np.array([(0.0205, 1.4975), (0.0245, 1.4915), (0.0268, 1.4850)]) * (side, 1)
        cv.paint(cv.shape(ff.brush(ff.spline(fold, 8), ff.spindle(0.00034))), rgb(L["line"]), 0.34)
    for side in (1, -1):
        ff.crease(cv, side, [(-22, -20), (-8, -25), (8, -26), (22, -21)], 0.42, L["line"], 0.40)
    for x, z, r in ((0.0285, 1.5030, 0.00080), (-0.0345, 1.4715, 0.00062)):
        cv.paint(cv.soft(cv.ellipse(x, z, r, r), 0.00014), rgb("#4a2418"), 0.85)


LOOK = {
    "eye_z": FACE["EYE_Z"], "marks": _marks,
    "shade": "#9c5f48", "blush": "#d06850", "lite": "#efbd94", "line": "#582a22", "ink": "#24120f",
    "cheek": (12, -44, 0.0200, 0.0110, 0.40), "bone": (17, -32, 0.0140, 0.0052, 0.62),
    "white": ("#fbf4ec", "#f1e6de", "#d2bfb6", "#94786e"), "corner": "#b06c5a",
    "iris": [(-1.0, "#d99a54"), (-0.66, "#b57638"), (-0.30, "#8c5426"), (0.05, "#66391a"), (0.40, "#45240f"), (1.0, "#2b1509")], "ring": "#241006", "fiber": "#f2bd7a",
    "nose": (1.34, 1.06, 0.66, 0.24), "ala": 0.00056,
    "fold": (5.4, 4.0, 0.40, 0.66), "lid": "#8f5340", "lower": 0.80, "lid_shadow": 4.4,
    "tips": (((37, 0.5), (45, 1.0), (51.5, 6.5), 2.3), ((31, 5.6), (38, 8.0), (43.5, 13.5), 1.7)),
    "closed": [(-32, -9), (-20, -14), (-6, -16.4), (9, -16), (24, -12.0), (37, -4.0)], "closed_w": 2.1, "closed_tips": (((32, -7.5), (40, -6.5), (47, -1.0), 2.0), ((25, -11), (32, -13), (38, -10), 1.5)),
    "brow": {"neutral": [(-29, 31.5), (-13, 38), (7, 42), (28, 40.5), (49, 30.5)], "effort": [(-28, 21), (-12, 29), (7, 37), (28, 39.5), (48, 33)], "closed": [(-29, 32), (-13, 39.5), (7, 44.5), (28, 44), (49, 35)],
             "half": 4.4, "hairs": 46, "long": 8.0, "wild": 1.2, "hair": 0.66, "color": "#2e1a16", "light": "#4f3026", "fill": 0.92, "taper": 0.46, "start": 0.70},
    "mouth": {"wide": 19.5, "top": 4.6, "low": 6.4, "lift": 3.0, "color": "#a34a48", "op": 0.84, "shine": "#e79a86", "gloss": 0.62, "seam": 0.58},
    "neck": ("#8a4f3c", "#643428"), "ear": ("#5e2f24", "#b9785a", "#8f5140"),
    "hair": ("#2a1815", "#4a2e27", "#7a5243"), "roots": {"n": 420, "wisps": 70, "length": (0.006, 0.011), "deep": 0.016}, "shadow_op": 0.60,
}
HAIR_COLORS = (([(0.00, "#201210"), (0.10, "#2e1c19"), (0.24, "#3e2722"), (0.42, "#472e27"), (0.62, "#3f2823"), (0.80, "#4c322b"), (0.92, "#5c3f35"), (1.00, "#6e4d40")], "#170c0b", "#7d5849", "#8a6252", "#b38a74"),
               ("#80594a", "#b08a75"), {"scalp": [(0.0, "#35221d"), (1.0, "#3f2822")], "ribbon": [(0.0, "#261613"), (1.0, "#2e1b17")]})
BUN = Vector((0, 0.080, 1.725))


def variants(rows):
    return [(TAG, kit.palette(rows[TAG]))]


def construct(variants, export_dir):
    return fk.construct(__import__("mara"), variants, export_dir)


def _gathered(h):
    """Pelo estirado hacia el recogido: una lámina cerrada de mechones que nace en la línea del pelo y sube por debajo de la cinta."""
    A = [0, 9, 18, 27, 37, 47, 57, 67, 78, 90, 104, 118, 134, 152]
    ring = [(a, 1) for a in A] + [(180, 1)] + [(a, -1) for a in A[:0:-1]]
    V, G = Vector, []
    for k, (a, sx) in enumerate(ring):
        if a <= 78:
            s = float(np.interp(a, [0, 9, 18, 27, 37, 47, 57, 67, 78], [0.0, 0.12, 0.24, 0.36, 0.48, 0.60, 0.72, 0.84, 0.96]))
            root = HAIRLINE.spot(s, sx, -0.0004, 0.0036)
        else:
            root = fk.D(sx * a, 2.2 * math.sin(k * 2.6) * (a > 100) + float(np.interp(a, [78, 90, 104, 118, 134, 152, 180], [-15, -11, -19, -31, -36, -38, -39])), 0.0004)
        lo = math.degrees(math.asin(max(-1, min(1, (root - V((0, 0.02, 1.565))).normalized().z))))
        mid = cg.lerp(lo, 74, 0.42)
        G.append([root, fk.D(sx * a, cg.lerp(lo, mid, 0.5), 0.0060), fk.D(sx * a, mid, 0.0090), fk.D(sx * cg.lerp(a, 180, 0.25), cg.lerp(mid, 74, 0.55), 0.0130),
                  BUN + V((math.sin(math.radians(a)) * sx * 0.070, -math.cos(math.radians(a)) * 0.060, -0.055))])
    h.comb(G, 0.0055, steps=12, sub=4, root=0.12, closed=True, swell=lambda k, t: 0.55 + 0.45 * math.sin(k * 2.3) ** 2)


def _curl(h, o, n, r, turn, tone):
    """Rizo del recogido: caracola corta que mira hacia fuera."""
    x = n.orthogonal().normalized()
    y = n.cross(x)
    way = [o + (x * math.cos(turn + t * 7.2) + y * math.sin(turn + t * 7.2)) * r * (1 - .90 * t) + n * (.024 * t) for t in np.linspace(0, 1, 8)]
    h.rope(way, lambda t: .0160 * (1 - .50 * t) * min(1.0, 0.45 + 4 * t), lambda q: {"head": 1.0}, sides=5, samples=11, tone=tone)


def build_hair():
    """(pelo, piezas del recorte del cuerpo, siluetas para la sombra)."""
    V, rng = Vector, np.random.default_rng(9)
    h = fk.FolkHair([(0, 1.6300), (20, 1.6300), (36, 1.6200), (50, 1.6030), (62, 1.5830), (74, 1.5640), (86, 1.5560), (100, 1.5520), (118, 1.5300), (140, 1.5140), (180, 1.5080)])
    _gathered(h)
    _core(h)
    n = 48
    for k in range(n):
        y = 1 - 2 * (k + .5) / n
        if y < -0.80:
            continue
        r, a = math.sqrt(1 - y * y), k * 2.39996
        e = V((math.cos(a) * r, math.sin(a) * r, y))
        _curl(h, BUN + V((e.x * .108, e.y * .097, e.z * .085)), e, .036 + .009 * rng.random(), rng.uniform(0, 6.28), .90 + .10 * (k % 3) / 2)
    # Rizos sueltos de la sien: nacen bajo la lámina peinada y caen en tirabuzón.
    for sx in (1, -1):
        for s, ln, turns, R, ph in ((0.80, 0.082, 14.0, .0095, 0.0), (0.93, 0.062, 11.5, .0085, 2.0)):
            root, d = HAIRLINE.spot(s - 0.10, sx, -0.0010, 0.0050), V((sx * 0.07, 0.03, -1)).normalized()
            x = d.orthogonal().normalized()
            y = d.cross(x)
            top = HAIRLINE.spot(s, sx, 0.0095, 0.002)
            way = [root] + [top + d * (ln * t) + (x * math.cos(ph + t * turns) + y * math.sin(ph + t * turns)) * R * min(1.0, 2.6 * t) for t in np.linspace(0, 1, 18)]
            h.rope(way, lambda t: .0046 * min(1.0, 0.25 + 6 * t) * (1 - .62 * t ** 1.6), lambda q: {"head": 1.0}, sides=5, samples=34)
    # Pelusa de la nuca: raíces finas que bajan de la lámina.
    for k in range(17):
        a = 122 + 116 * k / 16
        e = -35 - 3 * math.cos(math.radians(a - 180) * 1.5)
        h.rope([fk.D(a, e + 6, .0020), fk.D(a + 1, e - 1, .0008), fk.D(a + 3 * math.sin(k * 2.2), e - 7 - 2.5 * math.sin(k * 1.7), .0002)], lambda t: .0038 * (1 - t) ** 0.8, lambda q: {"head": 1.0}, sides=4, samples=5, flat=0.30, quiet=True)
    return h.done(), [OUTFIT.band(), OUTFIT.needles(BUN)], []


def _core(h):
    """Fondo del recogido: entre dos rizos se ve pelo."""
    b, w, n, m = h.b, {"head": 1.0}, 7, 16
    uvq = [fk.hp.swatch_uv("scalp", 0.5, 0.5)]
    P = [[b.vert(BUN + Vector((math.cos(2 * math.pi * j / m) * math.cos(e) * .116, math.sin(2 * math.pi * j / m) * math.cos(e) * .104, math.sin(e) * .092)), w) for j in range(m)] for e in (math.pi * (i / n - 0.5) for i in range(1, n))]
    lo, hi = (b.vert(BUN + Vector((0, 0, s * .086)), w) for s in (-1, 1))
    for r0, r1 in zip(P, P[1:]):
        for j in range(m):
            b.face((r0[j], r0[(j + 1) % m], r1[(j + 1) % m], r1[j]), c.HAIR, 0.60, uvs=uvq * 4)
    for j in range(m):
        b.face((lo, P[0][(j + 1) % m], P[0][j]), c.HAIR, 0.60, uvs=uvq * 3)
        b.face((P[-1][j], P[-1][(j + 1) % m], hi), c.HAIR, 0.60, uvs=uvq * 3)
