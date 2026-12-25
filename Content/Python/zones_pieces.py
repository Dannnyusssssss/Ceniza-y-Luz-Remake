"""Pieces of the zone maps (used by build_zones.py): structures, gates, chests, beacons, people, signs and the two puzzles.
The models are what is seen; unseen basic shapes carry the collision and the ids. Only placement: the behaviour belongs to
the game.
"""
import math
import zlib

import unreal

import zones_village as village
from zones_common import ELL, MAT, MIST, MOON, PROPS, SHAPES, load, rot, turn

FOREST = village.FOREST
MURAL_BODY = (270, 76)  # unseen body of SM_MuralStone (wider than its block, as the model)
GLOW = MAT + "/MI_Lumbre_GlowOn"
# Gate width (cm) -> plank model.
PLANKS = {300: FOREST + "SM_GatePlankS", 480: village.VILLAGE + "SM_GatePlank", 640: FOREST + "SM_GatePlankL"}


def outline(actor, round_shape=False):
    """Outline of what the player can use or open (inverted hull as overlay material of the component)."""
    hull = load(MAT + ("/MI_OutlineProp_Round" if round_shape else "/MI_OutlineProp_Box"))
    actor.static_mesh_component.set_editor_property("overlay_material", hull)
    return actor


def barrier(lv, s):
    x, y, sx, sy, ident = s["X"], s["Y"], s["sizeX"], s["sizeY"], s["id"]
    root = lv.shape("Cube", (x, y - sy / 2 - 60, 190), (sx, 100, 380), None, ident=ident, kind="Structure", visible=False)
    lv.shape("Cube", (x, y + sy / 2 + 60, 190), (sx, 100, 380), None, parent=root, ident=ident, visible=False)
    for side in (-1, 1):
        py = y + side * (sy / 2 + 60)
        village.add(lv, "SM_RuinPillar", x, py, lv.ground(x, py), 90.0 + 90.0 * side, (1.0, 1.0, 0.9))
        lv.shape("Cube", (x, py, 170), (134, 110, 340), None, parent=root, ident=ident, visible=False)


def stones(lv, s):
    """Ring of standing stones, open towards +Y (where the player arrives from)."""
    x, y, ident = s["X"], s["Y"], s["id"]
    radius = s["sizeX"] / 2.0
    root = village.structure_root(lv, s)  # its floor is painted by the ground material
    for i in range(10):
        a = 36.0 * i
        if 45 < a < 135:
            continue
        px, py = turn(radius, 0, a)
        h = 150 + (i * 37) % 70
        lv.shape("Cube", (x + px, y + py, h / 2), (54, 90, h), None, rotation=rot(yaw=a, roll=(i % 3) - 1),
                 parent=root, ident=ident, visible=False)
        village.add(lv, "SM_StandingStone", x + px, y + py, lv.ground(x + px, y + py), a, (1.0, 1.0, h / 190.0))


STRUCTURES = {"house": village.house, "stall": village.stall, "well": village.well, "lantern": village.lantern,
              "sanctuary": village.sanctuary, "barrier": barrier, "stones": stones}


def gate(lv, g):
    """One movable actor per gate (invisible blocker) with the visible pieces attached, so the game can open it as a whole."""
    x, y, hx, hy, h, ident = g["X"], g["Y"], g["halfX"], g["halfY"], g["height"], g["id"]
    along_y = hy >= hx
    half = hy if along_y else hx
    thick = 64 if g["style"] == "mist" else 32  # as thick as what is seen: the three planes of mist, or the planks
    size = (thick, half * 2, h) if along_y else (half * 2, thick, h)
    root = lv.shape("Cube", (x, y, h / 2), size, None, ident=ident, kind="Gate", movable=True, visible=False)
    root.static_mesh_component.set_editor_property("can_ever_affect_navigation", False)

    def at(t, z):
        return (x, y + t, z) if along_y else (x + t, y, z)

    if g["style"] == "mist":
        for i, off in enumerate((-30, 0, 30)):
            loc = (x + off, y, h / 2) if along_y else (x, y + off, h / 2)
            lv.mesh(SHAPES + "Cube", loc, ((2 if along_y else half * 2) / 100.0, (half * 2 if along_y else 2) / 100.0,
                                          (h - 10 * i) / 100.0), MIST, parent=root, ident=ident, collide=False, shadow=False)
    else:
        width = int(round(half * 2))
        if width not in PLANKS:
            raise RuntimeError("No hay porton para %d cm (%s)" % (width, ident))
        gz = lv.ground(x, y)
        yaw = 90.0 if along_y else 0.0
        outline(lv.mesh(PLANKS[width], (x, y, gz), rotation=rot(yaw=yaw), parent=root, ident=ident, collide=False))
        if g["opens"]["kind"] == "key":  # a key on both faces: this one needs a key
            for side in (-1, 1):
                dx, dy = turn(0.0, side * 17.0, yaw)
                outline(lv.mesh(PROPS + "SM_Key", (x + dx, y + dy, gz + h * 0.5), (3.5, 2.0, 3.5), rotation=rot(yaw=yaw),
                                parent=root, ident=ident, collide=False, shadow=False))
    # The posts are only collision: in the village the pillars of the wall stand there, in the Forest a stone pillar.
    for side in (-1, 1):
        loc = at(side * (half + 28), h * 0.55)
        if village.active(lv):  # flush with the face of the wall pillar that is seen there
            loc = at(side * (half + 30), h * 0.55)
            post = (70, 40, h * 1.1) if along_y else (40, 70, h * 1.1)
        else:
            post = (70, 56, h * 1.1) if along_y else (56, 70, h * 1.1)
        lv.shape("Cube", loc, post, None, kind="GatePost", visible=False)
        if not village.active(lv):
            village.add(lv, "SM_RuinPillar", loc[0], loc[1], lv.ground(loc[0], loc[1]), 0.0 if along_y else 90.0,
                        (0.6, 0.6, 0.8))


def chest(lv, c):
    x, y, yaw, ident = c["X"], c["Y"], c["YawDegrees"], c["id"]
    z = lv.ground(x, y)
    base = outline(lv.mesh(PROPS + "SM_Chest", (x, y, z), rotation=rot(yaw=yaw), ident=ident, kind="Chest"))
    # Unseen box as big as the chest with its lid.
    lv.shape("Cube", (x, y, z + 30), (56, 84, 60), None, rotation=rot(yaw=yaw), parent=base, ident=ident, visible=False)
    px, py = turn(-26.2, 0.0, yaw)
    outline(lv.mesh(PROPS + "SM_ChestLid", (x + px, y + py, z + 40), rotation=rot(yaw=yaw), parent=base, ident=ident,
                    collide=False, movable=True))


def beacon(lv, b):
    x, y, ident = b["X"], b["Y"], b["id"]
    z = lv.ground(x, y)
    base = outline(lv.mesh(PROPS + "SM_Beacon", (x, y, z), ident=ident, kind="Beacon", collide=False), True)
    # Its body is as thick as the post that is seen, not as the box of the imported mesh.
    lv.shape("Cylinder", (x, y, z + 92), (36, 36, 184), None, parent=base, ident=ident, visible=False)
    lv.light((x, y, z + 152), (255, 204, 120), 14.0, 800.0, ident=ident, parent=base)


def person(lv, n, row):
    x, y, ident = n["X"], n["Y"], n["id"]
    z = lv.ground(x, y)
    model, scale = row["Model"], float(row["HeightScale"])
    a = ELL.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(x, y, z), rot(yaw=n["YawDegrees"]))
    c = a.skeletal_mesh_component
    c.set_skeletal_mesh_asset(load("/Game/Characters/%s/SK_%s" % (model, model)))
    clip = load("/Game/Characters/Shared/Anims/A_NpcIdle")
    # So that the neighbours do not breathe in step: a fixed start and speed from the id.
    seed = zlib.crc32(ident.encode("utf-8"))
    start = (seed % 1000) / 1000.0 * clip.get_editor_property("sequence_length")
    speed = 0.9 + (seed // 1000 % 1000) / 1000.0 * 0.2
    c.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
    c.set_animation(clip)
    c.set_editor_property("animation_data", unreal.SingleAnimationPlayData(anim_to_play=clip, saved_looping=True,
                                                                           saved_playing=True, saved_position=start,
                                                                           saved_play_rate=speed))
    if model == "Villager":
        for slot in ("Body", "Hair", "Face"):
            c.set_material(c.get_material_index(slot), load("%s/MI_%s_%s" % (MAT, ident, slot)))
    a.set_actor_scale3d(unreal.Vector(scale, scale, scale))
    c.set_editor_property("render_custom_depth", True)
    c.set_editor_property("custom_depth_stencil_value", 1)
    lv.register(a, ident, "Npc")
    # The character mesh has no physics asset: an unseen cylinder stops the player from walking through.
    body = lv.shape("Cylinder", (x, y, z + 80), (60, 60, 160), None, parent=a, ident=ident, visible=False, movable=True)
    body.static_mesh_component.set_editor_property("can_ever_affect_navigation", False)


def sign(lv, s, yaw):
    """yaw = direction the written face looks at."""
    x, y, ident = s["X"], s["Y"], s["id"]
    z = lv.ground(x, y)
    board = lv.shape("Cube", (x, y, z + 133), (22, 115, 96), None, rotation=rot(yaw=yaw), ident=ident, kind="Sign",
                     visible=False)
    px, py = turn(-8.0, 0.0, yaw)
    lv.shape("Cube", (x + px, y + py, z + 43), (16, 16, 86), None, rotation=rot(yaw=yaw), parent=board, ident=ident,
             visible=False)
    outline(lv.mesh(village.VILLAGE + "SM_Signpost", (x, y, z), rotation=rot(yaw=yaw), parent=board, ident=ident,
                    collide=False))


def symbol(lv, name, x, y, z, parent, ident, k=1.4):
    """Sun, star or moon drawn on a vertical face that looks to +Y (flat pieces; readable by shape, not by colour). k is the
    size of the drawing; it glows softly and steadily because these faces are in shadow."""

    def bar(dx, dz, length, width, angle):
        lv.shape("Cube", (x + dx * k, y, z + dz * k), (length * k, 4, width * k), GLOW, rotation=rot(pitch=angle),
                 parent=parent, ident=ident, collide=False, shadow=False)

    def disc(dx, dz, diameter, mat):
        lv.shape("Cylinder", (x + dx * k, y, z + dz * k), (diameter * k, diameter * k, 4), mat, rotation=rot(roll=90),
                 parent=parent, ident=ident, collide=False, shadow=False)

    if name == "Sol":
        disc(0, 0, 24, GLOW)
        for i in range(8):
            a = math.radians(45 * i)
            bar(22 * math.cos(a), 22 * math.sin(a), 12, 5, 45 * i)
    elif name == "Estrella":
        for angle, length in ((0, 56), (90, 56), (45, 30), (135, 30)):
            bar(0, 0, length, 8, angle)
    else:
        lv.mesh(MOON, (x, y, z), (k, 1.0, k), parent=parent, ident=ident, collide=False, shadow=False)


def sequence_puzzle(lv, p):
    for sw in p["switches"]:
        x, y, ident = sw["X"], sw["Y"], sw["id"]
        z = lv.ground(x, y)
        stone = lv.shape("Cube", (x, y, z + 75), (100, 60, 150), None, ident=ident, kind="Switch", movable=True,
                         visible=False)
        outline(lv.mesh(FOREST + "SM_SwitchStone", (x, y, z), parent=stone, ident=ident, collide=False))
        symbol(lv, sw["symbol"], x, y + 32, z + 100, stone, ident)


def mural(lv, p, block):
    """The hint: the three symbols from left to right (for who looks at it) in the order to press, with 1, 2 and 3 dots."""
    m = p["mural"]
    x, y = m["X"], m["Y"]
    ident = p["id"] + ".Mural"
    face = y + block["halfY"] + 2
    board = lv.shape("Cube", (x, y, block["height"] / 2), (MURAL_BODY[0], MURAL_BODY[1], block["height"]), None,
                     ident=ident, kind="Mural", visible=False)
    lv.mesh(FOREST + "SM_MuralStone", (x, y, lv.ground(x, y)), parent=board, ident=ident, collide=False)
    names = {s["id"]: s["symbol"] for s in p["switches"]}
    for i, switch in enumerate(p["order"]):
        sx = x + (i - 1) * 77  # about 10 cm between drawings and 6 cm to the frame of the stone
        symbol(lv, names[switch], sx, face, 145, board, ident, 1.2)
        for d in range(i + 1):
            lv.shape("Sphere", (sx + (d - i / 2.0) * 16, face, 85), (12, 6, 12), GLOW, parent=board, ident=ident,
                     collide=False)


def blocks_puzzle(lv, p):
    origin, size, ident = p["origin"], p["cellSize"], p["id"]

    def cell(c):
        return origin["X"] + c["row"] * size, origin["Y"] + c["col"] * size

    # The grid on the floor is painted by the ground material (env_textures.set_zone_ground).
    for i, c in enumerate(p["solids"]):
        x, y = cell(c)
        lv.shape("Cube", (x, y, 80), (size - 20, size - 20, 160), None, ident="%s.Solid%02d" % (ident, i + 1),
                 kind="Solid", visible=False)
        village.add(lv, "SM_PuzzleSolid", x, y, lv.ground(x, y), 90.0 * (i % 4))
    for i, c in enumerate(p["plates"]):
        x, y = cell(c)
        outline(lv.mesh(PROPS + "SM_PressurePlate", (x, y, 2), ident="%s.Plate%02d" % (ident, i + 1), kind="Plate",
                        movable=True, collide=False))
    for i, c in enumerate(p["blocks"]):
        x, y = cell(c)
        name = "%s.Block%02d" % (ident, i + 1)
        block = lv.shape("Cube", (x, y, 80), (160, 160, 160), None, ident=name, kind="PushBlock", movable=True, visible=False)
        block.static_mesh_component.set_editor_property("can_ever_affect_navigation", False)
        outline(lv.mesh(FOREST + "SM_PushBlock", (x, y, 0), parent=block, ident=name, collide=False))
    reset = p["reset"]
    outline(lv.mesh(PROPS + "SM_Switch", (reset["X"], reset["Y"], lv.ground(reset["X"], reset["Y"])), ident=reset["id"],
                    kind="Reset", movable=True), True)
