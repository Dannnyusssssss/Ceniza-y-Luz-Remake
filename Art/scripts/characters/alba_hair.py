"""Pelo de Alba: masas de malla con textura pintada (`alba_hair_paint.py`) que nacen de un remolino adelantado.

Los mechones de delante (`Hair.leaf`) son hojas dadas por sus dos bordes (tabla en `alba_hair_front.py`): arcos que barren la frente
de izquierda a derecha, puntas entre los ojos y mechones que se curvan en "C" hacia las mejillas. La melena (`Hair.clump`)
sigue curvas guía: arriba es una lámina lisa y abajo se abre en puntas de distinto largo; carmesí por fuera, púrpura y
ceniza por dentro, con hebras finas sueltas. Usa las cadenas de huesos de siempre (hair_side_*, hair_back_*, hair_top_01).
"""

import math

import bmesh
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

import alba_hair_front as front_locks
import alba_head as ah
import alba_hair_paint as hp
import cage as cg
import common as c

HEART = Vector((0.0, 0.020, 1.570))          # centro del peinado
REGION = {"crimson": c.HAIR, "violet": c.PANTS, "ash": c.EYES, "fade": c.HAIR}
RING_Z = 1.634          # altura del anillo de brillo en la cabeza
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


class _Shell:
    """Radio de la cabeza visto desde el centro del peinado, por dirección: ángulo (0 delante, + hacia su izquierda) y elevación."""

    A, E = np.linspace(-180, 180, 181), np.linspace(-66, 90, 121)

    def __init__(self):
        zs = np.linspace(ah.CHIN_Z, ah.TOP_Z - 1e-5, 900)
        self.t = np.zeros((len(self.E), len(self.A)))
        for j, a in enumerate(self.A):
            p = np.array([tuple(ah._surface(float(a), float(z)) - HEART) for z in zs])
            el = np.degrees(np.arctan2(p[:, 2], np.hypot(p[:, 0], p[:, 1])))
            self.t[:, j] = np.interp(self.E, el, np.linalg.norm(p, axis=1))
        self.t[-1] = ah.TOP_Z - HEART.z

    def radius(self, d):
        a = math.degrees(math.atan2(d.x, -d.y))
        e = math.degrees(math.asin(max(min(d.z / d.length, 1.0), -1.0)))
        x, y = (a + 180) / 2.0, min(max((e + 66) / 1.3, 0.0), 119.999)
        i, j = int(y), min(int(x), 179)
        fy, fx = y - i, x - j
        t = self.t
        return (t[i, j] * (1 - fx) + t[i, j + 1] * fx) * (1 - fy) + (t[i + 1, j] * (1 - fx) + t[i + 1, j + 1] * fx) * fy


_shell = _Shell()


def shell(a, e, off=0.0):
    """Punto a `off` de la cabeza en una dirección: ángulo y elevación en grados."""
    a, e = math.radians(a), math.radians(e)
    d = Vector((math.sin(a) * math.cos(e), -math.cos(a) * math.cos(e), math.sin(e)))
    return HEART + d * (_shell.radius(d) + off)


WHORL = shell(4.0, 57.0, 0.011)              # remolino: adelantado, de ahí salen todos los mechones


FALL = [  # (z, y del centro, semiancho, fondo detrás)
    (1.560, 0.0220, 0.1300, 0.1490), (1.500, 0.0280, 0.1390, 0.1490), (1.420, 0.0460, 0.1500, 0.1340), (1.340, 0.0660, 0.1670, 0.1110),
    (1.260, 0.0800, 0.1830, 0.1010), (1.180, 0.0880, 0.1950, 0.1000), (1.100, 0.0940, 0.2050, 0.1040), (1.020, 0.0980, 0.2130, 0.1110), (0.920, 0.1020, 0.2200, 0.1190),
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
        raise_ = np.array([0.0012 * i + 0.0006 * rng.uniform(0, 1) for i in range(n)]) if n > 1 else np.zeros(1)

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
        for _ in range(12):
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
        # El mechón se aparta casi entero, no solo el borde que toca: así no se dobla sobre sí mismo al pasar por el hombro.
        size = np.linalg.norm(D, axis=3)
        for r in range(rows):
            for i in range(n):
                who = (np.unravel_index(size[:, r].argmax(), (n, cols)) if r <= k0 else (i, size[i, r].argmax()))
                D[i, r] = D[i, r] * 0.25 + D[who[0], r, who[1]] * 0.75 if r > k0 else D[i, r]
            if r <= k0:
                D[:, r] = D[:, r] * 0.25 + D[who[0], r, who[1]].copy() * 0.75
        for _ in range(8):                           # y a lo largo: el empuje entra y sale poco a poco, sin escalones en el borde
            B = np.concatenate([D[:, :1], D[:, :-1]], 1) * 0.25 + D * 0.5 + np.concatenate([D[:, 1:], D[:, -1:]], 1) * 0.25
            D = np.where((np.linalg.norm(B, axis=3) > np.linalg.norm(D, axis=3))[..., None], B, D)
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
                    air, far = 0.0017 + (max(clear, 0.0017) - 0.0017) * low, 0.020 + (window - 0.020) * low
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

    def leaf(self, left, right, off, thick, kind="crimson", tone=1.0, steps=26, across=6, weights=None, shadow=True, gap=0.0008, v=None):
        """Mechón con forma de hoja dado por sus dos bordes, [(ángulo, elevación)] de la raíz a la punta, y su separación de la
        cabeza en cada punto: sigue la curva del cráneo, algo abombado, y acaba en punta."""
        b, weights = self.b, weights or HEAD
        A, B = ([shell(a, e, o) for (a, e), o in zip(q, off)] for q in (left, right))
        gaps = [Vector((o, 0, 0)) for o in off]
        ts = _samples(lambda t: (_catmull(A, t) + _catmull(B, t)) / 2, steps)
        S = [-1 + 2 * k / across for k in range(across + 1)] + [1 - k for k in range(3)]
        m, rows = len(S), len(ts)
        P, Q = np.zeros((1, rows, m, 3)), np.zeros((1, rows, 3))
        for r, t in enumerate(ts):
            pl, pr, o = _catmull(A, t), _catmull(B, t), _catmull(gaps, t).x
            w = (pr - pl).length / 2
            full = min(thick, 0.45 * w)
            for j, s in enumerate(S):
                d = pl.lerp(pr, (s + 1) / 2) - HEART
                h = full * (1 - abs(s) ** 2.3) if j <= across else -0.0006 - 0.30 * full * (1 - s * s)
                d.normalize()
                P[0, r, j] = tuple(HEART + d * (_shell.radius(d) + o + h))
            Q[0, r] = P[0, r, across // 2]
        self._stack(P, Q, across, gap, _radial, 0.018)
        strip, reg = self.strip(kind), REGION[kind]
        fv = v or self._ring(ts, [Vector(q) for q in Q[0]])
        turn = -1 if self.count[kind] % 2 else 1
        w = [weights(Vector(q)) for q in Q[0]]
        V = [[b.vert(Vector(P[0, r, j]), w[r]) for j in range(m)] for r in range(rows - 1)]
        tip = b.vert(Vector(Q[0, -1]), w[-1])
        uv = lambda j, r: hp.strip_uv(strip, turn * S[j], fv(ts[r]))
        for r in range(rows - 1):
            for j in range(m):
                k = (j + 1) % m
                sh = tone if j < across else (0.80 if j in (across, m - 1) else 0.58) * tone
                if r == rows - 2:
                    if j not in (across, m - 1):
                        b.face((V[r][j], V[r][k], tip), reg, sh, uvs=[uv(j, r), uv(k, r), hp.strip_uv(strip, 0, fv(1.0))])
                    continue
                b.face((V[r][j], V[r][k], V[r + 1][k], V[r + 1][j]), reg, sh, uvs=[uv(j, r), uv(k, r), uv(k, r + 1), uv(j, r + 1)])
        b.face(V[0][::-1], reg, 0.5 * tone, uvs=[hp.strip_uv(strip, 0, 0.0)] * m)
        if shadow:
            self.front.append([Vector(q) for q in P[0, :, 0]] + [Vector(q) for q in P[0, ::-1, across]])

    def strand(self, guide, half, kind="crimson", weights=None, outward=None, steps=20, thick=0.0026, grow=0.22, fall=0.45, shadow=False, v=None, curve=None, window=0.018):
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
            hit = tree.ray_cast(p + d * window, -d, window + 0.0015)[0]
            if hit is not None:
                lift[i] = max(0.0, (hit - p).dot(d) + 0.0015)
        for _ in range(8):
            lift = np.maximum(lift, np.convolve(np.pad(lift, 1, mode="edge"), [0.25, 0.5, 0.25], mode="valid"))
        # Las hebras de la melena nacen metidas en el pelo y salen poco a poco: sin punta suelta en la raíz.
        sink = [0.0075 * (1 - cg.smoothstep(0.0, 0.14, t)) if window > 0.02 else 0.0 for t in ts]
        pts = [p + _radial(p) * float(k - s) for p, k, s in zip(pts, lift, sink)]
        strip, reg = self.strip(kind), REGION[kind]
        fv = v or self._ring(ts, pts)
        S = (-1, 0, 1, 0)
        bind = [weights(p) for p in pts]
        for _ in range(6):                              # pesos suaves a lo largo: la hebra se dobla en curva
            bind = [_mix((bind[max(i - 1, 0)], 0.25), (bind[i], 0.5), (bind[min(i + 1, len(bind) - 1)], 0.25)) for i in range(len(bind))]
        rings = []
        for i, (t, p) in enumerate(zip(ts, pts)):
            if i == len(ts) - 1:
                rings.append([b.vert(p, bind[i])])
                break
            tan = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized()
            nn = Vector(outward(p))
            nn = (nn - tan * nn.dot(tan)).normalized()
            a = tan.cross(nn)
            w = half * min(0.06 + 0.94 * t / grow, 1.0) * max(1 - max(t - fall, 0) / (1 - fall), 0.0) ** 0.8
            th = min(thick, w)
            rings.append([b.vert(p + a * (s * w) + nn * h, bind[i]) for s, h in zip(S, (0.0, th * 0.7, 0.0, -th * 0.4))])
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


FORWARD = lambda p: _radial(p) + Vector((0, -0.35, 0.10))


def _front(h):
    """Flequillo y mechones de las sienes, de la tabla."""
    # Relleno oscuro de la sien izquierda: entre dos mechones se ve pelo, no piel.
    h.leaf([(10, 50), (20, 40), (27, 25), (34, 11), (53, -4), (66, -16)], [(44, 50), (74, 40), (84, 22), (82, 6), (76, -6), (68, -16)], [0.009, 0.010, 0.010, 0.010, 0.009, 0.0075], 0.003, tone=0.66, shadow=False)
    for _name, kind, tone, thick, off, left, right in front_locks.LOCKS:
        h.leaf(left, right, off, thick, kind, tone)
    for _name, half, off, line in front_locks.STRANDS:
        h.strand([shell(a, e, o) for (a, e), o in zip(line, off)], half, outward=FORWARD, shadow=True, grow=0.30, thick=0.0012, v=lambda t: 0.30 + 0.62 * t)


def arc(a, e, o0, o1, n=6):
    """Del remolino a una dirección por el camino más corto sobre la cabeza."""
    unit = lambda x, y: Vector((math.sin(math.radians(x)) * math.cos(math.radians(y)), -math.cos(math.radians(x)) * math.cos(math.radians(y)), math.sin(math.radians(y))))
    d0, d1 = unit(4.0, 57.0), unit(a, e)
    w = math.acos(max(min(d0.dot(d1), 1.0), -1.0))
    out = []
    for k in range(n):
        t = k / (n - 1)
        d = (d0 * math.sin((1 - t) * w) + d1 * math.sin(t * w)) / math.sin(w)
        o = o0 + (o1 - o0) * cg.smoothstep(0.0, 0.62, t)
        out.append(HEART + d.normalized() * (_shell.radius(d) + o))
    return out


def _back(h):
    """Melena: del remolino, por encima de la cabeza, a la cadera, en capas que se siguen en ondas grandes."""

    def guide(phi, end, off, sway, flare, lift=0.0, flick=1, inner=False, n=7):
        a = math.radians(phi)
        rad = Vector((math.sin(a), -math.cos(a), 0.0))
        tangent = Vector((math.cos(a), math.sin(a), 0.0))

        def wave(z, shift=0.0):
            return math.sin((1.45 - z) * 13.0 + math.radians(phi) * 1.15 + shift) * cg.smoothstep(1.47, 1.22, z)

        top = arc(phi, 14.0, 0.013 + lift * 0.4, 0.031 + lift)
        pts = top + [shell(phi, -8.0, 0.034 + lift), shell(phi, -24.0, 0.034 + lift)]
        for i, z in enumerate(np.linspace(1.435, end, n)):
            p = falling(phi, z, off + flare * (i / (n - 1)) ** 2.2)
            pts.append(p + tangent * (wave(z) * sway) + rad * (wave(z, 1.3) * sway * 0.35))
        last = pts[-1]
        pts.append(last + rad * 0.020 + tangent * (0.030 * flick) + Vector((0, 0, -0.036)))
        return pts[4:] if inner else pts

    # Interior púrpura y ceniza.
    for k, phi in enumerate((-127, -143, -161, 178, 153, 128)):          # por detrás de las orejas
        h.clump(guide(phi, 1.000 + 0.05 * (abs(phi) < 130), -0.030 - 0.008 * (k % 2), 0.034, 0.014, -0.022, 1 if k % 2 else -1, True), 0.050, 0.0060, ["violet"] if k < 5 else ["ash"], back_weights, _radial, n=2,
                split=0.52, spread=0.20, ragged=0.20, steps=46, across=6, under=4, sharp=2.2, tone=0.92, v=lambda t: 0.24 + 0.76 * t, fan=0, gap=0.0040)
    # Fondo carmesí en sombra: si la capa de encima se abre, detrás hay pelo del mismo color.
    for phi in (-130, 130, 154, -154, 180):
        h.clump(guide(phi, 1.330, -0.006, 0.030, 0.0, -0.012, 1, True), 0.0560, 0.0050, ["crimson"], back_weights, _radial, n=2, split=0.70, spread=0.10, ragged=0.20, steps=36, across=6, under=4, sharp=2.0, gap=0.0018, tone=0.70)
    # Capa principal, larga.
    for k, phi in enumerate((-106, -131, -156, 179, 154, 129)):
        side = abs(abs(phi) - 180) / 76
        end = 1.000 + 0.080 * side ** 1.5 + 0.026 * math.sin(k * 2.1)
        h.clump(guide(phi, end, 0.000, 0.058, 0.032, 0.0, 1 if k % 2 else -1), 0.0580, 0.0095, ["crimson"], back_weights, _radial, n=3, split=0.50, spread=0.30, ragged=0.22, wave=0.004, steps=42, across=8, under=1, sharp=2.4, gap=0.0018)
    # Segunda capa, a media espalda.
    for k, phi in enumerate((-118, -144, -169, 167, 142, 118)):
        end = 1.165 + 0.050 * math.sin(k * 1.9 + 0.6)
        h.clump(guide(phi, end, 0.015, 0.054, 0.036, 0.012, -1 if k % 2 else 1), 0.0450, 0.0090, ["crimson"], back_weights, _radial, n=2, split=0.54, spread=0.30, ragged=0.26, wave=0.004, steps=38, across=7, under=1, sharp=2.3, gap=0.0018)
    # Tercera capa, corta: rompe la caída bajo la nuca con puntas que se vuelven hacia fuera.
    for k, phi in enumerate((-128, -160, 172, 146)):
        end = 1.345 + 0.030 * math.sin(k * 2.3 + 0.4)
        h.clump(guide(phi, end, 0.029, 0.034, 0.036, 0.024, 1 if k % 2 else -1, n=4), 0.0370, 0.0085, ["crimson"], back_weights, _radial, n=2, split=0.58, spread=0.35, ragged=0.30, steps=32, across=6, under=1, sharp=2.3, gap=0.0018)


def _inner_locks(h):
    """Mechones largos de dentro: púrpura a los dos lados, por detrás de las orejas, y ceniza saliendo de detrás de la izquierda. Van antes que la melena, que los tapa."""
    V, S = Vector, shell
    out_r = lambda p: _radial(p) + Vector((-0.10, -0.55 * cg.smoothstep(1.52, 1.40, p.z), 0))
    out_l = lambda p: _radial(p) + Vector((0.10, -0.55 * cg.smoothstep(1.45, 1.36, p.z), 0))
    h.clump(arc(-108, 14, 0.010, 0.012)[4:] + [S(-114, -6, 0.013), S(-119, -24, 0.014), V((-0.090, 0.054, 1.462)), V((-0.086, 0.010, 1.412)), V((-0.079, -0.050, 1.352)), V((-0.068, -0.092, 1.285)), V((-0.054, -0.116, 1.225)), V((-0.060, -0.122, 1.170)),
                                                    V((-0.080, -0.118, 1.122))],
            0.0300, 0.0070, ["violet"], side_weights(-1, h.rest, True), out_r, n=2, split=0.55, spread=0.05, ragged=0.24, steps=60, across=7, under=7, lower=0.080, gap=0.0040, sharp=2.2)
    h.clump(arc(108, 14, 0.010, 0.012)[4:] + [S(118, -6, 0.013), S(126, -24, 0.014), V((0.090, 0.076, 1.462)), V((0.096, 0.046, 1.412)), V((0.120, 0.000, 1.352)), V((0.126, -0.048, 1.292)), V((0.112, -0.086, 1.232)), V((0.116, -0.100, 1.172)),
                                                    V((0.138, -0.096, 1.122))],
            0.0360, 0.0070, ["violet"], side_weights(1, h.rest, True), out_l, n=2, split=0.55, spread=0.05, ragged=0.24, steps=60, across=7, under=7, lower=0.080, gap=0.0040, sharp=2.2)
    h.clump(arc(100, 14, 0.010, 0.013)[4:] + [S(112, 0, 0.014), S(120, -14, 0.014), S(122, -30, 0.015), V((0.092, 0.062, 1.448)), V((0.102, 0.014, 1.396)), V((0.120, -0.042, 1.344)), V((0.114, -0.092, 1.286)), V((0.093, -0.118, 1.224)),
                                                    V((0.086, -0.124, 1.162)), V((0.104, -0.118, 1.106)), V((0.128, -0.108, 1.062))],
            0.0310, 0.0080, ["ash"], side_weights(1, h.rest, True), out_l, n=3, split=0.52, spread=0.05, ragged=0.20, steps=64, across=7, under=7, lower=0.080, gap=0.0040, sharp=2.2)


def _long_locks(h):
    """Mechones largos de encima: el derecho cae ancho por delante del hombro; el izquierdo pasa por encima de la oreja y se va hacia atrás."""
    V, S = Vector, shell
    out_r = lambda p: _radial(p) + Vector((-0.10, -0.55 * cg.smoothstep(1.52, 1.40, p.z), 0))
    # Cortina principal del lado derecho: ancha a la altura de la mejilla, entra en el cuello y vuelve a salir sobre el pecho.
    h.clump(arc(-80, 14, 0.013, 0.028) + [S(-83, -6, 0.033), S(-85, -24, 0.035), V((-0.124, -0.004, 1.460)), V((-0.116, -0.046, 1.404)), V((-0.116, -0.086, 1.344)), V((-0.104, -0.114, 1.282)), V((-0.083, -0.128, 1.218)), V((-0.080, -0.130, 1.156)),
                                                    V((-0.100, -0.124, 1.098)), V((-0.126, -0.114, 1.052))],
            0.0430, 0.0090, ["crimson"], side_weights(-1, h.rest, True), out_r, n=3, split=0.55, spread=0.05, ragged=0.22, steps=66, across=8, under=8, lower=0.080, gap=0.0040, sharp=2.2)
    # Lado derecho, por fuera: baja por detrás del hombro abriéndose, sin tocar la manga.
    h.clump(arc(-98, 14, 0.013, 0.032) + [S(-104, -2, 0.038), S(-112, -14, 0.043), S(-120, -27, 0.047), falling(-123, 1.430, 0.044), falling(-118, 1.365, 0.056), falling(-113, 1.300, 0.070), falling(-110, 1.238, 0.082), falling(-108, 1.180, 0.108)],
            0.0390, 0.0085, ["crimson"], back_weights, _radial, n=2, split=0.58, spread=0.14, ragged=0.26, steps=46, across=8, sharp=2.3, gap=0.0024)
    # Lado izquierdo alto y, encima de la oreja, el que tapa la sien; los dos se van hacia la nuca.
    h.clump(arc(88, 34, 0.014, 0.032) + [S(99, 19, 0.035), S(110, 4, 0.038), S(120, -10, 0.041), S(127, -26, 0.044), falling(130, 1.430, 0.040), falling(125, 1.365, 0.050), falling(119, 1.300, 0.062), falling(116, 1.238, 0.088)],
            0.0400, 0.0085, ["crimson"], back_weights, _radial, n=2, split=0.62, spread=0.10, ragged=0.24, steps=46, across=8, sharp=2.3, gap=0.0024)
    h.clump(arc(64, 16, 0.014, 0.027) + [S(77, 3, 0.029), S(92, -5, 0.032), S(107, -13, 0.036), S(118, -26, 0.041), falling(120, 1.430, 0.036), falling(114, 1.370, 0.046), falling(109, 1.310, 0.056), falling(104, 1.250, 0.080)],
            0.0370, 0.0085, ["crimson"], back_weights, _radial, n=2, split=0.60, spread=0.10, ragged=0.24, steps=44, across=8, sharp=2.3, gap=0.0028)


def _wisps(h):
    """Hebras largas que se separan de la melena en arcos amplios y acaban en punta: dan aire a la silueta."""
    P = falling
    for start, tail, half, kind, weights in (
            ((-88, 0.036, 0.040), [P(-92, 1.440, 0.034), P(-88, 1.385, 0.074), P(-84, 1.325, 0.100), P(-88, 1.262, 0.078), P(-98, 1.205, 0.052), P(-104, 1.150, 0.078)], 0.0030, "crimson", back_weights),
            ((-108, 0.036, 0.040), [P(-112, 1.430, 0.040), P(-106, 1.360, 0.092), P(-96, 1.285, 0.118), P(-99, 1.215, 0.086), P(-110, 1.150, 0.066), P(-112, 1.085, 0.100)], 0.0034, "crimson", back_weights),
            ((-122, 0.036, 0.040), [P(-126, 1.400, 0.030), P(-118, 1.310, 0.066), P(-108, 1.225, 0.082), P(-114, 1.150, 0.056), P(-124, 1.080, 0.060), P(-120, 1.015, 0.096)], 0.0028, "violet", back_weights),
            ((104, 0.036, 0.042), [P(106, 1.440, 0.036), P(98, 1.375, 0.084), P(88, 1.305, 0.112), P(90, 1.238, 0.088), P(102, 1.180, 0.060), P(108, 1.118, 0.088)], 0.0032, "crimson", back_weights),
            ((118, 0.036, 0.042), [P(121, 1.420, 0.040), P(112, 1.340, 0.098), P(101, 1.258, 0.122), P(105, 1.185, 0.088), P(116, 1.120, 0.070), P(116, 1.052, 0.106)], 0.0030, "crimson", back_weights),
            ((132, 0.036, 0.040), [P(134, 1.390, 0.030), P(126, 1.300, 0.064), P(116, 1.212, 0.080), P(121, 1.138, 0.056), P(131, 1.072, 0.060), P(127, 1.008, 0.094)], 0.0026, "ash", back_weights)):
        phi, o0, o1 = start
        h.strand(arc(phi, 22, 0.024, o0, 7)[4:] + [shell(phi, 2, o0), shell(phi, -18, o1)] + tail, half, kind, weights, _radial, steps=44, thick=0.0022, grow=0.30, fall=0.40, curve=_bspline, window=0.032)


def _flyaways(h):
    """Hebras que se escapan junto a la cara y vuelan en curvas abiertas, a los dos lados."""
    S = shell
    for start, line, half in (((-72, 30), [S(-82, 22, 0.042), S(-92, 9, 0.074), S(-98, -6, 0.112), S(-100, -19, 0.146), S(-97, -30, 0.158)], 0.0031),
                              ((-98, 22), [S(-104, 6, 0.050), S(-108, -10, 0.086), S(-106, -25, 0.114), S(-99, -36, 0.106), S(-95, -44, 0.128)], 0.0036),
                              ((-112, 18), [S(-117, 0, 0.056), S(-119, -17, 0.096), S(-112, -31, 0.128), S(-104, -41, 0.120), S(-101, -49, 0.146)], 0.0028),
                              ((74, 34), [S(86, 25, 0.046), S(97, 12, 0.082), S(102, -2, 0.122), S(102, -14, 0.152), S(98, -23, 0.160)], 0.0031),
                              ((100, 20), [S(107, 4, 0.054), S(111, -13, 0.092), S(107, -27, 0.122), S(99, -36, 0.114), S(96, -44, 0.138)], 0.0035)):
        h.strand(arc(*start, 0.024, 0.036, 7)[4:] + line, half, "crimson", back_weights, _radial, steps=44, thick=0.0020, grow=0.30, fall=0.40, curve=_bspline, window=0.032, v=lambda t: 0.24 + 0.74 * t)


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
    _inner_locks(h)
    _back(h)
    _long_locks(h)
    _front(h)
    _wisps(h)
    _flyaways(h)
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
