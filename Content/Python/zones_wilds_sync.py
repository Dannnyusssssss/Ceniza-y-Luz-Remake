"""Moves the entry, exit and enemy points of a built map to where the data has them now, without rebuilding the map (its look
stays as approved). Used by build_zones.py with CENIZA_ZONE_SYNC=<zone id>.
"""
import unreal

from zones_common import ELL, Level, rot


def sync_points(zone):
    lv = Level(zone)
    found = {(str(a.tags[0]), str(a.tags[1])): a for a in ELL.get_all_level_actors() if len(a.tags) > 1}

    def put(ident, kind, location, yaw, spawn):
        actor = found.get((ident, kind))
        if actor is None:
            actor = spawn(unreal.Vector(*location))
            lv.register(actor, ident, kind)
            unreal.log("ZONES SYNC added %s %s" % (kind, ident))
        elif (actor.get_actor_location() - unreal.Vector(*location)).length() > 1.0:
            actor.set_actor_location(unreal.Vector(*location), False, True)
            unreal.log("ZONES SYNC moved %s %s" % (kind, ident))
        if yaw is not None:
            actor.set_actor_rotation(rot(yaw=yaw), True)

    def point(location):
        return ELL.spawn_actor_from_class(unreal.TargetPoint, location, rot())

    for e in zone["entries"]:
        put(e["id"], "Entry", (e["X"], e["Y"], lv.ground(e["X"], e["Y"]) + 100), e["YawDegrees"], point)
    for e in zone["enemies"]:
        put(e["id"], "EnemyGroup", (e["X"], e["Y"], lv.ground(e["X"], e["Y"])), 180.0, point)
    for e in zone["exits"]:
        def box(location, e=e):
            a = ELL.spawn_actor_from_class(unreal.TriggerBox, location, rot())
            a.get_component_by_class(unreal.BoxComponent).set_box_extent(unreal.Vector(e["halfX"], e["halfY"], 150))
            return a

        put(e["id"], "Exit", (e["X"], e["Y"], 150), None, box)
    for g in zone["gates"]:
        unreal.log("ZONES SYNC gate %s present: %s" % (g["id"], (g["id"], "Gate") in found))
