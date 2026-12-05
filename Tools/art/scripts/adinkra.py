# Adinkra symbol stamps drawn as masks (0..1) in a unit cell, for cloth prints and wall reliefs.
# Meanings (for the cultural reviewer's check):
#   ananse_ntontan  "spider's web"        wisdom, creativity, the complexities of life (Ananse's own sign)
#   sankofa         "go back and get it"   learning from the past, returning for what was lost (Ananse returning for Ntikuma)
#   nkyinkyim       "twisting"             initiative, dynamism, versatility (the trickster's twisting path)
#   owuo_atwedee    "ladder of death"      mortality: everyone climbs it (funeral cloth)
#   adinkrahene     "chief of adinkra"     greatness, charisma, leadership (funeral and shrine cloth)
#   dwennimmen      "ram's horns"          humility together with strength (shrine walls)
#   fihankra        "compound house"       security and safety of the home (village walls)
#   akoma           "the heart"            patience and tolerance
import math
import numpy as np


def _grid(n):
    y, x = np.mgrid[0:n, 0:n].astype(np.float32) / n
    return x - 0.5, 0.5 - y            # centred, y up


def seg(x, y, a, b, w):
    ax, ay = a; bx, by = b
    dx, dy = bx - ax, by - ay
    t = np.clip(((x - ax) * dx + (y - ay) * dy) / max(dx * dx + dy * dy, 1e-9), 0, 1)
    return (np.hypot(x - ax - t * dx, y - ay - t * dy) < w)


def poly(x, y, pts, w):
    m = np.zeros_like(x, bool)
    for a, b in zip(pts[:-1], pts[1:]):
        m |= seg(x, y, a, b, w)
    return m


def ring(x, y, cx, cy, r, w):
    return np.abs(np.hypot(x - cx, y - cy) - r) < w


def spiral(cx, cy, r0, r1, turns, start=0.0, ccw=1, n=60):
    return [(cx + (r0 + (r1 - r0) * t) * math.cos(start + ccw * t * turns * 2 * math.pi),
             cy + (r0 + (r1 - r0) * t) * math.sin(start + ccw * t * turns * 2 * math.pi)) for t in np.linspace(0, 1, n)]


def heart(x, y, s=0.32, cy=0.0):
    # implicit heart curve: (X^2 + Y^2 - 1)^3 - X^2 Y^3 <= 0
    X = x / s; Y = (y - cy) / s * 1.1 + 0.15
    return (X * X + Y * Y - 1) ** 3 - X * X * Y ** 3 <= 0


def ananse_ntontan(n=256):
    x, y = _grid(n); w = 0.022
    m = np.zeros_like(x, bool)
    d = np.abs(x) + np.abs(y)
    m |= np.abs(d - 0.12) < w
    m |= np.abs(np.maximum(np.abs(x), np.abs(y)) - 0.2) < w           # square frame round the diamond
    for a in range(4):                                               # spokes out to four hooked arms
        ang = a * math.pi / 2 + math.pi / 4
        c, s_ = math.cos(ang), math.sin(ang)
        m |= seg(x, y, (0.12 * c / 1.414 * 1.414 * 0.5, 0.12 * s_ * 0.5), (0.36 * c, 0.36 * s_), w)
        m |= poly(x, y, spiral(0.36 * c - 0.05 * s_, 0.36 * s_ + 0.05 * c, 0.05, 0.0, 0.75, ang - math.pi / 2, 1), w)
    for a in range(4):                                               # the web threads between the arms
        ang = a * math.pi / 2
        m |= seg(x, y, (0.2 * math.cos(ang), 0.2 * math.sin(ang)), (0.3 * math.cos(ang), 0.3 * math.sin(ang)), w)
    return m.astype(np.float32)


def sankofa(n=256):
    x, y = _grid(n); w = 0.024
    m = np.zeros_like(x, bool)
    h_out = heart(x, y, 0.34); h_in = heart(x, y, 0.27)
    m |= h_out & ~h_in
    m |= poly(x, y, spiral(-0.12, 0.10, 0.11, 0.0, 1.1, math.pi * 0.5, -1), w)      # the two inward curls at the top
    m |= poly(x, y, spiral(0.12, 0.10, 0.11, 0.0, 1.1, math.pi * 0.5, 1), w)
    m |= poly(x, y, spiral(-0.07, -0.30, 0.07, 0.0, 0.9, 0.0, 1), w)                 # small curls at the point
    m |= poly(x, y, spiral(0.07, -0.30, 0.07, 0.0, 0.9, math.pi, -1), w)
    return m.astype(np.float32)


def nkyinkyim(n=256):
    x, y = _grid(n); w = 0.035
    pts = [(-0.12 if k % 2 else 0.12, -0.42 + k * 0.12) for k in range(8)]
    return (poly(x, y, pts, w) | poly(x, y, [(px + 0.0, py) for px, py in pts], w)).astype(np.float32)


def owuo_atwedee(n=256):
    x, y = _grid(n); w = 0.028
    m = seg(x, y, (-0.17, -0.42), (-0.13, 0.42), w) | seg(x, y, (0.17, -0.42), (0.13, 0.42), w)
    for k in range(5):
        yy = -0.32 + k * 0.16; xx = 0.165 - 0.035 * (k / 4)
        m |= seg(x, y, (-xx, yy), (xx, yy), w)
    return m.astype(np.float32)


def adinkrahene(n=256):
    x, y = _grid(n)
    return (ring(x, y, 0, 0, 0.40, 0.035) | ring(x, y, 0, 0, 0.26, 0.035) | (np.hypot(x, y) < 0.11)).astype(np.float32)


def dwennimmen(n=256):
    x, y = _grid(n); w = 0.03
    m = seg(x, y, (0, -0.42), (0, 0.42), w * 0.9)
    for sx in (-1, 1):
        for sy in (-1, 1):
            m |= poly(x, y, spiral(sx * 0.2, sy * 0.2, 0.18, 0.02, 0.95, math.atan2(-sy, 0) if sx > 0 else math.atan2(-sy, 0), -sx * sy), w)
    return m.astype(np.float32)


def fihankra(n=256):
    x, y = _grid(n); w = 0.03
    a = np.maximum(np.abs(x), np.abs(y))
    m = (np.abs(a - 0.40) < w) | (np.abs(a - 0.24) < w)
    for k in range(4):
        ang = k * math.pi / 2
        c, s_ = round(math.cos(ang)), round(math.sin(ang))
        m |= seg(x, y, (0.24 * c, 0.24 * s_), (0.40 * c, 0.40 * s_), w)
    m |= (np.abs(x) < 0.07) & (np.abs(y) < 0.07)
    return m.astype(np.float32)


def akoma(n=256):
    x, y = _grid(n)
    return heart(x, y, 0.36).astype(np.float32)


SYMBOLS = {f.__name__: f for f in (ananse_ntontan, sankofa, nkyinkyim, owuo_atwedee, adinkrahene, dwennimmen, fihankra, akoma)}


def stamp_sheet(names, S=1024, cells=4, wear_seed=5, lines=True):
    """Tile symbols in a grid like stamped adinkra cloth; returns ink mask SxS (0..1)."""
    from alib import noise2d
    c = S // cells
    ink = np.zeros((S, S), np.float32)
    for i in range(cells):
        for j in range(cells):
            name = names[(i + j) % len(names)] if len(names) > 1 else names[0]
            m = SYMBOLS[name](int(c * 0.78))
            o = (c - m.shape[0]) // 2
            ink[i * c + o:i * c + o + m.shape[0], j * c + o:j * c + o + m.shape[1]] = np.maximum(ink[i * c + o:i * c + o + m.shape[0], j * c + o:j * c + o + m.shape[1]], m)
    if lines:   # comb-drawn dividing lines between the stamp blocks
        for k in range(cells + 1):
            for off in (-3, 3):
                p = min(S - 1, max(0, k * c + off))
                ink[:, p:p + 2] = 1; ink[p:p + 2, :] = 1
    wear = noise2d(S, S, 24, seed=wear_seed)
    return np.clip(ink * np.clip((wear - 0.2) * 2.5, 0.25, 1.0), 0, 1)
