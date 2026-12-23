"""Aldeano base de Lumbre (SK_Villager): una sola malla para todos los aldeanos con el esqueleto común.

Diseño propio y sencillo: túnica de manga corta hasta la cadera con ribete en el bajo, el cuello y las mangas,
cinturón con hebilla, vendas en las muñecas, pantalón y botas bajas; pelo redondeado con flequillo, mechones que
llegan a las orejas y una coleta corta en la nuca. Los colores no van horneados: cada aldeano es una fila de
Data/Npcs.csv con Model = Villager y el material del motor pone sus colores por región (variaciones por parámetros).
Solo el atlas de la cara depende de la fila (ojos, iris y cejas): T_Villager_Face_<Nombre>.
"""

import math

import bmesh
import numpy as np
from mathutils import Vector

import body as bd
import common as c
import hair as hr
import npc_kit as kit
from shapes import ellipsoid

TAG = "Villager"
MESH_NAME = "SK_Villager"
HEAD_SCALE = 0.97
PAINTED = False
FACE_STYLE = {
    "eye_x": 0.0372, "eye_z": 1.532, "hw": 0.0188, "hu": 0.0158, "hl": 0.0142,
    "iris": (0.0140, 0.0172), "pupil": (0.0056, 0.0080), "brow_z": 1.5715, "brow_w": 0.0185,
    "brow_th": 0.0019, "brow_arch": 0.0022, "mouth_z": 1.4785, "mouth_w": 0.0105, "lash_th": 0.0022,
    "nose_z": 1.5010, "wing": False, "blush": 0.22,
}
SLEEVE_END = 0.200
TUNIC_BOTTOM = 0.885


def variants(rows):
    out = [(n, kit.palette(r)) for n, r in rows.items() if r.get("Model") == "Villager"]
    if not out:
        raise RuntimeError("Ninguna fila de Data/Npcs.csv usa Model = Villager")
    return out


def params():
    p = bd.ciro_params()
    p["sleeve_end"] = SLEEVE_END
    p["bracer"] = (0.430, 0.492)  # vendas de la muñeca (OutfitDark)
    p["boot_top"] = 0.640
    return p


def dress_body(body_obj, _p):
    kit.recolor_torso(body_obj, TUNIC_BOTTOM, 1.0, c.OUTFIT)


def hair(surface):
    b = c.Builder()
    shells = set(hr.hair_cap(b, surface, nape_el=-40, front_el=36, side_el=-14, margin=0.0100))
    head_w = lambda t, p: {"head": 1.0}
    radial = lambda p: (p - surface.CENTER).normalized()
    # Flequillo recto que deja ver las cejas.
    for x_tip in np.linspace(-0.066, 0.066, 6):
        root = surface.along((x_tip * 4.0, -0.20, 1.0), -0.004)
        p1 = surface.along((x_tip * 9.0, -0.80, 0.55), 0.014)
        p2 = Vector((x_tip, surface.front_y(x_tip, 1.602) - 0.010, 1.602))
        tip = Vector((x_tip * 1.05, surface.front_y(x_tip, 1.584) - 0.008, 1.584))
        out = lambda p: (p - surface.CENTER).normalized() + Vector((0, -0.4, 0.1))
        hr.lock(b, [root, p1, p2, tip], [0.015, 0.020, 0.016, 0.0], 0.009, out, head_w, curl=0.25, steps=9)
    # Volumen desde la coronilla hasta la altura de las orejas (los de delante siguen a hair_side_*).
    for deg in (-135, -105, -75, -45, -15, 15, 45, 75, 105, 135):
        a = math.radians(deg)
        out_dir = Vector((math.sin(a), math.cos(a), 0.0))
        root = surface.at(a * 0.4, math.radians(78), -0.008)
        mid = surface.at(a, math.radians(40), 0.020)
        tip = surface.at(a, math.radians(-4), 0.014)
        end = tip + out_dir * 0.010 + Vector((0, 0, -0.016))
        if abs(deg) >= 105:
            side = "l" if deg > 0 else "r"
            chain = [f"hair_side_{side}_01", f"hair_side_{side}_02"]
            wf = lambda t, p, chain=chain: hr.chain_weights(p.z, chain, 1.540, [1.480])
        else:
            wf = head_w
        hr.lock(b, [root, mid, tip, end], [0.024, 0.032, 0.028, 0.0], 0.014, radial, wf, curl=0.20, steps=9)
    # Coleta corta en la nuca (cadena hair_back_c) atada con una cinta.
    for dx in (-0.012, 0.012):
        root = surface.at(math.radians(dx * 300), math.radians(-6), -0.004)
        mid = surface.at(math.radians(dx * 200), math.radians(-34), 0.012)
        tip = mid + Vector((dx, 0.028, -0.075))
        hr.lock(b, [root, mid, tip], [0.022, 0.020, 0.0], 0.012, lambda p: Vector((0, 1, 0.1)),
                lambda t, p: hr.back_weights(0.0, p.z), curl=0.20, steps=8)
    tie = surface.at(0.0, math.radians(-30), 0.020)
    ellipsoid(b, tie, (0.018, 0.012, 0.010), c.ACCENT, {"head": 1.0}, rings=4, segs=10)
    bmesh.ops.recalc_face_normals(b.bm, faces=[f for f in b.bm.faces if f not in shells])
    return b.to_object("hair")


def pieces(p, _layout):
    b = c.Builder()
    kit.torso_band(b, p, TUNIC_BOTTOM + 0.004, 0.022, 0.006, c.ACCENT, offset=0.005, count=28)
    kit.torso_band(b, p, 0.985, 0.028, 0.007, c.OUTFIT_DARK, offset=0.006, count=28)
    buckle = kit.torso_point(p, 0.985, -math.pi / 2, 0.016)
    ellipsoid(b, buckle, (0.016, 0.006, 0.013), c.ACCENT, bd.spine_weights(0.985), rings=4, segs=10)
    kit.torso_band(b, p, 1.372, 0.022, 0.007, c.ACCENT, offset=0.004, count=24)
    for sx in (1, -1):
        kit.arm_band(b, p, sx, SLEEVE_END, 0.022, 0.007, c.ACCENT, offset=0.003)
    bmesh.ops.recalc_face_normals(b.bm, faces=b.bm.faces)
    return [b.to_object("trims")]
