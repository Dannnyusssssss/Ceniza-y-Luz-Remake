"""Imports the interface fonts (Art/fonts) and textures (Art/export/ui, see docs/ART.md) into /Game/UI.

Run: ./Scripts/import.ps1 -Interface  (also part of import_all.py). The font importer of the engine needs Slate, which a
commandlet does not have: import.ps1 runs this script in the editor itself, before import_all.py (where nothing is left to do).

  /Game/UI/Fonts/FF_*       Font Faces, stored inside the asset (Inline), so they work in the package.
  /Game/UI/Fonts/F_Titulo   composite font for FSlateFontInfo: typeface "Bold" (Philosopher).
  /Game/UI/Fonts/F_Texto    typefaces "Regular" (default) and "SemiBold" (Atkinson Hyperlegible Next).
  /Game/UI/Textures/T_UI_*  UserInterface2D, sRGB, clamp, never streamed; mipmaps only on the icons drawn smaller.

Every asset keeps the hash of its source and settings: running it again leaves the files untouched.
"""
import glob
import hashlib
import os
import struct
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lumbre_common import beside_assets, eal, finish_compilation, project_path, tools  # noqa: E402

FONT_DIR = "/Game/UI/Fonts"
TEXTURE_DIR = "/Game/UI/Textures"
TAG = "CenizaSource"
VERSION = "1"  # raise it when a setting below changes
# Asset name -> source under Art/fonts.
FACES = {
    "FF_PhilosopherBold": "Philosopher/Philosopher-Bold.ttf",
    "FF_AtkinsonRegular": "AtkinsonHyperlegibleNext/static/AtkinsonHyperlegibleNext-Regular.ttf",
    "FF_AtkinsonSemiBold": "AtkinsonHyperlegibleNext/static/AtkinsonHyperlegibleNext-SemiBold.ttf",
}
# Composite font -> (typeface name, face); the first one is the default.
FONTS = {
    "F_Titulo": (("Bold", "FF_PhilosopherBold"),),
    "F_Texto": (("Regular", "FF_AtkinsonRegular"), ("SemiBold", "FF_AtkinsonSemiBold")),
}
# Icons drawn at half the size of the file or less (items, hearts, keys and buttons).
MIPPED_PREFIXES = ("T_UI_Icono", "T_UI_Raton", "T_UI_Mando", "T_UI_Objeto", "T_UI_Corazon")
REQUIRED = "áéíóúñÑ¿¡«»…·—"


def digest(*parts):
    h = hashlib.sha1(VERSION.encode())
    for part in parts:
        h.update(part if isinstance(part, bytes) else str(part).encode())
    return h.hexdigest()


def read(path):
    if not os.path.isfile(path):
        raise RuntimeError("Falta " + path)
    with open(path, "rb") as f:
        return f.read()


def up_to_date(path, key):
    return eal.does_asset_exist(path) and eal.get_metadata_tag(eal.load_asset(path), TAG) == key


def save(asset, key):
    eal.set_metadata_tag(asset, TAG, key)
    if not eal.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError("No se pudo guardar " + asset.get_path_name())


def characters(data):
    """Code points mapped by the cmap table of a TrueType file (formats 4 and 12)."""
    tables = {}
    for i in range(struct.unpack_from(">H", data, 4)[0]):
        tag, _, offset, _ = struct.unpack_from(">4sIII", data, 12 + 16 * i)
        tables[tag] = offset
    cmap = tables[b"cmap"]
    found = set()
    for i in range(struct.unpack_from(">H", data, cmap + 2)[0]):
        sub = cmap + struct.unpack_from(">HHI", data, cmap + 4 + 8 * i)[2]
        kind = struct.unpack_from(">H", data, sub)[0]
        if kind == 4:
            n = struct.unpack_from(">H", data, sub + 6)[0] // 2
            ends = struct.unpack_from(">%dH" % n, data, sub + 14)
            starts = struct.unpack_from(">%dH" % n, data, sub + 16 + 2 * n)
            deltas = struct.unpack_from(">%dh" % n, data, sub + 16 + 4 * n)
            ranges_at = sub + 16 + 6 * n
            ranges = struct.unpack_from(">%dH" % n, data, ranges_at)
            for s in range(n):
                for c in range(starts[s], min(ends[s], 0xFFFE) + 1):
                    if ranges[s]:
                        glyph = struct.unpack_from(">H", data, ranges_at + 2 * s + ranges[s] + 2 * (c - starts[s]))[0]
                    else:
                        glyph = (c + deltas[s]) & 0xFFFF
                    if glyph:
                        found.add(c)
        elif kind == 12:
            for g in range(struct.unpack_from(">I", data, sub + 12)[0]):
                first, last, glyph = struct.unpack_from(">III", data, sub + 16 + 12 * g)
                found.update(c for c in range(first, last + 1) if glyph + c - first)
    return found


def import_face(name, source):
    path = FONT_DIR + "/" + name
    src = project_path("Art", "fonts", *source.split("/"))
    data = read(src)
    missing = [c for c in REQUIRED if ord(c) not in characters(data)]
    if missing:
        raise RuntimeError("%s no tiene los caracteres %s" % (source, " ".join(missing)))
    key = digest(data, source)
    if up_to_date(path, key):
        return
    if "-run=" in unreal.SystemLibrary.get_command_line().lower():
        raise RuntimeError("Las fuentes cambiaron y no se importan en modo commandlet: ejecuta ./Scripts/import.ps1 -Interface")
    factory = unreal.FontFileImportFactory()
    factory.set_editor_property("batch_create_font_asset", unreal.BatchCreateFontAsset.NO)
    with beside_assets(FONT_DIR, [src]) as copies:
        task = unreal.AssetImportTask()
        for prop, value in (("filename", copies[0]), ("destination_path", FONT_DIR), ("destination_name", name),
                            ("automated", True), ("replace_existing", True), ("save", False), ("factory", factory)):
            task.set_editor_property(prop, value)
        tools.import_asset_tasks([task])
    face = unreal.load_asset(path)
    if not isinstance(face, unreal.FontFace):
        raise RuntimeError("No se importo " + name)
    # The importer keeps the folders of this computer: only the path inside the repository is stored.
    face.set_editor_property("source_filename", "Art/fonts/" + source)
    face.set_editor_property("hinting", unreal.FontHinting.AUTO_LIGHT)  # sharp baseline and x height, shapes kept
    face.set_editor_property("loading_policy", unreal.FontLoadingPolicy.INLINE)
    save(face, key)
    unreal.log("UI_FONT %s <- %s" % (path, source))


def build_font(name, typefaces):
    path = FONT_DIR + "/" + name
    entries = ",".join('(Name="%s",Font=(FontFaceAsset="/Script/Engine.FontFace\'%s/%s.%s\'"))'
                       % (typeface, FONT_DIR, face, face) for typeface, face in typefaces)
    text = "(DefaultTypeface=(Fonts=(%s)))" % entries
    key = digest(text)
    if up_to_date(path, key):
        return
    if eal.does_asset_exist(path):
        font = eal.load_asset(path)
    else:
        font = tools.create_asset(name, FONT_DIR, unreal.Font, None)
    if font is None:
        raise RuntimeError("No se pudo crear " + path)
    composite = unreal.CompositeFont()
    composite.import_text(text)
    font.set_editor_property("font_cache_type", unreal.FontCacheType.RUNTIME)
    font.set_editor_property("composite_font", composite)
    stored = font.get_editor_property("composite_font").export_text()
    for typeface, face in typefaces:
        if typeface not in stored or "%s.%s" % (face, face) not in stored:
            raise RuntimeError("%s quedo sin la cara %s: %s" % (name, typeface, stored))
    save(font, key)
    unreal.log("UI_FONT %s typefaces=%s" % (path, [t for t, _ in typefaces]))


def import_textures():
    sources = sorted(glob.glob(project_path("Art", "export", "ui", "T_UI_*.png")))
    if not sources:
        raise RuntimeError("No hay imagenes en Art/export/ui: ejecuta ./Scripts/art.ps1 -Only Interface")
    pending = {}
    for src in sources:
        name = os.path.splitext(os.path.basename(src))[0]
        key = digest(read(src), name.startswith(MIPPED_PREFIXES))
        if not up_to_date(TEXTURE_DIR + "/" + name, key):
            pending[name] = (src, key)
    if pending:
        with beside_assets(TEXTURE_DIR, [src for src, _ in pending.values()]) as copies:
            tasks = []
            for name, copy in zip(pending, copies):
                task = unreal.AssetImportTask()
                for prop, value in (("filename", copy), ("destination_path", TEXTURE_DIR), ("destination_name", name),
                                    ("automated", True), ("replace_existing", True), ("save", False),
                                    ("factory", unreal.TextureFactory())):
                    task.set_editor_property(prop, value)
                tasks.append(task)
            tools.import_asset_tasks(tasks)
    for name, (_, key) in pending.items():
        tex = unreal.load_asset(TEXTURE_DIR + "/" + name)
        if tex is None:
            raise RuntimeError("No se importo " + name)
        mipped = name.startswith(MIPPED_PREFIXES)
        for prop, value in (
                ("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI),
                ("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON),  # UserInterface2D
                ("srgb", True),
                ("never_stream", True),
                ("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE if mipped
                 else unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS),
                ("filter", unreal.TextureFilter.TF_TRILINEAR if mipped else unreal.TextureFilter.TF_BILINEAR),
                ("address_x", unreal.TextureAddress.TA_CLAMP),
                ("address_y", unreal.TextureAddress.TA_CLAMP)):
            tex.set_editor_property(prop, value)
        save(tex, key)
    unreal.log("UI_TEXTURES %d imagenes, %d importadas" % (len(sources), len(pending)))


def main():
    eal.make_directory(FONT_DIR)
    eal.make_directory(TEXTURE_DIR)
    for name, source in FACES.items():
        import_face(name, source)
    for name, typefaces in FONTS.items():
        build_font(name, typefaces)
    import_textures()
    finish_compilation()


main()
