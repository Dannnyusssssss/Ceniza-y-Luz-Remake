"""Seeded placement shared by the dressing of the Swamp and the Cave: where decoration may go, and spreading over it."""
import math
import random

import unreal

from zones_common import ELL, load, rot
from zones_scatter import Spots, segment_distance


class Room:
    """The free spots of a zone: the exclusions of the data (zones_scatter.Spots) plus circles and corridors of its own."""

    def __init__(self, zone, puzzles, extra=(), lanes=()):
        self.zone = zone
        self.spots = Spots(zone, puzzles)
        self.spots.circles += [(s["X"], s["Y"], 450.0) for s in zone["shrines"]]
        self.spots.circles += list(extra)
        self.lanes = [dict(zip(("AX", "AY", "BX", "BY"), lane[:4]), width=lane[4]) for lane in lanes]
        self.rng = random.Random(zone["scatter"]["seed"])

    def free(self, x, y, margin, clearings=False):
        if any(segment_distance(x, y, p)[0] < p["width"] / 2.0 + margin for p in self.lanes):
            return False
        return self.spots.free(x, y, margin, clearings)

    def spread(self, count, margin, action, gap=0.0, clearings=False, inset=150.0, area=None):
        """action(x, y) on `count` free places of the zone (or of area = (x0, x1, y0, y1))."""
        hx, hy = self.zone["halfX"] - inset, self.zone["halfY"] - inset
        x0, x1, y0, y1 = area or (-hx, hx, -hy, hy)
        done = []
        for _ in range(count * 60):
            if len(done) >= count:
                break
            x, y = self.rng.uniform(x0, x1), self.rng.uniform(y0, y1)
            if self.free(x, y, margin, clearings) and all(math.hypot(x - a, y - b) >= gap for a, b in done):
                done.append((x, y))
                action(x, y)
        unreal.log("ZONES %s placed %d of %d" % (self.zone["id"], len(done), count))


def fireflies(lv, places):
    """Boxes of 12 x 12 x 2 m of still lights along the walk."""
    system = load("/Game/VFX/NS_Fireflies")
    for x, y in places:
        a = ELL.spawn_actor_from_class(unreal.NiagaraActor, unreal.Vector(x, y, lv.ground(x, y) + 130.0), rot())
        a.get_component_by_class(unreal.NiagaraComponent).set_asset(system)
        lv.register(a, "", "Fireflies")
