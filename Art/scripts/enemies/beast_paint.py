"""Pintura de las criaturas de bruma: lo que `stone_paint` no sabe pintar porque no es piedra.

Cada función recibe (info de la pieza, puntos, normales, (largo, vuelta), cm por píxel, luz) y devuelve color, brillo en reposo, brillo en el
aviso, pulido y normal. Los canales de los mapas son los del Coloso (ver `stone_paint`).

- `pelt`: piel de bruma esculpida en lengüetas que se montan unas sobre otras, como llamas peinadas; oscuras en la raíz y claras en la punta.
- `wisp`: mechón con vetas a lo largo y la punta de otro color, que entra en lenguas.
- `ivory`: colmillos y garras. `dark`: cejas, párpados y hocico. `eye` y `maw`: ojo y boca con luz. `clay`: barro cocido con anillos y hollín.
"""

import math

import numpy as np
from mathutils import Vector

import guardian_paint as gp
import stone_paint as sp
from beast_kit import ease
from guardian_kit import unit
from paint import rgb, smooth
from stone_sculpt import cloud3, noise3

over = gp.over
sp.RAMPS.update(ash=("#2f2735", "#5d5160", "#93858c", "#cdbfba"), char=("#17121f", "#2f2838", "#4a4152", "#74687a"))
sp.EDGE.update(ash="#efe2d6", char="#a89aa6")
sp.GLOSS.update(ash=0.14, char=0.30)


def ramp(stops, t):
    return gp.gradient(stops, np.clip(t, 0, 1))


def tilt(n, slope):
    """Normal inclinada por la pendiente (vector tangente, cm por cm) de un relieve."""
    slope = slope - n * (slope * n).sum(1, keepdims=True)
    size = np.linalg.norm(slope, axis=1, keepdims=True)
    return unit(n - slope * np.minimum(1.0, 1.3 / np.maximum(size, 1e-6)))


def grain(P, n, height, power, eps=0.12):
    """Relieve de una función de altura en el espacio."""
    h = height(P)
    return tilt(n, np.stack([(height(P + eps * np.eye(3)[a]) - h) / eps for a in range(3)], axis=1) * power)


def design(P):
    return np.stack([P[:, 1], -P[:, 0], P[:, 2]], axis=1) / 100.0


# ---------------------------------------------------------------------------
# Piel
# ---------------------------------------------------------------------------

def _licks(k, idx, P, depth):
    """Lengüeta que queda encima en cada punto: altura (cm), avance hacia la punta, distancia al borde e índice."""
    rel = P[:, None] - k["c"][idx]
    L, W = k["L"][idx], k["W"][idx]
    u, v, w = ((rel * k[a][idx]).sum(2) for a in ("d", "s", "n"))
    a = u / L
    v = v - k["curl"][idx] * L * np.clip(a, 0, 1) ** 2
    wide = W * 1.30 * np.sqrt(np.clip(a + 0.22, 0, 1.3)) * np.clip(1 - a, 0, 1) ** 0.62
    e = 1 - np.abs(v) / np.maximum(wide, 1e-3)
    ok = (a > -0.2) & (a < 1) & (e > 0) & (np.abs(w) < 0.7 * L)
    h = np.where(ok, depth * W * (0.95 * np.clip(a, -0.2, 1) + 0.50 * np.sqrt(np.clip(e, 0, 1))), -1.0)
    j = h.argmax(1)
    row = np.arange(len(P))
    hit = h[row, j] > -0.5
    return np.where(hit, h[row, j], 0.0), np.where(hit, a[row, j], 0.5), np.where(hit, e[row, j], 1.0), idx[row, j], np.where(hit, v[row, j] / np.maximum(W[row, j], 1e-3), 0.0), hit


def _swirls(balls, P):
    """Espirales de bruma: `balls` = [(centro, radio, hacia fuera, sentido)] en cm. Devuelve luz (-1 a 1) y pendiente del relieve."""
    light, slope = np.zeros(len(P)), np.zeros((len(P), 3))
    for centre, radius, out, hand in balls:
        rel = P - centre
        x = unit(np.cross((0, 0, 1.0), out))
        y = np.cross(out, x)
        u, v = (rel @ x) / radius * hand, (rel @ y) / radius
        r, a = np.hypot(u, v), np.arctan2(v, u)
        k = (1 - smooth(0.72, 1.02, r)) * smooth(0.05, 0.35, (rel @ out) / radius)
        turn = a + 8.5 * np.sqrt(np.maximum(r, 1e-3))
        wave = np.cos(turn) * smooth(0.0, 0.12, r)
        light = np.where(k > 0, light * (1 - k) + k * wave, light)
        radial = ((rel @ x)[:, None] * x + (rel @ y)[:, None] * y) / np.maximum(r * radius, 1e-3)[:, None]
        slope += radial * (-np.sin(turn) * 0.55 * k * smooth(0.0, 0.2, r))[:, None]
    return light, slope


def pelt(info, P, N, st, pix, ao):
    k, seed = info["licks"], info["seed"]
    Q, n = info["skin"].nearest(P)
    if (n * N).sum() < 0:
        n = -n
    q, up = design(Q), n[:, 2]
    nd = np.stack([n[:, 1], -n[:, 0], n[:, 2]], axis=1)
    idx = np.array([[h[1] for h in k["tree"].find_n(Vector(p), k["many"])] for p in Q])
    amp = np.clip(np.asarray(info["amp"](q), float) * np.ones(len(Q)), 0, 1) if "amp" in info else np.ones(len(Q))
    amp = amp * (1 - info.get("patchy", 0.0) * smooth(0.58, 0.42, cloud3(Q / info.get("broad", 14.0) + seed + 4.0, 75)))
    depth = info.get("depth", 0.30)
    h, a, e, who, v, hit = _licks(k, idx, Q, depth)
    t1 = unit(np.cross(n, np.where(np.abs(up)[:, None] < 0.9, [[0.0, 0.0, 1.0]], [[1.0, 0.0, 0.0]])))
    t2 = np.cross(n, t1)
    eps = 0.5 * max(pix, 0.10)
    slope = sum(((_licks(k, idx, Q + t * eps, depth)[0] - _licks(k, idx, Q - t * eps, depth)[0]) / (2 * eps))[:, None] * t for t in (t1, t2))
    slope = slope * np.minimum(1.0, 1.6 / np.maximum(np.linalg.norm(slope, axis=1, keepdims=True), 1e-6))
    # Hebras finas dentro de cada lengüeta.
    wave = v * 9.0 + 1.4 * np.sin(a * 5 + k["tone"][who] * 9) + 3 * k["tone"][who]
    hair = np.cos(wave)
    W = k["W"][who]
    slope = slope + (k["s"][who] * (-np.sin(wave) * 9.0 / np.maximum(W, 0.2) * 0.012 * W)[:, None]) * hit[:, None] * 2.2
    curl, dent = _swirls(info.get("swirls", ()), Q)            # volutas talladas en los bultos
    amp = amp * (1 - 0.9 * np.minimum(1, 1.4 * np.linalg.norm(dent, axis=1) + np.abs(curl)))
    out = tilt(n, slope * (amp * info.get("power", 0.8))[:, None] + dent)
    broad, fine = cloud3(Q / info.get("broad", 14.0) + seed, 71), cloud3(Q / 3.2 + seed, 73)
    t = info["tone"](q, nd) + 0.12 * (broad - 0.5) + 0.05 * (fine - 0.5) + 0.06 * up
    lit = 0.34 * (a - 0.42) + 0.05 * k["tone"][who] + 0.025 * hair * smooth(0.1, 0.5, a)
    lip = (1 - smooth(0.02, 0.20 + 0.10 * pix, e)) * smooth(0.30, 0.75, a)
    t = t + 0.24 * curl
    t = t + amp * (lit + 0.22 * lip - 0.13 * (1 - smooth(-0.05, 0.26, a)))
    c = ramp(info["ramp"], t)
    for where, colour, power in info.get("tints", ()):
        c = over(c, rgb(colour), power * where(q, nd) * (0.75 + 0.5 * (a - 0.4) * amp))
    c = over(c, rgb(info["ramp"][0]), 0.35 * (1 - ao) ** 1.5)
    gloss = 0.06 + 0.16 * lip * amp + info.get("sheen", 0.0) * smooth(0.5, 0.9, a) * amp
    zero = np.zeros(len(P))
    rest, warn = zero, zero
    if "glow" in info:                                         # (dónde, brillo en reposo, brillo en el aviso)
        where, r, w = info["glow"]
        g = where(q, nd, fine)
        c = over(c, rgb("#ff9d4c"), g)
        rest, warn = r * g, w * g
    return c, rest, warn, gloss, out


# ---------------------------------------------------------------------------
# Mechones, garras y cejas
# ---------------------------------------------------------------------------

def _along(info, P):
    """Avance (0 a 1), vuelta (radianes, 0 en el filo) y radio en cada punto de un mechón."""
    s = np.linspace(0, 1, 64) * info["s"][-1]
    at = lambda key: np.stack([np.interp(s, info["s"], info[key][:, i]) for i in range(3)], axis=1)
    mid, x, y = at("mid"), unit(at("x")), unit(at("y"))
    j = ((P[:, None] - mid[None]) ** 2).sum(2).argmin(1)
    k, m = np.clip(j - 1, 0, 62), np.clip(j, 0, 62)
    best, value = np.full(len(P), 1e9), s[j].copy()
    for i in (k, m):                                           # afina entre los dos tramos vecinos
        e = mid[i + 1] - mid[i]
        t = np.clip(((P - mid[i]) * e).sum(1) / np.maximum((e * e).sum(1), 1e-9), 0, 1)
        d = ((P - mid[i] - e * t[:, None]) ** 2).sum(1)
        value, best = np.where(d < best, s[i] + (s[i + 1] - s[i]) * t, value), np.minimum(d, best)
    off = P - np.stack([np.interp(value, s, mid[:, i]) for i in range(3)], axis=1)
    X, Y = x[j], y[j]
    return value / info["s"][-1], np.arctan2((off * Y).sum(1) / info["flat"], (off * X).sum(1)), np.interp(value, info["s"], info["rad"]), X, Y


def wisp(info, P, N, st, pix, ao):
    s, ang, rad, X, Y = _along(info, P)
    seed, base, tip = info["seed"], info["base"], info["tip"]
    around = np.stack([np.cos(ang) * 1.7, np.sin(ang) * 1.7], axis=1)
    length = info["length"]
    streak = noise3(np.column_stack([around * 1.5 + 5 + seed, s * length / 11.0]), 81)
    thin = noise3(np.column_stack([around * 3.6 + 9 + seed, s * length / 16.0]), 83)
    lines = info.get("lines", 5)
    sway = ang + 1.3 * (noise3(np.column_stack([np.zeros((len(P), 2)) + seed, s * length / 9.0]), 85) - 0.5) + 0.7 * s
    wave = np.cos(lines * sway)
    calm = 1 - smooth(0.80, 1.0, s)
    turn = unit(-np.sin(ang)[:, None] * X + np.cos(ang)[:, None] * Y * info["flat"])
    n = tilt(N, turn * (-np.sin(lines * sway) * 0.42 * calm * info.get("carve", 1.0))[:, None] + turn * ((thin - 0.5) * 0.5 * calm)[:, None])
    cut = info.get("cut", 0.52)
    edge = s - cut + 0.30 * (streak - 0.5) + 0.05 * wave
    k = smooth(-0.015, 0.03 + 0.01 * pix, edge)
    light = 0.10 * wave * calm + 0.18 * (thin - 0.5) + 0.12 * n[:, 2] + info.get("light", 0.0)
    keen = np.abs(np.cos(ang)) ** 6
    c0 = ramp(base, 0.34 + 0.32 * s / max(cut, 0.1) + light + 0.10 * keen - 0.18 * (1 - smooth(0.0, 0.16, s)))
    c1 = ramp(tip, 0.36 + 0.55 * np.clip((s - cut) / max(1 - cut, 0.05), 0, 1) + light + 0.14 * keen)
    c = c0 + (c1 - c0) * k[:, None]
    c = over(c, rgb(tip[3]), 0.42 * smooth(-0.035, -0.005, edge) * (1 - smooth(0.0, 0.035, edge)))
    c = over(c, rgb(base[0]), 0.28 * smooth(0.55, 0.95, -wave) * calm)
    gloss = 0.10 + info.get("sheen", 0.12) * k + 0.08 * keen
    one = np.ones(len(P))
    return c, info.get("rest", 0.0) * k * s, info.get("warn", 0.0) * k * s, gloss * one, n


def ivory(info, P, N, st, pix, ao):
    s, ang, rad, X, Y = _along(info, P)
    ring = noise3(np.column_stack([np.cos(ang) + 3, np.sin(ang) + 3, s * 7 + info["seed"]]), 87)
    c = ramp(info.get("ramp", ("#6b4a4e", "#cdb394", "#f5e8cf", "#fffaf0")), 0.05 + 1.05 * smooth(0.0, 0.55, s) + 0.20 * (ring - 0.5) + 0.12 * N[:, 2])
    c = over(c, rgb("#8a6a66"), 0.25 * smooth(0.62, 0.75, ring))
    z = np.zeros(len(P))
    return c, z, z, np.full(len(P), info.get("gloss", 0.60)), tilt(N, unit(np.cross(N, X)) * ((ring - 0.5) * 0.3)[:, None])


def dark(info, P, N, st, pix, ao):
    """Cejas, cuenca del ojo y hocico: casi negros, con un filo de luz arriba."""
    grainy = cloud3(P / np.array([1.2, 1.2, 1.2]) + info["seed"], 89)
    c = ramp(info.get("ramp", ("#0f0a18", "#1f1630", "#3a2c54", "#6a5790")), 0.24 + 0.26 * smooth(0.3, 0.95, N[:, 2]) + 0.14 * (grainy - 0.5))
    z = np.zeros(len(P))
    return c, z, z, np.full(len(P), info.get("gloss", 0.12)), grain(P, N, lambda p: cloud3(p / 1.1 + info["seed"], 91, 2), 0.12)


def vent(info, P, N, st, pix, ao):
    """Costilla del fuelle: ranura oscura que se enciende con el aviso."""
    s, ang, rad, X, Y = _along(info, P)
    core = smooth(0.35, 0.90, (N * unit(np.asarray(info["out"]))).sum(1)) * smooth(0.0, 0.12, s) * (1 - smooth(0.88, 1.0, s))
    c = over(ramp(("#120a1a", "#23142a", "#3a2338", "#5c3d4c"), 0.35 + 0.35 * N[:, 2]), rgb("#b04a28"), 0.45 * core)
    return c, 0.18 * core, 0.25 + 0.75 * core, np.full(len(P), 0.2), N


# ---------------------------------------------------------------------------
# Luz: ojos y bocas
# ---------------------------------------------------------------------------

EYE = ("#d0641a", "#ffab30", "#ffd458", "#fff6c4")


def _disc(info, P):
    L = (P - info["at"]) @ info["axes"]
    return L[:, 0] / info["size"][0], L[:, 1] / info["size"][1], L[:, 2]


def eye(info, P, N, st, pix, ao):
    """Ojo de luz: aro oscuro, iris con rayos y luna clara abajo, pupila, sombra del párpado y dos brillos. x crece hacia su izquierda."""
    x, y, _z = _disc(info, P)
    soft = 1.4 * pix / info["size"][1]
    r, a = np.hypot(x, y), np.arctan2(y, x)
    lx, ly = info.get("look", (0.0, 0.0))
    px, py = info.get("pupil", (0.40, 0.62))
    pr = np.hypot((x - lx) / px, (y - ly) / py)
    ray = noise3(np.column_stack([np.cos(a) * 4 + 7, np.sin(a) * 4 + 7, r * 1.2 + info["seed"]]), 93)
    t = 0.60 - 0.42 * y - 0.35 * np.clip(r - 0.55, 0, 1) + 0.30 * (ray - 0.5) * smooth(0.2, 0.6, r)
    c = ramp(info.get("ramp", EYE), t)
    c = over(c, rgb("#fff6c8"), 0.75 * smooth(0.62, 0.72, np.hypot(x * 0.92, (y + 0.05) * 1.0)) * smooth(-0.30, -0.62, y) * (1 - smooth(0.80, 0.88, r)))
    c = over(c, rgb("#7a2c12"), 0.75 * smooth(0.84 - soft, 0.95, r))
    iris = 1 - smooth(0.93 - soft, 0.97, r)
    c = over(c, rgb("#24122a"), 1 - iris)
    c = over(c, rgb("#c2541c"), 0.60 * (1 - smooth(0.0, 0.40, pr - 1)))
    pupil = 1 - smooth(1 - soft / py, 1 + soft / py, pr)
    c = over(c, rgb("#1b0f26"), pupil)
    c = over(c, rgb("#5b3060"), 0.5 * pupil * smooth(-0.2, -0.75, (y - ly) / py))
    lid = smooth(0.30, 0.80, y + 0.12 * np.abs(x)) * iris
    c = over(c, rgb("#5e2418"), 0.45 * lid * (1 - pupil))
    gx, gy, gs = info.get("glint", (-0.30, 0.36, 0.20))
    g1 = 1 - smooth(1 - soft / gs, 1 + soft / gs, np.hypot((x - gx) / gs, (y - gy) / (gs * 1.15)))
    g2 = 1 - smooth(0.8, 1.2, np.hypot((x + gx * 0.9) / (gs * 0.45), (y + gy * 1.05) / (gs * 0.45)))
    glint = np.maximum(g1, 0.85 * g2)
    c = over(c, rgb("#ffffff"), glint)
    lamp = iris * (1 - pupil)
    return c, 0.55 * lamp * (1 - 0.5 * lid) + 0.5 * glint, 0.55 * lamp, np.full(len(P), 0.9), N


def fire(info, P, N, st, pix, ao):
    """Bola de brasa: borde anaranjado, cuerpo dorado y un punto casi blanco descentrado."""
    x, y, _z = _disc(info, P)
    r = np.hypot(x, y)
    swirl = noise3(P / 2.6 + 3.0, 105) - 0.5
    c = ramp(("#d8501c", "#ff8a30", "#ffb84c", "#ffd878"), 0.95 - 0.85 * smooth(0.25, 1.0, r) + 0.30 * swirl)
    c = over(c, rgb("#fff3cf"), 1 - smooth(0.26, 0.38, np.hypot(x + 0.20, y - 0.22) + 0.10 * swirl))
    one = np.ones(len(P))
    return c, one, one, 0.6 * one, N


def maw(info, P, N, st, pix, ao):
    """Boca: borde oscuro y rescoldo dentro. En reposo es solo una raya."""
    x, y, _z = _disc(info, P)
    r = np.hypot(x, y)
    hot = 1 - smooth(0.52, 0.80, np.hypot(x * 1.05, (y + 0.10) * 1.15))
    c = ramp(("#0d0714", "#1a0f24", "#1f1230", "#2a1a3c"), 0.4 - 0.3 * r)
    c = over(c, ramp(sp.RAMPS["ember"], 0.20 - 0.75 * y + 0.35 * (1 - r)), hot)
    return c, 0.35 * hot, 0.75 * hot, np.full(len(P), 0.3), N


# ---------------------------------------------------------------------------
# Barro cocido
# ---------------------------------------------------------------------------

def clay(info, P, N, st, pix, ao):
    """Cañón y chimenea: barro de horno con anillos de torno, juntas de ceniza, grietas y hollín hacia la boca."""
    L = (P - info["at"]) @ info["axes"]
    z, rad, seed = L[:, 2], np.hypot(L[:, 0], L[:, 1]), info["seed"]
    end, s = info["length_cm"], st[:, 0]
    inside = s > info.get("mouth", 2.0)
    broad, fine = cloud3(P / 7.0 + seed, 95), cloud3(P / 1.6 + seed, 97)
    lathe = lambda p: 0.20 * np.sin(((p - info["at"]) @ info["axes"][:, 2]) * 2.1 + 2.0 * noise3(p / 6.0 + seed, 99)) + 0.55 * cloud3(p / 2.4 + seed, 101, 2)
    n = grain(P, N, lathe, 0.55)
    t = 0.46 + 0.20 * N[:, 2] + 0.26 * (broad - 0.5) + 0.12 * (fine - 0.5)
    c = ramp(info.get("ramp", ("#2a1c34", "#5a4258", "#927480", "#d3b8ae")), t)
    vein = np.abs(noise3(P / 4.6 + seed * 2.1, 103) - 0.5)
    crack = (1 - smooth(0.0, 0.020 + 0.006 * pix, vein)) * smooth(0.45, 0.60, broad)
    c = over(c, rgb("#1a1124"), 0.8 * crack)
    c = over(c, rgb("#f0dccd"), 0.30 * smooth(0.020, 0.035, vein) * (1 - smooth(0.035, 0.06, vein)) * smooth(0.45, 0.60, broad))
    for z0, z1 in info.get("bands", ()):                       # aros de ceniza prensada
        k = smooth(z0 - 0.15, z0 + 0.15, z) * (1 - smooth(z1 - 0.15, z1 + 0.15, z)) * ~inside
        c = over(c, ramp(sp.RAMPS["ash"], t + 0.10), k)
        c = over(c, rgb("#1a1124"), 0.55 * np.exp(-np.minimum(np.abs(z - z0), np.abs(z - z1)) / 0.35) * (1 - k) * ~inside)
    soot = smooth(0.55 * end, 1.0 * end, z + 5.0 * (fine - 0.5) * 2) * info.get("soot", 0.75)
    c = over(c, rgb("#211827"), soot * 0.8)
    rim = smooth(0.93 * end, 0.985 * end, z) * ~inside
    c = over(c, rgb("#e6c9b4"), 0.55 * rim * smooth(0.40, 0.60, fine + 0.1))
    heat = np.clip((info.get("deep", end) - z) / max(info.get("deep", end) * 0.55, 1.0), 0, 1)
    c = np.where(inside[:, None], over(ramp(("#150c1e", "#2a1626", "#6b2a22", "#c2521f"), 0.15 + 0.85 * heat), rgb("#0f0816"), 0.4 * (fine > 0.62)), c)
    glow = inside * smooth(0.35, 0.9, heat)
    warn = np.maximum(inside * (0.35 + 0.65 * heat), 0.7 * crack * smooth(0.35 * end, 0.8 * end, z))
    return c, 0.45 * glow, 0.8 * warn, 0.10 + 0.25 * rim + 0.10 * smooth(0.5, 0.7, broad), np.where(inside[:, None], N, n)


PAINTERS = {"pelt": pelt, "wisp": wisp, "ivory": ivory, "dark": dark, "eye": eye, "maw": maw, "fire": fire, "clay": clay, "vent": vent}
