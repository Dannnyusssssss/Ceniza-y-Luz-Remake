"""Foto de grupo de los enemigos y el proyectil (solo vista previa, fuera del repo) desde los .blend generados.

  blender --background --factory-startup --python Art/scripts/enemies/lineup.py -- --repo <raíz> --out <archivo.png>

Dos filas con la misma cámara ortográfica (3/4 arriba, de frente abajo) y una silueta humana de 170 cm.
"""

import argparse
import importlib
import math
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), "lib"))
sys.path.insert(0, HERE)

import bpy  # noqa: E402
import numpy as np  # noqa: E402  (incluido con Blender)
from mathutils import Vector  # noqa: E402

import beast_rig  # noqa: E402
import brumilla_variants as bv  # noqa: E402
import coloso_rig  # noqa: E402
import common as c  # noqa: E402
import enemy_kit as ek  # noqa: E402
import preview as pv  # noqa: E402

# (archivo, malla, fila de Enemies.csv, posición Y en cm, altura del origen, borde, nombre)
CAST = [
    ("brumilla.blend", "SK_Brumilla", "Brumilla", -105.0, 0.0, 0.6, "Brumilla"),
    ("acechador.blend", "SK_Acechador", "Acechador", 5.0, 0.0, 0.6, "Acechador"),
    ("coloso.blend", "SK_Coloso", "Coloso", 175.0, 0.0, 0.9, "Coloso de Bruma"),
    ("tirador.blend", "SK_Tirador", "Tirador", 345.0, 0.0, 0.6, "Tirador de Ceniza"),
    ("tirador_projectile.blend", "SM_TiradorProjectile", "Tirador", 440.0, 124.0, 0.6, "Proyectil"),
]
HUMAN_Y = -205.0
SIZE = (2400, 1000)
ORTHO = 740.0
TARGET = Vector((0.0, 120.0, 118.0))


def append(path, mesh_name):
    with bpy.data.libraries.load(path, link=False) as (src, dst):
        dst.objects = [n for n in src.objects if n == mesh_name or n == "Armature"]
    arm = mesh = None
    for o in dst.objects:
        bpy.context.scene.collection.objects.link(o)
        if o.type == "ARMATURE":
            arm = o
        else:
            mesh = o
    if arm:
        mesh.modifiers["Armature"].object = arm
        mesh.parent = arm
        ek.rest_pose(arm)
        if arm.animation_data:
            arm.animation_data.action = None
    return arm, mesh


def shoot(path):
    scene = bpy.context.scene
    sun, cam = pv.setup_stage()
    cam.data.type = "ORTHO"
    cam.data.ortho_scale = ORTHO
    el = math.radians(10)
    cam.location = TARGET + Vector((math.cos(el), 0.0, math.sin(el))) * 3000.0
    cam.data.clip_end = 8000.0
    cam.rotation_euler = (TARGET - cam.location).to_track_quat("-Z", "Y").to_euler()
    sa = math.radians(62)
    sun.rotation_euler = Vector((math.cos(sa), math.sin(sa), 0.85)).normalized().to_track_quat("Z", "Y").to_euler()
    scene.render.resolution_x, scene.render.resolution_y = SIZE
    scene.render.resolution_percentage = 100
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)
    return path


def main():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    ap = argparse.ArgumentParser()
    ap.add_argument("--repo", required=True)
    ap.add_argument("--out", required=True)
    args = ap.parse_args(argv)
    repo = os.path.abspath(args.repo)
    out = os.path.abspath(args.out)
    c.reset_scene()
    rows = ek.read_enemies(os.path.join(repo, "Data", "Enemies.csv"))
    human, top = bv.make_human()
    human.location = (0.0, HUMAN_Y, 0.0)
    bv.make_shadow("previewHumanShadow", (0.22, 0.30)).location = (0.0, HUMAN_Y, 0.0)
    bv.make_label("previewHumanLabel", "170 cm", (60.0, HUMAN_Y, top + 16.0), 14.0)
    movers = []
    textures = os.path.join(repo, "Art", "export")
    for blend, mesh_name, row, y, z, outline, label in CAST:
        arm, mesh = append(os.path.join(repo, "Art", "source", blend), mesh_name)
        if arm is None:                                        # el proyectil: colores por región
            ek.prepare_preview(mesh, ek.enemy_palette(rows[row]), outline)
        elif row == "Coloso":
            coloso_rig.dress(mesh, textures)
        else:
            beast_rig.dress(importlib.import_module(row.lower()), mesh, textures, outline)
        holder = arm or mesh
        holder.location = (0.0, y, z)
        movers.append(holder)
        bv.make_label(f"previewLabel{row}{z}", label, (60.0, y, -16.0), 15.0)
        if z == 0.0:
            radius = max(mesh.dimensions.x, mesh.dimensions.y) / 200.0 * 0.6
            bv.make_shadow(f"previewShadow{row}", (radius, radius)).location = (0.0, y, 0.0)
    paths = []
    for k, yaw in enumerate((-30.0, 0.0)):
        for o in movers:
            o.rotation_euler = (0.0, 0.0, math.radians(yaw))
        paths.append(shoot(os.path.join(os.path.dirname(out), f"_lineup{k}.png")))
    w, h = SIZE
    canvas = np.zeros((2 * h, w, 4), dtype=np.float32)
    for k, p in enumerate(paths):
        img = bpy.data.images.load(p)
        px = np.empty(w * h * 4, dtype=np.float32)
        img.pixels.foreach_get(px)
        canvas[(1 - k) * h:(2 - k) * h] = px.reshape(h, w, 4)
        bpy.data.images.remove(img)
        os.remove(p)
    canvas[h - 2:h + 2, :, :3] = 0.25
    canvas[..., 3] = 1.0
    img = bpy.data.images.new("lineup", w, 2 * h, alpha=False)
    img.pixels.foreach_set(canvas.ravel())
    img.filepath_raw = out
    img.file_format = "PNG"
    img.save()
    print("LINEUP", out)


if __name__ == "__main__":
    main()
