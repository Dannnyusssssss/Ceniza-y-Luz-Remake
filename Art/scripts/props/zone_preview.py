"""Vistas previas de la Ciénaga y la Cueva: láminas con Alba a escala, un rincón montado y los saltos de LOD con su diferencia.

El color es orientativo: los materiales de verdad se hacen en Unreal con el mismo contrato de color de vértice. Nada de esto se exporta.
"""

import math
import os

import blf
import bpy
import imbuf
import numpy as np
from mathutils import Euler, Vector

import common as c
import nature as nat
import preview as pv
import village_preview as vp

ZONES = {
    "swamp": {
        "ramps": {"Stone": ("#55665f", "#7a8b80", "#a3b09c"), "Mud": ("#2c3230", "#4a4a3c", "#6c6749"), "Bark": ("#594b3f",) * 3,
                  "Leaves": ("#2f6656", "#478262", "#7fa05e"), "Petals": ("#6a4a34", "#8a6040", "#b08a58"), "Metal": ("#4f5a4e", "#7f7a58", "#b49c6d"),
                  "Water": ("#1d4c52",) * 3, "Crystal": ("#2f8f88", "#6fdcc6", "#dcfff2"), "Glow": ("#fff0b8", "#ffc65a", "#ff8a3a"), "Grass": ("#4c7f56",) * 3},
        "moss": ("#3f6d50", "#527f56", "#74965c"), "tree": ("#2f6b5c", "#3e8068", "#7f9f58"), "ground": "#48705a",
        "sky": ("#6fa59c", "#1d434a"), "fog": "#5b8f89", "density": 0.00022, "sun": (-0.42, 0.50, 0.66), "shadow": (0.24, 0.38, 0.46), "mid": (0.62, 0.72, 0.70),
        "high": (1.10, 1.06, 0.86)},
    "cave": {
        "ramps": {"Stone": ("#3a3259", "#584d7e", "#8478a8"), "Bark": ("#3a3150",) * 3, "Leaves": ("#5a4fc0", "#4a86d8", "#8f6fe0"), "Petals": ("#8a6fe0",) * 3,
                  "Metal": ("#4a4668", "#7f76a0", "#b8a8d0"), "Water": ("#10101f",) * 3, "Crystal": ("#4a5fc8", "#8f8ff0", "#e6dcff"),
                  "Glow": ("#c49aff", "#d8b8ff", "#f4e8ff"), "Shadow": ("#0e0820", "#2a1a52", "#6a48b0"), "Mud": ("#3a3259",) * 3},
        "moss": ("#3f4f96", "#5a78c0", "#86b0dc"), "tree": ("#5a4fc0",) * 3, "ground": "#4c4070",
        "sky": ("#2a1a52", "#0b0818"), "fog": "#2c2050", "density": 0.00020, "sun": (-0.38, 0.46, 0.72), "shadow": (0.34, 0.32, 0.56), "mid": (0.68, 0.64, 0.84),
        "high": (1.08, 1.02, 1.10)}}
UNLIT = ("Glow", "Water")
TWO_SIDED = ("Leaves", "Petals", "Grass")


def paint(obj, zone):
    """Color final por esquina y normal propia, como atributos de vista previa."""
    look = ZONES[zone]
    me = obj.data
    data = nat.arrays(obj)
    r, g, b, moss = data["col"][:, 0], data["col"][:, 1], data["col"][:, 2], 1 - data["col"][:, 3]
    slots = [m.name.split(".")[0] for m in me.materials]
    slot_of = np.repeat([slots[p.material_index] for p in me.polygons], [p.loop_total for p in me.polygons])
    tree = "Bark" in slots and "Leaves" in slots
    out = np.ones((len(r), 4))
    for slot in set(slots):
        i = slot_of == slot
        if slot == "Leaves" and tree:
            tint = vp.ramp(look["tree"], g[i])
        elif slot == "Petals" and obj.name.startswith("SM_LilyPads"):
            tint = np.where(r[i][:, None] > 0.98, np.array(c.hex_to_linear("#f0cf6a")), vp.ramp(("#f4e6ee", "#e8b4cc", "#c97ba6"), r[i]))
        elif slot == "Grass":
            tint = vp.ramp((look["ground"], look["ground"], look["ramps"]["Leaves"][2]), b[i])
        else:
            tint = vp.ramp(look["ramps"][slot], r[i])
        if slot in ("Stone", "Mud"):
            tint = tint * (1 - moss[i][:, None]) + vp.ramp(look["moss"], r[i]) * moss[i][:, None]
        if slot not in ("Leaves", "Petals", "Grass", "Bark", "Water"):
            tint = tint * (1 + 0.45 * g[i][:, None])
        out[i, :3] = tint * (0.10 + 0.90 * (b[i][:, None] if slot != "Grass" else 1.0))
    for name in ("Preview", "PreviewN"):
        old = me.attributes.get(name)
        if old:
            me.attributes.remove(old)
    me.attributes.new("Preview", "FLOAT_COLOR", "CORNER").data.foreach_set("color", out.ravel())
    me.attributes.new("PreviewN", "FLOAT_VECTOR", "CORNER").data.foreach_set("vector", data["no"].ravel())


def shade(mat, zone, lit=True, flat=None, fog=1.0, own=False, dim=1.0):
    """Tres bandas de sol con sombra, luz de color de los focos y niebla por distancia. `own` = normal de la malla."""
    look = ZONES[zone]
    nt = mat.node_tree
    nt.nodes.clear()
    new, link = nt.nodes.new, nt.links.new

    def math_node(op, a, b=0.0):
        n = new("ShaderNodeMath")
        n.operation = op
        for i, v in enumerate((a, b)):
            if isinstance(v, (int, float)):
                n.inputs[i].default_value = v
            else:
                link(v, n.inputs[i])
        return n.outputs[0]

    def vec(op, a, b):
        n = new("ShaderNodeVectorMath")
        n.operation = op
        for i, v in enumerate((a, b)):
            if isinstance(v, tuple):
                n.inputs[i].default_value = v
            else:
                link(v, n.inputs[i])
        return n.outputs[0]

    if flat:
        color = new("ShaderNodeRGB")
        color.outputs[0].default_value = (*c.hex_to_linear(flat), 1)
        base = color.outputs[0]
    else:
        color = new("ShaderNodeAttribute")
        color.attribute_name = "Preview"
        base = color.outputs["Color"]
    if lit:
        diff, rgb, bw, ramp = new("ShaderNodeBsdfDiffuse"), new("ShaderNodeShaderToRGB"), new("ShaderNodeRGBToBW"), new("ShaderNodeValToRGB")
        if not flat and not own:
            nrm, turn = new("ShaderNodeAttribute"), new("ShaderNodeVectorTransform")
            nrm.attribute_name = "PreviewN"
            turn.vector_type, turn.convert_from, turn.convert_to = "NORMAL", "OBJECT", "WORLD"
            link(nrm.outputs["Vector"], turn.inputs[0])
            link(turn.outputs[0], diff.inputs["Normal"])
        diff.inputs["Color"].default_value = (1, 1, 1, 1)
        link(diff.outputs[0], rgb.inputs[0])
        link(rgb.outputs[0], bw.inputs[0])
        els = ramp.color_ramp.elements
        els[0].position, els[0].color = 0.10, (*look["shadow"], 1)
        els[1].position, els[1].color = 0.15, (*look["mid"], 1)
        for pos, col in ((0.50, look["mid"]), (0.55, look["high"])):
            els.new(pos).color = (*col, 1)
        link(bw.outputs[0], ramp.inputs[0])
        light = vec("ADD", ramp.outputs[0], vec("MULTIPLY", vec("SUBTRACT", rgb.outputs[0], bw.outputs[0]), (1.6, 1.6, 1.6)))
        base = vec("MULTIPLY", base, vec("MAXIMUM", light, (0.05, 0.05, 0.05)))
    base = vec("MULTIPLY", base, (dim,) * 3)
    if fog:
        cam, mix = new("ShaderNodeCameraData"), new("ShaderNodeMix")
        mix.data_type = "RGBA"
        seen = math_node("SUBTRACT", 1.0, math_node("EXPONENT", math_node("MULTIPLY", cam.outputs["View Distance"], -look["density"] * fog)))
        link(math_node("MULTIPLY", seen, 0.92), mix.inputs[0])
        link(base, mix.inputs[6])
        mix.inputs[7].default_value = (*c.hex_to_linear(look["fog"]), 1)
        base = mix.outputs[2]
    emit, out = new("ShaderNodeEmission"), new("ShaderNodeOutputMaterial")
    link(base, emit.inputs["Color"])
    link(emit.outputs[0], out.inputs["Surface"])


def materials(zone, fog=1.0):
    for mat in list(bpy.data.materials):
        slot = mat.name.split(".")[0]
        if slot in ZONES[zone]["ramps"]:
            shade(mat, zone, slot not in UNLIT, fog=fog)
            mat.use_backface_culling = slot not in TWO_SIDED


def stage(zone, sky=True, sun_shadow=True):
    look = ZONES[zone]
    sun, cam = pv.setup_stage()
    sun.rotation_euler = Vector(look["sun"]).to_track_quat("Z", "Y").to_euler()
    sun.data.energy, sun.data.angle, sun.data.color = math.pi, math.radians(1.0), (1, 1, 1)
    sun.data.use_shadow = sun_shadow
    cam.data.clip_start, cam.data.clip_end = 8.0, 60000.0
    nt = bpy.context.scene.world.node_tree
    bg = nt.nodes["Background"]
    if not nt.nodes.get("zpRamp"):
        path, geo = nt.nodes.new("ShaderNodeLightPath"), nt.nodes.new("ShaderNodeTexCoord")
        sep, ramp = nt.nodes.new("ShaderNodeSeparateXYZ"), nt.nodes.new("ShaderNodeValToRGB")
        ramp.name = "zpRamp"
        ramp.color_ramp.elements[1].position = 0.6
        nt.links.new(geo.outputs["Generated"], sep.inputs[0])
        nt.links.new(sep.outputs["Z"], ramp.inputs[0])
        nt.links.new(ramp.outputs[0], bg.inputs["Color"])
        nt.links.new(path.outputs["Is Camera Ray"], bg.inputs["Strength"])
    for e, h in zip(nt.nodes["zpRamp"].color_ramp.elements, look["sky"] if sky else (look["fog"],) * 2):
        e.color = (*c.hex_to_linear(h), 1)
    return cam


def photo(path, zone, eye, target, fov=50.0, size=(1600, 900), samples=32, crop=None, **kw):
    """Foto con el campo de visión horizontal `fov`. `crop` = puntos del mundo que deben caber: solo se dibuja ese recorte."""
    from bpy_extras.object_utils import world_to_camera_view

    cam = stage(zone, **kw)
    scene, r = bpy.context.scene, bpy.context.scene.render
    cam.data.sensor_fit, cam.data.angle = "HORIZONTAL", math.radians(fov)
    cam.location = eye
    cam.rotation_euler = (Vector(target) - Vector(eye)).to_track_quat("-Z", "Y").to_euler()
    r.resolution_x, r.resolution_y, r.resolution_percentage = *size, 100
    r.use_border = r.use_crop_to_border = crop is not None
    if crop is not None:
        bpy.context.view_layer.update()
        q = np.array([world_to_camera_view(scene, cam, Vector(p))[:2] for p in crop])
        pad = 6.0 / size[0]
        (r.border_min_x, r.border_min_y), (r.border_max_x, r.border_max_y) = np.clip(q.min(axis=0) - pad, 0, 1), np.clip(q.max(axis=0) + pad, 0, 1)
    scene.eevee.taa_render_samples = samples
    r.filepath, r.image_settings.file_format, r.image_settings.color_mode = path, "PNG", "RGB"
    os.makedirs(os.path.dirname(path), exist_ok=True)
    bpy.ops.render.render(write_still=True)
    r.use_border = r.use_crop_to_border = False
    return path


def read(path, remove=True):
    """PNG como matriz (alto, ancho, 3) de 0 a 255, con la primera fila arriba."""
    img = bpy.data.images.load(path)
    img.colorspace_settings.name = "Non-Color"
    w, h = img.size
    a = np.empty(w * h * 4, np.float32)
    img.pixels.foreach_get(a)
    bpy.data.images.remove(img)
    if remove:
        os.remove(path)
    return a.reshape(h, w, 4)[::-1, :, :3] * 255.0


def save(a, path, labels=()):
    """Guarda la matriz con sus rótulos: (x, y desde arriba, texto, tamaño)."""
    h, w = a.shape[:2]
    img = bpy.data.images.new("sheet", w, h, alpha=False)
    img.colorspace_settings.name = "Non-Color"
    px = np.ones((h, w, 4), np.float32)
    px[:, :, :3] = np.clip(a[::-1], 0, 255) / 255.0
    img.pixels.foreach_set(px.ravel())
    img.filepath_raw, img.file_format = path, "PNG"
    img.save()
    bpy.data.images.remove(img)
    if labels:
        buf = imbuf.load(path)
        with blf.bind_imbuf(0, buf):
            for x, y, text, size in labels:
                for dx, dy, col in ((1, -1, (0, 0, 0, 1)), (0, 0, (1, 1, 1, 1))):
                    blf.size(0, size)
                    blf.color(0, *col)
                    blf.position(0, x + dx, h - y - size + dy, 0)
                    blf.draw_buffer(0, text)
        imbuf.write(buf, filepath=path)
    return path


def put(obj, loc, yaw=0.0, scale=1.0, shadow=True):
    o = bpy.data.objects.new("pv_inst", obj.data)
    o.location, o.rotation_euler, o.scale = loc, Euler((0, 0, math.radians(yaw))), scale if isinstance(scale, tuple) else (scale,) * 3
    o.visible_shadow = shadow
    bpy.context.scene.collection.objects.link(o)
    return o


def alba(bld, repo):
    """Alba, con sus texturas, para dar la escala. Devuelve su esqueleto (se mueve con él)."""
    arm, mesh = bld.append_character(repo, "Alba")
    bld._prepare_character_preview(mesh, bld.palette_for_repo_cache["Alba"], "T_Alba_Face")
    p, _joints, grip, layout = bld.char_rig_data("Alba")
    import alba as alba_model

    bld.sk.apply_pose(arm, alba_model.relaxed_pose({"layout": layout, "grip": grip, "params": p}))
    return arm


def floor(zone, z=0.0, holes=(), half=9000.0):
    """Suelo llano con huecos rectangulares (x0, x1, y0, y1)."""
    xs = sorted({-half, half, *(v for q in holes for v in q[:2])})
    ys = sorted({-half, half, *(v for q in holes for v in q[2:])})
    co, faces = [], []
    for x0, x1 in zip(xs, xs[1:]):
        for y0, y1 in zip(ys, ys[1:]):
            mx, my = (x0 + x1) / 2, (y0 + y1) / 2
            if any(q[0] < mx < q[1] and q[2] < my < q[3] for q in holes):
                continue
            faces.append(tuple(range(len(co), len(co) + 4)))
            co += [(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)]
    me = bpy.data.meshes.new("pvGround")
    me.from_pydata(co, [], faces)
    mat = bpy.data.materials.new("pvGround")
    shade(mat, zone, flat=ZONES[zone]["ground"])
    me.materials.append(mat)
    obj = bpy.data.objects.new("pvGround", me)
    bpy.context.scene.collection.objects.link(obj)
    return obj


def clear():
    for o in list(bpy.data.objects):
        if o.name.startswith(("pv_inst", "pvGround", "pvLight")):
            bpy.data.objects.remove(o)


def lamp(loc, color, power):
    data = bpy.data.lights.new("pvLight", "POINT")
    data.color, data.energy, data.shadow_soft_size, data.use_shadow = c.hex_to_linear(color)[:3], power, 20.0, False
    o = bpy.data.objects.new("pvLight", data)
    o.location = loc
    bpy.context.scene.collection.objects.link(o)
    return o


def unlit(obj, zone, color="#b9b4a0"):
    """Copia de un relieve apagado: piedra clara, sin brillo propio."""
    o = obj.copy()
    o.data = obj.data.copy()
    mat = bpy.data.materials.new("pvUnlit")
    shade(mat, zone, flat=color, fog=0)
    o.data.materials.clear()
    o.data.materials.append(mat)
    o.hide_render = True
    return o


def borrow(repo, zone, wanted):
    """Mallas de otros .blend del proyecto para acompañar: {archivo: nombres}. Los materiales repetidos se unen a los de la escena."""
    out = {}
    for blend, names in wanted.items():
        path = os.path.join(repo, "Art", "source", blend)
        with bpy.data.libraries.load(path) as (src, dst):
            dst.objects = [n for n in names if n in src.objects]
        for o in dst.objects:
            paint(o, zone)
            out[o.name.split(".")[0]] = o
    return out


def group(objs, spec):
    """Copias de una entrada de lámina: un giro, o una lista de (malla, posición, giro) montadas en el mismo sitio."""
    name, how = spec[0], spec[1]
    if isinstance(how, list):
        return [put(objs[n], loc, yaw) for n, loc, yaw in how]
    return [put(objs[name], (0, 0, 0), how)]


def bounds(items):
    bpy.context.view_layer.update()
    p = np.array([q for o in items for q in corners(o)])
    return p.min(axis=0), p.max(axis=0)


def catalog(out, zone, objs, figure, budget, title, heading, rows, width=1900, gap=55.0, raise_by=None, tilt=(), cap=744):
    """Lámina con todas las piezas en filas, a la misma escala dentro de cada fila, con Alba en cada una.

    Cada fila = [(malla, giro o montaje, nota) o None (el sitio de Alba)]. Las piezas se miran desde +X. `raise_by` alza las que siguen bajo el suelo;
    `tilt` = grados de picado de cada fila (negativo: se mira desde abajo, sin suelo).
    """
    from bpy_extras.object_utils import world_to_camera_view

    raise_by = raise_by or {}
    materials(zone, 0)
    strips, labels, top = [], [], 44
    for n, row in enumerate(rows):
        clear()
        if n >= len(tilt) or tilt[n] >= 0:
            floor(zone)
        y, marks, tall = 0.0, [], 175.0
        for spec in row:
            if spec is None:
                figure.location, y = (0, y + 45, 0), y + 90 + gap
                marks.append((figure.location.y, "Alba"))
                continue
            items = group(objs, spec)
            lo, hi = bounds(items)
            up = raise_by.get(spec[0], 0.0)
            for o in items:
                o.location.x -= (lo[0] + hi[0]) / 2
                o.location.y += y - lo[1]
                o.location.z += up
            marks.append((y + (hi[1] - lo[1]) / 2, spec[0][3:] + (f" ({spec[2]})" if len(spec) > 2 else "")))
            y += hi[1] - lo[1] + gap
            tall = max(tall, hi[2] + up)
        span = y - gap
        fov, down = 24.0, math.radians(tilt[n] if n < len(tilt) else 9.0)
        room = tall * 1.16 + 0.10 * span + (900.0 * math.sin(-down) if down < 0 else 0.0)
        size = (width, int(np.clip(width * room / (span * 1.06), 260, cap)))
        dist = max(span * 1.06, room * width / size[1]) / 2 / math.tan(math.radians(fov / 2))
        aim = (0, span / 2, tall * 0.47)
        eye = (dist * math.cos(down), span / 2, aim[2] + dist * math.sin(down))
        a = read(photo(os.path.join(out, "_row.png"), zone, eye, aim, fov, size, 48, sun_shadow=True))
        cam = bpy.context.scene.camera
        for y, text in marks:
            p = world_to_camera_view(bpy.context.scene, cam, Vector((130, y, 0)))
            labels.append((int(p.x * width) - 4 * len(text), top + size[1] - 24, text, 14))
        strips.append(a)
        top += size[1]
    clear()
    sheet = np.concatenate([np.full((44, width, 3), 26.0), *strips])
    return save(sheet, os.path.join(out, title + ".png"), [(12, 10, heading, 22)] + labels)


def scene(out, zone, objs, items, figure, at, yaw, holes, title, views, size=(1900, 955), fog=1.0, lamps=(), sun_shadow=True, pit=None):
    """Rincón montado, visto con la cámara del juego. `views` = [(ojo, mira, campo de visión)]; `pit` = altura del fondo negro de los huecos."""
    materials(zone, fog)
    clear()
    floor(zone, 0.0, holes)
    if pit is not None:
        shade(floor(zone, pit).data.materials[0], zone, lit=False, flat="#07050f", fog=0)
    figure.location, figure.rotation_euler = (at[0], at[1], at[2]), Euler((0, 0, math.radians(yaw)))
    for n, loc, turn, scale in items:
        put(objs[n], loc, turn, scale, shadow=not n.startswith("SM_Grass"))
    for q in lamps:
        lamp(*q)
    cells = [read(photo(os.path.join(out, "_view.png"), zone, e, t, f, size, 64, sun_shadow=sun_shadow)) for e, t, f in views]
    clear()
    figure.location, figure.rotation_euler = (0, 0, 0), Euler((0, 0, 0))
    return save(np.concatenate(cells), os.path.join(out, title + ".png"))


def corners(o):
    return [o.matrix_world @ Vector(v) for v in o.bound_box]


def lod_jumps(out, zone, objs, figure, table, title, width=1900, tallest=1880):
    """Cada cambio de LOD a su distancia: antes, después y diferencia x4. Cámara del juego: 100 grados y 2560 px de ancho.

    `table` = [(malla, (metros de cada cambio), rumbo de la cámara, altura de la pieza)]. Devuelve {malla: [diferencia media dentro de la silueta]} y las láminas.
    """
    clear()
    ground = floor(zone)
    for o in (figure, *figure.children_recursive):
        o.hide_render = True
    rows, stats = [], {}
    for name, meters, yaw, high in table:
        stats[name] = []
        for i, m in enumerate(meters):
            shots = []
            for lod in (i, i + 1):
                o = put(objs[name + (f"_LOD{lod}" if lod else "")], (0, 0, high), yaw)
                bpy.context.view_layer.update()
                if lod == i:
                    box = corners(o)
                    mid = sum(box, Vector()) / 8
                ground.hide_render = high < 0 or high > 400
                shots.append(read(photo(os.path.join(out, "_jump.png"), zone, (-m * 100.0, 0, 230), tuple(mid), 100.0, (2560, 1440), 48, crop=box)))
                o.hide_render = True
                if lod == i:
                    bare = read(photo(os.path.join(out, "_jump.png"), zone, (-m * 100.0, 0, 230), tuple(mid), 100.0, (2560, 1440), 48, crop=box))
                bpy.data.objects.remove(o)
            lum = lambda a: a @ np.array([0.2126, 0.7152, 0.0722])
            gap = np.abs(lum(shots[0]) - lum(shots[1]))
            shape = np.abs(shots[0] - bare).sum(axis=2) > 6
            stats[name].append({"m": m, "mean": round(float(gap[shape].mean()), 2), "over16": round(100 * float((gap[shape] > 16).mean()), 1)})
            rows.append((name, i, m, shots, np.repeat(np.clip(gap * 4, 0, 255)[:, :, None], 3, axis=2), stats[name][-1]))
    clear()
    # Mosaico: cada fila, tantos saltos como quepan; otra lámina cuando se llena.
    pages, x, y, high = [([], [])], 10, 52, 0
    for name, i, m, shots, gap, s in rows:
        cells = [fit(a) for a in (*shots, gap)]
        text = f"{name[3:]}  LOD {i} > {i + 1} a {m} m  dif. {s['mean']}"
        w = max(sum(a.shape[1] + 4 for a in cells) + 14, 8 * len(text) + 14)
        if x + w > width:
            x, y, high = 10, y + high + 12, 0
        if y + cells[0].shape[0] + 32 > tallest:
            pages.append(([], []))
            x, y, high = 10, 52, 0
        pages[-1][1].append((x, y, text, 13))
        at = x
        for a in cells:
            pages[-1][0].append((at, y + 20, a))
            at += a.shape[1] + 4
        x += w
        high = max(high, cells[0].shape[0] + 20)
    paths = []
    for n, (canvas, labels) in enumerate(pages):
        sheet = np.full((max(y + a.shape[0] for _x, y, a in canvas) + 12, width, 3), 26.0)
        for x, y, a in canvas:
            sheet[y:y + a.shape[0], x:x + a.shape[1]] = a
        head = "Saltos de LOD a su distancia (100 grados, 2560 px): antes, después y diferencia x4. «dif.» = media en la silueta, sobre 255"
        paths.append(save(sheet, os.path.join(out, f"{title}{n + 1 if len(pages) > 1 else ''}.png"), [(10, 10, head, 18)] + labels))
    for o in (figure, *figure.children_recursive):
        o.hide_render = False
    return stats, paths


def fit(a, small=(260, 330), big=(420, 480)):
    """Recorte a un tamaño cómodo: los pequeños, al doble; los grandes, a la mitad."""
    if a.shape[1] <= small[0] and a.shape[0] <= small[1]:
        return np.repeat(np.repeat(a, 2, axis=0), 2, axis=1)
    while a.shape[1] > big[0] or a.shape[0] > big[1]:
        h, w = a.shape[0] // 2 * 2, a.shape[1] // 2 * 2
        a = (a[:h:2, :w:2] + a[1:h:2, :w:2] + a[:h:2, 1:w:2] + a[1:h:2, 1:w:2]) / 4
    return a
