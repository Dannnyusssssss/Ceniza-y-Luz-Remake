"""Face material: M_Face (masked by the alpha of the face texture, flat colour like the web version) and one
instance per character (MI_<Name>Face) under /Game/Characters/Provisional/<name>/Materials/.
"""
import unreal

MAT_DIR = "/Game/Materials"
CHAR_DIR = "/Game/Characters/Provisional"
CHARACTERS = ("alba", "ciro")
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def build_master():
    path = MAT_DIR + "/M_Face"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        m = unreal.load_asset(path)
        mel.delete_all_material_expressions(m)
    else:
        m = tools.create_asset("M_Face", MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("used_with_skeletal_mesh", True)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("two_sided", True)
    t = mel.create_material_expression(m, unreal.MaterialExpressionTextureSampleParameter2D, -600, 0)
    t.set_editor_property("parameter_name", "FaceTexture")
    t.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    f = mel.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -600, 300)
    f.set_editor_property("parameter_name", "HitFlash")
    f.set_editor_property("default_value", 0.0)
    k = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -400, 300)
    k.set_editor_property("const_b", 0.45)
    mel.connect_material_expressions(f, "", k, "A")
    c = mel.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -600, 450)
    c.set_editor_property("parameter_name", "HitColor")
    c.set_editor_property("default_value", unreal.LinearColor(1.0, 0.93, 0.8, 1))
    hit = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -200, 350)
    mel.connect_material_expressions(k, "", hit, "A")
    mel.connect_material_expressions(c, "", hit, "B")
    add = mel.create_material_expression(m, unreal.MaterialExpressionAdd, -100, 100)
    mel.connect_material_expressions(t, "RGB", add, "A")
    mel.connect_material_expressions(hit, "", add, "B")
    mel.connect_material_property(add, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.connect_material_property(t, "A", unreal.MaterialProperty.MP_OPACITY_MASK)
    mel.recompile_material(m)
    return m


def find_texture(name):
    folder = "%s/%s/Textures" % (CHAR_DIR, name)
    for a in unreal.EditorAssetLibrary.list_assets(folder, recursive=False, include_folder=False):
        tex = unreal.EditorAssetLibrary.load_asset(a)
        if isinstance(tex, unreal.Texture2D):
            return tex
    raise RuntimeError("No hay textura de cara en " + folder)


def run():
    master = build_master()
    for name in CHARACTERS:
        tex = find_texture(name)
        tex.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
        tex.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
        unreal.EditorAssetLibrary.save_loaded_asset(tex)
        folder = "%s/%s/Materials" % (CHAR_DIR, name)
        inst_name = "MI_%sFace" % name.capitalize()
        path = folder + "/" + inst_name
        if unreal.EditorAssetLibrary.does_asset_exist(path):
            mi = unreal.load_asset(path)
        else:
            mi = tools.create_asset(inst_name, folder, unreal.MaterialInstanceConstant,
                                    unreal.MaterialInstanceConstantFactoryNew())
        mi.set_editor_property("parent", master)
        mel.set_material_instance_texture_parameter_value(mi, "FaceTexture", tex)
        mel.update_material_instance(mi)
        unreal.EditorAssetLibrary.save_loaded_asset(mi)
        unreal.log("FACE_MI " + path + " texture " + tex.get_path_name())
    unreal.EditorAssetLibrary.save_loaded_asset(master)


run()
