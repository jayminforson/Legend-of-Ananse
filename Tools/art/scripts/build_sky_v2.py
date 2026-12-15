# Prologue sky road kit v2: floating cloud-stone platforms, stepping stones, stone stairs, monoliths, a rough stone arch,
# silk anchor hook, golden silk rope, Nyame's throne dais, throne and giant ceremonial axes.
# Usage: Blender -b -P build_sky_v2.py [-- preview]
import bpy, bmesh, math, os, sys
import numpy as np
from mathutils import Vector, Matrix, noise
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from alib import *
from envlib import *
import envlib

clear_scene()
ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
M = {
    "rock": pbr("M_SKY_CloudRock", "rock_surface", tint=(0.78, 0.80, 0.86)),
    "pave": pbr("M_SKY_Paving", "cobblestone_floor_04", tint=(0.85, 0.86, 0.92)),
    "block": pbr("M_SKY_StoneBlock", "rock_wall_10", tint=(1.35, 1.38, 1.48)),
    "carved": pbr("M_SKY_CarvedStone", "rock_surface", tint=(1.05, 1.08, 1.15)),
    "iron": mat_flat("M_SKY_Iron", (0.48, 0.50, 0.54), 0.38, metal=1.0),
    "gold": mat_flat("M_SKY_SilkGold", (1.0, 0.80, 0.35), 0.3, emit=(1.0, 0.75, 0.3), emit_strength=2.5),
    "glow": mat_flat("M_SKY_StormGlow", (0.45, 0.75, 1.0), 0.3, emit=(0.45, 0.78, 1.0), emit_strength=6.0),
    "wood": pbr("M_SKY_AxeHaft", "bark_brown_02", tint=(0.6, 0.5, 0.42)),
}


def cloud_stone(name, R=3.0, depth=None, seed=0, nr=7, na=40, paved=True, crag=0.22, folder="SkyRoad"):
    """Floating island: near-flat irregular top, jagged inverted-cone underside."""
    depth = depth or R * 1.15
    off = Vector((seed * 3.7, seed * 1.3, seed * 2.1))
    bm = bmesh.new()
    rim = lambda a: R * (1 + 0.16 * noise.noise(Vector((math.cos(a) * 1.4, math.sin(a) * 1.4, seed * 0.7))) + 0.05 * math.sin(5 * a + seed))
    centre = bm.verts.new((0, 0, 0.02))
    rings = []
    for k in range(1, nr + 1):           # top
        t = k / nr; ring = []
        for i in range(na):
            a = 2 * math.pi * i / na; r = rim(a) * t
            p = Vector((r * math.cos(a), r * math.sin(a), 0))
            p.z = 0.04 * noise.noise(p * 0.8 + off) - (0.12 * (t - 0.85) / 0.15 if t > 0.85 else 0)
            ring.append(bm.verts.new(p))
        rings.append(ring)
    nb = 9                                # underside
    for k in range(1, nb + 1):
        t = k / nb; ring = []
        for i in range(na):
            a = 2 * math.pi * i / na; r = rim(a) * (1 - t) ** 0.75 * (1.02 if k == 1 else 1.0)
            z = -0.25 - depth * t ** 1.1
            p = Vector((r * math.cos(a), r * math.sin(a), z))
            n = noise.noise_vector(p * (1.2 / R) * 2.2 + off)
            p += Vector((n.x, n.y, n.z * 0.5)) * crag * R * (0.4 + t)
            ring.append(bm.verts.new(p))
        rings.append(ring)
    tip = bm.verts.new((rng_off := 0.0, 0, -0.25 - depth * 1.12))
    for i in range(na):
        bm.faces.new((centre, rings[0][i], rings[0][(i + 1) % na]))
    for k in range(len(rings) - 1):
        for i in range(na):
            j = (i + 1) % na
            bm.faces.new((rings[k][i], rings[k + 1][i], rings[k + 1][j], rings[k][j]))
    for i in range(na):
        bm.faces.new((rings[-1][i], tip, rings[-1][(i + 1) % na]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    o = new_obj_from_bm(name, bm, None)
    world_uv(o, 0.33)
    assign_by(o, [M["rock"], M["pave"]], lambda c, n: 1 if (paved and n.z > 0.8 and c.z > -0.05) else 0)
    shade_smooth(o, 50)
    return finish(o, name, folder, pivot="none")


def stone_block(x0, y0, z0, x1, y1, z1, seed, mat=None, amp=0.025):
    b = cube(x0, y0, z0, x1, y1, z1, mat or M["block"])
    bevel(b, 0.04, 2, 50); apply_mods(b); subdivide(b, 1)
    wobble(b, amp, 2.0, seed); world_uv(b, 0.5)
    return b


def stair(name, steps=8, w=1.6, rise=0.2, run=0.36, seed=0):
    parts = []
    for i in range(steps):
        parts.append(stone_block(i * run, -w / 2, 0, (i + 1) * run + 0.04, w / 2, (i + 1) * rise, seed + i))
    o = join(parts, name); shade_smooth(o, 40)
    return finish(o, name, "SkyRoad", pivot="none")


def monolith(name, h=3.2, w=0.9, seed=0):
    bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        t = v.co.z + 0.5
        v.co.x *= w * (1 - 0.35 * t); v.co.y *= w * 0.7 * (1 - 0.3 * t); v.co.z = t * h
        if t > 0.9:
            v.co.x += 0.15 * w * (1 if v.co.y > 0 else -0.5)
    o = new_obj_from_bm("mono", bm, M["rock"])
    bevel(o, 0.08, 2, 30); apply_mods(o); subdivide(o, 2); wobble(o, 0.06, 1.2, seed); world_uv(o, 0.4); shade_smooth(o, 45)
    return finish(o, name, "SkyRoad")


def arch(name, span=2.6, h=3.4, seed=0):
    parts = []
    for s in (-1, 1):   # stacked pillar stones
        z = 0
        for k in range(4):
            hh = 0.55 + 0.1 * ((k + seed) % 2)
            parts.append(stone_block(-0.45, s * span / 2 - 0.4, z, 0.45, s * span / 2 + 0.4, z + hh, seed + k * 3 + s))
            z += hh
    zc = z; r = span / 2 + 0.4; n = 9
    for k in range(n):   # voussoirs
        a0 = math.pi * k / n; a1 = math.pi * (k + 1) / n
        bm = bmesh.new()
        def P(a, rr, x):
            return Vector((x, -math.cos(a) * rr, zc + math.sin(a) * rr * 0.85))
        vs = [bm.verts.new(P(a, rr, x)) for x in (-0.45, 0.45) for a, rr in ((a0 + 0.01, r - 0.4), (a1 - 0.01, r - 0.4), (a1 - 0.01, r + 0.45), (a0 + 0.01, r + 0.45))]
        bmesh.ops.convex_hull(bm, input=vs)
        b = new_obj_from_bm("v", bm, M["block"]); bevel(b, 0.04, 2, 50); apply_mods(b); subdivide(b, 1); wobble(b, 0.03, 2.0, seed + 40 + k)
        world_uv(b, 0.5); parts.append(b)
    key = stone_block(-0.5, -0.3, zc + r * 0.85 - 0.1, 0.5, 0.3, zc + r * 0.85 + 0.75, seed + 99); parts.append(key)
    o = join(parts, name); shade_smooth(o, 40)
    return finish(o, name, "SkyRoad")


def anchor_hook(name):
    parts = []
    base = stone_block(-0.3, -0.3, 0, 0.3, 0.3, 0.9, 5, M["rock"], 0.04); parts.append(base)
    post = pole((0, 0, 0.8), (0, 0, 1.9), 0.06, M["iron"], segs=10, taper=1.0)
    parts.append(post)
    pts = [(0, 0, 1.9)] + [(0.22 * math.sin(a), 0, 1.9 + 0.22 - 0.22 * math.cos(a)) for a in np.linspace(0.3, 4.3, 12)]
    from alib import tube_along
    parts.append(tube_along("hook", pts, [0.05] * len(pts), 10, M["iron"]))
    for k in range(10):   # gold cord wrap
        z = 1.05 + k * 0.07
        parts.append(tube_along("wrap", [(0.075 * math.cos(a), 0.075 * math.sin(a), z + a / (2 * math.pi) * 0.06) for a in np.linspace(0, 2 * math.pi, 14)],
                                [0.018] * 14, 6, M["gold"]))
    o = join(parts, name); return finish(o, name, "SkyRoad")


def silk_rope(name, L=10.0, sag=0.9):
    from alib import tube_along
    pts = [(x, 0, -sag * 4 * (x / L) * (1 - x / L)) for x in np.linspace(0, L, 40)]
    o = tube_along(name, pts, [0.03] * 40, 8, M["gold"])
    return finish(o, name, "SkyRoad", pivot="none")


def throne_dais(name, R=6.0):
    parts = []
    isl = cloud_stone("tmp_isl", R, R * 1.1, seed=11, na=56, folder="_tmp"); envlib.ASSETS.pop()
    parts.append(isl)
    for k, (hw, hh) in enumerate(((3.2, 0.35), (2.5, 0.7), (1.9, 1.05))):    # stepped square tiers
        parts.append(stone_block(-hw - 1.2, -hw, 0, hw - 1.2, hw, hh, 70 + k))
    parts.append(join([stone_block(1.9 - 1.2 + i * 0.4, -1.0, 0, 1.9 - 1.2 + (i + 1) * 0.4 + 0.05, 1.0, 1.05 - i * 0.26, 80 + i) for i in range(4)], "frontstair"))
    o = join(parts, name); shade_smooth(o, 40)
    return finish(o, name, "SkyRoad", pivot="none")


def throne(name):
    parts = []
    parts.append(stone_block(-0.8, -1.1, 0, 0.8, 1.1, 0.6, 1, M["carved"]))                  # seat block
    parts.append(stone_block(-0.95, -1.15, 0, -0.5, 1.15, 3.6, 2, M["carved"]))              # tall back
    cap = stone_block(-1.0, -0.7, 3.6, -0.45, 0.7, 4.3, 3, M["carved"]); parts.append(cap)
    for s in (-1, 1):
        parts.append(stone_block(-0.8, s * 1.1 - 0.25, 0, 0.9, s * 1.1 + 0.25, 1.1, 4 + s, M["carved"]))   # arm blocks
    # glowing storm inlay: a lightning-bolt channel and a ring on the back slab
    pts = [(-0.495, 0.0, 3.9), (-0.495, 0.25, 3.3), (-0.495, -0.1, 3.0), (-0.495, 0.2, 2.2), (-0.495, -0.05, 1.6)]
    from alib import tube_along
    parts.append(tube_along("bolt", pts, [0.05] * len(pts), 6, M["glow"]))
    o = join(parts, name); shade_smooth(o, 40)
    return finish(o, name, "SkyRoad")


def giant_axe(name, h=4.2):
    parts = [pole((0, 0, 0), (0, 0, h), 0.09, M["wood"], segs=10, taper=0.9)]
    for s in (-1, 1):   # double crescent blade
        bm = bmesh.new(); prof = []
        for a in np.linspace(-1.0, 1.0, 11):
            prof.append((s * (0.25 + 0.75 * math.cos(a * 0.9)), 0.0, h - 0.7 + 0.75 * math.sin(a)))
        inner = [(s * 0.12, 0, h - 0.7 + 0.32 * a) for a in np.linspace(-1, 1, 11)]
        top = [bm.verts.new((x, -0.04, z)) for x, _, z in prof] + [bm.verts.new((x, -0.04, z)) for x, _, z in reversed(inner)]
        bot = [bm.verts.new((x, 0.04, z)) for x, _, z in prof] + [bm.verts.new((x, 0.04, z)) for x, _, z in reversed(inner)]
        bm.faces.new(top); bm.faces.new(list(reversed(bot)))
        n = len(top)
        for i in range(n):
            bm.faces.new((top[i], top[(i + 1) % n], bot[(i + 1) % n], bot[i]))
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        b = new_obj_from_bm("blade", bm, M["iron"]); parts.append(b)
    parts.append(tube_along("glowrim", [(0.98 * math.cos(a * 0.9), -0.05, h - 0.7 + 0.75 * math.sin(a)) for a in np.linspace(-0.9, 0.9, 9)], [0.02] * 9, 5, M["glow"]))
    o = join(parts, name); return finish(o, name, "SkyRoad")


from alib import tube_along
P1 = cloud_stone("SM_SKY_CloudStone_Platform_01", 3.5, seed=1)
P2 = cloud_stone("SM_SKY_CloudStone_Platform_02", 2.4, seed=2)
P3 = cloud_stone("SM_SKY_CloudStone_Platform_Large", 6.0, seed=3, na=56)
S1 = cloud_stone("SM_SKY_SteppingStone_01", 0.75, 0.8, seed=4, nr=3, na=18)
S2 = cloud_stone("SM_SKY_SteppingStone_02", 0.6, 0.7, seed=5, nr=3, na=16)
D1 = cloud_stone("SM_SKY_DebrisRock_01", 0.5, 0.9, seed=6, nr=2, na=14, paved=False, crag=0.35)
ST = stair("SM_SKY_StoneStair_8")
MO = monolith("SM_SKY_Monolith_A", seed=1); MO2 = monolith("SM_SKY_Monolith_B", 2.2, 0.7, seed=2)
AR = arch("SM_SKY_StoneArch_Gate")
AH = anchor_hook("SM_SKY_SilkAnchor_Hook")
RP = silk_rope("SM_SKY_SilkRope_10m")
TD = throne_dais("SM_SKY_ThroneDais")
TH = throne("SM_SKY_NyameThrone")
AX = giant_axe("SM_SKY_GiantAxe")

if "preview" not in ARGS:
    print("EXPORTED", len(export_all()))

if "norender" in ARGS:
    print("DONE"); bpy.ops.wm.quit_blender()
for o, _ in envlib.ASSETS:
    o.hide_render = True
def place(src, loc, rotz=0, s=1.0):
    c = src.copy(); c.data = src.data; link(c); c.hide_render = False
    c.location = loc; c.rotation_euler = (0, 0, math.radians(rotz)); c.scale = (s, s, s); return c
place(P3, (0, 0, 0)); place(MO, (-3.5, 2.5, 0), 20); place(MO2, (-2.5, -3.6, 0), -30); place(AH, (3.8, 1.5, 0))
place(ST, (3.5, -1.2, 0), 25)
for k in range(7):
    place(S1 if k % 2 else S2, (7.0 + k * 1.6, -1.0 + 0.9 * k, 1.6 + k * 0.45), k * 40)
place(P1, (19, 6, 5.0), 40); place(AR, (19.5, 6.5, 5.0), 200)
place(TD, (34, 13, 9.5)); place(TH, (33.0, 13, 10.55), 0); place(AX, (33.4, 10.6, 10.55)); place(AX, (33.4, 15.4, 10.55))
place(P2, (8, -7, -3), 10); place(D1, (13, -3, 0.5)); place(D1, (26, 3, 6), 50, 1.5)
rp = place(RP, (3.9, 1.5, 1.95)); rp.rotation_euler = (0, -math.radians(8), math.radians(14)); rp.scale = (1.55, 1, 1)
preview_scene(sun_rot=(50, 0, 140), sun_col=(0.65, 0.75, 1.0), sun_e=2.0, sky_e=0.55, hdri="kloofendal_overcast_puresky", hdri_rot=0)
bpy.context.scene.world.node_tree.nodes["Background"].inputs[1].default_value = 0.35
R = os.path.join(ROOT, "renders")
camera_shot(os.path.join(R, "env_skyroad.jpg"), (-12, -16, 6.5), (16, 5, 4.5), lens=24)
camera_shot(os.path.join(R, "env_sky_throne.jpg"), (42, 8.5, 12.5), (33.5, 13, 11.5), lens=30)
print("DONE")
