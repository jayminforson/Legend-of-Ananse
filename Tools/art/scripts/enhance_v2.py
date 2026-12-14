# Sharpen a generated character/prop texture: project the high-res model sheet (front, and back if present)
# onto GEN_<Name>.blend, blend with the generated texture on the sides, bake to a 4K base colour,
# then bake a tangent normal map from it. Saves textures/T_<Name>_D.png, T_<Name>_N.png and updates the blend.
# Usage: Blender -b -P enhance_v2.py -- <Name> [res]
import bpy, os, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from alib import ROOT

a = sys.argv[sys.argv.index("--") + 1:]
NAME = a[0]; RES = int(a[1]) if len(a) > 1 else 4096
SHEETS = os.path.join(ROOT, "gen", "sheets"); TEX = os.path.join(ROOT, "textures"); os.makedirs(TEX, exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=os.path.join(ROOT, "blend", f"GEN_{NAME}.blend"))
o = next(x for x in bpy.data.objects if x.type == 'MESH')
mat = o.data.materials[0]; nt = mat.node_tree
gen_tex = next(n for n in nt.nodes if n.type == 'TEX_IMAGE' and n.image)
bsdf = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED')
out = next(n for n in nt.nodes if n.type == 'OUTPUT_MATERIAL')

def sheet(kind):
    p = os.path.join(SHEETS, f"{NAME}_{kind}.jpg" if kind else f"{NAME}.jpg")
    if not os.path.exists(p):
        p = p[:-4] + ".png"
        if not os.path.exists(p):
            return None
    src = bpy.data.images.load(p); W0, H0 = src.size
    px = np.empty(W0 * H0 * 4, np.float32); src.pixels.foreach_get(px)
    im = np.flipud(px.reshape(H0, W0, 4))[:, :, :3] * 255.0
    bpy.data.images.remove(src)
    bg = np.median(np.concatenate([im[:8].reshape(-1, 3), im[-8:].reshape(-1, 3), im[:, :8].reshape(-1, 3), im[:, -8:].reshape(-1, 3)]), 0)
    diff = np.abs(im - bg).max(2)
    m = (diff > 18).astype(np.float32)
    for _ in range(5):  # erode so the silhouette edge falls back to the generated texture
        m = np.minimum.reduce([m, np.roll(m, 1, 0), np.roll(m, -1, 0), np.roll(m, 1, 1), np.roll(m, -1, 1)])
    ys, xs = np.nonzero(diff > 40)
    y0, y1 = ys.min(), ys.max(); x0, x1 = xs.min(), xs.max()
    top = (diff[y0:int(y0 + 0.12 * (y1 - y0))] > 40)
    cx = float(np.nonzero(top)[1].mean())
    rgba = np.dstack([im / 255.0, m])
    h, w = m.shape
    img = bpy.data.images.new(f"SHEET_{kind}", w, h, alpha=True)
    img.colorspace_settings.name = 'sRGB'
    img.pixels.foreach_set(np.ascontiguousarray(np.flipud(rgba), dtype=np.float32).ravel()); img.update()
    fp = os.path.join(ROOT, "gen", "sheets_rgba", f"{NAME}_{kind or 'prop'}.png")
    img.filepath_raw = fp; img.file_format = 'PNG'; img.save(); bpy.data.images.remove(img)
    img = bpy.data.images.load(fp); img.colorspace_settings.name = 'sRGB'; img.alpha_mode = 'STRAIGHT'
    print("SHEET", kind, w, h, "bbox", x0, x1, y0, y1, "cx", round(cx), flush=True)
    return img, w, h, x0, x1, y0, y1, cx

P = np.array([v.co[:] for v in o.data.vertices]); lo, hi = P.min(0), P.max(0)
MX = float(P[P[:, 2] > hi[2] - 0.12 * (hi[2] - lo[2]), 0].mean())

def proj_node(info, back, x, y):
    img, w, h, x0, x1, y0, y1, cx = info
    # image u (0..1 left->right) and v (0..1 bottom->top) for mesh x,z
    if PROP:
        ax = (x1 - x0) / w / (hi[0] - lo[0]); bx = x0 / w - ax * lo[0]
    else:  # uniform scale from height, centred on the head
        spm = (y1 - y0) / (hi[2] - lo[2]); sg = -1 if back else 1
        ax = sg * spm / w; bx = (cx - sg * spm * MX) / w
    az = (y1 - y0) / h / (hi[2] - lo[2]); bz = (1 - y1 / h) - az * lo[2]
    tc = nt.nodes.new("ShaderNodeTexCoord"); tc.location = (x - 600, y)
    sep = nt.nodes.new("ShaderNodeSeparateXYZ"); sep.location = (x - 450, y)
    nt.links.new(tc.outputs["Object"], sep.inputs[0])
    cmb = nt.nodes.new("ShaderNodeCombineXYZ"); cmb.location = (x - 300, y)
    nt.links.new(sep.outputs["X"], cmb.inputs["X"]); nt.links.new(sep.outputs["Z"], cmb.inputs["Y"])
    mp = nt.nodes.new("ShaderNodeMapping"); mp.location = (x - 150, y); mp.vector_type = 'POINT'
    mp.inputs["Scale"].default_value = (ax, az, 1); mp.inputs["Location"].default_value = (bx, bz, 0)
    nt.links.new(cmb.outputs[0], mp.inputs[0])
    t = nt.nodes.new("ShaderNodeTexImage"); t.location = (x, y); t.image = img; t.extension = 'CLIP'; t.interpolation = 'Cubic'
    nt.links.new(mp.outputs[0], t.inputs[0])
    return t

PROP = "_prop" in NAME
front = sheet("" if PROP else "front"); back = None if PROP else sheet("back")
geo = nt.nodes.new("ShaderNodeNewGeometry"); geo.location = (-1400, -600)
vt = nt.nodes.new("ShaderNodeVectorTransform"); vt.location = (-1200, -600)
vt.vector_type = 'NORMAL'; vt.convert_from = 'WORLD'; vt.convert_to = 'OBJECT'
nt.links.new(geo.outputs["Normal"], vt.inputs[0])
sepn = nt.nodes.new("ShaderNodeSeparateXYZ"); sepn.location = (-1000, -600); nt.links.new(vt.outputs[0], sepn.inputs[0])

def facing(sign, y):
    # weight = clamp(sign * -ny * 1.6 - 0.25, 0, 1)
    m1 = nt.nodes.new("ShaderNodeMath"); m1.operation = 'MULTIPLY_ADD'; m1.location = (-800, y)
    nt.links.new(sepn.outputs["Y"], m1.inputs[0]); m1.inputs[1].default_value = -1.6 * sign; m1.inputs[2].default_value = -0.25
    m1.use_clamp = True
    return m1

col = gen_tex.outputs["Color"]
for info, back_side, y in (() if os.environ.get("NOPROJ") else ((front, False, 300), (back, True, -200))):
    if info is None:
        continue
    t = proj_node(info, back_side, -300, y)
    w = facing(-1 if back_side else 1, y - 150)
    wa = nt.nodes.new("ShaderNodeMath"); wa.operation = 'MULTIPLY'; wa.location = (-100, y - 150)
    nt.links.new(w.outputs[0], wa.inputs[0]); nt.links.new(t.outputs["Alpha"], wa.inputs[1])
    mix = nt.nodes.new("ShaderNodeMix"); mix.data_type = 'RGBA'; mix.location = (100, y)
    nt.links.new(wa.outputs[0], mix.inputs["Factor"]); nt.links.new(col, mix.inputs[6]); nt.links.new(t.outputs["Color"], mix.inputs[7])
    col = mix.outputs[2]
    if os.environ.get("DBG"): col = t.outputs["Color"] if os.environ["DBG"] == "c" else wa.outputs[0]; break

# bake combined colour via emission
emit = nt.nodes.new("ShaderNodeEmission"); emit.location = (400, 600)
nt.links.new(col, emit.inputs["Color"])
nt.links.new(emit.outputs[0], out.inputs["Surface"])
D = bpy.data.images.new(f"T_{NAME}_Dlin", RES, RES, float_buffer=True); D.colorspace_settings.name = 'Linear Rec.709'
tD = nt.nodes.new("ShaderNodeTexImage"); tD.image = D; tD.location = (400, 900)
for n in nt.nodes: n.select = False
tD.select = True; nt.nodes.active = tD
sc = bpy.context.scene; sc.render.engine = 'CYCLES'; sc.cycles.samples = 4; sc.cycles.device = 'CPU'
sc.render.bake.margin = 8
bpy.context.view_layer.objects.active = o; o.select_set(True)
bpy.ops.object.bake(type='EMIT')
px = np.empty(RES * RES * 4, np.float32); D.pixels.foreach_get(px)
px = px.reshape(-1, 4); print("LINSTATS", px[:, :3].mean(0), px[:, 3].mean(), flush=True); c = np.clip(px[:, :3], 0, 1)
px[:, :3] = np.where(c <= 0.0031308, c * 12.92, 1.055 * np.power(c, 1 / 2.4) - 0.055)
D2 = bpy.data.images.new(f"T_{NAME}_D", RES, RES); D2.colorspace_settings.name = 'sRGB'
D2.pixels.foreach_set(px.ravel()); print("SRGBSTATS", px[:, :3].mean(0), flush=True); D2.filepath_raw = os.path.join(TEX, f"T_{NAME}_D.png"); D2.file_format = 'PNG'; D2.save()
bpy.data.images.remove(D); D = D2
print("BAKED D", flush=True)

# rebuild a clean PBR material: base colour + normal from a bump of the baked colour
for n in list(nt.nodes):
    if n not in (out, bsdf):
        nt.nodes.remove(n)
tb = nt.nodes.new("ShaderNodeTexImage"); tb.image = D; tb.location = (-600, 200)
nt.links.new(tb.outputs["Color"], bsdf.inputs["Base Color"])
bsdf.inputs["Roughness"].default_value = 0.72
bsdf.inputs["Metallic"].default_value = 0.0
if "Specular IOR Level" in bsdf.inputs:
    bsdf.inputs["Specular IOR Level"].default_value = 0.35
bump = nt.nodes.new("ShaderNodeBump"); bump.location = (-300, -200)
bump.inputs["Strength"].default_value = 0.6; bump.inputs["Distance"].default_value = 0.004
bw = nt.nodes.new("ShaderNodeRGBToBW"); bw.location = (-450, -200)
nt.links.new(tb.outputs["Color"], bw.inputs[0]); nt.links.new(bw.outputs[0], bump.inputs["Height"])
nt.links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
nt.links.new(bsdf.outputs[0], out.inputs["Surface"])
N = bpy.data.images.new(f"T_{NAME}_N", RES // 2, RES // 2); N.colorspace_settings.name = 'Non-Color'
tN = nt.nodes.new("ShaderNodeTexImage"); tN.image = N; tN.location = (-600, -500)
for n in nt.nodes: n.select = False
tN.select = True; nt.nodes.active = tN
bpy.ops.object.bake(type='NORMAL', normal_space='TANGENT')
N.filepath_raw = os.path.join(TEX, f"T_{NAME}_N.png"); N.file_format = 'PNG'; N.save()
# final material: D + N maps
nt.nodes.remove(bump); nt.nodes.remove(bw)
nm = nt.nodes.new("ShaderNodeNormalMap"); nm.location = (-300, -400)
tN.image = N; nt.links.new(tN.outputs["Color"], nm.inputs["Color"]); nt.links.new(nm.outputs[0], bsdf.inputs["Normal"])
for img in list(bpy.data.images):
    if img.name.startswith("SHEET_") or (img.users == 0):
        bpy.data.images.remove(img)
D.reload(); N.reload()
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ROOT, "blend", f"GEN_{NAME}.blend"))
print("ENHANCED", NAME, flush=True)
