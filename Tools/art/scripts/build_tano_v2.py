# Act I Tano river kit v2: stilt houses, plank walkways, ladder, dugout canoe, woven fish trap, net rack, river-stone plinth,
# Tano's island shrine, coconut/raffia palms (frond cards), reed clumps.
# Usage: Blender -b -P build_tano_v2.py [-- preview]
import bpy, bmesh, math, os, sys
import numpy as np
from mathutils import Vector, Matrix, noise
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from alib import *
from alib import tube_along
from envlib import *
import envlib
import adinkra

clear_scene()
ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
M = {
    "plank": pbr("M_TAN_Planks", "weathered_brown_planks", tint=(0.92, 0.85, 0.75)),
    "plank2": pbr("M_TAN_PlanksGreen", "green_rough_planks", tint=(0.75, 0.72, 0.62)),
    "pole": pbr("M_TAN_PoleBark", "bark_brown_02", tint=(0.85, 0.75, 0.62)),
    "thatch": pbr("M_TAN_Thatch", "thatch_roof_angled", tint=(1.15, 1.0, 0.72)),
    "stone": pbr("M_TAN_RiverStone", "rock_pitted_mossy", tint=(0.72, 0.76, 0.70)),
    "mudwall": pbr("M_TAN_ShrineStoneWall", "rock_wall_10", tint=(0.95, 0.9, 0.85)),
    "plaster": pbr("M_TAN_ShrinePlaster", "clay_plaster", tint=(1.0, 0.92, 0.82)),
    "laterite": pbr("M_TAN_ShrineRed", "red_plaster_weathered", tint=(0.95, 0.6, 0.5)),
    "dark": mat_flat("M_TAN_Shadow", (0.04, 0.03, 0.025), 1.0),
    "cane": mat_flat("M_TAN_Cane", (0.55, 0.42, 0.25), 0.8),
    "net": mat_flat("M_TAN_Net", (0.72, 0.66, 0.55), 0.9),
    "palmbark": pbr("M_TAN_PalmBark", "bark_brown_02", tint=(0.75, 0.68, 0.58)),
}


# ---------------- frond / reed alpha textures (generated) ----------------
def frond_texture(name, S=1024, seed=0, col=(0.30, 0.42, 0.14)):
    """Pinnate palm frond on a transparent card: rachis along V, leaflets angled out both sides."""
    rng = np.random.default_rng(seed)
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float32) / S
    a = np.zeros((S, S), np.float32)
    rach = np.abs(xx - 0.5) < 0.006 + 0.006 * (1 - yy)
    a[rach] = 1
    for v in np.linspace(0.04, 0.97, 64):
        for s in (-1, 1):
            L = 0.46 * math.sin(math.pi * min(1, v * 1.1)) ** 0.6 + rng.uniform(-0.04, 0.02)
            ang = math.radians(rng.uniform(28, 40))
            t = np.clip((xx - 0.5) * s, 0, None)
            yl = v + t * math.tan(ang) * 0.9            # leaflet centreline rising outward
            wdt = 0.006 * (1 - t / max(L, 1e-3)) + 0.001
            m = (np.abs(yy - yl) < wdt) & (t < L) & (t > 0)
            a[m] = 1
    n = noise2d(S, S, 12, seed=seed)
    rgb = np.array(col)[None, None] * (0.7 + 0.6 * n[..., None]) * (0.85 + 0.3 * yy[..., None])
    rgb[rach] = np.array((0.42, 0.40, 0.18))
    img = np.concatenate([np.clip(rgb, 0, 1), a[..., None]], axis=2).astype(np.float32)
    return save_png(img, name)


def reed_texture(name, S=512, seed=3):
    rng = np.random.default_rng(seed)
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float32) / S
    a = np.zeros((S, S), np.float32)
    for k in range(40):
        x0 = rng.uniform(0.1, 0.9); lean = rng.uniform(-0.25, 0.25); top = rng.uniform(0.35, 0.95)
        xc = x0 + lean * (yy ** 2)
        m = (np.abs(xx - xc) < 0.004 + 0.004 * (1 - yy)) & (yy < top)
        a[m] = 1
    rgb = np.stack([0.35 + 0.2 * yy, 0.42 + 0.1 * yy, 0.16 + 0 * yy], -1)
    return save_png(np.concatenate([rgb, a[..., None]], 2).astype(np.float32), name)


M["frond"] = mat_tex("M_TAN_PalmFrond", frond_texture("T_TAN_PalmFrond_D"), 0.6)
M["reed"] = mat_tex("M_TAN_Reeds", reed_texture("T_TAN_Reeds_D"), 0.7)
for k in ("frond", "reed"):
    m = M[k]; nt = m.node_tree; t = [n for n in nt.nodes if n.type == 'TEX_IMAGE'][0]
    nt.links.new(t.outputs["Alpha"], nt.nodes["Principled BSDF"].inputs["Alpha"])
    try:
        m.surface_render_method = 'DITHERED'
    except Exception:
        pass
    m.use_backface_culling = False


def plank_floor(L, W, z, along='X', gap=0.015, pw=0.22, seed=0, mat=None):
    """Planks laid across the walkway; slightly uneven."""
    rng = np.random.default_rng(seed); parts = []
    n = int(L / pw)
    for i in range(n):
        x0 = -L / 2 + i * pw; x1 = x0 + pw - gap
        dz = rng.uniform(-0.01, 0.01); wl = rng.uniform(-0.05, 0.05)
        b = cube(x0, -W / 2 + wl, z + dz, x1, W / 2 + wl, z + 0.05 + dz, mat or M["plank"])
        b.rotation_euler = (rng.uniform(-0.01, 0.01), 0, rng.uniform(-0.02, 0.02))
        bpy.ops.object.select_all(action='DESELECT'); b.select_set(True); bpy.context.view_layer.objects.active = b
        bpy.ops.object.transform_apply(rotation=True)
        world_uv(b, 0.5); parts.append(b)
    return parts


def walkway(name, L=2.0, W=1.2, h=0.9, posts=True, seed=0):
    parts = plank_floor(L, W, h, seed=seed)
    for s in (-1, 1):   # stringers
        parts.append(pole((-L / 2, s * (W / 2 - 0.1), h - 0.06), (L / 2, s * (W / 2 - 0.1), h - 0.06), 0.06, M["pole"], seed=seed + s))
    if posts:
        for x in (-L / 2 + 0.1, L / 2 - 0.1):
            for s in (-1, 1):
                parts.append(pole((x, s * (W / 2 - 0.05), -1.2), (x, s * (W / 2 - 0.05), h + 0.05), 0.07, M["pole"], seed=int(x * 10) + s))
    o = join(parts, name); return finish(o, name, "Tano", pivot="none")


def ladder(name, h=2.0, w=0.5):
    parts = [pole((0, s * w / 2, 0), (-0.35, s * w / 2, h), 0.04, M["pole"], seed=s + 2) for s in (-1, 1)]
    for k in range(1, int(h / 0.32) + 1):
        t = k * 0.32 / h
        parts.append(pole((-0.35 * t, -w / 2, h * t), (-0.35 * t, w / 2, h * t), 0.025, M["pole"], seed=k))
    return finish(join(parts, name), name, "Tano")


def gable(W, D, z0, pitch=48, over=0.6, seed=0, mat=None):
    """Simple thatch gable roof (ridge along Y) for timber houses, with a ragged eave."""
    import build_village_v2_roof as R
    return R.gable(W, D, z0, pitch, over, seed, mat or M["thatch"], M["pole"], gable_mat=M["plank"])


def stilt_house(name, W=4.0, D=3.4, stilt=1.6, seed=0):
    parts = []
    fz = stilt
    for x in np.linspace(-W / 2 - 0.4, W / 2 + 0.9, 4):
        for y in np.linspace(-D / 2, D / 2, 3):
            parts.append(pole((x, y, -1.5), (x, y, fz + 0.05), 0.09, M["pole"], seed=int(x * 7 + y * 3)))
    deck = plank_floor(W + 1.6, D + 0.2, fz, seed=seed)
    for b in deck:
        b.location.x += 0.25
    parts += deck
    # plank walls: vertical boards with a door at front (+X) and windows
    H = 2.2; T = 0.06
    def board_wall(x0, y0, x1, y1, cut=None):
        L = math.hypot(x1 - x0, y1 - y0); n = int(L / 0.24)
        res = []
        for i in range(n):
            t0 = i / n; t1 = (i + 1) / n - 0.01
            xa, ya = x0 + (x1 - x0) * t0, y0 + (y1 - y0) * t0; xb, yb = x0 + (x1 - x0) * t1, y0 + (y1 - y0) * t1
            zlo, zhi = fz + 0.05, fz + H + (0.06 * ((i * 7) % 3))
            mid = (t0 + t1) / 2 * L
            if cut and cut[0] < mid < cut[1]:
                if cut[2] > 0.05:
                    res.append(cube(min(xa, xb) - T * (y1 != y0) / 2, min(ya, yb) - T * (x1 != x0) / 2, zlo, max(xa, xb) + T * (y1 != y0) / 2, max(ya, yb) + T * (x1 != x0) / 2, zlo + cut[2], M["plank"]))
                if zlo + cut[3] < zhi:
                    res.append(cube(min(xa, xb) - T * (y1 != y0) / 2, min(ya, yb) - T * (x1 != x0) / 2, zlo + cut[3], max(xa, xb) + T * (y1 != y0) / 2, max(ya, yb) + T * (x1 != x0) / 2, zhi, M["plank"]))
                continue
            res.append(cube(min(xa, xb) - T * (y1 != y0) / 2, min(ya, yb) - T * (x1 != x0) / 2, zlo, max(xa, xb) + T * (y1 != y0) / 2, max(ya, yb) + T * (x1 != x0) / 2, zhi, M["plank"]))
        for r in res:
            world_uv(r, 0.5)
        return res
    parts += board_wall(W / 2, -D / 2, W / 2, D / 2, cut=(D / 2 - 0.45, D / 2 + 0.45, 0.0, 1.85))       # front with door
    parts += board_wall(-W / 2, -D / 2, -W / 2, D / 2)
    parts += board_wall(-W / 2, -D / 2, W / 2, -D / 2, cut=(W / 2 - 0.4, W / 2 + 0.4, 1.0, 1.5))       # window
    parts += board_wall(-W / 2, D / 2, W / 2, D / 2, cut=(W / 2 - 0.4, W / 2 + 0.4, 1.0, 1.5))
    parts.append(cube(W / 2 - 0.1, -0.42, fz + 0.05, W / 2 - 0.06, 0.42, fz + 1.9, M["dark"]))
    for c in ((W / 2, -D / 2), (W / 2, D / 2), (-W / 2, -D / 2), (-W / 2, D / 2)):   # corner posts
        parts.append(pole((c[0], c[1], fz), (c[0], c[1], fz + H + 0.1), 0.07, M["pole"]))
    # veranda rail
    for y in np.linspace(-D / 2, D / 2, 5):
        parts.append(pole((W / 2 + 1.1, y, fz), (W / 2 + 1.1, y, fz + 0.9), 0.035, M["pole"], seed=int(y * 5)))
    parts.append(pole((W / 2 + 1.1, -D / 2, fz + 0.9), (W / 2 + 1.1, D / 2, fz + 0.9), 0.035, M["pole"]))
    parts += gable(W, D, fz + H, seed=seed)
    o = join(parts, name); return finish(o, name, "Tano", pivot="none")


def canoe(name, L=5.0, B=0.75, Hh=0.45):
    """Dugout canoe: lofted hull sections, hollowed, with flat thwart planks."""
    bm = bmesh.new(); n = 24; m = 12
    rings_o, rings_i = [], []
    for i in range(n + 1):
        t = i / n; x = (t - 0.5) * L
        w = B / 2 * math.sin(math.pi * t) ** 0.55; d = Hh * (0.55 + 0.45 * math.sin(math.pi * t) ** 0.5)
        sheer = 0.12 * (2 * t - 1) ** 4
        ro, ri = [], []
        for j in range(m + 1):
            a = math.pi * j / m
            ro.append(bm.verts.new((x, -math.cos(a) * w, Hh + sheer - math.sin(a) * d)))
            ri.append(bm.verts.new((x, -math.cos(a) * max(w - 0.05, 0.005), Hh + sheer - math.sin(a) * max(d - 0.05, 0.01))))
        rings_o.append(ro); rings_i.append(ri)
    for i in range(n):
        for j in range(m):
            bm.faces.new((rings_o[i][j], rings_o[i + 1][j], rings_o[i + 1][j + 1], rings_o[i][j + 1]))
            bm.faces.new((rings_i[i][j], rings_i[i][j + 1], rings_i[i + 1][j + 1], rings_i[i + 1][j]))
        for j in (0, m):
            bm.faces.new((rings_o[i][j], rings_i[i][j], rings_i[i + 1][j], rings_o[i + 1][j]))
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.004)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    o = new_obj_from_bm("hull", bm, M["plank2"]); world_uv(o, 0.6); shade_smooth(o, 50)
    parts = [o]
    for x in (-1.2, 0.0, 1.2):
        parts.append(cube(x - 0.12, -B / 2 + 0.06, Hh - 0.12, x + 0.12, B / 2 - 0.06, Hh - 0.08, M["plank"]))
    return finish(join(parts, name), name, "Tano")


def fish_trap(name, L=1.1, R=0.32):
    parts = []
    for k in range(14):    # longitudinal canes
        a = 2 * math.pi * k / 14
        pts = [(x, math.cos(a) * R * (0.25 + 0.75 * math.sin(math.pi * min(1, (x / L) * 1.15 + 0.05)) ** 0.7),
                R + math.sin(a) * R * (0.25 + 0.75 * math.sin(math.pi * min(1, (x / L) * 1.15 + 0.05)) ** 0.7)) for x in np.linspace(0, L, 10)]
        parts.append(tube_along("cane", pts, [0.008] * 10, 5, M["cane"]))
    for x in np.linspace(0.05, L * 0.95, 9):   # hoops
        r = R * (0.25 + 0.75 * math.sin(math.pi * min(1, (x / L) * 1.15 + 0.05)) ** 0.7)
        parts.append(tube_along("hoop", [(x, math.cos(a) * r, R + math.sin(a) * r) for a in np.linspace(0, 2 * math.pi, 20)], [0.009] * 20, 5, M["cane"]))
    return finish(join(parts, name), name, "Tano")


def net_rack(name, L=3.0, h=1.9):
    parts = []
    for x in (-L / 2, L / 2):
        for s in (-1, 1):
            parts.append(pole((x, s * 0.5, 0), (x, -s * 0.15, h + 0.2), 0.04, M["pole"], seed=int(x) + s))
    parts.append(pole((-L / 2 - 0.2, 0, h), (L / 2 + 0.2, 0, h), 0.04, M["pole"]))
    # draped net: a sagging grid of thin cords
    for k, y0 in enumerate((-0.08, 0.08)):
        for x in np.linspace(-L / 2 + 0.2, L / 2 - 0.2, 14):
            parts.append(tube_along("c", [(x, y0, h), (x + 0.02, y0 * 4, h - 0.7), (x, y0 * 5, h - 1.3)], [0.006] * 3, 4, M["net"]))
        for z in np.linspace(h - 1.25, h - 0.1, 8):
            f = (h - z) / 1.3
            parts.append(tube_along("r", [(x, y0 * (1 + 4 * f), z - 0.05 * math.sin(math.pi * (x + L / 2) / L)) for x in np.linspace(-L / 2 + 0.2, L / 2 - 0.2, 10)], [0.006] * 10, 4, M["net"]))
    return finish(join(parts, name), name, "Tano")


def river_stone(name, r=0.6, seed=0, flat=0.55):
    bm = bmesh.new(); bmesh.ops.create_icosphere(bm, subdivisions=3, radius=r)
    off = Vector((seed * 2.3, seed * 1.1, 0.7 * seed))
    for v in bm.verts:
        v.co.z *= flat
        v.co += v.co.normalized() * r * 0.18 * noise.noise(v.co * (1.6 / r) + off)
        if v.co.z < -r * 0.25:
            v.co.z = -r * 0.25 + (v.co.z + r * 0.25) * 0.3
    o = new_obj_from_bm(name, bm, M["stone"]); world_uv(o, 0.5); shade_smooth(o, 70)
    return finish(o, name, "Tano")


def stone_plinth(name, s=1.2, h=0.7):
    parts = []
    for i in range(3):
        for j in range(3):
            for k in range(2):
                st = river_stone("tmp", 0.28, seed=i * 9 + j * 3 + k, flat=0.7); envlib.ASSETS.pop()
                st.location = (-s / 2 + 0.2 + i * (s - 0.4) / 2, -s / 2 + 0.2 + j * (s - 0.4) / 2, 0.15 + k * 0.32)
                parts.append(st)
    core = cube(-s / 2 + 0.05, -s / 2 + 0.05, 0, s / 2 - 0.05, s / 2 - 0.05, h - 0.02, M["mudwall"]); world_uv(core, 0.5); parts.append(core)
    return finish(join(parts, name), name, "Tano")


def palm(name, h=11.0, lean=1.4, seed=0, n_fronds=16):
    rng = np.random.default_rng(seed)
    pts = []; rad = []
    for t in np.linspace(0, 1, 14):
        pts.append((lean * t ** 1.6 + rng.normal(0, 0.03), 0.2 * math.sin(3 * t + seed), h * t)); rad.append(float(0.24 * (1 - 0.35 * t) + 0.08 * (t < 0.06)))
    trunk = tube_along("trunk", pts, rad, 12, M["palmbark"])
    me = trunk.data; me.uv_layers.new(name="UVMap"); uvl = me.uv_layers.active.data
    for p in me.polygons:
        for li in p.loop_indices:
            vi = me.loops[li].vertex_index; co = me.vertices[vi].co
            uvl[li].uv = ((vi % 12) / 12, co.z * 0.6)
    parts = [trunk]
    top = Vector(pts[-1])
    for k in range(n_fronds):   # each frond: bent strip of 6 segments, card width 1.6 m
        az = 2 * math.pi * k / n_fronds + rng.uniform(-0.15, 0.15)
        up = rng.uniform(-0.2, 0.75); L = rng.uniform(3.6, 4.8)
        d = Vector((math.cos(az), math.sin(az), 0)); side = Vector((-math.sin(az), math.cos(az), 0))
        bm = bmesh.new(); rows = []
        for i in range(7):
            t = i / 6
            c = top + d * (L * t) + Vector((0, 0, L * (up * t - 0.55 * t * t)))
            wdt = 0.85 * math.sin(math.pi * min(1, t * 1.05 + 0.08)) + 0.08
            droop = Vector((0, 0, -0.25 * wdt))
            rows.append((bm.verts.new(c - side * wdt + droop), bm.verts.new(c), bm.verts.new(c + side * wdt + droop)))
        for i in range(6):
            bm.faces.new((rows[i][0], rows[i + 1][0], rows[i + 1][1], rows[i][1]))
            bm.faces.new((rows[i][1], rows[i + 1][1], rows[i + 1][2], rows[i][2]))
        f = new_obj_from_bm("frond", bm, M["frond"])
        me = f.data; me.uv_layers.new(name="UVMap"); uv = me.uv_layers.active.data
        for p in me.polygons:
            for li in p.loop_indices:
                vi = me.loops[li].vertex_index
                uv[li].uv = ((vi % 3) / 2, (vi // 3) / 6)
        shade_smooth(f, 80); parts.append(f)
    for k in range(6):   # coconut cluster
        b = river_stone("nut", 0.13, seed=k, flat=1.0); envlib.ASSETS.pop()
        b.data.materials[0] = M["palmbark"]
        b.location = top + Vector((0.22 * math.cos(k), 0.22 * math.sin(k), -0.3)); parts.append(b)
    return finish(join(parts, name), name, "Tano")


def reeds(name, r=1.2, n=10, seed=0):
    rng = np.random.default_rng(seed); parts = []
    for k in range(n):
        a = rng.uniform(0, math.pi); x, y = rng.normal(0, r * 0.4, 2); h = rng.uniform(1.4, 2.2)
        c = cube(-0.6, -0.001, 0, 0.6, 0.001, h, M["reed"])
        bpy.ops.object.select_all(action='DESELECT'); c.select_set(True); bpy.context.view_layer.objects.active = c
        me = c.data; me.uv_layers.new(name="UVMap"); uv = me.uv_layers.active.data
        for p in me.polygons:
            for li in p.loop_indices:
                co = me.vertices[me.loops[li].vertex_index].co
                uv[li].uv = (co.x / 1.2 + 0.5, co.z / h)
        c.rotation_euler = (0, 0, a); c.location = (x, y, 0); parts.append(c)
    return finish(join(parts, name), name, "Tano")


def shrine(name):
    """Tano's island shrine: stone-and-mud round-cornered house, red base, two-tier thatch, on an island of river stones."""
    parts = []
    for k in range(34):   # island ring of boulders
        a = 2 * math.pi * k / 34; rr = 4.6 + 0.4 * math.sin(3 * a)
        st = river_stone("tmp", 0.55 + 0.2 * ((k * 7) % 3) / 2, seed=k + 30, flat=0.6); envlib.ASSETS.pop()
        st.location = (rr * math.cos(a), rr * math.sin(a), 0.1); parts.append(st)
    bm = bmesh.new(); n = 20; vs = []
    for i in range(n + 1):
        row = []
        for j in range(n + 1):
            x = -5 + 10 * i / n; y = -5 + 10 * j / n; r = math.hypot(x, y) / 4.9
            z = 0.55 * max(0.0, 1 - r ** 4) + 0.04 * noise.noise(Vector((x * 0.6, y * 0.6, 1.3))) - 0.3 * (r > 1)
            row.append(bm.verts.new((x, y, z)))
        vs.append(row)
    for i in range(n):
        for j in range(n):
            bm.faces.new((vs[i][j], vs[i + 1][j], vs[i + 1][j + 1], vs[i][j + 1]))
    isl = new_obj_from_bm("isl", bm, pbr("M_TAN_IslandMud", "brown_mud_leaves_01")); world_uv(isl, 0.33); shade_smooth(isl, 80); parts.append(isl)
    for i, x in enumerate((5.0, 5.7, 6.4)):   # front steps + stepping stones
        st = river_stone("tmp", 0.5, seed=90 + i, flat=0.35); envlib.ASSETS.pop(); st.location = (x + 0.2 * i, 0.1 * i, 0.0); parts.append(st)
    W = D = 3.6; z0 = 0.5; H = 2.7
    import build_village_v2_roof as R
    walls = R.mud_walls(W, D, H, z0, M["mudwall"], M["laterite"], base_h=0.9, seed=5)
    parts.append(walls)
    parts.append(cube(W / 2 - 0.34, -0.45, z0, W / 2 - 0.30, 0.45, z0 + 1.9, M["dark"]))
    for sym, y in (("adinkrahene", -1.15), ("dwennimmen", 1.15)):
        pnl = cube(W / 2, y - 0.45, z0 + 1.15, W / 2 + 0.03, y + 0.45, z0 + 2.05, M["plaster"]); world_uv(pnl, 0.5); parts.append(pnl)
        r = R.relief(adinkra, sym, 0.75, M["plaster"]); r.location = (W / 2 + 0.03, y, z0 + 1.6); parts.append(r)
    parts += R.gable(W + 0.4, D + 0.4, z0 + H, 46, 0.7, 3, M["thatch"], M["pole"], ridge_poles=True, gable_mat=M["plaster"])
    for k, (x, y) in enumerate(((W / 2 + 0.5, -1.0), (W / 2 + 0.6, -1.4), (W / 2 + 0.5, 1.2))):   # offering pots
        pot = lathe("pot", [(0.0, 0), (0.16, 0.02), (0.24, 0.18), (0.22, 0.34), (0.12, 0.42), (0.14, 0.48)], 16, M["laterite"]); pot.location = (x, y, z0 - 0.05); parts.append(pot)
    o = join(parts, name); return finish(o, name, "Tano")


# shared roof + wall builders (kept in a tiny module so village and Tano kits match)
import importlib, types
R = types.ModuleType("build_village_v2_roof")
exec(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "roofkit.py")).read(), R.__dict__)
sys.modules["build_village_v2_roof"] = R

WK = walkway("SM_TAN_Plank_Walkway_2m"); WK4 = walkway("SM_TAN_Plank_Walkway_4m", L=4.0, seed=3)
LD = ladder("SM_TAN_Ladder_2m")
SH1 = stilt_house("SM_TAN_StiltHouse_A", seed=1); SH2 = stilt_house("SM_TAN_StiltHouse_B", W=3.4, D=3.0, stilt=1.9, seed=2)
CN = canoe("SM_TAN_Canoe_Dugout")
FT = fish_trap("SM_TAN_FishTrap_Woven")
NR = net_rack("SM_TAN_NetRack")
RS = [river_stone(f"SM_TAN_RiverStone_{i:02d}", r, seed=i) for i, r in enumerate((0.4, 0.7, 1.1), 1)]
PL = stone_plinth("SM_TAN_RiverStone_Plinth_01")
PA = palm("SM_TAN_CoconutPalm_A", seed=1); PB = palm("SM_TAN_CoconutPalm_B", h=8.5, lean=2.2, seed=2, n_fronds=14)
RD = reeds("SM_TAN_Reeds_Clump")
SR = shrine("SM_TAN_IslandShrine")

if "preview" not in ARGS:
    print("EXPORTED", len(export_all()))

if "norender" in ARGS:
    print("DONE"); bpy.ops.wm.quit_blender()
for o, _ in envlib.ASSETS:
    o.hide_render = True
def place(src, loc, rotz=0, s=1.0):
    c = src.copy(); c.data = src.data; link(c); c.hide_render = False
    c.location = loc; c.rotation_euler = (0, 0, math.radians(rotz)); c.scale = (s, s, s); return c
place(SH1, (0, 0, 0), 0); place(SH2, (-4, 9, 0), -30); place(SR, (16, 14, -0.2), 200)
for k in range(5):
    place(WK, (4.5 + 2 * k, 0.5, -0.65))
place(WK4, (14.5, 2.5, -0.65), 90); place(LD, (3.8, -2.2, -0.9), 180); place(CN, (6, -3.5, -0.2), 12); place(CN, (-2, 5, -0.2), 70)
place(FT, (7.5, 2.0, -0.3), 30); place(FT, (8.4, 2.3, -0.3), 60); place(NR, (12, -1.5, 0.3), 0)
for k, (x, y) in enumerate(((-6, -4), (-8, 3), (20, 2), (24, 9), (10, 18), (-2, 16))):
    place(PA if k % 2 else PB, (x, y, -0.5), k * 60)
for k, (x, y) in enumerate(((2, -5), (9, -5), (13, 5), (-3, -3), (18, 7))):
    place(RD, (x, y, -0.4), k * 50)
# water plane
bpy.ops.mesh.primitive_plane_add(size=200); w = bpy.context.active_object; w.location.z = -0.25
wm = mat_flat("M_PrevWater", (0.20, 0.30, 0.26), 0.05); wm.node_tree.nodes["Principled BSDF"].inputs["Transmission Weight"].default_value = 0.0
w.data.materials.append(wm)
preview_scene(sun_rot=(45, 0, -120), sun_col=(1.0, 0.95, 0.85), sun_e=1.6, sky_e=0.9, hdri="kloofendal_overcast_puresky", hdri_rot=30)
R_ = os.path.join(ROOT, "renders")
camera_shot(os.path.join(R_, "env_tano_village.jpg"), (14, -11, 4.0), (2, 2, 1.8), lens=26)
camera_shot(os.path.join(R_, "env_tano_shrine.jpg"), (10.5, 6.5, 2.4), (16, 14, 2.2), lens=30)
print("DONE")
