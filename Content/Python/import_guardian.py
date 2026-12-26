"""Imports the Crystal Guardian (Art/export, docs/ART.md): body and armour on one skeleton, its ten clips, the spike, the
shard and their textures. LODs by engine reduction (50 % and 22 %); the _LOD files are not used.
  ./Scripts/import.ps1 -Script import_guardian.py      (then build_guardian_materials.py)
CENIZA_GUARDIAN_DIR is the destination folder. Without it everything goes to /Game/Developers/H5E/Guardian, which is
neither versioned nor cooked.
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
from lumbre_common import eal, finish_compilation, project_path  # noqa: E402


def functions_of(script):
    """The helpers of a script of this folder that runs when imported: its source without the final call."""
    path = project_path("Content", "Python", script)
    with open(path, encoding="utf-8") as f:
        source = f.read().rstrip()
    if not source.endswith("\nrun()"):
        raise RuntimeError(script + " ya no termina en run()")
    space = {"__name__": script[:-3], "__file__": path}
    exec(compile(source[:-len("run()")], path, "exec"), space)
    return space


DEST = os.environ.get("CENIZA_GUARDIAN_DIR", "/Game/Developers/H5E/Guardian")
SKELETON = DEST + "/SKEL_Guardian"
BONES = 38
# clip -> frames at 30 fps
CLIPS = {"Idle": 90, "Move": 36, "Awaken": 54, "Sweep": 93, "Spikes": 89, "Shards": 69, "Shield": 54, "Stagger": 96,
         "Hurt": 12, "Defeat": 78}
# mesh -> (slots, triangles of LOD 0, distances in cm of the game camera where LOD 1 and LOD 2 take over)
SKELETAL = {"SK_Guardian": (["Body", "Glow", "Petal"], 33939, (1400.0, 2800.0)),
            "SK_GuardianArmor": (["Armor"], 6017, (1400.0, 2800.0))}
STATIC = {"SM_GuardianSpike": (["Crystal"], 3816, (1400.0,)), "SM_GuardianShard": (["Crystal"], 578, (1000.0,))}
SHARES = (0.5, 0.22)
TEXTURES = ("T_Guardian", "T_GuardianArmor", "T_GuardianSpike", "T_GuardianShard")


def import_textures():
    tasks = []
    for name in TEXTURES:
        for kind in ("Color", "Masks", "Normal"):
            source = project_path("Art", "export", "%s_%s.png" % (name, kind))
            if not os.path.isfile(source):
                raise RuntimeError("Falta " + source)
            task = unreal.AssetImportTask()
            for key, value in (("filename", source), ("destination_path", DEST), ("automated", True),
                               ("replace_existing", True), ("save", False)):
                task.set_editor_property(key, value)
            tasks.append(task)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    for name in TEXTURES:
        for kind, srgb, compression in (("Color", True, unreal.TextureCompressionSettings.TC_DEFAULT),
                                        ("Masks", False, unreal.TextureCompressionSettings.TC_MASKS),
                                        ("Normal", False, unreal.TextureCompressionSettings.TC_NORMALMAP)):
            texture = unreal.load_asset("%s/%s_%s" % (DEST, name, kind))
            if texture is None:
                raise RuntimeError("No se importo %s_%s" % (name, kind))
            texture.set_editor_property("srgb", srgb)
            texture.set_editor_property("compression_settings", compression)
            if kind == "Normal":
                texture.set_editor_property("flip_green_channel", False)  # already painted for the engine
            eal.save_loaded_asset(texture, only_if_is_dirty=False)
            unreal.log("GUARDIAN texture %s_%s %dx%d" % (name, kind, texture.blueprint_get_size_x(), texture.blueprint_get_size_y()))


def import_skeletal(enemies, name, slots, distances):
    skeleton = unreal.load_asset(SKELETON) if eal.does_asset_exist(SKELETON) else None
    enemies["import_file"](project_path("Art", "export", name + ".fbx"), DEST, enemies["make_pipeline"]("skeletal", skeleton))
    mesh = unreal.load_asset("%s/%s" % (DEST, name))
    if not isinstance(mesh, unreal.SkeletalMesh):
        raise RuntimeError("No se creo " + name)
    own = mesh.get_editor_property("skeleton")
    old = own.get_path_name().split(".")[0]
    if old != SKELETON:
        enemies["tools"].rename_assets([unreal.AssetRenameData(own, DEST, "SKEL_Guardian")])
        if eal.does_asset_exist(old):
            eal.delete_asset(old)  # redirector left by the rename just done
        mesh = unreal.load_asset("%s/%s" % (DEST, name))
    bones = enemies["bone_names"](mesh)
    found = sorted(str(m.material_slot_name) for m in mesh.materials)
    if "Armature" in bones or len(bones) != BONES or found != slots:
        raise RuntimeError("%s: %d huesos y ranuras %s" % (name, len(bones), found))
    sub = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
    if not sub.regenerate_lod(mesh, 3):
        raise RuntimeError("Sin LOD en " + name)
    radius = mesh.get_bounds().box_extent.length()
    models = mesh.get_editor_property("source_models")
    for level, (share, distance) in enumerate(zip(SHARES, distances), 1):
        model = models[level]
        reduction = model.get_editor_property("reduction_settings")
        reduction.set_editor_property("num_of_triangles_percentage", share)
        model.set_editor_property("reduction_settings", reduction)
        size = model.get_editor_property("screen_size")
        size.set_editor_property("default", nature.screen_size(radius, distance))
        model.set_editor_property("screen_size", size)
        models[level] = model
    mesh.set_editor_property("source_models", models)
    if not sub.regenerate_lod(mesh, 0):
        raise RuntimeError("No se pudieron rehacer los LOD de " + name)
    eal.save_loaded_asset(mesh, only_if_is_dirty=False)
    unreal.log("GUARDIAN mesh %s bones=%d slots=%s lods=%d radius=%.0f" % (name, len(bones), found, sub.get_lod_count(mesh), radius))


def import_static(enemies, name, slots, distances):
    enemies["import_file"](project_path("Art", "export", name + ".fbx"), DEST, enemies["make_pipeline"]("static"))
    mesh = unreal.load_asset("%s/%s" % (DEST, name))
    if not isinstance(mesh, unreal.StaticMesh):
        raise RuntimeError("No se creo " + name)
    found = sorted(str(s.material_slot_name) for s in mesh.static_materials)
    if found != slots:
        raise RuntimeError("%s: ranuras %s" % (name, found))
    sub = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.new_object(unreal.StaticMeshEditorSubsystem)
    radius = mesh.get_bounds().sphere_radius
    levels = [unreal.StaticMeshReductionSettings(1.0, 1.0)]
    levels += [unreal.StaticMeshReductionSettings(share, nature.screen_size(radius, d)) for share, d in zip(SHARES, distances)]
    options = unreal.StaticMeshReductionOptions()
    options.set_editor_property("auto_compute_lod_screen_size", False)
    options.set_editor_property("reduction_settings", levels)
    sub.set_lods(mesh, options)
    nanite = mesh.get_editor_property("nanite_settings")
    nanite.set_editor_property("enabled", False)
    mesh.set_editor_property("nanite_settings", nanite)
    sub.remove_collisions(mesh)
    eal.save_loaded_asset(mesh, only_if_is_dirty=False)
    unreal.log("GUARDIAN mesh %s slots=%s verts=%s" % (name, found, [sub.get_number_verts(mesh, i) for i in range(sub.get_lod_count(mesh))]))


def import_clips(enemies):
    skeleton = unreal.load_asset(SKELETON)
    for clip, frames in CLIPS.items():
        name = "A_Guardian_" + clip
        enemies["import_file"](project_path("Art", "export", name + ".fbx"), DEST, enemies["make_pipeline"]("anim", skeleton))
        anim = unreal.load_asset("%s/%s" % (DEST, name))
        if not isinstance(anim, unreal.AnimSequence):
            raise RuntimeError("No se creo " + name)
        length = anim.get_editor_property("sequence_length")
        if abs(length - frames / 30.0) > 1.5 / 30.0:
            raise RuntimeError("%s dura %.3f s y deberia durar %.3f s" % (name, length, frames / 30.0))
        anim.set_editor_property("enable_root_motion", False)
        eal.save_loaded_asset(anim, only_if_is_dirty=False)
        unreal.log("GUARDIAN clip %s %.3f s" % (name, length))


def run():
    enemies = functions_of("import_enemies.py")
    eal.make_directory(DEST)
    import_textures()
    for name, (slots, _, distances) in SKELETAL.items():
        import_skeletal(enemies, name, slots, distances)
    for name, (slots, _, distances) in STATIC.items():
        import_static(enemies, name, slots, distances)
    import_clips(enemies)
    eal.save_directory(DEST, only_if_is_dirty=True, recursive=True)
    finish_compilation()
    unreal.log("GUARDIAN imported into " + DEST)


if not getattr(builtins, "CENIZA_NO_BUILD", False):
    run()
