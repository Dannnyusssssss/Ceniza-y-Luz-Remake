"""Oren, el mercader de Lumbre (SK_Oren): adulto, amable y corpulento.

Diseño propio, hecho con las herramientas de los gemelos (cabeza por curvas, mechones, costura y pintura) pero con sus medidas, su
cara y su ropa: `oren_face.py`, `oren_hair.py`, `oren_outfit.py` y `oren_cloth_paint.py`. Esqueleto común de 79 huesos, idéntico al
de Alba y Ciro. Los colores de piel, pelo e iris salen de su fila en Data/Npcs.csv; el resto de la paleta pintada parte de ella.
Texturas: T_Oren_Face (atlas de expresiones), T_Oren_Body y T_Oren_Hair. La altura en el juego es la de HeightScale.
"""

import os

import bmesh
import bpy

import alba
import alba_face
import alba_head
import ciro
import common as c
import npc_kit as kit
import oren_cloth_paint
import oren_face
import oren_hair
import oren_outfit

TAG = "Oren"
MESH_NAME = "SK_Oren"
HEAD_SCALE = 0.955         # cabeza algo más pequeña que la de los gemelos: proporción de adulto
PAINTED = True
# Parte de los triángulos que conserva cada pieza al acabar (las que no están, enteras).
KEEP = {"body": 0.36, "hands": 0.50}


def variants(rows):
    if "Oren" not in rows:
        raise RuntimeError("Oren no está en Data/Npcs.csv")
    return [("Oren", kit.palette(rows["Oren"]))]


def _reduce(obj, ratio):
    mod = obj.modifiers.new("reduce", "DECIMATE")
    mod.ratio = ratio
    mod.use_collapse_triangulate = True
    c.apply_modifier(obj, mod.name)


def construct(variants, export_dir):
    """Malla con el esqueleto común y sus tres texturas."""
    palette = variants[0][1]
    path = lambda name: os.path.join(export_dir, f"{name}.png")
    names = kit.texture_names(__import__("oren"), variants)
    p = oren_outfit.params()
    with oren_face.in_use(), oren_cloth_paint.in_use():
        body = oren_outfit.base_body(p)
        oren_outfit.dress_body(body, p)
        clothes = oren_outfit.pieces(p, body)
        head = alba_head.build()
        hair, fringe = oren_hair.build()
        face = alba_face.draw_atlas(path(names[0]), names[0], palette, alba_head.facing_table(), alba_face.fringe_shadow(fringe), cell=oren_face.cell)
    images = {"Face": face, "Body": oren_cloth_paint.paint_texture(path(names[1]), names[1], palette[c.SKIN]), "Hair": oren_hair.paint_texture(path(names[2]), names[2])}
    size = kit._scale_about(kit.NECK_PIVOT, HEAD_SCALE)
    for obj in (head, hair):
        obj.data.transform(size)
    parts = [body, head, hair, *clothes]
    for obj in parts:
        ciro._tidy(obj)
        if obj.name.split(".")[0] in KEEP:
            _reduce(obj, KEEP[obj.name.split(".")[0]])
        print("INFO", obj.name, c.triangle_count(obj))
    slots = {id(hair): 1, id(head): 2}
    layout, grip, rp = kit.twin_rig()
    out = alba.finish(MESH_NAME, parts, lambda obj, _poly: slots.get(id(obj), 0), rp, grip, layout, (images["Body"], images["Hair"], face), [path(n) for n in names])
    out.update(faces=[face], images=images, materials=[m for m in out["mesh"].data.materials])
    return out
