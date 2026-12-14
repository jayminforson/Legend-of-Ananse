# Turn a textured Hunyuan3D GLB from the Kaggle job into GEN_<Name>.blend: one mesh, true height, feet at 0,
# facing -Y, smooth shading, triangle budget, textures kept. Usage: Blender -b -P prep_kaggle.py -- <Name> <height_m> [tris]
import bpy, os, sys, math
import numpy as np
from mathutils import Matrix, Vector
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from alib import *

a = sys.argv[sys.argv.index("--") + 1:]
NAME, HEIGHT = a[0], float(a[1]); TRIS = int(a[2]) if len(a) > 2 else 40000
clear_scene()
bpy.ops.import_scene.gltf(filepath=os.path.join(ROOT, "gen", os.environ.get("GENDIR", "kaggle"), NAME + ".glb"))
ms = [o for o in bpy.data.objects if o.type == 'MESH']
for o in ms:
    mw = o.matrix_world.copy(); o.parent = None; o.matrix_world = mw
for e in [x for x in bpy.data.objects if x.type != 'MESH']:
    bpy.data.objects.remove(e)
bpy.ops.object.select_all(action='DESELECT')
for o in ms:
    o.select_set(True)
bpy.context.view_layer.objects.active = ms[0]
if len(ms) > 1:
    bpy.ops.object.join()
o = bpy.context.view_layer.objects.active
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
P = np.array([v.co[:] for v in o.data.vertices]); lo, hi = P.min(0), P.max(0)
k = HEIGHT / (hi[2] - lo[2])
o.data.transform(Matrix.Scale(k, 4) @ Matrix.Translation(Vector((-(lo[0] + hi[0]) / 2, -(lo[1] + hi[1]) / 2, -lo[2]))))
if len(o.data.polygons) > TRIS:
    d = o.modifiers.new("dec", 'DECIMATE'); d.ratio = TRIS / len(o.data.polygons)
    bpy.ops.object.modifier_apply(modifier=d.name)
for p in o.data.polygons:
    p.use_smooth = True
o.name = o.data.name = f"GEN_{NAME}"
for m in o.data.materials:
    m.name = f"M_{NAME}"
    for n in m.node_tree.nodes:
        if n.type == 'TEX_IMAGE' and n.image:
            n.image.pack() if not n.image.packed_file else None
            n.image.name = f"T_{NAME}_{n.label or n.name}"
print("TRIS", len(o.data.polygons), "DIMS", tuple(round(x, 3) for x in o.dimensions))
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ROOT, "blend", f"GEN_{NAME}.blend"))
