# Drive a bound character with a stock Manny animation the way Unreal does (each bone takes the animation's
# parent-relative transform), count overstretched edges and render a few frames.
# Usage: Blender -b -P anim_test.py -- <BoundStem> <AnimName> [frames comma list]
import bpy, os, sys, math
import numpy as np
from mathutils import Matrix, Vector
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from alib import *
a = sys.argv[sys.argv.index("--") + 1:]
STEM, ANIM = a[0], a[1]; FR = [float(x) for x in a[2].split(",")] if len(a) > 2 else [0.3, 0.5, 0.7]
bpy.ops.wm.open_mainfile(filepath=os.path.join(ROOT, "blend", os.environ.get("BDIR", "v2bound"), f"{STEM}_Bound.blend"))
arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
me = next(o for o in bpy.data.objects if o.type == 'MESH' and o.parent == arm)
for o in list(bpy.data.objects):
    if o not in (arm, me) and o.type != "EMPTY": bpy.data.objects.remove(o)
old = set(bpy.data.objects)
bpy.ops.import_scene.fbx(filepath=os.path.join(ROOT, "export", "MANNY_ANIMS", ANIM + ".fbx"))
new = [o for o in bpy.data.objects if o not in old]
src = next(o for o in new if o.type == 'ARMATURE')
for o in new:
    if o.type == 'MESH': o.hide_render = True
act = src.animation_data.action; f0, f1 = act.frame_range
def rel(pb):  # parent-relative pose matrix, in armature space units
    return (pb.parent.matrix.inverted() @ pb.matrix) if pb.parent else pb.matrix
# armature-space unit scale ratio between the two rigs (both Manny-sized, may differ by import scale)
k = (arm.matrix_world.to_scale()[0]) / (src.matrix_world.to_scale()[0])
order = [b.name for b in arm.data.bones]  # bones list is parent-before-child
bpy.context.view_layer.objects.active = arm
results = []
for i, fr in enumerate(FR):
    f = f0 + fr * (f1 - f0); bpy.context.scene.frame_set(int(f)); bpy.context.view_layer.update()
    bpy.ops.object.mode_set(mode='POSE')
    for n in order:
        pb = arm.pose.bones[n]; sp = src.pose.bones.get(n)
        if sp is None: continue
        r = rel(sp)
        if pb.parent is None:  # root: keep in place
            continue
        pb.matrix = pb.parent.matrix @ r
        bpy.context.view_layer.update()
    bpy.ops.object.mode_set(mode='OBJECT')
    dg = bpy.context.evaluated_depsgraph_get(); ev = me.evaluated_get(dg).data
    E = np.array([e.vertices[:] for e in me.data.edges]); P0 = np.array([v.co[:] for v in me.data.vertices]); P1 = np.array([v.co[:] for v in ev.vertices])
    l0 = np.linalg.norm(P0[E[:, 0]] - P0[E[:, 1]], axis=1); l1 = np.linalg.norm(P1[E[:, 0]] - P1[E[:, 1]], axis=1)
    r_ = l1 / np.maximum(l0, 1e-9); results.append(int((r_ > 1.6).sum()))
    if not os.environ.get("NORENDER"):
        if i == 0: setup_preview_scene(bg=(0.30, 0.29, 0.31), sun_col=(1, 0.95, 0.9), strength=3.0)
        H = max((me.matrix_world @ Vector(b)).z for b in me.bound_box)
        render_views(f"anim_{STEM}_{ANIM}_{i}", 1.8, views=((float(os.environ.get("ROT", "200")), "v"),),
                     center=tuple(arm.matrix_world @ arm.pose.bones["spine_03"].head), dist=3.2, lens=50, size=(700, 800))
print("ANIMSTRETCH", STEM, ANIM, results, len(E), flush=True)
