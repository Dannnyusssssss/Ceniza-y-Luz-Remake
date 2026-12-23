"""NS_Fireflies (Niagara). Needs the full editor (the Niagara view model needs Slate, which the commandlet lacks), so
build_lumbre_materials.py starts it as a second phase: UnrealEditor -nullrhi with the engine's scripting plugin
CascadeToNiagaraConverter enabled for that session only (the way to build Niagara emitters from Python; the generated
system does not depend on it). Needs /Game/Materials/Env/M_Firefly. Quits the editor when it finishes.
"""
import traceback

import unreal

eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
VFX = "/Game/VFX"
MATERIAL = "/Game/Materials/Env/M_Firefly"


def build_firefly_system(material):
    """NS_Fireflies: endless emitter, a few warm points that drift inside a box of 12 x 12 x 2 m (CPU, about 60 alive).
    Spawn it at about 1.3 m above the ground."""
    if not hasattr(unreal, "FXConverterUtilitiesLibrary"):
        raise RuntimeError("Falta -EnablePlugins=CascadeToNiagaraConverter")
    fx = unreal.FXConverterUtilitiesLibrary
    path = VFX + "/NS_Fireflies"
    system = tools.create_asset("NS_Fireflies", VFX, unreal.NiagaraSystem, unreal.NiagaraSystemFactoryNew())
    if system is None:
        raise RuntimeError("No se pudo crear " + path)
    ctx = fx.create_system_conversion_context(system)
    ctx.set_warmup_tick_delta(1.0 / 15.0)
    ctx.set_warmup_time(8.0)
    emitter = ctx.add_empty_emitter("Fireflies")
    cat = unreal.ScriptExecutionCategory

    def module(name, asset, category, version=None):
        data = fx.create_asset_data(asset)
        args = unreal.CreateScriptContextArgs(data, version) if version else unreal.CreateScriptContextArgs(data)
        return emitter.find_or_add_module_script(name, args, category)

    def put(script, name, value, *flags):
        if not script.set_parameter(name, value, *flags):
            raise RuntimeError("Parametro Niagara no encontrado: " + name)

    def enum(asset, value):
        return fx.create_script_input_enum("/Niagara/Enums/" + asset, value)

    def rand_float(low, high):
        r = unreal.CreateScriptContextArgs(fx.create_asset_data(
            "/Niagara/DynamicInputs/UniformRange/V2/RandomRangeFloat.RandomRangeFloat"))
        script = fx.create_script_context(r)
        put(script, "Minimum", fx.create_script_input_float(low))
        put(script, "Maximum", fx.create_script_input_float(high))
        return fx.create_script_input_dynamic(script, unreal.NiagaraScriptInputType.FLOAT)

    state = module("EmitterState", "/Niagara/Modules/Emitter/EmitterState.EmitterState", cat.EMITTER_UPDATE, [1, 0])
    put(state, "Life Cycle Mode", enum("ENiagaraEmitterLifeCycleMode.ENiagaraEmitterLifeCycleMode", "Self"))
    put(state, "Loop Behavior", enum("ENiagara_EmitterStateOptions.ENiagara_EmitterStateOptions", "Infinite"))
    put(state, "Loop Duration", fx.create_script_input_float(5.0))
    rate = module("SpawnRate", "/Niagara/Modules/Emitter/SpawnRate.SpawnRate", cat.EMITTER_UPDATE, [1, 0])
    put(rate, "SpawnRate", fx.create_script_input_float(6.0))

    init = module("InitializeParticle", "/Niagara/Modules/Spawn/Initialization/V2/InitializeParticle.InitializeParticle",
                  cat.PARTICLE_SPAWN)
    put(init, "Lifetime", rand_float(7.0, 12.0))
    put(init, "Sprite Size Mode", enum("ENiagara_SizeScaleMode.ENiagara_SizeScaleMode", "Uniform"))
    put(init, "Uniform Sprite Size", rand_float(9.0, 16.0), True, True)

    shape = module("ShapeLocation", "/Niagara/Modules/Spawn/Location/V2/ShapeLocation.ShapeLocation", cat.PARTICLE_SPAWN)
    put(shape, "Shape Primitive", enum("Location/ENiagara_LocationShapes.ENiagara_LocationShapes", "Box / Plane"))
    put(shape, "Box Size", fx.create_script_input_vector(unreal.Vector(1200.0, 1200.0, 200.0)))

    module("ParticleState", "/Niagara/Modules/Update/Lifetime/ParticleState.ParticleState", cat.PARTICLE_UPDATE, [1, 1])
    curl = module("CurlNoiseForce", "/Niagara/Modules/Update/Forces/CurlNoiseForce.CurlNoiseForce", cat.PARTICLE_UPDATE)
    put(curl, "Noise Strength", fx.create_script_input_float(60.0))
    put(curl, "Noise Frequency", fx.create_script_input_float(0.8))
    drag = module("Drag", "/Niagara/Modules/Update/Forces/Drag.Drag", cat.PARTICLE_UPDATE)
    put(drag, "Drag", fx.create_script_input_float(1.6))
    module("SolveForcesAndVelocity", "/Niagara/Modules/Solvers/SolveForcesAndVelocity.SolveForcesAndVelocity",
           cat.PARTICLE_UPDATE)

    renderer = unreal.NiagaraSpriteRendererProperties()
    renderer.set_editor_property("material", material)
    emitter.add_renderer("SpriteRenderer", renderer)
    emitter.set_enabled(True)
    ctx.finalize()
    ctx.cleanup()
    del emitter, ctx
    unreal.SystemLibrary.collect_garbage()
    eal.save_asset(path, only_if_is_dirty=False)


def run():
    state = {"ticks": 0}

    def tick(delta):
        state["ticks"] += 1
        if state["ticks"] == 30:  # let the editor finish starting
            try:
                eal.make_directory(VFX)
                build_firefly_system(unreal.load_asset(MATERIAL))
                unreal.log("FIREFLIES saved")
            except Exception:  # noqa: BLE001 - report it and still close the editor
                unreal.log_error("FIREFLIES " + traceback.format_exc())
        elif state["ticks"] == 90:
            unreal.SystemLibrary.execute_console_command(None, "QUIT_EDITOR")

    unreal.register_slate_post_tick_callback(tick)


run()
