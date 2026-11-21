"""Builds the two look-test maps (same scene, two graphic routes) with engine basic shapes, the final twins, their Blade and the practice dummy.

L_LookTest       route 1: Lumen + anime post-process material (bands and contour).
L_LookTest_Mat   route 2: anime shading inside the mesh materials, inverted-hull contour, no Lumen (screen-space).
"""
import math
import unreal

MAPS = "/Game/Maps"
MAT = "/Game/Materials"
SHAPES = "/Engine/BasicShapes/"
# Final twins made in Blender (Hito 2): side by side with their Blade, one looping clip each, the new dummy in front.
BLADE = "/Game/Props/Blade/SM_Blade"
DUMMY = "/Game/Props/Dummy/SM_Dummy"
ANIMS = "/Game/Characters/Shared/Anims/"
# name -> (position, yaw, clip, HeightScale from Data/Characters.csv)
TWINS = {"Alba": ((100.0, -300.0), -20.0, "A_Attack1", 1.0), "Ciro": ((100.0, -420.0), 20.0, "A_Run", 1.04)}
DUMMY_POS, DUMMY_YAW = (250.0, -480.0), 0.0

SUN_PITCH, SUN_YAW = -38.0, 160.0  # light travels towards -X and slightly to the side

mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
ELL = unreal.EditorLevelLibrary


def sun_dir_to_light():
    p, y = math.radians(SUN_PITCH), math.radians(SUN_YAW)
    f = (math.cos(p) * math.cos(y), math.cos(p) * math.sin(y), math.sin(p))
    return unreal.LinearColor(-f[0], -f[1], -f[2], 1.0)


def make_mi(name, parent, scalars=None, vectors=None):
    path = MAT + "/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        mi = unreal.load_asset(path)
    else:
        mi = tools.create_asset(name, MAT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mi.set_editor_property("parent", unreal.load_asset(MAT + "/" + parent))
    for k, v in (scalars or {}).items():
        mel.set_material_instance_scalar_parameter_value(mi, k, v)
    for k, v in (vectors or {}).items():
        mel.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(*v))
    if parent == "M_Toon":
        mel.set_material_instance_vector_parameter_value(mi, "LightDir", sun_dir_to_light())
    mel.update_material_instance(mi)
    return mi


# name -> (BaseColor, emissive colour, emissive strength)
LOOKS = {
    "Ground": ((0.05, 0.36, 0.07), (0, 0, 0), 0.0),
    "Hill": ((0.07, 0.42, 0.09), (0, 0, 0), 0.0),
    "Rock": ((0.22, 0.24, 0.38), (0, 0, 0), 0.0),
    "Trunk": ((0.22, 0.09, 0.05), (0, 0, 0), 0.0),
    "Leaves": ((0.03, 0.45, 0.12), (0, 0, 0), 0.0),
    "Crystal": ((0.05, 0.3, 0.45), (0.1, 0.9, 1.0), 6.0),
    "Bank": ((0.3, 0.22, 0.12), (0, 0, 0), 0.0),
}


def make_looks(route):
    out = {}
    parent = "M_Lit" if route == 1 else "M_Toon"
    for n, (base, em, st) in LOOKS.items():
        out[n] = make_mi("MI_%s_R%d" % (n, route), parent,
                         {"EmissiveStrength": st}, {"BaseColor": base + (1,), "EmissiveColor": em + (1,)})
    out["Outline"] = make_mi("MI_Outline", "M_Outline", {"Push": 1.0}, {"OutlineColor": (0.03, 0.02, 0.06, 1)})
    out["Water"] = unreal.load_asset(MAT + "/M_Water")
    return out


def spawn_mesh(shape, loc, scale, look, route, looks, rot=(0, 0, 0), outline=True):
    a = ELL.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*loc), unreal.Rotator(*rot))
    c = a.static_mesh_component
    c.set_mobility(unreal.ComponentMobility.STATIC)
    c.set_static_mesh(unreal.load_asset(SHAPES + shape))
    c.set_material(0, looks[look])
    a.set_actor_scale3d(unreal.Vector(*scale))
    a.set_actor_label("%s_%s" % (shape, look))
    if route == 2 and outline:
        o = ELL.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*loc), unreal.Rotator(*rot))
        oc = o.static_mesh_component
        oc.set_mobility(unreal.ComponentMobility.STATIC)
        oc.set_static_mesh(unreal.load_asset(SHAPES + shape))
        oc.set_material(0, looks["Outline"])
        oc.set_cast_shadow(False)
        o.set_actor_scale3d(unreal.Vector(*scale))
        o.set_actor_label("Outline_%s_%s" % (shape, look))
    return a


def stencil(component):
    """Custom stencil 1 marks characters: the post-process contour skips them (their hull draws the outer line)."""
    component.set_editor_property("render_custom_depth", True)
    component.set_editor_property("custom_depth_stencil_value", 1)


def spawn_twins():
    """SK_Alba and SK_Ciro (their materials come from the mesh assets) with the Light Blade on the socket weapon_r,
    stencil 1, a clip in a loop each, and the practice dummy in front. Actors carry the tags TwinAlba / TwinCiro so
    capture_shots.py can freeze a pose or change the expression. Fixed cameras: Cam_Twins, Cam_AlbaFace, Cam_CiroFace,
    Cam_AlbaFull, Cam_AlbaNape, Cam_AlbaBack, Cam_AlbaSide, Cam_AlbaHand."""
    for name, ((x, y), yaw, clip_name, scale) in TWINS.items():
        a = ELL.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(x, y, 0), unreal.Rotator(0, 0, yaw))
        c = a.skeletal_mesh_component
        c.set_skeletal_mesh_asset(unreal.load_asset("/Game/Characters/%s/SK_%s" % (name, name)))
        clip = unreal.load_asset(ANIMS + clip_name)
        c.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
        c.set_animation(clip)
        c.set_editor_property("animation_data", unreal.SingleAnimationPlayData(anim_to_play=clip, saved_looping=True, saved_playing=True))
        a.set_actor_scale3d(unreal.Vector(scale, scale, scale))
        a.tags = [unreal.Name("Twin" + name)]
        a.set_actor_label("Twin" + name)
        stencil(c)
        blade = ELL.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x, y, 100), unreal.Rotator(0, 0, 0))
        bc = blade.static_mesh_component
        bc.set_mobility(unreal.ComponentMobility.MOVABLE)
        bc.set_static_mesh(unreal.load_asset(BLADE))
        bc.set_material(0, unreal.load_asset("%s/MI_%s_Blade" % (MAT, name)))
        bc.set_material(1, unreal.load_asset("%s/MI_%s_Hilt" % (MAT, name)))
        blade.attach_to_actor(a, "weapon_r", unreal.AttachmentRule.SNAP_TO_TARGET, unreal.AttachmentRule.SNAP_TO_TARGET,
                              unreal.AttachmentRule.SNAP_TO_TARGET, False)
        blade.tags = [unreal.Name("TwinBlade" + name)]
        blade.set_actor_label("Blade" + name)
        stencil(bc)
        unreal.log("TWIN %s clip %s socket weapon_r at %s, blade relative %s" % (
            name, clip_name, c.get_socket_location("weapon_r"), blade.root_component.relative_location))
    dx, dy = DUMMY_POS
    d = ELL.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(dx, dy, 0), unreal.Rotator(0, 0, DUMMY_YAW))
    d.static_mesh_component.set_static_mesh(unreal.load_asset(DUMMY))
    d.set_actor_label("DummyNew")
    # Cameras. Looking towards -X, +Y is on the left of the picture.
    spawn_close_camera("Twins", (640, -360, 120), (0, -1, 180), 50.0)
    for name, ((x, y), yaw, _clip, scale) in TWINS.items():
        fwd = (math.cos(math.radians(yaw)), math.sin(math.radians(yaw)))
        spawn_close_camera(name + "Face", (x + fwd[0] * 120, y + fwd[1] * 120, 152 * scale), (0, -2, yaw + 180), 36.0)
    (x, y), yaw = TWINS["Alba"][0], TWINS["Alba"][1]
    fwd = (math.cos(math.radians(yaw)), math.sin(math.radians(yaw)))
    spawn_close_camera("AlbaFull", (x + fwd[0] * 300, y + fwd[1] * 300, 90), (0, -1, yaw + 180), 58.0)
    # From behind (nape and hair ribbon) and a three-quarter rear side view (cape in A_Hurt).
    spawn_close_camera("AlbaNape", (x - fwd[0] * 95, y - fwd[1] * 95, 150), (0, -4, yaw), 34.0)
    # Game-like view from behind and above (the nape in the hit 3 screenshot of the game), close version.
    spawn_close_camera("AlbaBack", (x - fwd[0] * 190, y - fwd[1] * 190, 215), (0, -24, yaw), 30.0)
    side = math.radians(yaw + 125.0)
    spawn_close_camera("AlbaSide", (x + math.cos(side) * 280, y + math.sin(side) * 280, 100), (0, -2, yaw + 125.0 + 180.0), 50.0)
    spawn_close_camera("AlbaHand", (x + fwd[0] * 190, y + fwd[1] * 190, 105), (0, -6, yaw + 180), 40.0)


def spawn_close_camera(tag, loc, rot, fov=40.0):
    cam = ELL.spawn_actor_from_class(unreal.CameraActor, unreal.Vector(*loc), unreal.Rotator(*rot))
    cam.set_actor_label("Cam_" + tag)
    cam.tags = [unreal.Name("Cam_" + tag)]
    cc = cam.get_component_by_class(unreal.CameraComponent)
    cc.set_editor_property("field_of_view", fov)
    cc.set_editor_property("constrain_aspect_ratio", False)


def spawn_light_and_sky(route):
    sun = ELL.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 500), unreal.Rotator(0, SUN_PITCH, SUN_YAW))
    sun.root_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    lc = sun.get_component_by_class(unreal.DirectionalLightComponent)
    lc.set_editor_property("intensity", 10.0)
    lc.set_editor_property("light_color", unreal.Color(255, 240, 215, 255))
    lc.set_editor_property("atmosphere_sun_light", True)
    lc.set_editor_property("cast_shadows", True)
    sun.set_actor_label("Sun")

    ELL.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0)).set_actor_label("SkyAtmosphere")
    sky = ELL.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 300))
    sky.root_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    sky.get_component_by_class(unreal.SkyLightComponent).set_editor_property("real_time_capture", True)
    sky.set_actor_label("SkyLight")

    fog = ELL.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 100))
    fc = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
    fc.set_editor_property("fog_density", 0.012)
    fc.set_editor_property("fog_height_falloff", 0.25)
    fc.set_editor_property("start_distance", 800.0)
    fc.set_editor_property("fog_inscattering_luminance", unreal.LinearColor(0.55, 0.7, 1.0, 1.0))
    fc.set_editor_property("enable_volumetric_fog", True)
    fc.set_editor_property("volumetric_fog_distance", 6000.0)
    fog.set_actor_label("Fog")


def spawn_post(route, looks):
    ppv = ELL.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0))
    ppv.set_editor_property("unbound", True)
    s = ppv.get_editor_property("settings")

    def put(name, value):
        s.set_editor_property("override_" + name, True)
        s.set_editor_property(name, value)

    gi = unreal.DynamicGlobalIlluminationMethod.LUMEN if route == 1 else unreal.DynamicGlobalIlluminationMethod.NONE
    rf = unreal.ReflectionMethod.LUMEN if route == 1 else unreal.ReflectionMethod.SCREEN_SPACE
    put("dynamic_global_illumination_method", gi)
    put("reflection_method", rf)
    # Fixed exposure so both routes are comparable.
    put("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL)
    put("auto_exposure_bias", 7.5)
    # Safety defaults: motion blur, chromatic aberration, grain and vignette off.
    put("motion_blur_amount", 0.0)
    put("scene_fringe_intensity", 0.0)
    put("film_grain_intensity", 0.0)
    put("vignette_intensity", 0.0)
    put("bloom_intensity", 0.5)
    if route == 1:
        wb = unreal.WeightedBlendables(array=[unreal.WeightedBlendable(weight=1.0, object=unreal.load_asset(MAT + "/M_PP_Anime"))])
        s.set_editor_property("weighted_blendables", wb)
    ppv.set_editor_property("settings", s)
    ppv.set_actor_label("PostProcess_Route%d" % route)


def build_scene(route):
    looks = make_looks(route)
    spawn_light_and_sky(route)
    spawn_post(route, looks)

    # Terrain: base plus soft mounds.
    spawn_mesh("Cube", (0, 0, -50), (90, 90, 1), "Ground", route, looks, outline=False)
    spawn_mesh("Sphere", (-1500, 1300, -40), (18, 14, 2.6), "Hill", route, looks, outline=False)
    spawn_mesh("Sphere", (-1200, -1700, -30), (20, 12, 2.0), "Hill", route, looks, outline=False)
    spawn_mesh("Sphere", (-2600, 100, -20), (30, 22, 4.0), "Hill", route, looks, outline=False)
    # Rocks.
    spawn_mesh("Sphere", (-300, 120, 45), (1.7, 1.3, 1.1), "Rock", route, looks, rot=(0, 0, 25))
    spawn_mesh("Sphere", (-200, 250, 25), (0.9, 0.8, 0.6), "Rock", route, looks, rot=(0, 0, -15))
    spawn_mesh("Cube", (-700, 650, 40), (1.1, 0.9, 0.9), "Rock", route, looks, rot=(8, 12, 40))
    # Trees.
    for tx, ty, k in ((-500, -380, 1.0), (-1100, 600, 1.3), (-800, -1100, 1.15)):
        spawn_mesh("Cylinder", (tx, ty, 175 * k), (0.45 * k, 0.45 * k, 3.5 * k), "Trunk", route, looks)
        spawn_mesh("Sphere", (tx, ty, 440 * k), (3.0 * k, 3.0 * k, 2.6 * k), "Leaves", route, looks)
        spawn_mesh("Sphere", (tx + 40, ty - 30, 600 * k), (2.0 * k, 2.0 * k, 1.8 * k), "Leaves", route, looks)
    # Emissive crystals (cluster) with a matching light so the scene reads the glow.
    for dx, dy, h, tilt in ((-60, 360, 2.0, (6, 0, 0)), (20, 440, 1.3, (-12, 10, 0)), (-130, 430, 1.1, (10, -8, 0))):
        spawn_mesh("Cone", (dx, dy, 50 * h), (0.55, 0.55, h), "Crystal", route, looks, rot=tilt)
    cl = ELL.spawn_actor_from_class(unreal.PointLight, unreal.Vector(-60, 380, 140))
    cl.root_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    pc = cl.get_component_by_class(unreal.PointLightComponent)
    pc.set_editor_property("intensity", 30.0)
    pc.set_editor_property("light_color", unreal.Color(70, 220, 255, 255))
    pc.set_editor_property("attenuation_radius", 350.0)
    cl.set_actor_label("CrystalLight")
    # Pond: bank ring plus water surface.
    spawn_mesh("Cylinder", (-450, -500, 1.5), (9.0, 9.0, 0.03), "Bank", route, looks, outline=False)
    w = ELL.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(-450, -500, 4), unreal.Rotator(0, 0, 0))
    w.static_mesh_component.set_static_mesh(unreal.load_asset(SHAPES + "Cylinder"))
    w.static_mesh_component.set_material(0, looks["Water"])
    w.static_mesh_component.set_cast_shadow(False)
    w.set_actor_scale3d(unreal.Vector(7.6, 7.6, 0.03))
    w.set_actor_label("Water")

    spawn_twins()

    # Fixed camera (never moves): auto-activated for player 0.
    cam = ELL.spawn_actor_from_class(unreal.CameraActor, unreal.Vector(720, -360, 150), unreal.Rotator(0, -3, 180))
    cam.set_actor_label("Cam_Hero")
    cc = cam.get_component_by_class(unreal.CameraComponent)
    cc.set_editor_property("field_of_view", 58.0)
    cc.set_editor_property("constrain_aspect_ratio", False)
    cam.set_editor_property("auto_activate_for_player", unreal.AutoReceiveInput.PLAYER0)
    unreal.log("CAM auto=" + str(cam.get_editor_property("auto_activate_for_player")))
    # The other cameras (Cam_Twins, Cam_AlbaFace...) are selected by tag with ./Scripts/capture.ps1 -Camera and never auto-activated.
    ELL.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(900, -300, 100), unreal.Rotator(0, 0, 162)).set_actor_label("Start")


def build_map(name, route):
    unreal.EditorAssetLibrary.make_directory(MAPS)
    path = MAPS + "/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        # Regenerate our own map in place: remove only the actors this script spawns.
        ELL.load_level(path)
        keep = ("Brush", "WorldSettings", "DefaultPhysicsVolume")
        for a in ELL.get_all_level_actors():
            if a.get_class().get_name() not in keep:
                ELL.destroy_actor(a)
    else:
        ELL.new_level(path)
    build_scene(route)
    ELL.save_current_level()
    unreal.log("MAP " + path)


def run():
    build_map("L_LookTest", 1)
    build_map("L_LookTest_Mat", 2)
    unreal.EditorAssetLibrary.save_directory(MAT, only_if_is_dirty=True, recursive=True)


run()
