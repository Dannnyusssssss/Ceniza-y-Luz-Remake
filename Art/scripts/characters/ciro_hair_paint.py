"""Textura del pelo de Ciro: ocho mechones azules pintados con la misma mano que el pelo de Alba (`alba_hair_paint.py`), con el
brillo en vetas suaves del mismo azul y las puntas hacia el violeta."""

import numpy as np

import alba_hair_paint as hp
import paint as pt
from paint import rgb

_W = 0.110
STRIPS = [(k * _W, (k + 1) * _W) for k in range(8)]
hp.PALETTE["blue"] = ([(0.00, "#152b56"), (0.08, "#203f78"), (0.18, "#305a92"), (0.34, "#37659f"), (0.56, "#335890"), (0.78, "#304a7f"), (0.92, "#334272"), (1.00, "#3c3f6b")],
                      "#101d40", "#4a7cb4", "#649ac9", "#8fbde0")


def _sheen(cv, rng, u0, u1, seed):
    """Brillo del mechón: una luz difusa y, encima, vetas suaves que siguen el pelo y se afilan en las puntas (sin picos)."""
    S = hp.SIZE
    x0, w = u0 * S, (u1 - u0) * S
    clip = cv.full(cv.shape([(x0 + 3, 0), (x0 + w - 3, 0), (x0 + w - 3, S), (x0 + 3, S)]))
    c = x0 + w * (0.50 + 0.16 * np.sin(seed * 2.3))
    cv.paint(cv.glow(c, (hp.RING + 0.022) * S, w * 0.56, 0.095 * S, 0.0, 1.3), rgb("#3f74bd"), 0.34, clip)
    for s in np.linspace(0.20, 0.80, 4) + rng.uniform(-0.05, 0.05, 4):
        mid, half = hp.RING + rng.uniform(-0.012, 0.012), rng.uniform(0.045, 0.085)
        t = np.linspace(-1, 1, 16)
        line = np.stack([x0 + w * (s + 0.02 * t), (mid + half * t) * S], axis=1)
        cv.paint(cv.soft(cv.shape(hp.brush(line, hp.spindle(w * rng.uniform(0.030, 0.060), 0.9))), 5.0), rgb("#5a93dc"), 0.40, clip)


def paint_texture(path, name):
    S = hp.SIZE
    cv = pt.Canvas(S, S, (0, S), (0, S), ss=1)
    rng = np.random.default_rng(9)
    for k, (u0, u1) in enumerate(STRIPS):
        hp._strand_strip(cv, rng, u0, u1, "blue", 1.7 * k + 0.9, 0.0)  # sin el anillo en picos de Alba
        _sheen(cv, rng, u0, u1, k + 0.4)
    u0, v0, u1, v1 = hp.SWATCH["scalp"]
    hp.paint_satin(cv, (u0 * S, v0 * S, u1 * S, v1 * S), [(0.0, "#132448"), (1.0, "#182d58")], [])
    color, a = cv.result(rgb("#1b3a72"))
    return pt.save_image(name, np.concatenate([color, np.ones_like(a)[..., None]], axis=-1), path)
