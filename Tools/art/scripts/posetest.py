# Quick deformation check of a bound character: Blender -b <X_Bound.blend> -P posetest.py -- <tag> [rest|walk]
import bpy, math, sys, os
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from alib import *
a = sys.argv[sys.argv.index("--") + 1:]; tag = a[0]; pose = a[1] if len(a) > 1 else "walk"
arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
body = next(o for o in bpy.data.objects if o.type == 'MESH' and o.name.startswith('SKM_'))
if pose == "walk":
    for n, ax, deg in (("thigh_l", 'z', 30), ("calf_l", 'z', -40), ("thigh_r", 'z', -20), ("upperarm_r", 'z', 40), ("lowerarm_l", 'z', 50)):
        if n in arm.pose.bones:
            pb = arm.pose.bones[n]; pb.rotation_mode = 'XYZ'; setattr(pb.rotation_euler, ax, math.radians(deg))
bpy.context.view_layer.update()
dg = bpy.context.evaluated_depsgraph_get(); ev = body.evaluated_get(dg)
P = np.array([body.matrix_world @ v.co for v in ev.data.vertices]); c = P.mean(0); h = P[:, 2].max() - P[:, 2].min()
setup_preview_scene(bg=(0.30, 0.28, 0.30), sun_col=(1.0, 0.92, 0.85), strength=5.0)
g = bpy.data.objects["Ground"]; g.location.z = P[:, 2].min(); g.scale = (100, 100, 1)
g.data.materials.clear(); g.data.materials.append(mat_flat("M_G3", (0.45, 0.40, 0.36), 0.95))
render_views(f"bind_{tag}_{pose}", h, views=((0, "front"), (45, "three_quarter")), center=(c[0], c[1], P[:, 2].min() + h * 0.52), dist=h * 2.6, lens=50, size=(600, 800))
