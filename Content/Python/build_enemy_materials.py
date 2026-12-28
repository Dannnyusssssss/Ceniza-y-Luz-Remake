"""Materials of the enemies, the Tirador projectile and the lock-on marker (run after import_enemies.py and
build_materials.py). Reproducible: every colour comes from Data/Enemies.csv (BodyColor, AccentColor, GlowColor) with the
formula of docs/ART.md, so a change in the CSV plus a re-import regenerates the instances; nothing is edited by hand.

Masters in /Game/Materials:
  M_Enemy         hybrid route (Default Lit + Lumen, bands and contour from M_PP_Anime, like M_CharBody). Region index in the
                  vertex colour R (docs/ART.md, enemies table). Scalar parameters for the game code (MID on every slot):
                    WindupGlow 0..1  attack warning: the Glow slot rises from its resting emission to a strong warm light, the
                                     body takes a warm tint and a fresnel rim light (seen from any angle, also from behind). Smooth and constant: the code ramps it, never blinks it.
                    RimRest          strength of the constant light rim at rest (lit albedo; body instances only; fades out with WindupGlow).
                    Dissolve   0..1  0 = whole, 1 = gone. Dissolves into ash from the feet upwards with a noise edge (grey ash and
                                     amber embers, no red). Run 1 -> 0 to rise out of the mist when spawning.
                    HitFlash   0..1  soft light tint (capped at 45 %); the code limits its frequency.
  M_EnemyPainted  the same route and parameters for the enemies with painted textures (import_enemies.PAINTED). Color (sRGB),
                  Masks (linear: R glow at rest, G glow added by the warning, B polish) and Normal (green down).
  M_OutlineEnemy  inverted-hull contour (overlay material), dark tint of the body colour. It has the same Dissolve parameter and the
                  same mask, so the contour disappears with the body (the code needs a MID for the overlay too).
  M_LockOn        unlit marker of the locked target.
Instances: MI_<Enemy>_Body, MI_<Enemy>_Glow, MI_<Enemy>_Outline (assigned to SK_<Enemy>: slots Body and Glow plus the overlay),
MI_Projectile_Body, MI_Projectile_Glow (assigned to SM_TiradorProjectile), MI_LockOn.
Static mesh /Game/Props/LockOn/SM_LockOnMarker (downward pointing triangular pyramid, origin at the tip, 24 cm tall).
Environment variable CENIZA_ENEMIES (comma separated names) limits the instances to those enemies and leaves M_Enemy and
everything else as it is.
Stencil: characters, enemies and the projectile share CustomDepth stencil 1 (set by the game code on the component).
"""
import csv
import os
import unreal

MAT_DIR = "/Game/Materials"
ENEMY_DIR = "/Game/Characters/Enemies"
LOCKON_DIR = "/Game/Props/LockOn"
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3
F2 = unreal.CustomMaterialOutputType.CMOT_FLOAT2
F1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1

GLOW_REST = 1.6   # emission of the Glow slot at rest (eyes, embers): soft and constant
GLOW_PEAK = 12.0   # emission of the Glow slot at WindupGlow = 1
PROJECTILE_GLOW = 3.0
# Soft rim of the body at rest (constant, never pulses): the albedo of the grazing surfaces is pulled towards a light tint of
# the body colour, so the sun draws the silhouette over ground of the same luminance and the shade stays dark. It is not
# emission, and it fades out as the warning takes over.
RIM_REST = 4.0          # strength: blend = saturate(fresnel * RIM_REST)
RIM_REST_EXPONENT = 3.0  # higher = thinner rim
RIM_REST_WHITE = 0.7    # how far the rim tint goes from the body colour towards white
# Warm tint of the body during the warning. Raised with the rest rim so the warning still stands out over the lighter rest.
BODY_WARN = 0.8
# Enemies with painted textures (the same list as import_enemies.py).
PAINTED = ("Brumilla", "Acechador", "Coloso", "Tirador")
PAINTED_GLOW_PEAK = 4.5    # emission added by the warning where the mask says so
PAINTED_BODY_WARN = 0.55   # warm tint of the painted body during the warning
PAINTED_ASH = (0.13, 0.12, 0.15)  # ash of the dissolve on the painted bodies (linear)
PAINTED_EMBER = 2.4        # emission of the burning front
# Low quality has no dynamic GI: the sky light is not occluded, so the rim at rest and the paint turn almost white. These
# factors apply only to the Low material quality level (Low effects group); the other levels do not change.
PAINTED_LOW_RIM = 0.5      # share of RimRest
PAINTED_LOW_PAINT = 0.85   # share of the albedo
# The projectile keeps its amber colour whatever WindupGlow does: constant emission, no white mix, no body tint or rim.
PROJECTILE_FIXED = {"GlowPeak": PROJECTILE_GLOW, "WarnWhite": 0.0, "BodyWarn": 0.0, "RimWarn": 0.0}


# --- colours (docs/ART.md): blends in sRGB, then to linear for the material ---
def srgb(h):
    h = h.lstrip("#")
    return tuple(int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4))


def to_linear(c):
    return tuple((v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4) for v in c) + (1.0,)


def mix(a, b, t):
    return tuple(x + (y - x) * t for x, y in zip(a, b))


def scale(c, k):
    return tuple(min(1.0, v * k) for v in c)


def region_colors(body_hex, accent_hex, glow_hex):
    """The 13 regions of the enemies table (sRGB) -> linear."""
    body, accent, glow = srgb(body_hex), srgb(accent_hex), srgb(glow_hex)
    white = (1.0, 1.0, 1.0)
    regions = [
        srgb("#fff8e6"),            # 0 eye shine / hot spot
        scale(body, 0.78),          # 1 stone
        glow,                       # 2 eyes (warning)
        srgb("#1a1226"),            # 3 pupil and mouth
        body,                       # 4 body
        scale(body, 0.62),          # 5 belly and underside
        mix(body, white, 0.22),     # 6 upper part
        accent,                     # 7 tufts, mask, cannon ring
        mix(accent, white, 0.35),   # 8 tuft tips
        glow,                       # 9 embers
        srgb("#e8dfcf"),            # 10 fangs
        scale(body, 0.45),          # 11 brows and nose
        mix(body, srgb("#c070a0"), 0.35),  # 12 blush
    ]
    return [to_linear(c) for c in regions]


def enemy_rows():
    path = os.path.join(unreal.SystemLibrary.get_project_directory(), "Data", "Enemies.csv")
    with open(path, newline="", encoding="utf-8-sig") as f:
        return {r["Name"]: r for r in csv.DictReader(f)}


# --- material helpers ---
def get_material(name):
    path = MAT_DIR + "/" + name
    if eal.does_asset_exist(path):
        m = unreal.load_asset(path)
        mel.delete_all_material_expressions(m)
    else:
        m = tools.create_asset(name, MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    return m


def node(mat, cls, x, y, **props):
    e = mel.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def vec(mat, name, color, x, y):
    return node(mat, unreal.MaterialExpressionVectorParameter, x, y, parameter_name=name,
                default_value=unreal.LinearColor(*color))


def sca(mat, name, value, x, y):
    return node(mat, unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=value)


def link(a, b, pin, out=""):
    mel.connect_material_expressions(a, out, b, pin)


def mul(mat, a, b, x, y, out_a="", out_b=""):
    n = node(mat, unreal.MaterialExpressionMultiply, x, y)
    mel.connect_material_expressions(a, out_a, n, "A")
    mel.connect_material_expressions(b, out_b, n, "B")
    return n


def add(mat, a, b, x, y):
    n = node(mat, unreal.MaterialExpressionAdd, x, y)
    link(a, n, "A")
    link(b, n, "B")
    return n


def custom(mat, code, inputs, out_type, x, y, desc):
    c = node(mat, unreal.MaterialExpressionCustom, x, y, code=code, description=desc, output_type=out_type)
    ins = []
    for n in inputs:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", n)
        ins.append(ci)
    c.set_editor_property("inputs", ins)
    return c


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

# Value noise on the position relative to the actor (cm); no texture needed.
# Output: x = v - threshold (visible where > 0), y = ember amount (1 on the very edge, 0 at EdgeWidth).
DISSOLVE_CODE = """
float3 p = Rel * NoiseScale;
float3 i = floor(p);
float3 f = frac(p);
f = f * f * (3.0 - 2.0 * f);
float3 k = float3(12.9898, 78.233, 37.719);
float n000 = frac(sin(dot(i, k)) * 43758.5453);
float n100 = frac(sin(dot(i + float3(1, 0, 0), k)) * 43758.5453);
float n010 = frac(sin(dot(i + float3(0, 1, 0), k)) * 43758.5453);
float n110 = frac(sin(dot(i + float3(1, 1, 0), k)) * 43758.5453);
float n001 = frac(sin(dot(i + float3(0, 0, 1), k)) * 43758.5453);
float n101 = frac(sin(dot(i + float3(1, 0, 1), k)) * 43758.5453);
float n011 = frac(sin(dot(i + float3(0, 1, 1), k)) * 43758.5453);
float n111 = frac(sin(dot(i + float3(1, 1, 1), k)) * 43758.5453);
float n = lerp(lerp(lerp(n000, n100, f.x), lerp(n010, n110, f.x), f.y),
               lerp(lerp(n001, n101, f.x), lerp(n011, n111, f.x), f.y), f.z);
float h = saturate(Rel.z / max(Height, 1.0));
float v = h * 0.72 + n * 0.28;
float T = lerp(-EdgeWidth, 1.0, saturate(D));
float d = v - T;
return float2(d, saturate(1.0 - d / max(EdgeWidth, 0.001)));
"""


def dissolve_nodes(m, x, y):
    """Returns the custom node (R = v - threshold, G = ember amount) driven by Dissolve, ObjectHeight, EdgeWidth."""
    wp = node(m, unreal.MaterialExpressionWorldPosition, x, y)
    op = node(m, unreal.MaterialExpressionActorPositionWS, x, y + 120)
    rel = node(m, unreal.MaterialExpressionSubtract, x + 200, y + 60)
    link(wp, rel, "A")
    link(op, rel, "B")
    names = ["Rel", "D", "Height", "EdgeWidth", "NoiseScale"]
    c = custom(m, DISSOLVE_CODE, names, F2, x + 450, y + 100, "AshDissolve")
    link(rel, c, "Rel")
    link(sca(m, "Dissolve", 0.0, x + 200, y + 260), c, "D")
    link(sca(m, "ObjectHeight", 150.0, x + 200, y + 380), c, "Height")
    link(sca(m, "EdgeWidth", 0.16, x + 200, y + 500), c, "EdgeWidth")
    link(sca(m, "NoiseScale", 0.08, x + 200, y + 620), c, "NoiseScale")
    return c


def build_enemy():
    m = get_material("M_Enemy")
    m.set_editor_property("used_with_skeletal_mesh", True)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("opacity_mask_clip_value", 0.5)
    vc = node(m, unreal.MaterialExpressionVertexColor, -1700, 0)
    srgb_flag = sca(m, "VCSrgb", 0.0, -1700, 150)
    names = ["VC", "VCSrgb"] + ["C%d" % i for i in range(13)]
    cols = [vec(m, "C%d" % i, (0.5, 0.5, 0.5), -1700, 300 + 130 * i) for i in range(13)]
    reg = custom(m, REGION_CODE, names, F3, -1300, 300, "RegionColor")
    for src, pin in zip([vc, srgb_flag] + cols, names):
        link(src, reg, pin)

    dis = dissolve_nodes(m, -1300, 2200)
    # ash colour and embers on the edge (amber, never red)
    ash = vec(m, "AshColor", (0.30, 0.29, 0.31), -900, 2200)
    ember = vec(m, "EmberColor", (1.0, 0.62, 0.18), -900, 2350)
    edge_mix = custom(m, "return saturate(E * 0.85);", ["E"], F1, -900, 2500, "EdgeMix")
    # The custom node returns float2; take channels with a component mask.
    mask_d = node(m, unreal.MaterialExpressionComponentMask, -700, 2200, r=True, g=False, b=False, a=False)
    mask_e = node(m, unreal.MaterialExpressionComponentMask, -700, 2350, r=False, g=True, b=False, a=False)
    link(dis, mask_d, "")
    link(dis, mask_e, "")
    mel.connect_material_expressions(mask_e, "", edge_mix, "E")
    opacity = custom(m, "return D > 0.0 ? 1.0 : 0.0;", ["D"], F1, -500, 2200, "Visible")
    link(mask_d, opacity, "D")
    mel.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY_MASK)

    base = node(m, unreal.MaterialExpressionLinearInterpolate, -500, 300)
    link(reg, base, "A")
    link(ash, base, "B")
    link(edge_mix, base, "Alpha")
    w = sca(m, "WindupGlow", 0.0, -1300, 1260)
    is_glow = sca(m, "IsGlowSlot", 0.0, -1300, 900)
    # Rim at rest (RimRest, only body instances set it): lit albedo, nothing on surfaces facing the camera.
    fres_rest = node(m, unreal.MaterialExpressionFresnel, -900, 450, base_reflect_fraction=0.0)
    link(sca(m, "RimRestExponent", RIM_REST_EXPONENT, -1100, 500), fres_rest, "ExponentIn")
    amount = custom(m, "return saturate(F * S) * (1.0 - saturate(W)) * (1.0 - saturate(G));", ["F", "S", "W", "G"], F1, -600, 500,
                    "RimAtRest")
    link(fres_rest, amount, "F")
    link(sca(m, "RimRest", 0.0, -900, 600), amount, "S")
    link(w, amount, "W")
    link(is_glow, amount, "G")
    lit = node(m, unreal.MaterialExpressionLinearInterpolate, -300, 400)
    link(base, lit, "A")
    link(vec(m, "RimRestColor", (0.6, 0.55, 0.75), -600, 650), lit, "B")
    link(amount, lit, "Alpha")
    mel.connect_material_property(lit, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(sca(m, "Roughness", 0.8, -900, 100), "", unreal.MaterialProperty.MP_ROUGHNESS)

    # Glow: region colour (the Glow slot only holds regions 0, 2 and 9) times rest/peak emission. IsGlowSlot is 1 on the
    # Glow slot instance. WindupGlow also tints the whole body softly with the glow colour.
    rest = sca(m, "GlowRest", GLOW_REST, -1300, 1020)
    peak = sca(m, "GlowPeak", GLOW_PEAK, -1300, 1140)
    strength = node(m, unreal.MaterialExpressionLinearInterpolate, -1000, 1050)
    link(rest, strength, "A")
    link(peak, strength, "B")
    link(w, strength, "Alpha")
    # whitening of the glow while warning: colour pulled towards white
    white = node(m, unreal.MaterialExpressionLinearInterpolate, -800, 1250, const_b=1.0)
    link(reg, white, "A")
    link(mul(m, w, sca(m, "WarnWhite", 0.35, -1300, 1380), -1000, 1300), white, "Alpha")
    glow_term = mul(m, mul(m, white, strength, -600, 1200), is_glow, -400, 1100)
    warn_col = vec(m, "WarnColor", (1.0, 0.7, 0.3), -1300, 1500)
    not_glow = node(m, unreal.MaterialExpressionOneMinus, -1000, 1650)
    link(is_glow, not_glow, "")
    body_tint = mul(m, mul(m, mul(m, w, sca(m, "BodyWarn", 0.5, -1300, 1640), -1000, 1500), not_glow, -800, 1550),
                    warn_col, -600, 1550)
    # Rim light in the glow colour that rises with WindupGlow (fresnel: it reads from any angle, also from behind).
    fres = node(m, unreal.MaterialExpressionFresnel, -1300, 1950)
    link(sca(m, "RimExponent", 2.0, -1500, 2050), fres, "ExponentIn")
    rim = mul(m, mul(m, mul(m, fres, w, -1000, 1950), sca(m, "RimWarn", 3.0, -1300, 2080), -800, 1950), not_glow, -600, 1950)
    rim = mul(m, rim, warn_col, -400, 1950)
    body_tint = add(m, body_tint, rim, -200, 1600)
    # Soft light tint (HitFlash capped at 45 % of HitColor), like the characters.
    hf = sca(m, "HitFlash", 0.0, -1300, 1800)
    hk = node(m, unreal.MaterialExpressionMultiply, -1000, 1800, const_b=0.45)
    link(hf, hk, "A")
    hit = mul(m, hk, vec(m, "HitColor", (1.0, 0.93, 0.8), -1300, 1920), -800, 1850)
    # Lift: part of the colour is emitted so shaded sides never go to black.
    lift = mul(m, base, sca(m, "Lift", 0.30, -900, 1100), -600, 700)
    ember_em = mul(m, mul(m, ember, edge_mix, -500, 2400), sca(m, "EmberStrength", 3.0, -900, 2650), -300, 2450)
    total = add(m, add(m, add(m, glow_term, body_tint, -200, 1100), add(m, hit, lift, -200, 1250), 0, 1150), ember_em, 200, 1300)
    mel.connect_material_property(total, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m)
    return m


def build_painted(default_of):
    """Painted enemies. default_of is the enemy whose textures are the defaults of the master (instances replace them)."""
    m = get_material("M_EnemyPainted")
    m.set_editor_property("used_with_skeletal_mesh", True)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("opacity_mask_clip_value", 0.5)

    def tex(kind, sampler, y):
        default = unreal.load_asset("%s/%s/T_%s_%s" % (ENEMY_DIR, default_of, default_of, kind))
        return node(m, unreal.MaterialExpressionTextureSampleParameter2D, -1900, y, parameter_name=kind,
                    sampler_type=sampler, texture=default)

    colour = tex("Color", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, -200)
    masks = tex("Masks", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, 100)
    normal = tex("Normal", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, 400)
    mel.connect_material_property(normal, "", unreal.MaterialProperty.MP_NORMAL)

    dis = dissolve_nodes(m, -1300, 2200)
    mask_d = node(m, unreal.MaterialExpressionComponentMask, -700, 2200, r=True, g=False, b=False, a=False)
    mask_e = node(m, unreal.MaterialExpressionComponentMask, -700, 2350, r=False, g=True, b=False, a=False)
    link(dis, mask_d, "")
    link(dis, mask_e, "")
    visible = custom(m, "return D > 0.0 ? 1.0 : 0.0;", ["D"], F1, -500, 2200, "Visible")
    link(mask_d, visible, "D")
    mel.connect_material_property(visible, "", unreal.MaterialProperty.MP_OPACITY_MASK)
    edge = custom(m, "return saturate(E * 0.85);", ["E"], F1, -900, 2500, "EdgeMix")
    mel.connect_material_expressions(mask_e, "", edge, "E")

    w = sca(m, "WindupGlow", 0.0, -1500, 1260)
    # Rim at rest, from the vertex normal so the carving does not break it up; it fades out as the warning rises.
    vertex_normal = node(m, unreal.MaterialExpressionVertexNormalWS, -1500, 450)
    fres_rest = node(m, unreal.MaterialExpressionFresnel, -1100, 450, base_reflect_fraction=0.0)
    link(vertex_normal, fres_rest, "Normal")
    link(sca(m, "RimRestExponent", RIM_REST_EXPONENT, -1300, 520), fres_rest, "ExponentIn")
    base = custom(m, """
float3 c = lerp(Color, Ash, Edge);
return lerp(c, RimColor, saturate(F * S) * (1.0 - saturate(W)));
""", ["Color", "Ash", "Edge", "F", "S", "W", "RimColor"], F3, -600, 200, "PaintedBase")
    link(colour, base, "Color")
    link(vec(m, "AshColor", PAINTED_ASH, -1100, 200), base, "Ash")
    link(edge, base, "Edge")
    link(fres_rest, base, "F")
    def low_only(name, value, x, y):
        switch = node(m, unreal.MaterialExpressionQualitySwitch, x, y)
        link(node(m, unreal.MaterialExpressionConstant, x - 200, y, r=1.0), switch, "Default")
        link(sca(m, name, value, x - 200, y + 70), switch, "Low")
        return switch

    link(mul(m, sca(m, "RimRest", 2.0, -900, 600), low_only("LowRimShare", PAINTED_LOW_RIM, -900, 780), -700, 650), base, "S")
    link(w, base, "W")
    link(vec(m, "RimRestColor", (0.6, 0.55, 0.75), -900, 700), base, "RimColor")
    albedo = mul(m, base, low_only("LowPaintShare", PAINTED_LOW_PAINT, -600, 380), -300, 250)
    mel.connect_material_property(albedo, "", unreal.MaterialProperty.MP_BASE_COLOR)

    rough = custom(m, "return lerp(0.85, 0.42, Polish);", ["Polish"], F1, -600, 0, "Roughness")
    mel.connect_material_expressions(masks, "B", rough, "Polish")
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

    fres = node(m, unreal.MaterialExpressionFresnel, -1300, 1950)
    link(vertex_normal, fres, "Normal")
    link(sca(m, "RimExponent", 2.0, -1500, 2050), fres, "ExponentIn")
    # Painted glow: R at rest, G added by the warning. The body takes a warm tint and a rim, both following the paint so
    # the carving is still read. HitFlash is the soft capped tint of the other enemies. Nothing here depends on time.
    emissive = custom(m, """
float warn = saturate(W);
float3 hot = lerp(Color, float3(1.0, 1.0, 1.0), warn * WarnWhite * G);
float3 glow = hot * (R * Rest + G * warn * Peak);
float3 tint = WarnColor * warn * (1.0 - G) * (BodyWarn * (0.25 + Color * 1.5) + Fres * RimWarn);
float3 hit = HitColor * HitFlash * 0.45;
// Only the front of the burn glows (amber): the band behind it stays grey ash instead of turning cream.
float front = Edge * Edge * Edge * Edge;
return glow + tint + hit + Base * Lift + Ember * front * EmberStrength;
""", ["Color", "R", "G", "W", "Rest", "Peak", "WarnWhite", "WarnColor", "BodyWarn", "Fres", "RimWarn", "HitColor", "HitFlash",
          "Base", "Lift", "Ember", "Edge", "EmberStrength"], F3, -200, 1100, "PaintedEmissive")
    link(colour, emissive, "Color")
    mel.connect_material_expressions(masks, "R", emissive, "R")
    mel.connect_material_expressions(masks, "G", emissive, "G")
    link(w, emissive, "W")
    for pin, source in (("Rest", sca(m, "GlowRest", GLOW_REST, -900, 1000)),
                        ("Peak", sca(m, "GlowPeak", PAINTED_GLOW_PEAK, -900, 1080)),
                        ("WarnWhite", sca(m, "WarnWhite", 0.08, -900, 1160)),
                        ("WarnColor", vec(m, "WarnColor", (1.0, 0.7, 0.3), -900, 1240)),
                        ("BodyWarn", sca(m, "BodyWarn", PAINTED_BODY_WARN, -900, 1400)),
                        ("Fres", fres), ("RimWarn", sca(m, "RimWarn", 2.4, -900, 1480)),
                        ("HitColor", vec(m, "HitColor", (1.0, 0.93, 0.8), -900, 1560)),
                        ("HitFlash", sca(m, "HitFlash", 0.0, -900, 1720)), ("Base", base),
                        ("Lift", sca(m, "Lift", 0.22, -900, 1800)),
                        ("Ember", vec(m, "EmberColor", (1.0, 0.62, 0.18), -900, 1880)), ("Edge", edge),
                        ("EmberStrength", sca(m, "EmberStrength", PAINTED_EMBER, -900, 2040))):
        link(source, emissive, pin)
    mel.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m)
    return m


def painted_instance(name, row, height):
    """One instance for the Body and one for the Glow slot; both read the same textures."""
    scalars = {"ObjectHeight": height, "WindupGlow": 0.0, "Dissolve": 0.0, "HitFlash": 0.0, "RimRest": 2.0}
    vectors = {"WarnColor": to_linear(mix(srgb(row["GlowColor"]), (1.0, 1.0, 1.0), 0.15)),
               "RimRestColor": to_linear(mix(srgb(row["BodyColor"]), (1.0, 1.0, 1.0), RIM_REST_WHITE))}
    out = {}
    for slot in ("Body", "Glow"):
        path = "%s/MI_%s_%s" % (MAT_DIR, name, slot)
        if eal.does_asset_exist(path):
            mi = unreal.load_asset(path)
        else:
            mi = tools.create_asset("MI_%s_%s" % (name, slot), MAT_DIR, unreal.MaterialInstanceConstant,
                                    unreal.MaterialInstanceConstantFactoryNew())
        mel.clear_all_material_instance_parameters(mi)
        mi.set_editor_property("parent", unreal.load_asset(MAT_DIR + "/M_EnemyPainted"))
        slot_scalars = dict(scalars, **({"RimRest": 0.0, "BodyWarn": 0.0, "RimWarn": 0.0} if slot == "Glow" else {}))
        for k, v in slot_scalars.items():
            mel.set_material_instance_scalar_parameter_value(mi, k, v)
        for k, v in vectors.items():
            mel.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(*v))
        for kind in ("Color", "Masks", "Normal"):
            texture = unreal.load_asset("%s/%s/T_%s_%s" % (ENEMY_DIR, name, name, kind))
            mel.set_material_instance_texture_parameter_value(mi, kind, texture)
        mel.update_material_instance(mi)
        eal.save_loaded_asset(mi, only_if_is_dirty=False)
        out[slot] = mi
    return out


def build_outline():
    """Inverted hull: back faces pushed out along the normal (width grows with distance, clamped) and away from the
    camera. Dark tint of the body colour; same dissolve mask as M_Enemy."""
    m = get_material("M_OutlineEnemy")
    m.set_editor_property("used_with_skeletal_mesh", True)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("two_sided", True)
    col = vec(m, "OutlineColor", (0.02, 0.015, 0.04), -1100, -100)
    mel.connect_material_property(col, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    sign = node(m, unreal.MaterialExpressionTwoSidedSign, -800, 300)
    neg = node(m, unreal.MaterialExpressionMultiply, -600, 300, const_b=-1.0)
    link(sign, neg, "A")
    sat = node(m, unreal.MaterialExpressionSaturate, -400, 300)
    link(neg, sat, "")
    dis = dissolve_nodes(m, -1300, 1300)
    mask_d = node(m, unreal.MaterialExpressionComponentMask, -700, 1300, r=True, g=False, b=False, a=False)
    link(dis, mask_d, "")
    vis = custom(m, "return D > 0.0 ? 1.0 : 0.0;", ["D"], F1, -500, 1300, "Visible")
    link(mask_d, vis, "D")
    both = mul(m, sat, vis, -200, 300)
    mel.connect_material_property(both, "", unreal.MaterialProperty.MP_OPACITY_MASK)
    vn = node(m, unreal.MaterialExpressionVertexNormalWS, -900, 500)
    cam = node(m, unreal.MaterialExpressionCameraPositionWS, -1100, 650)
    wp = node(m, unreal.MaterialExpressionWorldPosition, -1100, 750)
    dist = node(m, unreal.MaterialExpressionDistance, -900, 700)
    link(cam, dist, "A")
    link(wp, dist, "B")
    w = mul(m, dist, sca(m, "WidthPerCm", 0.0009, -900, 850), -700, 750)
    clamp = node(m, unreal.MaterialExpressionClamp, -500, 750, min_default=0.10, max_default=1.1)
    link(w, clamp, "")
    off = mul(m, vn, clamp, -300, 600)
    away = node(m, unreal.MaterialExpressionSubtract, -300, 1000)
    link(wp, away, "A")
    link(cam, away, "B")
    unit = node(m, unreal.MaterialExpressionNormalize, -150, 1000)
    link(away, unit, "VectorInput")
    push = mul(m, unit, sca(m, "DepthPush", 1.2, -500, 1100), 0, 1050)
    tot = add(m, off, push, 150, 800)
    mel.connect_material_property(tot, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    mel.recompile_material(m)
    return m


def build_lockon():
    """Unlit marker: flat warm-white with a constant emission (bloom does the rest); never pulses. Two sided."""
    m = get_material("M_LockOn")
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    col = vec(m, "MarkerColor", (1.0, 0.86, 0.45), -600, 0)
    st = sca(m, "Strength", 2.5, -600, 150)
    mel.connect_material_property(mul(m, col, st, -300, 50), "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m)
    return m


def same_values(mi, scalars, vectors):
    for k, v in scalars.items():
        if abs(mel.get_material_instance_scalar_parameter_value(mi, k) - v) > 1e-4:
            return False
    for k, v in vectors.items():
        c = mel.get_material_instance_vector_parameter_value(mi, k)
        if max(abs(a - b) for a, b in zip((c.r, c.g, c.b, c.a), v)) > 1e-4:
            return False
    return True


def make_instance(name, parent, scalars=None, vectors=None):
    path = MAT_DIR + "/" + name
    if eal.does_asset_exist(path):
        mi = unreal.load_asset(path)
    else:
        mi = tools.create_asset(name, MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    base = unreal.load_asset(MAT_DIR + "/" + parent)
    if mi.get_editor_property("parent") == base and same_values(mi, scalars or {}, vectors or {}):
        return mi
    mi.set_editor_property("parent", base)
    for k, v in (scalars or {}).items():
        mel.set_material_instance_scalar_parameter_value(mi, k, v)
    for k, v in (vectors or {}).items():
        mel.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(*v))
    mel.update_material_instance(mi)
    return mi


def instance_set(name, row, is_glow, glow_rest=GLOW_REST, height=150.0, extra=None):
    cols = region_colors(row["BodyColor"], row["AccentColor"], row["GlowColor"])
    vectors = {"C%d" % i: c for i, c in enumerate(cols)}
    vectors["WarnColor"] = to_linear(mix(srgb(row["GlowColor"]), (1.0, 1.0, 1.0), 0.15))
    scalars = {"IsGlowSlot": 1.0 if is_glow else 0.0, "GlowRest": glow_rest, "ObjectHeight": height,
               "WindupGlow": 0.0, "Dissolve": 0.0, "HitFlash": 0.0}
    scalars.update(extra or {})
    return vectors, scalars


def assign_skeletal(mesh, by_slot, overlay):
    slots = list(mesh.materials)
    if (all(s.material_interface == by_slot.get(str(s.material_slot_name)) for s in slots)
            and mesh.get_editor_property("overlay_material") == overlay):
        return
    for s in slots:
        key = str(s.material_slot_name)
        if key not in by_slot:
            raise RuntimeError("Ranura sin material en %s: %s" % (mesh.get_name(), key))
        s.material_interface = by_slot[key]
    mesh.set_editor_property("materials", slots)
    mesh.set_editor_property("overlay_material", overlay)
    eal.save_loaded_asset(mesh, only_if_is_dirty=False)
    unreal.log("ART_MATS %s %s overlay=%s" % (mesh.get_name(), [(str(s.material_slot_name), s.material_interface.get_name()) for s in mesh.materials],
                                              overlay.get_name()))


def build_marker_mesh():
    """SM_LockOnMarker: triangular pyramid pointing down (silhouette of a down arrow from every side), origin at the tip,
    24 cm tall and 22 cm wide, built from a mesh description (reproducible, no external file)."""
    import math
    path = LOCKON_DIR + "/SM_LockOnMarker"
    eal.make_directory(LOCKON_DIR)
    if eal.does_asset_exist(path):
        sm = unreal.load_asset(path)
    else:
        # Python cannot create an empty StaticMesh: duplicate a basic engine shape and replace its geometry below.
        sm = eal.duplicate_asset("/Engine/BasicShapes/Cube", path)
    desc = sm.create_static_mesh_description()
    h, r = 24.0, 11.0
    pts = [unreal.Vector(0, 0, 0)]
    pts += [unreal.Vector(r * math.cos(math.radians(a)), r * math.sin(math.radians(a)), h) for a in (90, 210, 330)]
    pts.append(unreal.Vector(0, 0, h))
    verts = []
    for p_ in pts:
        v = desc.create_vertex()
        desc.set_vertex_position(v, p_)
        verts.append(v)
    group = desc.create_polygon_group()
    # tip = 0, ring = 1..3, centre of the top = 4; counter-clockwise seen from outside
    faces = [(0, 1, 2), (0, 2, 3), (0, 3, 1), (4, 2, 1), (4, 3, 2), (4, 1, 3)]
    for a, b, c in faces:
        vis = [desc.create_vertex_instance(verts[k]) for k in (a, b, c)]
        desc.create_triangle(group, vis)
    sm.build_from_static_mesh_descriptions([desc])
    sm.set_material(0, unreal.load_asset(MAT_DIR + "/MI_LockOn"))
    eal.save_loaded_asset(sm, only_if_is_dirty=False)
    unreal.log("ART_MARKER SM_LockOnMarker tris=%d bounds=%s" % (sm.get_num_triangles(0) if hasattr(sm, "get_num_triangles") else -1, sm.get_bounds().box_extent))


def run():
    rows = enemy_rows()
    wanted = [n.strip() for n in os.environ.get("CENIZA_ENEMIES", "").split(",") if n.strip()]
    if not wanted or not eal.does_asset_exist(MAT_DIR + "/M_Enemy"):
        build_enemy()
    if wanted:
        rows = {name: row for name, row in rows.items() if name in wanted}
    painted = [name for name in rows if name in PAINTED]
    if painted:
        build_painted(painted[0])
    # The contour, the lock-on marker and its mesh do not depend on the data: they are only built when missing (set
    # CENIZA_REBUILD_ALL=1 after changing their code), so a re-import does not rewrite untouched binaries.
    rebuild = os.environ.get("CENIZA_REBUILD_ALL") == "1"
    if rebuild or not eal.does_asset_exist(MAT_DIR + "/M_OutlineEnemy"):
        build_outline()
    marker = (rebuild or not eal.does_asset_exist(MAT_DIR + "/M_LockOn")
              or not eal.does_asset_exist(LOCKON_DIR + "/SM_LockOnMarker"))
    if marker:
        build_lockon()
    for name, row in rows.items():
        mesh = unreal.load_asset("%s/%s/SK_%s" % (ENEMY_DIR, name, name))
        if mesh is None:
            raise RuntimeError("Falta SK_%s: ejecuta import_enemies.py primero" % name)
        height = mesh.get_bounds().box_extent.z * 2.0
        if name in PAINTED:
            made = painted_instance(name, row, height)
            body, glow = made["Body"], made["Glow"]
        else:
            vb, sb = instance_set(name, row, False, height=height)
            vg, sg = instance_set(name, row, True, height=height)
            vb["RimRestColor"] = to_linear(mix(srgb(row["BodyColor"]), (1.0, 1.0, 1.0), RIM_REST_WHITE))
            sb["RimRest"] = RIM_REST
            sb["BodyWarn"] = BODY_WARN
            sb["RimRestExponent"] = RIM_REST_EXPONENT
            body = make_instance("MI_%s_Body" % name, "M_Enemy", sb, vb)
            glow = make_instance("MI_%s_Glow" % name, "M_Enemy", sg, vg)
        dark = tuple(v * 0.22 for v in srgb(row["BodyColor"]))
        outline = make_instance("MI_%s_Outline" % name, "M_OutlineEnemy", {"ObjectHeight": height},
                                {"OutlineColor": to_linear(dark)})
        assign_skeletal(mesh, {"Body": body, "Glow": glow}, outline)
        if name == "Tirador":
            vp, sp = instance_set(name, row, False, height=60.0, extra=PROJECTILE_FIXED)
            vq, sq = instance_set(name, row, True, glow_rest=PROJECTILE_GLOW, height=60.0, extra=PROJECTILE_FIXED)
            pb = make_instance("MI_Projectile_Body", "M_Enemy", sp, vp)
            pg = make_instance("MI_Projectile_Glow", "M_Enemy", sq, vq)
            sm = unreal.load_asset("%s/Tirador/SM_TiradorProjectile" % ENEMY_DIR)
            by = {"Body": pb, "Glow": pg}
            if any(s.material_interface != by[str(s.material_slot_name)] for s in sm.static_materials):
                for i, s in enumerate(sm.static_materials):
                    sm.set_material(i, by[str(s.material_slot_name)])
                eal.save_loaded_asset(sm, only_if_is_dirty=False)
            unreal.log("ART_MATS SM_TiradorProjectile ok")
    if marker:
        make_instance("MI_LockOn", "M_LockOn")
        build_marker_mesh()
    if hasattr(unreal, "AssetCompilingManager"):
        unreal.AssetCompilingManager.get().finish_all_compilation()
    eal.save_directory(MAT_DIR, only_if_is_dirty=True, recursive=True)
    eal.save_directory(LOCKON_DIR, only_if_is_dirty=True, recursive=True)


run()
