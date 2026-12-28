"""Imports the characters and props of Lumbre (Art/export) and creates their material instances.

Run: ./Scripts/import.ps1 -Lumbre  (also part of import_all.py). Needs the master materials (build_materials.py) and the
twins already imported (SKEL_Twins, M_CharPainted, M_FaceAtlas, M_OutlineChar); it never touches the assets of the twins.

Result (one folder per row of Data/Npcs.csv, N = the row name):
  /Game/Characters/<N>/SK_<N>, T_<N>_Body/Hair/Face              + /Game/Materials/MI_<N>_Body/Hair/Face/Outline
  /Game/Props/Lumbre/SM_*                                        + MI_Lumbre_Body, MI_Lumbre_GlowOn, MI_Lumbre_GlowOff
Environment variable CENIZA_LUMBRE (comma separated names, e.g. "Ilse,Teo,Mara") imports only those neighbours; the props and
the other neighbours are not touched.
HeightScale of Npcs.csv is applied by the game on the component, not here.
"""
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fbx_reader  # noqa: E402
from lumbre_common import (MAT_DIR, beside_assets, csv_rows, custom, eal, finish_compilation, get_material, hex_to_linear,  # noqa: E402
                           link, make_instance, mel, node, project_path, scalar, tools, vector)

SKEL_PATH = "/Game/Characters/Shared/SKEL_Twins"
PROP_DIR = "/Game/Props/Lumbre"
EXPECTED_BONES = 79
# Low draws the last LOD: the engine default (an eighth) pulls hair strands of Oren over the forehead.
# name -> {level: share of the LOD 0 triangles}
LOD_SHARES = {n: {2: 0.22} for n in ("Oren", "Ilse", "Teo", "Mara")}
# Rim light and contour (hair, cloth) of each neighbour, in the family of his or her own palette.
LOOKS = {
    "Oren": ((0.55, 0.22, 0.05), (0.035, 0.016, 0.008), (0.06, 0.022, 0.008)),
    "Ilse": ((0.30, 0.24, 0.55), (0.10, 0.085, 0.14), (0.030, 0.018, 0.070)),
    "Teo": ((0.45, 0.40, 0.10), (0.07, 0.025, 0.006), (0.012, 0.045, 0.014)),
    "Mara": ((0.55, 0.20, 0.16), (0.022, 0.010, 0.008), (0.065, 0.010, 0.022)),
}
PROPS = ("SM_Chest", "SM_ChestLid", "SM_Beacon", "SM_Spark", "SM_Key", "SM_Switch", "SM_PressurePlate")
SOLID_PROPS = ("SM_Chest", "SM_Beacon", "SM_Switch")  # one box over the bounds so the player does not walk through them
# Prop palette by region index (docs/ART.md) written into the region parameters of M_CharBody.
PROP_HEX = {"Skin": "fff4d6", "Hair": "8a5a3b", "Eyes": "ffad4a", "Iris": "2b2228", "Outfit": "a8744a",
            "OutfitDark": "5e3b27", "Accent": "d4a24c", "Cloth": "9a958f", "Pants": "6b6670", "Boots": "4d4852"}


def make_pipeline(kind, skeleton=None):
    fbx_reader.use_reader_for(kind)
    p = unreal.new_object(unreal.InterchangeGenericAssetsPipeline)
    p.set_editor_property("asset_type_sub_folders", False)
    p.set_editor_property("scene_name_sub_folder", False)
    p.set_editor_property("use_source_name_for_asset", True)
    p.material_pipeline.set_editor_property("import_materials", False)
    p.material_pipeline.texture_pipeline.set_editor_property("import_textures", False)
    cm = p.common_meshes_properties
    cm.set_editor_property("vertex_color_import_option", unreal.InterchangeVertexColorImportOption.IVCIO_REPLACE)
    cm.set_editor_property("import_lods", False)
    cm.set_editor_property("import_sockets", False)
    cm.set_editor_property("recompute_normals", False)
    cm.set_editor_property("recompute_tangents", True)
    cm.set_editor_property("force_all_mesh_as_type", unreal.InterchangeForceMeshType.IFMT_SKELETAL_MESH
                           if kind == "skeletal" else unreal.InterchangeForceMeshType.IFMT_STATIC_MESH)
    mp = p.mesh_pipeline
    mp.set_editor_property("import_static_meshes", kind == "static")
    mp.set_editor_property("import_skeletal_meshes", kind == "skeletal")
    mp.set_editor_property("build_nanite", False)
    mp.set_editor_property("generate_lightmap_u_vs", False)
    mp.set_editor_property("create_physics_asset", False)
    p.animation_pipeline.set_editor_property("import_animations", False)
    if skeleton is not None:
        p.common_skeletal_meshes_and_animations_properties.set_editor_property("skeleton", skeleton)
    return p


def import_file(name, ext, folder, pipeline=None):
    src = project_path("Art", "export", name + ext)
    if not os.path.isfile(src):
        raise RuntimeError("Falta " + src)
    manager = unreal.InterchangeManager.get_interchange_manager_scripted()
    params = unreal.ImportAssetParameters()
    params.is_automated = True
    params.replace_existing = True
    if pipeline is not None:
        params.set_editor_property("override_pipelines", [unreal.SoftObjectPath(pipeline.get_path_name())])
    manager.import_asset(folder, unreal.InterchangeManager.create_source_data(src), params)
    asset = unreal.load_asset(folder + "/" + name)
    if asset is None:
        raise RuntimeError("Interchange no creo " + name)
    return asset


def import_texture(name, folder, painted):
    # Classic importer with the source beside the asset: no folder of this computer is kept in it.
    with beside_assets(folder, [project_path("Art", "export", name + ".png")]) as copies:
        task = unreal.AssetImportTask()
        for key, value in (("filename", copies[0]), ("destination_path", folder), ("automated", True),
                           ("replace_existing", True), ("save", False), ("factory", unreal.TextureFactory())):
            task.set_editor_property(key, value)
        tools.import_asset_tasks([task])
    tex = unreal.load_asset(folder + "/" + name)
    if tex is None:
        raise RuntimeError("No se importo " + name)
    tex.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
    tex.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
    tex.set_editor_property("srgb", True)
    if painted:
        tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_FROM_TEXTURE_GROUP)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
    else:
        # Face atlas: thin lines must not vanish and cells must not bleed.
        tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        tex.set_editor_property("never_stream", True)
    eal.save_loaded_asset(tex, only_if_is_dirty=False)
    return tex


def bone_names(mesh):
    comp = unreal.new_object(unreal.SkeletalMeshComponent)
    comp.set_skeletal_mesh_asset(mesh)
    return [str(comp.get_bone_name(i)) for i in range(comp.get_num_bones())]


def import_npc_mesh(name, folder):
    eal.make_directory(folder)
    skel = unreal.load_asset(SKEL_PATH)
    if skel is None:
        raise RuntimeError("Falta SKEL_Twins: ejecuta antes ./Scripts/import.ps1 -Art")
    mesh = import_file("SK_" + name, ".fbx", folder, make_pipeline("skeletal", skel))
    names = bone_names(mesh)
    used = mesh.get_editor_property("skeleton").get_path_name().split(".")[0]
    unreal.log("ART_BONES SK_%s count=%d skeleton=%s slots=%s extent=%s" % (
        name, len(names), used, [str(m.material_slot_name) for m in mesh.materials], mesh.get_bounds().box_extent))
    if used != SKEL_PATH or len(names) != EXPECTED_BONES:
        raise RuntimeError("SK_%s no comparte SKEL_Twins (%s, %d huesos)" % (name, used, len(names)))
    sub = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
    if not sub.regenerate_lod(mesh, 3):
        unreal.log_warning("ART_LOD fallo en SK_" + name)
    shares = LOD_SHARES.get(name)
    if shares:
        models = mesh.get_editor_property("source_models")
        for level, share in shares.items():
            model = models[level]
            reduction = model.get_editor_property("reduction_settings")
            reduction.set_editor_property("num_of_triangles_percentage", share)
            model.set_editor_property("reduction_settings", reduction)
            models[level] = model
        mesh.set_editor_property("source_models", models)
        if not sub.regenerate_lod(mesh, 0):  # 0 keeps the number of levels
            raise RuntimeError("No se pudieron rehacer los LOD de SK_" + name)
    eal.save_loaded_asset(mesh, only_if_is_dirty=False)
    return mesh


def assign_skeletal(mesh, by_slot, overlay):
    slots = list(mesh.materials)
    for s in slots:
        key = str(s.material_slot_name)
        if key not in by_slot:
            raise RuntimeError("Ranura sin material en %s: %s" % (mesh.get_name(), key))
        s.material_interface = by_slot[key]
    mesh.set_editor_property("materials", slots)
    mesh.set_editor_property("overlay_material", overlay)
    eal.save_loaded_asset(mesh, only_if_is_dirty=False)


def face_instance(name, row, tex):
    return make_instance("MI_%s_Face" % name, MAT_DIR + "/M_FaceAtlas",
                         {"AtlasFrames": 4.0, "Expression": 0.0, "FaceBright": 3.0},
                         {"SkinColor": hex_to_linear(row["SkinColor"])}, {"FaceTexture": tex})


def build_npc(row):
    name = row["Name"]
    folder = "/Game/Characters/" + name
    mesh = import_npc_mesh(name, folder)
    face_tex = import_texture("T_%s_Face" % name, folder, painted=False)
    body_tex = import_texture("T_%s_Body" % name, folder, painted=True)
    hair_tex = import_texture("T_%s_Hair" % name, folder, painted=True)
    rim_color, out_hair, out_cloth = LOOKS[name]
    rim = {"RimColor": rim_color + (1.0,)}
    body = make_instance("MI_%s_Body" % name, MAT_DIR + "/M_CharPainted",
                         {"Lift": 0.35, "ToneAmount": 0.85, "RimAmount": 0.25, "EdgeAmount": 0.25}, rim,
                         {"PaintTexture": body_tex})
    hair = make_instance("MI_%s_Hair" % name, MAT_DIR + "/M_CharPainted",
                         {"Lift": 0.80, "ToneAmount": 0.65, "RimAmount": 0.45, "EdgeAmount": 0.35}, rim,
                         {"PaintTexture": hair_tex})
    outline = make_instance("MI_%s_Outline" % name, MAT_DIR + "/M_OutlineChar", vectors={
        "OutHair": out_hair + (1.0,), "OutCloth": out_cloth + (1.0,)})
    assign_skeletal(mesh, {"Body": body, "Hair": hair, "Face": face_instance(name, row, face_tex)}, outline)


def build_glow_master():
    """Glow slot of the props: constant brightness by region (0 white, 2 ember), no pulses. Lit 1 = on, 0 = off (dim)."""
    m = get_material("M_PropGlow")
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    vc = node(m, unreal.MaterialExpressionVertexColor, -900, 0)
    color = custom(m, "return (int)round(VC.r * 255.0 / 16.0) == 0 ? White : Ember;",
                   [("VC", vc, ""), ("White", vector(m, "WhiteColor", hex_to_linear("fff4d6"), -900, 200), ""),
                    ("Ember", vector(m, "EmberColor", hex_to_linear("ffad4a"), -900, 350), "")],
                   unreal.CustomMaterialOutputType.CMOT_FLOAT3, -600, 100, "GlowColor")
    lit = scalar(m, "Lit", 1.0, -900, 500)
    base = node(m, unreal.MaterialExpressionMultiply, -300, 0, const_b=0.35)
    link(color, base, "A")
    mel.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(scalar(m, "Roughness", 0.5, -300, 120), "", unreal.MaterialProperty.MP_ROUGHNESS)
    strength = node(m, unreal.MaterialExpressionMultiply, -600, 500)
    link(lit, strength, "A")
    link(scalar(m, "GlowStrength", 4.0, -900, 650), strength, "B")
    em = node(m, unreal.MaterialExpressionMultiply, -300, 300)
    link(color, em, "A")
    link(strength, em, "B")
    mel.connect_material_property(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m)
    eal.save_loaded_asset(m, only_if_is_dirty=False)
    return m


def add_box(mesh):
    body = mesh.get_editor_property("body_setup")
    geom = body.get_editor_property("agg_geom")
    bounds = mesh.get_bounds()
    box = unreal.KBoxElem()
    box.set_editor_property("center", bounds.origin)
    box.set_editor_property("x", bounds.box_extent.x * 2.0)
    box.set_editor_property("y", bounds.box_extent.y * 2.0)
    box.set_editor_property("z", bounds.box_extent.z * 2.0)
    geom.set_editor_property("box_elems", [box])
    body.set_editor_property("agg_geom", geom)


def build_props():
    eal.make_directory(PROP_DIR)
    colors = {n: hex_to_linear(h) for n, h in PROP_HEX.items()}
    body = make_instance("MI_Lumbre_Body", MAT_DIR + "/M_CharBody", {"Lift": 0.25, "ToneAmount": 0.0, "BladeGlow": 0.0}, colors)
    glow = build_glow_master()
    on = make_instance("MI_Lumbre_GlowOn", glow, {"Lit": 1.0})
    make_instance("MI_Lumbre_GlowOff", glow, {"Lit": 0.0})
    for name in PROPS:
        mesh = import_file(name, ".fbx", PROP_DIR, make_pipeline("static"))
        if not isinstance(mesh, unreal.StaticMesh):
            raise RuntimeError(name + " no es una malla fija")
        slots = [str(s.material_slot_name) for s in mesh.static_materials]
        for i, slot in enumerate(slots):
            if slot not in ("Body", "Glow"):
                raise RuntimeError("Ranura desconocida en %s: %s" % (name, slot))
            mesh.set_material(i, body if slot == "Body" else on)
        if name in SOLID_PROPS:
            add_box(mesh)
        b = mesh.get_bounds()
        unreal.log("ART_PROP %s slots=%s origin=%s extent=%s" % (name, slots, b.origin, b.box_extent))
        eal.save_loaded_asset(mesh, only_if_is_dirty=False)


def run():
    rows = csv_rows("Npcs.csv")
    wanted = [n for n in os.environ.get("CENIZA_LUMBRE", "").split(",") if n]
    unknown = set(wanted) - {r["Name"] for r in rows}
    if unknown:
        raise RuntimeError("CENIZA_LUMBRE: no estan en Npcs.csv: " + ", ".join(sorted(unknown)))
    for row in rows:
        if not wanted or row["Name"] in wanted:
            build_npc(row)
    if not wanted:
        build_props()
    finish_compilation()
    unreal.log("LUMBRE_IMPORT done")


run()
