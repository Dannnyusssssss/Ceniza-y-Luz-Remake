"""Vistas previas de los modelos de escenario: una lámina por pieza, con varios ángulos en fila y una figura de 170 cm.

El color es orientativo (los materiales de verdad se hacen en Unreal con el mismo contrato de color de vértice).
"""

import math
import os

import bpy
import numpy as np

import common as c
import nature as nat
import village_preview as vp

RAMPS = {**vp.RAMPS, "Crystal": ("#3f7fb8", "#6fc3df", "#d3f5f4"), "Water": ("#2f6f8a", "#2f6f8a", "#2f6f8a"),
         "Mushroom": ("#efe0c2", "#d98a5a", "#b8452f"), "Bark": ("#80583f", "#80583f", "#80583f")}
MOSS = ("#5d7a35", "#7f9a45", "#a3b356")
SLOTS = vp.SLOTS + ("Crystal", "Water", "Mushroom", "Bark")
SUN = vp.SUN


def paint(obj, tree=False):
    """Color final por esquina y normal propia, como atributos de vista previa. `tree` = contrato del árbol (tono en G)."""
    me = obj.data
    data = nat.arrays(obj)
    r, g, b, moss = data["col"][:, 0], data["col"][:, 1], data["col"][:, 2], 1 - data["col"][:, 3]
    slots = [m.name.split(".")[0] for m in me.materials]
    slot_of = np.repeat([slots[p.material_index] for p in me.polygons], 3)
    out = np.ones((len(r), 4))
    for slot in set(slots):
        i = slot_of == slot
        if slot == "Petals":
            tint = np.where(r[i][:, None] > 0.98, np.array(c.hex_to_linear("#eebb3a")), vp.ramp(vp.PETALS, r[i]))
        elif slot == "Glow":
            tint = np.tile(np.array(c.hex_to_linear("#ffc65a")) * 1.25, (i.sum(), 1))
        elif slot == "Leaves" and tree:
            tint = vp.ramp(("#7d9a3a", "#95a842", "#b9b84a"), g[i])
        else:
            tint = vp.ramp(RAMPS[slot], r[i])
        if slot == "Stone":
            tint = tint * (1 - moss[i][:, None]) + vp.ramp(MOSS, r[i]) * moss[i][:, None]
        if slot not in ("Leaves", "Petals", "Glow", "Bark", "Mushroom", "Water"):
            tint = tint * (1 + 0.45 * g[i][:, None])
        out[i, :3] = tint * (0.12 + 0.88 * b[i][:, None])
    for name in ("Preview", "PreviewN"):
        old = me.attributes.get(name)
        if old:
            me.attributes.remove(old)
    me.attributes.new("Preview", "FLOAT_COLOR", "CORNER").data.foreach_set("color", out.ravel())
    me.attributes.new("PreviewN", "FLOAT_VECTOR", "CORNER").data.foreach_set("vector", data["no"].ravel())


def materials():
    for mat in bpy.data.materials:
        slot = mat.name.split(".")[0]
        if slot in SLOTS:
            nat.banded(mat, lit=slot not in ("Glow", "Water"))
            mat.use_backface_culling = slot not in ("Leaves", "Petals", "Bark")


def join(paths, out):
    """Pega varias imágenes del mismo tamaño en fila."""
    rows = []
    for p in paths:
        img = bpy.data.images.load(p)
        w, h = img.size
        rows.append(np.array(img.pixels[:], dtype=np.float32).reshape(h, w, 4))
        bpy.data.images.remove(img)
        os.remove(p)
    sheet = np.concatenate(rows, axis=1)
    img = bpy.data.images.new("sheet", sheet.shape[1], sheet.shape[0], alpha=False)
    img.pixels.foreach_set(sheet.ravel())
    img.filepath_raw, img.file_format = out, "PNG"
    img.save()
    bpy.data.images.remove(img)
    return out


def sheets(out_dir, objs, table, tree=False):
    """`table` = [{name, items: [(malla, posición, giro en grados, escala)], figure, cams: [(rumbo, altura, zoom)], size, lens, aim}]."""
    nat.SUN = SUN
    only = [n for n in os.environ.get("CENIZA_SHEETS", "").split(",") if n]
    for o in objs.values():
        paint(o, tree)
        o.hide_render = True
    materials()
    vp.ground()
    paths = []
    for row in table:
        if only and row["name"] not in only:
            continue
        before = set(bpy.data.objects)
        lo, hi = np.full(3, 1e9), np.full(3, -1e9)
        for name, loc, yaw, scale in row["items"]:
            o = nat._instance(objs[name], loc, math.radians(yaw), scale)
            box = np.array([o.matrix_basis @ __import__("mathutils").Vector(v) for v in o.bound_box])
            lo, hi = np.minimum(lo, box.min(axis=0)), np.maximum(hi, box.max(axis=0))
        if row.get("figure"):
            nat._figure(row["figure"])
            lo, hi = np.minimum(lo, np.array(row["figure"]) - (20, 20, 0)), np.maximum(hi, np.array(row["figure"]) + (20, 20, 170))
        lo[2] = max(lo[2], 0.0)
        mid, size = (lo + hi) / 2, row.get("size", (640, 640))
        reach = float(np.linalg.norm(hi - lo)) / 2
        cells = []
        for i, (az, el, zoom) in enumerate(row["cams"]):
            a, e = math.radians(az), math.radians(el)
            lens = row.get("lens", 40)
            dist = reach / math.tan(math.atan(18.0 / lens)) * 1.05 / zoom
            aim = mid + np.array(row.get("aim", (0, 0, 0)))
            eye = aim + np.array([math.cos(a) * math.cos(e), math.sin(a) * math.cos(e), math.sin(e)]) * dist
            eye[2] = max(eye[2], 20.0)
            cells.append(nat._photo(os.path.join(out_dir, f"_{row['name']}{i}.png"), tuple(eye), tuple(aim), lens, size=size))
        paths.append(join(cells, os.path.join(out_dir, row["name"] + ".png")))
        for o in set(bpy.data.objects) - before:
            if o.name.startswith(("pv_inst", "Sphere")):
                bpy.data.objects.remove(o)
    return paths
