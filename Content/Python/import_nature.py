"""Imports the nature models (Art/export: trees, grass clumps, far hills) to /Game/Props/Nature and builds their materials,
the painted sky of the village and its post-process instance. Run after build_env_materials.py (textures, MPC_Ambient):
  ./Scripts/import.ps1 -Script import_nature.py
Set CENIZA_NATURE_NANITE=1 to build the tree with Nanite (comparison only; the project uses its own LODs).

The meshes keep their normals and vertex colours from the file (R wind weight, G variation or hill plane, B occlusion or
blade height). The _LODn files become the LODs of the main mesh: no engine reduction.
"""
import builtins
import math
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
_previous = getattr(builtins, "CENIZA_NO_BUILD", False)
builtins.CENIZA_NO_BUILD = True
import build_env_materials as env  # noqa: E402
builtins.CENIZA_NO_BUILD = _previous
import fbx_reader  # noqa: E402
import zones_common  # noqa: E402
from lumbre_common import (custom, eal, finish_compilation, get_material, hex_to_linear, link, make_instance, mel,  # noqa: E402
                           node, project_path, scalar, tools, vector)

DEST = "/Game/Props/Nature"
TEMP = "/Game/Developers/NatureImport"
ENV = env.ENV
F3 = env.F3
NANITE = os.environ.get("CENIZA_NATURE_NANITE") == "1"
TREES = ("SM_TreeA", "SM_TreeB", "SM_TreeC")
# Distances in cm (game camera, scale 1, from the centre of the tree) where LOD 1, 2 and 3 take over in the maps, which draw
# trees instanced; they grow and shrink with the scale of each tree. The change is a plain swap: no dithered transition.
TREE_DISTANCES = (2000.0, 3800.0, 6000.0)
# mesh -> screen size of each LOD (empty: single LOD). The trees take theirs from TREE_DISTANCES.
MESHES = {"SM_GrassA": (1.0, 0.07), "SM_GrassB": (1.0, 0.07), "SM_HillsA": ()}
SUN = (-30.0, 55.0)  # zones_common.MOODS["Lumbre"]
FOREST_SUN = (-50.0, 62.0)  # zones_common.MOODS["Bosque"]


def tree_screen_size(bounds, distance):
    """Screen size for an instanced tree. Instances change by the projection alone (1.492) but measured to the edge of their
    group, so the half diagonal of one tree's box is taken off the distance. Measured in game."""
    reach = math.sqrt(bounds.box_extent.x ** 2 + bounds.box_extent.y ** 2 + bounds.box_extent.z ** 2)
    return min(1.492 * bounds.sphere_radius / max(distance - reach, 100.0), 0.95)


def screen_size(radius, distance):
    """Screen size that makes a LOD take over at this distance with the game camera (100 degrees across, 16:9). The factor is
    measured in game (forced LOD against free LOD): the engine changes about 12 % before the projection alone (1.492) says."""
    return min(1.32 * radius / distance, 0.95)


# ---------------------------------------------------------------------------
# Meshes
# ---------------------------------------------------------------------------

def set_lod_distances(lod_tool, path, distances):
    """LOD change distances of an imported mesh; it is saved only when a value changes."""
    mesh = unreal.load_asset(path)
    if mesh is None:
        raise RuntimeError("Falta " + path)
    if not distances:
        return
    radius = mesh.get_bounds().sphere_radius
    screens = [1.0] + [screen_size(radius, d) for d in distances]
    old = list(lod_tool.get_lod_screen_sizes(mesh))
    if len(old) == len(screens) and all(abs(a - b) < 0.0005 for a, b in zip(old, screens)):
        return
    if not lod_tool.set_lod_screen_sizes(mesh, screens):
        raise RuntimeError("No se pudieron fijar las distancias de LOD de " + path)
    unreal.log("LOD %s %s -> %s" % (path, ["%.3f" % v for v in old], ["%.3f" % v for v in screens]))
    eal.save_loaded_asset(mesh, only_if_is_dirty=False)


def import_fbx(name, folder):
    src = project_path("Art", "export", name + ".fbx")
    if not os.path.isfile(src):
        raise RuntimeError("Falta " + src)
    fbx_reader.use_reader_for("static")
    p = unreal.new_object(unreal.InterchangeGenericAssetsPipeline)
    p.set_editor_property("asset_type_sub_folders", False)
    p.set_editor_property("scene_name_sub_folder", False)
    p.set_editor_property("use_source_name_for_asset", True)
    p.material_pipeline.set_editor_property("import_materials", False)
    p.material_pipeline.texture_pipeline.set_editor_property("import_textures", False)
    cm = p.common_meshes_properties
    cm.set_editor_property("vertex_color_import_option", unreal.InterchangeVertexColorImportOption.IVCIO_REPLACE)
    cm.set_editor_property("import_lods", False)
    cm.set_editor_property("recompute_normals", False)
    cm.set_editor_property("recompute_tangents", True)
    cm.set_editor_property("force_all_mesh_as_type", unreal.InterchangeForceMeshType.IFMT_STATIC_MESH)
    mp = p.mesh_pipeline
    mp.set_editor_property("import_static_meshes", True)
    mp.set_editor_property("import_skeletal_meshes", False)
    mp.set_editor_property("build_nanite", NANITE and name == "SM_TreeA")
    mp.set_editor_property("generate_lightmap_u_vs", False)
    mp.set_editor_property("collision", False)
    p.animation_pipeline.set_editor_property("import_animations", False)
    manager = unreal.InterchangeManager.get_interchange_manager_scripted()
    params = unreal.ImportAssetParameters()
    params.is_automated = True
    params.replace_existing = True
    params.set_editor_property("override_pipelines", [unreal.SoftObjectPath(p.get_path_name())])
    manager.import_asset(folder, unreal.InterchangeManager.create_source_data(src), params)
    mesh = unreal.load_asset(folder + "/" + name)
    if not isinstance(mesh, unreal.StaticMesh):
        raise RuntimeError("Interchange no creo la malla " + name)
    return mesh


def trunk_axis(mesh):
    """Centre and radius of the trunk at body height, measured on LOD 0 (the crowns start higher)."""
    desc = mesh.get_static_mesh_description(0)
    xs, ys = [], []
    for i in range(desc.get_vertex_count()):
        vertex = unreal.VertexID()
        vertex.set_editor_property("id_value", i)
        p = desc.get_vertex_position(vertex)
        if 80.0 <= p.z <= 180.0 and math.hypot(p.x, p.y) < 120.0:
            xs.append(p.x)
            ys.append(p.y)
    if not xs:
        raise RuntimeError("No se encontro el tronco de " + mesh.get_name())
    return (min(xs) + max(xs)) / 2.0, (min(ys) + max(ys)) / 2.0, (max(xs) - min(xs) + max(ys) - min(ys)) / 4.0


def trunk_collision(mesh):
    """One capsule around the trunk; the leaves and branches never block anything."""
    x, y, trunk = trunk_axis(mesh)
    radius = min(max(trunk + 5.0, 30.0), 70.0)
    unreal.log("NATURE_TRUNK %s axis=(%.1f,%.1f) radius=%.1f capsule=%.1f" % (mesh.get_name(), x, y, trunk, radius))
    body = mesh.get_editor_property("body_setup")
    capsule = unreal.KSphylElem()
    capsule.set_editor_property("center", unreal.Vector(x, y, 150))
    capsule.set_editor_property("radius", radius)
    capsule.set_editor_property("length", 220.0)
    geom = unreal.KAggregateGeom()
    geom.set_editor_property("sphyl_elems", [capsule])
    body.set_editor_property("agg_geom", geom)
    body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)


def assign(mesh, materials):
    for i, slot in enumerate(mesh.static_materials):
        mesh.set_material(i, materials[str(slot.material_slot_name)])


def merge_slots(mesh, lod_tool):
    """One material slot per name: the LOD copies (and earlier imports) leave repeated ones, and a material override on
    a component would only reach the first."""
    slots = list(mesh.static_materials)
    names = [str(s.material_slot_name) for s in slots]
    for lod in range(lod_tool.get_lod_count(mesh)):
        for section in range(mesh.get_num_sections(lod)):
            index = lod_tool.get_lod_material_slot(mesh, lod, section)
            lod_tool.set_lod_material_slot(mesh, names.index(names[index]), lod, section)
    kept = []
    for i, name in enumerate(names):
        if name not in names[:i]:
            kept.append(slots[i])
    mesh.set_editor_property("static_materials", kept)


def import_meshes(materials, names):
    eal.make_directory(DEST)
    lod_tool = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.new_object(unreal.StaticMeshEditorSubsystem)
    for name in names:
        screens = (1.0,) * (len(TREE_DISTANCES) + 1) if name in TREES else MESHES[name]  # tree sizes: set below
        mesh = import_fbx(name, DEST)
        assign(mesh, materials)
        # Said explicitly: a reimport keeps the setting of the asset that was there.
        nanite = mesh.get_editor_property("nanite_settings")
        nanite.set_editor_property("enabled", NANITE and name == "SM_TreeA")
        mesh.set_editor_property("nanite_settings", nanite)
        for lod in range(1, len(screens)):
            source = import_fbx("%s_LOD%d" % (name, lod), TEMP)
            assign(source, materials)  # same materials, so that the LOD reuses the slots of the main mesh
            if lod_tool.set_lod_from_static_mesh(mesh, lod, source, 0, True) != lod:
                raise RuntimeError("No se pudo poner el LOD %d de %s" % (lod, name))
            eal.delete_asset(TEMP + "/%s_LOD%d" % (name, lod))  # temporary copy made by this script
        merge_slots(mesh, lod_tool)
        if name in TREES:
            screens = [1.0] + [tree_screen_size(mesh.get_bounds(), d) for d in TREE_DISTANCES]
        if screens and not lod_tool.set_lod_screen_sizes(mesh, list(screens)):
            raise RuntimeError("No se pudieron fijar las distancias de LOD de " + name)
        if name in TREES:
            trunk_collision(mesh)
        b = mesh.get_bounds()
        lods = lod_tool.get_lod_count(mesh)
        slots = [str(s.material_slot_name) for s in mesh.static_materials]
        unreal.log("NATURE_MESH %s nanite=%s slots=%s lods=%d screens=%s verts=%s origin=%s extent=%s" % (
            name, mesh.get_editor_property("nanite_settings").get_editor_property("enabled"), slots, lods,
            list(lod_tool.get_lod_screen_sizes(mesh)),
            [lod_tool.get_number_verts(mesh, i) for i in range(lods)], b.origin, b.box_extent))
        eal.save_loaded_asset(mesh, only_if_is_dirty=False)


# ---------------------------------------------------------------------------
# Materials
# ---------------------------------------------------------------------------

SWAY = """
float a = T * 6.28318 * 0.17 + dot(WP.xy, float2(0.006, 0.009));
float3 move = float3(sin(a), sin(a * 0.83 + 1.7) * 0.6, 0.0) * Cm * VC.r * (1.0 - saturate(Reduce));
"""


# Far detail (leaves, joints, tips) is thinner than a pixel and shimmers when the camera moves: the materials blend their
# contrast into the mean colour as the footprint of a pixel grows (cm per pixel: distance and resolution of the view).
FAR = """
float foot = length(WP - Cam) * 2.0 / View.ViewSizeAndInvSize.x;
float far = smoothstep(FarNear, FarFar, foot) * FarFlat;
"""


def far_inputs(m, near_cm, far_cm):
    """Inputs of FAR: footprint in cm per pixel where the blend starts and where it is complete."""
    return [("WP", env.world_position(m, -1400, 900), ""),
            ("Cam", node(m, unreal.MaterialExpressionCameraPositionWS, -1400, 980), ""),
            ("FarNear", scalar(m, "FarNear", near_cm, -1400, 1060), ""),
            ("FarFar", scalar(m, "FarFar", far_cm, -1400, 1140), ""),
            ("FarFlat", scalar(m, "FarFlat", 1.0, -1400, 1220), "")]


def far_normal(m, normal, inputs):
    """Normals of a mass of leaves lean together with the distance, so that the bands of the light do not flicker."""
    out = custom(m, FAR + "return normalize(lerp(N, normalize(N + float3(0.0, 0.0, 1.4)), far));",
                 [("N", normal, "")] + inputs, F3, -900, 0, "FarNormal")
    mel.connect_material_property(out, "", unreal.MaterialProperty.MP_NORMAL)


def sway_inputs(m, mpc, centimetres):
    return [("T", node(m, unreal.MaterialExpressionTime, -900, 900), ""),
            ("WP", env.world_position(m, -900, 950), ""),
            ("VC", node(m, unreal.MaterialExpressionVertexColor, -900, 1000), ""),
            ("Cm", scalar(m, "SwayCm", centimetres, -900, 1100), ""),
            ("Reduce", env.collection_param(m, mpc, "ReduceMotion", -900, 1200), "")]


def lit(name):
    m = get_material(name, ENV)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    return m


def surface_outputs(m, color, emissive):
    mel.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(scalar(m, "Roughness", 0.92, -500, 0), "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(scalar(m, "Specular", 0.15, -500, 80), "", unreal.MaterialProperty.MP_SPECULAR)
    mel.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)


def finish(m):
    mel.recompile_material(m)
    eal.save_loaded_asset(m, only_if_is_dirty=False)
    return m


def sun_direction():
    p, y = math.radians(SUN[0]), math.radians(SUN[1])
    return (-math.cos(p) * math.cos(y), -math.cos(p) * math.sin(y), -math.sin(p), 0.0)  # towards the sun


def vertex_colour(m, x=-1400, y=0):
    return node(m, unreal.MaterialExpressionVertexColor, x, y)


def build_leaves(mpc):
    m = lit("M_NatureLeaves")
    m.set_editor_property("two_sided", True)
    # World space normal: the engine does not flip it on back faces, so both sides of a leaf shade like its mass.
    m.set_editor_property("tangent_space_normal", False)
    normal = node(m, unreal.MaterialExpressionVertexNormalWS, -1400, 120)
    far = far_inputs(m, 0.9, 3.0)
    far_normal(m, normal, far)
    color = custom(m, FAR + """
float3 c = lerp(Dark, Mid, smoothstep(0.28, 0.42, VC.g));
c = lerp(c, Light, smoothstep(0.68, 0.82, VC.g));
c = lerp(Dark * 0.95, c, smoothstep(0.45, 0.85, VC.b));
float speck = Texture2DSample(Noise, NoiseSampler, (WP.xy + WP.z * float2(0.7, -0.5)) / 210.0).g;
c *= lerp(0.86, 1.14, smoothstep(0.38, 0.62, speck));
c = lerp(c, lerp(Dark, Mid, 0.8), far * 0.85);
return c * lerp(0.9, 1.12, saturate(N.z * 0.5 + 0.5));
""", far + [("VC", vertex_colour(m), ""), ("N", normal, ""),
      ("Noise", env.texture_param(m, "Noise", "T_EnvNoise", -1800, 0), ""),
      ("Dark", vector(m, "Dark", hex_to_linear("58743c"), -1400, 300), ""),
      ("Mid", vector(m, "Mid", hex_to_linear("6c8842"), -1400, 460), ""),
      ("Light", vector(m, "Light", hex_to_linear("829444"), -1400, 620), "")], F3, -900, 200, "Leaves")
    # Sun through the leaves when looking towards it, plus the usual share of own colour in the shade.
    glow = custom(m, "float back = pow(saturate(dot(-V, normalize(SunDir.xyz))), 3.0);"
                     " return C * (Lift + Through.rgb * back * VC.b);",
                  [("C", color, ""), ("V", node(m, unreal.MaterialExpressionCameraVectorWS, -900, 500), ""),
                   ("SunDir", vector(m, "SunDir", sun_direction(), -900, 600), "RGBA"),
                   ("Through", vector(m, "Through", (1.3, 1.1, 0.25, 1.0), -900, 760), "RGBA"),
                   ("VC", vertex_colour(m, -900, 420), ""), ("Lift", scalar(m, "Lift", 0.55, -900, 850), "")],
                  F3, -500, 500, "LeafLight")
    surface_outputs(m, color, glow)
    wind = custom(m, SWAY + "return move;", sway_inputs(m, mpc, 6.0), F3, -500, 950, "Sway")
    mel.connect_material_property(wind, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    return finish(m)


def build_bark():
    m = lit("M_NatureBark")
    color = custom(m, """
float2 uv = float2(UV.x * 2.0, UV.y * 0.3);  // U repeats every half metre
float s = Texture2DSample(Noise, NoiseSampler, uv).g;
float3 c = lerp(Base, Light, smoothstep(0.52, 0.6, s));
c = lerp(c, Groove, 1.0 - smoothstep(0.34, 0.44, s));
return c * (0.82 + 0.18 * VC.b);
""", [("UV", node(m, unreal.MaterialExpressionTextureCoordinate, -1400, 0), ""), ("VC", vertex_colour(m, -1400, 120), ""),
      ("Noise", env.texture_param(m, "Noise", "T_EnvNoise", -1800, 0), ""),
      ("Base", vector(m, "Base", hex_to_linear("7a5c46"), -1400, 300), ""),
      ("Light", vector(m, "Light", hex_to_linear("8c6c52"), -1400, 460), ""),
      ("Groove", vector(m, "Groove", hex_to_linear("634a3c"), -1400, 620), "")], F3, -900, 200, "Bark")
    lift = node(m, unreal.MaterialExpressionMultiply, -500, 300, const_b=0.28)
    link(color, lift, "A")
    surface_outputs(m, color, lift)
    return finish(m)


def build_grass(mpc):
    m = lit("M_NatureGrass")
    m.set_editor_property("two_sided", True)
    m.set_editor_property("tangent_space_normal", False)
    far = far_inputs(m, 0.4, 1.4)
    normal = custom(m, FAR + "return normalize(lerp(float3(0.0, 0.0, 1.0), N, VC.b * 0.3 * (1.0 - far)));",
                    [("N", node(m, unreal.MaterialExpressionVertexNormalWS, -1400, 120), ""),
                     ("VC", vertex_colour(m), "")] + far, F3, -900, 0, "GrassNormal")
    mel.connect_material_property(normal, "", unreal.MaterialProperty.MP_NORMAL)
    (a, b, c), _ = env.GROUNDS["MI_Env_Grass"]
    # The base is exactly the ground under it (same code and texture); only the upper part gets lighter.
    color = custom(m, FAR + env.GRASS_TONE_CODE + """
float3 ground = grass * (0.94 + 0.12 * macro);
float3 tip = lerp(TipA, TipB, lerp(VC.g, 0.5, far)) * (0.94 + 0.12 * macro);
return lerp(ground, tip, lerp(smoothstep(0.1, 1.0, VC.b), 0.2, far * 0.85));
""", far + [("VC", vertex_colour(m, -1400, 380), ""),
      ("ColorA", vector(m, "ColorA", hex_to_linear(a), -1400, 500), ""),
      ("ColorB", vector(m, "ColorB", hex_to_linear(b), -1400, 660), ""),
      ("ColorC", vector(m, "ColorC", hex_to_linear(c), -1400, 820), ""),
      ("TipA", vector(m, "TipA", hex_to_linear("95a44e"), -1400, 980), ""),
      ("TipB", vector(m, "TipB", hex_to_linear("a6af58"), -1400, 1140), ""),
      ("Noise", env.texture_param(m, "Noise", "T_EnvNoise", -1800, 0), "")], F3, -900, 200, "GrassColour")
    # Same own light as the ground at the base; a little more above, where the clump shades itself.
    lift = custom(m, FAR + "return C * lerp(0.22, 0.32, lerp(smoothstep(0.1, 0.8, VC.b), 0.2, far));",
                  [("C", color, ""), ("VC", vertex_colour(m, -900, 420), "")] + far, F3, -500, 300, "GrassLift")
    surface_outputs(m, color, lift)
    # Far clumps shrink into the ground before they are culled: no popping.
    wind = custom(m, SWAY + "move.z -= VC.b * 45.0 * (1.0 - Fade);\nreturn move;",
                  sway_inputs(m, mpc, 4.0) + [("Fade", node(m, unreal.MaterialExpressionPerInstanceFadeAmount, -900, 1300), "")],
                  F3, -500, 950, "Sway")
    mel.connect_material_property(wind, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    return finish(m)


def unlit(name, two_sided):
    m = get_material(name, ENV)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", two_sided)
    return m


# Radiance that shows as a given linear colour (inverse of the tone curve; same as zones_common.screen_colour).
TO_SCENE = "c = min(c, 0.89 * 0.985); return pow(3.65 * c / (0.89 - c), 1.0 / 1.68) / Exposure;"


def colour_param(m, name, hex_colour, y):
    return (name, vector(m, name, hex_to_linear(hex_colour), -1400, y), "")


def build_hills():
    m = unlit("M_Hills", True)
    # Three planes (G: 0 near groves, 0.5, 1 far), two flat tones each, melting into the haze towards their foot.
    color = custom(m, """
float mid = step(0.25, VC.g), far = step(0.75, VC.g);
// Clumps of trees painted over each plane, larger the farther it is.
float2 q = float2(atan2(WP.y, WP.x) * 11.0, WP.z / lerp(520.0, 1100.0, VC.g));
float clump = Texture2DSample(Noise, NoiseSampler, q * 0.8).r;
float lit = smoothstep(0.1, 0.45, dot(normalize(N), normalize(SunDir.xyz)) + (clump - 0.55) * lerp(1.1, 0.35, VC.g));
float3 sh = lerp(lerp(NearShade, MidShade, mid), FarShade, far);
float3 su = lerp(lerp(NearLit, MidLit, mid), FarLit, far);
float3 c = lerp(sh, su, lit);
float h = smoothstep(-100.0, lerp(420.0, 1700.0, VC.g), WP.z);
c = lerp(Haze, c, lerp(0.6, 1.0, h));
""" + TO_SCENE, [
        ("VC", vertex_colour(m), ""), ("N", node(m, unreal.MaterialExpressionVertexNormalWS, -1400, 120), ""),
        ("WP", env.world_position(m, -1400, 240), ""),
        ("SunDir", vector(m, "SunDir", sun_direction(), -1400, 360), "RGBA"),
        ("Noise", env.texture_param(m, "Noise", "T_EnvNoise", -1800, 0), ""),
        colour_param(m, "NearShade", "4c6444", 520), colour_param(m, "NearLit", "76863f", 680),
        colour_param(m, "MidShade", "587a74", 840), colour_param(m, "MidLit", "76927a", 1000),
        colour_param(m, "FarShade", "8290b0", 1160), colour_param(m, "FarLit", "98a2bc", 1320),
        colour_param(m, "Haze", "e9c6ac", 1480),
        ("Exposure", scalar(m, "Exposure", zones_common.EXPOSURE_SCALE, -1400, 1640), "")], F3, -900, 200, "Hills")
    mel.connect_material_property(color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return finish(m)


def build_sky():
    """Still painted sky: peach horizon to clear blue, soft clouds, dithered against banding."""
    m = unlit("M_SkyPainted", True)
    m.set_editor_property("is_sky", True)
    color = custom(m, """
float3 d = normalize(WP - Cam);
float up = saturate(d.z);
float3 c = lerp(Horizon, Middle, smoothstep(0.0, 0.2, up));
c = lerp(c, Zenith, smoothstep(0.12, 0.75, up));
// A little warmer around the sun.
float side = saturate(dot(normalize(float3(d.xy, 0.0001)), normalize(float3(SunDir.xy, 0.0001))));
c = lerp(c, Glow, side * side * side * (1.0 - smoothstep(0.0, 0.35, up)) * 0.55);
// Clouds: long soft shapes with a lit top and a mauve belly, fixed in the sky.
float2 uv = d.xy / (up + 0.22) * float2(0.3, 0.48);
float n = Texture2DSample(Noise, NoiseSampler, uv).r * 0.72 + Texture2DSample(Noise, NoiseSampler, uv * 2.7 + 0.31).g * 0.28;
float below = Texture2DSample(Noise, NoiseSampler, uv * 1.0 + d.xy * 0.016 / (up + 0.22)).r * 0.72
    + Texture2DSample(Noise, NoiseSampler, (uv * 1.0 + d.xy * 0.016 / (up + 0.22)) * 2.7 + 0.31).g * 0.28;
float cover = smoothstep(0.545, 0.6, n) * smoothstep(0.04, 0.16, up) * (1.0 - smoothstep(0.55, 0.85, up));
float3 cloud = lerp(CloudShade, CloudLit, smoothstep(0.54, 0.64, below));
c = lerp(c, cloud, cover * 0.85);
float2 s = frac(Parameters.SvPosition.xy * float2(0.06711056, 0.00583715));
c = max(c + (frac(52.9829189 * frac(s.x + s.y)) - 0.5) * 0.006, 0.0);
""" + TO_SCENE, [
        ("WP", env.world_position(m, -1400, 0), ""),
        ("Cam", node(m, unreal.MaterialExpressionCameraPositionWS, -1400, 120), ""),
        ("SunDir", vector(m, "SunDir", sun_direction(), -1400, 240), "RGBA"),
        ("Noise", env.texture_param(m, "Noise", "T_EnvNoise", -1800, 0), ""),
        colour_param(m, "Horizon", "f3c8a2", 420), colour_param(m, "Middle", "bcd5e4", 580),
        colour_param(m, "Zenith", "568cc9", 740), colour_param(m, "Glow", "ffd9a0", 900),
        colour_param(m, "CloudLit", "f4e2d2", 1060), colour_param(m, "CloudShade", "c9b6c8", 1220),
        ("Exposure", scalar(m, "Exposure", zones_common.EXPOSURE_SCALE, -1400, 1400), "")], F3, -900, 200, "PaintedSky")
    mel.connect_material_property(color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return finish(m)


def build_forest(leaves, bark):
    """Blue-green leaves and cool bark for the trees of the Forest, lit from its sun, and an autumn variant. Returns the
    materials by slot name."""
    p, y = math.radians(FOREST_SUN[0]), math.radians(FOREST_SUN[1])
    sun = (-math.cos(p) * math.cos(y), -math.cos(p) * math.sin(y), -math.sin(p), 0.0)

    def leaf(name, dark, mid, light, through):
        return make_instance(name, leaves, vectors={"Dark": hex_to_linear(dark), "Mid": hex_to_linear(mid),
                                                    "Light": hex_to_linear(light), "SunDir": sun, "Through": through},
                             folder=ENV)

    green = leaf("MI_Forest_Leaves", "2b5a56", "3b7766", "579672", (0.45, 1.1, 0.7, 1.0))
    leaf("MI_Forest_LeavesAutumn", "74463a", "a2643a", "c48c48", (1.2, 0.85, 0.3, 1.0))
    trunk = make_instance("MI_Forest_Bark", bark, vectors={"Base": hex_to_linear("5e5553"), "Light": hex_to_linear("726964"),
                                                           "Groove": hex_to_linear("463e43")}, folder=ENV)
    return {"Leaves": green, "Bark": trunk}


def run():
    eal.make_directory(ENV)
    mpc = env.build_mpc()
    leaves = build_leaves(mpc)
    bark = build_bark()
    materials = {"Leaves": leaves, "Bark": bark, "Grass": build_grass(mpc), "Hills": build_hills()}
    make_instance("MI_Tree_LeavesGold", leaves, vectors={"Dark": hex_to_linear("8a6430"), "Mid": hex_to_linear("ab8036"),
                                                         "Light": hex_to_linear("c99c42")}, folder=ENV)
    build_sky()
    # The bands of the post-process end before the hills in the village: their flat colours stay as painted.
    make_instance("MI_PP_Anime_Lumbre", "/Game/Materials/M_PP_Anime", {"FarStart": 4500.0, "FarEnd": 6500.0, "WorldBands": 0.5})
    import_meshes(materials, ("SM_TreeA",) + tuple(MESHES))
    import_meshes(build_forest(leaves, bark), ("SM_TreeB", "SM_TreeC"))
    finish_compilation()
    unreal.log("NATURE done (nanite=%s)" % NANITE)


if not getattr(builtins, "CENIZA_NO_BUILD", False):
    run()
