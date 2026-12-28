"""Láminas de contacto para revisar las piezas teñidas y montadas como en el juego. No forman parte de lo exportado."""

import os

import bpy
import numpy as np

import sdf

W, H = 1920, 1300
C = {n: sdf.srgb(h) for n, h in (("Tinta", "#14101F"), ("Panel", "#1E1830"), ("PanelAlto", "#2C2444"), ("Linea", "#9385B8"),
                                 ("Crema", "#FFF6E4"), ("Bruma", "#D9CEE6"), ("Apagado", "#A99FBD"), ("Luz", "#FFD27A"),
                                 ("Lumbre", "#FFB877"), ("Bosque", "#CDE67E"), ("Cienaga", "#93DDBB"), ("Prisma", "#C3B4FF"))}


def photo(path):
    """La captura recortada a la lámina; sin captura, un cielo claro con nubes suaves."""
    if path and os.path.isfile(path):
        img = bpy.data.images.load(path)
        w, h = img.size
        px = np.empty(w * h * 4, np.float32)
        img.pixels.foreach_get(px)
        px = px.reshape(h, w, 4)[::-1, :, :3]
        s = max(W / w, H / h)
        iy = np.clip((np.arange(H) / s).astype(int), 0, h - 1)
        ix = np.clip((np.arange(W) / s).astype(int), 0, w - 1)
        return px[iy][:, ix].copy()
    y = np.linspace(0, 1, H)[:, None, None]
    return np.broadcast_to(sdf.srgb("#BFE0F2") * (1 - y) + sdf.srgb("#FFE9C4") * y, (H, W, 3)).copy()


class Board:
    def __init__(self, background, images):
        self.px, self.images = background, images

    def rect(self, x, y, w, h, color, alpha=1.0):
        at = (slice(y, y + h), slice(x, x + w))
        self.px[at] = self.px[at] * (1 - alpha) + color * alpha

    def paste(self, image, x, y, color, alpha=1.0):
        h, w = image.shape[:2]
        a = image[..., 3:] * alpha
        at = (slice(y, y + h), slice(x, x + w))
        self.px[at] = self.px[at] * (1 - a) + image[..., :3] * color * a

    def scaled(self, name, factor):
        """A `factor` píxeles por píxel lógico (promedio por áreas, como un mipmap fino)."""
        image = self.images[name][0]
        h, w = image.shape[:2]
        nw, nh = round(w * factor / sdf.PX), round(h * factor / sdf.PX)
        pre = np.dstack((image[..., :3] * image[..., 3:], image[..., 3]))
        for axis, n in ((0, nh), (1, nw)):
            pre = np.moveaxis(pre, axis, 0)
            old = pre.shape[0]
            total = np.concatenate((np.zeros((1, *pre.shape[1:])), np.cumsum(pre, axis=0)))
            edge = np.linspace(0, old, n + 1)
            i = np.minimum(edge.astype(int), old - 1)
            f = (edge - i).reshape(-1, *([1] * (pre.ndim - 1)))
            at = total[i] * (1 - f) + total[i + 1] * f
            pre = np.moveaxis(np.diff(at, axis=0) * n / old, 0, axis)
        a = pre[..., 3:]
        return np.dstack((pre[..., :3] / np.maximum(a, 1e-5), a))

    def icon(self, name, x, y, color="Crema", factor=1.0, alpha=1.0):
        self.paste(self.scaled(name, factor), x, y, C[color], alpha)

    def slices(self, name, x, y, w, h, color, alpha=1.0):
        """Nueve cortes a 1 píxel por píxel lógico."""
        image = self.scaled(name, 1.0)
        size, m = self.images[name][1], self.images[name][2]

        def index(n, size, a, b):
            mid = a + (np.arange(n - a - b) + 0.5) * (size - a - b) / (n - a - b)
            return np.concatenate((np.arange(a), mid.astype(int), np.arange(size - b, size)))
        iy, ix = index(h, size[1], m[1], m[3]), index(w, size[0], m[0], m[2])
        self.paste(image[iy][:, ix], x, y, C[color], alpha)


def compose(images, background):
    b = Board(background, images)
    b.paste(b.scaled("Logo", 1.0), 40, 30, np.ones(3))
    b.paste(b.scaled("Logo", 0.7), 720, 50, np.ones(3))
    # Panel con filas, como en el menú.
    b.slices("PanelRelleno", 40, 270, 560, 420, "Panel", 0.94)
    b.slices("PanelBorde", 40, 270, 560, 420, "Linea", 0.6)
    b.slices("PlacaRelleno", 100, 310, 440, 64, "Luz")
    b.slices("PlacaContorno", 100, 310, 440, 64, "Tinta")
    b.icon("Chispa", 58, 326, "Luz")
    b.icon("IconoAviso", 480, 326, "Tinta", 0.5)
    b.slices("PlacaContorno", 100, 390, 440, 64, "Luz")
    b.icon("ChispaHueca", 58, 406, "Luz")
    b.icon("IconoCandado", 120, 406, "Crema", 0.5)
    b.slices("PlacaRelleno", 84, 470, 440, 64, "PanelAlto")
    b.icon("IconoMoneda", 104, 486, "Luz", 0.5)
    b.icon("IconoCorazon", 150, 486, "Crema", 0.5)
    b.icon("IconoGuardado", 196, 486, "Crema", 0.5)
    b.icon("IconoFlechaDerecha", 242, 486, "Crema", 0.5)
    b.icon("IconoMenos", 288, 486, "Crema", 0.5)
    b.icon("Hebra", 64, 560, "Linea")
    # Los iconos y la entrada, sobre el velo que siempre llevan detrás.
    b.rect(640, 270, 1240, 420, C["Tinta"], 0.80)
    for i, n in enumerate(k for k in images if k.startswith("Icono")):
        b.icon(n, 660 + i * 84, 290)
        b.icon(n, 1520 + (i % 5) * 44, 290 + (i // 5) * 40, "Crema", 0.5)
    x = 660
    for n, w in (("Tecla", 48), ("Tecla", 48), ("TeclaAncha", 96), ("Tecla", 130)):
        b.slices(n + "Relleno", x, 385, w, 48, "PanelAlto")
        b.slices(n + "Borde", x, 385, w, 48, "Crema")
        x += w + 20
    b.slices("TeclaRelleno", x, 385, 64, 64, "PanelAlto")
    b.slices("TeclaBorde", x, 385, 64, 64, "Crema")
    x = 660
    for n in ("Raton", "RatonIzquierdo", "RatonDerecho", "RatonRueda", "MandoStick", "MandoMenu", "MandoCruceta", "MandoCrucetaArriba",
              "MandoCrucetaAbajo", "MandoCrucetaIzquierda", "MandoCrucetaDerecha"):
        b.icon(n, x, 480)
        b.icon(n, x + 12, 640, "Crema", 0.625)
        x += 84
    x = 660
    for n in ("MandoBoton", "MandoGatillo", "MandoHombro"):
        b.icon(n + "Relleno", x, 560, "PanelAlto")
        b.icon(n + "Borde", x, 560)
        b.icon(n + "Relleno", x + 280, 572, "PanelAlto", 0.625)
        b.icon(n + "Borde", x + 280, 572, "Crema", 0.625)
        x += 84
    # Banners de zona con su gesto.
    for i, (zone, y) in enumerate((("Lumbre", 720), ("Bosque", 860), ("Cienaga", 1000), ("Prisma", 1140))):
        b.rect(40, y, 900, 120, C["Tinta"], 0.80)
        cy = y + 60
        if zone == "Prisma":
            for k in range(2):
                b.icon("SegmentoPrisma", 80 + k * 134, cy - 8, zone)
                b.icon("SegmentoPrisma", 638 + k * 134, cy - 8, zone)
            b.icon("SegmentoPrisma", 214 + 134, cy - 8, zone)
            b.icon("SegmentoPrisma", 504, cy - 8, zone)
        else:
            half = b.scaled("HebraMitad", 1.0)
            b.paste(half, 220, cy - 8, C[zone])
            b.paste(half[:, ::-1], 504, cy - 8, C[zone])
            if zone == "Cienaga":
                b.paste(half, 220, cy + 2, C[zone], 0.4)
                b.paste(half[:, ::-1], 504, cy + 2, C[zone], 0.4)
        b.icon("Chispa", 474, cy - 16, zone)
        if zone == "Lumbre":
            tip = b.scaled("PuntaBrasa", 1.0)
            b.paste(tip[:, ::-1], 196, cy - 16, C[zone])
            b.paste(tip, 736, cy - 16, C[zone])
        if zone == "Bosque":
            for fx, s in ((300, 0.8), (430, 0.66), (610, 0.9)):
                b.icon("Luciernaga", fx, cy - round(43 * s), zone, s)
    # Aumentado a cuatro veces, para ver el dibujo.
    b.rect(980, 720, 900, 540, C["Tinta"], 0.92)
    for n, x, y, color in (("Chispa", 1000, 740, "Luz"), ("ChispaHueca", 1130, 740, "Luz"), ("PuntaBrasa", 1260, 740, "Lumbre"),
                           ("Luciernaga", 1460, 740, "Bosque"), ("IconoGuardado", 1660, 740, "Crema"),
                           ("IconoMoneda", 1000, 960, "Luz"), ("IconoCorazon", 1210, 960, "Crema"), ("RatonRueda", 1420, 960, "Crema"),
                           ("MandoGatilloBorde", 1630, 960, "Crema")):
        b.icon(n, x, y, color, 3.0 if n[:5] in ("Icono", "Raton", "Mando") else 4.0)
    b.icon("SegmentoPrisma", 1000, 1190, "Prisma", 4.0)
    return b.px


def quarters(b, x, y, factor, filled, color):
    """Un corazón como en el juego: fondo oscuro translúcido, los cuartos que quedan y el contorno encima."""
    fill = b.scaled("CorazonRelleno", factor)
    b.paste(fill, x, y, C["Tinta"], 0.65)
    n = fill.shape[0]
    show = np.zeros((n, n, 1), np.float32)
    for i, (row, col) in enumerate(((0, 0), (1, 0), (1, 1), (0, 1))):
        if i < filled:
            show[row * n // 2:(row + 1) * n // 2, col * n // 2:(col + 1) * n // 2] = 1
    b.paste(np.dstack((fill[..., :3], fill[..., 3:] * show)), x, y, color)
    b.paste(b.scaled("CorazonContorno", factor), x, y, np.ones(3))


def items(images):
    """Objetos y corazones sobre fondo oscuro y claro, en color y en gris: ampliados, a 96, a 64 y a 48."""
    names = [n for n in images if n.startswith("Objeto")]
    width, band = 40 + 200 * len(names), 670
    b = Board(np.zeros((band * 4, width, 3), np.float32), images)
    white = np.ones(3)
    for k, color in enumerate((C["Panel"], sdf.srgb("#BFE0F2")) * 2):
        y = band * k
        b.rect(0, y, width, band, color)
        b.paste(b.scaled("Logo", 1.0), 20, y + 10, white)
        for i, factor in enumerate((4.0, 2.0, 1.0, 5 / 6, 2 / 3)):
            for filled in range(5):
                n = round(48 * factor)
                if factor == 4.0:
                    quarters(b, 700 + filled * 200, y + 12, factor, filled, C["Crema"])
                else:
                    quarters(b, 1720 + filled * (n + 8), y + (0, 4, 104, 156, 200)[i], factor, filled, C["Crema"])
        for i, name in enumerate(names):
            b.paste(images[name][0], 24 + i * 200, y + 246, white)
            b.paste(b.scaled(name, 1.0), 24 + i * 200, y + 444, white)
            b.paste(b.scaled(name, 2 / 3), 24 + i * 200, y + 549, white)
            b.paste(b.scaled(name, 0.5), 110 + i * 200, y + 559, white)
        if k > 1:
            grey = b.px[y:y + band] @ np.array((0.2126, 0.7152, 0.0722), np.float32)
            b.px[y:y + band] = grey[..., None]
    return b.px


def render(images, folder, photo_path):
    os.makedirs(folder, exist_ok=True)
    dark = np.broadcast_to(C["Tinta"], (H, W, 3)).copy()
    written = []
    for name, background in (("ui_lamina_oscura", dark), ("ui_lamina_captura", photo(photo_path))):
        px = compose(images, background)
        sdf.write_png(os.path.join(folder, name + ".png"), np.dstack((px, np.ones((H, W)))))
        written.append(name + ".png")
    px = items(images)
    sdf.write_png(os.path.join(folder, "ui_lamina_objetos.png"), np.dstack((px, np.ones(px.shape[:2]))))
    written.append("ui_lamina_objetos.png")
    image = images["Logo"][0]
    a = image[..., 3:]
    sdf.write_png(os.path.join(folder, "ui_logo_x2.png"), np.dstack((image[..., :3] * a + C["Tinta"] * (1 - a), np.ones(a.shape))))
    return written + ["ui_logo_x2.png"]
