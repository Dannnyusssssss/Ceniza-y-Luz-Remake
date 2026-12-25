"""Utilidades comunes para generar los modelos del juego en Blender.

Convenciones:
- Espacio de diseño: metros, Z arriba, el personaje mira hacia -Y y +X es su lado izquierdo (como en la
  versión web). Todo se construye así porque es más cómodo de leer.
- Espacio de exportación: centímetros (escala de escena 0.01) y el modelo mira hacia +X. `EXPORT` lleva un
  punto del espacio de diseño al de exportación. Con el exportador FBX por defecto (-Z adelante, Y arriba)
  Unreal lo importa mirando a +X, con +Z arriba y 1 unidad = 1 cm.
- Colores sin hornear: cada cara lleva un índice de región (atributo "region") que al final se escribe en el
  canal R del color de vértice "Col" como índice x 16 / 255. El canal G guarda un tono (1 = normal, menos =
  cara interior o en sombra propia, como el interior de la capa o del pelo).
"""

import csv
import math
import os

import bmesh
import bpy
from mathutils import Matrix, Quaternion, Vector

# Regiones en el orden de las columnas de color de Data/Characters.csv.
REGION_NAMES = [
    "Skin", "Hair", "Eyes", "Iris", "Outfit", "OutfitDark", "Accent", "Cloth", "Pants", "Boots", "Blade", "Hilt",
    "Guard",
]
(SKIN, HAIR, EYES, IRIS, OUTFIT, OUTFIT_DARK, ACCENT, CLOTH, PANTS, BOOTS, BLADE, HILT, GUARD) = range(13)

COLOR_ATTRIBUTE = "Col"
REGION_ATTRIBUTE = "region"
SHADE_ATTRIBUTE = "shade"
UV_NAME = "UVMap"
FPS = 30

EXPORT_SCALE = 100.0
EXPORT_ROT = Quaternion((0.0, 0.0, 1.0), math.radians(90.0))
EXPORT = Matrix.Scale(EXPORT_SCALE, 4) @ EXPORT_ROT.to_matrix().to_4x4()


def to_export(p):
    """Punto del espacio de diseño (m, mira a -Y) al de exportación (cm, mira a +X)."""
    return EXPORT @ Vector(p)


def dir_to_export(d):
    return EXPORT_ROT @ Vector(d)


# ---------------------------------------------------------------------------
# Escena y datos
# ---------------------------------------------------------------------------

def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.fps = FPS
    scene.render.fps_base = 1.0
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = 0.01
    scene.unit_settings.length_unit = "CENTIMETERS"
    return scene


def read_characters(csv_path):
    """Lee Data/Characters.csv: {nombre: {'colors': [hex por región 0..12], 'row': fila}}."""
    with open(csv_path, encoding="utf-8", newline="") as f:
        rows = list(csv.DictReader(f))
    result = {}
    for row in rows:
        colors = [row[f"{name}Color"].strip() for name in REGION_NAMES]
        for value in colors:
            if len(value) != 7 or not value.startswith("#"):
                raise ValueError(f"Color no válido en Characters.csv ({row['Name']}): {value}")
            int(value[1:], 16)
        result[row["Name"]] = {"colors": colors, "row": row}
    return result


def hex_to_srgb(value):
    v = value.lstrip("#")
    return tuple(int(v[i:i + 2], 16) / 255.0 for i in (0, 2, 4))


def srgb_to_linear(c):
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def hex_to_linear(value):
    return tuple(srgb_to_linear(c) for c in hex_to_srgb(value))


# ---------------------------------------------------------------------------
# Constructor de mallas con región, tono, UV y pesos por vértice
# ---------------------------------------------------------------------------

class Builder:
    """Envoltorio de bmesh: cada cara lleva región y tono; cada vértice, pesos por hueso."""

    def __init__(self):
        self.bm = bmesh.new()
        self.region = self.bm.faces.layers.int.new(REGION_ATTRIBUTE)
        self.shade = self.bm.faces.layers.float.new(SHADE_ATTRIBUTE)
        self.uv = self.bm.loops.layers.uv.new(UV_NAME)
        self.deform = self.bm.verts.layers.deform.verify()
        self.groups = []
        self._group_index = {}

    def group(self, name):
        idx = self._group_index.get(name)
        if idx is None:
            idx = len(self.groups)
            self.groups.append(name)
            self._group_index[name] = idx
        return idx

    def vert(self, co, weights=None):
        v = self.bm.verts.new(Vector(co))
        if weights:
            self.set_weights(v, weights)
        return v

    def set_weights(self, v, weights):
        dv = v[self.deform]
        dv.clear()
        total = sum(w for w in weights.values() if w > 0)
        for name, w in weights.items():
            if w > 1e-4:
                dv[self.group(name)] = w / total

    def face(self, verts, region, shade=1.0, uvs=None):
        f = self.bm.faces.new(verts)
        f[self.region] = region
        f[self.shade] = shade
        if uvs:
            for loop, uv in zip(f.loops, uvs):
                loop[self.uv].uv = uv
        return f

    def to_object(self, name, smooth=True):
        mesh = bpy.data.meshes.new(name)
        self.bm.normal_update()
        self.bm.to_mesh(mesh)
        self.bm.free()
        obj = bpy.data.objects.new(name, mesh)
        bpy.context.scene.collection.objects.link(obj)
        for g in self.groups:
            obj.vertex_groups.new(name=g)
        if smooth:
            for p in mesh.polygons:
                p.use_smooth = True
        return obj


def ensure_attributes(obj, region=None, shade=1.0):
    """Garantiza los atributos de región, tono y UV (las piezas que no los tienen toman los dados)."""
    mesh = obj.data
    if mesh.attributes.get(REGION_ATTRIBUTE) is None:
        attr = mesh.attributes.new(REGION_ATTRIBUTE, "INT", "FACE")
        attr.data.foreach_set("value", [region if region is not None else 0] * len(mesh.polygons))
    if mesh.attributes.get(SHADE_ATTRIBUTE) is None:
        attr = mesh.attributes.new(SHADE_ATTRIBUTE, "FLOAT", "FACE")
        attr.data.foreach_set("value", [shade] * len(mesh.polygons))
    if not mesh.uv_layers:
        mesh.uv_layers.new(name=UV_NAME)


def set_region(obj, region, shade=None):
    mesh = obj.data
    ensure_attributes(obj, region)
    mesh.attributes[REGION_ATTRIBUTE].data.foreach_set("value", [region] * len(mesh.polygons))
    if shade is not None:
        mesh.attributes[SHADE_ATTRIBUTE].data.foreach_set("value", [shade] * len(mesh.polygons))


def face_values(obj, name):
    attr = obj.data.attributes[name]
    values = [0] * len(attr.data) if attr.data_type == "INT" else [0.0] * len(attr.data)
    attr.data.foreach_get("value", values)
    return values


def apply_modifier(obj, name):
    with bpy.context.temp_override(object=obj, active_object=obj, selected_objects=[obj]):
        bpy.ops.object.modifier_apply(modifier=name)


def subdivide(obj, levels=1):
    mod = obj.modifiers.new("subsurf", "SUBSURF")
    mod.levels = levels
    mod.render_levels = levels
    mod.uv_smooth = "PRESERVE_BOUNDARIES"
    mod.boundary_smooth = "ALL"
    apply_modifier(obj, mod.name)
    return obj


def solidify(obj, thickness, offset=1.0, inner_shade=None):
    """Da grosor a una lámina. Con `inner_shade`, las caras del lado interior llevan ese tono."""
    count = len(obj.data.polygons)
    mod = obj.modifiers.new("thick", "SOLIDIFY")
    mod.thickness = thickness
    mod.offset = offset
    mod.use_even_offset = True
    mod.use_quality_normals = True
    mod.use_rim = True
    apply_modifier(obj, mod.name)
    if inner_shade is not None:
        # El modificador deja primero las caras originales y después las copiadas (lado interior) y el borde.
        shade = face_values(obj, SHADE_ATTRIBUTE)
        for i in range(count, 2 * count):
            shade[i] = inner_shade
        obj.data.attributes[SHADE_ATTRIBUTE].data.foreach_set("value", shade)
    return obj


def join(objects, name):
    objects = [o for o in objects if o is not None]
    for o in objects:
        ensure_attributes(o)
    with bpy.context.temp_override(
        active_object=objects[0], object=objects[0], selected_editable_objects=objects, selected_objects=objects
    ):
        bpy.ops.object.join()
    obj = objects[0]
    obj.name = name
    obj.data.name = name
    return obj


def unwrap_faces(obj, material_index):
    """UV por proyección inteligente solo en las caras de una ranura (las demás conservan su UV).

    El color sale del color de vértice; esta UV existe para que el motor calcule tangentes sin caras degeneradas.
    """
    mesh = obj.data
    for p in mesh.polygons:
        p.select = p.material_index == material_index
    view_layer = bpy.context.view_layer
    for o in view_layer.objects:
        o.select_set(False)
    view_layer.objects.active = obj
    obj.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_mode(type="FACE")
    with bpy.context.temp_override(active_object=obj, object=obj, edit_object=obj):
        bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.002, area_weight=0.0,
                                 correct_aspect=True, scale_to_bounds=True)
    bpy.ops.object.mode_set(mode="OBJECT")
    for p in mesh.polygons:
        p.select = False


def triangle_count(obj):
    return sum(len(p.vertices) - 2 for p in obj.data.polygons)


def transform_to_export(obj):
    """Lleva la malla del espacio de diseño al de exportación (los grupos de vértices se conservan)."""
    obj.data.transform(EXPORT)
    obj.data.update()


def mirror_object(obj, name):
    """Copia reflejada en X (lado derecho a partir del izquierdo), con los pesos _l pasados a _r."""
    mesh = obj.data.copy()
    mesh.transform(Matrix.Scale(-1, 4, (1, 0, 0)))
    mesh.flip_normals()
    copy = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(copy)
    for g in obj.vertex_groups:
        copy.vertex_groups.new(name=mirror_name(g.name))
    return copy


def mirror_name(name):
    if name.endswith("_l"):
        return name[:-2] + "_r"
    if name.endswith("_r"):
        return name[:-2] + "_l"
    return name


# ---------------------------------------------------------------------------
# Color de vértice final
# ---------------------------------------------------------------------------

def write_region_colors(obj):
    """Escribe "Col" (bytes por esquina): R = región x 16, G = tono x 255, B = 0, A = 255."""
    mesh = obj.data
    regions = face_values(obj, REGION_ATTRIBUTE)
    shades = face_values(obj, SHADE_ATTRIBUTE)
    for attr in list(mesh.color_attributes):
        mesh.color_attributes.remove(attr)
    col = mesh.color_attributes.new(COLOR_ATTRIBUTE, "BYTE_COLOR", "CORNER")
    values = [0.0] * (len(mesh.loops) * 4)
    for poly in mesh.polygons:
        r = regions[poly.index] * 16 / 255.0
        g = round(max(0.0, min(1.0, shades[poly.index])) * 255) / 255.0
        for li in poly.loop_indices:
            values[li * 4:li * 4 + 4] = (r, g, 0.0, 1.0)
    col.data.foreach_set("color_srgb", values)
    mesh.color_attributes.active_color = col
    mesh.color_attributes.render_color_index = 0
    return col


# ---------------------------------------------------------------------------
# Archivo y exportación
# ---------------------------------------------------------------------------

def forget_local_folders():
    """El explorador de archivos de la interfaz guarda en el .blend la carpeta de documentos del equipo: se deja en `//`
    (la del propio .blend). Antes se escribe una ruta larga para que no queden restos de la vieja detrás."""
    for screen in bpy.data.screens:
        for area in screen.areas:
            for space in area.spaces:
                params = getattr(space, "params", None) if space.type == "FILE_BROWSER" else None
                if params is not None:
                    params.directory = b"//" + b"_" * 250
                    params.directory = b"//"


def save_blend(path):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    forget_local_folders()
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=path, compress=True)


def strip_source_path(path):
    """Quita del FBX la carpeta local del .blend que escribe el exportador: deja la ruta dentro del proyecto, rellenada
    con espacios hasta la misma longitud para que los desplazamientos del archivo sigan siendo válidos."""
    source = bpy.data.filepath
    if not source:
        return
    old = source.encode("utf-8")
    new = ("Art/source/" + os.path.basename(source)).encode("utf-8")
    with open(path, "rb") as f:
        data = f.read()
    if len(new) > len(old):
        new = b""
    with open(path, "wb") as f:
        f.write(data.replace(old, new.ljust(len(old))))


def export_fbx(path, objects):
    """FBX para Unreal: centímetros sin escala en ningún nodo, sin huesos hoja ni animación."""
    os.makedirs(os.path.dirname(path), exist_ok=True)
    for o in bpy.context.view_layer.objects:
        o.select_set(False)
    for o in objects:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.export_scene.fbx(
        filepath=path,
        use_selection=True,
        object_types={"ARMATURE", "MESH"},
        apply_unit_scale=True,
        apply_scale_options="FBX_SCALE_NONE",
        global_scale=1.0,
        axis_forward="-Z",
        axis_up="Y",
        bake_space_transform=False,
        use_mesh_modifiers=False,
        mesh_smooth_type="FACE",
        use_tspace=False,
        colors_type="SRGB",
        prioritize_active_color=True,
        use_custom_props=False,
        add_leaf_bones=False,
        primary_bone_axis="Y",
        secondary_bone_axis="X",
        armature_nodetype="NULL",
        use_armature_deform_only=False,
        bake_anim=False,
        path_mode="STRIP",
        embed_textures=False,
    )
    strip_source_path(path)
