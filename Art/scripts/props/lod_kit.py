"""LOD lejanos de la obra de piedra: las mismas piezas que el LOD 0 con menos triángulos.

- `prune`: quita las caras que no se ven desde ningún punto de fuera (juntas, asientos, dorsos).
- `match`: iguala el color de cada pieza al que enseña el LOD 0 en los mismos sitios, para que el cambio no se note.

Los dos trabajan sobre un `Kit` ya construido y no gastan azar: el resultado es siempre el mismo.
"""

import math
import types

import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

import nature as nat
import village_kit
from nature import unit

FAR = 5000.0
STONE = village_kit.CANON.index("Stone")


def backing(k, *boxes):
    """Cajas (centro, medidas) que tapan el fondo de las juntas en el LOD 2. No gastan azar: lo demás no se mueve.

    Devuelve los números de sus piezas, para `match`.
    """
    state, first = k.rng.get_state(), k.part + 1
    for center, size in boxes:
        k.box("Stone", center, size, bevel=0, tone=0.4, shade=0.6, skip="z")
    k.rng.set_state(state)
    return tuple(range(first, k.part + 1))


def _tree(k):
    return BVHTree.FromPolygons([tuple(p) for p in k.co], k.faces)


def _spots(size):
    """Puntos de una cara (pesos de sus vértices), cada vez más juntos: las grandes se ven solo a trozos."""
    yield from ((1 / 3, 1 / 3, 1 / 3), (0.8, 0.1, 0.1), (0.1, 0.8, 0.1), (0.1, 0.1, 0.8))
    n = int(min(60, size / 5.0))
    for i in range(n):
        for j in range(n - i):
            a, b = (i + 1 / 3) / n, (j + 1 / 3) / n
            yield 1 - a - b, a, b


def prune(k, least=None, rays=64):
    """Quita las caras de piedra cuya parte visible es menor que `least` (0 = tapada del todo, 1 = a cielo abierto).

    En el LOD 2 el fondo tapa las juntas y se puede quitar más.
    """
    least = least or (0.03, 0.03, 0.12)[k.lod]
    drop, k.hidden = set(k.hidden), []
    k.whole = types.SimpleNamespace(co=list(k.co), faces=list(k.faces), part_of=list(k.part_of))
    tree = _tree(k)
    golden = math.pi * (3 - math.sqrt(5))
    hemi = np.array([(math.sqrt((i + 0.5) / rays) * math.cos(i * golden), math.sqrt((i + 0.5) / rays) * math.sin(i * golden),
                      math.sqrt(1 - (i + 0.5) / rays)) for i in range(rays)])
    keep = []
    for i, (f, m) in enumerate(zip(k.faces, k.mat)):
        if i in drop:
            continue
        if m != STONE:
            keep.append(i)
            continue
        tri = np.array([k.co[j] for j in f])
        n = np.cross(tri[1] - tri[0], tri[2] - tri[0])
        size = float(np.linalg.norm(n)) ** 0.5
        n = unit(n)
        u, v = nat.tangents(n)
        dirs = hemi @ np.array([u, v, n])
        for w in _spots(size):
            start = Vector(np.array(w) @ tri + n * 0.05)
            free = sum(tree.ray_cast(start, Vector(d), FAR)[0] is None for d in dirs)
            if free >= least * rays:
                keep.append(i)
                break
    used = sorted({j for i in keep for j in k.faces[i]})
    at = {j: n for n, j in enumerate(used)}
    k.faces = [tuple(at[j] for j in k.faces[i]) for i in keep]
    k.mat, k.part_of = [k.mat[i] for i in keep], [k.part_of[i] for i in keep]
    for name in ("co", "no", "col", "uv", "moss"):
        if getattr(k, name, None):
            setattr(k, name, [getattr(k, name)[j] for j in used])


def _views(k, cell):
    """Rayos paralelos desde ocho rumbos a la altura de los ojos y uno desde arriba."""
    co = np.array(k.co)
    mid, reach = (co.min(axis=0) + co.max(axis=0)) / 2, float(np.linalg.norm(np.ptp(co, axis=0))) / 2 + 5
    for turn, rise in [(math.radians(22.5 + 45 * i), math.radians(4)) for i in range(8)] + [(0.3, math.radians(55))]:
        d = -np.array([math.cos(turn) * math.cos(rise), math.sin(turn) * math.cos(rise), math.sin(rise)])
        u, v = nat.tangents(d)
        flat = (co - mid) @ np.array([u, v]).T
        lo, hi = flat.min(axis=0), flat.max(axis=0)
        for a in np.arange(lo[0] + cell / 2, hi[0], cell):
            for b in np.arange(lo[1] + cell / 2, hi[1], cell):
                yield Vector(mid + u * a + v * b - d * reach), Vector(d)


def _hits(k, rays):
    """Cara, pesos de sus vértices y si se ve por delante, para cada rayo (cara -1 = al aire).

    El juego no dibuja los dorsos: el rayo los atraviesa. Si detrás no hay nada, es un agujero.
    """
    tree = _tree(k)
    face, where, front = np.full(len(rays), -1), np.zeros((len(rays), 3)), np.ones(len(rays), bool)
    for i, (o, d) in enumerate(rays):
        start = o
        for _ in range(6):
            loc, n, j, _t = tree.ray_cast(start, d, FAR)
            if j is None:
                break
            face[i], where[i], front[i] = j, loc, n.dot(d) < 0
            if front[i]:
                break
            start = loc + d * 0.02
    f = np.array(k.faces)[face]
    a, b, c = (np.array(k.co)[f[:, i]] for i in range(3))
    n = np.cross(b - a, c - a)
    size = np.maximum((n * n).sum(axis=1), 1e-12)
    wb = (np.cross(where - a, c - a) * n).sum(axis=1) / size
    wc = (np.cross(b - a, where - a) * n).sum(axis=1) / size
    return face, f, np.column_stack([1 - wb - wc, wb, wc]), front


def _holes(k, face, front, rays, beside):
    """Rayos que solo encuentran dorsos de piedra, también después de cruzar los tramos vecinos."""
    bad = np.flatnonzero((face >= 0) & ~front & (np.array(k.mat)[face] == STONE))
    if beside is None or not len(bad):
        return len(bad)
    other = types.SimpleNamespace(co=beside.co, faces=beside.faces)
    hit, _i, _w, seen = _hits(other, [(rays[i][0] - rays[i][1] * 600.0, rays[i][1]) for i in bad])
    return int(((hit < 0) | ~seen).sum())


def match(k, base, cell=2.5, tone_of=(), passes=3, beside=None):
    """Desgaste, oclusión y musgo de cada pieza, con la media que enseña `base` en los mismos puntos.

    El tono es el mismo por construcción; solo se ajusta en las piezas `tone_of` (el fondo que hace de junta).
    Guarda en `k.report` cuánto difieren las medias y las siluetas, y qué parte se ve hueca. `beside` = los tramos vecinos,
    que tapan los extremos.
    """
    rays = list(_views(base, cell))
    f0, i0, w0, seen0 = _hits(base, rays)
    f1, i1, w1, front = _hits(k, rays)
    solid = (f0 >= 0) & (f1 >= 0) & front
    solid &= (np.array(base.mat)[f0] == STONE) & (np.array(k.mat)[f1] == STONE)
    fields = lambda q: np.column_stack([np.array(q.col), np.array(getattr(q, "moss", None) or np.zeros(len(q.co)))])
    want = (fields(base)[i0] * w0[:, :, None]).sum(axis=1)
    part = np.array(k.part_of)[f1]
    owner = np.full(len(k.co), -1)
    for f, p, m in zip(k.faces, k.part_of, k.mat):
        if m == STONE:
            owner[list(f)] = p
    mine = fields(k)
    gap = {}
    for turn in range(passes + 1):
        have = (mine[i1] * w1[:, :, None]).sum(axis=1)
        for p in sorted(set(part[solid])):
            here = solid & (part == p)
            if here.sum() < 12:
                continue
            goal, now = want[here].mean(axis=0), have[here].mean(axis=0)
            gap[p] = np.abs(goal - now)
            if turn == passes:
                continue
            verts = owner == p
            for ch in (0, 1, 3) if p in tone_of else (1, 3):
                mine[verts, ch] = np.clip(mine[verts, ch] + goal[ch] - now[ch], 0.0, 1.0)
            mine[verts, 2] = np.clip(mine[verts, 2] * goal[2] / max(now[2], 1e-3), 0.45, 1.0)
    k.col = list(mine[:, :3])
    if hasattr(k, "moss"):
        k.moss = list(mine[:, 3])
    worst = np.max(list(gap.values()), axis=0)
    k.report = {"tone_gap": round(float(max(v[0] for p, v in gap.items())), 3), "wear_gap": round(float(worst[1]), 3),
                "shade_gap": round(float(worst[2]), 3), "moss_gap": round(float(worst[3]), 3),
                "outline_iou": round(float(((f0 >= 0) & (f1 >= 0)).sum() / ((f0 >= 0) | (f1 >= 0)).sum()), 4),
                "holes": [round(_holes(q, f, seen, rays, beside) / int((f0 >= 0).sum()), 4) for q, f, seen in ((base, f0, seen0), (k, f1, front))]}


def check(name, k):
    """El LOD lejano debe enseñar las mismas piezas: silueta, color medio y ningún agujero que no tenga el LOD 0."""
    r = getattr(k, "report", None)
    if r is None:
        return []
    wrong = [f"{key} {r[key]}" for key, top in (("wear_gap", 0.03), ("shade_gap", 0.03), ("moss_gap", 0.10)) if r[key] > top]
    if r["outline_iou"] < 0.96:
        wrong.append(f"silueta {r['outline_iou']}")
    if r["holes"][1] > r["holes"][0] + 0.002:
        wrong.append(f"agujeros {r['holes']}")
    return [f"{name}: no se parece al LOD 0 ({', '.join(wrong)})"] if wrong else []
