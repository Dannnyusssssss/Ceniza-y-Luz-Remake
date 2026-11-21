"""Esqueleto común de los gemelos (misma lista de huesos para Alba y Ciro) y posturas.

Las posiciones se dan en espacio de diseño y el esqueleto se crea en el de exportación (cm, mira a +X).
Orientación de los huesos: eje Y a lo largo del hueso y eje Z hacia delante (+X) salvo en los que ya
apuntan hacia delante (pies), donde Z va hacia arriba. `root` queda con la identidad.
`weapon_r` (no deforma): origen en el centro de la empuñadura, eje X local = dirección de la hoja,
eje Z local = hacia el filo delantero (por donde salen los nudillos), eje Y = normal de la palma.
"""

import math

import bpy
from mathutils import Matrix, Quaternion, Vector

import common as c

SIDES = ("l", "r")

BONE_NAMES = (
    ["root", "pelvis", "spine_01", "spine_02", "spine_03", "neck", "head"]
    + [f"{b}_{s}" for s in SIDES for b in ("clavicle", "upperarm", "lowerarm", "hand")]
    + [f"{f}_0{k}_{s}" for s in SIDES for f in ("thumb", "index", "middle") for k in (1, 2, 3)]
    + [f"{b}_{s}" for s in SIDES for b in ("thigh", "calf", "foot", "ball")]
    + ["weapon_r"]
    + [f"hair_side_{s}_0{k}" for s in SIDES for k in (1, 2)]
    + [f"hair_back_{s}_0{k}" for s in ("l", "c", "r") for k in (1, 2, 3)]
    + ["hair_top_01"]
    + [f"cape_{s}_0{k}" for s in ("l", "c", "r") for k in (1, 2, 3)]
    + [f"scarf_{s}_0{k}" for s in SIDES for k in (1, 2, 3, 4)]
    + [f"skirt_{p}_{s}" for s in SIDES for p in ("front", "side", "back")]
)
# Paneles de la falda: acimut desde el frente hacia su izquierda (+X), en grados (el lado derecho, reflejado).
SKIRT_PANELS = {"front": 35.0, "side": 90.0, "back": 145.0}
NON_DEFORM = {"root", "weapon_r"}


def _m(p, sx):
    return Vector((p[0] * sx, p[1], p[2]))


def bone_layout(p, joints, grip):
    """Devuelve {nombre: (cabeza, cola, padre)} en espacio de diseño."""
    import body as bd

    L = {}
    L["root"] = (Vector((0, 0, 0)), Vector((0.20, 0, 0)), None)
    L["pelvis"] = (Vector((0, 0.010, 0.930)), Vector((0, 0.006, 1.010)), "root")
    L["spine_01"] = (Vector((0, 0.006, 1.010)), Vector((0, 0.002, 1.110)), "pelvis")
    L["spine_02"] = (Vector((0, 0.002, 1.110)), Vector((0, 0.000, 1.210)), "spine_01")
    L["spine_03"] = (Vector((0, 0.000, 1.210)), Vector((0, 0.008, 1.375)), "spine_02")
    L["neck"] = (Vector((0, 0.010, 1.380)), Vector((0, 0.016, 1.460)), "spine_03")
    L["head"] = (Vector((0, 0.016, 1.460)), Vector((0, 0.018, 1.678)), "neck")
    for sx, s in ((1, "l"), (-1, "r")):
        _d, _front, _palm, knuckle = bd.hand_frame(p, sx)
        L[f"clavicle_{s}"] = (_m((0.020, -0.004, 1.352), sx), _m(p["shoulder"], sx), "spine_03")
        L[f"upperarm_{s}"] = (_m(p["shoulder"], sx), _m(p["elbow"], sx), f"clavicle_{s}")
        L[f"lowerarm_{s}"] = (_m(p["elbow"], sx), _m(p["wrist"], sx), f"upperarm_{s}")
        L[f"hand_{s}"] = (_m(p["wrist"], sx), knuckle, f"lowerarm_{s}")
        for f in ("thumb", "index", "middle"):
            pts = joints[sx][f]
            for k in range(3):
                parent = f"hand_{s}" if k == 0 else f"{f}_0{k}_{s}"
                L[f"{f}_0{k + 1}_{s}"] = (pts[k].copy(), pts[k + 1].copy(), parent)
        L[f"thigh_{s}"] = (_m(p["hip"], sx), _m(p["knee"], sx), "pelvis")
        L[f"calf_{s}"] = (_m(p["knee"], sx), _m(p["ankle"], sx), f"thigh_{s}")
        L[f"foot_{s}"] = (_m(p["ankle"], sx), _m(p["ball"], sx), f"calf_{s}")
        L[f"ball_{s}"] = (_m(p["ball"], sx), _m(p["toe"], sx), f"foot_{s}")
        L[f"hair_side_{s}_01"] = (_m((0.090, -0.032, 1.555), sx), _m((0.095, -0.040, 1.490), sx), "head")
        L[f"hair_side_{s}_02"] = (_m((0.095, -0.040, 1.490), sx), _m((0.104, -0.040, 1.420), sx), f"hair_side_{s}_01")
        for k, (z0, z1) in enumerate(((1.385, 1.300), (1.300, 1.215), (1.215, 1.130), (1.130, 1.045))):
            parent = "spine_03" if k == 0 else f"scarf_{s}_0{k}"
            L[f"scarf_{s}_0{k + 1}"] = (_m((0.030, 0.075 + 0.02 * k, z0), sx), _m((0.032, 0.095 + 0.02 * k, z1), sx), parent)
    for s, x in (("l", 0.075), ("c", 0.0), ("r", -0.075)):
        pts = [Vector((x, 0.100, 1.470)), Vector((x * 1.25, 0.125, 1.300)), Vector((x * 1.3, 0.140, 1.150)),
               Vector((x * 1.25, 0.150, 1.030))]
        for k in range(3):
            parent = "head" if k == 0 else f"hair_back_{s}_0{k}"
            L[f"hair_back_{s}_0{k + 1}"] = (pts[k], pts[k + 1], parent)
        cx = x * 1.55
        cpts = [Vector((cx, 0.085, 1.335)), Vector((cx * 1.05, 0.105, 1.165)), Vector((cx * 1.1, 0.118, 0.995)),
                Vector((cx * 1.2, 0.145, 0.815))]
        for k in range(3):
            parent = "spine_03" if k == 0 else f"cape_{s}_0{k}"
            L[f"cape_{s}_0{k + 1}"] = (cpts[k], cpts[k + 1], parent)
    L["hair_top_01"] = (Vector((0, -0.010, 1.668)), Vector((0, -0.030, 1.700)), "head")
    # Falda: un hueso por panel, de la cintura al bajo (Alba los pesa; en Ciro existen sin pesos).
    import outfit as of

    for sx, s in ((1, "l"), (-1, "r")):
        for panel, phi in SKIRT_PANELS.items():
            a = math.radians(270.0 + phi * sx)
            L[f"skirt_{panel}_{s}"] = (of.skirt_point(p, a, 0.10), of.skirt_point(p, a, 1.0), "pelvis")
    head, blade_dir, palm = grip
    L["weapon_r"] = (head, head + palm * 0.08, "hand_r")
    # La cabeza y el pelo se agrandan juntos (ver head.head_matrix): sus huesos también.
    import head as hd

    xf = hd.head_matrix()
    h, t, par = L["head"]
    L["head"] = (h, xf @ t, par)
    for name in list(L):
        if name.startswith("hair_"):
            h, t, par = L[name]
            L[name] = (xf @ h, xf @ t, par)
    missing = set(BONE_NAMES) - set(L)
    extra = set(L) - set(BONE_NAMES)
    if missing or extra:
        raise RuntimeError(f"Esqueleto incompleto: faltan {sorted(missing)}, sobran {sorted(extra)}")
    return L


def create_armature(layout, blade_dir_design, name="Armature"):
    """Crea el esqueleto en espacio de exportación. El objeto se llama "Armature" (Unreal no lo añade como hueso)."""
    data = bpy.data.armatures.new(name)
    obj = bpy.data.objects.new(name, data)
    bpy.context.scene.collection.objects.link(obj)
    view_layer = bpy.context.view_layer
    for o in view_layer.objects:
        o.select_set(False)
    view_layer.objects.active = obj
    obj.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    edit = data.edit_bones
    front = Vector((1, 0, 0))
    up = Vector((0, 0, 1))
    for bone_name in BONE_NAMES:
        head, tail, parent = layout[bone_name]
        b = edit.new(bone_name)
        b.head = c.to_export(head)
        b.tail = c.to_export(tail)
        b.use_deform = bone_name not in NON_DEFORM
        d = (b.tail - b.head).normalized()
        if bone_name == "root":
            b.align_roll(up)
        elif bone_name == "weapon_r":
            x_axis = c.dir_to_export(blade_dir_design).normalized()
            b.align_roll(x_axis.cross(d))
        else:
            b.align_roll(up if abs(d.dot(front)) > 0.7 else front)
        if parent:
            b.parent = edit[parent]
            b.use_connect = False
    bpy.ops.object.mode_set(mode="OBJECT")
    for pb in obj.pose.bones:
        pb.rotation_mode = "QUATERNION"
    return obj


def weapon_axes(armature):
    """Ejes del hueso weapon_r en reposo (para comprobar que X sigue a la hoja)."""
    m = armature.data.bones["weapon_r"].matrix_local.to_3x3()
    return m.col[0].normalized(), m.col[1].normalized(), m.col[2].normalized()


def bind(mesh_obj, armature):
    mesh_obj.parent = armature
    mod = mesh_obj.modifiers.new("Armature", "ARMATURE")
    mod.object = armature
    mod.use_vertex_groups = True


# ---------------------------------------------------------------------------
# Posturas (giros en ejes globales del espacio de diseño, relativos al padre)
# ---------------------------------------------------------------------------

AXES = {"x": Vector((1, 0, 0)), "y": Vector((0, 1, 0)), "z": Vector((0, 0, 1))}


def _rotation(spec):
    q = Quaternion()
    for axis, degrees in spec:
        vec = AXES[axis] if isinstance(axis, str) else Vector(axis).normalized()
        q = Quaternion(vec, math.radians(degrees)) @ q
    return q


def apply_pose(armature, pose):
    """`pose` = {hueso: [(eje, grados), ...]} con eje 'x'/'y'/'z' o un vector; '@loc:hueso': (x, y, z) en metros."""
    for pb in armature.pose.bones:
        pb.rotation_quaternion = Quaternion()
        pb.location = Vector((0, 0, 0))
        pb.scale = Vector((1, 1, 1))
    for key, value in pose.items():
        if key.startswith("@loc:"):
            pb = armature.pose.bones[key[5:]]
            rest = pb.bone.matrix_local.to_3x3()
            pb.location = rest.inverted() @ (c.dir_to_export(value) * c.EXPORT_SCALE)
            continue
        pb = armature.pose.bones[key]
        rest = pb.bone.matrix_local.to_quaternion()
        rot = value if isinstance(value, Quaternion) else _rotation(value)
        q = c.EXPORT_ROT @ rot @ c.EXPORT_ROT.inverted()
        pb.rotation_quaternion = rest.inverted() @ q @ rest
    bpy.context.view_layer.update()


def rest_pose(armature):
    apply_pose(armature, {})


# ---------------------------------------------------------------------------
# Posturas por direcciones: se dice hacia dónde apunta cada hueso (espacio de diseño) y se calculan los giros
# ---------------------------------------------------------------------------

def frame_quat(a0, b0, a1, b1):
    """Giro que lleva el par (a0, b0) al par (a1, b1): a0 -> a1 exacto y el plano de b0 al de b1."""

    def basis(a, b):
        x = Vector(a).normalized()
        z = x.cross(Vector(b)).normalized()
        y = z.cross(x)
        return Matrix((x, y, z)).transposed()

    return (basis(a1, b1) @ basis(a0, b0).inverted()).to_quaternion()


def rest_dir(layout, name):
    head, tail, _parent = layout[name]
    return (tail - head).normalized()


def world_to_relative(layout, deltas):
    """`deltas` = {hueso: giro en mundo (cuaternión)}. Los que no aparecen heredan el del padre.

    Devuelve el diccionario de posturas para `apply_pose` (giro relativo al padre en ejes globales).
    """
    world = {}
    pose = {}
    for name in BONE_NAMES:
        parent = layout[name][2]
        dp = world.get(parent, Quaternion()) if parent else Quaternion()
        d = deltas.get(name)
        if d is None:
            world[name] = dp
            continue
        world[name] = d
        rel = dp.inverted() @ d
        if abs(rel.angle) > 1e-5:
            pose[name] = rel
    return pose, world


def limb_deltas(layout, upper, lower, upper_target, lower_target):
    """Giros de muslo/brazo y pantorrilla/antebrazo con la articulación como bisagra limpia."""
    u0, l0 = rest_dir(layout, upper), rest_dir(layout, lower)
    h0 = u0.cross(l0)
    if h0.length < 1e-4:
        h0 = u0.cross(Vector((0, -1, 0)))
    ut, lt = Vector(upper_target).normalized(), Vector(lower_target).normalized()
    ht = ut.cross(lt)
    if ht.length < 1e-4:
        ht = h0
    return frame_quat(u0, h0, ut, ht), frame_quat(l0, h0, lt, ht)


def twist_part(q, axis):
    axis = Vector(axis).normalized()
    v = Vector((q.x, q.y, q.z))
    proj = axis * v.dot(axis)
    t = Quaternion((q.w, proj.x, proj.y, proj.z))
    if t.magnitude < 1e-6:
        return Quaternion()
    t.normalize()
    return t


def curl(axis, degrees):
    return Quaternion(Vector(axis).normalized(), math.radians(degrees))
