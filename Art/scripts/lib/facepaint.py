"""Textura de la cara al estilo anime (ojos grandes, pestañas, cejas, nariz y boca) en un atlas de expresiones.

Se dibuja con funciones de distancia sobre una cuadrícula en coordenadas del modelo (metros, vista frontal),
así lo que se pinta coincide con su sitio en la cabeza. Atlas de 4 celdas cuadradas en horizontal:
0 neutra, 1 ojos cerrados (parpadeo), 2 esfuerzo/daño, 3 copia de la neutra (libre para otra expresión).
RGB = color del rasgo (sin premultiplicar) y A = cobertura: el juego mezcla la piel (dato) con RGB según A.
"""

import os

import bpy
import numpy as np

CELLS = 4
EXPRESSIONS = ("neutral", "closed", "effort", "neutral")


def _rgb(hex_value):
    v = hex_value.lstrip("#")
    return np.array([int(v[i:i + 2], 16) / 255.0 for i in (0, 2, 4)])


def _mix(a, b, t):
    return a + (b - a) * t


class Canvas:
    def __init__(self, size, x_range, z_range):
        self.size = size
        self.x0, self.x1 = x_range
        self.z0, self.z1 = z_range
        js = (np.arange(size) + 0.5) / size
        self.x = np.broadcast_to(self.x0 + js[np.newaxis, :] * (self.x1 - self.x0), (size, size))
        self.z = np.broadcast_to(self.z0 + js[:, np.newaxis] * (self.z1 - self.z0), (size, size))
        self.pixel = (self.x1 - self.x0) / size
        self.premult = np.zeros((size, size, 3))
        self.alpha = np.zeros((size, size))

    def coverage(self, sdf):
        return np.clip(0.5 - sdf / self.pixel, 0.0, 1.0)

    def fill(self, sdf, color, opacity=1.0):
        cov = self.coverage(sdf) * opacity
        col = np.asarray(color)
        if col.ndim == 1:
            col = col[np.newaxis, np.newaxis, :]
        self.premult = self.premult * (1 - cov[..., None]) + col * cov[..., None]
        self.alpha = self.alpha * (1 - cov) + cov

    def result(self, fallback):
        a = self.alpha[..., None]
        rgb = np.where(a > 1e-4, self.premult / np.maximum(a, 1e-4), fallback)
        return np.clip(rgb, 0, 1), self.alpha


def _ellipse(cv, cx, cz, rx, rz):
    q = np.sqrt(((cv.x - cx) / rx) ** 2 + ((cv.z - cz) / rz) ** 2)
    return (q - 1) * min(rx, rz)


def _stroke(cv, u_from, u_to, curve, thickness, side, cx):
    """Trazo a lo largo de z = curve(u) con grosor variable; u = distancia horizontal hacia fuera."""
    u = (cv.x - cx) * side
    inside = (u >= u_from) & (u <= u_to)
    zc = curve(np.clip(u, u_from, u_to))
    th = thickness(np.clip(u, u_from, u_to))
    d = np.abs(cv.z - zc) - th
    du = np.where(u < u_from, u_from - u, u - u_to)
    return np.where(inside, d, np.sqrt(np.maximum(du, 0) ** 2 + np.maximum(np.abs(cv.z - zc), 0) ** 2) - th)


# Zona de la cabeza que cubre cada celda (metros, vista frontal).
FACE_RANGE = ((-0.078, 0.078), (1.446, 1.602))


def style_for(name):
    if name == "Alba":
        return {
            "eye_x": 0.0375, "eye_z": 1.533, "hw": 0.0205, "hu": 0.0205, "hl": 0.0180,
            "iris": (0.0170, 0.0212), "pupil": (0.0070, 0.0098), "brow_z": 1.5745, "brow_w": 0.0180,
            "brow_th": 0.00130, "mouth_z": 1.4790, "mouth_w": 0.0120, "lash_th": 0.0027, "nose_z": 1.5010,
        }
    # Ciro: mismo trazo amable que su hermana (ojos grandes, sonrisa leve) con rasgos de chico: ojo algo más
    # bajo y sin rabillo, pestaña más fina, cejas más gruesas y rectas y rubor más suave.
    return {
        "eye_x": 0.0380, "eye_z": 1.532, "hw": 0.0200, "hu": 0.0178, "hl": 0.0168,
        "iris": (0.0162, 0.0196), "pupil": (0.0064, 0.0092), "brow_z": 1.5730, "brow_w": 0.0195,
        "brow_th": 0.0021, "mouth_z": 1.4785, "mouth_w": 0.0110, "lash_th": 0.0021, "nose_z": 1.5010,
        "wing": False, "blush": 0.16, "brow_arch": 0.0016,
    }


def _draw_open_eye(cv, st, side, top_fn, low_fn, colors, wing=True):
    """Ojo abierto: blanco, iris grande con degradado, pupila, dos brillos y pestaña superior gruesa."""
    skin = _rgb(colors[0])
    lash = _rgb(colors[2])
    iris_mid = _rgb(colors[3])
    iris_dark = _mix(iris_mid, lash, 0.55)
    iris_light = _mix(iris_mid, np.array([1.0, 0.92, 0.70]), 0.50)
    ex, ez, hw = st["eye_x"], st["eye_z"], st["hw"]
    cx = ex * side
    u = (cv.x - cx) * side
    eye_sdf = np.maximum(np.maximum(cv.z - top_fn(u), low_fn(u) - cv.z), np.abs(u) - hw)
    cv.fill(eye_sdf, _rgb("#fffaf4"))
    cv.fill(np.maximum(eye_sdf, (top_fn(u) - 0.0030) - cv.z), _rgb("#f1e4e4"))
    irx, irz = st["iris"]
    icx, icz = cx - 0.0008 * side, ez - 0.0010
    iris_sdf = np.maximum(_ellipse(cv, icx, icz, irx, irz), eye_sdf)
    t = np.clip((cv.z - (icz - irz)) / (2 * irz), 0, 1)[..., None]
    cv.fill(iris_sdf, _mix(iris_dark, lash, 0.35))
    cv.fill(np.maximum(_ellipse(cv, icx, icz, irx - 0.0012, irz - 0.0012), eye_sdf), _mix(iris_light, iris_dark, t ** 0.9))
    # Media luna clara abajo (luz que entra en el iris).
    crescent = np.maximum(_ellipse(cv, icx, icz - 0.0040, irx - 0.0030, irz - 0.0075),
                          -_ellipse(cv, icx, icz + 0.0005, irx - 0.0025, irz - 0.0045))
    cv.fill(np.maximum(crescent, eye_sdf), _mix(iris_light, np.ones(3), 0.25), opacity=0.75)
    px, pz = st["pupil"]
    cv.fill(np.maximum(_ellipse(cv, icx, icz + 0.0008, px, pz), eye_sdf), _mix(lash, iris_dark, 0.2))
    # Sombra del párpado sobre el iris.
    cv.fill(np.maximum(iris_sdf, (top_fn(u) - 0.0036) - cv.z), _mix(iris_dark, lash, 0.5), opacity=0.7)
    # Brillos: uno grande arriba y otro pequeño abajo.
    cv.fill(np.maximum(_ellipse(cv, icx - 0.0050 * side, icz + 0.0068, 0.0043, 0.0055), eye_sdf), np.ones(3))
    cv.fill(np.maximum(_ellipse(cv, icx + 0.0048 * side, icz - 0.0072, 0.0020, 0.0020), eye_sdf), np.ones(3))

    # Pestaña superior: gruesa y curva, algo más gruesa hacia fuera, con un rabillo corto.
    def lash_curve(uu):
        s = uu / hw
        base = top_fn(np.clip(uu, -hw, hw))
        return np.where(s > 1, base + 0.0060 * (s - 1), base) + 0.0010

    def lash_thick(uu):
        s = uu / hw
        th = st["lash_th"] * (0.85 + 0.45 * np.clip(s, 0, 1))
        th = np.where(s > 1, th * np.clip(1 - (s - 1) / (0.22 if wing else 0.05), 0, 1), th)
        return np.where(s < -0.85, th * np.clip((s + 1.05) / 0.20, 0, 1), th)

    cv.fill(_stroke(cv, -hw * 1.05, hw * (1.22 if wing else 1.0), lash_curve, lash_thick, side, cx), lash)
    low_line = lambda uu: low_fn(uu) - 0.0004
    cv.fill(_stroke(cv, hw * 0.35, hw * 0.95, low_line, lambda uu: 0.00050, side, cx), _mix(lash, skin, 0.35))


def _draw(cv, colors, st, expr):
    skin = _rgb(colors[0])
    lash = _rgb(colors[2])
    brow = _mix(_rgb(colors[1]), lash, 0.30)
    blush = _mix(skin, _rgb("#f0766a"), 0.55)
    line = _rgb("#8a3a36")
    ex, ez, hw, hu, hl = st["eye_x"], st["eye_z"], st["hw"], st["hu"], st["hl"]

    # Rubor suave y cálido.
    for side in (1, -1):
        cv.fill(_ellipse(cv, side * (ex + 0.006), ez - 0.0255, 0.0135, 0.0058), blush, opacity=st.get("blush", 0.30))

    for side in (1, -1):
        cx = ex * side

        def upper(u):
            s = np.clip(u / hw, -1, 1)
            # Párpado redondo y algo más alto hacia dentro: mirada abierta y amable.
            return ez + hu * np.clip(1 - s * s, 0, 1) ** 0.62 * (1 - 0.10 * s) + 0.0018 * s

        def lower(u):
            s = np.clip(u / hw, -1, 1)
            return ez - hl * np.clip(1 - s * s, 0, 1) ** 0.62 + 0.0016 * s

        if expr == "closed":
            # Ojo cerrado (parpadeo): arco suave hacia abajo con un pequeño rabillo.
            arc = lambda uu: ez - 0.0030 - 0.0052 * (1 - (uu / hw) ** 2) + 0.0024 * uu / hw
            th = lambda uu: 0.0011 + 0.0011 * np.clip(1 - np.abs(uu / hw) ** 2, 0, 1) + 0.0004 * np.clip(uu / hw, 0, 1)
            cv.fill(_stroke(cv, -hw * 0.95, hw * 1.05, arc, th, side, cx), lash)
            flick = lambda uu: ez - 0.0030 + 0.0024 + 0.009 * (uu / hw - 1.0)
            cv.fill(_stroke(cv, hw * 1.0, hw * 1.22, flick, lambda uu: 0.0008 * (1.22 - uu / hw) / 0.22 + 0.0002, side, cx), lash)
        elif expr == "effort":
            # Mirada decidida: párpado de arriba algo más bajo y recto, el de abajo sube un poco.
            top = lambda uu: ez + 0.0128 * np.clip(1 - (uu / hw) ** 2, 0, 1) ** 0.45 + 0.0030 * (uu / hw) - 0.0005
            low = lambda uu: ez - 0.0125 * np.clip(1 - (uu / hw) ** 2, 0, 1) ** 0.6 + 0.0016 * uu / hw
            _draw_open_eye(cv, st, side, top, low, colors, wing=False)
        else:
            _draw_open_eye(cv, st, side, upper, lower, colors, wing=st.get("wing", True))

        # Cejas suaves y visibles; en esfuerzo (decidida) el extremo interior baja.
        bw = st["brow_w"]
        bx = cx + 0.0015 * side
        if expr == "effort":
            brow_curve = lambda uu: st["brow_z"] - 0.0010 + 0.0040 * (uu / bw) + 0.0008 * (1 - (uu / bw) ** 2)
            bx = cx - 0.0010 * side
        else:
            arch = st.get("brow_arch", 0.0030)
            brow_curve = lambda uu: st["brow_z"] + arch * (1 - ((uu + 0.002) / bw) ** 2) - 0.0008 * uu / bw
        brow_th = lambda uu: st["brow_th"] * np.clip(1.15 - 0.55 * uu / bw, 0.40, 1.3)
        cv.fill(_stroke(cv, -bw, bw, brow_curve, brow_th, side, bx), brow)

    # Nariz: trazo corto en el lado de la sombra (grueso para que sobreviva al mipmap).
    nz = st["nose_z"]
    cv.fill(_stroke(cv, -0.0010, 0.0034, lambda xx: nz - 0.0018 * (xx / 0.0034), lambda xx: 0.00082, 1, 0.0016),
            _mix(skin, line, 0.6))
    mz, mw = st["mouth_z"], st["mouth_w"]
    if expr == "effort":
        # Boca abierta, decidida (un grito corto), con los dientes de arriba.
        mo = mw * 0.95
        top = lambda xx: mz + 0.0024 - 0.0006 * (xx / mo) ** 2
        bottom = lambda xx: mz - 0.0058 + 0.0046 * (xx / mo) ** 2
        m_sdf = np.maximum(np.maximum(cv.z - top(cv.x), bottom(cv.x) - cv.z), np.abs(cv.x) - mo)
        cv.fill(m_sdf - 0.0005, line)
        cv.fill(m_sdf + 0.0002, _rgb("#7a3238"))
        cv.fill(np.maximum(m_sdf, _ellipse(cv, 0.0, mz - 0.0052, mo * 0.55, 0.0020)), _rgb("#d8706e"))
        cv.fill(np.maximum(m_sdf, (top(cv.x) - 0.0018) - cv.z), _rgb("#fffaf6"))
    else:
        # Sonrisa leve: línea en U con las comisuras hacia arriba y una sombra suave bajo el labio.
        curve = lambda xx: mz + 0.0036 * (xx / mw) ** 2
        cv.fill(_stroke(cv, -mw, mw, curve, lambda xx: 0.00115 * (1 - 0.35 * np.abs(xx / mw)), 1, 0.0), line)
        cv.fill(_stroke(cv, -0.0045, 0.0045, lambda xx: mz - 0.0036, lambda xx: 0.00072, 1, 0.0),
                _mix(skin, _rgb("#d8706e"), 0.6), opacity=0.8)


def draw_atlas(path, name, colors, character, cell=512):
    """Dibuja las 4 celdas y guarda el PNG (RGBA). Devuelve la imagen de Blender."""
    st = style_for(character)
    width = cell * CELLS
    rgba = np.zeros((cell, width, 4), dtype=np.float32)
    skin = _rgb(colors[0])
    for k, expr in enumerate(EXPRESSIONS):
        cv = Canvas(cell, *FACE_RANGE)
        _draw(cv, colors, st, expr)
        rgb, alpha = cv.result(skin)
        rgba[:, k * cell:(k + 1) * cell, :3] = rgb
        rgba[:, k * cell:(k + 1) * cell, 3] = alpha
    os.makedirs(os.path.dirname(path), exist_ok=True)
    image = bpy.data.images.new(name, width, cell, alpha=True)
    image.colorspace_settings.name = "sRGB"
    # Los colores se escriben como valores sRGB tal cual (la imagen es sRGB).
    image.pixels.foreach_set(rgba.ravel())
    image.filepath_raw = path
    image.file_format = "PNG"
    image.save()
    return image
