"""Creates the master materials of the look test in /Game/Materials (reproducible, no manual steps).

Route 1: M_Lit (Default Lit, lit by Lumen) + M_PP_Anime (post-process: bands and contour).
Route 2: M_Toon (anime shading inside the mesh material, controlled light) + M_Outline (inverted hull).
Shared: M_Water.
"""
import builtins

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
// Depth, normal and stencil have the render resolution (below the output one with screen percentage < 100): every lookup is
// clamped to the rendered rectangle, or the last row and column read outside of it and draw a dark line on the edges.
float2 uvDepth = ClampSceneTextureUV(ViewportUVToSceneTextureUV(UV, 1), 1);
float3 wnDummy = WN.xyz * 0.0;

// --- bands (quantised in perceptual space so dark scenes still show clear steps) ---
float L = dot(c, float3(0.299, 0.587, 0.114));
float Lg = pow(max(L, 1e-4), 0.4545);
float x = saturate((Lg - BandLo) / (BandHi - BandLo)) * Bands;
float f = floor(x);
float s = smoothstep(0.5 - Soft, 0.5 + Soft, x - f);
float Lq = BandLo + (f + s) / Bands * (BandHi - BandLo);
float ratio = pow(Lq / max(Lg, 0.03), 2.2);
ratio = clamp(ratio, 0.3, 2.0);
if (Lg < BandLo) ratio = min(ratio, 1.0);
// Characters (custom stencil > 0) keep highlights above the top band: the glow of the Light Blade must stay near white
// instead of being capped to the brightest band (that read as flat beige). Everything else keeps the cap.
float stHere = SceneTextureLookup(uvDepth, STENCIL_ID, false).x;
if (stHere > 0.5 && Lg > BandHi) ratio = 1.0;
float3 banded = c * ratio;
banded = lerp(float3(L, L, L) * ratio, banded, Sat);
banded = lerp(banded, banded * ShadowTint, saturate(1.0 - Lq * 1.5));
float3 outc = lerp(c, banded, BandStrength);

// --- contour ---
// Depth: second difference of the INVERSE depth. 1/z is linear in screen space on any plane, so flat ground at a
// grazing angle gives zero (the plain depth second difference gave horizontal stripes on distant ground);
// only silhouettes and creases give a real response.
float2 uvl = saturate(UV + float2(-px.x, 0));
float2 uvr = saturate(UV + float2( px.x, 0));
float2 uvu = saturate(UV + float2(0, -px.y));
float2 uvd = saturate(UV + float2(0,  px.y));
float i0 = 1.0 / max(CalcSceneDepth(ClampSceneTextureUV(ViewportUVToSceneTextureUV(UV, 1), 1)), 1.0);
float il = 1.0 / max(CalcSceneDepth(ClampSceneTextureUV(ViewportUVToSceneTextureUV(uvl, 1), 1)), 1.0);
float ir = 1.0 / max(CalcSceneDepth(ClampSceneTextureUV(ViewportUVToSceneTextureUV(uvr, 1), 1)), 1.0);
float iu = 1.0 / max(CalcSceneDepth(ClampSceneTextureUV(ViewportUVToSceneTextureUV(uvu, 1), 1)), 1.0);
float id = 1.0 / max(CalcSceneDepth(ClampSceneTextureUV(ViewportUVToSceneTextureUV(uvd, 1), 1)), 1.0);
float d0 = 1.0 / i0;
float ed = (abs(il + ir - 2.0 * i0) + abs(iu + id - 2.0 * i0)) / i0;
float edge = saturate((ed - DepthThr) / DepthThr);

float3 n0 = SceneTextureLookup(uvDepth, 8, false).xyz;
float3 nl = SceneTextureLookup(ClampSceneTextureUV(ViewportUVToSceneTextureUV(uvl, 8), 8), 8, false).xyz;
float3 nr = SceneTextureLookup(ClampSceneTextureUV(ViewportUVToSceneTextureUV(uvr, 8), 8), 8, false).xyz;
float3 nu = SceneTextureLookup(ClampSceneTextureUV(ViewportUVToSceneTextureUV(uvu, 8), 8), 8, false).xyz;
float3 nd = SceneTextureLookup(ClampSceneTextureUV(ViewportUVToSceneTextureUV(uvd, 8), 8), 8, false).xyz;
float en = 4.0 - dot(n0, nl) - dot(n0, nr) - dot(n0, nu) - dot(n0, nd);
edge = max(edge, saturate((en - NormalThr) / NormalThr));
edge *= OutlineStrength * saturate(1.0 - (d0 - FadeStart) / FadeLen);

// Characters (custom stencil > 0, set on their components) get no post-process lines inside or next to their
// silhouette: the inverted hull of the mesh draws the outer line.
float st = SceneTextureLookup(uvDepth, STENCIL_ID, false).x;
st = max(st, SceneTextureLookup(ClampSceneTextureUV(ViewportUVToSceneTextureUV(saturate(UV + float2(-px.x, 0) * 2.0), STENCIL_ID), STENCIL_ID), STENCIL_ID, false).x);
st = max(st, SceneTextureLookup(ClampSceneTextureUV(ViewportUVToSceneTextureUV(saturate(UV + float2( px.x, 0) * 2.0), STENCIL_ID), STENCIL_ID), STENCIL_ID, false).x);
st = max(st, SceneTextureLookup(ClampSceneTextureUV(ViewportUVToSceneTextureUV(saturate(UV + float2(0, -px.y) * 2.0), STENCIL_ID), STENCIL_ID), STENCIL_ID, false).x);
st = max(st, SceneTextureLookup(ClampSceneTextureUV(ViewportUVToSceneTextureUV(saturate(UV + float2(0,  px.y) * 2.0), STENCIL_ID), STENCIL_ID), STENCIL_ID, false).x);
edge *= 1.0 - saturate(st * 4.0);
return lerp(outc, OutlineColor, saturate(edge)) + wnDummy;
"""


def build_post():
    m = get_material("M_PP_Anime")
    m.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    m.set_editor_property("blendable_location", unreal.BlendableLocation.BL_SCENE_COLOR_AFTER_TONEMAPPING)
    uv = node(m, unreal.MaterialExpressionTextureCoordinate, -1400, 0)
    params = [
        ("Thick", 1.2), ("Bands", 3.0), ("Soft", 0.06), ("Sat", 1.25), ("BandStrength", 1.0), ("BandLo", 0.12), ("BandHi", 0.78),
        ("DepthThr", 0.02), ("NormalThr", 0.35), ("OutlineStrength", 1.0), ("FadeStart", 6000.0), ("FadeLen", 6000.0),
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
    code = PP_CODE.replace("STENCIL_ID", str(int(unreal.SceneTextureId.PPI_CUSTOM_STENCIL.value)))
    c = custom(m, code, names, F3, -900, 300, "AnimePost")
    for src, pin in zip(nodes, names):
        link(src, c, pin)
    mel.connect_material_property(c, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m)
    return m


REGIONS = ("Skin", "Hair", "Eyes", "Iris", "Outfit", "OutfitDark", "Accent", "Cloth", "Pants", "Boots", "Blade", "Hilt", "Guard")
# Alba defaults (Data/Characters.csv, sRGB hex); each character instance overrides them.
ALBA_HEX = ("f1c6a4", "8a3a2c", "2b1d2e", "c9782f", "e8734f", "a8452f", "f4bd4f", "f2a93b", "4a3a5c", "5b3a29",
            "fff1b8", "6b4b2e", "e8c25a")


def hex_to_linear(h):
    out = []
    for i in (0, 2, 4):
        v = int(h[i:i + 2], 16) / 255.0
        out.append(v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4)
    return tuple(out) + (1.0,)


REGION_CODE = """
float r = VC.r;
if (VCSrgb > 0.5) r = pow(saturate(r), 0.4545);
int i = (int)round(r * 255.0 / 16.0);
float3 c = C0;
if (i == 1) c = C1;
if (i == 2) c = C2;
if (i == 3) c = C3;
if (i == 4) c = C4;
if (i == 5) c = C5;
if (i == 6) c = C6;
if (i == 7) c = C7;
if (i == 8) c = C8;
if (i == 9) c = C9;
if (i == 10) c = C10;
if (i == 11) c = C11;
if (i >= 12) c = C12;
return c;
"""


def build_char_body():
    """Character body: region index in vertex colour R = round(R*255/16) (contract with the Blender export), one
    colour parameter per region. Default Lit: lit by Lumen, bands and contour come from M_PP_Anime."""
    m = get_material("M_CharBody")
    usages(m)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    vc = node(m, unreal.MaterialExpressionVertexColor, -1500, 0)
    srgb = scalar(m, "VCSrgb", 0.0, -1500, 150)  # 1 if the importer stores the vertex colours gamma-encoded
    cols = [vec(m, n, hex_to_linear(h), -1500, 300 + 150 * i) for i, (n, h) in enumerate(zip(REGIONS, ALBA_HEX))]
    names = ["VC", "VCSrgb"] + ["C%d" % i for i in range(13)]
    c = custom(m, REGION_CODE, names, F3, -1000, 300, "RegionColor")
    for src, pin in zip([vc, srgb] + cols, names):
        link(src, c, pin)
    # G = tone that darkens the colour (inside of hair 0.72, inside of cape and skirt 0.70, sole 0.55; 1 elsewhere).
    # ToneAmount softens it (1 = full, 0 = ignore): with the bands of the post-process the full tone turned hair almost black.
    tone = custom(m, "float g = VC.g; if (VCSrgb > 0.5) g = pow(saturate(g), 0.4545); return lerp(1.0, g, ToneAmount);",
                  ["VC", "VCSrgb", "ToneAmount"], F1, -1000, 550, "ToneMul")
    link(vc, tone, "VC")
    link(srgb, tone, "VCSrgb")
    link(scalar(m, "ToneAmount", 0.6, -1300, 600), tone, "ToneAmount")
    shaded = node(m, unreal.MaterialExpressionMultiply, -700, 300)
    link(c, shaded, "A")
    link(tone, shaded, "B")
    mel.connect_material_property(shaded, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = scalar(m, "Roughness", 0.8, -1000, 100)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    # Soft glow only on the blade region (10): constant, never pulses.
    mask = custom(m, "float r = VC.r; if (VCSrgb > 0.5) r = pow(saturate(r), 0.4545); return round(r * 255.0 / 16.0) == 10.0 ? 1.0 : 0.0;",
                  ["VC", "VCSrgb"], F1, -1000, 700, "BladeMask")
    link(vc, mask, "VC")
    link(srgb, mask, "VCSrgb")
    glow = scalar(m, "BladeGlow", 5.0, -1000, 850)  # constant: never pulses
    gm = node(m, unreal.MaterialExpressionMultiply, -700, 750)
    link(mask, gm, "A")
    link(glow, gm, "B")
    white = node(m, unreal.MaterialExpressionLinearInterpolate, -700, 950, const_b=1.0)  # region colour pulled towards white
    # (B is a scalar constant: lerp(colour, 1, WhiteMix))
    link(c, white, "A")
    link(scalar(m, "GlowWhite", 0.5, -1000, 1000), white, "Alpha")
    em = node(m, unreal.MaterialExpressionMultiply, -500, 750)
    link(white, em, "A")
    link(gm, em, "B")
    hit = hit_flash(m, -1000, 1000)
    add = node(m, unreal.MaterialExpressionAdd, -300, 800)
    link(em, add, "A")
    link(hit, add, "B")
    # Lift: part of the colour is emitted so shadowed sides never go to black (soft shadows on skin, hair and cloth).
    lift = scalar(m, "Lift", 0.3, -1000, 1150)
    lm = node(m, unreal.MaterialExpressionMultiply, -500, 1000)
    link(shaded, lm, "A")
    link(lift, lm, "B")
    add2 = node(m, unreal.MaterialExpressionAdd, -100, 850)
    link(add, add2, "A")
    link(lm, add2, "B")
    mel.connect_material_property(add2, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m)
    return m


def build_blade():
    """Blade of the Light Blade (own slot): soft constant emission, no flashing."""
    m = get_material("M_Blade")
    usages(m)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    col = vec(m, "BladeColor", hex_to_linear("fff1b8"), -900, 0)
    mel.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = scalar(m, "Roughness", 0.35, -900, 200)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    # Light blade: cream edge almost white with a soft constant glow (bloom does the rest); no pulses, no flicker.
    glow = scalar(m, "Glow", 28.0, -900, 350)  # enough energy for a visible halo on a thin blade at 4K
    white = node(m, unreal.MaterialExpressionLinearInterpolate, -750, 150, const_b=1.0)
    link(col, white, "A")
    link(scalar(m, "GlowWhite", 0.3, -900, 450), white, "Alpha")
    em = node(m, unreal.MaterialExpressionMultiply, -600, 100)
    link(white, em, "A")
    link(glow, em, "B")
    hit = hit_flash(m, -900, 550)
    add = node(m, unreal.MaterialExpressionAdd, -300, 200)
    link(em, add, "A")
    link(hit, add, "B")
    mel.connect_material_property(add, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m)
    return m


def make_instance(name, parent_name, vectors):
    path = MAT_DIR + "/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        mi = unreal.load_asset(path)
    else:
        mi = tools.create_asset(name, MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mi.set_editor_property("parent", unreal.load_asset(MAT_DIR + "/" + parent_name))
    for k, v in vectors.items():
        mel.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(*v))
    mel.update_material_instance(mi)


def run():
    unreal.EditorAssetLibrary.make_directory(MAT_DIR)
    for fn in (build_lit, build_toon, build_outline, build_water, build_post, build_char_body, build_blade):
        mat = fn()
        unreal.log("MATERIAL " + mat.get_path_name())
    make_instance("MI_Char_Default", "M_CharBody", {n: hex_to_linear(h) for n, h in zip(REGIONS, ALBA_HEX)})
    make_instance("MI_Blade_Default", "M_Blade", {})
    if hasattr(unreal, "AssetCompilingManager"):
        unreal.AssetCompilingManager.get().finish_all_compilation()
    unreal.EditorAssetLibrary.save_directory(MAT_DIR, only_if_is_dirty=False, recursive=True)


# A script that only needs one builder sets builtins.CENIZA_NO_BUILD before importing this module.
if not getattr(builtins, "CENIZA_NO_BUILD", False):
    run()
