"""Manos de Alba al aire: palma, dedos finos y pulgar fundidos en una sola superficie suave, con uñas.

Cada mano se define como un volumen (huesos con grosor que se funden entre sí) y se convierte en malla con una rejilla fina.
Usa las mismas articulaciones que el cuerpo común (`body.finger_joints`), así que los huesos y las animaciones no cambian.
"""

import math

import bmesh
import numpy as np
from mathutils import Vector

import alba_cloth_paint as cp
import body as bd
import cage as cg
import common as c

STEP = 0.0026             # lado de la rejilla
WRIST = 0.462             # distancia desde el hombro a la que empieza la mano (dentro del puño)
# Dedo: (hueso, radios en la base, las dos articulaciones y la punta, cuánto se alarga la yema).
FINGERS = {
    "index": ("index", (0.0078, 0.0071, 0.0064, 0.0046), 0.0070), "middle": ("middle", (0.0080, 0.0073, 0.0066, 0.0048), 0.0075),
    "ring": ("middle", (0.0076, 0.0069, 0.0062, 0.0045), 0.0070), "pinky": ("middle", (0.0067, 0.0060, 0.0053, 0.0039), 0.0060),
    "thumb": ("thumb", (0.0118, 0.0094, 0.0083, 0.0058), 0.0045)}


def arm_table(rows):
    """Tabla del brazo hasta la muñeca: la mano va aparte."""
    return [r for r in rows if r[0] < 0.49] + [(0.494, 0.0200, 0.0145, 0.0145, 2.2)]


def _chain(joints, name):
    pts = [Vector(q) for q in joints[name]]
    pts[3] = pts[3] + (pts[3] - pts[2]).normalized() * FINGERS[name][2]
    return pts


def _bone(P, a, b, ra, rb, front, narrow=1.0):
    """Distancia a un hueso con grosor de `a` a `b`; `narrow` lo estrecha a lo ancho de la mano."""
    a, b = np.array(a), np.array(b)
    d = b - a
    t = np.clip(((P - a) @ d) / (d @ d), 0, 1)
    v = P - (a + t[..., None] * d)
    if narrow != 1.0:
        k = v @ front
        v = v + (k * (1 / narrow - 1))[..., None] * front
    return np.sqrt((v * v).sum(-1)) - (ra + (rb - ra) * t)


def _melt(a, b, k):
    """Unión suave de dos volúmenes."""
    h = np.clip(0.5 + 0.5 * (b - a) / k, 0, 1)
    return b + (a - b) * h - k * h * (1 - h)


class _Hand:
    def __init__(self, p, sx):
        self.sx, self.p = sx, p
        self.joints = bd.finger_joints(p, sx)
        d, front, palm, kn = bd.hand_frame(p, sx)
        self.d, self.front, self.palm, self.kn = d, front, palm, kn
        self.f = np.array(front)
        pts = bd.arm_points(p, sx)
        self.w0 = cg.polyline_point(pts, WRIST - 0.004)[0]
        self.w1 = cg.polyline_point(pts, 0.500)[0]
        self.chains = {n: _chain(self.joints, n) for n in FINGERS}

    def volume(self, P):
        """Distancia con signo a la mano en los puntos `P` (…, 3)."""
        f, d, front, palm = self.f, self.d, self.front, self.palm
        body = _bone(P, self.w0, self.w1, 0.0158, 0.0152, f, 1.32)
        for n, off in (("index", 0.0125), ("middle", 0.0040), ("ring", -0.0045), ("pinky", -0.0120)):
            k = self.chains[n][0]
            body = _melt(body, _bone(P, self.w1 + front * off + d * 0.004, k - d * 0.004, 0.0118, 0.0098 if n != "pinky" else 0.0086, f), 0.0075)
        t0, t1 = self.chains["thumb"][:2]
        body = _melt(body, _bone(P, t0 + d * 0.004 - front * 0.004, t0.lerp(t1, 0.75), 0.0132, 0.0100, f), 0.0100)                       # base del pulgar
        body = _melt(body, _bone(P, self.w1 - front * 0.0125 + palm * 0.003 + d * 0.006, self.chains["pinky"][0] - d * 0.022 + palm * 0.002, 0.0110, 0.0096, f), 0.0090)
        body = _melt(body, _bone(P, t0.lerp(t1, 0.55), self.chains["index"][0] - d * 0.020, 0.0066, 0.0070, f), 0.0110)                     # entre pulgar e índice
        out = None
        for n, (_bone_name, r, _e) in FINGERS.items():
            q = self.chains[n]
            tube = _bone(P, q[0], q[1], r[0], r[1], f, 0.93)
            tube = np.minimum(tube, _bone(P, q[1], q[2], r[1], r[2], f, 0.93))
            tube = np.minimum(tube, _bone(P, q[2], q[3] - (q[3] - q[2]).normalized() * r[3], r[2], r[3], f, 0.95))
            whole = _melt(body, tube, 0.0095 if n == "thumb" else 0.0052)
            out = whole if out is None else np.minimum(out, whole)
        return out

    def mesh(self):
        """(vértices, caras) de la superficie: un vértice por celda que cruza y un cuadrilátero por arista que cambia de signo."""
        A = np.array([self.d, self.front, self.palm])                          # ejes de la rejilla
        lo, hi = np.array([-0.118, -0.047, -0.030]), np.array([0.082, 0.062, 0.050])
        n = np.ceil((hi - lo) / STEP).astype(int) + 1
        g = np.stack(np.meshgrid(*[lo[k] + STEP * np.arange(n[k]) for k in range(3)], indexing="ij"), -1)
        kn = np.array(self.kn)
        V = self.volume(g @ A + kn)
        inside = V < 0
        cell = np.zeros(tuple(n - 1), np.int32)
        total, count = np.zeros(tuple(n - 1) + (3,)), np.zeros(tuple(n - 1))
        corner = lambda i, j, k: tuple(slice(o, m - 1 + o) for o, m in zip((i, j, k), n))
        for a, b in [(p, q) for p in np.ndindex(2, 2, 2) for q in np.ndindex(2, 2, 2) if sum(q) - sum(p) == 1 and all(y >= x for x, y in zip(p, q))]:
            va, vb = V[corner(*a)], V[corner(*b)]
            cross = (va < 0) != (vb < 0)
            t = np.where(cross, va / np.where(cross, va - vb, 1), 0)
            for k in range(3):
                total[..., k] += np.where(cross, a[k] + (b[k] - a[k]) * t, 0)
            count += cross
        used = count > 0
        idx = np.argwhere(used)
        cell[used] = np.arange(len(idx))
        X = lo + STEP * (idx + total[used] / count[used][:, None])
        faces = []
        for ax in range(3):
            u, v = [(1, 2), (2, 0), (0, 1)][ax]
            sl0, sl1 = [slice(None)] * 3, [slice(None)] * 3
            sl0[ax], sl1[ax] = slice(0, -1), slice(1, None)
            a, b = inside[tuple(sl0)], inside[tuple(sl1)]
            for q in np.argwhere(a != b):
                if q[u] == 0 or q[v] == 0 or q[u] >= n[u] - 1 or q[v] >= n[v] - 1:
                    continue
                ring = []
                for du, dv in ((0, 0), (1, 0), (1, 1), (0, 1)):
                    r = q.copy()
                    r[u] -= du
                    r[v] -= dv
                    ring.append(int(cell[tuple(r)]))
                faces.append(ring if a[tuple(q)] else ring[::-1])
        # Reparte los vértices por la superficie y los vuelve a apoyar en ella.
        F = np.array(faces)
        if np.linalg.det(A) < 0:                                               # la otra mano es el reflejo: se da la vuelta a las caras
            F = F[:, ::-1]
            faces = F.tolist()
        links = np.unique(np.sort(np.concatenate([F[:, [k, (k + 1) % 4]] for k in range(4)]), axis=1), axis=0)
        deg = np.bincount(links.ravel(), minlength=len(X))[:, None]
        P = X @ A + kn
        e = 0.0004
        for it in range(8):
            S = np.zeros_like(P)
            np.add.at(S, links[:, 0], P[links[:, 1]])
            np.add.at(S, links[:, 1], P[links[:, 0]])
            P = P * 0.45 + S / deg * 0.55
            for _ in range(2):
                f0 = self.volume(P)
                grad = np.stack([(self.volume(P + np.eye(3)[k] * e) - f0) / e for k in range(3)], 1)
                P = P - grad * (f0 / np.maximum((grad ** 2).sum(1), 0.25))[:, None]
        return P, faces

    def weights(self, q):
        s = "l" if self.sx > 0 else "r"
        along = 0.500 + (Vector(q) - self.w1).dot(self.d)
        if along < 0.515:                                                      # la muñeca se dobla igual que el puño que la rodea
            return bd.arm_weights(along, self.p, self.sx)
        best, name = 1.0, None
        P = np.array(q)
        for n, (_b, r, _e) in FINGERS.items():
            c_ = self.chains[n]
            dist = min(float(_bone(P, c_[k], c_[k + 1], r[k], r[k + 1], self.f)) for k in range(3))
            if dist < best:
                best, name = dist, n
        hand = {f"hand_{s}": 1.0}
        if best > 0.0065:
            return hand
        c_ = self.chains[name]
        bones = [f"{FINGERS[name][0]}_0{k}_{s}" for k in (1, 2, 3)]
        along = lambda k: (q - c_[k]).dot((c_[k + 1] - c_[k]).normalized())
        thumb = name == "thumb"
        on = cg.smoothstep(-0.004, 0.018, along(0)) if thumb else cg.smoothstep(-0.0065, 0.0065, along(0))
        on *= cg.smoothstep(0.0065, 0.0025, best)
        k2, k3 = cg.smoothstep(-0.0050, 0.0050, along(1)), cg.smoothstep(-0.0045, 0.0045, along(2))
        out = {hand_name: v for hand_name, v in ((f"hand_{s}", 1 - on), (bones[0], on * (1 - k2)), (bones[1], on * k2 * (1 - k3)), (bones[2], on * k2 * k3)) if v > 1e-4}
        return out

    def uv(self, q, back):
        r = q - self.kn
        a = 0.5 * min(max((r.dot(self.front) + 0.060) / 0.120, 0.01), 0.99) + (0.0 if back else 0.5)
        return cp.ATLAS.uv("hand", a, (r.dot(self.d) + 0.100) / 0.190)


def _nail(b, hand, name):
    """Uña: plaquita curva sobre la yema."""
    q = hand.chains[name]
    tan = (q[3] - q[2]).normalized()
    r = FINGERS[name][1][3]
    if name == "thumb":
        side = tan.cross(hand.front.cross(tan)).normalized()
        up = (hand.front * 0.72 - hand.palm * 0.70)
    else:
        up = -hand.palm
    up = (up - tan * up.dot(tan)).normalized()
    side = tan.cross(up)
    ln, wide = r * 1.75, math.radians(50)
    rows, cols = 7, 7
    grid = []
    for i in range(rows):
        v = i / (rows - 1)
        row = []
        for j in range(cols):
            u = -1 + 2 * j / (cols - 1)
            # Redondeada en la punta y en la base.
            w = wide * (1 - 0.30 * abs(2 * v - 1) ** 3)
            o = q[3] - tan * (ln * (1.0 - v) + 0.42 * r) + tan * (0.10 * ln * (1 - u * u) * (2 * v - 1))
            d = up * math.cos(u * w) + side * math.sin(u * w)
            lo, hi = 0.0, 0.016
            for _ in range(14):                                # apoya la uña en la superficie
                m = (lo + hi) / 2
                if hand.volume(np.array([tuple(o + d * m)]))[0] < 0:
                    lo = m
                else:
                    hi = m
            lift = 0.0005 * (1 - max(abs(u), abs(2 * v - 1)) ** 4) + 0.0002 * v
            row.append((o + d * (lo + lift), (0.5 + 0.48 * u, 0.02 + 0.96 * v)))
        grid.append(row)
    V = [[b.vert(p, hand.weights(q[3] - tan * 0.004)) for p, _t in r_] for r_ in grid]
    for i in range(rows - 1):
        for j in range(cols - 1):
            ids = [(i, j), (i, j + 1), (i + 1, j + 1), (i + 1, j)]
            f = [V[x][y] for x, y in ids]
            t = [cp.ATLAS.uv("nail", *grid[x][y][1]) for x, y in ids]
            n = (f[1].co - f[0].co).cross(f[2].co - f[0].co)
            if n.dot(up) < 0:
                f, t = f[::-1], t[::-1]
            b.face(f, c.SKIN, 1.0, uvs=t)


def hands(p):
    """Las dos manos en un objeto, con pesos y UV."""
    b = c.Builder()
    for sx in (1, -1):
        h = _Hand(p, sx)
        P, faces = h.mesh()
        pts = [Vector(q) for q in P]
        verts = [b.vert(q, h.weights(q)) for q in pts]
        for f in faces:
            n = (pts[f[1]] - pts[f[0]]).cross(pts[f[2]] - pts[f[0]]) + (pts[f[2]] - pts[f[0]]).cross(pts[f[3]] - pts[f[0]])
            back = n.dot(h.palm) < 0
            b.face([verts[k] for k in f], c.SKIN, 1.0, uvs=[h.uv(pts[k], back) for k in f])
        # La muñeca queda abierta dentro del puño: sobra la tapa.
        cut = [f for f in b.bm.faces if all((v.co - h.w0).dot(h.d) < 0.0 and (v.co - h.kn).length < 0.2 for v in f.verts)]
        bmesh.ops.delete(b.bm, geom=cut, context="FACES")
        for name in FINGERS:
            _nail(b, h, name)
    return b.to_object("hands")
