"""Punto de entrada que ejecuta Blender en segundo plano para un modelo (lo llama Scripts/art.ps1).

  blender --background --factory-startup --python Art/scripts/build.py -- --model Ciro --mode generate
          --repo <raíz del repo> [--previews <carpeta>] [--out <raíz de salida>] --report <archivo.json>

Modelos: Alba, Ciro (SK_*), Blade, Dummy (SM_*) y Anims (los clips A_* compartidos; necesita alba.blend).
Enemigos: Brumilla, Acechador, Coloso, Tirador (SK_* + sus clips A_<Nombre>_*) y Projectile (SM_TiradorProjectile);
su tubería está en enemies/enemy_kit.py.
Modos:
  generate  construye desde los scripts, guarda el .blend, exporta el FBX (y la textura) y verifica.
  export    abre el .blend tal cual (retocado a mano), exporta y verifica.
  previews  abre el .blend y solo hace las vistas previas.
La verificación reimporta cada FBX en una escena vacía y comprueba huesos (lista y orden comunes), triángulos,
materiales, regiones del color de vértice, pesos, escala, orientación y, en los clips, duración, raíz quieta,
pies que no patinan ni atraviesan el suelo y que el golpe pasa por delante entre HitFrom y HitTo.
Escribe un informe JSON y termina con código 1 si algo falla.
"""

import argparse
import json
import math
import os
import sys
import traceback

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
for sub in ("lib", "characters", "props", "enemies"):
    sys.path.insert(0, os.path.join(HERE, sub))

import bpy  # noqa: E402
from mathutils import Vector  # noqa: E402

import common as c  # noqa: E402
import preview as pv  # noqa: E402
import skeleton as sk  # noqa: E402

CHAR_BUDGET = {"triangles": 60000, "materials": 6, "bones": 90, "texture": 2048}
MODELS = {
    "Alba": {"blend": "Art/source/alba.blend", "fbx": "Art/export/SK_Alba.fbx", "kind": "character",
             "budget": {**CHAR_BUDGET, "triangles": 280000}, "texture": "T_Alba_Face", "module": "alba",
             "painted": {"Body": "T_Alba_Body", "Hair": "T_Alba_Hair"},
             "materials": ["Body", "Hair", "Face"], "regions": set(range(13)), "height": (165.0, 176.0)},
    "Ciro": {"blend": "Art/source/ciro.blend", "fbx": "Art/export/SK_Ciro.fbx", "kind": "character",
             "budget": {**CHAR_BUDGET, "triangles": 280000}, "texture": "T_Ciro_Face", "module": "ciro",
             "painted": {"Body": "T_Ciro_Body", "Hair": "T_Ciro_Hair"},
             "materials": ["Body", "Hair", "Face"], "regions": set(range(13)), "height": (165.0, 176.0)},
    "Blade": {"blend": "Art/source/blade.blend", "fbx": "Art/export/SM_Blade.fbx", "kind": "prop",
              "budget": {"triangles": 5000, "materials": 2, "bones": 0, "texture": 0},
              "materials": ["Blade", "Hilt"], "regions": {c.BLADE, c.HILT, c.GUARD}, "height": None},
    "Dummy": {"blend": "Art/source/dummy.blend", "fbx": "Art/export/SM_Dummy.fbx", "kind": "prop",
              "budget": {"triangles": 5000, "materials": 2, "bones": 0, "texture": 0},
              "materials": ["Body"], "regions": None, "height": (185.0, 195.0), "front_region": c.CLOTH},
    "Anims": {"blend": "Art/source/anims.blend", "fbx": "Art/export", "kind": "anims"},
}


def _enemy(name, height, zmin=(-0.6, 0.6), outline=0.35, kind="enemy", mesh=None, fbx=None, row=None, blend=None):
    """Entrada de un enemigo (o del proyectil) para enemies/enemy_kit.py."""
    return {"blend": blend or f"Art/source/{name.lower()}.blend", "fbx": fbx or f"Art/export/SK_{name}.fbx",
            "kind": kind, "module_name": name.lower(), "row": row or name, "mesh": mesh or f"SK_{name}",
            "height": height, "zmin": zmin, "outline": outline}


MODELS.update({
    "Projectile": _enemy("Projectile", (55.0, 75.0), zmin=(-40.0, -25.0), kind="projectile",
                         mesh="SM_TiradorProjectile", fbx="Art/export/SM_TiradorProjectile.fbx", row="Tirador",
                         blend="Art/source/tirador_projectile.blend"),
})

# --- Hito 4 D: personajes no jugables (npcs/npc_kit.py) y objetos de Lumbre (props/lumbre_props.py) ---
sys.path.insert(0, os.path.join(HERE, "npcs"))
NPC_REGIONS = {c.SKIN, c.HAIR, c.EYES, c.IRIS, c.OUTFIT, c.OUTFIT_DARK, c.ACCENT, c.PANTS, c.BOOTS}
MODELS.update({
    "Oren": {"blend": "Art/source/oren.blend", "fbx": "Art/export/SK_Oren.fbx", "kind": "character", "kit": "npc_kit",
             "module_name": "oren", "budget": CHAR_BUDGET, "materials": ["Body", "Hair", "Face"],
             "regions": NPC_REGIONS, "height": (160.0, 182.0)},
    "Villager": {"blend": "Art/source/villager.blend", "fbx": "Art/export/SK_Villager.fbx", "kind": "character",
                 "kit": "npc_kit", "module_name": "villager", "budget": {**CHAR_BUDGET, "triangles": 30000},
                 "materials": ["Body", "Hair", "Face"], "regions": NPC_REGIONS, "height": (160.0, 182.0)},
    "LumbreProps": {"blend": "Art/source/lumbre_props.blend", "fbx": "Art/export", "kind": "props",
                    "kit": "lumbre_props"},
})
# --- fin Hito 4 D ---


def _folk(name, height):
    """Entrada de un vecino con malla propia (npcs/folk_kit.py). La altura cuenta con lo que lleva puesto en la cabeza."""
    return {"blend": f"Art/source/{name.lower()}.blend", "fbx": f"Art/export/SK_{name}.fbx", "kind": "character", "kit": "npc_kit",
            "module_name": name.lower(), "budget": CHAR_BUDGET, "materials": ["Body", "Hair", "Face"], "regions": NPC_REGIONS,
            "height": height}


MODELS.update({
    "Ilse": _folk("Ilse", (175.0, 186.0)),
    "Teo": _folk("Teo", (168.0, 182.0)),
    "Mara": _folk("Mara", (190.0, 212.0)),
})

# --- Hito 4.5 C: árbol, hierba y colinas (props/nature.py) ---
MODELS["Nature"] = {"blend": "Art/source/nature.blend", "fbx": "Art/export", "kind": "props", "kit": "nature"}
# --- Hito 4.5 D: arquitectura y pueblo (props/village.py) ---
MODELS["Village"] = {"blend": "Art/source/village.blend", "fbx": "Art/export", "kind": "props", "kit": "village"}
# --- Hito 4.5 D2: santuario y pozo, casas, árboles y bosque (props/scenery_kit.py) y reposo de los aldeanos ---
MODELS["Sanctuary"] = {"blend": "Art/source/sanctuary.blend", "fbx": "Art/export", "kind": "props", "kit": "sanctuary"}
MODELS["Forest"] = {"blend": "Art/source/forest.blend", "fbx": "Art/export", "kind": "props", "kit": "forest"}
MODELS["Puzzles"] = {"blend": "Art/source/puzzles.blend", "fbx": "Art/export", "kind": "props", "kit": "puzzles"}
MODELS["Trees"] = {"blend": "Art/source/trees.blend", "fbx": "Art/export", "kind": "props", "kit": "trees"}
MODELS["Houses"] = {"blend": "Art/source/houses.blend", "fbx": "Art/export", "kind": "props", "kit": "houses"}
# --- Hito 5 D: entorno de la Ciénaga y de la Cueva (props/zone_kit.py) ---
MODELS["Swamp"] = {"blend": "Art/source/swamp.blend", "fbx": "Art/export", "kind": "props", "kit": "swamp"}
MODELS["Cave"] = {"blend": "Art/source/cave.blend", "fbx": "Art/export", "kind": "props", "kit": "cave"}
# --- Hito 5 G: el Guardián de Cristal, su coraza, la púa, el fragmento y sus clips (enemies/guardian_rig.py) ---
MODELS["Guardian"] = {"blend": "Art/source/guardian.blend", "fbx": "Art/export", "kind": "props", "kit": "guardian_rig"}
# --- Hito 5.5: el Coloso de Bruma, con texturas pintadas y 26 huesos (enemies/coloso_rig.py) ---
MODELS["Coloso"] = {"blend": "Art/source/coloso.blend", "fbx": "Art/export", "kind": "props", "kit": "coloso_rig"}
# Brumilla, Acechador y Tirador: bruma esculpida con texturas pintadas (enemies/beast_rig.py)
for _name in ("Brumilla", "Acechador", "Tirador"):
    MODELS[_name] = {"blend": f"Art/source/{_name.lower()}.blend", "fbx": "Art/export", "kind": "props", "kit": "beast_rig", "module_name": _name.lower()}
MODELS["NpcAnims"] = {"blend": "Art/source/npc_anims.blend", "fbx": "Art/export", "kind": "props", "kit": "npc_anims"}
# --- Hito 5 G: los clips de habilidad de los gemelos, A_Air y A_Pulse (characters/skill_anims.py) ---
MODELS["SkillAnims"] = {"blend": "Art/source/skill_anims.blend", "fbx": "Art/export", "kind": "props", "kit": "skill_anims"}


def parse_args():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    ap = argparse.ArgumentParser()
    ap.add_argument("--model", required=True, choices=sorted(MODELS))
    ap.add_argument("--mode", required=True, choices=("generate", "export", "previews"))
    ap.add_argument("--repo", required=True)
    ap.add_argument("--previews", default="")
    ap.add_argument("--out", default="", help="raíz de salida para .blend, FBX y texturas (por defecto, el repo)")
    ap.add_argument("--report", required=True)
    return ap.parse_args(argv)


def palette_for(repo, name="Alba"):
    chars = c.read_characters(os.path.join(repo, "Data", "Characters.csv"))
    if name not in chars:
        raise RuntimeError(f"{name} no está en Data/Characters.csv")
    return chars[name]["colors"]


def dummy_palette():
    import dummy

    pal = ["#808080"] * 13
    for region, (_name, color) in dummy.REGIONS.items():
        pal[region] = color
    return pal


def scene_objects():
    arm = next((o for o in bpy.data.objects if o.type == "ARMATURE"), None)
    meshes = [o for o in bpy.data.objects if o.type == "MESH" and not o.name.startswith("preview")]
    return arm, meshes


def char_rig_data(model):
    """Parámetros, articulaciones, empuñadura y disposición del esqueleto (idénticos para los dos gemelos)."""
    import alba
    import body as bd

    p = bd.alba_params() if model != "Ciro" else bd.ciro_params()
    joints = {sx: bd.finger_joints(p, sx) for sx in (1, -1)}
    grip = alba.grip_frame(p)
    layout = sk.bone_layout(p, joints, grip)
    return p, joints, grip, layout


# ---------------------------------------------------------------------------
# Construcción
# ---------------------------------------------------------------------------

def generate(model, repo, out_root):
    c.reset_scene()
    export_dir = os.path.join(out_root, "Art", "export")
    if model in ("Alba", "Ciro"):
        mod = __import__(MODELS[model]["module"])
        return mod.build({"palette": palette_for(repo, model), "export_dir": export_dir})
    if model == "Blade":
        import blade

        obj = blade.build()
    else:
        import dummy

        obj = dummy.build()
    c.write_region_colors(obj)
    return {"mesh": obj, "armature": None, "export_objects": [obj], "textures": []}


# ---------------------------------------------------------------------------
# Vistas previas de modelos
# ---------------------------------------------------------------------------

def _prepare_character_preview(mesh, palette, texture):
    pv.write_preview_colors(mesh, palette)
    painted = next((s.get("painted", {}) for s in MODELS.values() if s.get("texture") == texture), {})
    for m in mesh.data.materials:
        image = bpy.data.images.get(painted.get(m.name.split(".")[0], ""))
        if m.name.startswith("Face"):
            pv.toon_face_material(m, bpy.data.images.get(texture), palette[0])
        elif image is not None:
            pv.toon_painted_material(m, image)
        elif not m.name.startswith(pv.OUTLINE_MATERIAL):
            pv.toon_vertex_material(m)
    pv.add_outline(mesh, 0.30)


def _blade_preview_object(palette):
    import blade

    obj = blade.build("previewBlade")
    c.write_region_colors(obj)
    pv.write_preview_colors(obj, palette)
    bm = bpy.data.materials.new("previewBladeGlow")
    pv.toon_vertex_material(bm, emission=1.4)
    hm = bpy.data.materials.new("previewHilt")
    pv.toon_vertex_material(hm)
    obj.data.materials[0] = bm
    obj.data.materials[1] = hm
    pv.add_outline(obj, 0.22)
    return obj


def append_character(out_root, model):
    """Añade a la escena actual el esqueleto y la malla de un gemelo desde su .blend. Devuelve (arm, mesh)."""
    path = os.path.join(out_root, MODELS[model]["blend"])
    mesh_name = f"SK_{model}"
    with bpy.data.libraries.load(path, link=False) as (src, dst):
        dst.objects = [n for n in src.objects if n in ("Armature", mesh_name)]
        wanted = {MODELS[model]["texture"], *MODELS[model].get("painted", {}).values()}
        dst.images = [n for n in src.images if n in wanted]
    arm = mesh = None
    for o in dst.objects:
        bpy.context.scene.collection.objects.link(o)
        if o.type == "ARMATURE":
            arm = o
        else:
            mesh = o
    mesh.modifiers["Armature"].object = arm
    return arm, mesh


def previews_character(model, out_dir, palette, out_root):
    import alba

    tag = model.lower()
    texture = MODELS[model]["texture"]
    arm, meshes = scene_objects()
    mesh = next(m for m in meshes if m.name == f"SK_{model}")
    _prepare_character_preview(mesh, palette, texture)
    face_mat = next(m for m in mesh.data.materials if m.name.startswith("Face"))
    sk.rest_pose(arm)
    paths = []
    for view, angle in (("front", 0), ("threequarter", 35), ("side", 90), ("back", 180)):
        paths.append(pv.shoot(os.path.join(out_dir, f"{tag}-{view}.png"), angle, (0, 0, 87), 560, size=(720, 1000)))
    strip = []
    for k in range(3):
        pv.set_expression(face_mat, k)
        strip.append(pv.shoot(os.path.join(out_dir, f"_face{k}.png"), 18, (0, 0, 153.5), 76, size=(600, 600)))
    pv.set_expression(face_mat, 0)
    paths.append(pv.compose_horizontal(strip, os.path.join(out_dir, f"{tag}-face-expressions.png")))
    p, _joints, grip, layout = char_rig_data(model)
    result = {"layout": layout, "grip": grip, "params": p}
    sk.apply_pose(arm, alba.combat_pose(result))
    blade_obj = _blade_preview_object(palette)
    pb = arm.pose.bones["weapon_r"]
    blade_obj.matrix_world = arm.matrix_world @ pb.matrix
    for view, angle in (("combat", 30), ("combat-back", 205)):
        paths.append(pv.shoot(os.path.join(out_dir, f"{tag}-{view}.png"), angle, (0, 0, 95), 600, size=(720, 1000)))
    bpy.data.objects.remove(blade_obj)
    sk.apply_pose(arm, alba.relaxed_pose(result))
    paths.append(pv.shoot(os.path.join(out_dir, f"{tag}-relaxed-face.png"), 18, (0, 0, 151), 80, size=(700, 700)))
    if model == "Ciro" and os.path.isfile(os.path.join(out_root, MODELS["Alba"]["blend"])):
        # Los gemelos lado a lado (misma pose relajada; Alba a su izquierda).
        a_arm, a_mesh = append_character(out_root, "Alba")
        _prepare_character_preview(a_mesh, palette_for_repo_cache["Alba"], "T_Alba_Face")
        a_arm.location = (0, 62, 0)
        arm.location = (0, -28, 0)
        sk.apply_pose(a_arm, alba.relaxed_pose({"layout": layout, "grip": grip, "params": p}))
        bpy.context.view_layer.update()
        paths.append(pv.shoot(os.path.join(out_dir, "twins-front.png"), 0, (0, 17, 90), 700, size=(1100, 1000)))
        paths.append(pv.shoot(os.path.join(out_dir, "twins-threequarter.png"), 28, (0, 17, 90), 700, size=(1100, 1000)))
        paths.append(pv.shoot(os.path.join(out_dir, "twins-faces.png"), 10, (0, 17, 150), 190, size=(1100, 700)))
        arm.location = (0, 0, 0)
    sk.rest_pose(arm)
    return paths


def previews_prop(model, out_dir, palette):
    _arm, meshes = scene_objects()
    obj = meshes[0]
    pv.write_preview_colors(obj, palette)
    if model == "Blade":
        pv.toon_vertex_material(obj.data.materials[0], emission=1.4)
        pv.toon_vertex_material(obj.data.materials[1])
        pv.add_outline(obj, 0.22)
        return [
            pv.shoot(os.path.join(out_dir, "blade-flat.png"), 90, (38, 0, 0), 330, size=(1000, 500), elevation_deg=0, lens=85),
            pv.shoot(os.path.join(out_dir, "blade-edge.png"), 100, (38, 0, 0), 330, size=(1000, 500), elevation_deg=75, lens=85),
            pv.shoot(os.path.join(out_dir, "blade-hilt.png"), 55, (2, 0, 0), 75, size=(700, 600), elevation_deg=20, lens=85),
        ]
    pv.toon_vertex_material(obj.data.materials[0])
    pv.add_outline(obj, 0.35)
    return [pv.shoot(os.path.join(out_dir, f"dummy-{v}.png"), a, (0, 0, 98), 720, size=(720, 1000))
            for v, a in (("front", 0), ("threequarter", 35), ("side", 90))]


# ---------------------------------------------------------------------------
# Verificación del FBX de un modelo
# ---------------------------------------------------------------------------

def import_fbx(path):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.scale_length = 0.01
    bpy.ops.import_scene.fbx(filepath=path, use_custom_normals=True, colors_type="SRGB")


def fbx_bone_names(path):
    import_fbx(path)
    arm = next((o for o in bpy.data.objects if o.type == "ARMATURE"), None)
    return [b.name for b in arm.data.bones] if arm else []


def verify(model, fbx_path, textures, out_root, keep_rest=False):
    spec = MODELS[model]
    import_fbx(fbx_path)
    arms = [o for o in bpy.data.objects if o.type == "ARMATURE"]
    meshes = [o for o in bpy.data.objects if o.type == "MESH"]
    errors = []
    report = {"model": model, "fbx": fbx_path}
    tris = sum(sum(len(p.vertices) - 2 for p in m.data.polygons) for m in meshes)
    report["triangles"] = tris
    mats = sorted({ms.material.name.split(".")[0] for m in meshes for ms in m.material_slots if ms.material})
    report["materials"] = mats
    if sorted(spec["materials"]) != mats:
        errors.append(f"materiales {mats}, se esperaban {sorted(spec['materials'])}")
    if tris > spec["budget"]["triangles"]:
        errors.append(f"{tris} triángulos > {spec['budget']['triangles']}")
    if len(mats) > spec["budget"]["materials"]:
        errors.append("demasiados materiales")
    regions_ok = spec["regions"]
    if regions_ok is None:
        import dummy

        regions_ok = set(dummy.REGIONS)
    invalid = 0
    regions_used = set()
    corners = 0
    for m in meshes:
        attr = m.data.color_attributes.get(c.COLOR_ATTRIBUTE) or (m.data.color_attributes[0] if m.data.color_attributes else None)
        if attr is None:
            errors.append(f"{m.name}: sin color de vértice")
            continue
        values = [0.0] * (len(attr.data) * 4)
        attr.data.foreach_get("color_srgb", values)
        for k in range(0, len(values), 4):
            raw = values[k] * 255.0
            idx = round(raw / 16.0)
            corners += 1
            if abs(raw - idx * 16) > 0.51 or idx not in regions_ok:
                invalid += 1
            else:
                regions_used.add(idx)
    report["corners"] = corners
    report["invalid_region_corners"] = invalid
    report["regions_used"] = sorted(regions_used)
    if invalid:
        errors.append(f"{invalid} esquinas con región no válida")
    if spec["kind"] == "character":
        if len(arms) != 1:
            errors.append(f"{len(arms)} esqueletos")
        else:
            arm = arms[0]
            names = [b.name for b in arm.data.bones]
            report["bones"] = len(names)
            report["bone_order"] = names
            missing = sorted(set(sk.BONE_NAMES) - set(names))
            extra = sorted(set(names) - set(sk.BONE_NAMES))
            if missing or extra:
                errors.append(f"huesos: faltan {missing}, sobran {extra}")
            if len(names) > spec["budget"]["bones"]:
                errors.append("demasiados huesos")
            for m in meshes:
                unweighted = 0
                over = 0
                for v in m.data.vertices:
                    ws = [g for g in v.groups if g.weight > 1e-4]
                    if not ws:
                        unweighted += 1
                    if len(ws) > 4:
                        over += 1
                report["unweighted_vertices"] = unweighted
                report["vertices_over_4_influences"] = over
                if unweighted:
                    errors.append(f"{unweighted} vértices sin peso")
                if over:
                    errors.append(f"{over} vértices con más de 4 huesos")
            wb = arm.data.bones["weapon_r"].matrix_local
            report["weapon_r_x_axis"] = [round(x, 3) for x in wb.to_3x3().col[0]]
            report["rest_pose"] = {b.name: [round(x, 3) for x in b.head_local] + [round(x, 3) for x in b.tail_local]
                                   for b in arm.data.bones}
    else:
        report["bones"] = 0
    coords = []
    for m in meshes:
        mw = m.matrix_world
        coords.extend((mw @ v.co) for v in m.data.vertices)
    zmin = min(p.z for p in coords)
    zmax = max(p.z for p in coords)
    xmin = min(p.x for p in coords)
    xmax = max(p.x for p in coords)
    report["size_cm"] = {"z": round(zmax - zmin, 2), "x": round(xmax - xmin, 2), "zmin": round(zmin, 2)}
    if spec["height"]:
        lo, hi = spec["height"]
        if not (lo <= zmax - zmin <= hi):
            errors.append(f"altura {zmax - zmin:.1f} cm fuera de {lo}-{hi}")
        if abs(zmin) > 0.6:
            errors.append(f"la base está a {zmin:.1f} cm del suelo")
        center_x = (xmin + xmax) / 2
        front = []
        for m in meshes:
            regions = None
            if spec["kind"] != "character":
                attr = m.data.color_attributes[0]
                vals = [0.0] * (len(attr.data) * 4)
                attr.data.foreach_get("color_srgb", vals)
                regions = vals
            for poly in m.data.polygons:
                if spec["kind"] == "character":
                    hit = m.material_slots[poly.material_index].material.name.startswith("Face")
                else:
                    li = poly.loop_indices[0]
                    hit = round(regions[li * 4] * 255 / 16) == spec["front_region"]
                if hit:
                    front.append((m.matrix_world @ poly.center).x)
        facing = "+X" if front and sum(front) / len(front) > center_x else "?"
        report["facing"] = facing
        if facing != "+X":
            errors.append("el modelo no mira hacia +X")
        if spec["kind"] == "character":
            acc = Vector()
            for m in meshes:
                normals = m.data.corner_normals
                for poly in m.data.polygons:
                    if m.material_slots[poly.material_index].material.name.startswith("Face"):
                        for li in poly.loop_indices:
                            acc += normals[li].vector
            if acc.length > 0:
                n = (meshes[0].matrix_world.to_3x3() @ acc).normalized()
                report["face_normal_mean"] = [round(x, 3) for x in n]
                if n.x < 0.8:
                    errors.append(f"normales de la cara hacia {tuple(round(x, 2) for x in n)}, no hacia +X")
    else:
        report["blade_length_cm"] = round(xmax - xmin, 2)
    for path in textures:
        img = bpy.data.images.load(path)
        report.setdefault("textures", []).append({"file": os.path.basename(path), "size": list(img.size)})
        limit = 4096 if "_Face" in path else spec["budget"]["texture"]
        if max(img.size) > limit:
            errors.append(f"{os.path.basename(path)} mayor de {limit}")
        if os.path.basename(path).startswith("T_") and "_Face" in path and tuple(img.size) not in ((2048, 512), (4096, 1024)):
            errors.append(f"{os.path.basename(path)}: el atlas de la cara debe ser 2048 x 512 o 4096 x 1024")
    if model == "Ciro":
        alba_fbx = os.path.join(out_root, MODELS["Alba"]["fbx"])
        if not os.path.isfile(alba_fbx):
            errors.append("falta SK_Alba.fbx para comparar el esqueleto común")
        else:
            mine = report.get("bone_order", [])
            mine_rest = report.get("rest_pose", {})
            other = verify("Alba", alba_fbx, [], out_root, keep_rest=True)
            report["same_skeleton_as_alba"] = other.get("bone_order") == mine
            if other.get("bone_order") != mine:
                errors.append("la lista u orden de huesos de Ciro no es la de Alba")
            diff = max((max(abs(a - b) for a, b in zip(v, other["rest_pose"].get(k, v))) for k, v in mine_rest.items()),
                       default=0.0)
            report["rest_pose_max_diff_cm"] = round(diff, 3)
    if not keep_rest:
        report.pop("rest_pose", None)
    report["errors"] = errors
    report["ok"] = not errors
    return report


# ---------------------------------------------------------------------------
# Animaciones
# ---------------------------------------------------------------------------

def anim_setup(out_root):
    """Escena con el esqueleto de Alba (sin malla) y el rig de animación."""
    import rig as rg

    c.reset_scene()
    path = os.path.join(out_root, MODELS["Alba"]["blend"])
    if not os.path.isfile(path):
        raise RuntimeError(f"Las animaciones necesitan {path} (genera Alba antes)")
    with bpy.data.libraries.load(path, link=False) as (src, dst):
        dst.objects = ["Armature"]
    arm = dst.objects[0]
    bpy.context.scene.collection.objects.link(arm)
    p, _joints, grip, layout = char_rig_data("Alba")
    return arm, rg.Rig(layout, p, grip)


def set_action(arm, action):
    """Asigna la acción y su ranura (en un esqueleto añadido con otro nombre no se elige sola)."""
    arm.animation_data_create()
    arm.animation_data.action = action
    if action.slots and arm.animation_data.action_slot is None:
        arm.animation_data.action_slot = action.slots[0]


def export_anim_fbx(path, arm, action, frames, simplify=0.0, step=1.0):
    """`simplify` > 0 quita las claves repetidas de los canales que no se mueven; `step` = fotogramas entre claves."""
    scene = bpy.context.scene
    set_action(arm, action)
    scene.frame_start, scene.frame_end = 0, frames
    for o in bpy.context.view_layer.objects:
        o.select_set(False)
    arm.select_set(True)
    bpy.context.view_layer.objects.active = arm
    os.makedirs(os.path.dirname(path), exist_ok=True)
    bpy.ops.export_scene.fbx(
        filepath=path, use_selection=True, object_types={"ARMATURE"}, apply_unit_scale=True,
        apply_scale_options="FBX_SCALE_NONE", global_scale=1.0, axis_forward="-Z", axis_up="Y",
        bake_space_transform=False, add_leaf_bones=False, primary_bone_axis="Y", secondary_bone_axis="X",
        armature_nodetype="NULL", use_armature_deform_only=False, bake_anim=True, bake_anim_use_all_bones=True,
        bake_anim_use_nla_strips=False, bake_anim_use_all_actions=False, bake_anim_force_startend_keying=True,
        bake_anim_step=step, bake_anim_simplify_factor=simplify, use_custom_props=False, path_mode="STRIP",
    )
    c.strip_source_path(path)


def anim_metrics(rig, name, clip, Ds, poss):
    """Comprobaciones en espacio de diseño: pies (apoyo, deslizamiento) y golpe (la Hoja pasa por delante)."""
    m = {}
    speed = clip.get("speed", 0.0) if name in ("A_Walk", "A_Run") else 0.0
    low = []
    slip = 0.0
    prev = None
    for D, pos in zip(Ds, poss):
        pts = []
        for s in ("l", "r"):
            qf, qb = D[f"foot_{s}"], D[f"ball_{s}"]
            ank = pos[f"foot_{s}"]
            cc = rig.contact[s]
            pts.append([ank + qf @ cc["heel"], ank + qf @ cc["ball"], ank + qf @ cc["ball_joint"] + qb @ cc["toe"]])
        low.append(min(p.z for ps in pts for p in ps))
        if prev is not None and speed > 0:
            for ps, pps in zip(pts, prev):
                for p, q in zip(ps[:2], pps[:2]):  # apoyos que no ruedan: talón y bola
                    if p.z < 0.004 and q.z < 0.004:
                        vy = (p.y - q.y) * 30.0
                        slip = max(slip, abs(vy - speed))
        prev = pts
    m["foot_lowest_cm"] = round(min(low) * 100, 2)
    import secondary

    worst = {}
    for D, pos in zip(Ds, poss):
        for kind, value in secondary.violations(rig, D, pos).items():
            worst[kind] = max(worst.get(kind, 0.0), value)
    m["secondary_violations"] = {k: round(v, 2) for k, v in worst.items()}
    tipz = [(pos["weapon_r"] + D["hand_r"] @ (rig.blade0 * 0.83)).z for D, pos in zip(Ds, poss)]
    m["blade_tip_lowest_cm"] = round(min(tipz) * 100, 1)
    if speed > 0:
        m["stance_slip_cm_s"] = round(slip * 100, 1)
        m["stride_m"] = round(speed * clip["frames"] / 30.0, 3)
        m["cadence_steps_s"] = round(2 * 30.0 / clip["frames"], 2)
    if "hit" in clip:
        h0, h1 = clip["hit"]
        tips = []
        for f, (D, pos) in enumerate(zip(Ds, poss)):
            tip = pos["weapon_r"] + D["hand_r"] @ (rig.blade0 * 0.80)
            tips.append(tip)
        def az(t):
            return math.degrees(math.atan2(t.x, -t.y))
        f0, f1 = int(math.floor(h0)), int(math.ceil(h1))
        window = [az(tips[f]) for f in range(f0, min(f1, len(tips) - 1) + 1)]
        mid = int(round((h0 + h1) / 2))
        m["impact_frame"] = mid
        m["impact_tip_azimuth_deg"] = round(az(tips[mid]), 1)
        m["impact_tip_reach_m"] = round(-tips[mid].y, 2)
        m["impact_tip_height_m"] = round(tips[mid].z, 2)
        m["hit_window_sweep_deg"] = round(max(window) - min(window), 1)
        m["hit_window_tip_drop_m"] = round(tips[f0].z - tips[min(f1, len(tips) - 1)].z, 2)
    return m


def generate_anims(repo, out_root, report):
    import anim

    balance = anim.read_balance(os.path.join(repo, "Data", "Balance.csv"))
    clips = anim.clip_table(balance)
    arm, rig = anim_setup(out_root)
    export_dir = os.path.join(out_root, "Art", "export")
    info = {}
    errors = []
    for name, clip in clips.items():
        rig.clamped = 0
        rig.blade_forearm_min = 180.0
        action, Ds, poss = anim.bake(arm, rig, name, clip)
        mt = anim_metrics(rig, name, clip, Ds, poss)
        mt["frames"] = clip["frames"]
        mt["seconds"] = round(clip["frames"] / 30.0, 3)
        mt["loop"] = clip["loop"]
        mt["ik_out_of_reach_frames"] = rig.clamped
        mt["blade_forearm_min_deg"] = round(rig.blade_forearm_min, 1)
        if "seconds" in clip:
            mt["balance_seconds"] = clip["seconds"]
            if abs(clip["frames"] - clip["seconds"] * 30.0) > 1.0:
                errors.append(f"{name}: {clip['frames']} fotogramas no cuadran con {clip['seconds']} s")
        if mt["foot_lowest_cm"] < -0.6:
            errors.append(f"{name}: un pie atraviesa el suelo ({mt['foot_lowest_cm']} cm)")
        for kind, value in mt["secondary_violations"].items():
            errors.append(f"{name}: {kind} = {value}")
        if name != "A_Fall" and mt["blade_tip_lowest_cm"] < 0.0:
            errors.append(f"{name}: la punta de la Hoja baja del suelo ({mt['blade_tip_lowest_cm']} cm)")
        if mt.get("stance_slip_cm_s", 0) > 8.0:
            errors.append(f"{name}: el pie apoyado patina {mt['stance_slip_cm_s']} cm/s")
        if "impact_tip_azimuth_deg" in mt and (abs(mt["impact_tip_azimuth_deg"]) > 50 or mt["impact_tip_reach_m"] < 0.45):
            errors.append(f"{name}: en el impacto la Hoja no está delante ({mt['impact_tip_azimuth_deg']} grados, "
                          f"{mt['impact_tip_reach_m']} m)")
        info[name] = mt
        export_anim_fbx(os.path.join(export_dir, f"{name}.fbx"), arm, action, clip["frames"])
    arm.animation_data.action = None
    sk.rest_pose(arm)
    c.save_blend(os.path.join(out_root, MODELS["Anims"]["blend"]))
    report["clips"] = info
    return clips, errors


def verify_anims(out_root, clips):
    """Reimporta cada A_*.fbx: mismos huesos y orden que SK_Alba y SK_Ciro, duración y raíz quieta."""
    errors = []
    ref = {}
    for model in ("Alba", "Ciro"):
        path = os.path.join(out_root, MODELS[model]["fbx"])
        if os.path.isfile(path):
            ref[model] = fbx_bone_names(path)
        else:
            errors.append(f"falta {MODELS[model]['fbx']}")
    out = {"skeleton_bones": len(ref.get("Alba", [])),
           "twins_same_bone_list_and_order": bool(ref) and ref.get("Alba") == ref.get("Ciro")}
    if ref.get("Alba") != ref.get("Ciro"):
        errors.append("SK_Alba y SK_Ciro no tienen la misma lista u orden de huesos")
    per = {}
    for name, clip in clips.items():
        path = os.path.join(out_root, "Art", "export", f"{name}.fbx")
        import_fbx(path)
        arm = next((o for o in bpy.data.objects if o.type == "ARMATURE"), None)
        names = [b.name for b in arm.data.bones] if arm else []
        act = arm.animation_data.action if arm and arm.animation_data else None
        fr = act.frame_range if act else (0, 0)
        length = fr[1] - fr[0]
        root_moves = False
        if act:
            bpy.context.scene.frame_set(int(fr[0]))
            r0 = arm.pose.bones["root"].matrix.copy()
            for f in range(int(fr[0]), int(fr[1]) + 1, 2):
                bpy.context.scene.frame_set(f)
                if (arm.pose.bones["root"].matrix.translation - r0.translation).length > 0.01:
                    root_moves = True
        per[name] = {"frames": round(length, 2), "bones": len(names), "root_motion": root_moves}
        if names != ref.get("Alba"):
            errors.append(f"{name}.fbx: huesos distintos de SK_Alba")
        if abs(length - clip["frames"]) > 1.0:
            errors.append(f"{name}.fbx dura {length} fotogramas, se esperaban {clip['frames']}")
        if root_moves:
            errors.append(f"{name}.fbx mueve la raíz (no debe haber root motion)")
    out["fbx"] = per
    return out, errors


HAIR_FLOOR_SLACK = 4.0  # cm


def ground_check(out_root, clips, report, errors):
    """Con la malla de Alba deformada: punto más bajo de cada clip (nada bajo el suelo salvo un margen)."""
    import anim  # noqa: F401

    c.reset_scene()
    a_arm, a_mesh = append_character(out_root, "Alba")
    c_arm, c_mesh = append_character(out_root, "Ciro")
    blend = os.path.join(out_root, MODELS["Anims"]["blend"])
    with bpy.data.libraries.load(blend, link=False) as (src, dst):
        dst.actions = list(clips)
    actions = {a.name: a for a in dst.actions}
    for name, clip in clips.items():
        lows = []
        for arm, mesh in ((a_arm, a_mesh), (c_arm, c_mesh)):
            set_action(arm, actions[name])
        for f in range(0, clip["frames"] + 1, max(1, clip["frames"] // 12)):
            bpy.context.scene.frame_set(f)
            dg = bpy.context.evaluated_depsgraph_get()
            for mesh in (a_mesh, c_mesh):
                ev = mesh.evaluated_get(dg)
                me = ev.to_mesh()
                mw = ev.matrix_world
                # El pelo suelto puede hundirse algo más: el suelo lo tapa y no se nota (el cuerpo y la ropa, no).
                names = [g.name.startswith("hair_") for g in mesh.vertex_groups]
                hair = {v.index for v in mesh.data.vertices if sum(g.weight for g in v.groups if names[g.group]) > 0.5}
                lows.append(min(min((mw @ v.co).z + (HAIR_FLOOR_SLACK if v.index in hair else 0.0) for v in me.vertices), 0.0))
                ev.to_mesh_clear()
        lowest = min(lows)
        report["clips"][name]["mesh_lowest_cm"] = round(lowest, 2)
        if lowest < -2.0:
            errors.append(f"{name}: la malla baja {lowest:.1f} cm bajo el suelo")
    return a_arm, a_mesh, c_arm, c_mesh, actions


def previews_anims(out_dir, clips, scene_data, palettes):
    """Hoja de contacto por clip (Alba; Ciro en los clips donde se ve la bufanda) con el suelo y la Hoja."""
    import numpy as np

    a_arm, a_mesh, c_arm, c_mesh, actions = scene_data
    _prepare_character_preview(a_mesh, palettes["Alba"], "T_Alba_Face")
    _prepare_character_preview(c_mesh, palettes["Ciro"], "T_Ciro_Face")
    blade = _blade_preview_object(palettes["Alba"])
    floor_me = bpy.data.meshes.new("previewFloor")
    floor_me.from_pydata([(-300, -300, 0), (300, -300, 0), (300, 300, 0), (-300, 300, 0)], [], [(0, 1, 2, 3)])
    floor = bpy.data.objects.new("previewFloor", floor_me)
    bpy.context.scene.collection.objects.link(floor)
    fm = bpy.data.materials.new("previewFloorMat")
    nt = fm.node_tree
    nt.nodes.clear()
    em = nt.nodes.new("ShaderNodeEmission")
    em.inputs["Color"].default_value = (0.20, 0.19, 0.21, 1.0)
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    nt.links.new(em.outputs[0], out.inputs[0])
    floor_me.materials.append(fm)
    views = {"A_Idle": (30, 8), "A_Walk": (75, 6), "A_Run": (75, 6), "A_Dodge": (85, 8), "A_Attack1": (25, 38),
             "A_Attack2": (25, 38), "A_Attack3": (60, 14), "A_Hurt": (40, 8), "A_Fall": (55, 22)}
    paths = []
    for who, arm, mesh in (("alba", a_arm, a_mesh), ("ciro", c_arm, c_mesh)):
        other = c_mesh if who == "alba" else a_mesh
        other.hide_render = True
        mesh.hide_render = False
        arm.location = (0, 0, 0)
        for name, clip in clips.items():
            if who == "ciro" and name not in ("A_Idle", "A_Run", "A_Dodge", "A_Attack1", "A_Attack2", "A_Attack3",
                                              "A_Hurt"):
                continue
            set_action(arm, actions[name])
            n = clip["frames"]
            picks = sorted({int(round(n * k / 7)) for k in range(8)} | ({n - 1} if not clip["loop"] else set()))
            hit = clip.get("hit")
            if hit:
                impact = int(round((hit[0] + hit[1]) / 2))
                picks = sorted(set(picks) | {impact, int(math.ceil(hit[0]))})
                while len(picks) > 10:
                    cand = [p for p in picks if p not in (impact, int(math.ceil(hit[0])), 0, n)]
                    picks.remove(cand[len(cand) // 2])
            angle, elev = views[name]
            cells = []
            for f in picks:
                bpy.context.scene.frame_set(f)
                pb = arm.pose.bones["weapon_r"]
                blade.matrix_world = arm.matrix_world @ pb.matrix
                target = (0, 0, 70) if name != "A_Fall" else (0, 20, 45)
                dist = 470 if name not in ("A_Fall", "A_Dodge") else 540
                path = os.path.join(out_dir, f"_cell{f}.png")
                pv.shoot(path, angle, target, dist, size=(340, 520), elevation_deg=elev, lens=72)
                img = bpy.data.images.load(path)
                w, h = img.size
                px = np.array(img.pixels[:], dtype=np.float32).reshape(h, w, 4)
                band = (0.35, 0.35, 0.38)
                if hit and hit[0] <= f <= hit[1]:
                    band = (0.95, 0.55, 0.15)
                if hit and f == int(round((hit[0] + hit[1]) / 2)):
                    band = (0.90, 0.15, 0.15)
                px[-14:, :, :3] = band
                px[:, -2:, :3] = 0.1
                cells.append(px)
                bpy.data.images.remove(img)
                os.remove(path)
            sheet = np.concatenate(cells, axis=1)
            h, w = sheet.shape[:2]
            out_img = bpy.data.images.new("sheet", w, h, alpha=False)
            out_img.pixels.foreach_set(sheet.ravel())
            out_path = os.path.join(out_dir, f"{who}-{name.lower().replace('a_', 'clip-')}.png")
            out_img.filepath_raw = out_path
            out_img.file_format = "PNG"
            out_img.save()
            bpy.data.images.remove(out_img)
            paths.append(out_path)
    return paths


# ---------------------------------------------------------------------------

palette_for_repo_cache = {}


def main():
    args = parse_args()
    spec = MODELS[args.model]
    repo = os.path.abspath(args.repo)
    out_root = os.path.abspath(args.out) if args.out else repo
    for name in ("Alba", "Ciro"):
        palette_for_repo_cache[name] = palette_for(repo, name)
    report = {"model": args.model, "mode": args.mode}
    try:
        if spec["kind"] == "anims":
            run_anims(args, repo, out_root, report)
        elif spec.get("kit"):  # Hito 4 D
            __import__(spec["kit"]).run(args, spec, repo, out_root, report, sys.modules[__name__])
        elif spec["kind"] in ("enemy", "projectile"):
            import enemy_kit

            spec = dict(spec, module=__import__(spec["module_name"]),
                        budget=enemy_kit.BUDGET if spec["kind"] == "enemy" else enemy_kit.PROP_BUDGET)
            enemy_kit.run(args, spec, repo, out_root, report)
        else:
            run_model(args, spec, repo, out_root, report)
    except Exception as exc:  # noqa: BLE001
        traceback.print_exc()
        report["ok"] = False
        report.setdefault("errors", []).append(f"{type(exc).__name__}: {exc}")
    with open(args.report, "w", encoding="utf-8") as f:
        json.dump(report, f, indent=2, ensure_ascii=False)
    print("ART_REPORT", json.dumps(report, ensure_ascii=False))
    sys.stdout.flush()
    if not report.get("ok"):
        sys.exit(1)


def run_model(args, spec, repo, out_root, report):
    blend = os.path.join(out_root, spec["blend"])
    fbx = os.path.join(out_root, spec["fbx"])
    if args.model in ("Alba", "Ciro"):
        palette = palette_for_repo_cache[args.model]
    elif args.model == "Dummy":
        palette = dummy_palette()
    else:
        palette = palette_for_repo_cache["Alba"]
    textures = []
    if args.mode == "generate":
        result = generate(args.model, repo, out_root)
        textures = result["textures"]
        c.save_blend(blend)
        c.export_fbx(fbx, result["export_objects"])
    else:
        if not os.path.isfile(blend):
            raise RuntimeError(f"No existe {blend}")
        bpy.ops.wm.open_mainfile(filepath=blend)
        if args.mode == "export":
            arm, meshes = scene_objects()
            c.export_fbx(fbx, ([arm] if arm else []) + meshes)
        if spec.get("texture"):
            names = [spec["texture"], *spec.get("painted", {}).values()]
            textures = [os.path.join(out_root, "Art", "export", f"{n}.png") for n in names]
    if args.previews:
        out = os.path.abspath(args.previews)
        if spec["kind"] == "character":
            report["previews"] = previews_character(args.model, out, palette, out_root)
        else:
            report["previews"] = previews_prop(args.model, out, palette)
    if args.mode != "previews":
        report.update(verify(args.model, fbx, textures, out_root))
    else:
        report["ok"] = True


def run_anims(args, repo, out_root, report):
    import anim

    errors = []
    if args.mode == "generate":
        clips, errs = generate_anims(repo, out_root, report)
        errors += errs
    else:
        balance = anim.read_balance(os.path.join(repo, "Data", "Balance.csv"))
        clips = anim.clip_table(balance)
        report["clips"] = {n: {"frames": cl["frames"]} for n, cl in clips.items()}
        if args.mode == "export":
            bpy.ops.wm.open_mainfile(filepath=os.path.join(out_root, MODELS["Anims"]["blend"]))
            arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")
            for name, clip in clips.items():
                export_anim_fbx(os.path.join(out_root, "Art", "export", f"{name}.fbx"), arm, bpy.data.actions[name],
                                clip["frames"])
    scene_data = ground_check(out_root, clips, report, errors)
    if args.previews:
        report["previews"] = previews_anims(os.path.abspath(args.previews), clips, scene_data, palette_for_repo_cache)
    if args.mode != "previews":
        out, errs = verify_anims(out_root, clips)
        report.update(out)
        errors += errs
    report["errors"] = errors
    report["ok"] = not errors


main()
