# Onini (Act I boss), rig v2.
# The generated model is one sealed shape where the coils touch the torso, so a single chain through the coils tears it
# (v1, kept as onini_rig_v1_chain.py). Instead: the raised upper body (torso, hood, arms, spear) gets a vertical spine
# chain for Idle / Lunge / Bite / Rear / Hit, the coiled lower body rides the root, and the long body for the coil and
# palm-stretch phases is a tileable snake-body segment (SM_Onini_BodySegment) for Unreal spline meshes, so it can follow
# any path (the fallen palm, a tightening coil) driven by gameplay.
# Usage: Blender -b -P onini_rig.py
import bpy, os, sys, math
import numpy as np
from mathutils import Vector, Quaternion
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from alib import ROOT, lathe

bpy.ops.wm.open_mainfile(filepath=os.path.join(ROOT, "blend", "GEN_Onini.blend"))
body = bpy.data.objects["GEN_Onini"]; me = body.data
V = np.array([v.co[:] for v in me.vertices]); H = V[:, 2].max()

# --- upper-body axis: core centroids of horizontal slices from where the body rises out of the coil up to the hood
Z0 = 0.40 * H
top = V[V[:, 2] > 0.75 * H]; cx, cy = np.median(top[:, 0]), np.median(top[:, 1])
joints = []
for z in np.linspace(Z0, H, 9):
    m = np.abs(V[:, 2] - z) < 0.06 * H
    pts = V[m]
    core = pts[np.hypot(pts[:, 0] - cx, pts[:, 1] - cy) < 0.45] if m.any() else pts
    c = core.mean(0) if len(core) > 10 else np.array([cx, cy, z])
    joints.append(Vector((float(c[0]), float(c[1]), float(z))))

arm_data = bpy.data.armatures.new("SK_Onini"); arm = bpy.data.objects.new("SK_Onini", arm_data)
bpy.context.scene.collection.objects.link(arm); bpy.context.view_layer.objects.active = arm
bpy.ops.object.mode_set(mode='EDIT')
root = arm_data.edit_bones.new("root"); root.head = (0, 0, 0); root.tail = (0, 0, 0.4)
coil = arm_data.edit_bones.new("coil"); coil.head = (0, 0, 0.4); coil.tail = joints[0]; coil.parent = root
prev = coil; names = []
for k in range(len(joints) - 1):
    b = arm_data.edit_bones.new(f"spine_{k:02d}"); b.head = joints[k]; b.tail = joints[k + 1]
    b.parent = prev; b.use_connect = True; prev = b; names.append(b.name)
bpy.ops.object.mode_set(mode='OBJECT')

# --- weights: the coil rides "coil"; the raised body blends up the chain by height; anything far from the body axis
#     above the coil (arms, spear) follows the chest bone so the spear stays straight
for nme in ["coil"] + names:
    body.vertex_groups.new(name=nme)
chest = names[len(names) // 2]
JZ = [j.z for j in joints]
sx, sy = V[np.argmax(V[:, 2])][:2]            # the spear is the highest point; its shaft is a thin vertical column
for i, (x, y, z) in enumerate(V):
    if math.hypot(x - sx, y - sy) < 0.12 and math.hypot(x - cx, y - cy) > 0.3:
        body.vertex_groups[chest].add([i], 1.0, 'REPLACE'); continue
    if z < Z0 - 0.05 * H:
        body.vertex_groups["coil"].add([i], 1.0, 'REPLACE'); continue
    if math.hypot(x - cx, y - cy) > 0.6 and z < 0.85 * H:
        body.vertex_groups[chest].add([i], 1.0, 'REPLACE'); continue
    if z < Z0 + 0.05 * H:                      # soft hand-off from the coil into the chain
        b = (z - (Z0 - 0.05 * H)) / (0.1 * H)
        body.vertex_groups["coil"].add([i], 1 - b, 'REPLACE'); body.vertex_groups[names[0]].add([i], b, 'REPLACE'); continue
    f = float(np.interp(z, JZ, np.arange(len(joints), dtype=float))) - 0.5
    f = min(max(f, 0.0), len(names) - 1.0); k0 = int(f); k1 = min(k0 + 1, len(names) - 1); w = f - k0
    body.vertex_groups[names[k0]].add([i], 1 - w, 'REPLACE')
    if k1 != k0:
        body.vertex_groups[names[k1]].add([i], w, 'REPLACE')
body.parent = arm
mod = body.modifiers.new("Armature", 'ARMATURE'); mod.object = arm

# --- animations (30 fps)
bpy.context.scene.render.fps = 30
arm.animation_data_create()
X, Z = Vector((1, 0, 0)), Vector((0, 0, 1))
n = len(names)

def key_action(name, frames, pose_fn):
    act = bpy.data.actions.new(name); arm.animation_data.action = act
    for pb in arm.pose.bones:
        pb.rotation_mode = 'QUATERNION'
    for f in frames:
        for pb in arm.pose.bones:
            pb.rotation_quaternion = Quaternion(); pb.scale = (1, 1, 1)
        pose_fn(f)
        for pb in arm.pose.bones:
            pb.keyframe_insert("rotation_quaternion", frame=f); pb.keyframe_insert("scale", frame=f)
    act.use_fake_user = True

def rot(name, axis, deg):
    pb = arm.pose.bones[name]; pb.rotation_quaternion = pb.rotation_quaternion @ Quaternion(axis, math.radians(deg))

def idle(f):
    for k, b in enumerate(names):
        rot(b, Z, 3 * math.sin(2 * math.pi * f / 60 + k * 0.5)); rot(b, X, 1.5 * math.sin(2 * math.pi * f / 60 + k))
key_action("Onini_Idle", list(range(1, 62, 6)), idle)

LUNGE = {1: 0.0, 8: -0.4, 14: 1.0, 20: 1.0, 32: 0.3, 44: 0.0}
def lunge(f):                                  # draws back, strikes forward with the whole raised body, recovers
    p = LUNGE[f]
    for k, b in enumerate(names):
        rot(b, X, 7 * p * (1 - 0.5 * k / n))
    rot(names[-1], X, -10 * p); rot(names[-2], X, -6 * p)     # head stays level, eyes on the target
key_action("Onini_Lunge", list(LUNGE), lunge)

BITE = {1: 0, 4: 14, 7: 14, 12: 4, 18: 0}
key_action("Onini_Bite", list(BITE), lambda f: [rot(b, X, BITE[f]) for b in names[-3:]])
REAR = {1: 0, 15: -4, 30: -4, 45: 0}
key_action("Onini_Rear", list(REAR), lambda f: [rot(b, X, REAR[f]) for b in names[:4]])
HIT = {1: 0, 4: -9, 10: -4, 20: 0}
key_action("Onini_Hit", list(HIT), lambda f: [rot(b, X, HIT[f]) for b in names])

# Palm-branch bind: the coiled body folds away (the spline body segments take over the length) and the raised body
# lowers forward to lie along the branch. Onini_Stretch goes there over 1 s; Onini_StretchHold loops the end pose.
def stretch_pose(p):
    k = 1.0 - 0.95 * p
    arm.pose.bones["coil"].scale = (k, k, k)
    arm.pose.bones[names[0]].scale = (1 / k, 1 / k, 1 / k)          # keep the upper body full size
    rot(names[0], X, 80 * p)                                          # tip the raised body forward to horizontal
    for b in names[1:4]:
        rot(b, X, 3 * p)
    rot(names[-1], X, -20 * p); rot(names[-2], X, -45 * p)            # neck and head lift to look along the branch
STR = {1: 0.0, 10: 0.35, 20: 0.8, 30: 1.0}
key_action("Onini_Stretch", list(STR), lambda f: stretch_pose(STR[f]))
key_action("Onini_StretchHold", [1, 30, 60], lambda f: (stretch_pose(1.0), rot(names[-1], Z, {1: 0, 30: 4, 60: 0}[f])))
arm.animation_data.action = None

# --- tileable body segment for Unreal spline meshes: 1 m along +X, radius 0.42 m, Onini's own generated skin
seg = lathe("SM_Onini_BodySegment", [(0.42, 0.0)] + [(0.42 * (1 + 0.03 * math.sin(i * math.pi)), i * 0.1) for i in range(1, 11)],
            24, None, cap_bottom=False, cap_top=False)
seg.rotation_euler = (0, math.radians(90), 0)
bpy.ops.object.select_all(action='DESELECT'); seg.select_set(True); bpy.context.view_layer.objects.active = seg
bpy.ops.object.transform_apply(rotation=True)
seg.data.materials.append(body.data.materials[0])
uvl = seg.data.uv_layers.new(name="UVMap")
src_uv = np.array([l.uv[:] for l in me.uv_layers.active.data])
coilmask = np.array([me.vertices[l.vertex_index].co.z < 0.3 * H for l in me.loops])
u0, v0 = np.percentile(src_uv[coilmask], 35, axis=0); u1, v1 = np.percentile(src_uv[coilmask], 65, axis=0)
for poly in seg.data.polygons:
    for li in poly.loop_indices:
        co = seg.data.vertices[seg.data.loops[li].vertex_index].co
        a = (math.atan2(co.z, co.y) / (2 * math.pi)) % 1.0
        uvl.data[li].uv = (u0 + (u1 - u0) * a, v0 + (v1 - v0) * co.x)

# give the generated (packed) textures real files so the FBX can carry them
texdir = os.path.join(ROOT, "gen", "kaggle", "tex"); os.makedirs(texdir, exist_ok=True)
for img in bpy.data.images:
    if img.type == 'IMAGE' and img.packed_file:
        img.unpack(method='WRITE_LOCAL'); continue
    if img.type == 'IMAGE' and img.has_data and not img.filepath:
        img.filepath_raw = os.path.join(texdir, f"{img.name}.png"); img.file_format = 'PNG'; img.save()
out = os.path.join(ROOT, "export", "SKEL"); os.makedirs(out, exist_ok=True)
body.name = body.data.name = "SKM_Onini"
bpy.ops.object.select_all(action='DESELECT'); arm.select_set(True); body.select_set(True)
bpy.ops.export_scene.fbx(filepath=os.path.join(out, "SKM_Onini.fbx"), use_selection=True, add_leaf_bones=False,
                         bake_anim=True, bake_anim_use_all_actions=True, bake_anim_use_nla_strips=False,
                         bake_anim_force_startend_keying=True, apply_scale_options='FBX_SCALE_ALL',
                         mesh_smooth_type='FACE', path_mode='COPY', embed_textures=True)
bpy.ops.object.select_all(action='DESELECT'); seg.select_set(True)
bpy.ops.export_scene.fbx(filepath=os.path.join(ROOT, "export", "CHR", "SM_Onini_BodySegment.fbx"), use_selection=True,
                         apply_scale_options='FBX_SCALE_UNITS', mesh_smooth_type='FACE', path_mode='COPY', embed_textures=True)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ROOT, "blend", "SKM_Onini_Rigged.blend"))
print("ONINI_DONE chain", n)
