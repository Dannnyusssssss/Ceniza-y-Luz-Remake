"""Imports the scenery of the sanctuary, the well, the gates, the Forest, the puzzles and the other houses (Art/export) to
/Game/Props/Village and /Game/Props/Forest, the trees of the three species to /Game/Props/Nature and the idle clip of the
villagers. Run after build_env_materials.py, import_art.py (SKEL_Twins), import_nature.py and import_village.py:
  ./Scripts/import.ps1 -Script import_scenery.py

The meshes keep their normals, vertex colours and UVs from the file; the _LODn files become the LODs of the main mesh (no
engine reduction, no Nanite, no lightmaps). Materials go by slot name. Only the rocks (one tight convex hull) and the trees
(a capsule around the trunk) get collision of their own; the rest collides through the blocks of the zone.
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
import import_twins as twins  # noqa: E402
import import_village as village  # noqa: E402
builtins.CENIZA_NO_BUILD = _previous
from lumbre_common import (custom, eal, finish_compilation, hex_to_linear, make_instance, node, scalar,  # noqa: E402
                           vector)

ENV = env.ENV
F3 = env.F3
VILLAGE = "/Game/Props/Village"
FOREST = "/Game/Props/Forest"
TEMP = "/Game/Developers/SceneryImport"
CLIP = "A_NpcIdle"

COLUMN = (2500, 5000)
GATE = (2500, 5500)
HOUSE = (3500, 7500)
ROCK = (2000, 4000)
# name -> (folder, distances in cm (game camera) where each following LOD takes over)
MESHES = {
    "SM_SanctuaryColumn": (VILLAGE, COLUMN), "SM_SanctuaryBeam": (VILLAGE, COLUMN), "SM_Altar": (VILLAGE, COLUMN),
    "SM_CrystalA": (VILLAGE, ROCK), "SM_CrystalB": (VILLAGE, ROCK), "SM_Well": (VILLAGE, COLUMN),
    "SM_WellWater": (VILLAGE, ()), "SM_GatePlank": (VILLAGE, GATE), "SM_HouseB": (VILLAGE, HOUSE),
    "SM_HouseC": (VILLAGE, HOUSE), "SM_HouseD": (VILLAGE, HOUSE), "SM_Signpost": (VILLAGE, (1800, 4000)),
    "SM_GatePlankS": (FOREST, GATE), "SM_GatePlankL": (FOREST, GATE), "SM_RockA": (FOREST, (2000,)),
    "SM_RockB": (FOREST, ROCK), "SM_RockC": (FOREST, ROCK), "SM_RuinWallA": (FOREST, COLUMN),
    "SM_RuinWallB": (FOREST, COLUMN), "SM_RuinEnd": (FOREST, COLUMN), "SM_RuinPillar": (FOREST, COLUMN),
    "SM_StandingStone": (FOREST, ROCK), "SM_MushroomsA": (FOREST, (3000,)), "SM_FlowersC": (FOREST, (3200,)),
    "SM_MuralStone": (FOREST, (2500, 5000)), "SM_SwitchStone": (FOREST, (2000, 4000)),
    "SM_PushBlock": (FOREST, (2200, 4500)), "SM_PuzzleSolid": (FOREST, (2500, 5000)),
}
ROCKS = ("SM_RockA", "SM_RockB", "SM_RockC")


# ---------------------------------------------------------------------------
# Materials
# ---------------------------------------------------------------------------

def build_crystal():
    """R: 0 base, 1 tip; G: pale edge; B: facet and occlusion. A soft glow that never changes: no time in the shader."""
    m = nature.lit("M_Crystal")
    color = custom(m, """
float3 c = lerp(BaseColor, TipColor, smoothstep(0.05, 0.95, VC.r));
c = lerp(c, EdgeColor, saturate(VC.g) * 0.65);
return c * lerp(0.35, 1.0, saturate(VC.b));
""", [("VC", nature.vertex_colour(m), ""),
      ("BaseColor", vector(m, "BaseColor", hex_to_linear("3b5cb0"), -1400, 160), ""),
      ("TipColor", vector(m, "TipColor", hex_to_linear("7fe0e8"), -1400, 320), ""),
      ("EdgeColor", vector(m, "EdgeColor", hex_to_linear("e4fbff"), -1400, 480), "")], F3, -900, 200, "Crystal")
    glow = custom(m, "return C * lerp(GlowBase, GlowTip, VC.r);", [
        ("C", color, ""), ("VC", nature.vertex_colour(m, -900, 420), ""),
        ("GlowBase", scalar(m, "GlowBase", 0.25, -900, 560), ""),
        ("GlowTip", scalar(m, "GlowTip", 0.7, -900, 660), "")], F3, -500, 500, "CrystalGlow")
    nature.surface_outputs(m, color, glow)
    nature.finish(m)
    return make_instance("MI_Crystal", m, {"Roughness": 0.45, "Specular": 0.3}, folder=ENV)


def build_water():
    """Still opaque water of the well: darker towards the middle (B) with a few painted glints. Nothing moves."""
    m = nature.lit("M_VillageWater")
    color = custom(m, """
float3 c = lerp(Shore, Deep, smoothstep(0.6, 0.85, VC.b));
float n = Texture2DSample(Noise, NoiseSampler, UV * float2(0.45, 1.3)).g;
return lerp(c, Glint, smoothstep(0.62, 0.66, n) * 0.4);
""", [("UV", node(m, unreal.MaterialExpressionTextureCoordinate, -1400, 0), ""),
      ("VC", nature.vertex_colour(m, -1400, 120), ""),
      ("Noise", env.texture_param(m, "Noise", "T_EnvNoise", -1800, 0), ""),
      ("Shore", vector(m, "Shore", hex_to_linear("4f9a9c"), -1400, 300), ""),
      ("Deep", vector(m, "Deep", hex_to_linear("1f5566"), -1400, 460), ""),
      ("Glint", vector(m, "Glint", hex_to_linear("a8e0dc"), -1400, 620), "")], F3, -900, 200, "Water")
    lift = custom(m, "return C * 0.22;", [("C", color, "")], F3, -500, 500, "WaterLift")
    nature.surface_outputs(m, color, lift)
    nature.finish(m)
    return make_instance("MI_Village_Water", m, {"Roughness": 0.5, "Specular": 0.25}, folder=ENV)


def colours(**values):
    return {k: hex_to_linear(v) for k, v in values.items()}


def build_materials():
    """Returns the materials by slot name for the village and for the Forest."""
    slots = ("Stone", "Wood", "WoodDark", "Plaster", "Roof", "Metal", "Cloth")
    if all(eal.does_asset_exist(ENV + "/MI_Village_" + s) for s in slots):
        surface = village.build_surface()  # rebuilt for the moss; the instances keep their values
        lumbre = {s: unreal.load_asset(ENV + "/MI_Village_" + s) for s in slots}
        for s, name in (("Glass", "MI_Village_Glass"), ("Leaves", "MI_Village_Leaves"), ("Petals", "MI_Village_Petals"),
                        ("Glow", "M_VillageGlow")):
            lumbre[s] = unreal.load_asset(ENV + "/" + name)
        for mi in lumbre.values():
            if isinstance(mi, unreal.MaterialInstanceConstant):
                unreal.MaterialEditingLibrary.update_material_instance(mi)
    else:
        lumbre = village.build_materials()
        surface = unreal.load_asset(ENV + "/M_Village")
    foliage = unreal.load_asset(ENV + "/M_VillageFoliage")

    for name, tones in (("B", ("6c302e", "843a32", "9b4c3b")), ("D", ("94682e", "b0843a", "c89c4a"))):
        lumbre["Roof" + name] = make_instance(
            "MI_Village_Roof" + name, surface, {"Kind": 4.0, "WearGain": 0.25},
            colours(ColorA=tones[0], ColorB=tones[1], ColorC=tones[2]), folder=ENV)
    lumbre["Crystal"] = build_crystal()
    lumbre["Water"] = build_water()

    forest = dict(lumbre)
    # Calmer patches than in the village: the bands of the Forest turn them into hard blotches, and the symbols of the
    # puzzles are painted on these faces.
    forest["Stone"] = make_instance(
        "MI_Forest_Stone", surface, dict(village.NEAR_FAR, Kind=1.0, WearGain=0.3, Mottle=0.45),
        colours(ColorA="6d7577", ColorB="8c948f", ColorC="a5aa9a", MossA="3f7655", MossB="6aa862"), folder=ENV)
    forest["Leaves"] = make_instance(
        "MI_Forest_Vine", foliage, {"Mode": 1.0},
        colours(ColorA="2e6654", ColorB="448260", ColorC="6aa46a", FarColor="3f785a"), folder=ENV)
    forest["Petals"] = make_instance(
        "MI_Forest_Petals", foliage, {"Mode": 2.0, "Lift": 0.4, "FarMix": 0.7},
        colours(ColorA="e6ecfa", ColorB="a795e2", ColorC="6b7ed6", Heart="f2d25c", FarColor="969ac6"), folder=ENV)
    forest["Mushroom"] = mushroom_instance(village.build_surface("M_VillageSink", sink=True))
    return lumbre, forest


def mushroom_instance(master):
    """Three flat tones from stem to cap; they stay apart at a distance (FarFlat 0)."""
    return make_instance(
        "MI_Forest_Mushroom", master, {"Kind": 0.0, "WearGain": 0.0, "AOFloor": 0.6, "Lift": 0.32, "FarFlat": 0.0},
        colours(ColorA="e6dcc4", ColorB="efb080", ColorC="c2485a"), folder=ENV)


# ---------------------------------------------------------------------------
# Meshes
# ---------------------------------------------------------------------------

def import_meshes(lumbre, forest, only=None):
    """only: names to reimport, each keeping the materials it has."""
    lod_tool = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.new_object(unreal.StaticMeshEditorSubsystem)
    for name, (folder, distances) in MESHES.items():
        if only is not None:
            if name not in only:
                continue
            used = village.current_materials(folder + "/" + name)
        else:
            eal.make_directory(folder)
            used = dict(forest if folder == FOREST else lumbre)
            if name in ("SM_HouseB", "SM_HouseD"):
                used["Roof"] = lumbre["Roof" + name[-1]]
        mesh = nature.import_fbx(name, folder)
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
        if distances and not lod_tool.set_lod_screen_sizes(mesh, screens):
            raise RuntimeError("No se pudieron fijar las distancias de LOD de " + name)
        lod_tool.remove_collisions(mesh)
        body = mesh.get_editor_property("body_setup")
        hull = 0
        if name in ROCKS:
            if not lod_tool.set_convex_decomposition_collisions(mesh, 1, 32, 100000):
                raise RuntimeError("No se pudo crear la envolvente de " + name)
            convex = body.get_editor_property("agg_geom").get_editor_property("convex_elems")
            if len(convex) != 1:
                raise RuntimeError("%s tiene %d envolventes" % (name, len(convex)))
            hull = 1
        body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)
        mesh.set_editor_property("light_map_resolution", 4)
        b = mesh.get_bounds()
        o, e = b.origin, b.box_extent
        lods = lod_tool.get_lod_count(mesh)
        unreal.log("SCENERY_MESH %s folder=%s slots=%s lods=%d screens=%s verts=%s hulls=%d min=(%.0f,%.0f,%.0f) max=(%.0f,%.0f,%.0f)" % (
            name, folder, ["%s=%s" % (s.material_slot_name, s.material_interface.get_name()) for s in mesh.static_materials],
            lods, ["%.3f" % s for s in screens],
            [lod_tool.get_number_verts(mesh, i) for i in range(lods)], hull,
            o.x - e.x, o.y - e.y, o.z - e.z, o.x + e.x, o.y + e.y, o.z + e.z))
        eal.save_loaded_asset(mesh, only_if_is_dirty=False)


def import_trees():
    leaves, bark = (unreal.load_asset(ENV + "/" + n) for n in ("M_NatureLeaves", "M_NatureBark"))
    if leaves is None or bark is None:
        raise RuntimeError("Faltan los materiales del arbol: ejecuta import_nature.py")
    nature.import_meshes({"Leaves": leaves, "Bark": bark}, ("SM_TreeA",))
    nature.import_meshes(nature.build_forest(leaves, bark), ("SM_TreeB", "SM_TreeC"))


def import_clip():
    """The idle of the villagers, on the skeleton shared with the twins."""
    skeleton = unreal.load_asset(twins.SKEL_PATH)
    if skeleton is None:
        raise RuntimeError("Falta SKEL_Twins: ejecuta import_art.py")
    twins.import_file(os.path.join(twins.export_dir(), CLIP + ".fbx"), twins.ANIM_DIR, twins.make_pipeline("anim", skeleton))
    anim = unreal.load_asset(twins.ANIM_DIR + "/" + CLIP)
    if not isinstance(anim, unreal.AnimSequence):
        raise RuntimeError("Interchange no creo " + CLIP)
    used = anim.get_editor_property("skeleton")
    if used is None or used.get_path_name().split(".")[0] != twins.SKEL_PATH:
        raise RuntimeError(CLIP + " no esta sobre SKEL_Twins")
    anim.set_editor_property("enable_root_motion", False)
    anim.set_editor_property("loop", True)
    unreal.log("SCENERY_ANIM %s length=%.4f keys=%d loop=%s skeleton=%s" % (
        CLIP, anim.get_editor_property("sequence_length"), anim.get_editor_property("number_of_sampled_keys"),
        anim.get_editor_property("loop"), used.get_name()))
    eal.save_loaded_asset(anim, only_if_is_dirty=False)


def run():
    if os.environ.get("CENIZA_CLIP_ONLY"):  # only the idle of the villagers
        import_clip()
        return
    if os.environ.get("CENIZA_MESHES"):  # only these meshes (comma separated), with the materials they already have
        import_meshes(None, None, os.environ["CENIZA_MESHES"].split(","))
        finish_compilation()
        unreal.log("SCENERY meshes done")
        return
    if os.environ.get("CENIZA_LODS_ONLY"):
        lod_tool = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.new_object(unreal.StaticMeshEditorSubsystem)
        for name, (folder, distances) in MESHES.items():
            nature.set_lod_distances(lod_tool, folder + "/" + name, distances)
        unreal.log("SCENERY LODs done")
        return
    if os.environ.get("CENIZA_SURFACES_ONLY"):  # the two village masters and the mushroom instance, no meshes
        village.build_surface()
        mushroom_instance(village.build_surface("M_VillageSink", sink=True))
        finish_compilation()
        unreal.log("SCENERY surfaces done")
        return
    eal.make_directory(ENV)
    env.build_mpc()
    import_meshes(*build_materials())
    import_trees()
    import_clip()
    finish_compilation()
    unreal.log("SCENERY done")


if not getattr(builtins, "CENIZA_NO_BUILD", False):
    run()
