"""Imports the enemies exported from Blender (Art/export/) with Interchange (reproducible: running it again replaces
the same assets).

Result (all under /Game/Characters so it is always cooked):
  /Game/Characters/Enemies/<Name>/SKEL_<Name>, SK_<Name>        one skeleton per enemy (Brumilla, Acechador, Coloso, Tirador)
  /Game/Characters/Enemies/<Name>/Anims/A_<Name>_<Clip>         Idle, Move, Windup, Attack, Stagger, Spawn (30 fps, no root motion)
  /Game/Characters/Enemies/Tirador/SM_TiradorProjectile         static mesh of the projectile (origin at its centre)
  /Game/Characters/Enemies/ANs/AN_EnemyImpact, AN_EnemyActiveEnd  Blueprints of data deriving from AnimNotify
  /Game/Characters/Enemies/<Name>/T_<Name>_Color, _Masks, _Normal  painted textures (enemies of PAINTED only)
An enemy whose skeleton changed (other bone count than ENEMIES) has its mesh, skeleton and clips replaced by new ones.

Notifies of the Attack clips (generated from Data/Enemies.csv, never by hand; the clip starts when Active starts):
  track "Impact"     -> AN_EnemyImpact     at round(ImpactDelay * 30) / 30 s (the blow lands)
  track "ActiveEnd"  -> AN_EnemyActiveEnd  at round(Active * 30) / 30 s (end of the damaging window)
Read them in C++ from UAnimSequenceBase::Notifies: the event whose track is "Impact" / "ActiveEnd" (or whose
NotifyName is AN_EnemyImpact / AN_EnemyActiveEnd) and GetTriggerTime().
SK_Tirador gets a socket "muzzle" on the bone of the same name (mouth of the cannon, where the projectile leaves).
Environment variable CENIZA_ENEMIES (comma separated names; "Projectile" for the projectile mesh) limits the import to
those; without it everything is imported. CENIZA_CLIPS (comma separated clip names) reimports only those clips of the
named enemies and leaves mesh, textures and the other clips as they are. CENIZA_LODS_ONLY=1 rebuilds only the LODs of the meshes already imported
(same names filter; no FBX is read and no clip is touched).
Checks (the script fails if one breaks): bone count per enemy, no `Armature` bone, slots Body and Glow, clip length
against the CSV, notifies present.
"""
import csv
import os
import fbx_reader
import unreal
from lumbre_common import beside_assets

ROOT = "/Game/Characters/Enemies"
NOTIFY_DIR = ROOT + "/ANs"
ENEMIES = {"Brumilla": 36, "Acechador": 37, "Coloso": 26, "Tirador": 39}
PAINTED = ("Brumilla", "Acechador", "Coloso", "Tirador")  # enemies with painted textures instead of region colours
TEXTURES = (("Color", True, "TC_DEFAULT"), ("Masks", False, "TC_MASKS"), ("Normal", False, "TC_NORMALMAP"))
CLIPS = ("Idle", "Move", "Windup", "Attack", "Stagger", "Spawn")
FPS = 30.0
LOD_COUNT = 3
# LOD levels that need more than the default reduction of the engine to keep the face (pupils, brows, cracks):
# enemy -> {level: (share of the LOD 0 triangles, screen size at which the level takes over)}
LOD_OVERRIDES = {"Brumilla": {2: (0.25, 0.25)}, "Acechador": {2: (0.25, 0.25)}, "Coloso": {1: (0.45, 0.5), 2: (0.25, 0.25)}, "Tirador": {2: (0.25, 0.25)}}

tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
al = unreal.AnimationLibrary


def project_dir():
    return unreal.SystemLibrary.get_project_directory()


def export_dir():
    return os.path.join(project_dir(), "Art", "export")


def enemy_rows():
    with open(os.path.join(project_dir(), "Data", "Enemies.csv"), newline="", encoding="utf-8-sig") as f:
        return {r["Name"]: r for r in csv.DictReader(f)}


def balance():
    with open(os.path.join(project_dir(), "Data", "Balance.csv"), newline="", encoding="utf-8-sig") as f:
        return {r["Name"]: float(r["Value"]) for r in csv.DictReader(f)}


def make_pipeline(kind, skeleton=None):
    """kind: 'skeletal', 'static' or 'anim' (same settings as the twins)."""
    fbx_reader.use_reader_for(kind)
    p = unreal.new_object(unreal.InterchangeGenericAssetsPipeline)
    p.set_editor_property("asset_type_sub_folders", False)
    p.set_editor_property("scene_name_sub_folder", False)
    p.set_editor_property("use_source_name_for_asset", True)
    p.material_pipeline.set_editor_property("import_materials", False)
    p.material_pipeline.texture_pipeline.set_editor_property("import_textures", False)
    cm = p.common_meshes_properties
    cm.set_editor_property("vertex_color_import_option", unreal.InterchangeVertexColorImportOption.IVCIO_REPLACE)
    cm.set_editor_property("import_lods", False)
    cm.set_editor_property("import_sockets", False)
    cm.set_editor_property("recompute_normals", False)
    cm.set_editor_property("recompute_tangents", True)
    mp = p.mesh_pipeline
    mp.set_editor_property("import_static_meshes", kind == "static")
    mp.set_editor_property("import_skeletal_meshes", kind == "skeletal")
    mp.set_editor_property("build_nanite", False)
    mp.set_editor_property("generate_lightmap_u_vs", False)
    mp.set_editor_property("create_physics_asset", False)
    if kind == "skeletal":
        cm.set_editor_property("force_all_mesh_as_type", unreal.InterchangeForceMeshType.IFMT_SKELETAL_MESH)
    elif kind == "static":
        cm.set_editor_property("force_all_mesh_as_type", unreal.InterchangeForceMeshType.IFMT_STATIC_MESH)
    ap = p.animation_pipeline
    ap.set_editor_property("import_animations", kind == "anim")
    if kind == "anim":
        p.common_skeletal_meshes_and_animations_properties.set_editor_property("import_only_animations", True)
        ap.set_editor_property("import_bone_tracks", True)
        ap.set_editor_property("use30_hz_to_bake_bone_animation", True)
        ap.set_editor_property("remove_curve_redundant_keys", False)
    if skeleton is not None:
        p.common_skeletal_meshes_and_animations_properties.set_editor_property("skeleton", skeleton)
    return p


def import_file(src, dest_folder, pipeline):
    if not os.path.isfile(src):
        raise RuntimeError("Falta " + src)
    manager = unreal.InterchangeManager.get_interchange_manager_scripted()
    source = unreal.InterchangeManager.create_source_data(src)
    params = unreal.ImportAssetParameters()
    params.is_automated = True
    params.replace_existing = True
    params.set_editor_property("override_pipelines", [unreal.SoftObjectPath(pipeline.get_path_name())])
    manager.import_asset(dest_folder, source, params)


def bone_names(mesh):
    comp = unreal.new_object(unreal.SkeletalMeshComponent)
    comp.set_skeletal_mesh_asset(mesh)
    return [str(comp.get_bone_name(i)) for i in range(comp.get_num_bones())]


def skel_path(name):
    return "%s/%s/SKEL_%s" % (ROOT, name, name)


def move_skeleton(mesh, name):
    """Interchange names the skeleton after the mesh; rename it SKEL_<Name>."""
    skel = mesh.get_editor_property("skeleton")
    if skel is None:
        raise RuntimeError("%s no tiene esqueleto" % mesh.get_name())
    old = skel.get_path_name().split(".")[0]
    if old == skel_path(name):
        return
    tools.rename_assets([unreal.AssetRenameData(skel, "%s/%s" % (ROOT, name), "SKEL_" + name)])
    if eal.does_asset_exist(old):
        eal.delete_asset(old)  # redirector created by the rename a moment ago


def ensure_socket(mesh, bone):
    """Same procedure as the twins: SocketName is read-only from Python, so it is set with the console command `Set`
    on the OBJECT PATH of the socket."""
    if mesh.find_socket(bone) is None:
        sock = unreal.new_object(unreal.SkeletalMeshSocket, outer=mesh)
        sock.set_socket_parent(mesh, bone)
        sock.set_editor_property("relative_location", unreal.Vector(0, 0, 0))
        sock.set_editor_property("relative_rotation", unreal.Rotator(0, 0, 0))
        sock.set_editor_property("relative_scale", unreal.Vector(1, 1, 1))
        mesh.add_socket(sock)
    world = unreal.EditorLevelLibrary.get_editor_world()
    for i in range(mesh.num_sockets()):
        unreal.SystemLibrary.execute_console_command(world, "Set %s SocketName %s" % (mesh.get_socket_by_index(i).get_path_name(), bone))
    mesh.modify()


def tune_lods(mesh, sub, name):
    levels = LOD_OVERRIDES.get(name)
    if not levels:
        return
    models = mesh.get_editor_property("source_models")
    for level, (share, screen) in levels.items():
        model = models[level]
        r = model.get_editor_property("reduction_settings")
        r.set_editor_property("num_of_triangles_percentage", share)
        model.set_editor_property("reduction_settings", r)
        size = model.get_editor_property("screen_size")
        size.set_editor_property("default", screen)
        model.set_editor_property("screen_size", size)
        models[level] = model
    mesh.set_editor_property("source_models", models)
    if not sub.regenerate_lod(mesh, 0):  # 0 keeps the number of levels
        raise RuntimeError("%s: no se pudieron rehacer los LOD" % name)


def make_lods(mesh, name):
    sub = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
    try:
        ok = sub.regenerate_lod(mesh, LOD_COUNT)
        if ok:
            tune_lods(mesh, sub, name)
    except Exception as e:  # noqa: BLE001 - LODs are an optimisation: report and continue
        unreal.log_warning("ART_LOD fallo en %s: %s" % (mesh.get_name(), e))
        ok = False
    unreal.log("ART_LOD %s ok=%s lods=%d" % (mesh.get_name(), ok, sub.get_lod_count(mesh)))


def notify_class(name):
    """Blueprint of data deriving from AnimNotify (the engine base class is abstract); created once, found afterwards."""
    path = "%s/%s" % (NOTIFY_DIR, name)
    if not eal.does_asset_exist(path):
        eal.make_directory(NOTIFY_DIR)
        factory = unreal.BlueprintFactory()
        factory.set_editor_property("parent_class", unreal.AnimNotify)
        tools.create_asset(name, NOTIFY_DIR, unreal.Blueprint, factory)
    eal.save_loaded_asset(unreal.load_asset(path), only_if_is_dirty=True)
    cls = unreal.load_object(None, "%s.%s_C" % (path, name))
    if cls is None:
        raise RuntimeError("No se pudo crear " + name)
    return cls


def import_textures(name):
    """Classic importer with the source copied beside the assets, so they keep no folder of this computer."""
    folder = "%s/%s" % (ROOT, name)
    sources = [os.path.join(export_dir(), "T_%s_%s.png" % (name, kind)) for kind, _, _ in TEXTURES]
    with beside_assets(folder, sources) as copies:
        tasks = []
        for source in copies:
            task = unreal.AssetImportTask()
            for key, value in (("filename", source), ("destination_path", folder), ("automated", True),
                               ("replace_existing", True), ("save", False), ("factory", unreal.TextureFactory())):
                task.set_editor_property(key, value)
            tasks.append(task)
        tools.import_asset_tasks(tasks)
    for kind, srgb, compression in TEXTURES:
        texture = unreal.load_asset("%s/T_%s_%s" % (folder, name, kind))
        if texture is None:
            raise RuntimeError("No se importo T_%s_%s" % (name, kind))
        texture.set_editor_property("srgb", srgb)
        texture.set_editor_property("compression_settings", getattr(unreal.TextureCompressionSettings, compression))
        if kind == "Normal":
            texture.set_editor_property("flip_green_channel", False)  # already painted for the engine
        eal.save_loaded_asset(texture, only_if_is_dirty=False)
        unreal.log("ART_TEX T_%s_%s %dx%d" % (name, kind, texture.blueprint_get_size_x(), texture.blueprint_get_size_y()))


def drop_old_skeleton(name):
    """A skeleton with other bones cannot take the new hierarchy: the generated assets of that enemy are made again."""
    folder = "%s/%s" % (ROOT, name)
    path = "%s/SK_%s" % (folder, name)
    if not eal.does_asset_exist(path):
        return
    count = len(bone_names(unreal.load_asset(path)))
    if count == ENEMIES[name]:
        return
    unreal.log("ART_SKELETON %s: %d huesos en el asset y %d en el modelo; se crea de nuevo" % (name, count, ENEMIES[name]))
    for asset in ["%s/Anims/A_%s_%s" % (folder, name, clip) for clip in CLIPS] + [path, skel_path(name)]:
        if eal.does_asset_exist(asset) and not eal.delete_asset(asset):
            raise RuntimeError("No se pudo sustituir " + asset)


def import_mesh(name, rows):
    folder = "%s/%s" % (ROOT, name)
    eal.make_directory(folder)
    drop_old_skeleton(name)
    if name in PAINTED:
        import_textures(name)
    skel = unreal.load_asset(skel_path(name)) if eal.does_asset_exist(skel_path(name)) else None
    import_file(os.path.join(export_dir(), "SK_%s.fbx" % name), folder, make_pipeline("skeletal", skel))
    mesh = unreal.load_asset("%s/SK_%s" % (folder, name))
    if not isinstance(mesh, unreal.SkeletalMesh):
        raise RuntimeError("Interchange no creo SK_" + name)
    move_skeleton(mesh, name)
    mesh = unreal.load_asset("%s/SK_%s" % (folder, name))
    names = bone_names(mesh)
    unreal.log("ART_BONES %s count=%d" % (name, len(names)))
    if "Armature" in names or len(names) != ENEMIES[name]:
        raise RuntimeError("Esqueleto incorrecto en %s: %d huesos (se esperaban %d)" % (name, len(names), ENEMIES[name]))
    slots = [str(m.material_slot_name) for m in mesh.materials]
    unreal.log("ART_SLOTS %s %s" % (name, slots))
    if sorted(slots) != ["Body", "Glow"]:
        raise RuntimeError("%s: las ranuras deben ser Body y Glow, hay %s" % (name, slots))
    if name == "Tirador":
        ensure_socket(mesh, "muzzle")
        if mesh.find_socket("muzzle") is None:
            raise RuntimeError("SK_Tirador sin socket muzzle")
    make_lods(mesh, name)
    eal.save_loaded_asset(mesh, only_if_is_dirty=False)


def import_clips(name, row, bal, cls_impact, cls_end, clips=CLIPS):
    anim_dir = "%s/%s/Anims" % (ROOT, name)
    eal.make_directory(anim_dir)
    skel = unreal.load_asset(skel_path(name))
    expect = {
        "Windup": float(row["Windup"]),
        "Attack": float(row["Active"]) + float(row["Recover"]),
        "Stagger": bal["Enemy.Stagger"],
        "Spawn": bal["Enemy.SpawnTime"],
    }
    for clip in clips:
        asset = "A_%s_%s" % (name, clip)
        pipeline = make_pipeline("anim", skel)
        if name in PAINTED:  # armature-only files carry no bind pose: take frame 0 on purpose instead of warning
            pipeline.common_skeletal_meshes_and_animations_properties.set_editor_property("use_t0_as_ref_pose", True)
        import_file(os.path.join(export_dir(), asset + ".fbx"), anim_dir, pipeline)
        anim = unreal.load_asset("%s/%s" % (anim_dir, asset))
        if not isinstance(anim, unreal.AnimSequence):
            raise RuntimeError("Interchange no creo " + asset)
        a_skel = anim.get_editor_property("skeleton")
        length = anim.get_editor_property("sequence_length")
        unreal.log("ART_ANIM %s length=%.4f keys=%d skeleton=%s" % (
            asset, length, anim.get_editor_property("number_of_sampled_keys"), a_skel.get_path_name() if a_skel else None))
        if a_skel is None or a_skel.get_path_name().split(".")[0] != skel_path(name):
            raise RuntimeError("%s no esta sobre SKEL_%s" % (asset, name))
        if anim.get_editor_property("enable_root_motion"):
            anim.set_editor_property("enable_root_motion", False)
        if clip in expect and abs(length - expect[clip]) > 1.5 / FPS:
            raise RuntimeError("%s dura %.3f s y los datos piden %.3f s" % (asset, length, expect[clip]))
        al.remove_all_animation_notify_tracks(anim)
        if clip == "Attack":
            t_hit = round(float(row["ImpactDelay"]) * FPS) / FPS
            t_end = round(float(row["Active"]) * FPS) / FPS
            if not 0.0 <= t_hit < t_end <= length:
                raise RuntimeError("%s: Impact %.3f y ActiveEnd %.3f no caben en el clip (%.3f s)" % (asset, t_hit, t_end, length))
            al.add_animation_notify_track(anim, "Impact")
            al.add_animation_notify_event(anim, "Impact", t_hit, cls_impact)
            al.add_animation_notify_track(anim, "ActiveEnd")
            al.add_animation_notify_event(anim, "ActiveEnd", t_end, cls_end)
            got = sorted((str(e.notify_name), round(al.get_anim_notify_event_trigger_time(e), 4))
                         for e in al.get_animation_notify_events(anim))
            unreal.log("ART_NOTIFY %s expected=(%.4f, %.4f) got=%s" % (asset, t_hit, t_end, got))
            times = sorted(t for _, t in got)
            if len(got) != 2 or abs(times[0] - t_hit) > 1e-3 or abs(times[1] - t_end) > 1e-3:
                raise RuntimeError("%s: notificaciones incorrectas %s" % (asset, got))
        eal.save_loaded_asset(anim, only_if_is_dirty=False)


def import_projectile():
    folder = "%s/Tirador" % ROOT
    import_file(os.path.join(export_dir(), "SM_TiradorProjectile.fbx"), folder, make_pipeline("static"))
    sm = unreal.load_asset(folder + "/SM_TiradorProjectile")
    if not isinstance(sm, unreal.StaticMesh):
        raise RuntimeError("Interchange no creo SM_TiradorProjectile")
    slots = sorted(str(s.material_slot_name) for s in sm.static_materials)
    unreal.log("ART_PROP SM_TiradorProjectile slots=%s extent=%s" % (slots, sm.get_bounds().box_extent))
    eal.save_loaded_asset(sm, only_if_is_dirty=False)


def run():
    rows = enemy_rows()
    bal = balance()
    cls_impact = notify_class("AN_EnemyImpact")
    cls_end = notify_class("AN_EnemyActiveEnd")
    wanted = [n.strip() for n in os.environ.get("CENIZA_ENEMIES", "").split(",") if n.strip()]
    unknown = [n for n in wanted if n not in ENEMIES and n != "Projectile"]
    if unknown:
        raise RuntimeError("CENIZA_ENEMIES: nombres desconocidos %s" % unknown)
    names = [n for n in ENEMIES if not wanted or n in wanted]
    clips = [c.strip() for c in os.environ.get("CENIZA_CLIPS", "").split(",") if c.strip()]
    if clips:
        if not wanted or "Projectile" in wanted or any(c not in CLIPS for c in clips):
            raise RuntimeError("CENIZA_CLIPS necesita CENIZA_ENEMIES con enemigos y clips conocidos: %s" % clips)
        for name in names:
            import_clips(name, rows[name], bal, cls_impact, cls_end, clips)
        return
    if os.environ.get("CENIZA_LODS_ONLY") == "1":
        for name in names:
            mesh = unreal.load_asset("%s/%s/SK_%s" % (ROOT, name, name))
            if mesh is None:
                raise RuntimeError("Falta SK_" + name)
            make_lods(mesh, name)
            eal.save_loaded_asset(mesh, only_if_is_dirty=False)
        return
    for name in names:
        if name not in rows:
            raise RuntimeError("%s no esta en Data/Enemies.csv" % name)
        import_mesh(name, rows[name])
        import_clips(name, rows[name], bal, cls_impact, cls_end)
        eal.save_directory("%s/%s" % (ROOT, name), only_if_is_dirty=True, recursive=True)
    if not wanted or "Projectile" in wanted:
        import_projectile()
    eal.save_directory(ROOT, only_if_is_dirty=True, recursive=True)
    unreal.log("ART_ASSETS enemies=%d" % len(eal.list_assets(ROOT, recursive=True, include_folder=False)))


run()
