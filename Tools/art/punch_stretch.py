# Run: /Applications/Blender.app/Contents/MacOS/Blender -b -P Tools/art/punch_stretch.py -- ArtSource/export/SKEL/SKM_Ananse.fbx [more .fbx]
# Target: Manny-like (SKM_Manny_Simple has 4 torn edges; aim for under ~20 per character).
# Blender -b -P punch_stretch.py -- <fbx> [<fbx>...]
# Puts each skinned mesh in a right-arm punch (upper arm forward, forearm straight) and measures how much each
# mesh edge stretches or squashes, grouped by body region (the edge's dominant bone). Also counts weight bleed:
# vertices that take >= 0.2 from an arm bone AND >= 0.2 from a spine/pelvis bone.
import bpy, sys, math
import numpy as np
from mathutils import Vector, Matrix

REGION = [("finger", ("thumb", "index", "middle", "ring", "pinky")), ("hand", ("hand",)), ("forearm", ("lowerarm",)),
          ("upperarm", ("upperarm",)), ("shoulder", ("clavicle",)), ("chest", ("spine_04", "spine_05", "neck")),
          ("belly", ("spine_01", "spine_02", "spine_03")), ("hips", ("pelvis",)), ("legs", ("thigh", "calf", "foot", "ball")),
          ("head", ("head",))]
ARM = ("clavicle", "upperarm", "lowerarm", "hand", "thumb", "index", "middle", "ring", "pinky")
TORSO = ("spine", "pelvis", "neck")

def region(name):
    for r, keys in REGION:
        if any(k in name for k in keys):
            return r
    return "other"

def run(path):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=path)
    arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
    me = max((o for o in bpy.data.objects if o.type == 'MESH'), key=lambda o: len(o.data.vertices))
    dg = bpy.context.evaluated_depsgraph_get()
    def verts():
        e = me.evaluated_get(bpy.context.evaluated_depsgraph_get())
        return np.array([(me.matrix_world @ v.co)[:] for v in e.data.vertices])
    rest = verts()
    edges = np.array([e.vertices[:] for e in me.data.edges])
    gi = {g.index: g.name for g in me.vertex_groups}
    dom = []; bleed = {}
    for v in me.data.vertices:
        ws = [(gi[g.group], g.weight) for g in v.groups if g.weight > 0]
        dom.append(region(max(ws, key=lambda x: x[1])[0]) if ws else "none")
        a = sum(w for n, w in ws if any(k in n for k in ARM)); t = sum(w for n, w in ws if any(k in n for k in TORSO))
        if a >= 0.2 and t >= 0.2:
            r = region(max(ws, key=lambda x: x[1])[0]); bleed[r] = bleed.get(r, 0) + 1
    # punch: right upper arm straight forward at shoulder height, forearm in line
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode='POSE')
    MW = arm.matrix_world
    fwd = None
    pl = arm.pose.bones.get("foot_l"); bl = arm.pose.bones.get("ball_l")
    if pl and bl:
        f = (MW @ bl.head) - (MW @ pl.head); f.z = 0; fwd = f.normalized()
    fwd = fwd or Vector((0, -1, 0))
    for bone, child in (("upperarm_r", "lowerarm_r"), ("lowerarm_r", "hand_r")):
        bpy.context.view_layer.update()
        pb = arm.pose.bones[bone]
        h = MW @ pb.head; c = MW @ arm.pose.bones[child].head
        q = (c - h).normalized().rotation_difference(fwd)
        Mw = MW @ pb.matrix
        pb.matrix = MW.inverted() @ (Matrix.Translation(h) @ q.to_matrix().to_4x4() @ Matrix.Translation(-h) @ Mw)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.context.view_layer.update()
    posed = verts()
    L0 = np.linalg.norm(rest[edges[:, 0]] - rest[edges[:, 1]], axis=1)
    L1 = np.linalg.norm(posed[edges[:, 0]] - posed[edges[:, 1]], axis=1)
    ok = L0 > 1e-5
    ratio = np.where(ok, L1 / np.maximum(L0, 1e-5), 1.0)
    H = rest[:, 2].max() - rest[:, 2].min()
    print(f"PUNCH {path.split('/')[-1]} verts {len(rest)} height {H:.2f}")
    regs = {}
    for k, (a, b) in enumerate(edges):
        if not ok[k]:
            continue
        r = dom[a] if dom[a] == dom[b] else min(dom[a], dom[b])
        regs.setdefault(r, []).append(ratio[k])
    for r, vals in sorted(regs.items()):
        v = np.array(vals)
        bad = np.mean((v > 1.4) | (v < 0.6)) * 100
        print(f"PUNCH   {r:9s} edges {len(v):6d}  stretched>1.4 {np.mean(v > 1.4) * 100:5.1f}%  squashed<0.6 {np.mean(v < 0.6) * 100:5.1f}%  worst x{v.max():.1f}")
    pairs = {}
    for k, (a, b) in enumerate(edges):
        if ok[k] and ratio[k] > 3.0:
            key = " <-> ".join(sorted((dom[a], dom[b]))); pairs[key] = pairs.get(key, 0) + 1
    print("PUNCH   torn edges (x3+) by region pair: " + ", ".join(f"{k} {n}" for k, n in sorted(pairs.items(), key=lambda x: -x[1])[:8]))
    print("PUNCH   bleed (arm>=0.2 and torso>=0.2) by region: " + ", ".join(f"{k} {n}" for k, n in sorted(bleed.items())))

for p in sys.argv[sys.argv.index("--") + 1:]:
    try:
        run(p)
    except Exception as e:
        print("PUNCH", p, "ERROR", e)
