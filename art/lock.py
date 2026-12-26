"""Draws the Gothic look of the lock: forged iron, tarnished gold, runes. Everything is a map of heights with a material for each
pixel, lit by a torch from the top left. python lock.py <folder with PIL and numpy> -> *.png to look at and *.dxt, which the build puts into
the DLL: width, height, number of levels, then all levels as DXT3"""
import sys
if len(sys.argv) > 1: sys.path.insert(0, sys.argv[1])
import numpy as np
from PIL import Image, ImageFilter

rng = np.random.default_rng(7)

def blur(a, r):
    if r <= 0: return a
    n = int(r * 3) | 1; x = np.arange(n) - n // 2; k = np.exp(-x * x / (2 * r * r)); k /= k.sum()
    p = n // 2
    a = np.apply_along_axis(lambda m: np.convolve(np.pad(m, p, 'edge'), k, 'valid'), 0, a)
    return np.apply_along_axis(lambda m: np.convolve(np.pad(m, p, 'edge'), k, 'valid'), 1, a)

def noise(w, h, cell):
    gw, gh = int(np.ceil(w / cell)) + 3, int(np.ceil(h / cell)) + 3
    g = (rng.random((gh, gw)) * 255).astype(np.float32)
    big = Image.fromarray(g).resize((int(gw * cell), int(gh * cell)), Image.BICUBIC)
    return np.asarray(big)[:h, :w] / 255.0

def fractal(w, h, cell, octaves=5, keep=0.55):
    out, a, s = np.zeros((h, w)), 1.0, 0.0
    for _ in range(octaves):
        if cell < 1.5: break
        out += a * noise(w, h, cell); s += a; a *= keep; cell /= 2
    return out / s

def smooth(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def box(px, py, hx, hy, r=0):
    qx, qy = np.abs(px) - hx + r, np.abs(py) - hy + r
    return np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - r
def segment(px, py, ax, ay, bx, by):
    dx, dy = bx - ax, by - ay
    t = np.clip(((px - ax) * dx + (py - ay) * dy) / (dx * dx + dy * dy + 1e-9), 0, 1)
    return np.hypot(px - ax - t * dx, py - ay - t * dy)

# albedo, how sharp and how strong it shines
IRON, GOLD, STEEL, LEATHER, BONE = range(5)
COLOR = np.array([[.070, .066, .066], [.30, .175, .050], [.17, .168, .172], [.085, .040, .020], [.30, .24, .16]])
SHINE = np.array([[22, .55], [30, .95], [60, 1.1], [10, .12], [14, .25]])

def light(height, material, scale, rust, dark, edge_dirt=1.0, flat=False):
    """height in pixels. Returns linear rgb. flat: light from the front, for parts that turn"""
    gy, gx = np.gradient(height)
    n = np.dstack([-gx * scale, -gy * scale, np.ones_like(height)]); n /= np.linalg.norm(n, axis=2, keepdims=True)
    L = np.array([-.52, -.60, .62]) if not flat else np.array([0, 0, 1.0]); L = L / np.linalg.norm(L)
    H = L + np.array([0, 0, 1]); H = H / np.linalg.norm(H)
    lam = np.clip(n @ L, 0, 1); spec = np.clip(n @ H, 0, 1)
    # a cold light from below, as from a cave behind
    rim = np.clip(n @ (np.array([.55, .70, .25]) / 0.925), 0, 1)
    # hollows are dark, edges are worn
    wide, near = blur(height, 14), blur(height, 3)
    ao = np.clip(1 - np.maximum(wide - height, 0) * .055, .25, 1)
    worn = np.clip((height - near) * .9, 0, 1)
    albedo = COLOR[material].copy()
    albedo = albedo * (1 - rust[..., None]) + np.array([.095, .036, .013]) * (0.6 + 0.8 * dark[..., None]) * rust[..., None]
    albedo *= (0.25 + 1.5 * dark ** 1.6)[..., None]
    albedo += worn[..., None] * COLOR[STEEL] * .45 * (1 - rust[..., None])
    power, strong = SHINE[material][..., 0], SHINE[material][..., 1] * (1 - .8 * rust)
    torch = np.array([1.0, .80, .56]); cold = np.array([.30, .42, .62])
    warm = lam * 1.55 if not flat else lam * .95
    out = albedo * (warm[..., None] * torch + .12 + (rim * (.45 if not flat else 0))[..., None] * cold)
    tint = np.where((material == GOLD)[..., None], np.array([1.0, .78, .38]), np.array([1.0, .90, .76]))
    out += (spec ** power * strong * (0.55 if not flat else .10))[..., None] * tint
    return out * (ao * (1 if edge_dirt else 1))[..., None]

def dxt3(im):
    """rgba 0..255 -> the bytes of DXT3: 4 bits of alpha for each pixel, two colors and two bits for each pixel"""
    h, w = im.shape[:2]
    b = im.reshape(h // 4, 4, w // 4, 4, 4).transpose(0, 2, 1, 3, 4).reshape(-1, 16, 4).astype(np.float64)
    a4 = np.clip(np.round(b[..., 3] / 17), 0, 15).astype(np.uint64)
    alpha = (a4 << (np.arange(16, dtype=np.uint64) * 4)).sum(1).astype('<u8')
    rgb, weight = b[..., :3], b[..., 3:4] / 255 + 1e-3
    mean = (rgb * weight).sum(1, keepdims=True) / weight.sum(1, keepdims=True); d = (rgb - mean) * np.sqrt(weight)
    axis = np.linalg.eigh(np.einsum('nki,nkj->nij', d, d) + np.eye(3) * 1e-6)[1][:, :, 2]
    t = np.einsum('nki,ni->nk', rgb - mean, axis); seen = b[..., 3] > 8; seen |= ~seen.any(1, keepdims=True)
    lo = np.where(seen, t, 1e9).min(1); hi = np.where(seen, t, -1e9).max(1); inset = (hi - lo) / 32
    def pack(c):
        c = np.clip(c, 0, 255); q = np.round(c * [31 / 255, 63 / 255, 31 / 255]).astype(np.int64)
        return q[:, 0] << 11 | q[:, 1] << 5 | q[:, 2], q * [255 / 31, 255 / 63, 255 / 31]
    c0, e0 = pack(mean[:, 0] + axis * (hi - inset)[:, None]); c1, e1 = pack(mean[:, 0] + axis * (lo + inset)[:, None])
    swap = c0 < c1; c0, c1 = np.where(swap, c1, c0), np.where(swap, c0, c1); e0, e1 = np.where(swap[:, None], e1, e0), np.where(swap[:, None], e0, e1)
    palette = np.stack([e0, e1, (2 * e0 + e1) / 3, (e0 + 2 * e1) / 3], 1)
    index = ((rgb[:, :, None] - palette[:, None]) ** 2).sum(3).argmin(2).astype(np.uint64)
    bits = (index << (np.arange(16, dtype=np.uint64) * 2)).sum(1)
    out = np.zeros(len(b), [('a', '<u8'), ('c0', '<u2'), ('c1', '<u2'), ('i', '<u4')])
    out['a'], out['c0'], out['c1'], out['i'] = alpha, c0, c1, bits
    return out.tobytes()

def save_dxt(im, path):
    levels = [im.astype(np.float64)]
    while min(levels[-1].shape[:2]) > 8:
        p = levels[-1]; a = p[..., 3:4]; q = np.concatenate([p[..., :3] * a, a], 2)
        q = (q[::2, ::2] + q[1::2, ::2] + q[::2, 1::2] + q[1::2, 1::2]) / 4
        levels.append(np.concatenate([q[..., :3] / np.maximum(q[..., 3:4], 1e-3), q[..., 3:4]], 2))
    with open(path, 'wb') as f:
        f.write(np.array([im.shape[1], im.shape[0], len(levels)], '<u4').tobytes())
        for l in levels: f.write(dxt3(l))

def encode(rgb, alpha, path, size, grain=True):
    # soot and grease, coarse and fine
    if grain:
        H, W = alpha.shape
        rgb = rgb * (0.62 + 0.62 * fractal(W, H, 40, 5, .7) ** 1.3)[..., None] * (0.86 + 0.28 * rng.random((H, W)))[..., None]
    rgb = 1 - np.exp(-rgb * 2.1)
    # a steeper middle
    rgb = rgb * rgb * (3 - 2 * rgb) * .55 + rgb * .45
    rgb = np.clip(rgb, 0, 1) ** (1 / 2.2)
    a = np.dstack([rgb * alpha[..., None], alpha])
    im = np.stack([np.asarray(Image.fromarray((a[..., i] * 255).astype(np.float32)).resize(size, Image.LANCZOS)) for i in range(4)], 2)
    al = np.clip(im[..., 3:4], 0, 255); im = np.concatenate([np.clip(im[..., :3] / np.maximum(al / 255, 1 / 255), 0, 255), al], 2)
    Image.fromarray(im.astype(np.uint8), 'RGBA').save(path, optimize=True)
    save_dxt(im, path.replace('.png', '.dxt'))
    print(path, size)

RUNES = [  # strokes in a box of -1..1, in the manner of the runes of the games
    [(-.5, -1, -.5, 1), (-.5, -1, .5, -.4), (.5, -.4, -.5, .1)], [(0, -1, 0, 1), (0, -.5, .6, -1), (0, 0, .6, -.5)],
    [(-.5, -1, -.5, 1), (.5, -1, .5, 1), (-.5, -.3, .5, .3)], [(0, -1, 0, 1), (-.6, -.4, 0, -1), (.6, -.4, 0, -1)],
    [(-.5, 1, 0, -1), (0, -1, .5, 1), (-.25, .2, .25, .2)], [(-.5, -1, .5, 0), (.5, 0, -.5, 1)],
    [(0, -1, 0, 1), (-.6, -.3, .6, .3)], [(-.5, -1, -.5, 1), (-.5, -1, .4, -.5), (.4, -.5, -.5, 0), (-.5, 0, .5, 1)],
    [(0, -1, .55, 0), (.55, 0, 0, 1), (0, 1, -.55, 0), (-.55, 0, 0, -1)], [(-.5, -1, .5, 1), (.5, -1, -.5, 1)],
    [(0, -1, 0, 1), (0, 1, .55, .45), (0, 1, -.55, .45)], [(-.5, -1, -.5, .3), (-.5, .3, .5, -.3), (.5, -.3, .5, 1)]]

# ================================================================ the plate: a cross of forged iron with four pointed ends
def plate():
    N, S = 2048, 1024
    y, x = (np.mgrid[0:N, 0:N] - N / 2 + .5) / (N / 2)
    r, ang = np.hypot(x, y), np.arctan2(x, -y)
    # the same for all four arms
    a4 = (ang + np.pi / 4) % (np.pi / 2) - np.pi / 4
    u, v = r * np.sin(a4), r * np.cos(a4)
    disc = r - .665
    # a pointed arch: two circles that meet in the tip
    arch = np.maximum(np.hypot(np.abs(u) + .20, v - .64) - .385, .5 - v)
    neck = box(u, v - .6, .155, .2)
    tip = np.maximum(np.abs(u) * 1.7 + (v - .97), .80 - v)
    lobes = np.hypot(np.abs(u) - .215, v - .690) - .062
    d = np.minimum.reduce([disc, arch, neck, tip, lobes])
    d += (fractal(N, N, 90, 4) - .5) * .010
    solid = d * N / 2
    alpha = np.clip(.5 - solid / 1.6, 0, 1)
    # the edge is beaten round, the face is hammered
    h = 26 * (1 - np.exp(np.minimum(solid, 0) / 13))
    hammer = np.zeros((N, N)); rr = rng.random
    cells = 74
    gx, gy = np.meshgrid(np.arange(-1, cells + 1), np.arange(-1, cells + 1))
    cx, cy = (gx + rr(gx.shape)) * N / cells, (gy + rr(gx.shape)) * N / cells
    depth = np.full((N, N), 1e9)
    yy, xx = np.mgrid[0:N, 0:N]
    for ox in range(-1, 2):
        for oy in range(-1, 2):
            ix, iy = np.clip(xx * cells // N + 1 + ox, 0, cells + 1), np.clip(yy * cells // N + 1 + oy, 0, cells + 1)
            depth = np.minimum(depth, np.hypot(xx - cx[iy, ix], yy - cy[iy, ix]))
    h += np.clip(depth / (N / cells), 0, 1) ** 2 * 5.5 * smooth(0, -30, solid)
    # a raised rim around the hole of the cylinder, and a groove for the runes
    material = np.zeros((N, N), int)
    def ring(at, wide, up, soft=5):
        nonlocal h
        e = np.abs(r - at) - wide
        h = np.where(e < soft * 3 / N * 2, np.maximum(h, 0) * smooth(0, soft * 2 / N, e) + (1 - smooth(0, soft * 2 / N, e)) * (24 + up * np.sqrt(np.clip(1 - ((r - at) / wide) ** 2, 0, 1))), h)
        return e < 0
    ring(.500, .115, -13)
    gold1 = ring(.625, .020, 17); gold2 = ring(.395, .024, 20)
    material[gold1 | gold2] = GOLD
    glow = np.zeros((N, N))
    # sixteen runes, cut in and filled with old gold
    for i in range(16):
        a = i * np.pi / 8 + np.pi / 16; c, s = np.cos(a), np.sin(a)
        px, py = x - np.sin(a) * .505, y + np.cos(a) * .505
        lx, ly = (px * c + py * s) / .052, (-px * s + py * c) / .068
        near = (np.abs(lx) < 1.7) & (np.abs(ly) < 1.7)
        q = np.full((N, N), 9.0)
        for st in RUNES[(i * 5 + 2) % 12]: q[near] = np.minimum(q[near], segment(lx[near], ly[near], *st))
        cut = 1 - smooth(.10, .24, q); h -= cut * 11; material[q < .20] = GOLD; glow += np.exp(-(q / .12) ** 2) + .35 * np.exp(-(q / .42) ** 2)
    # pointed studs on the arms, and round ones between them
    for i in range(4):
        a = i * np.pi / 2
        px, py = x - np.sin(a) * .775, y + np.cos(a) * .775
        q = np.abs(px) + np.abs(py); h += np.where(q < .062, (.062 - q) / .062 * 40 + 6, 0) - 9 * np.exp(-((q - .072) / .012) ** 2); material[q < .060] = STEEL
        a += np.pi / 4
        px, py = x - np.sin(a) * .590, y + np.cos(a) * .590
        # these sit on the outer ring
        q = np.hypot(px, py); h = np.where(q < .040, 34 + np.sqrt(np.clip(1 - (q / .040) ** 2, 0, 1)) * 30, h - 9 * np.exp(-((q - .046) / .008) ** 2))
        material[q < .040] = STEEL
    # the face of the iron is rough everywhere
    h += (fractal(N, N, 22, 4, .7) - .5) * 11 * np.where(material == GOLD, .35, 1)
    # a carved line that follows the arms
    for off in (30, 40): h -= 6.5 * np.exp(-((solid + off) / 2.6) ** 2) * (r > .66)
    # scars of a long life
    for _ in range(70):
        a0, l0 = rng.random() * 6.28, rng.random() * .22 + .03; sx, sy = rng.random(2) * 1.7 - .85
        bx0, bx1 = sorted(((sx, sx + np.cos(a0) * l0))); by0, by1 = sorted(((sy, sy + np.sin(a0) * l0)))
        sl = np.s_[max(0, int((by0 + 1) * N / 2) - 8):int((by1 + 1) * N / 2) + 8, max(0, int((bx0 + 1) * N / 2) - 8):int((bx1 + 1) * N / 2) + 8]
        if h[sl].size: h[sl] -= np.exp(-(segment(x[sl], y[sl], sx, sy, sx + np.cos(a0) * l0, sy + np.sin(a0) * l0) * N / 2 / 1.6) ** 2) * 4 * rng.random()
    rust = smooth(.44, .74, fractal(N, N, 260, 7, .72)) * .8
    rust = np.clip(rust + smooth(0, 14, blur(h, 18) - h) * .5, 0, .9) * np.where(material == GOLD, .35, 1)
    hole = smooth(.372, .366, r)
    rgb = light(h, material, .20, rust, fractal(N, N, 120, 6))
    # verdigris in the corners of the gold
    green = (material == GOLD) * smooth(.45, .62, fractal(N, N, 60, 4)) * .55
    rgb = rgb * (1 - green[..., None]) + np.array([.05, .10, .068]) * green[..., None] * (rgb.mean(2, keepdims=True) * 5 + .25)
    # the torch stands at the top left
    rgb *= (1.55 - .95 * smooth(-1.3, 1.3, x * .7 + y * .85))[..., None]
    rgb *= (1 - hole)[..., None]
    encode(rgb, alpha, 'plate.png', (S, S))
    # what glows in the runes while the lock turns
    fire = np.clip(glow, 0, 1.3)[..., None] * np.array([1.0, .42, .10]) + (np.clip(glow - .8, 0, .5) * 1.1)[..., None]
    encode(fire * .9, np.clip(glow * 1.2, 0, 1), 'runes.png', (S // 2, S // 2), False)

# ================================================================ the cylinder: turns with the lock, so its light comes from the front
def cylinder():
    N, S = 1024, 512
    y, x = (np.mgrid[0:N, 0:N] - N / 2 + .5) / (N / 2)
    r, ang = np.hypot(x, y), np.arctan2(x, -y)
    alpha = np.clip((.985 - r) * N / 2 / 1.6 + .5, 0, 1)
    h = 22 * (1 - np.exp(-np.clip(.985 - r, 0, 1) * N / 2 / 9))
    h += np.sin(r * 330) * .55 + (fractal(N, N, 10, 3) - .5) * 3
    material = np.full((N, N), GOLD); material[r < .90] = IRON
    h -= 9 * np.exp(-((r - .895) / .010) ** 2)
    h -= 8 * np.exp(-((r - .56) / .010) ** 2) + 5 * np.exp(-((r - .53) / .006) ** 2)
    # a star of eight points, the old sign of the smiths
    a8 = (ang + np.pi / 8) % (np.pi / 4) - np.pi / 8
    star = r * np.cos(a8) + np.abs(r * np.sin(a8)) * 1.9 - .86
    inside = (star < 0) & (r > .57)
    h += np.where(inside, np.clip(-star * 60, 0, 9), 0); material[inside] = GOLD
    # the mark at the top shows how far it has been turned
    q = np.hypot(x * 1.0, y + .73) ; h -= 14 * (1 - smooth(.035, .055, q)); material[q < .05] = STEEL
    # the keyhole
    ty = y + .13; d = np.hypot(x, ty) - .165
    wide = .070 + np.clip(ty, 0, .60) * .105
    d = np.minimum(d, np.maximum(np.abs(x) - wide, np.maximum(-ty, ty - .56)))
    px = d * N / 2
    h += 13 * np.exp(-((px - 11) / 8) ** 2); material[(px > 2) & (px < 20)] = GOLD
    rust = smooth(.42, .76, fractal(N, N, 130, 6, .72)) * .7 * np.where(material == GOLD, .35, 1)
    rgb = light(h, material, .22, rust, fractal(N, N, 80, 5), flat=True)
    deep = smooth(1.5, -1.5, px)
    # inside one can just see the pins
    pins = .020 * smooth(.6, .9, np.cos(y * 52)) * smooth(0, -26, px) * smooth(.12, .0, np.abs(x))
    rgb = rgb * (1 - deep[..., None]) + (np.array([.9, .7, .45]) * pins[..., None]) * deep[..., None]
    encode(rgb, alpha, 'cylinder.png', (S, S))

# ================================================================ the tools: the tip points up, the light goes along the picture
def rod(path, W, H, S, shape):
    y, x = np.mgrid[0:H, 0:W].astype(float) + .5
    d, h, material, extra = shape(x, y)
    alpha = np.clip(.5 - d / 1.6, 0, 1)
    h = h + (fractal(W, H, 12, 3) - .5) * 2.5
    rust = smooth(.52, .72, fractal(W, H, 90, 5, .6)) * .6 * np.where((material == LEATHER) | (material == BONE), 0, 1) * np.where(material == GOLD, .4, 1)
    encode(light(h, material, .33, rust, fractal(W, H, 60, 5) * extra), alpha, path, S)

def tube(d, wide): return np.sqrt(np.clip(1 - ((d + wide) / wide) ** 2, 0, 1)) * wide * .9

def pick():
    W, H = 256, 2048
    def shape(x, y):
        cx = W / 2
        # the hook: thin steel that bends a little to the side at the end
        bend = 16 * np.exp(-(y - 20) / 60) ; w = 7 + 9 * smooth(40, 1000, y)
        blade = np.where(y < 1130, np.abs(x - cx - bend) - w, 99); blade = np.maximum(blade, 14 - y)
        hook = segment(x, y, cx + 14, 22, cx + 34, 40) - 7
        blade = np.minimum(blade, hook)
        collar = box(x - cx, y - 1150, 38, 36, 12); collar2 = box(x - cx, y - 1880, 44, 30, 12)
        swell = 40 + 9 * np.sin((y - 1190) / 690 * np.pi)
        grip = np.maximum(np.abs(x - cx) - swell, np.maximum(1170 - y, y - 1880))
        ring = np.abs(np.hypot(x - cx, y - 1965) - 40) - 13
        d = np.minimum.reduce([blade, collar, collar2, grip, ring])
        m = np.full(x.shape, STEEL); h = tube(blade, w)
        h = np.where(grip < 0, tube(grip, swell), h); m[grip < 0] = LEATHER
        # leather straps wound around it
        t = ((y + (x - cx) * .45) / 58) % 1; h = np.where(grip < 0, h - 9 * np.exp(-((t - .5) / .09) ** 2) + 3 * np.sin(t * np.pi * 2 + 1.5), h)
        for c in (collar, collar2): h = np.where(c < 0, tube(c, 38) + 9, h); m[c < 0] = GOLD
        h = np.where(c2 := (ring < 0), tube(ring, 13), h); m[c2] = IRON
        return d, h, m, np.where(m == LEATHER, 1.25, 1.0)
    rod('pick.png', W, H, (128, 1024), shape)

def wrench():
    # an L of flat iron: the short arm sits in the keyhole, the long one goes to the right
    W, H = 1024, 512
    def shape(x, y):
        a = segment(x, y, 70, 40, 70, 330) - 19; b = segment(x, y, 130, 400, 960, 330) - (19 + 9 * smooth(300, 960, x))
        t = np.linspace(0, 1, 14); d = np.minimum(a, b)
        bx, by = (1 - t) ** 2 * 70 + 2 * t * (1 - t) * 66 + t * t * 130, (1 - t) ** 2 * 330 + 2 * t * (1 - t) * 404 + t * t * 400
        for i in range(13): d = np.minimum(d, segment(x, y, bx[i], by[i], bx[i + 1], by[i + 1]) - 19)
        end = np.abs(np.hypot(x - 975, y - 328) - 24) - 13; d = np.minimum(d, end)
        h = np.minimum(tube(d, 20) * 1.1, 13); m = np.full(x.shape, IRON)
        for at in (560, 610, 660): h -= 5 * np.exp(-((x - at) / 4) ** 2)
        return d, h, m, np.full(x.shape, 1.5)
    rod('wrench.png', W, H, (512, 256), shape)

if __name__ == '__main__': plate(); cylinder(); pick(); wrench()
