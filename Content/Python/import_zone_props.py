"""Imports the pieces of the Swamp of Echoes and the Prism Cave (Art/export) to /Game/Props/Swamp and /Game/Props/Cave,
with their materials (build_zone_materials.py), LODs, LOD distances and collision. No Nanite, no engine reduction.
  ./Scripts/import.ps1 -Script import_zone_props.py
Only the meshes that are missing, or whose FBX (or one of its LODs) is newer than the asset, are imported: importing an
unchanged mesh still rewrites its file. CENIZA_MESHES=a,b reimports those meshes, keeping the materials they have.

Collision (the walls, ruins, shores and cracks collide through the blocks of the zone data):
  trees                 one capsule around the trunk
  column, torch, prism, shrine   one capsule around the shaft
  big stalagmites and large and medium crystals   one convex hull
  everything else       none
The barrier and the shadow gate are closed by the gates of the data, so they have no collision of their own.
"""
import builtins
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
_previous = getattr(builtins, "CENIZA_NO_BUILD", False)
builtins.CENIZA_NO_BUILD = True
import build_zone_materials as zm  # noqa: E402
import import_nature as nature  # noqa: E402
import import_village as village  # noqa: E402
builtins.CENIZA_NO_BUILD = _previous
from lumbre_common import eal, finish_compilation, project_path  # noqa: E402

SWAMP = "/Game/Props/Swamp"
CAVE = "/Game/Props/Cave"
TEMP = "/Game/Developers/ZoneImport"
MID = (3500,)
BIG = (4000,)
WALL = (4500,)
TREE = "tree"

# name -> distances in cm (game camera) where each following LOD takes over (docs/ART.md).
SWAMP_MESHES = {
    "SM_SwampTreeA": TREE, "SM_SwampTreeB": TREE, "SM_SwampRootsA": (2500,), "SM_SwampRootsB": (2500,),
    "SM_ReedsA": (2200,), "SM_ReedsB": (), "SM_LilyPadsA": (), "SM_LilyPadsB": (), "SM_SwampShoreA": MID,
    "SM_SwampShoreB": MID, "SM_SwampShoreCorner": MID, "SM_SwampWater": (), "SM_PuzzleTorch": BIG, "SM_TorchFlame": (),
    "SM_MarkSun": (), "SM_MarkMoon": (), "SM_MarkStar": (), "SM_AbilityShrine": BIG,
}
CAVE_MESHES = dict({"SM_CaveWall" + n: WALL for n in ("A", "B", "Corner", "End")}, **{
    "SM_CaveArch": WALL, "SM_CaveRidge": WALL, "SM_CaveCeilingA": WALL, "SM_CaveCeilingB": WALL, "SM_CaveColumn": BIG,
    "SM_StalagmitesA": (), "SM_StalagmitesB": (), "SM_StalactitesA": (), "SM_StalactitesB": (),
    "SM_CrackEdgeA": MID, "SM_CrackEdgeB": MID, "SM_CrackCorner": MID, "SM_PuzzlePrism": BIG,
    "SM_CaveCrystalS": (), "SM_CaveCrystalM": MID, "SM_CaveCrystalL": BIG, "SM_CrystalBarrier": (5000,),
    "SM_ShadowGate": BIG}, **{"SM_CrystalBarrierP%d" % i: () for i in range(1, 9)})
# Extra pieces of the walls and the floor of the cave.
CAVE_EXTRA = {"SM_CaveWallC": WALL, "SM_CaveWallD": WALL, "SM_CaveBoulder": MID, "SM_CaveFloorSlabA": (2500,),
              "SM_CaveFloorSlabB": (2500,), "SM_CaveFloorSlabC": (2500,)}
CAPSULES = {"SM_CaveColumn": (95.0, 900.0), "SM_PuzzleTorch": (48.0, 250.0), "SM_PuzzlePrism": (48.0, 260.0),
            "SM_AbilityShrine": (80.0, 200.0)}  # radius, height
HULLS = ("SM_StalagmitesA", "SM_CaveCrystalM", "SM_CaveCrystalL")


def slots_of(name, materials):
    """Slot name -> material of one piece: the same slot means something else from one family to another."""
    if name in SWAMP_MESHES:
        used = dict(materials["Cienaga"])
        if name.startswith("SM_SwampTree"):
            used["Leaves"] = used["TreeLeaves"]
        if name.startswith("SM_LilyPads"):
            used["Petals"] = used["LilyPetals"]
        if name == "SM_AbilityShrine":
            used["Glow"] = used["GlowFixed"]
    else:
        used = dict(materials["Cueva"])
        if name == "SM_ShadowGate":
            used["Glow"] = used["GlowOn"]
        if name.startswith("SM_Mark"):
            used["Glow"] = used["GlowOn"]
    return used


def capsule(mesh, radius, height):
    body = mesh.get_editor_property("body_setup")
    element = unreal.KSphylElem()
    element.set_editor_property("center", unreal.Vector(0, 0, height / 2.0))
    element.set_editor_property("radius", radius)
    element.set_editor_property("length", max(height - 2.0 * radius, 1.0))
    geom = unreal.KAggregateGeom()
    geom.set_editor_property("sphyl_elems", [element])
    body.set_editor_property("agg_geom", geom)


def import_one(name, folder, distances, used, lod_tool):
    mesh = nature.import_fbx(name, folder)
    nature.assign(mesh, used)
    nanite = mesh.get_editor_property("nanite_settings")
    nanite.set_editor_property("enabled", False)
    mesh.set_editor_property("nanite_settings", nanite)
    lods = 1
    while os.path.isfile(project_path("Art", "export", "%s_LOD%d.fbx" % (name, lods))):
        source = nature.import_fbx("%s_LOD%d" % (name, lods), TEMP)
        nature.assign(source, used)
        if lod_tool.set_lod_from_static_mesh(mesh, lods, source, 0, True) != lods:
            raise RuntimeError("No se pudo poner el LOD %d de %s" % (lods, name))
        eal.delete_asset(TEMP + "/%s_LOD%d" % (name, lods))  # temporary copy made by this script
        lods += 1
    nature.merge_slots(mesh, lod_tool)
    wanted = nature.TREE_DISTANCES if distances == TREE else distances
    if lods != len(wanted) + 1:
        raise RuntimeError("%s tiene %d LOD y %d distancias" % (name, lods, len(wanted)))
    radius = mesh.get_bounds().sphere_radius
    if distances == TREE:  # drawn instanced, like the other trees
        screens = [1.0] + [nature.tree_screen_size(mesh.get_bounds(), d) for d in wanted]
    else:
        screens = [1.0] + [nature.screen_size(radius, d) for d in wanted]
    if wanted and not lod_tool.set_lod_screen_sizes(mesh, screens):
        raise RuntimeError("No se pudieron fijar las distancias de LOD de " + name)
    lod_tool.remove_collisions(mesh)
    if distances == TREE:
        nature.trunk_collision(mesh)
    elif name in CAPSULES:
        capsule(mesh, *CAPSULES[name])
    elif name in HULLS:
        if not lod_tool.set_convex_decomposition_collisions(mesh, 1, 24, 100000):
            raise RuntimeError("No se pudo crear la envolvente de " + name)
    mesh.get_editor_property("body_setup").set_editor_property(
        "collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)
    mesh.set_editor_property("light_map_resolution", 4)
    b = mesh.get_bounds()
    o, e = b.origin, b.box_extent
    unreal.log("ZONE_MESH %s slots=%s lods=%d screens=%s verts=%s min=(%.0f,%.0f,%.0f) max=(%.0f,%.0f,%.0f)" % (
        name, ["%s=%s" % (s.material_slot_name, s.material_interface.get_name()) for s in mesh.static_materials],
        lods, ["%.3f" % s for s in screens], [lod_tool.get_number_verts(mesh, i) for i in range(lods)],
        o.x - e.x, o.y - e.y, o.z - e.z, o.x + e.x, o.y + e.y, o.z + e.z))
    eal.save_loaded_asset(mesh, only_if_is_dirty=False)


def outdated(name, folder):
    """True if the mesh is missing or older than its FBX files."""
    asset = project_path(*("Content" + folder[len("/Game"):]).split("/"), name + ".uasset")
    if not os.path.isfile(asset):
        return True
    sources = [project_path("Art", "export", name + ".fbx")]
    lod = 1
    while os.path.isfile(project_path("Art", "export", "%s_LOD%d.fbx" % (name, lod))):
        sources.append(project_path("Art", "export", "%s_LOD%d.fbx" % (name, lod)))
        lod += 1
    return any(os.path.getmtime(f) > os.path.getmtime(asset) for f in sources)


def run():
    only = os.environ.get("CENIZA_MESHES")
    only = only.split(",") if only else None
    materials = None
    if not only:  # CENIZA_ZONE_MATERIALS=0: the materials must already exist and are rebuilt byte for byte otherwise
        materials = zm.run()
    CAVE_MESHES.update({n: d for n, d in CAVE_EXTRA.items() if os.path.isfile(project_path("Art", "export", n + ".fbx"))})
    lod_tool = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.new_object(unreal.StaticMeshEditorSubsystem)
    count = 0
    for folder, table in ((SWAMP, SWAMP_MESHES), (CAVE, CAVE_MESHES)):
        eal.make_directory(folder)
        for name, distances in table.items():
            if (name not in only) if only else not outdated(name, folder):
                continue
            used = village.current_materials(folder + "/" + name) if only else slots_of(name, materials)
            import_one(name, folder, distances, used, lod_tool)
            count += 1
    finish_compilation()
    unreal.log("ZONE_PROPS done: %d meshes" % count)


if not getattr(builtins, "CENIZA_NO_BUILD", False):
    run()
