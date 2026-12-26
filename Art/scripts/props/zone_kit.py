"""Piezas comunes de la Ciénaga y la Cueva: madera viva, pieles de terreno, peñas, símbolos de los puzzles y LOD lejanos.

`Wild` amplía `Scenery` (mismo contrato de color de vértice y UV) con tres ranuras más:
- Bark: corteza, como en los árboles (R = viento, G = 0,5, B = oclusión; U alrededor y V a lo largo, en metros).
- Mud: orilla de tierra mojada. Como Stone: R tono, G desgaste, B oclusión y A = 1 - musgo.
- Shadow: velo de sombra (R = altura en la lengua, 0 pie y 1 punta; G = filo; B = oclusión).
"""

import math
import os
import types

import bpy
import numpy as np
from mathutils import Vector

import lod_kit
import nature as nat
import scenery_kit as sk
import village_kit
from nature import smooth, unit
from scenery_kit import Scenery, rock_planes
from village_kit import X, Y, Z

for _slot in ("Bark", "Mud", "Shadow"):
    if _slot not in village_kit.CANON:
        village_kit.CANON = village_kit.CANON + (_slot,)
MODULE = 200.0                          # largo de los tramos de orilla y de grieta


class Wild(Scenery):
    def __init__(self, seed, lod=0, fine=True):
        super().__init__(seed, lod)
        self.fine = 2 if lod and fine else 0                   # los LOD lejanos conservan cada pieza en su sitio

    def edge(self, bevel):
        """Bisel de los LOD 0 y 1; el 2 va sin él."""
        return bevel if self.lod < 2 else 0.0

    def to_object(self, name):
        """Una esquirla puede darse la vuelta al redondear: se le devuelve el sentido de su normal."""
        co, no = np.round(np.array(self.co) * 64) / 64, np.array(self.no)
        for i, f in enumerate(self.faces):
            if np.dot(np.cross(co[f[1]] - co[f[0]], co[f[2]] - co[f[0]]), no[list(f)].sum(axis=0)) < 0:
                self.faces[i] = f[::-1]
        return super().to_object(name)

    # --- Madera viva --------------------------------------------------------------------------------------------

    def wood(self, points, radii, sides=8, rings=9, flute=0.10, until=2, shade=None, buried=0.0, lobes=3, slot="Bark", tone=0.0,
             wear=0.5, squash=1.0):
        """Raíz, rama o lengua que pasa por `points`, con estrías que giran. Los LOD quitan caras y anillos, no la curva.

        `tone` = uno, o (base, punta); `squash` aplasta la sección a lo largo de Y.
        """
        r = self.seed(until)
        if r is None:
            return
        n = max(3, (rings, int(round(rings * 0.72)), int(round(rings * 0.5)))[min(self.lod, 2)])
        m = max(3, (sides, int(round(sides * 0.7)), int(round(sides * 0.5)))[min(self.lod, 2)])
        path = np.array(nat.catmull(points, n))
        base_z, tone = buried, np.asarray(tone, float)
        rad = np.interp(np.linspace(0, 1, n), np.linspace(0, 1, len(radii)), radii) * nat.girth(m)
        phase, turn = r.uniform(0, 6.28), r.uniform(1.5, 3.0)
        side = unit(np.array([0.31, 0.52, 0.80]))
        grid, uv, dist = np.empty((n, m + 1, 3)), [], 0.0
        girth = max(0.5, round(2 * math.pi * float(rad.max()) / 50) * 0.5)
        for i, p in enumerate(path):
            e = unit(path[min(i + 1, n - 1)] - path[max(i - 1, 0)])
            side = unit(side - e * np.dot(side, e))
            other = np.cross(e, side)
            dist += float(np.linalg.norm(p - path[i - 1])) if i else 0.0
            for j in range(m + 1):
                a = 2 * math.pi * (j % m) / m
                k = 1 + flute * math.cos(lobes * a + phase + turn * i / n)
                grid[i, j] = p + (side * math.cos(a) + other * math.sin(a)) * (1.0, squash, 1.0) * rad[i] * k
                uv.append((girth * j / m, dist / 100.0))
        no = []
        for i in range(n):
            for j in range(m + 1):
                q = np.cross(grid[i, (j + 1) % m] - grid[i, (j - 1) % m], grid[min(i + 1, n - 1), j] - grid[max(i - 1, 0), j])
                no.append(q if np.dot(q, grid[i, j] - path[i]) > 0 else -q)
        faces = []
        for i in range(n - 1):
            for j in range(m):
                a, b = i * (m + 1) + j, (i + 1) * (m + 1) + j
                quad = ((a, a + 1, b + 1), (a, b + 1, b))
                if max(grid[i, j, 2], grid[i, j + 1, 2], grid[i + 1, j, 2], grid[i + 1, j + 1, 2]) > base_z - 14.0:
                    faces += quad                              # lo enterrado no se dibuja
        co = grid.reshape(-1, 3)
        b = np.clip(0.72 + 0.28 * smooth(-10, 40, co[:, 2]), 0.45, 1.0) if shade is None else shade(co)
        if not faces:
            return
        faces = [f for f in faces if np.linalg.norm(np.cross(co[f[1]] - co[f[0]], co[f[2]] - co[f[0]])) > 0.3]
        used = sorted({i for f in faces for i in f})
        at = {i: j for j, i in enumerate(used)}
        t = np.full(len(co), float(tone)) if tone.ndim == 0 else np.repeat(np.linspace(tone[0], tone[1], n), m + 1)
        self.put(slot, co[used], np.array(no)[used], np.array(uv)[used], [tuple(at[i] for i in f) for f in faces], t[used], wear, b[used])

    # --- Pieles de terreno ----------------------------------------------------------------------------------------

    def skin(self, slot, grid, hint, tone, shade=1.0, moss=0.0, wear=0.0, normals=None):
        """Superficie de una rejilla de puntos [i][j]. `hint` = lado visible (uno, o uno por punto)."""
        if self.seed() is None:
            return
        grid = np.array(grid, float)
        ni, nj = grid.shape[:2]
        nn = unit(np.cross(np.gradient(grid, axis=0), np.gradient(grid, axis=1))) if normals is None else normals
        nn = np.where((nn * np.array(hint, float)).sum(axis=-1, keepdims=True) < 0, -nn, nn)
        us = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(grid[:, nj // 2], axis=0), axis=1))]) / 100
        vs = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(grid[ni // 2], axis=0), axis=1))]) / 100
        uv = np.stack(np.meshgrid(us, vs, indexing="ij"), axis=-1).reshape(-1, 2)
        faces = []
        for i in range(ni - 1):
            for j in range(nj - 1):
                a, b = i * nj + j, (i + 1) * nj + j
                flip = np.linalg.norm(grid[i, j] - grid[i + 1, j + 1]) > np.linalg.norm(grid[i, j + 1] - grid[i + 1, j])
                faces += [(a, b, a + 1), (b, b + 1, a + 1)] if flip else [(a, b, b + 1), (a, b + 1, a + 1)]
        flat = lambda v: np.broadcast_to(np.asarray(v, float), (ni, nj)).ravel()
        self.put(slot, grid.reshape(-1, 3), nn.reshape(-1, 3), uv, faces, flat(tone), flat(wear), flat(shade), flat(moss))

    # --- Peñas ----------------------------------------------------------------------------------------------------

    def crag(self, center, radii, r, count=13, lean=0.16, bevel=4.0, tone=None, shade=1.0, cuts=(), until=2, flat=0.80, rough=0.20, **kw):
        """Peña de caras amplias. `cuts` = planos del mundo (normal, punto) que no puede pasar."""
        tilt = r.uniform(-lean, lean, 2)
        axes = np.array([(1, 0, tilt[0]), (0, 1, tilt[1]), (-tilt[0], -tilt[1], 1.0)])
        axes = np.array([unit(a) for a in axes])
        axes[1] = unit(axes[1] - axes[0] * np.dot(axes[0], axes[1]))
        axes[2] = np.cross(axes[0], axes[1])
        planes = rock_planes(radii, r, count, flat, rough)
        for n, p in cuts:
            n = unit(np.array(n, float))
            planes.append((axes @ n, float(n @ (np.array(p, float) - np.array(center, float)))))
        self.chisel(kw.pop("slot", "Stone"), planes, center, axes, bevel=self.edge(bevel), tone=tone, shade=shade, until=until, **kw)

    def slab(self, poly, z0, z1, r, bevel=4.5, tone=None, shade=1.0, wear=0.9, until=2, tilt=0.02, **kw):
        """Losa: contorno convexo en planta (antihorario), con la cara de arriba apenas inclinada."""
        poly = np.array(poly, float)
        mid = poly.mean(axis=0)
        t = r.uniform(-tilt, tilt, 2)
        planes = [(unit(np.array([t[0], t[1], 1.0])), (z1 - z0) / 2), (-Z, (z1 - z0) / 2)]
        for p, q in zip(poly - mid, np.roll(poly - mid, -1, axis=0)):
            e = q - p
            n = unit(np.array([e[1], -e[0], 0.0]))
            planes.append((n, float(n[0] * p[0] + n[1] * p[1])))
        self.chisel("Stone", planes, (mid[0], mid[1], (z0 + z1) / 2), bevel=self.edge(bevel), tone=tone, shade=shade, wear=wear, until=until, **kw)

    def sink_tone(self, high, low, tone=0.0, shade=0.45, amount=1.0, slots=("Stone", "Crystal")):
        """Se apaga con la profundidad: de `high` a `low` el tono baja a `tone` y la oclusión a `shade`."""
        co = np.array(self.co)
        t = amount * (1 - smooth(low, high, co[:, 2]))
        slot = np.zeros(len(co), int)
        for f, m in zip(self.faces, self.mat):
            slot[list(f)] = m
        for i, s in enumerate(slot):
            if village_kit.CANON[s] in slots:
                c = np.array(self.col[i], float)
                if village_kit.CANON[s] == "Stone":
                    c[0] += (tone - c[0]) * t[i]
                c[1] *= 1 - t[i]
                c[2] += (shade - c[2]) * t[i]
                self.col[i] = c


def two(make):
    """Pieza de solo dos LOD: el 1 se hace con las reglas del más lejano (sin biseles, cada pieza en su sitio)."""
    return lambda lod: make(2 * lod)


class Rests:
    """Apoyos para la comprobación de piezas sueltas: varios planos (x0, x1, y0, y1, z)."""

    def __init__(self, *planes):
        self.co, self.faces = [], []
        for q in planes:
            r, n = sk.Rest(*q), len(self.co)
            self.co += r.co
            self.faces += [tuple(n + i for i in f) for f in r.faces]


# ---------------------------------------------------------------------------
# LOD lejanos
# ---------------------------------------------------------------------------

_BASE = {}


def keep(name, k):
    """Guarda el LOD 0 ya sombreado para que los demás tomen su color."""
    if k.lod == 0:
        _BASE[name] = types.SimpleNamespace(co=list(k.co), faces=list(k.faces), mat=list(k.mat), col=list(k.col), moss=list(k.moss),
                                            part_of=list(k.part_of), lod=0)
    return k


def even(k, base, slot="Crystal"):
    """El cristal lejano pierde los cantos claros del bisel: su media (canto y luz) se iguala a la del LOD 0."""
    s = village_kit.CANON.index(slot)
    mean = []
    for q in (base, k):
        f = np.array([f for f, m in zip(q.faces, q.mat) if m == s])
        if not len(f):
            return
        co, col = np.array(q.co), np.array(q.col, float)
        area = np.linalg.norm(np.cross(co[f[:, 1]] - co[f[:, 0]], co[f[:, 2]] - co[f[:, 0]]), axis=1)
        mean.append((col[f].mean(axis=1) * area[:, None]).sum(axis=0) / area.sum())
    for i in {i for f, m in zip(k.faces, k.mat) if m == s for i in f}:
        c = np.array(k.col[i], float)
        c[1], c[2] = np.clip(c[1] + mean[0][1] - mean[1][1], 0, 1), np.clip(c[2] * mean[0][2] / max(mean[1][2], 1e-3), 0.45, 1)
        k.col[i] = c


def seen_holes(k, base, looks, cell, above=None):
    """Parte de la pieza que se ve hueca desde los lados que enseña: [LOD 0, este]. `looks` = hacia dónde se mira."""
    out = []
    for q in (base, k):
        bad = all_ = 0
        co = np.array(base.co)
        mid, reach = (co.min(axis=0) + co.max(axis=0)) / 2, float(np.linalg.norm(np.ptp(co, axis=0))) / 2 + 5
        for d in looks:
            d = unit(np.array(d, float))
            u, v = nat.tangents(d)
            flat = (co - mid) @ np.array([u, v]).T
            lo, hi = flat.min(axis=0), flat.max(axis=0)
            rays = [(Vector(mid + u * a + v * b - d * reach), Vector(d)) for a in np.arange(lo[0] + cell / 2, hi[0], cell) for b in np.arange(lo[1] + cell / 2, hi[1], cell)]
            face, f, w, front = lod_kit._hits(q, rays)
            z = (np.array(q.co)[f][:, :, 2] * w).sum(axis=1)
            hit = (face >= 0) & (z > (-1e9 if above is None else above))
            all_ += int(hit.sum())
            bad += int((hit & ~front & (np.array(q.mat)[face] == lod_kit.STONE)).sum())
        out.append(round(bad / max(all_, 1), 4))
    return out


def far(k, name, make, tone_of=(), least=None, beside=None, looks=None, above=None):
    """Remate de los LOD 1 y 2: sin caras tapadas y con el color que enseña el LOD 0 en los mismos sitios.

    `looks` = hacia dónde se mira una pieza abierta por detrás (paredes, techo, grietas); `above` = solo cuenta lo que queda sobre esa altura.
    """
    if not k.lod:
        return keep(name, k)
    if name not in _BASE:
        make(0)
    lod_kit.prune(k, least)
    even(k, _BASE[name])
    if village_kit.CANON.index("Stone") not in k.mat:         # el color solo se iguala en la piedra
        return k
    co = np.array(k.co)
    lod_kit.match(k, _BASE[name], cell=max(2.5, float(np.ptp(co, axis=0).max()) / 110), tone_of=tone_of, beside=beside)
    if looks is not None:
        k.report["holes"] = seen_holes(k, _BASE[name], looks, max(3.0, float(np.ptp(co, axis=0).max()) / 110), above)
    return k


def leafy(name, k, lod, budget):
    """Malla de nature.py (árboles) lista para `scenery_kit.run`: redondeada como el FBX."""
    k.free = True

    def finish(_name):
        k.co = list(np.round(np.array(k.co) * 64) / 64)
        k.uv = list(np.round(np.array(k.uv) * 1024) / 1024)
        return k

    k.finish = finish
    nat.SLOTS[sk.vil.lod_name(name, lod)] = ("Bark", "Leaves")
    return k


# ---------------------------------------------------------------------------
# Símbolos de los puzzles: relieves que se reconocen por la forma, sin color
# ---------------------------------------------------------------------------

SYMBOL_HALF = 32.0                      # media altura del dibujo


def relief(k, poly, d1, center=None, slot="Glow", rim=1.6, tone=0.8, until=2):
    """Relieve de contorno cualquiera (en estrella respecto a `center`), mirando a -Y: cara, canto achaflanado y costado."""
    if k.seed(until) is None:
        return
    poly = np.array(poly, float)
    mid = poly.mean(axis=0) if center is None else np.array(center, float)
    n = len(poly)
    prev, nxt = np.roll(poly, 1, axis=0), np.roll(poly, -1, axis=0)
    e0, e1 = unit(poly - prev), unit(nxt - poly)
    m = unit(np.column_stack([e0[:, 1] + e1[:, 1], -(e0[:, 0] + e1[:, 0])]))  # hacia fuera
    area = float((poly[:, 0] * nxt[:, 1] - nxt[:, 0] * poly[:, 1]).sum())
    m = m if area > 0 else -m
    at = lambda q, d: np.column_stack([q[:, 0], np.full(len(q), -d), q[:, 1]])
    away = np.column_stack([m[:, 0], np.zeros(n), m[:, 1]])
    inner = poly - m * rim
    uv = lambda q: q / 100.0
    k.put(slot, np.vstack([at(inner, d1), [[mid[0], -d1, mid[1]]]]), [-Y] * (n + 1), np.vstack([uv(inner), [uv(mid)]]),
          [(i, (i + 1) % n, n) for i in range(n)], tone, 0.0, 1.0)
    ring = [t for i in range(n) for t in ((i, (i + 1) % n, n + (i + 1) % n), (i, n + (i + 1) % n, n + i))]
    k.put(slot, np.vstack([at(inner, d1), at(poly, d1 - rim)]), np.vstack([away - Y] * 2), np.vstack([uv(inner), uv(poly)]), ring, tone, 0.9, 1.0)
    k.put(slot, np.vstack([at(poly, d1 - rim), at(poly, -2.0)]), np.vstack([away] * 2), np.vstack([uv(poly), uv(poly)]), ring, tone, 0.0, 0.8)


def symbol(kind, lod=0):
    """Sol: disco con ocho rayos sueltos. Luna: creciente abierta. Estrella: cruz de cuatro puntas largas y cuatro cortas, sin disco."""
    k = Wild(8100 + "SME".index(kind[0]), lod)
    h = SYMBOL_HALF
    if kind == "Sun":
        n = (20, 14, 10)[lod]
        relief(k, [(0.52 * h * math.cos(2 * math.pi * i / n), 0.52 * h * math.sin(2 * math.pi * i / n)) for i in range(n)], 5.0)
        for i in range(8):
            a = math.pi / 4 * i
            u, v = np.array([math.cos(a), math.sin(a)]), np.array([-math.sin(a), math.cos(a)])
            relief(k, [u * 0.64 * h - v * 0.135 * h, u * h, u * 0.64 * h + v * 0.135 * h], 4.6, rim=1.1)
    elif kind == "Moon":
        n = (16, 11, 8)[lod]
        out = [(h * math.cos(a), h * math.sin(a)) for a in np.linspace(math.radians(52), math.radians(308), n)]
        c0, r1 = np.array([0.42 * h, 0.0]), 0.80 * h
        first = math.atan2(out[-1][1], out[-1][0] - c0[0])
        inn = [(c0[0] + r1 * math.cos(a), r1 * math.sin(a)) for a in np.linspace(first, -first - 2 * math.pi, n)][1:-1]
        ring = np.array(out + inn)
        ring[:, 0] += 0.26 * h
        # La luna no es una estrella respecto a un punto: se levanta por gajos.
        half = len(out)
        rim = 1.6
        if k.seed() is not None:
            co, faces = [], []
            backs = np.array([ring[half - 1]] + [ring[half + i] for i in range(n - 2)] + [ring[0]])[::-1]
            for i in range(n):
                a, b = ring[i], backs[i]
                mid = unit(a - b) if np.linalg.norm(a - b) > 1e-6 else np.array([0.0, 0.0])
                w = min(rim, 0.45 * float(np.linalg.norm(a - b)))
                for q, d in ((a, -2.0), (a, 3.4), (a - mid * w, 5.0), (b + mid * w, 5.0), (b, 3.4), (b, -2.0)):
                    co.append((q[0], -d, q[1]))
            co = np.array(co).reshape(n, 6, 3)
            for s in range(5):
                pts = co[:, s:s + 2].reshape(-1, 3)
                out_n = {0: 1, 1: 1, 2: 0, 3: -1, 4: -1}[s]
                rad = unit(np.column_stack([ring[:n, 0] - 0.26 * h - 0.2 * h, np.zeros(n), ring[:n, 1]]))
                base = np.repeat(rad * out_n * (1.0 if s in (0, 4) else 0.7) - Y * (0.0 if s in (0, 4) else 0.7 if s != 2 else 1.0), 2, axis=0)
                k.put("Glow", pts, base, pts[:, [0, 2]] / 100, [t for i in range(n - 1) for t in ((2 * i, 2 * i + 1, 2 * i + 3), (2 * i, 2 * i + 3, 2 * i + 2))
                                                                if np.linalg.norm(np.cross(pts[t[1]] - pts[t[0]], pts[t[2]] - pts[t[0]])) > 0.3], 0.8,
                      0.9 if s in (1, 3) else 0.0, 0.8 if s in (0, 4) else 1.0)
    else:
        pts = []
        for i in range(16):
            a = math.pi / 8 * i
            q = (h, 0.20 * h, 0.46 * h, 0.20 * h)[i % 4]
            pts.append((q * math.sin(a), q * math.cos(a)))
        relief(k, pts, 5.0, center=(0, 0), rim=1.2)
    k.free = True
    return k



# ---------------------------------------------------------------------------
# Montaje alrededor de un rectángulo (el mismo que hará el juego, con el eje Y al revés)
# ---------------------------------------------------------------------------

def around_rect(x0, x1, y0, y1, straight, corner, arm=100.0):
    """Colocación de un borde modular por dentro del rectángulo: [(malla, posición, giro, escala)].

    Una esquina en cada vértice y, entre ellas, los tramos que quepan, estirados lo justo a lo largo de X.
    """
    out = [(corner, (x0, y1, 0), 0, 1.0), (corner, (x0, y0, 0), 90, 1.0), (corner, (x1, y0, 0), 180, 1.0), (corner, (x1, y1, 0), 270, 1.0)]
    n = 0
    for length, start, along, yaw in ((x1 - x0, (x0, y1), (1, 0), 0), (y1 - y0, (x1, y1), (0, -1), 270), (x1 - x0, (x1, y0), (-1, 0), 180), (y1 - y0, (x0, y0), (0, 1), 90)):
        free = length - 2 * arm
        count = max(1, int(round(free / MODULE)))
        step = free / count
        for i in range(count):
            t = arm + step * (i + 0.5)
            out.append((straight[n % len(straight)], (start[0] + along[0] * t, start[1] + along[1] * t, 0), yaw, (step / MODULE, 1.0, 1.0)))
            n += 1
    return out


def check_seams(bld, out_root, report, ends, slots=("Mud",), tol=0.05):
    """Reimporta los tramos y compara el perfil de sus extremos. `ends` = {malla: [(eje, valor)]}: en qué plano acaba cada uno."""
    first = None
    for name, planes in ends.items():
        bld.import_fbx(os.path.join(out_root, "Art", "export", f"{name}.fbx"))
        obj = next(o for o in bpy.data.objects if o.type == "MESH")
        data = nat.arrays(obj)
        mats = [m.name.split(".")[0] for m in obj.data.materials]
        ok = np.repeat([mats[p.material_index] in slots for p in obj.data.polygons], 3)
        co = data["co"][ok]
        for axis, value in planes:
            q = co[np.abs(co[:, axis] - value) < 0.05]
            q = np.unique(np.round(np.column_stack([q[:, 1 - axis] * (1 if axis == 0 else -1), q[:, 2]]), 1), axis=0)
            if first is None:
                first = q
            gap = 999.0 if len(q) != len(first) else float(np.abs(q - first).max())
            report["seams"][f"{name} {'XY'[axis]}={value}"] = {"points": len(q), "gap_cm": round(gap, 3)}
            if gap > tol + 0.1 or len(q) < 4:
                report["errors"].append(f"{name}: el extremo {'XY'[axis]}={value} no casa ({gap:.2f} cm)")
