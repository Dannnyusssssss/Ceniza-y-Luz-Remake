"""Environment materials of Lumbre and the Forest, and the fireflies (Niagara).

Run: ./Scripts/import.ps1 -Script build_lumbre_materials.py  (also part of import_all.py).
The fireflies are built in a second phase by build_fireflies.py (full editor).

Creates:
  the surfaces, outline and post-process of build_env_materials.py, MI_Env_Water,
  /Game/Materials/Env/M_Firefly, /Game/VFX/NS_Fireflies
"""
import builtins
import os
import subprocess
import sys
import tempfile

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lumbre_common import (custom, eal, finish_compilation, get_material, hex_to_linear, make_instance, mel,  # noqa: E402
                           node, scalar, vector)

ENV = "/Game/Materials/Env"
F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3


FIREFLY_CODE = """
float d = length(UV - 0.5) * 2.0;
float shape = (1.0 - smoothstep(0.16, 0.30, d)) + pow(saturate(1.0 - d), 2.0) * 0.35;
// Each firefly breathes slowly with its own phase: 0.2 to 0.45 cycles per second (limit of the game: 3 per second).
float hz = 0.2 + 0.25 * frac(Rand * 7.31);
float pulse = 0.65 + 0.35 * sin(6.28318 * (hz * T + Rand));
pulse = lerp(pulse, 0.8, saturate(Reduce));
float fade = saturate(min(Age, 1.0 - Age) * 5.0);
return Color * (shape * pulse * fade * Intensity);
"""


def collection_param(m, mpc, name, x, y):
    e = node(m, unreal.MaterialExpressionCollectionParameter, x, y, collection=mpc)
    e.set_editor_property("parameter_name", name)
    return e


def build_firefly_material(mpc):
    m = get_material("M_Firefly", ENV)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    m.set_editor_property("used_with_niagara_sprites", True)
    inputs = [
        ("UV", node(m, unreal.MaterialExpressionTextureCoordinate, -900, 0), ""),
        ("T", node(m, unreal.MaterialExpressionTime, -900, 100), ""),
        ("Rand", node(m, unreal.MaterialExpressionParticleRandom, -900, 200), ""),
        ("Age", node(m, unreal.MaterialExpressionParticleRelativeTime, -900, 300), ""),
        ("Color", vector(m, "Color", hex_to_linear("d8ff7a"), -900, 400), ""),
        ("Intensity", scalar(m, "Intensity", 6.0, -900, 580), ""),
        ("Reduce", collection_param(m, mpc, "ReduceFlicker", -900, 700), ""),
    ]
    out = custom(m, FIREFLY_CODE, inputs, F3, -450, 200, "Firefly")
    mel.connect_material_property(out, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m)
    eal.save_loaded_asset(m, only_if_is_dirty=False)
    return m


def build_environment():
    """Surfaces and post-process, and the halo of M_Blade. Building all of build_materials.py here would also re-save every
    other material of the folder."""
    previous = getattr(builtins, "CENIZA_NO_BUILD", False)
    builtins.CENIZA_NO_BUILD = True
    try:
        import build_env_materials
        import build_materials
        eal.save_loaded_asset(build_materials.build_blade(), only_if_is_dirty=False)
        build_env_materials.run()
    finally:
        builtins.CENIZA_NO_BUILD = previous


def launch_fireflies():
    """Phase 2: NS_Fireflies in the full editor (see build_fireflies.py)."""
    exe = os.path.join(unreal.Paths.engine_dir(), "Binaries", "Win64", "UnrealEditor.exe")
    project = unreal.Paths.convert_relative_path_to_full(unreal.Paths.get_project_file_path())
    script = os.path.join(os.path.dirname(os.path.abspath(__file__)), "build_fireflies.py").replace("\\", "/")
    log = os.path.join(tempfile.gettempdir(), "ceniza_fireflies.log")
    if os.path.isfile(log):
        os.remove(log)
    # Regenerated from scratch: the file is removed before the editor starts (maps keep pointing to the same path, and
    # deleting it from the editor fails while a map refers to it).
    previous = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()),
                            "VFX", "NS_Fireflies.uasset")
    if os.path.isfile(previous):
        os.remove(previous)
    cmd = [exe, project, "-EnablePlugins=CascadeToNiagaraConverter", "-nullrhi", "-nosplash", "-NoSound", "-unattended",
           "-nohmd", "-abslog=" + log, "-ExecCmds=py " + script]
    process = subprocess.Popen(cmd)
    try:
        process.wait(timeout=400)
    except subprocess.TimeoutExpired:
        process.kill()
        raise RuntimeError("La fase de Niagara no termino a tiempo: " + log)
    with open(log, encoding="utf-8", errors="replace") as f:
        lines = [line.strip() for line in f]
    bad = [line for line in lines if "FIREFLIES" in line and "Error" in line or "Traceback" in line]
    if bad or not any("FIREFLIES saved" in line for line in lines):
        raise RuntimeError("NS_Fireflies no se genero (%s): %s" % (log, bad[:5]))
    unreal.log("LUMBRE NS_Fireflies saved")


def run():
    build_environment()
    import build_env_materials
    mpc = build_env_materials.build_mpc()
    # Water of the maps: the shared M_Water, calmer and greener.
    make_instance("MI_Env_Water", "/Game/Materials/M_Water", {"Speed": 0.35, "Opacity": 0.85},
                  {"Deep": hex_to_linear("1f5f6e"), "Shallow": hex_to_linear("3f9a92"), "Foam": hex_to_linear("cdeee2")},
                  folder=ENV)
    build_firefly_material(mpc)
    finish_compilation()
    launch_fireflies()
    unreal.log("LUMBRE_MATERIALS done")


run()
