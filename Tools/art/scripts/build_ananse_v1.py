# Builds Kweku Ananse (Prologue look) from an MPFB2 base human (CC0 output).
# Run: Blender -b -P build_ananse.py
import bpy, bmesh, math, os, sys
import numpy as np
from mathutils import Vector
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import alib
from alib import *
from bl_ext.user_default.mpfb.services.humanservice import HumanService
from bl_ext.user_default.mpfb.services.targetservice import TargetService

clear_scene()

# ---------- body ----------
macro = {"gender": 1.0, "age": 0.55, "muscle": 0.55, "weight": 0.03, "proportions": 0.85, "height": 0.3,
         "cupsize": 0.5, "firmness": 0.5, "race": {"asian": 0.0, "caucasian": 0.0, "african": 1.0}}
h = HumanService.create_human(macro_detail_dict=macro, scale=0.1)
# a few character details: lean face, strong cheekbones, slightly longer neck
for t, w in (("head/head-oval", 0.5), ("cheek/l-cheek-bones-incr", 0.6), ("cheek/r-cheek-bones-incr", 0.6),
             ("neck/neck-scale-vert-incr", 0.4), ("stomach/stomach-pregnant-decr", 0.8), ("hands/l-hand-fingers-length-incr", 1.0), ("hands/r-hand-fingers-length-incr", 1.0),
             ("mouth/mouth-angles-up", 0.35), ("mouth/mouth-laugh-lines-out", 0.6), ("mouth/mouth-dimples-in", 0.3)):
    try:
        p = TargetService.target_full_path(t.split("/")[-1])
        if p:
            TargetService.load_target(h, p, weight=w)
    except Exception as e:
        print("target skip", t, e)
HumanService.add_builtin_rig(h, "game_engine")
rig = h.parent; rig.name = "Ananse_Rig"
for m in list(h.modifiers):
    if m.type != 'ARMATURE':
        h.modifiers.remove(m)
if h.data.shape_keys:
    bpy.context.view_layer.objects.active = h
    bpy.ops.object.shape_key_add(from_mix=True)
    keep = h.data.shape_keys.key_blocks[-1]
    for kb in list(h.data.shape_keys.key_blocks):
        if kb != keep:
            h.shape_key_remove(kb)
    h.shape_key_remove(h.data.shape_keys.key_blocks[0])

me = h.data
V = np.array([v.co[:] for v in me.vertices])
gidx = {g.name: g.index for g in h.vertex_groups}


def members(name):
    i = gidx[name]
    return np.array([any(g.group == i and g.weight > 0.01 for g in v.groups) for v in me.vertices])


def joint(name):
    m = members("joint-" + name)
    return Vector(V[m].mean(axis=0))

J = {n: joint(n) for n in ("pelvis", "neck", "head", "head-2", "l-shoulder", "r-shoulder", "l-clavicle", "r-clavicle",
                          "l-knee", "r-knee", "l-ankle", "r-ankle", "spine-1", "spine-2", "spine-3", "mouth",
                          "l-eye", "r-eye", "l-elbow", "r-elbow", "l-hand", "r-hand", "l-upper-leg", "jaw")}
print("JOINTS", {k: tuple(round(x, 3) for x in v) for k, v in J.items()})

body = members("body"); leye = members("helper-l-eye"); reye = members("helper-r-eye")
keep = body | leye | reye
bm = bmesh.new(); bm.from_mesh(me); bm.verts.ensure_lookup_table()
bmesh.ops.delete(bm, geom=[bm.verts[i] for i in range(len(V)) if not keep[i]], context='VERTS')
bm.to_mesh(me); bm.free()
# keep only the deformation-relevant vertex groups' data clean (they stay for later weight transfer)
V = np.array([v.co[:] for v in me.vertices])
body = members("body"); leye = members("helper-l-eye"); reye = members("helper-r-eye")
scalp = members("scalp"); lips = members("lips"); nails = members("fingernails") | members("toenails")
h.name = "Ananse_Body"; me.name = "Ananse_Body"

# ---------- painted vertex colours: skin, hair, brows, beard, eyes ----------
rng = np.random.default_rng(3)
skin = np.array([0.36, 0.21, 0.13])
nz = (np.sin(V[:, 0] * 90) * np.sin(V[:, 1] * 70) * np.sin(V[:, 2] * 80)) * 0.015
cols = np.tile(skin, (len(V), 1)) + nz[:, None]
# warmer face/cheeks, slightly lighter palms + soles
head_c = (J["head"] + J["head-2"]) / 2
face = (V[:, 2] > J["neck"].z + 0.06) & (V[:, 1] < head_c.y - 0.02)
cols[face] += np.array([0.03, 0.005, -0.005])
hair_col = np.array([0.035, 0.028, 0.025])
# close-cropped hair: scalp group + everything above the brow line behind the hairline
# bald: a faint shave shadow on the scalp, and the old burn scar across the crown
crown = scalp | ((V[:, 2] > J["l-eye"].z + 0.045) & (V[:, 1] > J["l-eye"].y - 0.02) & body)
cols[crown] = cols[crown] * 0.93
top = V[crown, 2].max()
sc_n = np.sin(V[:, 0] * 160 + 1.0) * np.sin(V[:, 1] * 140) + 0.6 * np.sin(V[:, 0] * 37 - V[:, 1] * 51)
scar = crown & (V[:, 2] > top - 0.055) & (np.abs(V[:, 0] - 0.012 + 0.25 * (V[:, 1] - J["head"].y)) < 0.032 + 0.012 * sc_n)
cols[scar] = np.array([0.62, 0.36, 0.30]) + 0.05 * sc_n[scar, None]
# eyebrows
ey = J["l-eye"].z
brow = body & (V[:, 2] > ey + 0.012) & (V[:, 2] < ey + 0.026) & (V[:, 1] < J["l-eye"].y + 0.0) & (np.abs(V[:, 0]) > 0.008) & (np.abs(V[:, 0]) < 0.055)
cols[brow] = hair_col * 1.4
# short beard along the jaw and chin, moustache
lz = V[lips, 2]; mz = lz.mean(); ltop = lz.max(); lbot = lz.min()
jawline = body & (V[:, 2] < lbot - 0.004) & (V[:, 2] > lbot - 0.05) & (V[:, 1] < -0.09) & (np.abs(V[:, 0]) < 0.035)
mous = body & (V[:, 2] > ltop - 0.001) & (V[:, 2] < ltop + 0.009) & (np.abs(V[:, 0]) < 0.024) & (V[:, 1] < -0.11)
beard = (jawline | mous) & ~lips
cols[beard] = cols[beard] * 0.35 + hair_col * 0.65
cols[lips] = skin * 0.62 + np.array([0.04, 0.0, 0.0])
cols[nails] = skin * 1.35
# eyes: sclera, dark-brown iris, pupil (eyes look along -Y)
for em in (leye, reye):
    P = V[em]; c = P.mean(axis=0); r = (P[:, 1].max() - P[:, 1].min()) / 2
    front = (c[1] - P[:, 1]) / r  # 1 at the very front
    ec = np.tile(np.array([0.78, 0.74, 0.68]), (len(P), 1))
    ec[front > 0.78] = [0.16, 0.08, 0.04]
    ec[front > 0.93] = [0.01, 0.01, 0.01]
    cols[em] = ec
set_vcols(h, cols)
skin_mat = mat_vcol("M_Ananse_Skin", rough=0.55, sss=0.15)
me.materials.clear(); me.materials.append(skin_mat)
shade_smooth(h, 60)

# ---------- faded, patched everyday cloth (narrow-strip weave, sun-faded, mended) ----------
S = 1024
yy, xx = np.mgrid[0:S, 0:S].astype(np.float32) / S
n = noise2d(S, S, 6, seed=11); n2 = noise2d(S, S, 30, seed=12)
base = np.array([0.42, 0.40, 0.46])                      # indigo faded nearly to grey
cloth = base[None, None, :] * (0.82 + 0.3 * n[..., None])
strip = (xx * 8) % 1.0                                    # 8 narrow woven strips sewn edge to edge
for lo, hi, col in ((0.05, 0.12, (0.62, 0.48, 0.28)), (0.45, 0.5, (0.55, 0.30, 0.18)), (0.80, 0.86, (0.62, 0.48, 0.28))):
    m = ((strip > lo) & (strip < hi))[..., None]
    cloth = np.where(m, np.array(col) * (0.85 + 0.25 * n[..., None]), cloth)
cloth *= (1 - 0.25 * ((strip < 0.012) | (strip > 0.988)))[..., None]   # seams between strips
fade = np.clip(n2 * 1.6 - 0.3, 0, 1)[..., None]
cloth = cloth * (1 - 0.35 * fade) + np.array([0.7, 0.66, 0.6]) * 0.35 * fade
rng2 = np.random.default_rng(4)
for k in range(7):                                        # patches of other cloth, stitched on
    cx, cy = rng2.random(2); w, hh = 0.06 + 0.07 * rng2.random(), 0.05 + 0.07 * rng2.random()
    col = [(0.50, 0.24, 0.12), (0.22, 0.20, 0.30), (0.66, 0.56, 0.34), (0.30, 0.26, 0.18)][k % 4]
    m = (np.abs(xx - cx) < w) & (np.abs(yy - cy) < hh)
    edge = m & ((np.abs(np.abs(xx - cx) - w) < 0.004) | (np.abs(np.abs(yy - cy) - hh) < 0.004))
    stitch = edge & ((((xx + yy) * S) % 10) < 5)
    cloth = np.where(m[..., None], np.array(col) * (0.8 + 0.3 * n[..., None]), cloth)
    cloth = np.where(stitch[..., None], np.array([0.85, 0.8, 0.7]), cloth)
cloth_img = save_png(np.clip(cloth, 0, 1).astype(np.float32), "T_Ananse_Cloth_D")
cloth_mat = mat_tex("M_Ananse_Cloth", cloth_img, rough=0.92)


def cyl_uv(o, rep_u=3.0, scale_v=0.35):
    me2 = o.data
    while me2.uv_layers:
        me2.uv_layers.remove(me2.uv_layers[0])
    uvl = me2.uv_layers.new(name="UVMap")
    for poly in me2.polygons:
        us = []
        for li in poly.loop_indices:
            co = me2.vertices[me2.loops[li].vertex_index].co
            us.append(((math.atan2(co.x, -co.y) / (2 * math.pi)) % 1.0, co.z / scale_v))
        # fix seam wrap
        uu = [u for u, _ in us]
        if max(uu) - min(uu) > 0.5:
            us = [((u + 1.0) if u < 0.5 else u, v) for u, v in us]
        for li, (u, v) in zip(poly.loop_indices, us):
            uvl.data[li].uv = (u * rep_u, v)

# ---------- wrapped cloth: torso, over the left shoulder, right shoulder bare ----------
sh_r, sh_l = J["r-shoulder"], J["l-shoulder"]
arm_x = abs(sh_l.x) * 0.80
armpit_z = sh_l.z - 0.10
x0, z0 = -abs(sh_r.x) * 0.95, armpit_z - 0.07          # under the right arm
x1, z1 = J["neck"].x + 0.035, J["neck"].z + 0.01       # beside the neck on the left


def diag_ok(x, z):
    t = (x - x0) / (x1 - x0)
    return z < z0 + np.clip(t, 0, 1.4) * (z1 - z0) + np.where(t <= 1, 0.0, 0.2)

hip_z = J["pelvis"].z
sel = np.zeros(len(V), bool)
torso = body & (V[:, 2] > hip_z - 0.12) & (V[:, 2] < sh_l.z + 0.08) & (np.abs(V[:, 0]) < arm_x)
sel |= torso & diag_ok(V[:, 0], V[:, 2]) & (V[:, 2] < J["neck"].z - 0.01)
# left shoulder cap and top of the upper arm
lcap = body & (V[:, 0] > J["neck"].x + 0.03) & (V[:, 2] > armpit_z - 0.02) & (V[:, 2] < sh_l.z + 0.07) & \
       (V[:, 0] < sh_l.x + 0.11) & (V[:, 2] < J["neck"].z)
sel |= lcap
bm = bmesh.new(); bm.from_mesh(me); bm.verts.ensure_lookup_table()
bm.faces.ensure_lookup_table()
dead = [f for f in bm.faces if not all(sel[v.index] for v in f.verts)]
bmesh.ops.delete(bm, geom=dead, context='FACES')
bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context='VERTS')
for v in bm.verts:
    v.co += v.normal * 0.014
wrap = new_obj_from_bm("Ananse_ClothWrap", bm, cloth_mat)
sol = wrap.modifiers.new("thick", 'SOLIDIFY'); sol.thickness = 0.006; sol.offset = 1
sm = wrap.modifiers.new("smooth", 'CORRECTIVE_SMOOTH'); sm.iterations = 6
sub = wrap.modifiers.new("sub", 'SUBSURF'); sub.levels = 1
apply_mods(wrap)
cyl_uv(wrap)
shade_smooth(wrap, 70)

# ---------- skirt of the cloth: hangs from the hips to mid-calf, with folds ----------
ring_z = hip_z - 0.06
band = body & (np.abs(V[:, 2] - ring_z) < 0.03) & (np.abs(V[:, 0]) < 0.24)
rx = np.abs(V[band, 0]).max() + 0.025; ry = np.abs(V[band, 1] - V[band, 1].mean()).max() + 0.03
cy0 = V[band, 1].mean()
hem_z = (J["l-knee"].z + J["l-ankle"].z) / 2 + 0.02
bm = bmesh.new(); segs = 64; rows = 14
grid = []
for r in range(rows + 1):
    t = r / rows
    z = ring_z + 0.05 - t * (ring_z + 0.05 - hem_z)
    row = []
    for i in range(segs):
        a = 2 * math.pi * i / segs
        flare = 1 + 0.32 * t ** 1.3
        fold = 1 + (0.02 + 0.06 * t) * math.sin(a * 9 + 1.3) + 0.03 * t * math.sin(a * 4)
        x = math.sin(a) * rx * flare * fold
        y = cy0 - math.cos(a) * ry * flare * fold
        zz = z + (0.03 * t * math.sin(a * 3 + 0.5) if r == rows else 0)
        row.append(bm.verts.new((x, y, zz)))
    grid.append(row)
for r in range(rows):
    for i in range(segs):
        j = (i + 1) % segs
        bm.faces.new((grid[r][i], grid[r][j], grid[r + 1][j], grid[r + 1][i]))
bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
skirt = new_obj_from_bm("Ananse_ClothSkirt", bm, cloth_mat)
s2 = skirt.modifiers.new("thick", 'SOLIDIFY'); s2.thickness = 0.006
apply_mods(skirt); cyl_uv(skirt); shade_smooth(skirt, 70)

# rolled waist fold where the cloth is tucked
fold = lathe("Ananse_WaistRoll", [(1.0, -0.018), (1.06, -0.006), (1.06, 0.006), (1.0, 0.018)], segs=48, mat=cloth_mat, cap_bottom=False, cap_top=False)
fold.scale = (rx * 1.04, ry * 1.08, 1.0); fold.location = (0, cy0, ring_z + 0.045)
apply_mods(fold)
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
cyl_uv(fold)

# ---------- accessories ----------
leather = mat_flat("M_Ananse_Leather", (0.28, 0.16, 0.08), 0.7)
raffia = mat_flat("M_Ananse_Raffia", (0.66, 0.52, 0.30), 0.95)
beads = mat_flat("M_Ananse_Beads", (0.85, 0.80, 0.70), 0.35)
silk = mat_flat("M_Ananse_Silk", (0.95, 0.95, 1.0), 0.3, emit=(0.85, 0.9, 1.0), emit_strength=0.6)
parts = []
# a string of cowries around the neck, hanging onto the chest
from mathutils.bvhtree import BVHTree
bvh = BVHTree.FromObject(h, bpy.context.evaluated_depsgraph_get())
cow = mat_flat("M_Ananse_Cowrie", (0.88, 0.84, 0.74), 0.3)
cord = mat_flat("M_Ananse_Cord", (0.30, 0.20, 0.12), 0.9)
loop_pts = []
for k in range(33):
    a = 2 * math.pi * k / 32
    sag = 0.05 * max(0.0, -math.cos(a - 0.5)) ** 2          # hangs low across the front-left hip
    loop_pts.append(Vector((math.sin(a) * rx * 1.13, cy0 - math.cos(a) * ry * 1.17, ring_z + 0.03 - sag)))
parts.append(tube_along("Ananse_CowrieCord", loop_pts, [0.003] * len(loop_pts), 6, cord))
for k in range(-6, 7):
    a = 0.5 + k * 0.17
    i = int(round(((a % (2 * math.pi)) / (2 * math.pi)) * 32)) % 32
    c = loop_pts[i]
    shell = lathe(f"cowrie{k}", [(0.0, -0.011), (0.007, -0.008), (0.009, 0.0), (0.007, 0.008), (0.0, 0.011)], 10, cow)
    shell.scale = (1.3, 0.7, 1.3); shell.location = c + (c - Vector((0, cy0, c.z))).normalized() * 0.006
    parts.append(shell)
for p in parts:
    apply_mods(p)
gear = join(parts, "Ananse_Gear")

# ---------- hooked walking staff (separate static mesh) ----------
wood = mat_flat("M_Staff_Wood", (0.36, 0.22, 0.12), 0.75)
dark = mat_flat("M_Staff_Bands", (0.10, 0.06, 0.04), 0.6)
pts = [(0, 0, 0)] + [(0.004 * math.sin(i * 0.9), 0, 0.1 * i) for i in range(1, 15)]
hook = [(0.06 - 0.06 * math.cos(a), 0, 1.45 + 0.06 * math.sin(a)) for a in np.linspace(0.25, 3.6, 12)]
spine = pts + hook
rad = [0.019 - 0.004 * (i / len(spine)) for i in range(len(spine))]
staff = tube_along("SM_AnanseStaff", spine, rad, 12, wood)
bands = []
for zb in (0.95, 1.05, 1.15):
    b = lathe(f"band{zb}", [(0.0185, -0.012), (0.022, -0.006), (0.022, 0.006), (0.0185, 0.012)], 14, dark, False, False)
    b.location = (0, 0, zb); bands.append(b)
staff.data.materials.append(dark)
for b in bands:
    bpy.ops.object.select_all(action='DESELECT'); b.select_set(True); bpy.context.view_layer.objects.active = b
    bpy.ops.object.transform_apply(location=True)
staff = join([staff] + bands, "SM_AnanseStaff")
staff.location = (sh_r.x - 0.16, J["r-hand"].y - 0.06, 0.0)

k = 1.68 / max(v.co.z for v in h.data.vertices)
mw = h.matrix_world.copy(); h.parent = None; h.matrix_world = mw
for o in [h, wrap, skirt, fold, gear, rig]:
    o.scale = (k, k, k)
    bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.object.transform_apply(scale=True)
print("HEIGHT_SCALE", k)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ROOT, "blend", "Ananse.blend"))

# ---------- previews ----------
setup_preview_scene()
render_views("ananse", 1.75, lens=55)
render_views("ananse_face", 0.3, views=((20, "closeup"),), center=(0, -0.05, 1.6), dist=0.9, lens=85, size=(800, 800))
print("DONE")
