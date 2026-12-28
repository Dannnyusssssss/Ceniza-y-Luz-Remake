"""Pintura de las texturas del Guardián: color, máscaras y normales, calculadas punto a punto sobre la malla.

Cada píxel sabe en qué pieza cae, por dónde va dentro de ella, su posición en el espacio y su distancia a las aristas. Con eso se pinta:
degradado por placa, facetas talladas de tamaños mezclados, brillo de cantos, sombra en las juntas, vetas, nervios de los pétalos, el
rebote cálido del núcleo y las grietas encendidas que salen de él.

Salidas (PNG): `<base>_Color` (sRGB), `<base>_Masks` (lineal: R emisivo, G translucidez, B brillo) y `<base>_Normal` (tangente, verde hacia abajo).
"""

import math
import os
import struct
import zlib

import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

from guardian_kit import unit
from paint import rgb, smooth

RAMPS = {"plate": ("#150b36", "#3b2284", "#7a54d2", "#c9b8ff"), "under": ("#0e0922", "#1a1140", "#231957", "#2f2370"), "claw": ("#2c1a5e", "#5a38a4", "#a07ee2", "#efe2ff"),
         "setting": ("#24174c", "#38276f", "#4b3890", "#5d4aa8"), "tail": ("#24154f", "#4a3096", "#8f79dc", "#e2dafe"), "young": ("#2a1a74", "#4a55d6", "#8fb4ff", "#f4fbff"),
         "petal0": ("#25185c", "#4d39ae", "#8179e6", "#dcdcff"), "petal1": ("#1b2468", "#2a5cc0", "#5aa2ee", "#dcf5ff"), "petal2": ("#444fb2", "#849ceb", "#bccffd", "#f8fcff"),
         "armor": ("#4c86cc", "#7fbcec", "#b4e0fa", "#f2fcff"), "spike": ("#231a62", "#3f4ec4", "#7f9af4", "#eaf4ff"), "void": ("#05030c",) * 4,
         "core": ("#d9731a", "#f59f2c", "#ffc857", "#ffe9ae"), "ember": ("#ffb23e", "#ffc857", "#ffc857", "#ffdc90"), "slit": ("#ffae3a", "#ffc857", "#ffe6a6", "#fff6dc")}
EDGE = {"plate": "#c4c3ff", "under": "#4a3c98", "claw": "#f1eaff", "setting": "#a894ea", "tail": "#e4e0ff", "young": "#ffffff", "petal": "#eef9ff", "armor": "#ffffff", "spike": "#f4faff"}
# Facetas pintadas: separación media (cm), cuánto se inclinan y cuánto cambia su claridad. Brillo y translucidez de base.
FACETS = {"plate": (13.0, 0.19, 0.24), "under": (13.0, 0.26, 0.30), "claw": (9.0, 0.15, 0.16), "setting": (9.0, 0.14, 0.18), "tail": (12.0, 0.17, 0.22), "young": (0, 0, 0), "petal": (17.0, 0.11, 0.13), "armor": (13.0, 0.20, 0.16),
          "spike": (10.0, 0.12, 0.15)}
GLOSS = {"plate": 0.55, "under": 0.25, "claw": 0.70, "setting": 0.65, "tail": 0.60, "young": 0.95, "petal": 0.80, "armor": 0.95, "spike": 0.85, "void": 0.0, "core": 1.0, "ember": 0.6, "slit": 0.6}
THIN = {"plate": 0.10, "under": 0.0, "claw": 0.30, "setting": 0.05, "tail": 0.35, "young": 0.80, "petal": 0.45, "armor": 0.60, "spike": 0.55, "void": 0.0, "core": 0.0, "ember": 0.0, "slit": 0.0}
WARM = ("core", "ember", "slit")


def noise(x, y, seed=0):
    """Ruido suave de 0 a 1 en el plano."""
    lattice = np.random.RandomState(seed).rand(256, 256).astype(np.float32)
    ix, iy = np.floor(x).astype(np.int64), np.floor(y).astype(np.int64)
    fx, fy = (x - ix).astype(np.float32), (y - iy).astype(np.float32)
    fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
    g = lambda a, b: lattice[(ix + a) & 255, (iy + b) & 255]
    return (g(0, 0) * (1 - fx) + g(1, 0) * fx) * (1 - fy) + (g(0, 1) * (1 - fx) + g(1, 1) * fx) * fy


def cloud(x, y, seed=0, octaves=3):
    out, amp = 0.0, 0.0
    for i in range(octaves):
        out, amp = out + noise(x * 2**i, y * 2**i, seed + i) / 2**i, amp + 1 / 2**i
    return out / amp


def gradient(stops, t):
    """Rampa de cuatro colores en 0, 0,4, 0,75 y 1."""
    cols = np.array([rgb(q) for q in stops])
    return np.stack([np.interp(t, (0, 0.4, 0.75, 1.0), cols[:, i]) for i in range(3)], axis=-1).astype(np.float32)


def over(base, color, amount):
    return base + (np.asarray(color, np.float32) - base) * np.clip(amount, 0, 1)[:, None]


class Surface:
    """Datos por píxel de la textura a partir de la malla ya empaquetada."""

    def __init__(self, stock, obj, size):
        me = obj.data
        self.size, self.stock = size, stock
        co, faces, part, side = stock.co, stock.faces, stock.part, stock.side
        n = len(faces)
        uv = np.empty(n * 6)
        me.uv_layers[0].data.foreach_get("uv", uv)
        uv = uv.reshape(n, 3, 2)
        me.calc_tangents()
        get = lambda key, w: (lambda a: (me.loops.foreach_get(key, a), a.reshape(n, 3, w))[1])(np.empty(n * 3 * w))
        no, tan, sign = get("normal", 3), get("tangent", 3), get("bitangent_sign", 1)
        param = stock.param[faces]
        chart = stock.chart
        self.co, self.faces = co, faces
        tri = np.full(size * size, -1, np.int32)
        bary = np.zeros((size * size, 3), np.float32)
        px = uv * size - 0.5
        for i in range(n):                                     # triángulo a triángulo; los del filo se agrandan medio píxel
            p = px[i]
            x0, y0 = np.maximum(np.floor(p.min(axis=0) - 0.5).astype(int), 0)
            x1, y1 = np.minimum(np.ceil(p.max(axis=0) + 0.5).astype(int), size - 1)
            if x1 < x0 or y1 < y0:
                continue
            det = (p[1, 0] - p[0, 0]) * (p[2, 1] - p[0, 1]) - (p[2, 0] - p[0, 0]) * (p[1, 1] - p[0, 1])
            if abs(det) < 1e-9:
                continue
            gx, gy = np.meshgrid(np.arange(x0, x1 + 1), np.arange(y0, y1 + 1))
            gx, gy = gx.ravel(), gy.ravel()
            b1 = ((gx - p[0, 0]) * (p[2, 1] - p[0, 1]) - (p[2, 0] - p[0, 0]) * (gy - p[0, 1])) / det
            b2 = ((p[1, 0] - p[0, 0]) * (gy - p[0, 1]) - (gx - p[0, 0]) * (p[1, 1] - p[0, 1])) / det
            b0 = 1 - b1 - b2
            low = np.minimum(np.minimum(b0, b1), b2)
            at = gy * size + gx
            inside = low >= 0
            near = (low >= -0.75 / max(1.0, math.sqrt(abs(det)))) & (tri[at] < 0)
            ok = inside | near
            at, b = at[ok], np.stack([b0, b1, b2], axis=1)[ok]
            tri[at], bary[at] = i, np.clip(b, 0, 1)
        self.at = np.flatnonzero(tri >= 0)
        t = tri[self.at]
        w = bary[self.at]
        w /= w.sum(axis=1, keepdims=True)
        mix3 = lambda a: np.einsum("ij,ijk->ik", w, a[t]).astype(np.float32)
        self.tri, self.part, self.side = t, part[t], side[t]
        self.P, self.N, self.T = mix3(co[faces]), unit(mix3(no)).astype(np.float32), unit(mix3(tan)).astype(np.float32)
        self.sign = sign[t, 0, 0]
        self.st, self.chart = mix3(param), mix3(chart)
        # Ejes del patrón en el espacio: hacia dónde crecen sus dos coordenadas en cada triángulo.
        e1, e2 = co[faces[:, 1]] - co[faces[:, 0]], co[faces[:, 2]] - co[faces[:, 0]]
        d1, d2 = chart[:, 1] - chart[:, 0], chart[:, 2] - chart[:, 0]
        det = d1[:, 0] * d2[:, 1] - d2[:, 0] * d1[:, 1]
        det = np.where(np.abs(det) < 1e-6, 1e-6, det)[:, None]
        self.U = unit((e1 * d2[:, 1:2] - e2 * d1[:, 1:2]) / det)[t].astype(np.float32)
        self.V = unit((e2 * d1[:, 0:1] - e1 * d2[:, 0:1]) / det)[t].astype(np.float32)
        area_uv = np.abs(np.cross(np.append(uv[:, 1] - uv[:, 0], np.zeros((n, 1)), 1), np.append(uv[:, 2] - uv[:, 0], np.zeros((n, 1)), 1))[:, 2]) * size * size
        cross = np.cross(e1, e2)
        area = np.linalg.norm(cross, axis=1)
        self.scale = np.sqrt(np.median(area_uv / np.maximum(area, 1e-6)))  # píxeles por centímetro
        self._edges(co, faces, part, cross / np.maximum(area, 1e-9)[:, None])

    def _edges(self, co, faces, part, fn):
        """Aristas vivas de la malla, por pieza: `ridge` las que salen y `groove` las que entran."""
        pairs = {}
        for i, f in enumerate(faces):
            for j in range(3):
                pairs.setdefault((min(f[(j + 1) % 3], f[(j + 2) % 3]), max(f[(j + 1) % 3], f[(j + 2) % 3])), []).append(i)
        self.ridge, self.groove = {}, {}
        mid = co[faces].mean(axis=1)
        for (a, b), q in pairs.items():
            power, table = 0.6, self.ridge
            if len(q) == 2:
                turn = math.degrees(math.acos(float(np.clip(fn[q[0]] @ fn[q[1]], -1, 1))))
                power = min(1.0, max(0.0, (turn - 14) / 38))
                table = self.ridge if fn[q[0]] @ (mid[q[1]] - mid[q[0]]) < 0 else self.groove
            if power > 0.02:
                table.setdefault(int(part[q[0]]), []).append((co[a], co[b], power))

    def near(self, edges, width):
        """0 a 1: lo cerca que queda de una arista de su pieza, por lo viva que es. Se mide en el espacio, así la línea sale continua."""
        out = np.zeros(len(self.tri), np.float32)
        order = np.argsort(self.part, kind="stable")
        bounds = np.searchsorted(self.part[order], np.arange(len(self.stock.parts) + 1))
        for i, segs in edges.items():
            at = order[bounds[i]:bounds[i + 1]]
            P, best = self.P[at], np.zeros(len(at), np.float32)
            for a, b, power in segs:
                near = np.flatnonzero((np.abs(P - (a + b) / 2) < np.abs(b - a) / 2 + width).all(axis=1))
                if not len(near):
                    continue
                e, v = b - a, P[near] - a
                t = np.clip((v @ e) / max(e @ e, 1e-6), 0, 1)
                d = np.linalg.norm(v - t[:, None] * e, axis=1)
                best[near] = np.maximum(best[near], power * (1 - smooth(0.15 * width, width, d)))
            out[at] = best
        return out

    def occlusion(self, step=4, rays=28, reach=34.0, ghosts=()):
        """Cielo que ve cada punto (0 a 1), calculado en una rejilla más gruesa. Las piezas `ghosts` no dan sombra a las demás."""
        solid = [f for f, p in zip(self.faces, self.stock.part) if p not in ghosts] if len(ghosts) else self.faces
        tree = BVHTree.FromPolygons([tuple(p) for p in self.co], [tuple(int(i) for i in f) for f in solid])
        size, small = self.size, self.size // step
        x, y = self.at % size, self.at // size
        pick = np.flatnonzero((x % step == step // 2) & (y % step == step // 2))
        golden = math.pi * (3 - math.sqrt(5))
        q = (np.arange(rays) + 0.5) / rays
        hemi = np.stack([np.sqrt(q) * np.cos(np.arange(rays) * golden), np.sqrt(q) * np.sin(np.arange(rays) * golden), np.sqrt(1 - q)], axis=1)
        field = np.full((small, small), np.nan, np.float32)
        for i in pick:
            n, u = self.N[i], self.T[i]
            v = np.cross(n, u)
            start = Vector(self.P[i] + n * 0.5)
            lost = 0.0
            for d in hemi @ np.array([u, v, n]):
                hit = tree.ray_cast(start, Vector(d), reach)
                if hit[0] is not None:
                    lost += 1 - (hit[3] / reach) ** 1.5
            field[y[i] // step, x[i] // step] = 1 - lost / rays
        return self.bilinear(spread(field[..., None], 6)[..., 0], step)

    def bilinear(self, field, step):
        x, y = (self.at % self.size) / step - 0.5, (self.at // self.size) / step - 0.5
        n = field.shape[0]
        x, y = np.clip(x, 0, n - 1.001), np.clip(y, 0, n - 1.001)
        i, j = x.astype(int), y.astype(int)
        fx, fy = x - i, y - j
        return ((field[j, i] * (1 - fx) + field[j, i + 1] * fx) * (1 - fy) + (field[j + 1, i] * (1 - fx) + field[j + 1, i + 1] * fx) * fy).astype(np.float32)


def spread(img, steps):
    """Rellena lo vacío (NaN) con la media de los vecinos, `steps` píxeles hacia fuera; lo que quede, con la media general."""
    img = img.copy()
    for _ in range(steps):
        gap = np.isnan(img[..., 0])
        if not gap.any():
            break
        total, count = np.zeros_like(img), np.zeros(img.shape[:2], np.float32)
        full = np.where(gap[..., None], 0, img)
        solid = (~gap).astype(np.float32)
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0), (1, 1), (1, -1), (-1, 1), (-1, -1)):
            total += np.roll(full, (dy, dx), (0, 1))
            count += np.roll(solid, (dy, dx), (0, 1))
        new = gap & (count > 0)
        img[new] = total[new] / count[new][:, None]
    gap = np.isnan(img[..., 0])
    if gap.any():
        img[gap] = np.nanmean(img.reshape(-1, img.shape[-1]), axis=0)
    return img


# ---------------------------------------------------------------------------
# Grietas
# ---------------------------------------------------------------------------

def wander(r, start, angle, length, step, bend=0.55, branch=0.0, width=1.0):
    """Grieta quebrada en el plano: lista de tramos (a, b, ancho en a, ancho en b), con ramas."""
    out, p, a, gone = [], np.array(start, float), angle, 0.0
    while gone < length:
        s = step * r.uniform(0.5, 1.4)
        q = p + np.array([math.cos(a), math.sin(a)]) * s
        w0, w1 = width * (1 - gone / length) ** 0.7, width * max(0.0, 1 - (gone + s) / length) ** 0.7
        out.append((p, q, w0, w1))
        if branch and r.rand() < branch and gone < 0.75 * length:
            out += wander(r, q, a + r.choice([-1, 1]) * r.uniform(0.5, 1.0), (length - gone) * r.uniform(0.3, 0.6), step * 0.8, bend, branch * 0.4, w1 * 0.7)
        a = angle + r.uniform(-bend, bend)
        p, gone = q, gone + s
    return out


def cracks(xy, segments):
    """Distancia con signo de anchura (negativa dentro de la grieta) y dirección al eje."""
    best, away = np.full(len(xy), 1e3, np.float32), np.zeros((len(xy), 2), np.float32)
    for p, q, w0, w1 in segments:
        e = q - p
        near = np.flatnonzero((np.abs(xy - (p + q) / 2) < np.abs(e) / 2 + 7).all(axis=1))
        if not len(near):
            continue
        v = xy[near] - p
        t = np.clip((v @ e) / max(e @ e, 1e-6), 0, 1)
        off = v - t[:, None] * e
        d = np.linalg.norm(off, axis=1) - (w0 + (w1 - w0) * t)
        ok = d < best[near]
        best[near[ok]], away[near[ok]] = d[ok], (off / np.maximum(np.linalg.norm(off, axis=1, keepdims=True), 1e-6))[ok]
    return best, away


# ---------------------------------------------------------------------------
# Pintura
# ---------------------------------------------------------------------------

def facets(sf, sel, info, spacing, r):
    """Reparte facetas en una pieza: número al azar por faceta, inclinación y distancia a su arista."""
    q = sf.chart[sel].copy()
    leaf = info["shape"] == "leaf"
    if leaf:                                                   # en las hojas, alargadas y en espiga hacia el nervio
        q = np.stack([q[:, 0], (q[:, 1] - 0.80 * np.abs(q[:, 0])) * 0.62], axis=1)
        q[sf.side[sel] == 1] += 500.0
    lo, hi = q.min(axis=0), q.max(axis=0)
    seeds = []
    blocks = [(lo, hi)] if not leaf or not (sf.side[sel] == 1).any() else [(q[k].min(axis=0), q[k].max(axis=0)) for k in (sf.side[sel] != 1, sf.side[sel] == 1) if k.any()]
    for a, b in blocks:
        size = b - a
        n = int(np.clip(size[0] * size[1] / spacing**2, 3, 90))
        got = []
        for _ in range(n * 12):                                # tamaños mezclados: el hueco mínimo cambia de una a otra
            p = a + r.rand(2) * size
            gap = spacing * r.choice([0.45, 0.8, 1.25])
            if all(np.linalg.norm(p - g) > gap for g in got):
                got.append(p)
            if len(got) >= n:
                break
        seeds += got
    seeds = np.array(seeds, np.float32)
    if len(seeds) < 2:
        seeds = np.vstack([seeds, seeds + 50])
    d = ((q[:, None, :] - seeds[None]) ** 2).sum(axis=2)
    two = np.argpartition(d, 1, axis=1)[:, :2]
    rows = np.arange(len(q))
    swap = d[rows, two[:, 0]] > d[rows, two[:, 1]]
    two[swap] = two[swap][:, ::-1]
    p1, p2 = seeds[two[:, 0]], seeds[two[:, 1]]
    gap = np.linalg.norm(p2 - p1, axis=1)
    edge = (d[rows, two[:, 1]] - d[rows, two[:, 0]]) / (2 * np.maximum(gap, 1e-6))
    return two[:, 0], two[:, 1], edge, (p2 - p1) / np.maximum(gap, 1e-6)[:, None], len(seeds)


def paint(stock, obj, size, core=None, aim=None):
    """Devuelve color, máscaras y normal (alto, ancho, canales) con los bordes de los recortes extendidos."""
    sf = Surface(stock, obj, size)
    n = len(sf.at)
    color, masks = np.zeros((n, 3), np.float32), np.zeros((n, 3), np.float32)
    tilt = np.zeros((n, 2), np.float32)                        # inclinación pintada en los ejes del patrón
    ao = sf.occlusion()
    pix = 1.0 / sf.scale
    order = np.argsort(sf.part, kind="stable")
    bounds = np.searchsorted(sf.part[order], np.arange(len(stock.parts) + 1))
    ridge, groove = sf.near(sf.ridge, max(1.5, 3.0 * pix)), sf.near(sf.groove, 3.0)
    for i, info in enumerate(stock.parts):
        sel = order[bounds[i]:bounds[i + 1]]
        if not len(sel):
            continue
        kind, r = info["kind"], np.random.RandomState(40 + i)
        s, t = sf.st[sel, 0], np.abs(sf.st[sel, 1])
        x, y = sf.chart[sel, 0], sf.chart[sel, 1]
        leaf = info["shape"] == "leaf"
        worn = cloud(x / 7 + i * 3.1, y / 7, 50 + i % 7)
        if kind == "petal":
            tone = float(info.get("tone", 1.0))
            lo = min(int(tone), 1)
            g = np.clip(s * 1.02 + 0.10 * (t - 0.4) + 0.10 * (worn - 0.5), 0, 1)
            c = gradient(RAMPS[f"petal{lo}"], g) * (1 - (tone - lo)) + gradient(RAMPS[f"petal{lo + 1}"], g) * (tone - lo)
        else:
            g = s if leaf or kind in ("tail", "young", "spike") else np.full(len(sel), 0.45, np.float32)
            if kind == "plate":
                g = np.clip(0.02 + 0.88 * g + 0.20 * smooth(0.55, 1.0, t) + 0.16 * (worn - 0.5), 0, 1)
            elif kind == "armor":
                g = np.clip(0.15 + 0.5 * worn + 0.30 * smooth(0.5, 1.0, t) + 0.15 * s, 0, 1)
            elif kind == "under":
                g = np.clip(0.2 + 0.7 * worn, 0, 1)
            elif kind in ("core", "slit"):
                g = np.clip(1.15 - 1.05 * t, 0, 1) if kind == "slit" else np.clip(s * 1.05, 0, 1)
            c = gradient(RAMPS[kind], g)
        if kind in ("plate", "claw", "setting", "tail"):       # cada placa tira un poco al azul o al ciruela
            hue = r.uniform(-1, 1)
            c = over(c, rgb("#3a4fc4") if hue > 0 else rgb("#6a2f9e"), np.full(len(sel), 0.30 * abs(hue)))
            c = c * (1 + r.uniform(-0.20, 0.24))
        if info.get("dark"):
            c = c * (1 - 0.62 * info["dark"])
        if info.get("light"):
            c = over(c, rgb("#a9a6f6"), np.full(len(sel), info["light"]))
        gloss, thin = np.full(len(sel), GLOSS[kind], np.float32), np.full(len(sel), THIN[kind], np.float32)
        tl = np.zeros((len(sel), 2), np.float32)
        base = "petal" if kind == "petal" else kind
        if base in FACETS and FACETS[base][0]:
            spacing, lean, vary = FACETS[base]
            spacing *= float(np.clip(info["wide"] / 24.0, 0.62, 1.25)) if leaf else 1.0
            a, b, edge, d, count = facets(sf, sel, info, spacing, r)
            tilts = r.normal(size=(count, 2)) * lean
            shade = r.uniform(-0.5, 0.5, count) + 0.9 * (r.rand(count) < 0.10)
            shine = r.uniform(-0.28, 0.22, count)
            k = np.clip(edge / (1.6 * pix), 0, 1) * 0.5 + 0.5
            tl += (tilts[a] * k[:, None] + tilts[b] * (1 - k)[:, None]).astype(np.float32)
            lip = (1 - smooth(0.6 * pix, max(1.0, 2.6 * pix), edge)) * smooth(0.0, 0.9 * pix, edge)  # en la misma arista, llano: ahí cambia de lado
            tl += d.astype(np.float32) * (0.42 * lip)[:, None]  # chaflán entre facetas
            c = c * (1 + vary * (shade[a] * k + shade[b] * (1 - k)))[:, None]
            c = over(c, rgb(EDGE[base]), 0.30 * (1 - smooth(0.0, max(0.7, 2.0 * pix), edge)) * smooth(0.35, 0.70, worn))
            gloss += (shine[a] * k + shine[b] * (1 - k)).astype(np.float32)
        if base in ("plate", "petal", "armor", "tail", "spike", "claw"):  # vetas: inclusiones claras y sesgadas dentro del cristal
            u, v = (y, x) if base == "petal" else (x * 0.62 + y * 0.78, -x * 0.78 + y * 0.62)
            streak = cloud(u / 34 + i, v / 4.2 + i * 1.7, 80 + i % 5, 2)
            c = over(c, rgb("#8f9dff") if base != "armor" else rgb("#ffffff"), (0.26 if base != "armor" else 0.55) * smooth(0.62, 0.82, streak))
            c = over(c, rgb("#160e3a") if base != "armor" else rgb("#3b78c4"), 0.26 * smooth(0.40, 0.20, streak))
        if base == "petal" and leaf:                           # nervio y nervaduras
            across = np.abs(x)
            fade = 1 - smooth(0.80, 1.0, s)
            c = over(c, rgb("#f2fbff"), 0.60 * (1 - smooth(0.25, 1.3, across)) * fade)
            q = (y - 1.05 * across) / 13.0 + 0.25 * noise(across / 9, y / 14, 7 + i)
            q = np.abs(q - np.round(q)) * 13.0
            rib = (1 - smooth(0.2, max(0.9, 1.9 * pix), q)) * smooth(0.02, 0.16, t) * (1 - smooth(0.62, 0.95, t)) * fade
            c = over(c, rgb("#d9f0ff"), 0.38 * rib)
            c = c * (1 - 0.20 * (1 - smooth(0.5, 2.4, q)) * (1 - rib) * smooth(0.02, 0.16, t) * (1 - smooth(0.6, 0.9, t)))[:, None]
            film = smooth(0.70, 0.98, t)                       # filo fino: más claro y translúcido
            c = over(c, rgb("#d6efff"), 0.38 * film)
            thin += 0.50 * film + 0.18 * s
        if base == "plate":
            thin += 0.30 * smooth(0.78, 1.0, t)
        if base == "armor" and leaf:                           # fracturas internas, blancas
            segs = []
            for _ in range(5):
                segs += wander(r, (r.uniform(-0.7, 0.7) * info["wide"], r.uniform(0.05, 0.95) * info["length"]), r.uniform(0, 6.28), r.uniform(30, 90), 12, 0.7, 0.35, 0.34)
            d, _ = cracks(np.stack([x, y], axis=1), segs)
            c = over(c, rgb("#ffffff"), 0.75 * (1 - smooth(0.0, max(0.5, 1.4 * pix), d)) + 0.22 * (1 - smooth(0.0, 4.5, d)))
        if base == "young":
            c = over(c, rgb("#a9ecff"), np.full(len(sel), 0.45 * float(info.get("tone", 0.0))))
            facet = noise(sf.st[sel, 1] * 5 + i, np.full(len(sel), i * 0.37), 9)
            c = c * (0.86 + 0.28 * facet)[:, None]
        if base in ("plate", "under") and leaf and r.rand() < 0.45:  # mellas: grietas secas que entran por el filo
            side = r.choice([-1, 1])
            segs = wander(r, (side * info["wide"] * 0.95, r.uniform(0.2, 0.75) * info["length"]), math.pi * (side > 0) + r.uniform(-0.5, 0.5), info["wide"] * r.uniform(0.6, 1.3), 6, 0.8, 0.3, 0.35)
            d, away = cracks(np.stack([x, y], axis=1), segs)
            c = over(c, rgb("#0d0722"), 0.85 * (1 - smooth(-0.1, 1.3 * pix, d)))
            c = over(c, rgb("#b7b4ff"), 0.35 * (1 - smooth(1.3 * pix, 3 * pix, d)) * smooth(0.5 * pix, 1.3 * pix, d))
            tl -= away * (0.6 * (1 - smooth(0.0, 1.0, d)))[:, None]
        if base == "core":
            w = np.random.RandomState(3).rand(len(stock.faces))  # cada faceta, su fuego: ámbar, oro o casi blanca
            fire = w[sf.tri[sel]]
            c = over(c * (0.80 + 0.28 * fire)[:, None], rgb("#fff3cf"), 0.75 * (fire > 0.84))
            c = over(c, rgb("#fff8e2"), 0.9 * sf.near(sf.ridge, max(1.0, 2.2 * pix))[sel] ** 0.4)
        color[sel], tilt[sel] = c, tl
        masks[sel, 1], masks[sel, 2] = thin, gloss
    kinds = np.array([p["kind"] for p in stock.parts])[sf.part]
    warm = np.isin(kinds, WARM)
    cold = ~warm & (kinds != "void")
    # Aristas de la malla: canto claro y gastado; las que entran, oscuras.
    wear = 0.45 + 0.75 * cloud(sf.P[:, 0] / 9 + sf.P[:, 1] / 7, sf.P[:, 2] / 9, 21)
    rim = np.zeros((n, 3), np.float32)
    for kind, h in EDGE.items():
        rim[kinds == kind] = rgb(h)
    amount = np.where(cold, np.clip(ridge * wear, 0, 1) * np.where(kinds == "under", 0.5, 0.80), 0)
    color = color + (rim - color) * amount[:, None]
    masks[:, 2] += 0.30 * amount
    # Luz pintada: sombra en las juntas, algo más clara hacia arriba.
    shade = np.clip(ao * 1.22 - 0.10, 0, 1) ** 1.25 * (1 - 0.35 * groove)
    shade = np.maximum(shade, np.where(kinds == "petal", 0.45, 0.0))  # los pétalos se mueven: su sombra pintada no puede ser negra
    tint = np.array([0.17, 0.10, 0.30], np.float32)
    lit = tint + (1 - tint) * shade[:, None]
    lit = lit * (0.93 + 0.12 * sf.N[:, 2:3])
    color = np.where(cold[:, None], color * lit, color)
    masks[:, 2] *= np.where(cold, 0.35 + 0.65 * shade, 1)
    masks[:, 0] = np.where(kinds == "core", 1.0, np.where(kinds == "slit", 1.0, np.where(kinds == "ember", 0.95, 0.0)))
    if core is not None:
        color, masks, tilt = glow_around(sf, color, masks, tilt, cold, kinds, core, aim)
    normal = unit(sf.N + sf.U * tilt[:, 0:1] + sf.V * tilt[:, 1:2])
    bit = np.cross(sf.N, sf.T) * sf.sign[:, None]
    tn = np.stack([(normal * sf.T).sum(1), -(normal * bit).sum(1), (normal * sf.N).sum(1)], axis=1)  # verde hacia abajo, como lo lee el motor
    tn = unit(tn) * 0.5 + 0.5
    out = []
    for data in (np.clip(color, 0, 1), np.clip(masks, 0, 1), tn):
        img = np.full((size * size, 3), np.nan, np.float32)
        img[sf.at] = data
        out.append(spread(img.reshape(size, size, 3), 5))
    return out, {"cover": round(n / size**2, 3), "px_per_cm": round(float(sf.scale), 2)}


def glow_around(sf, color, masks, tilt, cold, kinds, core, aim):
    """Rebote cálido y grietas encendidas alrededor del núcleo; otras menores en la frente."""
    to = core - sf.P
    dist = np.linalg.norm(to, axis=1)
    face = np.clip((sf.N * to).sum(1) / np.maximum(dist, 1e-3) + 0.15, 0, 1)
    bounce = np.where(cold, face * np.exp(-np.maximum(dist - 24, 0) / 20.0), 0)
    color = color + bounce[:, None] * np.array([0.62, 0.30, 0.06], np.float32)
    right = unit(np.cross((0, 0, 1), aim))
    up = np.cross(aim, right)
    xy = np.stack([-(to @ right), -(to @ up)], axis=1).astype(np.float32)
    r = np.random.RandomState(12)
    segs = []
    for i, deg in enumerate((8, 38, 74, 101, 139, 171, 196, 233, 262, 291, 322)):
        a = math.radians(deg + r.uniform(-8, 8))
        long = (78, 34, 62, 30, 82, 40, 58, 30, 46, 32, 66)[i]
        segs += wander(r, (math.cos(a) * 38, math.sin(a) * 38), a, long, 9.5, 0.50, 0.30, 1.05 if long > 50 else 0.7)
    front = cold & ((sf.N @ aim) > np.where(kinds == "under", 0.75, 0.42)) & (dist < 130) & (to @ aim > -30) & (to @ aim < 52) & np.isin(kinds, ("plate", "under", "setting"))
    color, masks, tilt = burn(sf, color, masks, tilt, front, xy, segs, 1.0, right, up)
    # Frente: dos grietas cortas a cada lado de la rendija, caídas hacia fuera.
    eye = np.array([24.0, 0.0, 345.0])
    q = np.stack([sf.P[:, 1] - eye[1], sf.P[:, 2] - eye[2]], axis=1)
    segs = []
    for x, z, deg, long in ((17, 2, 14, 24), (-18, 6, 160, 30), (15, -14, -28, 18), (-14, -12, 212, 16)):
        segs += wander(r, (x, z), math.radians(deg), long, 5.5, 0.55, 0.35, 0.65)
    front = cold & (sf.P[:, 2] > 300) & (sf.P[:, 0] > 0) & (sf.N[:, 0] > 0.0) & np.isin(kinds, ("plate",))
    return burn(sf, color, masks, tilt, front, q.astype(np.float32), segs, 0.85, np.array([0, 1.0, 0]), np.array([0, 0, 1.0]))


def burn(sf, color, masks, tilt, where, xy, segs, power, right, up):
    at = np.flatnonzero(where)
    d, away = cracks(xy[at], segs)
    pix = 1.0 / sf.scale
    heart, halo = 1 - smooth(-0.3 * pix, 1.1 * pix, d), np.exp(-np.maximum(d, 0) / 2.4)
    c = color[at]
    c = over(c, rgb("#120824"), 0.65 * (1 - smooth(0.2, 1.2, d)) * (1 - heart))  # labio oscuro: la luz sale de dentro
    c = over(c, rgb("#ff9a3a"), 0.34 * halo * (1 - heart))
    c = over(c, rgb("#ffd98c"), heart)
    color[at] = c
    masks[at, 0] = np.maximum(masks[at, 0], power * (heart + 0.22 * halo * (1 - heart)))
    dirs = away[:, :1] * right + away[:, 1:] * up
    k = 0.8 * (1 - smooth(0.1, 1.5, d))
    tilt[at, 0] -= (dirs * sf.U[at]).sum(1) * k
    tilt[at, 1] -= (dirs * sf.V[at]).sum(1) * k
    return color, masks, tilt


def write_png(path, data):
    """PNG de 8 bits sin canal alfa y con la compresión máxima: pesa un tercio menos que el que guarda Blender. `data` va de 0 a 1, con la primera fila abajo."""
    a = np.round(np.clip(data[::-1], 0, 1) * 255).astype(np.int16)
    h, w, n = a.shape
    left, up, corner = np.zeros_like(a), np.zeros_like(a), np.zeros_like(a)
    left[:, 1:], up[1:], corner[1:, 1:] = a[:, :-1], a[:-1], a[:-1, :-1]
    guess = left + up - corner
    da, db, dc = np.abs(guess - left), np.abs(guess - up), np.abs(guess - corner)
    paeth = np.where((da <= db) & (da <= dc), left, np.where(db <= dc, up, corner))
    rows = [q.astype(np.uint8).reshape(h, -1) for q in (a, a - left, a - up, a - (left + up) // 2, a - paeth)]
    best = np.argmin([np.abs(q.astype(np.int8).astype(int)).sum(axis=1) for q in rows], axis=0)
    packed = []
    for pick in (best, np.zeros(h, int)):                      # filtro por fila, o ninguno: lo que pese menos
        lines = np.stack([rows[k][i] for i, k in enumerate(pick)])
        packed.append(zlib.compress(np.concatenate([pick[:, None].astype(np.uint8), lines], axis=1).tobytes(), 9))
    chunk = lambda tag, body: struct.pack(">I", len(body)) + tag + body + struct.pack(">I", zlib.crc32(tag + body))
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + chunk(b"IDAT", min(packed, key=len)) + chunk(b"IEND", b""))


def bake(stock, obj, size, folder, base, core=None, aim=None):
    """Guarda los tres mapas. Las máscaras van a la mitad de lado, y color y normal en pasos algo gruesos: pesa menos y no se nota."""
    images, info = paint(stock, obj, size, core, aim)
    images[0] = np.round(images[0] * 85) / 85
    images[1] = np.round(images[1].reshape(size // 2, 2, size // 2, 2, 3).mean(axis=(1, 3)) * 64) / 64
    images[2] = np.round((images[2] - 0.5) * 72) / 72 + 128 / 255
    images[2][..., 2] = np.round(images[2][..., 2] * 16) / 16  # el motor recalcula el azul
    paths = []
    for data, tag in zip(images, ("Color", "Masks", "Normal")):
        path = os.path.join(folder, f"T_{base}_{tag}.png")
        write_png(path, data)
        paths.append(path)
    return paths, info
