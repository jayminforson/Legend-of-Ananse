# Builds the HUD and menu textures for Legend of Ananse from code (no pixels from the reference
# mockups): the Sunsum (Health) bar, the Adwene and Honhom orbs, their badges, the 9-slice menu
# panel, the highlight band, divider, title web, backdrops, PS4 button glyphs and the pause-menu
# portrait of Ananse (from our own render). Art direction: Docs/art-direction/README.md.
#
#   python3 Tools/art/scripts/build_ui.py      -> Tools/art/ui/*.png
# then import them with Tools/art/scripts/import_ui.py (in the editor) into /Game/Ananse/UI/Textures.
#
# Adinkra glyphs come from adinkra.py; each one used here is listed in Tools/art/CULTURAL_REVIEW.md.
import math
import os
import sys

import numpy as np
from PIL import Image, ImageFilter

sys.path.insert(0, os.path.dirname(__file__))
import adinkra  # noqa: E402

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
OUT = os.path.join(ROOT, "Tools", "art", "ui")
RENDERS = os.path.join(ROOT, "Tools", "art", "renders")
os.makedirs(OUT, exist_ok=True)
rng = np.random.default_rng(7)

GOLD_LIGHT = np.array([0.98, 0.86, 0.52])
GOLD = np.array([0.80, 0.62, 0.28])
GOLD_DARK = np.array([0.45, 0.32, 0.12])
BRONZE = np.array([0.36, 0.25, 0.14])
WOOD = np.array([0.24, 0.14, 0.08])
IRON = np.array([0.16, 0.15, 0.14])


def save(name, rgb, a):
    rgba = np.dstack([np.clip(rgb, 0, 1), np.clip(a, 0, 1)])
    Image.fromarray((rgba * 255 + 0.5).astype(np.uint8), "RGBA").save(os.path.join(OUT, name + ".png"))
    print("wrote", name)


def blur(a, r):
    im = Image.fromarray((np.clip(a, 0, 1) * 255).astype(np.uint8), "L").filter(ImageFilter.GaussianBlur(r))
    return np.asarray(im).astype(np.float32) / 255.0


def smooth(edge0, edge1, x):
    t = np.clip((x - edge0) / (edge1 - edge0), 0, 1)
    return t * t * (3 - 2 * t)


def glyph(name, n):
    """An Adinkra mask (0..1), antialiased, n x n"""
    big = getattr(adinkra, name)(n * 2).astype(np.float32)
    im = Image.fromarray((big * 255).astype(np.uint8), "L").resize((n, n), Image.LANCZOS)
    return np.asarray(im).astype(np.float32) / 255.0


def paste_mask(dst, mask, cx, cy):
    h, w = mask.shape
    x0, y0 = int(cx - w / 2), int(cy - h / 2)
    out = np.zeros_like(dst)
    out[y0:y0 + h, x0:x0 + w] = mask
    return out


def grain(h, w, scale=1.0, along_x=True):
    """Wood grain: stretched noise"""
    n = rng.random((h // 4 + 2, w // 32 + 2) if along_x else (h // 32 + 2, w // 4 + 2))
    im = Image.fromarray((n * 255).astype(np.uint8), "L").resize((w, h), Image.BICUBIC).filter(ImageFilter.GaussianBlur(1.2))
    g = np.asarray(im).astype(np.float32) / 255.0
    fine = rng.random((h, w)).astype(np.float32)
    return 0.75 * g + 0.25 * blur(fine, 0.8) * scale


def mix(a, b, t):
    return a * (1 - t[..., None]) + b * t[..., None]


# ---------------------------------------------------------------- Sunsum (Health) bar
def web_mask(px, py, spokes=16, ring_gap=40.0, width=1.1):
    """A spider web: straight spokes from the centre and rings (distances in pixels)"""
    rad = np.hypot(px, py)
    ang = np.arctan2(py, px)
    step = 2 * math.pi / spokes
    da = np.abs(((ang / step) % 1) - 0.5) * step          # angle to the nearest half-step...
    d_spoke = rad * np.abs(np.sin((step / 2) - da))       # ...distance to the nearest spoke
    wob = 1 + 0.05 * np.sin(ang * spokes)                 # rings sag between spokes
    rr = rad * wob
    d_ring = np.abs(rr - np.round(rr / ring_gap) * ring_gap)
    return np.clip(smooth(width + 0.8, width - 0.4, d_spoke) + smooth(width + 0.8, width - 0.4, d_ring), 0, 1) * (rad > 6)


def tapered_path(H, W, pts, r0, r1):
    """Union of discs along a path, radius r0 -> r1"""
    y, x = np.mgrid[0:H, 0:W].astype(np.float32)
    m = np.zeros((H, W), np.float32)
    for i, (px, py) in enumerate(pts):
        t = i / max(1, len(pts) - 1)
        r = r0 + (r1 - r0) * t
        m = np.maximum(m, smooth(1.0, -1.0, np.hypot(x - px, y - py) - r))
    return m


def sunsum():
    W, H = 1024, 360
    y, x = np.mgrid[0:H, 0:W].astype(np.float32)
    cx = 512.0
    k = 0.00034
    curve = lambda xx: 132.0 + k * (xx - cx) ** 2           # bowed up: the ends sit lower
    v = y - curve(x)
    L0, L1 = 170.0, 854.0                                   # channel ends
    inner = 23.0
    dx_end = np.maximum(np.maximum(L0 - x, x - L1), 0)
    chan_d = np.hypot(dx_end, np.maximum(np.abs(v) - inner + 10, 0)) - 10
    channel = smooth(1.0, -1.0, chan_d)
    F0, F1 = 150.0, 874.0
    dx_f = np.maximum(np.maximum(F0 - x, x - F1), 0)
    frame_d = np.hypot(dx_f, np.maximum(np.abs(v) - 44 + 16, 0)) - 16
    frame = smooth(1.0, -1.0, frame_d)

    wood = grain(H, W)
    shade = np.clip(0.55 - v / 90.0, 0, 1)                  # lit from above
    rgb = mix(WOOD * 0.6, WOOD * 1.7, wood * 0.55 + shade * 0.45)
    lip = smooth(3.2, 0.6, np.abs(np.abs(v) - (inner + 3.5))) * (x > L0 - 14) * (x < L1 + 14)
    edge = smooth(2.6, 0.5, np.abs(frame_d + 3.5))
    mid = smooth(1.4, 0.3, np.abs(np.abs(v) - 36)) * (x > L0) * (x < L1) * 0.6
    rgb = mix(rgb, mix(GOLD_DARK, GOLD_LIGHT, shade), np.clip(lip + edge + mid, 0, 1))
    alpha = frame.copy()

    # end caps: dark iron horns curling down into hooks, a Sankofa bird... (heart form) relief
    for side in (-1, 1):
        ex = L0 - 6 if side < 0 else L1 + 6
        ey = curve(ex)
        pts = []
        for t in np.linspace(0, 1, 90):
            # outward, then sweeping down and curling back in
            th = t * 2.3
            rx, ry = 70.0, 92.0
            pts.append((ex + side * (rx * math.sin(th)), ey + ry * (1 - math.cos(th)) * 0.85))
        horn = tapered_path(H, W, pts, 50.0, 7.0)
        metal = IRON * (0.75 + 0.7 * blur(rng.random((H, W)).astype(np.float32), 1.5)[..., None])
        metal = metal + 0.10 * np.clip(0.6 - (y - ey) / 120, 0, 1)[..., None]
        rgb = mix(rgb, metal, horn)
        horn_edge = smooth(2.4, 0.4, np.abs(blur(horn, 1.2) - 0.5) * 6)
        rgb = mix(rgb, GOLD, horn_edge * 0.8 * (horn > 0.05))
        sk = paste_mask(np.zeros((H, W), np.float32), glyph("sankofa", 62), ex + side * 26, ey + 8)
        rgb = mix(rgb, GOLD * 0.9, sk * horn * 0.9)
        alpha = np.maximum(alpha, horn)
    # cut the channel through (the back and fill textures show there)
    alpha = np.where(channel > 0.5, 1 - channel, alpha)

    # medallion on top, with Ananse Ntontan
    my = curve(cx) - 40
    r = np.hypot(x - cx, y - my)
    med = smooth(1, -1, r - 48)
    ring_m = smooth(1, -1, np.abs(r - 43) - 5)
    disc = np.clip(1 - r / 40, 0, 1)
    rgb = mix(rgb, np.array([0.06, 0.13, 0.13]) + 0.09 * disc[..., None], med)
    rgb = mix(rgb, mix(GOLD_DARK, GOLD_LIGHT, np.clip(0.5 - (y - my) / 60, 0, 1)), ring_m)
    gm = paste_mask(np.zeros((H, W), np.float32), glyph("ananse_ntontan", 66), cx, my)
    rgb = mix(rgb, GOLD_LIGHT, gm * med)
    alpha = np.maximum(alpha, med)

    sh = blur(alpha, 6) * 0.55
    rgb = np.where(alpha[..., None] > 0.01, rgb, 0.0)
    save("T_UI_SunsumFrame", rgb, np.maximum(alpha, sh))

    back = mix(np.array([0.05, 0.03, 0.02]), np.array([0.13, 0.07, 0.04]), np.clip(0.5 - v / 50, 0, 1))
    save("T_UI_SunsumBack", back, channel)

    t = np.clip(0.5 - v / 46, 0, 1)
    amber = mix(np.array([0.55, 0.22, 0.03]), np.array([1.0, 0.64, 0.16]), t)
    web = web_mask(x - cx, (y - curve(cx)) * 1.0, spokes=18, ring_gap=44.0, width=1.0) * np.clip(1.15 - np.abs(x - cx) / 420, 0.25, 1)
    fill = mix(amber, np.array([0.42, 0.16, 0.02]), web * 0.7)
    fill = fill * (0.88 + 0.22 * blur(rng.random((H, W)).astype(np.float32), 2)[..., None])
    gloss = smooth(-14, -22, v) * 0.25
    fill = mix(fill, np.array([1.0, 0.9, 0.6]), gloss)
    save("T_UI_SunsumFill", fill, channel)
    print("  sunsum channel x %d..%d (of %d)" % (L0, L1, W))


# ---------------------------------------------------------------- orbs (Adwene, Honhom) and badges
def orbs():
    N = 256
    y, x = np.mgrid[0:N, 0:N].astype(np.float32)
    c = N / 2
    r = np.hypot(x - c, y - c)
    ang = np.arctan2(y - c, x - c)
    # frame: bronze ring, gold inner line, four diamond studs
    ring_m = smooth(1, -1, np.abs(r - 111) - 13)
    lit = np.clip(0.5 - (y - c) / 260, 0, 1)
    rgb = mix(BRONZE * 0.7, BRONZE * 1.6, lit * 0.7 + grain(N, N)[...] * 0.3)
    inner_line = smooth(2.0, 0.4, np.abs(r - 99))
    outer_line = smooth(2.0, 0.4, np.abs(r - 123))
    rgb = mix(rgb, GOLD, np.maximum(inner_line, outer_line))
    a = np.maximum(ring_m, np.maximum(inner_line, outer_line))
    for k in range(4):
        th = k * math.pi / 2 - math.pi / 2
        sx, sy = c + 111 * math.cos(th), c + 111 * math.sin(th)
        d = np.abs(x - sx) + np.abs(y - sy)
        stud = smooth(1, -1, d - 13)
        rgb = mix(rgb, mix(GOLD_DARK, GOLD_LIGHT, lit), stud)
        a = np.maximum(a, stud)
    sh = blur(a, 4) * 0.5
    save("T_UI_OrbFrame", np.where(a[..., None] > 0.01, rgb, 0), np.maximum(a, sh))

    disc = smooth(1, -1, r - 100)
    hi = np.clip(1 - np.hypot(x - c + 30, y - c + 34) / 90, 0, 1) ** 2

    # Adwene: deep teal glass, pale teal Dwennimmen
    g = paste_mask(np.zeros((N, N), np.float32), glyph("dwennimmen", 128), c, c)
    teal = mix(np.array([0.02, 0.10, 0.12]), np.array([0.07, 0.30, 0.33]), np.clip(1 - r / 100, 0, 1))
    teal = teal + 0.18 * hi[..., None]
    glow = blur(g, 5)
    teal = mix(teal, np.array([0.55, 0.85, 0.80]), np.clip(g + glow * 0.4, 0, 1))
    save("T_UI_OrbAdwene", teal, disc)

    # Honhom: dark centre, glowing violet Sankofa (the purple arc is drawn by the HUD)
    g = paste_mask(np.zeros((N, N), np.float32), glyph("sankofa", 128), c, c)
    vio = mix(np.array([0.05, 0.02, 0.09]), np.array([0.16, 0.05, 0.26]), np.clip(1 - r / 100, 0, 1)) + 0.1 * hi[..., None]
    glow = blur(g, 7)
    vio = mix(vio, np.array([0.78, 0.45, 1.0]), np.clip(glow * 0.9, 0, 1))
    vio = mix(vio, np.array([0.95, 0.82, 1.0]), g)
    save("T_UI_OrbHonhom", vio, disc)

    # badges: drum (Adwene) and spider (Honhom) on a parchment disc
    B = 96
    y, x = np.mgrid[0:B, 0:B].astype(np.float32)
    bc = B / 2
    br = np.hypot(x - bc, y - bc)
    base = smooth(1, -1, br - 44)
    parch = np.array([0.86, 0.79, 0.65])
    ink = np.array([0.24, 0.13, 0.06])
    # drum: a djembe goblet - bowl on top, waist, flared foot
    yy = (y - bc) / 30.0
    halfw = np.where(yy < 0, 0.75 - 0.35 * (yy + 1) ** 2 * 0.6, 0.32 + 0.3 * yy ** 2)
    drum = smooth(0.06, -0.06, np.abs(x - bc) / 30.0 - halfw) * (np.abs(yy) < 1.0)
    head = smooth(1, -1, np.hypot((x - bc) / 23, (y - bc + 30) / 6) * 6 - 6)
    lacing = drum * (np.abs(np.sin((x - bc) / 3.0)) > 0.85) * (yy < 0)
    d = np.clip(np.maximum(drum, head) - lacing * 0.6, 0, 1)
    rgb = mix(parch, ink, d)
    save("T_UI_BadgeDrum", rgb, base)
    # spider: body, head, eight legs
    s = np.zeros((B, B), np.float32)
    s = np.maximum(s, smooth(1, -1, np.hypot((x - bc) / 11, (y - bc - 6) / 14) * 11 - 11))
    s = np.maximum(s, smooth(1, -1, np.hypot(x - bc, y - bc + 14) - 7))
    for side in (-1, 1):
        for k, (a0, a1) in enumerate([(-0.9, -1.4), (-0.3, -0.5), (0.3, 0.4), (0.9, 1.3)]):
            k0 = (bc + side * 6, bc + (k - 1.5) * 5)
            k1 = (bc + side * 22, bc + (k - 1.5) * 9 + a0 * 6 - 4)
            k2 = (bc + side * 32, bc + (k - 1.5) * 14 + a1 * 8 + 6)
            for p, q in ((k0, k1), (k1, k2)):
                (ax, ay), (bx, by) = p, q
                dx, dy = bx - ax, by - ay
                t = np.clip(((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy), 0, 1)
                s = np.maximum(s, smooth(2.2, 1.0, np.hypot(x - ax - t * dx, y - ay - t * dy)))
    rgb = mix(parch, ink, s)
    save("T_UI_BadgeSpider", rgb, base)


# ---------------------------------------------------------------- menu panel (9-slice) and ornaments
def panel():
    N = 512
    y, x = np.mgrid[0:N, 0:N].astype(np.float32)
    wood = grain(N, N, along_x=False)
    rgb = mix(np.array([0.09, 0.06, 0.04]), np.array([0.19, 0.12, 0.07]), wood)
    # inner shadow towards the frame
    e = np.minimum(np.minimum(x, N - 1 - x), np.minimum(y, N - 1 - y))
    rgb = rgb * (0.55 + 0.45 * smooth(10, 70, e))[..., None]
    # double gold border
    for inset, w in ((12, 2.2), (22, 1.2)):
        line = smooth(w, w - 1.2, np.abs(e - inset))
        rgb = mix(rgb, GOLD, line)
    # corner filigree: a spiral curl and a small web in each corner
    orn = np.zeros((N, N), np.float32)
    webm = np.zeros((N, N), np.float32)
    for cxs, cys in ((0, 0), (1, 0), (0, 1), (1, 1)):
        ox = 34 if cxs == 0 else N - 35
        oy = 34 if cys == 0 else N - 35
        sx = 1 if cxs == 0 else -1
        sy = 1 if cys == 0 else -1
        lx, ly = (x - ox) * sx, (y - oy) * sy           # local, inward positive
        # web: spokes and arcs in the quarter
        rr = np.hypot(lx, ly)
        an = np.arctan2(ly, lx)
        quarter = (lx > 0) & (ly > 0) & (rr < 74)
        sp = smooth(1.3, 0.3, np.abs(np.sin(an * 6)) * rr / 2)
        ar = smooth(1.1, 0.3, np.abs(((rr / 16.0) % 1) - 0.5) * 16 - 7.4)
        webm = np.maximum(webm, np.clip(sp + ar, 0, 1) * quarter * np.clip(1 - rr / 74, 0, 1))
        # curl: an Archimedean spiral hugging the corner
        for t in np.linspace(0, 1, 140):
            th = t * 3.3 * math.pi
            rad = 6 + 26 * t
            px, py = ox + sx * (18 + rad * math.cos(th)), oy + sy * (18 + rad * math.sin(th))
            d = np.hypot(x - px, y - py)
            orn = np.maximum(orn, smooth(2.6, 1.2, d))
        # corner leaf: a short tapering stroke along each edge
        for along in (0, 1):
            for t in np.linspace(0, 1, 60):
                px = ox + sx * (60 + 70 * t) if along == 0 else ox + sx * 6
                py = oy + sy * 6 if along == 0 else oy + sy * (60 + 70 * t)
                d = np.hypot(x - px, y - py)
                orn = np.maximum(orn, smooth(2.0 * (1 - t) + 0.6, 0.4, d))
    rgb = mix(rgb, np.array([0.75, 0.70, 0.62]), webm * 0.35)
    rgb = mix(rgb, mix(GOLD_DARK, GOLD_LIGHT, 0.6 * np.ones_like(orn)), orn)
    save("T_UI_Panel", rgb, np.ones((N, N), np.float32))
    print("  panel: 9-slice margin 0.27 (138 px of 512)")

    # highlight band: soft gold, fading at the ends
    W, H = 512, 64
    y, x = np.mgrid[0:H, 0:W].astype(np.float32)
    a = np.exp(-((x - W / 2) / (W * 0.33)) ** 2) * np.exp(-((y - H / 2) / (H * 0.42)) ** 2) * 0.55
    line = (smooth(1.5, 0.2, np.abs(y - 6)) + smooth(1.5, 0.2, np.abs(y - (H - 7)))) * np.exp(-((x - W / 2) / (W * 0.38)) ** 2)
    rgb = mix(np.tile(np.array([0.85, 0.62, 0.25]), (H, W, 1)), GOLD_LIGHT, np.clip(line, 0, 1))
    save("T_UI_Highlight", rgb, np.clip(a + line * 0.8, 0, 1))

    # divider: a gold line with arrow tips and an Adinkra in the middle
    W, H = 1024, 96
    y, x = np.mgrid[0:H, 0:W].astype(np.float32)
    cy, cx = H / 2, W / 2
    line = smooth(1.6, 0.4, np.abs(y - cy)) * (np.abs(x - cx) > 46) * (np.abs(x - cx) < 470)
    fl = np.zeros((H, W), np.float32)
    for side in (-1, 1):
        tx = cx + side * 470
        fl = np.maximum(fl, smooth(1, -1, np.abs(x - tx) * 0.9 + np.abs(y - cy) * 2.2 - 16) * (np.abs(x - tx) < 18))
        for k, off in enumerate((60, 140)):
            dx = cx + side * off
            fl = np.maximum(fl, smooth(1, -1, np.abs(x - dx) + np.abs(y - cy) * 1.6 - 8))
    g = paste_mask(np.zeros((H, W), np.float32), glyph("ananse_ntontan", 80), cx, cy)
    m = np.clip(line + fl + g, 0, 1)
    save("T_UI_Divider", np.tile(GOLD, (H, W, 1)), m)

    # title web: faint, behind the game title
    N = 512
    y, x = np.mgrid[0:N, 0:N].astype(np.float32)
    rr = np.hypot(x - N / 2, y - N / 2)
    m = web_mask(x - N / 2, y - N / 2, spokes=14, ring_gap=30.0, width=1.0) * np.clip(1 - rr / 250, 0, 1)
    save("T_UI_TitleWeb", np.tile(np.array([0.95, 0.88, 0.72]), (N, N, 1)), m * 0.6)

    # dusk haze over the live village (start menu): warm top, dark edges
    W, H = 512, 288
    y, x = np.mgrid[0:H, 0:W].astype(np.float32)
    v = np.hypot((x - W / 2) / (W / 2), (y - H * 0.45) / (H / 2))
    a = np.clip(0.25 + 0.6 * smooth(0.5, 1.25, v), 0, 0.92)
    rgb = mix(np.tile(np.array([0.42, 0.24, 0.16]), (H, W, 1)), np.array([0.06, 0.03, 0.03]), smooth(0.4, 1.2, v))
    save("T_UI_DuskHaze", rgb, a)

    # misty forest (pause menu backdrop): trunks in layers of fog
    W, H = 1024, 576
    y, x = np.mgrid[0:H, 0:W].astype(np.float32)
    fog = np.array([0.24, 0.30, 0.26])
    rgb = mix(np.tile(np.array([0.08, 0.11, 0.09]), (H, W, 1)), fog, np.clip(1 - y / H * 0.8, 0, 1) * 0.6)
    for layer, (count, wmin, wmax, dark, blur_r) in enumerate(((14, 8, 18, 0.35, 6), (9, 16, 30, 0.55, 3), (6, 26, 48, 0.8, 1))):
        tm = np.zeros((H, W), np.float32)
        for _ in range(count):
            tx = rng.uniform(0, W)
            tw = rng.uniform(wmin, wmax)
            lean = rng.uniform(-0.05, 0.05)
            tm = np.maximum(tm, smooth(1, -1, np.abs(x - tx - (y - H) * lean) - tw / 2))
        tm = blur(tm, blur_r)
        rgb = mix(rgb, np.array([0.04, 0.05, 0.04]), tm * dark)
        rgb = mix(rgb, fog, 0.12 * np.ones((H, W), np.float32))
    mist = blur(rng.random((H // 8, W // 8)).astype(np.float32), 2)
    mist = np.asarray(Image.fromarray((mist * 255).astype(np.uint8)).resize((W, H), Image.BICUBIC)).astype(np.float32) / 255
    rgb = mix(rgb, np.array([0.55, 0.6, 0.55]), mist * 0.18 * (y / H)[..., None][..., 0])
    save("T_UI_ForestMist", rgb, np.ones((H, W), np.float32))


# ---------------------------------------------------------------- PS4 button glyphs
def pad_glyphs():
    N = 64
    y, x = np.mgrid[0:N, 0:N].astype(np.float32)
    c = N / 2
    r = np.hypot(x - c, y - c)
    base = smooth(1, -1, r - 29)
    ring_m = smooth(1.6, 0.4, np.abs(r - 27.5))
    dark = np.array([0.08, 0.07, 0.07])
    def out(name, mark, col):
        rgb = mix(np.tile(dark, (N, N, 1)), np.array([0.85, 0.82, 0.78]), ring_m)
        rgb = mix(rgb, col, mark)
        save(name, rgb, base)
    d1 = np.abs((x - c) - (y - c)) / 1.414
    d2 = np.abs((x - c) + (y - c)) / 1.414
    cross = smooth(3.4, 2.0, np.minimum(d1, d2)) * (np.maximum(np.abs(x - c), np.abs(y - c)) < 12)
    out("T_UI_PadCross", cross, np.array([0.49, 0.70, 0.91]))
    out("T_UI_PadCircle", smooth(2.2, 0.8, np.abs(r - 11)), np.array([1.0, 0.40, 0.40]))
    sq = smooth(2.2, 0.8, np.abs(np.maximum(np.abs(x - c), np.abs(y - c)) - 10))
    out("T_UI_PadSquare", sq, np.array([0.91, 0.60, 0.78]))
    # triangle outline
    p = [(c, c - 13), (c - 12, c + 8), (c + 12, c + 8)]
    tri = np.zeros((N, N), np.float32)
    for (ax, ay), (bx, by) in zip(p, p[1:] + p[:1]):
        dx, dy = bx - ax, by - ay
        t = np.clip(((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy), 0, 1)
        tri = np.maximum(tri, smooth(2.2, 0.8, np.hypot(x - ax - t * dx, y - ay - t * dy)))
    out("T_UI_PadTriangle", tri, np.array([0.25, 0.88, 0.69]))
    opt = smooth(1.2, -0.5, np.maximum(np.abs(x - c) - 9, np.abs(np.abs(y - c) - 0) - 7) * 0 + np.maximum(np.abs(x - c) - 10, np.abs(y - c) - 6))
    out("T_UI_PadOptions", opt * (np.abs(y - c) % 5 < 2.5), np.array([0.85, 0.82, 0.78]))


# ---------------------------------------------------------------- pause-menu portrait (our own render)
def portrait():
    src = Image.open(os.path.join(RENDERS, "ananse_three_quarter.png")).convert("RGB")
    W, H = src.size
    crop = src.crop((int(W * 0.22), int(H * 0.21), int(W * 0.70), int(H * 0.60))).resize((540, 440), Image.LANCZOS)
    rgb = np.asarray(crop).astype(np.float32) / 255
    h, w, _ = rgb.shape
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    # the studio background is flat grey-brown: keep what differs from it, feathered, in a soft oval
    bg = np.median(rgb[:40, :40].reshape(-1, 3), axis=0)
    diff = np.clip((np.abs(rgb - bg).sum(axis=2) - 0.08) * 6, 0, 1)
    diff = blur(diff, 3)
    oval = smooth(1.0, 0.7, np.hypot((x - w * 0.5) / (w * 0.5), (y - h * 0.45) / (h * 0.6)))
    a = np.clip(diff, 0, 1) * oval * smooth(h * 0.98, h * 0.62, y)   # a bust: fades out below the chest
    # warm, slightly desaturated, like the dusk light
    g = rgb.mean(axis=2, keepdims=True)
    rgb = (rgb * 0.8 + g * 0.2) * np.array([1.05, 0.95, 0.85])
    save("T_UI_PortraitAnanse", rgb, a)


if __name__ == "__main__":
    sunsum()
    orbs()
    panel()
    pad_glyphs()
    portrait()
