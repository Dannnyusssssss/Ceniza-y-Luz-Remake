"""Vistas previas del pueblo: luz cálida lateral, tres bandas y sombra tintada (nada de esto se exporta).

El color de cada ranura es orientativo: los materiales de verdad se hacen en Unreal con el mismo contrato de color de vértice.
La escena usa las posiciones de Lumbre con el eje Y cambiado de signo, como hace el importador de Unreal.
"""

import math
import os

import bpy
import numpy as np

import common as c
import nature as nat

RAMPS = {"Stone": ("#8c8377", "#b7a88f", "#d0bf9f"), "Wood": ("#96612f", "#b57a3f", "#cf9a58"),
         "WoodDark": ("#55342a", "#654034", "#7a5040"),
         "Plaster": ("#e8d6b2", "#e8d6b2", "#e8d6b2"), "Roof": ("#9c4034", "#b9523e", "#d2714f"),
         "Metal": ("#6d6157", "#8d7f6a", "#b49c6d"),
         "Cloth": ("#efe2c4", "#efe2c4", "#b7443a"), "Leaves": ("#5f8a3c", "#7d9f40", "#a9b04a")}
GLASS = ("#d9483f", "#e8932e", "#49a35a", "#3f8fc4", "#8a59b8")
PETALS = ("#f4ead6", "#ef8f7a", "#c9578f")
SUN = nat.unit(np.array([-0.50, 0.62, 0.60]))  # como en Lumbre: da en la fachada de la casa y, de lado, en el puesto
SLOTS = ("Stone", "Wood", "WoodDark", "Plaster", "Roof", "Metal", "Cloth", "Glow", "Glass", "Leaves", "Petals")


def ramp(colors, t):
    low, mid, high = (np.array(c.hex_to_linear(h)) for h in colors)
    t = np.asarray(t)[:, None]
    return np.where(t < 0.5, low + (mid - low) * t * 2, mid + (high - mid) * (t * 2 - 1))


def paint(obj):
    """Color final por esquina y normal propia, como atributos de vista previa."""
    me = obj.data
    data = nat.arrays(obj)
    r, g, b = data["col"][:, 0], data["col"][:, 1], data["col"][:, 2]
    slots = [m.name.split(".")[0] for m in me.materials]
    slot_of = np.repeat([slots[p.material_index] for p in me.polygons], 3)
    out = np.ones((len(r), 4))
    shrub = obj.name.startswith("SM_ShrubA")
    for slot in set(slots):
        i = slot_of == slot
        if slot == "Glass":
            tint = np.array([c.hex_to_linear(h) for h in GLASS])[np.clip((r[i] * 5).astype(int), 0, 4)]
        elif slot == "Petals":
            tint = np.where(r[i][:, None] > 0.98, np.array(c.hex_to_linear("#eebb3a")), ramp(PETALS, r[i]))
        elif slot == "Glow":
            tint = np.tile(np.array(c.hex_to_linear("#ffc65a")) * 1.25, (i.sum(), 1))
        else:
            tint = ramp(RAMPS[slot], g[i] if shrub else r[i])
        if slot not in ("Leaves", "Petals", "Glow"):
            tint = tint * (1 + 0.45 * g[i][:, None])           # arista gastada: el mismo color, más claro
        out[i, :3] = tint * (0.12 + 0.88 * b[i][:, None])
    for name in ("Preview", "PreviewN"):
        old = me.attributes.get(name)
        if old:
            me.attributes.remove(old)
    me.attributes.new("Preview", "FLOAT_COLOR", "CORNER").data.foreach_set("color", out.ravel())
    me.attributes.new("PreviewN", "FLOAT_VECTOR", "CORNER").data.foreach_set("vector", data["no"].ravel())


def materials():
    for mat in bpy.data.materials:                             # también los que llegan de nature.blend con el nombre repetido
        slot = mat.name.split(".")[0]
        if slot not in SLOTS + ("Grass", "Bark", "Hills"):
            continue
        nat.banded(mat, lit=slot not in ("Glow", "Hills"))     # el cristal encendido y las colinas no reciben luz en el juego
        mat.use_backface_culling = slot not in ("Leaves", "Petals", "Grass")  # un lado al revés se vería como un agujero


def neighbours(repo_blend):
    """Hierba, árbol y colinas de nature.blend para la escena (si existe)."""
    if not os.path.isfile(repo_blend):
        return {}
    want = ["SM_GrassA", "SM_GrassB", "SM_TreeA", "SM_HillsA"]
    with bpy.data.libraries.load(repo_blend) as (src, dst):
        dst.objects = [n for n in want if n in src.objects]
    return {o.name.split(".")[0]: o for o in dst.objects if o}


def ground():
    me = bpy.data.meshes.new("pvGround")
    s = 9000
    me.from_pydata([(-s, -s, 0), (s, -s, 0), (s, s, 0), (-s, s, 0)], [], [(0, 1, 2, 3)])
    mat = bpy.data.materials.new("pvGround")
    nat.banded(mat, nat.GROUND)
    me.materials.append(mat)
    obj = bpy.data.objects.new("pvGround", me)
    bpy.context.scene.collection.objects.link(obj)


def previews(out_dir, objs, only=None):
    """Una lámina por pieza y la escena conjunta; `only` = lista de láminas."""
    nat.SUN = SUN
    for o in objs.values():
        paint(o)
        o.hide_render = True
    near = neighbours(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "source", "nature.blend"))
    for o in near.values():
        nat.preview_paint(o)
    materials()
    ground()
    paths = []
    put = nat._instance

    def shot(name, items, *a, **k):
        paths.append(nat._photo(os.path.join(out_dir, name + ".png"), *a, **k))

    def sheet(name, need, make):
        if (only and name.split("_")[0] not in only) or any(n not in objs for n in need):
            return
        before = set(bpy.data.objects)
        make()
        for o in set(bpy.data.objects) - before:
            if o.name.startswith(("pv_inst", "Sphere")):
                bpy.data.objects.remove(o)

    def wall():
        row = ["SM_WallA", "SM_WallB", "SM_WallB", "SM_WallA"]
        items = [put(objs[n], (-480 + 320 * i, 0, 0)) for i, n in enumerate(row)] + [put(objs["SM_WallEnd"], (-600, 0, 0)),
                                                                                     put(objs["SM_WallEnd"], (600, 0, 0))]
        nat._figure((-150, 190, 0))
        shot("wall_front", items, (250, 900, 200), (0, 0, 95), 24)
        shot("wall_close", items, (60, 330, 150), (-40, 0, 100), 24)
        shot("wall_back", items, (-500, -800, 220), (-150, 0, 95), 26)

    def lods(name, prefix, gap, eye, target, lens=30):
        names = [n for n in (prefix, prefix + "_LOD1", prefix + "_LOD2") if n in objs]
        items = [put(objs[n], (0, (i - (len(names) - 1) / 2) * gap, 0)) for i, n in enumerate(names)]
        shot(name, items, eye, target, lens, size=(1800, 800))

    def house():
        items = [put(objs["SM_HouseA"], (0, 0, 0))]
        nat._figure((-150, 480, 0))
        shot("house_front", items, (330, 1350, 230), (0, 0, 250), 26)
        shot("house_left", items, (-1050, 1000, 230), (0, 0, 250), 26)
        shot("house_right", items, (1050, 900, 330), (0, 0, 270), 26)
        shot("house_back", items, (900, -1150, 300), (0, 0, 260), 26)
        shot("house_door", items, (60, 760, 170), (-10, 200, 150), 22)

    def stall():
        items = [put(objs[n], (0, 0, 0)) for n in ("SM_Stall", "SM_StallGoods") if n in objs]
        nat._figure((-190, -330, 0))
        shot("stall_front", items, (-760, -200, 220), (0, 0, 165), 26)
        shot("stall_close", items, (-330, 130, 190), (0, -30, 145), 20)
        shot("stall_end", items, (-450, -620, 210), (0, 0, 165), 26)
        shot("stall_back", items, (650, 420, 220), (0, 0, 165), 26)

    def lantern():
        items = [put(objs["SM_Lantern"], (0, 0, 0))]
        nat._figure((40, 110, 0))
        shot("lantern", items, (-430, -180, 200), (0, 20, 160), 26, size=(1200, 1100))
        shot("lantern_head", items, (-150, -70, 215), (0, 0, 248), 26, size=(1200, 1100))

    def curbs():
        items = []
        for i in range(12):
            a = -0.6 + i * 0.1
            items.append(put(objs[("SM_CurbA", "SM_CurbB", "SM_CurbC")[(i * 2 + i // 3) % 3]],
                             (math.sin(a) * 380 - 40, 380 - math.cos(a) * 380, 0), a))
        shot("curbs", items, (-40, -170, 85), (-40, 10, 0), 24)

    def shrubs():
        items = [put(objs[n], (0, y, 0)) for n, y in (("SM_ShrubA", -60), ("SM_ShrubA_LOD1", 60)) if n in objs]
        shot("shrub", items, (-230, -60, 110), (0, 0, 28), 26)

    def blossoms():
        items = [put(objs[n], (0, y, 0)) for n, y in (("SM_FlowersA", -75), ("SM_FlowersB", -25), ("SM_FlowersA_LOD1", 25),
                                                      ("SM_FlowersB_LOD1", 75)) if n in objs]
        shot("flowers", items, (-150, 0, 75), (0, 0, 14), 26)

    def scene():
        rng = np.random.RandomState(3)
        P = lambda x, y, z=0.0: (x, -y, z)                     # coordenadas de Lumbre -> Blender
        put(objs["SM_HouseA"], P(1100, 2100))
        for n in ("SM_Stall", "SM_StallGoods"):
            put(objs[n], P(840, 1300))
        for i in range(8):
            put(objs["SM_WallA" if i % 3 else "SM_WallB"], P(2500, 400 + 320 * i), math.pi / 2)
        put(objs["SM_WallEnd"], P(2500, 280))
        put(objs["SM_Lantern"], P(330, 930))
        for i in range(34):                                    # bordillos del camino
            x = 150 + 36.5 * i
            y = 760 + 90 * math.sin(x / 260)
            slope = 90 / 260 * math.cos(x / 260)
            put(objs[("SM_CurbA", "SM_CurbB", "SM_CurbC")[rng.randint(3)]], P(x, y), -math.atan(slope))
        for x, y, s in ((1530, 1770, 1.1), (640, 1800, 1.0), (1600, 1850, 0.8), (2380, 1500, 1.2), (2370, 1120, 0.9), (420, 1080, 0.8),
                        (1120, 1150, 0.9)):
            put(objs["SM_ShrubA"], P(x, y), rng.uniform(0, 6), s)
        for x, y in ((300, 1050), (380, 880), (560, 960), (600, 900), (1000, 960), (1060, 1000), (1200, 940), (720, 930), (1500, 1100),
                     (1420, 1040), (860, 890)):
            put(objs["SM_FlowersA" if rng.rand() < 0.5 else "SM_FlowersB"], P(x, y), rng.uniform(0, 6), rng.uniform(0.9, 1.2))
        if near:
            for _ in range(260):
                x, y = rng.uniform(200, 2400), rng.uniform(850, 2300)
                if 660 < x < 1530 and 1000 < y < 2420:
                    continue
                put(near["SM_GrassA" if rng.rand() < 0.5 else "SM_GrassB"], P(x, y), rng.uniform(0, 6), rng.uniform(0.8, 1.1))
            for x, y, s in ((2050, 1500, 0.9), (2900, 2300, 1.0), (1900, 2800, 1.0), (300, 2500, 1.0)):
                put(near["SM_TreeA"], P(x, y), rng.uniform(0, 6), s)
            put(near["SM_HillsA"], (0, 0, 0), -math.pi * 0.36)
        nat._figure(P(520, 1010))
        shot("scene_game", None, P(120, 480, 240), P(900, 1500, 165), 19, size=(1920, 1080))
        shot("scene_low", None, P(330, 760, 150), P(900, 1500, 170), 19, size=(1920, 1080))
        shot("scene_plaza", None, P(-500, 200, 260), P(900, 1500, 200), 24, size=(1920, 1080))

    sheet("wall", ("SM_WallA", "SM_WallB", "SM_WallEnd"), wall)
    sheet("walllods", ("SM_WallB", "SM_WallB_LOD2"), lambda: lods("wall_lods", "SM_WallB", 300, (-900, -500, 420), (0, 0, 60)))
    sheet("house", ("SM_HouseA",), house)
    sheet("houselods", ("SM_HouseA", "SM_HouseA_LOD2"), lambda: lods("house_lods", "SM_HouseA", 1000, (2700, 1100, 700), (0, 0, 180)))
    sheet("stall", ("SM_Stall",), stall)
    sheet("stalllods", ("SM_Stall", "SM_Stall_LOD2"), lambda: lods("stall_lods", "SM_Stall", 620, (-1500, 0, 330), (0, 0, 150)))
    sheet("lantern", ("SM_Lantern",), lantern)
    sheet("curbs", ("SM_CurbA", "SM_CurbB", "SM_CurbC"), curbs)
    sheet("shrub", ("SM_ShrubA",), shrubs)
    sheet("flowers", ("SM_FlowersA", "SM_FlowersB"), blossoms)
    sheet("scene", tuple(n for n in ("SM_WallA", "SM_WallB", "SM_WallEnd", "SM_HouseA", "SM_Stall", "SM_StallGoods", "SM_Lantern",
                                     "SM_CurbA", "SM_CurbB", "SM_CurbC", "SM_ShrubA",
                                     "SM_FlowersA", "SM_FlowersB")), scene)
    return paths
