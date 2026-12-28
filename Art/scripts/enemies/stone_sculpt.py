"""Piedra esculpida para las criaturas con textura pintada (Coloso de Bruma).

Cada piedra es un volumen definido por fórmula: planos principales, golpes de cincel, muescas, cuencas y surcos. De ese volumen salen
dos cosas: la malla (una esfera proyectada sobre él y aligerada: siempre cerrada, así que se puede reducir sin abrir huecos) y, en
`stone_paint`, el detalle fino que la malla no lleva (normales, desgaste de cantos, grietas).

Espacio de exportación: centímetros, +X adelante, +Y su izquierda, +Z arriba. `Quarry` reúne las piezas en una sola malla con normales
por vértice (una por vértice, no por esquina: menos vértices partidos y mallas más ligeras en el motor).
"""

import math

import bmesh
import bpy
import numpy as np

from guardian_kit import catmull, profile, unit

_SPHERES = {}


def noise3(p, seed=0):
    """Ruido suave de 0 a 1 en el espacio."""
    lattice = np.random.RandomState(seed).rand(32, 32, 32).astype(np.float32)
    i = np.floor(p).astype(np.int64)
    f = (p - i).astype(np.float32)
    f = f * f * (3 - 2 * f)
    out = 0.0
    for a in (0, 1):
        for b in (0, 1):
            for d in (0, 1):
                w = (f[:, 0] if a else 1 - f[:, 0]) * (f[:, 1] if b else 1 - f[:, 1]) * (f[:, 2] if d else 1 - f[:, 2])
                out = out + w * lattice[(i[:, 0] + a) & 31, (i[:, 1] + b) & 31, (i[:, 2] + d) & 31]
    return out


def cloud3(p, seed=0, octaves=3):
    out, amp = 0.0, 0.0
    for i in range(octaves):
        out, amp = out + noise3(p * 2.0**i + 13.7 * i, seed + i) / 2**i, amp + 1 / 2**i
    return out / amp


def turn(yaw=0.0, pitch=0.0, roll=0.0):
    """Ejes (en columnas) girados: guiñada sobre Z, cabeceo sobre Y (positivo = se vence hacia delante) y alabeo sobre X."""
    a, b, c_ = (math.radians(q) for q in (yaw, pitch, roll))
    rz = np.array([[math.cos(a), -math.sin(a), 0], [math.sin(a), math.cos(a), 0], [0, 0, 1]])
    ry = np.array([[math.cos(b), 0, math.sin(b)], [0, 1, 0], [-math.sin(b), 0, math.cos(b)]])
    rx = np.array([[1, 0, 0], [0, math.cos(c_), -math.sin(c_)], [0, math.sin(c_), math.cos(c_)]])
    return rz @ ry @ rx


def along(direction, front=(1.0, 0.0, 0.0)):
    """Ejes con Z a lo largo de `direction` y X lo más parecido posible a `front`."""
    z = unit(np.asarray(direction, float))
    f = np.asarray(front, float)
    x = unit(f - z * (f @ z))
    return np.stack([x, np.cross(z, x), z], axis=1)


def near_segments(X, segs):
    """Distancia (menos la semianchura) al tramo más próximo y dirección que se aleja de él. `segs` = [(a, b, ancho a, ancho b)]."""
    best, away = np.full(len(X), 1e3), np.zeros((len(X), 3))
    for a, b, w0, w1 in segs:
        e = b - a
        near = np.flatnonzero((np.abs(X - (a + b) / 2) < np.abs(e) / 2 + 8).all(axis=1))
        if not len(near):
            continue
        v = X[near] - a
        t = np.clip((v @ e) / max(e @ e, 1e-6), 0, 1)
        off = v - t[:, None] * e
        r = np.linalg.norm(off, axis=1)
        d = r - (w0 + (w1 - w0) * t)
        ok = d < best[near]
        best[near[ok]] = d[ok]
        away[near[ok]] = (off / np.maximum(r, 1e-6)[:, None])[ok]
    return best, away


class Stone:
    """Piedra: `planes` = [(normal, distancia)] en sus ejes. `hew` golpes de cincel vencidos hasta `lean` grados."""

    def __init__(self, center, planes, axes=None, bone="spine", seed=0, bevel=0.9, hew=22, lean=9.0, notches=(), bowls=(), tris=300, kind="stone", slot="Body", detail=5, **info):
        self.c, self.A = np.asarray(center, float), np.eye(3) if axes is None else np.asarray(axes, float)
        self.bone, self.seed, self.bevel, self.tris, self.kind, self.slot, self.detail, self.info = bone, seed, bevel, tris, kind, slot, detail, info
        self.N = unit(np.array([p[0] for p in planes], float))
        self.d = np.array([p[1] for p in planes], float)
        self.main = len(planes)
        self.notches = [(unit(np.asarray(n1, float)), d1, unit(np.asarray(n2, float)), d2) for n1, d1, n2, d2 in notches]
        self.bowls = [(np.asarray(q, float), np.asarray(r, float)) for q, r in bowls]
        self.cracks, self.marks = [], []                       # [(tramos, brillo en reposo, brillo en el aviso)], [tramos] (espacio del modelo)
        r = np.random.RandomState(9000 + seed)
        if hew:
            u = unit(r.normal(size=(hew, 3)))
            t = self.reach(u)
            p = u * t[:, None]
            j = np.argmax(p @ self.N.T - self.d, axis=1)
            tilt = np.tan(np.radians(lean * r.uniform(0.25, 1.0, hew)))
            side = unit(np.cross(self.N[j], unit(r.normal(size=(hew, 3)))))
            n = unit(self.N[j] + side * tilt[:, None])
            size = float(np.median(t))
            self.N = np.vstack([self.N, n])
            self.d = np.concatenate([self.d, (p * n).sum(1) - r.uniform(0.0, 0.018, hew) * size])
        self.tone = r.uniform(-1, 1, len(self.d))
        self.hue = r.uniform(-1, 1)

    # --- Fórmula -----------------------------------------------------------------------------------------------------

    def local(self, X):
        return (np.asarray(X, float) - self.c) @ self.A

    def field(self, L):
        """En ejes de la piedra: valor (negativo dentro), dirección en que crece, cuánto de arista hay y cara que manda."""
        s = L @ self.N.T - self.d
        k = self.bevel * (0.30 + 1.5 * noise3(L / 6.0 + self.seed * 3.3, 5) ** 2)
        k = k[:, None]
        top = s.max(axis=1, keepdims=True)
        w = np.exp(np.clip((s - top) / k, -40, 0))
        total = w.sum(axis=1, keepdims=True)
        w = w / total
        f = (top + k * np.log(total))[:, 0]
        g = w @ self.N
        edge = np.clip(3.2 * (1 - np.linalg.norm(g, axis=1)), 0, 1)  # solo donde se juntan caras que miran a sitios distintos
        tone = w @ self.tone
        groove = np.zeros(len(L))
        for n1, d1, n2, d2 in self.notches:                    # muesca: falta la esquina que forman dos planos
            a, b = L @ n1 - d1, L @ n2 - d2
            h, n = np.where(a < b, a, b), np.where((a < b)[:, None], n1, n2)
            cut = h > f
            lip = np.exp(-np.abs(h - f) / 0.8)
            edge = np.maximum(edge, 0.45 * lip * (h > -1.5))
            inner = np.exp(-np.abs(a - b) / 1.6) * (np.minimum(a, b) > f - 0.5)
            groove = np.maximum(groove, inner)
            f, g = np.where(cut, h, f), np.where(cut[:, None], -n, g)
            tone = np.where(cut, tone - 0.35, tone)
        for q, r in self.bowls:                                # cuenca: se le quita un elipsoide
            v = (L - q) / r
            m = np.linalg.norm(v, axis=1)
            h = (1 - m) * r.min()
            cut = h > f
            edge = np.maximum(edge, 0.40 * np.exp(-np.abs(h - f) / 0.9))
            groove = np.maximum(groove, np.clip(np.where(cut, 1.25 - m, 0), 0, 1))
            n = -unit(v / r)
            f, g = np.where(cut, h, f), np.where(cut[:, None], n, g)
        return f, g, edge, tone, groove

    def reach(self, dirs):
        """Radio en cada dirección (ejes de la piedra), por bisección."""
        lo, hi = np.zeros(len(dirs)), np.full(len(dirs), 2.0 * float(self.d.max()) + 5.0)
        convex = lambda L: (L @ self.N.T - self.d).max(axis=1)
        test = (lambda L: self.field(L)[0]) if hasattr(self, "tone") else convex
        for _ in range(22):
            mid = (lo + hi) / 2
            out = test(dirs * mid[:, None]) > 0
            hi, lo = np.where(out, mid, hi), np.where(out, lo, mid)
        return (lo + hi) / 2

    # --- Malla -------------------------------------------------------------------------------------------------------

    def mesh(self):
        """(vértices, caras) en el espacio del modelo, ya aligerada a `tris` triángulos."""
        if self.detail not in _SPHERES:
            bm = bmesh.new()
            bmesh.ops.create_icosphere(bm, subdivisions=self.detail, radius=1.0)
            bm.verts.ensure_lookup_table()
            _SPHERES[self.detail] = (np.array([v.co[:] for v in bm.verts]), [tuple(v.index for v in f.verts) for f in bm.faces])
            bm.free()
        dirs, faces = _SPHERES[self.detail]
        box = np.array([np.interp(1.0, (0, 1), (0, self.reach(np.array([ax, -ax], float)).mean())) for ax in np.eye(3)])
        dirs = unit(dirs * box)                                # las piezas alargadas reciben muestras parejas
        co = dirs * self.reach(dirs)[:, None]
        me = bpy.data.meshes.new("stone")
        me.from_pydata(co.tolist(), [], faces)
        obj = bpy.data.objects.new("stone", me)
        bpy.context.scene.collection.objects.link(obj)
        m = obj.modifiers.new("Less", "DECIMATE")
        m.ratio, m.use_collapse_triangulate = min(1.0, self.tris / len(faces)), True
        ev = obj.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()
        ev.calc_loop_triangles()
        out = np.array([v.co[:] for v in ev.vertices]), np.array([t.vertices[:] for t in ev.loop_triangles])
        bpy.data.objects.remove(obj)
        bpy.data.meshes.remove(me)
        return out[0] @ self.A.T + self.c, out[1]

    # --- Surcos ------------------------------------------------------------------------------------------------------

    def hit(self, direction):
        """Punto de la superficie visto desde el centro hacia `direction` (espacio del modelo) y su normal."""
        u = unit(np.asarray(direction, float) @ self.A)[None]
        L = u * self.reach(u)[:, None]
        return L[0] @ self.A.T + self.c, self.A @ unit(self.field(L)[1][0])

    def drop(self, X):
        """Lleva puntos cercanos a la superficie."""
        L = self.local(X)
        u = unit(L)
        return (u * self.reach(u)[:, None]) @ self.A.T + self.c

    def fissure(self, start, toward, length, width=0.55, step=5.0, bend=0.6, branch=0.3, rest=0.0, warn=1.0, seed=0):
        """Grieta quebrada que camina por la superficie desde el punto visto en `start` y con rumbo `toward`. `rest` y `warn` = brillo."""
        r = np.random.RandomState(400 + seed + self.seed * 7)
        segs = []

        def walk(p, n, d, left, w, chance):
            gone = 0.0
            total = left
            while gone < total:
                s = step * r.uniform(0.5, 1.4)
                d = unit(d - n * (d @ n))
                side = np.cross(n, d)
                go = unit(d + side * r.uniform(-bend, bend))
                q = self.drop((p + go * s)[None])[0]
                nq = self.A @ unit(self.field(self.local(q[None]))[1][0])
                w0, w1 = w * (1 - gone / total) ** 0.6, w * max(0.0, 1 - (gone + s) / total) ** 0.6
                segs.append((p, q, w0, w1))
                if r.rand() < chance and gone < 0.7 * total:
                    walk(q, nq, unit(d + side * r.choice([-1, 1]) * r.uniform(0.6, 1.2)), (total - gone) * r.uniform(0.35, 0.6), w1 * 0.75, chance * 0.4)
                p, n, gone = q, nq, gone + s

        p, n = self.hit(start)
        walk(p, n, unit(np.asarray(toward, float)), length, width, branch)
        self.cracks.append((segs, rest, warn))
        return self

    def engrave(self, look, up, lines, scale=1.0, width=0.55, shift=(0.0, 0.0)):
        """Dibujo tallado: `lines` = líneas quebradas en el plano (derecha, arriba), en cm, proyectadas en la cara que mira a `look`."""
        z = unit(np.asarray(look, float))
        y = unit(np.asarray(up, float) - z * (np.asarray(up, float) @ z))
        x = np.cross(y, z)
        base = self.hit(z)[0]
        segs = []
        for line in lines:
            q = np.asarray(line, float) * scale + np.asarray(shift, float)
            t = np.linspace(0, 1, max(2, int(np.linalg.norm(np.diff(q, axis=0), axis=1).sum() / 2.5) + 1))
            pts = catmull(q, t) if len(q) > 2 else q[0] + (q[1] - q[0]) * t[:, None]
            P = self.drop(base + pts[:, :1] * x + pts[:, 1:] * y)
            segs += [(a, b, width, width) for a, b in zip(P, P[1:])]
        self.marks.append(segs)
        return self


# ---------------------------------------------------------------------------
# Formas de partida
# ---------------------------------------------------------------------------

def block(center, size, axes=None, seed=0, chips=5, taper=(0.0, 0.0), chip=0.20, skew=0.05, **kw):
    """Sillar gastado de lados `size`; `taper` = cuánto se estrecha arriba en X y en Y; `chips` esquinas y aristas saltadas."""
    r = np.random.RandomState(100 + seed)
    h = np.asarray(size, float) / 2
    planes = []
    for a in range(3):
        for s in (1, -1):
            n = np.zeros(3)
            n[a] = s
            n += r.uniform(-skew, skew, 3) * (np.arange(3) != a)
            if a < 2:
                n[2] += taper[a]
            planes.append((n, h[a]))
    for _ in range(chips):
        s = r.choice([-1.0, 1.0], 3)
        if r.rand() < 0.55:
            s[r.randint(3)] *= r.uniform(0.0, 0.3)             # arista en vez de esquina
        n = unit(s / h * r.uniform(0.75, 1.3, 3))
        planes.append((n, float(np.abs(n) @ h) * (1 - chip * r.uniform(0.45, 1.0))))
    return Stone(center, planes, axes, seed=seed, **kw)


def boulder(center, radii, axes=None, seed=0, count=18, extra=(), **kw):
    """Peña de caras amplias dentro de un elipsoide."""
    r = np.random.RandomState(200 + seed)
    h = np.asarray(radii, float)
    golden = math.pi * (3 - math.sqrt(5))
    planes = []
    for i in range(count):
        z = 1 - 2 * (i + 0.5) / count
        a = i * golden + r.uniform(-0.25, 0.25)
        u = np.array([math.sqrt(1 - z * z) * math.cos(a), math.sqrt(1 - z * z) * math.sin(a), z])
        n = unit(u / h)
        planes.append((n, float(np.linalg.norm(n * h)) * r.uniform(0.86, 0.96)))
    return Stone(center, planes + list(extra), axes, seed=seed, **kw)


def drum(p0, p1, r0, r1, t0=0.0, t1=1.0, seed=0, sides=7, chips=4, squash=1.0, front=(1.0, 0.0, 0.0), tilt=0.10, turned=0.0, **kw):
    """Tambor tallado entre dos puntos de un miembro; `t0` a `t1` = tramo que ocupa."""
    r = np.random.RandomState(300 + seed)
    p0, p1 = np.asarray(p0, float), np.asarray(p1, float)
    long = float(np.linalg.norm(p1 - p0))
    half, mid = 0.5 * (t1 - t0) * long, 0.5 * (t0 + t1)
    a0, a1 = r0 + (r1 - r0) * t0, r0 + (r1 - r0) * t1
    slope, rm = (a1 - a0) / (2 * half), 0.5 * (a0 + a1)
    planes = []
    for k in range(sides):
        a = 2 * math.pi * (k + r.uniform(-0.16, 0.16)) / sides + turned
        n = np.array([math.cos(a), math.sin(a) / squash, -slope])
        planes.append((n, float(rm * r.uniform(0.92, 1.0) / np.linalg.norm(n))))
    for s in (-1, 1):
        planes.append(((r.uniform(-tilt, tilt), r.uniform(-tilt, tilt), s), half))
    for _ in range(chips):
        a, s = r.uniform(0, 2 * math.pi), r.choice([-1, 1])
        n = unit(np.array([math.cos(a), math.sin(a), s * r.uniform(0.5, 1.1)]))
        planes.append((n, (math.hypot(n[0], n[1]) * (a1 if s > 0 else a0) + abs(n[2]) * half) * r.uniform(0.82, 0.92)))
    return Stone(p0 + (p1 - p0) * mid, planes, along(p1 - p0, front), seed=seed, **kw)


# ---------------------------------------------------------------------------
# Malla común
# ---------------------------------------------------------------------------

class Quarry:
    """Todas las piezas en una malla. Guarda lo que lee la pintura: a qué pieza pertenece cada cara y sus parámetros."""

    def __init__(self):
        self.co, self.param, self.weights, self.faces, self.part, self.side, self.parts = [], [], [], [], [], [], []
        self.chart = None

    def _add(self, co, faces, param, info, bone):
        base = len(self.co)
        self.parts.append(info)
        self.co += list(co)
        self.param += list(param)
        self.weights += [bone(p) if callable(bone) else {bone: 1.0} for p in co]
        self.faces += [tuple(int(base + i) for i in f) for f in faces]
        self.part += [len(self.parts) - 1] * len(faces)

    def stone(self, s):
        co, faces = s.mesh()
        self._add(co, faces, np.zeros((len(co), 2)), {"kind": s.kind, "slot": s.slot, "stone": s, "seed": len(self.parts), **s.info}, s.bone)
        return s

    def strand(self, spine, radius, kind, bone, slot="Body", sides=8, rows=10, squash=1.0, face=(1.0, 0.13, 0.07), wave=0.0, twist=0.0, seed=0, **info):
        """Tubo cerrado a lo largo de una curva (núcleos, bruma, musgo que cuelga). `param` = (largo, vuelta)."""
        r = np.random.RandomState(500 + seed)
        s = np.linspace(0, 1, rows + 1)
        mid = catmull(spine, s)
        tang = unit(catmull(spine, np.clip(s + 1e-3, 0, 1)) - catmull(spine, np.clip(s - 1e-3, 0, 1)))
        rad, flat, x = profile(radius, s), profile(squash, s), np.asarray(face, float)
        co, param, faces = [], [], []
        phase = r.uniform(0, 6.28)
        for i in range(rows + 1):
            x = unit(x - tang[i] * (x @ tang[i]))
            y = np.cross(tang[i], x)
            for j in range(sides):
                a = 2 * math.pi * (j / sides + twist * s[i])
                k = 1 + wave * math.sin(3 * a + phase + 5 * s[i])
                co.append(mid[i] + (x * math.cos(a) + y * math.sin(a) * flat[i]) * rad[i] * k)
                param.append((s[i], j / sides))
        for i in range(rows):
            for j in range(sides):
                m = (j + 1) % sides
                a, b, c_, d = i * sides + j, i * sides + m, (i + 1) * sides + m, (i + 1) * sides + j
                faces += [(a, b, c_), (a, c_, d)]
        for i, t in ((0, 0.0), (rows, 1.0)):
            co.append(mid[i] + tang[i] * rad[i] * (0.5 if t else -0.5))
            param.append((t, 0.5))
            hub = len(co) - 1
            for j in range(sides):
                a, b = i * sides + j, i * sides + (j + 1) % sides
                faces.append((hub, b, a) if not t else (hub, a, b))
        self._add(np.array(co), faces, param, {"kind": kind, "slot": slot, "stone": None, "seed": len(self.parts), "bone": bone if isinstance(bone, str) else "", **info}, bone)

    def to_object(self, name, slots, density=None, margin=0.003):
        """Malla con normales por vértice (la cara ancha manda), UV repartida, ranuras y pesos."""
        self.co, self.param = np.array(self.co), np.array(self.param, float)
        self.faces, self.part = np.array(self.faces), np.array(self.part)
        self.side = np.zeros(len(self.faces), int)
        co, faces = self.co, self.faces
        cross = np.cross(co[faces[:, 1]] - co[faces[:, 0]], co[faces[:, 2]] - co[faces[:, 0]])
        n = len(faces)
        me = bpy.data.meshes.new(name)
        me.from_pydata(co.tolist(), [], faces.tolist())
        for s in slots:
            me.materials.append(bpy.data.materials.get(s) or bpy.data.materials.new(s))
        me.polygons.foreach_set("material_index", [slots.index(self.parts[p]["slot"]) for p in self.part])
        me.polygons.foreach_set("use_smooth", [True] * n)
        me.uv_layers.new(name="UVMap")
        obj = bpy.data.objects.new(name, me)
        bpy.context.scene.collection.objects.link(obj)
        for b in sorted({b for w in self.weights for b in w}):
            obj.vertex_groups.new(name=b)
        for i, w in enumerate(self.weights):
            total = sum(w.values())
            for b, q in w.items():
                if q / total > 1e-3:
                    obj.vertex_groups[b].add([i], q / total, "REPLACE")
        self._unwrap(obj, density or {}, margin)
        area = np.linalg.norm(cross, axis=1)
        normal = np.zeros_like(co)
        for i in range(3):
            np.add.at(normal, faces[:, i], cross * area[:, None])
        me.normals_split_custom_set_from_vertices([tuple(q) for q in unit(normal)])
        me.update()
        return obj

    def _unwrap(self, obj, density, margin):
        me, n = obj.data, len(self.faces)
        view = bpy.context.view_layer
        view.update()
        for o in view.objects:
            o.select_set(False)
        view.objects.active = obj
        obj.select_set(True)
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_mode(type="FACE")
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.uv.smart_project(angle_limit=math.radians(72), island_margin=0.0, area_weight=0.6, correct_aspect=True, scale_to_bounds=False)
        bpy.ops.uv.select_all(action="SELECT")
        bpy.ops.uv.average_islands_scale()
        bpy.ops.object.mode_set(mode="OBJECT")
        uv = np.empty(n * 6)
        me.uv_layers[0].data.foreach_get("uv", uv)
        k = np.array([density.get(self.parts[p]["kind"], 1.0) * self.parts[p].get("dense", 1.0) for p in self.part])
        uv = uv.reshape(n, 3, 2) * k[:, None, None]
        me.uv_layers[0].data.foreach_set("uv", uv.reshape(-1))
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.uv.select_all(action="SELECT")
        bpy.ops.uv.pack_islands(udim_source="CLOSEST_UDIM", rotate=True, rotate_method="ANY", scale=True, margin_method="FRACTION", margin=margin, shape_method="CONCAVE")
        bpy.ops.object.mode_set(mode="OBJECT")
        me.uv_layers[0].data.foreach_get("uv", (uv := np.empty(n * 6)))
        self.chart = uv.reshape(n, 3, 2) * 400.0


def split_count(obj):
    """Vértices que acabará teniendo la malla en el motor: posición, normal, UV y color distintos cuentan aparte."""
    me = obj.data
    m = len(me.loops)
    vi, no, uv = np.empty(m, int), np.empty(m * 3), np.empty(m * 2)
    me.loops.foreach_get("vertex_index", vi)
    me.corner_normals.foreach_get("vector", no)
    me.uv_layers[0].data.foreach_get("uv", uv)
    mat = np.repeat([p.material_index for p in me.polygons], [p.loop_total for p in me.polygons])
    cols = [vi, mat, *np.round(no.reshape(-1, 3) * 500).T, *np.round(uv.reshape(-1, 2) * 16384).T]
    if me.color_attributes:
        col = np.empty(m * 4)
        me.color_attributes[0].data.foreach_get("color_srgb", col)
        cols += [*np.round(col.reshape(-1, 4) * 255).T]
    keys = np.column_stack(cols)
    return {"vertices": len(me.vertices), "split": len(np.unique(keys, axis=0)), "split_by_normal": len(np.unique(keys[:, :5], axis=0)), "split_by_uv": len(np.unique(keys[:, [0, 1, 5, 6]], axis=0))}
