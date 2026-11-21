"""Generates the hit windows of A_Attack1..3 from Data/Balance.csv (Combo<n>.HitFrom / Combo<n>.HitTo, seconds).

Format: ONE notify state per attack clip, on the notify track "HitWindow":
    NotifyStateClass = /Game/Characters/Shared/Anims/ANS_HitWindow  (Blueprint of data deriving from AnimNotifyState,
                       created here; the engine base class is abstract)
    NotifyName       = "ANS_HitWindow" (the engine names a Blueprint notify after its class)
    trigger time     = Combo<n>.HitFrom  (seconds from the start of the clip)
    duration         = Combo<n>.HitTo - Combo<n>.HitFrom (seconds)
Read them in C++ from UAnimSequenceBase::Notifies (FAnimNotifyEvent): keep the events whose NotifyStateClass name starts
with "ANS_HitWindow" (or whose track, AnimNotifyTracks[TrackIndex].TrackName, is "HitWindow") and use GetTriggerTime()
and GetDuration(). Never edit by hand: this script clears the notifies of the clips and regenerates them, so changing
Balance.csv and re-importing updates them.
"""
import csv
import os
import unreal

ANIM_DIR = "/Game/Characters/Shared/Anims"
NOTIFY_NAME = "HitWindow"
TRACK = "HitWindow"
al = unreal.AnimationLibrary


def balance():
    path = os.path.join(unreal.SystemLibrary.get_project_directory(), "Data", "Balance.csv")
    with open(path, newline="", encoding="utf-8") as f:
        return {row["Name"]: float(row["Value"]) for row in csv.DictReader(f)}


def hit_window_class():
    """The Blueprint of data ANS_HitWindow (AnimNotifyState); created once, found afterwards."""
    path = ANIM_DIR + "/ANS_HitWindow"
    if not unreal.EditorAssetLibrary.does_asset_exist(path):
        factory = unreal.BlueprintFactory()
        factory.set_editor_property("parent_class", unreal.AnimNotifyState)
        unreal.AssetToolsHelpers.get_asset_tools().create_asset("ANS_HitWindow", ANIM_DIR, unreal.Blueprint, factory)
    bp = unreal.load_asset(path)
    unreal.EditorAssetLibrary.save_loaded_asset(bp, only_if_is_dirty=False)
    return unreal.load_object(None, path + ".ANS_HitWindow_C")


def run():
    values = balance()
    cls = hit_window_class()
    if cls is None:
        raise RuntimeError("No se pudo crear ANS_HitWindow")
    for n in (1, 2, 3):
        clip = "A_Attack%d" % n
        t0, t1 = values["Combo%d.HitFrom" % n], values["Combo%d.HitTo" % n]
        anim = unreal.load_asset("%s/%s" % (ANIM_DIR, clip))
        if anim is None:
            raise RuntimeError("Falta " + clip)
        length = anim.get_editor_property("sequence_length")
        if not (0.0 <= t0 < t1 <= length):
            raise RuntimeError("%s: ventana %.3f-%.3f fuera del clip (%.3f s)" % (clip, t0, t1, length))
        # The clips come from the FBX with no notifies at all: start from a clean slate so the result is always the same.
        al.remove_all_animation_notify_tracks(anim)
        al.add_animation_notify_track(anim, TRACK)
        al.add_animation_notify_state_event(anim, TRACK, t0, t1 - t0, cls)
        evs = list(al.get_animation_notify_events(anim))
        got = [(str(e.notify_name), round(al.get_anim_notify_event_trigger_time(e), 4), round(al.get_anim_notify_event_duration(e), 4))
               for e in evs]
        unreal.log("ART_HIT %s expected=(%.4f, %.4f) got=%s" % (clip, t0, t1 - t0, got))
        if len(got) != 1 or abs(got[0][1] - t0) > 1e-3 or abs(got[0][2] - (t1 - t0)) > 1e-3:
            raise RuntimeError("%s: HitWindow no coincide con Balance.csv" % clip)
        unreal.EditorAssetLibrary.save_loaded_asset(anim, only_if_is_dirty=False)


run()
