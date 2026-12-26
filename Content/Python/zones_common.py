"""Helpers of build_zones.py (no side effects on import): spawning, terrain height, the ground mesh and mist assets, light and
sky.

Actor naming used by the game: the main actor of each element of Data/Zones.json and Data/Puzzles.json has the id as label and
as first tag, and its kind as second tag (ids can repeat between kinds, e.g. Bosque.Alcoba is a chest and a gate, so search by
both). Extra pieces of an element have the tags Part + id and are attached to the main actor; decoration has the tag Scenery.
"""
import math
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import zones_terrain  # noqa: E402

ELL = unreal.EditorLevelLibrary
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
MAT = "/Game/Materials"
ENV = MAT + "/Env/"
PROPS = "/Game/Props/Lumbre/"
SHAPES = "/Engine/BasicShapes/"
GROUND_MESH = "/Game/Maps/Meshes/SM_Ground_"  # + zone id
MIST = MAT + "/Env/M_ZoneMist"
MOON = "/Game/Maps/Meshes/SM_SymbolMoon"
# Materials with their own version in the village (build_env_materials.LUMBRE).
LUMBRE_SKIN = ("Path", "Stone", "StoneMoss", "Wood", "WoodDark", "Plaster", "Roof")
SKY_MAT = MAT + "/Env/M_SkyPainted"


def load(path):
    asset = unreal.load_asset(path)
    if asset is None:
        raise RuntimeError("Falta " + path)
    return asset


def rot(pitch=0.0, yaw=0.0, roll=0.0):
    return unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw)


def turn(dx, dy, yaw):
    """Rotates a ground offset by yaw degrees."""
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    return dx * c - dy * s, dx * s + dy * c


class Level:
    def __init__(self, zone):
        self.zone = zone
        self.count = {}
        self.parts = 0
        self._terrain = None

    @property
    def terrain(self):
        if self._terrain is None:
            self._terrain = zones_terrain.Terrain(self.zone)
        return self._terrain

    def ground(self, x, y):
        """Height of the ground mesh (zones_terrain.py): the hills of the data and the soft waves."""
        return self.terrain.height(x, y)

    def register(self, actor, ident, kind, parent=None):
        if parent is not None:
            self.parts += 1
            actor.set_actor_label("%s__%d" % (ident, self.parts))
            actor.tags = [unreal.Name("Part"), unreal.Name(ident)]
            actor.attach_to_actor(parent, "", unreal.AttachmentRule.KEEP_WORLD, unreal.AttachmentRule.KEEP_WORLD,
                                  unreal.AttachmentRule.KEEP_WORLD, False)
        elif ident:
            actor.set_actor_label(ident)
            actor.tags = [unreal.Name(ident), unreal.Name(kind)]
        else:
            self.count[kind] = self.count.get(kind, 0) + 1
            actor.set_actor_label("%s_%03d" % (kind, self.count[kind]))
            actor.tags = [unreal.Name("Scenery"), unreal.Name(kind)]
        actor.set_folder_path(unreal.Name(kind))

    def mesh(self, path, loc, scale=(1, 1, 1), material=None, rotation=None, ident="", kind="Scenery", parent=None,
             collide=True, shadow=True, movable=False, visible=True):
        a = ELL.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*loc), rotation or rot())
        c = a.static_mesh_component
        movable = movable or (parent is not None and parent.root_component.get_editor_property("mobility")
                              == unreal.ComponentMobility.MOVABLE)
        c.set_mobility(unreal.ComponentMobility.MOVABLE if movable else unreal.ComponentMobility.STATIC)
        c.set_static_mesh(load(path))
        if material:
            m = load(material)
            for i in range(c.get_num_materials()):
                c.set_material(i, m)
        a.set_actor_scale3d(unreal.Vector(*scale))
        if not collide:
            c.set_collision_profile_name("NoCollision")
            c.set_editor_property("can_ever_affect_navigation", False)
        if not shadow:
            c.set_cast_shadow(False)
        if not visible:
            c.set_visibility(False)
            c.set_cast_shadow(False)
        self.register(a, ident, kind, parent)
        return a

    def shape(self, name, loc, size, material, **kw):
        """Basic shape given by its full size in cm; material = suffix of MI_Env_ or a full path."""
        if material and self.zone["id"] == "Lumbre" and material in LUMBRE_SKIN:
            material += "_Lumbre"
        if material and not material.startswith("/"):
            material = ENV + "MI_Env_" + material
        return self.mesh(SHAPES + name, loc, (size[0] / 100.0, size[1] / 100.0, size[2] / 100.0), material, **kw)

    def instances(self, path, transforms, kind, material=None, slot=None, collide=False, shadow=True, cull=(0.0, 0.0),
                  wpo_off=0, skin=None, visible=True, detail=None):
        """One actor with a hierarchical instanced component: many copies of a mesh in few draw calls."""
        if not transforms:
            return None
        a = ELL.spawn_actor_from_class(unreal.Actor, unreal.Vector(0, 0, 0), rot())
        sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
        root = sds.k2_gather_subobject_data_for_instance(a)[0]
        handle, reason = sds.add_new_subobject(unreal.AddNewSubobjectParams(
            parent_handle=root, new_class=unreal.HierarchicalInstancedStaticMeshComponent))
        data = sds.k2_find_subobject_data_from_handle(handle)
        c = unreal.SubobjectDataBlueprintFunctionLibrary.get_associated_object(data)
        if c is None:
            raise RuntimeError("No se pudo crear el componente de instancias: " + str(reason))
        c.set_mobility(unreal.ComponentMobility.STATIC)
        c.set_static_mesh(load(path))
        if detail is not None:
            c.set_editor_property("detail_mode", detail)
        if material:
            c.set_material(c.get_material_index(slot), load(material))
        for name, path_of in sorted((skin or {}).items()):  # more than one slot: slot name -> material
            c.set_material(c.get_material_index(name), load(path_of))
        if not collide:
            c.set_collision_profile_name("NoCollision")
            c.set_editor_property("can_ever_affect_navigation", False)
        else:
            c.set_collision_profile_name("BlockAll")
        if not visible:
            c.set_visibility(False)
            shadow = False
        c.set_editor_property("cast_shadow", shadow)
        c.set_editor_property("affect_distance_field_lighting", False)
        c.set_editor_property("instance_start_cull_distance", int(cull[0]))
        c.set_editor_property("instance_end_cull_distance", int(cull[1]))
        c.set_editor_property("world_position_offset_disable_distance", int(wpo_off))
        # The sway is a few centimetres: keep the virtual shadow cached.
        c.set_editor_property("shadow_cache_invalidation_behavior", unreal.ShadowCacheInvalidationBehavior.RIGID)
        c.add_instances(transforms, False, True)
        self.register(a, "", kind)
        unreal.log("ZONES %s instances %s %s: %d" % (self.zone["id"], kind, path.rsplit("/", 1)[1], c.get_instance_count()))
        return a

    def thinned(self, path, transforms, kind, **kw):
        """Instances of small vegetation in three actors by detail mode, so that the low qualities draw fewer of them at the
        same distances: Low keeps one of every two, Medium three of every four, High and Epic all (r.DetailMode per level
        in Config/DefaultScalability.ini). The share is even over the ground: the pattern runs along a Z-order of 1 m cells,
        and no instance changes place."""
        def z_order(t):
            x, y = (int((v + 20000.0) // 100.0) for v in (t.translation.x, t.translation.y))
            code = 0
            for bit in range(10):
                code |= ((x >> bit) & 1) << (2 * bit) | ((y >> bit) & 1) << (2 * bit + 1)
            return code, t.translation.x, t.translation.y

        parts = ([], [], [])
        for i, t in enumerate(sorted(transforms, key=z_order)):
            parts[(0, 1, 0, 2)[i % 4]].append(t)
        for mode, part in zip((unreal.DetailMode.DM_LOW, unreal.DetailMode.DM_MEDIUM, unreal.DetailMode.DM_HIGH), parts):
            self.instances(path, part, kind, detail=mode, **kw)

    def hull(self, x, y, z, yaw, radii, height, scale=1.0):
        """Unseen body that follows an irregular outline. radii: reach of the model from (x, y) every 22.5 degrees of its
        own frame; one crossed box for each pair of opposite directions. Gathered into one instanced actor per zone."""
        if not hasattr(self, "hulls"):
            self.hulls = []
        width = 0.42 * min(radii) * scale
        for k in range(8):
            near, far = radii[k] * scale, radii[k + 8] * scale
            angle = math.radians(yaw + 22.5 * k)
            shift = (near - far) / 2.0
            self.hulls.append(unreal.Transform(
                location=unreal.Vector(x + shift * math.cos(angle), y + shift * math.sin(angle), z + height / 2.0),
                rotation=rot(yaw=yaw + 22.5 * k),
                scale=unreal.Vector((near + far) / 100.0, width / 100.0, height / 100.0)))

    def point(self, loc, yaw, ident, kind):
        a = ELL.spawn_actor_from_class(unreal.TargetPoint, unreal.Vector(*loc), rot(yaw=yaw))
        self.register(a, ident, kind)
        return a

    def light(self, loc, color, candelas, radius, ident="", parent=None):
        """Steady small light (no flicker, no shadows)."""
        a = ELL.spawn_actor_from_class(unreal.PointLight, unreal.Vector(*loc), rot())
        a.root_component.set_mobility(unreal.ComponentMobility.MOVABLE)
        c = a.get_component_by_class(unreal.PointLightComponent)
        c.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS)
        c.set_editor_property("intensity", candelas)
        c.set_editor_property("light_color", unreal.Color(r=color[0], g=color[1], b=color[2], a=255))
        c.set_editor_property("attenuation_radius", radius)
        c.set_editor_property("cast_shadows", False)
        self.register(a, ident, "Light", parent)
        return a

    def camera(self, tag, loc, target, fov=70.0):
        dx, dy, dz = (target[i] - loc[i] for i in range(3))
        r = rot(pitch=math.degrees(math.atan2(dz, math.hypot(dx, dy))), yaw=math.degrees(math.atan2(dy, dx)))
        a = ELL.spawn_actor_from_class(unreal.CameraActor, unreal.Vector(*loc), r)
        a.set_actor_label(tag)
        a.tags = [unreal.Name(tag)]
        a.set_folder_path(unreal.Name("Camera"))
        c = a.get_component_by_class(unreal.CameraComponent)
        c.set_editor_property("field_of_view", fov)
        c.set_editor_property("constrain_aspect_ratio", False)


def build_ground_mesh(lv, material):
    """The ground of the zone as one mesh, from the grid of zones_terrain.py. The collision is the mesh itself (complex as
    simple), so what is walked and traced on is what is seen. Rebuilt in place on every run."""
    terrain, path = lv.terrain, GROUND_MESH + lv.zone["id"]
    if eal.does_asset_exist(path):
        mesh = load(path)
    else:
        folder, name = path.rsplit("/", 1)
        mesh = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.StaticMesh, None)
    if mesh is None:
        raise RuntimeError("No se pudo crear " + path)
    desc = mesh.create_static_mesh_description()
    group = desc.create_polygon_group()
    # A mesh without a material slot ignores the material set on the actor.
    slots = mesh.get_editor_property("static_materials")
    slot = slots[0].get_editor_property("material_slot_name") if slots else mesh.add_material(load(material))
    desc.set_polygon_group_material_slot_name(group, slot)

    def vertex(x, y, z):
        v = desc.create_vertex()
        desc.set_vertex_position(v, unreal.Vector(x, y, z))
        return v

    def triangle(*vertices):
        corners = []
        for v in vertices:
            vi = desc.create_vertex_instance(v)
            p = desc.get_vertex_position(v)
            desc.set_vertex_instance_uv(vi, unreal.Vector2D(p.x / 200.0, p.y / 200.0), 0)
            corners.append(vi)
        desc.create_triangle(group, corners)

    xs, ys = terrain.xs, terrain.ys
    nx, ny = len(xs), len(ys)
    grid = [[vertex(x, y, terrain.vertex(i, j)) for j, y in enumerate(ys)] for i, x in enumerate(xs)]
    for i in range(nx - 1):
        for j in range(ny - 1):
            triangle(grid[i][j], grid[i][j + 1], grid[i + 1][j + 1])
            triangle(grid[i][j], grid[i + 1][j + 1], grid[i + 1][j])
    # Closed underneath: an open sheet gets a broken distance field and Lumen paints it black.
    rim = ([(i, 0) for i in range(nx - 1)] + [(nx - 1, j) for j in range(ny - 1)]
           + [(i, ny - 1) for i in range(nx - 1, 0, -1)] + [(0, j) for j in range(ny - 1, 0, -1)])
    top = [vertex(xs[i], ys[j], terrain.vertex(i, j)) for i, j in rim]
    low = [vertex(xs[i], ys[j], -150.0) for i, j in rim]
    centre = vertex(0.0, 0.0, -150.0)
    for n in range(len(rim)):
        m = (n + 1) % len(rim)
        triangle(top[n], top[m], low[m])
        triangle(top[n], low[m], low[n])
        triangle(centre, low[n], low[m])
    mesh.build_from_static_mesh_descriptions([desc], fast_build=False)
    library = unreal.EditorStaticMeshLibrary
    settings = library.get_lod_build_settings(mesh, 0)
    settings.set_editor_property("recompute_normals", True)
    settings.set_editor_property("recompute_tangents", True)
    library.set_lod_build_settings(mesh, 0, settings)
    body = mesh.get_editor_property("body_setup")
    body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    eal.save_asset(path, only_if_is_dirty=False)
    unreal.log("ZONES %s ground mesh: %d vertices" % (lv.zone["id"], nx * ny))
    return path


def build_crescent():
    """Flat crescent of the moon symbol, facing +Y and 4 cm thick: a disc of radius 24 minus one of radius 20 centred at
    (11, 6). A real shape, so that nothing has to cover part of a disc on top of a painted stone."""
    if eal.does_asset_exist(MOON):
        return
    folder, name = MOON.rsplit("/", 1)
    mesh = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.StaticMesh, None)
    desc = mesh.create_static_mesh_description()
    group = desc.create_polygon_group()
    desc.set_polygon_group_material_slot_name(group, mesh.add_material(load(MAT + "/MI_Lumbre_GlowOn")))
    big, small, (cx, cz) = 24.0, 20.0, (11.0, 6.0)
    # The two points where the circles cross, as angles around each centre.
    apart, toward = math.hypot(cx, cz), math.atan2(cz, cx)
    outer = math.acos((apart * apart + big * big - small * small) / (2.0 * apart * big))
    inner = math.acos((apart * apart + small * small - big * big) / (2.0 * apart * small))
    steps = 48

    def arc(x, z, radius, first, last):
        angles = [first + (last - first) * i / steps for i in range(steps + 1)]
        return [(x + radius * math.cos(a), z + radius * math.sin(a)) for a in angles]

    # Both arcs run from one tip to the other, counterclockwise seen with X to the right and Z up.
    out = arc(0.0, 0.0, big, toward + outer, toward + 2.0 * math.pi - outer)
    hole = arc(cx, cz, small, toward + math.pi - inner, toward + math.pi + inner)

    def triangle(*points):
        corners = []
        for x, y, z in points:
            v = desc.create_vertex()
            desc.set_vertex_position(v, unreal.Vector(x, y, z))
            vi = desc.create_vertex_instance(v)
            desc.set_vertex_instance_uv(vi, unreal.Vector2D(x / 48.0, z / 48.0), 0)
            corners.append(vi)
        desc.create_triangle(group, corners)

    def quad(a, b, c, d):
        """Both sides: the outline is only a few centimetres deep."""
        for one, two in (((a, b, c), (a, c, d)), ((c, b, a), (d, c, a))):
            triangle(*one)
            triangle(*two)

    for i in range(steps):
        a, b, c, d = out[i], out[i + 1], hole[i + 1], hole[i]
        quad(*((p[0], 2.0, p[1]) for p in (a, b, c, d)))
        for p, q in ((a, b), (d, c)):
            quad((p[0], 2.0, p[1]), (q[0], 2.0, q[1]), (q[0], -2.0, q[1]), (p[0], -2.0, p[1]))
    mesh.build_from_static_mesh_descriptions([desc], fast_build=False)
    eal.save_asset(MOON, only_if_is_dirty=False)


def build_mist():
    """Still, soft wall of mist (no animation): unlit translucent, patchy, fading at the top."""
    if eal.does_asset_exist(MIST):
        return
    folder, name = MIST.rsplit("/", 1)
    m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    wp = mel.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -700, 0)
    c = mel.create_material_expression(m, unreal.MaterialExpressionCustom, -400, 0)
    pin = unreal.CustomInput()
    pin.set_editor_property("input_name", "WP")
    c.set_editor_property("inputs", [pin])
    c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    c.set_editor_property("code", "float a = sin(WP.y * 0.021 + sin(WP.z * 0.013) * 2.0) * sin(WP.z * 0.017 + WP.y * 0.009);"
                                  " return saturate(0.34 + 0.16 * a) * saturate((300.0 - WP.z) / 90.0);")
    mel.connect_material_expressions(wp, "", c, "WP")
    col = mel.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -400, 250)
    col.set_editor_property("constant", unreal.LinearColor(0.23, 0.2, 0.3, 1.0))
    mel.connect_material_property(col, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.connect_material_property(c, "", unreal.MaterialProperty.MP_OPACITY)
    mel.recompile_material(m)
    eal.save_loaded_asset(m, only_if_is_dirty=False)


# Per zone: sun (pitch, yaw, colour), sun size in degrees, fog (density, start, inscattering), sky light (intensity, tint).
# Lumbre: late warm afternoon, violet fill so that shade keeps its colour, painted sky (no physical atmosphere, no
# volumetric fog). Fog colours are given as the colour seen on screen.
MOODS = {
    "Lumbre": ((-30.0, 55.0), (255, 232, 188), 2.0),
    "Bosque": ((-50.0, 62.0), (255, 242, 212), 0.5357),
}
# Bosque: exponential height fog only (volumetric fog cost 1.4 ms at 1440p), in two layers that share colour and start:
# a thin one up to the tree tops and a dense blue-green one hugging the ground. Colours are the ones seen on screen.
BOSQUE_FOG = (0.028, 2400.0, "4d7b84")
BOSQUE_FOG_FALLOFF = 0.17
BOSQUE_LOW_FOG = (0.4, 5.0, -100.0)  # density, height falloff, height from the fog actor (100 cm over the ground)
BOSQUE_FOG_SUN = "6f9470"  # warmer tint looking towards the sun
BOSQUE_SKY = (2.0, 2.6, 2.8)
LUMBRE_FOG = (0.012, 2500.0, "e9c6ac")
LUMBRE_SKY_LIGHT = (1.10, (246, 233, 224))  # warm: the earth in shadow is lit only by this and turns grey under a blue one
# Exposure of the maps (manual, bias 7.5): scene radiance x this = input of the tone curve. Used to paint exact colours.
EXPOSURE_SCALE = 1.0


def screen_colour(hex_colour, scale=EXPOSURE_SCALE):
    """Radiance that shows as the given sRGB colour: inverse of the tone curve used by M_PP_Anime."""
    m, n, s = 0.89, 1.68, 3.65
    out = []
    for i in (0, 2, 4):
        v = int(hex_colour[i:i + 2], 16) / 255.0
        lin = min(v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4, m * 0.985)
        out.append((s * lin / (m - lin)) ** (1.0 / n) / scale)
    return unreal.LinearColor(out[0], out[1], out[2], 1.0)


def spawn_sky_dome():
    """Painted sky: a huge inverted sphere, part of the sky light capture, beyond the fog."""
    a = ELL.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, 0), rot())
    c = a.static_mesh_component
    c.set_static_mesh(load(SHAPES + "Sphere"))
    c.set_material(0, load(SKY_MAT))
    a.set_actor_scale3d(unreal.Vector(1000, 1000, 1000))  # radius 500 m
    c.set_collision_profile_name("NoCollision")
    c.set_editor_property("can_ever_affect_navigation", False)
    c.set_cast_shadow(False)
    c.set_editor_property("affect_distance_field_lighting", False)
    a.set_actor_label("SkyDome")


def spawn_light_and_post(zone_id):
    """Same setup as L_Arena (Lumen, manual exposure, anime post-process, bloom), with the mood of the zone."""
    (pitch, yaw), sun_color, sun_size = MOODS[zone_id]
    village = zone_id == "Lumbre"
    sun = ELL.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 500), rot(pitch, yaw))
    sun.root_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    lc = sun.get_component_by_class(unreal.DirectionalLightComponent)
    lc.set_editor_property("intensity", 10.0)
    lc.set_editor_property("light_color", unreal.Color(r=sun_color[0], g=sun_color[1], b=sun_color[2], a=255))
    lc.set_editor_property("light_source_angle", sun_size)  # soft shadow edges
    lc.set_editor_property("atmosphere_sun_light", not village)
    lc.set_editor_property("cast_shadows", True)
    sun.set_actor_label("Sun")
    if village:
        spawn_sky_dome()
    else:
        atmosphere = ELL.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0))
        atmosphere.set_actor_label("SkyAtmosphere")
        # The manual exposure of the anime look leaves the physical sky murky: lift only what is seen of it.
        atmosphere.get_component_by_class(unreal.SkyAtmosphereComponent).set_editor_property(
            "sky_luminance_factor", unreal.LinearColor(*BOSQUE_SKY, 1.0))
    sky = ELL.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 300))
    sky.root_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    skc = sky.get_component_by_class(unreal.SkyLightComponent)
    skc.set_editor_property("real_time_capture", True)
    skc.set_editor_property("intensity", LUMBRE_SKY_LIGHT[0] if village else 1.8)
    if village:
        r, g, b = LUMBRE_SKY_LIGHT[1]
        skc.set_editor_property("light_color", unreal.Color(r=r, g=g, b=b, a=255))
    sky.set_actor_label("SkyLight")
    fog = ELL.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 100))
    fc = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
    density, start, colour = LUMBRE_FOG if village else BOSQUE_FOG
    fc.set_editor_property("fog_density", density)
    fc.set_editor_property("fog_height_falloff", 0.25 if village else BOSQUE_FOG_FALLOFF)
    fc.set_editor_property("start_distance", start)
    fc.set_editor_property("fog_inscattering_luminance", screen_colour(colour))
    if village:
        fc.set_editor_property("fog_cutoff_distance", 40000.0)  # the painted sky stays clean
    else:
        low = unreal.ExponentialHeightFogData()
        for name, value in zip(("fog_density", "fog_height_falloff", "fog_height_offset"), BOSQUE_LOW_FOG):
            low.set_editor_property(name, value)
        fc.set_editor_property("second_fog_data", low)
        fc.set_editor_property("fog_max_opacity", 0.92)
        fc.set_editor_property("directional_inscattering_luminance", screen_colour(BOSQUE_FOG_SUN))
        fc.set_editor_property("directional_inscattering_exponent", 6.0)
        fc.set_editor_property("directional_inscattering_start_distance", 2000.0)
    fog.set_actor_label("Fog")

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
    put("bloom_method", unreal.BloomMethod.BM_SOG)
    put("bloom_intensity", 3.5)
    put("bloom_threshold", 0.2)
    put("bloom_size_scale", 8.0)
    wb = unreal.WeightedBlendables(array=[unreal.WeightedBlendable(weight=1.0, object=load(MAT + ("/MI_PP_Anime_Lumbre" if village else "/M_PP_Anime")))])
    s.set_editor_property("weighted_blendables", wb)
    ppv.set_editor_property("settings", s)
    ppv.set_actor_label("PostProcess_" + zone_id)
