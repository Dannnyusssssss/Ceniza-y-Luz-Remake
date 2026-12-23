"""Oren, el mercader de Lumbre (SK_Oren): adulto, amable y algo corpulento.

Diseño propio: camisa de manga larga remangada, delantal de lona hasta la rodilla con ribete, bolsillo y tirantes al
cuello, pañuelo anudado delante, lazo del delantal a la espalda, una bolsa de cuero en la cadera derecha y un
monedero de cordón a la izquierda. Pelo corto peinado hacia atrás con patillas, bigote y perilla pintados en la cara.
Mismo esqueleto que los gemelos (las articulaciones no cambian; solo el volumen del tronco y los brazos), así que usa
sus clips. Los colores salen de su fila en Data/Npcs.csv; el cuerpo y el pelo llevan textura pintada (T_Oren_Body,
T_Oren_Hair) y la cara su atlas (T_Oren_Face). La altura en el juego es la de HeightScale.
"""

import math

import bmesh
import numpy as np
from mathutils import Vector

import body as bd
import cage as cg
import common as c
import facepaint
import hair as hr
import npc_kit as kit
from shapes import ellipsoid

TAG = "Oren"
MESH_NAME = "SK_Oren"
HEAD_SCALE = 0.94
PAINTED = True
FACE_STYLE = {
    "eye_x": 0.0360, "eye_z": 1.530, "hw": 0.0172, "hu": 0.0122, "hl": 0.0102,
    "iris": (0.0108, 0.0124), "pupil": (0.0044, 0.0060), "brow_z": 1.5625, "brow_w": 0.0190,
    "brow_th": 0.0029, "brow_arch": 0.0010, "mouth_z": 1.4790, "mouth_w": 0.0112, "lash_th": 0.0022,
    "nose_z": 1.5010, "wing": False, "blush": 0.08,
}

APRON_TOP, APRON_WAIST, APRON_HIP, APRON_BOTTOM = 1.300, 1.020, 0.860, 0.600
APRON_OFFSET = 0.013
SLEEVE_END = 0.395


def variants(rows):
    if "Oren" not in rows:
        raise RuntimeError("Oren no está en Data/Npcs.csv")
    return [("Oren", kit.palette(rows["Oren"]))]


def params():
    """Cuerpo de los gemelos con barriga y pecho algo más llenos y brazos más gruesos (articulaciones iguales)."""
    p = bd.ciro_params()
    bump = {0.850: (0.004, 0.006), 0.905: (0.006, 0.012), 0.960: (0.008, 0.018), 1.010: (0.010, 0.022),
            1.060: (0.010, 0.022), 1.110: (0.008, 0.018), 1.165: (0.006, 0.012), 1.225: (0.004, 0.006)}
    rows = []
    for z, rx, ryf, ryb, yc, e in p["torso"]:
        dx, df = bump.get(z, (0.0, 0.0))
        rows.append((z, rx + dx, ryf + df, ryb + dx * 0.5, yc, e))
    p["torso"] = rows
    p["arm"] = [(s, rf * 1.04, ri * 1.04, ro * 1.04, e) if s < 0.49 else (s, rf, ri, ro, e)
                for s, rf, ri, ro, e in p["arm"]]
    p["sleeve_end"] = SLEEVE_END
    p["bracer"] = (9.0, 9.0)  # sin brazal
    return p


def dress_body(_body_obj, _p):
    """La camisa va por dentro del pantalón: las regiones del cuerpo ya sirven."""


# ---------------------------------------------------------------------------
# Pelo
# ---------------------------------------------------------------------------

def hair(surface):
    """Corto y peinado hacia atrás con algo de volumen arriba, laterales pegados sobre las orejas, nuca corta y
    patillas (cadenas hair_side_*) que bajan hasta la mandíbula."""
    b = c.Builder()
    shells = set(hr.hair_cap(b, surface, nape_el=-38, front_el=34, side_el=-10, margin=0.0095))
    head_w = lambda t, p: {"head": 1.0}
    radial = lambda p: (p - surface.CENTER).normalized()
    # Arriba: mechones pegados al cráneo desde la línea del pelo hacia la nuca, algo levantados delante.
    for i, x0 in enumerate(np.linspace(-0.60, 0.60, 9)):
        lift = 0.012 - 0.004 * abs(x0)
        dirs = [((x0 * 0.90, -0.84, 0.52), -0.002), ((x0 * 1.00, -0.40, 0.92), lift), ((x0 * 1.05, 0.30, 0.95), lift * 0.6),
                ((x0 * 1.10, 0.85, 0.40), 0.006), ((x0 * 1.05, 0.97, 0.02), 0.003)]
        pts = [surface.along(d, m) for d, m in dirs]
        hr.lock(b, pts, [0.018, 0.024, 0.024, 0.018, 0.0], 0.009, radial, head_w, curl=0.22, steps=12,
                twist=0.12 * math.sin(i * 1.7))
    # Laterales: hacia atrás por encima de las orejas, pegados.
    for sx in (1, -1):
        for zoff in (0.20, 0.0):
            dirs = [((sx * 0.70, -0.62, 0.38 + zoff * 0.5), 0.000), ((sx * 0.96, -0.12, 0.28 + zoff), 0.006),
                    ((sx * 0.85, 0.48, 0.22 + zoff * 0.6), 0.006), ((sx * 0.50, 0.86, 0.05), 0.004)]
            pts = [surface.along(d, m) for d, m in dirs]
            hr.lock(b, pts, [0.016, 0.022, 0.020, 0.0], 0.008, radial, head_w, curl=0.15, steps=10)
    # Nuca: puntas cortas hacia abajo.
    for deg in (-50, -25, 0, 25, 50):
        a = math.radians(deg)
        root = surface.at(a, math.radians(16), -0.004)
        mid = surface.at(a, math.radians(-14), 0.006)
        tip = mid + Vector((math.sin(a) * 0.2, 0.20, -1.0)).normalized() * 0.022
        hr.lock(b, [root, mid, tip], [0.022, 0.022, 0.0], 0.008, radial, head_w, curl=0.15, steps=7)
    # Patillas cortas delante de las orejas.
    for sx, side in ((1, "l"), (-1, "r")):
        chain = [f"hair_side_{side}_01", f"hair_side_{side}_02"]
        wf = lambda t, p, chain=chain: hr.chain_weights(p.z, chain, 1.540, [1.480])
        pts = [surface.at(math.radians(108) * sx, math.radians(30), -0.004),
               surface.at(math.radians(112) * sx, math.radians(6), 0.003),
               surface.at(math.radians(114) * sx, math.radians(-14), 0.003)]
        hr.lock(b, pts, [0.011, 0.011, 0.007], 0.005, lambda p, sx=sx: Vector((sx, -0.5, 0.0)), wf,
                curl=0.20, steps=7)
    bmesh.ops.recalc_face_normals(b.bm, faces=[f for f in b.bm.faces if f not in shells])
    return b.to_object("hair")


def draw_beard(cv, colors, st):
    """Bigote que cae hacia las comisuras y perilla corta (sobre las cuatro celdas de la cara)."""
    dark = facepaint._mix(facepaint._rgb(colors[c.HAIR]), facepaint._rgb(colors[c.EYES]), 0.30)
    mz = st["mouth_z"]
    for side in (1, -1):
        curve = lambda u: mz + 0.0080 - 0.0068 * np.clip(u / 0.024, 0, 1) ** 1.5
        th = lambda u: 0.0012 + 0.0032 * np.clip(1 - u / 0.024, 0, 1) ** 0.6
        cv.fill(facepaint._stroke(cv, 0.0, 0.024, curve, th, side, 0.0), dark)
    cv.fill(facepaint._ellipse(cv, 0.0, mz - 0.0150, 0.0150, 0.0075), dark, opacity=0.95)
    cv.fill(facepaint._ellipse(cv, 0.0, mz - 0.0088, 0.0034, 0.0026), dark)


# ---------------------------------------------------------------------------
# Ropa
# ---------------------------------------------------------------------------

def _apron_half_angle(z):
    if z >= APRON_WAIST:
        return math.radians(cg.lerp(64, 34, cg.smoothstep(APRON_WAIST, APRON_TOP, z)))
    return math.radians(cg.lerp(64, 72, cg.smoothstep(APRON_WAIST, APRON_HIP, z)))


def _apron_point(p, z, u):
    if z >= APRON_HIP:
        return kit.torso_point(p, z, -math.pi / 2 + u * _apron_half_angle(z), APRON_OFFSET)
    q = kit.torso_point(p, APRON_HIP, -math.pi / 2 + u * _apron_half_angle(APRON_HIP), APRON_OFFSET)
    drop = APRON_HIP - z
    return Vector((q.x * (1 + drop * 0.25), q.y - drop * 0.13 - 0.010 * cg.smoothstep(0.0, 0.10, drop), z))


def _apron_weights(q):
    """Arriba sigue al tronco; por debajo de la cadera pasa a los muslos (cada mitad al suyo)."""
    if q.z >= 0.95:
        return bd.spine_weights(q.z)
    t = cg.smoothstep(0.95, 0.80, q.z)
    left = cg.smoothstep(-0.05, 0.05, q.x)
    return {"pelvis": 1 - t, "thigh_l": t * left, "thigh_r": t * (1 - left)}


def apron(p):
    b = c.Builder()
    cols, rows = 15, 22
    zs = [cg.lerp(APRON_TOP, APRON_BOTTOM, i / (rows - 1)) for i in range(rows)]
    us = [-1 + 2 * j / (cols - 1) for j in range(cols)]
    grid = []
    for z in zs:
        row = []
        for u in us:
            q = _apron_point(p, z, u)
            row.append(b.vert(q, _apron_weights(q)))
        grid.append(row)
    for i in range(rows - 1):
        zc = (zs[i] + zs[i + 1]) / 2
        for j in range(cols - 1):
            region, shade = c.ACCENT, 1.0
            if i == 0 or i == rows - 2 or j == 0 or j == cols - 2:
                region = c.OUTFIT_DARK  # ribete
            elif 0.77 < zc < 0.90 and 3 <= j <= cols - 5:
                shade = 0.90  # bolsillo
                if zc > 0.875:
                    region = c.OUTFIT_DARK
            b.face((grid[i][j], grid[i][j + 1], grid[i + 1][j + 1], grid[i + 1][j]), region, shade)
    kit.orient_outward(b.bm)
    obj = b.to_object("apron")
    c.subdivide(obj, 1)
    c.solidify(obj, 0.004, offset=-1.0, inner_shade=0.78)
    corners = (_apron_point(p, APRON_TOP, 1.0), _apron_point(p, APRON_TOP, -1.0))
    return obj, corners


def extras(p, corners):
    """Tirantes, lazo, pañuelo, vueltas de las mangas y bolsas."""
    b = c.Builder()
    spine = lambda t, q: bd.spine_weights(q.z)
    out = lambda q: Vector((q.x, q.y - 0.005, 0.0)).normalized()
    # Tirantes del peto: del borde de arriba al cuello, se cruzan detrás.
    for sx, corner in zip((1, -1), corners):
        pts = [corner + Vector((-0.004 * sx, 0.0, -0.010)), Vector((0.060 * sx, -0.058, 1.350)),
               Vector((0.067 * sx, -0.024, 1.386)), Vector((0.050 * sx, 0.050, 1.398)), Vector((-0.006 * sx, 0.069, 1.400))]
        hr.lock(b, pts, [0.010] * 5, 0.003, out, spine, curl=0.05, steps=12, across=4, region=c.OUTFIT_DARK)
    # Cinta del delantal a la cintura y lazo a la espalda.
    kit.torso_band(b, p, 1.000, 0.020, 0.005, c.OUTFIT_DARK, offset=0.018)
    back = kit.torso_point(p, 1.0, math.pi / 2, 0.024)
    w = bd.spine_weights(1.0)
    for sx in (1, -1):
        ellipsoid(b, back + Vector((0.027 * sx, 0.004, 0.003)), (0.026, 0.009, 0.015), c.OUTFIT_DARK, w, rings=5, segs=10)
        tail = [back + Vector((0.006 * sx, 0.004, -0.004)), back + Vector((0.018 * sx, 0.010, -0.060)),
                back + Vector((0.026 * sx, 0.014, -0.120))]
        hr.lock(b, tail, [0.010, 0.010, 0.008], 0.003, lambda q: Vector((0, 1, 0)),
                lambda t, q: {"pelvis": 1.0}, curl=0.05, steps=6, across=4, region=c.OUTFIT_DARK)
    ellipsoid(b, back + Vector((0, 0.006, 0)), (0.010, 0.009, 0.012), c.OUTFIT_DARK, w, rings=5, segs=10)
    # Pañuelo al cuello con nudo y pico delante.
    kit.torso_band(b, p, 1.385, 0.030, 0.011, c.OUTFIT_DARK, offset=0.004, count=24)
    ellipsoid(b, (0.0, -0.058, 1.372), (0.016, 0.010, 0.013), c.OUTFIT_DARK, {"spine_03": 0.6, "neck": 0.4}, rings=5, segs=10)
    hr.lock(b, [(0.0, -0.058, 1.366), (0.002, -0.061, 1.345), (0.004, -0.068, 1.318)], [0.020, 0.016, 0.0], 0.004,
            lambda q: Vector((0, -1, 0.15)), lambda t, q: {"spine_03": 1.0}, curl=0.10, steps=6, region=c.OUTFIT_DARK)
    # Vuelta de las mangas remangadas.
    for sx in (1, -1):
        kit.arm_band(b, p, sx, SLEEVE_END, 0.034, 0.010, c.OUTFIT, offset=0.003, shade=0.95)
    # Bolsa de cuero en la cadera derecha (con solapa y hebilla) y monedero a la izquierda.
    wr = {"pelvis": 0.75, "thigh_r": 0.25}
    ellipsoid(b, (-0.192, 0.005, 0.925), (0.026, 0.058, 0.052), c.BOOTS, wr, rings=6, segs=12)
    ellipsoid(b, (-0.197, 0.002, 0.957), (0.024, 0.061, 0.026), c.OUTFIT_DARK, wr, rings=5, segs=12)
    ellipsoid(b, (-0.220, -0.004, 0.948), (0.005, 0.010, 0.010), c.ACCENT, wr, rings=4, segs=8)
    purse = kit.torso_point(p, 0.945, math.radians(-30), 0.040)
    wl = {"pelvis": 0.7, "thigh_l": 0.3}
    ellipsoid(b, purse, (0.024, 0.022, 0.030), c.BOOTS, wl, rings=6, segs=10)
    ellipsoid(b, purse + Vector((0, 0, 0.026)), (0.012, 0.011, 0.007), c.ACCENT, wl, rings=4, segs=8)
    bmesh.ops.recalc_face_normals(b.bm, faces=b.bm.faces)
    return b.to_object("extras")


def pieces(p, _layout):
    apron_obj, corners = apron(p)
    return [apron_obj, extras(p, corners)]
