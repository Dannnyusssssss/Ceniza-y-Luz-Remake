"""Imports the provisional characters (Art/web/<name>.glb and <name>-face.png) directly with Interchange.

Result per character, under /Game/Characters/Provisional/<name>/: SkeletalMeshes (meshes, skeleton, animations),
Materials (glTF materials) and Textures (face). Logs one CHAR_ANIM line per animation for the report.
"""
import os
import unreal

DEST = "/Game/Characters/Provisional"
CHARACTERS = ("alba", "ciro")


def import_file(src, dest):
    if not os.path.isfile(src):
        raise RuntimeError("Falta " + src)
    manager = unreal.InterchangeManager.get_interchange_manager_scripted()
    source_data = unreal.InterchangeManager.create_source_data(src)
    params = unreal.ImportAssetParameters()
    params.is_automated = True
    params.replace_existing = True
    manager.import_asset(dest, source_data, params)


def report(name):
    folder = "%s/%s" % (DEST, name)
    assets = unreal.EditorAssetLibrary.list_assets(folder, recursive=True, include_folder=False)
    if not assets:
        raise RuntimeError("Interchange no creo ningun asset de " + name)
    for a in assets:
        asset = unreal.EditorAssetLibrary.load_asset(a)
        if isinstance(asset, unreal.AnimSequence):
            skel = asset.get_editor_property("skeleton")
            unreal.log("CHAR_ANIM %s | %.3f s | %d frames | root_motion=%s | skeleton=%s" % (
                a, asset.get_editor_property("sequence_length"), asset.get_editor_property("number_of_sampled_keys"),
                asset.get_editor_property("enable_root_motion"), skel.get_path_name() if skel else "None"))
        elif isinstance(asset, unreal.SkeletalMesh):
            skel = asset.get_editor_property("skeleton")
            unreal.log("CHAR_MESH %s | skeleton=%s | slots=%s" % (
                a, skel.get_path_name() if skel else "None", [str(m.material_slot_name) for m in asset.materials]))
        else:
            unreal.log("CHAR_ASSET %s (%s)" % (a, asset.get_class().get_name()))


def run():
    project_dir = unreal.SystemLibrary.get_project_directory()
    web = os.path.join(project_dir, "Art", "web")
    for name in CHARACTERS:
        import_file(os.path.normpath(os.path.join(web, name + ".glb")), DEST)
        import_file(os.path.normpath(os.path.join(web, name + "-face.png")), "%s/%s/Textures" % (DEST, name))
        report(name)
        unreal.EditorAssetLibrary.save_directory("%s/%s" % (DEST, name), only_if_is_dirty=False, recursive=True)


run()
