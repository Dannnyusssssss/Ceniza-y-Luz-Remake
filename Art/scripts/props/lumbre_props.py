"""Objetos de Lumbre (Hito 4): cofre, faro, chispa, llave, interruptor y placa de presión (SM_*, mallas fijas).

Diseño propio:
- SM_Chest + SM_ChestLid: cofre de tablas con esquineras de latón, flejes de hierro y cerradura; por dentro, fondo
  de brasa (se ve al abrir). La tapa es otra malla con el origen en la bisagra (arista trasera de arriba): el juego
  la gira sobre su eje Y local. SM_Chest tiene el origen en el suelo, en el centro.
- SM_Beacon (faro): plinto octogonal de dos escalones, pilar con dos acanaladuras y tres rombos de brasa, cuenco de
  latón con un cristal de brasa alargado dentro de cuatro costillas que se cierran arriba. La luz del juego va en el
  centro del cristal (LIGHT_CM).
- SM_Spark (chispa): cristal de brasa de ocho caras con dos esquirlas; origen en el centro (flota y gira).
- SM_Key (llave): llave de latón con un ojo de brasa en el anillo; origen en el centro.
- SM_Switch (interruptor): poste de piedra con un cristal en un aro de latón; se enciende por material (ranura Glow).
- SM_PressurePlate (placa de presión): marco de piedra con la losa algo levantada y un dibujo de brasa encima.

Ranuras `Body` y `Glow` (la chispa, solo `Glow`); la región va en el canal R del color de vértice con significado
propio (tabla REGIONS, colores sugeridos para el material) y el canal G lleva el tono con la oclusión.
Espacio de diseño: metros, el frente mira a -Y; al exportar, centímetros y frente a +X.
"""

import math
import os

import bmesh
import bpy
from mathutils import Vector

import alba
import cage as cg
import common as c
import preview as pv

CORE, WOOD, EMBER, DARK, WOOD_L, WOOD_D, BRASS, STONE, STONE_D, IRON = range(10)
REGIONS = {
    CORE: ("Brillo blanco", "#fff4d6"), WOOD: ("Madera", "#8a5a3b"), EMBER: ("Brasa", "#ffad4a"),
    DARK: ("Interior / hierro oscuro", "#2b2228"), WOOD_L: ("Madera clara", "#a8744a"),
    WOOD_D: ("Madera oscura", "#5e3b27"), BRASS: ("Latón", "#d4a24c"), STONE: ("Piedra", "#9a958f"),
    STONE_D: ("Piedra oscura", "#6b6670"), IRON: ("Hierro", "#4d4852"),
}
GLOW = {CORE, EMBER}
BUDGET = {"triangles": 5000, "materials": 2}
HINGE = Vector((0.0, 0.262, 0.400))      # bisagra del cofre (diseño)
LIGHT = Vector((0.0, 0.0, 1.52))         # centro del cristal del faro (diseño)
PROPS = ("SM_Chest", "SM_ChestLid", "SM_Beacon", "SM_Spark", "SM_Key", "SM_Switch", "SM_PressurePlate")
GROUNDED = {"SM_Chest", "SM_Beacon", "SM_Switch", "SM_PressurePlate"}


# ---------------------------------------------------------------------------
# Primitivas
# ---------------------------------------------------------------------------

def loft(b, rings, regions, closed=True, smooth=True, cap_bottom=None, cap_top=None, shade=1.0):
    """Caras entre anillos consecutivos; `regions` = región o lista (una por tramo)."""
    vr = [[b.vert(q) for q in ring] for ring in rings]
    for i, (r0, r1) in enumerate(zip(vr, vr[1:])):
        reg = regions[i] if isinstance(regions, (list, tuple)) else regions
        n = len(r0)
        for j in range(n if closed else n - 1):
            j2 = (j + 1) % n
            b.face((r0[j], r0[j2], r1[j2], r1[j]), reg, shade).smooth = smooth
    if cap_bottom is not None:
        b.face(list(reversed(vr[0])), cap_bottom).smooth = False
    if cap_top is not None:
        b.face(vr[-1], cap_top).smooth = False
    return vr


def ring_at(center, half_x, half_y, count, exponent, inset=0.0, phase=0.0):
    return cg.ring(center, (1, 0, 0), (0, 1, 0), half_x - inset, half_y - inset, count, phase=phase, exponent=exponent)


def block(b, center, half, region, bevel=0.010, exponent=8.0, count=24, smooth=True, top=None, bottom=None, phase=0.0):
    """Bloque con las esquinas redondeadas (superelipse) y un chaflán arriba y abajo."""
    cx, cy, cz = center
    hx, hy, hz = half
    rings = [ring_at((cx, cy, cz - hz), hx, hy, count, exponent, bevel, phase),
             ring_at((cx, cy, cz - hz + bevel), hx, hy, count, exponent, 0.0, phase),
             ring_at((cx, cy, cz + hz - bevel), hx, hy, count, exponent, 0.0, phase),
             ring_at((cx, cy, cz + hz), hx, hy, count, exponent, bevel, phase)]
    return loft(b, rings, region, smooth=smooth, cap_bottom=region if bottom is None else bottom,
                cap_top=region if top is None else top)


def bipyramid(b, center, radius, up, down, sides, regions=(CORE, EMBER), phase=0.0, frame=None):
    """Cristal: dos pirámides unidas por la base, con las caras alternando dos regiones."""
    ax, ay, az = frame or (Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1)))
    center = Vector(center)
    girdle = [b.vert(center + (ax * math.cos(phase + 2 * math.pi * j / sides) + ay * math.sin(phase + 2 * math.pi * j / sides)) * radius)
              for j in range(sides)]
    top, bot = b.vert(center + az * up), b.vert(center - az * down)
    for j in range(sides):
        j2 = (j + 1) % sides
        b.face((girdle[j], girdle[j2], top), regions[j % 2]).smooth = False
        b.face((girdle[j2], girdle[j], bot), regions[(j + 1) % 2]).smooth = False


def torus(b, center, major, minor, region, segs=20, sides=6, frame=None):
    ax, ay, az = frame or (Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1)))
    center = Vector(center)
    rings = []
    for i in range(segs):
        a = 2 * math.pi * i / segs
        r = ax * math.cos(a) + ay * math.sin(a)
        rings.append([center + r * (major + minor * math.cos(2 * math.pi * k / sides)) + az * (minor * math.sin(2 * math.pi * k / sides))
                      for k in range(sides)])
    vr = [[b.vert(q) for q in ring] for ring in rings]
    for i in range(segs):
        r0, r1 = vr[i], vr[(i + 1) % segs]
        for k in range(sides):
            k2 = (k + 1) % sides
            b.face((r0[k], r0[k2], r1[k2], r1[k]), region).smooth = True


def tube(b, pts, radius, region, sides=6, caps=True):
    """Tubo a lo largo de una polilínea (costillas, vástagos)."""
    pts = [Vector(p) for p in pts]
    rings = []
    hint = Vector((0.0, 0.0, 1.0))
    for i, p in enumerate(pts):
        d = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized()
        if abs(d.dot(hint)) > 0.95:
            hint = Vector((1.0, 0.0, 0.0))
        x, y = cg.frame_along(d, hint)
        hint = x
        r = radius[i] if isinstance(radius, (list, tuple)) else radius
        rings.append([p + (x * math.cos(2 * math.pi * k / sides) + y * math.sin(2 * math.pi * k / sides)) * r for k in range(sides)])
    loft(b, rings, region, cap_bottom=region if caps else None, cap_top=region if caps else None)


def inlay(b, center, normal_axis, w, h, region=EMBER):
    """Rombo plano de brasa (una cara) apoyado en una superficie que mira a `normal_axis` ('-y' o '+z')."""
    cx, cy, cz = center
    if normal_axis == "-y":
        quad = [(cx - w, cy, cz), (cx, cy, cz - h), (cx + w, cy, cz), (cx, cy, cz + h)]
    else:
        quad = [(cx - w, cy, cz), (cx, cy - h, cz), (cx + w, cy, cz), (cx, cy + h, cz)]
    b.face([b.vert(q) for q in quad], region).smooth = False


def closed_normals(b):
    bmesh.ops.recalc_face_normals(b.bm, faces=b.bm.faces)


# ---------------------------------------------------------------------------
# Objetos
# ---------------------------------------------------------------------------

def chest():
    b = c.Builder()
    hx, hy = 0.400, 0.262
    for sx in (1, -1):
        for sy in (1, -1):
            block(b, (0.36 * sx, 0.22 * sy, 0.022), (0.040, 0.040, 0.022), WOOD_D, bevel=0.006, exponent=4, count=12)
    # Caja: tres tablas con dos ranuras, borde de arriba y hueco con fondo de brasa.
    zs = [(0.034, 0.012, WOOD_D), (0.046, 0.0, WOOD), (0.160, 0.0, WOOD_D), (0.166, 0.005, WOOD_D), (0.174, 0.005, WOOD_D),
          (0.180, 0.0, WOOD), (0.280, 0.0, WOOD_D), (0.286, 0.005, WOOD_D), (0.294, 0.005, WOOD_D), (0.300, 0.0, WOOD),
          (0.400, 0.0, WOOD)]
    rings = [ring_at((0, 0, z), hx, hy, 28, 10.0, inset) for z, inset, _r in zs]
    regs = [WOOD_D if (zs[i][1] or zs[i + 1][1]) else WOOD for i in range(len(zs) - 1)]
    outer = loft(b, rings, regs, cap_bottom=WOOD_D)
    inner_top = [b.vert(q) for q in ring_at((0, 0, 0.400), hx, hy, 28, 10.0, 0.035)]
    inner_bot = [b.vert(q) for q in ring_at((0, 0, 0.100), hx, hy, 28, 10.0, 0.035)]
    top = outer[-1]
    for j in range(28):
        j2 = (j + 1) % 28
        b.face((top[j], top[j2], inner_top[j2], inner_top[j]), WOOD_D).smooth = False
        b.face((inner_top[j], inner_top[j2], inner_bot[j2], inner_bot[j]), DARK).smooth = True
    b.face(inner_bot, EMBER).smooth = False
    # Flejes de hierro delante y detrás, esquineras de latón y cerradura.
    for sx in (1, -1):
        for sy in (1, -1):
            block(b, (0.24 * sx, (hy + 0.004) * sy, 0.215), (0.028, 0.008, 0.178), IRON, bevel=0.004, exponent=6, count=12)
            block(b, ((hx - 0.006) * sx, (hy - 0.006) * sy, 0.215), (0.022, 0.022, 0.182), BRASS, bevel=0.005, exponent=4, count=12)
    block(b, (0.0, -hy - 0.006, 0.330), (0.055, 0.008, 0.048), BRASS, bevel=0.005, exponent=6, count=16)
    block(b, (0.0, -hy - 0.014, 0.326), (0.008, 0.003, 0.016), DARK, bevel=0.002, exponent=4, count=8)
    closed_normals(b)
    return b.to_object("SM_Chest", smooth=False)


def _lid_profile(y_half, z0, z1, rise, scale=1.0, cz=0.43):
    pts = [(-y_half, z0), (-y_half, z1)]
    for k in range(1, 12):
        t = math.pi * (1 - k / 12)
        pts.append((y_half * math.cos(t), z1 + rise * math.sin(t)))
    pts += [(y_half, z1), (y_half, z0)]
    return [(y * scale, cz + (z - cz) * scale) for y, z in pts]


def chest_lid():
    b = c.Builder()
    hx, hy = 0.400, 0.262

    def slab(x0, x1, prof, region):
        rings = []
        for x, inset in ((x0, 0.010), (x0 + 0.010, 0.0), (x1 - 0.010, 0.0), (x1, 0.010)):
            k = 1.0 - inset / hy
            rings.append([Vector((x, y * k, 0.43 + (z - 0.43) * k)) for y, z in prof])
        loft(b, rings, region, smooth=True, cap_bottom=region, cap_top=region)

    slab(-hx, hx, _lid_profile(hy, 0.400, 0.445, 0.140), WOOD)
    for sx in (1, -1):
        slab(0.24 * sx - 0.028, 0.24 * sx + 0.028, _lid_profile(hy, 0.400, 0.445, 0.140, scale=1.035), IRON)
    block(b, (0.0, -hy - 0.010, 0.398), (0.030, 0.008, 0.045), BRASS, bevel=0.004, exponent=6, count=12)
    closed_normals(b)
    # Interior de la tapa: las caras de madera que miran hacia abajo, en oscuro.
    b.bm.normal_update()
    for f in b.bm.faces:
        if f[b.region] == WOOD and f.normal.z < -0.9:
            f[b.region] = DARK
    for v in b.bm.verts:
        v.co -= HINGE
    return b.to_object("SM_ChestLid", smooth=False)


def beacon():
    b = c.Builder()
    oct_phase = math.pi / 8
    block(b, (0, 0, 0.05), (0.44, 0.44, 0.05), STONE_D, bevel=0.012, exponent=2.0, count=8, smooth=False, phase=oct_phase)
    block(b, (0, 0, 0.14), (0.34, 0.34, 0.04), STONE, bevel=0.010, exponent=2.0, count=8, smooth=False, phase=oct_phase)
    prof = [(0.180, 0.200, 0), (0.530, 0.188, 0), (0.535, 0.180, 1), (0.565, 0.180, 1), (0.570, 0.187, 0), (0.930, 0.173, 0),
            (0.935, 0.165, 1), (0.965, 0.165, 1), (0.970, 0.172, 0), (1.220, 0.155, 0)]
    rings = [ring_at((0, 0, z), r, r, 8, 2.0, 0.0, oct_phase) for z, r, _g in prof]
    regs = [STONE_D if (prof[i][2] and prof[i + 1][2]) else STONE for i in range(len(prof) - 1)]
    loft(b, rings, regs, smooth=False)
    block(b, (0, 0, 1.26), (0.215, 0.215, 0.04), STONE_D, bevel=0.012, exponent=2.0, count=8, smooth=False, phase=oct_phase)
    # Cuenco de latón con el fondo de brasa.
    outer = [ring_at((0, 0, z), r, r, 16, 2.0) for z, r in ((1.300, 0.130), (1.345, 0.158), (1.380, 0.170))]
    vo = loft(b, outer, BRASS, cap_bottom=BRASS)
    vi = [[b.vert(q) for q in ring_at((0, 0, z), r, r, 16, 2.0)] for z, r in ((1.380, 0.150), (1.340, 0.085))]
    for j in range(16):
        j2 = (j + 1) % 16
        b.face((vo[-1][j], vo[-1][j2], vi[0][j2], vi[0][j]), BRASS).smooth = False
        b.face((vi[0][j], vi[0][j2], vi[1][j2], vi[1][j]), BRASS).smooth = True
    b.face(vi[1], EMBER).smooth = False
    # Cristal de brasa y costillas que se cierran en el remate.
    bipyramid(b, LIGHT, 0.075, 0.17, 0.13, 6, phase=math.pi / 6)
    for k in range(4):
        a = math.pi / 4 + k * math.pi / 2
        d = Vector((math.cos(a), math.sin(a), 0.0))
        pts = [d * 0.160 + Vector((0, 0, 1.375)), d * 0.195 + Vector((0, 0, 1.460)), d * 0.190 + Vector((0, 0, 1.560)),
               d * 0.140 + Vector((0, 0, 1.660)), d * 0.060 + Vector((0, 0, 1.725)), d * 0.010 + Vector((0, 0, 1.745))]
        tube(b, pts, [0.011, 0.011, 0.010, 0.009, 0.008, 0.008], BRASS, sides=6)
    torus(b, (0, 0, 1.745), 0.022, 0.008, BRASS, segs=12, sides=6)
    bipyramid(b, (0, 0, 1.775), 0.018, 0.055, 0.020, 4, regions=(BRASS, BRASS), phase=math.pi / 4)
    closed_normals(b)
    # Tres rombos de brasa delante del pilar.
    for z in (0.70, 0.80, 0.90):
        r = cg.lerp(0.188, 0.173, (z - 0.57) / 0.36)
        inlay(b, (0.0, -r * math.cos(math.pi / 8) - 0.002, z), "-y", 0.022, 0.034)
    return b.to_object("SM_Beacon", smooth=False)


def spark():
    b = c.Builder()
    bipyramid(b, (0, 0, 0), 0.040, 0.075, 0.065, 8)
    bipyramid(b, (0.062, 0.0, 0.030), 0.011, 0.022, 0.018, 5, regions=(EMBER, CORE))
    bipyramid(b, (-0.050, 0.022, -0.036), 0.009, 0.018, 0.015, 5, regions=(EMBER, CORE))
    closed_normals(b)
    return b.to_object("SM_Spark", smooth=False)


def key():
    b = c.Builder()
    side = (Vector((0, 1, 0)), Vector((0, 0, 1)), Vector((1, 0, 0)))  # anillo en el plano YZ
    torus(b, (0, 0.065, 0), 0.030, 0.008, BRASS, segs=20, sides=6, frame=side)
    bipyramid(b, (0, 0.065, 0), 0.016, 0.009, 0.009, 6, regions=(CORE, EMBER), frame=side)
    tube(b, [(0, 0.038, 0), (0, -0.100, 0)], 0.0075, BRASS, sides=8)
    torus(b, (0, 0.030, 0), 0.010, 0.004, BRASS, segs=10, sides=5, frame=(Vector((1, 0, 0)), Vector((0, 0, 1)), Vector((0, 1, 0))))
    block(b, (0, -0.086, -0.017), (0.0045, 0.013, 0.013), BRASS, bevel=0.002, exponent=4, count=8)
    block(b, (0, -0.058, -0.013), (0.0045, 0.008, 0.009), BRASS, bevel=0.002, exponent=4, count=8)
    closed_normals(b)
    return b.to_object("SM_Key", smooth=False)


def switch():
    b = c.Builder()
    block(b, (0, 0, 0.05), (0.20, 0.20, 0.05), STONE_D, bevel=0.012, exponent=6, count=24)
    prof = [(0.100, 0.130, 0), (0.690, 0.104, 0), (0.695, 0.098, 1), (0.715, 0.098, 1), (0.720, 0.103, 0), (0.780, 0.100, 0)]
    rings = [ring_at((0, 0, z), r, r, 24, 5.0) for z, r, _g in prof]
    regs = [STONE_D if (prof[i][2] and prof[i + 1][2]) else STONE for i in range(len(prof) - 1)]
    loft(b, rings, regs)
    block(b, (0, 0, 0.81), (0.15, 0.15, 0.03), STONE_D, bevel=0.010, exponent=6, count=24)
    torus(b, (0, 0, 0.855), 0.080, 0.012, BRASS, segs=20, sides=6)
    bipyramid(b, (0, 0, 0.935), 0.070, 0.085, 0.080, 4, phase=0.0)
    closed_normals(b)
    inlay(b, (0.0, -cg.lerp(0.130, 0.104, (0.45 - 0.10) / 0.59) - 0.002, 0.45), "-y", 0.028, 0.044)
    return b.to_object("SM_Switch", smooth=False)


def pressure_plate():
    b = c.Builder()
    h = 0.50
    outer = loft(b, [ring_at((0, 0, z), h, h, 32, 10.0, inset) for z, inset in ((0.0, 0.0), (0.050, 0.0), (0.060, 0.010))],
                 STONE_D, cap_bottom=STONE_D)
    vi = [[b.vert(q) for q in ring_at((0, 0, z), h, h, 32, 10.0, 0.085)] for z in (0.060, 0.030)]
    for j in range(32):
        j2 = (j + 1) % 32
        b.face((outer[-1][j], outer[-1][j2], vi[0][j2], vi[0][j]), STONE_D).smooth = False
        b.face((vi[0][j], vi[0][j2], vi[1][j2], vi[1][j]), DARK).smooth = True
    b.face(vi[1], DARK).smooth = False
    block(b, (0, 0, 0.0525), (0.400, 0.400, 0.0225), STONE, bevel=0.010, exponent=10.0, count=32)
    closed_normals(b)
    top = 0.0755
    inlay(b, (0, 0, top), "+z", 0.060, 0.060)
    for k in range(4):
        a = k * math.pi / 2
        inlay(b, (0.20 * math.cos(a), 0.20 * math.sin(a), top), "+z", 0.030, 0.030)
    # Marco de brasa: cuatro tiras planas.
    r0, r1 = 0.300, 0.318
    corners = [(r0, r0), (-r0, r0), (-r0, -r0), (r0, -r0)]
    outer_c = [(r1, r1), (-r1, r1), (-r1, -r1), (r1, -r1)]
    for k in range(4):
        k2 = (k + 1) % 4
        quad = [outer_c[k], outer_c[k2], corners[k2], corners[k]]
        f = b.face([b.vert((x, y, top)) for x, y in quad], EMBER)
        f.smooth = False
        f.normal_update()
        if f.normal.z < 0:
            f.normal_flip()
    return b.to_object("SM_PressurePlate", smooth=False)


BUILDERS = {"SM_Chest": chest, "SM_ChestLid": chest_lid, "SM_Beacon": beacon, "SM_Spark": spark, "SM_Key": key,
            "SM_Switch": switch, "SM_PressurePlate": pressure_plate}


# ---------------------------------------------------------------------------
# Acabado, exportación y comprobaciones
# ---------------------------------------------------------------------------

def materials_for(name):
    return ("Glow",) if name == "SM_Spark" else ("Body", "Glow")


def finish(obj):
    """Ranuras, oclusión en G (no en lo que brilla), espacio de exportación, UV y color de vértice."""
    names = materials_for(obj.name)
    obj.data.materials.clear()
    for n in names:
        obj.data.materials.append(bpy.data.materials.get(n) or bpy.data.materials.new(n))
    regions = c.face_values(obj, c.REGION_ATTRIBUTE)
    for poly in obj.data.polygons:
        poly.material_index = names.index("Glow") if regions[poly.index] in GLOW else 0
    shade = alba._occlusion(obj, reach=0.06, strength=0.5)
    c.transform_to_export(obj)
    for k in range(len(names)):
        c.unwrap_faces(obj, material_index=k)
    col = c.write_region_colors(obj)
    me = obj.data
    vals = [0.0] * (len(me.loops) * 4)
    col.data.foreach_get("color_srgb", vals)
    for poly in me.polygons:
        if regions[poly.index] in GLOW:
            continue
        for li in poly.loop_indices:
            vi = me.loops[li].vertex_index
            vals[li * 4 + 1] = round(min(max(vals[li * 4 + 1] * shade[vi], 0.0), 1.0) * 255) / 255
    col.data.foreach_set("color_srgb", vals)
    for m in obj.data.materials:
        nt = m.node_tree
        nt.nodes.clear()
        out = nt.nodes.new("ShaderNodeOutputMaterial")
        bsdf = nt.nodes.new("ShaderNodeBsdfDiffuse")
        attr = nt.nodes.new("ShaderNodeAttribute")
        attr.attribute_name = c.COLOR_ATTRIBUTE
        nt.links.new(attr.outputs["Color"], bsdf.inputs["Color"])
        nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    return obj


def export_one(obj, path):
    """Exporta una malla con su objeto en el origen (el origen de la malla es el pivote en Unreal)."""
    loc = obj.location.copy()
    obj.location = (0, 0, 0)
    c.export_fbx(path, [obj])
    obj.location = loc


def palette():
    pal = ["#808080"] * 13
    for k, (_n, hx) in REGIONS.items():
        pal[k] = hx
    return pal


def previews(out_dir, objs):
    pal = palette()
    for obj in objs.values():
        pv.write_preview_colors(obj, pal)
        for m in obj.data.materials:
            if m.name.startswith("Glow"):
                pv.toon_vertex_material(m, emission=1.6)
            elif not m.name.startswith(pv.OUTLINE_MATERIAL):
                pv.toon_vertex_material(m)
        pv.add_outline(obj, 0.25 if obj.name not in ("SM_Spark", "SM_Key") else 0.08)
    hinge = c.to_export(HINGE)
    layout = {"SM_Chest": (0, -170, 0), "SM_ChestLid": (hinge.x, -170 + hinge.y, hinge.z), "SM_Beacon": (0, 0, 0),
              "SM_Switch": (0, 120, 0), "SM_PressurePlate": (0, 250, 0), "SM_Spark": (60, -60, 40), "SM_Key": (60, 60, 40)}
    for n, loc in layout.items():
        objs[n].location = loc
    paths = [pv.shoot(os.path.join(out_dir, "props-lineup.png"), 20, (0, 40, 70), 950, size=(1400, 800), elevation_deg=12, lens=50)]
    hide = lambda keep: [setattr(o, "hide_render", o.name not in keep) for o in objs.values()]
    hide({"SM_Chest", "SM_ChestLid"})
    paths.append(pv.shoot(os.path.join(out_dir, "chest-closed.png"), 30, (0, -170, 35), 260, size=(900, 700), elevation_deg=22))
    objs["SM_ChestLid"].rotation_euler = (0.0, math.radians(-105), 0.0)
    paths.append(pv.shoot(os.path.join(out_dir, "chest-open.png"), 30, (0, -170, 40), 280, size=(900, 700), elevation_deg=35))
    objs["SM_ChestLid"].rotation_euler = (0.0, 0.0, 0.0)
    hide({"SM_Beacon"})
    paths.append(pv.shoot(os.path.join(out_dir, "beacon-front.png"), 0, (0, 0, 92), 520, size=(720, 1000)))
    paths.append(pv.shoot(os.path.join(out_dir, "beacon-top.png"), 35, (0, 0, 150), 170, size=(800, 800), elevation_deg=20))
    hide({"SM_Switch", "SM_PressurePlate"})
    paths.append(pv.shoot(os.path.join(out_dir, "switch-plate.png"), 30, (0, 185, 40), 420, size=(1100, 800), elevation_deg=28))
    hide({"SM_Spark", "SM_Key"})
    paths.append(pv.shoot(os.path.join(out_dir, "spark-key.png"), 25, (60, 0, 40), 190, size=(1000, 700), elevation_deg=15))
    hide(set(objs))
    return paths


def verify_prop(bld, name, path):
    bld.import_fbx(path)
    meshes = [o for o in bpy.data.objects if o.type == "MESH"]
    arms = [o for o in bpy.data.objects if o.type == "ARMATURE"]
    errors = []
    tris = sum(sum(len(p.vertices) - 2 for p in m.data.polygons) for m in meshes)
    mats = sorted({ms.material.name.split(".")[0] for m in meshes for ms in m.material_slots if ms.material})
    if mats != sorted(materials_for(name)):
        errors.append(f"{name}: materiales {mats}")
    if tris > BUDGET["triangles"]:
        errors.append(f"{name}: {tris} triángulos > {BUDGET['triangles']}")
    if arms:
        errors.append(f"{name}: no debe tener esqueleto")
    bad = wrong_slot = 0
    for m in meshes:
        attr = m.data.color_attributes[0] if m.data.color_attributes else None
        if attr is None:
            errors.append(f"{name}: sin color de vértice")
            continue
        vals = [0.0] * (len(attr.data) * 4)
        attr.data.foreach_get("color_srgb", vals)
        for poly in m.data.polygons:
            raw = vals[poly.loop_indices[0] * 4] * 255.0
            idx = round(raw / 16.0)
            if abs(raw - idx * 16) > 0.51 or idx not in REGIONS:
                bad += 1
                continue
            slot = m.material_slots[poly.material_index].material.name.split(".")[0]
            if (slot == "Glow") != (idx in GLOW):
                wrong_slot += 1
    if bad:
        errors.append(f"{name}: {bad} caras con región no válida")
    if wrong_slot:
        errors.append(f"{name}: {wrong_slot} caras en la ranura equivocada")
    co = [m.matrix_world @ v.co for m in meshes for v in m.data.vertices]
    lo = Vector((min(p.x for p in co), min(p.y for p in co), min(p.z for p in co)))
    hi = Vector((max(p.x for p in co), max(p.y for p in co), max(p.z for p in co)))
    if name in GROUNDED and abs(lo.z) > 0.6:
        errors.append(f"{name}: la base está a {lo.z:.1f} cm del suelo")
    if name in ("SM_Spark", "SM_Key") and ((lo + hi) / 2).length > 3.0:
        errors.append(f"{name}: el origen no está en el centro")
    if name == "SM_ChestLid" and (abs(lo.x) > 1.5 or not -6.0 <= lo.z <= 0.6):  # el cierre cuelga bajo la bisagra
        errors.append(f"{name}: el origen no está en la bisagra")
    return {"triangles": tris, "materials": mats, "bones": 0,
            "size_cm": [round(hi.x - lo.x, 1), round(hi.y - lo.y, 1), round(hi.z - lo.z, 1)],
            "min_cm": [round(lo.x, 1), round(lo.y, 1), round(lo.z, 1)]}, errors


def run(args, spec, repo, out_root, report, bld):
    blend = os.path.join(out_root, spec["blend"])
    export_dir = os.path.join(out_root, "Art", "export")
    if args.mode == "generate":
        c.reset_scene()
        objs = {n: finish(BUILDERS[n]()) for n in PROPS}
        c.save_blend(blend)
    else:
        if not os.path.isfile(blend):
            raise RuntimeError(f"No existe {blend}")
        bpy.ops.wm.open_mainfile(filepath=blend)
        objs = {n: bpy.data.objects[n] for n in PROPS}
    if args.mode != "previews":
        for n, o in objs.items():
            export_one(o, os.path.join(export_dir, f"{n}.fbx"))
    report["light_cm"] = [round(x, 1) for x in c.to_export(LIGHT)]
    report["chest_hinge_cm"] = [round(x, 1) for x in c.to_export(HINGE)]
    if args.previews:
        report["previews"] = previews(os.path.abspath(args.previews), objs)
    errors = []
    if args.mode != "previews":
        report["props"] = {}
        for n in PROPS:
            info, errs = verify_prop(bld, n, os.path.join(export_dir, f"{n}.fbx"))
            report["props"][n] = info
            errors += errs
    report["errors"] = errors
    report["ok"] = not errors
