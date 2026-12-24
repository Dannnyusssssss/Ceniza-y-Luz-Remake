"""Surfaces of the environment, outline of the usable objects and the anime post-process. It touches no character, enemy
or weapon asset. Needs MPC_Ambient or creates it; needs BLENDER_EXE for the textures.

Run: ./Scripts/import.ps1 -Script build_env_materials.py  (build_lumbre_materials.py runs it too).

Creates:
  /Game/Materials/Env/Textures/T_Env*      tiling masks and the ground mask of each zone (Art/scripts/env_maps.py)
  /Game/Materials/Env/M_EnvSurface         anime surfaces in world space from those textures, Default Lit
  /Game/Materials/Env/M_EnvFoliage         the same for leaves: two sided, very slow sway that ReduceMotion removes
  /Game/Materials/Env/M_EnvGround          ground of a zone: grass, paths, paving and puzzle grid in one surface
  /Game/Materials/Env/MI_Env_*             instances used by the maps (MI_Env_*_Lumbre: the palette of the village)
  /Game/Materials/M_OutlineProp            inverted hull of chests, beacons, puzzle pieces, signs, gates and the dummy
  /Game/Materials/M_PP_Anime               bands (build_materials.py)
"""
import builtins
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import env_textures  # noqa: E402
from lumbre_common import (custom, eal, finish_compilation, get_material, hex_to_linear, link, make_instance, mel,  # noqa: E402
                           node, scalar, tools, vector)

ENV = "/Game/Materials/Env"
MAT = "/Game/Materials"
F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3

# Pattern: 1 soil, 2 flagstones, 3 planks, 4 bark, 5 leaves, 6 plaster, 7 roof tiles. ColorA/B are the two main tones,
# ColorC the detail (pebbles, joints, gaps). Every detail comes from mipmapped textures: it fades evenly with distance.
SURFACE_CODE = """
float3 n = abs(normalize(N));
int axis = n.z > 0.6 ? 2 : (n.x > n.y ? 0 : 1);
float scale = 1.0 / max(Size, 1.0);
float2 p = (axis == 2 ? WP.xy : (axis == 0 ? WP.yz : WP.xz)) * scale;
float3 dx = ddx(WP), dy = ddy(WP);
float2 gx = (axis == 2 ? dx.xy : (axis == 0 ? dx.yz : dx.xz)) * scale;
float2 gy = (axis == 2 ? dy.xy : (axis == 0 ? dy.yz : dy.xz)) * scale;
#define TAP(T, mul, off) Texture2DSampleGrad(T, T##Sampler, p * (mul) + (off), gx * (mul), gy * (mul))
int k = (int)round(Pattern);
float3 c = ColorA;
if (k == 1)
{
	float4 a = TAP(Noise, 0.09, 0.0);
	float4 b = TAP(Noise, 0.25, 0.37);
	c = lerp(ColorA, ColorB, smoothstep(0.38, 0.62, a.r));
	c = lerp(c, ColorC, b.b * 0.35);
}
else if (k == 2)
{
	float4 s = TAP(Stone, 0.125, 0.0);
	c = lerp(ColorA, ColorB, s.r);
	c *= 0.96 + 0.08 * smoothstep(0.35, 0.65, s.a);
	c = lerp(c, ColorC, s.g * Joint);
}
else if (k == 3)
{
	float4 s = TAP(Build, 0.125, 0.0);
	c = lerp(ColorA, ColorB, s.r);
	float grain = TAP(Noise, float2(1.1, 0.11), 0.0).g;
	c = lerp(c, ColorC, smoothstep(0.62, 0.8, grain) * 0.18);
	c = lerp(c, ColorC, s.g);
}
else if (k == 4)
{
	float s = TAP(Noise, float2(0.5, 0.09), 0.0).g;
	c = lerp(ColorA, ColorB, smoothstep(0.5, 0.6, s));
	c = lerp(c, ColorC, 1.0 - smoothstep(0.28, 0.38, s));
}
else if (k == 5)
{
	float4 s = TAP(Stone, 0.375, 0.0);
	c = lerp(ColorA, ColorB, smoothstep(0.45, 0.55, s.r));
	c = lerp(c, ColorC, (1.0 - smoothstep(0.2, 0.34, s.b)) * step(0.7, s.r));
	c = lerp(c, ColorA * 0.6, smoothstep(0.55, 0.85, s.b));
}
else if (k == 6)
{
	float4 a = TAP(Noise, 0.11, 0.0);
	c = lerp(ColorA, ColorB, smoothstep(0.42, 0.66, a.r));
	c = lerp(c, ColorC, smoothstep(0.66, 0.82, TAP(Noise, 0.3, 0.5).g) * 0.6);
}
else if (k == 7)
{
	float4 s = TAP(Build, float2(0.125, 0.175), 0.0);
	c = lerp(ColorA, ColorB, s.b);
	c = lerp(c, ColorC, s.a);
}
// Large and faint variation, so that the repetition of the textures is not seen.
c *= 0.95 + 0.10 * TAP(Noise, 0.023, 0.61).a;
// Soft contact shade at the foot of walls and houses (0 unless the instance asks for it).
c *= 1.0 - GroundShade * (1.0 - smoothstep(0.0, 110.0, WP.z)) * step(n.z, 0.6);
return c;
"""

# Ground of a zone in world XY (the grass blades use its first part, so that they start in the same tone). Mask: signed distance to the painted areas (R dirt path, G paving,
# B mossy paving), 0.5 on the edge, 200 cm to each side. Soft colour patches; no small bright specks.
GRASS_TONE_CODE = """
float2 w = WP.xy;
float2 p = w * 0.01;
float2 gx = ddx(w) * 0.01, gy = ddy(w) * 0.01;
#define TAP(T, mul, off) Texture2DSampleGrad(T, T##Sampler, p * (mul) + (off), gx * (mul), gy * (mul))
float4 big = TAP(Noise, 1.0 / 26.0, 0.0);
float4 mid = TAP(Noise, 1.0 / 9.0, 0.31);
float4 fine = TAP(Noise, 1.0 / 4.0, 0.63);
float macro = TAP(Noise, 1.0 / 53.0, 0.17).a;

float3 grass = lerp(ColorA, ColorB, smoothstep(0.36, 0.64, big.r));
grass = lerp(grass, ColorC, fine.b * 0.28);
"""

GROUND_CODE = GRASS_TONE_CODE + """float3 c = grass;

float2 muv = (w - MaskRect.xy) / max(MaskRect.zw, 1.0);
float4 m = Texture2DSampleGrad(Mask, MaskSampler, muv, ddx(w) / max(MaskRect.zw, 1.0), ddy(w) / max(MaskRect.zw, 1.0));
float3 d = (0.5 - m.rgb) * 400.0;  // cm, negative inside

// Dirt path: organic edge, a few clumps of grass creeping in.
float dp = d.r + (mid.g - 0.5) * 75.0 + (fine.g - 0.5) * 30.0;
float wp = max(fwidth(d.r), 12.0);
float path = 1.0 - smoothstep(-wp, wp, dp);
path *= 1.0 - fine.b * smoothstep(-70.0, -20.0, dp) * 0.85;
float3 dirt = lerp(PathA, PathB, smoothstep(0.38, 0.62, mid.r));
dirt = lerp(dirt, PathC, TAP(Noise, 0.42, 0.11).b * 0.35);
dirt = lerp(dirt, dirt * 0.9, smoothstep(-45.0, 0.0, dp));
c = lerp(c, dirt, path);

// Paving (plaza, sanctuary) and mossy paving (rings).
float4 st = TAP(Stone, 100.0 / (85.0 * 8.0), 0.0);
float ds = d.g + (fine.g - 0.5) * 22.0;
float ws = max(fwidth(d.g), 6.0);
float3 paved = lerp(StoneA, StoneB, st.r);
paved *= 0.96 + 0.08 * smoothstep(0.35, 0.65, st.a);
paved = lerp(paved, StoneC, st.g * 0.7);
c = lerp(c, paved, 1.0 - smoothstep(-ws, ws, ds));
float dm = d.b + (fine.g - 0.5) * 30.0;
float wm = max(fwidth(d.b), 6.0);
float3 moss = lerp(MossA, MossB, st.r);
moss = lerp(moss, MossC, st.g * 0.7);
c = lerp(c, moss, 1.0 - smoothstep(-wm, wm, dm));

// Grid of the block puzzle: it is game information, so it stays crisp and even (checker tones and dark joints).
if (PuzzleRect.a > 0.5)
{
	float2 q = w - PuzzleRect.xy;
	float cell = PuzzleRect.z;
	float2 size = PuzzleSize.xy * cell;
	float aa = max(max(fwidth(w.x), fwidth(w.y)), 1.0);
	float2 outside = max(-q, q - size);
	float inside = saturate(0.5 - max(outside.x, outside.y) / aa);
	if (inside > 0.0)
	{
		float2 idx = floor(q / cell);
		float odd = fmod(abs(idx.x + idx.y), 2.0);
		float3 tile = lerp(MossA, StoneB, odd) * (0.97 + 0.06 * st.a);
		float2 f = abs(q - (idx + 0.5) * cell);
		float border = cell * 0.5 - max(f.x, f.y);
		float joint = saturate((6.0 - border) / aa + 0.5);
		tile = lerp(tile, MossC, joint);
		float2 rim = min(q, size - q);
		tile = lerp(tile, MossC, saturate((12.0 - min(rim.x, rim.y)) / aa + 0.5));
		c = lerp(c, tile, inside);
	}
}
return c * (0.94 + 0.12 * macro);
"""


def build_mpc():
    path = ENV + "/MPC_Ambient"
    if eal.does_asset_exist(path):
        return unreal.load_asset(path)  # keep the parameter ids the materials refer to
    mpc = tools.create_asset("MPC_Ambient", ENV, unreal.MaterialParameterCollection,
                             unreal.MaterialParameterCollectionFactoryNew())
    params = []
    for name in ("ReduceFlicker", "ReduceMotion"):
        p = unreal.CollectionScalarParameter()
        p.set_editor_property("parameter_name", name)
        p.set_editor_property("default_value", 0.0)
        params.append(p)
    mpc.set_editor_property("scalar_parameters", params)
    eal.save_loaded_asset(mpc, only_if_is_dirty=False)
    return mpc


def collection_param(m, mpc, name, x, y):
    e = node(m, unreal.MaterialExpressionCollectionParameter, x, y, collection=mpc)
    e.set_editor_property("parameter_name", name)
    return e


def texture_param(m, name, asset, x, y):
    return node(m, unreal.MaterialExpressionTextureObjectParameter, x, y, parameter_name=name,
                texture=unreal.load_asset(env_textures.TEX + "/" + asset),
                sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)


def surface_shell(m, color, lift):
    """Matte lit surface; part of the colour is emitted so shaded sides keep their colour, also without Lumen (Bajo)."""
    mel.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(scalar(m, "Roughness", 0.92, -600, 0), "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(scalar(m, "Specular", 0.15, -600, 80), "", unreal.MaterialProperty.MP_SPECULAR)
    mul = node(m, unreal.MaterialExpressionMultiply, -500, 300)
    link(color, mul, "A")
    link(scalar(m, "Lift", lift, -700, 420), mul, "B")
    mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)


def world_position(m, x, y):
    return node(m, unreal.MaterialExpressionWorldPosition, x, y,
                world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)


def build_surface(name, mpc, foliage):
    m = get_material(name, ENV)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    m.set_editor_property("two_sided", foliage)
    wp = world_position(m, -1400, 0)
    inputs = [
        ("WP", wp, ""),
        ("N", node(m, unreal.MaterialExpressionVertexNormalWS, -1400, 120), ""),
        ("Pattern", scalar(m, "Pattern", 5.0 if foliage else 6.0, -1400, 320), ""),
        ("Size", scalar(m, "Size", 100.0, -1400, 440), ""),
        ("ColorA", vector(m, "ColorA", hex_to_linear("5f9e44"), -1400, 560), ""),
        ("ColorB", vector(m, "ColorB", hex_to_linear("79b84e"), -1400, 740), ""),
        ("ColorC", vector(m, "ColorC", hex_to_linear("a7d66a"), -1400, 920), ""),
        ("Noise", texture_param(m, "Noise", "T_EnvNoise", -1800, 0), ""),
        ("Stone", texture_param(m, "Stone", "T_EnvStone", -1800, 200), ""),
        ("Build", texture_param(m, "Build", "T_EnvBuild", -1800, 400), ""),
        ("Joint", scalar(m, "Joint", 0.75, -1400, 1100), ""),
        ("GroundShade", scalar(m, "GroundShade", 0.0, -1400, 1200), ""),
    ]
    color = custom(m, SURFACE_CODE, inputs, F3, -900, 200, "EnvPattern")
    surface_shell(m, color, 0.35 if foliage else 0.22)
    if foliage:
        sway = custom(m, "float a = T * 6.28318 * 0.18 + dot(WP.xy, float2(0.011, 0.017));"
                         " return float3(sin(a), sin(a * 0.83 + 1.7), 0.0) * Cm * (1.0 - saturate(Reduce));",
                      [("T", node(m, unreal.MaterialExpressionTime, -900, 900), ""), ("WP", wp, ""),
                       ("Cm", scalar(m, "SwayCm", 2.5, -900, 1000), ""),
                       ("Reduce", collection_param(m, mpc, "ReduceMotion", -900, 1100), "")],
                      F3, -600, 900, "Sway")
        mel.connect_material_property(sway, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    mel.recompile_material(m)
    eal.save_loaded_asset(m, only_if_is_dirty=False)
    return m


def build_ground():
    m = get_material("M_EnvGround", ENV)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    inputs = [("WP", world_position(m, -1400, 0), "")]
    y = 150
    for name, value in (("ColorA", "7fb85a"), ("ColorB", "93c664"), ("ColorC", "c6e587"), ("PathA", "d9b884"),
                        ("PathB", "e2c592"), ("PathC", "ad9273"), ("StoneA", "b9b3ad"), ("StoneB", "cbc4bb"),
                        ("StoneC", "807a84"), ("MossA", "9fa891"), ("MossB", "b3b9a0"), ("MossC", "657a58")):
        inputs.append((name, vector(m, name, hex_to_linear(value), -1400, y), ""))
        y += 160
    for name in ("MaskRect", "PuzzleRect", "PuzzleSize"):
        e = vector(m, name, (0.0, 0.0, 1.0, 1.0) if name == "MaskRect" else (0.0, 0.0, 0.0, 0.0), -1400, y)
        inputs.append((name, e, "RGBA"))
        y += 160
    inputs += [("Noise", texture_param(m, "Noise", "T_EnvNoise", -1800, 0), ""),
               ("Stone", texture_param(m, "Stone", "T_EnvStone", -1800, 200), ""),
               ("Mask", texture_param(m, "Mask", "T_EnvMask_Lumbre", -1800, 400), "")]
    color = custom(m, GROUND_CODE, inputs, F3, -900, 200, "EnvGround")
    surface_shell(m, color, 0.22)
    mel.recompile_material(m)
    eal.save_loaded_asset(m, only_if_is_dirty=False)
    return m


# name -> (pattern, size in cm, ColorA, ColorB, ColorC)
SURFACES = {
    "MI_Env_Soil": (1, 100, "a07552", "ad825c", "cbaa84"),
    "MI_Env_Path": (1, 100, "d9b884", "e2c592", "ad9273"),
    "MI_Env_Stone": (2, 85, "b9b3ad", "cbc4bb", "807a84"),
    "MI_Env_StoneMoss": (2, 85, "9fa891", "b3b9a0", "657a58"),
    "MI_Env_Wood": (3, 24, "c99562", "bb8656", "7a5238"),
    "MI_Env_WoodDark": (3, 24, "93664a", "855a41", "553829"),
    "MI_Env_Bark": (4, 40, "94705c", "a6806a", "62463c"),
    "MI_Env_Plaster": (6, 90, "f6ead0", "eddcba", "d6bf98"),
    "MI_Env_Roof": (7, 38, "d06a52", "e08258", "8a404a"),
}
LEAVES = {
    "MI_Env_Leaves": (5, 90, "61a85a", "74ba60", "bce374"),
    "MI_Env_LeavesDark": (5, 90, "3f7c68", "4c8e70", "7fb884"),
    "MI_Env_LeavesAutumn": (5, 90, "d6883f", "e8a548", "f8d570"),
}
# Lumbre has its own, warmer and calmer set (name + "_Lumbre", see zones_common.LUMBRE_SKIN): the Forest keeps the shared one.
# name -> (pattern, size in cm, ColorA, ColorB, ColorC, extra scalars)
LUMBRE = {
    "MI_Env_Path": (1, 100, "c2a76a", "cfb578", "9a8258", {}),
    "MI_Env_Stone": (2, 75, "b4a67c", "c2b48a", "7e704e", {"Joint": 0.45, "GroundShade": 0.3}),
    "MI_Env_StoneMoss": (2, 75, "929470", "a0a07c", "626444", {"Joint": 0.45, "GroundShade": 0.3}),
    "MI_Env_Wood": (3, 24, "b58a5e", "a87f55", "6f4c36", {}),
    "MI_Env_WoodDark": (3, 24, "86604a", "7a5642", "4e372c", {}),
    "MI_Env_Plaster": (6, 90, "e8dab0", "ddcc9e", "c4ac7c", {"GroundShade": 0.25}),
    "MI_Env_Roof": (7, 38, "a46450", "b0725a", "7a4c46", {}),
}
# The ground of each zone: name -> (grass tones, where its path and paving tones come from).
GROUNDS = {
    "MI_Env_Grass": (("7f8e46", "8b984b", "879448"), LUMBRE),
    "MI_Env_GrassForest": (("4f8a68", "5f9c6e", "80b680"), None),
}


def build_instances(master, table, suffix=""):
    for name, row in table.items():
        pattern, size, a, b, c = row[:5]
        scalars = {"Pattern": float(pattern), "Size": float(size)}
        scalars.update(row[5] if len(row) > 5 else {})
        make_instance(name + suffix, master, scalars,
                      {"ColorA": hex_to_linear(a), "ColorB": hex_to_linear(b), "ColorC": hex_to_linear(c)}, folder=ENV)


def build_ground_instances(master):
    for name, ((a, b, c), own) in GROUNDS.items():
        colours = {"ColorA": a, "ColorB": b, "ColorC": c}
        for prefix, source in (("Path", "MI_Env_Path"), ("Stone", "MI_Env_Stone"), ("Moss", "MI_Env_StoneMoss")):
            colours.update({prefix + k: v for k, v in zip("ABC", (own or SURFACES)[source][2:5])})
        make_instance(name, master, {}, {k: hex_to_linear(v) for k, v in colours.items()}, folder=ENV)


# Inverted hull of the usable objects. The push direction depends only on the position inside the bounds of the mesh, so
# vertices that share a position stay together: no gaps on hard edges, without new normals.
OUTLINE_PUSH_CODE = """
float3 mn = GetPrimitiveData(Parameters).LocalObjectBoundsMin;
float3 mx = GetPrimitiveData(Parameters).LocalObjectBoundsMax;
float3 e = max((mx - mn) * 0.5, 0.01);
float3 from = LP - (mx + mn) * 0.5;
float3 q = from / e;
float3 d = clamp(q * 3.0, -1.0, 1.0);  // box: every face moves out by the full width
if (Round > 0.5)
{
	float r = length(from.xy);
	d.xy = r > 0.5 ? from.xy / r : float2(0.0, 0.0);
}
// Width in pixels of the render target (never under 1.25, also with the low screen percentages), turned into cm.
float px = max(WidthPx * View.ViewSizeAndInvSize.y / 1080.0, 1.25);
float dist = distance(Cam, WP);
float cm = clamp(px * dist * 2.0 / (ResolvedView.ViewToClip[1][1] * View.ViewSizeAndInvSize.y), 0.2, MaxCm);
float3 away = (WP - Cam) / max(dist, 1.0);
return (AX * d.x + AY * d.y + AZ * d.z) * cm + away * cm * DepthPush;
"""


def build_outline_prop():
    m = get_material("M_OutlineProp", MAT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("two_sided", True)
    # Warm and fairly light: it also separates the object from a background in shadow. Steady, no pulses.
    col = vector(m, "OutlineColor", (3.0, 2.1, 0.8, 1.0), -900, 0)
    mel.connect_material_property(col, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    sign = node(m, unreal.MaterialExpressionTwoSidedSign, -900, 200)
    back = custom(m, "return saturate(-Sign);", [("Sign", sign, "")], unreal.CustomMaterialOutputType.CMOT_FLOAT1,
                  -600, 200, "BackFaces")
    mel.connect_material_property(back, "", unreal.MaterialProperty.MP_OPACITY_MASK)

    wp = world_position(m, -1300, 400)
    local = node(m, unreal.MaterialExpressionTransformPosition, -1000, 400,
                 transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD,
                 transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
    link(wp, local, "")
    axes = []
    for i, name in enumerate(("AX", "AY", "AZ")):
        unit = node(m, unreal.MaterialExpressionConstant3Vector, -1300, 700 + 150 * i,
                    constant=unreal.LinearColor(float(i == 0), float(i == 1), float(i == 2), 0.0))
        t = node(m, unreal.MaterialExpressionTransform, -1100, 700 + 150 * i,
                 transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL,
                 transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
        link(unit, t, "")
        norm = node(m, unreal.MaterialExpressionNormalize, -900, 700 + 150 * i)
        link(t, norm, "VectorInput")
        axes.append((name, norm, ""))
    inputs = [("WP", wp, ""), ("LP", local, ""), ("Cam", node(m, unreal.MaterialExpressionCameraPositionWS, -1300, 550), ""),
              ("Round", scalar(m, "Round", 0.0, -900, 1200), ""), ("WidthPx", scalar(m, "WidthPx", 3.0, -900, 1300), ""),
              ("MaxCm", scalar(m, "MaxCm", 7.0, -900, 1400), ""), ("DepthPush", scalar(m, "DepthPush", 0.6, -900, 1500), "")]
    push = custom(m, OUTLINE_PUSH_CODE, inputs + axes, F3, -500, 600, "PropHull")
    mel.connect_material_property(push, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    mel.recompile_material(m)
    eal.save_loaded_asset(m, only_if_is_dirty=False)
    make_instance("MI_OutlineProp_Box", m, {"Round": 0.0}, folder=MAT)
    make_instance("MI_OutlineProp_Round", m, {"Round": 1.0}, folder=MAT)


def outline_dummy():
    """The practice dummy is spawned by the game, not placed on a map: its outline goes on the slots of the mesh."""
    mesh = unreal.load_asset("/Game/Props/Dummy/SM_Dummy")
    if mesh is None:
        return
    hull = unreal.load_asset(MAT + "/MI_OutlineProp_Round")
    slots = list(mesh.get_editor_property("static_materials"))
    for s in slots:
        s.set_editor_property("overlay_material_interface", hull)
    mesh.set_editor_property("static_materials", slots)
    eal.save_loaded_asset(mesh, only_if_is_dirty=False)


def build_post():
    previous = getattr(builtins, "CENIZA_NO_BUILD", False)
    builtins.CENIZA_NO_BUILD = True
    try:
        import build_materials
        eal.save_loaded_asset(build_materials.build_post(), only_if_is_dirty=False)
    finally:
        builtins.CENIZA_NO_BUILD = previous


def run():
    eal.make_directory(ENV)
    folder = env_textures.generate()
    env_textures.import_maps(folder, env_textures.TILING)
    env_textures.import_maps(folder, ["T_EnvMask_" + z for z in env_textures.GROUND], clamp=True)
    mpc = build_mpc()
    surface = build_surface("M_EnvSurface", mpc, False)
    build_instances(surface, SURFACES)
    build_instances(surface, LUMBRE, "_Lumbre")
    build_instances(build_surface("M_EnvFoliage", mpc, True), LEAVES)
    build_ground_instances(build_ground())
    env_textures.set_zone_ground()
    build_outline_prop()
    outline_dummy()
    build_post()
    finish_compilation()
    unreal.log("ENV_MATERIALS done")


if not getattr(builtins, "CENIZA_NO_BUILD", False):
    run()
