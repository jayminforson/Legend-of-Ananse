# Onini's palm-bind assets, v2:
#  - SM_Onini_BodySegment: 1 m tileable python body (radius 0.42 m) with scale relief, a dark blotched back sampled
#    from Onini's own generated skin colours, and a ribbed gold belly band like his raised body; real normal map.
#  - SM_Onini_SilkBind: the silk binding that ties him to the palm, a 1 m band of crossing threads wrapped round the
#    body and the branch, pale gold and faintly glowing (the spec's silk-thread material).
# Usage: Blender -b -P onini_bind_assets.py
import bpy, bmesh, os, sys, math
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from alib import *

clear_scene()
R = 0.42
# colours from Onini's generated texture: back (dark) and belly (gold) taken as robust percentiles
src = bpy.data.images.load(os.path.join(ROOT, "blend", "textures", "T_Onini_BASE COLOR.png"))
px = np.array(src.pixels[:], np.float32).reshape(-1, 4)[:, :3]
lum = px @ np.array([0.3, 0.59, 0.11])
dark = np.median(px[lum < np.percentile(lum, 35)], axis=0)
gold = np.median(px[(lum > np.percentile(lum, 80)) & (px[:, 0] > px[:, 2] * 1.3)], axis=0)
print("COLOURS", dark.round(3), gold.round(3))

S = 1024
v, u = np.mgrid[0:S, 0:S].astype(np.float32) / S          # u around the body, v along it (1 m)
n = noise2d(S, S, 6, seed=3); n2 = noise2d(S, S, 24, seed=4)
# overlapping scales: a hex-ish lattice of rounded bumps
su, sv = u * 48, v * 30
cell = np.sqrt((np.sin(su * math.pi) ** 2) * 0.6 + (np.sin(sv * math.pi + (np.floor(su) % 2) * math.pi / 2) ** 2))
height = 1 - np.clip(cell, 0, 1)
blotch = np.clip((np.sin(v * 2 * math.pi * 3 + 3 * n) * np.cos(u * 2 * math.pi * 2 + 2 * n2) - 0.15) * 3, 0, 1)
back = dark[None, None, :] * (0.75 + 0.5 * n[..., None]) * (1 - 0.35 * blotch[..., None]) + 0.12 * blotch[..., None] * gold
belly_w = np.clip(1 - np.abs(u - 0.75) / 0.14, 0, 1) ** 0.7              # belly runs along the underside (u = 0.75, -Z)
ribs = 0.75 + 0.25 * (np.sin(v * 2 * math.pi * 22) > 0)                    # wide ventral scutes
belly = gold[None, None, :] * ribs[..., None] * (0.85 + 0.2 * n2[..., None])
D = back * (1 - belly_w[..., None]) + belly * belly_w[..., None]
D *= (0.82 + 0.18 * height)[..., None]
dimg = save_png(np.clip(D, 0, 1).astype(np.float32), "T_Onini_BodySegment_D")
hgt = height * (1 - belly_w) + (ribs - 0.75) * 2 * belly_w
gy, gx = np.gradient(hgt)
N = np.dstack([-gx * 6, gy * 6, np.ones_like(hgt)]); N /= np.linalg.norm(N, axis=2, keepdims=True)
nimg = save_png((N * 0.5 + 0.5).astype(np.float32), "T_Onini_BodySegment_N"); nimg.colorspace_settings.name = 'Non-Color'

m = mat_tex("M_Onini_BodySegment", dimg, 0.45)
nt = m.node_tree; b = nt.nodes["Principled BSDF"]
tn = nt.nodes.new("ShaderNodeTexImage"); tn.image = nimg
nm = nt.nodes.new("ShaderNodeNormalMap"); nm.inputs["Strength"].default_value = 1.0
nt.links.new(tn.outputs["Color"], nm.inputs["Color"]); nt.links.new(nm.outputs["Normal"], b.inputs["Normal"])

segs, rows = 32, 20
bm = bmesh.new(); grid = []
for r in range(rows + 1):
    x = r / rows
    grid.append([bm.verts.new((x, R * math.cos(2 * math.pi * k / segs), R * 0.92 * math.sin(2 * math.pi * k / segs))) for k in range(segs)])
uvl = bm.loops.layers.uv.new("UVMap")
for r in range(rows):
    for k in range(segs):
        k2 = k + 1
        f = bm.faces.new((grid[r][k], grid[r][k2 % segs], grid[r + 1][k2 % segs], grid[r + 1][k]))
        for loop, (a, c) in zip(f.loops, ((r, k), (r, k2), (r + 1, k2), (r + 1, k))):
            loop[uvl].uv = (c / segs, a / rows)
bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
seg = new_obj_from_bm("SM_Onini_BodySegment", bm, m)
for f in seg.data.polygons:
    f.use_smooth = True

# silk binding: crossing helical threads round a 0.5 m radius (body + branch) over 1 m, plus two tight cinch rings
silk = mat_flat("M_Onini_SilkBind", (1.0, 0.9, 0.62), 0.3, emit=(1.0, 0.85, 0.5), emit_strength=0.8)
parts = []
for hand in (1, -1):
    for ph in range(6):
        pts = [(t, 0.5 * math.cos(hand * t * 2 * math.pi * 1.5 + ph * math.pi / 3), 0.47 * math.sin(hand * t * 2 * math.pi * 1.5 + ph * math.pi / 3))
               for t in np.linspace(0, 1, 60)]
        parts.append(tube_along(f"th{hand}{ph}", pts, [0.008] * len(pts), 5, silk))
for x in (0.15, 0.85):
    ring = lathe("cinch", [(0.5, -0.025), (0.515, 0.0), (0.5, 0.025)], 32, silk, False, False)
    ring.rotation_euler = (0, math.radians(90), 0); ring.location = (x, 0, 0)
    apply_mods(ring); bpy.ops.object.transform_apply(location=True, rotation=True); parts.append(ring)
bind = join(parts, "SM_Onini_SilkBind")

out = os.path.join(ROOT, "export", "CHR")
for o in (seg, bind):
    bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.export_scene.fbx(filepath=os.path.join(out, o.name + ".fbx"), use_selection=True, apply_scale_options='FBX_SCALE_UNITS',
                             mesh_smooth_type='FACE', path_mode='COPY', embed_textures=False)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ROOT, "blend", "Onini_BindAssets.blend"))
# preview: three segments along a 'palm' with two bindings
setup_preview_scene()
palm = tube_along("palm", [(-0.5, 0, 0.3), (3.5, 0, 0.3)], [0.35, 0.3], 16, mat_flat("M_P", (0.33, 0.27, 0.2), 0.9))
for i in range(3):
    c = seg.copy(); c.data = seg.data; link(c); c.location = (i, 0, 0.95)
for x in (0.6, 2.1):
    c = bind.copy(); c.data = bind.data; link(c); c.location = (x, 0, 0.65); c.scale = (0.6, 1.3, 1.3)
seg.hide_render = bind.hide_render = True
render_views("onini_bind", 1.5, views=((60, "q"),), center=(1.5, 0, 0.7), dist=5.5, lens=45, size=(900, 600))
print("DONE")
