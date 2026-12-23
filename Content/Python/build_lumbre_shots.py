"""Builds the disposable review map /Game/Developers/LumbreShots/L_LumbreShots (a copy of L_LookTest with only its light,
sky, fog and post-process) with the NPCs, the props, the environment materials, the fireflies and two Blades, and fixed
cameras Cam_Npcs, Cam_Props, Cam_Env, Cam_Fireflies, Cam_Blade. No existing map is touched; the folder is not cooked and
must not be committed. Shots: capture_lumbre.py.
"""
import unreal

SRC = "/Game/Maps/L_LookTest"
DST_DIR = "/Game/Developers/LumbreShots"
DST = DST_DIR + "/L_LumbreShots"
MAT = "/Game/Materials"
ENV = MAT + "/Env/"
PROPS = "/Game/Props/Lumbre/"
ELL = unreal.EditorLevelLibrary
eal = unreal.EditorAssetLibrary


def load(path):
    asset = unreal.load_asset(path)
    if asset is None:
        raise RuntimeError("Falta " + path)
    return asset


def stencil(c):
    c.set_editor_property("render_custom_depth", True)
    c.set_editor_property("custom_depth_stencil_value", 1)


def rot(pitch=0.0, yaw=0.0, roll=0.0):
    return unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw)


def mesh(path, loc, scale=(1, 1, 1), material=None, rotation=None):
    a = ELL.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*loc), rotation or rot())
    c = a.static_mesh_component
    c.set_static_mesh(load(path))
    if material:
        for i in range(c.get_num_materials()):
            c.set_material(i, load(material))
    a.set_actor_scale3d(unreal.Vector(*scale))
    return a


def shape(name, loc, scale, material, rotation=None):
    return mesh("/Engine/BasicShapes/" + name, loc, scale, ENV + material, rotation)


def camera(tag, loc, pitch, yaw, fov):
    cam = ELL.spawn_actor_from_class(unreal.CameraActor, unreal.Vector(*loc), rot(pitch, yaw))
    cam.set_actor_label(tag)
    cam.tags = [unreal.Name(tag)]
    cc = cam.get_component_by_class(unreal.CameraComponent)
    cc.set_editor_property("field_of_view", fov)
    cc.set_editor_property("constrain_aspect_ratio", False)


def npc(name, kind, y, scale):
    a = ELL.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(0, y, 0), rot())
    c = a.skeletal_mesh_component
    c.set_skeletal_mesh_asset(load("/Game/Characters/%s/SK_%s" % (kind, kind)))
    clip = load("/Game/Characters/Shared/Anims/A_Idle")
    c.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
    c.set_animation(clip)
    c.set_editor_property("animation_data", unreal.SingleAnimationPlayData(anim_to_play=clip, saved_looping=True,
                                                                           saved_playing=True))
    if kind == "Villager":
        for slot in ("Body", "Hair", "Face"):
            c.set_material(c.get_material_index(slot), load("%s/MI_%s_%s" % (MAT, name, slot)))
    a.set_actor_scale3d(unreal.Vector(scale, scale, scale))
    stencil(c)


def run():
    eal.make_directory(DST_DIR)
    if not eal.does_asset_exist(DST):
        eal.duplicate_asset(SRC, DST)
    ELL.load_level(DST)
    keep = ("DirectionalLight", "SkyAtmosphere", "SkyLight", "ExponentialHeightFog", "PostProcessVolume", "Brush",
            "WorldSettings", "DefaultPhysicsVolume")
    for a in ELL.get_all_level_actors():
        if a.get_class().get_name() not in keep:
            ELL.destroy_actor(a)
        elif a.get_class().get_name() == "PostProcessVolume":
            s = a.get_editor_property("settings")  # bloom of the arena
            for k, v in (("bloom_intensity", 3.5), ("bloom_threshold", 0.2), ("bloom_size_scale", 8.0)):
                s.set_editor_property("override_" + k, True)
                s.set_editor_property(k, v)
            a.set_editor_property("settings", s)
    shape("Cube", (0, 4500, -50), (60, 130, 1), "MI_Env_Grass")

    # NPCs on a stone floor (Y = 0).
    shape("Cube", (0, 0, -4), (5, 8, 0.1), "MI_Env_Stone")
    for name, kind, y, scale in (("Oren", "Oren", 195, 1.03), ("Ilse", "Villager", 65, 0.98),
                                 ("Teo", "Villager", -65, 0.82), ("Mara", "Villager", -195, 0.94)):
        npc(name, kind, y, scale)
    camera("Cam_Npcs", (560, 0, 120), -2, 180, 46.0)
    camera("Cam_Faces", (210, 65, 148), -2, 180, 60.0)

    # Props (Y = 2000): a closed and an open chest (lid on its hinge), beacon on and off, the small objects.
    shape("Cube", (0, 2000, -4), (6, 10, 0.1), "MI_Env_Path")
    for y, open_deg in ((2300, 0.0), (2170, 105.0)):
        mesh(PROPS + "SM_Chest", (0, y, 0))
        mesh(PROPS + "SM_ChestLid", (-26.2, y, 40), rotation=rot(pitch=open_deg))
    mesh(PROPS + "SM_Beacon", (-60, 2030, 0))
    off = mesh(PROPS + "SM_Beacon", (-60, 1910, 0))
    c = off.static_mesh_component
    c.set_material(c.get_material_index("Glow"), load(MAT + "/MI_Lumbre_GlowOff"))
    mesh(PROPS + "SM_Spark", (70, 2040, 40), scale=(2, 2, 2))
    mesh(PROPS + "SM_Key", (70, 1960, 40), scale=(2, 2, 2), rotation=rot(yaw=90))
    mesh(PROPS + "SM_Switch", (0, 1800, 0))
    mesh(PROPS + "SM_PressurePlate", (20, 1660, 0))
    camera("Cam_Props", (620, 1990, 230), -16, 180, 56.0)

    # Environment swatches (Y = 4000..5000): a floor tile and a block per material, plus water and two trees.
    names = ("Grass", "GrassForest", "Soil", "Path", "Stone", "StoneMoss", "Wood", "WoodDark", "Plaster", "Roof", "Water")
    for i, n in enumerate(names):
        x, y = 150 - 330 * (i // 4), 4500 - 320 * (i % 4)
        shape("Plane", (x, y, 2 + 0.1 * i), (3, 3, 1), "MI_Env_" + n)
        if n != "Water":
            shape("Cube", (x - 80, y + 60, 50), (0.9, 0.9, 1.0), "MI_Env_" + n, rot(yaw=25))
    for y, leaves in ((3150, "Leaves"), (4750, "LeavesDark"), (2900, "LeavesAutumn")):
        shape("Cylinder", (-500, y, 150), (0.6, 0.6, 3.0), "MI_Env_Bark")
        shape("Sphere", (-500, y, 380), (2.6, 2.6, 2.2), "MI_Env_" + leaves)
        shape("Sphere", (-460, y + 60, 500), (1.7, 1.7, 1.5), "MI_Env_" + leaves)
    camera("Cam_Env", (900, 3950, 620), -27, 180, 66.0)

    # Fireflies (Y = 7000) in front of a dark wall of leaves.
    shape("Cube", (-800, 7000, 250), (0.5, 24, 6), "MI_Env_LeavesDark")
    shape("Cube", (0, 7000, -4), (16, 24, 0.1), "MI_Env_GrassForest")
    ns = ELL.spawn_actor_from_class(unreal.NiagaraActor, unreal.Vector(-100, 7000, 130), rot())
    ns.get_component_by_class(unreal.NiagaraComponent).set_asset(load("/Game/VFX/NS_Fireflies"))
    camera("Cam_Fireflies", (900, 7000, 170), -2, 180, 60.0)

    # Blades (Y = 9000): the new default glow (left) and the previous one, 6 (right), seen from a game-like distance.
    shape("Cube", (-300, 9000, 150), (0.5, 10, 4), "MI_Env_StoneMoss")
    old = unreal.load_asset(DST_DIR + "/MI_BladeOld")
    if old is None:
        old = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            "MI_BladeOld", DST_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    old.set_editor_property("parent", load(MAT + "/MI_Alba_Blade"))
    unreal.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(old, "Glow", 6.0)  # value before this step
    eal.save_loaded_asset(old, only_if_is_dirty=False)
    for y, mat in ((9070, load(MAT + "/MI_Alba_Blade")), (8930, old)):
        b = mesh("/Game/Props/Blade/SM_Blade", (0, y, 110), rotation=rot(roll=0, pitch=0, yaw=90))
        c = b.static_mesh_component
        c.set_material(0, mat)
        c.set_material(1, load(MAT + "/MI_Alba_Hilt"))
        stencil(c)
        e = b.static_mesh_component.static_mesh.get_bounds().box_extent
        unreal.log("BLADE extent %s" % e)
        if e.x >= e.z:  # blade along local X: stand it up
            b.set_actor_rotation(rot(pitch=90), False)
    camera("Cam_Blade", (480, 9000, 140), 0, 180, 50.0)
    ELL.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(3000, -3000, 100), rot())
    ELL.save_current_level()
    unreal.log("MAP " + DST)


run()
