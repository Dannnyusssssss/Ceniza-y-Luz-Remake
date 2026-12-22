"""Pintura por código para las texturas de los personajes: polígonos suavizados, trazos con grosor variable, manchas
difuminadas y degradados, sobre un lienzo en coordenadas del modelo. Solo necesita NumPy (viene con Blender).

El lienzo guarda color premultiplicado y cobertura, así el resultado sirve igual para una textura opaca que para el
atlas de la cara (RGB = color del rasgo, A = cobertura sobre la piel).
"""

import numpy as np


def rgb(value):
    """Color "#rrggbb" a float (sRGB, 0..1)."""
    return np.array([int(value[i:i + 2], 16) / 255.0 for i in (1, 3, 5)], dtype=np.float32)


def mix(a, b, t):
    return a + (b - a) * t


def smooth(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3 - 2 * t)


class Patch:
    """Trozo de máscara: filas y columnas que ocupa en el lienzo y su cobertura (0..1)."""

    __slots__ = ("r0", "c0", "a")

    def __init__(self, r0, c0, a):
        self.r0, self.c0, self.a = r0, c0, a

    @property
    def rows(self):
        return slice(self.r0, self.r0 + self.a.shape[0])

    @property
    def cols(self):
        return slice(self.c0, self.c0 + self.a.shape[1])

    def times(self, other):
        return Patch(self.r0, self.c0, self.a * other)


def box_blur(a, radius, axis):
    """Media móvil de lado 2r + 1 (r entero) a lo largo de un eje, con borde a cero."""
    r = int(radius)
    if r < 1:
        return a
    pad = [(0, 0), (0, 0)]
    pad[axis] = (r + 1, r)
    s = np.cumsum(np.pad(a, pad), axis=axis, dtype=np.float64)
    n = a.shape[axis]
    hi = np.take(s, np.arange(2 * r + 1, n + 2 * r + 1), axis=axis)
    lo = np.take(s, np.arange(0, n), axis=axis)
    return ((hi - lo) / (2 * r + 1)).astype(np.float32)


def blur_array(a, sigma):
    """Desenfoque casi gaussiano: tres medias móviles por eje."""
    r = max(int(round(sigma * 0.95)), 0)
    for _ in range(3):
        a = box_blur(box_blur(a, r, 0), r, 1)
    return a


class Canvas:
    """Lienzo de `width` x `height` píxeles que cubre x_range x y_range (la fila 0 es y mínima, como en Blender)."""

    SUB = 4

    def __init__(self, width, height, x_range, y_range, ss=1):
        self.w, self.h, self.ss = width * ss, height * ss, ss
        (self.x0, self.x1), (self.y0, self.y1) = x_range, y_range
        self.kx = self.w / (self.x1 - self.x0)
        self.ky = self.h / (self.y1 - self.y0)
        self.pre = np.zeros((self.h, self.w, 3), np.float32)
        self.a = np.zeros((self.h, self.w), np.float32)

    # Rejillas de coordenadas de un trozo --------------------------------------------------------
    def grid(self, patch):
        xs = self.x0 + (np.arange(patch.c0, patch.c0 + patch.a.shape[1], dtype=np.float32) + 0.5) / self.kx
        ys = self.y0 + (np.arange(patch.r0, patch.r0 + patch.a.shape[0], dtype=np.float32) + 0.5) / self.ky
        return xs[None, :], ys[:, None]

    def everywhere(self):
        return Patch(0, 0, np.ones((self.h, self.w), np.float32))

    # Formas -------------------------------------------------------------------------------------
    def shape(self, pts):
        """Polígono cerrado suavizado: cobertura exacta en horizontal y SUB submuestras por fila."""
        p = np.asarray(pts, np.float64)
        px = (p[:, 0] - self.x0) * self.kx
        py = (p[:, 1] - self.y0) * self.ky
        r0, r1 = max(int(np.floor(py.min())), 0), min(int(np.ceil(py.max())) + 1, self.h)
        c0, c1 = max(int(np.floor(px.min())) - 1, 0), min(int(np.ceil(px.max())) + 2, self.w)
        if r1 <= r0 or c1 <= c0:
            return Patch(0, 0, np.zeros((1, 1), np.float32))
        rows, cols = r1 - r0, c1 - c0
        qx, qy = np.roll(px, -1), np.roll(py, -1)
        ys = r0 + (np.arange(rows * self.SUB) + 0.5) / self.SUB
        below, nbelow = py[None, :] <= ys[:, None], qy[None, :] <= ys[:, None]
        k, e = np.nonzero(below != nbelow)
        x = px[e] + (ys[k] - py[e]) * (qx[e] - px[e]) / (qy[e] - py[e])
        sign = np.where(below[k, e], 1.0, -1.0) / self.SUB
        x = np.clip(x - c0, 0.0, cols - 1e-3)
        i = x.astype(np.int64)
        f = x - i
        acc = np.zeros(rows * (cols + 1), np.float64)
        row = k // self.SUB
        np.add.at(acc, row * (cols + 1) + i, sign * (1 - f))
        np.add.at(acc, row * (cols + 1) + i + 1, sign * f)
        cov = np.abs(np.cumsum(acc.reshape(rows, cols + 1), axis=1)[:, :cols])
        return Patch(r0, c0, np.minimum(cov, 1.0).astype(np.float32))

    def soft(self, patch, sigma):
        """Difumina un trozo (sigma en unidades del lienzo)."""
        s = sigma * self.kx
        m = int(np.ceil(s * 3)) + 1
        r0, c0 = max(patch.r0 - m, 0), max(patch.c0 - m, 0)
        r1, c1 = min(patch.r0 + patch.a.shape[0] + m, self.h), min(patch.c0 + patch.a.shape[1] + m, self.w)
        big = np.zeros((r1 - r0, c1 - c0), np.float32)
        big[patch.r0 - r0:patch.r0 - r0 + patch.a.shape[0], patch.c0 - c0:patch.c0 - c0 + patch.a.shape[1]] = patch.a
        return Patch(r0, c0, blur_array(big, s))

    def ellipse(self, cx, cy, rx, ry, angle=0.0, n=72):
        t = np.linspace(0, 2 * np.pi, n, endpoint=False)
        c, s = np.cos(angle), np.sin(angle)
        x, y = np.cos(t) * rx, np.sin(t) * ry
        return self.shape(np.stack([cx + x * c - y * s, cy + x * s + y * c], axis=1))

    def glow(self, cx, cy, rx, ry, angle=0.0, power=1.6):
        """Mancha suave: 1 en el centro y 0 en el borde de la elipse."""
        ex = abs(rx * np.cos(angle)) + abs(ry * np.sin(angle))
        ey = abs(rx * np.sin(angle)) + abs(ry * np.cos(angle))
        c0, c1 = max(int((cx - ex - self.x0) * self.kx), 0), min(int((cx + ex - self.x0) * self.kx) + 2, self.w)
        r0, r1 = max(int((cy - ey - self.y0) * self.ky), 0), min(int((cy + ey - self.y0) * self.ky) + 2, self.h)
        if r1 <= r0 or c1 <= c0:
            return Patch(0, 0, np.zeros((1, 1), np.float32))
        p = Patch(r0, c0, np.zeros((r1 - r0, c1 - c0), np.float32))
        x, y = self.grid(p)
        c, s = np.cos(angle), np.sin(angle)
        u, v = ((x - cx) * c + (y - cy) * s) / rx, (-(x - cx) * s + (y - cy) * c) / ry
        d = np.sqrt(u * u + v * v)
        p.a = (np.clip(1 - d, 0, 1) ** power * (1 + 0.6 * np.clip(d, 0, 1))).astype(np.float32)
        return p

    # Pintar -------------------------------------------------------------------------------------
    def paint(self, patch, color, opacity=1.0, clip=None):
        """Color plano, matriz (h, w, 3) o función (x, y) -> color, encima de lo que hay."""
        m = patch.a * opacity
        if clip is not None:
            m = m * (clip[patch.rows, patch.cols] if isinstance(clip, np.ndarray) else clip(*self.grid(patch)))
        if callable(color):
            color = color(*self.grid(patch))
        col = np.asarray(color, np.float32)
        if col.ndim == 1:
            col = col[None, None, :]
        m3 = m[..., None]
        rs, cs = patch.rows, patch.cols
        self.pre[rs, cs] = self.pre[rs, cs] * (1 - m3) + col * m3
        self.a[rs, cs] = self.a[rs, cs] * (1 - m) + m

    def full(self, patch):
        """Máscara del tamaño del lienzo (para recortar con ella)."""
        out = np.zeros((self.h, self.w), np.float32)
        out[patch.rows, patch.cols] = patch.a
        return out

    def result(self, fallback):
        """(rgb, a) al tamaño final; donde no hay nada, `fallback`."""
        pre, a = self.pre, self.a
        s = self.ss
        if s > 1:
            pre = pre.reshape(self.h // s, s, self.w // s, s, 3).mean(axis=(1, 3))
            a = a.reshape(self.h // s, s, self.w // s, s).mean(axis=(1, 3))
        a3 = a[..., None]
        color = np.where(a3 > 1e-4, pre / np.maximum(a3, 1e-4), np.asarray(fallback, np.float32))
        return np.clip(color, 0, 1), np.clip(a, 0, 1)


# ---------------------------------------------------------------------------
# Curvas y trazos
# ---------------------------------------------------------------------------

def spline(points, n=10, closed=False):
    """Catmull-Rom centrípeta aproximada que pasa por los puntos (n muestras por tramo)."""
    p = np.asarray(points, np.float64)
    m = len(p)
    out = []
    segs = m if closed else m - 1
    for i in range(segs):
        p0 = p[(i - 1) % m] if closed or i > 0 else 2 * p[0] - p[1]
        p1, p2 = p[i % m], p[(i + 1) % m]
        p3 = p[(i + 2) % m] if closed or i + 2 < m else 2 * p[-1] - p[-2]
        t = np.arange(n)[:, None] / n
        out.append(0.5 * (2 * p1 + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t ** 2 + (-p0 + 3 * p1 - 3 * p2 + p3) * t ** 3))
    if not closed:
        out.append(p[-1:])
    return np.concatenate(out)


def bezier(p0, p1, p2, p3=None, n=20):
    t = np.linspace(0, 1, n)[:, None]
    p0, p1, p2 = (np.asarray(q, np.float64) for q in (p0, p1, p2))
    if p3 is None:
        return (1 - t) ** 2 * p0 + 2 * (1 - t) * t * p1 + t ** 2 * p2
    return (1 - t) ** 3 * p0 + 3 * (1 - t) ** 2 * t * p1 + 3 * (1 - t) * t ** 2 * p2 + t ** 3 * np.asarray(p3, np.float64)


def brush(line, width):
    """Contorno de un trazo. `width`: semigrosor constante o función de t (0..1)."""
    line = np.asarray(line, np.float64)
    d = np.gradient(line, axis=0)
    d /= np.maximum(np.linalg.norm(d, axis=1, keepdims=True), 1e-12)
    normal = np.stack([-d[:, 1], d[:, 0]], axis=1)
    s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))])
    t = s / max(s[-1], 1e-12)
    w = np.array([width(q) for q in t]) if callable(width) else np.full(len(line), width)
    return np.vstack([line + normal * w[:, None], (line - normal * w[:, None])[::-1]])


def taper(w, start=0.0, end=0.0, power=0.8):
    """Semigrosor que sale de `start`, llega a `w` y acaba en `end` (fracciones de w)."""
    return lambda t: w * (start + (1 - start) * min(t / 0.25, 1.0) ** power if t < 0.25 else end + (1 - end) * (1 - (t - 0.25) / 0.75) ** power)


def needle(w, power=1.0):
    """Trazo que nace grueso y acaba en punta."""
    return lambda t: w * (1 - t) ** power


def spindle(w, power=0.8):
    """Trazo afilado por los dos lados."""
    return lambda t: w * max(np.sin(np.pi * min(max(t, 0.0), 1.0)), 0.0) ** power


def save_image(name, rgba, path, srgb=True):
    """Guarda una matriz (h, w, 4) sRGB como PNG con Blender y devuelve la imagen."""
    import os

    import bpy

    os.makedirs(os.path.dirname(path), exist_ok=True)
    h, w = rgba.shape[:2]
    image = bpy.data.images.new(name, w, h, alpha=True)
    image.colorspace_settings.name = "sRGB" if srgb else "Non-Color"
    image.pixels.foreach_set(rgba.astype(np.float32).ravel())
    image.filepath_raw = path
    image.file_format = "PNG"
    image.save()
    return image
