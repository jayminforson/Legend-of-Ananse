# Prologue + Act I environment kit (Asante traditional architecture), props and hero pieces.
# Follows Jaymin's Environment Build Spec: metres, Z up, front faces +X, pivots bottom corner (kit) / bottom centre (props).
# Usage: Blender -b -P build_env.py
import bpy, bmesh, math, os, sys
import numpy as np
from mathutils import Vector, Matrix
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from alib import *
from people import stripe_cloth, adinkra_cloth
import adinkra

clear_scene()
S = 1024
rng = np.random.default_rng(7)
yy, xx = np.mgrid[0:S, 0:S].astype(np.float32) / S

# ---------------- shared materials (procedural base colour, 512 px per metre at cube_size 2) ----------------
def tex_plaster():
    n = noise2d(S, S, 6, seed=1); n2 = noise2d(S, S, 40, seed=2)
    img = np.array([0.70, 0.55, 0.40])[None, None] * (0.85 + 0.2 * n[..., None] + 0.08 * n2[..., None])
    crack = np.abs(noise2d(S, S, 10, seed=3) - 0.5) < 0.006
    img[crack] *= 0.55
    return save_png(np.clip(img, 0, 1).astype(np.float32), "T_SHR_MudPlaster_D")

def tex_laterite():
    n = noise2d(S, S, 8, seed=4); n2 = noise2d(S, S, 60, seed=5)
    img = np.array([0.55, 0.24, 0.13])[None, None] * (0.8 + 0.3 * n[..., None] + 0.12 * n2[..., None])
    grit = (n2 > 0.72)[..., None]
    img = np.where(grit, img * 1.25, img)
    return save_png(np.clip(img, 0, 1).astype(np.float32), "T_SHR_Laterite_D")

def tex_thatch():
    n = noise2d(S, S, 4, seed=6)
    strands = np.sin(xx * 900 + 30 * noise2d(S, S, 12, seed=7)) * 0.5 + 0.5
    rows = ((yy * 8) % 1.0)
    img = np.array([0.62, 0.50, 0.30])[None, None] * (0.7 + 0.35 * strands[..., None] * (0.6 + 0.4 * n[..., None]))
    img *= (0.75 + 0.25 * rows)[..., None]          # overlapping courses darken at the top of each row
    return save_png(np.clip(img, 0, 1).astype(np.float32), "T_SHR_Thatch_D")

def tex_wood():
    n = noise2d(S, S, 5, seed=8)
    grain = np.sin(yy * 220 + 14 * n) * 0.5 + 0.5
    img = np.array([0.24, 0.14, 0.08])[None, None] * (0.75 + 0.4 * grain[..., None])
    return save_png(np.clip(img, 0, 1).astype(np.float32), "T_SHR_DarkWood_D")

def tex_earth_floor():
    n = noise2d(S, S, 5, seed=9); n2 = noise2d(S, S, 50, seed=10)
    img = np.array([0.52, 0.36, 0.24])[None, None] * (0.82 + 0.25 * n[..., None] + 0.1 * n2[..., None])
    return save_png(np.clip(img, 0, 1).astype(np.float32), "T_SHR_BeatenEarth_D")

M = {
    "plaster": mat_tex("M_SHR_MudPlaster", tex_plaster(), 0.9),
    "laterite": mat_tex("M_SHR_Laterite", tex_laterite(), 0.95),
    "thatch": mat_tex("M_SHR_Thatch", tex_thatch(), 0.95),
    "wood": mat_tex("M_SHR_DarkWood", tex_wood(), 0.7),
    "earth": mat_tex("M_SHR_BeatenEarth", tex_earth_floor(), 0.95),
    "bamboo": mat_flat("M_SHR_Bamboo", (0.62, 0.55, 0.30), 0.6),
    "clay": mat_flat("M_SHR_Clay", (0.50, 0.27, 0.15), 0.85),
    "claydark": mat_flat("M_SHR_ClayDark", (0.20, 0.12, 0.08), 0.8),
    "raffia": mat_flat("M_SHR_Raffia", (0.70, 0.58, 0.36), 0.95),
    "stone": mat_flat("M_SHR_Stone", (0.35, 0.32, 0.30), 0.9),
    "silk": mat_flat("M_SHR_SilkThread", (1.0, 0.85, 0.45), 0.3, emit=(1.0, 0.8, 0.4), emit_strength=3.0),
    "hide": mat_flat("M_SHR_DrumHide", (0.80, 0.70, 0.55), 0.7),
    "palmbark": mat_flat("M_TAN_PalmBark", (0.33, 0.27, 0.20), 0.9),
    "frond": mat_flat("M_TAN_PalmFrond", (0.28, 0.40, 0.14), 0.7),
}
# funeral cloth: kobene red stamped in black with Owuo Atwedee (the ladder of death) and Adinkrahene
M["funeral"] = adinkra_cloth("SHR_FuneralCloth", (0.48, 0.08, 0.05), (0.05, 0.03, 0.03), ["owuo_atwedee", "adinkrahene"], cells=3, seed=21)

ASSETS = []          # (object, region folder)


def finish(o, name, region="SHR", pivot="corner"):
    o.name = name; o.data.name = name
    bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
    for m in list(o.modifiers):
        bpy.ops.object.modifier_apply(modifier=m.name)
    if not o.data.uv_layers:
        box_uv(o, 2.0)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    if pivot == "centre":
        P = np.array([v.co[:] for v in o.data.vertices])
        off = Vector(((P[:, 0].max() + P[:, 0].min()) / 2, (P[:, 1].max() + P[:, 1].min()) / 2, P[:, 2].min()))
        o.data.transform(Matrix.Translation(-off))
    ASSETS.append((o, region))
    return o


def box(x0, y0, z0, x1, y1, z1, mat):
    bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co = Vector((x0 + (v.co.x + 0.5) * (x1 - x0), y0 + (v.co.y + 0.5) * (y1 - y0), z0 + (v.co.z + 0.5) * (z1 - z0)))
    return new_obj_from_bm("box", bm, mat)


def spiral_relief(cx, cy, cz, r, turns=2.2, axis='X', mat=None, depth=0.03, ccw=1):
    pts = []
    for t in np.linspace(0.05, 1, 40):
        a = ccw * t * turns * 2 * math.pi; rr = r * t
        if axis == 'X':
            pts.append((cx + depth, cy + rr * math.cos(a), cz + rr * math.sin(a)))
    return tube_along("spiral", pts, [0.018] * len(pts), 6, mat)


# raised plaster Adinkra relief: a height field from the stamp mask, flat areas dissolved to keep the triangle count low
def adinkra_relief(symbol, size=0.8, depth=0.035, res=96, mat=None):
    m = adinkra.SYMBOLS[symbol](res)
    k = np.ones((3, 3)) / 9.0
    pad = np.pad(m, 1); m = sum(pad[i:i + res, j:j + res] * k[i, j] for i in range(3) for j in range(3))   # soften edges
    bm = bmesh.new()
    vs = [[bm.verts.new((depth * m[r, c], (c / (res - 1) - 0.5) * size, (0.5 - r / (res - 1)) * size)) for c in range(res)] for r in range(res)]
    for r in range(res - 1):
        for c in range(res - 1):
            bm.faces.new((vs[r][c], vs[r + 1][c], vs[r + 1][c + 1], vs[r][c + 1]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    for f in bm.faces:
        if f.normal.x < 0:
            f.normal_flip()
    o = new_obj_from_bm(f"relief_{symbol}", bm, mat or M["plaster"])
    d = o.modifiers.new("d", 'DECIMATE'); d.decimate_type = 'DISSOLVE'; d.angle_limit = math.radians(3)
    apply_mods(o)
    return o

RELIEFS = ["fihankra", "dwennimmen", "adinkrahene", "sankofa"]

# ---------------- modular architecture kit ----------------
H, T = 3.0, 0.3

def wall(width, variant):
    parts = []
    if variant == "Plain":
        parts.append(box(0, 0, 0, T, width, H, M["plaster"]))
    else:
        parts.append(box(0, 0, 0, T, width, 0.75, M["laterite"]))
        parts.append(box(0, 0, 0.75, T, width, H, M["plaster"]))
        parts.append(box(T - 0.01, 0, 0.72, T + 0.03, width, 0.78, M["laterite"]))  # raised band at the red base
    if variant == "Relief":
        n = max(1, int(width // 1))
        for i in range(n):
            cy = (i + 0.5) * width / n
            r = adinkra_relief(RELIEFS[(i + width) % len(RELIEFS)], 0.75)
            r.location = (T, cy, 1.85); apply_mods(r)
            bpy.ops.object.transform_apply(location=True)
            parts.append(r)
            parts.append(tube_along("bar", [(T + 0.03, cy - 0.45, 1.35), (T + 0.03, cy + 0.45, 1.35)], [0.022, 0.022], 6, M["plaster"]))
    o = join(parts, "w")
    return finish(o, f"SM_SHR_Wall_{width}m_{variant}")

for w in (1, 2, 4):
    wall(w, "Plain"); wall(w, "RedBase")
for w in (2, 4):
    wall(w, "Relief")

# cracked/collapsed wall: jagged top, exposed wattle frame
def collapsed(width):
    bm = bmesh.new()
    cols = int(width * 4)
    tops = [H * (0.35 + 0.5 * abs(math.sin(i * 1.7))) * (0.6 + 0.4 * rng.random()) for i in range(cols + 1)]
    for i in range(cols):
        y0, y1 = i * width / cols, (i + 1) * width / cols
        z = min(tops[i], tops[i + 1])
        bm2 = None
    o = join([box(0, i * width / cols, 0, T, (i + 1) * width / cols, max(0.6, min(tops[i], tops[i + 1])), M["plaster"]) for i in range(cols)] +
             [box(-0.005, 0, 0, T + 0.005, width, 0.75, M["laterite"])], "c")
    sticks = [tube_along("stick", [(T / 2, y, 0.3), (T / 2, y, H * 0.95)], [0.03, 0.025], 6, M["bamboo"]) for y in np.linspace(0.2, width - 0.2, int(width * 3))]
    sticks += [tube_along("lath", [(T / 2, 0.05, z), (T / 2, width - 0.05, z)], [0.02, 0.02], 6, M["bamboo"]) for z in (1.6, 2.1, 2.6)]
    o = join([o] + sticks, "c")
    return finish(o, f"SM_SHR_Wall_{width}m_Collapsed")

collapsed(2); collapsed(4)

def doorway():
    parts = [box(0, 0, 0, T, 0.4, H, M["plaster"]), box(0, 1.6, 0, T, 2.0, H, M["plaster"]), box(0, 0.4, 2.4, T, 1.6, H, M["plaster"]),
             box(-0.005, 0, 0, T + 0.005, 0.4, 0.75, M["laterite"]), box(-0.005, 1.6, 0, T + 0.005, 2.0, 0.75, M["laterite"])]
    o = join(parts, "d")
    finish(o, "SM_SHR_Doorway_2m")
    frame = join([box(T, 0.32, 0, T + 0.08, 0.42, 2.5, M["wood"]), box(T, 1.58, 0, T + 0.08, 1.68, 2.5, M["wood"]),
                  box(T, 0.32, 2.4, T + 0.08, 1.68, 2.52, M["wood"])] +
                 [box(T + 0.08, 0.34, z, T + 0.1, 0.40, z + 0.06, M["wood"]) for z in np.arange(0.2, 2.3, 0.25)] +
                 [box(T + 0.08, 1.60, z, T + 0.1, 1.66, z + 0.06, M["wood"]) for z in np.arange(0.2, 2.3, 0.25)], "f")
    finish(frame, "SM_SHR_DoorFrame_Carved")

doorway()

for L in (1, 2, 4):
    o = join([box(0, 0, 0, 1.0, L, 0.6, M["laterite"]), box(0.98, 0, 0.0, 1.02, L, 0.6, M["laterite"])], "p")
    finish(o, f"SM_SHR_Plinth_{L}m")
finish(join([box(0, 0, 0, 0.35, 2, 0.3, M["laterite"]), box(0.35, 0, 0, 0.7, 2, 0.15, M["laterite"])], "s"), "SM_SHR_Plinth_Step")
fl = box(0, 0, -0.05, 4, 4, 0.0, M["earth"]); finish(fl, "SM_SHR_Floor_BeatenEarth_4x4")

def bamboo(length=3.0, r=0.06):
    parts = [tube_along("b", [(0, 0, 0), (0, 0, length)], [r, r * 0.92], 10, M["bamboo"])]
    for z in np.arange(0.4, length, 0.45):
        parts.append(lathe("node", [(r * 1.0, z - 0.012), (r * 1.12, z), (r * 1.0, z + 0.012)], 10, M["bamboo"], False, False))
    return join(parts, "bamboo")
finish(bamboo(3.0), "SM_SHR_BambooPole_3m", pivot="centre")

# thatch roof: steep (~50 deg), 1 m overhang, gable section 4 m long over a 4 m deep room, plus a hip roof for a 4x4 room
PITCH = math.radians(50)

def roof_slab(pts, thick=0.25):
    bm = bmesh.new()
    vs = [bm.verts.new(p) for p in pts]
    bm.faces.new(vs)
    o = new_obj_from_bm("slab", bm, M["thatch"])
    s = o.modifiers.new("t", 'SOLIDIFY'); s.thickness = thick; s.offset = 1
    apply_mods(o)
    return o

def gable_roof(length=4.0, span=4.0, over=1.0):
    half = span / 2 + over
    rise = half * math.tan(PITCH)
    eave = H - over * math.tan(PITCH)
    a = roof_slab([(-over, -0.3, eave), (span / 2, -0.3, eave + rise), (span / 2, length + 0.3, eave + rise), (-over, length + 0.3, eave)])
    b = roof_slab([(span / 2, -0.3, eave + rise), (span + over, -0.3, eave), (span + over, length + 0.3, eave), (span / 2, length + 0.3, eave + rise)])
    ridge = tube_along("ridge", [(span / 2, -0.35, eave + rise + 0.18), (span / 2, length + 0.35, eave + rise + 0.18)], [0.16, 0.16], 8, M["thatch"])
    posts = [tube_along("post", [(x, y, 0), (x, y, eave)], [0.06, 0.06], 8, M["bamboo"]) for x in (-over + 0.2, span + over - 0.2) for y in (0.1, length - 0.1)]
    o = join([a, b, ridge] + posts, "roof")
    box_uv(o, 2.0)
    return finish(o, f"SM_SHR_ThatchRoof_Gable_{int(length)}m")

def hip_roof(span=4.0, over=1.0):
    half = span / 2 + over
    rise = half * math.tan(PITCH)
    eave = H - over * math.tan(PITCH)
    c = (span / 2, span / 2, eave + rise)
    corners = [(-over, -over, eave), (span + over, -over, eave), (span + over, span + over, eave), (-over, span + over, eave)]
    faces = [roof_slab([corners[i], corners[(i + 1) % 4], c]) for i in range(4)]
    o = join(faces, "hip"); box_uv(o, 2.0)
    return finish(o, "SM_SHR_ThatchRoof_Hip_4x4")

gable_roof(4.0); gable_roof(2.0); hip_roof()

# relief panels (generic spirals and a snake wave; any specific Adinkra symbol waits for the cultural reviewer)
def relief_panel(w, kind):
    parts = [box(0, 0, 0, 0.04, w, 1.0, M["plaster"])]
    if kind == "Spiral":
        for i in range(int(w)):
            parts.append(spiral_relief(0.04, i + 0.5, 0.5, 0.36, mat=M["plaster"], depth=0.0, ccw=1 if i % 2 else -1))
    else:
        pts = [(0.05, y, 0.5 + 0.22 * math.sin(y * 2 * math.pi / 0.9)) for y in np.linspace(0.1, w - 0.1, 60)]
        parts.append(tube_along("snake", pts, [0.035 - 0.02 * (i / 60) for i in range(60)], 8, M["plaster"]))
        parts.append(lathe("head", [(0.0, -0.06), (0.05, -0.03), (0.055, 0.0), (0.0, 0.07)], 8, M["plaster"]))
        parts[-1].location = (0.05, 0.1, 0.5); parts[-1].rotation_euler = (math.radians(90), 0, 0)
    return finish(join(parts, "rp"), f"SM_SHR_ReliefPanel_{w}x1_{kind}")

relief_panel(1, "Spiral"); relief_panel(2, "Spiral"); relief_panel(2, "Snake")
for sym in RELIEFS:
    r = adinkra_relief(sym, 0.82)
    r.location = (0.04, 0.5, 0.5)
    panel = join([box(0, 0, 0, 0.04, 1.0, 1.0, M["plaster"]), r], "ap")
    finish(panel, f"SM_SHR_ReliefPanel_1x1_{''.join(w.capitalize() for w in sym.split('_'))}")

# silk anchor: carved hook post with a gold-thread wrap (spot-able anchor point)
def silk_anchor():
    post = tube_along("post", [(0, 0, 0), (0, 0, 1.6)] + [(0.12 - 0.12 * math.cos(a), 0, 1.6 + 0.12 * math.sin(a)) for a in np.linspace(0.3, 3.3, 10)],
                      [0.09] * 2 + [0.07] * 10, 10, M["wood"])
    wraps = [lathe(f"w{z}", [(0.092, z - 0.015), (0.1, z), (0.092, z + 0.015)], 12, M["silk"], False, False) for z in np.arange(1.2, 1.56, 0.04)]
    return finish(join([post] + wraps, "a"), "SM_SHR_SilkAnchor_HookPost", pivot="centre")
silk_anchor()

# ---------------- village props (VIL) ----------------
def stool(variant):
    w = (0.5, 0.42, 0.6)[variant]
    seat = box(-w * 0.25, -w / 2, 0.36, w * 0.25, w / 2, 0.42, M["wood"])
    bm = bmesh.new(); bm.from_mesh(seat.data)
    for v in bm.verts:   # curved seat that rises at both ends
        if v.co.z > 0.4:
            v.co.z += 0.08 * (2 * v.co.y / w) ** 2
    bm.to_mesh(seat.data); bm.free()
    base = box(-w * 0.25, -w * 0.42, 0, w * 0.25, w * 0.42, 0.06, M["wood"])
    if variant == 0:
        sup = [lathe("col", [(0.07, 0.06), (0.05, 0.15), (0.09, 0.22), (0.05, 0.3), (0.07, 0.36)], 12, M["wood"])]
    elif variant == 1:
        sup = [tube_along(f"leg{k}", [(0, y, 0.06), (0, y * 0.5, 0.36)], [0.035, 0.03], 8, M["wood"]) for k, y in enumerate((-0.15, 0.15))] + \
              [lathe("col", [(0.06, 0.06), (0.06, 0.36)], 10, M["wood"])]
    else:
        sup = [tube_along(f"leg{k}", [(x, y, 0.06), (x * 0.6, y * 0.6, 0.36)], [0.03, 0.028], 8, M["wood"]) for k, (x, y) in enumerate(((-0.1, -0.2), (0.1, -0.2), (-0.1, 0.2), (0.1, 0.2)))]
    return finish(join([seat, base] + sup, "st"), f"SM_VIL_Stool_{'ABC'[variant]}", "VIL", "centre")
for v in range(3):
    stool(v)

POTS = [("A", 0.18, 0.15), ("B", 0.28, 0.22), ("C", 0.40, 0.30), ("D", 0.55, 0.38), ("E", 0.8, 0.45), ("F", 1.1, 0.55)]
for tag, h_, r in POTS:
    prof = [(0.0, 0.0), (r * 0.45, 0.0), (r * 0.9, h_ * 0.25), (r, h_ * 0.5), (r * 0.8, h_ * 0.78), (r * 0.45, h_ * 0.9), (r * 0.5, h_), (r * 0.42, h_ * 0.98), (r * 0.38, h_ * 0.85)]
    pot = lathe("pot", prof, 24, M["clay"], cap_bottom=True, cap_top=False, wobble=0.03, seed=len(tag))
    band = lathe("band", [(r * 1.0, h_ * 0.48), (r * 1.02, h_ * 0.5), (r * 1.0, h_ * 0.52)], 24, M["claydark"], False, False)
    finish(join([pot, band], "p"), f"SM_VIL_ClayPot_{tag}", "VIL", "centre")

mortar = lathe("mortar", [(0.0, 0.0), (0.16, 0.0), (0.12, 0.15), (0.11, 0.3), (0.2, 0.5), (0.22, 0.6), (0.16, 0.6), (0.1, 0.45)], 20, M["wood"], True, False)
pestle = tube_along("pestle", [(0.05, 0.05, 0.35), (0.25, 0.08, 1.9)], [0.05, 0.035], 8, M["wood"])
finish(join([mortar, pestle], "m"), "SM_VIL_MortarPestle", "VIL", "centre")

def loom():   # narrow-strip loom: four posts, heddle frame, warp threads running out to a weight
    parts = [tube_along(f"p{k}", [(x, y, 0), (x, y, 1.8)], [0.05, 0.045], 8, M["wood"]) for k, (x, y) in enumerate(((0, -0.4), (0, 0.4), (0.8, -0.4), (0.8, 0.4)))]
    parts += [tube_along("top", [(0, -0.4, 1.75), (0, 0.4, 1.75)], [0.04] * 2, 8, M["wood"]), tube_along("top2", [(0.8, -0.4, 1.75), (0.8, 0.4, 1.75)], [0.04] * 2, 8, M["wood"])]
    parts += [box(0.3, -0.12, 0.9, 0.34, 0.12, 1.2, M["wood"]), box(0.6, -0.12, 0.65, 0.95, 0.12, 0.7, M["wood"])]
    for y in np.linspace(-0.1, 0.1, 12):
        parts.append(tube_along("warp", [(0.65, y, 0.68), (3.5, y * 0.6, 0.3)], [0.003, 0.003], 4, M["raffia"]))
    parts.append(tube_along("cloth", [(0.4, 0, 0.66), (0.95, 0, 0.66)], [0.1, 0.1], 4, M["funeral"]))
    parts.append(lathe("weight", [(0.0, 0.0), (0.18, 0.0), (0.16, 0.25), (0.0, 0.3)], 10, M["stone"]))
    parts[-1].location = (3.5, 0, 0)
    return finish(join(parts, "l"), "SM_VIL_Loom", "VIL", "centre")
loom()

def hearth():
    parts = []
    for k in range(3):
        a = 2 * math.pi * k / 3
        s = lathe(f"s{k}", [(0.0, 0.0), (0.16, 0.02), (0.15, 0.2), (0.08, 0.3), (0.0, 0.32)], 10, M["stone"], wobble=0.15, seed=k)
        s.location = (0.28 * math.cos(a), 0.28 * math.sin(a), 0); parts.append(s)
    parts.append(lathe("ash", [(0.0, 0.0), (0.45, 0.0), (0.4, 0.03), (0.0, 0.04)], 16, M["claydark"]))
    pot = lathe("pot", [(0.0, 0.25), (0.15, 0.25), (0.26, 0.38), (0.25, 0.5), (0.18, 0.58), (0.2, 0.62), (0.17, 0.6)], 18, M["claydark"], True, False)
    parts.append(pot)
    return finish(join(parts, "h"), "SM_VIL_CookingHearth", "VIL", "centre")
hearth()

def drying_rack():
    parts = [tube_along(f"p{k}", [(0, y, 0), (0, y, 1.6)], [0.05, 0.045], 8, M["bamboo"]) for k, y in enumerate((-1.2, 1.2))]
    for z in (1.1, 1.55):
        parts.append(tube_along("bar", [(0, -1.25, z), (0, 1.25, z)], [0.03, 0.03], 8, M["bamboo"]))
    parts += [box(-0.01, y - 0.25, 0.7, 0.01, y + 0.25, 1.53, M["funeral"] if k % 2 else M["raffia"]) for k, y in enumerate((-0.7, 0.0, 0.7))]
    return finish(join(parts, "r"), "SM_VIL_DryingRack", "VIL", "centre")
drying_rack()

def fence(length=4.0):
    parts = [tube_along(f"p{k}", [(0, y, 0), (0.02 * rng.random(), y, 1.0 + 0.15 * rng.random())], [0.045, 0.04], 6, M["wood"]) for k, y in enumerate(np.linspace(0, length, int(length * 2) + 1))]
    for z in (0.35, 0.75):
        parts.append(tube_along("rail", [(0.05, 0, z), (0.05, length, z + 0.03)], [0.03, 0.03], 6, M["bamboo"]))
    return finish(join(parts, "f"), "SM_VIL_GoatPenFence_4m", "VIL", "corner")
fence()

basket = lathe("basket", [(0.0, 0.0), (0.18, 0.0), (0.3, 0.2), (0.33, 0.32), (0.31, 0.34), (0.28, 0.22)], 24, M["raffia"], True, False)
finish(basket, "SM_VIL_Basket", "VIL", "centre")
cal = lathe("cal", [(0.0, 0.0), (0.12, 0.01), (0.2, 0.08), (0.22, 0.15), (0.2, 0.15), (0.1, 0.06)], 20, mat_flat("M_VIL_Calabash", (0.70, 0.52, 0.26), 0.6), True, False)
finish(cal, "SM_VIL_Calabash", "VIL", "centre")

def market_stall():
    parts = [tube_along(f"p{k}", [(x, y, 0), (x, y, 2.4)], [0.05, 0.05], 8, M["bamboo"]) for k, (x, y) in enumerate(((0, 0), (2, 0), (0, 2.5), (2, 2.5)))]
    parts.append(box(0.1, 0.1, 0.75, 1.9, 2.4, 0.82, M["wood"]))
    roof = roof_slab([(-0.4, -0.4, 2.3), (2.4, -0.4, 2.7), (2.4, 2.9, 2.7), (-0.4, 2.9, 2.3)], 0.15)
    parts.append(roof)
    for k, (x, y) in enumerate(((0.5, 0.6), (1.2, 1.5), (0.6, 1.9))):
        b = lathe(f"b{k}", [(0.0, 0.0), (0.15, 0.0), (0.22, 0.12), (0.2, 0.14)], 14, M["raffia"], True, False); b.location = (x, y, 0.82); parts.append(b)
    o = join(parts, "ms"); box_uv(o, 2.0)
    return finish(o, "SM_VIL_MarketStall", "VIL", "centre")
market_stall()

def funeral_canopy(size=6.0):
    parts = [tube_along(f"p{k}", [(x, y, 0), (x, y, 2.9)], [0.07, 0.065], 8, M["wood"]) for k, (x, y) in enumerate(((0, 0), (size, 0), (0, size), (size, size)))]
    bm = bmesh.new(); N = 12
    grid = [[bm.verts.new((i * size / N, j * size / N, 2.95 - 0.35 * math.sin(math.pi * i / N) * math.sin(math.pi * j / N))) for j in range(N + 1)] for i in range(N + 1)]
    for i in range(N):
        for j in range(N):
            bm.faces.new((grid[i][j], grid[i + 1][j], grid[i + 1][j + 1], grid[i][j + 1]))
    cloth = new_obj_from_bm("cloth", bm, M["funeral"])
    sd = cloth.modifiers.new("s", 'SOLIDIFY'); sd.thickness = 0.01; apply_mods(cloth); box_uv(cloth, 3.0)
    valance = []
    for side in range(4):
        for k in range(12):
            t = (k + 0.5) / 12
            p0 = [(t * size, 0), (size, t * size), (size - t * size, size), (0, size - t * size)][side]
            valance.append(box(p0[0] - 0.2, p0[1] - 0.02, 2.4, p0[0] + 0.2, p0[1] + 0.02, 2.95, M["funeral"]) if side % 2 == 0 else
                           box(p0[0] - 0.02, p0[1] - 0.2, 2.4, p0[0] + 0.02, p0[1] + 0.2, 2.95, M["funeral"]))
    return finish(join(parts + [cloth] + valance, "fc"), "SM_VIL_FuneralCanopy_6m", "VIL", "centre")
funeral_canopy()

def drum_and_stand():
    stand = [tube_along(f"l{k}", [(0.25 * math.cos(a), 0.25 * math.sin(a), 0), (0.12 * math.cos(a), 0.12 * math.sin(a), 0.7)], [0.03, 0.025], 6, M["wood"])
             for k, a in enumerate((0.3, 2.4, 4.5))]
    drum = lathe("drum", [(0.0, 0.0), (0.12, 0.0), (0.1, 0.3), (0.17, 0.9), (0.2, 1.25), (0.0, 1.25)], 18, M["wood"], True, False)
    drum.rotation_euler = (0, math.radians(-20), 0); drum.location = (0, 0, 0.35)
    skin = lathe("skin", [(0.0, 1.25), (0.205, 1.25), (0.21, 1.2)], 18, M["hide"], False, False)
    skin.rotation_euler = drum.rotation_euler; skin.location = drum.location
    pegs = []
    for k in range(10):
        a = 2 * math.pi * k / 10
        pg = tube_along(f"peg{k}", [(0.19 * math.cos(a), 0.19 * math.sin(a), 0.95), (0.22 * math.cos(a), 0.22 * math.sin(a), 1.1)], [0.015, 0.012], 5, M["claydark"])
        pg.rotation_euler = drum.rotation_euler; pg.location = drum.location; pegs.append(pg)
    return finish(join(stand + [drum, skin] + pegs, "dr"), "SM_VIL_TalkingDrum_Stand", "VIL", "centre")
drum_and_stand()

def bier():
    parts = [box(-1.0, -0.4, 0.6, 1.0, 0.4, 0.7, M["wood"])]
    parts += [tube_along(f"l{k}", [(x, y, 0), (x, y, 0.62)], [0.05, 0.05], 8, M["wood"]) for k, (x, y) in enumerate(((-0.9, -0.33), (0.9, -0.33), (-0.9, 0.33), (0.9, 0.33)))]
    parts += [tube_along(f"h{k}", [(-1.5, y, 0.68), (1.5, y, 0.68)], [0.04, 0.04], 8, M["wood"]) for k, y in enumerate((-0.45, 0.45))]
    drape = box(-1.05, -0.48, 0.3, 1.05, 0.48, 0.76, M["funeral"])
    parts.append(drape)
    return finish(join(parts, "b"), "SM_VIL_FuneralBier", "VIL", "centre")
bier()

# shrine and grave props
for k in range(3):
    mound = lathe("mound", [(0.0, 0.0), (0.9, 0.0), (0.8, 0.2), (0.5, 0.38), (0.0, 0.45)], 20, M["laterite"], wobble=0.12, seed=k)
    mound.scale = (1.6, 0.75, 1.0)
    finish(mound, f"SM_VIL_GraveMound_{'ABC'[k]}", "VIL", "centre")
shards = []
for k in range(7):
    a0 = rng.random() * 6.28
    s = lathe(f"sh{k}", [(0.18, 0.0), (0.2, 0.1), (0.15, 0.2)], 6, M["clay"], False, False)
    bm = bmesh.new(); bm.from_mesh(s.data)
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if not (0 < math.atan2(f.calc_center_median().y, f.calc_center_median().x) < 1.6)], context='FACES')
    bm.to_mesh(s.data); bm.free()
    sd = s.modifiers.new("t", 'SOLIDIFY'); sd.thickness = 0.015
    s.location = (rng.random() * 0.8 - 0.4, rng.random() * 0.8 - 0.4, 0.0); s.rotation_euler = (rng.random() * 1.5, rng.random(), a0)
    shards.append(s)
for s in shards:
    apply_mods(s)
finish(join(shards, "bp"), "SM_VIL_BrokenPotSet", "VIL", "centre")

# ---------------- Act I hero: the giant fallen palm (30 m long, 1.2 m thick, fronds at one end) ----------------
def fallen_palm():
    pts = [(x, 0.6 * math.sin(x / 9.0), 0.55 + 0.25 * math.sin(x / 30 * math.pi)) for x in np.linspace(0, 30, 40)]
    trunk = tube_along("trunk", pts, [0.65 - 0.12 * (i / 40) for i in range(40)], 16, M["palmbark"])
    rings = [lathe(f"r{k}", [(0.62 - 0.12 * (x / 30), -0.04), (0.68 - 0.12 * (x / 30), 0.0), (0.62 - 0.12 * (x / 30), 0.04)], 16, M["palmbark"], False, False) for k, x in enumerate(np.arange(0.5, 29, 0.6))]
    for o, x in zip(rings, np.arange(0.5, 29, 0.6)):
        o.location = (x, 0.6 * math.sin(x / 9.0), 0.55 + 0.25 * math.sin(x / 30 * math.pi)); o.rotation_euler = (0, math.radians(90), 0)
    fronds = []
    end = Vector(pts[-1])
    for k in range(14):
        a = 2 * math.pi * k / 14
        d = Vector((0.6, math.cos(a), math.sin(a) * 0.6 + 0.2)).normalized()
        spine = [end + d * t * 4.5 + Vector((0, 0, -0.9 * t * t)) for t in np.linspace(0, 1, 10)]
        bm = bmesh.new(); prev = None
        for i, q in enumerate(spine):
            side = d.cross(Vector((0, 0, 1))).normalized() * 0.55 * math.sin(math.pi * i / 9)
            l_, r_ = bm.verts.new(q - side), bm.verts.new(q + side)
            if prev:
                bm.faces.new((prev[0], prev[1], r_, l_))
            prev = (l_, r_)
        f = new_obj_from_bm(f"fr{k}", bm, M["frond"]); sd = f.modifiers.new("t", 'SOLIDIFY'); sd.thickness = 0.02; apply_mods(f)
        fronds.append(f)
    roots = [tube_along(f"root{k}", [(0, 0, 0.55), (-0.6, 0.6 * math.cos(a), 0.55 + 0.6 * math.sin(a)), (-1.0, 1.0 * math.cos(a), 0.3 + 0.9 * math.sin(a))], [0.12, 0.08, 0.03], 6, M["palmbark"])
             for k, a in enumerate(np.linspace(0, 2 * math.pi, 12, endpoint=False))]
    o = join([trunk] + rings + fronds + roots, "palm")
    return finish(o, "SM_TAN_FallenPalm_Giant", "TAN", "corner")
fallen_palm()

bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ROOT, "blend", "Env_Kit.blend"))
print("ASSETS", len(ASSETS))
for o, r in ASSETS:
    print("ASSET", r, o.name, len(o.data.polygons))
