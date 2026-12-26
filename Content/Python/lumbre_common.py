"""Small helpers shared by the Lumbre scripts (no side effects on import)."""
import contextlib
import csv
import os
import shutil

import unreal

MAT_DIR = "/Game/Materials"
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def project_path(*parts):
    return os.path.join(unreal.SystemLibrary.get_project_directory(), *parts)


@contextlib.contextmanager
def beside_assets(folder, sources):
    """Copies of the source files in the disk folder of the assets, only while they are imported: an asset keeps the path of its
    source relative when both are together and absolute (with the folders of this computer) when they are not. Import them
    with unreal.TextureFactory: Interchange also keeps the absolute path in the names of its nodes."""
    disk = project_path("Content", *folder.split("/")[2:])
    copies = [os.path.join(disk, os.path.basename(source)) for source in sources]
    for source, copy in zip(sources, copies):
        if not os.path.isfile(source):
            raise RuntimeError("Falta " + source)
        if os.path.exists(copy):
            raise RuntimeError("Ya existe " + copy)
    os.makedirs(disk, exist_ok=True)
    try:
        for source, copy in zip(sources, copies):
            shutil.copyfile(source, copy)
        yield copies
    finally:
        for copy in copies:
            if os.path.exists(copy):
                os.remove(copy)


def csv_rows(name):
    with open(project_path("Data", name), newline="", encoding="utf-8") as f:
        return list(csv.DictReader(f))


def hex_to_linear(h):
    h = h.lstrip("#")
    out = []
    for i in (0, 2, 4):
        v = int(h[i:i + 2], 16) / 255.0
        out.append(v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4)
    return tuple(out) + (1.0,)


def get_material(name, folder=MAT_DIR):
    path = folder + "/" + name
    if eal.does_asset_exist(path):
        mat = unreal.load_asset(path)
        mel.delete_all_material_expressions(mat)
        return mat
    return tools.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())


def node(mat, cls, x, y, **props):
    e = mel.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def link(a, b, pin, out=""):
    if not mel.connect_material_expressions(a, out, b, pin):
        raise RuntimeError("No se pudo conectar el pin %s de %s" % (pin, b.get_class().get_name()))


def scalar(mat, name, value, x, y):
    return node(mat, unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=value)


def vector(mat, name, color, x, y):
    return node(mat, unreal.MaterialExpressionVectorParameter, x, y,
                parameter_name=name, default_value=unreal.LinearColor(*color))


def custom(mat, code, inputs, out_type, x, y, desc):
    """inputs: list of (pin name, source node, source output)."""
    c = node(mat, unreal.MaterialExpressionCustom, x, y, code=code, description=desc, output_type=out_type)
    pins = []
    for name, _, _ in inputs:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", name)
        pins.append(ci)
    c.set_editor_property("inputs", pins)
    for name, src, out in inputs:
        link(src, c, name, out)
    return c


def make_instance(name, parent, scalars=None, vectors=None, textures=None, folder=MAT_DIR):
    path = folder + "/" + name
    if eal.does_asset_exist(path):
        mi = unreal.load_asset(path)
    else:
        mi = tools.create_asset(name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mi.set_editor_property("parent", parent if not isinstance(parent, str) else unreal.load_asset(parent))
    for k, v in (scalars or {}).items():
        mel.set_material_instance_scalar_parameter_value(mi, k, v)
    for k, v in (vectors or {}).items():
        mel.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(*v))
    for k, v in (textures or {}).items():
        mel.set_material_instance_texture_parameter_value(mi, k, v)
    mel.update_material_instance(mi)
    eal.save_loaded_asset(mi, only_if_is_dirty=False)
    return mi


def finish_compilation():
    if hasattr(unreal, "AssetCompilingManager"):
        unreal.AssetCompilingManager.get().finish_all_compilation()
