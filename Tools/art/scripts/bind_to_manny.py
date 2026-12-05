# Skin a built character onto the UE5 Mannequin skeleton (SK_Mannequin) so the project's existing
# animations play on it. The character is posed to Manny's limb directions and uniformly scaled; Manny's
# skeleton is left untouched, so the result imports onto /Game/Characters/Mannequins/Meshes/SK_Mannequin.
# Usage: Blender -b -P bind_to_manny.py -- <CharacterBlendName> <OutputName>
import bpy, os, sys, math
import numpy as np
from mathutils import Vector, Matrix
from mathutils.kdtree import KDTree
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from alib import ROOT

args = sys.argv[sys.argv.index("--") + 1:]
CHAR, OUTNAME = args[0], args[1]
MANNY = os.environ.get("MANNY_FBX", os.path.join(ROOT, "ue", "SKM_Manny_Simple.fbx"))
OUT = os.path.join(ROOT, "export", "SKEL"); os.makedirs(OUT, exist_ok=True)

bpy.ops.wm.open_mainfile(filepath=os.path.join(ROOT, "blend", CHAR + ".blend"))
rig = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
meshes = [o for o in bpy.data.objects if o.type == 'MESH' and not o.name.startswith("SM_")]
body = next((o for o in meshes if (o.name.endswith('_Body') or o.name.startswith('SKM_')) and any(m.type == 'ARMATURE' for m in o.modifiers)), None) \
    or next(o for o in meshes if any(m.type == 'ARMATURE' for m in o.modifiers))
# 1) one mesh: join clothing and gear into the body, then give unweighted verts their nearest body weights
weighted_n = len(body.data.vertices)
bpy.ops.object.select_all(action='DESELECT')
for o in meshes:
    o.select_set(True)
bpy.context.view_layer.objects.active = body
bpy.ops.object.join()
me = body.data
groups = {g.index: g.name for g in body.vertex_groups}
W = [dict() for _ in me.vertices]
for v in me.vertices:
    for g in v.groups:
        if g.weight > 0.001:
            W[v.index][g.group] = g.weight
kd = KDTree(weighted_n)
for i in range(weighted_n):
    if W[i] and any(groups[k] not in ("body", "Left", "Right", "Mid") and not groups[k].startswith(("helper", "joint")) for k in W[i]):
        kd.insert(me.vertices[i].co, i)
kd.balance()
for v in me.vertices[weighted_n:]:
    near = kd.find_n(v.co, 4)
    acc = {}
    tot = 0
    for co, idx, d in near:
        w_ = 1.0 / max(d, 1e-4); tot += w_
        for k, val in W[idx].items():
            acc[k] = acc.get(k, 0) + val * w_
    # cloth hanging over the legs (skirts, robes, strips) follows the hips more than the legs,
    # so legs swing inside it instead of dragging it apart
    named = {}
    for k, val in acc.items():
        n = groups[k]
        if n.startswith(("calf_", "foot_", "ball_")):
            n = "thigh_" + n[-1]
        named[n] = named.get(n, 0) + val / tot
    for side in ("l", "r"):
        t = named.pop("thigh_" + side, 0.0)
        if t:
            named["thigh_" + side] = t * 0.45
            named["pelvis"] = named.get("pelvis", 0) + t * 0.55
    for n, val in named.items():
        if n not in body.vertex_groups:
            body.vertex_groups.new(name=n)
        body.vertex_groups[n].add([v.index], val, 'REPLACE')

# 2) bring in Manny
bpy.ops.import_scene.fbx(filepath=MANNY, use_anim=False, ignore_leaf_bones=False, automatic_bone_orientation=False)
manny = next(o for o in bpy.context.selected_objects if o.type == 'ARMATURE')
manny_meshes = [o for o in bpy.context.selected_objects if o.type == 'MESH']
MW = manny.matrix_world


def mhead(name):
    return MW @ manny.data.bones[name].head_local

# face the character the same way as Manny: Manny forward = direction from foot to ball
mf = (mhead("ball_l") - mhead("foot_l")); mf.z = 0; mf.normalize()
cf = Vector((0, -1, 0))                                   # MPFB characters face -Y
ang = cf.to_2d().angle_signed(mf.to_2d())
R = Matrix.Rotation(-ang, 4, 'Z')
for o in (rig, body):
    o.matrix_world = R @ o.matrix_world
bpy.context.view_layer.update()

# uniform scale so the head joints line up in height
def rhead(name):
    return rig.matrix_world @ rig.data.bones[name].head_local
s = mhead("head").z / rhead("head").z
for o in (rig, body):
    o.matrix_world = Matrix.Scale(s, 4) @ o.matrix_world
bpy.context.view_layer.update()
print("CHAR_SCALE_IN_UE", 1.0 / s)

# 3) pose the MPFB rig's limbs onto Manny's limb directions (rotation only)
CHAINS = []
for side in ("l", "r"):
    CHAINS += [(f"clavicle_{side}", f"upperarm_{side}"), (f"upperarm_{side}", f"lowerarm_{side}"), (f"lowerarm_{side}", f"hand_{side}"),
               (f"hand_{side}", f"middle_01_{side}"), (f"thigh_{side}", f"calf_{side}"), (f"calf_{side}", f"foot_{side}"), (f"foot_{side}", f"ball_{side}")]
    for f in ("index", "middle", "ring", "pinky", "thumb"):
        CHAINS += [(f"{f}_01_{side}", f"{f}_02_{side}"), (f"{f}_02_{side}", f"{f}_03_{side}")]
bpy.context.view_layer.objects.active = rig
bpy.ops.object.mode_set(mode='POSE')
for bone, child in CHAINS:
    if bone not in rig.pose.bones or child not in rig.pose.bones or bone not in manny.data.bones or child not in manny.data.bones:
        continue
    bpy.context.view_layer.update()
    pb = rig.pose.bones[bone]
    h = rig.matrix_world @ pb.head; c = rig.matrix_world @ rig.pose.bones[child].head
    a = (c - h).normalized(); b = (mhead(child) - mhead(bone)).normalized()
    q = a.rotation_difference(b)
    Mw = rig.matrix_world @ pb.matrix
    Mw = Matrix.Translation(h) @ q.to_matrix().to_4x4() @ Matrix.Translation(-h) @ Mw
    pb.matrix = rig.matrix_world.inverted() @ Mw
bpy.ops.object.mode_set(mode='OBJECT')
bpy.context.view_layer.update()

# 4) bake the pose into the mesh and drop the MPFB rig
bpy.ops.object.select_all(action='DESELECT'); body.select_set(True); bpy.context.view_layer.objects.active = body
for m in list(body.modifiers):
    if m.type == 'ARMATURE':
        bpy.ops.object.modifier_apply(modifier=m.name)
mw = body.matrix_world.copy(); body.parent = None; body.matrix_world = mw
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
bpy.data.objects.remove(rig, do_unlink=True)

# 5) rename weight groups to Manny's bones and parent to Manny
REN = {"spine_02": "spine_03", "spine_03": "spine_05", "Root": "pelvis"}
for g in list(body.vertex_groups):
    n = g.name
    if n in REN:
        tgt = REN[n]
        if tgt in body.vertex_groups:
            # merge into an existing group
            idx = g.index
            for v in body.data.vertices:
                for gg in v.groups:
                    if gg.group == idx:
                        body.vertex_groups[tgt].add([v.index], gg.weight, 'ADD')
            body.vertex_groups.remove(g)
        else:
            g.name = tgt
for g in list(body.vertex_groups):
    if g.name not in manny.data.bones:
        body.vertex_groups.remove(g)
for o in manny_meshes:
    bpy.data.objects.remove(o, do_unlink=True)
# body is in world space; parent keeping transform
body.parent = manny
body.matrix_parent_inverse = manny.matrix_world.inverted()
mod = body.modifiers.new("Armature", 'ARMATURE'); mod.object = manny
body.name = OUTNAME; body.data.name = OUTNAME

# 5b) bake the graded, tinted skin (photo texture x vertex tint x grade) into one plain texture for Unreal
def bake_skin(obj, res=2048):
    for slot_i, slot in enumerate(obj.material_slots):
        m = slot.material
        if not m or not any(n.type == 'HUE_SAT' for n in m.node_tree.nodes):
            continue
        nt = m.node_tree
        bsdf = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED')
        src = bsdf.inputs["Base Color"].links[0].from_socket
        out = next(n for n in nt.nodes if n.type == 'OUTPUT_MATERIAL')
        old = out.inputs["Surface"].links[0].from_socket
        em = nt.nodes.new("ShaderNodeEmission"); nt.links.new(src, em.inputs["Color"]); nt.links.new(em.outputs["Emission"], out.inputs["Surface"])
        img = bpy.data.images.new(f"T_{OUTNAME}_Skin_D", res, res)
        tex = nt.nodes.new("ShaderNodeTexImage"); tex.image = img
        for n in nt.nodes: n.select = False
        tex.select = True; nt.nodes.active = tex
        sc = bpy.context.scene; sc.render.engine = 'CYCLES'; sc.cycles.device = 'CPU'; sc.cycles.samples = 1
        sc.render.bake.margin = 8
        bpy.ops.object.select_all(action='DESELECT'); obj.select_set(True); bpy.context.view_layer.objects.active = obj
        # bake only this material: temporarily give other materials a dummy active image node isn't needed; Cycles bakes the
        # active image node of every material, so other materials keep no active image and are skipped with a warning.
        bpy.ops.object.bake(type='EMIT', use_clear=True, margin=8)
        img.filepath_raw = os.path.join(OUT, f"T_{OUTNAME}_Skin_D.png"); img.file_format = 'PNG'; img.save()
        nt.links.new(old, out.inputs["Surface"])
        nt.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
        for n in list(nt.nodes):
            if n.type in ('HUE_SAT', 'MIX_RGB', 'VERTEX_COLOR', 'EMISSION') or (n.type == 'MIX'):
                nt.nodes.remove(n)
        m.name = f"M_{OUTNAME}_Skin"
        print("BAKED", img.filepath_raw)

try:
    bake_skin(body)
except Exception as e:
    print("BAKE_FAILED", e)

# 6) export the armature + mesh with the same bone settings the import used
bpy.ops.object.select_all(action='DESELECT'); manny.select_set(True); body.select_set(True)
bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, OUTNAME + ".fbx"), use_selection=True, add_leaf_bones=False,
                         bake_anim=False, apply_scale_options='FBX_SCALE_ALL', mesh_smooth_type='FACE', use_armature_deform_only=False,
                         primary_bone_axis='Y', secondary_bone_axis='X', path_mode='COPY')
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ROOT, "blend", OUTNAME + "_Bound.blend"))
print("BOUND", OUTNAME, "scale_in_ue", 1.0 / s)
