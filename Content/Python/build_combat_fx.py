"""Effects of the fighting tools: /Game/VFX (run after build_materials.py).
  M_CombatMark + MI_WaveLane, MI_WaveFront, MI_GuardRing   decals on the floor (stone wave and protection of a potion)
  M_CombatSign     the shield that says a shot was turned aside (flat, turned to the camera by the game)
  M_BladeHalo      a serrated warm rim around the Blade while the counter-attack waits (inverted hull)
  M_CrystalSeal    the crystal lattice that shuts the room of a boss: mostly holes, the camera looks through it
  SM_CombatQuad    the flat square the last two are drawn on (a copy of the engine shape, so that it is cooked)
Every one reads by its shape, also in greys, and nothing depends on time: the game code places, sizes and fills them.
  ./Scripts/import.ps1 -Script build_combat_fx.py
"""
import builtins
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
_previous = getattr(builtins, "CENIZA_NO_BUILD", False)
builtins.CENIZA_NO_BUILD = True
import import_nature as nature  # noqa: E402
builtins.CENIZA_NO_BUILD = _previous
import zones_common  # noqa: E402
from lumbre_common import (custom, eal, finish_compilation, get_material, link, make_instance, mel, node,  # noqa: E402
                           scalar, vector)

VFX = "/Game/VFX"
QUAD = VFX + "/SM_CombatQuad"
F1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1
F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3

INK = "float3(0.012, 0.004, 0.025)"

# Decals. UV.x runs forward, UV.y sideways; HalfLength and HalfWidth are the real half sizes in cm.
MARK_CODE = """
float f = (UV.x - 0.5) * 2.0 * HalfLength;
float s = (UV.y - 0.5) * 2.0 * HalfWidth;
float aa = max(fwidth(f) + fwidth(s), 0.5);
float light = 0.0;
float a = 0.0;
if (Kind < 0.5)
{
    // Lane of the wave: a long box with ink and light rails, chevrons pointing away from the Brute and a fill that
    // grows from it while the warning lasts.
    float side = HalfWidth - abs(s);
    float d = min(side, min(HalfLength - f, f + HalfLength));
    float inside = smoothstep(-aa, aa, d);
    float hatch = smoothstep(-aa, aa, abs(frac((f + s) / 48.0) - 0.5) * 48.0 - 15.0);
    a = 0.34 + 0.14 * hatch;
    float front = -HalfLength + saturate(Progress) * 2.0 * HalfLength;
    float filled = smoothstep(-aa, aa, front - f) * step(0.001, Progress);
    light = filled * 0.45;
    a = lerp(a, 0.66, filled);
    float x = (frac(f / 150.0) - 0.5) * 150.0;
    float chevron = abs(x + abs(s) * 0.9 - 24.0) - 13.0;
    chevron = max(chevron, abs(s) - (HalfWidth - 20.0));
    float ink = 1.0 - smoothstep(7.0 - aa, 7.0 + aa, chevron);
    float body = 1.0 - smoothstep(-aa, aa, chevron);
    light = lerp(lerp(light, 0.0, ink), 0.95, body);
    a = lerp(a, 0.92, ink);
    float outer = 1.0 - smoothstep(24.0 - aa, 24.0 + aa, d);
    float line_ = smoothstep(7.0 - aa, 7.0 + aa, d) * (1.0 - smoothstep(17.0 - aa, 17.0 + aa, d));
    light = lerp(lerp(light, 0.0, outer), 1.0, line_);
    a = lerp(a, 0.97, outer);
    a *= inside;
}
else if (Kind < 1.5)
{
    // The front of the wave: one broad arrow head as wide as the wave, pointing where it goes.
    float t = f + abs(s) * HalfLength * 1.1 / HalfWidth - HalfLength * 0.35;
    float v = abs(t) - HalfLength * 0.34;
    v = max(v, abs(s) - HalfWidth);
    float ink = 1.0 - smoothstep(9.0 - aa, 9.0 + aa, v);
    float body = 1.0 - smoothstep(-aa, aa, v);
    light = body;
    a = ink * 0.96;
}
else
{
    // Protection: a double hexagon around the feet with a small shield plate outside each side.
    float2 p = float2(f, s);
    float r = length(p);
    float cell = 1.0471976;
    float turn = (frac(atan2(s, f) / cell + 0.5) - 0.5) * cell;
    float hex = r * cos(turn);
    float2 q = float2(hex, r * sin(turn));
    float R = HalfLength * 0.72;
    float ring = min(abs(hex - R) - 6.0, abs(hex - R + 17.0) - 2.5);
    float plate = max(abs(q.y) - 17.0 + max(q.x - R - 17.0, 0.0) * 1.1, max(R + 10.0 - q.x, q.x - R - 30.0));
    float v = min(ring, plate);
    float ink = 1.0 - smoothstep(5.0 - aa, 5.0 + aa, v);
    float body = 1.0 - smoothstep(-aa, aa, v);
    light = body;
    a = ink * 0.95;
}
"""

MARK_COLOUR = MARK_CODE + """
float3 c = lerp(""" + INK + """, Tint.rgb, saturate(light));
""" + nature.TO_SCENE

MARK_OPACITY = MARK_CODE + """
return a * saturate(Opacity);
"""

# Kind, colour (display) of the light parts, half length and half width (the game sets the real ones).
MARKS = {"MI_WaveLane": (0.0, (0.80, 0.63, 0.30), 700.0, 70.0),
         "MI_WaveFront": (1.0, (0.88, 0.76, 0.48), 55.0, 70.0),
         "MI_GuardRing": (2.0, (0.82, 0.86, 0.62), 105.0, 105.0)}


def build_mark():
    m = get_material("M_CombatMark", VFX)
    m.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    uv = node(m, unreal.MaterialExpressionTextureCoordinate, -1200, 0)
    nodes = [("UV", uv, "")]
    params = (("Kind", 0.0), ("HalfLength", 100.0), ("HalfWidth", 100.0), ("Progress", 0.0), ("Opacity", 1.0))
    for i, (name, value) in enumerate(params):
        nodes.append((name, scalar(m, name, value, -1200, 100 + 90 * i), ""))
    tint = ("Tint", vector(m, "Tint", (0.8, 0.63, 0.3, 1.0), -1200, 600), "")
    exposure = ("Exposure", scalar(m, "Exposure", zones_common.EXPOSURE_SCALE, -1200, 750), "")
    colour = custom(m, MARK_COLOUR, nodes + [tint, exposure], F3, -600, 0, "CombatMarkColour")
    mel.connect_material_property(colour, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    alpha = custom(m, MARK_OPACITY, nodes, F1, -600, 500, "CombatMarkAlpha")
    mel.connect_material_property(alpha, "", unreal.MaterialProperty.MP_OPACITY)
    black = node(m, unreal.MaterialExpressionConstant3Vector, -600, 900, constant=unreal.LinearColor(0, 0, 0, 1))
    mel.connect_material_property(black, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.recompile_material(m)
    eal.save_loaded_asset(m, only_if_is_dirty=False)
    for name, (kind, colour_value, half_length, half_width) in MARKS.items():
        make_instance(name, m, {"Kind": kind, "HalfLength": half_length, "HalfWidth": half_width},
                      {"Tint": colour_value + (1.0,)}, folder=VFX)


def unlit_masked(name, two_sided=True):
    m = get_material(name, VFX)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("two_sided", two_sided)
    return m


def local_position(m, x, y):
    """Position of the pixel or vertex in the axes of the mesh, before any offset of the material."""
    wp = node(m, unreal.MaterialExpressionWorldPosition, x - 250, y,
              world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    local = node(m, unreal.MaterialExpressionTransformPosition, x, y,
                 transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD,
                 transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
    link(wp, local, "")
    return local


def finish(m, colour_code, mask_code, inputs):
    colour = custom(m, colour_code + nature.TO_SCENE, inputs, F3, -500, 0, m.get_name() + "Colour")
    mel.connect_material_property(colour, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mask = custom(m, mask_code, inputs, F1, -500, 400, m.get_name() + "Mask")
    mel.connect_material_property(mask, "", unreal.MaterialProperty.MP_OPACITY_MASK)


# The shield of a turned shot, on the square of 100 units (-50..50). Strength 1 bright, lower dimmer.
SIGN_SHAPE = """
float2 p = float2(LP.x, -LP.y);
float ax = abs(p.x);
// Shield plate: flat top, straight sides and a point at the bottom.
float shield = max(max(ax - 27.0, p.y - 31.0), (-p.y - 34.0) * 0.72 + ax * 0.69);
float rim = abs(shield + 4.0) - 4.0;
// The turned shot: a chevron across the plate.
float chevron = max(abs(p.y - 8.0 + ax * 0.8) - 5.0, ax - 17.0);
// Three strokes flying off above.
float strokes = max(abs(ax - 30.0 - (p.y - 30.0) * 0.55) - 2.6, abs(p.y - 38.0) - 8.0);
strokes = min(strokes, max(ax - 2.6, abs(p.y - 42.0) - 7.0));
float v = min(min(rim, chevron), strokes);
"""

SIGN_COLOUR = SIGN_SHAPE + """
float3 c = lerp(""" + INK + """, Tint.rgb * saturate(Strength), step(v, 0.0));
"""

SIGN_MASK = SIGN_SHAPE + """
return step(v, 3.5);
"""

# Inverted hull: only the back faces of a copy of the Blade pushed away from its axis, in teeth along it.
HALO_PUSH = """
float3 axis = normalize(Axis.xyz);
float along = dot(LP, axis);
float3 radial = LP - axis * along;
float r = length(radial);
float3 away = r > 0.05 ? radial / r : float3(0.0, 0.0, 0.0);
float blade = smoothstep(Start - 2.0, Start + 2.0, along);
float tooth = 1.0 - frac((along - Start) / Tooth);
float cm = (Width + Depth * tooth) * blade;
float tip = smoothstep(End - 12.0, End, along);
float3 local = away * cm + axis * tip * Width * 2.0;
return LP * 0.0 + (AX * local.x + AY * local.y + AZ * local.z);
"""


def build_halo():
    m = unlit_masked("M_BladeHalo")
    colour = vector(m, "Tint", (0.78, 0.36, 0.05, 1.0), -900, 0)
    boost = scalar(m, "Strength", 1.0, -900, 150)
    exposure = scalar(m, "Exposure", zones_common.EXPOSURE_SCALE, -900, 250)
    emissive = custom(m, "float3 c = Tint.rgb * min(Strength, 1.0);\nfloat extra = max(Strength, 1.0);\n" +
                      nature.TO_SCENE.replace("return ", "return extra * "),
                      [("Tint", colour, ""), ("Strength", boost, ""), ("Exposure", exposure, "")], F3, -500, 0, "HaloColour")
    mel.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    sign = node(m, unreal.MaterialExpressionTwoSidedSign, -900, 350)
    back = custom(m, "return saturate(-Sign);", [("Sign", sign, "")], F1, -500, 350, "BackFaces")
    mel.connect_material_property(back, "", unreal.MaterialProperty.MP_OPACITY_MASK)
    axes = []
    for i, name in enumerate(("AX", "AY", "AZ")):
        unit = node(m, unreal.MaterialExpressionConstant3Vector, -1300, 900 + 150 * i,
                    constant=unreal.LinearColor(float(i == 0), float(i == 1), float(i == 2), 0.0))
        turned = node(m, unreal.MaterialExpressionTransform, -1100, 900 + 150 * i,
                      transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL,
                      transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
        link(unit, turned, "")
        axes.append((name, turned, ""))
    inputs = [("LP", local_position(m, -1100, 500), ""), ("Axis", vector(m, "Axis", (0.0, 0.0, 1.0, 0.0), -900, 600), "")]
    for i, (name, value) in enumerate((("Start", 14.0), ("End", 100.0), ("Width", 1.0), ("Depth", 6.5), ("Tooth", 17.0))):
        inputs.append((name, scalar(m, name, value, -900, 1350 + 100 * i), ""))
    push = custom(m, HALO_PUSH, inputs + axes, F3, -500, 800, "BladeHull")
    mel.connect_material_property(push, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    mel.recompile_material(m)
    eal.save_loaded_asset(m, only_if_is_dirty=False)


def build_sign():
    m = unlit_masked("M_CombatSign")
    inputs = [("LP", local_position(m, -1000, 0), ""), ("Tint", vector(m, "Tint", (0.72, 0.88, 0.95, 1.0), -900, 200), ""),
              ("Strength", scalar(m, "Strength", 1.0, -900, 400), ""),
              ("Exposure", scalar(m, "Exposure", zones_common.EXPOSURE_SCALE, -900, 500), "")]
    finish(m, SIGN_COLOUR, SIGN_MASK, inputs)
    mel.recompile_material(m)
    eal.save_loaded_asset(m, only_if_is_dirty=False)


# The lattice, in cm: x along the doorway from its middle, z up from the floor. Rise 0 under the floor, 1 whole.
SEAL_SHAPE = """
float x = dot(WP - Centre.xyz, Axis.xyz);
float z = WP.z - Centre.z;
float cell = 118.0;
float z0 = z + (1.0 - saturate(Rise)) * Height;
// Two families of leaning bars make tall diamonds with wide holes.
float a1 = abs(frac((x + z0 * 0.55) / cell + 0.5) - 0.5) * cell * 0.877;
float a2 = abs(frac((x - z0 * 0.55) / cell + 0.5) - 0.5) * cell * 0.877;
float bars = min(a1, a2) - 2.2;
// Jagged crown: a tall tooth every 80 cm, with a thick rail that follows it.
float tooth = abs(frac(x / 80.0) - 0.5) * 2.0;
float top = Height - 70.0 * tooth;
float rail = abs(z0 - top + 7.0) - 5.0;
float foot = abs(z - 5.0) - 4.0;
float v = min(bars, min(rail, foot));
float keep = step(z0, top) * step(0.0, z) * step(abs(x), HalfWidth);
"""

SEAL_COLOUR = SEAL_SHAPE + """
// Light core with ink edges, so it reads over light and over dark.
float core = step(v, -0.6);
float3 pale = lerp(float3(0.30, 0.42, 0.66), float3(0.56, 0.70, 0.84), saturate(z0 / Height));
float3 c = lerp(""" + INK + """, pale, core);
"""

# Not drawn close to the camera: it never covers the screen when the camera stands in the doorway.
SEAL_MASK = SEAL_SHAPE + """
return keep * step(v, 2.0) * step(170.0, distance(Cam, WP));
"""


def build_seal():
    m = unlit_masked("M_CrystalSeal")
    wp = node(m, unreal.MaterialExpressionWorldPosition, -1100, 0)
    inputs = [("WP", wp, ""), ("Cam", node(m, unreal.MaterialExpressionCameraPositionWS, -1100, 100), ""),
              ("Centre", vector(m, "Centre", (0.0, 0.0, 0.0, 0.0), -900, 200), ""),
              ("Axis", vector(m, "Axis", (0.0, 1.0, 0.0, 0.0), -900, 350), ""),
              ("HalfWidth", scalar(m, "HalfWidth", 320.0, -900, 500), ""), ("Height", scalar(m, "Height", 340.0, -900, 600), ""),
              ("Rise", scalar(m, "Rise", 1.0, -900, 700), ""),
              ("Exposure", scalar(m, "Exposure", zones_common.EXPOSURE_SCALE, -900, 800), "")]
    finish(m, SEAL_COLOUR, SEAL_MASK, inputs)
    mel.recompile_material(m)
    eal.save_loaded_asset(m, only_if_is_dirty=False)


def build_quad():
    if not eal.does_asset_exist(QUAD):
        quad = eal.duplicate_asset("/Engine/BasicShapes/Plane", QUAD)
        eal.save_loaded_asset(quad, only_if_is_dirty=False)


def run():
    eal.make_directory(VFX)
    build_quad()
    build_mark()
    build_halo()
    build_sign()
    build_seal()
    finish_compilation()
    unreal.log("COMBAT_FX done in " + VFX)


run()
