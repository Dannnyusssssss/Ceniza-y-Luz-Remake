"""Imports the provisional training dummy (Art/web/dummy.glb) directly with Interchange into
/Game/Props/Provisional/dummy/ and assigns the character materials (slots toon, outline; same criterion as
assign_character_materials.py). Runs after assign_character_materials (see import_all.py). Logs PROP_ lines."""
import os
import unreal

DEST = "/Game/Props/Provisional"
SHARED = "/Game/Characters/Provisional/Materials/"
SLOT_MAT = {"toon": "MI_CharBody", "outline": "MI_CharOutline"}


def run():
    src = os.path.normpath(os.path.join(unreal.SystemLibrary.get_project_directory(), "Art", "web", "dummy.glb"))
    if not os.path.isfile(src):
        raise RuntimeError("Falta " + src)
    folder = DEST + "/dummy"
    manager = unreal.InterchangeManager.get_interchange_manager_scripted()
    params = unreal.ImportAssetParameters()
    params.is_automated = True
    params.replace_existing = True
    manager.import_asset(folder, unreal.InterchangeManager.create_source_data(src), params)
    assets = unreal.EditorAssetLibrary.list_assets(folder, recursive=True, include_folder=False)
    meshes = [a for a in assets if isinstance(unreal.EditorAssetLibrary.load_asset(a), (unreal.StaticMesh, unreal.SkeletalMesh))]
    if not meshes:
        raise RuntimeError("Interchange no creo la malla del muneco")
    for path in meshes:
        mesh = unreal.EditorAssetLibrary.load_asset(path)
        if isinstance(mesh, unreal.StaticMesh):
            ext = mesh.get_bounds().box_extent
            slots = list(mesh.static_materials)
            for s in slots:
                key = str(s.material_slot_name)
                if key not in SLOT_MAT:
                    raise RuntimeError("Slot sin material para %s: %s" % (path, key))
                s.material_interface = unreal.load_asset(SHARED + SLOT_MAT[key])
            mesh.set_editor_property("static_materials", slots)
            unreal.log("PROP_MESH %s | StaticMesh | height_cm=%.1f | slots=%s" % (
                path, ext.z * 2.0, [(str(s.material_slot_name), s.material_interface.get_name()) for s in mesh.static_materials]))
        else:
            ext = mesh.get_bounds().box_extent
            slots = list(mesh.materials)
            for s in slots:
                s.material_interface = unreal.load_asset(SHARED + SLOT_MAT[str(s.material_slot_name)])
            mesh.set_editor_property("materials", slots)
            unreal.log("PROP_MESH %s | SkeletalMesh | height_cm=%.1f" % (path, ext.z * 2.0))
        unreal.EditorAssetLibrary.save_loaded_asset(mesh, only_if_is_dirty=False)
    unreal.EditorAssetLibrary.save_directory(folder, only_if_is_dirty=False, recursive=True)


run()
