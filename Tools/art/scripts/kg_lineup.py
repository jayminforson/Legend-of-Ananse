# Lineup render of the Kaggle-generated characters (raw textured GLBs), heights from the character bible.
import bpy, sys, os, math
import numpy as np
from mathutils import Matrix, Vector
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from alib import *
CAST = [("Ananse", 1.68), ("Ntikuma", 1.40), ("OkonoreYaa", 1.70), ("YaNsia", 1.50), ("HungryGhost", 1.80),
        ("OwuoHunter", 2.0), ("GraveKeeper", 2.2), ("OwuoHerald", 2.4), ("Owuo", 2.6)]
clear_scene(); x = 0.0
for name, h in CAST:
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=os.path.join(ROOT, "gen", "kaggle", name + ".glb"))
    new = [o for o in bpy.data.objects if o not in before and o.type == 'MESH']
    for o in new:
        mw = o.matrix_world.copy(); o.parent = None; o.matrix_world = mw
        P = np.array([o.matrix_world @ v.co for v in o.data.vertices]); lo, hi = P.min(0), P.max(0)
        k = h / (hi[2] - lo[2])
        o.matrix_world = Matrix.Translation(Vector((x, 0, 0))) @ Matrix.Scale(k, 4) @ Matrix.Translation(Vector((-(lo[0] + hi[0]) / 2, -(lo[1] + hi[1]) / 2, -lo[2]))) @ o.matrix_world
        for p in o.data.polygons: p.use_smooth = True
    x += 1.6
for e in [o for o in bpy.data.objects if o.type != 'MESH']:
    bpy.data.objects.remove(e)
setup_preview_scene(bg=(0.30, 0.28, 0.30), sun_col=(1.0, 0.92, 0.85), strength=5.0)
g = bpy.data.objects["Ground"]; g.scale = (6, 6, 1); g.data.materials.clear(); g.data.materials.append(mat_flat("M_G6", (0.45, 0.40, 0.36), 0.95))
c = ((x - 1.6) / 2, 0, 1.25)
render_views("kg_cast", 2.6, views=((0, "lineup"), (20, "lineup_angle")), center=c, dist=11.0, lens=35, size=(1800, 800))
