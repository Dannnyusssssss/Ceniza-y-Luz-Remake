"""Piezas de cristal tallado del Guardián: hojas con nervio, agujas biseladas, tubos facetados y aros.

Todo se construye ya en el espacio de exportación (cm, +X adelante, +Y su izquierda, +Z arriba). `Stock` guarda, además de la
malla, lo que necesita la pintura: a qué pieza pertenece cada cara, por dónde va dentro de ella (`param` = largo y ancho) y su
patrón plano en centímetros (`chart`), que sirve para la UV y para repartir las facetas pintadas.

- `leaf`: hoja o placa. Sigue una curva, con anchura propia a cada lado, muescas en el filo, nervio, bisel, grosor y dorso.
- `needle`: cristal alargado con aristas biseladas y punta tallada.
- `strand`: tubo facetado que sigue una curva (tronco, cola).
- `hoop`: aro de sección facetada (engastes).
- `gem`: piedra redonda tallada en triángulos.
"""

import math

import bpy
import numpy as np

Z = np.array([0.0, 0.0, 1.0])


def unit(v):
    v = np.asarray(v, float)
    n = np.linalg.norm(v, axis=-1, keepdims=True)
    return v / np.maximum(n, 1e-9)


def catmull(points, ts):
    """Curva que pasa por los puntos, repartidos por su distancia; `ts` de 0 a 1."""
    p = np.asarray(points, float)
    if len(p) == 2:
        return p[0] + (p[1] - p[0]) * np.asarray(ts, float)[:, None]
    d = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))])
    d /= d[-1]
    slope = np.empty_like(p)
    slope[1:-1] = (p[2:] - p[:-2]) / (d[2:] - d[:-2])[:, None]
    slope[0] = 2 * (p[1] - p[0]) / (d[1] - d[0]) - slope[1]
    slope[-1] = 2 * (p[-1] - p[-2]) / (d[-1] - d[-2]) - slope[-2]
    ts = np.asarray(ts, float)
    i = np.clip(np.searchsorted(d, ts, side="right") - 1, 0, len(p) - 2)
    h = (d[i + 1] - d[i])[:, None]
    u = ((ts - d[i])[:, None]) / h
    return ((2 * u**3 - 3 * u**2 + 1) * p[i] + (u**3 - 2 * u**2 + u) * h * slope[i] + (-2 * u**3 + 3 * u**2) * p[i + 1]
            + (u**3 - u**2) * h * slope[i + 1])


def profile(spec, s):
    """Número, o tabla [(s, valor)]: interpola con suavidad en los tramos."""
    if np.isscalar(spec):
        return np.full(np.shape(s), float(spec))
    a = np.asarray(spec, float)
    return np.interp(s, a[:, 0], a[:, 1])


class Stock:
    def __init__(self):
        self.co, self.param, self.weights = [], [], []         # por vértice
        self.faces, self.part, self.side = [], [], []          # por cara: vértices, pieza, 0 cara, 1 dorso, 2 canto
        self.chart = []                                        # por cara: tres puntos (cm) de su patrón
        self.parts = []                                        # por pieza: lo que lee la pintura

    # --- Base ------------------------------------------------------------------------------------------------------

    def begin(self, kind, bone, slot="Body", **info):
        self.parts.append({"kind": kind, "bone": bone, "slot": slot, "first": len(self.co), "seed": len(self.parts), **info})
        return len(self.parts) - 1

    def grid(self, co, param, chart, side, closed=False, flip=False, lean=0):
        """Rejilla [i][j] de puntos; `lean` = hacia dónde van las diagonales (0: en espiga respecto a la mitad)."""
        pid = len(self.parts) - 1
        ni, nj = co.shape[:2]
        base = len(self.co)
        self.co += list(co.reshape(-1, 3))
        self.param += list(np.asarray(param, float).reshape(-1, 2))
        bone = self.parts[pid]["bone"]
        for q, w in zip(co.reshape(-1, 3), np.asarray(param, float).reshape(-1, 2)):
            self.weights.append(bone(q, w[0]) if callable(bone) else {bone: 1.0})
        for i in range(ni - 1):
            for j in range(nj - 1):
                a, b, c_, d = (i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)
                first = (j < (nj - 1) / 2) if lean == 0 else lean > 0
                for tri in (((a, b, c_), (a, c_, d)) if first else ((a, b, d), (b, c_, d))):
                    self.tri([base + p * nj + q for p, q in tri], [chart[p][q] for p, q in tri], side, flip)
        return base

    def tri(self, idx, chart, side, flip=False):
        p = [self.co[i] for i in idx]
        if np.linalg.norm(np.cross(p[1] - p[0], p[2] - p[0])) < 0.05:
            return
        if flip:
            idx, chart = idx[::-1], chart[::-1]
        self.faces.append(tuple(idx))
        self.chart.append([tuple(map(float, q)) for q in chart])
        self.part.append(len(self.parts) - 1)
        self.side.append(side)

    # --- Hoja --------------------------------------------------------------------------------------------------------

    def leaf(self, spine, up, width, thick, kind="plate", bone="chest", slot="Body", seed=0, rows=10, notches=0, depth=0.16, ridge=0.0, wrap=None, edge=0.8, chevron=0.10,
             facet=0.55, back=0.35, cols=(0.10, 0.52, 0.90), cut=None, bend=0.0, hollow=False, **info):
        """Hoja a lo largo de `spine` (de la base a la punta). `up` = hacia dónde mira su cara (un vector o uno por punto de la curva).

        `width` = semianchura: tabla (s, los dos lados) o (izquierda, derecha). `wrap` = radio con el que se curva a lo ancho (abraza un cuerpo).
        `cut` = (desde(t), hasta(t)): solo ese trozo del largo, para partirla. `bend` tuerce la sección a lo largo (grados).
        `hollow` = sin dorso: va pegada a otra pieza y nadie lo ve.
        """
        r = np.random.RandomState(1000 + seed)
        self.begin(kind, bone, slot, shape="leaf", **info)
        both = width if isinstance(width, tuple) else (width, width)
        marks = [np.sort(r.uniform(0.16, 0.84, notches)) if notches else np.array([]) for _ in both]
        for m in marks:                                        # muescas repartidas, no amontonadas
            if len(m):
                m[:] = np.linspace(0.18, 0.86, notches) + r.uniform(-0.06, 0.06, notches)
        s = np.linspace(0, 1, rows + 1)
        for m in marks:
            for q in m:
                s = np.concatenate([s[np.abs(s - q) > 0.45 / rows], [q - 0.008, q + 0.008]])
        s = np.sort(s)
        s[0], s[-1] = 0.0, 1.0

        def barbed(k):
            """Sierra: el filo se abre hacia la punta y se corta de golpe en cada muesca."""
            m = marks[k]
            w = profile(both[k], s)
            if not len(m):
                return w
            knots = np.concatenate([[-0.02], m, [1.02]])
            at = np.clip(np.searchsorted(knots, s, side="right") - 1, 0, len(knots) - 2)
            t = (s - knots[at]) / (knots[at + 1] - knots[at])
            dive = depth * (0.6 + 0.8 * r.rand(len(knots)))[at]
            return w * (1 - dive * (1 - t) * (at > 0))

        half = {-1: barbed(0), 1: barbed(1)}
        ts = [q for q in cols]
        tl = np.array([-1.0] + [-q for q in ts[::-1]] + [0.0] + ts + [1.0])
        n, m = len(s), len(tl)
        S = np.repeat(s[:, None], m, axis=1)
        inner = (np.abs(tl) < 0.95) & (np.abs(tl) > 1e-6)
        body = np.sin(np.pi * np.clip(s, 0, 1))[:, None]
        S = S + chevron * (np.abs(tl)[None, :] - 0.4) * body       # filas en V, como las nervaduras de una hoja
        S[0], S[-1] = 0.0, 1.0
        S[1:-1] += r.uniform(-0.32, 0.32, (n - 2, m)) / n * inner[None, :]
        if cut is not None:
            lo, hi = np.array([cut[0](t) for t in tl]), np.array([cut[1](t) for t in tl])
            S = lo + (hi - lo) * S
        S = np.clip(S, 0, 1)
        pts = catmull(spine, S.ravel()).reshape(n, m, 3)
        eps = 1e-3
        tang = unit(catmull(spine, np.clip(S.ravel() + eps, 0, 1)) - catmull(spine, np.clip(S.ravel() - eps, 0, 1))).reshape(n, m, 3)
        up = np.asarray(up, float)
        if up.ndim == 1:
            u0 = np.broadcast_to(up, (n, m, 3))
        else:
            knots = np.linspace(0, 1, len(up))
            u0 = np.stack([np.interp(S, knots, up[:, a]) for a in range(3)], axis=-1)
        u0 = unit(u0 - tang * (u0 * tang).sum(-1, keepdims=True))
        side = np.cross(u0, tang)                              # +t = a la izquierda de quien mira la hoja desde fuera con la punta arriba
        if bend:
            a = np.radians(bend) * (S - 0.5)
            u0, side = u0 * np.cos(a)[..., None] + side * np.sin(a)[..., None], side * np.cos(a)[..., None] - u0 * np.sin(a)[..., None]
        if cut is None:
            w = np.where(tl[None, :] < 0, half[-1][:, None], half[1][:, None])
        else:
            w = np.where(tl[None, :] < 0, np.interp(S, s, half[-1]), np.interp(S, s, half[1]))
        x = tl[None, :] * w
        th = profile(thick, S) * np.minimum(1.0, np.maximum(w, 0.0) / np.maximum(1e-6, 0.25 * np.max(w)) + 0.05)
        rise = np.interp(np.abs(tl), [0, ts[0], ts[-2] if len(ts) > 1 else ts[0], ts[-1], 1.0], [1.0, 0.95, 0.74, 0.44, 0.0])
        h = th * rise[None, :]
        h[1:-1] += th[1:-1] * facet * r.uniform(-0.20, 0.20, (n - 2, m)) * inner[None, :]
        nerve = profile(ridge, S) * np.where(np.abs(tl) < 1e-6, 1.0, 0.0)
        h = h + nerve
        if wrap is None:
            lateral, drop, tilt = x, np.zeros_like(x), np.zeros_like(x)
        else:
            R = profile(wrap, S)
            tilt = np.clip(x / R, -2.6, 2.6)
            lateral, drop = R * np.sin(tilt), R * (1 - np.cos(tilt))
        out = u0 * np.cos(tilt)[..., None] + side * np.sin(tilt)[..., None]
        mid = pts + side * lateral[..., None] - u0 * drop[..., None]
        e = np.minimum(edge, 0.5 * th + 0.15) / 2
        front = mid + out * (h + e)[..., None]
        along = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(catmull(spine, np.linspace(0, 1, 33)), axis=0), axis=1))])
        v = np.interp(S, np.linspace(0, 1, 33), along)
        flat = np.stack([x, v], axis=-1)
        param = np.stack([S, np.broadcast_to(tl, (n, m))], axis=-1)
        self.parts[-1].update(length=float(along[-1]), wide=float(np.max(w)))
        self.grid(front, param, flat, 0)
        pick = [0, 1 + len(ts) - 1, m // 2, m - 1 - len(ts), m - 1] if m > 5 else list(range(m))
        dorso = (mid - out * (profile(back, S) * th * rise[None, :] + e)[..., None])[:, pick]
        flat_b = flat[:, pick] * np.array([-1.0, 1.0])
        if not hollow:
            self.grid(dorso, param[:, pick], flat_b, 1, flip=True)
        for j, sgn in ((0, -1), (m - 1, 1)):                   # canto: sigue el patrón de la cara
            rim = np.stack([front[:, j], dorso[:, pick.index(j)]], axis=1)
            fl = np.stack([flat[:, j], flat[:, j] + np.stack([np.full(n, sgn * 2.2), np.zeros(n)], axis=1)], axis=1)
            self.grid(rim, np.repeat(param[:, j][:, None], 2, axis=1), fl, 2, flip=sgn < 0, lean=1)
        for i, sgn in ((0, -1), (n - 1, 1)):
            if np.max(w[i]) < 0.6:
                continue
            lower = np.stack([np.array([np.interp(tl[j], tl[pick], dorso[i, :, a]) for a in range(3)]) for j in range(m)])
            rim = np.stack([front[i], lower], axis=1)
            fl = np.stack([flat[i], flat[i] + np.array([0.0, sgn * 2.2])], axis=1)
            self.grid(rim, np.repeat(param[i][:, None], 2, axis=1), fl, 2, flip=sgn > 0, lean=1)

    # --- Tubos y agujas -------------------------------------------------------------------------------------------------

    def rings(self, rings, params, closed=True, cap=(True, True), side=0, lean=1, flip=False, weave=1):
        """Anillos [i][j] cerrados sobre sí mismos, con tapas en abanico."""
        rings = np.asarray(rings, float)
        n, m = rings.shape[:2]
        pid = len(self.parts) - 1
        bone = self.parts[pid]["bone"]
        base = len(self.co)
        for i in range(n):
            for j in range(m):
                self.co.append(rings[i, j])
                self.param.append((params[i], j / m))
                self.weights.append(bone(rings[i, j], params[i]) if callable(bone) else {bone: 1.0})
        gap = np.linalg.norm(np.roll(rings, -1, axis=1) - rings, axis=2)
        around = np.concatenate([[0], np.cumsum(gap.max(axis=0))])
        mids = rings.mean(axis=1)
        reach = np.linalg.norm(rings - mids[:, None], axis=2).mean(axis=1)
        step = np.hypot(np.linalg.norm(np.diff(mids, axis=0), axis=1), np.diff(reach))
        v = np.concatenate([[0], np.cumsum(step)])
        self.parts[pid].update(length=float(v[-1]), wide=float(around[-1]) / 2)
        for i in range(n - 1):
            for j in range(m):
                k = (j + 1) % m
                a, b, c_, d = (i, j), (i + 1, j), (i + 1, k), (i, k)
                uv = {a: (around[j], v[i]), b: (around[j], v[i + 1]), c_: (around[j + 1], v[i + 1]), d: (around[j + 1], v[i])}
                zig = lean if lean else (1 if (i + j * weave) % 2 else -1)
                for t in (((a, b, c_), (a, c_, d)) if zig > 0 else ((a, b, d), (b, c_, d))):
                    self.tri([base + p * m + q for p, q in t], [uv[q] for q in t], side, not flip)
        for i, want, f in ((0, cap[0], True), (n - 1, cap[1], False)):
            if not want or reach[i] < 0.3:
                continue
            self.co.append(mids[i])
            self.param.append((params[i], 0.5))
            self.weights.append(bone(mids[i], params[i]) if callable(bone) else {bone: 1.0})
            hub = len(self.co) - 1
            ang = np.linspace(0, 2 * math.pi, m, endpoint=False)
            shift = (around[-1] * 0.5, v[i] + (-1 if i == 0 else 1) * (reach[i] * 1.2 + 1.0))
            ring = [(shift[0] + reach[i] * math.cos(q), shift[1] + reach[i] * math.sin(q)) for q in ang]
            for j in range(m):
                k = (j + 1) % m
                self.tri([hub, base + i * m + j, base + i * m + k], [shift, ring[j], ring[k]], side, f ^ flip)

    def needle(self, a, b, radius, kind="young", bone="chest", slot="Body", seed=0, sides=5, bevel=0.16, squash=1.0, face=None, belly=0.30, root=0.62, shoulder=0.68, tilt=0.35, **info):
        """Cristal de `a` a `b`: nace algo más fino, engorda, y la punta se talla en un plano inclinado. Sus aristas van biseladas."""
        r = np.random.RandomState(5000 + seed)
        a, b = np.asarray(a, float), np.asarray(b, float)
        d = unit(b - a)
        long = float(np.linalg.norm(b - a))
        x = np.asarray(face, float) if face is not None else np.array([0.31, 0.52, 0.80])
        x = unit(x - d * (x @ d))
        y = np.cross(d, x)
        ang, start = [], r.uniform(0, 6.28)
        corner = 2 * math.pi / sides
        spread = np.cumsum(r.uniform(0.72, 1.28, sides))
        for q in spread / spread[-1] * 2 * math.pi:            # caras de anchos distintos
            ang += [start + q - corner * bevel, start + q + corner * bevel] if bevel else [start + q]
        ang = np.array(ang)
        shape = 1 + np.repeat(r.uniform(-0.08, 0.08, sides), 2 if bevel else 1)
        ring = lambda t, k, skew=0.0: a + d * (long * t) + (np.cos(ang)[:, None] * x + np.sin(ang)[:, None] * y * squash) * (radius * k * shape)[:, None] \
            + d * (np.cos(ang - start)[:, None] * skew * radius * k)
        peak = a + d * long + x * r.uniform(-0.2, 0.2) * radius + y * r.uniform(-0.2, 0.2) * radius * squash
        tip = np.repeat(peak[None], len(ang), axis=0) + (np.cos(ang)[:, None] * x + np.sin(ang)[:, None] * y * squash) * radius * 0.05
        self.begin(kind, bone, slot, shape="needle", **info)
        self.rings([ring(0, root), ring(belly, 1.0), ring(shoulder, 0.86, tilt), tip], [0, belly, shoulder, 1.0], cap=(False, False), lean=1)

    def strand(self, spine, radius, kind="under", bone="chest", slot="Body", seed=0, sides=7, rows=8, twist=0.0, rough=0.10, squash=1.0, face=None, bevel=0.0, cap=(True, True),
               lean=0, **info):
        """Tubo de caras planas a lo largo de una curva; `twist` = vueltas de la sección de punta a punta."""
        r = np.random.RandomState(7000 + seed)
        s = np.linspace(0, 1, rows + 1)
        mid = catmull(spine, s)
        tang = unit(catmull(spine, np.clip(s + 1e-3, 0, 1)) - catmull(spine, np.clip(s - 1e-3, 0, 1)))
        x = np.asarray(face, float) if face is not None else np.array([1.0, 0.13, 0.07])
        rad, out = profile(radius, s), []
        wob = 1 + r.uniform(-rough, rough, (rows + 1, sides))
        phase = r.uniform(0, 6.28) if face is None else 0.0
        flat = profile(squash, s)
        for i in range(rows + 1):
            x = unit(x - tang[i] * (x @ tang[i]))
            y = np.cross(tang[i], x)
            ang = []
            for j in range(sides):
                q = phase + 2 * math.pi * (j / sides + twist * s[i])
                ang += [q - bevel, q + bevel] if bevel else [q]
            ang = np.array(ang)
            k = np.repeat(wob[i], 2) if bevel else wob[i]
            out.append(mid[i] + (np.cos(ang)[:, None] * x + np.sin(ang)[:, None] * y * flat[i]) * (rad[i] * k)[:, None])
        self.begin(kind, bone, slot, shape="strand", **info)
        self.rings(out, list(s), cap=cap, lean=lean)

    def hoop(self, center, normal, radius, section, kind="setting", bone="chest", slot="Body", seed=0, count=16, blocks=0, dent=0.0, face=(0, 0, 1), squash=1.0, **info):
        """Aro: `section` = [(fuera, delante)] en sentido antihorario visto con el centro a la izquierda; `blocks` lo reparte en piezas talladas."""
        r = np.random.RandomState(9000 + seed)
        n = unit(np.asarray(normal, float))
        x = np.asarray(face, float)
        x = unit(x - n * (x @ n))
        y = np.cross(n, x)
        sec = np.asarray(section, float)
        angles, sink = [], []
        if blocks:
            for q in range(blocks):
                a0, a1 = 2 * math.pi * q / blocks, 2 * math.pi * (q + 1) / blocks
                g = 0.10 * (a1 - a0)
                angles += [a0, a0 + g, (a0 + a1) / 2, a1 - g]
                sink += [1.0, 0.0, r.uniform(-0.35, 0.0), 0.0]
        else:
            angles, sink = list(np.linspace(0, 2 * math.pi, count, endpoint=False)), [0.0] * count
        rings, params = [], []
        mean = sec.mean(axis=0)
        for a, q in zip(angles + [2 * math.pi], sink + sink[:1]):
            away = x * math.cos(a) + y * math.sin(a) * squash
            pts = mean + (sec - mean) * (1 - dent * q)
            rings.append([np.asarray(center, float) + away * (radius + o) + n * h for o, h in pts])
            params.append(a / (2 * math.pi))
        self.begin(kind, bone, slot, shape="hoop", **info)
        self.rings(rings, params, cap=(False, False), lean=1, flip=True)

    def gem(self, center, radii, kind="core", bone="chest", slot="Glow", seed=0, sides=9, rows=6, axis=(1, 0, 0), **info):
        """Piedra tallada: anillos girados media cara, así todas las facetas son triángulos."""
        ax = unit(np.asarray(axis, float))
        x = unit(np.cross(ax, Z) if abs(ax[2]) < 0.9 else np.cross(ax, (1, 0, 0)))
        y = np.cross(ax, x)
        rr = np.asarray(radii, float) if np.ndim(radii) else np.full(3, float(radii))
        rings, params = [], []
        for i in range(rows + 1):
            t = i / rows
            lat = math.pi * (0.10 + 0.82 * t)
            k, h = math.sin(lat), -math.cos(lat)
            a = 2 * math.pi * (np.arange(sides) + 0.5 * (i % 2)) / sides
            rings.append(np.asarray(center, float) + ax * h * rr[0] + (np.cos(a)[:, None] * x * rr[1] + np.sin(a)[:, None] * y * rr[2]) * k)
            params.append(t)
        self.begin(kind, bone, slot, shape="gem", **info)
        co = np.asarray(rings)
        self.rings(co, params, cap=(True, True), lean=0, weave=0)

    # --- A objeto -------------------------------------------------------------------------------------------------------

    def weld(self):
        """Une los vértices que coinciden dentro de cada pieza (cara, canto y dorso comparten filo) y quita las caras que se cierran."""
        co = np.round(np.array(self.co) * 256) / 256
        owner = np.zeros(len(co))
        firsts = [p["first"] for p in self.parts] + [len(co)]
        for i, (a, b) in enumerate(zip(firsts, firsts[1:])):
            owner[a:b] = i
        _u, first, back = np.unique(np.column_stack([owner, np.round(co * 16)]), axis=0, return_index=True, return_inverse=True)
        faces = back.reshape(-1)[np.array(self.faces)]
        solid = (faces[:, 0] != faces[:, 1]) & (faces[:, 1] != faces[:, 2]) & (faces[:, 2] != faces[:, 0])
        _u, once = np.unique(np.sort(faces, axis=1), axis=0, return_index=True)
        solid &= np.isin(np.arange(len(faces)), once)
        used, at = np.unique(faces[solid], return_inverse=True)
        self.co, self.faces = co[first][used], at.reshape(-1, 3)
        self.param = np.array(self.param)[first][used]
        self.weights = [self.weights[i] for i in first[used]]
        self.part, self.side, self.chart = np.array(self.part)[solid], np.array(self.side)[solid], np.array(self.chart, float)[solid]
        return self

    def shading(self, co, faces, part):
        """Normal por esquina: cada faceta conserva casi toda la suya; las muy finas (biseles y cantos) enlazan a sus vecinas anchas."""
        a, b, c_ = (co[faces[:, i]] for i in range(3))
        cross = np.cross(b - a, c_ - a)
        area = np.linalg.norm(cross, axis=1)
        fn = cross / np.maximum(area, 1e-9)[:, None]
        long = np.max([np.linalg.norm(b - a, axis=1), np.linalg.norm(c_ - b, axis=1), np.linalg.norm(a - c_, axis=1)], axis=0)
        slim = area / np.maximum(long, 1e-6)                   # alto de la faceta sobre su lado largo
        avg = np.zeros_like(co)
        for i in range(3):
            np.add.at(avg, faces[:, i], fn * (area**1.5)[:, None])
        avg = unit(avg)
        soft = np.clip(1.15 - slim / 3.2, 0.12, 0.85)
        no = fn[:, None, :] * (1 - soft)[:, None, None] + avg[faces] * soft[:, None, None]
        bad = (no * fn[:, None, :]).sum(-1) < 0.2
        no[bad] = np.broadcast_to(fn[:, None, :], no.shape)[bad]
        return fn, unit(no)

    def to_object(self, name, slots, density=None, packed=True):
        """Malla con UV empaquetada, normales propias, ranuras y pesos."""
        co, faces, part, side = self.co, self.faces, self.part, self.side
        me = bpy.data.meshes.new(name)
        me.from_pydata([tuple(p) for p in co], [], [tuple(int(i) for i in f) for f in faces])
        for s in slots:
            me.materials.append(bpy.data.materials.get(s) or bpy.data.materials.new(s))
        me.polygons.foreach_set("material_index", [slots.index(self.parts[p]["slot"]) for p in part])
        me.polygons.foreach_set("use_smooth", [True] * len(faces))
        uv = me.uv_layers.new(name="UVMap")
        ch = self.chart.copy()
        k = np.array([(density or {}).get(self.parts[p]["kind"], 1.0) * self.parts[p].get("dense", 1.0) for p in part])
        ch = ch * (k * np.where(side == 1, 0.6, 1.0))[:, None, None]  # el dorso, con menos detalle
        ch[..., 0] += (part * 1000.0 + (side == 1) * 400.0)[:, None]  # cada pieza por su lado, para no confundir recortes
        uv.data.foreach_set("uv", (pack(faces, ch) if packed else ch / 400.0).reshape(-1))
        me.update(calc_edges=True)
        _fn, no = self.shading(co, faces, part)
        me.normals_split_custom_set([tuple(n) for n in no.reshape(-1, 3)])
        obj = bpy.data.objects.new(name, me)
        bpy.context.scene.collection.objects.link(obj)
        names = sorted({b for w in self.weights for b in w})
        groups = {b: obj.vertex_groups.new(name=b) for b in names}
        for i, w in enumerate(self.weights):
            total = sum(w.values())
            for b, q in w.items():
                if q > 1e-3:
                    groups[b].add([i], q / total, "REPLACE")
        me.update()
        return obj


def islands(faces, chart):
    """Número de recorte de cada cara: comparten recorte las que comparten vértice en el mismo punto del patrón."""
    keys = np.column_stack([faces.reshape(-1), np.round(chart.reshape(-1, 2) * 50)])
    _u, node = np.unique(keys, axis=0, return_inverse=True)
    node = node.reshape(-1, 3)
    parent = list(range(int(node.max()) + 1))

    def root(a):
        while parent[a] != a:
            parent[a] = parent[parent[a]]
            a = parent[a]
        return a

    for a, b, c_ in node.tolist():
        ra = root(a)
        parent[root(b)] = ra
        parent[root(c_)] = ra
    top = np.array([root(a) for a in node[:, 0].tolist()])
    return np.unique(top, return_inverse=True)[1].reshape(-1)


def pack(faces, chart, size=1024, pad=2.0):
    """Reparte los recortes en el cuadrado (0 a 1) encajando perfiles, como piezas que caen: los que acaban en punta se anidan.

    `chart` ya viene a la escala relativa que se quiere; se busca la mayor escala común que cabe. Mismo resultado siempre.
    """
    which = islands(faces, chart)
    pts = [chart[which == i].reshape(-1, 3, 2) for i in range(int(which.max()) + 1)]
    turned = []
    for q in pts:                                              # cada recorte, a lo largo de su dirección principal
        flat = q.reshape(-1, 2)
        a, v = np.linalg.eigh(np.cov((flat - flat.mean(axis=0)).T) + np.eye(2) * 1e-9)
        m = np.array([v[:, 0], v[:, 1]])
        if np.linalg.det(m) < 0:
            m[0] *= -1
        turned.append(m)
    base = [q.reshape(-1, 2) @ m.T for q, m in zip(pts, turned)]
    order = sorted(range(len(pts)), key=lambda i: (-round(float(np.ptp(base[i], axis=0).max()), 3), i))
    turns = [np.array(m, float) for m in (((1, 0), (0, 1)), ((-1, 0), (0, -1)), ((0, -1), (1, 0)), ((0, 1), (-1, 0)))]

    def bounds(tri, wide):
        """Perfil inferior y superior por columna."""
        lo, hi = np.full(wide, np.inf), np.full(wide, -np.inf)
        for a, b in ((0, 1), (1, 2), (2, 0)):
            p, q = tri[:, a], tri[:, b]
            for t in np.linspace(0, 1, 9):
                r = p + (q - p) * t
                c_ = np.clip(r[:, 0].astype(int), 0, wide - 1)
                np.minimum.at(lo, c_, r[:, 1])
                np.maximum.at(hi, c_, r[:, 1])
        for c_ in range(wide):                                 # columnas sin muestra: las de al lado
            if not np.isfinite(lo[c_]):
                near = np.flatnonzero(np.isfinite(lo))
                k = near[np.abs(near - c_).argmin()]
                lo[c_], hi[c_] = lo[k], hi[k]
        grow = int(pad)
        padlo = np.pad(lo, grow, constant_values=np.inf)
        padhi = np.pad(hi, grow, constant_values=-np.inf)
        lo = np.min([np.roll(padlo, j) for j in range(-grow, grow + 1)], axis=0) - pad
        hi = np.max([np.roll(padhi, j) for j in range(-grow, grow + 1)], axis=0) + pad
        return lo, hi

    def attempt(scale):
        sky = np.zeros(size)
        spots = {}
        for i in order:
            best = None
            for k, m in enumerate(turns):
                q = base[i] @ m.T * scale
                low = q.min(axis=0)
                q = q - low
                wide = int(np.ceil(q[:, 0].max())) + 1
                full = wide + 2 * int(pad)
                if full > size:
                    continue
                lo, hi = bounds(q.reshape(-1, 3, 2), wide)
                view = np.lib.stride_tricks.sliding_window_view(sky, full)
                y = (view - lo).max(axis=1)
                x = int(np.argmin(y + 0.02 * np.arange(len(y)) / size))
                top = float(y[x] + hi.max())
                waste = float(np.minimum(y[x] + lo - view[x], 40).sum())
                key = (round(top + waste / full * 1.2, 3), k)
                if best is None or key < best[0]:
                    best = (key, x, y[x], lo, hi, m, low, top)
            if best is None or best[7] > size:
                return None
            _k, x, y, _lo, hi, m, low, _t = best
            sky[x:x + len(hi)] = np.maximum(sky[x:x + len(hi)], y + hi)
            spots[i] = (m, low, np.array([x + int(pad), y]))
        return spots

    area = sum(float(np.abs(np.cross(np.append(q[:, 1] - q[:, 0], np.zeros((len(q), 1)), 1), np.append(q[:, 2] - q[:, 0], np.zeros((len(q), 1)), 1))[:, 2]).sum()) / 2 for q in pts)
    hi_s = size / math.sqrt(area)
    lo_s, spots = 0.0, None
    test = hi_s * 0.70
    for _ in range(9):
        got = attempt(test)
        if got:
            lo_s, spots = test, got
        else:
            hi_s = test
        test = (lo_s + hi_s) / 2 if lo_s else test * 0.85
    out = np.empty_like(chart)
    for i, q in enumerate(pts):
        m, low, at = spots[i]
        out[which == i] = ((q.reshape(-1, 2) @ turned[i].T @ m.T * lo_s - low + at) / size).reshape(-1, 3, 2)
    return out
