"""Generates (Blender, Art/scripts/env_maps.py) and imports the textures of the environment materials, and points the
ground instances to their zone. No side effects on import; used by build_env_materials.py and build_zones.py.
Needs the BLENDER_EXE environment variable.
"""
import hashlib
import json
import os
import subprocess
import tempfile

import unreal

from lumbre_common import beside_assets, eal, mel, project_path

TEX = "/Game/Materials/Env/Textures"
GROUND_MAPS = ("T_GroundPave", "T_GroundSoil", "T_GroundGrass")  # only M_EnvGround uses them
TILING = ("T_EnvNoise", "T_EnvStone", "T_EnvBuild") + GROUND_MAPS
GROUND = {"Lumbre": "/Game/Materials/Env/MI_Env_Grass", "Bosque": "/Game/Materials/Env/MI_Env_GrassForest",
          # made by build_zone_materials.py, which also gives them their colours
          "Cienaga": "/Game/Materials/Env/MI_Env_GroundCienaga", "Cueva": "/Game/Materials/Env/MI_Env_GroundCueva"}
MARGIN = 1200.0  # same as build_zones.py and env_maps.py


def generate():
    blender = os.environ.get("BLENDER_EXE", "").strip('"')
    if not os.path.isfile(blender):
        raise RuntimeError("Falta la variable de entorno BLENDER_EXE (ruta de blender.exe)")
    out = os.path.join(tempfile.gettempdir(), "ceniza_env_maps")
    script = project_path("Art", "scripts", "env_maps.py")
    done = subprocess.run([blender, "--background", "--factory-startup", "--python-exit-code", "1", "--python", script, "--",
                           out, project_path("Data")], capture_output=True, text=True, timeout=600)
    if done.returncode != 0 or "ENV_MAPS done" not in done.stdout:
        raise RuntimeError("env_maps.py fallo: " + (done.stdout + done.stderr)[-2000:])
    return out


def import_maps(folder, names, clamp=False):
    with beside_assets(TEX, [os.path.join(folder, name + ".png") for name in names]) as copies:
        tasks = []
        for name, copy in zip(names, copies):
            task = unreal.AssetImportTask()
            task.set_editor_property("filename", copy)
            task.set_editor_property("destination_path", TEX)
            task.set_editor_property("destination_name", name)
            task.set_editor_property("automated", True)
            task.set_editor_property("replace_existing", True)
            task.set_editor_property("save", False)
            task.set_editor_property("factory", unreal.TextureFactory())
            tasks.append(task)
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    for name in names:
        tex = unreal.load_asset(TEX + "/" + name)
        if tex is None:
            raise RuntimeError("No se importo " + name)
        tex.set_editor_property("srgb", False)
        # Small and always in view: never streamed, so the mip bias of the low texture quality does not erase the joints.
        tex.set_editor_property("never_stream", True)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
        address = unreal.TextureAddress.TA_CLAMP if clamp else unreal.TextureAddress.TA_WRAP
        tex.set_editor_property("address_x", address)
        tex.set_editor_property("address_y", address)
        tex.set_editor_property("composite_texture_mode", unreal.CompositeTextureMode.CTM_DISABLED)
        eal.save_loaded_asset(tex, only_if_is_dirty=False)
        unreal.log("ENV_TEX %s %dx%d" % (name, tex.blueprint_get_size_x(), tex.blueprint_get_size_y()))


def same_source(name, png):
    """True when the texture was imported from a file with exactly this content (hash kept in its import data)."""
    path = "%s/%s" % (TEX, name)
    if not eal.does_asset_exist(path):
        return False
    info = str(eal.find_asset_data(path).get_tag_value("AssetImportData") or "")
    with open(png, "rb") as f:
        return hashlib.md5(f.read()).hexdigest() in info.lower()


def set_zone_ground(only=None):
    """Mask, extent of the ground and grid of the block puzzle of each zone, on the grass instance of the zone."""
    def read(name):
        with open(project_path("Data", name), encoding="utf-8") as f:
            return json.load(f)

    zones = {z["id"]: z for z in read("Zones.json")["zones"]}
    puzzles = read("Puzzles.json")["puzzles"]
    for zone_id, path in GROUND.items():
        if only and zone_id not in only:
            continue
        mi = unreal.load_asset(path)
        if mi is None:  # the zone materials are not built yet
            continue
        z = zones[zone_id]
        hx, hy = z["halfX"] + MARGIN, z["halfY"] + MARGIN
        grid = next((p for p in puzzles if p["zone"] == zone_id and p["kind"] == "blocks"), None)
        rect, size = (0.0, 0.0, 0.0, 0.0), (0.0, 0.0, 0.0, 0.0)
        if grid:
            cell = grid["cellSize"]
            rect = (grid["origin"]["X"] - cell / 2.0, grid["origin"]["Y"] - cell / 2.0, cell, 1.0)
            size = (grid["rows"], grid["cols"], 0.0, 0.0)  # rows run along X, columns along Y
        mask = unreal.load_asset(TEX + "/T_EnvMask_" + zone_id)
        vectors = {"MaskRect": (-hx, -hy, 2 * hx, 2 * hy), "PuzzleRect": rect, "PuzzleSize": size}

        def held(parameter):
            c = mel.get_material_instance_vector_parameter_value(mi, parameter)
            return (c.r, c.g, c.b, c.a)

        # Saved only when something changes: a rebuild of the maps leaves the instances as they are.
        if (mel.get_material_instance_texture_parameter_value(mi, "Mask") == mask
                and all(max(abs(a - b) for a, b in zip(held(n), v)) < 0.01 for n, v in vectors.items())):
            continue
        mel.set_material_instance_texture_parameter_value(mi, "Mask", mask)
        for parameter, value in vectors.items():
            mel.set_material_instance_vector_parameter_value(mi, parameter, unreal.LinearColor(*value))
        mel.update_material_instance(mi)
        eal.save_loaded_asset(mi, only_if_is_dirty=False)


def refresh_masks():
    """After a change of Data/Zones.json or Data/Puzzles.json (called when the maps are rebuilt)."""
    folder = generate()
    changed = [n for n in ("T_EnvMask_" + z for z in GROUND) if not same_source(n, os.path.join(folder, n + ".png"))]
    unreal.log("ENV_TEX masks to reimport: %s" % changed)
    if changed:
        import_maps(folder, changed, clamp=True)
    set_zone_ground()
