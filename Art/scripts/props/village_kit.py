"""Piezas básicas para la arquitectura del pueblo: cajas biseladas, vigas, piedras, tornos, tubos, telas y tejas.

Todo se acumula en un `Kit` (la malla de nature.py con ranura, tono y desgaste por pieza), ya en el espacio de
exportación: centímetros, +Z arriba. Color de vértice en bytes sin conversión:
R = tono al azar por pieza, G = desgaste de las aristas convexas (en Leaves y Petals, peso del viento),
B = oclusión suave de 0,45 a 1, A = 1. UV0 en metros (1 = 100 cm), con U a lo largo de la veta en la madera.

Los tres LOD de un modelo recorren el mismo guion: cada pieza gasta una sola semilla exista o no en ese LOD, así que
las que se conservan quedan en el mismo sitio y con el mismo tono.
"""

import math

import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

import nature as nat
from nature import smooth, unit

CANON = ("Stone", "Wood", "WoodDark", "Plaster", "Roof", "Metal", "Cloth", "Glow", "Glass", "Leaves", "Petals")
FOLIAGE = ("Leaves", "Petals")
FAR_RIM = (1.0, 0.20)                   # piedra de una pared en el LOD 2: cuánto encoge (cm) y cuánto abre la normal del borde
X, Y, Z = np.eye(3)


class Frame:
    """Plano de trabajo: origen, ejes u y v en el plano y n hacia fuera."""

    def __init__(self, o, u, v):
        self.o, self.u, self.v = np.array(o, float), unit(u), unit(v)
        self.n = np.cross(self.u, self.v)

    def p(self, a, b, d=0.0):
        return self.o + self.u * a + self.v * b + self.n * d

    def turned(self, a, b, d, angle):
        """Plano girado alrededor de v en el punto (a, b, d): para contraventanas entreabiertas."""
        u = self.u * math.cos(angle) + self.n * math.sin(angle)
        return Frame(self.p(a, b, d), u, self.v)


class Kit(nat.Mesh):
    def __init__(self, seed, lod=0):
        super().__init__()
        self.rng = np.random.RandomState(seed)
        self.lod = lod
        self.fine = 0                                          # último LOD en el que las piezas conservan sus biseles
        self.part, self.part_of = -1, []
        self.hidden = []                                       # caras que solo sujetan la pieza en los LOD lejanos

    # --- Base ---------------------------------------------------------------------------------------------------

    def seed(self, until=2):
        """Azar propio de la pieza, o None si la pieza no existe en este LOD (la semilla se gasta igual)."""
        s = self.rng.randint(1 << 30)
        if self.lod > until:
            return None
        self.part += 1
        return np.random.RandomState(s)

    def put(self, slot, co, no, uv, faces, tone=0.5, wear=0.0, shade=1.0):
        n = len(co)
        col = np.column_stack([np.broadcast_to(np.asarray(v, float), (n,)) for v in (tone, wear, shade)])
        self.add(co, no, col, uv, faces, mat=CANON.index(slot), orient=True)
        self.part_of += [self.part] * len(faces)

    def finish(self, name):
        """Deja solo las ranuras usadas, en el orden del contrato."""
        used = sorted(set(self.mat))
        self.slots = tuple(CANON[i] for i in used)
        self.mat = [used.index(i) for i in self.mat]
        nat.SLOTS[name] = self.slots
        return self

    # --- Cajas, vigas y piedras ---------------------------------------------------------------------------------

    def box(self, slot, center, size, axes=None, bevel=2.0, jitter=0.0, tone=None, shade=1.0, wear=1.0, skip="", until=2):
        """Caja biselada. `skip` quita caras tapadas: x X y Y z Z (minúscula, el lado negativo)."""
        r = self.seed(until)
        if r is None:
            return
        tone = r.rand() if tone is None else tone
        ax = np.eye(3) if axes is None else unit(np.array(axes, float))
        half = np.array(size, float) / 2
        signs = np.array([(i, j, k) for i in (-1, 1) for j in (-1, 1) for k in (-1, 1)], float)
        local = signs * half + r.uniform(-1, 1, (8, 3)) * jitter
        pts = np.array(center, float) + local @ ax
        at = lambda c: c[0] * 4 + c[1] * 2 + c[2]
        grain = int(np.argmax(half))
        shift = r.uniform(0, 4, 2)
        b = 0.0 if self.lod > self.fine else min(bevel, 0.42 * float(half.min()) * 2)
        gone = {("xyz".index(ch.lower()), int(ch.isupper())) for ch in skip}
        verts, normals = {}, {}
        for a in range(3):
            q, w = [i for i in range(3) if i != a]
            for s in (0, 1):
                quad = []
                for i, j in ((0, 0), (1, 0), (1, 1), (0, 1)):
                    c = [0, 0, 0]
                    c[a], c[q], c[w] = s, i, j
                    c2, c3 = list(c), list(c)
                    c2[q], c3[w] = 1 - i, 1 - j
                    p = pts[at(c)]
                    # Junto a una cara quitada no hay bisel: el lado llega hasta el borde.
                    verts[a, s, i, j] = p + unit(pts[at(c2)] - p) * (0.0 if (q, i) in gone else b) + unit(pts[at(c3)] - p) * (0.0 if (w,
                                                                                                                                      j) in gone else b)
                    quad.append(verts[a, s, i, j])
                n = unit(np.cross(quad[2] - quad[0], quad[3] - quad[1]))
                normals[a, s] = n if np.dot(n, ax[a] * (2 * s - 1)) > 0 else -n
                if (a, s) in gone:
                    continue
                lo = [local[at([s if x == a else i if x == q else j for x in range(3)])] for i, j in ((0, 0), (1, 0), (1, 1), (0, 1))]
                u_ax, v_ax = (w, q) if w == grain or (q != grain and half[w] > half[q]) else (q, w)
                uv = [(e[u_ax] / 100 + shift[0], e[v_ax] / 100 + shift[1]) for e in lo]
                self.put(slot, quad, [normals[a, s]] * 4, uv, [(0, 1, 2), (0, 2, 3)], tone, 0.0, shade)
        if b <= 0:
            return
        for a, q, w in ((0, 1, 2), (0, 2, 1), (1, 2, 0)):       # bisel entre las caras a y q, a lo largo de w
            for s in (0, 1):
                for t in (0, 1):
                    if (a, s) in gone or (q, t) in gone:
                        continue
                    pick = lambda face, side, other, k: verts[(face, side, other,
                                                               k) if [i for i in range(3) if i != face][0] != w else (face, side, k,
                                                                                                                      other)]
                    co = [pick(a, s, t, 0), pick(a, s, t, 1), pick(q, t, s, 1), pick(q, t, s, 0)]
                    n0, n1 = normals[a, s], normals[q, t]
                    length = float(half[w]) / 50
                    uv = [(shift[0], shift[1]), (shift[0] + length, shift[1]), (shift[0] + length, shift[1] + b / 70),
                          (shift[0], shift[1] + b / 70)]
                    self.put(slot, co, [n0, n0, n1, n1], uv, [(0, 1, 2), (0, 2, 3)], tone, wear, shade)
        for i in (0, 1):
            for j in (0, 1):
                for k in (0, 1):
                    if (0, i) in gone or (1, j) in gone or (2, k) in gone:
                        continue
                    co = [verts[0, i, j, k], verts[1, j, i, k], verts[2, k, i, j]]
                    self.put(slot, co, [normals[0, i], normals[1, j], normals[2, k]],
                             [shift, shift + (b / 70, 0), shift + (0, b / 70)], [(0, 1, 2)], tone, wear, shade)

    def beam(self, slot, path, out, w, d, back=0.0, bevel=2.2, jitter=0.7, segs=2, bow=None, closed=False, caps=True,
             tone=None, shade=1.0, wear=1.0, until=2, keep_segs=False):
        """Madero a lo largo de `path`, con el lomo hacia `out`: ancho w, saliente d y `back` hundido hacia atrás.

        Abierto no lleva cara trasera (va contra una pared). `bow` lo curva por el centro.
        """
        r = self.seed(until)
        if r is None:
            return
        tone = r.rand() if tone is None else tone
        path = np.array(path, float)
        if len(path) == 2:
            n_seg = segs if (self.lod == 0 or keep_segs) else 1
            ts = np.linspace(0, 1, n_seg + 1)
            line = path[0] + (path[1] - path[0]) * ts[:, None]
            if bow is not None:
                line = line + np.array(bow, float) * np.sin(math.pi * ts)[:, None]
        else:
            line = path if self.lod == 0 else path[:: 2 if self.lod == 1 and len(path) > 4 else max(1, (len(path) - 1) // 2)]
            if len(path) > 2 and not np.allclose(line[-1], path[-1]):
                line = np.vstack([line, path[-1:]])
        out = unit(np.array(out, float))
        b = 0.0 if self.lod else min(bevel, 0.3 * w, 0.45 * (d + back))
        rings, sides, outs, alongs, dist = [], [], [], [], [0.0]
        for i, p in enumerate(line):
            e = unit(line[min(i + 1, len(line) - 1)] - line[max(i - 1, 0)])
            o = unit(out - e * np.dot(out, e))
            s = np.cross(e, o)
            if i:
                dist.append(dist[-1] + float(np.linalg.norm(line[i] - line[i - 1])))
            hw = w / 2 + r.uniform(-1, 1) * jitter
            top = d + r.uniform(-1, 1) * jitter * 0.6
            c = p + s * r.uniform(-1, 1) * jitter
            if closed:
                sec = [(-hw, -back + b), (-hw, top - b), (-hw + b, top), (hw - b, top), (hw, top - b), (hw, -back + b), (hw - b, -back),
                       (-hw + b, -back)]
            else:
                sec = [(-hw, -back), (-hw, top - b), (-hw + b, top), (hw - b, top), (hw, top - b), (hw, -back)]
            rings.append(np.array([c + s * x + o * y for x, y in sec]))
            sides.append(s)
            outs.append(o)
            alongs.append(e)
        count = len(rings[0])
        shift = r.uniform(0, 4, 2)
        flat = [lambda i: -sides[i], lambda i: outs[i], lambda i: sides[i], lambda i: -outs[i]]
        around = 0.0
        for q in range(count if closed else count - 1):         # tiras pares: caras planas; impares: biseles
            q1 = (q + 1) % count
            is_bevel = q % 2 == 1
            if is_bevel and b <= 0:
                continue
            f0, f1 = (flat[(q // 2) % 4], flat[(q // 2 + 1) % 4]) if is_bevel else (flat[(q // 2) % 4],) * 2
            width = float(np.linalg.norm(rings[0][q1] - rings[0][q]))
            co, no, uv, faces = [], [], [], []
            for i, ring in enumerate(rings):
                co += [ring[q], ring[q1]]
                no += [f0(i), f1(i)]
                uv += [(dist[i] / 100 + shift[0], around / 100 + shift[1]), (dist[i] / 100 + shift[0], (around + width) / 100 + shift[1])]
            around += width
            for i in range(len(rings) - 1):
                faces += [(2 * i, 2 * i + 1, 2 * i + 3), (2 * i, 2 * i + 3, 2 * i + 2)]
            self.put(slot, co, no, uv, faces, tone, wear if is_bevel else 0.0, shade)
        if caps:
            for i, sign in ((0, -1), (len(rings) - 1, 1)):
                ring = rings[i]
                if b <= 0:                                      # sin biseles hay puntos repetidos
                    ring = ring[[0, 1, 3, 5]]
                uv = [(np.dot(p, sides[i]) / 100, np.dot(p, outs[i]) / 100) for p in ring]
                self.put(slot, ring, [alongs[i] * sign] * len(ring), uv, [(0, j, j + 1) for j in range(1, len(ring) - 1)], tone, 0.0,
                         shade)

    def pillow(self, slot, fr, quad, d0, d1, bevel=4.0, tilt=0.07, tone=None, shade=1.0, wear=0.8, until=2, cut=0.24, plain=False,
               thin=False):
        """Piedra de una pared: cuadrilátero en el plano `fr` con esquinas gastadas, cantos redondos y cara algo inclinada (`plain`: sin gastar).

        `thin` = los LOD 1 y 2 conservan el contorno y el sitio del LOD 0: el 1 pierde los costados (los quita `lod_kit.prune`, ya
        comprobado el apoyo) y el 2, además, el canto redondo.
        """
        r = self.seed(until)
        if r is None:
            return
        tone = r.rand() if tone is None else tone
        quad = np.array(quad, float)
        mid = quad.mean(axis=0)
        span = quad.max(axis=0) - quad.min(axis=0)
        turn = r.uniform(-tilt, tilt, 2)
        turn = np.clip(turn, -5.0 / span, 5.0 / span)
        n = unit(fr.n - fr.u * turn[0] - fr.v * turn[1])
        full = (self.lod == 0 or thin) and not plain
        if full:
            outline = []
            for i in range(4):
                p, a, c = quad[i], quad[i - 1], quad[(i + 1) % 4]
                la, lc = np.linalg.norm(a - p), np.linalg.norm(c - p)
                size = min(0.42 * min(la, lc), 15.0)
                ka, kc = size * r.uniform(0.35, 1.0) * cut / 0.30, size * r.uniform(0.35, 1.0) * cut / 0.30
                if r.rand() < 0.22:
                    outline.append(p + unit(mid - p) * 0.3 * (ka + kc) / 2)
                else:
                    outline += [p + unit(a - p) * min(ka, 0.45 * la), p + unit(c - p) * min(kc, 0.45 * lc)]
        else:
            outline = [p + unit(mid - p) * (1.5 + (r.uniform(0, 3.5) if plain else 0.0)) for p in quad]
        outline = np.array(outline)
        m = len(outline)
        rel = outline - mid
        away = unit(rel)
        lift = lambda q: d1 + (q - mid) @ turn
        inner = outline - away * np.minimum(bevel * 1.25, 0.45 * np.linalg.norm(rel, axis=1))[:, None]
        side = fr.u * away[:, :1] + fr.v * away[:, 1:]
        if full and self.lod:
            rings = [(outline, lift(outline) - bevel, side * 0.72 + n * 0.62, wear, 0.92),
                     (inner, lift(inner), side * 0.20 + n, 0.12, 1.0)] if self.lod == 1 else [
                         (outline - away * FAR_RIM[0], lift(outline), side * FAR_RIM[1] + n, 0.12, 1.0)]
            rim = [fr.p(q[0], q[1], h) for h in (d0, rings[0][1]) for q, h in zip(rings[0][0], np.broadcast_to(h, (m,)))]
            self.hidden += range(len(self.faces), len(self.faces) + 2 * m)
            self.put(slot, rim, [fr.n] * (2 * m), [(0, 0)] * (2 * m),
                     [t for i in range(m) for t in ((i, (i + 1) % m, m + (i + 1) % m), (i, m + (i + 1) % m, m + i))], tone, 0.0, 0.62 * shade)
        elif full:
            rings = [(outline, np.full(m, d0), side * 1.0 + fr.n * 0.15, 0.0, 0.62),
                     (outline, lift(outline) - bevel, side * 0.72 + n * 0.62, wear, 0.92),
                     (inner, lift(inner), side * 0.20 + n, 0.12, 1.0)]
        else:
            rings = [(outline, np.full(m, d0), side + fr.n * 0.3, 0.0, 0.66), (inner, lift(inner), side * 0.18 + n, 0.12, 1.0)]
        shift = r.uniform(0, 4, 2)
        co, no, uv, g, b, faces = [], [], [], [], [], []
        for k, (pts, dd, nn, wr, sh) in enumerate(rings):
            for q, h, nv, aw in zip(pts, dd, nn, away):
                co.append(fr.p(q[0], q[1], h))
                no.append(nv)
                spread = q + aw * (max(len(rings), 2) - 1 - k) * 3.0
                uv.append(spread / 100 + shift)
                g.append(wr)
                b.append(sh)
        for k in range(len(rings) - 1):
            for i in range(m):
                a0, a1, b0, b1 = k * m + i, k * m + (i + 1) % m, (k + 1) * m + i, (k + 1) * m + (i + 1) % m
                faces += [(a0, a1, b1), (a0, b1, b0)]
        base = (len(rings) - 1) * m
        faces += [(base, base + i, base + i + 1) for i in range(1, m - 1)]
        self.put(slot, co, no, uv, faces, tone, g, np.array(b) * shade)

    def cobble(self, slot, center, size, axes=None, bump=0.10, rings=6, arc=7, tone=None, shade=1.0, wear=0.55, open_bottom=True, until=2,
               power=0.42, blunt=0.32):
        """Canto rodado: caja muy redondeada a lo largo de su primer eje, con abolladuras. Sin la cara de abajo si va hundida."""
        r = self.seed(until)
        if r is None:
            return
        tone = r.rand() if tone is None else tone
        ax = np.eye(3) if axes is None else unit(np.array(axes, float))
        half = np.array(size, float) / 2
        if self.lod and self.fine:                             # se reconoce la misma piedra
            rings, arc = (max(4, rings - 2), max(6, arc - 2)) if self.lod == 1 else (4, 5)
        elif self.lod:
            rings, arc = (3, 5) if self.lod == 1 else (2, 4)
        span = math.radians(196) if open_bottom else 2 * math.pi * (1 - 1 / arc)
        th0 = math.radians(-8) if open_bottom else 0.0
        phase = r.uniform(0, 6.28, 4)
        sup = lambda v: math.copysign(abs(v) ** power, v)
        pts, uv = [], []
        for i in range(rings):
            t = -1 + 2 * i / (rings - 1)
            t = math.copysign(abs(t) ** 0.72, t)
            taper = (1 - blunt * abs(t) ** 3.2) if rings > 2 else 0.92
            for j in range(arc):
                a = th0 + span * j / (arc - 1)
                q = np.array([t, sup(math.cos(a)) * taper, sup(math.sin(a)) * taper])
                k = 1 + bump * (math.sin(2.1 * q[0] + 1.7 * q[1] + phase[0]) + 0.6 * math.sin(3.3 * q[1] - 2.4 * q[2] + phase[1])) * 0.6
                q = q * half * (1 + bump * 0.5 * math.sin(2.6 * t + phase[2]), k, k)
                pts.append(np.array(center, float) + q @ ax)
                uv.append((q[0] / 100, span * j / arc * float(half[1:].mean()) / 100))
        faces = []
        for i in range(rings - 1):
            for j in range(arc - 1 if open_bottom else arc):
                j1 = (j + 1) % arc
                a0, a1, b0, b1 = i * arc + j, i * arc + j1, (i + 1) * arc + j, (i + 1) * arc + j1
                faces += [(a0, a1, b1), (a0, b1, b0)]
        last = (rings - 1) * arc
        faces += [(0, j + 1, j) for j in range(1, arc - 1)] + [(last, last + j, last + j + 1) for j in range(1, arc - 1)]
        pts = np.array(pts)
        normals = np.zeros_like(pts)
        mid = np.array(center, float)
        for f in faces:
            n = np.cross(pts[f[1]] - pts[f[0]], pts[f[2]] - pts[f[0]])
            n = n if np.dot(n, pts[list(f)].mean(axis=0) - mid) > 0 else -n
            normals[list(f)] += n
        normals = unit(normals)
        edge = np.clip(1.0 - np.abs(normals @ ax.T).max(axis=1), 0, 0.4) / 0.4
        self.put(slot, pts, normals, np.array(uv) + r.uniform(0, 4, 2), faces, tone, wear * edge, shade)

    # --- Revolución, tubos y telas ------------------------------------------------------------------------------

    def lathe(self, slot, profile, sides, base, axis=Z, crease=50.0, tone=None, shade=1.0, wear=0.0, squash=None, until=2,
              grain=False, phase=0.0, reduce=True, facet=False):
        """Cuerpo de revolución: perfil (radio, altura) de abajo arriba. Los quiebros mayores que `crease` quedan vivos.

        `facet` da caras planas alrededor (farol y pilares de pocas caras).
        """
        r = self.seed(until)
        if r is None:
            return
        tone = r.rand() if tone is None else tone
        if self.lod > self.fine and reduce:
            sides = max(4, int(round(sides * (0.55 if self.lod == 1 else 0.4))))
        axis = unit(np.array(axis, float))
        e1, e2 = nat.tangents(axis)
        if squash is not None:
            e1, e2 = e1 * squash[0], e2 * squash[1]
        prof = np.array(profile, float)
        d = np.diff(prof, axis=0)
        seg_n = unit(np.column_stack([d[:, 1], -d[:, 0]]))
        shift = r.uniform(0, 4, 2)
        length = np.concatenate([[0], np.cumsum(np.linalg.norm(d, axis=1))])
        worn = np.broadcast_to(np.asarray(wear, float), (len(prof),))
        for i in range(len(d)):
            n0 = n1 = seg_n[i]
            if i and np.dot(seg_n[i], seg_n[i - 1]) > math.cos(math.radians(crease)):
                n0 = unit(seg_n[i] + seg_n[i - 1])
            if i < len(d) - 1 and np.dot(seg_n[i], seg_n[i + 1]) > math.cos(math.radians(crease)):
                n1 = unit(seg_n[i] + seg_n[i + 1])
            if facet:
                for j in range(sides):
                    a, b = (2 * math.pi * (j + t) / sides + phase for t in (0, 1))
                    ra, rb = (e1 * math.cos(t) + e2 * math.sin(t) for t in (a, b))
                    mid = unit(ra + rb)
                    pts = [ra * prof[i, 0] + axis * prof[i, 1], rb * prof[i, 0] + axis * prof[i, 1],
                           rb * prof[i + 1, 0] + axis * prof[i + 1, 1],
                           ra * prof[i + 1, 0] + axis * prof[i + 1, 1]]
                    side = np.cross(axis, mid)
                    uv = [((np.dot(q, side)) / 100 + shift[0], (length[i] if m < 2 else length[i + 1]) / 100 + shift[1]) for m,
                          q in enumerate(pts)]
                    tris = [t for t, r in (((0, 1, 2), prof[i, 0]), ((0, 2, 3), prof[i + 1, 0])) if r > 1e-3]
                    self.put(slot, np.array(base, float) + np.array(pts), [mid * seg_n[i][0] + axis * seg_n[i][1]] * 4, uv, tris, tone,
                             [worn[i], worn[i], worn[i + 1], worn[i + 1]], shade)
                continue
            co, no, uv, g = [], [], [], []
            girth = 2 * math.pi * max(prof[i, 0], prof[i + 1, 0], 0.5) / 100
            for (rad, h), nn, ln, wr in ((prof[i], n0, length[i], worn[i]), (prof[i + 1], n1, length[i + 1], worn[i + 1])):
                for j in range(sides + 1):
                    a = 2 * math.pi * (j % sides) / sides + phase
                    ray = e1 * math.cos(a) + e2 * math.sin(a)
                    co.append(np.array(base, float) + ray * rad + axis * h)
                    no.append(unit(ray) * nn[0] + axis * nn[1])
                    uv.append((ln / 100 + shift[0], girth * j / sides + shift[1]) if grain else (girth * j / sides + shift[0],
                                                                                                 ln / 100 + shift[1]))
                    g.append(wr)
            faces = []
            for j in range(sides):
                a0, a1, b0, b1 = j, j + 1, sides + 1 + j, sides + 2 + j
                if prof[i, 0] > 1e-3:
                    faces.append((a0, a1, b1) if prof[i + 1, 0] > 1e-3 else (a0, a1, b0))
                if prof[i + 1, 0] > 1e-3:
                    faces.append((a0, b1, b0))
            self.put(slot, co, no, uv, faces, tone, g, shade)

    def tube(self, slot, path, radii, sides=6, tone=None, shade=1.0, wear=0.0, until=2, caps=True, ring=False):
        """Tubo liso a lo largo de una curva; `ring` lo cierra en anillo."""
        r = self.seed(until)
        if r is None:
            return
        tone = r.rand() if tone is None else tone
        path = np.array(path, float)
        radii = np.broadcast_to(np.asarray(radii, float), (len(path),))
        if self.lod:
            step = 2 if len(path) > 4 else 1
            keep = list(range(0, len(path), step))
            if not ring and keep[-1] != len(path) - 1:
                keep.append(len(path) - 1)
            path, radii, sides = path[keep], radii[keep], max(3, sides - 2 * self.lod)
        n = len(path)
        rows = n + (1 if ring else 0)
        co, no, uv, faces = [], [], [], []
        plane = unit(np.cross(path[1] - path[0], path[2] - path[0])) if ring else None
        side = np.array([0.31, 0.52, 0.80])
        dist = 0.0
        for i in range(rows):
            k = i % n
            e = unit(path[(k + 1) % n] - path[k - 1]) if ring else unit(path[min(k + 1, n - 1)] - path[max(k - 1, 0)])
            if i:
                dist += float(np.linalg.norm(path[k] - path[i - 1]))
            side = plane if ring else unit(side - e * np.dot(side, e))
            other = np.cross(e, side)
            for j in range(sides + 1):
                a = 2 * math.pi * (j % sides) / sides
                ray = side * math.cos(a) + other * math.sin(a)
                co.append(path[k] + ray * radii[k])
                no.append(ray)
                uv.append((dist / 100, 2 * math.pi * float(radii.max()) * j / sides / 100))
        for i in range(rows - 1):
            for j in range(sides):
                a0, b0 = i * (sides + 1) + j, (i + 1) * (sides + 1) + j
                faces += [(a0, a0 + 1, b0 + 1), (a0, b0 + 1, b0)]
        self.put(slot, co, no, uv, faces, tone, wear, shade)
        if caps and not ring:
            for i, sign in ((0, -1), (n - 1, 1)):
                e = unit(path[min(i + 1, n - 1)] - path[max(i - 1, 0)]) * sign
                pts = co[i * (sides + 1): i * (sides + 1) + sides]
                self.put(slot, pts, [e] * sides, [(q[0] / 100, q[1] / 100) for q in pts], [(0, j, j + 1) for j in range(1, sides - 1)],
                         tone, 0.0, shade)

    def sheet(self, slot, grid, hint, tones=0.5, shade=1.0, thick=0.0, until=2, wear=0.0):
        """Superficie a partir de una rejilla de puntos [i][j]; con `thick`, lleva también la cara de atrás. `hint` = lado visible."""
        r = self.seed(until)
        if r is None:
            return
        grid = np.array(grid, float)
        ni, nj = grid.shape[:2]
        nn = unit(np.cross(np.gradient(grid, axis=0), np.gradient(grid, axis=1)))
        nn = np.where((nn * np.array(hint, float)).sum(axis=-1, keepdims=True) < 0, -nn, nn)
        us = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(grid[:, nj // 2], axis=0), axis=1))]) / 100
        vs = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(grid[ni // 2], axis=0), axis=1))]) / 100
        uv = np.stack(np.meshgrid(us, vs, indexing="ij"), axis=-1).reshape(-1, 2)
        faces = []
        for i in range(ni - 1):
            for j in range(nj - 1):
                a, b = i * nj + j, (i + 1) * nj + j
                faces += [(a, b, b + 1), (a, b + 1, a + 1)] if (i + j) % 2 else [(a, b, a + 1), (b, b + 1, a + 1)]
        tone = np.broadcast_to(np.asarray(tones, float), (ni, nj)).ravel()
        sh = np.broadcast_to(np.asarray(shade, float), (ni, nj)).ravel()
        self.put(slot, grid.reshape(-1, 3), nn.reshape(-1, 3), uv, faces, tone, wear, sh)
        if thick:
            self.put(slot, (grid - nn * thick).reshape(-1, 3), -nn.reshape(-1, 3), uv, faces, tone, wear, sh)

    # --- Tejas --------------------------------------------------------------------------------------------------

    def tile(self, p, across, down, w, length, thick=5.0, tone=None, shade=1.0, until=1, lift=(0.0, 6.5)):
        """Teja de cola redonda: `p` es el centro de su borde de arriba; se apoya en la hilada de abajo.

        Los costados no llevan cara: los tapan la teja vecina y, en los hastiales, el tapajuntas.
        """
        r = self.seed(until)
        if r is None:
            return
        tone = r.rand() if tone is None else tone
        across, down = unit(across), unit(down)
        n = np.cross(across, down)
        n = n if n[2] > 0 else -n
        turn = r.normal() * 0.022
        across, down = unit(across + down * turn), unit(down - across * turn)
        length = length + r.uniform(-2.2, 2.2)
        rise = lift[1] + r.uniform(-0.8, 1.5)
        roll = r.normal() * 0.012
        at = lambda x, y, z=0.0: p + across * x + down * y + n * (lift[0] + (rise - lift[0]) * y / length + x * roll + z)
        shift = r.uniform(0, 4, 2)
        uv = lambda pts: [((x + 50) / 100 + shift[0], y / 100 + shift[1]) for x, y in pts]
        h = w / 2
        if self.lod:
            top = [(-h, 0), (h, 0), (h, length), (-h, length)]
            self.put("Roof", [at(*q) for q in top], [n - across * 0.18, n + across * 0.18, n + across * 0.18, n - across * 0.18], uv(top),
                     [(0, 1, 2), (0, 2, 3)], tone, 0.0, shade)
            lip = [at(-h, length), at(h, length), at(h, length - 0.5, -thick), at(-h, length - 0.5, -thick)]
            self.put("Roof", lip, [down + n * 0.35] * 4, uv([(-h, length), (h, length), (h, length + thick), (-h, length + thick)]),
                     [(0, 1, 2), (0, 2, 3)], tone, 0.35, shade * 0.85)
            return
        top = [(-h, 0), (h, 0), (h, 0.80 * length), (0.27 * w, length), (-0.27 * w, length), (-h, 0.80 * length)]
        crown = [0, 0, 0, 0.9, 0.9, 0]
        bend = [-0.26, 0.26, 0.26, 0.12, -0.12, -0.26]
        dip = [0, 0, 0.06, 0.14, 0.14, 0.06]
        self.put("Roof", [at(x, y, z) for (x, y), z in zip(top, crown)], [n + across * b + down * d for b, d in zip(bend, dip)], uv(top),
                 [(0, 1, 2), (0, 2, 5), (2, 3, 4), (2, 4, 5)], tone, 0.0, shade)
        nose = top[2:]
        turn_n = [across * 0.9 + down * 0.5, across * 0.35 + down, -across * 0.35 + down, -across * 0.9 + down * 0.5]
        co = [at(x, y, z) for (x, y), z in zip(nose, crown[2:])] + [at(x * 0.98, y - 0.8, z - thick) for (x, y),
                                                                    z in zip(nose, crown[2:])]
        self.put("Roof", co, [v + n * 0.45 for v in turn_n] + [v - n * 0.05 for v in turn_n],
                 uv(nose) + uv([(x, y + thick) for x, y in nose]),
                 [f for i in range(3) for f in ((i, i + 1, i + 5), (i, i + 5, i + 4))], tone, [0.9] * 4 + [0.0] * 4,
                 np.array([1.0] * 4 + [0.7] * 4) * shade)

    # --- Hojas y flores -----------------------------------------------------------------------------------------

    def leaf(self, base, along, face, length, width, tone, wind=(0.0, 0.2), shade=1.0, droop=0.25, tree_contract=False):
        """Hoja de cuatro triángulos con nervio hundido (dos caras en el material). Va dentro de la pieza en curso."""
        along = unit(along)
        face = unit(face - along * np.dot(face, along))
        across = np.cross(face, along)
        shape = [(0, 0), (0.5, 0.42), (0, 1.0), (-0.5, 0.42)] if self.lod else [(0, 0), (0.44, 0.30), (0.34, 0.66), (0, 1.0),
                                                                                (-0.34, 0.66), (-0.44, 0.30)]
        tris = [(0, 1, 2), (0, 2, 3)] if self.lod else [(0, 1, 5), (1, 2, 5), (2, 4, 5), (2, 3, 4)]
        co = [base + across * x * width + along * y * length - face * y * y * length * droop + face * abs(x) * width * 0.25 for x,
              y in shape]
        w = [wind[0] + (wind[1] - wind[0]) * y for _x, y in shape]
        t = [tone] * len(shape)
        r, g = (w, t) if tree_contract else (t, w)
        self.put("Leaves", co, [face + across * x * 0.5 for x, _y in shape], [(x + 0.5, y) for x, y in shape], tris, r, g,
                 [shade * (0.82 + 0.18 * y) for _x, y in shape])

    def bloom(self, center, face, radius, petals=5, tone=0.5, wind=0.3, cup=0.25, spin=0.0, core=True, shade=1.0, plump=0.62,
              round_tip=False):
        """Flor abierta: pétalos de dos o tres triángulos y botón central (tono R = 1)."""
        face = unit(face)
        e1, e2 = nat.tangents(face)
        for i in range(petals):
            a = spin + 2 * math.pi * i / petals
            ray, side = e1 * math.cos(a) + e2 * math.sin(a), e2 * math.cos(a) - e1 * math.sin(a)
            w = radius * plump
            if round_tip and not self.lod:                     # pétalo de punta redonda (tres triángulos)
                co = [center + ray * radius * 0.10, center + ray * radius * 0.68 + side * w + face * radius * cup * 0.6,
                      center + ray * radius + side * w * 0.52 + face * radius * cup,
                      center + ray * radius - side * w * 0.52 + face * radius * cup,
                      center + ray * radius * 0.68 - side * w + face * radius * cup * 0.6]
                self.put("Petals", co, [face, face + side * 0.35, face + ray * 0.3, face + ray * 0.3, face - side * 0.35],
                         [(0.5, 0), (1, 0.7), (0.75, 1), (0.25, 1), (0, 0.7)],
                         [(0, 1, 2), (0, 2, 3), (0, 3, 4)], tone, wind, np.array([0.66, 1, 1, 1, 1]) * shade)
                continue
            co = [center, center + ray * radius * 0.62 + side * w + face * radius * cup * 0.6,
                  center + ray * radius + face * radius * cup,
                  center + ray * radius * 0.62 - side * w + face * radius * cup * 0.6]
            self.put("Petals", co, [face, face + side * 0.25, face + ray * 0.3, face - side * 0.25],
                     [(0.5, 0), (1, 0.6), (0.5, 1), (0, 0.6)],
                     [(0, 1, 2), (0, 2, 3)], tone, wind, np.array([0.78, 1, 1, 1]) * shade)
        if core:
            ring = [center + (e1 * math.cos(a) + e2 * math.sin(a)) * radius * 0.30 + face * radius * 0.10 for a in np.linspace(0,
                                                                                                                               2 * math.pi, 5)[:4]]
            self.put("Petals", ring + [center + face * radius * 0.34], [unit(p - center) + face * 0.5 for p in ring] + [face],
                     [(0, 0), (1, 0), (1, 1), (0, 1), (0.5, 0.5)],
                     [(i, (i + 1) % 4, 4) for i in range(4)], 1.0, wind, shade)

    # --- Acabado ------------------------------------------------------------------------------------------------

    def warp(self, amount, scale=170.0):
        """Ondulación muy suave de toda la pieza: ninguna línea queda a escuadra."""
        p = np.array(self.co)
        q = p / scale
        d = np.column_stack([np.sin(q[:, 1] * 1.3 + q[:, 2] * 1.1 + 0.4), np.sin(q[:, 0] * 1.1 - q[:, 2] * 0.9 + 1.9),
                             0.8 * np.sin(q[:, 0] * 1.4 + q[:, 1] * 0.8 + 3.1)])
        self.co = list(p + d * amount * smooth(0.0, 60.0, p[:, 2])[:, None])

    def bake(self, reach=80.0, rays=26, power=1.15, ground=True, only=None, extra=None):
        """Oclusión en B: rayos de cada vértice contra la propia malla (y `extra`, otra malla que la rodea)."""
        co, faces = [tuple(p) for p in self.co], list(self.faces)
        if extra is not None:
            base = len(co)
            co += [tuple(p) for p in extra.co]
            faces += [tuple(base + i for i in f) for f in extra.faces]
        tree = BVHTree.FromPolygons(co, faces)
        golden = math.pi * (3 - math.sqrt(5))
        hemi = np.array([(math.sqrt((i + 0.5) / rays) * math.cos(i * golden), math.sqrt((i + 0.5) / rays) * math.sin(i * golden),
                          math.sqrt(1 - (i + 0.5) / rays)) for i in range(rays)])
        slot_of = np.zeros(len(self.co), int)
        for f, m in zip(self.faces, self.mat):
            slot_of[list(f)] = m
        cache = {}
        for i, (p, n) in enumerate(zip(self.co, self.no)):
            slot = CANON[slot_of[i]]
            c = self.col[i]
            if slot == "Glow":
                self.col[i] = np.array([c[0], c[1], 1.0])
                continue
            if only is not None and slot not in only:
                continue
            key = (*np.round(p, 1), *np.round(n, 1))
            if key not in cache:
                u, v = nat.tangents(n)
                start = np.asarray(p) + n * 1.0
                lost, inside = 0.0, 0
                for d in hemi @ np.array([u, v, n]):
                    _loc, hn, _idx, dist = tree.ray_cast(Vector(start), Vector(d), reach)
                    if dist is not None and np.dot(np.array(hn), d) > 0 and slot not in FOLIAGE:
                        inside += 1
                        continue
                    if ground and d[2] < -1e-3 and start[2] > 0:
                        g = start[2] / -d[2]
                        dist = min(dist, g) if dist is not None else (g if g < reach else None)
                    if dist is not None:
                        lost += max(0.0, 1 - dist / reach) ** 0.8
                cache[key] = 0.80 if inside > rays * 0.4 else (1 - lost / rays) ** power
            self.col[i] = np.array([c[0], c[1], np.clip(c[2] * (0.45 + 0.60 * cache[key]), 0.45, 1.0)])

    def loose(self, support=None, near=1.2):
        """Piezas que no tocan a ninguna otra ni al suelo (o a `support`): no debe haber ninguna."""
        whole = getattr(self, "whole", self)                   # antes de quitar las caras tapadas
        co = [tuple(p) for p in whole.co]
        faces, owner = list(whole.faces), list(whole.part_of)
        rest = max(owner) + 1
        if support is not None:
            base = len(co)
            co += [tuple(p) for p in support.co]
            faces += [tuple(base + i for i in f) for f in support.faces]
            owner += [rest] * len(support.faces)
        root = list(range(rest + 1))

        def find(i):
            while root[i] != i:
                root[i] = root[root[i]]
                i = root[i]
            return i

        tree = BVHTree.FromPolygons(co, faces)
        for a, b in tree.overlap(tree):
            if owner[a] != owner[b]:
                root[find(owner[a])] = find(owner[b])
        parts = {}
        for f, o in zip(faces, owner):
            parts.setdefault(o, set()).update(f)
        if support is None:
            for o, idx in parts.items():
                if min(co[i][2] for i in idx) <= 1.0:
                    root[find(o)] = find(rest)
        for o, idx in parts.items():                           # las que se apoyan sin cortarse
            if find(o) == find(rest):
                continue
            for i in idx:
                for _l, _n, k, _d in tree.find_nearest_range(Vector(co[i]), near):
                    root[find(o)] = find(owner[k])
        return [o for o in parts if o < rest and find(o) != find(rest)]
