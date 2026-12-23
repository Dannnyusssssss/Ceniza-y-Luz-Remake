"""Materials of the Blender Alba and the Light Blade, assigned to the imported meshes (run after import_alba.py and
build_materials.py). Colours are read from Data/Characters.csv (row Alba), the same source as DT_Characters.

Creates in /Game/Materials: M_FaceAtlas, M_CharPainted (masters) and the instances MI_Alba_Body, MI_Alba_Hair,
MI_Alba_Face, MI_Alba_Blade, MI_Alba_Hilt and MI_Alba_Outline. Body and Hair use the painted textures T_<Name>_Body and
T_<Name>_Hair when both exist (Alba and Ciro); without them, the flat colours by region of M_CharBody. Assigns the slots of SK_Alba (Body, Hair, Face), of SM_Blade
(Blade, Hilt) and the contour (inverted hull) as the overlay material of SK_Alba.
"""
import csv
import os
import unreal

MAT_DIR = "/Game/Materials"
ALBA = "/Game/Characters/Alba/"
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

# Region order of the vertex colour contract (index = round(R * 255 / 16)); each is a column of Characters.csv.
REGIONS = ("Skin", "Hair", "Eyes", "Iris", "Outfit", "OutfitDark", "Accent", "Cloth", "Pants", "Boots", "Blade", "Hilt", "Guard")
ATLAS_FRAMES = 4


def hex_to_linear(h):
    h = h.lstrip("#")
    out = []
    for i in (0, 2, 4):
        v = int(h[i:i + 2], 16) / 255.0
        out.append(v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4)
    return tuple(out) + (1.0,)


def alba_row():
    path = os.path.join(unreal.SystemLibrary.get_project_directory(), "Data", "Characters.csv")
    with open(path, newline="", encoding="utf-8") as f:
        for row in csv.DictReader(f):
            if row["Name"] == "Alba":
                return row
    raise RuntimeError("Alba no esta en " + path)


def node(mat, cls, x, y, **props):
    e = mel.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def link(a, b, pin, out=""):
    mel.connect_material_expressions(a, out, b, pin)


def build_face_master():
    """Face of the atlas: skin colour from data, mixed with the texture by its alpha (iris, lashes and mouth are
    baked in the texture). The mesh UV covers cell 0 (U 0..0.25); Expression moves U by 1/AtlasFrames."""
    path = MAT_DIR + "/M_FaceAtlas"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        m = unreal.load_asset(path)
        mel.delete_all_material_expressions(m)
    else:
        m = tools.create_asset("M_FaceAtlas", MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("used_with_skeletal_mesh", True)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    uv = node(m, unreal.MaterialExpressionTextureCoordinate, -1100, -200)
    ex = node(m, unreal.MaterialExpressionScalarParameter, -1100, -50, parameter_name="Expression", default_value=0.0)
    fr = node(m, unreal.MaterialExpressionScalarParameter, -1100, 80, parameter_name="AtlasFrames", default_value=float(ATLAS_FRAMES))
    cu = node(m, unreal.MaterialExpressionCustom, -850, -100,
              code="float n = max(round(Frames), 1.0); float e = clamp(round(Expr), 0.0, n - 1.0); return float2(UV.x + e / n, UV.y);",
              description="AtlasUV", output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT2)
    ins = []
    for nm in ("UV", "Expr", "Frames"):
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", nm)
        ins.append(ci)
    cu.set_editor_property("inputs", ins)
    link(uv, cu, "UV")
    link(ex, cu, "Expr")
    link(fr, cu, "Frames")
    t = node(m, unreal.MaterialExpressionTextureSampleParameter2D, -600, 0, parameter_name="FaceTexture",
             sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    link(cu, t, "UVs")
    skin = node(m, unreal.MaterialExpressionVectorParameter, -600, -200, parameter_name="SkinColor",
                default_value=unreal.LinearColor(0.88, 0.56, 0.37, 1))
    mix = node(m, unreal.MaterialExpressionLinearInterpolate, -300, -50)
    link(skin, mix, "A")
    mel.connect_material_expressions(t, "RGB", mix, "B")
    mel.connect_material_expressions(t, "A", mix, "Alpha")
    # Unlit: flat anime face, no shadows of the fringe or the jaw and no dark bands.
    bright = node(m, unreal.MaterialExpressionScalarParameter, -300, 150, parameter_name="FaceBright", default_value=3.0)
    lit = node(m, unreal.MaterialExpressionMultiply, -100, 50)
    link(mix, lit, "A")
    link(bright, lit, "B")
    # Soft hit tint like the other character materials (the code animates HitFlash, capped at 45 %).
    f = node(m, unreal.MaterialExpressionScalarParameter, -600, 300, parameter_name="HitFlash", default_value=0.0)
    k = node(m, unreal.MaterialExpressionMultiply, -400, 300, const_b=0.45)
    link(f, k, "A")
    c = node(m, unreal.MaterialExpressionVectorParameter, -600, 450, parameter_name="HitColor",
             default_value=unreal.LinearColor(1.0, 0.93, 0.8, 1))
    hit = node(m, unreal.MaterialExpressionMultiply, -200, 350)
    link(k, hit, "A")
    link(c, hit, "B")
    em = node(m, unreal.MaterialExpressionAdd, 100, 150)
    link(lit, em, "A")
    link(hit, em, "B")
    mel.connect_material_property(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m)
    return m


def custom(mat, code, inputs, x, y, desc):
    c = node(mat, unreal.MaterialExpressionCustom, x, y, code=code, description=desc,
             output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    ins = []
    for nm in inputs:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", nm)
        ins.append(ci)
    c.set_editor_property("inputs", ins)
    return c


def scalar(mat, name, value, x, y):
    return node(mat, unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=value)


def build_painted_master():
    """Painted body and hair: texture x tone of the vertex colour (G: baked occlusion and inner sides of the cloth).
    Default Lit like M_CharBody, so the bands and the contour of M_PP_Anime still apply. Lift emits part of the colour
    (no black shadows), Rim adds a soft coloured backlight on the silhouette, weaker inside the folds, and Edge a crisp
    bright one that always comes from behind, upper left of the screen (EdgeAmount 0 turns it off)."""
    path = MAT_DIR + "/M_CharPainted"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        m = unreal.load_asset(path)
        mel.delete_all_material_expressions(m)
    else:
        m = tools.create_asset("M_CharPainted", MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("used_with_skeletal_mesh", True)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    t = node(m, unreal.MaterialExpressionTextureSampleParameter2D, -1300, -100, parameter_name="PaintTexture",
             sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    vc = node(m, unreal.MaterialExpressionVertexColor, -1300, 250)
    srgb = scalar(m, "VCSrgb", 0.0, -1300, 400)  # 1 if the importer stores the vertex colours gamma-encoded
    tone = custom(m, "float g = VC.g; if (VCSrgb > 0.5) g = pow(saturate(g), 0.4545); return lerp(1.0, g, ToneAmount);",
                  ["VC", "VCSrgb", "ToneAmount"], -950, 250, "ToneMul")
    link(vc, tone, "VC")
    link(srgb, tone, "VCSrgb")
    link(scalar(m, "ToneAmount", 0.8, -1300, 520), tone, "ToneAmount")
    shaded = node(m, unreal.MaterialExpressionMultiply, -650, 0)
    mel.connect_material_expressions(t, "RGB", shaded, "A")
    link(tone, shaded, "B")
    mel.connect_material_property(shaded, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(scalar(m, "Roughness", 0.8, -650, -150), "", unreal.MaterialProperty.MP_ROUGHNESS)
    lift = node(m, unreal.MaterialExpressionMultiply, -400, 150)
    link(shaded, lift, "A")
    link(scalar(m, "Lift", 0.35, -650, 200), lift, "B")
    # Backlight: strongest on the silhouette, squared by the tone so the folds and the inner hair stay calm.
    rim = custom(m, "float g = VC.g; if (VCSrgb > 0.5) g = pow(saturate(g), 0.4545);"
                    " float f = pow(saturate(1.0 - saturate(dot(normalize(N), normalize(V)))), RimPower); return f * g * g * RimAmount;",
                 ["VC", "VCSrgb", "N", "V", "RimPower", "RimAmount"], -650, 500, "Rim")
    link(vc, rim, "VC")
    link(srgb, rim, "VCSrgb")
    link(node(m, unreal.MaterialExpressionPixelNormalWS, -950, 600), rim, "N")
    link(node(m, unreal.MaterialExpressionCameraVectorWS, -950, 700), rim, "V")
    link(scalar(m, "RimPower", 4.0, -950, 800), rim, "RimPower")
    link(scalar(m, "RimAmount", 0.4, -950, 900), rim, "RimAmount")
    color = node(m, unreal.MaterialExpressionVectorParameter, -650, 750, parameter_name="RimColor",
                 default_value=unreal.LinearColor(0.60, 0.05, 0.17, 1))
    glow = node(m, unreal.MaterialExpressionMultiply, -400, 550)
    link(rim, glow, "A")
    link(color, glow, "B")
    # Soft hit tint like the other character materials (the code animates HitFlash, capped at 45 %).
    k = node(m, unreal.MaterialExpressionMultiply, -650, 950, const_b=0.45)
    link(scalar(m, "HitFlash", 0.0, -950, 1000), k, "A")
    hit_color = node(m, unreal.MaterialExpressionVectorParameter, -650, 1050, parameter_name="HitColor",
                     default_value=unreal.LinearColor(1.0, 0.93, 0.8, 1))
    hit = node(m, unreal.MaterialExpressionMultiply, -400, 950)
    link(k, hit, "A")
    link(hit_color, hit, "B")
    # Crisp edge light. The screen axes come from the camera vector and the world up, so it needs no extra nodes.
    edge = custom(m, "float g = VC.g; if (VCSrgb > 0.5) g = pow(saturate(g), 0.4545);"
                     " float3 n = normalize(N); float3 v = normalize(V);"
                     " float3 r = normalize(cross(v, float3(0.0, 0.0, 1.0)) + float3(0.0001, 0.0, 0.0)); float3 u = cross(r, v);"
                     " float3 l = normalize(-0.74 * r + 0.40 * u - 0.50 * v); float nv = dot(n, v);"
                     " float e = smoothstep(0.68, 0.82, 1.0 - saturate(nv)) * smoothstep(0.14, 0.42, dot(n, l)) * smoothstep(-0.02, 0.12, nv);"
                     " return e * smoothstep(0.42, 0.84, g) * EdgeAmount;",
                  ["VC", "VCSrgb", "N", "V", "EdgeAmount"], -650, 1250, "Edge")
    link(vc, edge, "VC")
    link(srgb, edge, "VCSrgb")
    link(node(m, unreal.MaterialExpressionPixelNormalWS, -950, 1200), edge, "N")
    link(node(m, unreal.MaterialExpressionCameraVectorWS, -950, 1300), edge, "V")
    link(scalar(m, "EdgeAmount", 0.0, -950, 1400), edge, "EdgeAmount")
    edge_color = node(m, unreal.MaterialExpressionVectorParameter, -650, 1450, parameter_name="EdgeColor",
                      default_value=unreal.LinearColor(3.0, 2.35, 2.5, 1))
    edge_light = node(m, unreal.MaterialExpressionMultiply, -400, 1250)
    link(edge, edge_light, "A")
    link(edge_color, edge_light, "B")
    back = node(m, unreal.MaterialExpressionAdd, -300, 700)
    link(glow, back, "A")
    link(edge_light, back, "B")
    a1 = node(m, unreal.MaterialExpressionAdd, -200, 300)
    link(lift, a1, "A")
    link(back, a1, "B")
    a2 = node(m, unreal.MaterialExpressionAdd, -50, 400)
    link(a1, a2, "A")
    link(hit, a2, "B")
    mel.connect_material_property(a2, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m)
    return m


OUTLINE_COLOR_CODE = """
int i = (int)round(VC.r * 255.0 / 16.0);
float3 c = OutCloth;
if (i == 0) c = OutSkin;
if (i == 1) c = OutHair;
if (i == 6 || i >= 10) c = OutGold;
return c;
"""


def build_outline_master():
    """Inverted-hull contour for characters (overlay material): thinner than M_Outline, warm dark colour by region
    (skin brown, hair garnet, cloth dark garnet, trims dark gold) and pushed back in depth so it never pokes through
    sleeves and seams of the body. Faces with B = 1 in the vertex colour (eyeballs and lashes) have no contour."""
    path = MAT_DIR + "/M_OutlineChar"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        m = unreal.load_asset(path)
        mel.delete_all_material_expressions(m)
    else:
        m = tools.create_asset("M_OutlineChar", MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("used_with_skeletal_mesh", True)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("two_sided", True)
    vc = node(m, unreal.MaterialExpressionVertexColor, -1100, -100)
    cu = node(m, unreal.MaterialExpressionCustom, -800, -100, code=OUTLINE_COLOR_CODE, description="OutlineByRegion",
              output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    names = ["VC", "OutSkin", "OutHair", "OutCloth", "OutGold"]
    ins = []
    for nm in names:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", nm)
        ins.append(ci)
    cu.set_editor_property("inputs", ins)
    link(vc, cu, "VC")
    for i, (nm, col) in enumerate((("OutSkin", (0.16, 0.07, 0.04)), ("OutHair", (0.10, 0.015, 0.02)),
                                   ("OutCloth", (0.08, 0.02, 0.02)), ("OutGold", (0.12, 0.06, 0.015)))):
        p = node(m, unreal.MaterialExpressionVectorParameter, -1100, 100 + 130 * i, parameter_name=nm,
                 default_value=unreal.LinearColor(col[0], col[1], col[2], 1))
        link(p, cu, nm)
    mel.connect_material_property(cu, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    # back faces only (TwoSidedSign is +1 on front faces; the FBX keeps the winding)
    sign = node(m, unreal.MaterialExpressionTwoSidedSign, -800, 300)
    neg = node(m, unreal.MaterialExpressionMultiply, -600, 300, const_b=-1.0)
    link(sign, neg, "A")
    sat = node(m, unreal.MaterialExpressionSaturate, -400, 300)
    link(neg, sat, "")
    drawn = custom(m, "return Back * (1.0 - step(0.5, VC.b));", ["Back", "VC"], -200, 300, "ContourMask")
    link(sat, drawn, "Back")
    link(vc, drawn, "VC")
    mel.connect_material_property(drawn, "", unreal.MaterialProperty.MP_OPACITY_MASK)
    # width in cm along the normal grows with the distance to the camera, with a tight clamp
    vn = node(m, unreal.MaterialExpressionVertexNormalWS, -900, 500)
    cam = node(m, unreal.MaterialExpressionCameraPositionWS, -1100, 650)
    wp = node(m, unreal.MaterialExpressionWorldPosition, -1100, 750)
    dist = node(m, unreal.MaterialExpressionDistance, -900, 700)
    link(cam, dist, "A")
    link(wp, dist, "B")
    k = node(m, unreal.MaterialExpressionScalarParameter, -900, 850, parameter_name="WidthPerCm", default_value=0.0009)
    w = node(m, unreal.MaterialExpressionMultiply, -700, 750)
    link(dist, w, "A")
    link(k, w, "B")
    clamp = node(m, unreal.MaterialExpressionClamp, -500, 750, min_default=0.08, max_default=0.9)
    link(w, clamp, "")
    off = node(m, unreal.MaterialExpressionMultiply, -300, 600)
    link(vn, off, "A")
    link(clamp, off, "B")
    # Depth bias: the hull is also pushed away from the camera (cm), so it never pokes through sleeves and seams.
    pdo = node(m, unreal.MaterialExpressionScalarParameter, -500, 1100, parameter_name="DepthPush", default_value=1.5)
    away = node(m, unreal.MaterialExpressionSubtract, -300, 1000)  # world position - camera position = away from the camera
    link(wp, away, "A")
    link(cam, away, "B")
    unit = node(m, unreal.MaterialExpressionNormalize, -150, 1000)
    link(away, unit, "VectorInput")
    push = node(m, unreal.MaterialExpressionMultiply, 0, 1050)
    link(unit, push, "A")
    link(pdo, push, "B")
    tot = node(m, unreal.MaterialExpressionAdd, 150, 800)
    link(off, tot, "A")
    link(push, tot, "B")
    mel.connect_material_property(tot, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    mel.recompile_material(m)
    return m


def make_instance(name, parent, scalars=None, vectors=None, textures=None):
    path = MAT_DIR + "/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        mi = unreal.load_asset(path)
    else:
        mi = tools.create_asset(name, MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mi.set_editor_property("parent", unreal.load_asset(MAT_DIR + "/" + parent))
    for k, v in (scalars or {}).items():
        mel.set_material_instance_scalar_parameter_value(mi, k, v)
    for k, v in (vectors or {}).items():
        mel.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(*v))
    for k, v in (textures or {}).items():
        mel.set_material_instance_texture_parameter_value(mi, k, v)
    mel.update_material_instance(mi)
    return mi


def assign_skeletal(mesh, by_slot, overlay):
    slots = list(mesh.materials)
    for s in slots:
        key = str(s.material_slot_name)
        if key not in by_slot:
            raise RuntimeError("Ranura sin material en %s: %s" % (mesh.get_name(), key))
        s.material_interface = by_slot[key]
    mesh.set_editor_property("materials", slots)
    mesh.set_editor_property("overlay_material", overlay)
    unreal.EditorAssetLibrary.save_loaded_asset(mesh, only_if_is_dirty=False)
    unreal.log("ART_MATS %s %s overlay=%s" % (mesh.get_name(), [(str(s.material_slot_name), s.material_interface.get_name()) for s in mesh.materials],
                                              overlay.get_name()))


def assign_static(mesh, by_slot):
    slots = [str(s.material_slot_name) for s in mesh.static_materials]
    for i, name in enumerate(slots):
        if name not in by_slot:
            raise RuntimeError("Ranura sin material en %s: %s" % (mesh.get_name(), name))
        mesh.set_material(i, by_slot[name])
    unreal.EditorAssetLibrary.save_loaded_asset(mesh, only_if_is_dirty=False)
    unreal.log("ART_MATS %s %s" % (mesh.get_name(), [(n, by_slot[n].get_name()) for n in slots]))


DUMMY_HEX = {"Outfit": "e3c27a", "OutfitDark": "c39a52", "Accent": "f3e6c8", "Cloth": "c8553d", "Pants": "6b4430",
             "Boots": "7b4e2f", "Hilt": "8a5a3b"}  # docs/ART.md: parts of the practice dummy by region index


def character_row(name):
    path = os.path.join(unreal.SystemLibrary.get_project_directory(), "Data", "Characters.csv")
    with open(path, newline="", encoding="utf-8") as f:
        for row in csv.DictReader(f):
            if row["Name"] == name:
                return row
    raise RuntimeError("%s no esta en %s" % (name, path))


# Soft backlight and contour of each twin: crimson for Alba (the defaults of the masters) and blue for Ciro.
TWIN_RIM = {"Alba": (0.60, 0.05, 0.17, 1.0), "Ciro": (0.06, 0.18, 0.52, 1.0)}
TWIN_EDGE = {"Alba": {}, "Ciro": {"EdgeColor": (0.38, 1.05, 2.60, 1.0)}}  # crisp edge light: warm white by default, light blue for Ciro
TWIN_OUTLINE = {"Alba": {}, "Ciro": {"OutHair": (0.012, 0.022, 0.07, 1.0), "OutCloth": (0.012, 0.016, 0.035, 1.0), "OutGold": (0.03, 0.03, 0.04, 1.0)}}


def build_character(name):
    """Instances MI_<Name>_Body/Hair/Face/Blade/Hilt/Outline from the row of Data/Characters.csv, assigned to SK_<Name>."""
    row = character_row(name)
    folder = "/Game/Characters/%s/" % name
    region_colors = {n: hex_to_linear(row[n + "Color"]) for n in REGIONS}
    tex = unreal.load_asset(folder + "T_%s_Face" % name)
    if tex is None:
        raise RuntimeError("Falta T_%s_Face: ejecuta import_twins.py primero" % name)
    pre = "MI_%s_" % name
    paint = {slot: folder + "T_%s_%s" % (name, slot) for slot in ("Body", "Hair")}
    if all(unreal.EditorAssetLibrary.does_asset_exist(p) for p in paint.values()):
        rim = {"RimColor": TWIN_RIM[name], **TWIN_EDGE[name]}
        body = make_instance(pre + "Body", "M_CharPainted", {"Lift": 0.35, "ToneAmount": 0.85, "RimAmount": 0.35, "EdgeAmount": 0.40}, rim,
                             {"PaintTexture": unreal.load_asset(paint["Body"])})
        hair = make_instance(pre + "Hair", "M_CharPainted", {"Lift": 0.90, "ToneAmount": 0.65, "RimAmount": 0.60, "EdgeAmount": 0.55}, rim,
                             {"PaintTexture": unreal.load_asset(paint["Hair"])})
    else:
        body = make_instance(pre + "Body", "M_CharBody", {"Lift": 0.35, "ToneAmount": 0.6}, region_colors)
        hair = make_instance(pre + "Hair", "M_CharBody", {"Lift": 1.0, "ToneAmount": 0.35}, region_colors)
    face = make_instance(pre + "Face", "M_FaceAtlas", {"AtlasFrames": float(ATLAS_FRAMES), "Expression": 0.0, "FaceBright": 3.0},
                         {"SkinColor": region_colors["Skin"]}, {"FaceTexture": tex})
    blade = make_instance(pre + "Blade", "M_Blade", vectors={"BladeColor": region_colors["Blade"]})
    hilt = make_instance(pre + "Hilt", "M_CharBody", {"Lift": 0.35}, region_colors)
    outline = make_instance(pre + "Outline", "M_OutlineChar", vectors=TWIN_OUTLINE[name])
    assign_skeletal(unreal.load_asset(folder + "SK_" + name), {"Body": body, "Hair": hair, "Face": face}, outline)
    return blade, hilt


def run():
    build_face_master()
    build_painted_master()
    build_outline_master()
    blade, hilt = build_character("Alba")
    build_character("Ciro")
    assign_static(unreal.load_asset("/Game/Props/Blade/SM_Blade"), {"Blade": blade, "Hilt": hilt})
    colors = {n: hex_to_linear(row_hex) for n, row_hex in DUMMY_HEX.items()}
    dummy = make_instance("MI_Dummy_Body", "M_CharBody", {"Lift": 0.35, "ToneAmount": 0.0}, colors)
    assign_static(unreal.load_asset("/Game/Props/Dummy/SM_Dummy"), {"Body": dummy})
    if hasattr(unreal, "AssetCompilingManager"):
        unreal.AssetCompilingManager.get().finish_all_compilation()
    unreal.EditorAssetLibrary.save_directory(MAT_DIR, only_if_is_dirty=True, recursive=True)


run()
