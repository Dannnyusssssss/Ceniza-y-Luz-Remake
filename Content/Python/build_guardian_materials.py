"""Materials of the Crystal Guardian (run after import_guardian.py; same CENIZA_GUARDIAN_DIR).

M_Guardian follows the route of the other enemies (Default Lit; bands and shadow tint from M_PP_Anime) and adds what
makes it read as crystal: a rim that is stronger where the mask says the plate is thin, a carved reflection picked by the
reflected direction, a hard glint and the painted glow. The Glow slot is unlit. Parameters for the game code:
  CoreGlow  multiplies the glow (1 at rest)        HitFlash  soft light tint, capped (the code limits its frequency)
  Dissolve  0 whole, 1 gone, from the head down    (M_OutlineGuardian, copy of the enemies contour: same mask, so the contour goes with the body)
Nothing here depends on time: nothing pulses or blinks by itself.
"""
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import zones_common  # noqa: E402
from import_guardian import DEST, functions_of  # noqa: E402
from import_nature import TO_SCENE, sun_direction  # noqa: E402
from lumbre_common import eal, finish_compilation  # noqa: E402

mel = unreal.MaterialEditingLibrary

# slot -> (tint of the base colour, colour of the rim, strength of the glint)
LOOKS = {"Body": ((0.80, 0.76, 1.00), (0.62, 0.70, 1.00), 0.75), "Petal": ((0.88, 0.90, 1.05), (0.72, 0.90, 1.00), 0.75),
         "Armor": ((0.74, 0.84, 0.98), (0.86, 0.97, 1.00), 0.75), "Crystal": ((0.88, 0.90, 1.05), (0.72, 0.90, 1.00), 0.32),
         "Glow": ((0.0, 0.0, 0.0), (0.0, 0.0, 0.0), 0.0)}

SURFACE_CODE = """
float3 n = normalize(N);
float3 v = normalize(V);
float facing = saturate(dot(n, v));
float3 r = reflect(-v, n);
float z = r.z * 0.5 + 0.5;
float3 sky = lerp(float3(0.0, 0.0, 0.0), float3(0.09, 0.12, 0.30), smoothstep(0.60, 0.66, z));
sky = lerp(sky, float3(0.34, 0.42, 0.66), smoothstep(0.84, 0.88, z));
float power = pow(saturate(Gloss), 1.6);
float3 add = Rim * pow(1.0 - facing, 3.0) * (0.16 + 0.62 * Thin);
add += sky * (Color * 1.5 + float3(0.05, 0.04, 0.10)) * power * 1.7;
add += smoothstep(0.90, 0.96, saturate(dot(r, normalize(Sun)))) * Glint * power;
return add;
"""


def build(enemy):
    node, custom, link = enemy["node"], enemy["custom"], enemy["link"]
    sca, vec, mul, add = enemy["sca"], enemy["vec"], enemy["mul"], enemy["add"]
    F1, F2, F3 = enemy["F1"], enemy["F2"], enemy["F3"]
    m = enemy["get_material"]("M_Guardian")
    m.set_editor_property("used_with_skeletal_mesh", True)
    m.set_editor_property("used_with_niagara_mesh_particles", True)  # pieces of the broken armour
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)

    def tex(name, sampler, y, default):
        return node(m, unreal.MaterialExpressionTextureSampleParameter2D, -1900, y, parameter_name=name,
                    sampler_type=sampler, texture=unreal.load_asset(DEST + "/" + default))

    colour = tex("Color", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, -200, "T_Guardian_Color")
    masks = tex("Masks", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, 100, "T_Guardian_Masks")
    normal = tex("Normal", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, 400, "T_Guardian_Normal")
    mel.connect_material_property(normal, "", unreal.MaterialProperty.MP_NORMAL)
    is_glow = sca(m, "IsGlowSlot", 0.0, -1500, 900)
    exposure = sca(m, "Exposure", zones_common.EXPOSURE_SCALE, -1500, 1000)

    # Ash from the head down with the noise of the other enemies (their code, with the height turned over).
    dis = enemy["dissolve_nodes"](m, -1500, 2200)
    mask_d = node(m, unreal.MaterialExpressionComponentMask, -800, 2200, r=True, g=False, b=False, a=False)
    mask_e = node(m, unreal.MaterialExpressionComponentMask, -800, 2350, r=False, g=True, b=False, a=False)
    link(dis, mask_d, "")
    link(dis, mask_e, "")
    visible = custom(m, "return D > 0.0 ? 1.0 : 0.0;", ["D"], F1, -500, 2200, "Visible")
    link(mask_d, visible, "D")
    mel.connect_material_property(visible, "", unreal.MaterialProperty.MP_OPACITY_MASK)
    edge = custom(m, "return saturate(E * 0.85) * step(0.001, D);", ["E", "D"], F1, -500, 2350, "Edge")
    link(mask_e, edge, "E")
    link(sca(m, "Dissolve", 0.0, -800, 2500), edge, "D")

    base = custom(m, "return lerp(Color * Tint, float3(0.30, 0.29, 0.31), Edge);", ["Color", "Tint", "Edge"], F3, -500, -200, "Base")
    link(colour, base, "Color")
    link(vec(m, "BaseTint", (0.8, 0.76, 1.0, 1.0), -1500, -300), base, "Tint")
    link(edge, base, "Edge")
    shown = custom(m, "return C * (1.0 - G);", ["C", "G"], F3, -200, -200, "NoBaseOnGlow")
    link(base, shown, "C")
    link(is_glow, shown, "G")
    mel.connect_material_property(shown, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(sca(m, "Roughness", 0.55, -900, 600), "", unreal.MaterialProperty.MP_ROUGHNESS)

    pixel_normal = node(m, unreal.MaterialExpressionPixelNormalWS, -1500, 500)
    view = node(m, unreal.MaterialExpressionCameraVectorWS, -1500, 600)
    surface = custom(m, SURFACE_CODE, ["N", "V", "Color", "Thin", "Gloss", "Rim", "Glint", "Sun"], F3, -900, 700, "Crystal")
    link(pixel_normal, surface, "N")
    link(view, surface, "V")
    link(colour, surface, "Color")
    enemy["link"](masks, surface, "Thin", "G")
    enemy["link"](masks, surface, "Gloss", "B")
    link(vec(m, "RimColor", (0.62, 0.70, 1.0, 1.0), -1500, 700), surface, "Rim")
    link(sca(m, "Glint", 0.75, -1500, 800), surface, "Glint")
    link(node(m, unreal.MaterialExpressionConstant3Vector, -1500, 850,
              constant=unreal.LinearColor(*sun_direction())), surface, "Sun")

    emissive = custom(m, """
float3 lit = Add + Color * float3(0.30, 0.27, 0.50) * Lift + HitFlash * 0.45 * float3(1.0, 0.93, 0.8) * 0.5;
float3 c = lerp(saturate(lit), saturate(Color * 1.08 * saturate(CoreGlow)), IsGlow);
c += (1.0 - IsGlow) * saturate(Color * Mask * 1.25 * CoreGlow);
c = lerp(c, float3(1.0, 0.62, 0.18), Edge);
""" + TO_SCENE, ["Add", "Color", "Mask", "Lift", "HitFlash", "CoreGlow", "IsGlow", "Edge", "Exposure"], F3, -400, 800, "Emissive")
    link(surface, emissive, "Add")
    link(colour, emissive, "Color")
    enemy["link"](masks, emissive, "Mask", "R")
    link(sca(m, "Lift", 0.22, -900, 1100), emissive, "Lift")
    link(sca(m, "HitFlash", 0.0, -900, 1200), emissive, "HitFlash")
    link(sca(m, "CoreGlow", 1.0, -900, 1300), emissive, "CoreGlow")
    link(is_glow, emissive, "IsGlow")
    link(edge, emissive, "Edge")
    link(exposure, emissive, "Exposure")
    mel.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m)
    eal.save_loaded_asset(m, only_if_is_dirty=False)
    return m


def run():
    enemy = functions_of("build_enemy_materials.py")
    enemy["MAT_DIR"] = DEST  # its helpers write and read here; nothing of the other enemies is touched
    turned = "float h = 1.0 - saturate(Rel.z / max(Height, 1.0));"
    original = "float h = saturate(Rel.z / max(Height, 1.0));"
    if original not in enemy["DISSOLVE_CODE"]:
        raise RuntimeError("Cambio el ruido de disolucion de los enemigos")
    enemy["DISSOLVE_CODE"] = enemy["DISSOLVE_CODE"].replace(original, turned)
    # The contour of the enemies with the noise turned over is a material of its own, next to the Guardian.
    make = enemy["get_material"]
    enemy["get_material"] = lambda name: make("M_OutlineGuardian" if name == "M_OutlineEnemy" else name)
    build(enemy)
    eal.save_loaded_asset(enemy["build_outline"](), only_if_is_dirty=False)

    def instance(name, slot, textures):
        tint, rim, glint = LOOKS[slot]
        mi = enemy["make_instance"](name, "M_Guardian",
                                    {"IsGlowSlot": 1.0 if slot == "Glow" else 0.0, "Glint": glint, "ObjectHeight": 400.0},
                                    {"BaseTint": tint + (1.0,), "RimColor": rim + (1.0,)})
        for kind in ("Color", "Masks", "Normal"):
            mel.set_material_instance_texture_parameter_value(mi, kind, unreal.load_asset("%s/%s_%s" % (DEST, textures, kind)))
        mel.update_material_instance(mi)
        eal.save_loaded_asset(mi, only_if_is_dirty=False)
        return mi

    outline = enemy["make_instance"]("MI_Guardian_Outline", "M_OutlineGuardian",
                                     {"ObjectHeight": 400.0, "WidthPerCm": 0.0009}, {"OutlineColor": (0.0015, 0.001, 0.0035, 1.0)})
    eal.save_loaded_asset(outline, only_if_is_dirty=False)
    body = {slot: instance("MI_Guardian_" + slot, slot, "T_Guardian") for slot in ("Body", "Petal", "Glow")}
    armor = {"Armor": instance("MI_Guardian_Armor", "Armor", "T_GuardianArmor")}
    for name, by_slot in (("SK_Guardian", body), ("SK_GuardianArmor", armor)):
        mesh = unreal.load_asset(DEST + "/" + name)
        enemy["assign_skeletal"](mesh, by_slot, outline)
    for name in ("SM_GuardianSpike", "SM_GuardianShard"):
        mesh = unreal.load_asset(DEST + "/" + name)
        material = instance("MI_%s" % name[3:], "Crystal", "T_" + name[3:])
        for i in range(len(mesh.static_materials)):
            mesh.set_material(i, material)
        eal.save_loaded_asset(mesh, only_if_is_dirty=False)
    finish_compilation()
    unreal.log("GUARDIAN materials done in " + DEST)


run()
