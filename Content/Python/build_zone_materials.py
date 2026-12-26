"""Materials of the Swamp of Echoes and the Prism Cave. Surfaces reuse the masters of the village and the Forest through
instances; this script only adds what they cannot do:
  M_ZoneGlow       unlit, perfectly steady colour ramp over vertex red (flames, symbols, seals, shadow veil, crack bottom)
  M_CrystalShatter the crystal of the barrier with a mask that eats it away (parameter Dissolve, 0 to 1)
  M_ZoneFx         soft round sprite of the effects, coloured by the particle
and the ground, sky and grass instances of the two zones. It never rebuilds a material of another zone. Run:
  ./Scripts/import.ps1 -Script build_zone_materials.py
(import_zone_props.py calls it). Needs build_env_materials.py, import_nature.py, import_village.py and import_scenery.py.
CENIZA_ZONE_MASKS=0 skips the ground masks (they need BLENDER_EXE).
"""
import builtins
import hashlib
import os
import subprocess
import sys
import tempfile

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
_previous = getattr(builtins, "CENIZA_NO_BUILD", False)
builtins.CENIZA_NO_BUILD = True
import build_env_materials as env  # noqa: E402
import import_nature as nature  # noqa: E402
builtins.CENIZA_NO_BUILD = _previous
import env_textures  # noqa: E402
import zones_common  # noqa: E402
from lumbre_common import (custom, eal, finish_compilation, get_material, hex_to_linear, make_instance, mel,  # noqa: E402
                           node, project_path, scalar, vector)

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


def build_fx_material():
    """Translucent, not additive: overlapping sprites cannot add up to a white flash."""
    m = get_material("M_ZoneFx", ENV)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("used_with_niagara_sprites", True)
    particle = node(m, unreal.MaterialExpressionParticleColor, -900, 0)
    uv = node(m, unreal.MaterialExpressionTextureCoordinate, -900, 300)
    color = custom(m, "float3 c = P;\n" + nature.TO_SCENE, [
        ("P", particle, ""), ("Exposure", scalar(m, "Exposure", zones_common.EXPOSURE_SCALE, -900, 150), "")],
        F3, -500, 0, "FxColour")
    mel.connect_material_property(color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    alpha = custom(m, "float d = length(UV - 0.5) * 2.0; return saturate(A) * (1.0 - smoothstep(Core, 1.0, d));",
                   [("UV", uv, ""), ("A", particle, "A"), ("Core", scalar(m, "Core", 0.35, -900, 450), "")],
                   F1, -500, 300, "FxSoft")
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
    glow = build_glow()

    def surface(name, kind, tones, scalars=None, moss=None):
        values = {"Color" + k: hex_to_linear(v) for k, v in zip("ABC", tones)}
        if moss:
            values.update(colours(MossA=moss[0], MossB=moss[1]))
        return make_instance(name, village, dict({"Kind": float(kind)}, **(scalars or {})), values, folder=ENV)

    def lamp(name, low, mid, high, edge=0.6):
        return make_instance(name, glow, {"EdgeMix": edge}, colours(Low=low, Mid=mid, High=high), folder=ENV)

    def plant(name, mode, tones, heart, far, lift):
        return make_instance(name, foliage, {"Mode": mode, "Lift": lift, "FarMix": 0.7},
                             colours(ColorA=tones[0], ColorB=tones[1], ColorC=tones[2], Heart=heart, FarColor=far), folder=ENV)

    sun = nature.sun_direction()
    swamp = {
        "Stone": surface("MI_Swamp_Stone", 1, ("55665f", "7a8b80", "a3b09c"),
                         dict(FarNear=0.8, FarFar=2.4, WearGain=0.4, Mottle=0.6, Lift=0.26), ("3f6d50", "74965c")),
        "Mud": surface("MI_Swamp_Mud", 1, ("2c3230", "4a4a3c", "6c6749"),
                       dict(FarNear=0.8, FarFar=2.4, WearGain=0.25, Mottle=0.4, Lift=0.24), ("3f6d50", "527f56")),
        "Metal": surface("MI_Swamp_Metal", 0, ("4f5a4e", "7f7a58", "b49c6d"), dict(WearGain=0.45, Lift=0.28)),
        "Bark": make_instance("MI_Swamp_Bark", bark, {}, colours(Base="594b3f", Light="6e5d4c", Groove="42372f"), folder=ENV),
        "TreeLeaves": make_instance("MI_Swamp_TreeLeaves", leaves, {"Lift": 0.55},
                                    dict(colours(Dark="2f6b5c", Mid="3e8068", Light="7f9f58"), SunDir=sun,
                                         Through=(0.6, 1.0, 0.55, 1.0)), folder=ENV),
        "Leaves": plant("MI_Swamp_Reeds", 1.0, ("2f6656", "478262", "7fa05e"), "7fa05e", "478262", 0.3),
        "Petals": plant("MI_Swamp_Cattail", 2.0, ("6a4a34", "8a6040", "b08a58"), "b08a58", "8a6040", 0.3),
        "LilyPetals": plant("MI_Swamp_Lily", 2.0, ("f4e6ee", "e8b4cc", "c97ba6"), "f0cf6a", "d8b4c4", 0.35),
        "Water": make_instance("MI_Swamp_Water", water, {"Roughness": 0.55, "Specular": 0.2},
                               colours(Shore="2f6662", Deep="1f4c54", Glint="356a6c"), folder=ENV),
        "Crystal": make_instance("MI_Swamp_Crystal", crystal, {"GlowBase": 0.35, "GlowTip": 0.85},
                                 colours(BaseColor="2f8f88", TipColor="6fdcc6", EdgeColor="dcfff2"), folder=ENV),
        "Glow": lamp("MI_Swamp_GlowOn", "fff0b8", "ffc65a", "ff8a3a"),
        "GlowOff": surface("MI_Swamp_GlowOff", 0, ("9c9886", "b9b4a0", "cbc6b0"), dict(WearGain=0.2, Lift=0.2, AOFloor=0.8)),
        "GlowFixed": lamp("MI_Swamp_GlowShrine", "e8fff6", "8fe8d0", "4fc0b0"),
        "Grass": make_instance("MI_Swamp_Grass", unreal.load_asset(ENV + "/M_NatureGrass"), {},
                               colours(ColorA="4e7458", ColorB="567e5e", ColorC="668a62", TipA="7a9a66", TipB="8aa86e"), folder=ENV),
    }
    cave = {
        "Stone": surface("MI_Cave_Stone", 1, ("5e5a6c", "767286", "9e9aaa"),
                         dict(FarNear=0.8, FarFar=2.4, WearGain=0.5, Mottle=0.35, Lift=0.3, AOFloor=0.55), ("4a5890", "7894c0")),
        "Metal": surface("MI_Cave_Metal", 0, ("4a4668", "7f76a0", "b8a8d0"), dict(WearGain=0.45, Lift=0.32)),
        "Crystal": make_instance("MI_Cave_Crystal", crystal, {"GlowBase": 0.45, "GlowTip": 0.95, "Roughness": 0.5},
                                 colours(BaseColor="4658c8", TipColor="8f9cf4", EdgeColor="e6dcff"), folder=ENV),
        "Glow": lamp("MI_Cave_GlowHeart", "f4e8ff", "d48cff", "b060f0", 0.5),
        "GlowOn": lamp("MI_Cave_GlowOn", "ffffff", "f4e8ff", "d8b8ff", 0.4),
        "GlowOff": surface("MI_Cave_GlowOff", 0, ("837e9c", "9d98b6", "b4afca"), dict(WearGain=0.2, Lift=0.25, AOFloor=0.8)),
        "Shadow": lamp("MI_Cave_Shadow", "0e0820", "2a1a52", "6a48b0", 0.0),
        "Void": lamp("MI_Cave_Void", "07050f", "07050f", "07050f", 0.0),
    }
    shatter = build_shatter()
    make_instance("MI_Cave_CrystalShatter", shatter, {}, {}, folder=ENV)
    return {"Cienaga": swamp, "Cueva": cave}


# ---------------------------------------------------------------------------
# Ground and sky
# ---------------------------------------------------------------------------

# Runs the mask function of Art/scripts/env_maps.py for the zones it does not list yet, without changing that file.
MASK_WRAPPER = """
import json, os, sys
source, out, data = sys.argv[sys.argv.index("--") + 1:][:3]
code = open(source, encoding="utf-8").read().rsplit("\\nmain()", 1)[0]
space = {"__name__": "env_maps_part"}
exec(compile(code, source, "exec"), space)
for zone in json.load(open(os.path.join(data, "Zones.json"), encoding="utf-8"))["zones"]:
    if zone["id"] in ("Cienaga", "Cueva"):
        space["save_png"](os.path.join(out, "T_EnvMask_%s.png" % zone["id"]), space["zone_mask"](zone))
print("ZONE_MASKS done")
"""


def build_masks():
    blender = os.environ.get("BLENDER_EXE", "").strip('"')
    if not os.path.isfile(blender):
        raise RuntimeError("Falta la variable de entorno BLENDER_EXE (ruta de blender.exe)")
    out = os.path.join(tempfile.gettempdir(), "ceniza_zone_masks")
    os.makedirs(out, exist_ok=True)
    wrapper = os.path.join(out, "zone_masks.py")
    with open(wrapper, "w", encoding="utf-8") as f:
        f.write(MASK_WRAPPER)
    done = subprocess.run([blender, "--background", "--factory-startup", "--python-exit-code", "1", "--python", wrapper, "--",
                           project_path("Art", "scripts", "env_maps.py"), out, project_path("Data")],
                          capture_output=True, text=True, timeout=600)
    if done.returncode != 0 or "ZONE_MASKS done" not in done.stdout:
        raise RuntimeError("Mascaras de zona: " + (done.stdout + done.stderr)[-2000:])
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
        "Cueva": dict(ColorA="544f68", ColorB="5b566f", ColorC="6c6884", PathA="6e6888", PathB="777294", PathC="57526c",
                      StoneA="76728a", StoneB="838096", StoneC="5a566c", MossA="66679a", MossB="7678aa", MossC="4a4670"),
    }
    for zone_id, values in tones.items():
        z = zones[zone_id]
        hx, hy = z["halfX"] + env_textures.MARGIN, z["halfY"] + env_textures.MARGIN
        vectors = colours(**values)
        vectors["MaskRect"] = (-hx, -hy, 2 * hx, 2 * hy)
        scalars = {"StrokeTone": 0.12 if zone_id == "Cienaga" else 0.05, "Lift": 0.22 if zone_id == "Cienaga" else 0.3,
                   "Relief": 0.8 if zone_id == "Cienaga" else 0.35}
        mask = unreal.load_asset(env_textures.TEX + "/T_EnvMask_" + zone_id)
        make_instance("MI_Env_Ground" + zone_id, master, scalars, vectors, {"Mask": mask} if mask else None, folder=ENV)


def build_sky():
    """The painted sky of the village in the colours of the swamp: a heavy teal overcast."""
    master = unreal.load_asset(ENV + "/M_SkyPainted")
    make_instance("MI_Sky_Cienaga", master, {}, colours(Horizon="6fa59c", Middle="4c8480", Zenith="24505a", Glow="a8c8a0",
                                                        CloudLit="72a89e", CloudShade="4c7c7c"), folder=ENV)
    # Never seen (the cave is closed): it only feeds the violet ambient of the sky light.
    make_instance("MI_Sky_Cueva", master, {}, colours(Horizon="5a5278", Middle="4a4468", Zenith="6c6492", Glow="7a62a8",
                                                      CloudLit="5a5278", CloudShade="403a5c"), folder=ENV)


def run():
    eal.make_directory(ENV)
    if os.environ.get("CENIZA_ZONE_MASKS", "1") != "0":
        build_masks()
    surfaces = build_surfaces()
    build_fx_material()
    build_grounds()
    build_sky()
    finish_compilation()
    unreal.log("ZONE_MATERIALS done")
    return surfaces


if not getattr(builtins, "CENIZA_NO_BUILD", False):
    run()
