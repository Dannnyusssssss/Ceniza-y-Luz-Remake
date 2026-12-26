"""Generates the textures of the environment materials with the numpy that ships with Blender. Fixed seed: the same data
gives the same pixels. Called by Content/Python/env_textures.py; by hand:
  blender --background --factory-startup --python Art/scripts/env_maps.py -- <output folder> <Data folder>

T_EnvNoise        R soft blobs, G finer noise, B small soft dots, A very low frequency variation
T_EnvStone        R tone of each stone, G joints, B distance to the centre of the stone, A wear
T_EnvBuild        R tone of each plank, G joints of the planks, B tone of each roof tile, A lower edge of the tile
T_EnvMask_<Zone>  signed distance to the areas painted on the ground: R dirt path, G paving, B mossy paving
T_GroundPave      cobbles in uneven courses: R height, G tone of each stone, BA normal (X, Y)
T_GroundSoil      packed earth, pebbles and faint footprints: R height, G occlusion, BA normal
T_GroundGrass     short brush strokes in clumps: R height (mean 0.5), G occlusion, BA normal
All of them except the masks tile without seams; the period of the first three is PERIOD units of the material, the one
of the ground textures is fixed in centimetres (same value in build_env_materials.py).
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
PLAZA = "Lumbre.Path04"  # paved with cobbles instead of dirt
PAVED = ("Cueva",)  # zones whose ways are all paved
GROUND_SIZE = 1024
PAVE_CM, SOIL_CM, GRASS_CM = 480.0, 600.0, 320.0  # ground covered by one repetition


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

def blur(a, sigma):
    """Periodic gaussian blur, sigma in pixels."""
    fy = np.fft.fftfreq(a.shape[0])[:, None]
    fx = np.fft.rfftfreq(a.shape[1])[None, :]
    k = np.exp(-2.0 * (np.pi * sigma) ** 2 * (fx * fx + fy * fy))
    return np.fft.irfft2(np.fft.rfft2(a) * k, s=a.shape)


def normal_of(height_cm, pixel_cm, sigma=1.5):
    """X and Y of the normal of a height field, stored as 0..1. Columns follow world X and rows world Y."""
    h = blur(height_cm, sigma)
    dx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) / (2.0 * pixel_cm)
    dy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) / (2.0 * pixel_cm)
    n = np.sqrt(dx * dx + dy * dy + 1.0)
    return -dx / n * 0.5 + 0.5, -dy / n * 0.5 + 0.5


def occlusion(h, sigma, strength):
    return np.clip(1.0 - np.maximum(blur(h, sigma) - h, 0.0) * strength, 0.0, 1.0)


def pave_texture(rng):
    """Courses of cobbles across X (the way into the plaza) that wander and are of uneven height, each stone with its own
    width, corner and tone; here and there a wide stone is two small ones. 15 to 40 cm per stone, earth in the joints."""
    size = GROUND_SIZE
    px = PAVE_CM / size
    u, v = grid(size)
    # Built with the courses along the rows and transposed at the end.
    x = u * PAVE_CM + (value_noise(rng, size, 14) - 0.5) * 9.0 + (value_noise(rng, size, 48) - 0.5) * 2.4
    y = (v * PAVE_CM + (value_noise(rng, size, 3) - 0.5) * 34.0 + (value_noise(rng, size, 9) - 0.5) * 11.0
         + (value_noise(rng, size, 40) - 0.5) * 2.0)
    x, y = np.mod(x, PAVE_CM), np.mod(y, PAVE_CM)
    heights = rng.uniform(16.0, 32.0, int(PAVE_CM / 23.0))
    heights *= PAVE_CM / heights.sum()
    bounds = np.concatenate([[0.0], np.cumsum(heights)])
    sdf = np.full(x.shape, 50.0)
    tone, level, tiltx, tilty = (np.zeros(x.shape) for _ in range(4))
    for row in range(len(heights)):
        inside = (y >= bounds[row]) & (y < bounds[row + 1])
        widths = []
        while sum(widths) < PAVE_CM:
            widths.append(rng.uniform(17.0, 40.0))
        widths = np.array(widths)
        widths *= PAVE_CM / widths.sum()
        edges = np.concatenate([[0.0], np.cumsum(widths)])
        xr = np.mod(x[inside] + rng.uniform(0, PAVE_CM), PAVE_CM)
        col = np.clip(np.searchsorted(edges, xr, side="right") - 1, 0, len(widths) - 1)
        # Some wide stones are two small ones, one over the other, with a crooked split: the course is broken there.
        split = (rng.random(len(widths)) < 0.22) & (heights[row] > 21.0)
        cut = rng.uniform(0.4, 0.6, len(widths))
        upper = split[col] & (y[inside] - bounds[row] > heights[row] * cut[col])
        part = np.where(upper, len(widths), 0) + col
        low = bounds[row] + np.where(upper, heights[row] * cut[col], 0.0)
        tall = np.where(split[col], heights[row] * np.where(upper, 1.0 - cut[col], cut[col]), heights[row])
        hx = (widths[col] - 2.6) / 2.0
        hy = (tall - 2.6) / 2.0
        radius = np.minimum(np.tile(rng.uniform(5.0, 11.0, len(widths)), 2)[part], np.minimum(hx, hy))
        ox, oy = xr - (edges[col] + widths[col] / 2.0), y[inside] - (low + tall / 2.0)
        qx, qy = np.abs(ox) - (hx - radius), np.abs(oy) - (hy - radius)
        sdf[inside] = np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - radius
        tone[inside] = rng.random(2 * len(widths))[part]
        level[inside] = rng.uniform(-0.07, 0.07, 2 * len(widths))[part]
        tiltx[inside] = rng.uniform(-0.05, 0.05, 2 * len(widths))[part] * ox / 12.0
        tilty[inside] = rng.uniform(-0.05, 0.05, 2 * len(widths))[part] * oy / 12.0
    sdf = sdf + (value_noise(rng, size, 96) - 0.5) * 1.6
    bevel = np.sqrt(np.clip(-sdf / 6.0, 0.0, 1.0))
    soil = 0.14 + (value_noise(rng, size, 120) - 0.5) * 0.12
    stone = 0.38 + 0.42 * bevel + level + tiltx + tilty + (fbm(rng, size, 24) - 0.5) * 0.07
    cover = smooth(-px, px, -sdf)
    h = np.clip(soil * (1.0 - cover) + stone * cover, 0.0, 1.0)
    h, tone = h.T, tone.T  # courses across world X
    # Means used by M_EnvGround where the stones are too small to be seen (same curves as in the material).
    print("ENV_MAPS pave PAVE_HEIGHT %.3f PAVE_JOINT %.3f PAVE_SHADE %.3f"
          % (h.mean(), (1.0 - smooth(0.16, 0.48, h)).mean(), (0.82 + 0.18 * smooth(0.15, 0.8, h)).mean()))
    nx, ny = normal_of(h * 3.6, px)
    return np.dstack([h, tone, nx, ny])


def stamp(h, cx, cy, reach, shape):
    """Applies shape(dx, dy, window) on the periodic window of the pixels around (cx, cy)."""
    size = h.shape[0]
    xs = np.arange(int(cx - reach), int(cx + reach) + 2)
    ys = np.arange(int(cy - reach), int(cy + reach) + 2)
    dx, dy = np.meshgrid(xs + 0.5 - cx, ys + 0.5 - cy)
    ix = np.ix_(ys % size, xs % size)
    h[ix] = shape(dx, dy, h[ix])


def soil_texture(rng):
    size = GROUND_SIZE
    px = SOIL_CM / size
    h = 0.45 + (fbm(rng, size, 5) - 0.5) * 0.22 + (value_noise(rng, size, 60) - 0.5) * 0.02
    # Two short trails of footprints: soft hollows with a low rim.
    for _ in range(3):
        angle = rng.uniform(0, 2 * np.pi)
        ca, sa = np.cos(angle), np.sin(angle)
        x0, y0 = rng.uniform(0, size, 2)
        for step in range(4):
            side = 1 if step % 2 else -1
            cx = x0 + (ca * step * 42.0 - sa * side * 9.0) / px
            cy = y0 + (sa * step * 42.0 + ca * side * 9.0) / px

            def foot(dx, dy, old, ca=ca, sa=sa):
                a = (dx * ca + dy * sa) * px / 13.0
                b = (-dx * sa + dy * ca) * px / 6.5
                d = np.hypot(a, b)
                return old - 0.17 * (1.0 - smooth(0.6, 1.1, d)) + 0.04 * np.exp(-((d - 1.2) / 0.2) ** 2)

            stamp(h, cx, cy, 20.0 / px, foot)
    bare = h.copy()
    # Pebbles of 4 to 12 cm, half sunk and gathered in loose groups (no fine grit).
    groups = rng.uniform(0, size, (26, 2))
    for count, low, high, rise in ((70, 3.0, 6.0, 0.3), (170, 1.8, 3.0, 0.24)):
        for _ in range(count):
            cx, cy = (groups[rng.integers(len(groups))] + rng.normal(0.0, 26.0 / px, 2)) % size
            a, b = rng.uniform(low, high), rng.uniform(low, high) * 0.8
            angle = rng.uniform(0, np.pi)
            top = rise * rng.uniform(0.8, 1.15)

            def pebble(dx, dy, old, a=a, b=b, angle=angle, top=top):
                q = np.hypot((dx * np.cos(angle) + dy * np.sin(angle)) * px / a, (-dx * np.sin(angle) + dy * np.cos(angle)) * px / b)
                dome = np.sqrt(np.clip(1.0 - q * q, 0.0, 1.0))
                return np.where(q < 1.0, np.maximum(old, 0.52 + top * dome), old)

            stamp(h, cx, cy, high / px + 1, pebble)
    h = np.clip(h, 0.0, 1.0)
    nx, ny = normal_of(h * 3.0, px, 1.8)
    # Occlusion of the earth only (around a pebble it would read as a ring) and a short shadow on the side away from the
    # sun of the village (it travels towards +X, +Y).
    stones = (h - bare > 0.04).astype(float)
    cast = np.roll(stones, (int(round(2.6 / px * 0.82)), int(round(2.6 / px * 0.57))), (0, 1)) * (1.0 - stones)
    shade = occlusion(bare, 22.0, 2.0) * (1.0 - 0.3 * blur(cast, 1.2))
    return np.dstack([h, shade, nx, ny])


def grass_texture(rng):
    """Painted tufts: a few tapered strokes fanning from a point, taller and denser in soft clumps (second scale)."""
    size = GROUND_SIZE
    px = GRASS_CM / size
    clump = value_noise(rng, size, 7) * 0.65 + value_noise(rng, size, 13) * 0.35
    lean = value_noise(rng, size, 5)  # tufts lean the same way in wide patches, like brush work
    h = 0.2 + (value_noise(rng, size, 40) - 0.5) * 0.12
    cells_n = 30
    step = size / cells_n
    order = rng.permutation(cells_n * cells_n)
    for k in order:
        j, i = divmod(int(k), cells_n)
        cx, cy = (i + rng.uniform(0.0, 1.0)) * step, (j + rng.uniform(0.0, 1.0)) * step
        dense = smooth(0.38, 0.66, clump[int(cy) % size, int(cx) % size])
        heading = (lean[int(cy) % size, int(cx) % size] - 0.5) * 7.0 + rng.uniform(-0.3, 0.3)
        blades = int(rng.integers(3, 6))
        for n in range(blades):
            angle = heading + (n / (blades - 1.0) - 0.5) * 1.15 + rng.uniform(-0.1, 0.1)
            length = rng.uniform(5.0, 9.5) * (0.8 + 0.55 * dense) / px
            width = rng.uniform(1.0, 1.6) / px
            top = rng.uniform(0.42, 0.6) + 0.3 * dense
            ex, ey = np.cos(angle), np.sin(angle)

            def blade(dx, dy, old, ex=ex, ey=ey, length=length, width=width, top=top):
                t = np.clip((dx * ex + dy * ey) / length, 0.0, 1.0)
                bend = 0.18 * length * t * t  # slightly curved strokes
                d = np.hypot(dx - ex * length * t + ey * bend, dy - ey * length * t - ex * bend)
                cover = 1.0 - smooth(-0.8, 0.8, d - width * (1.0 - 0.85 * t))
                value = 0.3 + (top - 0.3) * (0.35 + 0.65 * t)
                return old + (np.maximum(old, value) - old) * cover

            stamp(h, cx, cy, length * 1.2 + width + 2, blade)
    h = np.clip(h + (h - blur(h, 24.0)) * 0.1, 0.0, 1.0)
    h = np.clip(h - h.mean() + 0.5, 0.0, 1.0)  # mean 0.5: the material can tint around 1 without shifting the colour
    nx, ny = normal_of(h * 2.2, px, 2.0)
    return np.dstack([h, occlusion(h, 6.0, 1.6), nx, ny])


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
        if p["id"] == PLAZA or zone["id"] in PAVED:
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
                                         ("T_EnvBuild", build_texture), ("T_GroundPave", pave_texture),
                                         ("T_GroundSoil", soil_texture), ("T_GroundGrass", grass_texture))):
        save_png(os.path.join(out, name + ".png"), make(np.random.default_rng(45 + seed)))
    with open(os.path.join(data, "Zones.json"), encoding="utf-8") as f:
        zones = json.load(f)["zones"]
    for zone in zones:
        if zone["id"] in ("Lumbre", "Bosque", "Cienaga", "Cueva"):
            save_png(os.path.join(out, "T_EnvMask_%s.png" % zone["id"]), zone_mask(zone))
    print("ENV_MAPS done " + out)


main()
