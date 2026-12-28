"""Ropa de Teo: camisa ancha remangada, chaleco verde con parches, calzones de media pierna, calcetines gordos y la mochila de aprendiz con
su manta, los planos y el mazo."""

import math

import numpy as np

import alba_cloth_paint as cp
import alba_outfit as ao
import body as bd
import cage as cg
import ciro_cloth_paint as cc
import ciro_outfit as co
import common as c
import creature as cr
import folk_kit as fk
import ilse_outfit
import oren_outfit as oo
import paint as pt
from alba_cloth_paint import Chart, grad
from alba_outfit import cord, uv
from atlas import Atlas
from ciro_cloth_paint import _base, _wedge
from folk_kit import V, around, cloth, lathe, section, sm
from paint import rgb, smooth, spindle

SIZE = 2048
CHARTS = {
    "shirt": (0.86, 0.50, 0.66), "vest": (0.90, 0.50, 0.90), "sleeve": (0.44, 0.24, 0.90), "roll": (0.46, 0.060, 0.90), "breech": (0.72, 0.47, 0.90), "cuff": (0.60, 0.060, 0.80), "leg": (0.32, 0.20, 0.55), "sock": (0.44, 0.17, 0.85),
    "arm": (0.24, 0.24, 0.80), "hand": (0.24, 0.19, 1.15), "nail": (0.020, 0.024, 1.0), "boot": (0.34, 0.30, 0.80), "sole": (0.55, 0.030, 0.6), "kerchief": (0.48, 0.11, 0.95), "knot": (0.045, 0.085, 1.2), "lining": (0.12, 0.12, 0.8),
    "belt": (0.80, 0.044, 0.90), "strap": (0.30, 0.034, 1.0), "silver": (0.05, 0.12, 0.8), "pack": (0.98, 0.46, 0.78), "flap": (0.34, 0.36, 0.90), "bag": (0.17, 0.15, 0.90), "bed": (0.42, 0.48, 0.70), "spiral": (0.125, 0.125, 0.85),
    "plan": (0.14, 0.34, 0.70), "ring": (0.045, 0.045, 0.8), "wood": (0.06, 0.42, 0.70), "steel": (0.12, 0.12, 0.8),
}
ATLAS = Atlas(SIZE, CHARTS)

INK = "#241812"
LINEN = [(0.0, "#a98f4e"), (0.35, "#dcc67c"), (0.65, "#f2e09a"), (1.0, "#fff6cd")]
GREEN = [(0.0, "#20502c"), (0.35, "#3b8044"), (0.65, "#5aa856"), (1.0, "#93d081")]
MOSS = [(0.0, "#1c3f27"), (0.35, "#2f6539"), (0.65, "#43834c"), (1.0, "#73b071")]
BROWN = [(0.0, "#2c211a"), (0.35, "#47382c"), (0.65, "#5f4e3e"), (1.0, "#8b7660")]
WOOL = [(0.0, "#a8987c"), (0.35, "#d8cab0"), (0.65, "#eee4cc"), (1.0, "#fffaea")]
RED = [(0.0, "#7c2612"), (0.35, "#b83f20"), (0.65, "#dc5a30"), (1.0, "#f79465")]
HIDE = [(0.0, "#4d2c14"), (0.35, "#7f5227"), (0.65, "#a56f3c"), (1.0, "#d6a468")]
DARK = [(0.0, "#26140c"), (0.35, "#46291b"), (0.65, "#5f3c2a"), (1.0, "#946a4c")]
STRAW = [(0.0, "#a5823c"), (0.35, "#d8b768"), (0.65, "#efd489"), (1.0, "#fff0bc")]
IRON = [(0.0, "#474e55"), (0.40, "#7f8b93"), (0.70, "#b6c1c6"), (1.0, "#f1f6f7")]
SHIRT_Z, VEST_Z, BREECH_Z = (0.900, 1.392), (0.905, 1.388), (0.448, 0.905)
OPEN = 24.0                       # semiapertura del chaleco, en grados


def shirt_fold(a, z):
    return 0.0030 * np.sin(z * 46 + 2.2 * np.sin(2 * a + 0.6)) * smooth(1.33, 1.24, z) + 0.0030 * np.sin(13 * a) * smooth(1.10, 0.99, z)


def vest_fold(a, z):
    return 0.0036 * np.sin(z * 34 + 1.6 * np.sin(2 * a + 2.0)) * smooth(1.32, 1.22, z) * smooth(0.98, 1.02, z) + 0.0024 * np.sin(9 * a + 1) * smooth(1.08, 0.98, z)


def sleeve_fold(s, a):
    return 0.0060 * np.sin(s * 62 + 2.4 * np.cos(a - 0.4)) * smooth(0.03, 0.09, s) * (0.55 + 0.45 * np.sin(a + 0.6)) + 0.0028 * np.sin(8 * a) * smooth(0.14, 0.22, s)


def breech_fold(a, z):
    """Calzones: frunces en la cintura y en la rodilla, y bolsas entre medias."""
    puff = np.exp(-((z - 0.495) / 0.045) ** 2) + 0.8 * np.exp(-((z - 0.885) / 0.05) ** 2)
    return 0.0052 * np.sin(11 * a + 0.7 * np.sin(2 * a)) * puff + 0.0050 * np.sin(z * 30 + 2.0 * np.cos(a + 0.5)) * smooth(0.50, 0.58, z) * smooth(0.88, 0.80, z)


def params():
    p = bd.ciro_params()
    p.update(sleeve_end=9.0, bracer=(9.0, 9.0), boot_top=9.0)
    p["torso"] = [(z, x * .90, f * .92, bk * .92, y, e) for z, x, f, bk, y, e in p["torso"]]
    return p


# ---------------------------------------------------------------------------
# Malla
# ---------------------------------------------------------------------------

def _trunk(p, z, off):
    """Tronco con holgura: hasta el hombro sigue al cuerpo y de ahí se cierra al cuello."""
    k = sm(1.300, 1.392, z)
    rx, rf, rb, yc = section(p, min(z, 1.33))
    return cg.lerp(rx, 0.066, k ** 1.6) + off, cg.lerp(rf, 0.056, k) + off, cg.lerp(rb, 0.058, k) + off, cg.lerp(yc, 0.010, k)


def shirt(p):
    b = c.Builder()
    zs = np.linspace(SHIRT_Z[1], SHIRT_Z[0], 17)
    P = [around(z, *_trunk(p, z, 0.013 + 0.006 * sm(1.0, 1.15, z) * sm(1.35, 1.25, z)), 52, lambda a, z=z: shirt_fold(a, z), e=2.4) for z in zs]
    cloth(b, P, lambda i, j: uv("shirt", (j / 52 + 0.5) % 1.0 if j < 52 else 0.5, (zs[i] - zs[-1]) / (zs[0] - zs[-1])) if j != 26 else uv("shirt", 1.0, (zs[i] - zs[-1]) / (zs[0] - zs[-1])), c.ACCENT, lambda q: bd.spine_weights(q.z))
    return fk.seal(b, "shirt")


def vest(p):
    b = c.Builder()
    zs, C = np.linspace(VEST_Z[1], VEST_Z[0], 17), 45
    P = []
    for z in zs:
        gap = OPEN + 5 * sm(1.24, 1.37, z) + 5 * sm(1.02, 0.905, z)
        P.append(around(z, *_trunk(p, z, 0.0235 + 0.005 * sm(1.0, 1.15, z) * sm(1.35, 1.25, z) + 0.006 * sm(0.98, 0.905, z)), C, lambda a, z=z: vest_fold(a, z), a0=gap, a1=360 - gap, closed=False, e=2.4))
    N = cloth(b, P, lambda i, j: uv("vest", j / (C - 1), 1 - i / (len(zs) - 1)), lambda i, j: c.OUTFIT_DARK if j in (0, C - 2) or i == len(zs) - 2 else c.OUTFIT, lambda q: bd.spine_weights(q.z), closed=False, lining=(0, "lining", c.OUTFIT_DARK, 0.6), thick=0.0055)
    wf = lambda q: bd.spine_weights(q.z)
    for j in (0, C - 1):                                                                            # vivo del borde de delante
        cord(b, [P[i][j] - V(N[i, j]) * 0.0027 for i in range(len(zs))], 0.0040, wf, sides=6, chart="roll", tile=0.46, region=c.OUTFIT_DARK)
    for i in (5, 8, 11):                                                                            # botones de madera
        q, n = P[i][1].lerp(P[i][2], 0.35), V(N[i, 1])
        x = n.cross(V((0, 0, 1))).normalized()
        ao.dome(b, q + n * 0.0002, (0.0082, 0.0082, 0.0038), (x, n.cross(x), n), wf(q), chart="ring", region=c.BOOTS, rings=3, segs=10)
    return fk.seal(b, "vest")


SLEEVE = [(0.000, .0030, 0), (0.0005, .0220, 0), (0.004, .0370, 0), (0.014, .0470, 0), (0.030, .0525, 0), (0.052, .0565, 0), (0.085, .0595, 0), (0.120, .0615, 0), (0.155, .0625, 0), (0.190, .0620, .003), (0.215, .0570, .003), (0.232, .0500, 0)]
ROLL = [(0.224, .0480, 0), (0.226, .0590, 0), (0.236, .0650, 0), (0.250, .0665, 0), (0.258, .0640, 0), (0.263, .0670, 0), (0.276, .0660, 0), (0.284, .0600, 0), (0.281, .0480, 0), (0.272, .0420, 0)]


def sleeves(p):
    b = c.Builder()
    for sx in (1, -1):
        fk.sleeve(b, p, sx, SLEEVE, "sleeve", c.ACCENT, cols=24, fold=lambda s, a: float(sleeve_fold(s, a)), s_range=(0.0, 0.232))
        fk.sleeve(b, p, sx, ROLL, "roll", c.ACCENT, cols=22, fold=lambda s, a: 0.0016 * math.sin(5 * a + s * 60))
        fk.forearm(b, p, sx, 0.240)
    return fk.seal(b, "sleeves")


def legs(p):
    b = c.Builder()
    zs = np.array([.905, .880, .850, .810, .765, .715, .665, .615, .570, .535, .508, .486, .470, .456, .448])
    rs = np.interp(zs, [.448, .456, .470, .486, .508, .535, .570, .615, .665, .715, .765, .810, .850, .880, .905], [.066, .073, .084, .094, .1015, .1060, .1085, .1085, .1065, .1035, .1000, .0960, .0910, .0850, .0790])
    pts = bd.leg_points(p, 1)
    for sx in (1, -1):
        def wide(a, z):
            """Hacia dentro no pasa del centro: las dos perneras no se cruzan."""
            r = float(np.interp(z, zs[::-1], rs[::-1]))
            ctr = cg.polyline_point(pts, max(p["hip"].z - z, 0.0))[0].x
            s = -math.sin(a)
            return float(breech_fold(a, z)) - (max(0.0, r + 0.004 - (ctr - 0.002) / max(s, 1e-3)) if s > 0.3 else 0.0)
        fk.limb(b, p, sx, list(zs), list(rs), "breech", c.PANTS, cols=34, fold=wide)
        fk.limb(b, p, sx, [.456, .464, .462, .452, .438, .424, .414, .412, .418], [.066, .080, .0880, .0905, .0900, .0905, .0880, .0800, .0660], "cuff", c.OUTFIT_DARK, cols=30, fold=lambda a, z: 0.0014 * math.sin(6 * a))
        fk.limb(b, p, sx, [.470, .435, .400, .365, .330, .295, .270], [.0520, .0505, .0520, .0545, .0540, .0500, .0470], "leg", c.SKIN, cols=18, fold=lambda a, z: 0.004 * max(0.0, -math.cos(a)) * sm(.29, .35, z) * sm(.42, .37, z))
        fk.limb(b, p, sx, [.302, .318, .322, .314, .300, .284, .272, .262, .250, .238, .226, .214, .202, .190, .180], [.0500, .0560, .0630, .0675, .0690, .0685, .0650, .0605, .0650, .0615, .0655, .0610, .0640, .0600, .0580], "sock", c.ACCENT, cols=26,
                fold=lambda a, z: 0.0022 * math.sin(3 * a + z * 70))
    # Cadera: une las dos perneras por arriba y cierra la entrepierna.
    hz = [.908, .896, .870, .840, .812, .790, .776, .772]
    P = [around(z, x, f, bk, 0.006, 44, lambda a, z=z: 0.7 * breech_fold(a * 2, z), e=2.7) for z, x, f, bk in zip(hz, (.120, .124, .128, .130, .126, .104, .054, .006), (.060, .064, .069, .073, .075, .070, .042, .004), (.062, .066, .071, .075, .077, .072, .044, .004))]
    def hip(q):
        k, side = 0.45 * sm(.90, .80, q.z), 0.5 + 0.5 * max(-1.0, min(1.0, q.x / 0.06))
        return {"pelvis": 1 - k, "thigh_l": k * side, "thigh_r": k * (1 - side)}
    cloth(b, P, lambda i, j: uv("breech", 0.34 + 0.16 * abs(((j / 11) % 2) - 1), 0.80 - 0.012 * i), c.PANTS, hip, out=lambda q: V((q.x, q.y - .006, -0.05 if q.z < .79 else 0)))
    return fk.seal(b, "legs")


def belt(p, cling):
    b, n = c.Builder(), 60
    P = around(0.964, *_trunk(p, 0.964, 0.0315), n, lambda a: vest_fold(a, 0.964) * (abs(math.degrees((a + math.pi) % (2 * math.pi) - math.pi)) > OPEN), e=2.4)
    co.strap(b, P, [V((q.x, q.y - 0.004, 0)) for q in P], 0.038, 0.0050, cling, chart="belt", region=c.BOOTS, closed=True, tile=0.80)
    front = P[0] + V((0, -0.0040, 0))
    co.buckle(b, front, V((1, 0, 0)), V((0, 0, 1)), V((0, -1, 0)), 0.046, 0.050, cling, r=0.0028)
    return fk.seal(b, "belt")


def straps(p, cling):
    """Tirantes de la mochila, apoyados en el chaleco."""
    b = c.Builder()
    for sx in (1, -1):
        def on(x, z, off, back=False):
            rx, rf, rb, yc = _trunk(p, z, 0.0305 + off)
            k = max(0.0, 1 - (abs(x) / rx) ** 2.4) ** (1 / 2.4)
            return V((sx * x, yc + rb * k if back else yc - rf * k, z))
        way = [V((sx * 0.100, 0.135, 1.330)), on(0.098, 1.345, 0.006, True), V((sx * 0.099, 0.022, 1.3960)), on(0.099, 1.343, 0.004), on(0.103, 1.290, 0.004), on(0.108, 1.220, 0.004), on(0.116, 1.150, 0.003), on(0.128, 1.090, 0.003), V((sx * 0.1520, 0.022, 1.050)), V((sx * 0.126, 0.100, 1.034)), V((sx * 0.080, 0.165, 1.045))]
        q = cr.catmull(way, 26)
        mid = V((sx * 0.085, 0.02, 0))
        n = [(V((a.x * 0.35, a.y - 0.02, 0)).normalized() + V((0, 0, 1)) * sm(1.32, 1.39, a.z) * 2).normalized() if a.z > 1.10 else V((a.x - mid.x * .4, a.y - 0.02, 0)).normalized() for a in q]
        co.strap(b, q, n, 0.032, 0.0060, cling, chart="strap", region=c.BOOTS, tile=0.30)
        k = 13
        t = (q[k + 1] - q[k - 1]).normalized()
        co.buckle(b, q[k] + n[k] * 0.0035, n[k].cross(t).normalized(), t, n[k], 0.040, 0.030, cling, r=0.0022)
    return fk.seal(b, "straps")


def pack():
    """Mochila grande: cuerpo con costuras, tapa con dos correas, bolsillo, manta enrollada, planos y mazo."""
    b, w = c.Builder(), {"spine_03": 1.0}
    wf, o, X, Y, Z = (lambda q: w), V((0, .220, 1.180)), V((1, 0, 0)), V((0, 1, 0)), V((0, 0, 1))
    ts, C = np.concatenate([[0.0, 0.025, 0.07], np.linspace(0.15, 0.85, 8), [0.93, 0.975, 1.0]]), 40
    P = []
    for t in ts:
        k = max(.02, math.sin(math.pi * min(max(t, .0), 1.0)) ** .28) if 0 < t < 1 else 0.02
        bulge = 1 + 0.030 * math.sin(t * 19)
        P.append([o + V((*[u * k * bulge for u in cg.superellipse(2 * math.pi * j / C - math.pi / 2, .165, .105, 3.2)], cg.lerp(.215, -.235, t))) for j in range(C)])
    cloth(b, P, lambda i, j: uv("pack", j / C, 1 - ts[i]), c.PANTS, wf, out=lambda q: V((q.x, q.y - .22, 0)))
    # Tapa: sigue la parte de arriba y cae por detrás.
    row, xs = [], np.linspace(-1, 1, 11)
    for y, z in ((-.100, .190), (-.085, .222), (-.030, .234), (.045, .236), (.100, .218), (.119, .180), (.124, .130), (.126, .080), (.125, .035), (.121, .004)):
        row.append([o + V((x * .156, y - (0.035 * abs(x) ** 5 if y > .09 else 0), z - 0.030 * abs(x) ** 4 - (0.022 * (1 - abs(x) ** 2) if z == .004 else 0))) for x in xs])
    cloth(b, row, lambda i, j: uv("flap", j / 10, 1 - i / 9), c.BOOTS, wf, closed=False, out=lambda q: V((0, q.y - o.y, max(q.z - o.z - 0.1, 0))), lining=(0, "lining", c.BOOTS, 0.5), thick=0.007)
    for x in (-.075, .075):
        q = [o + V((x, y, z)) for y, z in ((.127, .070), (.131, .020), (.129, -.020), (.122, -.062))]
        co.strap(b, q, [Y] * 4, 0.022, 0.0050, wf, chart="strap", region=c.BOOTS)
        co.buckle(b, o + V((x, .1335, .005)), X, Z, Y, 0.034, 0.030, wf, r=0.0028)
    # Bolsillo de fuelle, con tapa y botón.
    co.plate(b, co.rounded(.170, .125, .30, 4), co.flat_on(o + V((0, .070, -.125)), -X, Z, Y), wf, "bag", c.PANTS, 0.014, 0.062, rings=5, detail=2)
    ao.dome(b, o + V((0, .1440, -.098)), (.0095, .0095, .0050), (-X, Z, Y), w, chart="ring", region=c.BOOTS, rings=3, segs=10)
    # Manta enrollada: dos correas que la aprietan y la espiral en las puntas.
    m = o + V((0, 0, .292))
    pinch = lambda x: 0.0605 - 0.0070 * math.exp(-((abs(x) - .150) / .016) ** 2) + 0.0012 * math.sin(x * 47)
    xr = np.concatenate([np.linspace(-.232, -.172, 4), [-.158, -.150, -.142], np.linspace(-.120, .120, 6), [.142, .150, .158], np.linspace(.172, .232, 4)])
    lathe(b, m, [(xr[0], .050)] + [(x, pinch(x)) for x in xr] + [(xr[-1], .050)], X, "bed", c.ACCENT, w, segs=20, x=Z)
    for s in (1, -1):
        ao.dome(b, m + X * (s * .232), (.0560, .0560, .010), (Y * s, Z, X * s), w, chart="spiral", region=c.ACCENT, rings=3, segs=20)
        ring = [m + X * (s * .150) + Y * (math.cos(a) * .0565) + Z * (math.sin(a) * .0565) for a in np.linspace(0, 2 * math.pi, 24, endpoint=False)]
        co.strap(b, ring, [(q - m - X * (s * .150)) for q in ring], 0.022, 0.0050, wf, chart="strap", region=c.BOOTS, closed=True, tile=0.18)
        co.strap(b, [o + V((s * .150, y, z)) for y, z in ((.052, .250), (.072, .232), (.095, .205))], [Y, Y, Y], 0.020, 0.004, wf, chart="strap", region=c.BOOTS)
    # Planos enrollados.
    for x, ln, r, tl in ((.120, .33, .020, .20), (.155, .24, .0165, .32), (.085, .26, .018, .10)):
        a, e = o + V((x, -.020, .110)), o + V((x + tl * .55, .0, .20 + ln))
        d, L = (e - a).normalized(), (e - a).length
        lathe(b, a, [(0, r * .9), (L * .3, r), (L * .97, r), (L, r * .97), (L * 1.0005, r * .55)], d, "plan", c.ACCENT, w, segs=12, x=Y)
        x_ = d.cross(Y).normalized()
        ao.dome(b, a + d * L, (r * .96, r * .96, .0010), (x_, d.cross(x_), d), w, chart="spiral", region=c.ACCENT, rings=2, segs=12)
    # Mazo de carpintero: mango y cabeza de hierro con zunchos.
    a, e = o + V((-.130, .010, .10)), o + V((-.222, .032, .555))
    d, L = (e - a).normalized(), (e - a).length
    lathe(b, a, [(0, .0095), (L * .5, .0105), (L * .85, .0115), (L * 1.06, .0105)], d, "wood", c.PANTS, w, segs=8)
    ax = (X + Z * .38).normalized()
    hc = a + d * (L * .97)
    lathe(b, hc, [(-.064, .0), (-.064, .026), (-.058, .0325), (-.040, .0335), (-.036, .0290), (.036, .0290), (.040, .0335), (.058, .0325), (.064, .026), (.064, .0)], ax, "steel", c.BOOTS, w, segs=14)
    return fk.seal(b, "pack")


def pieces(p):
    top, coat = shirt(p), vest(p)
    cling = oo.Cling(coat)
    return [top, coat, sleeves(p), legs(p), belt(p, cling), straps(p, cling), oo.kerchief(cling), pack(), fk.hands(p, (0.94, 1.0, 1.0)), oo.boots(p)]


# ---------------------------------------------------------------------------
# Pintura
# ---------------------------------------------------------------------------

def _slope(fn, u, v, eu, ev):
    return (fn(u + eu, v) - fn(u - eu, v)) / 2, (fn(u, v + ev) - fn(u, v - ev)) / 2


def _twill(ch, n, dark, light, op=0.16):
    """Hilos sueltos de la trama."""
    for k in range(n):
        a, b, ln = ch.rng.random(), ch.rng.random(), ch.rng.uniform(3, 8) / 1000
        up = k % 2
        ch.line([(a, b), (a + (0 if up else ln / ch.wm), b + (ln / ch.hm if up else 0))], 0.20, dark if k % 3 else light, op, n=2)


def _patch(ch, a, b, w, h, stops, turn=0.0):
    """Remiendo cosido a puntadas grandes. Medidas en milímetros."""
    q = ch.px([(a, b)])[0]
    m = np.array([[np.cos(turn), np.sin(turn)], [-np.sin(turn), np.cos(turn)]])
    R = lambda k: q + (np.array([(-w, -h), (-w * .1, -h * 1.06), (w, -h), (w * 1.04, 0), (w, h), (0, h * 1.05), (-w, h), (-w * 1.05, 0)]) * k / 2) @ m * ch.k
    ch.cv.paint(ch.cv.soft(ch.cv.shape(R(1.08) + np.array([0.8, -1.4]) * ch.k), 1.2 * ch.k), rgb(stops[0][1]), 0.55, ch.clip)
    ch.cv.paint(ch.cv.shape(R(1.0)), rgb(stops[2][1]), 1.0, ch.clip)
    ch.cv.paint(ch.cv.soft(ch.cv.shape(R(0.80)), 2.0 * ch.k), rgb(stops[3][1]), 0.30, ch.clip)
    edge = R(0.94)
    for p0, p1 in zip(edge, np.roll(edge, -1, 0)):
        n = max(int(np.linalg.norm(p1 - p0) / (4.2 * ch.k)), 1)
        out = (p0 + p1) / 2 - q
        out = out / max(np.linalg.norm(out), 1e-6)
        for i in range(n):
            s = p0 + (p1 - p0) * (i + 0.5) / n
            ch.cv.paint(ch.cv.shape(pt.brush(np.stack([s - out * 1.8 * ch.k, s, s + out * 2.6 * ch.k]), 0.45 * ch.k)), rgb(LINEN[3][1]), 0.95, ch.clip)


def _shirt(ch):
    """a = 0.5 delante."""
    z0, z1 = SHIRT_Z

    def tone(a, b):
        t, z = (a - 0.5) * 2 * np.pi, z0 + (z1 - z0) * b
        du, dv = _slope(shirt_fold, t, z, 0.03, 0.003)
        return grad(LINEN, np.clip(0.62 - 60 * du - 80 * dv + 12 * shirt_fold(t, z), 0, 1))

    ch.fill(tone)
    D, L = LINEN[0][1], LINEN[3][1]
    _twill(ch, 700, D, L, 0.15)
    for s in (-1, 1):
        ch.tint(lambda a, b, s=s: smooth(0.045, 0.0, np.abs(a - 0.5 - s * 0.085)), D, 0.60)              # sombra del chaleco
        for q in ((0.5 + s * 0.050, 0.80, -s * 0.040, -0.16, 4.4), (0.5 + s * 0.055, 0.60, -s * 0.045, -0.10, 3.8), (0.5 + s * 0.030, 0.20, s * 0.010, 0.16, 4.0), (0.5 + s * 0.055, 0.22, -s * 0.004, 0.13, 3.6)):
            _wedge(ch, *q, D, L, 0.55)
    ch.tint(lambda a, b: smooth(0.86, 0.97, b), D, 0.75)
    ch.tint(lambda a, b: smooth(0.22, 0.12, b), D, 0.55)
    for a in (0.482, 0.518):
        ch.seam([(a, 0.0), (a, 0.5), (a, 0.98)], dark=D, light=L, stitch=True)
    for b_ in (0.24, 0.42, 0.60, 0.78):
        q = ch.px([(0.5, b_)])[0]
        ch.cv.paint(ch.cv.ellipse(q[0] + 0.6 * ch.k, q[1] - 0.9 * ch.k, 4.6 * ch.k, 4.6 * ch.k), rgb(D), 0.8, ch.clip)
        ch.cv.paint(ch.cv.ellipse(q[0], q[1], 4.2 * ch.k, 4.2 * ch.k), rgb(HIDE[2][1]), 1.0, ch.clip)
        for x, y in ((-1, 1), (1, 1), (-1, -1), (1, -1)):
            ch.cv.paint(ch.cv.ellipse(q[0] + x * 1.2 * ch.k, q[1] + y * 1.2 * ch.k, 0.55 * ch.k, 0.55 * ch.k, n=10), rgb(DARK[0][1]), 1.0, ch.clip)


def _vest(ch):
    """a de su izquierda (delante) a su derecha pasando por la espalda (0.5)."""
    z0, z1 = VEST_Z
    ang = lambda a: np.radians(OPEN + (360 - 2 * OPEN) * a)

    def tone(a, b):
        t, z = ang(a), z0 + (z1 - z0) * b
        du, dv = _slope(vest_fold, t, z, 0.03, 0.003)
        return np.clip(0.56 - 50 * du - 85 * dv + 12 * vest_fold(t, z) + 0.05 * np.sin(b * 7), 0, 1)

    ch.fill(lambda a, b: grad(GREEN, tone(a, b)))
    D, L = GREEN[0][1], GREEN[3][1]
    _twill(ch, 1100, D, L, 0.18)
    ch.tint(lambda a, b: smooth(0.10, 0.0, np.abs(a - 0.21)) * smooth(0.4, 0.9, b) + smooth(0.10, 0.0, np.abs(a - 0.79)) * smooth(0.4, 0.9, b), D, 0.45)
    ch.tint(lambda a, b: smooth(0.93, 1.0, b) + smooth(0.20, 0.14, b) * smooth(0.06, 0.12, b), D, 0.60)
    for s in (0, 1):
        m = lambda a, s=s: abs(s - a)
        ch.poly([(m(0), 0), (m(0.030), 0), (m(0.030), 1), (m(0), 1)], MOSS[2][1])                       # vista del borde
        ch.line([(m(0.030), 0.0), (m(0.030), 0.5), (m(0.030), 1.0)], 0.5, D, 0.9)
        ch.seam([(m(0.024), 0.02), (m(0.024), 0.5), (m(0.024), 0.98)], dark=D, light=L, stitch=True)
        ch.seam([(m(0.225), 0.05), (m(0.225), 0.4), (m(0.215), 0.72)], dark=D, light=L, stitch=True)
        ch.seam([(m(0.030), 0.88), (m(0.10), 0.885), (m(0.19), 0.90)], dark=D, light=L)
        # Bolsillo con cartera.
        x0, x1 = 0.062, 0.160
        ch.poly([(m(x0), 0.40), (m(x1), 0.42), (m(x1), 0.24), (m((x0 + x1) / 2), 0.215), (m(x0), 0.24)], MOSS[2][1], 0.70)
        ch.seam([(m(x0), 0.40), (m(x0), 0.24), (m((x0 + x1) / 2), 0.215), (m(x1), 0.24), (m(x1), 0.42)], dark=D, light=L, stitch=True)
        ch.poly([(m(x0 - .005), 0.445), (m(x1 + .005), 0.465), (m(x1 + .004), 0.405), (m((x0 + x1) / 2), 0.365), (m(x0 - .004), 0.385)], GREEN[2][1])
        ch.line([(m(x0 - .004), 0.385), (m((x0 + x1) / 2), 0.365), (m(x1 + .004), 0.405)], 0.9, D, 0.9)
        for q in ((m(0.20), 0.80, m(0.13) - m(0.20), -0.10, 4.4), (m(0.21), 0.62, m(0.14) - m(0.21), -0.07, 4.0), (m(0.19), 0.17, m(0.17) - m(0.19), 0.13, 3.8), (m(0.10), 0.16, m(0.11) - m(0.10), 0.09, 3.6), (m(0.36), 0.66, m(0.29) - m(0.36), -0.13, 4.6)):
            _wedge(ch, *q, D, L, 0.55)
    _patch(ch, 0.118, 0.655, 46, 40, STRAW, 0.18)
    ch.tint(lambda a, b: smooth(0.055, 0.045, b), MOSS[1][1], 0.9)
    ch.seam([(a, 0.055) for a in np.linspace(0, 1, 24)], dark=D, light=L, stitch=True)
    ch.seam([(0.5, 0.05), (0.5, 0.5), (0.5, 0.97)], dark=D, light=L)


def _sleeve(ch):
    """a = 0.5 fuera; b = 0 en el hombro."""
    def tone(a, b):
        t, s = (a - 0.5) * 2 * np.pi, 0.232 * b
        du, dv = _slope(lambda u, v: sleeve_fold(v, u), t, s, 0.04, 0.003)
        return grad(LINEN, np.clip(0.62 - 34 * du + 62 * dv + 14 * sleeve_fold(s, t), 0, 1))

    ch.fill(tone)
    D, L = LINEN[0][1], LINEN[3][1]
    _twill(ch, 420, D, L, 0.15)
    ch.tint(lambda a, b: smooth(0.30, 0.46, np.abs(a - 0.5)), D, 0.50)
    ch.tint(lambda a, b: smooth(0.90, 1.0, b), D, 0.70)
    ch.seam([(a, 0.13) for a in np.linspace(0, 1, 14)], dark=D, light=L, stitch=True)
    for k in range(9):
        _wedge(ch, (k + 0.5) / 9, 0.94, 0.02 * math.sin(k * 1.9), -0.22 - 0.10 * math.sin(k * 2.6), 4.0, D, L, 0.52)
    for q in ((0.62, 0.20, 0.10, 0.18, 4.6), (0.40, 0.24, -0.12, 0.14, 4.4), (0.50, 0.42, 0.14, 0.12, 4.2), (0.30, 0.55, 0.12, 0.10, 4.0)):
        _wedge(ch, *q, D, L, 0.50)


def _roll(ch):
    ch.fill(lambda a, b: grad(LINEN, np.clip(0.62 + 0.30 * np.sin(b * 15 + 0.8 * np.sin(a * 12)), 0, 1)))
    for b_ in (0.36, 0.62):
        ch.line([(a, b_ + 0.03 * math.sin(a * 19)) for a in np.linspace(0, 1, 26)], 0.9, LINEN[0][1], 0.75)
    ch.tint(lambda a, b: smooth(0.16, 0.0, b) + smooth(0.88, 1.0, b), LINEN[0][1], 0.75)
    for k in range(10):
        _wedge(ch, (k + 0.4) / 10, 0.88, 0.02 * math.sin(k * 2.2), -0.45, 2.6, LINEN[0][1], LINEN[3][1], 0.40)


def _breech(ch):
    """a = 0.5 delante; b = altura."""
    z0, z1 = BREECH_Z

    def tone(a, b):
        t, z = (a - 0.5) * 2 * np.pi, z0 + (z1 - z0) * b
        du, dv = _slope(breech_fold, t, z, 0.03, 0.004)
        return grad(BROWN, np.clip(0.56 - 42 * du - 60 * dv + 14 * breech_fold(t, z), 0, 1))

    ch.fill(tone)
    D, L = BROWN[0][1], BROWN[3][1]
    _twill(ch, 1100, D, L, 0.22)
    ch.tint(lambda a, b: smooth(0.13, 0.0, b), INK, 0.55)
    ch.tint(lambda a, b: smooth(0.90, 1.0, b), INK, 0.65)
    ch.tint(lambda a, b: smooth(0.10, 0.0, np.minimum(a, 1 - a)), INK, 0.30)
    for k in range(13):
        _wedge(ch, (k + 0.5) / 13, 0.05, 0.012 * math.sin(k * 2.3), 0.16 + 0.07 * math.sin(k * 1.7), 4.2, BROWN[0][1], L, 0.40)
        _wedge(ch, (k + 0.2) / 13, 0.94, 0.010 * math.sin(k * 1.9), -0.12 - 0.05 * math.sin(k * 2.7), 3.8, BROWN[0][1], L, 0.34)
    for q in ((0.36, 0.62, 0.12, -0.05, 6.0), (0.64, 0.50, -0.12, -0.05, 6.0), (0.40, 0.36, 0.11, 0.05, 4.2), (0.80, 0.60, 0.08, -0.09, 4.4), (0.16, 0.48, 0.09, 0.07, 4.2)):
        _wedge(ch, *q, BROWN[0][1], L, 0.34)
    ch.seam([(0.74, 0.03), (0.74, 0.5), (0.74, 0.97)], dark=INK, light=L, stitch=True)
    ch.seam([(0.24, 0.03), (0.24, 0.5), (0.24, 0.97)], dark=INK, light=L, stitch=True)
    ch.seam([(0.60, 0.95), (0.66, 0.86), (0.735, 0.80)], dark=INK, light=L, stitch=True)                 # bolsillo sesgado
    _patch(ch, 0.50, 0.235, 74, 62, MOSS, -0.08)


def _cuff(ch):
    ch.fill(lambda a, b: grad(MOSS, np.clip(0.60 + 0.24 * np.sin(b * 9 + 0.5 * np.sin(a * 13)), 0, 1)))
    _twill(ch, 160, MOSS[0][1], MOSS[3][1], 0.25)
    ch.tint(lambda a, b: smooth(0.16, 0.0, b) + smooth(0.86, 1.0, b), MOSS[0][1], 0.75)
    for b_ in (0.34, 0.66):
        ch.seam([(a, b_) for a in np.linspace(0, 1, 26)], dark=MOSS[0][1], light=MOSS[3][1], stitch=True)


def _sock(ch):
    """Lana gorda: canalé, dos rayas y arrugas."""
    ch.fill(lambda a, b: grad(WOOL, np.clip(0.58 + 0.22 * np.sin(b * 38 + 1.2 * np.sin(a * 9)) + 0.14 * np.sin(a * 2 * np.pi * 34), 0, 1)))
    ch.tint(lambda a, b: smooth(0.12, 0.0, b) + smooth(0.92, 1.0, b), WOOL[0][1], 0.80)
    for b0, b1 in ((0.700, 0.745), (0.775, 0.800)):
        ch.tint(lambda a, b, b0=b0, b1=b1: smooth(b0 - .004, b0 + .004, b) * smooth(b1 + .004, b1 - .004, b), RED[1][1], 0.85)
    for k in range(34):
        ch.line([((k + 0.75) / 34, 0.02), ((k + 0.75) / 34, 0.5), ((k + 0.75) / 34, 0.98)], 0.55, WOOL[0][1], 0.42)
    for b_ in (0.20, 0.36, 0.52):
        ch.line([(a, b_ + 0.03 * math.sin(a * 17 + b_ * 20)) for a in np.linspace(0, 1, 30)], 1.0, "#8d7a5c", 0.55, soft=0.5)


def _limb_skin(ch, skin, knee=False):
    ch.fill(lambda a, b: np.broadcast_to(rgb(skin), a.shape + (3,)))
    if knee:                                                          # a = 0.5 delante; b = altura
        ch.tint(lambda a, b: smooth(0.62, 1.0, b), "#b06a50", 0.80)
        ch.tint(lambda a, b: smooth(0.26, 0.42, np.abs(a - 0.5)), "#d08a70", 0.55)
        ch.tint(lambda a, b: smooth(0.24, 0.0, b), "#b06a50", 0.60)
        ch.line([(0.47, 0.60), (0.47, 0.40), (0.48, 0.24)], spindle(3.0), "#fff0da", 0.50, soft=1.6)
    else:
        ch.tint(lambda a, b: smooth(0.22, 0.02, b), "#b06a50", 0.85)
        ch.tint(lambda a, b: smooth(0.26, 0.44, np.abs(a - 0.5)) * smooth(0.95, 0.70, b), "#d08a70", 0.45)
        ch.line([(0.50, 0.36), (0.51, 0.55), (0.51, 0.74)], spindle(2.6), "#fff0da", 0.45, soft=1.5)


def _kerchief(ch):
    """Pañuelo rojo con cenefa clara. a = 0 delante (mismas arrugas que la malla)."""
    f = lambda a, b: np.sin(2 * np.pi * (b * 2.6 + 0.35 * np.cos(2 * np.pi * a) + 0.12 * np.sin(6 * np.pi * a)))
    ch.fill(lambda a, b: grad(RED, np.clip(0.58 + 0.28 * f(a, b), 0, 1)))
    _twill(ch, 260, RED[0][1], RED[3][1], 0.20)
    ch.tint(lambda a, b: smooth(-0.62, -0.82, f(a, b)), RED[0][1], 0.75)
    for b_ in (0.085, 0.125):
        ch.line([(a, b_) for a in np.linspace(0, 1, 30)], 0.8, LINEN[2][1], 0.92)


def _knot(ch):
    _base(ch, RED, 0.60, 0.08)
    for q in ((0.5, 0.95, -0.28, -0.70, 4.6), (0.5, 0.95, 0.26, -0.74, 4.6), (0.5, 0.92, 0.02, -0.80, 3.8)):
        _wedge(ch, *q, RED[0][1], RED[3][1], 0.65)
    for d in (0.07, 0.12):
        ch.line([(0.0, 0.40 + d), (0.10, 0.36 + d), (0.60, 0.0 + d), (1.0, 0.42 + d)], 0.8, LINEN[2][1], 0.9)


def _leather(ch, stops, n=90):
    """Cuero: fondo, poros y arañazos claros."""
    _base(ch, stops, 0.58, 0.06)
    for _ in range(n):
        a, b, ln, t = ch.rng.random(), ch.rng.random(), ch.rng.uniform(3, 12) / 1000, ch.rng.uniform(0, 6.3)
        ch.line([(a, b), (a + math.cos(t) * ln / ch.wm, b + math.sin(t) * ln / ch.hm)], spindle(0.45), stops[3][1] if _ % 3 else stops[0][1], 0.30, n=2)


def _strap(ch, stops, stitch=True):
    _leather(ch, stops, 14)
    ch.tint(lambda a, b: smooth(0.26, 0.06, b), INK, 0.60)
    ch.tint(lambda a, b: smooth(0.80, 0.94, b), stops[3][1], 0.45)
    if stitch:
        for b in (0.20, 0.80):
            n = int(ch.wm * 1000 / 9)
            for k in range(n):
                ch.line([((k + 0.2) / n, b), ((k + 0.45) / n, b), ((k + 0.7) / n, b)], 0.45, STRAW[2][1], 0.80, n=2)


def _pack(ch):
    """Cuerpo de la mochila; a = 0.5 es la cara de fuera."""
    ch.fill(lambda a, b: grad(HIDE, np.clip(0.56 + 0.10 * np.sin(b * 19 + 1.0) + 0.06 * np.sin(a * 17 + b * 6), 0, 1)))
    D, L = HIDE[0][1], HIDE[3][1]
    for k in range(240):
        a, b, ln, t = ch.rng.random(), ch.rng.random(), ch.rng.uniform(4, 16) / 1000, ch.rng.uniform(0, 6.3)
        ch.line([(a, b), (a + math.cos(t) * ln / ch.wm, b + math.sin(t) * ln / ch.hm)], spindle(0.5), L if k % 3 else D, 0.28, n=2)
    ch.tint(lambda a, b: smooth(0.26, 0.04, b) + smooth(0.86, 1.0, b), D, 0.62)
    ch.tint(lambda a, b: smooth(0.24, 0.10, np.minimum(a, 1 - a)), D, 0.55)
    for a in (0.285, 0.715):
        ch.line([(a, 0.0), (a, 0.5), (a, 1.0)], 3.2, HIDE[1][1], 0.9)
        for s in (-0.007, 0.007):
            ch.seam([(a + s, 0.02), (a + s, 0.5), (a + s, 0.98)], dark=D, light=STRAW[2][1], stitch=True)
    ch.seam([(a, 0.135) for a in np.linspace(0.29, 0.71, 14)], dark=D, light=STRAW[2][1], stitch=True)
    for q in ((0.36, 0.80, 0.02, -0.16, 5.0), (0.64, 0.82, -0.02, -0.18, 5.0), (0.32, 0.30, 0.05, 0.10, 4.6), (0.68, 0.28, -0.05, 0.11, 4.6), (0.50, 0.55, 0.05, -0.05, 4.0), (0.22, 0.60, -0.02, -0.16, 4.4), (0.78, 0.58, 0.02, -0.17, 4.4)):
        _wedge(ch, *q, D, L, 0.55)
    _patch(ch, 0.375, 0.42, 48, 42, GREEN, -0.22)


def _flap(ch):
    _leather(ch, DARK, 90)
    D, L = DARK[0][1], DARK[3][1]
    ch.tint(lambda a, b: smooth(0.62, 0.70, b) * smooth(0.84, 0.76, b), L, 0.40)                          # doblez gastado
    edge = [(0.045, 0.99), (0.045, 0.30), (0.055, 0.13), (0.20, 0.075), (0.5, 0.055), (0.80, 0.075), (0.945, 0.13), (0.955, 0.30), (0.955, 0.99)]
    ch.seam(edge, dark=D, light=STRAW[2][1], stitch=True)
    for q in ((0.30, 0.55, 0.05, -0.16, 5.0), (0.70, 0.55, -0.06, -0.15, 5.0), (0.50, 0.62, 0.02, -0.20, 4.6)):
        _wedge(ch, *q, D, L, 0.50)
    # Marca del taller: una escuadra y un martillo grabados.
    for pts, h in (([(0.42, 0.30), (0.42, 0.42), (0.42, 0.44)], 2.4), ([(0.42, 0.30), (0.50, 0.30), (0.58, 0.30)], 2.4), ([(0.47, 0.34), (0.53, 0.41), (0.56, 0.45)], 1.8), ([(0.525, 0.47), (0.56, 0.45), (0.595, 0.425)], 3.4)):
        ch.line(pts, h, D, 0.90)
        ch.line([(a + 0.004, b - 0.006) for a, b in pts], h * 0.35, L, 0.55)


def _bag(ch):
    _leather(ch, HIDE, 40)
    D, L = HIDE[0][1], HIDE[3][1]
    ch.tint(lambda a, b: smooth(0.20, 0.0, b) + smooth(0.40, 0.5, np.abs(a - 0.5)), D, 0.60)
    ch.poly([(0.0, 1.0), (1.0, 1.0), (1.0, 0.66), (0.72, 0.60), (0.5, 0.585), (0.28, 0.60), (0.0, 0.66)], HIDE[1][1], 0.95)
    ch.line([(0.0, 0.655), (0.28, 0.595), (0.5, 0.58), (0.72, 0.595), (1.0, 0.655)], 1.3, INK, 0.75)
    ch.seam([(0.03, 0.69), (0.28, 0.635), (0.5, 0.62), (0.72, 0.635), (0.97, 0.69)], dark=D, light=STRAW[2][1], stitch=True)
    ch.seam([(0.07, 0.62), (0.08, 0.16), (0.25, 0.07), (0.5, 0.05), (0.75, 0.07), (0.92, 0.16), (0.93, 0.62)], dark=D, light=STRAW[2][1], stitch=True)


def _bed(ch):
    """Manta: a = vuelta, b = a lo largo; rayas de tejido y el canto."""
    ch.fill(lambda a, b: grad(STRAW, np.clip(0.60 + 0.10 * np.sin(b * 60 + 2 * np.sin(a * 6)) + 0.10 * np.cos((a - 0.05) * 2 * np.pi), 0, 1)))
    _twill(ch, 700, STRAW[0][1], STRAW[3][1], 0.24)
    for b_ in (0.045, 0.075, 0.925, 0.955, 0.40, 0.43, 0.57, 0.60):
        ch.line([(a, b_) for a in np.linspace(0, 1, 20)], 2.6 if b_ in (0.045, 0.955) else 1.6, RED[1][1] if b_ in (0.045, 0.955, 0.43, 0.57) else MOSS[2][1], 0.85)
    for b_ in (0.19, 0.81):
        ch.tint(lambda a, b, b_=b_: np.exp(-((b - b_) / 0.030) ** 2), STRAW[0][1], 0.75)
        for k in range(16):
            _wedge(ch, (k + 0.5) / 16, b_ + 0.03, 0.01 * math.sin(k * 2.1), 0.07, 3.0, STRAW[0][1], STRAW[3][1], 0.45)
            _wedge(ch, (k + 0.1) / 16, b_ - 0.03, 0.01 * math.sin(k * 1.7), -0.07, 3.0, STRAW[0][1], STRAW[3][1], 0.45)
    ch.line([(0.62 + 0.004 * math.sin(b * 30), b) for b in np.linspace(0, 1, 24)], 1.4, STRAW[0][1], 0.85)


def _spiral(ch):
    ch.fill(lambda a, b: grad(WOOL, np.clip(0.55 + 0.3 * (b - 0.5), 0, 1)))
    t = np.linspace(0.4, 2 * np.pi * 4.6, 150)
    r = 0.46 * t / t[-1]
    ch.line(np.stack([0.5 + r * np.cos(t), 0.5 + r * np.sin(t)], 1), 1.5, STRAW[0][1], 0.95)
    ch.line(np.stack([0.5 + (r + 0.022) * np.cos(t), 0.5 + (r + 0.022) * np.sin(t)], 1), 0.7, WOOL[3][1], 0.7)


def _plan(ch):
    """Papel de los planos, con trazos de tinta y el borde de la hoja."""
    ch.fill(lambda a, b: grad(WOOL, np.clip(0.62 + 0.16 * np.cos((a - 0.3) * 2 * np.pi), 0, 1)))
    ch.line([(0.55, 0.0), (0.55, 0.5), (0.55, 1.0)], 0.9, WOOL[0][1], 0.95)
    for b_ in (0.62, 0.70, 0.78, 0.86):
        ch.line([(0.05, b_), (0.25, b_ + 0.01), (0.47, b_)], 0.6, "#4c7f9c", 0.75)
    ch.line([(0.12, 0.58), (0.12, 0.75), (0.12, 0.92)], 0.6, "#4c7f9c", 0.75)
    ch.tint(lambda a, b: smooth(0.40, 0.10, b), WOOL[0][1], 0.70)
    for b_ in (0.955, 0.985):
        ch.line([(0, b_), (0.5, b_), (1, b_)], 0.5, WOOL[0][1], 0.8)


def _wood(ch):
    ch.fill(lambda a, b: grad(HIDE, np.clip(0.60 + 0.16 * np.cos((a - 0.3) * 2 * np.pi) + 0.05 * np.sin(b * 23), 0, 1)))
    for k in range(9):
        a = (k + 0.4) / 9
        ch.line([(a, 0.02), (a + 0.02 * math.sin(k), 0.5), (a, 0.98)], 0.45, HIDE[0][1], 0.55)


def _steel(ch):
    """Cabeza del mazo: b a lo largo, con los dos zunchos."""
    ch.fill(lambda a, b: grad(IRON, np.clip(0.50 + 0.34 * np.sin(b * 14 + 0.6) + 0.14 * np.cos((a - 0.25) * 2 * np.pi), 0, 1)))
    ch.tint(lambda a, b: smooth(0.40, 0.42, b) * smooth(0.60, 0.58, b), HIDE[1][1], 0.92)
    for b_ in (0.41, 0.59, 0.22, 0.78):
        ch.line([(0, b_), (0.5, b_), (1, b_)], 1.0, IRON[0][1], 0.9)
    for k in range(20):
        a, b, t = ch.rng.random(), ch.rng.random(), ch.rng.uniform(0, 6.3)
        ch.line([(a, b), (a + 0.05 * math.cos(t), b + 0.05 * math.sin(t))], spindle(0.4), IRON[3][1], 0.5, n=2)


def _ring(ch):
    """Botón de madera visto de frente."""
    ch.fill(lambda a, b: grad(HIDE, np.clip(1.05 - 1.5 * np.abs(np.hypot(a - 0.46, b - 0.54) - 0.12), 0, 1)))
    for a, b in ((0.40, 0.42), (0.60, 0.42), (0.40, 0.60), (0.60, 0.60)):
        q = ch.px([(a, b)])[0]
        ch.cv.paint(ch.cv.ellipse(q[0], q[1], 0.055 * ch.w, 0.055 * ch.h, n=12), rgb(DARK[0][1]), 1.0, ch.clip)


def paint_texture(path, name, skin):
    cv = pt.Canvas(SIZE, SIZE, (0, SIZE), (0, SIZE), ss=2)
    rng = np.random.default_rng(33)
    ch = lambda n: Chart(cv, n, rng)
    for n, fn in (("shirt", _shirt), ("vest", _vest), ("sleeve", _sleeve), ("roll", _roll), ("breech", _breech), ("cuff", _cuff), ("sock", _sock), ("kerchief", _kerchief), ("knot", _knot), ("pack", _pack), ("flap", _flap), ("bag", _bag),
                  ("bed", _bed), ("spiral", _spiral), ("plan", _plan), ("wood", _wood), ("steel", _steel), ("ring", _ring), ("sole", cc._sole)):
        fn(ch(n))
    _limb_skin(ch("arm"), skin)
    _limb_skin(ch("leg"), skin, True)
    cp._hand(ch("hand"), skin)
    ch("hand").tint(lambda a, b: smooth(0.17, 0.10, b), skin, 1.0)                        # muñeca a la vista: sin la sombra del puño
    ch("nail").fill(lambda a, b: grad([(0.0, "#dc9a80"), (0.8, "#f2c0a4"), (0.92, "#fff0e0"), (1.0, "#fff0e0")], b))
    ilse_outfit.paint_boot(ch("boot"), DARK, STRAW[2][1])
    _strap(ch("strap"), DARK)
    _strap(ch("belt"), DARK)
    cc._shine(ch("silver"), IRON)
    ch("lining").fill(lambda a, b: grad([(0.0, "#1c3f27"), (1.0, "#2f6539")], np.clip(0.5 + 0.2 * np.sin(a * 60), 0, 1)))
    color, a = cv.result(rgb(HIDE[1][1]))
    return pt.save_image(name, np.concatenate([color, np.ones_like(a)[..., None]], axis=-1), path)
