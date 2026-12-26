"""Pieces and dressing of the Swamp of Echoes (no side effects on import) and its test corner."""
import math
import random

import unreal

import zones_common
import zones_modular as modular
from zones_common import ELL, ENV, rot, screen_colour

SWAMP = "/Game/Props/Swamp/"
FOREST = "/Game/Props/Forest/"
NATURE = "/Game/Props/Nature/"
WATER_Z = -28.0
CORNER_GROUND = "/Game/Developers/H5E/SM_Ground_"
MARK_Z = 122.0
STONE = ENV + "MI_Swamp_Stone"
PUZZLE_STONE = ENV + "MI_Swamp_PuzzleStone"  # much darker than the mist, so that the shape reads far away
PUZZLE_METAL = ENV + "MI_Swamp_PuzzleMetal"
MARK_FACES = ((0, 40, 0.0), (40, 0, -90.0), (0, -40, 180.0), (-40, 0, 90.0))
MARK_SCALE = (1.1, 1.3, 1.1)
SYMBOLS = {"Sol": "Sun", "Luna": "Moon", "Estrella": "Star"}  # Data/Puzzles.json -> mesh name
SHRINES = {
    "Cienaga": {"stone": PUZZLE_STONE, "groove": ENV + "MI_Swamp_GlowShrine", "crystal": ENV + "MI_Swamp_Crystal",
                "light": ENV + "MI_Swamp_GemLight", "shade": ENV + "MI_Swamp_GemShade", "off": ENV + "MI_Swamp_GlowOff",
                "beam": ENV + "MI_Beam_Cienaga", "colour": (130, 240, 215)},
    "Cueva": {"stone": ENV + "MI_Cave_PuzzleStone", "groove": ENV + "MI_Cave_GlowHeart", "crystal": ENV + "MI_Cave_Crystal",
              "light": ENV + "MI_Cave_GemLight", "shade": ENV + "MI_Cave_GemShade", "off": ENV + "MI_Cave_GlowOff",
              "beam": ENV + "MI_Beam_Cueva", "colour": (120, 170, 255)},
}
SHORES = (SWAMP + "SM_SwampShoreA", SWAMP + "SM_SwampShoreB")
CULL_SMALL = (6000.0, 7000.0)
BANK_COLOUR = "86b8ac"
BANKS = ((500.0, 900.0, 650.0, 150.0), (900.0, -800.0, 700.0, 170.0), (1900.0, 100.0, 1000.0, 220.0),
         (-700.0, -1300.0, 700.0, 150.0), (2600.0, 1500.0, 1100.0, 260.0), (2700.0, -1700.0, 1100.0, 260.0))  # x, y, radius, height


def pond(batch, rect):
    """Still opaque water and its bank around a rectangle (x0, x1, y0, y1). The ground must have the same hole."""
    x0, x1, y0, y1 = rect
    batch.add(SWAMP + "SM_SwampWater", (x0 + x1) / 2.0, (y0 + y1) / 2.0, WATER_Z, 0.0,
              ((x1 - x0) / 800.0, (y1 - y0) / 1400.0, 1.0), shadow=False)
    modular.around(batch, rect, SHORES, SWAMP + "SM_SwampShoreCorner", shadow=True)


def torch(lv, batch, symbol, x, y, lit, ident=None, z=0.0):
    """A torch with its four symbols. Without ident it is scenery, instanced, in the state given by lit. With ident it is
    a switch of a puzzle: blocking root [ident, "PulseTarget"], flame, orange symbols and light as "Lit" parts, pale
    symbols as "Unlit" parts (lit is ignored: every switch is saved off). Returns the root or None."""
    symbol = SYMBOLS.get(symbol, symbol)
    skin = {"Stone": PUZZLE_STONE, "Metal": PUZZLE_METAL}
    if ident is None:
        batch.add(SWAMP + "SM_PuzzleTorch", x, y, z, collide=True, skin=skin)
        marks(batch, symbol, x, y, lit, z)
        if lit:
            batch.add(SWAMP + "SM_TorchFlame", x, y, z, shadow=False)
            lv.light((x, y, z + 290.0), (255, 190, 110), 160.0, 750.0)
        return None
    root = modular.solid(lv, SWAMP + "SM_PuzzleTorch", x, y, z, ident=ident, kind="PulseTarget", skin=skin)
    for state, glow in (("Unlit", "MI_Swamp_GlowOff"), ("Lit", "MI_Swamp_GlowOn")):
        for dx, dy, yaw in MARK_FACES:
            modular.piece(lv, root, ident, state, SWAMP + "SM_Mark" + symbol, (x + dx, y + dy, z + MARK_Z), yaw,
                          MARK_SCALE, {"Glow": ENV + glow})
    modular.piece(lv, root, ident, "Lit", SWAMP + "SM_TorchFlame", (x, y, z), scale=(1.25, 1.25, 1.0))
    modular.lamp(lv, root, ident, "Lit", (x, y, z + 290.0), (255, 190, 110), 160.0, 750.0)
    return root


def shrine(lv, batch, x, y, yaw=-100.0, ident=None, style="Cienaga", z=0.0):
    """Shrine of an ability, made to be seen from far: dark stone, a floating gem inside a halo and a still shaft of light.
    With ident: blocking root [ident, "Shrine"], the gem, halo, shaft and light are "Lit" parts (saved VISIBLE: they show
    until the ability is learnt) and a small dull gem is the "Unlit" part. Returns the root or None."""
    look = SHRINES[style]
    skin = {"Stone": look["stone"], "Glow": look["groove"], "Crystal": look["crystal"]}
    if ident is None:
        root = modular.solid(lv, SWAMP + "SM_AbilityShrine", x, y, z, yaw, kind="Scenery", skin=skin)
    else:
        root = modular.solid(lv, SWAMP + "SM_AbilityShrine", x, y, z, yaw, ident=ident, kind="Shrine", skin=skin)
    root.set_actor_scale3d(unreal.Vector(1.25, 1.25, 1.25))
    name = ident or "Scenery"
    lit, unlit = ("Lit", "Unlit") if ident else (None, None)
    bright = {"Light": look["light"], "Shade": look["shade"]}
    for path, height, scale, materials in ((modular.GEM, 390.0, 2.4, bright), (modular.HALO, 390.0, 2.3, bright),
                                           (modular.BEAM, 460.0, 1.0, {"Beam": look["beam"]})):
        modular.piece(lv, root, name, lit, path, (x, y, z + height), yaw, scale, materials, hidden=False)
    modular.lamp(lv, root, name, lit, (x, y, z + 270.0), look["colour"], 110.0, 800.0, hidden=False)
    if ident:  # once the ability is learnt: a small dull gem stays
        modular.piece(lv, root, name, unlit, modular.GEM, (x, y, z + 300.0), yaw, 0.9,
                      {"Light": look["off"], "Shade": look["off"]}, hidden=True)
    return root


def marks(batch, symbol, x, y, lit, z=0.0):
    """The four reliefs of a torch or a prism: told apart by shape; lit or not by material, never by motion."""
    skin = {"Glow": ENV + ("MI_Swamp_GlowOn" if lit else "MI_Swamp_GlowOff")}
    for dx, dy, yaw in MARK_FACES:
        batch.add(SWAMP + "SM_Mark" + symbol, x + dx, y + dy, z + MARK_Z, yaw, MARK_SCALE, skin=skin, shadow=False)


def plants(batch, rng, rect, reeds, lilies):
    """Reeds by the bank and lily pads on the water."""
    for x, y, s in reeds:
        batch.add(SWAMP + "SM_ReedsA", x, y, WATER_Z, rng.uniform(0, 360), s, shadow=True, cull=CULL_SMALL)
        batch.add(SWAMP + "SM_ReedsB", x + rng.uniform(-40, 40), y + 50.0, WATER_Z, rng.uniform(0, 360), s * 1.1,
                  shadow=False, cull=CULL_SMALL)
    for x, y in lilies:
        batch.add(SWAMP + "SM_LilyPads" + "AB"[rng.randrange(2)], x, y, WATER_Z, rng.uniform(0, 360),
                  rng.uniform(0.85, 1.2), shadow=False, cull=CULL_SMALL)


def grass(batch, rng, count, area, keep_out, tall=1.0):
    """Grass clumps in the colours of the swamp ground; thinned on the low qualities like the rest of the small plants."""
    placed = 0
    while placed < count:
        x, y = rng.uniform(area[0], area[1]), rng.uniform(area[2], area[3])
        if any(k[0] - 50 < x < k[1] + 50 and k[2] - 50 < y < k[3] + 50 for k in keep_out):
            continue
        name = "SM_GrassA" if rng.random() < 0.55 else "SM_GrassB"
        batch.add(NATURE + name, x, y, 0.0, rng.uniform(0, 360), rng.uniform(0.8, 1.2) * tall, thin=True,
                  material=ENV + "MI_Swamp_Grass", slot="Grass", shadow=False, cull=(4000.0, 4800.0), wpo_off=3000)
        placed += 1


def bank(lv, x, y, radius, height, density=1.8):
    """A still bank of mist (local fog volume, no noise or movement), tagged "Bank"."""
    a = ELL.spawn_actor_from_class(unreal.LocalFogVolume, unreal.Vector(x, y, 20.0), rot())
    a.set_actor_scale3d(unreal.Vector(radius / 500.0, radius / 500.0, height / 500.0))
    c = a.get_component_by_class(unreal.LocalFogVolumeComponent)
    c.set_editor_property("radial_fog_extinction", 0.6 * density)
    c.set_editor_property("height_fog_extinction", 0.25 * density)
    c.set_editor_property("height_fog_falloff", 800.0)
    c.set_editor_property("fog_albedo", unreal.LinearColor(0.0, 0.0, 0.0, 1.0))
    c.set_editor_property("fog_emissive", screen_colour(BANK_COLOUR))
    lv.register(a, "", "Bank")


def ruin_wall(batch, x, y0, count, yaw=90.0):
    """The ruins of the Forest in the stone of the swamp."""
    skin = {"Stone": STONE}
    for i in range(count):
        batch.add(FOREST + "SM_RuinWall" + "AB"[i % 2], x, y0 + 250.0 * i, 0.0, yaw, skin=skin)
    batch.add(FOREST + "SM_RuinEnd", x, y0 - 70.0 - 55.0, 0.0, yaw, skin=skin)
    batch.add(FOREST + "SM_RuinEnd", x, y0 + 250.0 * (count - 1) + 125.0 + 55.0, 0.0, yaw + 180.0, skin=skin)


# ---------------------------------------------------------------------------
# Test corner
# ---------------------------------------------------------------------------

POND = (-400.0, 400.0, -700.0, 700.0)
BOUNDS = (-3200.0, 6000.0, -4200.0, 4200.0)
CAMERAS = {
    "Cam_A": ((-1010.0, 330.0, 235.0), (200.0, -130.0, 55.0), 82.0),
    "Cam_B": ((-250.0, -1120.0, 200.0), (120.0, 60.0, 40.0), 74.0),
    "Cam_C": ((-1750.0, -250.0, 430.0), (900.0, 0.0, 120.0), 95.0),
}
START = (-760.0, -40.0, 0.0)


def corner(lv):
    """Deep water with its bank, a lit and an unlit torch, trees, reeds, ruins and the shrine."""
    rng = random.Random(5)
    batch = modular.Batch(lv)
    ground = CORNER_GROUND + "Cienaga"
    material = ENV + "MI_Env_GroundCienaga"
    modular.ground_with_holes(ground, material, BOUNDS, [POND], cell=200.0)
    a = lv.mesh(ground, (0, 0, 0), material=material, kind="Ground")
    a.static_mesh_component.set_collision_profile_name("BlockAll")
    bed = lv.mesh(zones_common.SHAPES + "Plane", (0, 0, -120.0), (8.0, 14.0, 1.0), ENV + "MI_Swamp_Mud", kind="Scenery",
                  collide=False, shadow=False)
    bed.static_mesh_component.set_editor_property("affect_distance_field_lighting", False)
    pond(batch, POND)
    modular.light_up(torch(lv, batch, "Star", -40.0, -250.0, True, ident="Corner.Star"))
    torch(lv, batch, "Moon", 60.0, 330.0, False, ident="Corner.Moon")
    plants(batch, rng, POND,
           ((-330, -560, 1.0), (-300, -610, 0.8), (330, -480, 1.05), (350, -540, 0.9), (300, 600, 1.0), (345, 560, 0.85),
            (-345, 470, 0.9), (350, -60, 0.8)),
           ((-230, -420), (180, -520), (-150, 120), (210, 80), (-250, -40), (120, -90), (240, 420)))
    for x, y, n, yaw, s in ((860, -520, "A", 40, 1.0), (1150, 260, "B", 200, 1.0), (980, -1300, "B", 80, 0.92),
                            (1750, -700, "A", 160, 1.1), (1900, 900, "A", 250, 0.95), (2500, -200, "B", 10, 1.1),
                            (2900, -1500, "A", 90, 1.05), (2700, 1900, "B", 300, 1.0), (520, 1250, "A", 310, 0.95),
                            (3600, 600, "A", 20, 1.1), (-200, -2100, "B", 30, 1.05), (900, 2300, "A", 140, 1.0),
                            (-1700, 1500, "A", 75, 1.0), (-2100, -1500, "B", 220, 1.1)):
        batch.add(SWAMP + "SM_SwampTree" + n, x, y, 0.0, -yaw, s, collide=True, cull=(0.0, 0.0))
    # A far ring of trees closes the view without collision or shadows.
    for i in range(70):
        angle = 2 * math.pi * (i + rng.uniform(-0.3, 0.3)) / 70
        r = rng.uniform(3400.0, 5600.0)
        x, y = 600.0 + r * math.cos(angle), r * math.sin(angle) * 0.75
        x, y = max(BOUNDS[0] + 100, min(BOUNDS[1] - 100, x)), max(BOUNDS[2] + 100, min(BOUNDS[3] - 100, y))
        batch.add(SWAMP + "SM_SwampTree" + "AB"[i % 2], x, y, 0.0, rng.uniform(0, 360), rng.uniform(0.9, 1.25), shadow=False)
    for x, y, n, yaw in ((620, -330, "A", 20), (560, 300, "B", 100), (-560, -480, "B", 10), (700, 760, "A", 80),
                         (900, -130, "B", 200), (-900, 900, "A", 150)):
        batch.add(SWAMP + "SM_SwampRoots" + n, x, y, 0.0, -yaw, cull=(8000.0, 9000.0))
    shrine(lv, batch, 1350.0, -330.0, -100.0, ident="Corner.Shrine")
    ruin_wall(batch, 1600.0, 0.0, 5)
    for x, y, n in ((-560, 160, "SM_RockB"), (640, -80, "SM_RockC"), (520, -700, "SM_RockB"), (-610, -700, "SM_RockC"),
                    (-1150, -420, "SM_RockC")):
        batch.add(FOREST + n, x, y, 0.0, rng.uniform(0, 360), skin={"Stone": STONE}, collide=True)
    keep = [(-440, 440, -740, 740)]
    grass(batch, rng, 520, (-1500, 1700, -1400, 1400), keep)
    grass(batch, rng, 500, (-2600, 3800, -2900, 2900), keep + [(-1500, 1700, -1400, 1400)])
    for spot in BANKS:
        bank(lv, *spot)
    batch.flush()
    modular.light_and_post("Cienaga")
    modular.player_start(lv, START[0], START[1], START[2])
    for tag, (loc, target, fov) in CAMERAS.items():
        lv.camera(tag, loc, target, fov)
