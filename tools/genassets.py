#!/usr/bin/env python3
"""Hedgerow asset baker: paints every texture the game uses, offline, from code.
Output: assets/hedgerow.pak (zlib) + src/hr_layers.h + assets/preview_*.png contact sheets.
Each layer: albedo RGBA (A = roughness, or alpha for cutout cards) and
            detail RGBA (RG = tangent-space normal xy, B = AO, A = height)."""
import numpy as np, zlib, struct, os, sys
from PIL import Image
S = 512
rng = np.random.default_rng(20261212)
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

yy, xx = np.mgrid[0:S, 0:S].astype(np.float32) / S   # 0..1

def spec_noise(f0, f1=None, seed=None, aniso=(1.0, 1.0)):
    """tileable band-limited noise, frequencies f0..f1 cycles per tile, normalised 0..1"""
    r = np.random.default_rng(seed) if seed is not None else rng
    f1 = f1 or f0 * 2
    w = r.standard_normal((S, S)).astype(np.float32)
    F = np.fft.fft2(w)
    fy = np.fft.fftfreq(S)[:, None] * S * aniso[1]
    fx = np.fft.fftfreq(S)[None, :] * S * aniso[0]
    fr = np.sqrt(fx * fx + fy * fy) + 1e-6
    m = (fr >= f0) & (fr <= f1)
    amp = np.where(m, 1.0 / fr, 0)
    n = np.real(np.fft.ifft2(F * amp)).astype(np.float32)
    n -= n.min(); n /= n.max() + 1e-9
    return n

def fbm(f=4, oct=5, seed=None, aniso=(1.0, 1.0)):
    r = np.random.default_rng(seed) if seed is not None else rng
    w = r.standard_normal((S, S)).astype(np.float32)
    F = np.fft.fft2(w)
    fy = np.fft.fftfreq(S)[:, None] * S * aniso[1]
    fx = np.fft.fftfreq(S)[None, :] * S * aniso[0]
    fr = np.sqrt(fx * fx + fy * fy) + 1e-6
    amp = np.where((fr >= f) & (fr <= f * 2 ** oct), fr ** -1.0, 0)
    n = np.real(np.fft.ifft2(F * amp)).astype(np.float32)
    n -= n.min(); n /= n.max() + 1e-9
    return n

def worley(cells, seed=0, jitter=0.9):
    """tileable cellular noise: returns F1, F2 distances (cell units) and cell id"""
    r = np.random.default_rng(seed)
    pts = r.random((cells, cells, 2)) * jitter + (1 - jitter) / 2
    ids = r.random((cells, cells))
    px = xx * cells; py = yy * cells
    cx = np.floor(px).astype(int); cy = np.floor(py).astype(int)
    F1 = np.full((S, S), 9.0, np.float32); F2 = np.full((S, S), 9.0, np.float32); ID = np.zeros((S, S), np.float32)
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            nx = cx + dx; ny = cy + dy
            p = pts[ny % cells, nx % cells]
            d = np.sqrt((nx + p[..., 0] - px) ** 2 + (ny + p[..., 1] - py) ** 2)
            i = ids[ny % cells, nx % cells]
            closer = d < F1
            F2 = np.where(closer, F1, np.minimum(F2, d))
            ID = np.where(closer, i, ID)
            F1 = np.where(closer, d, F1)
    return F1, F2, ID

def blur(a, r=1):
    for _ in range(r):
        a = (a + np.roll(a, 1, 0) + np.roll(a, -1, 0) + np.roll(a, 1, 1) + np.roll(a, -1, 1)) / 5
    return a

def normal_from_height(h, strength):
    gx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * 0.5 * strength
    gy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * 0.5 * strength
    n = np.stack([-gx, gy, np.ones_like(h)], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    return n

def ao_from_height(h, k=3.0):
    b = blur(h, 6)
    return np.clip(1 - (b - h) * k, 0.35, 1)

def pack(alb, rough_or_alpha, h, nstr=6.0, ao=None, normal=None):
    if normal is None: normal = normal_from_height(h, nstr * S / 64)
    if ao is None: ao = ao_from_height(h)
    alb = np.broadcast_to(alb, (S, S, 3)); ra = np.broadcast_to(np.asarray(rough_or_alpha, np.float32), (S, S))
    A = np.concatenate([np.clip(alb, 0, 1), np.clip(ra, 0, 1)[..., None]], -1)
    D = np.stack([normal[..., 0] * 0.5 + 0.5, normal[..., 1] * 0.5 + 0.5, np.clip(ao, 0, 1), np.clip(h, 0, 1)], -1)
    return (A * 255 + 0.5).astype(np.uint8), (D * 255 + 0.5).astype(np.uint8)

def col(*c): return np.array(c, np.float32) / 255.0
def mixc(a, b, t): return a * (1 - t[..., None]) + b * t[..., None]
def ramp(t, stops):
    """stops: list of (pos, colour)"""
    out = np.zeros(t.shape + (3,), np.float32)
    for i in range(len(stops) - 1):
        p0, c0 = stops[i]; p1, c1 = stops[i + 1]
        m = (t >= p0) & (t <= p1)
        u = np.clip((t - p0) / (p1 - p0 + 1e-9), 0, 1)
        out = np.where(m[..., None], mixc(np.broadcast_to(c0, out.shape), np.broadcast_to(c1, out.shape), u), out)
    out = np.where((t < stops[0][0])[..., None], stops[0][1], out)
    out = np.where((t > stops[-1][0])[..., None], stops[-1][1], out)
    return out

LAYERS = []
def layer(name):
    def deco(fn):
        LAYERS.append((name, fn)); return fn
    return deco

# ---------------------------------------------------------------- ground
@layer("GRASS")
def t_grass():
    h = np.zeros((S, S), np.float32)
    # thousands of short blades as directional strokes
    r = np.random.default_rng(3)
    canvas = np.zeros((S, S), np.float32); tint = np.zeros((S, S), np.float32)
    for i in range(14000):
        x, y = r.random(2) * S; ang = r.normal(-1.57, 0.5); L = r.uniform(6, 16); t = r.random()
        for k in range(int(L)):
            u = k / L
            px = int(x + np.cos(ang) * k) % S; py = int(y + np.sin(ang) * k) % S
            v = 0.5 + 0.5 * u
            if v > canvas[py, px]: canvas[py, px] = v; tint[py, px] = t
    h = blur(canvas, 1) * 0.8 + fbm(6, 4, 4) * 0.2
    base = ramp(tint, [(0, col(38, 70, 26)), (0.5, col(64, 104, 38)), (0.85, col(92, 122, 50)), (1, col(120, 128, 66))])
    clover = spec_noise(10, 20, 5)
    dry = fbm(3, 3, 6)
    alb = base * (0.45 + 0.75 * canvas[..., None])
    alb = mixc(alb, col(96, 96, 52) * (0.5 + 0.6 * canvas[..., None]), np.clip((dry - 0.62) * 3, 0, 0.6))
    alb = mixc(alb, col(50, 92, 36), np.clip((clover - 0.7) * 4, 0, 0.5))
    return pack(alb, 0.85 - 0.2 * canvas, h, 4)

@layer("SOIL")
def t_soil():
    n = fbm(8, 5, 11); F1, F2, ID = worley(48, 12)
    clods = np.clip(1 - F1 * 1.6, 0, 1) ** 2
    h = n * 0.6 + clods * 0.5
    alb = ramp(n, [(0, col(28, 20, 15)), (0.5, col(52, 38, 27)), (1, col(78, 60, 42))])
    # bark mulch chips
    F1b, F2b, IDb = worley(28, 13, 1.0)
    chip = (F2b - F1b) > 0.12
    alb = np.where(chip[..., None] & (IDb[..., None] > 0.55), mixc(alb, col(96, 62, 36), np.full((S, S), 0.6)), alb)
    alb *= (0.7 + 0.5 * clods[..., None])
    return pack(alb, 0.95 - 0.1 * clods, h, 6)

@layer("GRAVEL")
def t_gravel():
    F1, F2, ID = worley(40, 21, 1.0)
    edge = np.clip((F2 - F1) * 4, 0, 1)
    dome = np.sqrt(np.clip(edge, 0, 1))
    h = dome * 0.9 + fbm(30, 3, 22) * 0.1
    tone = ID
    alb = ramp(tone, [(0, col(120, 108, 92)), (0.3, col(168, 152, 128)), (0.6, col(140, 128, 116)), (0.8, col(190, 176, 150)), (1, col(110, 96, 82))])
    alb *= (0.35 + 0.75 * dome[..., None])
    return pack(alb, 0.7 + 0.2 * (1 - dome), h, 8)

@layer("PATIO")
def t_patio():
    # York stone flags, 2 x 2 per tile in a broken-bond
    h = np.zeros((S, S), np.float32); tone = np.zeros((S, S), np.float32)
    gx = xx * 2; gy = yy * 2
    row = np.floor(gy); off = (row % 2) * 0.5
    cx = np.floor(gx + off)
    fx = (gx + off) - cx; fy = gy - row
    joint = np.minimum(np.minimum(fx, 1 - fx), np.minimum(fy, 1 - fy))
    slab = np.clip(joint * 60 - 1, 0, 1)
    sid = (cx * 7.31 + row * 3.17) % 1.0
    n = fbm(6, 5, 31); speck = spec_noise(80, 200, 32)
    h = slab * (0.8 + 0.2 * n) + speck * 0.05
    alb = ramp((sid * 0.7 + n * 0.3), [(0, col(150, 138, 118)), (0.4, col(176, 162, 138)), (0.7, col(130, 124, 112)), (1, col(162, 146, 120))])
    lichen = np.clip((fbm(10, 4, 33) - 0.66) * 5, 0, 1)
    alb = mixc(alb, col(150, 156, 110), lichen * 0.5)
    alb = mixc(alb * (0.8 + 0.25 * speck[..., None]), col(40, 44, 30), 1 - slab)
    return pack(alb, 0.82 + 0.1 * (1 - slab), h, 5)

@layer("BRICK")
def t_brick():
    rows = 16; cols = 4   # bricks per tile (215 x 65mm-ish proportion)
    gy = yy * rows; row = np.floor(gy)
    gx = xx * cols + (row % 2) * 0.5
    cx = np.floor(gx); fx = gx - cx; fy = gy - row
    jx = np.minimum(fx, 1 - fx) * 4.0; jy = np.minimum(fy, 1 - fy)
    mort = np.clip(np.minimum(jx, jy) * 14 - 0.6, 0, 1)
    bid = ((cx * 12.9898 + row * 78.233) * 43758.5453) % 1.0
    n = fbm(12, 4, 41); grit = spec_noise(90, 250, 42)
    alb = ramp(bid, [(0, col(120, 56, 38)), (0.35, col(150, 70, 46)), (0.6, col(132, 82, 58)), (0.8, col(104, 48, 36)), (1, col(160, 96, 64))])
    alb *= (0.8 + 0.3 * n[..., None]) * (0.85 + 0.2 * grit[..., None])
    alb = mixc(col(150, 142, 128) * (0.8 + 0.2 * grit[..., None]), alb, mort)
    h = mort * (0.85 + 0.15 * n) + grit * 0.05
    return pack(alb, 0.88, h, 7)

@layer("FENCE")
def t_fence():
    # closeboard: vertical feather-edge boards, 6 per tile, weathered tan-brown
    nb = 6; gx = xx * nb; b = np.floor(gx); fx = gx - b
    bid = ((b * 17.13) % 1.0)
    grain = spec_noise(2, 6, 51, aniso=(8, 0.4)) * 0.6 + spec_noise(8, 40, 52, aniso=(10, 0.3)) * 0.4
    feather = fx * 0.7 + 0.3
    edge = np.clip(np.minimum(fx, 1 - fx) * 40, 0, 1)
    h = feather * edge * (0.85 + 0.15 * grain)
    alb = ramp(np.clip(bid * 0.5 + grain * 0.6, 0, 1), [(0, col(92, 66, 44)), (0.5, col(122, 90, 60)), (1, col(150, 118, 82))])
    moss = np.clip((fbm(6, 4, 53) - 0.6) * 4, 0, 1) * np.clip((yy - 0.6) * 3, 0, 1)
    alb = mixc(alb, col(76, 92, 46), moss * 0.6) * (0.55 + 0.45 * edge[..., None])
    return pack(alb, 0.9, h, 5)

@layer("PLANK")
def t_plank():
    # shiplap / timber, horizontal, neutral grey-brown so vertex tint can paint it
    nb = 8; gy = yy * nb; b = np.floor(gy); fy = gy - b
    grain = spec_noise(1, 4, 61, aniso=(0.3, 8)) * 0.5 + spec_noise(6, 40, 62, aniso=(0.3, 10)) * 0.5
    lap = np.clip(fy * 1.2, 0, 1); edge = np.clip((1 - fy) * 30, 0, 1) * np.clip(fy * 60, 0, 1)
    h = lap * edge * (0.9 + 0.1 * grain)
    v = 0.62 + 0.3 * grain + ((b * 7.7) % 1.0) * 0.08
    alb = np.stack([v, v * 0.96, v * 0.9], -1) * (0.6 + 0.4 * edge[..., None])
    return pack(alb, 0.85, h, 4)

@layer("BARK")
def t_bark():
    ridges = spec_noise(4, 12, 71, aniso=(3, 0.25))
    cracks = spec_noise(10, 30, 72, aniso=(4, 0.4))
    h = np.clip(ridges * 0.8 + cracks * 0.3, 0, 1) ** 1.3
    lich = np.clip((fbm(5, 4, 73) - 0.62) * 4, 0, 1)
    alb = ramp(h, [(0, col(26, 22, 18)), (0.4, col(62, 54, 44)), (1, col(104, 94, 80))])
    alb = mixc(alb, col(124, 140, 100), lich * 0.6)
    return pack(alb, 0.92, h, 10)

def leaf_mask(px, py, cx, cy, ang, L, W, tip=1.0):
    """smooth leaf (lens) shape: returns coverage and local coords (u along, v across)"""
    ca, sa = np.cos(ang), np.sin(ang)
    dx = px - cx; dy = py - cy
    u = (dx * ca + dy * sa) / L        # 0 at base .. 1 at tip
    v = (-dx * sa + dy * ca) / W
    prof = np.sin(np.clip(u, 0, 1) * np.pi) ** (0.65 * tip)
    d = np.abs(v) - prof * 0.5
    cov = np.clip(-d * W * 1.5, 0, 1) * ((u > 0) & (u < 1))
    return cov, u, v

@layer("HEDGE")
def t_hedge():
    # dense privet: overlapping small glossy leaves with deep shadowed gaps
    r = np.random.default_rng(81)
    hgt = np.zeros((S, S), np.float32); alb = np.zeros((S, S, 3), np.float32); rough = np.full((S, S), 0.9, np.float32)
    alb[:] = col(10, 18, 8); hgt[:] = 0
    for i in range(2600):
        cx, cy = r.random(2) * S; ang = r.random() * 6.283; L = r.uniform(14, 24); W = L * r.uniform(0.38, 0.5)
        layerz = r.random()
        x0, x1 = int(cx - L) , int(cx + L); y0, y1 = int(cy - L), int(cy + L)
        ys = np.arange(y0, y1) % S; xs = np.arange(x0, x1) % S
        py, px = np.mgrid[y0:y1, x0:x1].astype(np.float32)
        cov, u, v = leaf_mask(px, py, cx - np.cos(ang) * L * 0.5, cy - np.sin(ang) * L * 0.5, ang, L, W)
        z = layerz * 0.7 + 0.3 * (1 - np.abs(v) * 2) * cov
        sub = hgt[np.ix_(ys, xs)]
        m = (cov > 0.5) & (z > sub)
        shade = 0.55 + 0.45 * layerz
        tone = r.uniform(0.75, 1.15)
        c = np.array([46, 78, 30], np.float32) / 255 * tone * shade
        vein = np.exp(-(v * 14) ** 2) * 0.25
        cc = c[None, None, :] * (1 + vein[..., None] - 0.25 * np.abs(v[..., None]))
        a = alb[np.ix_(ys, xs)]; a[m] = cc[m]; alb[np.ix_(ys, xs)] = a
        sub[m] = z[m]; hgt[np.ix_(ys, xs)] = sub
        rr = rough[np.ix_(ys, xs)]; rr[m] = 0.45; rough[np.ix_(ys, xs)] = rr
    return pack(alb, rough, hgt, 6, ao=np.clip(0.25 + hgt * 1.0, 0, 1))

def card_atlas(draw_fns, seed):
    """2x2 atlas of alpha-cutout cards; draw_fn(px,py,size,rng) -> (rgb, alpha, height)"""
    alb = np.zeros((S, S, 3), np.float32); A = np.zeros((S, S), np.float32); H = np.zeros((S, S), np.float32)
    h2 = S // 2
    for k, fn in enumerate(draw_fns):
        ox, oy = (k % 2) * h2, (k // 2) * h2
        py, px = np.mgrid[0:h2, 0:h2].astype(np.float32)
        c, a, h = fn(px, py, h2, np.random.default_rng(seed + k))
        alb[oy:oy + h2, ox:ox + h2] = c; A[oy:oy + h2, ox:ox + h2] = a; H[oy:oy + h2, ox:ox + h2] = h
    # bleed colour into transparent texels so mips don't halo dark
    filled = alb.copy(); m = A > 0.05
    for _ in range(12):
        avg = (np.roll(filled, 1, 0) + np.roll(filled, -1, 0) + np.roll(filled, 1, 1) + np.roll(filled, -1, 1)) / 4
        filled = np.where(m[..., None], filled, avg)
    return filled, A, H

def sprig(px, py, n, rng, leaf_col, Lr, Wr, nleaf, stem_col=(70, 60, 40), spread=0.9, tipr=1.0, glossy=0.5):
    c = np.zeros((n, n, 3), np.float32); a = np.zeros((n, n), np.float32); h = np.zeros((n, n), np.float32)
    # central stem from bottom centre upwards, curving
    sx, sy = n * 0.5, n * 0.98; ex, ey = n * 0.5 + rng.uniform(-0.1, 0.1) * n, n * 0.08
    for i in range(nleaf):
        t = (i + 0.5) / nleaf
        bx = sx + (ex - sx) * t; by = sy + (ey - sy) * t
        side = 1 if i % 2 else -1
        ang = -np.pi / 2 + side * spread * (1.1 - 0.6 * t) + rng.normal(0, 0.15)
        L = n * Lr * (1.05 - 0.45 * t) * rng.uniform(0.85, 1.1); W = L * Wr
        cov, u, v = leaf_mask(px, py, bx, by, ang, L, W, tipr)
        z = 0.3 + 0.7 * t * 0.3 + (1 - np.abs(v) * 2) * 0.4
        m = cov > a * 0.999
        tone = rng.uniform(0.8, 1.15)
        lc = np.array(leaf_col, np.float32) / 255 * tone
        light = 0.75 + 0.35 * (-v * side) + 0.25 * u
        vein = np.exp(-(v * 16) ** 2) * 0.3
        cc = lc[None, None, :] * (light + vein)[..., None]
        c = np.where(m[..., None] & (cov > 0.01)[..., None], cc, c)
        h = np.where(m & (cov > 0.01), z * cov, h)
        a = np.maximum(a, cov)
    # stem
    d = np.abs((px - sx) - (ex - sx) * np.clip((sy - py) / (sy - ey), 0, 1))
    stem = np.clip(1.6 - d, 0, 1) * (py > ey) * (py < sy)
    c = np.where((stem > a)[..., None], np.array(stem_col, np.float32) / 255, c)
    a = np.maximum(a, stem); h = np.maximum(h, stem * 0.3)
    return c, a, h

@layer("LEAVES")
def t_leaves():
    fns = [lambda px, py, n, r: sprig(px, py, n, r, (52, 86, 34), 0.18, 0.42, 22, spread=1.1),          # privet
           lambda px, py, n, r: sprig(px, py, n, r, (40, 78, 36), 0.42, 0.36, 9, spread=0.8),            # laurel
           lambda px, py, n, r: sprig(px, py, n, r, (66, 98, 40), 0.22, 0.6, 16, spread=1.2, tipr=0.6),  # hawthorn-ish
           lambda px, py, n, r: sprig(px, py, n, r, (70, 104, 44), 0.3, 0.5, 12, spread=0.95)]           # apple
    c, a, h = card_atlas(fns, 90)
    return pack(c, a, h, 3, ao=np.clip(0.5 + h, 0, 1))

def flowers(px, py, n, rng, kind):
    c = np.zeros((n, n, 3), np.float32); a = np.zeros((n, n), np.float32); h = np.zeros((n, n), np.float32)
    if kind == "rose":
        cc, aa, hh = sprig(px, py, n, rng, (50, 80, 34), 0.2, 0.5, 14, spread=1.2)
        c, a, h = cc, aa, hh
        for i in range(4):
            fx, fy = rng.uniform(0.25, 0.75) * n, rng.uniform(0.15, 0.6) * n; R = n * rng.uniform(0.08, 0.12)
            d = np.sqrt((px - fx) ** 2 + (py - fy) ** 2) / R
            ang = np.arctan2(py - fy, px - fx)
            swirl = 0.5 + 0.5 * np.sin(ang * 3 + d * 9)
            cov = np.clip((1 - d) * R * 0.6, 0, 1)
            pal = [(204, 52, 70), (238, 196, 200), (246, 226, 168), (190, 40, 50)][i % 4]
            fc = np.array(pal, np.float32) / 255 * (0.65 + 0.45 * swirl[..., None]) * (1 - 0.3 * d[..., None])
            c = np.where((cov > 0.02)[..., None], mixc(c, fc, cov), c); a = np.maximum(a, cov); h = np.maximum(h, cov * (1 - d * 0.5))
    elif kind == "foxglove":
        for s in range(3):
            sx = n * (0.3 + 0.2 * s) + rng.uniform(-8, 8)
            for k in range(12):
                fy = n * (0.15 + k * 0.06); fx = sx + np.sin(k * 2.4) * n * 0.04
                R = n * (0.035 + 0.003 * k)
                d = np.sqrt(((px - fx) / R) ** 2 + ((py - fy) / (R * 1.4)) ** 2)
                cov = np.clip((1 - d) * R * 0.5, 0, 1)
                spot = (np.sin(px * 0.9) * np.sin(py * 0.9) > 0.6) * (py > fy)
                fc = np.array((176, 92, 168), np.float32) / 255 * (0.8 + 0.3 * (1 - d))[..., None]
                fc = np.where(spot[..., None], fc * 0.5, fc)
                c = np.where((cov > a)[..., None], fc, c); a = np.maximum(a, cov); h = np.maximum(h, cov)
            d = np.abs(px - sx); stem = np.clip(2 - d, 0, 1) * (py > n * 0.12)
            c = np.where((stem > a)[..., None], col(60, 90, 40), c); a = np.maximum(a, stem)
    elif kind == "lavender":
        for s in range(14):
            bx = n * rng.uniform(0.15, 0.85); top = n * rng.uniform(0.1, 0.35); lean = rng.uniform(-0.25, 0.25)
            t = np.clip((n * 0.98 - py) / (n * 0.98 - top), 0, 1)
            cxl = bx + lean * (n * 0.98 - py)
            stem = np.clip(1.4 - np.abs(px - cxl), 0, 1) * (py > top) * (py < n * 0.98)
            c = np.where((stem > a)[..., None], col(110, 130, 96), c); a = np.maximum(a, stem)
            for k in range(9):
                fy = top + k * n * 0.018; fx = bx + lean * (n * 0.98 - fy)
                d = np.sqrt((px - fx) ** 2 + ((py - fy) * 0.8) ** 2) / (n * 0.017)
                cov = np.clip((1 - d) * 3, 0, 1)
                c = np.where((cov > 0.05)[..., None], col(128, 102, 196) * (0.7 + 0.4 * rng.random()), c); a = np.maximum(a, cov); h = np.maximum(h, cov * 0.8)
    else:  # daisies / oxeye in grass
        for s in range(7):
            fx, fy = rng.uniform(0.15, 0.85) * n, rng.uniform(0.1, 0.5) * n; R = n * rng.uniform(0.05, 0.08)
            stem = np.clip(1.3 - np.abs(px - fx), 0, 1) * (py > fy) * (py < n)
            c = np.where((stem > a)[..., None], col(80, 110, 50), c); a = np.maximum(a, stem)
            d = np.sqrt((px - fx) ** 2 + (py - fy) ** 2) / R; ang = np.arctan2(py - fy, px - fx)
            pet = (np.abs(np.sin(ang * 8)) * 0.35 + 0.65) > d
            cov = pet.astype(np.float32) * (d < 1)
            fc = np.where((d < 0.3)[..., None], col(236, 186, 40), col(244, 242, 232) * (0.85 + 0.15 * (1 - d))[..., None])
            c = np.where((cov > 0)[..., None], fc, c); a = np.maximum(a, cov); h = np.maximum(h, cov)
    return c, a, h

@layer("FLOWERS")
def t_flowers():
    c, a, h = card_atlas([lambda px, py, n, r: flowers(px, py, n, r, "rose"), lambda px, py, n, r: flowers(px, py, n, r, "foxglove"),
                          lambda px, py, n, r: flowers(px, py, n, r, "lavender"), lambda px, py, n, r: flowers(px, py, n, r, "daisy")], 100)
    return pack(c, a, h, 3, ao=np.clip(0.55 + h, 0, 1))

def grassy(px, py, n, rng, kind):
    c = np.zeros((n, n, 3), np.float32); a = np.zeros((n, n), np.float32); h = np.zeros((n, n), np.float32)
    if kind == "longgrass":
        for s in range(60):
            bx = n * rng.uniform(0.05, 0.95); top = n * rng.uniform(0.02, 0.5); bend = rng.uniform(-0.5, 0.5)
            t = np.clip((n - py) / (n - top), 0, 1)
            cx = bx + bend * t * t * n * 0.3
            w = 2.6 * (1 - t) + 0.4
            cov = np.clip((w - np.abs(px - cx)), 0, 1) * (py > top)
            g = rng.uniform(0.7, 1.2)
            gc = mixc(col(46, 70, 28) * g, col(150, 150, 84) * g, t * rng.uniform(0.3, 1.0))
            c = np.where((cov > a)[..., None], gc, c); a = np.maximum(a, cov); h = np.maximum(h, cov * t)
        for s in range(5):   # seed heads
            fx, fy = rng.uniform(0.2, 0.8) * n, rng.uniform(0.05, 0.3) * n
            d = np.sqrt(((px - fx) * 2.5) ** 2 + (py - fy) ** 2) / (n * 0.06)
            cov = np.clip((1 - d) * 2, 0, 1) * (np.sin(py * 1.7) > -0.3)
            c = np.where((cov > 0.1)[..., None], col(170, 160, 110), c); a = np.maximum(a, cov)
    elif kind == "fern":
        for side in (-1, 1):
            for k in range(18):
                t = k / 18; by = n * (0.95 - 0.88 * t); bx = n * 0.5 + np.sin(t * 2) * n * 0.05
                ang = np.pi / 2 + side * (1.25 - 0.4 * t) + np.pi
                L = n * 0.33 * np.sin(np.pi * (0.15 + 0.85 * (1 - t))) ** 0.8 + 3
                cov, u, v = leaf_mask(px, py, bx, by, ang, L, L * 0.22)
                lob = 0.6 + 0.4 * np.abs(np.sin(u * 30))
                cov = cov * (np.abs(v) < 0.5 * lob)
                c = np.where((cov > a)[..., None], col(52, 96, 36) * (0.8 + 0.35 * u)[..., None], c); a = np.maximum(a, cov); h = np.maximum(h, cov * 0.6)
        stem = np.clip(1.6 - np.abs(px - n * 0.5 - np.sin((1 - py / n) * 2) * n * 0.05), 0, 1) * (py > n * 0.06)
        c = np.where((stem > a)[..., None], col(70, 90, 40), c); a = np.maximum(a, stem)
    elif kind == "bean":
        cc, aa, hh = sprig(px, py, n, rng, (58, 102, 40), 0.3, 0.85, 8, spread=1.0, tipr=0.5)
        c, a, h = cc, aa, hh
        for i in range(6):
            fx, fy = rng.uniform(0.2, 0.8) * n, rng.uniform(0.2, 0.8) * n
            d = np.sqrt((px - fx) ** 2 + (py - fy) ** 2) / (n * 0.03)
            cov = np.clip((1 - d) * 3, 0, 1)
            c = np.where((cov > 0.1)[..., None], col(220, 56, 34), c); a = np.maximum(a, cov)
    else:  # lily pad + nettle-ish clump: lily pad disc with notch
        d = np.sqrt((px - n / 2) ** 2 + (py - n / 2) ** 2) / (n * 0.46)
        ang = np.arctan2(py - n / 2, px - n / 2)
        notch = (np.abs(ang - 1.2) < 0.18) & (d > 0.05)
        cov = np.clip((1 - d) * 60, 0, 1) * (~notch)
        veins = 0.85 + 0.15 * np.cos(ang * 22) * d
        lc = mixc(col(40, 80, 34), col(90, 120, 52), np.clip(d, 0, 1)) * veins[..., None]
        rim = np.clip((d - 0.93) * 20, 0, 1)
        lc = mixc(lc, col(120, 60, 50), rim)
        c, a, h = lc, cov, cov * (1 - d * 0.3)
    return c, a, h

@layer("PLANTS")
def t_plants():
    c, a, h = card_atlas([lambda px, py, n, r: grassy(px, py, n, r, "longgrass"), lambda px, py, n, r: grassy(px, py, n, r, "fern"),
                          lambda px, py, n, r: grassy(px, py, n, r, "bean"), lambda px, py, n, r: grassy(px, py, n, r, "lily")], 110)
    return pack(c, a, h, 3, ao=np.clip(0.55 + h, 0, 1))

@layer("ROOF")
def t_roof():
    rows = 10; cols = 8
    gy = yy * rows; row = np.floor(gy); gx = xx * cols + (row % 2) * 0.5; cx = np.floor(gx)
    fx = gx - cx; fy = gy - row
    tid = ((cx * 12.9 + row * 78.2) * 437.5) % 1.0
    lap = fy ** 0.7
    gap = np.clip(np.minimum(fx, 1 - fx) * 50, 0, 1)
    h = lap * gap
    alb = ramp(tid, [(0, col(90, 48, 36)), (0.5, col(118, 62, 44)), (1, col(80, 50, 42))]) * (0.5 + 0.6 * h[..., None])
    moss = np.clip((fbm(8, 3, 121) - 0.64) * 4, 0, 1)
    alb = mixc(alb, col(80, 90, 50), moss * 0.6)
    return pack(alb, 0.8, h, 6)

@layer("STONE")
def t_stone():
    n = fbm(4, 6, 131); F1, F2, ID = worley(6, 132)
    cr = np.clip((F2 - F1) * 10, 0, 1)
    h = n * 0.7 + cr * 0.3
    alb = ramp(n, [(0, col(96, 94, 88)), (0.5, col(140, 136, 126)), (1, col(176, 170, 156))]) * (0.75 + 0.25 * cr[..., None])
    lich = np.clip((fbm(12, 4, 133) - 0.6) * 4, 0, 1)
    alb = mixc(alb, col(150, 160, 104), lich * 0.5)
    return pack(alb, 0.85, h, 6)

@layer("TERRACOTTA")
def t_terracotta():
    n = fbm(6, 5, 141); bands = spec_noise(1, 3, 142, aniso=(0.05, 4))
    h = n * 0.5 + bands * 0.2
    alb = ramp(n * 0.7 + bands * 0.3, [(0, col(150, 70, 40)), (0.5, col(182, 92, 54)), (1, col(200, 130, 90))])
    salt = np.clip((fbm(10, 4, 143) - 0.62) * 3, 0, 1)
    alb = mixc(alb, col(212, 196, 176), salt * 0.5)
    return pack(alb, 0.8, h, 3)

@layer("FUR")
def t_fur():
    # fine directional fur, strands run along +v (tail direction)
    r = np.random.default_rng(151)
    canvas = np.zeros((S, S), np.float32)
    for i in range(30000):
        x, y = r.random(2) * S; L = r.uniform(8, 20); ang = 1.5708 + r.normal(0, 0.15); b = r.uniform(0.4, 1)
        for k in range(int(L)):
            px = int(x + np.cos(ang) * k) % S; py = int(y + np.sin(ang) * k) % S
            canvas[py, px] = max(canvas[py, px], b * (1 - k / L * 0.5))
    h = blur(canvas, 1)
    v = 0.55 + 0.45 * h
    alb = np.stack([v, v * 0.9, v * 0.78], -1)   # neutral warm; tint comes from mesh
    return pack(alb, 0.9, h, 3)

@layer("SPINES")
def t_spines():
    # under-mantle: dense banded spines pointing toward -v (tail), used on the skin beneath spine geometry
    r = np.random.default_rng(161)
    canvas = np.zeros((S, S), np.float32); band = np.zeros((S, S), np.float32)
    for i in range(9000):
        x, y = r.random(2) * S; L = r.uniform(30, 55); ang = 1.5708 + r.normal(0, 0.12)
        for k in range(int(L)):
            u = k / L
            for w in (-1, 0, 1):
                px = int(x + np.cos(ang) * k + w * (1 - u)) % S; py = int(y + np.sin(ang) * k) % S
                if u + 0.2 > canvas[py, px]:
                    canvas[py, px] = u + 0.2; band[py, px] = u
    h = blur(canvas, 1) / 1.2
    t = band
    alb = ramp(t, [(0, col(60, 44, 32)), (0.3, col(226, 212, 186)), (0.42, col(226, 212, 186)), (0.55, col(46, 30, 20)), (0.8, col(48, 32, 22)), (0.88, col(214, 196, 166)), (1, col(240, 226, 200))])
    alb *= (0.3 + 0.7 * (canvas > 0))[..., None]
    return pack(alb, 0.6, h, 6)

@layer("WATER")
def t_water():
    h = spec_noise(3, 12, 171) * 0.6 + spec_noise(12, 40, 172) * 0.4
    alb = np.zeros((S, S, 3), np.float32) + col(20, 30, 30)
    return pack(alb, 0.1, h, 3)

@layer("FOXFUR")
def t_foxfur():
    r = np.random.default_rng(181)
    canvas = np.zeros((S, S), np.float32)
    for i in range(20000):
        x, y = r.random(2) * S; L = r.uniform(10, 26); ang = 1.5708 + r.normal(0, 0.25)
        for k in range(int(L)):
            px = int(x + np.cos(ang) * k) % S; py = int(y + np.sin(ang) * k) % S
            canvas[py, px] = max(canvas[py, px], 1 - k / L * 0.6)
    h = blur(canvas, 1)
    v = 0.6 + 0.4 * h
    alb = np.stack([v, v, v], -1)
    return pack(alb, 0.85, h, 3)

@layer("GLASS")
def t_glass():
    # greenhouse / window panes: frames + smeared glass with condensation
    gx = xx * 2; gy = yy * 3
    fx = gx - np.floor(gx); fy = gy - np.floor(gy)
    frame = (np.minimum(np.minimum(fx, 1 - fx) * 2, np.minimum(fy, 1 - fy) * 3) < 0.06).astype(np.float32)
    smear = fbm(4, 4, 191)
    alb = mixc(np.zeros((S, S, 3)) + col(170, 200, 190) * (0.4 + 0.3 * smear[..., None]), np.zeros((S, S, 3)) + col(230, 232, 226), frame)
    alpha = np.where(frame > 0.5, 1.0, 0.18 + 0.2 * smear)
    return pack(alb, alpha, frame * 0.8 + smear * 0.1, 4)

@layer("SHELL")
def t_shell():
    # snail shell & beetle carapace detail: spiral bands
    bands = np.sin(yy * np.pi * 2 * 6 + spec_noise(1, 3, 201) * 2) * 0.5 + 0.5
    n = fbm(10, 4, 202)
    alb = ramp(bands * 0.7 + n * 0.3, [(0, col(70, 48, 30)), (0.45, col(150, 112, 66)), (0.7, col(196, 160, 104)), (1, col(90, 60, 36))])
    return pack(alb, 0.35, bands * 0.4 + n * 0.3, 3)

def main():
    out_a = []; out_d = []; names = []
    only = sys.argv[1:]
    for name, fn in LAYERS:
        print("baking", name, flush=True)
        a, d = fn()
        assert a.shape == (S, S, 4) and d.shape == (S, S, 4), name
        out_a.append(a); out_d.append(d); names.append(name)
    A = np.stack(out_a); D = np.stack(out_d)
    raw = A.tobytes() + D.tobytes()
    comp = zlib.compress(raw, 9)
    os.makedirs(os.path.join(ROOT, "assets"), exist_ok=True)
    with open(os.path.join(ROOT, "assets", "hedgerow.pak"), "wb") as f:
        f.write(b"HRPK" + struct.pack("<IIIII", 1, S, S, len(names), len(raw)))
        f.write(comp)
    with open(os.path.join(ROOT, "src", "hr_layers.h"), "w") as f:
        f.write("/* generated by tools/genassets.py - texture-array layers in assets/hedgerow.pak */\n#pragma once\nenum {\n")
        for i, n in enumerate(names): f.write("    L_%s = %d,\n" % (n, i))
        f.write("    L_COUNT = %d\n};\n" % len(names))
    # contact sheets
    cols = 6; rows = (len(names) + cols - 1) // cols; th = 192
    for tag, arr, fn in (("albedo", A, lambda x: x[..., :3]), ("alpha_rough", A, lambda x: np.repeat(x[..., 3:4], 3, -1)), ("detail", D, lambda x: x[..., :3])):
        sheet = Image.new("RGB", (cols * th, rows * th), (40, 0, 40))
        for i in range(len(names)):
            im = Image.fromarray(fn(arr[i])).resize((th, th), Image.LANCZOS)
            sheet.paste(im, ((i % cols) * th, (i // cols) * th))
        sheet.save(os.path.join(ROOT, "assets", "preview_%s.png" % tag))
    print("wrote %d layers, %.1f MB raw, %.1f MB compressed" % (len(names), len(raw) / 1e6, len(comp) / 1e6))

if __name__ == "__main__":
    main()
