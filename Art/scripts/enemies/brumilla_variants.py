"""Brumilla: tres direcciones de diseño para elegir (solo vistas previas; ni .blend ni FBX).

  blender --background --factory-startup --python-exit-code 1 --python Art/scripts/enemies/brumilla_variants.py
          -- --out <carpeta fuera del repo>

Escribe brumilla_<letra>.png (frente y 3/4) por variante y brumilla_variantes.png con las tres juntas, todas con
la misma cámara ortográfica y una silueta humana de 170 cm al lado para la escala.

Diseños propios (criatura pequeña de la Bruma, morada, con luz ámbar en los ojos que sirve de aviso):
  A  Bolita de bruma: cuerpo redondo y blando, dos ojos grandes, bracitos de humo, patitas y tres mechones.
  B  Brasa cornuda: cuerpo de judía inclinado hacia delante, un solo ojo, dos cuernos de ceniza con punta de
     brasa, ancas de saltador, manitas y cola de humo.
  C  Medusa de niebla: campana flotante con festones, un ojo, zarcillos de niebla y un remolino arriba.
"""

import argparse
import json
import math
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), "lib"))

import bmesh  # noqa: E402
import bpy  # noqa: E402
import numpy as np  # noqa: E402  (incluido con Blender)
from mathutils import Matrix, Vector  # noqa: E402

import common as c  # noqa: E402
import creature as cr  # noqa: E402
import preview as pv  # noqa: E402
import shapes as shp  # noqa: E402

# Regiones (índices comunes) -> parte de la criatura y color de la vista previa.
BODY, BELLY, TOP, WISP, WISP_TIP = c.OUTFIT, c.OUTFIT_DARK, c.ACCENT, c.CLOTH, c.PANTS
GLOW, PUPIL, GLINT, EMBER, HORN, FANG, BROW, BLUSH = (c.EYES, c.IRIS, c.SKIN, c.BOOTS, c.HAIR, c.BLADE, c.HILT,
                                                      c.GUARD)
PALETTE = {
    BODY: "#4a3b6b", BELLY: "#2f2547", TOP: "#6a5894", WISP: "#7d6aa8", WISP_TIP: "#b9abdd",
    GLOW: "#ffd27a", PUPIL: "#1a1226", GLINT: "#fff8e6", EMBER: "#ff9b4a", HORN: "#5f6079",
    FANG: "#e8dfcf", BROW: "#241c38", BLUSH: "#7d5a9c",
}
GLOW_REGIONS = {GLOW, GLINT, EMBER}


def palette_list():
    pal = ["#808080"] * 13
    for k, v in PALETTE.items():
        pal[k] = v
    return pal


def height_regions(low, high, belly=BELLY, mid=BODY, top=TOP):
    def fn(_s, z, _a):
        if z < low:
            return belly, 0.92
        if z > high:
            return top, 1.0
        return mid, 1.0
    return fn


def wisp_region(split=0.62):
    return lambda t: WISP if t < split else WISP_TIP


def brows(b, surf, pairs, radius=0.013):
    """Cejas en V (extremo interior más bajo): mirada traviesa de enemigo, sin dar miedo."""
    for pts in pairs:
        cr.tube(b, [surf.front(x, z, 0.008)[0] for x, z in pts], (radius, radius * 0.8), BROW, sides=6, samples=8,
                flat=0.6)


def grin(b, surf, pts, fangs=(), radius=0.009):
    cr.tube(b, [surf.front(x, z, 0.004)[0] for x, z in pts], radius, PUPIL, sides=6, samples=10)
    for x, z in fangs:
        p, n = surf.front(x, z, 0.004)
        cr.tube(b, [p + Vector((0, 0, 0.004)), p + Vector((0, 0, -0.022)) + n * 0.004], (0.010, 0.002), FANG,
                sides=5, samples=3)


# ---------------------------------------------------------------------------
# A  Bolita de bruma
# ---------------------------------------------------------------------------

def build_a(b):
    profile = [(0.035, 0.0), (0.04, 0.16), (0.07, 0.26), (0.14, 0.31), (0.25, 0.325), (0.36, 0.31), (0.46, 0.27),
               (0.55, 0.20), (0.61, 0.12), (0.64, 0.04), (0.645, 0.0)]
    cr.revolve(b, profile, height_regions(0.13, 0.50), segs=36, rows=30, ry_scale=0.9,
               radial=lambda a, s: 1.0 + 0.025 * math.sin(5 * a) * math.sin(math.pi * s))
    surf = cr.Surface(b)
    for sx in (1, -1):
        p, n = surf.front(0.115 * sx, 0.37)
        cr.eye(b, p, n, (0.068, 0.085, 0.034), GLOW, PUPIL, GLINT, look=(-0.006 * sx, -0.004))
        p, n = surf.front(0.20 * sx, 0.29, 0.002)
        shp.ellipsoid(b, p, (0.045, 0.024, 0.012), BLUSH, frame=cr.eye_frame(n), rings=4, segs=10)
    brows(b, surf, [[(0.045 * sx, 0.452), (0.11 * sx, 0.485), (0.18 * sx, 0.50)] for sx in (1, -1)])
    grin(b, surf, [(-0.05, 0.275), (-0.02, 0.258), (0.02, 0.258), (0.05, 0.275)], fangs=((-0.022, 0.258), (0.022, 0.258)))
    # Bracitos de humo que se enroscan hacia delante.
    for sx in (1, -1):
        cr.tube(b, [(0.26 * sx, -0.02, 0.29), (0.35 * sx, -0.05, 0.25), (0.42 * sx, -0.11, 0.21),
                    (0.44 * sx, -0.17, 0.25), (0.41 * sx, -0.19, 0.29)],
                lambda t: 0.055 * (1 - t) + 0.010, wisp_region(0.55), sides=10, samples=16)
    # Patitas.
    for sx in (1, -1):
        shp.ellipsoid(b, (0.13 * sx, -0.08, 0.045), (0.075, 0.10, 0.05), BELLY, rings=8, segs=14)
    # Tres mechones como llamas que se doblan hacia atrás.
    for x, h in ((-0.10, 0.85), (0.0, 1.0), (0.105, 0.8)):
        cr.tube(b, [(x * 0.8, 0.0, 0.57), (x * 1.1, 0.0, 0.57 + 0.12 * h), (x * 1.6, 0.06, 0.57 + 0.22 * h),
                    (x * 2.0, 0.15, 0.57 + 0.27 * h), (x * 2.1, 0.22, 0.57 + 0.21 * h), (x * 1.9, 0.22, 0.57 + 0.15 * h)],
                lambda t: 0.046 * (1 - t) + 0.007, wisp_region(0.45), sides=10, samples=18)
    return {"name": "Bolita de bruma", "radius": (0.36, 0.32)}


# ---------------------------------------------------------------------------
# B  Brasa cornuda
# ---------------------------------------------------------------------------

def build_b(b):
    tilt = math.radians(24)
    mat = Matrix.Translation((0.0, 0.03, 0.09)) @ Matrix.Rotation(tilt, 4, "X")
    profile = [(0.0, 0.0), (0.012, 0.12), (0.06, 0.215), (0.16, 0.255), (0.28, 0.245), (0.40, 0.21), (0.49, 0.15),
               (0.545, 0.07), (0.56, 0.0)]

    def region(_s, z, a):
        front = math.sin(a) < -0.5
        if z > 0.43:
            return TOP, 1.0
        if z < 0.10:
            return BELLY, 0.92
        if front and z < 0.33:
            return WISP, 1.0
        return BODY, 1.0

    cr.revolve(b, profile, region, segs=36, rows=30, ry_scale=0.92, matrix=mat)
    surf = cr.Surface(b)
    p, n = surf.front(0.0, 0.43)
    cr.eye(b, p, n, (0.095, 0.085, 0.040), GLOW, PUPIL, GLINT, slit=True, segs=20)
    # Ceja única y gruesa en V sobre el ojo.
    cr.tube(b, [surf.front(x, z, 0.010)[0] for x, z in
                ((-0.125, 0.530), (-0.065, 0.528), (0.0, 0.508), (0.065, 0.528), (0.125, 0.530))],
            (0.024, 0.024), HORN, sides=8, samples=14, flat=0.7)
    grin(b, surf, [(-0.095, 0.335), (-0.045, 0.310), (0.0, 0.305), (0.045, 0.310), (0.095, 0.335)],
         fangs=((-0.035, 0.310), (0.035, 0.310)))
    # Brasa en el pecho (segundo punto de luz para el aviso).
    p, n = surf.front(0.0, 0.21, -0.004)
    shp.ellipsoid(b, p, (0.035, 0.045, 0.014), EMBER, frame=cr.eye_frame(n), rings=6, segs=12)
    # Cuernos de ceniza hacia atrás con la punta de brasa.
    for sx in (1, -1):
        cr.tube(b, [(0.07 * sx, -0.14, 0.54), (0.13 * sx, -0.09, 0.62), (0.20 * sx, -0.02, 0.665),
                    (0.26 * sx, 0.05, 0.665), (0.29 * sx, 0.10, 0.62)],
                lambda t: 0.062 * (1 - t) ** 0.9 + 0.004, lambda t: HORN if t < 0.78 else EMBER, sides=10, samples=16)
    # Ancas de saltador, pies y manitas.
    for sx in (1, -1):
        shp.ellipsoid(b, (0.20 * sx, 0.07, 0.14), (0.095, 0.15, 0.115), BODY, rings=10, segs=16)
        shp.ellipsoid(b, (0.20 * sx, -0.07, 0.035), (0.075, 0.125, 0.038), BELLY, rings=8, segs=14)
        cr.tube(b, [(0.12 * sx, -0.17, 0.26), (0.13 * sx, -0.23, 0.16), (0.12 * sx, -0.26, 0.07)], (0.042, 0.034),
                BODY, sides=10, samples=8)
        shp.ellipsoid(b, (0.12 * sx, -0.28, 0.04), (0.048, 0.062, 0.040), BELLY, rings=8, segs=12)
    # Cola de humo enroscada.
    cr.tube(b, [(0.0, 0.20, 0.17), (0.0, 0.33, 0.17), (0.0, 0.43, 0.27), (0.0, 0.42, 0.40), (0.0, 0.34, 0.45),
                (0.0, 0.29, 0.40)], lambda t: 0.062 * (1 - t) + 0.009, wisp_region(0.6), sides=10, samples=20)
    return {"name": "Brasa cornuda", "radius": (0.33, 0.36)}


# ---------------------------------------------------------------------------
# C  Medusa de niebla
# ---------------------------------------------------------------------------

def build_c(b):
    profile = [(0.445, 0.0), (0.425, 0.12), (0.395, 0.22), (0.365, 0.29), (0.385, 0.318), (0.46, 0.318),
               (0.58, 0.272), (0.69, 0.185), (0.765, 0.08), (0.785, 0.0)]

    def region(s, z, _a):
        if s < 0.30:
            return BELLY, 0.85
        if s < 0.44:
            return WISP, 1.0
        if s > 0.80:
            return TOP, 1.0
        return BODY, 1.0

    def scallop(a, s):
        k = max(0.0, 1.0 - abs(s - 0.36) / 0.16)
        return 1.0 + 0.07 * k * math.cos(8 * a + math.pi / 8)

    cr.revolve(b, profile, region, segs=48, rows=34, ry_scale=0.94, radial=scallop)
    surf = cr.Surface(b)
    p, n = surf.front(0.0, 0.565)
    cr.eye(b, p, n, (0.092, 0.082, 0.040), GLOW, PUPIL, GLINT, segs=20)
    brows(b, surf, [[(0.04 * sx, 0.660), (0.10 * sx, 0.685), (0.155 * sx, 0.690)] for sx in (1, -1)], radius=0.014)
    # Zarcillos de niebla que ondulan bajo la campana.
    for k in range(8):
        a = 2 * math.pi * k / 8 + math.pi / 8
        out = Vector((math.cos(a), math.sin(a) * 0.94, 0.0))
        tang = Vector((-out.y, out.x, 0.0))
        length = 0.27 if k % 2 else 0.31
        pts = []
        for i in range(6):
            t = i / 5
            pts.append(out * (0.19 + 0.07 * t) + tang * (0.035 * math.sin(math.pi * 1.6 * t + k))
                       + Vector((0, 0, 0.40 - t * length)))
        cr.tube(b, pts, lambda t: 0.036 * (1 - t) + 0.006, wisp_region(0.55), sides=8, samples=16)
    # Remolino arriba.
    cr.tube(b, [(0.0, 0.0, 0.75), (0.0, 0.03, 0.83), (0.0, 0.10, 0.875), (0.0, 0.16, 0.85), (0.0, 0.15, 0.80)],
            lambda t: 0.042 * (1 - t) + 0.007, wisp_region(0.5), sides=10, samples=14)
    return {"name": "Medusa de niebla", "radius": (0.28, 0.27)}


VARIANTS = (("A", build_a), ("B", build_b), ("C", build_c))


# ---------------------------------------------------------------------------
# Escena de las vistas previas
# ---------------------------------------------------------------------------

def flat_material(name, hex_color):
    mat = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    emit = nt.nodes.new("ShaderNodeEmission")
    emit.inputs["Color"].default_value = (*c.hex_to_linear(hex_color), 1.0)
    nt.links.new(emit.outputs["Emission"], out.inputs["Surface"])
    return mat


def make_creature(letter, fn):
    b = c.Builder()
    info = fn(b)
    bmesh.ops.recalc_face_normals(b.bm, faces=b.bm.faces)
    obj = b.to_object(f"Brumilla_{letter}")
    c.ensure_attributes(obj)
    obj.data.materials.append(bpy.data.materials.new(f"Body_{letter}"))
    obj.data.materials.append(bpy.data.materials.new(f"Glow_{letter}"))
    regions = c.face_values(obj, c.REGION_ATTRIBUTE)
    for poly in obj.data.polygons:
        poly.material_index = 1 if regions[poly.index] in GLOW_REGIONS else 0
    c.transform_to_export(obj)
    info["triangles"] = c.triangle_count(obj)
    dims = [max(v.co[k] for v in obj.data.vertices) - min(v.co[k] for v in obj.data.vertices) for k in range(3)]
    info["size_cm"] = [round(d, 1) for d in dims]
    pv.write_preview_colors(obj, palette_list())
    pv.toon_vertex_material(obj.data.materials[0])
    pv.toon_vertex_material(obj.data.materials[1], emission=1.2)
    pv.add_outline(obj, 0.45)
    return obj, info


def make_shadow(name, radius):
    b = c.Builder()
    cr.disc(b, (0, 0, 0.002), radius, 0)
    obj = b.to_object(name, smooth=False)
    obj.data.materials.append(flat_material("previewShadow", "#8e8992"))
    c.transform_to_export(obj)
    return obj


def make_human():
    """Silueta neutra de 170 cm hecha de cápsulas (solo referencia de escala)."""
    b = c.Builder()
    shp.ellipsoid(b, (0, 0, 1.585), (0.085, 0.095, 0.115), 0, rings=10, segs=16)
    cr.tube(b, [(0, 0, 1.40), (0, 0, 1.50)], 0.05, 0, sides=10, samples=3)
    cr.tube(b, [(0, 0, 0.90), (0, 0, 1.05), (0, 0, 1.25), (0, 0, 1.42)], lambda t: 0.15 + 0.03 * t, 0, sides=16,
            samples=8, flat=0.62)
    for sx in (1, -1):
        cr.tube(b, [(0.10 * sx, 0, 0.95), (0.11 * sx, 0, 0.50), (0.11 * sx, 0, 0.07)], (0.075, 0.045), 0, sides=12,
                samples=8)
        shp.ellipsoid(b, (0.11 * sx, -0.05, 0.035), (0.05, 0.12, 0.035), 0, rings=6, segs=12)
        cr.tube(b, [(0.20 * sx, 0, 1.40), (0.23 * sx, 0, 1.10), (0.25 * sx, 0, 0.80)], (0.048, 0.035), 0, sides=10,
                samples=8)
        shp.ellipsoid(b, (0.255 * sx, 0, 0.74), (0.035, 0.03, 0.07), 0, rings=6, segs=10)
    bmesh.ops.recalc_face_normals(b.bm, faces=b.bm.faces)
    obj = b.to_object("previewHuman")
    obj.data.materials.append(flat_material("previewHumanMat", "#77727e"))
    c.transform_to_export(obj)
    top = max(v.co.z for v in obj.data.vertices)
    return obj, top


def make_label(name, text, location, size, hex_color="#2a2233"):
    curve = bpy.data.curves.new(name, "FONT")
    curve.body = text
    curve.size = size
    curve.align_x = "CENTER"
    obj = bpy.data.objects.new(name, curve)
    bpy.context.scene.collection.objects.link(obj)
    obj.location = location
    obj.rotation_euler = (math.radians(90), 0.0, math.radians(90))
    curve.materials.append(flat_material(f"{name}Mat", hex_color))
    return obj


PANEL = (620, 860)
ORTHO = 225.0
TARGET = Vector((0.0, 0.0, 98.0))
HUMAN_Y = -44.0
CREATURE_Y = 32.0


def shoot(path, elevation_deg=10.0):
    scene = bpy.context.scene
    sun, cam = pv.setup_stage()
    cam.data.type = "ORTHO"
    cam.data.ortho_scale = ORTHO
    el = math.radians(elevation_deg)
    cam.location = TARGET + Vector((math.cos(el), 0.0, math.sin(el))) * 1500.0
    cam.rotation_euler = (TARGET - cam.location).to_track_quat("-Z", "Y").to_euler()
    sa = math.radians(62)
    sun.rotation_euler = Vector((math.cos(sa), math.sin(sa), 0.85)).normalized().to_track_quat("Z", "Y").to_euler()
    scene.render.resolution_x, scene.render.resolution_y = PANEL
    scene.render.resolution_percentage = 100
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)
    return path


def compose(paths, out_path, groups=1):
    """Tira horizontal de imágenes del mismo tamaño; una línea oscura separa cada grupo de `groups` paneles."""
    w, h = PANEL
    canvas = np.zeros((h, w * len(paths), 4), dtype=np.float32)
    for k, p in enumerate(paths):
        img = bpy.data.images.load(p)
        px = np.empty(w * h * 4, dtype=np.float32)
        img.pixels.foreach_get(px)
        canvas[:, k * w:(k + 1) * w] = px.reshape(h, w, 4)
        bpy.data.images.remove(img)
        if k and k % groups == 0:
            canvas[:, k * w - 3:k * w + 3, :3] = 0.25
    canvas[..., 3] = 1.0
    out = bpy.data.images.new("strip", w * len(paths), h, alpha=False)
    out.pixels.foreach_set(canvas.ravel())
    out.filepath_raw = out_path
    out.file_format = "PNG"
    out.save()
    bpy.data.images.remove(out)
    return out_path


def main():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", required=True)
    args = ap.parse_args(argv)
    out_dir = os.path.abspath(args.out)
    os.makedirs(out_dir, exist_ok=True)

    c.reset_scene()
    human, human_top = make_human()
    human.location = (0.0, HUMAN_Y, 0.0)
    make_shadow("previewHumanShadow", (0.22, 0.30)).location = (0.0, HUMAN_Y, 0.0)
    make_label("previewHumanLabel", "170 cm", (60.0, HUMAN_Y, human_top + 6.0), 7.0)

    report = {"human_height_cm": round(human_top, 1), "variants": {}}
    panels_all = []
    for letter, fn in VARIANTS:
        obj, info = make_creature(letter, fn)
        obj.location = (0.0, CREATURE_Y, 0.0)
        shadow = make_shadow(f"previewShadow{letter}", info["radius"])
        shadow.location = (0.0, CREATURE_Y, 0.0)
        title = make_label(f"previewTitle{letter}", f"{letter}  {info['name']}", (60.0, TARGET.y, 186.0), 9.0)
        panels = []
        for view, yaw in (("frente", 0.0), ("3-4", -35.0)):
            obj.rotation_euler = (0.0, 0.0, math.radians(yaw))
            sub = make_label(f"previewView{letter}{view}", "frente" if yaw == 0 else "3/4",
                             (60.0, TARGET.y, 174.0), 6.0, "#4a4352")
            panels.append(shoot(os.path.join(out_dir, f"_panel_{letter}_{view}.png")))
            bpy.data.objects.remove(sub)
        compose(panels, os.path.join(out_dir, f"brumilla_{letter}.png"))
        panels_all += panels
        for o in (obj, shadow, title):
            bpy.data.objects.remove(o)
        report["variants"][letter] = {k: v for k, v in info.items() if k != "radius"}
    compose(panels_all, os.path.join(out_dir, "brumilla_variantes.png"), groups=2)
    for p in panels_all:
        os.remove(p)
    print("BRUMILLA_REPORT " + json.dumps(report, ensure_ascii=False))


if __name__ == "__main__":
    main()
