"""Generates the textures of the environment materials with the numpy that ships with Blender. Fixed seed: the same data
gives the same pixels. Called by Content/Python/env_textures.py; by hand:
  blender --background --factory-startup --python Art/scripts/env_maps.py -- <output folder> <Data folder>

T_EnvNoise        R soft blobs, G finer noise, B small soft dots, A very low frequency variation
T_EnvStone        R tone of each stone, G joints, B distance to the centre of the stone, A wear
T_EnvBuild        R tone of each plank, G joints of the planks, B tone of each roof tile, A lower edge of the tile
T_EnvMask_<Zone>  signed distance to the areas painted on the ground: R dirt path, G flagstones, B mossy flagstones
All the first three tile without seams; their period is PERIOD units of the material.
"""
import json
import os
import struct
import sys
import zlib

import numpy as np

PERIOD = 8  # units of the material covered by one repetition (stones, planks, tiles)
MARGIN = 1200.0  # ground beyond the playable area (build_zones.py)
RANGE = 200.0  # cm of signed distance stored on each side of an edge
MASK_SIZE = 1024
PLAZA = "Lumbre.Path04"  # paved with flagstones instead of dirt


def save_png(path, rgba):
    data = (np.clip(rgba, 0.0, 1.0) * 255.0 + 0.5).astype(np.uint8)
    # Never a fully transparent pixel: the PNG importer replaces the colour of those, and here alpha is just a fourth mask.
    data[..., 3] = np.maximum(data[..., 3], 1)
    h, w = data.shape[:2]
    raw = b"".join(b"\x00" + data[j].tobytes() for j in range(h))

    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body) & 0xFFFFFFFF)

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def grid(size):
    t = (np.arange(size) + 0.5) / size
    return np.meshgrid(t, t)  # u (columns), v (rows)


def value_noise(rng, size, cells):
    lattice = rng.random((cells, cells))
    u, v = grid(size)
    x, y = u * cells, v * cells
    ix, iy = x.astype(int), y.astype(int)
    fx, fy = x - ix, y - iy
    fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
    a = lattice[iy % cells, ix % cells]
    b = lattice[iy % cells, (ix + 1) % cells]
    c = lattice[(iy + 1) % cells, ix % cells]
    d = lattice[(iy + 1) % cells, (ix + 1) % cells]
    return (a + (b - a) * fx) * (1 - fy) + (c + (d - c) * fx) * fy


def fbm(rng, size, cells):
    n = value_noise(rng, size, cells) * 0.62 + value_noise(rng, size, cells * 2) * 0.26 + value_noise(rng, size, cells * 4) * 0.12
    return (n - n.mean()) / n.std() * 0.17 + 0.5


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0.0, 1.0)
    return t * t * (3 - 2 * t)


def cells(rng, size, count, warp=0.0):
    """Periodic cellular pattern: distance to the nearest and second nearest point and a random value of the cell."""
    u, v = grid(size)
    x, y = u * count, v * count
    if warp:
        x = x + (value_noise(rng, size, count * 3) - 0.5) * warp
        y = y + (value_noise(rng, size, count * 3) - 0.5) * warp
    ox, oy, tone = rng.random((count, count)) * 0.8 + 0.1, rng.random((count, count)) * 0.8 + 0.1, rng.random((count, count))
    ix, iy = np.floor(x).astype(int), np.floor(y).astype(int)
    first = np.full(x.shape, 9.0)
    second = np.full(x.shape, 9.0)
    cell = np.zeros(x.shape)
    for dy in (-2, -1, 0, 1, 2):
        for dx in (-2, -1, 0, 1, 2):
            cx, cy = ix + dx, iy + dy
            d = np.hypot(cx + ox[cy % count, cx % count] - x, cy + oy[cy % count, cx % count] - y)
            near = d < first
            second = np.where(near, first, np.minimum(second, d))
            cell = np.where(near, tone[cy % count, cx % count], cell)
            first = np.where(near, d, first)
    return first, second, cell


def noise_texture(rng):
    size = 512
    d, _, pick = cells(rng, size, 16, warp=0.5)
    dots = (1.0 - smooth(0.12, 0.34, d)) * smooth(0.5, 0.62, pick)
    return np.dstack([fbm(rng, size, 4), fbm(rng, size, 8), dots, fbm(rng, size, 2)])


def stone_texture(rng):
    size = 1024
    first, second, tone = cells(rng, size, PERIOD, warp=0.35)
    pixel = PERIOD / float(size)  # in cell units
    joint = 1.0 - smooth(0.085 - pixel * 1.5, 0.085 + pixel * 1.5, second - first)
    return np.dstack([tone, joint, np.clip(first, 0.0, 1.0), fbm(rng, size, 16)])


def build_texture(rng):
    size = 1024
    u, v = grid(size)
    pixel = PERIOD / float(size)
    # Planks: PERIOD boards across U, each cut into pieces of random length along V (whole pieces per repetition).
    x = u * PERIOD
    board = x.astype(int)
    pieces = rng.integers(2, 4, PERIOD)
    offset = rng.random(PERIOD)
    along = v * pieces[board] + offset[board]
    piece = np.floor(along).astype(int) % pieces[board]
    tones = rng.random((PERIOD, 4))
    plank = tones[board, piece]
    fx = x - np.floor(x)
    side = 1.0 - smooth(0.02, 0.02 + pixel * 2, np.minimum(fx, 1.0 - fx))
    fa = along - np.floor(along)
    end_w = pixel * pieces[board] / PERIOD
    end = 1.0 - smooth(0.012, 0.012 + end_w * 2, np.minimum(fa, 1.0 - fa))
    joint = np.maximum(side, end)
    # Roof tiles: PERIOD columns and PERIOD rows, each row shifted by half a tile, rounded lower edge.
    qy = v * PERIOD
    row = np.floor(qy).astype(int)
    qx = u * PERIOD + 0.5 * (row % 2)
    col = np.floor(qx).astype(int) % PERIOD
    tile = rng.random((PERIOD, PERIOD))[row % PERIOD, col]
    cx = qx - np.floor(qx) - 0.5
    lower = (qy - row) - 0.28 * (cx * cx * 4.0)
    edge = 1.0 - smooth(0.02, 0.1 + pixel, lower)
    return np.dstack([plank, joint, tile, edge])


def capsule(px, py, ax, ay, bx, by, radius):
    dx, dy = bx - ax, by - ay
    t = np.clip(((px - ax) * dx + (py - ay) * dy) / float(dx * dx + dy * dy), 0.0, 1.0)
    return np.hypot(px - ax - t * dx, py - ay - t * dy) - radius


def box(px, py, cx, cy, hx, hy, corner):
    qx, qy = np.abs(px - cx) - (hx - corner), np.abs(py - cy) - (hy - corner)
    return np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - corner


def ellipse(px, py, cx, cy, hx, hy):
    k = np.hypot((px - cx) / hx, (py - cy) / hy)
    return (k - 1.0) * min(hx, hy)


def zone_mask(zone):
    """Image columns follow world X and rows follow world Y, over the whole ground cube."""
    u, v = grid(MASK_SIZE)
    hx, hy = zone["halfX"] + MARGIN, zone["halfY"] + MARGIN
    px, py = u * 2 * hx - hx, v * 2 * hy - hy
    far = np.full(px.shape, 10.0 * RANGE)
    dirt, stone, moss = far.copy(), far.copy(), far.copy()
    for p in zone["paths"]:
        d = capsule(px, py, p["AX"], p["AY"], p["BX"], p["BY"], p["width"] / 2.0)
        if p["id"] == PLAZA:
            stone = np.minimum(stone, d)
        else:
            dirt = np.minimum(dirt, d)
    for s in zone["structures"]:
        if s["kind"] == "sanctuary":
            stone = np.minimum(stone, box(px, py, s["X"], s["Y"], s["sizeX"] / 2.0, s["sizeY"] / 2.0, 40.0))
            moss = np.minimum(moss, ellipse(px, py, s["X"], s["Y"], s["sizeX"] * 0.35, s["sizeY"] * 0.35))
        elif s["kind"] == "stones":
            moss = np.minimum(moss, ellipse(px, py, s["X"], s["Y"], s["sizeX"] * 0.4, s["sizeY"] * 0.4))

    def encode(d):
        return np.clip(0.5 - d / (2.0 * RANGE), 0.0, 1.0)

    return np.dstack([encode(dirt), encode(stone), encode(moss), np.ones_like(px)])


def main():
    out, data = sys.argv[sys.argv.index("--") + 1:][:2]
    os.makedirs(out, exist_ok=True)
    for seed, (name, make) in enumerate((("T_EnvNoise", noise_texture), ("T_EnvStone", stone_texture),
                                         ("T_EnvBuild", build_texture))):
        save_png(os.path.join(out, name + ".png"), make(np.random.default_rng(45 + seed)))
    with open(os.path.join(data, "Zones.json"), encoding="utf-8") as f:
        zones = json.load(f)["zones"]
    for zone in zones:
        if zone["id"] in ("Lumbre", "Bosque"):
            save_png(os.path.join(out, "T_EnvMask_%s.png" % zone["id"]), zone_mask(zone))
    print("ENV_MAPS done " + out)


main()
