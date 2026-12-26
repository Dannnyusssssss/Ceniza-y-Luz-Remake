"""Vista previa del Guardián con sus texturas y un material que imita el del juego (Eevee): bandas, contorno, filo de contraluz, brillo y reflejo tallado.

Nada de esto se exporta. La receta está descrita en docs/ART.md para montar el material del motor.
"""

import math
import os

import bpy
import numpy as np
from mathutils import Vector

import common as c
import preview as pv

LOOKS = {  # sombra, medio y luz de las bandas, y color del contraluz
    "Body": ((0.30, 0.27, 0.50), (0.66, 0.62, 0.84), (1.12, 1.08, 1.14), (0.62, 0.70, 1.0)), "Petal": ((0.40, 0.42, 0.68), (0.74, 0.76, 0.96), (1.14, 1.14, 1.16), (0.72, 0.90, 1.0)),
    "Armor": ((0.50, 0.58, 0.80), (0.78, 0.86, 1.0), (1.10, 1.12, 1.14), (0.86, 0.97, 1.0))}
LOOKS["Crystal"] = LOOKS["Petal"]


def material(mat, images, slot):
    """`images` = (color, máscaras, normal)."""
    nt = mat.node_tree
    nt.nodes.clear()
    new, link = nt.nodes.new, nt.links.new

    def op(kind, a, b=0.0, c_=None):
        n = new("ShaderNodeMath")
        n.operation = kind
        for i, v in enumerate((a, b) + ((c_,) if c_ is not None else ())):
            if isinstance(v, (int, float)):
                n.inputs[i].default_value = v
            else:
                link(v, n.inputs[i])
        return n.outputs[0]

    def vec(kind, a, b):
        n = new("ShaderNodeVectorMath")
        n.operation = kind
        for i, v in enumerate((a, b)):
            if isinstance(v, tuple):
                n.inputs[i].default_value = v
            elif isinstance(v, float):
                n.inputs[i].default_value = (v,) * 3
            else:
                link(v, n.inputs[i])
        return n.outputs[0]

    def tex(image):
        n = new("ShaderNodeTexImage")
        n.image = image
        return n.outputs["Color"]

    emit, out = new("ShaderNodeEmission"), new("ShaderNodeOutputMaterial")
    link(emit.outputs[0], out.inputs["Surface"])
    base, split = tex(images[0]), new("ShaderNodeSeparateColor")
    link(tex(images[1]), split.inputs[0])
    glow, thin, gloss = split.outputs
    if slot == "Glow":
        link(vec("MULTIPLY", base, 1.08), emit.inputs["Color"])
        mat.use_backface_culling = True
        return
    shadow, mid, high, rim = LOOKS[slot]
    turn, join, nmap = new("ShaderNodeSeparateColor"), new("ShaderNodeCombineColor"), new("ShaderNodeNormalMap")
    link(tex(images[2]), turn.inputs[0])                       # el verde va hacia abajo: aquí se devuelve
    link(turn.outputs[0], join.inputs[0])
    link(op("SUBTRACT", 1.0, turn.outputs[1]), join.inputs[1])
    link(turn.outputs[2], join.inputs[2])
    link(join.outputs[0], nmap.inputs["Color"])
    nmap.uv_map = "UVMap"
    normal = nmap.outputs[0]
    diff, rgb, bw, ramp = new("ShaderNodeBsdfDiffuse"), new("ShaderNodeShaderToRGB"), new("ShaderNodeRGBToBW"), new("ShaderNodeValToRGB")
    link(normal, diff.inputs["Normal"])
    diff.inputs["Color"].default_value = (1, 1, 1, 1)
    link(diff.outputs[0], rgb.inputs[0])
    link(rgb.outputs[0], bw.inputs[0])
    els = ramp.color_ramp.elements
    els[0].position, els[0].color = 0.10, (*shadow, 1)
    els[1].position, els[1].color = 0.17, (*mid, 1)
    for pos, col in ((0.52, mid), (0.60, high)):
        els.new(pos).color = (*col, 1)
    link(bw.outputs[0], ramp.inputs[0])
    lit = vec("MULTIPLY", base, ramp.outputs[0])
    face = new("ShaderNodeLayerWeight")                        # contraluz: más ancho y fuerte donde el cristal es fino
    face.inputs["Blend"].default_value = 0.5
    link(normal, face.inputs["Normal"])
    edge = op("POWER", face.outputs["Facing"], 3.0)
    lit = vec("ADD", lit, vec("MULTIPLY", rim, wide(new, link, op("MULTIPLY", edge, op("MULTIPLY_ADD", thin, 0.62, 0.16)))))
    # Reflejo tallado: la dirección reflejada elige una de tres bandas de un cielo inventado; cada faceta responde distinto.
    ref, sep, sky = new("ShaderNodeTexCoord"), new("ShaderNodeSeparateXYZ"), new("ShaderNodeValToRGB")
    geo, refl = new("ShaderNodeNewGeometry"), new("ShaderNodeVectorMath")
    refl.operation = "REFLECT"
    link(vec("MULTIPLY", geo.outputs["Incoming"], -1.0), refl.inputs[0])
    link(normal, refl.inputs[1])
    link(refl.outputs[0], sep.inputs[0])
    nt.nodes.remove(ref)
    sky.color_ramp.elements[0].position, sky.color_ramp.elements[0].color = 0.60, (0, 0, 0, 1)
    sky.color_ramp.elements[1].position, sky.color_ramp.elements[1].color = 0.66, (0.09, 0.12, 0.30, 1)
    for pos, col in ((0.84, (0.13, 0.17, 0.38)), (0.88, (0.34, 0.42, 0.66))):
        sky.color_ramp.elements.new(pos).color = (*col, 1)
    link(op("MULTIPLY_ADD", sep.outputs[2], 0.5, 0.5), sky.inputs[0])
    power = op("POWER", gloss, 1.6)
    tinted = vec("ADD", vec("MULTIPLY", base, 1.5), (0.05, 0.04, 0.10))  # el reflejo toma el color del cristal
    lit = vec("ADD", lit, vec("MULTIPLY", vec("MULTIPLY", sky.outputs[0], tinted), wide(new, link, op("MULTIPLY", power, 1.7))))
    spec, srgb, sbw = new("ShaderNodeBsdfGlossy"), new("ShaderNodeShaderToRGB"), new("ShaderNodeRGBToBW")
    spec.inputs["Roughness"].default_value = 0.28
    link(normal, spec.inputs["Normal"])
    link(spec.outputs[0], srgb.inputs[0])
    link(srgb.outputs[0], sbw.inputs[0])
    flash = new("ShaderNodeMapRange")
    flash.interpolation_type = "SMOOTHSTEP"
    flash.inputs["From Min"].default_value, flash.inputs["From Max"].default_value = 0.85, 1.15
    link(sbw.outputs[0], flash.inputs["Value"])
    lit = vec("ADD", lit, wide(new, link, op("MULTIPLY", flash.outputs[0], op("MULTIPLY", power, 0.32 if slot == "Crystal" else 0.75))))
    lit = vec("ADD", lit, vec("MULTIPLY", base, wide(new, link, op("MULTIPLY", glow, 2.2))))
    link(lit, emit.inputs["Color"])
    mat.use_backface_culling = True


def wide(new, link, value):
    n = new("ShaderNodeCombineXYZ")
    for i in range(3):
        link(value, n.inputs[i])
    return n.outputs[0]


def dress(obj, images, outline=0.55):
    for i, m in enumerate(obj.data.materials):
        slot = m.name.split(".")[0]
        if m.users > 1:                                        # púa y fragmento comparten nombre de ranura, no textura
            m = obj.data.materials[i] = m.copy()
        if slot in ("Body", "Petal", "Glow", "Armor", "Crystal"):
            material(m, images, slot)
    if outline:
        pv.add_outline(obj, outline, color=(0.020, 0.012, 0.045))


def bloom(a, amount=0.38, sigma=(6, 22)):
    """Halo suave de lo muy claro y cálido, como el del juego."""
    from paint import blur_array

    warm = np.clip((a[..., 0] - 215) / 40, 0, 1) * np.clip((a[..., 0] - a[..., 2] - 18) / 60, 0, 1)
    glow = a * warm[..., None]
    soft = sum(np.stack([blur_array(glow[..., i], s) for i in range(3)], axis=-1) / len(sigma) for s in sigma)
    return 255 - (255 - a) * (255 - np.clip(soft * amount * 1.6, 0, 255)) / 255


def stage(background="#30323b", sun_power=2.6):
    sun, cam = pv.setup_stage(tuple(c.hex_to_linear(background)))
    sun.data.energy, sun.data.color, sun.data.angle = math.pi, (1, 1, 1), math.radians(1.5)
    return sun, cam


def shot(path, angle, target, distance, size, lens=70, elevation=4.0, sun=48.0, high=0.95, samples=48):
    """Foto alrededor del modelo, con el sol a la izquierda de la cámara."""
    scene = bpy.context.scene
    sun_o, cam = stage()
    a, el, target = math.radians(angle), math.radians(elevation), Vector(target)
    cam.location = target + Vector((math.cos(a) * math.cos(el), math.sin(a) * math.cos(el), math.sin(el))) * distance
    cam.rotation_euler = (target - cam.location).to_track_quat("-Z", "Y").to_euler()
    cam.data.lens, cam.data.sensor_fit = lens, "HORIZONTAL"
    cam.data.clip_end = 20000.0
    b = a + math.radians(sun)
    sun_o.rotation_euler = Vector((math.cos(b), math.sin(b), high)).to_track_quat("Z", "Y").to_euler()
    scene.render.resolution_x, scene.render.resolution_y, scene.render.resolution_percentage = *size, 100
    scene.eevee.taa_render_samples = samples
    scene.render.image_settings.color_mode = "RGB"
    scene.render.filepath = path
    os.makedirs(os.path.dirname(path), exist_ok=True)
    bpy.ops.render.render(write_still=True)
    return path


def sheet(objs, folder, out_dir):
    """Vistas previas de `art.ps1`: cuerpo (frente y tres cuartos), con coraza, púa y fragmento."""
    for name, obj in objs.items():
        images = []
        for tag in ("Color", "Masks", "Normal"):
            image = bpy.data.images.load(os.path.join(folder, f"T_{name.split('_')[1]}_{tag}.png"))
            image.colorspace_settings.name = "sRGB" if tag == "Color" else "Non-Color"
            images.append(image)
        dress(obj, images)
    paths = []
    for tag, shown, angle, target, distance in (("front", ("SK_Guardian",), 0, (0, 0, 212), 1050), ("threequarter", ("SK_Guardian",), 38, (0, 0, 212), 1050), ("armor", ("SK_Guardian", "SK_GuardianArmor"), 20, (0, 0, 215), 1100),
                                                ("spike", ("SM_GuardianSpike",), 30, (0, 0, 115), 760), ("shard", ("SM_GuardianShard",), 60, (0, 0, 0), 200)):
        for name, obj in objs.items():
            obj.hide_render = name not in shown
        paths.append(shot(os.path.join(out_dir, f"guardian-{tag}.png"), angle, target, distance, (900, 860), elevation=20 if tag == "shard" else 4))
    return paths
