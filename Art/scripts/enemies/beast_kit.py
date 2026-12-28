"""Volúmenes de las criaturas de bruma con textura pintada (Brumilla, Acechador y Tirador).

`Beast` amplía la cantera del Coloso (`stone_sculpt.Quarry`): además de lascas de piedra lleva piel, mechones, ojos, colmillos y piezas de
torno. Las medidas se escriben en el espacio de diseño (metros, mira a -Y) y aquí pasan a centímetros con +X adelante.

- `skin`: bultos unidos en una sola piel. Se guarda la versión fina para sacar de ella las normales y se aligera la que se exporta. Sobre
  ella se siembran lengüetas de bruma (`licks`), que solo existen en la pintura y en el mapa de normales.
- `lock`: mechón en punta que sigue una curva; puede repartirse entre varios huesos.
- `flake`: lasca de ceniza dura. `coal`: brasa. `lens`: ojo o boca. `lathe`: pieza de torno (cañón, chimenea).
"""

import math

import bpy
import numpy as np
from mathutils import Euler, Matrix, Vector
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree

import stone_sculpt as ss
from guardian_kit import catmull, profile, unit


def X(p):
    """Punto de diseño (m, mira a -Y) en centímetros con +X adelante."""
    p = np.asarray(p, float)
    return np.stack([-p[..., 1], p[..., 0], p[..., 2]], axis=-1) * 100.0


def towards(d):
    """Dirección de diseño en los ejes de exportación."""
    d = np.asarray(d, float)
    return np.stack([-d[..., 1], d[..., 0], d[..., 2]], axis=-1)


def ease(a, b, x):
    t = np.clip((np.asarray(x, float) - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def limb(points, radii, count):
    """Bultos seguidos a lo largo de una curva: [(centro, radios, giro)]."""
    t = np.linspace(0, 1, count)
    return [(p, (r,) * 3, (0, 0, 0)) for p, r in zip(catmull(points, t), np.interp(t, np.linspace(0, 1, len(radii)), radii))]


def ball(p, r, rot=(0, 0, 0)):
    return (np.asarray(p, float), tuple(r) if hasattr(r, "__len__") else (r,) * 3, rot)


def chain(*joints, soft=0.18):
    """Pesos a lo largo de un mechón: `joints` = (hueso, dónde empieza de 0 a 1)."""
    def weights(s):
        out = {joints[0][0]: 1.0}
        for name, at in joints[1:]:
            k = float(ease(at - soft, at + soft, s))
            out = {b: w * (1 - k) for b, w in out.items()}
            out[name] = out.get(name, 0.0) + k
        return {b: w for b, w in sorted(out.items(), key=lambda q: -q[1])[:4] if w > 1e-3}

    return weights


class Skin:
    """Piel fina: punto y normal más próximos, y rayos para apoyar piezas encima."""

    def __init__(self, co, normal, tris):
        self.co, self.normal, self.tris = co, normal, tris
        self.tree = BVHTree.FromPolygons([tuple(q) for q in co], [tuple(int(i) for i in t) for t in tris])

    def nearest(self, P):
        at, idx = np.empty_like(P), np.empty(len(P), int)
        for i, q in enumerate(P):
            hit = self.tree.find_nearest(Vector(q))
            at[i], idx[i] = hit[0], hit[2]
        t = self.tris[idx]
        a, b, c_ = self.co[t[:, 0]], self.co[t[:, 1]], self.co[t[:, 2]]
        n = np.cross(b - a, c_ - a)
        area = np.maximum((n * n).sum(1), 1e-9)
        w0 = (np.cross(c_ - b, at - b) * n).sum(1) / area
        w1 = (np.cross(a - c_, at - c_) * n).sum(1) / area
        w = np.clip(np.stack([w0, w1, 1 - w0 - w1], axis=1), 0, 1)
        return at, unit((self.normal[t] * w[..., None]).sum(1))

    def cast(self, origin, direction, off=0.0):
        """Punto y normal (cm) donde un rayo de diseño toca la piel, separado `off` metros."""
        p, _n, _i, _d = self.tree.ray_cast(Vector(X(origin)), Vector(towards(direction)).normalized())
        if p is None:
            raise RuntimeError(f"El rayo desde {tuple(origin)} no toca la piel")
        n = self.nearest(np.array([p[:]]))[1][0]
        return np.array(p[:]) + n * off * 100.0, n


def heat(co, faces, bones):
    """Pesos por calor de una malla cerrada con los huesos dados [(nombre, cabeza, cola)] en cm: lista de {hueso: peso}, como mucho 4."""
    me = bpy.data.meshes.new("heat")
    me.from_pydata(co.tolist(), [], faces.tolist())
    obj = bpy.data.objects.new("heat", me)
    arm = bpy.data.objects.new("heatArm", bpy.data.armatures.new("heatArm"))
    view = bpy.context.view_layer
    for o in (obj, arm):
        bpy.context.scene.collection.objects.link(o)
    view.update()
    for o in view.objects:
        o.select_set(False)
    view.objects.active = arm
    arm.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    for name, head, tail in bones:
        eb = arm.data.edit_bones.new(name)
        eb.head, eb.tail = Vector(head), Vector(tail)
    bpy.ops.object.mode_set(mode="OBJECT")
    obj.select_set(True)
    bpy.ops.object.parent_set(type="ARMATURE_AUTO")
    names = [g.name for g in obj.vertex_groups]
    mid = [(np.asarray(h) + np.asarray(t)) / 2 for _n, h, t in bones]
    out = []
    for v in me.vertices:
        w = sorted(((names[g.group], g.weight) for g in v.groups if g.weight > 0.02), key=lambda q: -q[1])[:4]
        if not w:
            w = [(bones[int(np.argmin([np.linalg.norm(co[v.index] - m) for m in mid]))][0], 1.0)]
        total = sum(q for _n, q in w)
        out.append({n: q / total for n, q in w})
    armature = arm.data
    bpy.data.objects.remove(obj)
    bpy.data.objects.remove(arm)
    bpy.data.meshes.remove(me)
    bpy.data.armatures.remove(armature)
    return out


def licks(skin, size, flow, long=2.6, seed=0, curl=0.22, tries=9000):
    """Siembra lengüetas sobre la piel. `size(q)` = semianchura en cm (0: ninguna) y `flow(q, n)` = hacia dónde caen, en puntos de diseño."""
    r = np.random.RandomState(700 + seed)
    pick = r.permutation(len(skin.co))[:tries]
    P, N = skin.co[pick], skin.normal[pick]
    q = np.stack([P[:, 1], -P[:, 0], P[:, 2]], axis=1) / 100.0
    nd = np.stack([N[:, 1], -N[:, 0], N[:, 2]], axis=1)
    W = np.asarray(size(q), float)
    kept, at = [], np.empty((0, 3))
    for i in np.flatnonzero(W > 0.05):
        if not len(kept) or np.linalg.norm(at - P[i], axis=1).min() > 0.92 * W[i]:
            kept.append(i)
            at = np.vstack([at, P[i]])
    P, N, W = P[kept], N[kept], W[kept] * r.uniform(0.85, 1.2, len(kept))
    d = towards(flow(q[kept], nd[kept])) + r.normal(0, 0.10, (len(kept), 3))
    d = unit(d - N * (d * N).sum(1, keepdims=True))
    L = W * long * r.uniform(0.85, 1.25, len(kept))
    tree = KDTree(len(kept))
    for i, c in enumerate(P + d * L[:, None] * 0.5):
        tree.insert(Vector(c), i)
    tree.balance()
    return {"c": P, "n": N, "d": d, "s": np.cross(N, d), "L": L, "W": W, "tone": r.uniform(-1, 1, len(kept)), "curl": r.uniform(-curl, curl, len(kept)), "tree": tree, "many": min(14, len(kept))}


class Beast(ss.Quarry):
    def __init__(self):
        super().__init__()
        self.fixed = []                                        # [(primer vértice, normales)] que mandan sobre las de las caras

    # --- Piel --------------------------------------------------------------------------------------------------------

    def skin(self, blobs, tris, bone, voxel=0.9, smooth=6, kind="pelt", **info):
        """Une los bultos (m) en una piel cerrada. `bone` = hueso, función o lista de huesos [(nombre, cabeza, cola)] para pesos por calor."""
        import bmesh

        bm = bmesh.new()
        for p, r, rot in blobs:
            m = Matrix.Translation(Vector(X(p))) @ Matrix.Rotation(math.radians(90), 4, "Z") @ Euler([math.radians(a) for a in rot]).to_matrix().to_4x4()
            bmesh.ops.create_icosphere(bm, subdivisions=3, radius=1.0, matrix=m @ Matrix.Diagonal((r[0] * 100, r[1] * 100, r[2] * 100, 1)))
        me = bpy.data.meshes.new("skin")
        bm.to_mesh(me)
        bm.free()
        obj = bpy.data.objects.new("skin", me)
        bpy.context.scene.collection.objects.link(obj)
        m = obj.modifiers.new("r", "REMESH")
        m.mode, m.voxel_size, m.use_smooth_shade = "VOXEL", voxel, True
        m = obj.modifiers.new("s", "SMOOTH")
        m.factor, m.iterations = 0.5, smooth
        fine = self._read(obj)
        co, tri, normal = fine
        high = Skin(co, normal, tri)
        m = obj.modifiers.new("Less", "DECIMATE")
        m.ratio, m.use_collapse_triangulate = min(1.0, tris / len(tri)), True
        low, faces, _n = self._read(obj)
        bpy.data.objects.remove(obj)
        bpy.data.meshes.remove(me)
        if isinstance(bone, list):
            known = iter(heat(low, faces, bone))
            bone = lambda _p: next(known)
        self.fixed.append((len(self.co), high.nearest(low)[1]))
        self._add(low, faces, np.zeros((len(low), 2)), {"kind": kind, "slot": "Body", "stone": None, "seed": len(self.parts), "skin": high, **info}, bone)
        return high

    @staticmethod
    def _read(obj):
        ev = obj.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()
        ev.calc_loop_triangles()
        return (np.array([v.co[:] for v in ev.vertices]), np.array([t.vertices[:] for t in ev.loop_triangles]), np.array([v.normal[:] for v in ev.vertices]))

    # --- Mechones ----------------------------------------------------------------------------------------------------

    def lock(self, points, radius, bone, out=(0.0, 0.0, 1.0), kind="wisp", flat=0.5, power=0.8, sides=8, rows=12, slot="Body", blunt=False, **info):
        """Mechón que sigue `points` (m) y acaba en punta; `radius` = número (con panza cerca de la base) o tabla [(largo, radio)].
        `out` = hacia dónde mira su cara ancha. `bone` = hueso o función del largo (`chain`)."""
        s = 1 - (1 - np.linspace(0, 1, rows + 1)) ** 1.25
        s[-1] = 0.985 if not blunt else 1.0
        P = X(np.asarray([tuple(p) for p in points], float))
        mid = catmull(P, s)
        tang = unit(catmull(P, np.clip(s + 2e-3, 0, 1)) - catmull(P, np.clip(s - 2e-3, 0, 1)))
        if np.isscalar(radius):
            rad = radius * 100 * (0.45 + 0.55 * np.sin(math.pi * np.minimum(s * 1.6 + 0.18, 1) * 0.5)) * (1 - s) ** power + 0.12
        else:
            rad = profile(radius, s) * 100
        face = towards(out)
        if np.linalg.norm(np.cross(tang[0], unit(face))) < 0.2:
            face = np.array([0.3, 0.2, 1.0])
        x = unit(np.cross(tang[0], face))
        axes = []
        for i in range(rows + 1):
            x = unit(x - tang[i] * (x @ tang[i]))
            axes.append((x, np.cross(tang[i], x)))
        co, param, w = [], [], []
        weigh = bone if callable(bone) else (lambda _s: {bone: 1.0})
        for i in range(rows + 1):
            for j in range(sides):
                a = 2 * math.pi * j / sides
                co.append(mid[i] + (axes[i][0] * math.cos(a) + axes[i][1] * math.sin(a) * flat) * rad[i])
                param.append((s[i], 0))
                w.append(weigh(s[i]))
        faces = []
        for i in range(rows):
            for j in range(sides):
                m = (j + 1) % sides
                a, b, c_, d = i * sides + j, i * sides + m, (i + 1) * sides + m, (i + 1) * sides + j
                faces += [(a, b, c_), (a, c_, d)]
        for i, sign in ((0, -0.5), (rows, 0.6 if blunt else 1.6)):
            co.append(mid[i] + tang[i] * rad[i] * sign)
            param.append((s[i], 0))
            w.append(weigh(s[i]))
            hub = len(co) - 1
            for j in range(sides):
                a, b = i * sides + j, i * sides + (j + 1) % sides
                faces.append((hub, b, a) if i == 0 else (hub, a, b))
        known = iter(w)
        length = float(np.linalg.norm(np.diff(mid, axis=0), axis=1).sum())
        self._add(np.array(co), faces, param, {"kind": kind, "slot": slot, "stone": None, "seed": len(self.parts), "mid": mid, "s": s, "x": np.array([q[0] for q in axes]), "y": np.array([q[1] for q in axes]),
                                               "rad": rad, "flat": flat, "length": length, **info}, lambda _p: next(known))

    # --- Ceniza dura y luz -------------------------------------------------------------------------------------------

    def flake(self, center, size, bone, long, face, seed=0, kind="ash", taper=0.0, tris=84, chips=5, hew=10, bevel=0.35, **info):
        """Lasca de semilados `size` = (ancho, largo, grueso) en metros; `long` = hacia dónde apunta y `face` = hacia dónde mira."""
        z = unit(towards(long))
        x = towards(face)
        x = unit(x - z * (x @ z))
        axes = np.stack([np.cross(z, x), x, z], axis=1)        # X ancho, Y grueso, Z largo
        axes[:, 0] = np.cross(axes[:, 1], axes[:, 2])
        a, b, t = (200.0 * q for q in size)
        r = np.random.RandomState(800 + seed)
        s = ss.block(X(center), (a, t, b), axes, seed=seed, chips=chips, taper=(taper, 0.0), chip=0.30, skew=0.12, bone=bone, kind=kind, tris=tris, hew=hew, lean=11.0, bevel=bevel, detail=4, moss=0.0,
                     layer=info.pop("layer", 2.4), light=info.pop("light", r.uniform(-0.10, 0.10)), **info)
        return self.stone(s)

    def coal(self, center, radii, bone, seed=0, rest=1.0, tris=120, **info):
        """Brasa facetada."""
        r = np.asarray(radii if hasattr(radii, "__len__") else (radii,) * 3, float) * 100
        return self.stone(ss.boulder(X(center), r[[1, 0, 2]], seed=seed, count=16, bone=bone, kind="ember", slot="Glow", tris=tris, bevel=0.3, hew=6, detail=4, rest=rest, **info))

    def lens(self, center, normal, size, bone, kind="eye", slot="Glow", rings=9, segs=20, up=(0, 0, 1), **info):
        """Elipsoide apoyado en la piel. `center` y `normal` en cm (los de `Skin.cast`); `size` = (semiancho, semialto, fondo) en metros."""
        n = unit(np.asarray(normal, float))
        u = towards(up)
        x = unit(np.cross(u, n))
        y = np.cross(n, x)
        w, h, d = (q * 100 for q in size)
        c = np.asarray(center, float)
        co, faces = [c - n * d], []
        for i in range(1, rings):
            e = math.pi * i / rings - math.pi / 2
            for j in range(segs):
                a = 2 * math.pi * j / segs
                co.append(c + x * math.cos(e) * math.cos(a) * w + y * math.cos(e) * math.sin(a) * h + n * math.sin(e) * d)
        co.append(c + n * d)
        last = len(co) - 1
        at = lambda i, j: 1 + (i - 1) * segs + j % segs
        for j in range(segs):
            faces += [(0, at(1, j + 1), at(1, j)), (last, at(rings - 1, j), at(rings - 1, j + 1))]
            for i in range(1, rings - 1):
                faces += [(at(i, j), at(i, j + 1), at(i + 1, j + 1)), (at(i, j), at(i + 1, j + 1), at(i + 1, j))]
        self._add(np.array(co), faces, np.zeros((len(co), 2)), {"kind": kind, "slot": slot, "stone": None, "seed": len(self.parts), "at": c, "axes": np.stack([x, y, n], axis=1), "size": (w, h, d), "lit": slot == "Glow", **info}, bone)

    def lathe(self, outline, origin, axis, bone, kind="clay", up=(0, 0, 1), segs=28, rows=26, wobble=0.0, seed=0, lip=None, **info):
        """Pieza de torno: `outline` = [(avance por el eje, radio)] en metros, de polo a polo. `bone` = hueso o función del avance (m); `lip` = índice del punto
        de `outline` donde está el borde de la boca (de ahí en adelante es el interior)."""
        r = np.random.RandomState(900 + seed)
        prof = np.asarray(outline, float) * 100
        q = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(prof, axis=0), axis=1))]) / 1.0
        at = np.unique(np.concatenate([np.linspace(0, q[-1], rows), q]))
        at = at[np.concatenate([[True], np.diff(at) > 0.35 * q[-1] / rows])]
        z, rad = np.interp(at, q, prof[:, 0]), np.interp(at, q, prof[:, 1])
        d = unit(towards(axis))
        x = towards(up)
        x = unit(x - d * (x @ d))
        y = np.cross(d, x)
        o = X(origin)
        weigh = bone if callable(bone) else (lambda _z: {bone: 1.0})
        co, param, w, rings = [], [], [], []
        phase = r.uniform(0, 6.28, 3)
        for k in range(len(at)):
            if rad[k] < 0.05:
                rings.append([len(co)])
                co.append(o + d * z[k])
                param.append((at[k] / q[-1], 0))
                w.append(weigh(z[k] / 100))
                continue
            ring = []
            for j in range(segs):
                a = 2 * math.pi * j / segs
                f = rad[k] * (1 + wobble * (math.sin(2 * a + phase[0]) * 0.6 + math.sin(3 * a + phase[1] + z[k] * 0.12) * 0.4))
                ring.append(len(co))
                co.append(o + d * z[k] + (x * math.cos(a) + y * math.sin(a)) * f)
                param.append((at[k] / q[-1], 0))
                w.append(weigh(z[k] / 100))
            rings.append(ring)
        faces = []
        for a, b in zip(rings, rings[1:]):
            for j in range(segs):
                m = (j + 1) % segs
                if len(a) == 1:
                    faces.append((a[0], b[m], b[j]))
                elif len(b) == 1:
                    faces.append((a[j], a[m], b[0]))
                else:
                    faces += [(a[j], a[m], b[m]), (a[j], b[m], b[j])]
        known = iter(w)
        self._add(np.array(co), faces, param, {"kind": kind, "slot": "Body", "stone": None, "seed": len(self.parts), "at": o, "axes": np.stack([x, y, d], axis=1), **({} if lip is None else {"mouth": q[lip] / q[-1]}), **info}, lambda _p: next(known))

    # --- Malla -------------------------------------------------------------------------------------------------------

    def to_object(self, name, slots, density=None, margin=0.004):
        obj = super().to_object(name, slots, density, margin)
        me = obj.data
        vi, no = np.empty(len(me.loops), int), np.empty(len(me.loops) * 3)
        me.loops.foreach_get("vertex_index", vi)
        me.corner_normals.foreach_get("vector", no)
        normal = np.zeros((len(me.vertices), 3))
        normal[vi] = no.reshape(-1, 3)
        for first, n in self.fixed:
            normal[first:first + len(n)] = n
        me.normals_split_custom_set_from_vertices([tuple(q) for q in unit(normal)])
        me.update()
        return obj
