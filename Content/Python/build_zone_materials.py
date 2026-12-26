"""Materials of the Swamp of Echoes and the Prism Cave. Surfaces reuse the masters of the village and the Forest through
instances; this script only adds what they cannot do:
  M_ZoneGlow       unlit, perfectly steady colour ramp over vertex red (flames, symbols, seals, shadow veil, crack bottom)
  M_CrystalShatter the crystal of the barrier with a mask that eats it away (parameter Dissolve, 0 to 1)
  M_ZoneFx         soft round sprite of the effects, coloured by the particle
  M_ZoneBeam       still shaft of light of the shrines
  M_PP_CharLight   soft fill and rim on the characters, only in the Cave
with the gem, halo and shaft meshes, and the ground, sky and grass instances of the two zones. It never rebuilds a material of another zone. Run:
  ./Scripts/import.ps1 -Script build_zone_materials.py
(import_zone_props.py calls it). Needs build_env_materials.py, import_nature.py, import_village.py and import_scenery.py.
CENIZA_ZONE_MASKS=0 skips the ground masks (they need BLENDER_EXE).
"""
import builtins
import ast
import hashlib
import json
import math
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
_previous = getattr(builtins, "CENIZA_NO_BUILD", False)
builtins.CENIZA_NO_BUILD = True
import build_env_materials as env  # noqa: E402
import import_nature as nature  # noqa: E402
builtins.CENIZA_NO_BUILD = _previous
import env_textures  # noqa: E402
import zones_common  # noqa: E402
from lumbre_common import (MAT_DIR, custom, eal, finish_compilation, get_material, hex_to_linear,  # noqa: E402
                           make_instance, mel, node, project_path, scalar, vector)

ENV = env.ENV
F1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1
F3 = env.F3
ZONES = ("Cienaga", "Cueva")

GLOW_CODE = """
float t = saturate(VC.r);
float3 c = t < 0.5 ? lerp(Low, Mid, t * 2.0) : lerp(Mid, High, t * 2.0 - 1.0);
c = lerp(c, Low, saturate(VC.g) * EdgeMix);
"""


def colours(**values):
    return {k: hex_to_linear(v) for k, v in values.items()}


# Rebuilding an asset rewrites its file even when nothing changes. Masters and meshes made here are only rebuilt when the
# code that makes them changes (signatures below, versioned); instances only when a value differs.
# CENIZA_ZONE_REBUILD=1 rebuilds everything.
SIGNATURES = project_path("Content", "Python", "zone_material_signatures.json")


def once(path, builders, *data):
    """Runs builders[0] unless the asset exists and was made by this same code. Returns the asset."""
    with open(project_path("Content", "Python", "build_zone_materials.py"), encoding="utf-8") as f:
        source = f.read()
    nodes = {n.name: n for n in ast.parse(source).body if isinstance(n, ast.FunctionDef)}
    text = "".join(ast.get_source_segment(source, nodes[f.__name__]) for f in builders) + repr(data)
    signature = hashlib.sha1(text.encode()).hexdigest()
    known = {}
    if os.path.isfile(SIGNATURES):
        with open(SIGNATURES, encoding="utf-8") as f:
            known = json.load(f)
    if os.environ.get("CENIZA_ZONE_REBUILD") != "1" and known.get(path) == signature and eal.does_asset_exist(path):
        return unreal.load_asset(path)
    builders[0]()
    known[path] = signature
    with open(SIGNATURES, "w", encoding="utf-8", newline="\n") as f:
        json.dump(known, f, indent=1, sort_keys=True)
    return unreal.load_asset(path)


def instance(name, parent, scalars=None, vectors=None, textures=None, folder=ENV):
    """make_instance that leaves the file alone when the instance already holds these values."""
    path = folder + "/" + name
    parent = unreal.load_asset(parent) if isinstance(parent, str) else parent
    if eal.does_asset_exist(path):
        mi = unreal.load_asset(path)

        def same(a, b):
            return abs(a - b) <= 1e-4 * max(1.0, abs(b))

        def held(k):
            c = mel.get_material_instance_vector_parameter_value(mi, k)
            return (c.r, c.g, c.b, c.a)

        if (mi.get_editor_property("parent") == parent
                and all(same(mel.get_material_instance_scalar_parameter_value(mi, k), v) for k, v in (scalars or {}).items())
                and all(all(map(same, held(k), unreal.LinearColor(*v).to_tuple())) for k, v in (vectors or {}).items())
                and all(mel.get_material_instance_texture_parameter_value(mi, k) == v for k, v in (textures or {}).items())):
            return mi
    return make_instance(name, parent, scalars, vectors, textures, folder=folder)


def build_glow():
    """The colour as it shows on screen; no time in the shader, so nothing ever flickers."""
    m = nature.unlit("M_ZoneGlow", True)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    color = custom(m, GLOW_CODE + nature.TO_SCENE, [
        ("VC", nature.vertex_colour(m), ""), nature.colour_param(m, "Low", "fff0b8", 200),
        nature.colour_param(m, "Mid", "ffc65a", 360), nature.colour_param(m, "High", "ff8a3a", 520),
        ("EdgeMix", scalar(m, "EdgeMix", 0.6, -1400, 680), ""),
        ("Exposure", scalar(m, "Exposure", zones_common.EXPOSURE_SCALE, -1400, 780), "")], F3, -900, 200, "ZoneGlow")
    mel.connect_material_property(color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return nature.finish(m)


def build_shatter():
    """Same colours as M_Crystal. Dissolve grows from 0 (whole) to 1 (gone): a noise mask over the piece, with a pale rim
    where it is being eaten. The game animates it once; it never blinks."""
    m = nature.lit("M_CrystalShatter")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("two_sided", True)
    color = custom(m, """
float3 c = lerp(BaseColor, TipColor, smoothstep(0.05, 0.95, VC.r));
c = lerp(c, EdgeColor, saturate(VC.g) * 0.65);
return c * lerp(0.35, 1.0, saturate(VC.b));
""", [("VC", nature.vertex_colour(m), ""),
      ("BaseColor", vector(m, "BaseColor", hex_to_linear("4a5fc8"), -1400, 160), ""),
      ("TipColor", vector(m, "TipColor", hex_to_linear("8f8ff0"), -1400, 320), ""),
      ("EdgeColor", vector(m, "EdgeColor", hex_to_linear("e6dcff"), -1400, 480), "")], F3, -900, 200, "Crystal")
    wp = env.world_position(m, -1400, 700)
    noise = env.texture_param(m, "Noise", "T_EnvNoise", -1800, 0)
    dissolve = scalar(m, "Dissolve", 0.0, -1400, 860)
    field = "float n = saturate((Texture2DSample(Noise, NoiseSampler, (WP.xy + WP.z * float2(0.7, -0.6)) / 160.0).g - 0.25) * 2.0);"
    mask = custom(m, field + "return n + 0.001 > Dissolve * 1.002 ? 1.0 : 0.0;",
                  [("WP", wp, ""), ("Noise", noise, ""), ("Dissolve", dissolve, "")], F1, -500, 800, "Eaten")
    mel.connect_material_property(mask, "", unreal.MaterialProperty.MP_OPACITY_MASK)
    glow = custom(m, field + "float rim = Dissolve > 0.0 ? 1.0 - smoothstep(0.0, 0.09, n - Dissolve) : 0.0;"
                  " return C * lerp(0.35, 0.9, VC.r) + rim * 0.45 * float3(0.75, 0.7, 1.0);",
                  [("C", color, ""), ("VC", nature.vertex_colour(m, -900, 420), ""), ("WP", wp, ""), ("Noise", noise, ""),
                   ("Dissolve", dissolve, "")], F3, -500, 500, "ShatterGlow")
    nature.surface_outputs(m, color, glow)
    return nature.finish(m)


FX_COLOUR_CODE = """
float2 p = UV * 2.0 - 1.0;
float d = length(p);
float3 c = P;
if (Shape > 0.5)
{
    // Pale core, the colour of the particle around it and a dark warm edge: it reads over light and over dark.
    float3 pale = lerp(P, float3(0.89, 0.86, 0.74), 0.85);
    float3 ink = P * float3(0.22, 0.09, 0.03);
    float t = d, w = 1.0;
    if (Shape > 2.5) { t = abs(UV.y * 2.0 - 1.0); w = max(lerp(0.15, 1.0, saturate(A)), 0.01); t /= w; }
    if (Shape < 1.5) c = lerp(lerp(pale, P, smoothstep(0.24, 0.32, t)), ink, smoothstep(0.41, 0.45, t) * (1.0 - smoothstep(0.52, 0.56, t)));
    else if (Shape < 2.5) c = lerp(lerp(pale, P, smoothstep(0.73, 0.78, t)), ink, smoothstep(0.86, 0.89, t));
    else c = lerp(lerp(pale, P, smoothstep(0.28, 0.42, t)), ink, smoothstep(0.66, 0.76, t));
}
"""

FX_ALPHA_CODE = """
float2 p = UV * 2.0 - 1.0;
float d = length(p);
float a = saturate(A);
if (Shape < 0.5) return a * (1.0 - smoothstep(Core, 1.0, d));
if (Shape < 1.5)
{
    // A round core inside a four-pointed star.
    float star = pow(abs(p.x), 0.62) + pow(abs(p.y), 0.62);
    return a * max(1.0 - smoothstep(0.50, 0.56, d), 1.0 - smoothstep(0.92, 1.02, star));
}
if (Shape < 2.5) return a * smoothstep(0.60, 0.66, d) * (1.0 - smoothstep(0.93, 1.0, d));
float w = max(lerp(0.15, 1.0, a), 0.01);
return saturate(a * 1.6) * (1.0 - smoothstep(0.86, 1.0, abs(UV.y * 2.0 - 1.0) / w));
"""


def build_fx_material():
    """Translucent, not additive: overlapping sprites cannot add up to a white flash. Shape: 0 soft dot, 1 core with a
    four-pointed star, 2 ring, 3 ribbon that narrows as it fades."""
    m = get_material("M_ZoneFx", ENV)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("two_sided", True)
    m.set_editor_property("used_with_niagara_sprites", True)
    m.set_editor_property("used_with_niagara_ribbons", True)
    particle = node(m, unreal.MaterialExpressionParticleColor, -900, 0)
    uv = node(m, unreal.MaterialExpressionTextureCoordinate, -900, 300)
    shape = scalar(m, "Shape", 0.0, -900, 600)
    color = custom(m, FX_COLOUR_CODE + nature.TO_SCENE, [
        ("P", particle, ""), ("A", particle, "A"), ("UV", uv, ""), ("Shape", shape, ""),
        ("Exposure", scalar(m, "Exposure", zones_common.EXPOSURE_SCALE, -900, 150), "")], F3, -500, 0, "FxColour")
    mel.connect_material_property(color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    alpha = custom(m, FX_ALPHA_CODE, [("UV", uv, ""), ("A", particle, "A"), ("Shape", shape, ""),
                                      ("Core", scalar(m, "Core", 0.35, -900, 450), "")], F1, -500, 300, "FxSoft")
    mel.connect_material_property(alpha, "", unreal.MaterialProperty.MP_OPACITY)
    return nature.finish(m)


def build_surfaces():
    """Returns {zone: {slot: material}}. 'Leaves'/'Petals' differ by family and are given apart (Reed*, Lily*, Tree*)."""
    village = unreal.load_asset(ENV + "/M_Village")
    foliage = unreal.load_asset(ENV + "/M_VillageFoliage")
    water = unreal.load_asset(ENV + "/M_VillageWater")
    leaves = unreal.load_asset(ENV + "/M_NatureLeaves")
    bark = unreal.load_asset(ENV + "/M_NatureBark")
    crystal = unreal.load_asset(ENV + "/M_Crystal")
    if None in (village, foliage, water, leaves, bark, crystal):
        raise RuntimeError("Faltan materiales maestros: ejecuta import_nature.py, import_village.py e import_scenery.py")
    glow = once(ENV + "/M_ZoneGlow", [build_glow], GLOW_CODE, zones_common.EXPOSURE_SCALE)

    def surface(name, kind, tones, scalars=None, moss=None):
        values = {"Color" + k: hex_to_linear(v) for k, v in zip("ABC", tones)}
        if moss:
            values.update(colours(MossA=moss[0], MossB=moss[1]))
        return instance(name, village, dict({"Kind": float(kind)}, **(scalars or {})), values, folder=ENV)

    def lamp(name, low, mid, high, edge=0.6):
        return instance(name, glow, {"EdgeMix": edge}, colours(Low=low, Mid=mid, High=high), folder=ENV)

    def plant(name, mode, tones, heart, far, lift):
        return instance(name, foliage, {"Mode": mode, "Lift": lift, "FarMix": 0.7},
                             colours(ColorA=tones[0], ColorB=tones[1], ColorC=tones[2], Heart=heart, FarColor=far), folder=ENV)

    sun = nature.sun_direction()
    swamp = {
        "Stone": surface("MI_Swamp_Stone", 1, ("55665f", "7a8b80", "a3b09c"),
                         dict(FarNear=0.8, FarFar=2.4, WearGain=0.4, Mottle=0.6, Lift=0.26), ("3f6d50", "74965c")),
        "Mud": surface("MI_Swamp_Mud", 1, ("2c3230", "4a4a3c", "6c6749"),
                       dict(FarNear=0.8, FarFar=2.4, WearGain=0.25, Mottle=0.4, Lift=0.24), ("3f6d50", "527f56")),
        "Metal": surface("MI_Swamp_Metal", 0, ("4f5a4e", "7f7a58", "b49c6d"), dict(WearGain=0.45, Lift=0.28)),
        "Bark": instance("MI_Swamp_Bark", bark, {}, colours(Base="594b3f", Light="6e5d4c", Groove="42372f"), folder=ENV),
        "TreeLeaves": instance("MI_Swamp_TreeLeaves", leaves, {"Lift": 0.55},
                                    dict(colours(Dark="2f6b5c", Mid="3e8068", Light="7f9f58"), SunDir=sun,
                                         Through=(0.6, 1.0, 0.55, 1.0)), folder=ENV),
        "Leaves": plant("MI_Swamp_Reeds", 1.0, ("2f6656", "478262", "7fa05e"), "7fa05e", "478262", 0.3),
        "Petals": plant("MI_Swamp_Cattail", 2.0, ("6a4a34", "8a6040", "b08a58"), "b08a58", "8a6040", 0.3),
        "LilyPetals": plant("MI_Swamp_Lily", 2.0, ("f4e6ee", "e8b4cc", "c97ba6"), "f0cf6a", "d8b4c4", 0.35),
        "Water": instance("MI_Swamp_Water", water, {"Roughness": 0.55, "Specular": 0.2},
                               colours(Shore="2f6662", Deep="1f4c54", Glint="356a6c"), folder=ENV),
        "Crystal": instance("MI_Swamp_Crystal", crystal, {"GlowBase": 0.35, "GlowTip": 0.85},
                                 colours(BaseColor="2f8f88", TipColor="6fdcc6", EdgeColor="dcfff2"), folder=ENV),
        "Glow": lamp("MI_Swamp_GlowOn", "fff0b8", "ffc65a", "ff8a3a"),
        "GlowOff": surface("MI_Swamp_GlowOff", 0, ("c8c6b4", "e2e0cc", "f2f0dc"), dict(WearGain=0.15, Lift=0.42, AOFloor=0.9)),
        "PuzzleStone": surface("MI_Swamp_PuzzleStone", 1, ("0e191c", "182628", "2c3e3a"),
                               dict(FarNear=0.8, FarFar=2.4, WearGain=0.6, Mottle=0.3, Lift=0.1), ("1a3428", "33503a")),
        "PuzzleMetal": surface("MI_Swamp_PuzzleMetal", 0, ("1f241c", "3c3a22", "8a7440"), dict(WearGain=0.45, Lift=0.18)),
        "GemLight": lamp("MI_Swamp_GemLight", "f4fffa", "f4fffa", "f4fffa", 0.0),
        "GemShade": lamp("MI_Swamp_GemShade", "52d8c4", "52d8c4", "52d8c4", 0.0),
        "GlowFixed": lamp("MI_Swamp_GlowShrine", "e8fff6", "8fe8d0", "4fc0b0"),
        "Grass": instance("MI_Swamp_Grass", unreal.load_asset(ENV + "/M_NatureGrass"), {},
                               colours(ColorA="4e7458", ColorB="567e5e", ColorC="668a62", TipA="7a9a66", TipB="8aa86e"), folder=ENV),
    }
    def stone(name, tones, lift=0.38, moss=("263446", "3c5066")):
        return surface(name, 1, tones, dict(FarNear=0.8, FarFar=2.4, WearGain=0.55, Mottle=0.35, Lift=lift, AOFloor=0.5), moss)

    cave = {
        "Stone": stone("MI_Cave_Stone", ("5a5d61", "73777d", "999da2")),
        "StoneCool": stone("MI_Cave_StoneCool", ("505862", "67707d", "8791a0")),
        "StoneWarm": stone("MI_Cave_StoneWarm", ("5e5650", "746a63", "988e82")),
        "PuzzleStone": stone("MI_Cave_PuzzleStone", ("667079", "7f8891", "a4adb6"), 0.34),
        "Slab": stone("MI_Cave_Slab", ("68655e", "7e7a70", "a19b8d"), 0.26),
        "Metal": surface("MI_Cave_Metal", 0, ("34383f", "636a74", "aab2bc"), dict(WearGain=0.45, Lift=0.26)),
        "Crystal": instance("MI_Cave_Crystal", crystal, {"GlowBase": 0.45, "GlowTip": 0.95, "Roughness": 0.5},
                                 colours(BaseColor="2f5ae0", TipColor="7fb4ff", EdgeColor="e4f2ff"), folder=ENV),
        "CrystalPink": instance("MI_Cave_CrystalPink", crystal, {"GlowBase": 0.45, "GlowTip": 0.95, "Roughness": 0.5},
                                     colours(BaseColor="c02f9c", TipColor="ff7ad8", EdgeColor="ffe2f6"), folder=ENV),
        "CrystalOff": instance("MI_Cave_CrystalOff", crystal, {"GlowBase": 0.06, "GlowTip": 0.14, "Roughness": 0.6},
                                    colours(BaseColor="4a5566", TipColor="6c7a90", EdgeColor="a8b4c8"), folder=ENV),
        "Glow": lamp("MI_Cave_GlowHeart", "eef6ff", "8fc0ff", "4f86e8", 0.5),
        "GlowOn": lamp("MI_Cave_GlowOn", "ffffff", "ffffff", "d8e8ff", 0.3),
        "GlowOff": surface("MI_Cave_GlowOff", 0, ("b4b8bc", "d0d3d6", "e6e8ea"), dict(WearGain=0.15, Lift=0.36, AOFloor=0.9)),
        "PrismLight": lamp("MI_Cave_PrismLight", "a8c8f4", "a8c8f4", "a8c8f4", 0.0),
        "PrismShade": lamp("MI_Cave_PrismShade", "4c74c8", "4c74c8", "4c74c8", 0.0),
        "GemLight": lamp("MI_Cave_GemLight", "90b8f0", "90b8f0", "90b8f0", 0.0),
        "GemShade": lamp("MI_Cave_GemShade", "3460c0", "3460c0", "3460c0", 0.0),
        "Shadow": lamp("MI_Cave_Shadow", "0b0b14", "1c1c30", "4c4878", 0.0),
        "Void": lamp("MI_Cave_Void", "05070b", "05070b", "05070b", 0.0),
    }
    shatter = once(ENV + "/M_CrystalShatter", [build_shatter], zones_common.EXPOSURE_SCALE)
    instance("MI_Cave_CrystalShatter", shatter, {}, {}, folder=ENV)
    return {"Cienaga": swamp, "Cueva": cave}


# ---------------------------------------------------------------------------
# Ground and sky
# ---------------------------------------------------------------------------

def build_masks():
    out = env_textures.generate()
    names = ["T_EnvMask_" + z for z in ZONES]
    changed = [n for n in names if not env_textures.same_source(n, os.path.join(out, n + ".png"))]
    if changed:
        env_textures.import_maps(out, changed, clamp=True)


def build_grounds():
    """MI_Env_Ground<zone>: the shared ground material with the palette, mask and extent of each zone."""
    import json

    master = unreal.load_asset(ENV + "/M_EnvGround")
    with open(project_path("Data", "Zones.json"), encoding="utf-8") as f:
        zones = {z["id"]: z for z in json.load(f)["zones"]}
    tones = {
        "Cienaga": dict(ColorA="6a7e5c", ColorB="728664", ColorC="809268", PathA="7c7860", PathB="888266", PathC="605c4c",
                        StoneA="7a8b80", StoneB="8d9c8e", StoneC="55665f", MossA="56766a", MossB="6a8a70", MossC="39564a"),
        "Cueva": dict(ColorA="4c4f55", ColorB="575a60", ColorC="67696f", PathA="55524c", PathB="605c55", PathC="3e3c38",
                      StoneA="8a867b", StoneB="9c968a", StoneC="34373c", MossA="31495a", MossB="3f5a6c", MossC="232c38"),
    }
    for zone_id, values in tones.items():
        z = zones[zone_id]
        hx, hy = z["halfX"] + env_textures.MARGIN, z["halfY"] + env_textures.MARGIN
        vectors = colours(**values)
        vectors["MaskRect"] = (-hx, -hy, 2 * hx, 2 * hy)
        scalars = {"StrokeTone": 0.12 if zone_id == "Cienaga" else 0.05, "Lift": 0.22 if zone_id == "Cienaga" else 0.33,
                   "Relief": 0.8 if zone_id == "Cienaga" else 0.35}
        mask = unreal.load_asset(env_textures.TEX + "/T_EnvMask_" + zone_id)
        instance("MI_Env_Ground" + zone_id, master, scalars, vectors, {"Mask": mask} if mask else None, folder=ENV)
    env_textures.set_zone_ground(tones)  # grid of the block puzzle


def build_sky():
    """The painted sky of the village in the colours of the swamp: a heavy teal overcast."""
    master = unreal.load_asset(ENV + "/M_SkyPainted")
    instance("MI_Sky_Cienaga", master, {}, colours(Horizon="6fa59c", Middle="4c8480", Zenith="24505a", Glow="a8c8a0",
                                                        CloudLit="72a89e", CloudShade="4c7c7c"), folder=ENV)
    # Never seen (the cave is closed): it only feeds the neutral ambient of the sky light.
    instance("MI_Sky_Cueva", master, {}, colours(Horizon="4c5560", Middle="404852", Zenith="646e7c", Glow="6c7886",
                                                      CloudLit="4c5560", CloudShade="363d47"), folder=ENV)


# ---------------------------------------------------------------------------
# Marks of prisms and shrines, contour, light on the characters of the cave
# ---------------------------------------------------------------------------

PROPS = "/Game/Props/Zones"

# Light of the characters of the Cave (custom stencil): a soft fill on what they wear and a cool rim where the surface
# turns away. Added after the bands, in exposed units, so it does not depend on the exposure. Nothing moves or blinks.
CHAR_LIGHT_CODE = """
float3 c = SC0.rgb;
if (Stencil.r < 0.5 || Custom.r > SceneZ.r + 8.0) return c;
float3 n = normalize(Normal.rgb);
float3 v = normalize(Camera - WP);
float facing = saturate(dot(n, v));
float rim = smoothstep(Edge, Edge + 0.12, 1.0 - facing) * saturate(0.55 + 0.45 * n.z);
float fill = 0.6 + 0.4 * saturate(n.z * 0.5 + 0.5);
float3 add = Base.rgb * FillColor * fill + RimColor * rim * (Base.rgb * 0.7 + 0.12);
return c + add / max(View.OneOverPreExposure * Exposure, 1e-4);
"""


def build_char_light():
    m = get_material("M_PP_CharLight")
    m.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    m.set_editor_property("blendable_location", unreal.BlendableLocation.BL_SCENE_COLOR_AFTER_DOF)
    m.set_editor_property("blendable_priority", 1)  # after M_PP_Anime
    inputs = []
    for i, (name, tex) in enumerate((("SC0", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0),
                                     ("SceneZ", unreal.SceneTextureId.PPI_SCENE_DEPTH),
                                     ("Stencil", unreal.SceneTextureId.PPI_CUSTOM_STENCIL),
                                     ("Custom", unreal.SceneTextureId.PPI_CUSTOM_DEPTH),
                                     ("Base", unreal.SceneTextureId.PPI_BASE_COLOR),
                                     ("Normal", unreal.SceneTextureId.PPI_WORLD_NORMAL))):
        inputs.append((name, node(m, unreal.MaterialExpressionSceneTexture, -1400, -500 + 150 * i, scene_texture_id=tex), ""))
    inputs += [("Exposure", node(m, unreal.MaterialExpressionEyeAdaptation, -1400, 420), ""),
               ("WP", env.world_position(m, -1400, 520), ""),
               ("Camera", node(m, unreal.MaterialExpressionCameraPositionWS, -1400, 640), ""),
               ("FillColor", vector(m, "FillColor", (0.62, 0.64, 0.72, 1.0), -1400, 760), ""),
               ("RimColor", vector(m, "RimColor", (1.1, 1.45, 2.0, 1.0), -1400, 920), ""),
               ("Edge", scalar(m, "Edge", 0.55, -1400, 1080), "")]
    out = custom(m, CHAR_LIGHT_CODE, inputs, F3, -700, 100, "CharLight")
    mel.connect_material_property(out, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return nature.finish(m)


def build_beam():
    """Still shaft of light: translucent, fading upwards, towards its silhouette and when the camera comes close (it must
    never veil the screen beside a shrine)."""
    m = get_material("M_ZoneBeam", ENV)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("two_sided", True)
    color = custom(m, "float3 c = Color;\n" + nature.TO_SCENE, [
        nature.colour_param(m, "Color", "bff4e8", 0), ("Exposure", scalar(m, "Exposure", zones_common.EXPOSURE_SCALE, -900, 150), "")],
        F3, -500, 0, "BeamColour")
    mel.connect_material_property(color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    alpha = custom(m, "float f = abs(dot(normalize(N), normalize(V))); return Strength * f * f * pow(saturate(1.0 - UV.y), 1.3)"
                      " * saturate(UV.y * 12.0) * saturate((distance(P, C) - 300.0) / 500.0);",
                   [("N", node(m, unreal.MaterialExpressionVertexNormalWS, -900, 300), ""),
                    ("V", node(m, unreal.MaterialExpressionCameraVectorWS, -900, 400), ""),
                    ("UV", node(m, unreal.MaterialExpressionTextureCoordinate, -900, 500), ""),
                    ("Strength", scalar(m, "Strength", 0.6, -900, 600), ""),
                    ("P", env.world_position(m, -900, 700), ""),
                    ("C", node(m, unreal.MaterialExpressionCameraPositionWS, -900, 800), "")], F1, -500, 300, "BeamAlpha")
    mel.connect_material_property(alpha, "", unreal.MaterialProperty.MP_OPACITY)
    return nature.finish(m)


def build_mesh(name, slots, faces):
    """A static mesh from flat faces: slots = {slot: material}, faces = [(slot, [points], [uvs])], convex, wound as seen
    from outside. Every face has its own vertices (hard edges)."""
    path = PROPS + "/" + name
    if eal.does_asset_exist(path):
        mesh = unreal.load_asset(path)
    else:
        mesh = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, PROPS, unreal.StaticMesh, None)
    materials = []
    for slot, material in slots.items():
        entry = unreal.StaticMaterial()
        entry.set_editor_property("material_interface", unreal.load_asset(material))
        entry.set_editor_property("material_slot_name", slot)
        materials.append(entry)
    mesh.set_editor_property("static_materials", materials)
    desc = mesh.create_static_mesh_description()
    groups = {}
    for slot in slots:
        groups[slot] = desc.create_polygon_group()
        desc.set_polygon_group_material_slot_name(groups[slot], slot)
    for slot, points, uvs in faces:
        corners = []
        for p, uv in zip(points, uvs):
            v = desc.create_vertex()
            desc.set_vertex_position(v, unreal.Vector(*p))
            corners.append(desc.create_vertex_instance(v))
            desc.set_vertex_instance_uv(corners[-1], unreal.Vector2D(*uv), 0)
        for i in range(1, len(corners) - 1):
            desc.create_triangle(groups[slot], [corners[0], corners[i], corners[i + 1]])
    mesh.build_from_static_mesh_descriptions([desc], fast_build=False)
    library = unreal.EditorStaticMeshLibrary
    settings = library.get_lod_build_settings(mesh, 0)
    settings.set_editor_property("recompute_normals", True)
    settings.set_editor_property("recompute_tangents", True)
    library.set_lod_build_settings(mesh, 0, settings)
    eal.save_asset(path, only_if_is_dirty=False)


def outward(points, centre):
    """Orders a face so that the engine sees it from outside of `centre`."""
    a, b, c = (unreal.Vector(*p) for p in points[:3])
    normal = (b - a).cross(c - a)
    mid = unreal.Vector(*[sum(p[i] for p in points) / len(points) for i in range(3)])
    return points if normal.dot(mid - unreal.Vector(*centre)) < 0 else points[::-1]


def build_marks():
    eal.make_directory(PROPS)
    flat = [(0, 0), (1, 0), (0.5, 1), (0, 1)]
    gem = []
    ring = [(30.0 * math.cos(math.pi / 3 * i), 30.0 * math.sin(math.pi / 3 * i), 6.0 * (i % 2)) for i in range(6)]
    for i in range(6):
        a, b = ring[i], ring[(i + 1) % 6]
        for tip, odd in (((0.0, 0.0, 56.0), 0), ((0.0, 0.0, -48.0), 1)):
            gem.append(("Light" if (i + odd) % 2 else "Shade", outward([a, b, tip], (0, 0, 0)), flat[:3]))
    build_mesh("SM_ZoneGem", {"Light": ENV + "/MI_Swamp_GemLight", "Shade": ENV + "/MI_Swamp_GemShade"}, gem)
    halo = []
    for k in range(10):  # ten pointed stones in a ring, with gaps
        a = 2.0 * math.pi * k / 10
        mid, long = a, 0.25 if k % 2 else 0.19

        def at(angle, radius, z):
            return (radius * math.cos(angle), radius * math.sin(angle), z)

        tips = [at(mid - long, 62.0, 0.0), at(mid + long, 62.0, 0.0)]
        belt = [at(mid, 72.0, 0.0), at(mid, 62.0, 9.0), at(mid, 52.0, 0.0), at(mid, 62.0, -9.0)]
        centre = at(mid, 62.0, 0.0)
        for i in range(4):
            for tip in tips:
                halo.append(("Light" if i < 2 else "Shade", outward([belt[i], belt[(i + 1) % 4], tip], centre), flat[:3]))
    lean = math.radians(22.0)  # tilted: seen level it still shows as a ring, not as a bar
    halo = [(slot, [(x, y * math.cos(lean) - z * math.sin(lean), y * math.sin(lean) + z * math.cos(lean)) for x, y, z in pts],
             uvs) for slot, pts, uvs in halo]
    build_mesh("SM_ZoneHalo", {"Light": ENV + "/MI_Swamp_GemLight", "Shade": ENV + "/MI_Swamp_GemShade"}, halo)
    beam, sides = [], 20
    for i in range(sides):
        a, b = 2.0 * math.pi * i / sides, 2.0 * math.pi * (i + 1) / sides
        points = [(85 * math.cos(a), 85 * math.sin(a), 0), (85 * math.cos(b), 85 * math.sin(b), 0),
                  (34 * math.cos(b), 34 * math.sin(b), 850), (34 * math.cos(a), 34 * math.sin(a), 850)]
        uvs = [(i / sides, 0), ((i + 1) / sides, 0), ((i + 1) / sides, 1), (i / sides, 1)]
        ordered = outward(points, (0, 0, 425))
        beam.append(("Beam", ordered, uvs if ordered is points else uvs[::-1]))
    build_mesh("SM_ZoneBeam", {"Beam": ENV + "/MI_Beam_Cienaga"}, beam)


def run():
    eal.make_directory(ENV)
    if os.environ.get("CENIZA_ZONE_MASKS", "1") != "0":
        build_masks()
    surfaces = build_surfaces()
    fx = once(ENV + "/M_ZoneFx", [build_fx_material], FX_COLOUR_CODE, FX_ALPHA_CODE, zones_common.EXPOSURE_SCALE)
    for name, value in (("MI_Fx_Star", 1.0), ("MI_Fx_Ring", 2.0), ("MI_Fx_Ribbon", 3.0)):
        instance(name, fx, {"Shape": value})
    beam = once(ENV + "/M_ZoneBeam", [build_beam], zones_common.EXPOSURE_SCALE)
    instance("MI_Beam_Cienaga", beam, {"Strength": 0.6}, colours(Color="d8fff2"))
    instance("MI_Beam_Cueva", beam, {"Strength": 0.45}, colours(Color="8fbcff"))
    once(PROPS + "/SM_ZoneBeam", [build_marks, build_mesh, outward])  # the three marks are built together
    instance("MI_OutlineProp_Ink", unreal.load_asset(MAT_DIR + "/M_OutlineProp"),
                  {"Round": 0.0, "WidthPx": 3.0, "MaxCm": 9.0}, {"OutlineColor": (0.003, 0.005, 0.007, 1.0)}, folder=MAT_DIR)
    once(MAT_DIR + "/M_PP_CharLight", [build_char_light], CHAR_LIGHT_CODE)
    instance("MI_PP_Anime_Cueva", unreal.load_asset(MAT_DIR + "/M_PP_Anime"), {"MinRatio": 0.42},
                  {"ShadowTint": (0.97, 0.97, 0.99, 1.0)}, folder=MAT_DIR)
    build_grounds()
    build_sky()
    finish_compilation()
    unreal.log("ZONE_MATERIALS done")
    return surfaces


if not getattr(builtins, "CENIZA_NO_BUILD", False):
    run()
