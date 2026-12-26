"""Warning marks of the Crystal Guardian on the floor: M_GuardMark (deferred decal) and MI_GuardMark_Sweep, _Spike,
_Shards in /Game/VFX. The game code places, sizes and animates them:
  DecalSize (60, R, R), world rotation (Pitch -90, Yaw = facing). The drawn radius is exactly R (parameter Radius, cm).
  Progress 0..1  fill growing from the centre     Active 0/1  blow in progress     Opacity  fade
  Calm 0/1       Active does not raise the brightness (Reduce Flicker / Reduce Motion)
  HalfArc (rad, sweep and shards)                 Lanes  one lane per shard, at the exact angles of the throw
Readable without colour: ink and light double border, dark hatched ground, pale fill, and a pattern per attack (sweep:
arrows along the turn; spikes: teeth pointing in; shards: arrows along each lane). Nothing depends on time.
  ./Scripts/import.ps1 -Script build_guardian_marks.py
"""
import builtins
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
_previous = getattr(builtins, "CENIZA_NO_BUILD", False)
builtins.CENIZA_NO_BUILD = True
import import_nature as nature  # noqa: E402
builtins.CENIZA_NO_BUILD = _previous
import zones_common  # noqa: E402
from lumbre_common import (custom, eal, finish_compilation, get_material, make_instance, mel, node,  # noqa: E402
                           scalar)

VFX = "/Game/VFX"
F1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1
F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3

# Shared by colour and opacity. Fills: light (0 ink .. 1 cream) and a (coverage).
SHAPE_CODE = """
float R = max(Radius, 1.0);
float f = (UV.x - 0.5) * 2.0 * R;
float s = (UV.y - 0.5) * 2.0 * R;
float r = length(float2(f, s));
float ang = atan2(s, f);
float aa = max(fwidth(f) + fwidth(s), 0.5);
bool circle = Kind > 0.5 && Kind < 1.5;
// Distance to the border, positive inside.
float d = R - r;
if (!circle)
{
    float da = HalfArc - abs(ang);
    float side = da < 1.5707963 ? r * sin(da) : r;
    d = min(d, side);
}
float inside = smoothstep(-aa, aa, d);
float act = saturate(Active);
// Ground: thin dark wash with hatch, so the zone is seen from the start.
float light = 0.0;
float a = 0.34;
float hatch = smoothstep(-aa, aa, abs(frac((f + s) / 56.0) - 0.5) * 56.0 - 18.0);
a += 0.14 * hatch;
// Fill from the centre, with a bright front. Calm: the blow keeps the brightness of the full warning.
float grow = max(saturate(Progress), act);
float front = grow * R;
float filled = smoothstep(-aa, aa, front - r) * step(0.001, grow);
float full = act * (1.0 - saturate(Calm));
light = lerp(light, 1.0, filled * (0.42 + 0.30 * full + 0.14 * filled * (1.0 - hatch)));
a = lerp(a, 0.62 + 0.18 * full, filled);
float lead = (1.0 - smoothstep(9.0 - aa, 9.0 + aa, abs(r - front + 9.0))) * step(0.001, grow) * step(grow, 0.999);
light = lerp(light, 1.0, lead);
a = lerp(a, 0.95, lead);
// Pattern of each attack: ink edged light shapes.
float mark = 1e5;  // signed distance in cm, negative inside the shape
if (Kind < 0.5)
{
    // Chevrons on two arcs, pointing to its left (the way the petal goes).
    float2 radii = float2(0.52, 0.76) * R;
    for (int i = 0; i < 2; i++)
    {
        float along = -ang * radii[i];  // grows towards its left
        float cell = 130.0;
        float x = (frac(along / cell) - 0.5) * cell;
        float y = r - radii[i];
        float v = abs(x + abs(y) * 0.8 - 12.0) - 11.0;
        v = max(v, abs(y) - 34.0);
        float room = (HalfArc - abs(ang)) * radii[i] - 55.0;
        mark = min(mark, max(v, -room));
    }
}
else if (circle)
{
    // Teeth around the rim pointing at the centre, and a ring around the point of the spike.
    float teeth = 8.0;
    float cell = 6.2831853 / teeth;
    float x = (frac(ang / cell + 0.5) - 0.5) * cell * r;
    float t = (R - 36.0 - r) / (R * 0.34);  // 0 at the base, 1 at the tip
    float v = abs(x) - R * 0.13 * saturate(1.0 - t);
    v = max(v, max(-t, t - 1.0) * R * 0.34);
    mark = min(v, abs(r - R * 0.2) - 7.0);
}
else
{
    // One lane per shard at the angles of the code, with arrows pointing out.
    float n = max(floor(Lanes + 0.5), 1.0);
    float step_a = n > 1.0 ? HalfArc * 2.0 / (n - 1.0) : 1.0;
    float i = clamp(floor((ang + HalfArc) / step_a + 0.5), 0.0, n - 1.0);
    float centre = n > 1.0 ? i * step_a - HalfArc : 0.0;
    float across = r * sin(ang - centre);
    float cell = 190.0;
    float x = (frac(r / cell) - 0.5) * cell;
    float v = abs(x + abs(across) * 0.9 - 14.0) - 12.0;
    v = max(v, abs(across) - 36.0);
    mark = max(v, max(170.0 - r, r - (R - 70.0)));
}
float ink = (1.0 - smoothstep(8.0 - aa, 8.0 + aa, mark)) * inside;
float body = 1.0 - smoothstep(-aa, aa, mark);
light = lerp(light, 0.0, ink);
a = lerp(a, 0.85, ink);
// Blow: the arrows and teeth turn to ink (change of shape and tone, also with Calm; the ground does not get brighter).
light = lerp(light, lerp(0.9, 0.0, act), body * inside);
a = lerp(a, 0.92, body * inside);
// Border: ink, broad light line, ink. Thicker while the blow lasts (shape change, also with Calm).
float wide = 20.0 + 14.0 * act;
float outer = 1.0 - smoothstep(wide + 16.0 - aa, wide + 16.0 + aa, d);
float line_ = smoothstep(7.0 - aa, 7.0 + aa, d) * (1.0 - smoothstep(wide + 7.0 - aa, wide + 7.0 + aa, d));
light = lerp(light, 0.0, outer);
a = lerp(a, 0.95, outer);
light = lerp(light, 1.0, line_);
a = lerp(a, 1.0, line_);
"""

COLOUR_CODE = SHAPE_CODE + """
float3 c = lerp(float3(0.012, 0.004, 0.025), float3(0.78, 0.62, 0.30), saturate(light));
""" + nature.TO_SCENE

OPACITY_CODE = SHAPE_CODE + """
return a * inside * saturate(Opacity);
"""

PARAMS = (("Kind", 0.0), ("Radius", 440.0), ("HalfArc", 1.35), ("Lanes", 5.0), ("Progress", 0.0), ("Active", 0.0),
          ("Calm", 0.0), ("Opacity", 1.0), ("Exposure", zones_common.EXPOSURE_SCALE))

# instance -> parameters (Data/Guardian.json: reach 440, halfArc 1.35, radius 170, arc 0.95, count 5)
MARKS = {"MI_GuardMark_Sweep": {"Kind": 0.0, "Radius": 440.0, "HalfArc": 1.35},
         "MI_GuardMark_Spike": {"Kind": 1.0, "Radius": 170.0},
         "MI_GuardMark_Shards": {"Kind": 2.0, "Radius": 1400.0, "HalfArc": 0.475, "Lanes": 5.0}}


def build():
    m = get_material("M_GuardMark", VFX)
    m.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    uv = node(m, unreal.MaterialExpressionTextureCoordinate, -1200, 0)
    nodes = [("UV", uv, "")]
    for i, (name, value) in enumerate(PARAMS):
        nodes.append((name, scalar(m, name, value, -1200, 100 + 90 * i), ""))
    colour = custom(m, COLOUR_CODE, nodes, F3, -600, 0, "MarkColour")
    mel.connect_material_property(colour, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    alpha = custom(m, OPACITY_CODE, nodes[:-1], F1, -600, 500, "MarkAlpha")
    mel.connect_material_property(alpha, "", unreal.MaterialProperty.MP_OPACITY)
    black = node(m, unreal.MaterialExpressionConstant3Vector, -600, 900, constant=unreal.LinearColor(0, 0, 0, 1))
    mel.connect_material_property(black, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.recompile_material(m)
    eal.save_loaded_asset(m, only_if_is_dirty=False)
    return m


def run():
    eal.make_directory(VFX)
    master = build()
    for name, values in MARKS.items():
        make_instance(name, master, values, folder=VFX)
    finish_compilation()
    unreal.log("GUARDIAN marks done in " + VFX)


run()
