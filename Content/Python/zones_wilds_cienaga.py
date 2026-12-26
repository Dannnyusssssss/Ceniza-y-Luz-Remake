"""Dressing of the Swamp of Echoes (no side effects on import): deep water with its banks and reeds, trees that close the
edges, ruins, roots, grass, still banks of mist, shafts of light and the two ways out. Fixed seeds, instanced meshes.
"""
import random

import zones_swamp as swamp
import zones_village as village
from zones_common import ENV, MIST, SHAPES
from zones_wilds_scatter import Room, fireflies

# tag: (location, target)
CAMERAS = {
    "Cam_Torches": ((-1050, 280, 430), (-430, -1200, 60)),
    "Cam_TorchNorth": ((-1000, -220, 420), (-440, 1300, 70)),
    "Cam_Mural": ((-1020, 260, 260), (-1420, -520, 120)),
    "Cam_Blocks": ((-2300, -1150, 450), (-2550, -2350, 0)),
    "Cam_Shrine": ((-2150, 900, 420), (-2200, 2600, 450)),
    "Cam_North": ((900, -150, 360), (2300, 700, 80)),
    "Cam_CaveMouth": ((2350, -120, 310), (3650, 40, 200)),
    "Cam_Top": ((-200, 0, 7600), (0, 0, 0)),
}
TREES = ("SM_SwampTreeA", "SM_SwampTreeB")
NATURE = swamp.NATURE
FOREST = swamp.FOREST
SKIN = {"Stone": swamp.STONE}
# Banks of mist (x, y, radius, height, density), away from the torches, the shrine and the paths.
BANKS = ((-900, -2500, 750, 160, 1.4), (1300, 2400, 900, 200, 1.6), (1500, -1100, 650, 140, 1.2),
         (-3300, -900, 600, 130, 1.0), (-3300, 2300, 700, 160, 1.2), (3300, -1300, 650, 150, 1.2))
FIREFLIES = ((-2500, 300), (-1500, -500), (-500, 0), (1200, 500), (2400, -1700), (2200, 2000))


def waters(lv, batch, holes):
    """Each hole of the ground: dark bed, still water with its shore, reeds and lilies. The side that looks to the way is
    left low so that the torches in the water are seen from it."""
    rng = random.Random(11)
    for x0, x1, y0, y1 in holes:
        cx, cy, sx, sy = (x0 + x1) / 2.0, (y0 + y1) / 2.0, x1 - x0, y1 - y0
        bed = lv.mesh(SHAPES + "Plane", (cx, cy, -120.0), (sx / 100.0, sy / 100.0, 1.0), ENV + "MI_Swamp_Mud",
                      kind="Scenery", collide=False, shadow=False)
        bed.static_mesh_component.set_editor_property("affect_distance_field_lighting", False)
        swamp.pond(batch, (x0, x1, y0, y1))
        way = y1 if cy < 0 else y0  # the edge next to the main path
        far = y0 if cy < 0 else y1
        inward = 1.0 if cy < 0 else -1.0
        reeds = [(x0 + 70.0 + rng.uniform(-10, 30), rng.uniform(y0 + 80, y1 - 80), rng.uniform(0.8, 1.1)) for _ in range(6)]
        reeds += [(x1 - 70.0 - rng.uniform(-10, 30), rng.uniform(y0 + 80, y1 - 80), rng.uniform(0.8, 1.1)) for _ in range(6)]
        reeds += [(rng.uniform(x0 + 80, x1 - 80), far + inward * rng.uniform(50, 90), rng.uniform(0.9, 1.2)) for _ in range(6)]
        reeds += [(x0 + 90.0, way - inward * 70.0, 0.7), (x1 - 90.0, way - inward * 70.0, 0.7)]
        lilies = [(rng.uniform(x0 + 130, x1 - 130), rng.uniform(y0 + 130, y1 - 130)) for _ in range(16)]
        swamp.plants(batch, rng, (x0, x1, y0, y1), reeds, lilies)


def borders(lv, batch):
    """Trees beyond the playable rectangle in three rows (no collision), denser near the edge, with roots and rocks."""
    rng = random.Random(lv.zone["scatter"]["seed"] + 1)
    hx, hy = lv.zone["halfX"], lv.zone["halfY"]

    def ring(count, near, far, scale, shadow):
        perimeter = 4.0 * (hx + hy)
        for i in range(count):
            d = perimeter * (i + rng.uniform(-0.3, 0.3)) / count % perimeter
            out = rng.uniform(near, far)
            if d < 2 * hx:
                x, y = -hx + d, -hy - out
            elif d < 2 * hx + 2 * hy:
                x, y = hx + out, -hy + (d - 2 * hx)
            elif d < 4 * hx + 2 * hy:
                x, y = hx - (d - 2 * hx - 2 * hy), hy + out
            else:
                x, y = -hx - out, hy - (d - 4 * hx - 2 * hy)
            if abs(y) < 420.0 and abs(x) > hx and near < 500.0:  # the two ways out stay open
                continue
            batch.add(swamp.SWAMP + TREES[rng.randrange(2)], x, y, lv.ground(x, y) - 6.0, rng.uniform(0, 360),
                      rng.uniform(*scale), shadow=shadow)

    ring(lv.zone["scatter"]["outerTrees"], 90.0, 420.0, (0.9, 1.15), True)
    ring(105, 600.0, 1000.0, (1.0, 1.3), False)
    ring(90, 1200.0, 1700.0, (1.1, 1.45), False)
    ring(70, 1750.0, 1980.0, (1.3, 1.65), False)
    for i in range(110):  # a low hedge of roots, rocks and reeds right on the edge
        side = i % 4
        t = rng.uniform(-1.0, 1.0)
        x, y = ((t * hx, -hy - 40.0), (hx + 40.0, t * hy), (t * hx, hy + 40.0), (-hx - 40.0, t * hy))[side]
        if abs(y) < 450.0 and side in (1, 3):
            continue
        z = lv.ground(x, y)
        pick = rng.random()
        if pick < 0.5:
            batch.add(swamp.SWAMP + "SM_SwampRoots" + "AB"[rng.randrange(2)], x, y, z, rng.uniform(0, 360),
                      rng.uniform(1.0, 1.5), cull=(8000.0, 9000.0))
        elif pick < 0.75:
            batch.add(FOREST + "SM_Rock" + "BC"[rng.randrange(2)], x, y, z, rng.uniform(0, 360), rng.uniform(0.9, 1.5),
                      skin=SKIN)
        else:
            batch.add(swamp.SWAMP + "SM_ReedsA", x, y, z, rng.uniform(0, 360), rng.uniform(0.9, 1.3), shadow=False,
                      cull=swamp.CULL_SMALL)


def ways_out(lv, batch):
    """West: the Mist that leads back to the Forest, between two pillars. East: the mouth of the Cave, a face of rock with
    a dark tunnel, fallen rocks and glowing crystals."""
    hx = lv.zone["halfX"]
    for side in (-1, 1):
        batch.add(FOREST + "SM_RuinPillar", -hx + 40.0, side * 430.0, 0.0, 90.0, 1.1, skin=SKIN)
    for i, off in enumerate((0, 60, 130)):
        lv.mesh(SHAPES + "Cube", (-hx - off, 0.0, 150.0), (0.02, 8.4, (300 - 15 * i) / 100.0), MIST, collide=False,
                shadow=False)
    batch.add("/Game/Props/Cave/SM_CaveArch", hx + 40.0, 0.0, -10.0, 90.0, (1.0, 1.0, 0.75), skin=SKIN)
    lv.mesh(SHAPES + "Cube", (hx + 190.0, 0.0, 130.0), (0.1, 6.6, 2.9), ENV + "MI_Cave_Void", collide=False, shadow=False)
    for x, y, s in ((hx - 20, -640, 2.6), (hx + 80, -900, 3.4), (hx - 30, 650, 2.4), (hx + 90, 930, 3.2),
                    (hx + 260, -520, 3.0), (hx + 280, 560, 3.0)):
        batch.add(FOREST + "SM_RockC", x, y, lv.ground(x, y) - 30.0, (x + y) % 360, s, skin=SKIN)
    for x, y, yaw in ((hx - 90, -430, 40.0), (hx - 80, 440, 200.0)):
        batch.add("/Game/Props/Cave/SM_CaveCrystalM", x, y, 0.0, yaw, 0.8, shadow=False)
    lv.light((hx - 120.0, 0.0, 210.0), (150, 140, 255), 90.0, 750.0)


def vignettes(lv, batch):
    """Hand placed groups that give each clearing something to look at."""
    # Framing trees: the entry, the bridge between the waters, the clearing of the guardian of stone and the corners.
    for x, y, n, yaw, s in ((-2850, -560, "A", 30, 1.0), (-2350, 620, "B", 200, 0.95), (-1150, -2300, "B", 80, 1.1),
                            (150, -520, "A", 140, 1.05), (150, 560, "B", 320, 1.0), (1650, 2150, "A", 250, 1.15),
                            (2650, 1150, "B", 100, 1.05), (1250, -1900, "A", 20, 1.1), (-1900, -320, "A", 300, 0.9),
                            (-3300, 1500, "A", 60, 1.1), (900, 1250, "B", 170, 1.0), (2900, -900, "B", 260, 1.0)):
        batch.add(swamp.SWAMP + "SM_SwampTree" + n, x, y, lv.ground(x, y) - 6.0, yaw, s, collide=True)
        batch.add(swamp.SWAMP + "SM_SwampRoots" + "AB"[yaw % 2], x + 150.0, y + 90.0, lv.ground(x + 150, y + 90), yaw,
                  cull=(8000.0, 9000.0))
    # Fallen stones of an old place around the guardian clearing and the way to the mouth of the Cave.
    for x, y, name, s in ((1450, 1750, "SM_RuinPillar", 0.8), (2350, 1800, "SM_RuinPillar", 1.0),
                          (2300, 1000, "SM_RockC", 1.2), (1500, 950, "SM_RockB", 1.1), (1000, -950, "SM_RockC", 1.3),
                          (3050, 700, "SM_RockC", 1.4), (-1650, 650, "SM_RockB", 1.0), (-900, -420, "SM_RockB", 0.9)):
        batch.add(FOREST + name, x, y, lv.ground(x, y) - 4.0, (x + 2 * y) % 360, s, skin=SKIN, collide=True)
    for i, c in enumerate(lv.zone["crystals"]):
        name = "SM_CrystalA" if i % 2 == 0 else "SM_CrystalB"
        z = lv.ground(c["X"], c["Y"])
        lv.shape("Cylinder", (c["X"], c["Y"], z + 80), (80, 80, 160), None, kind="Crystal", visible=False)
        lv.hull(c["X"], c["Y"], z, 77.0 * i, village.CRYSTAL_OUTLINE[name], 160.0)
        village.add(lv, name, c["X"], c["Y"], z, 77.0 * i)


def greenery(lv, batch, room):
    z = lv.zone
    s = z["scatter"]
    rng = room.rng

    def tree(x, y):
        batch.add(swamp.SWAMP + TREES[rng.randrange(2)], x, y, lv.ground(x, y) - 6.0, rng.uniform(0, 360),
                  rng.uniform(0.82, 1.12), collide=True)
        for _ in range(rng.randrange(3)):
            px, py = x + rng.uniform(-220, 220), y + rng.uniform(-220, 220)
            if room.free(px, py, 60):
                batch.add(swamp.SWAMP + "SM_SwampRoots" + "AB"[rng.randrange(2)], px, py, lv.ground(px, py),
                          rng.uniform(0, 360), rng.uniform(0.7, 1.0), cull=(8000.0, 9000.0))

    room.spread(s["innerTrees"], 250, tree, gap=420, clearings=True)

    def rock(x, y):
        name, scale = rng.choice((("SM_RockA", 1.0), ("SM_RockB", 1.0), ("SM_RockC", 0.9)))
        batch.add(FOREST + name, x, y, lv.ground(x, y), rng.uniform(0, 360), scale * rng.uniform(0.8, 1.15), skin=SKIN,
                  collide=name != "SM_RockA")

    room.spread(s["rocks"], 100, rock, gap=300, clearings=True)

    def mushroom(x, y):
        village.add(lv, "SM_MushroomsA", x, y, lv.ground(x, y), rng.uniform(0, 360), rng.uniform(0.85, 1.25))

    room.spread(s["mushrooms"], 60, mushroom)
    room.spread(s["flowers"], 40, lambda x, y: village.flower_cluster(lv, rng, x, y, rng.randint(2, 3), ("SM_FlowersC",)))

    def reeds(x, y):
        batch.add(swamp.SWAMP + ("SM_ReedsA" if rng.random() < 0.45 else "SM_ReedsB"), x, y, lv.ground(x, y) - 4.0,
                  rng.uniform(0, 360), rng.uniform(0.7, 1.0), shadow=False, cull=swamp.CULL_SMALL, thin=True)

    room.spread(200, 80, reeds, gap=120, inset=60.0)

    def clump(x, y):
        name = "SM_GrassA" if rng.random() < 0.55 else "SM_GrassB"
        for _ in range(3):
            px, py = x + rng.uniform(-90, 90), y + rng.uniform(-90, 90)
            if room.free(px, py, 20):
                batch.add(NATURE + name, px, py, lv.ground(px, py) - 2.0, rng.uniform(0, 360), rng.uniform(0.8, 1.25),
                          thin=True, material=ENV + "MI_Swamp_Grass", slot="Grass", shadow=False, cull=(4000.0, 4800.0),
                          wpo_off=3000)

    room.spread(810, 25, clump, inset=20.0)


def dress(lv, batch, puzzles, holes):
    lanes = [(p["mural"]["X"], p["mural"]["Y"], p["mural"]["X"] + 100, 0, 240) for p in puzzles.values()
             if p["zone"] == lv.zone["id"] and p.get("mural")]
    lanes.append((-2200, 1900, -2200, 2700, 500))  # from the gate of the room to the shrine
    for p in puzzles.values():  # nothing between the way and each torch
        if p["zone"] == lv.zone["id"] and p["kind"] == "sequence":
            lanes += [(w["X"] - 800, 0, w["X"], w["Y"], 550) for w in p["switches"]]
    room = Room(lv.zone, puzzles, extra=((-2200, 2500, 700), (1900, 1400, 550), (3500, 0, 700), (-3500, 0, 500)),
                lanes=lanes)
    waters(lv, batch, holes)
    borders(lv, batch)
    ways_out(lv, batch)
    vignettes(lv, batch)
    greenery(lv, batch, room)
    for spot in BANKS:
        swamp.bank(lv, *spot)
    fireflies(lv, FIREFLIES)
