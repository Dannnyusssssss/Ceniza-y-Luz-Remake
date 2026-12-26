"""Elements of Data/Zones.json and Data/Puzzles.json of the Swamp of Echoes and the Prism Cave (used by build_zones.py):
ground with its holes, unseen blockers of the water and the cracks, gates, torches and prisms, shrines, walls of the data,
structures and the arena of the Guardian. The dressing of each zone lives in zones_wilds_cienaga.py and zones_wilds_cueva.py.

Contract with the game: the main actor has [id, kind]; pieces that hang from it have [Part, id] plus "Lit", "Unlit",
"Whole" or "Shard" when the game shows or hides them.
"""
import unreal

import zones_cave as cave
import zones_modular as modular
import zones_pieces as pieces
import zones_swamp as swamp
import zones_village as village
import zones_wilds_cienaga
import zones_wilds_cueva
from zones_common import ENV, rot, turn

ZONES = ("Cienaga", "Cueva")
SYMBOLS = {"Sol": "Sun", "Luna": "Moon", "Estrella": "Star"}  # names of the relief meshes
DRESSING = {"Cienaga": zones_wilds_cienaga, "Cueva": zones_wilds_cueva}
FOREST = village.FOREST
STONE = {"Cienaga": swamp.STONE, "Cueva": ENV + "MI_Cave_Stone"}


def ground(lv, holes):
    z = lv.zone
    material = ENV + "MI_Env_Ground" + z["id"]
    xs, ys = lv.terrain.xs, lv.terrain.ys
    path = modular.GROUND_MESHES + z["id"]
    modular.ground_with_holes(path, material, (xs[0], xs[-1], ys[0], ys[-1]), holes, height=lv.ground)
    a = lv.mesh(path, (0, 0, 0), material=material, kind="Ground")
    a.static_mesh_component.set_collision_profile_name("BlockAll")
    for b in z["bumps"]:
        lv.point((b["X"], b["Y"], lv.ground(b["X"], b["Y"])), 0.0, b["id"], "Bump")
    for p in z["paths"]:
        x, y = (p["AX"] + p["BX"]) / 2, (p["AY"] + p["BY"]) / 2
        lv.point((x, y, lv.ground(x, y)), 0.0, p["id"], "Path")


def crack(lv, b):
    """Unseen body over water or void that only stops walking bodies: the camera, the traces and the shots cross it, and the
    game lets the Impulse through. It leaves a hole in the NavMesh."""
    a = lv.shape("Cube", (b["X"], b["Y"], 100.0), (b["halfX"] * 2, b["halfY"] * 2, 400.0), None, ident=b["id"], kind="Crack",
                 visible=False)
    c = a.static_mesh_component
    c.set_collision_profile_name("BlockAll")
    c.set_collision_response_to_all_channels(unreal.CollisionResponseType.ECR_IGNORE)
    c.set_collision_response_to_channel(unreal.CollisionChannel.ECC_PAWN, unreal.CollisionResponseType.ECR_BLOCK)


def rect(b):
    return (b["X"] - b["halfX"], b["X"] + b["halfX"], b["Y"] - b["halfY"], b["Y"] + b["halfY"])


def wall_run(lv, batch, b, root):
    """A wall of the data, seen: rock ridges for the tall walls of the Cave, ruins in the stone of the zone for the rest."""
    x, y, hx, hy, h = b["X"], b["Y"], b["halfX"], b["halfY"], b["height"]
    along_y = hy >= hx
    half, yaw = (hy, 90.0) if along_y else (hx, 0.0)

    def at(t):
        return (x, y + t) if along_y else (x + t, y)

    if lv.zone["id"] == "Cueva" and h >= 300:
        count = max(1, int(round(half * 2 / 400.0)))
        step = half * 2.0 / count
        for i in range(count):
            px, py = at(-half + (i + 0.5) * step)
            batch.add(cave.CAVE + "SM_CaveRidge", px, py, 0.0, yaw + 180.0 * (i % 2), ((step + 16.0) / 400.0, 1.0, 1.0),
                      collide=True)
        return
    skin = {"Stone": STONE[lv.zone["id"]]}
    count = max(1, int(round(half * 2 / 250.0)))
    step = half * 2.0 / count
    pattern = "ABBABAAB"
    for i in range(count):
        px, py = at(-half + (i + 0.5) * step)
        batch.add(FOREST + "SM_RuinWall" + pattern[(i + int(b["id"][-2:])) % 8], px, py, lv.ground(px, py), yaw,
                  (step / 250.0, 1.0, h / 180.0), skin=skin)
    for end, turned in ((-half + 55.0, yaw), (half - 55.0, yaw + 180.0)):
        px, py = at(end)
        batch.add(FOREST + "SM_RuinEnd", px, py, lv.ground(px, py), turned, (1.0, 1.0, h / 180.0), skin=skin)
        lv.shape("Cube", (px, py, 100), (126, 126, 200), None, parent=root, ident=b["id"], visible=False)


def blocks(lv, batch, puzzles):
    z = lv.zone
    for b in z["blocks"]:
        if b["kind"] == "crack":
            crack(lv, b)
            continue
        mural = next((p for p in puzzles.values() if p.get("mural") and p["zone"] == z["id"]
                      and (p["mural"]["X"], p["mural"]["Y"]) == (b["X"], b["Y"])), None)
        if mural:
            pieces.mural(lv, mural, b)
            continue
        h = b["height"]
        root = lv.shape("Cube", (b["X"], b["Y"], h / 2), (b["halfX"] * 2, b["halfY"] * 2, h), None, ident=b["id"],
                        kind="Block", visible=False)
        wall_run(lv, batch, b, root)


def stones(lv, batch, s):
    """Ring of standing stones around a shrine, open towards -Y (where the gate of its room is)."""
    x, y, ident = s["X"], s["Y"], s["id"]
    radius = s["sizeX"] / 2.0
    root = village.structure_root(lv, s)
    skin = {"Stone": STONE[lv.zone["id"]]}
    open_at = 270.0 if y > 0 else 90.0
    for i in range(10):
        a = 36.0 * i
        if abs((a - open_at + 180.0) % 360.0 - 180.0) < 50.0:
            continue
        px, py = turn(radius, 0, a)
        h = 150 + (i * 37) % 70
        lv.shape("Cube", (x + px, y + py, h / 2), (54, 90, h), None, rotation=rot(yaw=a), parent=root, ident=ident,
                 visible=False)
        batch.add(FOREST + "SM_StandingStone", x + px, y + py, lv.ground(x + px, y + py), a, (1.0, 1.0, h / 190.0), skin=skin)


def structures(lv, batch):
    for s in lv.zone["structures"]:
        if s["kind"] == "stones":
            stones(lv, batch, s)
        else:
            pieces.STRUCTURES[s["kind"]](lv, s)


def gate(lv, g):
    """One movable unseen blocker with the visible pieces attached. Planks, crystal barrier or the sealed gate of shadow."""
    x, y, hx, hy, h, ident = g["X"], g["Y"], g["halfX"], g["halfY"], g["height"], g["id"]
    zone = lv.zone["id"]
    along_y = hy >= hx
    half = hy if along_y else hx
    size = (64, half * 2, h) if along_y else (half * 2, 64, h)
    root = lv.shape("Cube", (x, y, h / 2), size, None, ident=ident, kind="Gate", movable=True, visible=False)
    root.static_mesh_component.set_editor_property("can_ever_affect_navigation", False)
    z = lv.ground(x, y)
    yaw = 90.0 if along_y else 0.0
    if g["style"] == "crystal":
        cave.barrier(lv, x, y, yaw, root, ident, z, half * 2.0)
        modular.lamp(lv, root, ident, "Whole", (x - 110.0 if along_y else x, y if along_y else y - 110.0, z + 170.0),
                     (150, 165, 255), 70.0, 600.0, hidden=False)
    elif g["style"] == "mist":
        modular.piece(lv, root, ident, None, cave.CAVE + "SM_ShadowGate", (x, y, z), yaw, (half * 2.0 / 609.0, 1.0, 1.0))
    else:
        width = min(pieces.PLANKS, key=lambda w: abs(w - half * 2))
        pieces.outline(modular.piece(lv, root, ident, None, pieces.PLANKS[width], (x, y, z), yaw,
                                     (half * 2.0 / width, 1.0, 1.0)))
    # The posts are only collision; the pillars seen there stand at both ends of the opening.
    for side in (-1, 1):
        t = side * (half + 28)
        px, py = (x, y + t) if along_y else (x + t, y)
        lv.shape("Cube", (px, py, h * 0.55), (70, 56, h * 1.1) if along_y else (56, 70, h * 1.1), None, kind="GatePost",
                 visible=False)
        village.add(lv, "SM_RuinPillar", px, py, lv.ground(px, py), yaw, (0.6, 0.6, 0.8))


def switch(lv, batch, p, sw):
    """A torch or a prism: the body that blocks and takes the Pulse, with its lit and unlit parts (saved off)."""
    make = swamp.torch if p["piece"] == "torch" else cave.prism
    make(lv, batch, SYMBOLS[sw["symbol"]], sw["X"], sw["Y"], False, ident=sw["id"],
         z=lv.ground(sw["X"], sw["Y"]))


def shrine(lv, batch, s):
    """Glowing until the ability is learnt, dim afterwards. It faces where one comes from."""
    x, y = s["X"], s["Y"]
    swamp.shrine(lv, batch, x, y, 90.0 if y < 0 else -90.0, s["id"], lv.zone["id"], lv.ground(x, y))


def puzzles_of(lv, batch, puzzles):
    for pid in lv.zone["puzzles"]:
        p = puzzles[pid]
        if p["kind"] == "blocks":
            pieces.blocks_puzzle(lv, p)
        else:
            for sw in p["switches"]:
                switch(lv, batch, p, sw)


SHAFT_SCALE = (0.65, 0.65, 1.42)  # about 1,1 m wide, ending at 12 m


def shafts(lv, puzzles):
    """Still light from above (decoration of the data). Not on a shrine, which has its own, nor on a prism, where it would
    look lit: the pit of a prism gets a dim glow from below instead."""
    z = lv.zone
    if z["id"] != "Cueva":  # in the open Swamp the only shaft is the one of the shrine, so that it stands out
        return
    taken = {(a["X"], a["Y"]) for a in z["shrines"]}
    switches = {(w["X"], w["Y"]) for p in puzzles.values() if p["zone"] == z["id"] and p["kind"] == "sequence"
                for w in p["switches"]}
    for s in z["shafts"]:
        spot = (s["X"], s["Y"])
        if spot in switches:
            lv.light((s["X"], s["Y"], -200.0), (110, 150, 255), 60.0, 650.0)
        elif spot not in taken:
            lv.mesh(modular.BEAM, (s["X"], s["Y"], lv.ground(*spot)), SHAFT_SCALE, ENV + "MI_Beam_Cueva",
                    collide=False, shadow=False)


def build(lv, puzzles, npcs, sign_yaw):
    z = lv.zone
    holes = [rect(b) for b in z["blocks"] if b["kind"] == "crack"]
    batch = modular.Batch(lv)
    modular.light_and_post(z["id"])
    ground(lv, holes)
    blocks(lv, batch, puzzles)
    structures(lv, batch)
    for g in z["gates"]:
        gate(lv, g)
    for c in z["chests"]:
        pieces.chest(lv, c)
    for b in z["beacons"]:
        pieces.beacon(lv, b)
    for n in z["npcs"]:
        pieces.person(lv, n, npcs[n["id"]])
    for s in z["signs"]:
        pieces.sign(lv, s, sign_yaw(z, s))
    puzzles_of(lv, batch, puzzles)
    for s in z["shrines"]:
        shrine(lv, batch, s)
    shafts(lv, puzzles)
    room = z["bossRoom"]
    if room:
        lv.point((room["X"], room["Y"], lv.ground(room["X"], room["Y"])), room["YawDegrees"], room["id"], "BossRoom")
    dressing = DRESSING[z["id"]]
    dressing.dress(lv, batch, puzzles, holes)
    batch.flush()
    village.flush(lv)
    for tag, (loc, target) in dressing.CAMERAS.items():
        lv.camera(tag, loc, target, 80.0)
