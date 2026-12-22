"""Pelo de Alba: masas de malla con textura pintada (`alba_hair_paint.py`) que nacen de un remolino en la coronilla.

Cada masa (`Hair.clump`) sigue una curva guía: arriba es una lámina lisa y continua y abajo se abre en puntas curvas de
distinto largo. Flequillo en "U" entre los ojos, mechones laterales que giran hacia la mejilla, oreja
izquierda a la vista, rizos largos sobre el pecho y melena en capas: carmesí por fuera, púrpura y ceniza por dentro.
Usa las cadenas de huesos de siempre (hair_side_*, hair_back_*, hair_top_01).
"""

import math

import bmesh
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

import alba_head as ah
import alba_hair_paint as hp
import cage as cg
import common as c

WHORL = Vector((-0.004, -0.002, 1.6960))
REGION = {"crimson": c.HAIR, "violet": c.PANTS, "ash": c.EYES}
RING_Z = 1.660          # altura del anillo de brillo en la cabeza
LOCK = "hairLock"       # atributo que marca los vértices de los mechones


def on_head(phi, z, off=0.0):
    """Punto a `off` de la cabeza: phi en grados (0 delante, + hacia su izquierda, 180 nuca) y altura."""
    p = ah._surface(phi, z)
    wrap = lambda a: (a + 180) % 360 - 180
    t1 = ah._surface(wrap(phi + 1.5), z) - ah._surface(wrap(phi - 1.5), z)
    z0, z1 = max(z - 0.004, ah.CHIN_Z + 0.001), min(z + 0.004, ah.TOP_Z - 0.0003)
    t2 = ah._surface(phi, z1) - ah._surface(phi, z0)
    n = t1.cross(t2)
    if n.length < 1e-9:
        n = Vector((0, 0, 1))
    n.normalize()
    if n.dot(p - Vector((0, 0.022, 1.56))) < 0:
        n.negate()
    return p + n * off


FALL = [  # (z, y del centro, semiancho, fondo detrás)
    (1.560, 0.0220, 0.1290, 0.1480), (1.500, 0.0280, 0.1330, 0.1460), (1.420, 0.0460, 0.1390, 0.1290), (1.340, 0.0680, 0.1540, 0.1040),
    (1.260, 0.0820, 0.1690, 0.0930), (1.180, 0.0900, 0.1800, 0.0920), (1.100, 0.0960, 0.1890, 0.0960), (1.020, 0.1000, 0.1960, 0.1030), (0.920, 0.1040, 0.2020, 0.1110),
]


def falling(phi, z, off=0.0):
    """Punto de la melena que cae por detrás de los hombros (sección elíptica que se abre hacia abajo)."""
    zs = [r[0] for r in FALL][::-1]
    yc, hw, d = (float(np.interp(z, zs, [r[k] for r in FALL][::-1])) for k in (1, 2, 3))
    a = math.radians(phi)
    return Vector((math.sin(a) * (hw + off), yc - math.cos(a) * (d + off) * (1.0 if math.cos(a) < 0 else 0.35), z))


# ---------------------------------------------------------------------------
# Pesos
# ---------------------------------------------------------------------------

def back_weights(p):
    """Cadenas hair_back_l / _c / _r por posición lateral y por altura."""
    x = p.x / 0.085
    left, right = cg.smoothstep(0.15, 1.0, x), cg.smoothstep(0.15, 1.0, -x)
    out = {}
    for side, k in (("l", left), ("c", max(0.0, 1 - left - right)), ("r", right)):
        if k <= 0:
            continue
        bones = ["head"] + [f"hair_back_{side}_0{n}" for n in (1, 2, 3)]
        for name, w in _chain(p.z, bones, (1.455, 1.278, 1.118), 0.055).items():
            out[name] = out.get(name, 0.0) + w * k
    return out


def _chain(z, bones, edges, blend):
    for k, e in enumerate(edges):
        if z > e + blend:
            return {bones[k]: 1.0}
        if z > e - blend:
            t = cg.smoothstep(e + blend, e - blend, z)
            return {bones[k]: 1 - t, bones[k + 1]: t}
    return {bones[-1]: 1.0}


# Por dónde cruzan el hombro los rizos largos: (z, x, y). Las masas que se solapan toman ahí los mismos pesos y no se cruzan.
TRACK = {-1: [(1.285, -0.125, -0.105), (1.346, -0.138, -0.078), (1.408, -0.130, -0.045), (1.460, -0.137, -0.015)],
         1: [(1.292, 0.124, -0.094), (1.352, 0.136, -0.040), (1.402, 0.124, 0.024), (1.452, 0.112, 0.060)]}


def side_weights(sx, rest=None, track=False):
    """Cadena hair_side_*. Lo que descansa en el hombro o el pecho va con la tela que tiene debajo (`rest`): no la atraviesa
    al bajar los brazos ni la barre al girar la cabeza."""
    s = "l" if sx > 0 else "r"
    line = np.array(TRACK[sx]).T

    def f(p):
        w = _chain(p.z, ["head", f"hair_side_{s}_01", f"hair_side_{s}_02"], (1.535, 1.4600), 0.030)
        d, cloth = rest(p) if rest is not None and p.z < 1.445 else (1.0, {"spine_03": 1.0})
        if track and d < 1.0:
            cloth = rest(Vector((float(np.interp(p.z, line[0], line[1])), float(np.interp(p.z, line[0], line[2])), p.z)))[1]
        near = 1.0 if track else cg.smoothstep(0.042, 0.012, d)
        k = max(cg.smoothstep(1.415, 1.270, p.z), near * cg.smoothstep(1.445, 1.390, p.z)) * 0.92
        # Por debajo del hombro cuelga delante del pecho y sigue al torso.
        h = cg.smoothstep(1.250, 1.335, p.z)
        return _mix((w, 1 - k), (cloth, k * h), ({"spine_03": 1.0}, k * (1 - h)))

    return f


HEAD = lambda p: {"head": 1.0}


# ---------------------------------------------------------------------------
# Mechones
# ---------------------------------------------------------------------------

class Hair:
    def __init__(self, push=None, rest=None):
        self.b = c.Builder()
        self.rng = np.random.default_rng(23)
        self.push = push                       # función (puntos, holgura, ¿melena?) -> puntos fuera de la ropa
        self.rest = rest                       # función (punto) -> distancia a la ropa y pesos de la ropa ahí
        self.count = {k: 0 for k in hp.STRIPS}
        self.front = []                        # siluetas del flequillo (para su sombra en la cara)

    def strip(self, kind):
        s = hp.STRIPS[kind]
        self.count[kind] += 1
        return s[(self.count[kind] * 5) % len(s)]

    def clump(self, guide, half, thick, kinds, weights, outward, n=3, split=0.50, spread=0.35, ragged=0.18, hook=0.0, wave=0.0, steps=20, across=4, tone=1.0,
              root=0.10, twist=0.0, shadow=False, v=None, sharp=1.8, fan=0.084, curve=None, tips=None, cup=0.16, lower=0.14, hold=(None, None), under=2, gap=0.0009):
        """Una masa de pelo: lámina curva y lisa desde el remolino que, a partir de `split`, se abre en `n` puntas.

        guide: puntos de la línea central. half: semiancho. thick: grosor. kinds: color de cada punta (se reparten).
        spread: cuánto se abre hacia abajo. ragged: cuánto varía el largo. hook: hacia dónde se curvan las puntas (en semianchos).
        tips: puntas puestas a mano, [(parte del ancho, posición lateral de la punta, largo)]. fan: distancia al remolino a la que
        alcanza todo su ancho. lower: radio de la curva transversal por debajo de la cabeza. twist: giro de cada punta sobre sí misma. hold: a qué altura
        del recorrido empieza a afinarse cada borde de la masa (los de `u` = -1 y +1). under: tramos de la cara de atrás.
        gap: holgura con las masas que quedan debajo."""
        b, rng = self.b, self.rng
        G = [Vector(q) for q in guide]
        curve = curve or _bspline
        behind = weights is back_weights
        front = gap > 0.002                     # rizos de delante: se apilan hacia quien mira, no hacia fuera del cuerpo

        def at(t):
            return curve(G, t)

        if self.push is not None and min(q.z for q in G) < 1.405:
            # Primero se aparta de la ropa el grupo entero.
            line = self.push([Vector(at(t)) for t in np.linspace(0, 1, 49)], 0.006 + thick, behind)

            def at(t, line=line):
                return _catmull(line, t)

        # Ancho según se aleja del remolino; una vez abierto, no vuelve a cerrarse.
        grid = np.linspace(0, 1, 61)
        rho = np.array([math.hypot(at(t).x - WHORL.x, at(t).y - WHORL.y) for t in grid])
        opened = np.maximum.accumulate(np.clip(rho / fan, root, 1.0)) if fan else np.ones(61)

        ts = _samples(at, steps)
        k0 = min(max(int(np.argmin(np.abs(ts - split * 0.80))), 2), len(ts) - 5)
        T0 = float(ts[k0])

        # Puntas: reparto del ancho, largo y posición lateral.
        if tips is None:
            share = rng.uniform(0.70, 1.35, n)
            edges = -1 + 2 * np.concatenate([[0.0], np.cumsum(share) / share.sum()])
            ends = 1 - ragged * rng.uniform(0.0, 1.0, n)
            ends[int(rng.integers(n))] = 1.0
            mids = (edges[1:] + edges[:-1]) / 2
            goal = mids + hook + rng.uniform(-0.30, 0.30, n) * (edges[1:] - edges[:-1])
        else:
            n = len(tips)
            share = np.array([q[0] for q in tips], float)
            edges = -1 + 2 * np.concatenate([[0.0], np.cumsum(share) / share.sum()])
            goal, ends = np.array([q[1] for q in tips], float), np.array([q[2] for q in tips], float)
        opens = np.concatenate([[hold[0] or T0 + 0.02], rng.uniform(split, split + 0.30 * (1 - split), max(n - 1, 0)), [hold[1] or T0 + 0.02]])
        phase = rng.uniform(0, 6.28)
        drift = rng.uniform(-0.9, 0.9, n)
        raise_ = np.array([0.0010 * (i % 2) + 0.0006 * rng.uniform(0, 1) for i in range(n)]) if n > 1 else np.zeros(1)

        def frame(t):
            tan = at(min(t + 0.02, 1.0)) - at(max(t - 0.02, 0.0))
            tan.normalize()
            nn = Vector(outward(at(t)))
            nn = (nn - tan * nn.dot(tan)).normalized()
            return tan.cross(nn), nn

        def surface(p, a, nn, W, R, u, h, x):
            """Punto de la lámina: `u` en semianchos, `h` sobre la superficie, `x` desplazamiento lateral añadido."""
            g = (u * W + x) / R
            up = nn * math.cos(g) + a * math.sin(g)
            return p + a * (R * math.sin(g)) - nn * (R * (1 - math.cos(g))) + up * h, a * math.cos(g) - nn * math.sin(g), up

        nb = under
        S = [-1 + 2 * k / across for k in range(across + 1)] + [1 - 2 * k / nb for k in range(nb + 1)]
        m = len(S)
        P = np.zeros((n, len(ts), m, 3))
        Q = np.zeros((n, len(ts), 3))           # centro de cada punta (para los pesos)
        K = np.zeros(len(ts))
        T = np.zeros((n, len(ts)))
        for i in range(n):
            e = max(float(ends[i]), T0 + 0.08)
            for r, t0 in enumerate(ts):
                t = float(t0) if r <= k0 else T0 + (e - T0) * (float(t0) - T0) / (1 - T0)
                T[i, r] = t
                q = 0.0 if r <= k0 else (float(t0) - T0) / (1 - T0)
                k = cg.smoothstep(0.0, 0.42, q)
                K[r] = k
                p = Vector(at(t))
                a, nn = frame(t)
                op = float(np.interp(t, grid, opened))
                W = half * op * (1 + spread * cg.smoothstep(T0 * 0.7, 1.0, t))
                on = cg.smoothstep(1.415, 1.485, p.z)
                R = max(math.hypot(p.x, p.y - 0.022), 0.092) * on + lower * (1 - on)

                def edge(j, u0):
                    f = max(0.0, (t - opens[j]) / max(e - opens[j], 1e-4)) if r > k0 else 0.0
                    return u0 + (goal[i] - u0) * (1 - (1 - min(f, 1.0) ** sharp) ** 1.45)      # punta larga y afilada

                uL, uR = edge(i, edges[i]), edge(i + 1, edges[i + 1])
                if r == len(ts) - 1:
                    uL = uR = goal[i]
                uc, hw = (uL + uR) / 2, max((uR - uL) / 2, 0.0)
                x = wave * math.sin(t * 9.0 + phase + drift[i] * k) * cg.smoothstep(0.25, 0.85, t)
                w = hw * W
                flat = thick * min(1.0, 0.25 + op)
                full = min(thick * 0.85, w * 0.60)
                c0, af, nf = surface(p, a, nn, W, R, uc, 0.0, x)
                if twist and q > 0:
                    g = twist * q * (1 if (i % 2 == 0) else 0.6)
                    af, nf = af * math.cos(g) + nf * math.sin(g), nf * math.cos(g) - af * math.sin(g)
                c0 = c0 + nf * (raise_[i] * k)
                Q[i, r] = tuple(c0)
                for j, s in enumerate(S):
                    under = j > across
                    u = uc + s * hw
                    if under:
                        h1 = -0.0005 - flat * 0.35 * (1 - abs(u) ** 2.6)
                        h2 = -0.0005 * min(1.0, w / 0.002) - full * 0.35 * (1 - s * s)
                    else:
                        h1 = flat * 0.75 * (1 - min(abs(u), 1.0) ** 2.6)
                        h2 = full * (1 - abs(s) ** 2.2)
                    one = surface(p, a, nn, W, R, u, h1, x)[0]
                    two = c0 + af * (s * w) + nf * (h2 - cup * w * s * s)
                    P[i, r, j] = tuple(one * (1 - k) + two * k)

        if self.push is not None and P[:, :, :, 2].min() < 1.405:
            self._clear(P, k0, across, 0.0035 + 0.35 * thick, behind)
        self._stack(P, Q, across, gap, outward if front else _radial, 0.034 if front else 0.018)

        # Pesos por punta y fila, suavizados a lo largo: la masa se dobla en curva, sin codos.
        rows = len(ts)
        bind = [[weights(Vector(q)) for q in Q[i]] for i in range(n)]
        for _ in range(4):
            bind = [[_mix((w[max(r - 1, 0)], 0.25), (w[r], 0.5), (w[min(r + 1, rows - 1)], 0.25)) for r in range(rows)] for w in bind]

        def bones(i, r, j):
            s = S[j]
            side = i - 1 if s < 0 else i + 1
            share = 0.5 * abs(s) * (1 - float(K[r]))
            if share <= 0 or not 0 <= side < n:
                return bind[i][r]
            return _mix((bind[i][r], 1 - share), (bind[side][r], share))

        # Vértices: las filas de arriba se comparten entre puntas vecinas.
        verts = {}

        def vert(i, r, j):
            key = (i, r, j)
            if r <= k0 and i > 0 and j in (0, m - 1):
                key = (i - 1, r, across if j == 0 else across + 1)
            if r == rows - 1:
                key = (i, r, 0)
            if key not in verts:
                verts[key] = b.vert(Vector(P[key]), bones(*key))
            return verts[key]

        whole = self.strip(kinds[0]) if len(kinds) == 1 else None
        for i in range(n):
            kind = kinds[i % len(kinds)]
            strip, reg = whole or self.strip(kind), REGION[kind]
            lo, hi = (edges[i], edges[i + 1]) if whole else (-1.0, 1.0)
            wide = lambda q, lo=lo, hi=hi: lo + (hi - lo) * (q + 1) * 0.5
            fv = v or self._ring(T[i], [Vector(q) for q in Q[i]])
            for r in range(rows - 1):
                for j in range(m):
                    j2 = (j + 1) % m
                    side = j in (across, m - 1)
                    if side and r < k0 and not (i == n - 1 if j == across else i == 0):
                        continue                    # costura entre puntas: ahí la lámina es continua
                    sh = tone if j < across else (0.80 if side else 0.58) * tone
                    s0, s1 = S[j], S[j2]
                    va, vb = fv(T[i, r]), fv(T[i, r + 1])
                    if r == rows - 2:
                        if side:
                            continue
                        ids, uv = (vert(i, r, j), vert(i, r, j2), vert(i, r + 1, 0)), [(s0, va), (s1, va), ((s0 + s1) / 2, vb)]
                    else:
                        ids, uv = (vert(i, r, j), vert(i, r, j2), vert(i, r + 1, j2), vert(i, r + 1, j)), [(s0, va), (s1, va), (s1, vb), (s0, vb)]
                    b.face(ids, reg, sh, uvs=[hp.strip_uv(strip, wide(x), y) for x, y in uv])
            if shadow:
                left, right = P[i, :, 0], P[i, :, across]
                self.front.append([Vector(q) for q in left] + [Vector(q) for q in right[::-1]])
            # Cierre de la raíz.
            ring = [vert(i, 0, j) for j in range(m)]
            b.face(list(reversed(ring)), reg, 0.5 * tone, uvs=[hp.strip_uv(strip, 0, 0.0)] * m)

    def _ring(self, ts, pts):
        """Coordenada V de la textura: el anillo de brillo cae siempre a la misma altura de la cabeza."""
        ring = next((t for t, p in zip(ts, pts) if p.z < RING_Z), None)
        if ring is None or ring > 0.9:
            return lambda t: t
        ring = max(ring, 0.02)
        return lambda t, r=ring: hp.RING * t / r if t < r else hp.RING + (1 - hp.RING) * (t - r) / (1 - r)

    def _clear(self, P, k0, across, clear, behind):
        """Saca de la ropa cada columna de la masa y suaviza el empuje a lo ancho para que no se arrugue."""
        n, rows, m, _ = P.shape
        cols = across + 1
        D = np.zeros((n, rows, cols, 3))
        for i in range(n):
            for j in range(cols):
                pts = [Vector(q) for q in P[i, :, j]]
                D[i, :, j] = np.array([tuple(q) for q in self.push(pts, clear, behind)]) - P[i, :, j]
        for _ in range(2):
            for i in range(n - 1):
                mean = (D[i, :k0 + 1, -1] + D[i + 1, :k0 + 1, 0]) / 2
                D[i, :k0 + 1, -1] = D[i + 1, :k0 + 1, 0] = mean
            E = D.copy()
            E[:, :, 1:-1] = (D[:, :, :-2] + 2 * D[:, :, 1:-1] + D[:, :, 2:]) / 4
            D = E
        for j in range(m):
            f = j if j <= across else (m - 1 - j) * across / (m - 2 - across)
            lo = int(f)
            hi = min(lo + 1, across)
            P[:, :, j] += D[:, :, lo] * (1 - (f - lo)) + D[:, :, hi] * (f - lo)

    def _stack(self, P, Q, across, clear, outward, window):
        """Apoya la masa nueva encima de las que ya hay (el orden de creación es el orden de capas): los bordes quedan limpios, sin
        láminas que se cruzan. `window`: lo que está más arriba que eso se considera otra capa y se deja."""
        tree = BVHTree.FromBMesh(self.b.bm)
        n, rows, m, _ = P.shape
        cols = across + 1
        D = np.zeros((rows, n * cols))
        N = np.zeros((rows, n * cols, 3))
        for i in range(n):
            for r in range(rows):
                for j in range(cols):
                    p = Vector(P[i, r, j])
                    d = Vector(outward(p)).normalized()
                    N[r, i * cols + j] = tuple(d)
                    # En el propio remolino no se apila: ahí todas las raíces se juntan.
                    k = 1.0 if p.z < 1.660 else cg.smoothstep(0.010, 0.030, math.hypot(p.x - WHORL.x, p.y - WHORL.y))
                    if k <= 0:
                        continue
                    # La holgura grande de los rizos es para el pecho; en la cabeza van pegados como los demás.
                    low = cg.smoothstep(1.560, 1.470, p.z)
                    air, far = 0.0009 + (clear - 0.0009) * low, 0.018 + (window - 0.018) * low
                    hit = tree.ray_cast(p + d * far, -d, far + air)[0]
                    if hit is not None:
                        D[r, i * cols + j] = max(0.0, (hit - p).dot(d) + air) * k
        if D.max() <= 0:
            return
        E = D.copy()
        for _ in range(10):                          # envolvente suave: la masa se arquea sobre lo que tiene debajo
            A = np.pad(E, 1, mode="edge")
            blur = (A[:-2, 1:-1] + A[2:, 1:-1] + A[1:-1, :-2] + A[1:-1, 2:] + 2 * E) / 6
            E = np.maximum(D, blur)
        for i in range(n):
            block = E[:, i * cols:(i + 1) * cols]
            block[-1] = block[-1].max()
            for r in range(rows):
                Q[i, r] += N[r, i * cols + across // 2] * block[r].mean()
            for j in range(m):
                f = j if j <= across else (m - 1 - j) * across / (m - 2 - across)
                lo = int(f)
                hi = min(lo + 1, across)
                for r in range(rows):
                    a, b = i * cols + lo, i * cols + hi
                    P[i, r, j] += N[r, a] * E[r, a] * (1 - (f - lo)) + N[r, b] * E[r, b] * (f - lo)

    def strand(self, guide, half, kind="crimson", weights=None, outward=None, steps=20, thick=0.0026, grow=0.22, fall=0.45, shadow=False, v=None, curve=None):
        """Hebra fina suelta: se ensancha al nacer y acaba en punta larga."""
        b = self.b
        G = [Vector(q) for q in guide]
        curve = curve or _catmull
        weights, outward = weights or HEAD, outward or _radial
        path = lambda t: curve(G, t)
        ts = _samples(path, steps)
        pts = [Vector(path(t)) for t in ts]
        if self.push is not None:
            pts = self.push(pts, 0.004 + 0.75 * thick, weights is back_weights)
        tree = BVHTree.FromBMesh(self.b.bm)
        lift = np.zeros(len(pts))
        for i, p in enumerate(pts):
            d = _radial(p)
            hit = tree.ray_cast(p + d * 0.018, -d, 0.0195)[0]
            if hit is not None:
                lift[i] = max(0.0, (hit - p).dot(d) + 0.0015)
        for _ in range(8):
            lift = np.maximum(lift, np.convolve(np.pad(lift, 1, mode="edge"), [0.25, 0.5, 0.25], mode="valid"))
        pts = [p + _radial(p) * float(k) for p, k in zip(pts, lift)]
        strip, reg = self.strip(kind), REGION[kind]
        fv = v or self._ring(ts, pts)
        S = (-1, 0, 1, 0)
        rings = []
        for i, (t, p) in enumerate(zip(ts, pts)):
            if i == len(ts) - 1:
                rings.append([b.vert(p, weights(p))])
                break
            tan = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized()
            nn = Vector(outward(p))
            nn = (nn - tan * nn.dot(tan)).normalized()
            a = tan.cross(nn)
            w = half * min(0.25 + 0.75 * t / grow, 1.0) * max(1 - max(t - fall, 0) / (1 - fall), 0.0) ** 0.8
            th = min(thick, w)
            rings.append([b.vert(p + a * (s * w) + nn * h, weights(p)) for s, h in zip(S, (0.0, th * 0.7, 0.0, -th * 0.4))])
        for (ra, ta), (rb, tb) in zip(zip(rings, ts), zip(rings[1:], ts[1:])):
            for j in range(4):
                j2 = (j + 1) % 4
                s0, s1, sh = S[j], S[j2], 1.0 if j < 2 else 0.6
                if len(rb) == 1:
                    b.face((ra[j], ra[j2], rb[0]), reg, sh, uvs=[hp.strip_uv(strip, s0, fv(ta)), hp.strip_uv(strip, s1, fv(ta)), hp.strip_uv(strip, 0, fv(tb))])
                else:
                    b.face((ra[j], ra[j2], rb[j2], rb[j]), reg, sh, uvs=[hp.strip_uv(strip, s0, fv(ta)), hp.strip_uv(strip, s1, fv(ta)), hp.strip_uv(strip, s1, fv(tb)), hp.strip_uv(strip, s0, fv(tb))])
        b.face(list(reversed(rings[0])), reg, 0.5, uvs=[hp.strip_uv(strip, 0, 0.0)] * 4)
        if shadow:
            self.front.append([r[0].co.copy() for r in rings] + [r[min(2, len(r) - 1)].co.copy() for r in rings][::-1])


def _mix(*parts):
    """Media ponderada de pesos por hueso: [(pesos, parte), ...]."""
    out = {}
    for w, k in parts:
        for name, v in w.items():
            out[name] = out.get(name, 0.0) + v * k
    return out


def _samples(path, steps, dense=90):
    """Reparte los anillos: más donde la curva gira y hacia la punta, menos en los tramos rectos."""
    q = np.array([tuple(path(t)) for t in np.linspace(0, 1, dense + 1)])
    d = np.diff(q, axis=0)
    ln = np.linalg.norm(d, axis=1)
    u = d / np.maximum(ln[:, None], 1e-9)
    turn = np.concatenate([[0], np.arccos(np.clip((u[1:] * u[:-1]).sum(1), -1, 1))])
    tip = np.linspace(0, 1, dense) ** 6
    w = ln / ln.sum() + 1.30 * turn / max(turn.sum(), 0.6) + 0.35 * tip / tip.sum()
    k = np.concatenate([[0], np.cumsum(w)])
    return np.interp(np.linspace(0, k[-1], steps + 2), k, np.linspace(0, 1, dense + 1))


def _catmull(points, t):
    n = len(points) - 1
    x = min(max(t, 0.0), 1.0) * n
    i = min(int(x), n - 1)
    u = x - i
    p1, p2 = points[i], points[i + 1]
    p0 = points[i - 1] if i > 0 else p1 * 2 - p2
    p3 = points[i + 2] if i + 2 <= n else p2 * 2 - p1
    return 0.5 * ((2 * p1) + (-p0 + p2) * u + (2 * p0 - 5 * p1 + 4 * p2 - p3) * u * u + (-p0 + 3 * p1 - 3 * p2 + p3) * u * u * u)


def _bspline(points, t):
    """B-spline cúbica con los extremos fijos: curva sin codos para los mechones largos."""
    n = len(points) - 1
    x = min(max(t, 0.0), 1.0) * n
    i = min(int(x), n - 1)
    u = x - i
    p1, p2 = points[i], points[i + 1]
    p0 = points[i - 1] if i > 0 else p1 * 2 - p2
    p3 = points[i + 2] if i + 2 <= n else p2 * 2 - p1
    a, b, c_, d = (1 - u) ** 3, 3 * u ** 3 - 6 * u * u + 4, -3 * u ** 3 + 3 * u * u + 3 * u + 1, u ** 3
    return (p0 * a + p1 * b + p2 * c_ + p3 * d) / 6.0


def _radial(p):
    """Hacia fuera de la cabeza; por debajo de la mandíbula, hacia fuera del cuerpo."""
    k = cg.smoothstep(1.50, 1.40, p.z)
    head = (p - Vector((0, 0.022, 1.570)))
    body = Vector((p.x, p.y - 0.020, 0.0))
    v = head.normalized() * (1 - k) + (body.normalized() if body.length > 1e-6 else Vector((0, 1, 0))) * k
    return v.normalized()


volume_normal = _radial


def _root(phi, off=0.004):
    """Arranque en el remolino, ya orientado hacia su lado."""
    a = math.radians(phi)
    return WHORL + Vector((math.sin(a) * 0.006, -math.cos(a) * 0.006, off + 0.004))


# ---------------------------------------------------------------------------
# Peinado
# ---------------------------------------------------------------------------

def _scalp(h):
    """Casquete oscuro pegado al cráneo bajo los mechones: que no se vea piel entre las raíces."""
    b = h.b
    phis = [k * 10 for k in range(-18, 18)]

    def low(phi):
        a = abs(phi)
        return float(np.interp(a, [0, 40, 58, 72, 84, 96, 108, 120, 134, 180], [1.628, 1.622, 1.606, 1.580, 1.560, 1.552, 1.546, 1.505, 1.478, 1.472]))

    rows = []
    for k in range(13):
        t = k / 12
        rows.append([b.vert(on_head(phi, cg.lerp(low(phi), 1.6925, 1 - (1 - t) ** 1.5), 0.0045 * min(t * 5, 1.0) + 0.0006), {"head": 1.0}) for phi in phis])
    top = b.vert((0, 0.0195, ah.TOP_Z + 0.005), {"head": 1.0})
    uv = lambda t: hp.swatch_uv("scalp", 0.5, t)
    faces = []
    n = len(phis)
    for i, (r0, r1) in enumerate(zip(rows, rows[1:])):
        for j in range(n):
            m = (j + 1) % n
            faces.append(b.face((r0[j], r0[m], r1[m], r1[j]), c.HAIR, 0.62, uvs=[uv(0.2)] * 4))
    for j in range(n):
        faces.append(b.face((rows[-1][j], rows[-1][(j + 1) % n], top), c.HAIR, 0.62, uvs=[uv(0.2)] * 3))
    b.bm.normal_update()
    for f in faces:
        if f.normal.dot(f.calc_center_median() - Vector((0, 0.02, 1.57))) < 0:
            f.normal_flip()
    return faces


def front(x, z, off=0.0):
    """Punto a `off` de la cabeza dado por su `x` vista de frente."""
    side, lo, hi = (1 if x >= 0 else -1), 0.0, 89.0
    for _ in range(22):
        mid = (lo + hi) / 2
        if abs(on_head(side * mid, z, off).x) < abs(x):
            lo = mid
        else:
            hi = mid
    return on_head(side * lo, z, off)


FORWARD = lambda p: _radial(p) + Vector((0, -0.35, 0.10))


def _fringe(h, x0, tip, half, tips, lift=0.0, bow=1.8, thick=0.0070, split=0.52, end=0.011, sharp=1.9, steps=22, tone=1.0, twist=0.0, hold=(None, None)):
    """Una masa del flequillo: sale del remolino, pasa por `x0` en la frente y se curva hacia `tip` = (x, z), vista de frente."""
    xt, zt = tip
    z0 = 1.640
    phi = math.degrees(math.asin(max(min(x0 / 0.119, 0.95), -0.95)))
    pts = [_root(phi, lift * 0.4), on_head(phi * 0.94, 1.6845, 0.018 + lift * 0.9), on_head(phi * 0.98, 1.665, 0.0270 + lift)]
    for k in (0.0, 0.26, 0.50, 0.72, 0.88, 1.0):
        off = 0.0320 + lift
        pts.append(front(x0 + (xt - x0) * k ** bow, z0 + (zt - z0) * k, off - (off - end) * k ** 1.9))
    h.clump(pts, half, thick, ["crimson"], HEAD, FORWARD, split=split, spread=-0.06, steps=steps, across=4, shadow=True, sharp=sharp, curve=_catmull, tips=tips, tone=tone, twist=twist, cup=0.10, hold=hold)


def _bangs(h):
    """Flequillo: masas anchas que se solapan y se abren en puntas curvas entre los ojos; a los lados, mechones que giran
    hacia la mejilla. `u` positivo en las puntas es hacia la derecha de ella."""
    H = on_head
    R = _root
    kw = dict(weights=HEAD, outward=FORWARD, shadow=True)
    # Fondo corto y en sombra: que no se vea la frente entre masas.
    for x, z in ((-0.076, 1.606), (-0.057, 1.600), (-0.034, 1.578), (-0.011, 1.563), (0.012, 1.565), (0.034, 1.581), (0.052, 1.603), (0.071, 1.608)):
        _fringe(h, x * 1.10, (x, z), 0.0180, [(1, 0.0, 1.0)], lift=-0.0150, end=0.006, thick=0.0040, tone=0.66, steps=12)
    # Lado derecho (de ella): patilla pegada a la cara y dos masas que pasan por fuera del ojo y giran en "C" hacia la mejilla.
    h.clump([R(-70), H(-71, 1.678, 0.013), H(-74, 1.640, 0.017), H(-77, 1.600, 0.017), H(-80, 1.560, 0.014), H(-82, 1.526, 0.013), H(-83, 1.496, 0.012), H(-82, 1.468, 0.013)],
            0.0190, 0.0050, ["crimson"], split=0.50, spread=0.0, steps=20, across=4, sharp=1.8, curve=_catmull, tone=0.86, tips=[(1.0, -0.40, 1.00), (1.0, 0.40, 0.90)], **kw)
    h.clump([R(-68), H(-69, 1.6800, 0.018), H(-73, 1.640, 0.026), H(-78, 1.592, 0.030), H(-82, 1.542, 0.028), H(-83, 1.500, 0.023), H(-76, 1.470, 0.017), H(-62, 1.455, 0.012)],
            0.0265, 0.0075, ["crimson"], split=0.45, spread=0.05, steps=26, across=5, sharp=1.7, curve=_catmull, tips=[(1.0, -0.95, 0.93), (1.2, -0.35, 1.00), (0.9, 0.35, 0.90)], **kw)
    h.clump([R(-49), H(-50, 1.6815, 0.020), H(-53, 1.645, 0.031), H(-59, 1.602, 0.036), H(-68, 1.560, 0.035), H(-72, 1.526, 0.028), H(-67, 1.502, 0.020), H(-55, 1.490, 0.013)],
            0.0270, 0.0075, ["crimson"], split=0.43, spread=0.0, steps=26, across=5, sharp=1.7, curve=_catmull, tips=[(1.0, -0.78, 0.95), (1.2, -0.30, 1.00), (0.9, 0.25, 0.93)], hold=(0.44, None), **kw)
    # Detrás de la oreja izquierda: tapa el nacimiento del pelo y la nuca.
    h.clump([R(88), H(90, 1.678, 0.013), H(94, 1.640, 0.018), Vector((0.110, 0.029, 1.600)), Vector((0.110, 0.047, 1.562)), Vector((0.104, 0.060, 1.520)), Vector((0.096, 0.069, 1.476)),
             Vector((0.095, 0.076, 1.432)), Vector((0.102, 0.082, 1.388))],
            0.0270, 0.0060, ["crimson"], back_weights, _radial, split=0.62, spread=0.0, steps=22, across=4, sharp=1.6, curve=_catmull, tone=0.90, tips=[(1.0, -0.40, 1.00), (1.1, 0.35, 0.94)], lower=0.10)
    # Mechón de la sien: tapa el nacimiento del pelo y termina sobre la oreja.
    h.clump([R(77), H(78, 1.678, 0.018), H(81, 1.640, 0.025), H(83, 1.600, 0.025), H(83, 1.562, 0.016), H(80, 1.526, 0.009), H(75, 1.496, 0.007), H(69, 1.474, 0.008)],
            0.0140, 0.0055, ["crimson"], split=0.42, spread=-0.10, steps=22, sharp=1.9, curve=_catmull, tips=[(1.0, -0.2, 0.90), (1.0, 0.5, 1.00)], **kw)
    # Lado izquierdo: patilla y dos masas pegadas a la mejilla; dejan la oreja a la vista por detrás.
    h.clump([R(58), H(59, 1.678, 0.012), H(62, 1.640, 0.015), H(65, 1.600, 0.014), H(68, 1.562, 0.010), H(68, 1.532, 0.007), H(65, 1.508, 0.006)],
            0.0200, 0.0045, ["crimson"], split=0.55, spread=0.0, steps=18, across=4, sharp=1.8, curve=_catmull, tone=0.84, tips=[(1.0, -0.30, 0.92), (1.0, 0.40, 1.00)], **kw)
    h.clump([R(60), H(61, 1.6800, 0.019), H(65, 1.640, 0.026), H(69, 1.598, 0.026), H(70, 1.552, 0.019), H(69, 1.510, 0.014), H(63, 1.480, 0.011), H(52, 1.465, 0.010)],
            0.0215, 0.0065, ["crimson"], split=0.50, spread=0.0, steps=26, across=5, sharp=1.7, curve=_catmull, tips=[(1.0, -0.20, 0.90), (1.1, 0.55, 1.00)], **kw)
    h.clump([R(45), H(46, 1.6815, 0.020), H(48, 1.645, 0.029), H(52, 1.602, 0.031), H(58, 1.560, 0.026), H(60, 1.524, 0.019), H(54, 1.499, 0.014), H(43, 1.487, 0.010)],
            0.0210, 0.0070, ["crimson"], split=0.43, spread=0.0, steps=26, across=5, sharp=1.7, curve=_catmull, tips=[(0.9, -0.35, 0.94), (1.2, 0.32, 1.00), (1.0, 0.82, 0.94)], hold=(0.56, 0.44), **kw)
    # Capa base: de los lados al centro, cada masa apoyada en la anterior.
    _fringe(h, -0.067, (-0.046, 1.560), 0.0205, [(1.0, -1.15, 1.00), (1.2, -0.45, 0.96), (0.9, 0.50, 0.88)], lift=0.0000, bow=2.1, hold=(None, 0.66))
    _fringe(h, 0.060, (0.049, 1.580), 0.0175, [(1.0, -0.20, 0.92), (1.1, 0.70, 1.00)], lift=0.0020, bow=1.9, hold=(0.62, None))
    _fringe(h, -0.043, (-0.027, 1.538), 0.0200, [(0.9, -1.20, 0.97), (1.2, -0.55, 1.00), (0.9, 0.20, 0.94)], lift=0.0022, bow=2.1)
    _fringe(h, 0.037, (0.030, 1.552), 0.0180, [(1.0, -0.40, 0.92), (1.1, 0.35, 1.00), (0.9, 1.00, 0.95)], lift=0.0010, bow=1.7)
    _fringe(h, -0.018, (-0.006, 1.521), 0.0200, [(1.0, -1.05, 0.95), (1.2, -0.35, 1.00), (0.9, 0.35, 0.96)], lift=0.0008, bow=2.1)
    _fringe(h, 0.012, (0.012, 1.531), 0.0190, [(1.0, -0.60, 0.95), (1.1, 0.10, 1.00), (0.9, 0.80, 0.96)], lift=0.0026, bow=1.8)
    # Capa de encima: curvas en "C" que cruzan por delante y dan profundidad.
    _fringe(h, -0.058, (-0.031, 1.569), 0.0140, [(1.0, -0.95, 1.00), (0.8, 0.10, 0.88)], lift=0.0085, bow=1.6, end=0.0285)
    _fringe(h, -0.034, (-0.008, 1.549), 0.0160, [(1.0, -1.05, 1.00), (1.1, -0.20, 0.93)], lift=0.0105, bow=1.5, end=0.0265)
    _fringe(h, -0.006, (0.014, 1.557), 0.0165, [(1.0, -0.95, 0.96), (1.2, -0.10, 1.00)], lift=0.0120, bow=1.5, end=0.0275)
    _fringe(h, 0.026, (0.020, 1.566), 0.0150, [(1.1, 0.10, 0.94), (1.0, 0.95, 1.00)], lift=0.0100, bow=1.6, end=0.0255)
    _fringe(h, 0.048, (0.036, 1.581), 0.0125, [(1.0, 0.20, 0.92), (1.0, 0.95, 1.00)], lift=0.0070, bow=1.6, end=0.0205)
    # Hebras finas sueltas entre los ojos.
    h.strand([H(16, 1.640, 0.022), H(17, 1.600, 0.024), H(15, 1.565, 0.022), H(9, 1.540, 0.017), H(2, 1.525, 0.012)], 0.0021, outward=FORWARD, shadow=True, grow=0.1)
    h.strand([H(-20, 1.640, 0.022), H(-21, 1.594, 0.025), H(-17, 1.556, 0.023), H(-9, 1.530, 0.017), H(-1, 1.513, 0.011)], 0.0021, outward=FORWARD, shadow=True, grow=0.1)

    h.strand([R(44), H(45, 1.676, 0.026), H(49, 1.632, 0.033), H(54, 1.586, 0.033), H(57, 1.547, 0.025), H(53, 1.517, 0.017), H(43, 1.504, 0.012)], 0.0024, outward=FORWARD, shadow=True)
    h.strand([R(-46), H(-47, 1.676, 0.026), H(-52, 1.630, 0.036), H(-61, 1.582, 0.039), H(-68, 1.540, 0.033), H(-64, 1.511, 0.023), H(-53, 1.501, 0.014)], 0.0026, outward=FORWARD, shadow=True)


def _behind_ear(phi, z):
    """A su izquierda el pelo pasa por detrás de la oreja: a esa altura los ángulos se comprimen hacia la nuca sin
    perder el orden (así ningún mechón cae encima de otro)."""
    if not 0 < phi < 180:
        return phi
    k = cg.smoothstep(1.640, 1.555, z) * cg.smoothstep(1.300, 1.450, z)
    return phi + (126 + (phi - 104) * (54 / 76 if phi > 104 else 0.30) - phi) * k


def _back(h):
    """Melena: del remolino a la cadera en capas, con ondas grandes que se siguen unas a otras."""
    H = on_head

    def guide(phi, end, off, sway, flare, lift=0.0, flick=1, inner=False, n=7):
        a = math.radians(phi)
        rad = Vector((math.sin(a), -math.cos(a), 0.0))
        tangent = Vector((math.cos(a), math.sin(a), 0.0))

        def wave(z, shift=0.0):
            return math.sin((1.45 - z) * 14.0 + math.radians(phi) * 1.15 + shift) * cg.smoothstep(1.47, 1.22, z)

        pts = [_root(phi, 0.008 + lift * 0.4)] + [H(_behind_ear(phi, z), z, o + lift) for z, o in ((1.681, 0.020), (1.640, 0.028), (1.578, 0.033), (1.512, 0.034))]
        for i, z in enumerate(np.linspace(1.435, end, n)):
            p = falling(_behind_ear(phi, z), z, off + flare * (i / (n - 1)) ** 2.2)
            pts.append(p + tangent * (wave(z) * sway) + rad * (wave(z, 1.3) * sway * 0.35))
        last = pts[-1]
        pts.append(last + rad * 0.022 + tangent * (0.026 * flick) + Vector((0, 0, -0.034)))
        return pts[2:] if inner else pts

    # Interior púrpura y ceniza.
    for k, phi in enumerate((-100, -126, -152, 180, 152, 126, 104)):
        kinds = ["violet"] if k < 5 else ["ash", "violet"]
        left = 0 < phi < 170
        h.clump(guide(phi, 0.985 + 0.05 * (abs(phi) < 130), -0.030 - 0.008 * (k % 2), 0.030 if phi < 0 or phi > 150 else 0.022, 0.014, -0.026, 1 if k % 2 else -1, True), 0.032 if left else 0.054, 0.0060, kinds, back_weights, _radial, n=3,
                split=0.50, spread=0.25, ragged=0.20, steps=19, across=3, under=1, sharp=2.4, tone=0.92, v=lambda t: 0.24 + 0.76 * t, fan=0, gap=0.0040)
    # Capa principal, larga.
    for k, phi in enumerate((-99, -123, -148, -172, 164, 140, 116)):
        side = abs(abs(phi) - 180) / 83
        end = 0.990 + 0.085 * side ** 1.5 + 0.026 * math.sin(k * 2.1)
        kinds = ["crimson"] if k < 6 else ["ash", "crimson", "ash"]
        h.clump(guide(phi, end, 0.000, 0.058 if k < 6 else 0.036, 0.034, 0.0, 1 if k % 2 else -1), 0.0540 if k < 4 else 0.0420, 0.0100 if k < 4 else 0.0085, kinds, back_weights, _radial, n=4, split=0.40, spread=0.40, ragged=0.26, wave=0.006, steps=26, under=1, twist=0.20, sharp=2.5, gap=0.0018)
    # Segunda capa, a media espalda.
    for k, phi in enumerate((-111, -136, -160, 176, 152, 128)):
        end = 1.150 + 0.055 * math.sin(k * 1.9 + 0.6)
        h.clump(guide(phi, end, 0.015, 0.054, 0.038, 0.013, -1 if k % 2 else 1), 0.0420 if k < 4 else 0.0350, 0.0090 if k < 4 else 0.0080, ["crimson"], back_weights, _radial, n=3, split=0.42, spread=0.45, ragged=0.28, wave=0.006, steps=24, under=1, twist=-0.20, sharp=2.4, gap=0.0018)
    # Tercera capa, corta: rompe la caída bajo la nuca con puntas que se vuelven hacia fuera.
    for k, phi in enumerate((-122, -167, 168, 141)):
        end = 1.352 + 0.032 * math.sin(k * 2.3 + 0.4)
        h.clump(guide(phi, end, 0.029, 0.030, 0.038, 0.026, 1 if k % 2 else -1, n=4), 0.0340, 0.0080, ["crimson"], back_weights, _radial, n=3, split=0.45, spread=0.50, ragged=0.32, steps=20, under=1, twist=0.20, sharp=2.4, gap=0.0018)


def _front_locks(h):
    """Rizos largos: el derecho cae por delante del hombro; el izquierdo sale de detrás de la oreja (ceniza y púrpura)."""
    H = on_head
    R = _root
    out_r = lambda p: _radial(p) + Vector((-0.10, -0.55 * cg.smoothstep(1.52, 1.40, p.z), 0))
    out_l = lambda p: _radial(p) + Vector((0.10, -0.55 * cg.smoothstep(1.45, 1.36, p.z), 0))
    V = Vector
    h.clump([R(-92), H(-93, 1.672, 0.016), H(-99, 1.612, 0.030), H(-101, 1.540, 0.034), V((-0.142, 0.034, 1.466)), V((-0.154, -0.002, 1.404)), V((-0.168, -0.046, 1.338)), V((-0.158, -0.084, 1.266)),
             V((-0.146, -0.102, 1.195)), V((-0.158, -0.102, 1.130)), V((-0.174, -0.094, 1.092))],
            0.0280, 0.0075, ["violet"], side_weights(-1, h.rest, True), out_r, n=3, split=0.48, spread=0.15, ragged=0.22, steps=26, across=3, twist=0.40, lower=0.075, gap=0.0040)
    h.clump([R(-80), H(-81, 1.678, 0.018), H(-87, 1.636, 0.027), H(-95, 1.588, 0.033), H(-98, 1.536, 0.034), H(-96, 1.488, 0.028), V((-0.104, 0.002, 1.440)), V((-0.092, -0.022, 1.402)), V((-0.080, -0.036, 1.376))],
            0.0290, 0.0075, ["crimson"], side_weights(-1, h.rest, True), out_r, split=0.55, spread=0.0, steps=24, twist=0.30, lower=0.080, gap=0.0040, sharp=2.2, tips=[(1.0, -0.35, 1.00), (1.2, 0.30, 0.86)])
    # Derecho: ancho a la altura de la mejilla, entra en el cuello y vuelve a salir sobre el pecho.
    h.clump([R(-79, 0.008), H(-80, 1.680, 0.024), H(-86, 1.638, 0.037), H(-93, 1.585, 0.047), H(-94, 1.528, 0.050), V((-0.139, -0.012, 1.466)), V((-0.128, -0.052, 1.408)), V((-0.130, -0.090, 1.346)),
             V((-0.112, -0.116, 1.285)), V((-0.092, -0.126, 1.222)), V((-0.098, -0.128, 1.160)), V((-0.120, -0.120, 1.104)), V((-0.114, -0.118, 1.066))],
            0.0370, 0.0095, ["crimson"], side_weights(-1, h.rest, True), out_r, n=4, split=0.46, spread=0.10, ragged=0.24, wave=0.005, steps=32, twist=0.40, lower=0.075, gap=0.0040)
    # Mechones medianos del lado derecho: puntas que salen hacia fuera a la altura del hombro.
    h.clump([R(-88, 0.010), H(-90, 1.680, 0.027), H(-97, 1.636, 0.043), H(-104, 1.580, 0.054), H(-107, 1.520, 0.058), V((-0.162, 0.044, 1.462)), V((-0.168, 0.042, 1.412)), V((-0.184, 0.034, 1.366)), V((-0.216, 0.026, 1.334))],
            0.0280, 0.0085, ["crimson"], side_weights(-1, h.rest), _radial, n=3, split=0.50, spread=0.20, ragged=0.24, steps=24, twist=0.30, lower=0.090, gap=0.0040, sharp=2.4)
    # Izquierdo: ceniza, por detrás de la oreja y hacia delante.
    h.clump([R(97), H(98, 1.678, 0.018), H(105, 1.634, 0.028), H(116, 1.578, 0.032), H(122, 1.520, 0.030), V((0.110, 0.066, 1.452)), V((0.124, 0.024, 1.402)), V((0.136, -0.040, 1.352)),
             V((0.124, -0.094, 1.292)), V((0.104, -0.118, 1.228)), V((0.112, -0.122, 1.165)), V((0.130, -0.114, 1.110)), V((0.124, -0.112, 1.074))],
            0.0300, 0.0080, ["crimson", "ash", "violet"], side_weights(1, h.rest, True), out_l, n=3, split=0.46, spread=0.10, ragged=0.20, wave=0.005, steps=34, twist=-0.10, lower=0.075, gap=0.0040)
    # Lado izquierdo alto: del remolino, por encima de la oreja, hacia la nuca y fuera.
    h.clump([R(84, 0.010), H(85, 1.681, 0.025), H(88, 1.642, 0.035), H(92, 1.606, 0.040), H(100, 1.574, 0.043), H(113, 1.545, 0.047), H(125, 1.502, 0.051), falling(127, 1.440, 0.042), falling(121, 1.388, 0.054), falling(112, 1.346, 0.082)],
            0.0340, 0.0085, ["crimson"], back_weights, _radial, n=3, split=0.52, spread=0.25, ragged=0.22, steps=26, twist=-0.20, sharp=2.4)


def _cowlick(h):
    """Pelitos del remolino (hueso hair_top_01)."""
    V = Vector
    top = lambda p: {"head": 1.0 - cg.smoothstep(1.695, 1.712, p.z), "hair_top_01": cg.smoothstep(1.695, 1.712, p.z)}
    o = WHORL + V((0, 0, 0.006))
    for d, w in (([(0, 0, 0), (-0.016, -0.006, 0.017), (-0.040, -0.016, 0.018), (-0.058, -0.028, 0.004)], 0.0026), ([(0, 0, 0), (0.014, -0.008, 0.013), (0.034, -0.022, 0.010), (0.046, -0.036, -0.004)], 0.0022)):
        h.strand([o + V(q) for q in d], w, "crimson", top, lambda p: V((0, -0.2, 1)), steps=14, thick=0.0018, grow=0.15, fall=0.3, v=lambda t: 0.25 + 0.6 * t)


def build(_surface=None, push=None, rest=None, extras=None):
    """Devuelve el objeto del pelo. `extras(hair)`: adornos (rosas) en la misma malla."""
    h = Hair(push, rest)
    shells = set(_scalp(h))
    _back(h)
    _bangs(h)
    _front_locks(h)
    _cowlick(h)
    locks = len(h.b.bm.verts)
    if extras is not None:
        extras(h)
    bmesh.ops.recalc_face_normals(h.b.bm, faces=[f for f in h.b.bm.faces if f not in shells])
    obj = h.b.to_object("hair")
    # Marca de mechón: `alba.py` mezcla sus normales con las del volumen del peinado (sombras amplias, no de cada hebra).
    mark = obj.data.attributes.new(LOCK, "FLOAT", "POINT")
    mark.data.foreach_set("value", [1.0 if i < locks else 0.0 for i in range(len(obj.data.vertices))])
    build.front = h.front
    return obj
