"""Pieces of the zone maps built from basic shapes and the Lumbre props (used by build_zones.py): structures, gates, chests,
beacons, people, signs and the two puzzles. Only placement: the behaviour belongs to the game.
"""
import math

import unreal

import zones_village as village
from zones_common import ELL, MAT, MIST, PROPS, SHAPES, load, rot, turn

GLOW = MAT + "/MI_Lumbre_GlowOn"


def outline(actor, round_shape=False):
    """Outline of what the player can use or open (inverted hull as overlay material of the component)."""
    hull = load(MAT + ("/MI_OutlineProp_Round" if round_shape else "/MI_OutlineProp_Box"))
    actor.static_mesh_component.set_editor_property("overlay_material", hull)
    return actor


def house(lv, s):
    if village.active(lv) and s["id"] == "Lumbre.S04":
        village.house(lv, s)
        return
    x, y, sx, sy = s["X"], s["Y"], s["sizeX"], s["sizeY"]
    ident = s["id"]
    wall = 270.0
    root = lv.shape("Cube", (x, y, wall / 2), (sx - 20, sy - 20, wall), "Plaster", ident=ident, kind="Structure",
                    collide=False)
    lv.shape("Cube", (x, y, 25), (sx, sy, 50), "Stone", parent=root, ident=ident, collide=False)
    along_x = sx >= sy  # ridge direction: the longer side
    long_side, cross = (sx, sy) if along_x else (sy, sx)
    # Gable filling: a cube turned 45 degrees around the ridge; its lower half stays inside the walls.
    edge = (cross - 24) / math.sqrt(2.0)
    gable = (long_side - 24, edge, edge) if along_x else (edge, long_side - 24, edge)
    lv.shape("Cube", (x, y, wall), gable, "Plaster", rotation=rot(roll=45) if along_x else rot(pitch=45), parent=root,
             ident=ident, collide=False)
    half = cross / 2 + 50
    roof = ("Roof", "WoodDark", "Roof")[s.get("variant", 0) % 3]
    for side in (-1, 1):
        off = side * half / 2
        z = wall + cross / 2 - half / 2 + 10
        width = half * math.sqrt(2.0) + 10
        if along_x:
            loc, size, r = (x, y + off, z), (long_side + 70, width, 18), rot(roll=45 * side)
        else:
            loc, size, r = (x + off, y, z), (width, long_side + 70, 18), rot(pitch=-45 * side)
        lv.shape("Cube", loc, size, roof, rotation=r, parent=root, ident=ident, collide=False)
    # Door and two lit windows on the side that looks at the middle of the village.
    if abs(x) >= abs(y):
        nx, ny, face, width = (-1 if x > 0 else 1), 0, sx / 2 - 10, sy
    else:
        nx, ny, face, width = 0, (-1 if y > 0 else 1), sy / 2 - 10, sx

    def on_face(across, out, z, size_across, size_out, size_z, mat):
        loc = (x + nx * (face + out) + abs(ny) * across, y + ny * (face + out) + abs(nx) * across, z)
        size = (size_out, size_across, size_z) if nx else (size_across, size_out, size_z)
        lv.shape("Cube", loc, size, mat, parent=root, ident=ident, collide=False)

    on_face(0, 2, 105, 130, 12, 210, "Wood")
    on_face(0, 6, 100, 100, 12, 200, "WoodDark")
    for side in (-1, 1):
        on_face(side * width * 0.3, 2, 160, 100, 10, 100, "WoodDark")
        on_face(side * width * 0.3, 6, 160, 78, 8, 78, GLOW)
        on_face(side * width * 0.3, 10, 160, 8, 8, 82, "WoodDark")
        on_face(side * width * 0.3, 14, 103, 120, 34, 14, "Wood")


def stall(lv, s):
    if village.active(lv):
        village.stall(lv, s)
        return
    x, y, sx, sy, ident = s["X"], s["Y"], s["sizeX"], s["sizeY"], s["id"]
    root = lv.shape("Cube", (x, y, 48), (sx - 30, sy - 20, 96), "Wood", ident=ident, kind="Structure", collide=False)
    lv.shape("Cube", (x, y, 102), (sx, sy, 14), "WoodDark", parent=root, ident=ident, collide=False)
    for px in (-1, 1):
        for py in (-1, 1):
            lv.shape("Cylinder", (x + px * sx * 0.45, y + py * sy * 0.47, 150), (14, 14, 300), "WoodDark", parent=root,
                     ident=ident, collide=False)
    for i in range(8):
        step = (sy + 40) / 8.0
        lv.shape("Cube", (x - 30, y - (sy + 40) / 2 + step * (i + 0.5), 310), (sx + 100, step, 12),
                 "Roof" if i % 2 == 0 else "Plaster", rotation=rot(pitch=12), parent=root, ident=ident, collide=False)
    for i, mat in enumerate(("LeavesAutumn", "Roof", "Leaves", "Water", "LeavesAutumn")):
        lv.shape("Sphere", (x, y - 170 + 85 * i, 124), (34, 34, 30), mat, parent=root, ident=ident, collide=False)


def well(lv, s):
    x, y, ident = s["X"], s["Y"], s["id"]
    root = lv.shape("Cylinder", (x, y, 45), (170, 170, 90), "Stone", ident=ident, kind="Structure", collide=False)
    lv.shape("Cylinder", (x, y, 91), (130, 130, 4), "Water", parent=root, ident=ident, collide=False)
    for side in (-1, 1):
        lv.shape("Cube", (x, y + side * 80, 160), (16, 16, 150), "WoodDark", parent=root, ident=ident, collide=False)
        lv.shape("Cube", (x + side * 40, y, 262), (105, 210, 12), "Roof", rotation=rot(pitch=-35 * side), parent=root,
                 ident=ident, collide=False)


def lantern(lv, s):
    if village.active(lv):
        village.lantern(lv, s)
        return
    x, y, ident = s["X"], s["Y"], s["id"]
    z = lv.ground(x, y)
    root = lv.shape("Cylinder", (x, y, z + 110), (16, 16, 220), "WoodDark", ident=ident, kind="Structure")
    lv.shape("Cube", (x, y, z + 244), (38, 38, 46), GLOW, parent=root, ident=ident, collide=False, shadow=False)
    lv.shape("Cone", (x, y, z + 284), (64, 64, 34), "WoodDark", parent=root, ident=ident, collide=False)
    lv.light((x, y, z + 244), (255, 190, 110), 12.0, 900.0, ident=ident, parent=root)


def sanctuary(lv, s):
    x, y, sx, sy, ident = s["X"], s["Y"], s["sizeX"], s["sizeY"], s["id"]
    # The paving is part of the ground material; the flat actor only carries the id of the structure.
    root = lv.shape("Cube", (x, y, 0), (sx, sy, 4), "Stone", ident=ident, kind="Structure", collide=False, visible=False)
    for px in (-450, 450):
        for py in (-450, 450):
            lv.shape("Cube", (x + 50 + px, y + py, 370), (120, 120, 30), "StoneMoss", parent=root, ident=ident, collide=False)
    for px in (-450, 450):
        lv.shape("Cube", (x + 50 + px, y, 402), (80, 1000, 36), "Stone", parent=root, ident=ident, collide=False)


def barrier(lv, s):
    x, y, sx, sy, ident = s["X"], s["Y"], s["sizeX"], s["sizeY"], s["id"]
    root = lv.shape("Cube", (x, y - sy / 2 - 60, 190), (sx, 100, 380), "StoneMoss", ident=ident, kind="Structure")
    lv.shape("Cube", (x, y + sy / 2 + 60, 190), (sx, 100, 380), "StoneMoss", parent=root, ident=ident)
    for side in (-1, 1):
        lv.shape("Cone", (x, y + side * (sy / 2 + 60), 440), (150, 150, 120), "Stone", parent=root, ident=ident, collide=False)


def stones(lv, s):
    """Ring of standing stones, open towards +Y (where the player arrives from)."""
    x, y, ident = s["X"], s["Y"], s["id"]
    radius = s["sizeX"] / 2.0
    root = lv.shape("Cylinder", (x, y, 0), (s["sizeX"] * 0.8, s["sizeY"] * 0.8, 3), "StoneMoss", ident=ident,
                    kind="Structure", collide=False, visible=False)  # its floor is painted by the ground material
    for i in range(10):
        a = 36.0 * i
        if 45 < a < 135:
            continue
        px, py = turn(radius, 0, a)
        h = 150 + (i * 37) % 70
        lv.shape("Cube", (x + px, y + py, h / 2), (45, 80, h), "StoneMoss", rotation=rot(yaw=a, roll=(i % 3) - 1),
                 parent=root, ident=ident)


STRUCTURES = {"house": house, "stall": stall, "well": well, "lantern": lantern, "sanctuary": sanctuary, "barrier": barrier,
              "stones": stones}


def gate(lv, g):
    """One movable actor per gate (invisible blocker) with the visible pieces attached, so the game can open it as a whole."""
    x, y, hx, hy, h, ident = g["X"], g["Y"], g["halfX"], g["halfY"], g["height"], g["id"]
    root = lv.shape("Cube", (x, y, h / 2), (hx * 2, hy * 2, h), None, ident=ident, kind="Gate", movable=True, visible=False)
    root.static_mesh_component.set_editor_property("can_ever_affect_navigation", False)
    along_y = hy >= hx
    half = hy if along_y else hx

    def at(t, z):
        return (x, y + t, z) if along_y else (x + t, y, z)

    if g["style"] == "mist":
        for i, off in enumerate((-30, 0, 30)):
            loc = (x + off, y, h / 2) if along_y else (x, y + off, h / 2)
            lv.mesh(SHAPES + "Cube", loc, ((2 if along_y else half * 2) / 100.0, (half * 2 if along_y else 2) / 100.0,
                                          (h - 10 * i) / 100.0), MIST, parent=root, ident=ident, collide=False, shadow=False)
    else:
        n = max(3, int(half * 2 // 55))
        for i in range(n):
            t = -half + (i + 0.5) * half * 2 / n
            outline(lv.shape("Cylinder", at(t, h * 0.45), (18, 18, h * 0.9), "WoodDark", parent=root, ident=ident,
                             collide=False), True)
            outline(lv.shape("Cone", at(t, h * 0.9 + 14), (30, 30, 30), "Stone", parent=root, ident=ident, collide=False), True)
        for z in (h * 0.22, h * 0.72):
            size = (26, half * 2, 18) if along_y else (half * 2, 26, 18)
            outline(lv.shape("Cube", at(0, z), size, "Wood", parent=root, ident=ident, collide=False))
        if g["opens"]["kind"] == "key":
            outline(lv.shape("Sphere", at(0, h * 0.47), (44, 44, 44), GLOW, parent=root, ident=ident, collide=False), True)
    # In the village the pillars of the wall (zones_village.wall) stand here: the post is only its collision.
    for side in (-1, 1):
        lv.shape("Cube", at(side * (half + 28), h * 0.55), (70, 56, h * 1.1) if along_y else (56, 70, h * 1.1), "Stone",
                 kind="GatePost", visible=not village.active(lv))


def chest(lv, c):
    x, y, yaw, ident = c["X"], c["Y"], c["YawDegrees"], c["id"]
    z = lv.ground(x, y)
    base = outline(lv.mesh(PROPS + "SM_Chest", (x, y, z), rotation=rot(yaw=yaw), ident=ident, kind="Chest"))
    px, py = turn(-26.2, 0.0, yaw)
    outline(lv.mesh(PROPS + "SM_ChestLid", (x + px, y + py, z + 40), rotation=rot(yaw=yaw), parent=base, ident=ident,
                    collide=False, movable=True))


def beacon(lv, b):
    x, y, ident = b["X"], b["Y"], b["id"]
    z = lv.ground(x, y)
    base = outline(lv.mesh(PROPS + "SM_Beacon", (x, y, z), ident=ident, kind="Beacon"), True)
    lv.light((x, y, z + 152), (255, 204, 120), 14.0, 800.0, ident=ident, parent=base)


def person(lv, n, row):
    x, y, ident = n["X"], n["Y"], n["id"]
    z = lv.ground(x, y)
    model, scale = row["Model"], float(row["HeightScale"])
    a = ELL.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(x, y, z), rot(yaw=n["YawDegrees"]))
    c = a.skeletal_mesh_component
    c.set_skeletal_mesh_asset(load("/Game/Characters/%s/SK_%s" % (model, model)))
    clip = load("/Game/Characters/Shared/Anims/A_Idle")
    c.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
    c.set_animation(clip)
    c.set_editor_property("animation_data", unreal.SingleAnimationPlayData(anim_to_play=clip, saved_looping=True,
                                                                           saved_playing=True))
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
    board = outline(lv.shape("Cube", (x, y, z + 118), (10, 110, 70), "Wood", rotation=rot(yaw=yaw), ident=ident,
                             kind="Sign"))
    outline(lv.shape("Cylinder", (x, y, z + 45), (14, 14, 90), "WoodDark", parent=board, ident=ident, collide=False), True)
    for dz, width in ((18, 76), (0, 84), (-18, 60)):
        px, py = turn(6, 0, yaw)
        lv.shape("Cube", (x + px, y + py, z + 118 + dz), (2, width, 6), "WoodDark", rotation=rot(yaw=yaw), parent=board,
                 ident=ident, collide=False)


def symbol(lv, name, x, y, z, parent, ident, back):
    """Sun, star or moon drawn on a vertical face that looks to +Y (flat pieces; readable by shape, not by colour)."""
    k = 1.4  # size of the drawing; it glows softly and steadily because these faces are in shadow

    def bar(dx, dz, length, width, angle):
        lv.shape("Cube", (x + dx * k, y, z + dz * k), (length * k, 4, width * k), GLOW, rotation=rot(pitch=angle),
                 parent=parent, ident=ident, collide=False, shadow=False)

    def disc(dx, dz, diameter, mat, depth=0.0):
        lv.shape("Cylinder", (x + dx * k, y + depth, z + dz * k), (diameter * k, diameter * k, 4), mat, rotation=rot(roll=90),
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
        disc(0, 0, 48, GLOW)
        disc(11, 6, 40, back, 2.0)


def sequence_puzzle(lv, p):
    for sw in p["switches"]:
        x, y, ident = sw["X"], sw["Y"], sw["id"]
        z = lv.ground(x, y)
        stone = outline(lv.shape("Cube", (x, y, z + 75), (100, 60, 150), "StoneMoss", ident=ident, kind="Switch",
                                 movable=True))
        symbol(lv, sw["symbol"], x, y + 32, z + 100, stone, ident, "StoneMoss")


def mural(lv, p, block):
    """The hint: the three symbols from left to right (for who looks at it) in the order to press, with 1, 2 and 3 dots."""
    m = p["mural"]
    x, y = m["X"], m["Y"]
    ident = p["id"] + ".Mural"
    face = y + block["halfY"] + 2
    board = lv.shape("Cube", (x, y, block["height"] / 2), (block["halfX"] * 2, block["halfY"] * 2, block["height"]),
                     "Stone", ident=ident, kind="Mural")
    names = {s["id"]: s["symbol"] for s in p["switches"]}
    for i, switch in enumerate(p["order"]):
        sx = x + (i - 1) * 78
        symbol(lv, names[switch], sx, face, 145, board, ident, "Stone")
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
        lv.shape("Cube", (x, y, 80), (size - 20, size - 20, 160), "StoneMoss", ident="%s.Solid%02d" % (ident, i + 1),
                 kind="Solid")
    for i, c in enumerate(p["plates"]):
        x, y = cell(c)
        outline(lv.mesh(PROPS + "SM_PressurePlate", (x, y, 2), ident="%s.Plate%02d" % (ident, i + 1), kind="Plate",
                        movable=True, collide=False))
    for i, c in enumerate(p["blocks"]):
        x, y = cell(c)
        name = "%s.Block%02d" % (ident, i + 1)
        block = outline(lv.shape("Cube", (x, y, 80), (160, 160, 160), "Wood", ident=name, kind="PushBlock", movable=True))
        block.static_mesh_component.set_editor_property("can_ever_affect_navigation", False)
        for dx, dy, sx, sy in ((81, 0, 4, 130), (-81, 0, 4, 130), (0, 81, 130, 4), (0, -81, 130, 4)):
            for dz in (-55, 55):
                outline(lv.shape("Cube", (x + dx, y + dy, 80 + dz), (sx, sy, 20), "WoodDark", parent=block, ident=name,
                                 collide=False))
    reset = p["reset"]
    outline(lv.mesh(PROPS + "SM_Switch", (reset["X"], reset["Y"], lv.ground(reset["X"], reset["Y"])), ident=reset["id"],
                    kind="Reset", movable=True), True)
