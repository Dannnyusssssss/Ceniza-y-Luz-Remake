"""Más árboles, con el mismo sistema que SM_TreeA (nature.py): mismas hojas en los cuatro LOD.

- SM_TreeB: árbol alto y esbelto de bosque. Tronco recto, pelado hasta la mitad, y copa estrecha por pisos que suben en espiral.
- SM_TreeC: árbol viejo, ancho y retorcido. Tronco grueso y torcido con estrías que giran, raíces grandes y copa plana y muy
  abierta, en almohadones separados sobre ramas que serpentean.
"""

import math

import numpy as np

import nature as nat
import scenery_kit as sk
from nature import Species, smooth

BUDGET = {"SM_TreeB": nat.TREE_BUDGET, "SM_TreeC": nat.TREE_BUDGET}

# ---------------------------------------------------------------------------
# B: alto y esbelto
# ---------------------------------------------------------------------------

B_MASSES = [((6, 4, 1050), (74, 72, 92), 6), ((-34, 34, 948), (104, 100, 74), 6), ((46, -40, 862), (118, 112, 74), 7), ((-66, -34, 776), (120, 116, 70), 7),
            ((56, 78, 722), (118, 114, 68), 7), ((30, -116, 668), (116, 110, 64), 6), ((-104, 62, 612), (112, 108, 62), 6), ((112, 16, 560), (108, 104, 58), 6),
            ((-46, -122, 520), (104, 100, 56), 6), ((8, 128, 478), (98, 94, 52), 5)]


def b_path(z):
    t = z / 100.0
    return np.array([15.0 * math.sin(t * 0.52), 17.0 * math.sin(t * 0.44 + 0.5) - 8.2, z])


def b_profile(a, z):
    r = 27.0 - 7.0 * smooth(10, 260, z) - 15.5 * smooth(300, 1040, z)
    flute = math.cos(4 * a - z * 0.006 + 0.5 * math.sin(a))
    r *= 1.0 + 0.055 * flute * (1.0 - smooth(260, 520, z))
    lobe = max(0.0, 0.5 + 0.5 * flute) ** 1.5
    return r + math.exp(-max(z, -6.0) / 26.0) * (6.0 + 10.0 * lobe)


TREE_B = Species(
    "SM_TreeB", 6507, B_MASSES,
    [(1, 860, 8.0), (2, 765, 9.0), (3, 680, 10.0), (4, 625, 10.0), (5, 560, 11.0), (6, 505, 11.0), (7, 455, 11.0), (8, 410, 11.0), (9, 372, 10.0)],
    [], [], [(0.4, 78, 11.0), (1.9, 88, 12.0), (3.4, 74, 11.0), (4.9, 86, 12.0)], b_path, b_profile,
    ((-14, -2, 10, 24, 46, 90, 150, 220, 300, 380, 460, 550, 640, 740, 840, 940, 1040), (-14, 4, 24, 80, 200, 340, 480, 640, 800, 940, 1040),
     (-14, 16, 90, 300, 520, 780, 1040), (-14, 14, 120, 450, 780, 1040)),
    (0.0, 0.0, 740.0), (235.0, 235.0, 400.0), guide=430.0, sway=(420.0, 620.0, 380.0, 560.0), dark=(380.0, 620.0), low=560.0, high=(930.0, 1060.0),
    root_z=(58.0, 24.0), root_r=0.8, tip_depth=22.0, height=(1080.0, 1220.0))

# ---------------------------------------------------------------------------
# C: viejo, ancho y retorcido
# ---------------------------------------------------------------------------

C_MASSES = [((86, 28, 556), (172, 168, 98), 9), ((-150, 128, 500), (164, 156, 86), 8), ((264, 118, 470), (150, 146, 80), 8), ((66, 296, 452), (158, 150, 80), 8),
            ((20, -236, 486), (166, 158, 86), 8), ((-352, -22, 398), (140, 134, 68), 7), ((424, -60, 372), (128, 124, 62), 6),
            ((236, -330, 396), (134, 128, 66), 7), ((-206, -300, 384), (126, 122, 62), 6), ((-250, 366, 402), (122, 118, 60), 6)]


def c_path(z):
    """Se tuerce a un lado, vuelve y acaba lejos de donde nació."""
    z0 = max(z, 0.0)
    t = z0 * z0 / (z0 + 40.0) / 100.0        # nace a plomo: la base asienta por igual
    return np.array([-34.0 * math.sin(t * 1.25) + 16.0 * t + 3.0 * math.sin(t * 3.1), 30.0 * math.sin(t * 1.55 + 0.3) - 8.9 + 2.5 * t, z])


def c_profile(a, z):
    r = 58.0 - 12.0 * smooth(20, 150, z) - 34.0 * smooth(170, 500, z)
    flute = math.cos(5 * a - z * 0.024 + 0.7 * math.sin(a))
    r *= 1.0 + 0.13 * flute * (1.0 - smooth(230, 380, z))
    for at, high, size in ((0.9, 118, 9.0), (3.6, 172, 8.0), (5.2, 74, 7.0)):  # nudos
        turn = (a - at + math.pi) % (2 * math.pi) - math.pi
        r += size * math.exp(-(turn / 0.42) ** 2 - ((z - high) / 20.0) ** 2)
    lobe = max(0.0, 0.5 + 0.5 * flute) ** 1.4
    return r + math.exp(-max(z, -6.0) / 34.0) * (14.0 + 22.0 * lobe)


TREE_C = Species(
    "SM_TreeC", 6607, C_MASSES,
    [(1, 208, 25.0), (2, 250, 22.0), (3, 262, 20.0), (4, 226, 24.0), (5, 168, 22.0), (6, 214, 19.0)],
    [(3, 0.52, 7, (0, 0, 4), 12.0), (3, 0.42, 8, (0, 0, 4), 12.0), (0, 0.50, 9, (0, 0, 4), 12.0)],
    [(1, 0.62, 0, (60, 40, 0), 7.0), (0, 0.60, 5, (40, 40, 0), 7.0)],
    [(0.15, 168, 24.0), (1.15, 132, 20.0), (2.1, 158, 23.0), (3.2, 176, 25.0), (4.25, 138, 20.0), (5.3, 164, 23.0)], c_path, c_profile,
    ((-16, -4, 6, 18, 34, 56, 84, 115, 150, 188, 228, 272, 320, 372, 440, 535), (-16, 0, 16, 40, 84, 135, 190, 255, 330, 420, 535),
     (-16, 10, 46, 115, 200, 330, 535), (-16, 12, 70, 190, 340, 535)),
    (30.0, 0.0, 400.0), (560.0, 500.0, 260.0), guide=240.0, sway=(280.0, 560.0, 220.0, 360.0), dark=(200.0, 380.0), low=405.0, high=(500.0, 600.0),
    root_z=(66.0, 30.0), root_r=1.7, tip_depth=26.0, wiggle=30.0, height=(580.0, 700.0))

SPECIES = {"SM_TreeB": TREE_B, "SM_TreeC": TREE_C}
BUILDERS = {n: (lambda lod, s=s: nat.tree(lod, s)) for n, s in SPECIES.items()}


def steps(name, meters):
    """Cada salto de LOD visto a la distancia a la que ocurre: el mismo árbol, un LOD al lado del siguiente."""
    out = []
    for i, m in enumerate(meters):
        a, b = (name + (f"_LOD{j}" if j else "") for j in (i, i + 1))
        out.append((f"{name[3:].lower()}_salto{i + 1}", a, b, m * 100.0))
    return out


def previews(out_dir, objs):
    """Retrato de cada árbol, los tres juntos y los saltos de LOD a su distancia, con la cámara del juego (60 grados)."""
    import os

    import bpy
    import scenery_preview as sp

    for o in objs.values():
        sp.paint(o, True)
        o.hide_render = True
    nat.SUN = sp.SUN
    near = sp.vp.neighbours(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "source", "nature.blend"))
    if "SM_TreeA" in near:
        sp.paint(near["SM_TreeA"], True)
    sp.materials()
    sp.vp.ground()
    paths = []

    def shot(name, items, eyes, target, lens, size, figure=None):
        before = set(bpy.data.objects)
        for obj, loc, yaw in items:
            nat._instance(obj, loc, yaw)
        if figure:
            nat._figure(figure)
        cells = [nat._photo(os.path.join(out_dir, f"_{name}{i}.png"), eye, target, lens, size=size) for i, eye in enumerate(eyes)]
        paths.append(sp.join(cells, os.path.join(out_dir, name + ".png")))
        for o in set(bpy.data.objects) - before:
            if o.name.startswith(("pv_inst", "Sphere")):
                bpy.data.objects.remove(o)

    for name in SPECIES:
        high = 520 if name.endswith("B") else 300
        shot("arbol_" + name[-1].lower(), [(objs[name], (0, 0, 0), 0.0)], [(-1500, 500, 210), (900, 1300, 240), (-420, -330, 170)], (0, 0, high), 26, (760, 760),
             (-150, 210, 0))
    if "SM_TreeA" in near:
        shot("arboles_abc", [(near["SM_TreeA"], (0, -1000, 0), 0.4), (objs["SM_TreeB"], (0, 0, 0), 0.0), (objs["SM_TreeC"], (0, 1000, 0), 0.0)],
             [(-3000, 0, 230)], (0, 0, 470), 30, (1800, 800), (-200, -350, 0))
    for name in SPECIES:
        for label, a, b, dist in steps(name, (14, 26, 42)):
            for tag, obj in (("a", a), ("b", b)):
                shot(f"{label}{tag}", [(objs[obj], (0, 0, 0), 0.0)], [(-dist, 0, 230)], (0, 0, 420), 31, (960, 540))
    return paths


def run(args, spec, repo, out_root, report, bld):
    """Como scenery_kit.run, con las comprobaciones y las vistas propias de los árboles."""
    kits = {}

    def build(name):
        def make(lod):
            mesh = BUILDERS[name](lod)
            mesh.free = True

            def finish(_name):                                 # como el FBX: el .blend también comprime mejor
                mesh.co = list(np.round(np.array(mesh.co) * 64) / 64)
                mesh.uv = list(np.round(np.array(mesh.uv) * 1024) / 1024)
                return mesh

            mesh.finish = finish
            kits[name, lod] = mesh
            return mesh
        return make

    nat.SLOTS.update({sk.vil.lod_name(n, i): ("Bark", "Leaves") for n in BUDGET for i in range(len(nat.TREE_BUDGET))})
    sinks = {"SM_TreeB": (-24.0, -8.0), "SM_TreeC": (-34.0, -8.0)}
    sk.run(args, spec, repo, out_root, report, bld, BUDGET, {n: build(n) for n in BUDGET}, previews, sinks)
    report["attachment"] = {}
    for (name, lod), mesh in kits.items():
        label = sk.vil.lod_name(name, lod)
        nat.SP = SPECIES[name]
        report["attachment"][label], errs = nat.check_tree(label, mesh)
        report["errors"] += errs
    for name, s in SPECIES.items():
        info = report.get("props", {}).get(name)
        if info and not s.height[0] <= info["max_cm"][2] <= s.height[1]:
            report["errors"].append(f"{name}: alto {info['max_cm'][2]} cm")
    report["ok"] = not report["errors"]
