"""Runs inside the game started with -game by ./Scripts/capture.ps1 -Enemies (no map is saved; it never moves the
player's camera, it only switches the view to a fixed map camera).

Arguments: <screenshot prefix> <width> <height> <warm-up seconds> <profile seconds (unused)> <map path>
Uses the map /Game/Developers/EnemyShots/L_EnemyShots (build_enemy_shots.py: 4 enemies, projectile, marker, camera
Cam_Enemies; nothing is spawned or saved here) and takes:
  <prefix>_lineup.png    all at rest
  <prefix>_windup.png    WindupGlow = 1 and the A_<Enemy>_Windup pose
  <prefix>_dissolve.png  Dissolve = 0.5 (idle pose)
  <prefix>_hit.png       HitFlash = 1
and quits. MIDs are created on every slot and on the overlay (contour), as the game code must do.
"""
import sys
import time
import unreal

prefix, width, height, warmup = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), float(sys.argv[4])
map_path = sys.argv[6]
ENEMIES = "/Game/Characters/Enemies/"
# name -> (Y, yaw); the camera looks towards -X, so +Y is on the left of the picture
LINEUP = {"Brumilla": (300.0, 200.0), "Acechador": (110.0, 195.0), "Coloso": (-120.0, 180.0), "Tirador": (-330.0, 165.0)}
state = {"t0": time.time(), "i": 0, "actors": {}, "mids": []}


def world():
    return unreal.find_object(None, map_path)


def stencil(comp):
    comp.set_editor_property("render_custom_depth", True)
    comp.set_editor_property("custom_depth_stencil_value", 1)


def add_mids(comp):
    out = [comp.create_dynamic_material_instance(i) for i in range(len(comp.get_materials()))]
    # The overlay (contour) comes from the mesh asset: the game code reads it there and sets a MID on the component.
    ov = comp.get_editor_property("overlay_material") or comp.get_skeletal_mesh_asset().get_editor_property("overlay_material")
    if ov is not None:
        mid = unreal.MaterialLibrary.create_dynamic_material_instance(world(), ov)
        comp.set_overlay_material(mid)
        out.append(mid)
    return out


def play(comp, name, clip, at=None):
    anim = unreal.load_asset("%s%s/Anims/A_%s_%s" % (ENEMIES, name, name, clip))
    comp.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
    comp.play_animation(anim, at is None)
    if at is not None:
        comp.set_position(at * anim.get_editor_property("sequence_length"), False)
        comp.set_play_rate(0.0)


def setup():
    """Finds the actors of L_EnemyShots (build_enemy_shots.py) and creates the MIDs the game code must create."""
    for name in LINEUP:
        found = unreal.GameplayStatics.get_all_actors_with_tag(world(), "Enemy" + name)
        c = found[0].skeletal_mesh_component
        state["actors"][name] = c
        state["mids"] += add_mids(c)
    proj = unreal.GameplayStatics.get_all_actors_with_tag(world(), "ShotProjectile")[0].static_mesh_component
    state["mids"] += [proj.create_dynamic_material_instance(i) for i in range(len(proj.get_materials()))]
    cam = unreal.GameplayStatics.get_all_actors_with_tag(world(), "Cam_Enemies")[0]
    pcn = unreal.GameplayStatics.get_player_controller(world(), 0)
    pcn.un_possess()
    pcn.set_view_target_with_blend(cam, 0.0)
    unreal.log("CAPTURE enemies ready")


def params(**kw):
    for mid in state["mids"]:
        for k, v in kw.items():
            mid.set_scalar_parameter_value(k, v)


def windup_state():
    for name, comp in state["actors"].items():
        play(comp, name, "Windup", 0.7)
    params(WindupGlow=1.0)


def dissolve_state():
    params(WindupGlow=0.0)
    for name, comp in state["actors"].items():
        play(comp, name, "Idle")
    params(Dissolve=0.5)


def hit_state():
    params(Dissolve=0.0, HitFlash=1.0)


def shot(tag):
    unreal.SystemLibrary.execute_console_command(world(), 'HighResShot %dx%d filename="%s_%s.png"' % (width, height, prefix, tag))
    unreal.log("CAPTURE shot " + tag)


STEPS = [
    (max(1.0, warmup - 12.0), setup),
    (warmup, lambda: shot("lineup")),
    (warmup + 3.0, windup_state),
    (warmup + 7.0, lambda: shot("windup")),
    (warmup + 10.0, dissolve_state),
    (warmup + 14.0, lambda: shot("dissolve")),
    (warmup + 17.0, hit_state),
    (warmup + 20.0, lambda: shot("hit")),
    (warmup + 24.0, lambda: unreal.SystemLibrary.execute_console_command(world(), "quit")),
]


def tick(delta):
    if state["i"] < len(STEPS) and time.time() - state["t0"] >= STEPS[state["i"]][0]:
        _, fn = STEPS[state["i"]]
        state["i"] += 1
        fn()


unreal.register_slate_post_tick_callback(tick)
unreal.log("CAPTURE armed: %s %dx%d warm-up %.0fs" % (prefix, width, height, warmup))
