"""Ciro: gemelo de Alba con el mismo esqueleto (misma lista, orden y pose de referencia), pelo corto en puntas,
chaleco abierto sobre la camisa y bufanda con dos colas (huesos scarf_*).

Salida (espacio de exportación): una malla `SK_Ciro` con las ranuras Body, Hair y Face, y el esqueleto
`Armature`. HeightScale (Data/Characters.csv) lo aplica el juego como escala de la malla: aquí mide lo mismo
que Alba.
"""

import alba
import body as bd
import hair
import outfit
import outfit_ciro as oc

MESH_NAME = "SK_Ciro"
FACE_TEXTURE = "T_Ciro_Face"


def build(ctx):
    p = bd.ciro_params()
    body_obj, joints = bd.build_body(p)
    oc.mark_shirt(body_obj)

    def pieces(layout):
        return [oc.vest(body_obj), outfit.sleeves_and_trims(p, puff=False), outfit.belt(p, z=1.000, offset=0.0135),
                oc.scarf(layout)]

    return alba.assemble(ctx, MESH_NAME, FACE_TEXTURE, "Ciro", p, body_obj, joints, hair.ciro_hair, pieces)
