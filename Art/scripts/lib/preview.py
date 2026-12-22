"""Vistas previas en Eevee: sombreado por bandas y contorno de casco invertido (solo para mirar el modelo).

Nada de esto se exporta: se prepara después de guardar el .blend y exportar el FBX.
El espacio es el de exportación (cm, el modelo mira a +X).
"""

import math
import os

import bpy
from mathutils import Vector

import common as c

PREVIEW_ATTRIBUTE = "Preview"
OUTLINE_MATERIAL = "PreviewOutline"


def _mix_socket(node, name, kind="RGBA", output=False):
    sockets = node.outputs if output else node.inputs
    for sock in sockets:
        if sock.name == name and sock.type == kind:
            return sock
    raise KeyError(name)


def _toon_nodes(mat, color_socket_fn, emission=0.0):
    """Difuso -> bandas (rampa constante) x color base, emitido sin más luz (aspecto anime)."""
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    diffuse = nt.nodes.new("ShaderNodeBsdfDiffuse")
    to_rgb = nt.nodes.new("ShaderNodeShaderToRGB")
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.interpolation = "CONSTANT"
    els = ramp.color_ramp.elements
    els[0].position = 0.0
    els[0].color = (0.82, 0.66, 0.68, 1.0)
    els[1].position = 0.34
    els[1].color = (0.93, 0.83, 0.82, 1.0)
    e = els.new(0.62)
    e.color = (1.0, 1.0, 1.0, 1.0)
    mix = nt.nodes.new("ShaderNodeMix")
    mix.data_type = "RGBA"
    mix.blend_type = "MULTIPLY"
    _mix_socket(mix, "Factor", "VALUE").default_value = 1.0
    emit = nt.nodes.new("ShaderNodeEmission")
    emit.inputs["Strength"].default_value = 1.0 + emission
    nt.links.new(diffuse.outputs["BSDF"], to_rgb.inputs["Shader"])
    nt.links.new(to_rgb.outputs["Color"], ramp.inputs["Fac"])
    color_socket_fn(nt, _mix_socket(mix, "A"))
    nt.links.new(ramp.outputs["Color"], _mix_socket(mix, "B"))
    nt.links.new(_mix_socket(mix, "Result", output=True), emit.inputs["Color"])
    nt.links.new(emit.outputs["Emission"], out.inputs["Surface"])
    mat.use_backface_culling = True
    return nt


def _attribute_color(nt, socket):
    attr = nt.nodes.new("ShaderNodeAttribute")
    attr.attribute_name = PREVIEW_ATTRIBUTE
    nt.links.new(attr.outputs["Color"], socket)


def toon_vertex_material(mat, emission=0.0):
    _toon_nodes(mat, _attribute_color, emission)


def toon_painted_material(mat, image):
    """Textura pintada x tono del color de vértice (canal G: oclusión y revés de las telas)."""

    def color(nt, socket):
        uv = nt.nodes.new("ShaderNodeUVMap")
        uv.uv_map = c.UV_NAME
        tex = nt.nodes.new("ShaderNodeTexImage")
        tex.image = image
        attr = nt.nodes.new("ShaderNodeAttribute")
        attr.attribute_name = c.COLOR_ATTRIBUTE
        split = nt.nodes.new("ShaderNodeSeparateColor")
        gamma = nt.nodes.new("ShaderNodeGamma")                 # el tono está guardado en sRGB
        gamma.inputs["Gamma"].default_value = 1.0 / 2.2
        mix = nt.nodes.new("ShaderNodeMix")
        mix.data_type = "RGBA"
        mix.blend_type = "MULTIPLY"
        _mix_socket(mix, "Factor", "VALUE").default_value = 0.6
        nt.links.new(uv.outputs["UV"], tex.inputs["Vector"])
        nt.links.new(attr.outputs["Color"], gamma.inputs["Color"])
        nt.links.new(gamma.outputs["Color"], split.inputs["Color"])
        nt.links.new(tex.outputs["Color"], _mix_socket(mix, "A"))
        nt.links.new(split.outputs["Green"], _mix_socket(mix, "B"))
        nt.links.new(_mix_socket(mix, "Result", output=True), socket)

    _toon_nodes(mat, color)


def toon_face_material(mat, image, skin_hex, cells=4):
    """Cara: mezcla piel (dato) con la textura según su alfa; `mapping` elige la expresión."""

    def color(nt, socket):
        uv = nt.nodes.new("ShaderNodeUVMap")
        uv.uv_map = c.UV_NAME
        mapping = nt.nodes.new("ShaderNodeMapping")
        mapping.name = "ExpressionOffset"
        tex = nt.nodes.new("ShaderNodeTexImage")
        tex.image = image
        tex.interpolation = "Linear"
        skin = nt.nodes.new("ShaderNodeRGB")
        skin.outputs[0].default_value = (*c.hex_to_linear(skin_hex), 1.0)
        mix = nt.nodes.new("ShaderNodeMix")
        mix.data_type = "RGBA"
        nt.links.new(uv.outputs["UV"], mapping.inputs["Vector"])
        nt.links.new(mapping.outputs["Vector"], tex.inputs["Vector"])
        nt.links.new(tex.outputs["Alpha"], _mix_socket(mix, "Factor", "VALUE"))
        nt.links.new(skin.outputs[0], _mix_socket(mix, "A"))
        nt.links.new(tex.outputs["Color"], _mix_socket(mix, "B"))
        nt.links.new(_mix_socket(mix, "Result", output=True), socket)

    _toon_nodes(mat, color)


def set_expression(mat, index, cells=4):
    node = mat.node_tree.nodes.get("ExpressionOffset")
    if node:
        node.inputs["Location"].default_value[0] = index / cells


def write_preview_colors(obj, palette_hex):
    """Atributo "Preview" (color real por región x tono) para ver el modelo con los colores de los datos."""
    mesh = obj.data
    regions = c.face_values(obj, c.REGION_ATTRIBUTE)
    shades = c.face_values(obj, c.SHADE_ATTRIBUTE)
    old = mesh.color_attributes.get(PREVIEW_ATTRIBUTE)
    if old:
        mesh.color_attributes.remove(old)
    attr = mesh.color_attributes.new(PREVIEW_ATTRIBUTE, "FLOAT_COLOR", "CORNER")
    lin = [c.hex_to_linear(h) for h in palette_hex]
    values = [0.0] * (len(mesh.loops) * 4)
    for poly in mesh.polygons:
        base = lin[regions[poly.index]]
        k = shades[poly.index]
        col = (base[0] * k, base[1] * k, base[2] * k, 1.0)
        for li in poly.loop_indices:
            values[li * 4:li * 4 + 4] = col
    attr.data.foreach_set("color", values)


def add_outline(obj, thickness, color=(0.10, 0.07, 0.10)):
    mat = bpy.data.materials.get(OUTLINE_MATERIAL)
    if mat is None:
        mat = bpy.data.materials.new(OUTLINE_MATERIAL)
        nt = mat.node_tree
        nt.nodes.clear()
        out = nt.nodes.new("ShaderNodeOutputMaterial")
        emit = nt.nodes.new("ShaderNodeEmission")
        emit.inputs["Color"].default_value = (*color, 1.0)
        nt.links.new(emit.outputs["Emission"], out.inputs["Surface"])
        mat.use_backface_culling = True
    obj.data.materials.append(mat)
    mod = obj.modifiers.new("previewOutline", "SOLIDIFY")
    mod.thickness = thickness
    mod.offset = 1.0
    mod.use_flip_normals = True
    mod.use_rim = False
    mod.use_even_offset = False
    mod.material_offset = len(obj.data.materials) - 1
    mod.material_offset_rim = len(obj.data.materials) - 1
    return mod


def setup_stage(background=(0.44, 0.42, 0.44)):
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_EEVEE"
    scene.render.film_transparent = False
    scene.view_settings.view_transform = "Standard"
    scene.view_settings.look = "None"
    world = bpy.data.worlds.get("preview") or bpy.data.worlds.new("preview")
    bg = world.node_tree.nodes.get("Background")
    if bg:
        bg.inputs["Color"].default_value = (*background, 1.0)
        bg.inputs["Strength"].default_value = 1.0
    scene.world = world
    sun = bpy.data.objects.get("previewSun")
    if sun is None:
        data = bpy.data.lights.new("previewSun", "SUN")
        data.energy = 3.0
        data.color = (1.0, 0.95, 0.86)
        sun = bpy.data.objects.new("previewSun", data)
        scene.collection.objects.link(sun)
    cam = bpy.data.objects.get("previewCam")
    if cam is None:
        cam = bpy.data.objects.new("previewCam", bpy.data.cameras.new("previewCam"))
        scene.collection.objects.link(cam)
    cam.data.clip_start = 1.0
    cam.data.clip_end = 5000.0
    scene.camera = cam
    return sun, cam


def shoot(path, angle_deg, target, distance, lens=85, size=(720, 1000), elevation_deg=4.0, sun_angle=None):
    """Foto desde un ángulo alrededor del modelo (0 = de frente; 90 = desde su izquierda)."""
    scene = bpy.context.scene
    sun, cam = setup_stage()
    a = math.radians(angle_deg)
    el = math.radians(elevation_deg)
    target = Vector(target)
    cam.location = target + Vector((math.cos(a) * math.cos(el), math.sin(a) * math.cos(el), math.sin(el))) * distance
    cam.rotation_euler = (target - cam.location).to_track_quat("-Z", "Y").to_euler()
    cam.data.lens = lens
    # Luz desde delante, arriba y a la izquierda de la cámara.
    sa = a + math.radians(sun_angle if sun_angle is not None else 62)
    light_dir = Vector((math.cos(sa), math.sin(sa), 0.85)).normalized()
    sun.rotation_euler = light_dir.to_track_quat("Z", "Y").to_euler()
    scene.render.resolution_x, scene.render.resolution_y = size
    scene.render.resolution_percentage = 100
    scene.render.filepath = path
    os.makedirs(os.path.dirname(path), exist_ok=True)
    bpy.ops.render.render(write_still=True)
    return path


def compose_horizontal(paths, out_path):
    """Junta varias imágenes del mismo tamaño en una tira horizontal."""
    images = [bpy.data.images.load(p) for p in paths]
    w, h = images[0].size
    total = bpy.data.images.new("strip", w * len(images), h, alpha=False)
    pixels = [0.0] * (w * len(images) * h * 4)
    for k, img in enumerate(images):
        src = list(img.pixels)
        for y in range(h):
            row = src[y * w * 4:(y + 1) * w * 4]
            start = (y * w * len(images) + k * w) * 4
            pixels[start:start + w * 4] = row
    total.pixels.foreach_set(pixels)
    total.filepath_raw = out_path
    total.file_format = "PNG"
    total.save()
    for img in images:
        bpy.data.images.remove(img)
    for p in paths:
        os.remove(p)
    return out_path
