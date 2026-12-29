"""Genera las imágenes de la interfaz (Art/export/ui/T_UI_*.png). Lo llama Scripts/art.ps1 -Only Interface.

  blender --background --factory-startup --python Art/scripts/ui/build_ui.py -- --repo <raíz> --report <informe.json>
          [--previews <carpeta>] [--photo <captura clara>] [--out <raíz de salida>]

Con --previews monta una lámina de contacto sobre fondo oscuro, otra sobre una captura (o un cielo claro si no hay) y la de
objetos y corazones sobre fondo oscuro, claro y en gris.
Todo sale igual en cada ejecución. La tipografía del logotipo se busca en Art/fonts/Philosopher.
"""

import argparse
import json
import os
import sys
import traceback

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import glyphs  # noqa: E402
import items  # noqa: E402
import logo  # noqa: E402
import pieces  # noqa: E402
import sdf  # noqa: E402
import sheet  # noqa: E402
import talismans  # noqa: E402

FONT = "Art/fonts/Philosopher/Philosopher-Bold.ttf"
MAX_TOTAL_MB = 2.5


def png_chunks(path):
    with open(path, "rb") as f:
        data = f.read()
    at, kinds = 8, []
    while at < len(data):
        size = int.from_bytes(data[at:at + 4], "big")
        kinds.append(data[at + 4:at + 8].decode("ascii"))
        at += size + 12
    return kinds


def run(args, report):
    out = os.path.join(args.out or args.repo, "Art", "export", "ui")
    os.makedirs(out, exist_ok=True)
    images = {"Logo": (logo.draw(glyphs.Outlines(os.path.join(args.repo, *FONT.split("/")))), (logo.W, logo.H), None)}
    images.update(pieces.build())
    images.update(items.build())
    images.update(talismans.build())
    total = 0
    for name, (image, size, margins) in images.items():
        file = f"T_UI_{name}.png"
        path = os.path.join(out, file)
        total += sdf.write_png(path, image)
        kinds = png_chunks(path)
        if kinds != ["IHDR", "IDAT", "IEND"]:
            report["errors"].append(f"{file}: bloques inesperados {kinds}")
        if image[..., 3].max() < 0.99:
            report["errors"].append(f"{file}: ninguna zona llega a opaca")
        if margins is None and max(image[0, :, 3].max(), image[-1, :, 3].max(), image[:, 0, 3].max(), image[:, -1, 3].max()) > 0.02:
            report["errors"].append(f"{file}: el dibujo toca el borde de la imagen")
        report["ui"][file] = {"logical": size, "pixels": [size[0] * sdf.PX, size[1] * sdf.PX], "margins": margins,
                              "fractions": margins and [round(m / size[i % 2], 4) for i, m in enumerate(margins)]}
    report["total_mb"] = round(total / 1e6, 3)
    if report["total_mb"] > MAX_TOTAL_MB:
        report["errors"].append(f"{report['total_mb']} MB: pasa de {MAX_TOTAL_MB}")
    if args.previews:
        report["previews"] = sheet.render(images, args.previews, args.photo)


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--repo", required=True)
    p.add_argument("--report", required=True)
    p.add_argument("--out", default="")
    p.add_argument("--previews", default="")
    p.add_argument("--photo", default="")
    args = p.parse_args(sys.argv[sys.argv.index("--") + 1:])
    report = {"model": "Interface", "ui": {}, "errors": []}
    try:
        run(args, report)
    except Exception as error:  # el informe siempre se escribe, también si algo falla
        traceback.print_exc()
        report["errors"].append(f"{type(error).__name__}: {error}")
    report["ok"] = not report["errors"]
    with open(args.report, "w", encoding="utf-8") as f:
        json.dump(report, f, ensure_ascii=False, indent=1)
    sys.exit(0 if report["ok"] else 1)


main()
