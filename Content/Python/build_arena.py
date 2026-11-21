"""Builds /Game/Maps/L_Arena (the combat clearing) from Data/Arena.json: ground, blocks by kind, light and sky, anime post-process
volume (route 1: Lumen + post-process material, the same safety defaults as the look-test maps), PlayerStart, enemy spawn points
and a built NavMesh. Run: ./Scripts/import.ps1 -Script build_arena.py   (it rebuilds the map in place; nothing else is touched).

Actors and tags:
  PlayerStart            at playerStart of the JSON (Z = 100)
  TargetPoint "Spawn_Sxx"  tags EnemySpawn + Spawn<index> (index = order in spawnPoints, 0-based)
  NavMeshBoundsVolume    covers the clearing; RecastNavMesh built and saved, agent radius 95 cm (the Colossus; the 45 cm Brumilla fits too)
  StaticMeshActor "Block_Bxx"  one per block (kind in the tag Kind_<kind>); "bound" blocks are invisible with collision
  CameraActor Cam_ArenaTop / Cam_ArenaPlayer  fixed cameras for capture.ps1-style shots (never auto-activated)
The practice dummy is not placed (the code creates it when needed). Units: centimetres, see _units in the JSON.
"""
import json
import os
import subprocess
import tempfile
import time
import unreal

MAPS = "/Game/Maps"
MAP = MAPS + "/L_Arena"
MAT = "/Game/Materials"
SHAPES = "/Engine/BasicShapes/"
NAV_AGENT_RADIUS = 95.0
NAV_AGENT_HEIGHT = 200.0

# The sun travels towards +X and +Y (the player starts looking at +X): the faces the player sees are partly lit and shadows fall ahead.
SUN_PITCH, SUN_YAW = -42.0, 60.0

ELL = unreal.EditorLevelLibrary

# kind -> (shape, material instance of build_looktest.py route 1)
KINDS = {
    "wall": ("Cube", "MI_Bank_R1"),
    "pillar": ("Cube", "MI_Rock_R1"),
    "ruin": ("Cube", "MI_Rock_R1"),
    "prop": ("Cube", "MI_Rock_R1"),
    "bound": ("Cube", None),
}

# Bloom (screen-space). The Light Blade is a thin bright edge: it needs a wide, strong bloom to read as a halo at 4K, while the
# amber projectile and the enemy windup glow (emission about 12) must keep their colour, so the bloom is strong but not white-clipping (tested at 4K).
BLOOM = {
    "bloom_method": unreal.BloomMethod.BM_SOG,
    "bloom_intensity": 3.5,
    "bloom_threshold": 0.2,  # never negative: -1 (whole image) blurred the dark top of the sky into a wide dark band
    "bloom_size_scale": 8.0,
}


def load_data():
    path = os.path.join(unreal.Paths.project_dir(), "Data", "Arena.json")
    with open(path, "r", encoding="utf-8") as f:
        data = json.load(f)
    half = float(data["halfSize"])
    assert half > 0
    for b in data["blocks"]:
        assert b["kind"] in KINDS or b["kind"] in ("tree", "crack"), "unknown kind " + b["kind"]
        assert b["halfX"] > 0 and b["halfY"] > 0 and b["height"] > 0, b["id"]
    return data


def spawn_light_and_sky():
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
    skc = sky.get_component_by_class(unreal.SkyLightComponent)
    skc.set_editor_property("real_time_capture", True)
    skc.set_editor_property("intensity", 1.6)
    sky.set_actor_label("SkyLight")

    fog = ELL.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 100))
    fc = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
    fc.set_editor_property("fog_density", 0.012)
    fc.set_editor_property("fog_height_falloff", 0.25)
    fc.set_editor_property("start_distance", 1500.0)
    fc.set_editor_property("fog_inscattering_luminance", unreal.LinearColor(0.55, 0.7, 1.0, 1.0))
    fc.set_editor_property("enable_volumetric_fog", True)
    fc.set_editor_property("volumetric_fog_distance", 6000.0)
    fog.set_actor_label("Fog")


def spawn_post():
    ppv = ELL.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0))
    ppv.set_editor_property("unbound", True)
    s = ppv.get_editor_property("settings")

    def put(name, value):
        s.set_editor_property("override_" + name, True)
        s.set_editor_property(name, value)

    put("dynamic_global_illumination_method", unreal.DynamicGlobalIlluminationMethod.LUMEN)
    put("reflection_method", unreal.ReflectionMethod.LUMEN)
    put("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL)
    put("auto_exposure_bias", 7.5)
    # Safety defaults (QUALITY.md 3): motion blur, chromatic aberration, grain and vignette off.
    put("motion_blur_amount", 0.0)
    put("scene_fringe_intensity", 0.0)
    put("film_grain_intensity", 0.0)
    put("vignette_intensity", 0.0)
    for k, v in BLOOM.items():
        try:
            put(k, v)
        except Exception as e:  # property name differs between engine versions: log it, keep going
            unreal.log_warning("BLOOM property %s not set: %s" % (k, e))
    wb = unreal.WeightedBlendables(array=[unreal.WeightedBlendable(weight=1.0, object=unreal.load_asset(MAT + "/M_PP_Anime"))])
    s.set_editor_property("weighted_blendables", wb)
    ppv.set_editor_property("settings", s)
    ppv.set_actor_label("PostProcess_Arena")


def spawn_block(b):
    kind = b["kind"]
    tag = unreal.Name("Kind_" + kind)
    if kind == "crack":
        unreal.log_warning("Arena block %s kind crack is not placed (decal, not a block)" % b["id"])
        return
    if kind == "tree":
        # Trunk plus two leaf spheres, like the look-test trees; the trunk is the collision.
        x, y, h = float(b["X"]), float(b["Y"]), float(b["height"])
        r = max(float(b["halfX"]), float(b["halfY"])) * 2.0 / 100.0
        parts = (("Cylinder", "MI_Trunk_R1", (x, y, h * 0.5), (r, r, h / 100.0)),
                 ("Sphere", "MI_Leaves_R1", (x, y, h + 80), (r * 5.0, r * 5.0, r * 4.0)))
        for shape, mat, loc, sc in parts:
            a = ELL.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*loc), unreal.Rotator(0, 0, 0))
            c = a.static_mesh_component
            c.set_mobility(unreal.ComponentMobility.STATIC)
            c.set_static_mesh(unreal.load_asset(SHAPES + shape))
            c.set_material(0, unreal.load_asset(MAT + "/" + mat))
            a.set_actor_scale3d(unreal.Vector(*sc))
            a.set_actor_label("Block_%s_%s" % (b["id"], shape))
            a.tags = [tag]
        return
    shape, mat = KINDS[kind]
    a = ELL.spawn_actor_from_class(unreal.StaticMeshActor,
                                   unreal.Vector(float(b["X"]), float(b["Y"]), float(b["height"]) * 0.5), unreal.Rotator(0, 0, 0))
    c = a.static_mesh_component
    c.set_mobility(unreal.ComponentMobility.STATIC)
    c.set_static_mesh(unreal.load_asset(SHAPES + shape))
    if mat:
        c.set_material(0, unreal.load_asset(MAT + "/" + mat))
    else:
        c.set_visibility(False)
        c.set_cast_shadow(False)
        a.set_actor_hidden_in_game(True)
    # BasicShapes cube is 100 cm: full size = 2 * half.
    a.set_actor_scale3d(unreal.Vector(float(b["halfX"]) * 2 / 100.0, float(b["halfY"]) * 2 / 100.0, float(b["height"]) / 100.0))
    a.set_actor_label("Block_" + b["id"])
    a.tags = [tag]


def spawn_nav(half):
    # Volume (the brush is 200 cm by default): covers the clearing, from below the floor to 10 m.
    side = (half + 100.0) * 2.0 / 200.0
    vol = ELL.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(0, 0, 400))
    vol.set_actor_scale3d(unreal.Vector(side, side, 5.0))
    vol.set_actor_label("NavBounds_Arena")
    # The RecastNavMesh actor is created and built in phase 2 (navmesh_phase), see below.


def build_scene(data):
    half = float(data["halfSize"])
    spawn_light_and_sky()
    spawn_post()
    # Ground: a 100 cm cube flattened, top at Z = 0, a little wider than the walls.
    g = ELL.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, -50), unreal.Rotator(0, 0, 0))
    g.static_mesh_component.set_mobility(unreal.ComponentMobility.STATIC)
    g.static_mesh_component.set_static_mesh(unreal.load_asset(SHAPES + "Cube"))
    g.static_mesh_component.set_material(0, unreal.load_asset(MAT + "/MI_Ground_R1"))
    g.set_actor_scale3d(unreal.Vector((half + 300) * 2 / 100.0, (half + 300) * 2 / 100.0, 1.0))
    g.set_actor_label("Ground")
    for b in data["blocks"]:
        spawn_block(b)
    ps = data["playerStart"]
    ELL.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(float(ps["X"]), float(ps["Y"]), 100),
                               unreal.Rotator(0, 0, float(ps.get("YawDegrees", 0)))).set_actor_label("PlayerStart")
    for i, p in enumerate(data["spawnPoints"]):
        t = ELL.spawn_actor_from_class(unreal.TargetPoint, unreal.Vector(float(p["X"]), float(p["Y"]), 0))
        t.tags = [unreal.Name("EnemySpawn"), unreal.Name("Spawn%d" % i)]
        t.set_actor_label("Spawn_" + p["id"])
    spawn_nav(half)
    top = ELL.spawn_actor_from_class(unreal.CameraActor, unreal.Vector(0, 0, 5200), unreal.Rotator(0, -90, 0))
    top.set_actor_label("Cam_ArenaTop")
    top.tags = [unreal.Name("Cam_ArenaTop")]
    cam2 = ELL.spawn_actor_from_class(unreal.CameraActor, unreal.Vector(float(ps["X"]) - 450, float(ps["Y"]), 300), unreal.Rotator(0, -18, 0))
    cam2.set_actor_label("Cam_ArenaPlayer")
    cam2.tags = [unreal.Name("Cam_ArenaPlayer")]
    cam3 = ELL.spawn_actor_from_class(unreal.CameraActor, unreal.Vector(float(ps["X"]) - 450, float(ps["Y"]), 300), unreal.Rotator(0, 0, 0))
    cam3.set_actor_label("Cam_ArenaHorizon")
    cam3.tags = [unreal.Name("Cam_ArenaHorizon")]
    for c in (top, cam2, cam3):
        cc = c.get_component_by_class(unreal.CameraComponent)
        cc.set_editor_property("field_of_view", 60.0)
        cc.set_editor_property("constrain_aspect_ratio", False)


def check_nav(data):
    world = ELL.get_editor_world()
    ok = 0
    pts = [("PlayerStart", data["playerStart"])] + [(p["id"], p) for p in data["spawnPoints"]]
    for name, p in pts:
        loc = unreal.Vector(float(p["X"]), float(p["Y"]), 50)
        res = unreal.NavigationSystemV1.project_point_to_navigation(world, loc, None, None, unreal.Vector(30, 30, 150))
        on = bool(res[0]) if isinstance(res, (tuple, list)) else bool(res)
        ok += 1 if on else 0
        unreal.log("NAVCHECK %s (%s,%s) onNavMesh=%s %s" % (name, p["X"], p["Y"], on, res))
    unreal.log("NAVCHECK %d of %d points on NavMesh" % (ok, len(pts)))
    return ok


def navmesh_phase():
    """Runs inside the full editor (started by phase 1, no render): the navigation data actor is only created and built while the
    editor ticks, which the commandlet never does. Loads the saved map, rebuilds navigation, checks the points and saves."""
    data = load_data()
    ELL.load_level(MAP)
    world = ELL.get_editor_world()
    state = {"t0": time.time(), "asked": False, "done": False}

    def finish(code):
        state["done"] = True
        state["quit_at"] = time.time() + 2.0

    def tick(delta):
        if state["done"]:
            if state.get("quit_at") and time.time() >= state["quit_at"]:
                state["quit_at"] = None
                unreal.SystemLibrary.execute_console_command(world, "QUIT_EDITOR")
            return
        now = time.time() - state["t0"]
        if now > 150.0:
            unreal.log_error("ARENA NAV timeout: the navigation was not built")
            finish(1)
            return
        if not state["asked"] and now > 3.0:
            state["asked"] = True
            unreal.SystemLibrary.execute_console_command(world, "RebuildNavigation")
            unreal.log("ARENA NAV RebuildNavigation requested")
            return
        navs = [a for a in ELL.get_all_level_actors() if a.get_class().get_name() == "RecastNavMesh"]
        if state["asked"] and now > 8.0 and navs and not unreal.NavigationSystemV1.is_navigation_being_built(world):
            state["done"] = True  # saving can tick again: do not re-enter
            ok = check_nav(data)
            if ok != 1 + len(data["spawnPoints"]):
                unreal.log_error("ARENA NAV: %d points are not on the NavMesh" % (1 + len(data["spawnPoints"]) - ok))
            ELL.save_current_level()
            unreal.log("ARENA NAV saved, recast actors: %d" % len(navs))
            finish(0)

    unreal.register_slate_post_tick_callback(tick)


def launch_navmesh_phase():
    """Phase 1 ends here (commandlet): starts the editor without render for phase 2 and waits for it."""
    exe = os.path.join(unreal.Paths.engine_dir(), "Binaries", "Win64", "UnrealEditor.exe")
    project = unreal.Paths.convert_relative_path_to_full(unreal.Paths.get_project_file_path())
    script = os.path.abspath(__file__).replace("\\", "/")
    log = os.path.join(tempfile.gettempdir(), "arena_nav.log")
    env = dict(os.environ, CENIZA_ARENA_NAV="1")
    cmd = [exe, project, "-nullrhi", "-nosplash", "-NoSound", "-unattended", "-nohmd", "-abslog=" + log, "-ExecCmds=py " + script]
    unreal.log("ARENA phase 2 (navigation): " + " ".join(cmd))
    p = subprocess.Popen(cmd, env=env)
    try:
        code = p.wait(timeout=400)
    except subprocess.TimeoutExpired:
        p.kill()
        unreal.log_error("ARENA phase 2 did not finish in time")
        return
    found_ok = False
    with open(log, "r", encoding="utf-8", errors="replace") as f:
        for line in f:
            if "NAVCHECK" in line or "ARENA NAV" in line:
                unreal.log(line.strip())
                found_ok = found_ok or "ARENA NAV saved" in line
    if not found_ok:
        unreal.log_error("ARENA phase 2 did not report a saved NavMesh (editor exit code %s, log %s)" % (code, log))


def run():
    if os.environ.get("CENIZA_ARENA_NAV") == "1":
        navmesh_phase()
        return
    data = load_data()
    unreal.EditorAssetLibrary.make_directory(MAPS)
    if unreal.EditorAssetLibrary.does_asset_exist(MAP):
        # Regenerate our own map in place: remove only what this script spawns.
        ELL.load_level(MAP)
        keep = ("Brush", "WorldSettings", "DefaultPhysicsVolume")
        for a in ELL.get_all_level_actors():
            if a.get_class().get_name() not in keep:
                ELL.destroy_actor(a)
    else:
        ELL.new_level(MAP)
    build_scene(data)
    ELL.save_current_level()
    unreal.log("MAP " + MAP + " (phase 1: geometry saved)")
    launch_navmesh_phase()


run()
