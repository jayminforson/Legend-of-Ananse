# Pose a bound character in a punch + guard + fist and render, to check skin deformation.
# Usage: Blender -b -P punch_test.py -- <BoundStem> [curl_axis] [curl_deg]
import bpy, os, sys, math
from mathutils import Vector, Matrix, Euler
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from alib import *
a = sys.argv[sys.argv.index("--") + 1:]
STEM = a[0]; AX = a[1] if len(a) > 1 else "Z"; DEG = float(a[2]) if len(a) > 2 else 70
bpy.ops.wm.open_mainfile(filepath=os.path.join(ROOT, "blend", os.environ.get("BDIR", "v2bound"), f"{STEM}_Bound.blend"))
arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
me = next(o for o in bpy.data.objects if o.type == 'MESH' and o.parent == arm)
for o in list(bpy.data.objects):
    if o not in (arm, me) and o.type != "EMPTY": bpy.data.objects.remove(o)
MW = arm.matrix_world
hd = lambda n: MW @ arm.pose.bones[n].head
fwd = hd("ball_l") - hd("foot_l"); fwd.z = 0; fwd.normalize()
left = Vector((0, 0, 1)).cross(fwd).normalized()
up = Vector((0, 0, 1))
bpy.context.view_layer.objects.active = arm; bpy.ops.object.mode_set(mode='POSE')
def aim(bone, child, d):
    bpy.context.view_layer.update()
    pb = arm.pose.bones[bone]; h = hd(bone); c = hd(child)
    q = (c - h).normalized().rotation_difference(d.normalized())
    pb.matrix = MW.inverted() @ (Matrix.Translation(h) @ q.to_matrix().to_4x4() @ Matrix.Translation(-h) @ (MW @ pb.matrix))
def twist(bone, axis, deg):
    bpy.context.view_layer.update(); pb = arm.pose.bones[bone]; h = hd(bone)
    R = Matrix.Rotation(math.radians(deg), 4, axis)
    pb.matrix = MW.inverted() @ (Matrix.Translation(h) @ R @ Matrix.Translation(-h) @ (MW @ pb.matrix))
twist("spine_02", up, 15); twist("spine_03", up, 10)
aim("upperarm_r", "lowerarm_r", fwd * 1.0 + left * 0.25 + up * 0.15)
aim("lowerarm_r", "hand_r", fwd * 1.0 + left * 0.3 + up * 0.15)
aim("upperarm_l", "lowerarm_l", fwd * 0.5 - up * 0.8 + left * 0.15)
aim("lowerarm_l", "hand_l", fwd * 0.6 + up * 1.0 - left * 0.2)
if not os.environ.get("ARMONLY"):
    aim("thigh_l", "calf_l", fwd * 0.35 - up)
    aim("calf_r", "foot_r", -fwd * 0.4 - up)
for s in ("l", "r"):
    for f in ("index", "middle", "ring", "pinky", "thumb"):
        for i in (1, 2, 3):
            n = f"{f}_0{i}_{s}"
            if n in arm.pose.bones:
                pb = arm.pose.bones[n]; pb.rotation_mode = 'XYZ'
                d = DEG * (0.5 if f == "thumb" else 1.0)
                pb.rotation_euler = Euler([math.radians(d) if AX == c else 0 for c in "XYZ"])
bpy.ops.object.mode_set(mode='OBJECT')
import numpy as np
dg = bpy.context.evaluated_depsgraph_get(); ev = me.evaluated_get(dg).data
E = np.array([e.vertices[:] for e in me.data.edges]); P0 = np.array([v.co[:] for v in me.data.vertices]); P1 = np.array([v.co[:] for v in ev.vertices])
l0 = np.linalg.norm(P0[E[:, 0]] - P0[E[:, 1]], axis=1); l1 = np.linalg.norm(P1[E[:, 0]] - P1[E[:, 1]], axis=1)
r = l1 / np.maximum(l0, 1e-9); print("STRETCH", STEM, ">1.6:", int((r > 1.6).sum()), ">3:", int((r > 3).sum()), len(E), flush=True)
gi = {g.index: g.name for g in me.vertex_groups}
dom = np.array([gi[max(v.groups, key=lambda g: g.weight).group] if v.groups else "NONE" for v in me.data.vertices])
import collections
c = collections.Counter(tuple(sorted((dom[a_], dom[b_]))) for a_, b_ in E[r > 3]); print("TORN", c.most_common(8), flush=True)
if os.environ.get("NORENDER"): raise SystemExit
setup_preview_scene(bg=(0.30, 0.29, 0.31), sun_col=(1, 0.95, 0.9), strength=3.0)
H = max((me.matrix_world @ Vector(b)).z for b in me.bound_box); print("H", H, tuple(hd("spine_03")))
B0 = math.degrees(math.atan2(-fwd.x, fwd.y)) + float(os.environ.get("ROT", "180"))
render_views(f"punch_{STEM}", H, views=((B0 - 35, "q"), (B0 + 40, "q2")), center=tuple(hd("spine_03")), dist=H * 1.25, lens=50, size=(800, 800))
hr = hd("hand_r")
render_views(f"punch_{STEM}_hand", H, views=((B0 - 20, "h"),), center=tuple(hr), dist=0.55 * H / 1.8, lens=60, size=(600, 600))
