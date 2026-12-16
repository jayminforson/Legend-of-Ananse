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
HAND_INIT = {sd: arm.data.bones[f'hand_{sd}'].matrix_local.copy() for sd in ('l', 'r')}
GRAFT = os.environ.get('GRAFT', '0') == '1'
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
    if os.environ.get("HANDPICK", "extreme") == "extreme":
        # A-pose: the hand is the most outward part below the shoulder; its tip is the point there farthest from the shoulder
        ext = pts[np.argmax(sgn * (pts @ np.array(side_axis[:])))]
        near = pts[np.linalg.norm(pts - ext, axis=1) < 0.14 * H / 1.8]
        tip = near[np.argmax(np.linalg.norm(near - np.array(sh[:]), axis=1))]
        targets[side] = Vector(tip)
    else:
        low = pts[pts[:, 2] < np.percentile(pts[:, 2], 8)]
        targets[side] = Vector(low.mean(0))
    print("HAND", side, tuple(round(x, 3) for x in targets[side]))
bpy.context.view_layer.objects.active = arm
bpy.ops.object.mode_set(mode='POSE')
for side, tip_ in targets.items():
    sh_ = head(f"upperarm_{side}")
    tgt = tip_ + (sh_ - tip_).normalized() * (0.105 * H)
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

# 4a) the generated arms are often longer than Manny's: stretch each arm chain (about the shoulder) so the wrist lands
#     on the model's wrist, otherwise the model's hands sit below the hand bone and get skinned to the thighs.
if os.environ.get("FITARMS", "1") == "1":
    Mi = arm.matrix_world.inverted()
    bpy.ops.object.mode_set(mode='EDIT'); eb = arm.data.edit_bones
    for side, tip in targets.items():
        sh = arm.matrix_world @ eb[f"upperarm_{side}"].head
        hand = arm.matrix_world @ eb[f"hand_{side}"].head
        wrist = tip + (sh - tip).normalized() * (0.105 * H)
        f = (wrist - sh).length / max((hand - sh).length, 1e-6)
        f = min(max(f, 0.85), 1.35)
        shl_ = eb[f"upperarm_{side}"].head.copy()
        sub = [b for b in eb[f"upperarm_{side}"].children_recursive]
        for b in sub:
            b.head = shl_ + (b.head - shl_) * f; b.tail = shl_ + (b.tail - shl_) * f
        eb[f"upperarm_{side}"].tail = shl_ + (eb[f"upperarm_{side}"].tail - shl_) * f
        print("ARMFIT", side, round(f, 3), flush=True)
    bpy.ops.object.mode_set(mode='OBJECT')

# 4b) capsule weights: copied weights from a differently-shaped body let arms grab cloth, bags and the torso, which
#     then stretch like rubber in punches. Instead each vertex goes to the bone capsule it sits in (distance to the
#     bone segment over that limb's thickness), blended only with that bone's parent/children near joints, then
#     smoothed along the surface. Arm bones never take vertices inside the torso below the chest. Fingers on these
#     generated hands are fused, so the whole hand rides the hand bone (no crooked finger bends).
if os.environ.get("WEIGHTS", "capsule") == "capsule":
    B = arm.data.bones
    MWa = arm.matrix_world
    def P(n): return np.array((MWa @ B[n].head_local)[:])
    def T(n): return np.array((MWa @ B[n].tail_local)[:])
    SEG = {"pelvis": ("pelvis", "spine_01", .16), "spine_01": ("spine_01", "spine_02", .16), "spine_02": ("spine_02", "spine_03", .16),
           "spine_03": ("spine_03", "spine_04", .16), "spine_04": ("spine_04", "spine_05", .16), "spine_05": ("spine_05", "neck_01", .15),
           "neck_01": ("neck_01", "head", .065), "head": ("head", None, .10)}
    for s_ in ("l", "r"):
        SEG.update({f"clavicle_{s_}": (f"clavicle_{s_}", f"upperarm_{s_}", .07), f"upperarm_{s_}": (f"upperarm_{s_}", f"lowerarm_{s_}", .055),
                    f"lowerarm_{s_}": (f"lowerarm_{s_}", f"hand_{s_}", .045), f"hand_{s_}": (f"hand_{s_}", f"middle_01_{s_}", .045),
                    f"thigh_{s_}": (f"thigh_{s_}", f"calf_{s_}", .09), f"calf_{s_}": (f"calf_{s_}", f"foot_{s_}", .06),
                    f"foot_{s_}": (f"foot_{s_}", f"ball_{s_}", .05), f"ball_{s_}": (f"ball_{s_}", None, .04)})
    NB = {"pelvis": ["spine_01", "thigh_l", "thigh_r"], "spine_01": ["pelvis", "spine_02"], "spine_02": ["spine_01", "spine_03"],
          "spine_03": ["spine_02", "spine_04"], "spine_04": ["spine_03", "spine_05", "clavicle_l", "clavicle_r"],
          "spine_05": ["spine_04", "neck_01", "clavicle_l", "clavicle_r"], "neck_01": ["spine_05", "head"], "head": ["neck_01"]}
    for s_ in ("l", "r"):
        NB.update({f"clavicle_{s_}": ["spine_05", "spine_04", f"upperarm_{s_}"], f"upperarm_{s_}": [f"clavicle_{s_}", f"lowerarm_{s_}"],
                   f"lowerarm_{s_}": [f"upperarm_{s_}", f"hand_{s_}"], f"hand_{s_}": [f"lowerarm_{s_}"],
                   f"thigh_{s_}": ["pelvis", f"calf_{s_}"], f"calf_{s_}": [f"thigh_{s_}", f"foot_{s_}"], f"foot_{s_}": [f"calf_{s_}", f"ball_{s_}"],
                   f"ball_{s_}": [f"foot_{s_}"]})
    names = list(SEG); idx = {n: i for i, n in enumerate(names)}
    def solve(forbid=None):
        # mesh vertices in armature space
        V = np.array([(gen.matrix_world @ v.co)[:] for v in gen.data.vertices])
        A = []; Bv = []; R = []
        for n in names:
            a0, b0, r = SEG[n]; pa = P(a0)
            if b0: pb = P(b0)
            elif n == "head": pb = pa + (T(n) - pa) / max(np.linalg.norm(T(n) - pa), 1e-6) * 0.18
            else: pb = T(a0)
            if n.startswith("hand"): pb = pa + (pb - pa) * 1.6
            A.append(pa); Bv.append(pb); R.append(r)
        A = np.array(A); Bv = np.array(Bv); R = np.array(R) * (H / 1.8 if False else 1.0)
        D = np.empty((len(V), len(names)), np.float32)
        for j in range(len(names)):
            ab = Bv[j] - A[j]; t = np.clip(((V - A[j]) @ ab) / max(ab @ ab, 1e-9), 0, 1)
            D[:, j] = np.linalg.norm(V - (A[j] + t[:, None] * ab), axis=1) / R[j]
        # forbid arms inside the torso below the chest, and legs above the pelvis
        sa = np.array(side_axis[:]); latv = V @ sa
        shl_a = abs(float(P("upperarm_l") @ sa)); chest = P("spine_03")[2]; pel = P("pelvis")[2]
        armcols = [idx[n] for n in names if any(k in n for k in ("upperarm", "lowerarm", "hand"))]
        legcols = [idx[n] for n in names if any(k in n for k in ("thigh", "calf", "foot", "ball"))]
        inside = (np.abs(latv) < 0.8 * shl_a) & (V[:, 2] < chest)
        D[np.ix_(inside, armcols)] = 1e6
        D[np.ix_(V[:, 2] > pel + 0.05, legcols)] = 1e6
        LIM = float(os.environ.get("ARMLIM", "1.7"))
        for c_ in armcols:
            D[D[:, c_] > LIM * (1.25 if "upperarm" in names[c_] else 1.0), c_] = 1e6
        if forbid is not None:
            inside = inside | forbid
            D[np.ix_(forbid, armcols)] = 1e6
        best = D.argmin(1); W = np.zeros_like(D)
        for j, n in enumerate(names):
            m = best == j
            if not m.any(): continue
            cols = [j] + [idx[x] for x in NB[n]]
            dm = D[m][:, cols]; w = np.exp(-(dm - dm[:, :1]) / 0.35); w[dm > 1e5] = 0
            W[np.ix_(np.nonzero(m)[0], cols)] += w
        W /= W.sum(1, keepdims=True)
        E = np.array([e.vertices[:] for e in gen.data.edges])
        for _ in range(int(os.environ.get("SMOOTH", "4"))):
            acc = W.copy(); cnt = np.ones(len(W))
            np.add.at(acc, E[:, 0], W[E[:, 1]]); np.add.at(acc, E[:, 1], W[E[:, 0]])
            np.add.at(cnt, E[:, 0], 1); np.add.at(cnt, E[:, 1], 1)
            W = acc / cnt[:, None]
            _, wid_ = np.unique(np.round(V / 1e-4).astype(np.int64), axis=0, return_inverse=True); wid_ = wid_.ravel()
            Ws = np.zeros((wid_.max() + 1, W.shape[1])); np.add.at(Ws, wid_, W)
            Wc = np.bincount(wid_).astype(float); W = (Ws / Wc[:, None])[wid_]
            W[np.ix_(inside, armcols)] = 0; W /= W.sum(1, keepdims=True)

        return V, W, best, inside, D
    # hop distance between bones, to find faces that bridge unrelated parts (hand fused to the hip cloth, etc.)
    import collections
    hop = np.full((len(names), len(names)), 99)
    for i, n in enumerate(names):
        hop[i, i] = 0; dq = collections.deque([(n, 0)]); seen = {n}
        while dq:
            x, d_ = dq.popleft()
            for y in NB[x]:
                if y not in seen: seen.add(y); hop[i, idx[y]] = d_ + 1; dq.append((y, d_ + 1))
    V, W, best, inside, D = solve()
    armcols = [idx[n] for n in names if any(k in n for k in ("upperarm", "lowerarm", "hand"))]
    ARMPIT_Z = min(P("upperarm_l")[2], P("upperarm_r")[2]) - float(os.environ.get("PITDROP", "0.07")) * H / 1.8
    import bmesh
    if GRAFT:  # remove the generated (fused, crooked) hands; real hands are grafted on below
        hc = [idx["hand_l"], idx["hand_r"]]
        kill = np.zeros(len(V), bool)
        for sd in ("l", "r"):
            a0 = P(f"hand_{sd}"); b0 = a0 + (P(f"middle_01_{sd}") - a0) * 2.4
            ab = b0 - a0; t = np.clip(((V - a0) @ ab) / (ab @ ab), 0, 1)
            dd = np.linalg.norm(V - (a0 + t[:, None] * ab), axis=1)
            kill |= (dd < float(os.environ.get("HANDCUT", "0.075")) * H / 1.8) & (t > float(os.environ.get("HANDT", "0.08")))
        bm = bmesh.new(); bm.from_mesh(gen.data); bm.verts.ensure_lookup_table()
        bmesh.ops.delete(bm, geom=[bm.verts[i] for i in np.nonzero(kill)[0]], context='VERTS')
        bm.to_mesh(gen.data); bm.free(); gen.data.update()
        print("HANDS_REMOVED", int(kill.sum()), flush=True)
        V, W, best, inside, D = solve()
    bm = bmesh.new(); bm.from_mesh(gen.data); bm.verts.ensure_lookup_table()
    bad = []
    for f_ in bm.faces:
        bs = [best[v.index] for v in f_.verts]
        if max(hop[x, y] for x in bs for y in bs) > 2: bad.append(f_); continue
        # arm surface fused to the torso below the armpit: split it so the arm can lift away cleanly
        ar = any(x in armcols for x in bs); bo = any(names[x].startswith(("spine", "pelvis", "thigh")) for x in bs)
        if ar and bo and f_.calc_center_median().z < ARMPIT_Z: bad.append(f_); continue
        # skirt/robe faces spanning both legs: split (like a robe slit) so a stride doesn't tear it
        if idx["thigh_l"] in bs and idx["thigh_r"] in bs: bad.append(f_)
    bmesh.ops.delete(bm, geom=bad, context='FACES')
    loose = [v for v in bm.verts if not v.link_faces]
    bmesh.ops.delete(bm, geom=loose, context='VERTS')
    bm.to_mesh(gen.data); bm.free(); gen.data.update()
    # drop small loose islands left near the hands (leftover generated fingertips)
    bm = bmesh.new(); bm.from_mesh(gen.data); bm.verts.ensure_lookup_table()
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    seen = set(); drop = []
    tips = [np.array(t[:]) for t in targets.values()]
    for v in bm.verts:
        if v.index in seen: continue
        stack = [v]; isl = []; seen.add(v.index)
        while stack:
            x = stack.pop(); isl.append(x)
            for e in x.link_edges:
                y = e.other_vert(x)
                if y.index not in seen: seen.add(y.index); stack.append(y)
        if len(isl) < 400:
            c = np.mean([np.array(x.co[:]) for x in isl], 0)
            if min(np.linalg.norm(c - t_) for t_ in tips) < 0.25 * H / 1.8: drop += isl
    bmesh.ops.delete(bm, geom=drop, context='VERTS'); bm.to_mesh(gen.data); bm.free(); gen.data.update()
    print("CUT_BRIDGES", len(bad), "islands_dropped", len(drop), flush=True)
    V, W, best, inside, D = solve()
    # each arm keeps only its main connected piece; stray arm-weighted islands (cloth flaps next to the hand) go to the body
    E2 = np.array([e.vertices[:] for e in gen.data.edges])
    forbid = np.zeros(len(V), bool)
    for s_ in ("l", "r"):
        cols = [idx[f"upperarm_{s_}"], idx[f"lowerarm_{s_}"], idx[f"hand_{s_}"]]
        isarm = np.isin(best, cols)
        par = np.arange(len(V))
        def fnd(x):
            while par[x] != x:
                par[x] = par[par[x]]; x = par[x]
            return x
        _, wid = np.unique(np.round(V / 1e-4).astype(np.int64), axis=0, return_inverse=True); wid = wid.ravel()
        first = {}
        for i in np.nonzero(isarm)[0]:
            j = first.setdefault(wid[i], i)
            if j != i:
                ra, rb = fnd(i), fnd(j)
                if ra != rb: par[ra] = rb
        for a_, b_ in E2[isarm[E2[:, 0]] & isarm[E2[:, 1]]]:
            ra, rb = fnd(a_), fnd(b_)
            if ra != rb: par[ra] = rb
        roots = np.array([fnd(i) for i in np.nonzero(isarm)[0]])
        if len(roots) == 0: continue
        u, c = np.unique(roots, return_counts=True); main = u[np.argmax(c)]
        stray = np.nonzero(isarm)[0][roots != main]
        forbid[stray] = True
        print("STRAY", s_, len(stray), "main", c.max(), flush=True)
    V, W, best, inside, D = solve(forbid)
    for g in list(gen.vertex_groups): gen.vertex_groups.remove(g)
    groups = [gen.vertex_groups.new(name=n) for n in names]
    top = np.argsort(-W, 1)[:, :4]
    for vi in range(len(V)):
        ws = W[vi, top[vi]]; ws = ws / ws.sum()
        for j, w in zip(top[vi], ws):
            if w > 0.01: groups[j].add([vi], float(w), 'REPLACE')
    print("CAPSULE_WEIGHTS", len(V), flush=True)

    if GRAFT:  # graft the source body's hands (proper fingers, already skinned to Manny's hand + finger bones)
        src2 = srcmesh.copy(); src2.data = srcmesh.data.copy(); bpy.context.scene.collection.objects.link(src2)
        src2.modifiers.clear(); src2.parent = None
        sgi = {g.index: g.name for g in src2.vertex_groups}
        HN = ("hand_", "thumb_", "index_", "middle_", "ring_", "pinky_")
        Mw0 = srcmesh.matrix_world.copy(); MWi = arm.matrix_world.inverted()
        bm = bmesh.new(); bm.from_mesh(src2.data); bm.verts.ensure_lookup_table()
        dl = bm.verts.layers.deform.active
        drop = []; side_of = {}
        for v in bm.verts:
            hw = {"l": 0.0, "r": 0.0}
            for gidx, w in v[dl].items():
                n = sgi[gidx]
                if n.startswith(HN): hw[n[-1]] += w
            sd = max(hw, key=hw.get)
            if hw[sd] < float(os.environ.get("HANDW", "0.08")): drop.append(v); continue
            M = arm.data.bones[f"hand_{sd}"].matrix_local @ HAND_INIT[sd].inverted()
            v.co = gen.matrix_world.inverted() @ arm.matrix_world @ (M @ (MWi @ (Mw0 @ v.co)))
            v.tag = False; side_of[v.index] = (sd, hw[sd])
        # snap each grafted hand so its wrist band sits on the hand joint
        for sd in ("l", "r"):
            vs = [v for v in bm.verts if v.index in side_of and side_of[v.index][0] == sd]
            band = [v.co.copy() for v in vs if side_of[v.index][1] < 0.45]
            if not vs or not band: continue
            c = sum(band, Vector()) / len(band)
            hj = gen.matrix_world.inverted() @ arm.matrix_world @ arm.data.bones[f"hand_{sd}"].head_local
            off = hj - c
            for v in vs: v.co += off
            print("HAND_SNAP", sd, tuple(round(x, 3) for x in off), flush=True)
        bmesh.ops.delete(bm, geom=drop, context='VERTS')
        bm.to_mesh(src2.data); bm.free(); src2.matrix_world = gen.matrix_world.copy()
        for g in src2.vertex_groups:
            if g.name not in gen.vertex_groups: gen.vertex_groups.new(name=g.name)
        bpy.ops.object.select_all(action='DESELECT'); src2.select_set(True); gen.select_set(True)
        # match the grafted hands' skin tone to the character's forearms (baked into a copy of the hand texture)
        def base_img(o):
            for m in o.data.materials:
                if not m or not m.use_nodes: continue
                bsdf = next((n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED'), None)
                if bsdf and bsdf.inputs["Base Color"].links:
                    n = bsdf.inputs["Base Color"].links[0].from_node
                    if n.type == 'TEX_IMAGE': return m, n
            return None, None
        def sample(o, img, vids):
            w, h = img.size; px = np.empty(w * h * 4, np.float32); img.pixels.foreach_get(px); px = px.reshape(h, w, 4)
            uv = o.data.uv_layers.active.data; vset = set(vids); cols = []
            for poly in o.data.polygons:
                for li in poly.loop_indices:
                    if o.data.loops[li].vertex_index in vset:
                        u, v = uv[li].uv; cols.append(px[int(min(max(v, 0), 0.9999) * h), int(min(max(u, 0), 0.9999) * w), :3])
            return np.median(np.array(cols), 0) if cols else None
        gm, gn = base_img(gen); sm, sn = base_img(src2)
        if gm and sm:
            la = [idx["lowerarm_l"], idx["lowerarm_r"]]
            hh = np.array([P("hand_l"), P("hand_r")])
            dh = np.min(np.linalg.norm(V[:, None, :] - hh[None], axis=2), 1)
            wr = np.nonzero(np.isin(best, la) & (dh < 0.08 * H / 1.8))[0]
            c_gen = sample(gen, gn.image, wr); sg2 = {g.index: g.name for g in src2.vertex_groups}
            band2 = [v.index for v in src2.data.vertices if sum(g.weight for g in v.groups if sg2[g.group].startswith(HN)) < 0.6]
            c_src = sample(src2, sn.image, band2 or range(len(src2.data.vertices)))
            if c_gen is not None and c_src is not None:
                ratio = np.clip(c_gen / np.maximum(c_src, 1e-3), 0.2, 3.0); print("HAND_TINT", c_gen.round(3), c_src.round(3), ratio.round(2), flush=True)
                im = sn.image.copy(); im.name = f"T_{OUTNAME}_Hands_D"
                w, h = im.size; px = np.empty(w * h * 4, np.float32); im.pixels.foreach_get(px); px = px.reshape(-1, 4)
                px[:, :3] = np.clip(px[:, :3] * ratio, 0, 1); im.pixels.foreach_set(px.ravel())
                im.filepath_raw = os.path.join(ROOT, "textures", f"T_{OUTNAME}_Hands_D.png"); im.file_format = 'PNG'; im.save()
                hm = sm.copy(); hm.name = f"M_{OUTNAME}_Hands"
                next(n for n in hm.node_tree.nodes if n.type == 'TEX_IMAGE' and n.image == sn.image).image = im
                for i_, m in enumerate(src2.data.materials): src2.data.materials[i_] = hm
        bpy.context.view_layer.objects.active = gen; bpy.ops.object.join()
        print("HANDS_GRAFTED", flush=True)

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
os.makedirs(os.path.join(ROOT, "blend", "v2bound"), exist_ok=True)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ROOT, "blend", "v2bound", OUTNAME + "_Bound.blend"))
print("BOUND", OUTNAME, "scale_in_ue", 1.0 / k * (1.0))
