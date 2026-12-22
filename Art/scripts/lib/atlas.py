"""Reparto de una textura en recortes ("charts") para las prendas: cada pieza pide su tamaño real en metros y una
densidad, y el empaquetador los coloca sin que se toquen con la mayor escala que quepa.

El orden y el resultado son siempre los mismos para la misma lista, así la malla y la pintura coinciden.
"""


class Atlas:
    """`sizes`: {nombre: (ancho en metros, alto en metros, densidad relativa)}."""

    def __init__(self, size, sizes, pad=6, base=1000.0):
        self.size, self.pad, self.sizes = size, pad, sizes
        lo, hi, best = 0.05, 6.0, None
        for _ in range(26):
            mid = (lo + hi) / 2
            got = self._pack(mid * base)
            if got:
                lo, best = mid, got
            else:
                hi = mid
        if best is None:
            raise RuntimeError("Los recortes no caben en la textura")
        self.scale = lo * base
        self.rects = best

    def _pack(self, scale):
        """MaxRects con la regla del lado corto. Devuelve {nombre: (x, y, ancho, alto)} en píxeles o None."""
        S, pad = self.size, self.pad
        items = []
        for name, (w, h, d) in self.sizes.items():
            items.append((int(round(w * d * scale)) + 2 * pad, int(round(h * d * scale)) + 2 * pad, name))
        items.sort(key=lambda q: (-max(q[0], q[1]), -min(q[0], q[1]), q[2]))
        free = [(0, 0, S, S)]
        out = {}
        for w, h, name in items:
            best = None
            for fx, fy, fw, fh in free:
                if w <= fw and h <= fh:
                    key = (min(fw - w, fh - h), max(fw - w, fh - h), fy, fx)
                    if best is None or key < best[0]:
                        best = (key, fx, fy)
            if best is None:
                return None
            _k, x, y = best
            out[name] = (x + pad, y + pad, w - 2 * pad, h - 2 * pad)
            nxt = []
            for fx, fy, fw, fh in free:
                if x >= fx + fw or x + w <= fx or y >= fy + fh or y + h <= fy:
                    nxt.append((fx, fy, fw, fh))
                    continue
                if x > fx:
                    nxt.append((fx, fy, x - fx, fh))
                if x + w < fx + fw:
                    nxt.append((x + w, fy, fx + fw - x - w, fh))
                if y > fy:
                    nxt.append((fx, fy, fw, y - fy))
                if y + h < fy + fh:
                    nxt.append((fx, y + h, fw, fy + fh - y - h))
            free = [r for i, r in enumerate(nxt)
                    if not any(i != j and r[0] >= q[0] and r[1] >= q[1] and r[0] + r[2] <= q[0] + q[2] and r[1] + r[3] <= q[1] + q[3] and (r != q or i > j)
                               for j, q in enumerate(nxt))]
        return out

    def uv(self, name, a, b, limit=True):
        """Coordenada (a, b) de 0 a 1 dentro del recorte."""
        x, y, w, h = self.rects[name]
        if limit:
            a, b = min(max(a, 0.0), 1.0), min(max(b, 0.0), 1.0)
        return ((x + a * w) / self.size, (y + b * h) / self.size)
