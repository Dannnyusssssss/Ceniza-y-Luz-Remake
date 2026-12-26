"""Niagara looks of the abilities (not wired to the game): /Game/VFX/NS_PulseCast, NS_PulseFlight, NS_PulseImpact,
NS_DashTrail, NS_DashTrail_Reduced (for Reduce Motion) and NS_BarrierBreak. Needs M_ZoneFx (build_zone_materials.py) and the
full editor, started like build_fireflies.py:
  UnrealEditor <project> -nullrhi -unattended -EnablePlugins=CascadeToNiagaraConverter -ExecCmds="py .../build_zone_fx.py"

Safety: nothing loops its brightness or blinks. Each action is one translucent shape that only grows and fades; the game
still passes Cast and Impact through its flash limiter and leaves them out with Reduce Flicker, where the steady head and
trail of NS_PulseFlight are what shows the Pulse.
"""
import traceback

import unreal

eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
VFX = "/Game/VFX"
MATERIAL = "/Game/Materials/Env/M_ZoneFx"
# Shaped looks of the Light Pulse (instances of M_ZoneFx, build_zone_materials.py).
STAR = "/Game/Materials/Env/MI_Fx_Star"
RING = "/Game/Materials/Env/MI_Fx_Ring"
RIBBON = "/Game/Materials/Env/MI_Fx_Ribbon"

GOLD = (0.80, 0.55, 0.16)
CREAM = (0.85, 0.74, 0.42)
AIR = (0.30, 0.52, 0.80)
VIOLET = (0.42, 0.34, 0.85)
PALE = (0.70, 0.66, 0.85)


def build_system(name, emitters):
    fx = unreal.FXConverterUtilitiesLibrary
    path = VFX + "/" + name
    if eal.does_asset_exist(path):
        if not eal.delete_asset(path):  # made only by this script
            raise RuntimeError("No se pudo rehacer " + path)
        unreal.SystemLibrary.collect_garbage()
    system = tools.create_asset(name, VFX, unreal.NiagaraSystem, unreal.NiagaraSystemFactoryNew())
    if system is None:
        raise RuntimeError("No se pudo crear %s (borra su .uasset y repite)" % path)
    ctx = fx.create_system_conversion_context(system)
    for spec in emitters:
        add_emitter(fx, ctx, **spec)
    ctx.finalize()
    ctx.cleanup()
    del ctx
    unreal.SystemLibrary.collect_garbage()
    eal.save_asset(path, only_if_is_dirty=False)
    unreal.log("ZONE_FX saved " + path)


def add_emitter(fx, ctx, label, colour, alpha, life, size, grow, burst=0, rate=0.0, radius=0.0, box=None, speed=0.0,
                drag=0.0, gravity=0.0, local=False, material=MATERIAL, ribbon=0.0, mesh=None, mesh_scale=1.0):
    """One sprite emitter, or a ribbon of the given width through the particles (ribbon > 0). burst = particles spawned once; rate = per second while active. size grows from 1 to `grow` of
    itself and the alpha falls to 0 along the life of each particle. With `mesh` the particles are that mesh (its own
    material), pointing where they fly, shrinking to a fifth."""
    emitter = ctx.add_empty_emitter(label)
    if local:
        emitter.set_local_space(True)
    cat = unreal.ScriptExecutionCategory

    def module(name, asset, category, version=None):
        data = fx.create_asset_data(asset)
        args = unreal.CreateScriptContextArgs(data, version) if version else unreal.CreateScriptContextArgs(data)
        return emitter.find_or_add_module_script(name, args, category)

    def put(script, name, value, *flags):
        if not script.set_parameter(name, value, *flags):
            raise RuntimeError("Parametro Niagara no encontrado: %s" % name)

    def enum(asset, value):
        return fx.create_script_input_enum("/Niagara/Enums/" + asset, value)

    def dynamic(asset, kind, **values):
        args = unreal.CreateScriptContextArgs(fx.create_asset_data(asset))
        script = fx.create_script_context(args)
        for key, value in values.items():
            put(script, key, value)
        return fx.create_script_input_dynamic(script, kind)

    def over_life(first, last):
        number = fx.create_script_input_float
        return dynamic("/Niagara/DynamicInputs/Lerp/Lerp_Float.Lerp_Float", unreal.NiagaraScriptInputType.FLOAT, A=number(first),
                       B=number(last), Alpha=fx.create_script_input_linked_parameter(
                           "Particles.NormalizedAge", unreal.NiagaraScriptInputType.FLOAT))

    state = module("EmitterState", "/Niagara/Modules/Emitter/EmitterState.EmitterState", cat.EMITTER_UPDATE, [1, 0])
    put(state, "Life Cycle Mode", enum("ENiagaraEmitterLifeCycleMode.ENiagaraEmitterLifeCycleMode", "Self"))
    put(state, "Loop Behavior", enum("ENiagara_EmitterStateOptions.ENiagara_EmitterStateOptions",
                                     "Once" if burst else "Infinite"))
    put(state, "Loop Duration", fx.create_script_input_float(life[1] if burst else 2.0))
    if burst:
        spawn = module("SpawnBurst_Instantaneous", "/Niagara/Modules/Emitter/SpawnBurst_Instantaneous.SpawnBurst_Instantaneous",
                       cat.EMITTER_UPDATE)
        put(spawn, "Spawn Count", fx.create_script_input_int(burst))
    else:
        spawn = module("SpawnRate", "/Niagara/Modules/Emitter/SpawnRate.SpawnRate", cat.EMITTER_UPDATE, [1, 0])
        put(spawn, "SpawnRate", fx.create_script_input_float(rate))

    init = module("InitializeParticle", "/Niagara/Modules/Spawn/Initialization/V2/InitializeParticle.InitializeParticle",
                  cat.PARTICLE_SPAWN)
    random_range = dynamic("/Niagara/DynamicInputs/UniformRange/V2/RandomRangeFloat.RandomRangeFloat",
                           unreal.NiagaraScriptInputType.FLOAT, Minimum=fx.create_script_input_float(life[0]),
                           Maximum=fx.create_script_input_float(life[1]))
    put(init, "Lifetime", random_range)
    put(init, "Color", fx.create_script_input_linear_color(unreal.LinearColor(colour[0], colour[1], colour[2], alpha)))
    put(init, "Sprite Size Mode", enum("ENiagara_SizeScaleMode.ENiagara_SizeScaleMode", "Uniform"))
    put(init, "Uniform Sprite Size", fx.create_script_input_float(size), True, True)
    if mesh:
        # Without the mode a mesh particle has no size of its own and is not drawn.
        put(init, "Mesh Scale Mode", enum("ENiagara_SizeScaleMode.ENiagara_SizeScaleMode", "Uniform"))
        put(init, "Mesh Uniform Scale", fx.create_script_input_float(1.0), True, True)
    if ribbon:
        put(init, "Ribbon Width Mode", enum("Ribbons/ENiagara_UnsetDirectSet.ENiagara_UnsetDirectSet", "Direct Set"))
        put(init, "Ribbon Width", fx.create_script_input_float(ribbon), True, True)

    if radius or box:
        shape = module("ShapeLocation", "/Niagara/Modules/Spawn/Location/V2/ShapeLocation.ShapeLocation", cat.PARTICLE_SPAWN)
        kind = "Location/ENiagara_LocationShapes.ENiagara_LocationShapes"
        if box:
            put(shape, "Shape Primitive", enum(kind, "Box / Plane"))
            put(shape, "Box Size", fx.create_script_input_vector(unreal.Vector(*box)))
        else:
            put(shape, "Shape Primitive", enum(kind, "Sphere"))
            put(shape, "Sphere Radius", fx.create_script_input_float(radius))
    if speed:
        push = module("AddVelocityFromPoint", "/Niagara/Modules/Spawn/Velocity/AddVelocityFromPoint.AddVelocityFromPoint",
                      cat.PARTICLE_SPAWN)
        put(push, "Velocity Strength", fx.create_script_input_float(speed))

    module("ParticleState", "/Niagara/Modules/Update/Lifetime/ParticleState.ParticleState", cat.PARTICLE_UPDATE, [1, 1])
    fade = module("ScaleColor", "/Niagara/Modules/Update/Color/ScaleColor.ScaleColor", cat.PARTICLE_UPDATE)
    put(fade, "Scale Alpha", over_life(1.0, 0.0))
    if mesh:
        number = fx.create_script_input_float
        shrink = module("ScaleMeshSize", "/Niagara/Modules/Update/Size/ScaleMeshSize.ScaleMeshSize", cat.PARTICLE_UPDATE)
        put(shrink, "Scale Factor", dynamic("/Niagara/DynamicInputs/Lerp/Lerp_Vector.Lerp_Vector",
            unreal.NiagaraScriptInputType.VEC3, A=fx.create_script_input_vector(unreal.Vector(1.0, 1.0, 1.0)),
            B=fx.create_script_input_vector(unreal.Vector(0.2, 0.2, 0.2)), Alpha=fx.create_script_input_linked_parameter(
                "Particles.NormalizedAge", unreal.NiagaraScriptInputType.FLOAT)))
    else:
        scale = module("ScaleSpriteSize", "/Niagara/Modules/Update/Size/ScaleSpriteSize.ScaleSpriteSize", cat.PARTICLE_UPDATE)
        # Without the mode the module takes its default curve, which grows every sprite from nothing.
        put(scale, "Scale Sprite Size Mode", enum("SpriteRenderer/ENiagara_ScaleSpriteSize.ENiagara_ScaleSpriteSize", "Uniform"))
        put(scale, "Uniform Scale Factor", over_life(1.0, grow))
    if speed or gravity:
        if gravity:
            fall = module("GravityForce", "/Niagara/Modules/Update/Forces/GravityForce.GravityForce", cat.PARTICLE_UPDATE)
            put(fall, "Gravity", fx.create_script_input_vector(unreal.Vector(0.0, 0.0, -gravity)))
        if drag:
            brake = module("Drag", "/Niagara/Modules/Update/Forces/Drag.Drag", cat.PARTICLE_UPDATE)
            put(brake, "Drag", fx.create_script_input_float(drag))
        module("SolveForcesAndVelocity", "/Niagara/Modules/Solvers/SolveForcesAndVelocity.SolveForcesAndVelocity",
               cat.PARTICLE_UPDATE)

    if mesh:
        kind = "Mesh"
        renderer = unreal.NiagaraMeshRendererProperties()
        piece = unreal.NiagaraMeshRendererMeshProperties()
        piece.set_editor_property("mesh", unreal.load_asset(mesh))
        piece.set_editor_property("scale", unreal.Vector(mesh_scale, mesh_scale, mesh_scale))
        renderer.set_editor_property("meshes", [piece])
        renderer.set_editor_property("facing_mode", unreal.NiagaraMeshFacingMode.VELOCITY)
    else:
        kind = "Ribbon" if ribbon else "Sprite"
        renderer = unreal.NiagaraRibbonRendererProperties() if ribbon else unreal.NiagaraSpriteRendererProperties()
        renderer.set_editor_property("material", unreal.load_asset(material))
    emitter.add_renderer(kind + "Renderer", renderer)
    emitter.set_enabled(True)


SYSTEMS = {
    # An opening ring and a star at the hand.
    "NS_PulseCast": [
        dict(label="Ring", colour=GOLD, alpha=0.9, life=(0.3, 0.32), size=60.0, grow=3.4, burst=1, material=RING),
        dict(label="Star", colour=GOLD, alpha=1.0, life=(0.24, 0.26), size=140.0, grow=0.45, burst=1, material=STAR),
        dict(label="Motes", colour=CREAM, alpha=1.0, life=(0.22, 0.38), size=20.0, grow=0.3, burst=10, radius=14.0,
             speed=200.0, drag=3.0, material=STAR),
    ],
    # Carried by the projectile: a comet. A bright star as head and a ribbon along the whole way, left in the world.
    "NS_PulseFlight": [
        dict(label="Trail", colour=GOLD, alpha=1.0, life=(0.8, 0.8), size=1.0, grow=1.0, rate=90.0, ribbon=46.0,
             material=RIBBON),
        # The head stays with the projectile (local space): one clean star, not a row of them along the way.
        dict(label="Head", colour=GOLD, alpha=1.0, life=(0.06, 0.06), size=115.0, grow=0.85, rate=90.0, material=STAR,
             local=True),
    ],
    # A ring and a star where it hits, with sparks.
    "NS_PulseImpact": [
        dict(label="Ring", colour=GOLD, alpha=0.95, life=(0.4, 0.42), size=80.0, grow=3.8, burst=1, material=RING),
        dict(label="Star", colour=GOLD, alpha=1.0, life=(0.34, 0.36), size=200.0, grow=0.4, burst=1, material=STAR),
        dict(label="Sparks", colour=CREAM, alpha=1.0, life=(0.3, 0.55), size=28.0, grow=0.2, burst=14, radius=10.0,
             speed=420.0, drag=4.0, material=STAR),
    ],
    "NS_DashTrail": [
        dict(label="Streak", colour=AIR, alpha=0.55, life=(0.24, 0.34), size=48.0, grow=0.3, rate=110.0, box=(30.0, 30.0, 120.0)),
        dict(label="Motes", colour=PALE, alpha=0.7, life=(0.3, 0.5), size=13.0, grow=0.4, rate=50.0, box=(50.0, 50.0, 150.0)),
    ],
    # Reduce Motion: a few still motes, no streak.
    "NS_DashTrail_Reduced": [
        dict(label="Motes", colour=PALE, alpha=0.6, life=(0.2, 0.28), size=13.0, grow=0.6, rate=18.0, box=(40.0, 40.0, 120.0)),
    ],
    # The pieces of the barrier are meshes (M_CrystalShatter); this is their splinters and dust.
    "NS_BarrierBreak": [
        dict(label="Dust", colour=PALE, alpha=0.2, life=(0.8, 1.1), size=90.0, grow=1.6, burst=10, box=(520.0, 60.0, 220.0),
             speed=60.0, drag=2.0),
        dict(label="Splinters", colour=PALE, alpha=0.85, material=STAR, life=(0.7, 1.2), size=22.0, grow=0.3, burst=44,
             box=(560.0, 60.0, 260.0), speed=260.0, drag=1.5, gravity=600.0),
    ],
}


def run():
    state = {"ticks": 0}

    def tick(delta):
        state["ticks"] += 1
        if state["ticks"] == 30:  # let the editor finish starting
            try:
                if not hasattr(unreal, "FXConverterUtilitiesLibrary"):
                    raise RuntimeError("Falta -EnablePlugins=CascadeToNiagaraConverter")
                eal.make_directory(VFX)
                for name, emitters in SYSTEMS.items():
                    build_system(name, emitters)
                unreal.log("ZONE_FX done")
            except Exception:  # noqa: BLE001 - report it and still close the editor
                unreal.log_error("ZONE_FX " + traceback.format_exc())
        elif state["ticks"] == 90:
            unreal.SystemLibrary.execute_console_command(None, "QUIT_EDITOR")

    unreal.register_slate_post_tick_callback(tick)


run()
