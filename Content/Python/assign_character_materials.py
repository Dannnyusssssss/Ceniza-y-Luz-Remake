"""Assigns the materials to the character skeletal mesh assets themselves (slots toon, glow, outline, face),
so the player pawn that the game spawns at runtime is drawn with colour, contour and face. Runs after
import_characters, build_materials and build_faces (see import_all.py) and is re-applied on every reimport.

Hybrid route: Lumen-lit body (M_Lit) + inverted-hull contour (M_Outline with FlipMask, because Interchange flips
the faces of the glb files).
"""
import unreal

MAT = "/Game/Materials"
CHAR = "/Game/Characters/Provisional/"
CHARACTERS = (("alba", "Alba"), ("ciro", "Ciro"))  # (folder, label)

mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def make_mi(folder, name, parent, scalars=None, vectors=None):
    path = folder + "/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        mi = unreal.load_asset(path)
    else:
        mi = tools.create_asset(name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mi.set_editor_property("parent", unreal.load_asset(MAT + "/" + parent))
    for k, v in (scalars or {}).items():
        mel.set_material_instance_scalar_parameter_value(mi, k, v)
    for k, v in (vectors or {}).items():
        mel.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(*v))
    mel.update_material_instance(mi)
    return mi


def run():
    shared = CHAR + "Materials"
    body = make_mi(shared, "MI_CharBody", "M_Lit", {"UseVC": 1.0})
    glow = make_mi(shared, "MI_CharGlow", "M_Lit", {"UseVC": 1.0, "EmissiveStrength": 3.0},
                   {"EmissiveColor": (1.0, 0.7, 0.3, 1)})
    outline = make_mi(shared, "MI_CharOutline", "M_Outline", {"Push": 0.0, "FlipMask": 1.0},
                      {"OutlineColor": (0.03, 0.02, 0.06, 1)})
    for folder, label in CHARACTERS:
        slot_mat = {"toon": body, "glow": glow, "outline": outline,
                    "face": unreal.load_asset("%s%s/Materials/MI_%sFace" % (CHAR, folder, label))}
        for name in (folder, folder + "Face"):
            path = "%s%s/SkeletalMeshes/%s" % (CHAR, folder, name)
            mesh = unreal.load_asset(path)
            slots = list(mesh.materials)
            for s in slots:
                key = str(s.material_slot_name)
                if key not in slot_mat or slot_mat[key] is None:
                    raise RuntimeError("Slot sin material para %s: %s" % (path, key))
                s.material_interface = slot_mat[key]
            mesh.set_editor_property("materials", slots)
            unreal.EditorAssetLibrary.save_loaded_asset(mesh, only_if_is_dirty=False)
            unreal.log("CHAR_MATS %s | %s" % (path, [(str(s.material_slot_name), s.material_interface.get_name()) for s in mesh.materials]))
    unreal.EditorAssetLibrary.save_directory(shared, only_if_is_dirty=False, recursive=True)


run()
