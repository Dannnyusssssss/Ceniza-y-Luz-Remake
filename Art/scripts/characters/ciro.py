"""Ciro: gemelo de Alba con el mismo esqueleto (misma lista, orden y pose de referencia), pelo azul corto en puntas, embozo azul,
chaleco abierto sobre la camiseta, brazales de placas, pantalón con rodilleras y botas de cuero.

Salida (espacio de exportación): una malla `SK_Ciro` con las ranuras Body, Hair y Face y sus texturas pintadas (`T_Ciro_Body`,
`T_Ciro_Hair`, `T_Ciro_Face`), y el esqueleto `Armature`. HeightScale (Data/Characters.csv) lo aplica el juego como escala de la
malla: aquí mide lo mismo que Alba.
"""

import os

import bmesh
import alba
import alba_face
import alba_head
import body as bd
import ciro_cloth_paint
import ciro_face
import ciro_hair
import ciro_hair_paint
import ciro_outfit
import skeleton as sk

MESH_NAME = "SK_Ciro"
FACE_TEXTURE, BODY_TEXTURE, HAIR_TEXTURE = "T_Ciro_Face", "T_Ciro_Body", "T_Ciro_Hair"


def _tidy(obj):
    """Quita los vértices que quedaron sin caras al recortar las piezas."""
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
    bm.to_mesh(obj.data)
    bm.free()


def build(ctx):
    p = bd.ciro_params()
    path = lambda name: os.path.join(ctx["export_dir"], f"{name}.png")
    with ciro_face.in_use(), ciro_cloth_paint.in_use():
        body_obj, joints = ciro_outfit.base_body(p)
        ciro_outfit.dress_body(body_obj, p)
        clothes = ciro_outfit.pieces(p, body_obj)
        head_obj = alba_head.build()
        hair_obj, fringe = ciro_hair.build()
        face = alba_face.draw_atlas(path(FACE_TEXTURE), FACE_TEXTURE, ctx["palette"], alba_head.facing_table(), alba_face.fringe_shadow(fringe), cell=ciro_face.cell)
    body = ciro_cloth_paint.paint_texture(path(BODY_TEXTURE), BODY_TEXTURE, ciro_face.SKIN)
    hair = ciro_hair_paint.paint_texture(path(HAIR_TEXTURE), HAIR_TEXTURE)

    for obj in (body_obj, head_obj, hair_obj, *clothes):
        _tidy(obj)
    slots = {id(hair_obj): 1, id(head_obj): 2}
    grip = alba.grip_frame(p)
    layout = sk.bone_layout(p, joints, grip)
    return alba.finish(MESH_NAME, [body_obj, head_obj, hair_obj, *clothes], lambda obj, _poly: slots.get(id(obj), 0), p, grip, layout,
                       (body, hair, face), [path(FACE_TEXTURE), path(BODY_TEXTURE), path(HAIR_TEXTURE)])
