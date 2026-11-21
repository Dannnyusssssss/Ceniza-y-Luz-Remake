"""Read-only check of the imported art (run by hand after import_art.py): logs sorted VERIFY_* lines so two runs can be
compared. Fails on a wrong bone count, a missing socket, a clip off the skeleton or a hit window that differs from Balance.csv."""
import csv
import os
import unreal

eal = unreal.EditorAssetLibrary
al = unreal.AnimationLibrary
SKEL = "/Game/Characters/Shared/SKEL_Twins"
lines = []


def out(text):
    lines.append(text)


def balance():
    path = os.path.join(unreal.SystemLibrary.get_project_directory(), "Data", "Balance.csv")
    with open(path, newline="", encoding="utf-8") as f:
        return {r["Name"]: float(r["Value"]) for r in csv.DictReader(f)}


def run():
    for folder in ("/Game/Characters/Alba", "/Game/Characters/Ciro", "/Game/Characters/Shared", "/Game/Props/Blade", "/Game/Props/Dummy"):
        for a in sorted(eal.list_assets(folder, recursive=True, include_folder=False)):
            out("VERIFY_ASSET " + a)
    for name in ("Alba", "Ciro"):
        mesh = unreal.load_asset("/Game/Characters/%s/SK_%s" % (name, name))
        comp = unreal.new_object(unreal.SkeletalMeshComponent)
        comp.set_skeletal_mesh_asset(mesh)
        bones = [str(comp.get_bone_name(i)) for i in range(comp.get_num_bones())]
        sub = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
        out("VERIFY_MESH %s bones=%d armature=%s sockets=%d lods=%d skeleton=%s slots=%s" % (
            name, len(bones), "Armature" in bones, mesh.num_sockets(), sub.get_lod_count(mesh),
            mesh.get_editor_property("skeleton").get_path_name(), [str(m.material_slot_name) for m in mesh.materials]))
        sock = mesh.find_socket("weapon_r")
        out("VERIFY_SOCKET %s name=%s bone=%s" % (name, sock.get_editor_property("socket_name") if sock else None,
                                                  sock.get_editor_property("bone_name") if sock else None))
        if len(bones) != 79 or "Armature" in bones or mesh.num_sockets() != 1 or sock is None:
            raise RuntimeError("Malla %s incorrecta (huesos, Armature o socket weapon_r sin nombre)" % name)
    values = balance()
    for a in sorted(eal.list_assets("/Game/Characters/Shared/Anims", recursive=False, include_folder=False)):
        anim = unreal.load_asset(a)
        if not isinstance(anim, unreal.AnimSequence):
            continue
        evs = [(str(e.notify_name), round(al.get_anim_notify_event_trigger_time(e), 4), round(al.get_anim_notify_event_duration(e), 4))
               for e in al.get_animation_notify_events(anim)]
        out("VERIFY_ANIM %s length=%.4f keys=%d root_motion=%s skeleton=%s notifies=%s" % (
            anim.get_name(), anim.get_editor_property("sequence_length"), anim.get_editor_property("number_of_sampled_keys"),
            anim.get_editor_property("enable_root_motion"), anim.get_editor_property("skeleton").get_path_name(), evs))
        if anim.get_editor_property("skeleton").get_path_name().split(".")[0] != SKEL:
            raise RuntimeError(anim.get_name() + " fuera de SKEL_Twins")
        n = anim.get_name()
        if n.startswith("A_Attack"):
            i = n[-1]
            want = (values["Combo%s.HitFrom" % i], values["Combo%s.HitTo" % i] - values["Combo%s.HitFrom" % i])
            if len(evs) != 1 or abs(evs[0][1] - want[0]) > 1e-3 or abs(evs[0][2] - want[1]) > 1e-3:
                raise RuntimeError("%s: HitWindow distinto de Balance.csv" % n)
    for line in lines:
        unreal.log(line)


run()
