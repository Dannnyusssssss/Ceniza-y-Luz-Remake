"""Unseen bodies that only the camera probe meets (used by build_zones.py). The bodies of the player, the enemies, the
projectiles, the ground and wall traces and the NavMesh pass through them. Their boxes are measured on the models, in
height bands, so that they reach the real top of each one."""
import math

import unreal

from zones_common import SHAPES, rot

BAND = 30.0
MARGIN = 4.0  # the near plane reaches a few cm past the probe
MERGE = 6.0
PREFIXES = ("SM_Wall", "SM_Ruin", "SM_MuralStone", "SM_PuzzleSolid", "SM_StandingStone", "SM_SanctuaryColumn",
            "SM_SanctuaryBeam", "SM_House", "SM_Well", "SM_Stall", "SM_GatePlank")
SKIP = ("Leaves", "Petals", "Glass")
_bands = {}


def bands(mesh):
    """[(x0, x1, y0, y1, z0, z1)] in the frame of the mesh: the bounds of its triangles inside each height band."""
    name = mesh.get_name()
    if name in _bands:
        return _bands[name]
    triangles = []
    slots = [str(s.material_slot_name) for s in mesh.static_materials]
    editor = (unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
              or unreal.new_object(unreal.StaticMeshEditorSubsystem))  # no subsystem in a commandlet
    for section in range(mesh.get_num_sections(0)):
        if slots[editor.get_lod_material_slot(mesh, 0, section)] in SKIP:
            continue
        data = unreal.ProceduralMeshLibrary.get_section_from_static_mesh(mesh, 0, section)
        points, indices = data[0], data[1]
        for i in range(0, len(indices), 3):
            triangles.append([(points[indices[i + k]].x, points[indices[i + k]].y, points[indices[i + k]].z)
                              for k in range(3)])
    low = max(0.0, min(v[2] for t in triangles for v in t))
    top = max(v[2] for t in triangles for v in t)
    found = []
    z0 = low
    while z0 < top - 0.5:
        z1 = min(top, z0 + BAND)
        xs, ys = [], []
        for t in triangles:
            for a, b in ((t[0], t[1]), (t[1], t[2]), (t[2], t[0])):
                if z0 <= a[2] <= z1:
                    xs.append(a[0])
                    ys.append(a[1])
                for z in (z0, z1):
                    if (a[2] - z) * (b[2] - z) < 0:
                        f = (z - a[2]) / (b[2] - a[2])
                        xs.append(a[0] + (b[0] - a[0]) * f)
                        ys.append(a[1] + (b[1] - a[1]) * f)
        if xs:
            box = [min(xs), max(xs), min(ys), max(ys), z0, z1]
            last = found[-1] if found else None
            if last and abs(last[5] - z0) < 0.5 and all(abs(last[i] - box[i]) <= MERGE for i in range(4)):
                last[0], last[2] = min(last[0], box[0]), min(last[2], box[2])
                last[1], last[3] = max(last[1], box[1]), max(last[3], box[3])
                last[5] = z1
            else:
                found.append(box)
        z0 = z1
    found[-1][5] += MARGIN
    _bands[name] = found
    return found


def camera_only(component):
    component.set_collision_profile_name("BlockAll")
    component.set_collision_enabled(unreal.CollisionEnabled.QUERY_ONLY)
    # Not WorldStatic: the ground, wall and projectile traces of the game ask for static objects.
    component.set_collision_object_type(unreal.CollisionChannel.ECC_DESTRUCTIBLE)
    component.set_collision_response_to_all_channels(unreal.CollisionResponseType.ECR_IGNORE)
    component.set_collision_response_to_channel(unreal.CollisionChannel.ECC_CAMERA, unreal.CollisionResponseType.ECR_BLOCK)
    component.set_editor_property("can_ever_affect_navigation", False)


def boxes(mesh, transform):
    """World transforms of the basic cube for one placed model (turned about Z only)."""
    at, s = transform.translation, transform.scale3d
    yaw = transform.rotation.rotator().yaw
    c, sn = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    out = []
    for x0, x1, y0, y1, z0, z1 in bands(mesh):
        cx, cy = (x0 + x1) / 2.0 * s.x, (y0 + y1) / 2.0 * s.y
        out.append(unreal.Transform(
            location=unreal.Vector(at.x + cx * c - cy * sn, at.y + cx * sn + cy * c, at.z + (z0 + z1) / 2.0 * s.z),
            rotation=rot(yaw=yaw),
            scale=unreal.Vector(((x1 - x0) * s.x + 2 * MARGIN) / 100.0, ((y1 - y0) * s.y + 2 * MARGIN) / 100.0,
                                (z1 - z0) * s.z / 100.0)))
    return out


def camera_bodies(lv, actors):
    """Bodies for every placed model that hides the view. The ones of a gate hang from its root: they open with it."""
    fixed = []
    for a in sorted(actors, key=lambda actor: actor.get_actor_label()):
        for component in a.get_components_by_class(unreal.StaticMeshComponent):
            mesh = component.static_mesh
            if not mesh or not mesh.get_name().startswith(PREFIXES) or mesh.get_name() == "SM_WellWater":
                continue
            if isinstance(component, unreal.InstancedStaticMeshComponent):
                placed = [component.get_instance_transform(i, True) for i in range(component.get_instance_count())]
            else:
                placed = [component.get_world_transform()]
            gate = a.get_attach_parent_actor() if mesh.get_name().startswith("SM_GatePlank") else None
            for t in placed:
                if gate is None:
                    fixed += boxes(mesh, t)
                    continue
                for b in boxes(mesh, t):
                    size = (b.scale3d.x * 100.0, b.scale3d.y * 100.0, b.scale3d.z * 100.0)
                    part = lv.shape("Cube", (b.translation.x, b.translation.y, b.translation.z), size, None,
                                    rotation=b.rotation.rotator(), parent=gate, ident=str(gate.tags[0]), visible=False)
                    camera_only(part.static_mesh_component)
    body = lv.instances(SHAPES + "Cube", fixed, "CameraBody", collide=True, visible=False)
    if body:
        camera_only(body.get_components_by_class(unreal.HierarchicalInstancedStaticMeshComponent)[0])
