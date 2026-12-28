"""Pintura de las criaturas de piedra esculpida: color, máscaras y normales, punto a punto sobre la malla ligera.

Cada píxel se lleva a la piedra de fórmula de la que salió la malla (`stone_sculpt.Stone`): de ella toma la normal exacta, los cantos y
las muescas. Encima se pinta: tono por golpe de cincel, estratos, canto gastado, sombra en juntas, tallas, grietas, musgo y líquenes.

Salidas (PNG): `<base>_Color` (sRGB), `<base>_Normal` (tangente, verde hacia abajo) y `<base>_Masks` (lineal):
R brillo propio en reposo (ojos, brasa y grietas vivas), G brillo que se suma en el aviso de ataque, B pulido (0 mate, 1 bruñido).
"""

import os

import numpy as np

import guardian_paint as gp
from guardian_kit import unit
from paint import rgb, smooth
from stone_sculpt import cloud3, near_segments, noise3

over = gp.over
RAMPS = {"stone": ("#2b2940", "#565a74", "#868ca3", "#b9c0cf"), "slate": ("#211f33", "#3d3f58", "#626781", "#8f96ac"), "pale": ("#5d5054", "#a59586", "#ded2bd", "#f8f1e2"), "basalt": ("#0e0c18", "#1c1a2b", "#2b2a40", "#3b3b55"),
         "ember": ("#c8431c", "#ff8a4c", "#ffb765", "#fff0c4"), "eye": ("#e8581e", "#ff9a4c", "#ffd58a", "#fffaf0"), "mist": ("#77789a", "#a9abc8", "#d5d6e8", "#f6f6fc"), "moss": ("#1f3230", "#41593c", "#74904d", "#c0cd80")}
EDGE = {"stone": "#e3e8ee", "slate": "#b9c0d0", "pale": "#fffaf0", "basalt": "#56587a"}
GLOSS = {"stone": 0.16, "slate": 0.24, "pale": 0.34, "basalt": 0.40, "ember": 0.6, "eye": 0.9, "mist": 0.0, "moss": 0.05}
HOT = ("ember", "eye")
SOFT = ("mist", "moss")


def ramp(kind, t):
    return gp.gradient(RAMPS[kind], np.clip(t, 0, 1))


def _stone(st, info, P, pix, up_world, ao):
    """Una piedra: color, máscaras y normal en el espacio del modelo."""
    L = st.local(P)
    f, g, _e, _t, _g = st.field(L)
    L = L - unit(g) * np.clip(f, -3, 3)[:, None]                # el punto de la malla ligera baja a la piedra de verdad
    f, g, edge, tone, groove = st.field(L)
    X = L @ st.A.T + st.c
    n = unit(g)
    seed, kind = info["seed"], info["kind"]
    # Relieve menudo: picado del cincel y poros, por diferencias.
    pitch = lambda q: 0.42 * cloud3(q / 5.2 + seed, 11, 2) + 0.16 * noise3(q / 1.5 + seed, 13)
    h0, eps = pitch(L), 0.25
    bump = np.stack([(pitch(L + eps * np.eye(3)[a]) - h0) / eps for a in range(3)], axis=1)
    n = unit(n - (bump - n * (bump * n).sum(1, keepdims=True)) * 0.85)
    up = unit(n @ st.A.T)
    broad, fine = cloud3(X / 26.0 + seed * 1.7, 31), cloud3(X / 6.5 + seed, 33)
    strata = L[:, 2] / info.get("layer", 7.5) + 0.9 * (noise3(L / 17.0 + seed, 35) - 0.5)
    band = np.abs(strata - np.round(strata))
    layer = np.random.RandomState(70 + seed).uniform(-1, 1, 64)[np.round(strata).astype(int) & 63]
    # Tono: cada golpe de cincel el suyo, más claro arriba; los estratos se notan apenas.
    t = 0.55 + 0.10 * tone + 0.16 * up[:, 2] + 0.13 * (broad - 0.5) + 0.05 * layer + info.get("light", 0.0)
    c = ramp(kind, t)
    c = over(c, rgb("#8a7f95") if st.hue > 0 else rgb("#6d8499"), np.full(len(P), (0.05 if kind == "pale" else 0.20) * abs(st.hue)))
    c = c * (0.95 + 0.10 * fine)[:, None]
    c = over(c, rgb("#201d33"), 0.16 * smooth(0.10 + 0.4 * pix / 7.5, 0.02, band) * smooth(0.45, 0.65, fine) * (kind != "pale"))
    # Canto gastado: más ancho donde el ruido lo dice, con un filo limpio.
    worn = smooth(0.08, 0.36, edge) * (0.70 + 0.40 * smooth(0.32, 0.62, fine)) * (1 - 0.6 * groove)
    worn = worn * (0.70 + 0.45 * up[:, 2])
    c = over(c, rgb(EDGE[kind]), 0.72 * worn)
    c = over(c, rgb(RAMPS[kind][0]), 0.62 * groove)
    speck = smooth(0.78, 0.86, noise3(X / 1.9 + 5.1, 37)) * smooth(0.55, 0.70, broad)
    c = over(c, rgb("#d3dbcf"), 0.34 * speck * (kind in ("stone", "slate")))
    gloss = np.full(len(P), GLOSS[kind]) + 0.20 * worn + 0.10 * tone
    rest, warn = np.zeros(len(P)), np.zeros(len(P))
    # Tallas: surco con fondo oscuro y labio claro por debajo.
    for segs in st.marks:
        d, away = near_segments(X, segs)
        inside = 1 - smooth(-0.35, 0.35 + 0.5 * pix, d)
        lip = smooth(0.2, 0.6, d) * (1 - smooth(0.6, 1.7, d))
        c = over(c, rgb(RAMPS[kind][0]), 0.72 * inside)
        c = over(c, rgb(EDGE[kind]), 0.40 * lip * (away[:, 2] < 0.2))
        up = unit(up - away * (0.75 * (1 - smooth(0.0, 0.9, np.abs(d + 0.2))))[:, None])
        groove = np.maximum(groove, inside)
    for segs, r, w in st.cracks:
        d, away = near_segments(X, segs)
        heart = 1 - smooth(-0.35 * pix, 1.0 * pix, d)
        halo = np.exp(-np.maximum(d, 0) / 2.6)
        c = over(c, rgb("#161223"), 0.80 * (1 - smooth(0.2, 1.3, d)))
        c = over(c, rgb(EDGE[kind]), 0.30 * smooth(0.9, 1.4, d) * (1 - smooth(1.4, 2.3, d)))
        c = over(c, rgb("#c9582e"), 0.40 * r * halo * (1 - heart))
        c = over(c, rgb("#ffb163") if r else rgb("#7a3a30"), heart * (1.0 if r else 0.75))
        rest = np.maximum(rest, r * (heart + 0.20 * halo * (1 - heart)))
        warn = np.maximum(warn, w * (heart + 0.38 * halo * (1 - heart)))
        up = unit(up - away * (0.8 * (1 - smooth(0.1, 1.4, d)))[:, None])
    # Musgo pintado: lo que mira arriba y junta humedad, con el borde en mechones.
    grow = info.get("moss", 0.35)
    if grow > 0:
        tuft = cloud3(X / np.array([7.0, 7.0, 11.0]) + 3.0, 41)
        wet = 0.80 * up_world + 0.35 * up[:, 2] + 0.30 * (1 - ao) + 0.95 * (tuft - 0.5) + 0.25 * groove + grow - 1.12
        k = smooth(0.0, 0.10, wet)
        blade = noise3(X / np.array([1.5, 1.5, 3.4]), 43)
        leafy = ramp("moss", 0.22 + 0.55 * blade + 0.35 * smooth(0.0, 0.5, wet) + 0.12 * up[:, 2])
        c = over(c, rgb("#1b2c2c"), 0.55 * smooth(-0.11, 0.0, wet) * (1 - k))
        c = over(c, leafy, 0.95 * k)
        gloss = gloss * (1 - 0.8 * k)
        soft = np.stack([noise3(X / 1.7 + 9.0 * a, 45 + a) - 0.5 for a in range(3)], axis=1)
        up = unit(up + soft * (0.75 * k)[:, None])
        rest, warn = rest * (1 - 0.7 * k), warn * (1 - 0.5 * k)
    return c, rest, warn, gloss, up


def _soft(info, s, around, P, N, pix):
    """Lo que no es piedra tallada: bruma, musgo que cuelga y núcleos oscuros."""
    kind, seed = info["kind"], info["seed"]
    n = N
    if kind == "mist":                                         # volutas: vetas claras que siguen el jirón y se aclaran en la punta
        swirl = noise3(np.stack([np.cos(around * 6.283) * 1.6 + 4, np.sin(around * 6.283) * 1.6 + 4, s * 5 + seed], axis=1), 51)
        c = ramp("mist", 0.10 + 0.62 * s + 0.55 * (swirl - 0.4))
        c = over(c, rgb("#8d86b4"), 0.45 * smooth(0.45, 0.25, swirl))
    elif kind == "moss":
        blade = noise3(P / np.array([1.3, 1.3, 4.2]), 53)
        c = ramp("moss", 0.10 + 0.62 * blade + 0.32 * info.get("light", 0.4) - 0.22 * s + 0.22 * N[:, 2])
        soft = np.stack([noise3(P / 1.6 + 9.0 * a, 55 + a) - 0.5 for a in range(3)], axis=1)
        n = unit(N + soft * 0.8)
    else:
        c = ramp("basalt", 0.20 + 0.65 * cloud3(P / 7.0, 57))
    return c, np.zeros(len(s)), np.zeros(len(s)), np.full(len(s), GLOSS[kind]), n


def _hot(info, st, P, N):
    """Brasa y ojos: casi blancos en el corazón, anaranjados en el borde, con facetas."""
    if st is not None:
        L = st.local(P)
        f, g, edge, tone, _x = st.field(L)
        n = unit(g @ st.A.T)
        far = np.linalg.norm(L / np.abs(st.d[:st.main]).max(), axis=1)
        face = np.clip(n @ unit(np.asarray(info.get("aim", (1.0, 0.0, 0.1)))), 0, 1)
        t = 0.10 + 0.62 * face**2 + 0.14 * tone - 0.10 * far + 0.10 * smooth(0.15, 0.4, edge) + info.get("light", 0.0)
    else:
        n, t = N, np.full(len(P), 0.5)
    c = ramp(info["kind"], t)
    if info["kind"] == "ember":                                # costra oscura a medio enfriar
        crust = cloud3(P / 5.0 + 2.0, 61)
        c = over(c, rgb("#6e2320"), 0.75 * smooth(0.56, 0.66, crust))
    one = np.ones(len(P))
    return c, one * info.get("rest", 1.0), one, one * GLOSS[info["kind"]], n


def paint(q, obj, size, hearths=(), painters=None, reach=30.0):
    """Color, normal y máscaras (alto, ancho, canales). `hearths` = [(punto, alcance, fuerza)] que tiñen la piedra cercana de naranja.

    `painters` = {tipo de pieza: función(info, puntos, normales, (largo, vuelta), cm por píxel, luz)}: lo que no es piedra (ver `beast_paint`).
    `reach` = hasta dónde busca la sombra de contacto (cm)."""
    painters = painters or {}
    sf = gp.Surface(q, obj, size)
    n = len(sf.at)
    color, normal = np.zeros((n, 3), np.float32), sf.N.copy()
    masks = np.zeros((n, 3), np.float32)
    ao = sf.occlusion(step=5, rays=72, reach=reach, ghosts={i for i, p in enumerate(q.parts) if p.get("ghost")})
    pix = 1.0 / float(sf.scale)
    order = np.argsort(sf.part, kind="stable")
    bounds = np.searchsorted(sf.part[order], np.arange(len(q.parts) + 1))
    kinds = np.array([p["kind"] for p in q.parts])[sf.part]
    for i, info in enumerate(q.parts):
        whole = order[bounds[i]:bounds[i + 1]]
        for sel in np.array_split(whole, max(1, len(whole) // 60000)):
            if not len(sel):
                continue
            P = sf.P[sel].astype(float)
            if info["kind"] in painters:
                out = painters[info["kind"]](info, P, sf.N[sel].astype(float), sf.st[sel], pix, ao[sel])
            elif info["kind"] in HOT:
                out = _hot(info, info["stone"], P, sf.N[sel].astype(float))
            elif info["stone"] is None or info["kind"] in SOFT:
                out = _soft(info, sf.st[sel, 0], sf.st[sel, 1], P, sf.N[sel].astype(float), pix)
            else:
                out = _stone(info["stone"], info, P, pix, sf.N[sel, 2], ao[sel])
            color[sel], masks[sel, 0], masks[sel, 1], masks[sel, 2], normal[sel] = out
    hot = np.isin(kinds, HOT) | np.array([bool(p.get("lit")) for p in q.parts])[sf.part]
    shade = np.clip(ao * 1.20 - 0.10, 0, 1) ** 1.15
    shade = np.where(kinds == "mist", 0.55 + 0.45 * shade, shade)
    shade = np.maximum(shade, np.array([p.get("open", 0.0) for p in q.parts], np.float32)[sf.part])   # piezas que se destapan al moverse: sombra más suave
    tint = np.array([0.20, 0.17, 0.33], np.float32)            # la sombra pintada es violeta, nunca negra
    lit = tint + (1 - tint) * shade[:, None]
    color = np.where(hot[:, None], color, color * lit)
    for point, reach, power in hearths:
        to = np.asarray(point, float) - sf.P
        d = np.linalg.norm(to, axis=1)
        k = np.clip((sf.N * to).sum(1) / np.maximum(d, 1e-3) + 0.25, 0, 1) * np.exp(-np.maximum(d - 0.35 * reach, 0) / (0.45 * reach)) * power
        color = np.where(hot[:, None], color, color + (k[:, None] * np.array([0.62, 0.24, 0.07])).astype(np.float32))
    masks[:, 2] *= np.where(hot, 1, 0.35 + 0.65 * shade)
    normal = unit(normal)
    bad = (normal * sf.N).sum(1) < 0.15                        # una normal casi de canto no cabe en el mapa
    normal[bad] = unit(normal[bad] + sf.N[bad] * 0.8)
    bit = np.cross(sf.N, sf.T) * sf.sign[:, None]
    tn = np.stack([(normal * sf.T).sum(1), -(normal * bit).sum(1), np.maximum((normal * sf.N).sum(1), 0.05)], axis=1)
    out = []
    for data in (np.clip(color, 0, 1), np.clip(masks, 0, 1), unit(tn) * 0.5 + 0.5):
        img = np.full((size * size, 3), np.nan, np.float32)
        img[sf.at] = data
        out.append(gp.spread(img.reshape(size, size, 3), 6))
    return out, {"cover": round(n / size**2, 3), "px_per_cm": round(1 / pix, 2)}


def bake(q, obj, size, folder, base, hearths=(), over=1, **kw):
    """`over` = 2 pinta al doble y promedia, para bordes limpios en texturas pequeñas. Guarda los tres mapas: color y normal a `size`; máscaras a la mitad. Pasos algo gruesos: pesan menos y no se nota."""
    images, info = paint(q, obj, size * over, hearths, **kw)
    if over > 1:
        images = [im.reshape(size, over, size, over, 3).mean(axis=(1, 3)) for im in images]
        images[2] = unit(images[2] * 2 - 1) * 0.5 + 0.5
        info["px_per_cm"] = round(info["px_per_cm"] / over, 2)
    images[0] = np.round(images[0] * 100) / 100
    images[1] = np.round(images[1].reshape(size // 2, 2, size // 2, 2, 3).mean(axis=(1, 3)) * 64) / 64
    images[2] = np.round((images[2] - 0.5) * 80) / 80 + 128 / 255
    images[2][..., 2] = np.round(images[2][..., 2] * 16) / 16
    paths = []
    for data, tag in zip(images, ("Color", "Masks", "Normal")):
        path = os.path.join(folder, f"T_{base}_{tag}.png")
        gp.write_png(path, data)
        paths.append(path)
    return paths, info
