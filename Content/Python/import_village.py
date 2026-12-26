"""Imports the village models (Art/export, Art/scripts/props/village.py) to /Game/Props/Village and builds their materials.
Also reimports the far hills (/Game/Props/Nature/SM_HillsA). Run after build_env_materials.py (textures, MPC_Ambient) and
import_nature.py (M_Hills):
  ./Scripts/import.ps1 -Script import_village.py

The meshes keep their normals, vertex colours and UVs from the file; the _LODn files become the LODs of the main mesh (no
engine reduction, no Nanite, no collision: the walls and houses collide through the blocks of the zone).

Vertex colour of every slot: G edge wear, B occlusion (0.45 to 1). R: tone of each piece; stripe for Cloth (1 red, 0
cream); potion colour for Glass; Mushroom: 0 stem, 0.55 rim, 1 cap. A of Stone: 1 - moss.
Leaves of the shrub: R wind, G random. Leaves and petals of the rest: R tone (petals: 1 is
the centre of the flower), G wind. UV0 in metres, U along the grain.
"""
import builtins
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
_previous = getattr(builtins, "CENIZA_NO_BUILD", False)
builtins.CENIZA_NO_BUILD = True
import build_env_materials as env  # noqa: E402
import import_nature as nature  # noqa: E402
builtins.CENIZA_NO_BUILD = _previous
from lumbre_common import (custom, eal, finish_compilation, get_material, hex_to_linear, make_instance, mel,  # noqa: E402
                           node, scalar, vector)

DEST = "/Game/Props/Village"
TEMP = "/Game/Developers/VillageImport"
ENV = env.ENV
F3 = env.F3
# name -> distances in cm where each following LOD takes over. Far enough not to be noticed: LOD1 of the flowers changes
# their silhouette. The LODs of the wall keep its stones and joints with less bevel; they differ at the edges of the joints.
MESHES = {
    "SM_WallA": (2500, 4200), "SM_WallB": (2500, 4200), "SM_WallEnd": (2500, 4200),
    "SM_HouseA": (3500, 7500), "SM_Stall": (2800, 6000), "SM_StallGoods": (2200,), "SM_Lantern": (2500,),
    "SM_CurbA": (1800,), "SM_CurbB": (1800,), "SM_CurbC": (1800,),
    "SM_ShrubA": (2500,), "SM_FlowersA": (3200,), "SM_FlowersB": (3200,),
}


# ---------------------------------------------------------------------------
# Materials
# ---------------------------------------------------------------------------

# Kind: 0 plain (metal), 1 stone, 2 wood, 3 plaster, 4 roof tile, 5 cloth, 6 potion glass. The painted detail comes from
# the mipmapped noise texture in UV (metres): it fades evenly with distance.
SURFACE_CODE = """
float2 uv = UV;
float2 gx = ddx(UV), gy = ddy(UV);
#define TAP(su, sv, off) Texture2DSampleGrad(Noise, NoiseSampler, uv * float2(su, sv) + (off), gx * float2(su, sv), gy * float2(su, sv))
int k = (int)round(Kind);
// Tiles are large: their own tone (per vertex, no mipmaps) stays apart much farther than the edge wear and occlusion.
float t = lerp(saturate(VC.r), 0.5, k == 4 ? smoothstep(TileNear, TileFar, foot) * FarFlat : far);
float wear = lerp(VC.g, 0.15, far);
float occ = lerp(VC.b, 0.84, far * 0.85);
float3 c = t < 0.5 ? lerp(ColorA, ColorB, t * 2.0) : lerp(ColorB, ColorC, t * 2.0 - 1.0);
if (k == 1)
{
	float4 a = TAP(0.55, 0.55, 0.0);
	float4 b = TAP(1.3, 1.3, 0.41);
	c *= lerp(1.0, lerp(0.86, 1.1, smoothstep(0.4, 0.6, a.r)), Mottle);
	c = lerp(c, c * float3(0.86, 0.9, 0.82), smoothstep(0.58, 0.68, a.g) * 0.7 * Mottle);  // lichen
	c *= 1.0 - 0.07 * b.b;
	// Painted moss where the model asks for it (vertex alpha below 1; 1 on the walls and houses of the village).
	float3 moss = lerp(MossA, MossB, smoothstep(0.38, 0.62, TAP(2.1, 2.1, 0.13).g));
	c = lerp(c, moss, saturate(1.0 - Moss));
}
else if (k == 2)
{
	float grain = TAP(0.13, 1.7, 0.0).g;
	float line_ = TAP(0.2, 3.6, 0.53).g;
	c *= lerp(0.84, 1.1, smoothstep(0.36, 0.64, grain));
	c *= 1.0 - 0.2 * smoothstep(0.6, 0.7, line_);
}
else if (k == 3)
{
	float a = TAP(0.2, 0.2, 0.0).r;
	float b = TAP(0.6, 0.6, 0.27).g;
	c *= lerp(0.91, 1.05, smoothstep(0.36, 0.64, a));
	c = lerp(c, c * float3(0.9, 0.85, 0.76), smoothstep(0.62, 0.74, b) * 0.6);
}
else if (k == 4)
{
	c *= lerp(0.95, 1.05, smoothstep(0.4, 0.6, TAP(0.7, 0.7, 0.0).r));
	c *= 1.0 - 0.06 * smoothstep(0.55, 0.7, TAP(1.6, 0.5, 0.19).g);
}
else if (k == 5)
{
	c = VC.r > 0.5 ? ColorC : ColorA;
	c *= lerp(0.93, 1.05, smoothstep(0.4, 0.6, TAP(0.5, 0.5, 0.0).r));
}
else if (k == 6)
{
	int i = (int)floor(saturate(VC.r) * 4.999);
	c = i == 0 ? ColorA : (i == 1 ? ColorB : (i == 2 ? ColorC : (i == 3 ? ColorD : ColorE)));
}
c *= 1.0 + WearGain * wear;
c *= lerp(AOFloor, 1.0, saturate((occ - 0.45) / 0.55));
return c;
"""

# Painted shine of the bottles: a steady rim and one soft highlight, no translucency.
GLASS_SHINE = """
float3 n = normalize(N);
float rim = pow(1.0 - saturate(dot(n, V)), 3.0);
float spot = smoothstep(0.93, 0.97, dot(n, normalize(float3(-0.6, -0.5, 0.62))));
return C * (Lift + rim * 0.5) + spot * Shine * float3(1.0, 0.92, 0.8);
"""


def build_surface(name="M_Village", sink=False):
    """sink: a second master for low pieces that are distance culled (mushrooms): they go into the ground as they fade,
    like the flowers. Walls and houses keep the master without any vertex offset."""
    m = nature.lit(name)
    vertex = node(m, unreal.MaterialExpressionVertexColor, -1400, 120)
    inputs = [("UV", node(m, unreal.MaterialExpressionTextureCoordinate, -1400, 0), ""),
              ("VC", vertex, ""), ("Moss", vertex, "A"),
              ("MossA", vector(m, "MossA", hex_to_linear("617a34"), -1700, 120), ""),
              ("MossB", vector(m, "MossB", hex_to_linear("87a046"), -1700, 280), ""),
              ("Noise", env.texture_param(m, "Noise", "T_EnvNoise", -1800, 0), ""),
              ("Kind", scalar(m, "Kind", 0.0, -1400, 300), ""),
              ("WearGain", scalar(m, "WearGain", 0.3, -1400, 380), ""),
              ("Mottle", scalar(m, "Mottle", 1.0, -1700, 440), ""),
              ("AOFloor", scalar(m, "AOFloor", 0.5, -1400, 460), "")]
    inputs += [("TileNear", scalar(m, "TileNear", 3.5, -1700, 600), ""), ("TileFar", scalar(m, "TileFar", 9.0, -1700, 680), "")]
    for i, slot in enumerate(("ColorA", "ColorB", "ColorC", "ColorD", "ColorE")):
        inputs.append((slot, vector(m, slot, hex_to_linear("808080"), -1400, 560 + 180 * i), ""))
    color = custom(m, nature.FAR + SURFACE_CODE, inputs + nature.far_inputs(m, 1.3, 3.6), F3, -900, 200, "VillageSurface")
    emissive = custom(m, "if (Shine <= 0.0) return C * Lift;" + GLASS_SHINE, [
        ("C", color, ""), ("N", node(m, unreal.MaterialExpressionVertexNormalWS, -900, 500), ""),
        ("V", node(m, unreal.MaterialExpressionCameraVectorWS, -900, 600), ""),
        ("Lift", scalar(m, "Lift", 0.22, -900, 700), ""), ("Shine", scalar(m, "Shine", 0.0, -900, 800), "")],
        F3, -500, 500, "VillageLight")
    nature.surface_outputs(m, color, emissive)
    if sink:
        offset = custom(m, "return float3(0.0, 0.0, -SinkCm * (1.0 - Fade));", [
            ("SinkCm", scalar(m, "SinkCm", 65.0, -900, 900), ""),
            ("Fade", node(m, unreal.MaterialExpressionPerInstanceFadeAmount, -900, 980), "")], F3, -500, 900, "Sink")
        mel.connect_material_property(offset, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    return nature.finish(m)


def build_glow():
    """Lit windows and lantern glass: the colour as it shows on screen, unlit and perfectly steady."""
    m = nature.unlit("M_VillageGlow", False)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    color = custom(m, """
float soft = Texture2DSample(Noise, NoiseSampler, UV * 0.9).r;
float3 c = lerp(Edge, Core, smoothstep(0.34, 0.66, soft));
""" + nature.TO_SCENE, [
        ("UV", node(m, unreal.MaterialExpressionTextureCoordinate, -1400, 0), ""),
        ("Noise", env.texture_param(m, "Noise", "T_EnvNoise", -1800, 0), ""),
        nature.colour_param(m, "Core", "f4d87a", 300), nature.colour_param(m, "Edge", "e8ac4c", 460),
        ("Exposure", scalar(m, "Exposure", nature.zones_common.EXPOSURE_SCALE, -1400, 620), "")], F3, -900, 200, "Glow")
    mel.connect_material_property(color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return nature.finish(m)


# Mode 0: the shrub (R wind, G tone). Mode 1: small leaves (R tone, G wind). Mode 2: petals (R tone, 1 = centre; G wind).
FOLIAGE_CODE = """
float t = Mode < 0.5 ? VC.g : VC.r;
float3 c = t < 0.5 ? lerp(ColorA, ColorB, t * 2.0) : lerp(ColorB, ColorC, t * 2.0 - 1.0);
if (Mode > 1.5 && VC.r > 0.975) c = Heart;
c *= lerp(0.55, 1.0, saturate((VC.b - 0.45) / 0.55));
// Far away a clump is one soft colour; petals keep part of theirs: it is what tells the flowers apart.
c = lerp(c, FarColor, far * FarMix);
return c * lerp(0.92, 1.1, saturate(N.z * 0.5 + 0.5));
"""

FOLIAGE_SWAY = """
float a = T * 6.28318 * 0.19 + dot(WP.xy, float2(0.013, 0.019));
float weight = Mode < 0.5 ? VC.r : VC.g;
float3 move = float3(sin(a), sin(a * 0.83 + 1.7) * 0.6, 0.0) * Cm * weight * (1.0 - saturate(Reduce));
// Culled clumps sink into the ground first: no popping.
move.z -= 45.0 * (1.0 - Fade);
return move;
"""


def build_foliage(mpc):
    m = nature.lit("M_VillageFoliage")
    m.set_editor_property("two_sided", True)
    # World space normal: the engine does not flip it on back faces, so both sides of a leaf shade like its mass.
    m.set_editor_property("tangent_space_normal", False)
    normal = node(m, unreal.MaterialExpressionVertexNormalWS, -1400, 120)
    far = nature.far_inputs(m, 0.9, 2.8)
    nature.far_normal(m, normal, far)
    mode = scalar(m, "Mode", 0.0, -1400, 200)
    inputs = [("VC", node(m, unreal.MaterialExpressionVertexColor, -1400, 0), ""), ("N", normal, ""), ("Mode", mode, "")]
    for i, (name, value) in enumerate((("ColorA", "5f8a3c"), ("ColorB", "7d9f40"), ("ColorC", "a9b04a"), ("Heart", "eebb3a"))):
        inputs.append((name, vector(m, name, hex_to_linear(value), -1400, 320 + 180 * i), ""))
    inputs += [("FarColor", vector(m, "FarColor", hex_to_linear("728e3c"), -1400, 1400), ""),
               ("FarMix", scalar(m, "FarMix", 0.85, -1400, 1580), "")]
    color = custom(m, nature.FAR + FOLIAGE_CODE, inputs + far, F3, -900, 200, "VillageLeaves")
    lift = custom(m, "return C * Lift;", [("C", color, ""), ("Lift", scalar(m, "Lift", 0.3, -900, 500), "")], F3, -500, 500,
                  "LeafLift")
    nature.surface_outputs(m, color, lift)
    wind = custom(m, FOLIAGE_SWAY, [("T", node(m, unreal.MaterialExpressionTime, -900, 900), ""),
                                    ("WP", env.world_position(m, -900, 950), ""),
                                    ("VC", node(m, unreal.MaterialExpressionVertexColor, -900, 1000), ""),
                                    ("Mode", mode, ""), ("Cm", scalar(m, "SwayCm", 2.0, -900, 1100), ""),
                                    ("Reduce", env.collection_param(m, mpc, "ReduceMotion", -900, 1200), ""),
                                    ("Fade", node(m, unreal.MaterialExpressionPerInstanceFadeAmount, -900, 1300), "")],
                  F3, -500, 950, "Sway")
    mel.connect_material_property(wind, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    return nature.finish(m)


# Stones, metal and wood turn into their mean sooner than the large roof tiles, plaster and cloth.
NEAR_FAR = {"FarNear": 0.8, "FarFar": 2.4}
# slot -> (kind, three tones, extra scalars). The tones are the ones of the previews, calmed a little for Lumbre.
SURFACES = {
    "Stone": (1, ("8c8377", "b4a48c", "cbbb99"), dict(NEAR_FAR, WearGain=0.3)),
    "Wood": (2, ("8c5a2e", "a9733c", "c29052"), dict(NEAR_FAR, WearGain=0.3, Lift=0.3)),
    "WoodDark": (2, ("55342a", "654034", "7a5040"), dict(NEAR_FAR, WearGain=0.35, Lift=0.3)),
    "Plaster": (3, ("e6d3ae", "e8d6b2", "ead9b8"), {"WearGain": 0.08, "AOFloor": 0.6}),
    "Roof": (4, ("944034", "b0503e", "c66a4c"), {"WearGain": 0.25}),
    "Metal": (0, ("6d6157", "8d7f6a", "b49c6d"), dict(NEAR_FAR, WearGain=0.45)),
    "Cloth": (5, ("ece0c2", "ece0c2", "ad4238"), {"WearGain": 0.1, "AOFloor": 0.6}),
}
GLASS = ("c9443c", "d98a2c", "439752", "3a85b4", "8052ac")


def build_materials():
    mpc = env.build_mpc()
    surface, foliage = build_surface(), build_foliage(mpc)
    materials = {"Glow": build_glow()}
    for slot, (kind, tones, extra) in SURFACES.items():
        scalars = dict({"Kind": float(kind)}, **extra)
        materials[slot] = make_instance("MI_Village_" + slot, surface, scalars,
                                        {"Color" + k: hex_to_linear(v) for k, v in zip("ABC", tones)}, folder=ENV)
    materials["Glass"] = make_instance("MI_Village_Glass", surface, {"Kind": 6.0, "Shine": 0.5, "Lift": 0.3, "WearGain": 0.25},
                                       {"Color" + k: hex_to_linear(v) for k, v in zip("ABCDE", GLASS)}, folder=ENV)
    materials["ShrubLeaves"] = make_instance("MI_Village_Shrub", foliage, {"Mode": 0.0}, folder=ENV)
    materials["Leaves"] = make_instance("MI_Village_Leaves", foliage, {"Mode": 1.0}, folder=ENV)
    materials["Petals"] = make_instance("MI_Village_Petals", foliage, {"Mode": 2.0, "Lift": 0.35, "FarMix": 0.7},
                                        {"ColorA": hex_to_linear("f2e8d4"), "ColorB": hex_to_linear("e88a76"),
                                         "ColorC": hex_to_linear("bd5389"), "FarColor": hex_to_linear("b9927a")}, folder=ENV)
    return materials


# ---------------------------------------------------------------------------
# Meshes
# ---------------------------------------------------------------------------

def current_materials(path):
    """Slot name -> material of a mesh already imported, to reimport it without rebuilding any material."""
    mesh = unreal.load_asset(path)
    if mesh is None:
        raise RuntimeError("Falta " + path)
    return {str(s.material_slot_name): s.material_interface for s in mesh.static_materials}


def import_meshes(materials, only=None):
    """only: names to reimport, each keeping the materials it has."""
    eal.make_directory(DEST)
    lod_tool = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.new_object(unreal.StaticMeshEditorSubsystem)
    for name, distances in MESHES.items():
        if only is not None:
            if name not in only:
                continue
            used = current_materials(DEST + "/" + name)
        else:
            used = dict(materials, Leaves=materials["ShrubLeaves"]) if name == "SM_ShrubA" else materials
        mesh = nature.import_fbx(name, DEST)
        nature.assign(mesh, used)
        nanite = mesh.get_editor_property("nanite_settings")
        nanite.set_editor_property("enabled", False)
        mesh.set_editor_property("nanite_settings", nanite)
        for lod in range(1, len(distances) + 1):
            source = nature.import_fbx("%s_LOD%d" % (name, lod), TEMP)
            nature.assign(source, used)
            if lod_tool.set_lod_from_static_mesh(mesh, lod, source, 0, True) != lod:
                raise RuntimeError("No se pudo poner el LOD %d de %s" % (lod, name))
            eal.delete_asset(TEMP + "/%s_LOD%d" % (name, lod))  # temporary copy made by this script
        nature.merge_slots(mesh, lod_tool)
        radius = mesh.get_bounds().sphere_radius
        screens = [1.0] + [nature.screen_size(radius, d) for d in distances]
        if not lod_tool.set_lod_screen_sizes(mesh, screens):
            raise RuntimeError("No se pudieron fijar las distancias de LOD de " + name)
        # No collision at all, and no lightmaps (all the light is dynamic).
        lod_tool.remove_collisions(mesh)
        mesh.get_editor_property("body_setup").set_editor_property(
            "collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)
        mesh.set_editor_property("light_map_resolution", 4)
        b = mesh.get_bounds()
        o, e = b.origin, b.box_extent
        unreal.log("VILLAGE_MESH %s slots=%s lods=%d screens=%s verts=%s min=(%.0f,%.0f,%.0f) max=(%.0f,%.0f,%.0f)" % (
            name, [str(s.material_slot_name) for s in mesh.static_materials], lod_tool.get_lod_count(mesh),
            ["%.3f" % s for s in screens],
            [lod_tool.get_number_verts(mesh, i) for i in range(lod_tool.get_lod_count(mesh))],
            o.x - e.x, o.y - e.y, o.z - e.z, o.x + e.x, o.y + e.y, o.z + e.z))
        eal.save_loaded_asset(mesh, only_if_is_dirty=False)


def set_lods():
    """Only the LOD distances of the meshes already imported (CENIZA_LODS_ONLY=1); nothing else of them changes."""
    lod_tool = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.new_object(unreal.StaticMeshEditorSubsystem)
    for name, distances in MESHES.items():
        nature.set_lod_distances(lod_tool, DEST + "/" + name, distances)


def run():
    if os.environ.get("CENIZA_MESHES"):  # only these meshes (comma separated), with the materials they already have
        import_meshes(None, os.environ["CENIZA_MESHES"].split(","))
        finish_compilation()
        unreal.log("VILLAGE meshes done")
        return
    if os.environ.get("CENIZA_LODS_ONLY"):
        set_lods()
        unreal.log("VILLAGE LODs done")
        return
    eal.make_directory(ENV)
    import_meshes(build_materials())
    hills = unreal.load_asset(ENV + "/M_Hills")
    if hills is None:
        raise RuntimeError("Falta M_Hills: ejecuta import_nature.py")
    nature.import_meshes({"Hills": hills}, ("SM_HillsA",))
    finish_compilation()
    unreal.log("VILLAGE done")


if not getattr(builtins, "CENIZA_NO_BUILD", False):
    run()
