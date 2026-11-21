"""Builds the disposable capture map /Game/Developers/EnemyShots/L_EnemyShots (a copy of L_LookTest without the twins and the
dummy, plus the 4 enemies, the Tirador projectile and the lock-on marker) for ./Scripts/capture.ps1 -Enemies. No existing map is
touched. The folder is not cooked and must not be committed; run this script again to rebuild it.
Actors carry the tags Enemy<Name>, ShotProjectile, ShotMarker; the camera carries Cam_Enemies.
"""
import unreal

SRC = "/Game/Maps/L_LookTest"
DST_DIR = "/Game/Developers/EnemyShots"
DST = DST_DIR + "/L_EnemyShots"
ENEMIES = "/Game/Characters/Enemies/"
ELL = unreal.EditorLevelLibrary
eal = unreal.EditorAssetLibrary
LINEUP = {"Brumilla": (300.0, 200.0), "Acechador": (110.0, 195.0), "Coloso": (-120.0, 180.0), "Tirador": (-330.0, 165.0)}
ROW_X = 300.0


def stencil(c):
    c.set_editor_property("render_custom_depth", True)
    c.set_editor_property("custom_depth_stencil_value", 1)


def run():
    eal.make_directory(DST_DIR)
    if not eal.does_asset_exist(DST):
        eal.duplicate_asset(SRC, DST)
    ELL.load_level(DST)
    for a in ELL.get_all_level_actors():
        label = a.get_actor_label()
        if label.startswith(("Twin", "Blade", "DummyNew", "Enemy", "Shot", "Cam_Enemies")):
            ELL.destroy_actor(a)
    for name, (y, yaw) in LINEUP.items():
        a = ELL.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(ROW_X, y, 0), unreal.Rotator(0, 0, yaw))
        c = a.skeletal_mesh_component
        c.set_skeletal_mesh_asset(unreal.load_asset("%s%s/SK_%s" % (ENEMIES, name, name)))
        idle = unreal.load_asset("%s%s/Anims/A_%s_Idle" % (ENEMIES, name, name))
        c.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
        c.set_animation(idle)
        c.set_editor_property("animation_data", unreal.SingleAnimationPlayData(anim_to_play=idle, saved_looping=True, saved_playing=True))
        stencil(c)
        a.tags = [unreal.Name("Enemy" + name)]
        a.set_actor_label("Enemy" + name)
    p = ELL.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(ROW_X + 220, -20, 60), unreal.Rotator(0, 0, 0))
    p.static_mesh_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    p.static_mesh_component.set_static_mesh(unreal.load_asset(ENEMIES + "Tirador/SM_TiradorProjectile"))
    stencil(p.static_mesh_component)
    p.tags = [unreal.Name("ShotProjectile")]
    p.set_actor_label("ShotProjectile")
    m = ELL.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(ROW_X + 220, 150, 60), unreal.Rotator(0, 0, 0))
    m.static_mesh_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    m.static_mesh_component.set_static_mesh(unreal.load_asset("/Game/Props/LockOn/SM_LockOnMarker"))
    m.set_actor_scale3d(unreal.Vector(1.0, 1.0, 1.0))
    m.tags = [unreal.Name("ShotMarker")]
    m.set_actor_label("ShotMarker")
    cam = ELL.spawn_actor_from_class(unreal.CameraActor, unreal.Vector(1150, -20, 150), unreal.Rotator(0, -4, 180))
    cam.set_actor_label("Cam_Enemies")
    cam.tags = [unreal.Name("Cam_Enemies")]
    cc = cam.get_component_by_class(unreal.CameraComponent)
    cc.set_editor_property("field_of_view", 55.0)
    cc.set_editor_property("constrain_aspect_ratio", False)
    ELL.save_current_level()
    unreal.log("MAP " + DST)


run()
