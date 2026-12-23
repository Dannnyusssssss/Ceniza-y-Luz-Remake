"""Environment materials of Lumbre and the Forest, and the fireflies (Niagara).

Run: ./Scripts/import.ps1 -Script build_lumbre_materials.py  (also part of import_all.py).
The fireflies are built in a second phase by build_fireflies.py (full editor).

Creates:
  /Game/Materials/Env/MPC_Ambient          ReduceFlicker and ReduceMotion (0 or 1, set by the game from the settings)
  /Game/Materials/Env/M_EnvSurface         procedural anime surfaces in world space (no textures), Default Lit
  /Game/Materials/Env/M_EnvFoliage         the same for leaves: two sided, very slow sway that ReduceMotion removes
  /Game/Materials/Env/MI_Env_*             instances used by the maps
  /Game/Materials/Env/M_Firefly, /Game/VFX/NS_Fireflies
"""
import builtins
import os
import subprocess
import sys
import tempfile

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lumbre_common import (custom, eal, finish_compilation, get_material, hex_to_linear, link, make_instance, mel,  # noqa: E402
                           node, scalar, tools, vector)

ENV = "/Game/Materials/Env"
F1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1
F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3

# World-space patterns. Pattern: 0 grass, 1 soil and path, 2 flagstones, 3 planks, 4 bark, 5 leaves, 6 plaster, 7 roof tiles.
# ColorA/B are the two main tones, ColorC the detail (tips, pebbles, mortar, gaps). Flat steps of colour, soft edges.
SURFACE_CODE = """
struct FEnv
{
	float Hash(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
	float Noise(float2 p)
	{
		float2 i = floor(p); float2 f = frac(p); f = f * f * (3.0 - 2.0 * f);
		return lerp(lerp(Hash(i), Hash(i + float2(1, 0)), f.x), lerp(Hash(i + float2(0, 1)), Hash(i + float2(1, 1)), f.x), f.y);
	}
	float Fbm(float2 p) { return Noise(p) * 0.6 + Noise(p * 2.13 + 17.0) * 0.28 + Noise(p * 4.7 + 41.0) * 0.12; }
	// x = distance to the nearest point, y = second distance, z = random value of the nearest cell
	float3 Cells(float2 p)
	{
		float2 i = floor(p); float2 f = frac(p); float a = 8.0; float b = 8.0; float id = 0.0;
		for (int y = -1; y <= 1; ++y)
		{
			for (int x = -1; x <= 1; ++x)
			{
				float2 g = float2(x, y);
				float2 o = float2(Hash(i + g), Hash(i + g + 31.7)) * 0.8 + 0.1;
				float d = length(g + o - f);
				if (d < a) { b = a; a = d; id = Hash(i + g + 5.3); } else if (d < b) { b = d; }
			}
		}
		return float3(a, b, id);
	}
	float Step(float v, float edge) { float w = max(fwidth(v), 0.01); return smoothstep(edge - w, edge + w, v); }
} E;

float3 n = abs(normalize(N));
float2 p = n.z > 0.6 ? WP.xy : (n.x > n.y ? WP.yz : WP.xz);
p /= max(Size, 1.0);
// Small details fade out with distance: no shimmering and less noise far away.
float near = saturate(1.0 - (distance(WP, Cam) - 700.0) / 1300.0);
int k = (int)round(Pattern);
float3 c = ColorA;
if (k == 0)
{
	c = lerp(ColorA, ColorB, E.Step(E.Fbm(p * 0.55), 0.52));
	float2 q = float2(p.x * 16.0 + E.Noise(p * 3.0) * 2.0, p.y * 6.0);
	float3 t = E.Cells(q);
	c = lerp(c, ColorC, (1.0 - smoothstep(0.14, 0.30, t.x)) * step(0.66, t.z) * near * 0.65);
	c *= 0.92 + 0.16 * E.Noise(p * 0.21);
}
else if (k == 1)
{
	c = lerp(ColorA, ColorB, E.Step(E.Fbm(p * 0.8), 0.5));
	float3 t = E.Cells(p * 8.0);
	c = lerp(c, ColorC, (1.0 - smoothstep(0.16, 0.26, t.x)) * step(0.82, t.z) * near * 0.45);
}
else if (k == 2)
{
	float3 t = E.Cells(p + (E.Noise(p * 3.0) - 0.5) * 0.18);
	c = lerp(ColorA, ColorB, t.z);
	c *= 0.97 + 0.05 * E.Step(E.Fbm(p * 2.6), 0.52);
	float gap = 1.0 - smoothstep(0.02, 0.045 + fwidth(p.x), t.y - t.x);
	c = lerp(c, ColorC, gap);
}
else if (k == 3)
{
	float row = floor(p.x);
	float len = p.y * 0.22 + E.Hash(float2(row, 3.0));
	c = lerp(ColorA, ColorB, E.Hash(float2(row, floor(len))));
	float grain = E.Noise(float2(p.x * 9.0, p.y * 0.9 + row * 7.0));
	c = lerp(c, ColorC, E.Step(grain, 0.72) * 0.2 * near);
	float w = fwidth(p.x) + 0.012;
	float gap = max(1.0 - smoothstep(0.02, 0.02 + w, min(frac(p.x), 1.0 - frac(p.x))), 1.0 - smoothstep(0.004, 0.004 + w * 0.3, frac(len)));
	c = lerp(c, ColorC, gap);
}
else if (k == 4)
{
	float2 b = n.z > 0.6 ? p : float2((n.x > n.y ? p.x : p.x), p.y);
	float s = E.Noise(float2(b.x * 4.0 + E.Noise(b * 1.3) * 1.5, b.y * 0.7));
	c = lerp(ColorA, ColorB, E.Step(s, 0.55));
	c = lerp(c, ColorC, 1.0 - E.Step(s, 0.3));
}
else if (k == 5)
{
	float3 t = E.Cells(p * 3.0 + (E.Noise(p * 5.0) - 0.5) * 0.4);
	c = lerp(ColorA, ColorB, E.Step(t.z, 0.5));
	c = lerp(c, ColorC, (1.0 - smoothstep(0.2, 0.34, t.x)) * step(0.7, t.z));
	c = lerp(c, ColorA * 0.6, smoothstep(0.55, 0.85, t.x) * near);
}
else if (k == 6)
{
	c = lerp(ColorA, ColorB, E.Step(E.Fbm(p * 0.9), 0.55));
	c = lerp(c, ColorC, E.Step(E.Fbm(p * 3.5 + 9.0), 0.72) * near);
}
else
{
	float2 q = p * float2(1.0, 1.4);
	float row = floor(q.y);
	q.x += 0.5 * fmod(abs(row), 2.0);
	c = lerp(ColorA, ColorB, E.Hash(float2(floor(q.x), row)));
	float x = frac(q.x) - 0.5;
	float edge = frac(q.y) - (0.28 * (x * x * 4.0));
	c = lerp(ColorC, c, smoothstep(0.02, 0.1 + fwidth(q.y), edge));
}
return c;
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


def build_surface(name, mpc, foliage):
    m = get_material(name, ENV)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    m.set_editor_property("two_sided", foliage)
    wp = node(m, unreal.MaterialExpressionWorldPosition, -1400, 0,
              world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    inputs = [
        ("WP", wp, ""),
        ("N", node(m, unreal.MaterialExpressionVertexNormalWS, -1400, 120), ""),
        ("Cam", node(m, unreal.MaterialExpressionCameraPositionWS, -1400, 220), ""),
        ("Pattern", scalar(m, "Pattern", 5.0 if foliage else 0.0, -1400, 320), ""),
        ("Size", scalar(m, "Size", 100.0, -1400, 440), ""),
        ("ColorA", vector(m, "ColorA", hex_to_linear("5f9e44"), -1400, 560), ""),
        ("ColorB", vector(m, "ColorB", hex_to_linear("79b84e"), -1400, 740), ""),
        ("ColorC", vector(m, "ColorC", hex_to_linear("a7d66a"), -1400, 920), ""),
    ]
    color = custom(m, SURFACE_CODE, inputs, F3, -900, 200, "EnvPattern")
    mel.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(scalar(m, "Roughness", 0.92, -600, 0), "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(scalar(m, "Specular", 0.15, -600, 80), "", unreal.MaterialProperty.MP_SPECULAR)
    # Lift: part of the colour is emitted so shaded sides keep their colour, also without Lumen (Bajo).
    lift = node(m, unreal.MaterialExpressionMultiply, -500, 300)
    link(color, lift, "A")
    link(scalar(m, "Lift", 0.35 if foliage else 0.22, -700, 420), lift, "B")
    mel.connect_material_property(lift, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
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


# name -> (pattern, size in cm, ColorA, ColorB, ColorC, lift override or None)
SURFACES = {
    "MI_Env_Grass": (0, 100, "7fb85a", "93c664", "c6e587", None),
    "MI_Env_GrassForest": (0, 100, "4f8a68", "5f9c6e", "93c58c", None),
    "MI_Env_Soil": (1, 100, "a07552", "ad825c", "cbaa84", None),
    "MI_Env_Path": (1, 100, "d9b884", "e2c592", "ad9273", None),
    "MI_Env_Stone": (2, 85, "b9b3ad", "cbc4bb", "807a84", None),
    "MI_Env_StoneMoss": (2, 85, "9fa891", "b3b9a0", "657a58", None),
    "MI_Env_Wood": (3, 24, "c99562", "bb8656", "7a5238", None),
    "MI_Env_WoodDark": (3, 24, "93664a", "855a41", "553829", None),
    "MI_Env_Bark": (4, 40, "94705c", "a6806a", "62463c", None),
    "MI_Env_Plaster": (6, 90, "f6ead0", "eddcba", "d6bf98", None),
    "MI_Env_Roof": (7, 38, "d06a52", "e08258", "8a404a", None),
}
LEAVES = {
    "MI_Env_Leaves": (5, 90, "61a85a", "74ba60", "bce374", None),
    "MI_Env_LeavesDark": (5, 90, "3f7c68", "4c8e70", "7fb884", None),
    "MI_Env_LeavesAutumn": (5, 90, "d6883f", "e8a548", "f8d570", None),
}


def build_instances(master, table):
    for name, (pattern, size, a, b, c, lift) in table.items():
        scalars = {"Pattern": float(pattern), "Size": float(size)}
        if lift is not None:
            scalars["Lift"] = lift
        make_instance(name, master, scalars, {"ColorA": hex_to_linear(a), "ColorB": hex_to_linear(b),
                                              "ColorC": hex_to_linear(c)}, folder=ENV)


FIREFLY_CODE = """
float d = length(UV - 0.5) * 2.0;
float shape = (1.0 - smoothstep(0.16, 0.30, d)) + pow(saturate(1.0 - d), 2.0) * 0.35;
// Each firefly breathes slowly with its own phase: 0.2 to 0.45 cycles per second (limit of the game: 3 per second).
float hz = 0.2 + 0.25 * frac(Rand * 7.31);
float pulse = 0.65 + 0.35 * sin(6.28318 * (hz * T + Rand));
pulse = lerp(pulse, 0.8, saturate(Reduce));
float fade = saturate(min(Age, 1.0 - Age) * 5.0);
return Color * (shape * pulse * fade * Intensity);
"""


def build_firefly_material(mpc):
    m = get_material("M_Firefly", ENV)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    m.set_editor_property("used_with_niagara_sprites", True)
    inputs = [
        ("UV", node(m, unreal.MaterialExpressionTextureCoordinate, -900, 0), ""),
        ("T", node(m, unreal.MaterialExpressionTime, -900, 100), ""),
        ("Rand", node(m, unreal.MaterialExpressionParticleRandom, -900, 200), ""),
        ("Age", node(m, unreal.MaterialExpressionParticleRelativeTime, -900, 300), ""),
        ("Color", vector(m, "Color", hex_to_linear("d8ff7a"), -900, 400), ""),
        ("Intensity", scalar(m, "Intensity", 6.0, -900, 580), ""),
        ("Reduce", collection_param(m, mpc, "ReduceFlicker", -900, 700), ""),
    ]
    out = custom(m, FIREFLY_CODE, inputs, F3, -450, 200, "Firefly")
    mel.connect_material_property(out, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m)
    eal.save_loaded_asset(m, only_if_is_dirty=False)
    return m


def rebuild_shared():
    """Only the two shared masters this step changes (dark edge of M_PP_Anime, halo of M_Blade); building all of
    build_materials.py here would also re-save every other material of the folder."""
    builtins.CENIZA_NO_BUILD = True
    try:
        import build_materials
        for build in (build_materials.build_post, build_materials.build_blade):
            eal.save_loaded_asset(build(), only_if_is_dirty=False)
    finally:
        builtins.CENIZA_NO_BUILD = False


def launch_fireflies():
    """Phase 2: NS_Fireflies in the full editor (see build_fireflies.py)."""
    exe = os.path.join(unreal.Paths.engine_dir(), "Binaries", "Win64", "UnrealEditor.exe")
    project = unreal.Paths.convert_relative_path_to_full(unreal.Paths.get_project_file_path())
    script = os.path.join(os.path.dirname(os.path.abspath(__file__)), "build_fireflies.py").replace("\\", "/")
    log = os.path.join(tempfile.gettempdir(), "ceniza_fireflies.log")
    if os.path.isfile(log):
        os.remove(log)
    # Regenerated from scratch: the file is removed before the editor starts (maps keep pointing to the same path, and
    # deleting it from the editor fails while a map refers to it).
    previous = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()),
                            "VFX", "NS_Fireflies.uasset")
    if os.path.isfile(previous):
        os.remove(previous)
    cmd = [exe, project, "-EnablePlugins=CascadeToNiagaraConverter", "-nullrhi", "-nosplash", "-NoSound", "-unattended",
           "-nohmd", "-abslog=" + log, "-ExecCmds=py " + script]
    process = subprocess.Popen(cmd)
    try:
        process.wait(timeout=400)
    except subprocess.TimeoutExpired:
        process.kill()
        raise RuntimeError("La fase de Niagara no termino a tiempo: " + log)
    with open(log, encoding="utf-8", errors="replace") as f:
        lines = [line.strip() for line in f]
    bad = [line for line in lines if "FIREFLIES" in line and "Error" in line or "Traceback" in line]
    if bad or not any("FIREFLIES saved" in line for line in lines):
        raise RuntimeError("NS_Fireflies no se genero (%s): %s" % (log, bad[:5]))
    unreal.log("LUMBRE NS_Fireflies saved")


def run():
    rebuild_shared()
    eal.make_directory(ENV)
    mpc = build_mpc()
    build_instances(build_surface("M_EnvSurface", mpc, False), SURFACES)
    build_instances(build_surface("M_EnvFoliage", mpc, True), LEAVES)
    # Water of the maps: the shared M_Water, calmer and greener.
    make_instance("MI_Env_Water", "/Game/Materials/M_Water", {"Speed": 0.35, "Opacity": 0.85},
                  {"Deep": hex_to_linear("1f5f6e"), "Shallow": hex_to_linear("3f9a92"), "Foam": hex_to_linear("cdeee2")},
                  folder=ENV)
    build_firefly_material(mpc)
    finish_compilation()
    launch_fireflies()
    unreal.log("LUMBRE_MATERIALS done")


run()
