"""Creates the master materials of the look test in /Game/Materials (reproducible, no manual steps).

Route 1: M_Lit (Default Lit, lit by Lumen) + M_PP_Anime (post-process: bands and contour).
Route 2: M_Toon (anime shading inside the mesh material, controlled light) + M_Outline (inverted hull).
Shared: M_Water, M_Hidden.
"""
import unreal

MAT_DIR = "/Game/Materials"
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def get_material(name):
    path = MAT_DIR + "/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        mat = unreal.load_asset(path)
        mel.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name, MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    return mat


def node(mat, cls, x, y, **props):
    e = mel.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def vec(mat, name, color, x, y):
    return node(mat, unreal.MaterialExpressionVectorParameter, x, y,
                parameter_name=name, default_value=unreal.LinearColor(*color))


def scalar(mat, name, value, x, y):
    return node(mat, unreal.MaterialExpressionScalarParameter, x, y,
                parameter_name=name, default_value=value)


def custom(mat, code, inputs, out_type, x, y, desc="Custom"):
    c = node(mat, unreal.MaterialExpressionCustom, x, y, code=code, description=desc, output_type=out_type)
    ins = []
    for n in inputs:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", n)
        ins.append(ci)
    c.set_editor_property("inputs", ins)
    return c


def hit_flash(mat, x, y):
    """Soft light tint driven by the scalar HitFlash (0 = normal, 1 = tint). Code animates it; capped at 45% of HitColor."""
    f = scalar(mat, "HitFlash", 0.0, x, y)
    col = vec(mat, "HitColor", (1.0, 0.93, 0.8, 1), x, y + 120)
    k = node(mat, unreal.MaterialExpressionMultiply, x + 250, y, const_b=0.45)
    link(f, k, "A")
    out = node(mat, unreal.MaterialExpressionMultiply, x + 450, y + 60)
    link(k, out, "A")
    link(col, out, "B")
    return out


def usages(mat):
    mat.set_editor_property("used_with_skeletal_mesh", True)


def link(a, b, pin, out=""):
    mel.connect_material_expressions(a, out, b, pin)


F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3
F1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1


def base_color_nodes(mat, x, y):
    """BaseColor parameter mixed with vertex colour (UseVC = 1 uses the mesh colours)."""
    base = vec(mat, "BaseColor", (0.5, 0.5, 0.5, 1), x, y)
    vc = node(mat, unreal.MaterialExpressionVertexColor, x, y + 150)
    use = scalar(mat, "UseVC", 0.0, x, y + 300)
    lerp = node(mat, unreal.MaterialExpressionLinearInterpolate, x + 250, y + 100)
    link(base, lerp, "A")
    link(vc, lerp, "B")
    link(use, lerp, "Alpha")
    return lerp


def build_lit():
    m = get_material("M_Lit")
    usages(m)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    base = base_color_nodes(m, -900, 0)
    mel.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = scalar(m, "Roughness", 0.85, -900, 500)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    em = vec(m, "EmissiveColor", (0, 0, 0, 1), -900, 650)
    es = scalar(m, "EmissiveStrength", 1.0, -900, 800)
    mul = node(m, unreal.MaterialExpressionMultiply, -600, 700)
    link(em, mul, "A")
    link(es, mul, "B")
    hit = hit_flash(m, -900, 950)
    add = node(m, unreal.MaterialExpressionAdd, -300, 700)
    link(mul, add, "A")
    link(hit, add, "B")
    mel.connect_material_property(add, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m)
    return m


TOON_CODE = """
float3 n = normalize(N);
float3 l = normalize(LDir);
float3 v = normalize(V);
float t = dot(n, l) * 0.5 + 0.5;
float b1 = smoothstep(0.36, 0.40, t);
float b2 = smoothstep(0.62, 0.66, t);
float band = 0.52 + 0.26 * b1 + 0.22 * b2;
float3 shaded = lerp(Base * ShadeTint, Base, band);
float hemi = lerp(0.9, 1.05, n.z * 0.5 + 0.5);
float rim = smoothstep(0.55, 0.62, pow(saturate(1.0 - dot(n, v)), 3.0)) * saturate(t + 0.2);
return shaded * hemi + RimColor * rim;
"""


def build_toon():
    m = get_material("M_Toon")
    usages(m)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    base = base_color_nodes(m, -1300, 0)
    n = node(m, unreal.MaterialExpressionPixelNormalWS, -1300, 500)
    v = node(m, unreal.MaterialExpressionCameraVectorWS, -1300, 600)
    ld = vec(m, "LightDir", (0.5, -0.5, 0.7, 1), -1300, 700)
    st = vec(m, "ShadeTint", (0.55, 0.5, 0.78, 1), -1300, 850)
    rc = vec(m, "RimColor", (0.12, 0.1, 0.18, 1), -1300, 1000)
    c = custom(m, TOON_CODE, ["Base", "N", "V", "LDir", "ShadeTint", "RimColor"], F3, -900, 300, "ToonShade")
    for src, pin in ((base, "Base"), (n, "N"), (v, "V"), (ld, "LDir"), (st, "ShadeTint"), (rc, "RimColor")):
        link(src, c, pin)
    em = vec(m, "EmissiveColor", (0, 0, 0, 1), -900, 700)
    es = scalar(m, "EmissiveStrength", 1.0, -900, 850)
    mul = node(m, unreal.MaterialExpressionMultiply, -600, 750)
    link(em, mul, "A")
    link(es, mul, "B")
    add = node(m, unreal.MaterialExpressionAdd, -300, 400)
    link(c, add, "A")
    link(mul, add, "B")
    hit = hit_flash(m, -900, 1150)
    add2 = node(m, unreal.MaterialExpressionAdd, -100, 450)
    link(add, add2, "A")
    link(hit, add2, "B")
    mel.connect_material_property(add2, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m)
    return m


def build_outline():
    """Inverted hull: back faces pushed along the normal, constant width on screen."""
    m = get_material("M_Outline")
    usages(m)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("two_sided", True)
    col = vec(m, "OutlineColor", (0.03, 0.02, 0.06, 1), -900, 0)
    mel.connect_material_property(col, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    # mask: only back faces (TwoSidedSign is +1 on front faces)
    sign = node(m, unreal.MaterialExpressionTwoSidedSign, -900, 200)
    flip = scalar(m, "FlipMask", 0.0, -1100, 120)  # 1 for meshes imported with reversed winding (glTF hull)
    f2 = node(m, unreal.MaterialExpressionMultiply, -950, 120, const_b=2.0)
    link(flip, f2, "A")
    f3 = node(m, unreal.MaterialExpressionAdd, -820, 120, const_b=-1.0)
    link(f2, f3, "A")
    neg = node(m, unreal.MaterialExpressionMultiply, -700, 200)
    link(sign, neg, "A")
    link(f3, neg, "B")
    sat = node(m, unreal.MaterialExpressionSaturate, -500, 200)
    link(neg, sat, "")
    mel.connect_material_property(sat, "", unreal.MaterialProperty.MP_OPACITY_MASK)
    # offset: normal * width (cm), width grows with distance to keep the line constant on screen
    vn = node(m, unreal.MaterialExpressionVertexNormalWS, -900, 400)
    cam = node(m, unreal.MaterialExpressionCameraPositionWS, -1100, 550)
    wp = node(m, unreal.MaterialExpressionWorldPosition, -1100, 650)
    dist = node(m, unreal.MaterialExpressionDistance, -900, 600)
    link(cam, dist, "A")
    link(wp, dist, "B")
    k = scalar(m, "WidthPerCm", 0.0022, -900, 750)
    w = node(m, unreal.MaterialExpressionMultiply, -700, 650)
    link(dist, w, "A")
    link(k, w, "B")
    clamp = node(m, unreal.MaterialExpressionClamp, -500, 650, min_default=0.25, max_default=3.0)
    link(w, clamp, "")
    push = scalar(m, "Push", 1.0, -500, 800)
    wpush = node(m, unreal.MaterialExpressionMultiply, -300, 700)
    link(clamp, wpush, "A")
    link(push, wpush, "B")
    off = node(m, unreal.MaterialExpressionMultiply, -100, 500)
    link(vn, off, "A")
    link(wpush, off, "B")
    mel.connect_material_property(off, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    mel.recompile_material(m)
    return m


def build_hidden():
    m = get_material("M_Hidden")
    usages(m)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    z = node(m, unreal.MaterialExpressionConstant, -400, 0, r=0.0)
    mel.connect_material_property(z, "", unreal.MaterialProperty.MP_OPACITY_MASK)
    mel.recompile_material(m)
    return m


WATER_CODE = """
float t = Time * Speed;
float2 p = WP.xy * 0.01;
float w = sin(p.x * 1.3 + t) * 0.5 + sin(p.y * 1.7 - t * 0.8) * 0.5 + sin((p.x + p.y) * 2.1 + t * 0.6) * 0.3;
float k = w * 0.5 + 0.5;
float3 c = lerp(Deep, Shallow, step(0.42, k) * 0.6 + step(0.72, k) * 0.4);
float fres = pow(saturate(1.0 - abs(dot(normalize(V), float3(0, 0, 1)))), 3.0);
float foam = step(0.93, k) * 0.7;
return lerp(c, Foam, saturate(foam + fres * 0.5));
"""


def build_water():
    m = get_material("M_Water")
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    wp = node(m, unreal.MaterialExpressionWorldPosition, -1100, 0)
    t = node(m, unreal.MaterialExpressionTime, -1100, 150)
    v = node(m, unreal.MaterialExpressionCameraVectorWS, -1100, 300)
    sp = scalar(m, "Speed", 0.6, -1100, 450)
    deep = vec(m, "Deep", (0.05, 0.28, 0.5, 1), -1100, 600)
    shal = vec(m, "Shallow", (0.12, 0.55, 0.7, 1), -1100, 750)
    foam = vec(m, "Foam", (0.85, 0.97, 1.0, 1), -1100, 900)
    c = custom(m, WATER_CODE, ["WP", "Time", "V", "Speed", "Deep", "Shallow", "Foam"], F3, -700, 300, "WaterBands")
    for src, pin in ((wp, "WP"), (t, "Time"), (v, "V"), (sp, "Speed"), (deep, "Deep"), (shal, "Shallow"), (foam, "Foam")):
        link(src, c, pin)
    mel.connect_material_property(c, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    op = scalar(m, "Opacity", 0.82, -700, 600)
    mel.connect_material_property(op, "", unreal.MaterialProperty.MP_OPACITY)
    mel.recompile_material(m)
    return m


PP_CODE = """
float2 px = View.ViewSizeAndInvSize.zw * Thick;
float2 uv0 = ViewportUVToSceneTextureUV(UV, 14);
float3 c = SC0.rgb;
float3 wnDummy = WN.xyz * 0.0;

// --- bands ---
float L = dot(c, float3(0.299, 0.587, 0.114));
float x = L * Bands;
float f = floor(x);
float s = smoothstep(0.5 - Soft, 0.5 + Soft, x - f);
float Lq = max((f + s) / Bands, 0.05);
float3 banded = c * clamp(Lq / max(L, 0.02), 0.0, 3.0);
banded = lerp(float3(Lq, Lq, Lq), banded, Sat);
banded = lerp(banded, banded * ShadowTint, saturate(1.0 - Lq * 1.6));
float3 outc = lerp(c, banded, BandStrength);

// --- contour (depth second difference + normal difference) ---
float d0 = CalcSceneDepth(ViewportUVToSceneTextureUV(UV, 1));
float dl = CalcSceneDepth(ViewportUVToSceneTextureUV(UV + float2(-px.x, 0), 1));
float dr = CalcSceneDepth(ViewportUVToSceneTextureUV(UV + float2( px.x, 0), 1));
float du = CalcSceneDepth(ViewportUVToSceneTextureUV(UV + float2(0, -px.y), 1));
float dd = CalcSceneDepth(ViewportUVToSceneTextureUV(UV + float2(0,  px.y), 1));
float ed = (abs(dl + dr - 2.0 * d0) + abs(du + dd - 2.0 * d0)) / max(d0, 1.0);
float edge = saturate((ed - DepthThr) / DepthThr);

float3 n0 = SceneTextureLookup(uv0, 8, false).xyz;
float3 nl = SceneTextureLookup(ViewportUVToSceneTextureUV(UV + float2(-px.x, 0), 8), 8, false).xyz;
float3 nr = SceneTextureLookup(ViewportUVToSceneTextureUV(UV + float2( px.x, 0), 8), 8, false).xyz;
float3 nu = SceneTextureLookup(ViewportUVToSceneTextureUV(UV + float2(0, -px.y), 8), 8, false).xyz;
float3 nd = SceneTextureLookup(ViewportUVToSceneTextureUV(UV + float2(0,  px.y), 8), 8, false).xyz;
float en = 4.0 - dot(n0, nl) - dot(n0, nr) - dot(n0, nu) - dot(n0, nd);
edge = max(edge, saturate((en - NormalThr) / NormalThr));
edge *= OutlineStrength * saturate(1.0 - (d0 - FadeStart) / FadeLen);
return lerp(outc, OutlineColor, saturate(edge)) + wnDummy;
"""


def build_post():
    m = get_material("M_PP_Anime")
    m.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    m.set_editor_property("blendable_location", unreal.BlendableLocation.BL_SCENE_COLOR_AFTER_TONEMAPPING)
    uv = node(m, unreal.MaterialExpressionTextureCoordinate, -1400, 0)
    params = [
        ("Thick", 1.2), ("Bands", 4.0), ("Soft", 0.12), ("Sat", 1.25), ("BandStrength", 1.0),
        ("DepthThr", 0.006), ("NormalThr", 0.35), ("OutlineStrength", 1.0), ("FadeStart", 6000.0), ("FadeLen", 6000.0),
    ]
    sc0 = node(m, unreal.MaterialExpressionSceneTexture, -1400, -300,
               scene_texture_id=unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    wn = node(m, unreal.MaterialExpressionSceneTexture, -1400, -150,
              scene_texture_id=unreal.SceneTextureId.PPI_WORLD_NORMAL)
    names = ["UV", "SC0", "WN"]
    nodes = [uv, sc0, wn]
    y = 150
    for n, d in params:
        nodes.append(scalar(m, n, d, -1400, y))
        names.append(n)
        y += 130
    st = vec(m, "ShadowTint", (0.82, 0.78, 1.1, 1), -1400, y)
    oc = vec(m, "OutlineColor", (0.05, 0.03, 0.09, 1), -1400, y + 150)
    nodes += [st, oc]
    names += ["ShadowTint", "OutlineColor"]
    c = custom(m, PP_CODE, names, F3, -900, 300, "AnimePost")
    for src, pin in zip(nodes, names):
        link(src, c, pin)
    mel.connect_material_property(c, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m)
    return m


def run():
    unreal.EditorAssetLibrary.make_directory(MAT_DIR)
    for fn in (build_lit, build_toon, build_outline, build_hidden, build_water, build_post):
        mat = fn()
        unreal.log("MATERIAL " + mat.get_path_name())
    if hasattr(unreal, "AssetCompilingManager"):
        unreal.AssetCompilingManager.get().finish_all_compilation()
    unreal.EditorAssetLibrary.save_directory(MAT_DIR, only_if_is_dirty=False, recursive=True)


run()
