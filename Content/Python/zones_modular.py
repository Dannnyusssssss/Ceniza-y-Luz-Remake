"""Shared helpers of the Swamp and the Cave (no side effects on import): instanced placement, borders around the water and
the cracks, the ground with holes and the sun, sky, fog and post-process of the two zones. Used by zones_swamp.py and
zones_cave.py, for the test corners and later for the maps."""
import math

import unreal

import zones_common
from zones_common import ELL, eal, load, rot, screen_colour

ENV = zones_common.ENV
MAT = zones_common.MAT
GROUND_MESHES = "/Game/Maps/Meshes/SM_Ground_"  # + zone id; the test corners keep their own in Developers
# Made by build_zone_materials.py: the faceted gem, the floating halo and the shaft of light of prisms and shrines.
GEM = "/Game/Props/Zones/SM_ZoneGem"
HALO = "/Game/Props/Zones/SM_ZoneHalo"
BEAM = "/Game/Props/Zones/SM_ZoneBeam"
INK = "/Game/Materials/MI_OutlineProp_Ink"


def solid(lv, path, x, y, z=0.0, yaw=0.0, ident="", kind="Scenery", skin=None, outline=True):
    """A single blocking actor (the root of an element the game talks to), with a dark ink contour."""
    a = lv.mesh(path, (x, y, z), rotation=rot(yaw=yaw), ident=ident, kind=kind)
    c = a.static_mesh_component
    c.set_collision_profile_name("BlockAll")
    for name, material in sorted((skin or {}).items()):
        index = c.get_material_index(name)
        if index >= 0:
            c.set_material(index, load(material))
    if outline:
        c.set_editor_property("overlay_material", load(INK))
    return a


def piece(lv, parent, ident, state, path, loc, yaw=0.0, scale=1.0, skin=None, hidden=None):
    """An extra piece of an element, without collision or shadow, tagged [Part, ident] plus the state ("Lit", "Unlit",
    "Whole", "Shard" or None). hidden = saved hidden in game (by default, the "Lit" pieces): the game only changes the
    visibility."""
    s = scale if isinstance(scale, (tuple, list)) else (scale, scale, scale)
    a = lv.mesh(path, loc, s, rotation=rot(yaw=yaw), ident=ident, parent=parent, collide=False, shadow=False)
    c = a.static_mesh_component
    for name, material in sorted((skin or {}).items()):
        index = c.get_material_index(name)
        if index >= 0:
            c.set_material(index, load(material))
    mark(a, state, hidden)
    return a


def mark(actor, state, hidden=None):
    if state:
        actor.tags = list(actor.tags) + [unreal.Name(state)]
    if state == "Lit" if hidden is None else hidden:
        actor.set_actor_hidden_in_game(True)


def lamp(lv, parent, ident, state, loc, colour, candelas, radius, hidden=None):
    """A small light that belongs to a part: same tags and visibility as its pieces."""
    lv.light(loc, colour, candelas, radius, ident=ident, parent=parent)
    lights = [a for a in parent.get_attached_actors() if isinstance(a, unreal.PointLight)]
    mark(max(lights, key=lambda a: int(a.get_actor_label().rsplit("__", 1)[1])), state, hidden)


def light_up(root):
    """Shows a torch or a prism as lit (test corners only: in the maps the game does it)."""
    for a in root.get_attached_actors():
        tags = [str(t) for t in a.tags]
        if "Lit" in tags or "Unlit" in tags:
            a.set_actor_hidden_in_game("Unlit" in tags)


class Batch:
    """Collects the transforms of repeated meshes and places each one as a single instanced component."""

    def __init__(self, lv):
        self.lv = lv
        self.items = {}

    def add(self, path, x, y, z=0.0, yaw=0.0, scale=1.0, **options):
        """options: collide, shadow, cull, material_slot_overrides (skin) and thin; the same for all copies of a key."""
        key = (path, tuple(sorted((k, repr(v)) for k, v in options.items())))
        entry = self.items.setdefault(key, (path, options, []))
        s = scale if isinstance(scale, (tuple, list)) else (scale, scale, scale)
        entry[2].append(unreal.Transform(location=unreal.Vector(x, y, z), rotation=rot(yaw=yaw), scale=unreal.Vector(*s)))

    def flush(self):
        for path, options, transforms in self.items.values():
            options = dict(options)
            thin = options.pop("thin", False)
            place = self.lv.thinned if thin else self.lv.instances
            place(path, transforms, "Scenery", **options)
        self.items = {}


def around(batch, rect, straight, corner, z=0.0, **options):
    """Modular border on the edge of a rectangle (x0, x1, y0, y1), void or water towards the inside (docs/ART.md):
    a corner at each vertex (100 cm along each side) and, between them, as many 200 cm runs as fit, stretched along X."""
    x0, x1, y0, y1 = rect
    for x, y, yaw in ((x0, y0, 0.0), (x1, y0, 90.0), (x1, y1, 180.0), (x0, y1, -90.0)):
        batch.add(corner, x, y, z, yaw, **options)
    n = 0
    sides = ((x1 - x0, (x0, y0), (1, 0), 0.0), (y1 - y0, (x1, y0), (0, 1), 90.0),
             (x1 - x0, (x1, y1), (-1, 0), 180.0), (y1 - y0, (x0, y1), (0, -1), -90.0))
    for length, start, along, yaw in sides:
        free = length - 200.0
        if free < 1.0:
            continue
        count = max(1, int(round(free / 200.0)))
        step = free / count
        for i in range(count):
            t = 100.0 + step * (i + 0.5)
            batch.add(straight[n % len(straight)], start[0] + along[0] * t, start[1] + along[1] * t, z, yaw,
                      (step / 200.0, 1.0, 1.0), **options)
            n += 1


def ground_with_holes(path, material, bounds, holes, height=lambda x, y: 0.0, cell=100.0, depth=-150.0):
    """Ground mesh over bounds (x0, x1, y0, y1) with rectangular holes, closed underneath and around every edge (an open
    sheet gets a broken distance field). Collision is the mesh itself."""
    x0, x1, y0, y1 = bounds

    def lines(lo, hi, edges):
        n = int(math.ceil((hi - lo) / cell))
        out = sorted({lo + (hi - lo) * i / n for i in range(n + 1)} | {e for e in edges if lo < e < hi})
        kept = [out[0]]
        for v in out[1:]:
            if v - kept[-1] > 1.0:
                kept.append(v)
            elif v in edges:
                kept[-1] = v
        return kept

    xs = lines(x0, x1, {h[i] for h in holes for i in (0, 1)})
    ys = lines(y0, y1, {h[i] for h in holes for i in (2, 3)})

    def solid(i, j):
        if not (0 <= i < len(xs) - 1 and 0 <= j < len(ys) - 1):
            return False
        cx, cy = (xs[i] + xs[i + 1]) / 2.0, (ys[j] + ys[j + 1]) / 2.0
        return not any(h[0] < cx < h[1] and h[2] < cy < h[3] for h in holes)

    if eal.does_asset_exist(path):
        mesh = load(path)
    else:
        folder, name = path.rsplit("/", 1)
        mesh = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.StaticMesh, None)
    desc = mesh.create_static_mesh_description()
    group = desc.create_polygon_group()
    slots = mesh.get_editor_property("static_materials")
    slot = slots[0].get_editor_property("material_slot_name") if slots else mesh.add_material(load(material))
    desc.set_polygon_group_material_slot_name(group, slot)
    cache = {}

    def vertex(key, x, y, z):
        v = cache.get(key)
        if v is None:
            v = cache[key] = desc.create_vertex()
            desc.set_vertex_position(v, unreal.Vector(x, y, z))
        return v

    def top(i, j):
        return vertex(("t", i, j), xs[i], ys[j], height(xs[i], ys[j]))

    def low(i, j):
        return vertex(("l", i, j), xs[i], ys[j], depth)

    def triangle(a, b, c):
        corners = []
        for v in (a, b, c):
            vi = desc.create_vertex_instance(v)
            p = desc.get_vertex_position(v)
            desc.set_vertex_instance_uv(vi, unreal.Vector2D(p.x / 200.0, p.y / 200.0), 0)
            corners.append(vi)
        desc.create_triangle(group, corners)

    def wall(i0, j0, i1, j1):
        a, b, c, d = top(i0, j0), top(i1, j1), low(i1, j1), low(i0, j0)
        triangle(a, b, c)
        triangle(a, c, d)

    for i in range(len(xs) - 1):
        for j in range(len(ys) - 1):
            if not solid(i, j):
                continue
            triangle(top(i, j), top(i, j + 1), top(i + 1, j + 1))
            triangle(top(i, j), top(i + 1, j + 1), top(i + 1, j))
            triangle(low(i, j), low(i + 1, j + 1), low(i, j + 1))
            triangle(low(i, j), low(i + 1, j), low(i + 1, j + 1))
            if not solid(i, j - 1):
                wall(i, j, i + 1, j)
            if not solid(i + 1, j):
                wall(i + 1, j, i + 1, j + 1)
            if not solid(i, j + 1):
                wall(i + 1, j + 1, i, j + 1)
            if not solid(i - 1, j):
                wall(i, j + 1, i, j)
    mesh.build_from_static_mesh_descriptions([desc], fast_build=False)
    library = unreal.EditorStaticMeshLibrary
    settings = library.get_lod_build_settings(mesh, 0)
    settings.set_editor_property("recompute_normals", True)
    settings.set_editor_property("recompute_tangents", True)
    library.set_lod_build_settings(mesh, 0, settings)
    mesh.get_editor_property("body_setup").set_editor_property(
        "collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    eal.save_asset(path, only_if_is_dirty=False)
    return path


# ---------------------------------------------------------------------------
# Light and atmosphere
# ---------------------------------------------------------------------------

# Swamp: a low, pale sun through a teal overcast and two layers of exponential fog, like the Forest. Cave: no sun gets in;
# a soft directional fill stands for the light of the crystals (walls and roof cast no shadow) over a violet ambient.
MOODS = {
    "Cienaga": {
        "sun": ((-42.0, 35.0), (240, 240, 210), 10.5, 3.0), "fill": ((-28.0, -140.0), (196, 212, 204), 1.8), "sky": (4.2, (228, 236, 224)),
        "dome": "MI_Sky_Cienaga", "fog": (0.07, 600.0, "5e918c", 0.17, 0.9), "low_fog": (0.45, 3.0, -100.0), "bloom": 1.6,
    },
    "Cueva": {
        "sun": ((-55.0, -112.0), (236, 234, 228), 8.5, 4.0), "fill": ((-30.0, 60.0), (208, 214, 222), 2.9),
        "sky": (4.1, (222, 224, 226)), "dome": "MI_Sky_Cueva", "fog": (0.012, 1500.0, "1a1e24", 0.02, 0.85),
        "low_fog": None, "bloom": 1.7,
        # neutral shadows instead of the violet ones, and the light on the characters
        "post": ("/MI_PP_Anime_Cueva", "/M_PP_CharLight"),
    },
}


def light_and_post(zone_id):
    mood = MOODS[zone_id]
    (pitch, yaw), sun_color, intensity, sun_size = mood["sun"]
    sun = ELL.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 500), rot(pitch, yaw))
    sun.root_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    lc = sun.get_component_by_class(unreal.DirectionalLightComponent)
    lc.set_editor_property("intensity", intensity)
    lc.set_editor_property("light_color", unreal.Color(r=sun_color[0], g=sun_color[1], b=sun_color[2], a=255))
    lc.set_editor_property("light_source_angle", sun_size)
    lc.set_editor_property("atmosphere_sun_light", False)
    lc.set_editor_property("cast_shadows", True)
    sun.set_actor_label("Sun")
    if mood["fill"]:  # second soft direction, without shadows: the walls facing away from the first one keep their shapes
        (pitch, yaw), colour, intensity = mood["fill"]
        fill = ELL.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 500), rot(pitch, yaw))
        fill.root_component.set_mobility(unreal.ComponentMobility.MOVABLE)
        fl = fill.get_component_by_class(unreal.DirectionalLightComponent)
        fl.set_editor_property("intensity", intensity)
        fl.set_editor_property("light_color", unreal.Color(r=colour[0], g=colour[1], b=colour[2], a=255))
        fl.set_editor_property("atmosphere_sun_light", False)
        fl.set_editor_property("cast_shadows", False)
        fl.set_editor_property("forward_shading_priority", -1)
        fill.set_actor_label("Fill")
    dome = ELL.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, 0), rot())
    c = dome.static_mesh_component
    c.set_static_mesh(load(zones_common.SHAPES + "Sphere"))
    c.set_material(0, load(ENV + mood["dome"]))
    dome.set_actor_scale3d(unreal.Vector(1000, 1000, 1000))
    c.set_collision_profile_name("NoCollision")
    c.set_editor_property("can_ever_affect_navigation", False)
    c.set_cast_shadow(False)
    c.set_editor_property("affect_distance_field_lighting", False)
    dome.set_actor_label("SkyDome")
    sky = ELL.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 300))
    sky.root_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    skc = sky.get_component_by_class(unreal.SkyLightComponent)
    skc.set_editor_property("real_time_capture", True)
    skc.set_editor_property("intensity", mood["sky"][0])
    r, g, b = mood["sky"][1]
    skc.set_editor_property("light_color", unreal.Color(r=r, g=g, b=b, a=255))
    skc.set_editor_property("lower_hemisphere_is_black", False)
    sky.set_actor_label("SkyLight")

    density, start, colour, falloff, opacity = mood["fog"]
    fog = ELL.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 100))
    fc = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
    fc.set_editor_property("fog_density", density)
    fc.set_editor_property("fog_height_falloff", falloff)
    fc.set_editor_property("start_distance", start)
    fc.set_editor_property("fog_max_opacity", opacity)
    fc.set_editor_property("fog_inscattering_luminance", screen_colour(colour))
    fc.set_editor_property("fog_cutoff_distance", 40000.0)
    if mood["low_fog"]:
        low = unreal.ExponentialHeightFogData()
        for name, value in zip(("fog_density", "fog_height_falloff", "fog_height_offset"), mood["low_fog"]):
            low.set_editor_property(name, value)
        fc.set_editor_property("second_fog_data", low)
    fog.set_actor_label("Fog")

    ppv = ELL.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0))
    ppv.set_editor_property("unbound", True)
    s = ppv.get_editor_property("settings")

    def put(name, value):
        s.set_editor_property("override_" + name, True)
        s.set_editor_property(name, value)

    # The closed Cave gains almost nothing from Lumen (flat painted rock, emissive crystals) and pays about 2 ms for it, so
    # it goes without: the fill light and the sky light give the ambient, and there is no bounce noise.
    lumen = zone_id != "Cueva"
    put("dynamic_global_illumination_method",
        unreal.DynamicGlobalIlluminationMethod.LUMEN if lumen else unreal.DynamicGlobalIlluminationMethod.NONE)
    put("reflection_method", unreal.ReflectionMethod.LUMEN if lumen else unreal.ReflectionMethod.NONE)
    put("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL)
    put("auto_exposure_bias", 7.5)
    put("motion_blur_amount", 0.0)
    put("scene_fringe_intensity", 0.0)
    put("film_grain_intensity", 0.0)
    put("vignette_intensity", 0.0)
    put("bloom_method", unreal.BloomMethod.BM_SOG)
    put("bloom_intensity", mood["bloom"])
    put("bloom_threshold", 0.2)
    put("bloom_size_scale", 6.0)
    wb = unreal.WeightedBlendables(array=[unreal.WeightedBlendable(weight=1.0, object=load(MAT + name))
                                          for name in mood.get("post", ("/M_PP_Anime",))])
    s.set_editor_property("weighted_blendables", wb)
    ppv.set_editor_property("settings", s)
    ppv.set_actor_label("PostProcess_" + zone_id)


def player_start(lv, x, y, yaw, z=100.0):
    a = ELL.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(x, y, z), rot(yaw=yaw))
    lv.register(a, "PlayerStart", "PlayerStart")
