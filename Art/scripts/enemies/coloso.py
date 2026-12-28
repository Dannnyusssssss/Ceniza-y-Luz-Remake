"""Coloso de Bruma: volúmenes y esqueleto. Gigante encorvado de unos 2,5 m hecho con las piedras de una ruina: máscara clara de ceño
fruncido con una esquina rota, mandíbula suelta con barba de musgo, hombreras de losas apiladas, espalda erizada de lápidas por las que sale
la bruma, el pecho partido por una brasa y dos puños enormes que casi tocan el suelo.

Medidas en el espacio de exportación: centímetros, +X adelante, +Y su izquierda, +Z arriba. Los clips están en `coloso_moves.py` y la
construcción de la malla, las texturas y los archivos en `coloso_rig.py`.
"""

import numpy as np

from stone_sculpt import Quarry, Stone, block, boulder, drum, turn, unit

NAME = "Coloso"
SLOTS = ["Body", "Glow"]
SIDES = (("l", 1), ("r", -1))
HEART = np.array([31.0, 0.0, 150.0])
HEAD = np.array([40.0, 0.0, 201.0])
SHOULDER, ELBOW, WRIST, FIST = (-2.0, 70.0, 184.0), (0.0, 93.0, 124.0), (15.0, 98.0, 68.0), (22.0, 98.0, 28.0)
HIP, KNEE, ANKLE, TOE = (-6.0, 29.0, 99.0), (3.0, 38.0, 56.0), (-5.0, 40.0, 17.0), (26.0, 41.0, 5.0)
MIST = {"l": ((-34, 34, 192), (-52, 44, 216), (-74, 50, 232)), "c": ((-44, 4, 196), (-66, 8, 222), (-94, 6, 236)), "r": ((-34, -34, 192), (-50, -46, 214), (-70, -56, 226))}


def side(p, s):
    return np.array([p[0], p[1] * s, p[2]], float)


def bones():
    """[(hueso, cabeza, cola, padre)] en cm. Los dieciséis del Coloso de siempre, y diez nuevos."""
    out = [("root", (0, 0, 0), (30, 0, 0), None), ("pelvis", (-6, 0, 99), (-4, 0, 126), "root"), ("spine", (-4, 0, 126), (8, 0, 186), "pelvis"), ("head", (28, 0, 190), (36, 0, 218), "spine"),
           ("jaw", (34, 0, 190), (52, 0, 180), "head"), ("core", tuple(HEART), tuple(HEART + (12, 0, 0)), "spine")]
    for n, s in SIDES:
        out += [(f"clavicle_{n}", side((-2, 20, 188), s), side((-2, 62, 188), s), "spine"), (f"upperarm_{n}", side(SHOULDER, s), side(ELBOW, s), f"clavicle_{n}"), (f"lowerarm_{n}", side(ELBOW, s), side(WRIST, s), f"upperarm_{n}"),
                (f"hand_{n}", side(WRIST, s), side(FIST, s), f"lowerarm_{n}"), (f"thigh_{n}", side(HIP, s), side(KNEE, s), "pelvis"), (f"calf_{n}", side(KNEE, s), side(ANKLE, s), f"thigh_{n}"),
                (f"foot_{n}", side(ANKLE, s), side(TOE, s), f"calf_{n}")]
    for n, p in MIST.items():
        out += [(f"mist_{n}_01", p[0], p[1], "spine"), (f"mist_{n}_02", p[1], p[2], f"mist_{n}_01")]
    return out


def ramp(x, a, b):
    t = min(1.0, max(0.0, (x - a) / (b - a)))
    return t * t * (3 - 2 * t)


def chain(points, names, soft=0.16):
    """Pesos a lo largo de un miembro: reparto suave alrededor de cada articulación."""
    pts = [np.asarray(p, float) for p in points]

    def weigh(q):
        w = {names[0]: 1.0}
        for joint, before, after, name in zip(pts[1:], pts, pts[2:], names[1:]):
            axis = unit(unit(joint - before) + unit(after - joint))
            reach = soft * float(np.linalg.norm(after - before))
            t = ramp(float((q - joint) @ axis), -reach, reach)
            w = {k: v * (1 - t) for k, v in w.items()}
            w[name] = w.get(name, 0) + t
        return w
    return weigh


LEAF = [[(0, -11), (0, 10)], [(0, -8), (6, -2)], [(0, -2), (6.5, 4)], [(0, 4), (4.5, 9)], [(0, -8), (-6, -2)], [(0, -2), (-6.5, 4)], [(0, 4), (-4.5, 9)]]


def build():
    q = Quarry()
    _torso(q)
    _head(q)
    for n, s in SIDES:
        _shoulder(q, n, s)
        _arm(q, n, s)
        _leg(q, n, s)
    _mist(q)
    return q


def _torso(q):
    q.strand([(-8, 0, 92), (-6, 0, 116), (0, 0, 142), (2, 0, 170), (10, 0, 194)], [(0, 20), (0.3, 24), (0.6, 36), (0.85, 34), (1, 18)], "basalt",
             lambda p: {"pelvis": 1 - ramp(p[2], 112, 140), "spine": ramp(p[2], 112, 140)}, sides=12, rows=7, squash=1.25, dense=0.5)
    # Pecho partido: dos bloques desiguales y, entre ellos, la brasa.
    for s, size, yaw, seed, tris in ((1, (32, 47, 43), 17, 3, 430), (-1, (31, 45, 45), -19, 8, 430)):
        st = block((25, 27.5 * s, 165), size, turn(yaw, -9, 3 * s), seed=seed, chips=6, hew=26, bevel=1.1, tris=tris, bone="spine",
                   notches=[((0.35, -1.0 * s, -0.25), 13.0, (0.30, -0.30 * s, -1.0), 7.0)], light=0.03, moss=0.22, layer=9.0)
        st.fissure((1.0, -0.55 * s, -0.25), (0, 1.0 * s, 0.35), 40, 0.75, seed=1, rest=1.0)
        st.fissure((1.0, -0.62 * s, 0.35), (0, 0.6 * s, 1.0), 26, 0.60, seed=2, rest=0.9)
        st.fissure((1.0, 0.5 * s, 0.45), (0, 1.0 * s, -0.8), 34, 0.5, seed=3)
        q.stone(st)
    q.stone(boulder(HEART + (-6, 0, 0), (13, 12, 25), seed=4, count=20, hew=16, bevel=0.5, tris=260, bone="core", kind="ember", slot="Glow", rest=0.65, dense=0.8))
    for i, (y, z, size, roll) in enumerate(((3, 174, (13, 9, 15), 24), (-5, 160, (11, 8, 13), -32), (6, 141, (12, 9, 14), -20), (-5, 131, (13, 12, 12), 28))):
        q.stone(block((36 - 0.5 * i, y, z), size, turn(0, 0, roll), seed=20 + i, chips=4, hew=8, bevel=0.6, tris=90, bone="spine", kind="basalt", moss=0.0))
    # Yugo de los hombros, espalda y lápidas.
    q.stone(block((10, 0, 190), (40, 84, 20), turn(0, 12, 0), seed=9, chips=5, hew=22, bevel=1.1, tris=300, bone="spine", light=-0.02, moss=0.50))
    q.stone(boulder((-20, 0, 166), (31, 47, 40), turn(0, 14, 0), seed=11, count=20, hew=26, bevel=1.3, tris=460, bone="spine", kind="slate", light=0.08, moss=0.42, layer=10.0))
    for i, (x, y, z, size, pitch, roll, kind) in enumerate(((-34, 3, 208, (13, 33, 58), -20, 4, "stone"), (-27, 33, 200, (12, 26, 46), -18, -13, "slate"), (-28, -31, 202, (12, 27, 50), -15, 15, "stone"),
                                                              (-47, 18, 180, (11, 24, 40), -34, -9, "stone"), (-47, -17, 178, (11, 25, 42), -36, 11, "slate"))):
        st = block((x, y, z), size, turn(0, pitch, roll), seed=30 + i, chips=5, chip=0.30, taper=(0.0, 0.10), hew=16, bevel=0.8, tris=210, bone="spine", kind=kind, light=0.05, moss=0.34, layer=6.0)
        if i in (0, 2):
            st.engrave(st.A[:, 0] * -1, (0, 0, 1), LEAF, scale=1.0 if i == 0 else 0.8, width=0.55, shift=(0, 3))
        q.stone(st)
    q.stone(boulder((13, 0, 196), (17, 19, 13), turn(0, 14, 0), seed=12, count=14, hew=8, bevel=0.9, tris=150, bone="spine", kind="slate", light=-0.05, moss=0.25))  # cuello
    # Vientre en hiladas y cadera.
    for i, (x, z, size, yaw) in enumerate(((13, 137, (46, 60, 15), 4), (11, 122, (44, 52, 15), -7), (9, 109, (42, 48, 12), 5))):
        q.stone(block((x - 6, 0, z), size, turn(yaw, 6 - 2 * i, 1.5 - 1.5 * i), seed=40 + i, chips=5, hew=18, bevel=0.9, tris=230, bone="spine" if i < 2 else "pelvis", kind="slate" if i == 1 else "stone", moss=0.12))
    q.stone(block((-7, 0, 94), (46, 60, 22), turn(0, 3, 0), seed=45, chips=5, hew=20, bevel=1.1, tris=260, bone="pelvis", kind="slate", light=0.06, moss=0.15))
    st = block((23, 0, 84), (11, 28, 36), turn(0, -7, 0), seed=46, chips=5, taper=(0, -0.10), hew=14, bevel=0.9, tris=220, bone="pelvis", kind="stone", light=0.06, moss=0.20)
    q.stone(st.engrave((1, 0, 0), (0, 0, 1), LEAF, scale=0.95, width=0.6, shift=(0, -1)))
    for s in (1, -1):
        q.stone(block((5, 35 * s, 90), (38, 14, 32), turn(12 * s, 0, -15 * s), seed=48 + s, chips=5, taper=(0, 0.0), hew=16, bevel=0.9, tris=200, bone="pelvis", light=0.02, moss=0.24))


def _head(q):
    h = HEAD
    tip = turn(0, 10, 0)                                       # mira un poco hacia abajo
    q.stone(boulder(h + (-13, 0, 3), (21, 23, 24), tip, seed=61, count=18, hew=18, bevel=1.0, tris=300, bone="head", kind="slate", light=0.06, moss=0.62))
    planes = [((0.93, 0.36, 0.02), 13.2), ((0.93, -0.36, 0.02), 13.2), ((0.86, 0.22, 0.45), 17.6), ((0.86, -0.22, 0.45), 17.6), ((0.88, 0.40, -0.30), 14.6), ((0.88, -0.40, -0.30), 14.6),
              ((0.25, 1.0, 0.06), 19.0), ((0.25, -1.0, 0.06), 19.0), ((0.12, 0.80, 0.62), 27.0), ((0.12, -0.80, 0.62), 23.0), ((0.1, 0.80, -0.50), 20.5), ((0.1, -0.80, -0.50), 20.5), ((0.0, 0.05, 1.0), 26.0),
              ((0.20, 0.0, -1.0), 15.5), ((-1.0, 0, 0), 9.0)]
    mask = Stone(h, planes, tip, bone="head", seed=5, bevel=1.0, hew=14, lean=4.0, detail=6, tris=900, kind="pale", moss=0.05, layer=12.0, dense=1.5,
                 notches=[((0.0, -1.0, 0.15), 8.0, (0.1, -0.25, 1.0), 16.5)], bowls=[((15.5, 8.6, 1.8), (7.4, 7.4, 4.9)), ((15.5, -8.6, 1.8), (7.4, 7.4, 4.9))])
    mask.fissure((1.0, -0.42, 0.75), (0.0, 0.5, -1.0), 15, 0.42, step=3.0, seed=5, branch=0.5)
    mask.fissure((1.0, 0.85, -0.25), (0.0, -0.6, -1.0), 13, 0.36, step=3.0, seed=6)
    for s in (1, -1):                                          # surcos de las mejillas y marca de la frente
        mask.engrave((1, 0, 0), (0, 0, 1), [[(9.0 * s, -5.5), (8.4 * s, -10.0), (6.0 * s, -15.0)], [(13.0 * s, -4.0), (12.0 * s, -9.0), (9.8 * s, -13.0)]], width=0.42)
    mask.engrave((1, 0, 0.35), (0, 0, 1), [[(0, 1), (0, 11)], [(0, 2), (3.2, 6)], [(0, 2), (-3.2, 6)], [(0, 6), (3.2, 10)], [(0, 6), (-3.2, 10)]], width=0.42, shift=(0, 3.5))
    q.stone(mask)
    w = lambda x, y, z: h + tip @ np.array([x, y, z], float)
    nose = [((0.70, 0.72, 0.0), 2.6), ((0.70, -0.72, 0.0), 2.6), ((0.96, 0.0, 0.28), 4.2), ((0.3, 0, -0.95), 8.4), ((0.2, 0, 1), 9.0), ((-1, 0, 0), 6.0), ((0, 1, 0.05), 3.3), ((0, -1, 0.05), 3.3)]
    q.stone(Stone(w(14.0, 0, -1.5), nose, tip, bone="head", seed=6, bevel=0.6, hew=6, lean=5, tris=130, kind="pale", moss=0.0, light=0.05, dense=1.5))
    for s in (1, -1):                                          # cejas: dos dinteles que caen hacia la nariz
        q.stone(block(w(13.6, 9.6 * s, 7.6), (10.5, 21, 6.6), tip @ turn(-16 * s, 6, 21 * s), seed=62 + s, chips=5, chip=0.28, hew=10, bevel=0.6, tris=190, bone="head", kind="pale", light=0.04 if s > 0 else 0.0, moss=0.06, dense=1.4))
        q.stone(boulder(w(11.0, 8.6 * s, 1.0), (4.6, 5.8, 3.1), tip @ turn(-10 * s, 0, 17 * s), seed=66 + s, count=14, hew=6, bevel=0.35, tris=110, bone="head", kind="eye", slot="Glow", aim=(1.0, 0.0, -0.05), dense=1.6, moss=0))
        q.stone(block(w(1.0, 21.5 * s, -2.0), (17, 7, 27), tip @ turn(0, 0, -5 * s), seed=70 + s, chips=5, chip=0.3, hew=10, bevel=0.7, tris=150, bone="head", kind="stone", light=0.03, moss=0.30))
    # Mandíbula: un dintel suelto con las esquinas levantadas, rescoldo al fondo de la boca y barba de musgo en mechones anchos.
    jaw = block(w(9.0, 0, -20.5), (21, 30, 11), tip @ turn(0, 4, 0), seed=74, chips=4, taper=(-0.12, -0.16), hew=14, bevel=0.8, tris=300, bone="jaw", kind="pale", light=-0.05, moss=0.10, dense=1.3)
    q.stone(jaw.engrave((1, 0, -0.1), (0, 0, 1), [[(-8, -3.0), (0, 0.5), (8, -3.0)]], width=0.42))
    q.stone(boulder(w(8.0, 0, -14.6), (6, 10, 3.2), tip, seed=75, count=12, hew=5, bevel=0.4, tris=90, bone="head", kind="ember", slot="Glow", aim=(1.0, 0, 0), rest=0.35, moss=0))
    for s, tall in ((1, 9.5), (-1, 7.5)):
        q.stone(block(w(11.5, 12.0 * s, -14.0), (14, 6.5, tall), tip @ turn(-8 * s, 2, -4 * s), seed=80 + s, chips=4, taper=(0.10, 0.10), hew=8, bevel=0.6, tris=110, bone="jaw", kind="pale", moss=0.0, light=-0.03))
    for i, (x, y, long, wide) in enumerate(((11.0, -9.5, 17, 3.0), (11.0, 9.0, 19, 3.1), (13.5, -4.0, 25, 3.3), (13.5, 4.6, 23, 3.2), (15.0, 0.3, 31, 3.1))):
        a = w(x, y, -23.5)
        q.strand([a + (-1, 0, 2), a + (1.2, 0.03 * y, -0.40 * long), a + (0.2, -0.06 * y, -long)], [(0, 1.7), (0.35, 2.1), (0.75, 1.6), (1, 0.6)], "moss", "jaw", sides=8, rows=5, squash=[(0, wide), (0.5, wide), (1, 1.6)], wave=0.10, seed=i, light=0.40 + 0.07 * i)


def _shoulder(q, n, s):
    bone, k = f"clavicle_{n}", 0 if s > 0 else 50
    lean = -13 * s
    st = block((-1, 73 * s, 199), (66, 56, 19), turn(5 * s, 3, lean), seed=101 + k, chips=6, hew=26, bevel=1.1, tris=430, bone=bone, light=0.02, moss=0.34, layer=5.5)
    st.fissure((0.7, 0.7 * s, 0.1), (0, -0.4 * s, -1), 22, 0.6, seed=9)
    q.stone(st)
    q.stone(block((-4, 70 * s, 213.5), (53, 45, 14), turn(-9 * s, 4, lean + 3 * s), seed=103 + k, chips=6, hew=22, bevel=0.9, tris=330, bone=bone, kind="slate", light=0.07, moss=0.52, layer=5.0))
    if s > 0:                                                  # a su izquierda, una losa rota con la hoja tallada; a la derecha, dos cascotes
        st = block((-8, 66, 227), (15, 34, 32), turn(14, -14, -10), seed=105, chips=6, chip=0.32, taper=(0, 0.12), hew=16, bevel=0.8, tris=260, bone=bone, light=0.05, moss=0.36)
        q.stone(st.engrave(st.A[:, 0], (0, 0, 1), LEAF, scale=0.85, width=0.55, shift=(0, 1)))
    else:
        q.stone(boulder((-6, -64, 224), (15, 14, 10), turn(20, 0, 8), seed=106, count=14, hew=12, bevel=0.8, tris=180, bone=bone, light=0.05, moss=0.45))
        q.stone(boulder((7, -78, 218), (9, 9, 7), turn(50, 0, 14), seed=107, count=12, hew=8, bevel=0.7, tris=110, bone=bone, kind="slate", light=0.1, moss=0.40))
    for i, (y, half, deep) in enumerate(((61, 11.0, 8.0), (76, 9.5, 12.0), (90, 9.0, 8.5))):               # cojines de musgo que rebosan por el filo de la losa
        q.stone(boulder((27.5 - 0.10 * (y - 60), y * s, 203.0 - 0.30 * (y - 60) - 0.35 * deep), (6.5, half, deep), turn(0, -8, lean), seed=108 + i + k, count=26, hew=0, bevel=2.2, tris=110, bone=bone, kind="moss", light=0.55, dense=0.9))


def _arm(q, n, s):
    a, e, w, f = (side(p, s) for p in (SHOULDER, ELBOW, WRIST, FIST))
    k = 0 if s > 0 else 50
    up, low, hand = f"upperarm_{n}", f"lowerarm_{n}", f"hand_{n}"
    q.strand([a + (0, -6 * s, 6), a, e, w, w + 0.4 * (f - w)], [(0, 13), (0.35, 12), (0.7, 13), (1, 14)], "basalt", chain((a, e, w, f), (up, low, hand)), sides=9, rows=8, dense=0.5)
    q.stone(drum(a, e, 20, 18, 0.02, 0.52, seed=120 + k, hew=18, bevel=1.0, tris=300, bone=up, light=0.0, moss=0.10))
    q.stone(drum(a, e, 18.5, 17.5, 0.55, 0.93, seed=121 + k, hew=14, bevel=0.9, tris=230, bone=up, kind="slate", light=0.05, moss=0.05, turned=0.4))
    q.stone(block(e + (-13, 4 * s, 2), (14, 19, 20), turn(-14 * s, 24, 0), seed=122 + k, chips=5, hew=10, bevel=0.8, tris=140, bone=low, moss=0.15))
    # Antebrazo: fuste de columna que se abre hacia el puño, con dos anillos tallados.
    st = drum(e, w, 18.5, 27, 0.07, 0.98, seed=123 + k, sides=8, hew=26, bevel=1.1, tris=480, bone=low, light=0.02, moss=0.12, layer=11.0)
    st.fissure((1.0, -0.15 * s, -0.9), (0.0, 0.25 * s, 1.0), 46, 0.95, seed=4, rest=0.0, bend=0.45)
    st.fissure((0.5, 0.95 * s, -0.7), (0.0, 0.0, 1.0), 38, 0.75, seed=5, rest=0.0, bend=0.45)
    st.fissure((1.0, 0.55 * s, -1.0), (0.2, 0.2 * s, 1.0), 24, 0.7, seed=6, rest=1.0)
    q.stone(st)
    q.stone(block(e + 0.52 * (w - e) + (-2, 23.5 * s, 0), (34, 11, 40), turn(0, -14, 6 * s), seed=124 + k, chips=6, taper=(0.10, 0.0), hew=18, bevel=0.9, tris=260, bone=low, kind="slate", light=0.10, moss=0.26, layer=6.0))
    # Puño: palma, cuatro dedos de dos falanges, pulgar y brasa entre los nudillos.
    c = w + 0.52 * (f - w)
    g = turn(0, -8, 0)
    at = lambda x, y, z: c + g @ np.array([x, y * s, z], float)
    st = block(at(-5, 1.5, 0), (37, 46, 40), g, seed=130 + k, chips=6, chip=0.22, hew=22, bevel=1.2, tris=360, bone=hand, light=0.0, moss=0.10)
    q.stone(st.fissure((0.2, 1.0 * s, 0.2), (0.3, 0, 1.0), 26, 0.9, seed=7))
    q.stone(boulder(at(12, 0, -1), (9, 21, 14), g, seed=131 + k, count=16, hew=10, bevel=0.5, tris=160, bone=hand, kind="ember", slot="Glow", aim=(1.0, 0, 0.0), rest=0.35, dense=0.7))
    for j in range(4):
        y = -17.4 + 11.6 * j
        big = 1.0 - 0.05 * abs(j - 1.4)
        q.stone(block(at(15.0, y, 13.0), (17 * big, 10.8, 17 * big), g @ turn(0, 14, 3 * (j - 1.5)), seed=132 + j + k, chips=5, chip=0.24, hew=10, bevel=0.75, tris=150, bone=hand, light=0.06, moss=0.06))
        q.stone(block(at(14.0, y * 0.97, -10.5), (16 * big, 10.4, 19 * big), g @ turn(0, -10, 2 * (j - 1.5)), seed=140 + j + k, chips=5, chip=0.24, hew=10, bevel=0.75, tris=140, bone=hand, kind="slate" if j % 2 else "stone", light=0.03, moss=0.0))
    q.stone(block(at(11, -25.5, 1.0), (27, 11.5, 13.5), g @ turn(14 * s, 16, 0), seed=150 + k, chips=5, chip=0.26, hew=10, bevel=0.8, tris=170, bone=hand, light=0.05, moss=0.0))


def _leg(q, n, s):
    h, kn, a = (side(p, s) for p in (HIP, KNEE, ANKLE))
    k = 0 if s > 0 else 50
    thigh, calf, foot = f"thigh_{n}", f"calf_{n}", f"foot_{n}"
    q.strand([h + (0, 0, 2), kn, a, a + (0, 0, -8)], [(0, 17), (0.5, 14), (1, 15)], "basalt", chain((h, kn, a, side(TOE, s)), (thigh, calf, foot)), sides=9, rows=6, dense=0.5)
    st = drum(h, kn, 25, 21, -0.04, 0.84, seed=160 + k, hew=22, bevel=1.1, tris=360, bone=thigh, moss=0.08)
    q.stone(st.fissure((1.0, 0.2 * s, 0.3), (0, -0.2 * s, -1), 26, 0.6, seed=8))
    q.stone(block(kn + (18, 0, 3), (14, 26, 24), turn(4 * s, -8, 4 * s), seed=161 + k, chips=6, chip=0.28, hew=12, bevel=0.9, tris=200, bone=calf, kind="slate", light=0.12, moss=0.20))
    q.stone(drum(kn, a, 20, 25, 0.16, 1.06, seed=162 + k, sides=8, hew=22, bevel=1.1, tris=360, bone=calf, moss=0.16, layer=9.0))
    q.stone(block((14, 41 * s, 32), (12, 27, 30), turn(6 * s, 7, 0), seed=163 + k, chips=5, taper=(0, -0.08), hew=12, bevel=0.9, tris=190, bone=calf, light=0.06, moss=0.22))
    q.stone(block((2, 41 * s, 8.6), (54, 42, 17), turn(3 * s, 0, 0), seed=164 + k, chips=5, taper=(0.22, 0.10), hew=18, bevel=1.1, tris=280, bone=foot, kind="slate", light=0.06, moss=0.46, skew=0.0))
    for j in range(3):
        q.stone(block((32 - 1.5 * abs(j - 1), (41 + 13.4 * (j - 1)) * s, 7.2), (18, 12.4, 14), turn(5 * (j - 1) * s, 0, 0), seed=165 + j + k, chips=4, taper=(0.18, 0.06), hew=9, bevel=0.8, tris=120, bone=foot, light=0.05, moss=0.22, skew=0.0))


def _mist(q):
    """Jirones que salen entre las lápidas: tres grandes con hueso propio y cuatro cortos."""
    for i, (n, p) in enumerate(MIST.items()):
        p = [np.asarray(v, float) for v in p]
        names = (f"mist_{n}_01", f"mist_{n}_02")
        start = p[0] + (12, 0, -16)
        curl = p[2] + (p[2] - p[1]) * 0.45 + (-4, 0, -9)
        weigh = chain((p[0], p[1], p[2]), names, soft=0.22)
        q.strand([start, p[0], p[1], p[2], curl, curl + (10, 2, -5)], [(0, 7), (0.25, 10.5), (0.5, 9), (0.75, 6), (0.92, 2.8), (1, 0.4)], "mist", weigh, sides=9, rows=14, squash=0.72, wave=0.10, twist=0.25, seed=70 + i)
        for j, sgn in enumerate((1, -1)):
            b = p[0] * 0.45 + p[1] * 0.55 + np.array([0, 5.0 * sgn, 0])
            tip = b + (-17 + 5 * j, 10 * sgn, 15 - 6 * j)
            q.strand([b, b + (-7, 4 * sgn, 9), tip, tip + (-7, -1 * sgn, -3)], [(0, 4.5), (0.35, 5.2), (0.75, 2.7), (1, 0.3)], "mist", weigh, sides=7, rows=7, squash=0.7, wave=0.10, twist=0.2, seed=80 + 2 * i + j)
