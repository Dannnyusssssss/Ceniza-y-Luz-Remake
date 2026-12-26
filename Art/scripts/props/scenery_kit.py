"""Piezas comunes de los modelos de escenario que se repiten: piedra tallada, cristal, musgo y enredadera.

`Scenery` amplía el `Kit` del pueblo (mismo contrato de color de vértice y UV) con:
- `chisel`: poliedro convexo cortado por planos, con los cantos biselados. De aquí salen rocas, sillares y cristales.
- Musgo en el canal A: A = 1 - musgo. Las piezas sin musgo quedan en A = 1, como las del pueblo.
- Ranuras nuevas: Crystal (R = altura dentro del cristal), Water y Mushroom (R = 0 pie, 1 sombrero).

`run` es la entrada común de build.py: construye, guarda el .blend, exporta solo lo que cambió, reimporta y comprueba.
"""

import math
import os

import bmesh
import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

import common as c
import lod_kit
import nature as nat
import village as vil
import village_kit
from nature import smooth, unit
from village_kit import Kit, X, Y, Z

for _slot in ("Crystal", "Water", "Mushroom"):
    if _slot not in village_kit.CANON:
        village_kit.CANON = village_kit.CANON + (_slot,)
SINK = (-34.0, -20.0)                   # cimiento de las piezas de obra: aguanta un suelo que ondula 25 cm


def convex(planes, weld=0.8):
    """Poliedro convexo: intersección de los semiespacios p·n <= d. Devuelve un bmesh con caras poligonales."""
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=4000.0)
    for n, d in planes:
        n = Vector(unit(n))
        cut = bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=n * d, plane_no=n, clear_outer=True, dist=1e-3)
        edges = [e for e in cut["geom_cut"] if isinstance(e, bmesh.types.BMEdge) and e.is_boundary]
        if edges:
            bmesh.ops.edgeloop_fill(bm, edges=edges)
    if weld:
        bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=weld)
        bmesh.ops.dissolve_degenerate(bm, edges=bm.edges[:], dist=1e-3)
    bm.normal_update()
    return bm


def block_planes(size, r, chips=3, chip=0.16, lean=0.035, taper=0.0):
    """Planos de un sillar: seis caras apenas inclinadas y `chips` esquinas o cantos saltados."""
    half = np.array(size, float) / 2
    planes = []
    for a in range(3):
        for s in (-1, 1):
            n = np.zeros(3)
            n[a] = s
            tilt = r.uniform(-lean, lean, 3)
            tilt[a] = 0.0
            if a < 2:
                tilt[2] += taper
            planes.append((unit(n + tilt), float(half[a]) * math.cos(float(np.linalg.norm(tilt)))))
    for _ in range(chips):
        s = np.where(r.rand(3) < 0.5, -1.0, 1.0)
        s[2] = 1.0 if r.rand() < 0.7 else -1.0
        n = s * r.uniform(0.45, 1.0, 3)
        if r.rand() < 0.4:
            n[r.randint(3)] *= 0.12                            # canto, no esquina
        n = unit(n)
        planes.append((n, float(np.abs(n) @ half) - chip * float(half.min()) * r.uniform(0.7, 1.7)))
    return planes


def rock_planes(radii, r, count=16, flat=0.86, rough=0.16):
    """Planos de una peña: caras amplias alrededor de un elipsoide. Con más `rough`, más desiguales."""
    radii = np.array(radii, float)
    golden = math.pi * (3 - math.sqrt(5))
    turn = r.uniform(0, 6.28)
    planes = []
    for i in range(count):
        z = 1 - 2 * (i + 0.5) / count
        a = i * golden + turn
        n = unit(np.array([math.sqrt(1 - z * z) * math.cos(a), math.sqrt(1 - z * z) * math.sin(a), z]) + r.normal(size=3) * rough)
        planes.append((n, float(np.linalg.norm(n * radii)) * r.uniform(flat, 1.0)))
    return planes


class Scenery(Kit):
    def __init__(self, seed, lod=0):
        super().__init__(seed, lod)
        self.moss = []
        self.solid = []                                        # (primera cara, última) de lo que admite musgo y enredadera

    def put(self, slot, co, no, uv, faces, tone=0.5, wear=0.0, shade=1.0, moss=0.0):
        super().put(slot, co, no, uv, faces, tone, wear, shade)
        self.moss += list(np.broadcast_to(np.asarray(moss, float), (len(co),)))

    def to_object(self, name):
        self.co = list(np.round(np.array(self.co) * 64) / 64)  # como el FBX: el .blend también comprime mejor
        self.uv = list(np.round(np.array(self.uv) * 1024) / 1024)
        solid = [i for i, f in enumerate(self.faces) if np.linalg.norm(np.cross(self.co[f[1]] - self.co[f[0]], self.co[f[2]] - self.co[f[0]])) > 0.3]
        self.faces, self.mat = [self.faces[i] for i in solid], [self.mat[i] for i in solid]  # fuera las esquirlas que deja el redondeo
        obj = super().to_object(name)
        me = obj.data
        if max(self.moss, default=0.0) > 0:
            idx = np.empty(len(me.loops), dtype=np.int64)
            me.loops.foreach_get("vertex_index", idx)
            attr = me.color_attributes[0]
            col = np.empty(len(idx) * 4)
            attr.data.foreach_get("color_srgb", col)
            col = col.reshape(-1, 4)
            col[:, 3] = np.round((1.0 - np.clip(np.array(self.moss)[idx], 0, 1)) * 255.0) / 255.0
            attr.data.foreach_set("color_srgb", col.ravel())
            me.update()
            me.normals_split_custom_set_from_vertices([tuple(n) for n in self.no])
            me.update()
        return obj

    # --- Piedra y cristal ---------------------------------------------------------------------------------------

    def chisel(self, slot, planes, center=(0, 0, 0), axes=None, bevel=3.0, tone=None, shade=1.0, wear=0.8, until=2, keep=None,
               soft=0.14, moss=None, floor=None, hide=None, gem=False):
        """Poliedro convexo con cantos biselados (LOD 0). `keep` = planos que quedan en el LOD 2; `floor` = quita la cara de
        abajo y `hide`, la que mira a esa dirección (contra una pared).

        `gem` = cristal: caras planas del todo, R sube de la base a la punta y cada cara lleva su propia claridad.
        """
        r = self.seed(until)
        if r is None:
            return
        tone = r.rand() if tone is None else tone
        ax = np.eye(3) if axes is None else unit(np.array(axes, float))
        center = np.array(center, float)
        if self.lod == 2 and keep and not self.fine:
            planes = planes[:keep]
        bm = convex(planes, weld=max(0.8, 0.8 * bevel))
        bevels = set()
        if self.lod <= self.fine and bevel > 0:
            res = bmesh.ops.bevel(bm, geom=bm.edges[:], offset=bevel, offset_type="OFFSET", segments=1, profile=0.5, affect="EDGES",
                                  clamp_overlap=True)
            bevels = set(res["faces"])
            bm.normal_update()
        shift = r.uniform(0, 4, 2)
        local = np.array([v.co for v in bm.verts])
        lo, hi = local[:, 2].min(), local[:, 2].max()
        mid = local.mean(axis=0)
        flat_n = {}
        for f in bm.faces:
            if f not in bevels:
                for v in f.verts:
                    flat_n.setdefault(v, []).append(np.array(f.normal))
        first = len(self.faces)
        for f in bm.faces:
            if f.calc_area() < 0.05:
                continue
            n = np.array(f.normal)
            pts = np.array([v.co for v in f.verts])
            world = center + pts @ ax
            wn = n @ ax
            if (floor is not None and wn[2] < -0.8 and world[:, 2].max() < floor) or (hide is not None and wn @ hide > 0.9):
                continue
            if f in bevels:
                no = np.array([unit(np.sum(flat_n.get(v, [n]), axis=0)) for v in f.verts])
                g = wear
            else:
                no = np.tile(n, (len(pts), 1))
                g = 0.0
            if not gem:
                no = unit(no + unit(pts - mid) * soft)
            if f in bevels:                                    # chaflán diminuto entre tres caras: su normal no puede dar la espalda
                no = np.where((no @ n)[:, None] < 0.25, unit(no + n * 1.2), no)
            u, v = nat.tangents(n)
            if abs(n[2]) < 0.95:
                u, v = v, u
            uv = np.column_stack([pts @ u, pts @ v]) / 100 + shift
            t = tone
            sh = np.full(len(pts), shade)
            if gem:
                t = np.clip((pts[:, 2] - lo) / (hi - lo), 0, 1)
                sh = sh * (0.74 + 0.26 * r.rand())
            m = 0.0
            if moss is not None:
                m = moss(world, np.array(no) @ ax)
            tris = [(0, i, i + 1) for i in range(1, len(pts) - 1)
                    if np.linalg.norm(np.cross(pts[i] - pts[0], pts[i + 1] - pts[0])) > 0.05]
            if not tris:
                continue
            self.put(slot, world, np.array(no) @ ax, uv, tris, t, g, sh, m)
        self.solid.append((first, len(self.faces)))
        bm.free()

    def ashlar(self, center, size, r, axes=None, chips=3, chip=0.16, bevel=4.0, until=2, **kw):
        """Sillar gastado."""
        self.chisel("Stone", block_planes(size, r, chips, chip), center, axes, bevel=bevel, until=until, keep=6, **kw)

    def tree(self):
        """Superficie de lo ya puesto en piedra, para apoyar musgo y enredaderas."""
        faces = [self.faces[i] for a, b in self.solid for i in range(a, b)]
        return BVHTree.FromPolygons([tuple(p) for p in self.co], faces)

    def cushion(self, center, radius, thick=5.0, seed=0, lobes=0.26, drop=9.0, until=1, slope=0.30):
        """Mata de musgo con volumen: se amolda a la piedra de debajo y el borde se mete en ella.

        `drop` = cuánto puede subir o bajar la piedra respecto a `center`; más allá (un escalón), la mata se encoge.
        """
        r = self.seed(2 if self.fine else until)
        if r is None:
            return
        rad = np.broadcast_to(np.asarray(radius, float), (2,))
        rng = np.random.RandomState(seed)
        phase = rng.uniform(0, 6.28, 3)
        spokes, rings = {0: (14, (0.0, 0.42, 0.78, 0.95, 1.0)), 1: (9, (0.0, 0.62, 1.0)), 2: (6, (0.0, 1.0))}[self.lod]
        if self.lod and self.fine:                             # mismo contorno que el LOD 0
            spokes, rings = 14 if self.lod == 1 else 9, (0.0, 0.78, 1.03)
        tree = self.tree()
        lift = {0.0: 1.0, 0.42: 0.94, 0.62: 0.86, 0.78: 0.66, 0.95: 0.26, 1.0: -0.30, 1.03: -0.30}
        center = np.array(center, float)
        first = None
        grid = []
        for t in rings:
            row = []
            for j in range(spokes if t else 1):
                a = 2 * math.pi * j / spokes
                k = 1 + lobes * (0.6 * math.sin(3 * a + phase[0]) + 0.4 * math.sin(5 * a + phase[1]))
                d = np.array([math.cos(a) * rad[0], math.sin(a) * rad[1], 0.0]) * k * t
                p = None
                for shrink in np.linspace(1.0, 0.0, 12):       # si se sale de la piedra, vuelve hacia dentro
                    q = center + d * shrink
                    hit, n, _i, _d = tree.ray_cast(Vector((q[0], q[1], center[2] + drop)), Vector((0, 0, -1)), 2 * drop)
                    if hit is not None and n.z > slope and abs(hit.z - center[2]) < drop:
                        p = np.array(hit) + np.array(n) * thick * (lift[t] if shrink == 1.0 or t < 1 else -0.5)
                        break
                row.append(p if p is not None else center - Z * 2.0)
            grid.append(row)
        top = np.mean([p[2] for p in grid[1]]) + thick * 0.18  # la piedra no asoma por el centro
        grid[0][0] = np.array([*grid[0][0][:2], max(grid[0][0][2], top)])
        co = [p for row in grid for p in row]
        idx, k = [], 0
        for row in grid:
            idx.append(list(range(k, k + len(row))))
            k += len(row)
        faces = [(0, idx[1][j], idx[1][(j + 1) % spokes]) for j in range(spokes)]
        for a, b in zip(idx[1:], idx[2:]):
            for j in range(spokes):
                q = (j + 1) % spokes
                faces += [(a[j], b[j], b[q]), (a[j], b[q], a[q])]
        co = np.array(co)
        faces = [f for f in faces if np.linalg.norm(np.cross(co[f[1]] - co[f[0]], co[f[2]] - co[f[0]])) > 0.4]
        no = np.zeros_like(co)
        for f in faces:
            n = np.cross(co[f[1]] - co[f[0]], co[f[2]] - co[f[0]])
            no[list(f)] += n if n[2] > 0 else -n
        no = unit(unit(no) * 0.8 + Z * 0.35)
        used = sorted({i for f in faces for i in f})
        at = {i: j for j, i in enumerate(used)}
        edge = np.array([lift[t] for t, row in zip(rings, grid) for _ in row])
        if used:
            self.put("Stone", co[used], no[used], (co[used, :2] / 100), [tuple(at[i] for i in f) for f in faces], r.uniform(0.3, 0.9), 0.0,
                     (0.72 + 0.28 * np.clip(edge, 0, 1))[used], 1.0)
        return first

    def creeper(self, points, seed, leaf=(9.0, 14.0), gap=9.0, stem=1.3, hang=False, wind=0.10, until=2, off=1.5):
        """Enredadera: tallo que sigue la superficie (o cuelga) con hojas a los dos lados."""
        r = np.random.RandomState(seed)
        until = min(until, 1) if hang else until
        path = np.array(nat.catmull(points, max(3, int(len(points) * 5))))
        normals = np.tile(Y, (len(path), 1))
        if not hang:
            tree = self.tree()
            for i, p in enumerate(path):
                hit, n, _k, _d = tree.find_nearest(Vector(p))
                path[i], normals[i] = np.array(hit) + np.array(n) * (off if self.lod < 2 else 0.2), np.array(n)
        else:
            turn = r.uniform(0, 6.28)
            normals = np.array([[math.cos(turn + i * 0.7), math.sin(turn + i * 0.7), 0.15] for i in range(len(path))])
        if self.lod and self.fine:
            self.ribbon(path, normals, stem)
        else:
            self.tube("Leaves", path, np.linspace(stem, stem * 0.45, len(path)), sides=4 if self.lod == 0 else 3, tone=0.05, shade=0.7, until=1)
        dist = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(path, axis=0), axis=1))])
        count = max(2, int(dist[-1] / gap))
        if self.seed(until) is None:
            return
        for i in range(count):
            q = r.rand(6)
            if self.lod and not self.fine and i % (2 * self.lod):
                continue
            s = dist[-1] * (i + 0.5 + 0.5 * (q[0] - 0.5)) / count
            p = np.array([np.interp(s, dist, path[:, a]) for a in range(3)])
            j = int(np.clip(np.searchsorted(dist, s), 1, len(path) - 1))
            n, along = unit(normals[j]), unit(path[j] - path[j - 1])
            side = np.cross(n, along) * (1 if i % 2 else -1)
            face = unit(n + side * (q[1] - 0.5) * 0.7 + Z * 0.25)
            size = (leaf[0] + (leaf[1] - leaf[0]) * q[2]) * (1.0 - 0.35 * s / dist[-1]) * ((1.0, 1.03, 1.03) if self.fine else (1.0, 1.42, 1.95))[self.lod]
            head = unit(side * (0.7 + 0.5 * q[3]) - Z * (0.55 + 0.4 * q[4]) + n * 0.30)
            self.leaf(p + n * 0.6, head, face, size, size * 0.82, q[5], wind=(0.0, wind if not hang else 0.35 * s / dist[-1] + 0.1), shade=0.95,
                      droop=0.22)

    def ribbon(self, path, normals, stem):
        """Tallo de los LOD lejanos: una cinta pegada a la piedra, en el sitio del tubo."""
        if self.seed(1) is None:
            return
        keep = sorted({*range(0, len(path), 3), len(path) - 1})
        co, no, uv = [], [], []
        for i in keep:
            along = unit(path[min(i + 1, len(path) - 1)] - path[max(i - 1, 0)])
            side = unit(np.cross(normals[i], along)) * stem * (1.0 - 0.55 * i / (len(path) - 1))
            co += [path[i] - side - normals[i] * 0.4, path[i] + side - normals[i] * 0.4]
            no += [normals[i]] * 2
            uv += [(i / 10, 0.0), (i / 10, 0.03)]
        self.put("Leaves", co, no, uv, [t for i in range(0, 2 * len(keep) - 2, 2) for t in ((i, i + 1, i + 3), (i, i + 3, i + 2))], 0.05, 0.0, 0.7)

    def ground_moss(self, low=-10.0, high=38.0, amount=0.75):
        """Musgo pintado que sube desde el suelo por la piedra."""
        co, slot = np.array(self.co), np.zeros(len(self.co), int)
        for f, m in zip(self.faces, self.mat):
            slot[list(f)] = m
        wave = 9.0 * np.sin(co[:, 0] / 23.0 + 1.0) + 8.0 * np.sin(co[:, 1] / 19.0 + 2.0)
        grow = amount * (1 - smooth(low, high, co[:, 2] + wave))
        stone = slot == village_kit.CANON.index("Stone")
        self.moss = list(np.where(stone, np.maximum(self.moss, grow), self.moss))


# ---------------------------------------------------------------------------
# Construcción, exportación y comprobaciones
# ---------------------------------------------------------------------------

def lod_match(objs, budget, cells=170):
    """Siluetas de cada LOD contra el anterior: intersección / unión a lo largo de X y de Y."""
    out = {}
    for name, tris in budget.items():
        co = nat.arrays(objs[name])["co"]
        edge = 12 if np.ptp(co, axis=0).max() < 1300 else 40   # en las piezas muy grandes, tres casillas de margen
        lo, hi = co.min(axis=0) - edge, co.max(axis=0) + edge
        cell = max(0.5, float((hi - lo).max()) / cells)
        for lod in range(1, len(tris)):
            row = []
            for axis in (0, 1):
                keep = [i for i in range(3) if i != axis]
                opts = {"cell": cell, "low": tuple(lo[keep]), "size": tuple((hi - lo)[keep] + cell)}
                a, b = nat.silhouette(objs[vil.lod_name(name, lod - 1)], axis, **opts), nat.silhouette(objs[vil.lod_name(name, lod)], axis, **opts)
                row.append(round(float((a & b).sum() / (a | b).sum()), 3))
            out[vil.lod_name(name, lod)] = row
    return out


class Rest:
    """Apoyo de lo que no llega al suelo (para la comprobación de piezas sueltas): un plano a esa altura."""

    def __init__(self, x0, x1, y0, y1, z):
        self.co, self.faces = [(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)], [(0, 1, 2), (0, 2, 3)]


def run(args, spec, repo, out_root, report, bld, budget, builders, sheets, sinks=None, limits=None, checks=True):
    """`budget` = {malla: triángulos por LOD}; `sheets` = láminas o función que las hace; `sinks` = margen de la base bajo el suelo; `limits` = medio fondo y medio ancho a la altura
    del jugador."""
    names = [vil.lod_name(n, i) for n, tris in budget.items() for i in range(len(tris))]
    nat.BUDGET.update({vil.lod_name(n, i): t for n, tris in budget.items() for i, t in enumerate(tris)})
    blend = os.path.join(out_root, spec["blend"])
    export_dir = os.path.join(out_root, "Art", "export")
    errors = []
    if args.mode == "generate":
        before = nat.exported(bld, export_dir, names)
        c.reset_scene()
        kits = {}
        report["parts"] = {}
        for n, tris in budget.items():
            for lod in range(len(tris)):
                k = builders[n](lod)
                kits[vil.lod_name(n, lod)] = k
                if checks and not getattr(k, "free", False):
                    report["parts"][vil.lod_name(n, lod)], errs = vil.check_parts(vil.lod_name(n, lod), k)
                    errors += errs + lod_kit.check(vil.lod_name(n, lod), k)
        report["far_lods"] = {n: k.report for n, k in kits.items() if hasattr(k, "report")}
        whole = {n: kits[n].finish(n).to_object(n) for n in names if "_LOD" not in n}
        c.save_blend(blend)                                    # solo el LOD 0: los demás los rehace siempre el guion
        objs = {n: whole[n] if n in whole else kits[n].finish(n).to_object(n) for n in names}
    else:
        if not os.path.isfile(blend):
            raise RuntimeError(f"No existe {blend}")
        before = {}
        bpy.ops.wm.open_mainfile(filepath=blend)
        objs = {}
        for n, tris in budget.items():
            for lod in range(len(tris)):
                label = vil.lod_name(n, lod)
                objs[label] = builders[n](lod).finish(label).to_object(label) if lod else bpy.data.objects[label]
        nat.SLOTS.update({n: tuple(m.name for m in o.data.materials) for n, o in objs.items()})
    source = {n: nat.arrays(o) for n, o in objs.items()}
    if args.mode != "previews":
        report["written"], report["faces"] = nat.export_changed(export_dir, objs, before), {}
        for n, o in objs.items():
            back, thin = vil.check_faces(o)
            report["faces"][n] = {"reversed": back, "degenerate": thin}
            if back or thin:
                errors.append(f"{n}: {back} lados al revés y {thin} sin superficie")
        report["lod_match"] = lod_match(objs, budget)
        for n, (hx, hy) in (limits or {}).items():             # a la altura del jugador, nada sobresale de la colisión
            for lod in range(len(budget[n])):
                co = source[vil.lod_name(n, lod)]["co"]
                body = np.abs(co[(co[:, 2] > 0) & (co[:, 2] < 180)])
                if body[:, 0].max() > hx + 15.5 or body[:, 1].max() > hy + 15.5:
                    errors.append(f"{vil.lod_name(n, lod)}: sobresale {np.round(body.max(axis=0)[:2] - (hx, hy), 1).tolist()} cm del bloque")
    if args.previews:
        import scenery_preview

        out = os.path.abspath(args.previews)
        report["previews"] = sheets(out, objs) if callable(sheets) else scenery_preview.sheets(out, objs, sheets)
    if args.mode != "previews":
        report["props"] = {}
        for n in names:
            sink = (sinks or {}).get(n.split("_LOD")[0], SINK)
            info, errs = nat.verify_one(bld, n, os.path.join(export_dir, f"{n}.fbx"), source[n], sink=sink)
            report["props"][n] = info
            errors += errs
    report["errors"] = errors
    report["ok"] = not errors
