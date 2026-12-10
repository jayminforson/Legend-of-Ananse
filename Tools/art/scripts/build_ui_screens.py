# Builds the full-screen menu art for Legend of Ananse from code (no pixels from the reference mockups,
# Docs/art-direction/ref_menus.jpg): the screen frame with gold filigree corners, corner cobwebs, the
# carved-gold title, the heading underline, the Skill Web (web, node rings and node icons), the
# inventory slots, staff and charm icons, and the inventory backdrop.
#
#   python3 Tools/art/scripts/build_ui_screens.py   -> Tools/art/ui/*.png
# then import them with Tools/art/scripts/import_ui.py (in the editor) into /Game/Ananse/UI/Textures.
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

sys.path.insert(0, os.path.dirname(__file__))
from build_ui import (GOLD, GOLD_DARK, GOLD_LIGHT, IRON, ROOT, blur, glyph, grain, mix, paste_mask,  # noqa: E402
                      save, smooth, web_mask)

FONTS = os.path.join(ROOT, "Content", "Ananse", "UI", "Fonts")
rng = np.random.default_rng(11)


def seg_d(x, y, a, b):
    (ax, ay), (bx, by) = a, b
    dx, dy = bx - ax, by - ay
    t = np.clip(((x - ax) * dx + (y - ay) * dy) / max(1e-6, dx * dx + dy * dy), 0, 1)
    return np.hypot(x - ax - t * dx, y - ay - t * dy)


def stroke(x, y, pts, w):
    """Antialiased polyline mask"""
    m = np.zeros(x.shape, np.float32)
    for a, b in zip(pts, pts[1:]):
        m = np.maximum(m, smooth(w + 0.7, w - 0.5, seg_d(x, y, a, b)))
    return m


def scroll(ox, oy, sx, sy, r0, r1, turns, n=120):
    """An Archimedean scroll, as a list of points"""
    pts = []
    for t in np.linspace(0, 1, n):
        th = t * turns * 2 * math.pi
        r = r0 + (r1 - r0) * t
        pts.append((ox + sx * r * math.cos(th), oy + sy * r * math.sin(th)))
    return pts


# ---------------------------------------------------------------- screen frame (9-slice, open centre)
def screen_frame():
    N = 512
    y, x = np.mgrid[0:N, 0:N].astype(np.float32)
    e = np.minimum(np.minimum(x, N - 1 - x), np.minimum(y, N - 1 - y))
    # outer rim of dark wood, then two gold lines; the centre is open (the scene shows through)
    wood = grain(N, N, along_x=False)
    rim = smooth(15, 13, e)
    rgb = mix(np.array([0.07, 0.045, 0.03]), np.array([0.17, 0.11, 0.06]), wood)
    a = rim.copy()
    line1 = smooth(1.9, 0.6, np.abs(e - 15))
    line2 = smooth(1.2, 0.3, np.abs(e - 22))
    lit = np.clip(0.6 - y / N * 0.4, 0, 1)
    goldc = mix(GOLD_DARK, GOLD_LIGHT, np.clip(lit * 0.9, 0, 1))
    rgb = mix(rgb, goldc, np.clip(line1 + line2, 0, 1))
    a = np.maximum(a, np.clip(line1 + line2, 0, 1))
    # inner shade: the frame darkens the picture just inside it
    shade = smooth(80, 16, e) * 0.55 * (e > 15)
    rgb = mix(rgb, np.zeros(3), shade * (1 - a))
    a = np.maximum(a, shade)
    # corner filigree: a bracket of two scrolls and leaves round each corner
    orn = np.zeros((N, N), np.float32)
    for cxs in (0, 1):
        for cys in (0, 1):
            sx = 1 if cxs == 0 else -1
            sy = 1 if cys == 0 else -1
            ox = 22 if cxs == 0 else N - 23
            oy = 22 if cys == 0 else N - 23
            # the corner bracket: an L of short strokes stepping in
            orn = np.maximum(orn, stroke(x, y, [(ox, oy + sy * 70), (ox + sx * 10, oy + sy * 10), (ox + sx * 70, oy)], 1.6))
            # two scrolls along the edges, curling inwards
            for along in (0, 1):
                bx, by = (ox + sx * 48, oy + sy * 12) if along == 0 else (ox + sx * 12, oy + sy * 48)
                pts = scroll(bx, by, sx, sy, 15, 2, 1.25)
                orn = np.maximum(orn, stroke(x, y, pts, 1.7))
                # a leaf trailing along the edge
                tail = [(bx + (sx * (16 + 70 * t) if along == 0 else 0), by + (0 if along == 0 else sy * (16 + 70 * t))) for t in np.linspace(0, 1, 20)]
                for i, (px, py) in enumerate(tail):
                    w = 2.2 * (1 - i / 20) + 0.4
                    orn = np.maximum(orn, smooth(w + 0.6, w - 0.5, np.hypot(x - px, y - py)))
            # a diamond stud at the corner
            d = np.abs(x - (ox + sx * 30)) + np.abs(y - (oy + sy * 30))
            orn = np.maximum(orn, smooth(1, -1, d - 7))
    rgb = mix(rgb, mix(GOLD_DARK, GOLD_LIGHT, np.clip(lit + 0.1, 0, 1)), orn)
    a = np.maximum(a, orn)
    sh = blur(orn, 2) * 0.6
    a = np.maximum(a, sh)
    save("T_UI_ScreenFrame", rgb, a)
    print("  screen frame: 9-slice margin 0.25 (128 px of 512), open centre")


# ---------------------------------------------------------------- cobweb for a corner (top-left; flip for others)
def cobweb():
    N = 512
    y, x = np.mgrid[0:N, 0:N].astype(np.float32)
    rr = np.hypot(x, y)
    an = np.arctan2(y, x)
    spokes = np.zeros((N, N), np.float32)
    for k in range(7):
        th = (k + 0.5) / 7 * (math.pi / 2)
        d = np.abs(np.sin(an - th)) * rr
        spokes = np.maximum(spokes, smooth(1.3, 0.2, d) * (np.abs(an - th) < 1))
    # sagging threads between the spokes
    step = math.pi / 2 / 7
    ph = ((an / step) % 1) - 0.5
    sag = 1 + 0.06 * np.cos(ph * 2 * math.pi)
    r2 = rr * sag
    rings = smooth(1.2, 0.2, np.abs(r2 - np.round(r2 / 36) * 36)) * (rr > 30)
    m = np.clip(spokes + rings * 0.8, 0, 1) * np.clip(1 - rr / 470, 0, 1) ** 0.7
    # a few broken threads
    m = m * (0.55 + 0.45 * (blur(rng.random((N, N)).astype(np.float32), 8) > 0.47))
    save("T_UI_Cobweb", np.tile(np.array([0.86, 0.84, 0.78]), (N, N, 1)), m * 0.45)


# ---------------------------------------------------------------- carved-gold title
def gold_text(lines, W, H, name):
    """Lines: (text, size, weight, y). Gold, bevelled from the top left, with a dark edge and shadow"""
    mask = Image.new("L", (W, H), 0)
    d = ImageDraw.Draw(mask)
    for text, size, weight, cy in lines:
        f = ImageFont.truetype(os.path.join(FONTS, "Cinzel-Variable.ttf"), size)
        try:
            f.set_variation_by_axes([weight])
        except Exception:
            pass
        box = d.textbbox((0, 0), text, font=f)
        tw = box[2] - box[0]
        d.text(((W - tw) / 2 - box[0], cy - (box[3] - box[1]) / 2 - box[1]), text, font=f, fill=255)
    m = np.asarray(mask).astype(np.float32) / 255
    y, x = np.mgrid[0:H, 0:W].astype(np.float32)
    # height from distance into the letter: a rounded bevel
    h = blur(m, 3.0)
    gy, gx = np.gradient(h)
    light = np.clip(0.5 - (gx * 0.7 + gy * 1.0) * 9, 0, 1)
    # vertical gold ramp per letter line, brightest at the top
    ramp = np.clip(1 - ((y % 200) / 200), 0, 1)
    base = mix(GOLD_DARK * 0.9, GOLD_LIGHT, np.clip(0.25 + 0.5 * light + 0.25 * ramp, 0, 1))
    # a darker worn edge, and a few scratches
    edge = np.clip(m - blur(m, 1.2) * 1.05, 0, 1) * 0 + smooth(0.55, 0.15, h) * m
    base = mix(base, GOLD_DARK * 0.55, edge * 0.8)
    noise = blur(rng.random((H, W)).astype(np.float32), 0.8)
    base = base * (0.9 + 0.2 * noise[..., None])
    # drop shadow and outline
    outline = np.clip(blur(m, 2.2) * 2.2, 0, 1)
    shadow = np.roll(np.roll(blur(m, 6), 6, axis=0), 3, axis=1) * 0.85
    a = np.maximum(m, np.maximum(outline * 0.9, shadow))
    rgb = mix(np.array([0.05, 0.03, 0.02]), base, m)
    save(name, rgb, a)


def title():
    gold_text([("THE LEGEND OF", 62, 700, 70), ("ANANSE", 178, 900, 205)], 1024, 300, "T_UI_Title")


# ---------------------------------------------------------------- heading underline (pause / pages)
def underline():
    W, H = 1024, 64
    y, x = np.mgrid[0:H, 0:W].astype(np.float32)
    cy = H / 2
    fade = np.clip(1 - np.abs(x - W * 0.42) / (W * 0.5), 0, 1) ** 0.6
    line = smooth(1.4, 0.3, np.abs(y - cy)) * (x > 30) * (x < W - 70) * fade
    m = line.copy()
    # small scroll at the start, a diamond and a curl near the end
    m = np.maximum(m, stroke(x, y, scroll(46, cy, 1, 1, 13, 2, 1.1), 1.5))
    for dx in (W - 120, W - 96):
        m = np.maximum(m, smooth(1, -1, np.abs(x - dx) + np.abs(y - cy) * 1.5 - 8))
    m = np.maximum(m, stroke(x, y, scroll(W - 60, cy, -1, -1, 11, 2, 1.1), 1.4))
    save("T_UI_Underline", np.tile(GOLD, (H, W, 1)), np.clip(m, 0, 1))
    # the heading's Adinkra mark (Ananse Ntontan), small, gold
    N = 128
    g = glyph("ananse_ntontan", 112)
    gm = paste_mask(np.zeros((N, N), np.float32), g, N / 2, N / 2)
    yy, xx = np.mgrid[0:N, 0:N].astype(np.float32)
    rgb = mix(GOLD_DARK, GOLD_LIGHT, np.clip(1 - yy / N, 0, 1))
    save("T_UI_HeadGlyph", rgb, np.maximum(gm, blur(gm, 2) * 0.5))


# ---------------------------------------------------------------- Skill Web
def skill_web():
    N = 1024
    y, x = np.mgrid[0:N, 0:N].astype(np.float32)
    c = N / 2
    rr = np.hypot(x - c, y - c)
    m = web_mask(x - c, y - c, spokes=16, ring_gap=92.0, width=1.0) * (rr < 480)
    # the branch arc on the left: a gold half-ring with ticks
    arc = smooth(1.8, 0.4, np.abs(rr - 470)) * (x < c - 150)
    col = np.tile(np.array([0.78, 0.70, 0.55]), (N, N, 1))
    col = mix(col, GOLD, arc)
    save("T_UI_SkillWebBG", col, np.clip(m * 0.28 + arc * 0.9, 0, 1))

    # node rings: lit (gold with a glow) and dim (iron), 128 px
    S = 128
    y, x = np.mgrid[0:S, 0:S].astype(np.float32)
    r = np.hypot(x - S / 2, y - S / 2)
    disc = smooth(1, -1, r - 46)
    ring = smooth(1, -1, np.abs(r - 44) - 4)
    glow = np.exp(-((r - 44) / 14) ** 2) * (r > 40)
    lit_rgb = mix(np.array([0.10, 0.07, 0.04]) + 0.08 * np.clip(1 - r / 46, 0, 1)[..., None], mix(GOLD_DARK, GOLD_LIGHT, np.clip(1 - y / S, 0, 1)), ring)
    save("T_UI_NodeLit", mix(lit_rgb, np.array([1.0, 0.85, 0.5]), glow * (1 - disc) * 0.0), np.clip(np.maximum(disc, glow * 0.7), 0, 1))
    dim_rgb = mix(np.array([0.07, 0.07, 0.07]), np.array([0.30, 0.29, 0.27]), ring)
    save("T_UI_NodeDim", dim_rgb, disc * 0.95)
    focus = smooth(1.6, 0.3, np.abs(r - 54)) + np.exp(-((r - 54) / 8) ** 2) * 0.6
    save("T_UI_NodeFocus", np.tile(GOLD_LIGHT, (S, S, 1)), np.clip(focus, 0, 1))
    hub = smooth(1, -1, r - 58)
    hub_ring = smooth(1, -1, np.abs(r - 55) - 4)
    hub_rgb = mix(np.array([0.10, 0.07, 0.04]), mix(GOLD_DARK, GOLD_LIGHT, np.clip(1 - y / S, 0, 1)), hub_ring)
    g = paste_mask(np.zeros((S, S), np.float32), glyph("ananse_ntontan", 70), S / 2, S / 2)
    hub_rgb = mix(hub_rgb, GOLD_LIGHT, g)
    save("T_UI_NodeHub", hub_rgb, hub)

    # node icons: simple pale pictograms, 96 px, drawn over a node ring
    I = 96
    y, x = np.mgrid[0:I, 0:I].astype(np.float32)
    c = I / 2
    def out(name, m):
        save(name, np.tile(np.array([0.98, 0.90, 0.68]), (I, I, 1)), np.clip(m, 0, 1))
    staff = [(c - 22, c + 24), (c + 18, c - 20)]
    hook = scroll(c + 12, c - 26, 1, 1, 9, 3, 0.6, 30)
    out("T_UI_IconStrike", np.maximum(stroke(x, y, staff, 2.6), np.maximum(stroke(x, y, hook, 2.2),
        stroke(x, y, [(c + 6, c + 14), (c + 22, c + 4)], 1.6) + stroke(x, y, [(c + 2, c + 22), (c + 20, c + 16)], 1.6))))
    out("T_UI_IconThrow", np.maximum(stroke(x, y, [(c - 26, c + 8), (c + 20, c - 8)], 2.6), stroke(x, y, [(c + 10, c - 16), (c + 24, c - 9), (c + 12, c + 2)], 2.2)))
    rec = scroll(c, c, 1, 1, 22, 21, 0.75, 40)
    out("T_UI_IconRecall", np.maximum(stroke(x, y, rec, 2.4), stroke(x, y, [(rec[-1][0] - 9, rec[-1][1] - 6), rec[-1], (rec[-1][0] + 2, rec[-1][1] - 11)], 2.2)))
    out("T_UI_IconPull", np.maximum(stroke(x, y, [(c - 26, c + 22), (c + 14, c - 14)], 1.4),
        np.maximum(stroke(x, y, scroll(c + 18, c - 18, 1, 1, 8, 2, 0.9, 30), 2.0), smooth(1, -1, np.hypot(x - c + 26, y - c - 22) - 5))))
    out("T_UI_IconZip", stroke(x, y, [(c - 26, c + 20), (c - 8, c - 2), (c + 2, c + 10), (c + 24, c - 22), (c + 12, c - 20), (c + 24, c - 22), (c + 24, c - 10)], 2.4))
    out("T_UI_IconSlip", np.maximum(stroke(x, y, [(c - 4, c - 20), (c - 22, c), (c - 4, c + 20)], 2.6), stroke(x, y, [(c + 14, c - 20), (c - 4, c), (c + 14, c + 20)], 2.6) * 0.6))
    out("T_UI_IconJump", np.maximum(stroke(x, y, [(c, c + 24), (c, c - 20)], 2.4), stroke(x, y, [(c - 14, c - 6), (c, c - 22), (c + 14, c - 6)], 2.4)))
    out("T_UI_IconTwist", stroke(x, y, scroll(c, c, 1, 1, 26, 3, 1.6, 90), 2.2))
    knot = np.maximum(smooth(1.4, 0.2, np.abs(np.hypot(x - c + 7, y - c) - 12)), smooth(1.4, 0.2, np.abs(np.hypot(x - c - 7, y - c) - 12)))
    out("T_UI_IconBind", np.maximum(knot, stroke(x, y, [(c - 30, c), (c - 19, c)], 1.6) + stroke(x, y, [(c + 19, c), (c + 30, c)], 1.6)))
    eye = smooth(1.3, 0.2, np.abs(np.hypot(x - c, (y - c) * 1.8) - 16)) + smooth(1, -1, np.hypot(x - c, y - c) - 6)
    rays = np.zeros((I, I), np.float32)
    for k in range(8):
        th = k * math.pi / 4
        rays = np.maximum(rays, stroke(x, y, [(c + 24 * math.cos(th), c + 24 * math.sin(th)), (c + 32 * math.cos(th), c + 32 * math.sin(th))], 1.6))
    out("T_UI_IconWake", np.maximum(eye, rays))
    out("T_UI_IconLocked", np.maximum(smooth(1.4, 0.2, np.abs(np.hypot(x - c, y - c + 8) - 10)) * (y < c - 4),
        smooth(1, -1, np.maximum(np.abs(x - c) - 15, np.abs(y - c - 8) - 11))) * 0.55)


# ---------------------------------------------------------------- inventory
def inventory():
    # slot: dark recess, gold border, a faint diamond lattice
    S = 256
    y, x = np.mgrid[0:S, 0:S].astype(np.float32)
    e = np.minimum(np.minimum(x, S - 1 - x), np.minimum(y, S - 1 - y))
    lattice = smooth(1.2, 0.2, np.minimum(np.abs(((x + y) % 32) - 16), np.abs(((x - y) % 32) - 16)) - 15) * 0.0
    d = np.minimum(np.abs(((x + y) % 40) - 20), np.abs(((x - y) % 40) - 20))
    lattice = smooth(1.2, 0.2, d) * 0.12
    rgb = mix(np.array([0.05, 0.04, 0.04]), np.array([0.18, 0.13, 0.08]), lattice + 0.25 * smooth(60, 0, e))
    border = smooth(2.2, 0.5, np.abs(e - 6)) + smooth(1.2, 0.3, np.abs(e - 13)) * 0.7
    rgb = mix(rgb, mix(GOLD_DARK, GOLD_LIGHT, np.clip(1 - y / S, 0, 1)), np.clip(border, 0, 1))
    save("T_UI_Slot", rgb, np.ones((S, S), np.float32))
    # focus frame for slots and list entries: a bright gold border over a soft gold wash
    frame = smooth(3.0, 0.8, np.abs(e - 5)) + smooth(1.4, 0.3, np.abs(e - 12)) * 0.6
    wash = 0.16 * smooth(0, 90, e)
    save("T_UI_FocusFrame", np.tile(GOLD_LIGHT, (S, S, 1)) * (0.75 + 0.25 * frame[..., None]), np.clip(frame + wash, 0, 1))

    # the staff: a hooked palm-wood staff, diagonal
    W, H = 256, 384
    y, x = np.mgrid[0:H, 0:W].astype(np.float32)
    shaft = [(60 + 120 * t, 360 - 300 * t) for t in np.linspace(0, 1, 40)]
    hook = scroll(196, 84, 1, -1, 26, 6, 0.75, 40)
    m = np.zeros((H, W), np.float32)
    for i, (px, py) in enumerate(shaft):
        w = 6.5 + 2.0 * (i / 40)
        m = np.maximum(m, smooth(w + 0.7, w - 0.5, np.hypot(x - px, y - py)))
    m = np.maximum(m, stroke(x, y, hook, 7.0))
    wood = grain(H, W)
    lit = np.clip(0.5 + (x - y * 0.4) / 300, 0, 1)
    rgb = mix(np.array([0.22, 0.12, 0.06]), np.array([0.62, 0.40, 0.20]), wood * 0.5 + lit * 0.5)
    bands = stroke(x, y, [(100 - 9, 300 - 10), (100 + 9, 300 + 4)], 2.5) + stroke(x, y, [(150 - 9, 215 - 10), (150 + 9, 215 + 4)], 2.5)
    rgb = mix(rgb, GOLD, np.clip(bands, 0, 1) * m)
    save("T_UI_IconStaff", rgb, np.maximum(m, blur(m, 4) * 0.4))

    # charms on a dark coin: Ntontan (the web), Osebo (a spotted pelt), Bia water (a drop)
    C = 128
    y, x = np.mgrid[0:C, 0:C].astype(np.float32)
    c = C / 2
    r = np.hypot(x - c, y - c)
    coin = smooth(1, -1, r - 58)
    rim = smooth(1, -1, np.abs(r - 55) - 4)
    base = mix(np.array([0.09, 0.07, 0.05]), mix(GOLD_DARK, GOLD_LIGHT, np.clip(1 - y / C, 0, 1)), rim)
    g = paste_mask(np.zeros((C, C), np.float32), glyph("ananse_ntontan", 74), c, c)
    save("T_UI_CharmNtontan", mix(base, GOLD_LIGHT, g), coin)
    pelt = smooth(1, -1, np.hypot((x - c) / 36, (y - c) / 26) * 30 - 30)
    for k in range(4):
        th = k * math.pi / 2 + 0.6
        pelt = np.maximum(pelt, smooth(1, -1, np.hypot(x - c - 34 * math.cos(th), y - c - 26 * math.sin(th)) - 8))
    spots = (blur(rng.random((C, C)).astype(np.float32), 3) > 0.53).astype(np.float32)
    rgb = mix(base, np.array([0.80, 0.58, 0.28]), pelt)
    rgb = mix(rgb, np.array([0.18, 0.11, 0.05]), spots * pelt * 0.85)
    save("T_UI_CharmOsebo", rgb, coin)
    drop = smooth(1, -1, np.where(y > c - 4, np.hypot(x - c, y - c - 8) - 22, np.abs(x - c) - (y - (c - 34)) * 0.55))
    drop = drop * (y > c - 36)
    hl = smooth(1, -1, np.hypot(x - c + 8, y - c - 4) - 5)
    rgb = mix(base, mix(np.array([0.10, 0.35, 0.75]), np.array([0.45, 0.80, 1.0]), np.clip(1 - (y - c + 30) / 70, 0, 1)), drop)
    rgb = mix(rgb, np.array([0.95, 0.98, 1.0]), hl * drop)
    save("T_UI_CharmBia", rgb, coin)

    # backdrop: a dim shrine room in dusk violet, a doorway glowing at the back
    W, H = 1024, 576
    y, x = np.mgrid[0:H, 0:W].astype(np.float32)
    rgb = mix(np.tile(np.array([0.10, 0.06, 0.10]), (H, W, 1)), np.array([0.03, 0.02, 0.04]), smooth(0.3, 1.0, np.hypot((x - W / 2) / W, (y - H * 0.45) / H) * 2))
    door = smooth(1, -1, np.maximum(np.abs(x - W * 0.5) - 90, np.abs(y - H * 0.55) - 150))
    rgb = mix(rgb, np.array([0.30, 0.13, 0.12]), blur(door, 30) * 0.6)
    roof = smooth(1, -1, (y - (H * 0.1 + np.abs(x - W / 2) * 0.35)))
    rgb = mix(rgb, np.array([0.04, 0.02, 0.03]), (1 - roof) * 0.8)
    for px in (W * 0.2, W * 0.8):
        pillar = smooth(1, -1, np.abs(x - px) - 26) * (y > H * 0.2)
        rgb = mix(rgb, np.array([0.07, 0.04, 0.05]), pillar * 0.8)
    rgb = rgb * 1.9 * (0.9 + 0.2 * blur(rng.random((H, W)).astype(np.float32), 2)[..., None])
    save("T_UI_ShrineRoom", rgb, np.ones((H, W), np.float32))


def silhouette():
    """Ananse in shadow behind the Skill Web: the portrait's shape, filled near-black"""
    src = Image.open(os.path.join(ROOT, "Tools", "art", "ui", "T_UI_PortraitAnanse.png")).convert("RGBA")
    a = np.asarray(src, np.float32)[..., 3] / 255.0
    rgb = np.tile(np.array([0.035, 0.025, 0.018], np.float32), (a.shape[0], a.shape[1], 1))
    save("T_UI_AnanseShadow", rgb, a)


if __name__ == "__main__":
    only = sys.argv[1:]
    for f in (screen_frame, cobweb, title, underline, skill_web, inventory, silhouette):
        if not only or f.__name__ in only:
            f()
