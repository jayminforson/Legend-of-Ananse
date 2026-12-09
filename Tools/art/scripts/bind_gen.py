# Skin a generated (Hunyuan3D + painted) character onto SK_Mannequin.
# Uses the earlier MPFB-built version of the same character (already skinned to Manny) as the weight source:
# the Manny rig is posed so its arms match the generated model, weights are copied across by nearest surface,
# then the model is un-posed into Manny's reference pose and exported for Unreal.
# Usage: Blender -b -P bind_gen.py -- <Name> <SourceBoundBlendStem> <OutputName>
import bpy, os, sys, math
import numpy as np
from mathutils import Vector, Matrix
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from alib import ROOT

NAME, SRC, OUTNAME = sys.argv[sys.argv.index("--") + 1:][:3]
OUT = os.path.join(ROOT, "export", "SKEL"); os.makedirs(OUT, exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=os.path.join(ROOT, "blend", f"GEN_{NAME}.blend"))
for o in list(bpy.data.objects):
    if o.name != f"GEN_{NAME}":
        bpy.data.objects.remove(o, do_unlink=True)
gen = bpy.data.objects[f"GEN_{NAME}"]
with bpy.data.libraries.load(os.path.join(ROOT, "blend", f"{SRC}_Bound.blend")) as (src, dst):
    dst.objects = list(src.objects)
for o in dst.objects:
    bpy.context.scene.collection.objects.link(o)
arm = next(o for o in dst.objects if o.type == 'ARMATURE')
srcmesh = next(o for o in dst.objects if o.type == 'MESH' and o.name.startswith("SKM_"))
for o in dst.objects:
    if o not in (arm, srcmesh) and o.type != "EMPTY":
        bpy.data.objects.remove(o, do_unlink=True)
bpy.context.view_layer.update()
MW = arm.matrix_world

def head(n):
    return MW @ arm.data.bones[n].head_local

# 1) orient + scale the generated model to the source: face the same way (source faces Manny's forward)
mf = head("ball_l") - head("foot_l"); mf.z = 0; mf.normalize()
ang = Vector((0, -1)).angle_signed(mf.to_2d())
gen.matrix_world = Matrix.Rotation(-ang, 4, 'Z') @ gen.matrix_world
bpy.context.view_layer.update()
S = np.array([srcmesh.matrix_world @ v.co for v in srcmesh.data.vertices])
G = np.array([gen.matrix_world @ v.co for v in gen.data.vertices])
k = (S[:, 2].max() - S[:, 2].min()) / (G[:, 2].max() - G[:, 2].min())
gen.matrix_world = Matrix.Translation(Vector((S[:, 0].mean() - G[:, 0].mean() * k, S[:, 1].mean() - G[:, 1].mean() * k, S[:, 2].min() - G[:, 2].min() * k))) @ Matrix.Scale(k, 4) @ gen.matrix_world
bpy.context.view_layer.update()
bpy.ops.object.select_all(action='DESELECT'); gen.select_set(True); bpy.context.view_layer.objects.active = gen
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
G = np.array([v.co[:] for v in gen.data.vertices])
print("GEN_SCALE_TO_MANNY", k)

# 2) find where the generated model's hands are, and swing Manny's arms down to them
H = G[:, 2].max()
fwd = Vector((mf.x, mf.y, 0))
side_axis = Vector((0, 0, 1)).cross(fwd).normalized()          # points to the character's left
lat = G @ np.array(side_axis[:])
targets = {}
for side, sgn in (("l", 1), ("r", -1)):
    sh = head(f"upperarm_{side}")
    shl = float(np.array(sh[:]) @ np.array(side_axis[:]))
    # arm region: outside the torso, between hip and shoulder height
    m = (sgn * lat > abs(shl) * 0.85) & (G[:, 2] < sh.z - 0.15) & (G[:, 2] > 0.35 * H)
    if m.sum() < 20:
        continue
    pts = G[m]
    low = pts[pts[:, 2] < np.percentile(pts[:, 2], 8)]
    targets[side] = Vector(low.mean(0))
    print("HAND", side, tuple(round(x, 3) for x in targets[side]))
bpy.context.view_layer.objects.active = arm
bpy.ops.object.mode_set(mode='POSE')
for side, tgt in targets.items():
    for bone, child in ((f"upperarm_{side}", f"lowerarm_{side}"), (f"lowerarm_{side}", f"hand_{side}")):
        bpy.context.view_layer.update()
        pb = arm.pose.bones[bone]
        h = arm.matrix_world @ pb.head; c = arm.matrix_world @ arm.pose.bones[child].head
        a_ = (c - h).normalized(); b_ = (tgt - h).normalized()
        q = a_.rotation_difference(b_)
        Mw = arm.matrix_world @ pb.matrix
        pb.matrix = arm.matrix_world.inverted() @ (Matrix.Translation(h) @ q.to_matrix().to_4x4() @ Matrix.Translation(-h) @ Mw)
bpy.ops.object.mode_set(mode='OBJECT')
bpy.context.view_layer.update()

# 3) copy weights from the posed source body by nearest surface
for g in list(gen.vertex_groups):
    gen.vertex_groups.remove(g)
for g in srcmesh.vertex_groups:
    gen.vertex_groups.new(name=g.name)
dt = gen.modifiers.new("dt", 'DATA_TRANSFER'); dt.object = srcmesh
dt.use_vert_data = True; dt.data_types_verts = {'VGROUP_WEIGHTS'}; dt.vert_mapping = 'POLYINTERP_NEAREST'
dt.layers_vgroup_select_src = 'ALL'; dt.layers_vgroup_select_dst = 'NAME'
bpy.ops.object.select_all(action='DESELECT'); gen.select_set(True); bpy.context.view_layer.objects.active = gen
bpy.ops.object.modifier_apply(modifier=dt.name)

# 3b) keep belts, pouches and skirts on the body: inside the torso's width and below the chest, arm bones lose their
#     influence (it goes to the pelvis/spine weights that are already there), so swinging arms don't drag them along
ARMS = [g.name for g in gen.vertex_groups if any(t in g.name for t in ("clavicle", "upperarm", "lowerarm", "hand", "thumb", "index", "middle", "ring", "pinky"))]
gi = {g.index: g.name for g in gen.vertex_groups}
shl = abs(float(np.array(head("upperarm_l")[:]) @ np.array(side_axis[:])))
chest_z = head("spine_03").z
for v in gen.data.vertices:
    co = v.co
    if abs(co.dot(side_axis)) < 0.75 * shl and co.z < chest_z:
        arm_w = [(g.group, g.weight) for g in v.groups if gi[g.group] in ARMS]
        moved = sum(w for _, w in arm_w)
        if moved > 0:
            for gidx, _ in arm_w:
                gen.vertex_groups[gi[gidx]].remove([v.index])
            gen.vertex_groups["pelvis"].add([v.index], moved, 'ADD')

# 4) keep the model's own pose as its bind pose: make the posed rig the rest pose. Unreal skins each mesh against
#    its own bind pose, and Manny's animations set absolute bone rotations, so the arms still follow every animation.
bpy.context.view_layer.objects.active = arm
bpy.ops.object.mode_set(mode='POSE'); bpy.ops.pose.select_all(action='SELECT'); bpy.ops.pose.armature_apply(selected=False)
bpy.ops.object.mode_set(mode='OBJECT')

# 5) bind to Manny (pose cleared) and export
bpy.data.objects.remove(srcmesh, do_unlink=True)
gen.parent = arm; gen.matrix_parent_inverse = arm.matrix_world.inverted()
m2 = gen.modifiers.new("Armature", 'ARMATURE'); m2.object = arm
gen.name = gen.data.name = OUTNAME
bpy.ops.object.select_all(action='DESELECT'); arm.select_set(True); gen.select_set(True)
texdir = os.path.join(ROOT, "gen", "kaggle", "tex"); os.makedirs(texdir, exist_ok=True)
for img in bpy.data.images:     # generated textures arrive packed in the GLB: give them files so the FBX can carry them
    if img.type == 'IMAGE' and img.packed_file:
        img.unpack(method='WRITE_LOCAL'); continue
    if img.type == 'IMAGE' and img.has_data and not img.filepath:
        img.filepath_raw = os.path.join(texdir, f"{OUTNAME}_{img.name}.png"); img.file_format = 'PNG'; img.save()
bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, OUTNAME + ".fbx"), use_selection=True, add_leaf_bones=False, bake_anim=False,
                         apply_scale_options='FBX_SCALE_ALL', mesh_smooth_type='FACE', use_armature_deform_only=False,
                         primary_bone_axis='Y', secondary_bone_axis='X', path_mode='COPY')
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ROOT, "blend", OUTNAME + "_Bound.blend"))
print("BOUND", OUTNAME, "scale_in_ue", 1.0 / k * (1.0))
