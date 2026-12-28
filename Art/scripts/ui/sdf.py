"""Dibujo 2D por campos de distancia: formas exactas, bordes suaves y PNG sin metadatos (solo numpy).

Las coordenadas son píxeles lógicos con la Y hacia abajo. Cada lienzo se calcula a `PX * SS` muestras por píxel
lógico y se reduce por promedio a `PX` (2: las piezas se guardan al doble de su tamaño en pantalla a 1080p).
Una distancia es negativa dentro de la forma, así que unir es `minimum` y recortar es `maximum`.
"""

import struct
import zlib

import numpy as np

PX = 2
SS = 4


class Canvas:
    """Rejilla de muestras de un lienzo de `w` x `h` píxeles lógicos (o de una ventana suya)."""

    def __init__(self, w, h, ss=SS, window=None):
        self.w, self.h, self.ss = w, h, ss
        self.k = PX * ss
        x0, y0, x1, y1 = window or (0, 0, w, h)
        self.ix = tuple(int(np.clip(v, 0, w * self.k)) for v in (np.floor(x0 * self.k), np.ceil(x1 * self.k)))
        self.iy = tuple(int(np.clip(v, 0, h * self.k)) for v in (np.floor(y0 * self.k), np.ceil(y1 * self.k)))
        xs = (np.arange(*self.ix, dtype=np.float32) + 0.5) / self.k
        ys = (np.arange(*self.iy, dtype=np.float32) + 0.5) / self.k
        self.x, self.y = np.meshgrid(xs, ys)

    @property
    def slices(self):
        return slice(*self.iy), slice(*self.ix)

    def cover(self, d):
        """Cobertura (0 a 1) de cada muestra a partir de su distancia."""
        return np.clip(0.5 - d * self.k, 0.0, 1.0)

    def reduce(self, a):
        s = self.ss
        return a.reshape(a.shape[0] // s, s, a.shape[1] // s, s, *a.shape[2:]).mean(axis=(1, 3))


def polygon(cv, points, holes=()):
    """Distancia exacta a un polígono (con contornos interiores opcionales, regla par-impar)."""
    best = np.full(cv.x.shape, np.inf, np.float32)
    inside = np.zeros(cv.x.shape, bool)
    for ring in (points, *holes):
        ring = np.asarray(ring, np.float32)
        for a, b in zip(ring, np.roll(ring, -1, axis=0)):
            e = b - a
            n = float(e @ e)
            if n < 1e-12:
                continue
            px, py = cv.x - a[0], cv.y - a[1]
            t = np.clip((px * e[0] + py * e[1]) / n, 0.0, 1.0)
            best = np.minimum(best, (px - t * e[0]) ** 2 + (py - t * e[1]) ** 2)
            if a[1] != b[1]:
                hit = (a[1] > cv.y) != (b[1] > cv.y)
                inside ^= hit & (px < e[0] * py / e[1])
    d = np.sqrt(best)
    return np.where(inside, -d, d)


def circle(cv, x, y, r):
    return np.hypot(cv.x - x, cv.y - y) - r


def ribbon(cv, points, radii):
    """Trazo de grosor variable: `radii` es el radio en cada punto del camino."""
    best = np.full(cv.x.shape, np.inf, np.float32)
    points, radii = np.asarray(points, np.float32), np.asarray(radii, np.float32)
    for a, b, ra, rb in zip(points[:-1], points[1:], radii[:-1], radii[1:]):
        e = b - a
        n = max(float(e @ e), 1e-12)
        px, py = cv.x - a[0], cv.y - a[1]
        t = np.clip((px * e[0] + py * e[1]) / n, 0.0, 1.0)
        best = np.minimum(best, np.hypot(px - t * e[0], py - t * e[1]) - (ra + (rb - ra) * t))
    return best


def segment(cv, a, b, width):
    return ribbon(cv, (a, b), (width / 2, width / 2))


def bar(cv, a, b, width):
    """Trazo recto de extremos planos."""
    a, b = np.asarray(a, np.float32), np.asarray(b, np.float32)
    u = (b - a) / np.linalg.norm(b - a)
    n = np.array((-u[1], u[0])) * width / 2
    return polygon(cv, (a + n, b + n, b - n, a - n))


def leaf(cv, x0, y0, x1, y1, top_right, bottom_left):
    """El rectángulo del juego: corte diagonal arriba a la derecha y abajo a la izquierda."""
    return polygon(cv, leaf_points(x0, y0, x1, y1, top_right, bottom_left))


def leaf_points(x0, y0, x1, y1, top_right, bottom_left):
    return ((x0, y0), (x1 - top_right, y0), (x1, y0 + top_right), (x1, y1), (x0 + bottom_left, y1), (x0, y1 - bottom_left))


def rhombus(cv, x, y, rx, ry, pinch=0.0):
    """Rombo de luz; con `pinch` los lados se hunden hacia el centro (0 = rectos)."""
    pts = []
    corners = ((x, y - ry), (x + rx, y), (x, y + ry), (x - rx, y))
    for a, b in zip(corners, corners[1:] + corners[:1]):
        m = ((a[0] + b[0]) / 2 + (x - (a[0] + b[0]) / 2) * pinch, (a[1] + b[1]) / 2 + (y - (a[1] + b[1]) / 2) * pinch)
        for i in range(16):
            t = i / 16
            pts.append(tuple((1 - t) ** 2 * p + 2 * t * (1 - t) * q + t * t * r for p, q, r in zip(a, m, b)))
    return polygon(cv, pts)


def inner_stroke(d, width):
    """Contorno hacia dentro: el borde exterior no se mueve."""
    return np.maximum(d, -(d + width))


def bezier(p0, p1, p2, p3, n=48):
    t = np.linspace(0, 1, n)[:, None]
    p0, p1, p2, p3 = (np.asarray(p, float) for p in (p0, p1, p2, p3))
    return (1 - t) ** 3 * p0 + 3 * t * (1 - t) ** 2 * p1 + 3 * t * t * (1 - t) * p2 + t ** 3 * p3


def srgb(hexa):
    return np.array([int(hexa[i:i + 2], 16) / 255 for i in (1, 3, 5)], np.float32)


def tintable(alpha, grey=None):
    """Imagen blanca (o gris) con la forma en la transparencia, para teñirla en el juego."""
    rgb = np.ones((*alpha.shape, 3), np.float32) if grey is None else np.repeat(grey[..., None], 3, axis=2)
    return np.dstack((rgb, alpha))


def write_png(path, rgba):
    """PNG RGBA de 8 bits con solo IHDR, IDAT e IEND: ni fecha, ni autor, ni rutas."""
    px = (np.clip(rgba, 0, 1) * 255 + 0.5).astype(np.uint8)
    h, w = px.shape[:2]
    raw = px.reshape(h, w * 4).astype(np.int16)
    left = np.pad(raw, ((0, 0), (4, 0)))[:, :-4]
    up = np.pad(raw, ((1, 0), (0, 0)))[:-1]
    diag = np.pad(up, ((0, 0), (4, 0)))[:, :-4]
    p = left + up - diag
    pa, pb, pc = abs(p - left), abs(p - up), abs(p - diag)
    paeth = np.where((pa <= pb) & (pa <= pc), left, np.where(pb <= pc, up, diag))
    options = np.stack([(raw - q) & 255 for q in (0 * raw, left, up, (left + up) // 2, paeth)]).astype(np.uint8)
    pick = np.abs(options.astype(np.int8).astype(np.int32)).sum(axis=2).argmin(axis=0)
    rows = b"".join(bytes((int(f),)) + options[f, y].tobytes() for y, f in enumerate(pick))

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    blob = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
    blob += chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(blob)
    return len(blob)
