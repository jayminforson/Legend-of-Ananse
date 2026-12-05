# Prologue/Act I cast: hungry ghost, Grave-Keeper wraith, Owuo's herald, Ntikuma, Onini.
# Usage: Blender -b -P build_cast.py -- <who|all>
import bpy, bmesh, math, os, sys
import numpy as np
from mathutils import Vector
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from alib import *
from people import Person, cyl_uv, stripe_cloth, adinkra_cloth, cloth_material

who = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "all"


def tatter_hem(obj, amp=0.08, seed=1, below=None):
    """Push the lowest ring of a skirt up/down at random to tear the hem."""
    rng = np.random.default_rng(seed)
    zs = np.array([v.co.z for v in obj.data.vertices]); zmin = zs.min()
    lim = below if below is not None else zmin + 0.04
    for v in obj.data.vertices:
        if v.co.z < lim:
            a = math.atan2(v.co.x, v.co.y)
            v.co.z += amp * (0.5 + 0.5 * math.sin(a * 13 + rng.random() * 0.6)) * (0.6 + 0.8 * rng.random())


def hood(p, mat, scale=1.25, name="Hood"):
    J = p.J
    c = (J["head"] + J["head-2"]) / 2 + Vector((0, 0.01, 0.0))
    r = 0.13 * scale
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=32, v_segments=20, radius=r)
    for v in bm.verts:
        v.co.z *= 1.15
        if v.co.z < 0:   # flare down onto the shoulders as a short cape
            k = -v.co.z / r
            v.co.x *= 1 + 1.6 * k * k; v.co.y *= 1 + 0.9 * k * k; v.co.z *= 1 + 1.3 * k
        v.co += c
    face_open = [f for f in bm.faces if f.calc_center_median().y < c.y - r * 0.35 and
                 J["neck"].z + 0.02 < f.calc_center_median().z < c.z + r * 0.55]
    bmesh.ops.delete(bm, geom=face_open, context='FACES')
    bottom = [f for f in bm.faces if f.calc_center_median().z < J["neck"].z - 0.17]
    bmesh.ops.delete(bm, geom=bottom, context='FACES')
    o = new_obj_from_bm(f"{p.name}_{name}", bm, mat)
    s = o.modifiers.new("t", 'SOLIDIFY'); s.thickness = 0.008
    apply_mods(o); cyl_uv(o); shade_smooth(o, 70)
    return o


def save(name):
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ROOT, "blend", name + ".blend"))



def scale_to(objs, height):
    top = max((o.matrix_world @ v.co).z for o in objs if o.type == 'MESH' for v in o.data.vertices)
    k = height / top
    rigs = {o.parent for o in objs if o.parent and o.parent.type == 'ARMATURE'}
    for o in objs:
        if o.parent:
            mw = o.matrix_world.copy(); o.parent = None; o.matrix_world = mw
    for o in list(objs) + list(rigs):
        o.scale = (k, k, k)
        bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
        bpy.ops.object.transform_apply(location=True, scale=True)
        o.location = (0, 0, 0)
    for r in rigs:
        for o in objs:
            for m in o.modifiers:
                if m.type == 'ARMATURE':
                    m.object = r
    return k


def bend_forward(p, deg, above_joint="spine-2"):
    """Hunch: rotate everything above a spine joint forward about X."""
    from mathutils import Matrix
    pivot = p.J[above_joint]
    R = Matrix.Rotation(math.radians(deg), 4, 'X')
    for v in p.h.data.vertices:
        if v.co.z > pivot.z:
            w = min(1.0, (v.co.z - pivot.z) / 0.15)
            q = pivot + (R @ (v.co - pivot))
            v.co = v.co.lerp(q, w)
    p.V = np.array([v.co[:] for v in p.h.data.vertices])
    for k, j in list(p.J.items()):
        if j.z > pivot.z:
            w = min(1.0, (j.z - pivot.z) / 0.15)
            p.J[k] = j.lerp(pivot + (R @ (j - pivot)), w)


def calabash_bowl(mat, r=0.11):
    return lathe("bowl", [(0.0, -r * 0.55), (r * 0.6, -r * 0.5), (r * 0.95, -r * 0.2), (r, 0.0), (r * 0.92, 0.012), (r * 0.6, -r * 0.3), (0.0, -r * 0.42)], 20, mat, False, False)


# ------------------------------------------------------------------ hungry ghost (grey, half-faded villager)
def hungry_ghost():
    clear_scene()
    p = Person("HungryGhost", {"gender": 1.0, "age": 0.7, "muscle": 0.1, "weight": 0.0, "proportions": 0.3, "height": 0.6,
                               "cupsize": 0.5, "firmness": 0.0, "race": {"asian": 0.0, "caucasian": 0.0, "african": 1.0}},
               targets=(("l-cheek-trans-down", 1.0), ("r-cheek-trans-down", 1.0)),
               look={"skin": "middleage_african_male", "brows": "eyebrow010", "lashes": "eyelashes02"})
    J, h = p.J, p.h
    bend_forward(p, 14)
    p.paint(skin=(0.56, 0.58, 0.60), hair=(0.30, 0.31, 0.33), eye_glow=(0.02, 0.02, 0.03))
    p.grade(0.08, 1.9)      # drained of colour: grey, half-faded
    V = p.V
    # hollow eyes: darken the sockets around the eyes; outline fades below the knees (vertex alpha in UE)
    ca = h.data.color_attributes["Col"]
    cols = np.array([c.color[:] for c in ca.data])
    cols[:, :3] = np.maximum(cols[:, :3], 0.0)
    for e in ("l-eye", "r-eye"):
        d = np.linalg.norm(V - np.array(J[e]), axis=1)
        k = np.clip(1 - d / 0.03, 0, 1)[:, None]
        cols[:, :3] = cols[:, :3] * (1 - 0.9 * k)
    fade = np.clip((V[:, 2] - 0.15) / (J["l-knee"].z - 0.15), 0, 1)
    cols[:, 3] = fade
    ca.data.foreach_set("color", cols.ravel())
    bsdf = h.data.materials[0].node_tree.nodes["Principled BSDF"]
    bsdf.inputs["Emission Color"].default_value = (0.55, 0.65, 0.8, 1); bsdf.inputs["Emission Strength"].default_value = 0.08
    cloth = adinkra_cloth("Ghost_Cloth", (0.46, 0.47, 0.48), (0.26, 0.26, 0.28), ["adinkrahene", "akoma"], cells=3, seed=9, faded=0.0)
    wrap = p.wrap(cloth, offset=0.012, low=-0.2)
    sk = p.skirt(cloth, hem_frac=0.35, flare=0.2, folds=8)
    tatter_hem(sk, amp=0.12, seed=4)
    # clutching a food bowl in both hands, held to the chest
    gourd = mat_flat("M_Ghost_Bowl", (0.50, 0.46, 0.40), 0.8)
    bowl = calabash_bowl(gourd, 0.1)
    bowl.location = (0, J["spine-1"].y - 0.25, J["spine-1"].z - 0.05)
    apply_mods(bowl); bpy.ops.object.transform_apply(location=True)
    bowl.name = "SM_GhostBowl"
    parts = [h, wrap, sk] + p.assets
    k = scale_to(parts, 1.8)
    bowl.scale = (k, k, k); bowl.location = bowl.location * 0
    bpy.ops.object.select_all(action='DESELECT'); bowl.select_set(True); bpy.context.view_layer.objects.active = bowl
    bpy.ops.object.transform_apply(scale=True)
    bowl.location = (0, -0.45, 1.25)
    body = join(parts, "SKM_HungryGhost")
    save("HungryGhost")
    return body


# ------------------------------------------------------------------ grave-keeper wraith (2.2 m, clay pot head, hoe)
def grave_keeper():
    clear_scene()
    p = Person("GraveKeeper", {"gender": 1.0, "age": 0.9, "muscle": 0.2, "weight": 0.0, "proportions": 0.4, "height": 1.0,
                               "cupsize": 0.5, "firmness": 0.0, "race": {"asian": 0.0, "caucasian": 0.0, "african": 1.0}},
               look={"skin": "old_african_male"})
    bend_forward(p, 10)
    p.paint(skin=(0.26, 0.25, 0.25), hair=(0.2, 0.2, 0.2))
    p.grade(0.25, 0.75)     # ashen, grave-dusted
    skin = p.h.data.materials[0]
    glow = mat_flat("M_GraveKeeper_Glow", (0.6, 1.0, 0.4), 0.5, emit=(0.55, 1.0, 0.35), emit_strength=10.0)
    p.h.data.materials.clear(); p.h.data.materials.append(skin)
    # burial cloth wrapped tight (stained undyed cotton) with a dark-red-and-black funeral sash
    burial = mat_tex("M_GraveKeeper_Burial", stripe_cloth("T_GraveKeeper_Burial_D", (0.66, 0.62, 0.54),
                     [(0.1, 0.01, (0.45, 0.4, 0.34)), (0.5, 0.01, (0.45, 0.4, 0.34)), (0.9, 0.01, (0.45, 0.4, 0.34))], seed=13), 0.95)
    sash = adinkra_cloth("GraveKeeper_Sash", (0.42, 0.08, 0.05), (0.05, 0.03, 0.03), ["owuo_atwedee"], cells=3, seed=3, faded=0.1)
    under = p.wrap(burial, both_shoulders=True, offset=0.01, name="BurialWrap")
    over = p.wrap(sash, both_shoulders=False, offset=0.026, name="Sash")
    sk = p.skirt(burial, hem_frac=0.95, flare=0.18, folds=13)
    tatter_hem(sk, amp=0.06, seed=8)
    # clay pot over the head with two eye holes; green light inside
    J = p.J
    c = (J["head"] + J["head-2"]) / 2
    clay = mat_flat("M_GraveKeeper_Pot", (0.46, 0.26, 0.15), 0.9)
    pot = lathe("pot", [(0.075, 0.17), (0.09, 0.15), (0.13, 0.08), (0.155, -0.02), (0.15, -0.1), (0.125, -0.17), (0.13, -0.27), (0.14, -0.30)], 28, clay, cap_bottom=False, cap_top=True, wobble=0.04, seed=2)
    pot.location = c + Vector((0, 0.005, 0.02))
    apply_mods(pot); bpy.ops.object.transform_apply(location=True)
    bm = bmesh.new(); bm.from_mesh(pot.data)
    for side in (-1, 1):
        ec = c + Vector((side * 0.05, -0.15, 0.03))
        dead = [f for f in bm.faces if (f.calc_center_median() - ec).length < 0.03]
        bmesh.ops.delete(bm, geom=dead, context='FACES')
    bm.to_mesh(pot.data); bm.free()
    s_ = pot.modifiers.new("t", 'SOLIDIFY'); s_.thickness = 0.012; apply_mods(pot)
    eyes = []
    for side in (-1, 1):
        e = lathe(f"eyeglow{side}", [(0.0, -0.012), (0.016, 0.0), (0.0, 0.012)], 10, glow)
        e.location = c + Vector((side * 0.05, -0.12, 0.03)); apply_mods(e)
        bpy.ops.object.transform_apply(location=True); eyes.append(e)
    # a band of cord where the pot sits on the shoulders
    parts = [p.h, under, over, sk, pot] + eyes
    scale_to(parts, 2.2)
    body = join(parts, "SKM_GraveKeeper_Body")
    wood = mat_flat("M_Prop_DarkWood", (0.22, 0.14, 0.08), 0.8)
    iron = mat_flat("M_Prop_Iron", (0.22, 0.21, 0.2), 0.55, metal=0.8)
    handle = tube_along("SM_GraveKeeperHoe", [(0, 0, 0), (0, 0, 0.9), (0.02, 0, 1.8)], [0.024, 0.025, 0.026], 10, wood)
    bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:   # broad digging blade set across the handle end
        v.co = Vector((0.13 + v.co.x * 0.24, v.co.y * 0.014 + 0.0, 1.72 + v.co.z * (0.2 if v.co.x > 0 else 0.1)))
    blade = new_obj_from_bm("blade", bm, iron)
    hoe = join([handle, blade], "SM_GraveKeeperHoe")
    clay2 = mat_flat("M_Prop_Clay", (0.42, 0.22, 0.12), 0.9)
    lamp = lathe("SM_GraveKeeperLantern", [(0.0, -0.09), (0.06, -0.085), (0.095, -0.03), (0.1, 0.02), (0.07, 0.07), (0.04, 0.09), (0.045, 0.11)], 20, clay2)
    flame = lathe("flame", [(0.0, 0.08), (0.025, 0.1), (0.018, 0.14), (0.0, 0.18)], 10, glow)
    ring = tube_along("ring", [(-0.045, 0, 0.1), (-0.03, 0, 0.2), (0.03, 0, 0.2), (0.045, 0, 0.1)], [0.006] * 4, 6, iron)
    lantern = join([lamp, flame, ring], "SM_GraveKeeperLantern")
    hoe.location = (-0.7, -0.15, 0); lantern.location = (0.7, -0.3, 1.1)
    save("GraveKeeper")
    return body


# ------------------------------------------------------------------ Owuo's Herald, the Drummer (2.4 m)
def herald():
    clear_scene()
    p = Person("OwuoHerald", {"gender": 1.0, "age": 0.8, "muscle": 0.15, "weight": 0.0, "proportions": 1.0, "height": 1.0,
                              "cupsize": 0.5, "firmness": 0.0, "race": {"asian": 0.0, "caucasian": 0.0, "african": 1.0}},
               look={"skin": "old_african_male"})
    bend_forward(p, 28, "spine-2")
    p.paint(skin=(0.30, 0.29, 0.29), hair=(0.1, 0.1, 0.1))
    p.grade(0.15, 0.6)      # drained, the grey of the land of the dead
    skin = p.h.data.materials[0]
    J = p.J
    wood = mat_flat("M_Herald_Wood", (0.30, 0.17, 0.09), 0.6)
    drumskin = mat_flat("M_Herald_DrumSkin", (0.80, 0.70, 0.55), 0.7)
    peg = mat_flat("M_Herald_Peg", (0.16, 0.1, 0.06), 0.6)
    thread = mat_flat("M_Herald_Thread", (0.55, 0.55, 0.55), 0.8)
    # chest drum: ribs grown into a barrel, skin stretched across the front, pegs around the rim
    chest = (J["spine-1"] + J["neck"]) / 2 + Vector((0, -0.02, -0.04))
    fwd = Vector((0, -1, -0.35)).normalized()
    barrel = lathe("drum", [(0.16, -0.14), (0.19, -0.07), (0.2, 0.0), (0.19, 0.07), (0.17, 0.12)], 24, wood, cap_bottom=True, cap_top=False)
    head_ = lathe("drumhead", [(0.0, 0.122), (0.17, 0.12)], 24, drumskin, False, False)
    pegs = []
    for k in range(12):
        a = 2 * math.pi * k / 12
        pegs.append(tube_along(f"peg{k}", [(0.175 * math.cos(a), 0.175 * math.sin(a), 0.03), (0.2 * math.cos(a), 0.2 * math.sin(a), 0.1)], [0.012, 0.009], 6, peg))
    ribs = []
    for k in range(5):   # visible ribs wrapping round the drum like slats
        z = -0.1 + k * 0.05
        ribs.append(lathe(f"rib{k}", [(0.2 + 0.012, z - 0.008), (0.2 + 0.02, z), (0.2 + 0.012, z + 0.008)], 24, mat_flat("M_Herald_Rib", (0.42, 0.38, 0.33), 0.7), False, False))
    drum = join([barrel, head_] + pegs + ribs, "ChestDrum")
    drum.location = chest + fwd * 0.09; drum.rotation_euler = fwd.to_track_quat('Z', 'Y').to_euler()
    apply_mods(drum); bpy.ops.object.transform_apply(location=True, rotation=True)
    # hip drum (goblet shape) on a cord at the left hip
    hip = lathe("hipdrum", [(0.07, -0.14), (0.05, -0.06), (0.09, 0.04), (0.11, 0.12)], 18, wood, True, False)
    hh = lathe("hiphead", [(0.0, 0.12), (0.105, 0.118)], 18, drumskin, False, False)
    hipd = join([hip, hh], "HipDrum")
    hipd.location = (J["pelvis"].x + 0.22, J["pelvis"].y - 0.05, J["pelvis"].z - 0.05); hipd.rotation_euler = (0, math.radians(-25), 0)
    apply_mods(hipd); bpy.ops.object.transform_apply(location=True, rotation=True)
    # long carved-wood face mask, mouth sewn shut
    c = (J["head"] + J["head-2"]) / 2
    bm = bmesh.new(); bmesh.ops.create_uvsphere(bm, u_segments=24, v_segments=16, radius=1.0)
    for v in bm.verts:
        x, y, z = v.co
        v.co = Vector((x * 0.085, y * 0.06 - 0.1 + (0.02 * (1 - abs(z)) if y < 0 else 0), z * 0.2 - 0.04))
        if y > 0.25:
            v.co.y = -0.1 + 0.015
    mask = new_obj_from_bm("mask", bm, wood)
    mask.location = c; apply_mods(mask); bpy.ops.object.transform_apply(location=True)
    shade_smooth(mask, 60)
    brow = tube_along("brow", [c + Vector((-0.07, -0.155, 0.06)), c + Vector((0, -0.17, 0.075)), c + Vector((0.07, -0.155, 0.06))], [0.012] * 3, 8, wood)
    stitches = [tube_along(f"st{k}", [c + Vector((x, -0.158, -0.09)), c + Vector((x, -0.162, -0.11))], [0.003, 0.003], 4, thread)
                for k, x in enumerate(np.linspace(-0.04, 0.04, 7))]
    seam = tube_along("seam", [c + Vector((-0.045, -0.158, -0.1)), c + Vector((0.045, -0.158, -0.1))], [0.003, 0.003], 4, peg)
    eyes = [tube_along(f"eye{s_}", [c + Vector((s_ * 0.045, -0.16, 0.025)), c + Vector((s_ * 0.025, -0.162, 0.028))], [0.006, 0.006], 6, peg) for s_ in (-1, 1)]
    # strips of mourning cloth and raffia hanging from the waist; ankle rattles
    red = adinkra_cloth("Herald_ClothRed", (0.45, 0.09, 0.06), (0.05, 0.03, 0.03), ["owuo_atwedee"], S=512, cells=2, seed=41, lines=False)
    black = adinkra_cloth("Herald_ClothBlack", (0.08, 0.06, 0.05), (0.40, 0.08, 0.05), ["adinkrahene"], S=512, cells=2, seed=42, lines=False)
    raffia = mat_flat("M_Herald_Raffia", (0.70, 0.58, 0.36), 0.95)
    strips = []
    rng = np.random.default_rng(6)
    wz = J["pelvis"].z + 0.03
    for k in range(40):
        a = 2 * math.pi * k / 40 + rng.random() * 0.1
        ln = 0.45 + 0.35 * rng.random() if k % 3 else 0.3 + 0.2 * rng.random()
        r0 = 0.19
        mat = (red, black, raffia)[k % 3]
        w = 0.035 if mat is not raffia else 0.01
        pts = [(math.sin(a) * (r0 + 0.04 * t), J["pelvis"].y - math.cos(a) * (r0 * 0.85 + 0.04 * t), wz - ln * t) for t in np.linspace(0, 1, 6)]
        bm = bmesh.new(); prev = None
        tang = Vector((math.cos(a), math.sin(a), 0))
        for i, q in enumerate(pts):
            q = Vector(q); l_ = bm.verts.new(q - tang * w); r_ = bm.verts.new(q + tang * w)
            if prev:
                bm.faces.new((prev[0], prev[1], r_, l_))
            prev = (l_, r_)
        o = new_obj_from_bm(f"strip{k}", bm, mat)
        sd = o.modifiers.new("s", 'SOLIDIFY'); sd.thickness = 0.004; apply_mods(o)
        strips.append(o)
    belt = lathe("belt", [(0.2, wz - 0.02), (0.215, wz), (0.2, wz + 0.02)], 32, raffia, False, False)
    belt.scale = (1.0, 0.88, 1.0); belt.location = (0, J["pelvis"].y, 0); apply_mods(belt)
    bpy.ops.object.transform_apply(location=True, scale=True)
    shoulder_strips = p.wrap(black, both_shoulders=True, offset=0.012, low=0.42, name="Mantle")
    rattles = []
    for side in ("l", "r"):
        a_ = J[f"{side}-ankle"]
        for k in range(10):
            t = 2 * math.pi * k / 10
            b_ = lathe(f"rattle{side}{k}", [(0.0, -0.018), (0.016, 0.0), (0.0, 0.018)], 8, raffia)
            b_.location = a_ + Vector((0.065 * math.cos(t), 0.06 * math.sin(t), 0.04)); apply_mods(b_)
            bpy.ops.object.transform_apply(location=True); rattles.append(b_)
    parts = [p.h, drum, hipd, mask, brow, seam, shoulder_strips, belt] + stitches + eyes + strips + rattles
    scale_to(parts, 2.4)
    body = join(parts, "SKM_OwuoHerald_Body")
    # two heavy hooked drumsticks (used as clubs)
    for side in (-1, 1):
        pts = [(0, 0, 0), (0, 0, 0.45)] + [(0.07 - 0.07 * math.cos(a), 0, 0.45 + 0.07 * math.sin(a)) for a in np.linspace(0.3, 3.4, 9)]
        st = tube_along(f"SM_HeraldDrumstick_{'L' if side > 0 else 'R'}", pts, [0.03 + 0.008 * (i / len(pts)) for i in range(len(pts))], 10, wood)
        st.location = (side * 0.8, -0.3, 1.0)
    save("OwuoHerald")
    return body


# ------------------------------------------------------------------ Owuo's hunters (2 m wraiths, clay masks, grey thread)
def hunter():
    clear_scene()
    p = Person("OwuoHunter", {"gender": 0.9, "age": 0.6, "muscle": 0.1, "weight": 0.0, "proportions": 1.0, "height": 1.0,
                              "cupsize": 0.5, "firmness": 0.0, "race": {"asian": 0.0, "caucasian": 0.0, "african": 1.0}},
               targets=(("l-hand-fingers-length-incr", 1.0), ("r-hand-fingers-length-incr", 1.0)), look={"skin": "old_african_male"})
    bend_forward(p, 8)
    p.paint(skin=(0.30, 0.30, 0.31), hair=(0.2, 0.2, 0.2))
    p.grade(0.1, 0.7)
    J = p.J
    cloth = adinkra_cloth("Hunter_Cloth", (0.09, 0.06, 0.05), (0.42, 0.08, 0.05), ["owuo_atwedee", "adinkrahene"], cells=3, seed=31, faded=0.15)
    wrap = p.wrap(cloth, both_shoulders=True, offset=0.014)
    sk = p.skirt(cloth, hem_frac=1.0, flare=0.35, folds=12, hem_z=0.06)
    tatter_hem(sk, amp=0.25, seed=12)
    hd = hood(p, cloth, 1.3)
    # smooth clay mask: an oval shell over the face with two narrow eye slits
    c = (J["head"] + J["head-2"]) / 2
    clay = mat_flat("M_Hunter_Mask", (0.62, 0.58, 0.54), 0.6)
    bm = bmesh.new(); bmesh.ops.create_uvsphere(bm, u_segments=24, v_segments=16, radius=1.0)
    for v in bm.verts:
        x, y, z = v.co
        v.co = Vector((x * 0.085, min(y, 0.2) * 0.07 - 0.095, z * 0.12 - 0.01))
    mask = new_obj_from_bm("mask", bm, clay); mask.location = c; apply_mods(mask)
    bpy.ops.object.transform_apply(location=True); shade_smooth(mask, 70)
    slit = mat_flat("M_Hunter_Slit", (0.02, 0.02, 0.02), 0.9)
    slits = [tube_along(f"slit{s_}", [c + Vector((s_ * 0.05, -0.168, 0.02)), c + Vector((s_ * 0.018, -0.17, 0.016))], [0.005, 0.005], 6, slit) for s_ in (-1, 1)]
    # grey grave-thread trailing from the fingertips
    gthread = mat_flat("M_Hunter_GraveThread", (0.6, 0.6, 0.6), 0.8, emit=(0.5, 0.5, 0.55), emit_strength=0.6)
    threads = []
    rng = np.random.default_rng(3)
    for side in ("l", "r"):
        for f in range(2, 6):
            key = f"{side}-finger-{f}-4"
            if key not in J:
                continue
            tip = J[key]
            pts = [tip + Vector((0.02 * math.sin(t * 5 + f), 0.02 * math.cos(t * 4), -0.6 * t - 0.15 * rng.random() * t)) for t in np.linspace(0, 1, 8)]
            threads.append(tube_along(f"th{side}{f}", pts, [0.003] * 8, 4, gthread))
    parts = [p.h, wrap, sk, hd, mask] + slits + threads
    scale_to(parts, 2.0)
    body = join(parts, "SKM_OwuoHunter_Body")
    save("OwuoHunter")
    return body


# ------------------------------------------------------------------ Ntikuma (about 10, toy spider on a string)
def ntikuma():
    clear_scene()
    p = Person("Ntikuma", {"gender": 1.0, "age": 0.17, "muscle": 0.3, "weight": 0.2, "proportions": 0.7, "height": 0.45,
                           "cupsize": 0.5, "firmness": 0.5, "race": {"asian": 0.0, "caucasian": 0.0, "african": 1.0}},
               targets=(("l-hand-fingers-length-incr", 1.0), ("r-hand-fingers-length-incr", 1.0), ("mouth-angles-up", 0.25),
                        ("l-eye-scale-incr", 0.5), ("r-eye-scale-incr", 0.5)),
               look={"skin": "young_african_male", "eyes": "brown", "brows": "eyebrow004", "lashes": "eyelashes01", "hair": "short02"})
    p.paint(skin=(0.40, 0.24, 0.15))
    cloth = mat_tex("M_Ntikuma_Cloth", stripe_cloth("T_Ntikuma_Cloth_D", (0.78, 0.62, 0.32),
                    [(0.2, 0.06, (0.15, 0.22, 0.45)), (0.3, 0.02, (0.9, 0.85, 0.75)), (0.7, 0.06, (0.15, 0.22, 0.45))], seed=7), 0.9)
    wrap = p.wrap(cloth, offset=0.01)
    sk = p.skirt(cloth, hem_frac=0.1, flare=0.25, folds=7)
    # carved wooden toy spider dangling on a string from the right hand
    J = p.J
    wood = mat_flat("M_Ntikuma_Toy", (0.45, 0.28, 0.14), 0.7)
    cord = mat_flat("M_Ntikuma_String", (0.85, 0.8, 0.7), 0.8)
    hand = J["r-hand"] + Vector((0, 0, -0.05))
    toy_c = hand + Vector((0, 0, -0.22))
    string = tube_along("string", [hand, toy_c + Vector((0, 0, 0.03))], [0.0025, 0.0025], 5, cord)
    bodyb = lathe("toybody", [(0.0, -0.025), (0.025, -0.01), (0.022, 0.015), (0.0, 0.03)], 12, wood)
    bodyb.location = toy_c
    legs = []
    for side in (-1, 1):
        for k in range(4):
            a = math.radians(-50 + k * 33)
            d = Vector((side * math.cos(a), math.sin(a), 0))
            legs.append(tube_along(f"leg{side}{k}", [toy_c, toy_c + d * 0.04 + Vector((0, 0, 0.015)), toy_c + d * 0.065 + Vector((0, 0, -0.02))], [0.004] * 3, 5, wood))
    for o in [string, bodyb] + legs:
        apply_mods(o)
    parts = [p.h, wrap, sk, string, bodyb] + legs + p.assets
    scale_to(parts, 1.38)
    body = join(parts, "SKM_Ntikuma_Body")
    save("Ntikuma")
    return body


# ------------------------------------------------------------------ Onini: a man far too long to be a man
def python_pattern(u, v):
    """u along the body (m), v around (0..1) -> 0 dark ground, 1 gold saddle, 0.5 black edge."""
    w = np.sin(u * 4.2 + 1.7 * np.sin(u * 1.3 + v * 6.0)) + 0.8 * np.cos(v * 2 * np.pi) + 0.25 * np.sin(u * 11 + v * 17)
    return w


def onini():
    clear_scene()
    from mathutils.bvhtree import BVHTree
    p = Person("Onini", {"gender": 1.0, "age": 0.6, "muscle": 0.55, "weight": 0.1, "proportions": 0.9, "height": 0.8,
                         "cupsize": 0.5, "firmness": 0.5, "race": {"asian": 0.0, "caucasian": 0.0, "african": 1.0}},
               targets=(("nose-flaring-decr", 1.0), ("nose-scale-vert-decr", 0.8), ("mouth-lowerlip-volume-decr", 1.0),
                        ("mouth-upperlip-volume-decr", 1.0), ("head-scale-horiz-incr", 0.5), ("chin-prominent-decr", 0.6)), rig=False)
    J = p.J
    V = p.V
    z_up = J["spine-2"].z            # upper part keeps ribs, arms and head
    z_lo = J["pelvis"].z + 0.08      # lower part keeps hips and legs
    # --- skin colour by 3D pattern; pale front of chest/belly; gold slit eyes; heat pits
    def colour(P, nrm_front):
        w = python_pattern(P[:, 2] * 1.0 + P[:, 0] * 0.6, (np.arctan2(P[:, 0], P[:, 1]) / (2 * np.pi)) % 1)
        dark = np.array([0.13, 0.08, 0.04]); gold = np.array([0.66, 0.46, 0.20]); blk = np.array([0.03, 0.02, 0.015])
        c = np.where((w > 0.35)[:, None], gold, dark)
        c = np.where(((w > 0.15) & (w <= 0.35))[:, None], blk, c)
        belly = np.clip(nrm_front, 0, 1)[:, None]
        return c * (1 - belly) + np.array([0.80, 0.72, 0.55]) * belly
    me = p.h.data
    me.calc_normals_split() if hasattr(me, "calc_normals_split") else None
    N = np.array([v.normal[:] for v in me.vertices])
    front = np.clip((-N[:, 1] - 0.55) * 3, 0, 1) * (np.abs(V[:, 0]) < 0.11) * (V[:, 2] < J["neck"].z - 0.08) * (V[:, 2] > J["pelvis"].z - 0.1)
    cols = colour(V, front)
    body = p.members("body"); lips = p.members("lips")
    head = V[:, 2] > J["neck"].z
    cols[head] = cols[head] * 0.6 + np.array([0.45, 0.33, 0.18]) * 0.4
    for e, em in (("l-eye", p.members("helper-l-eye")), ("r-eye", p.members("helper-r-eye"))):
        P = V[em]; c = P.mean(axis=0); r = (P[:, 1].max() - P[:, 1].min()) / 2
        fr = (c[1] - P[:, 1]) / r
        ec = np.tile(np.array([0.85, 0.62, 0.12]), (len(P), 1))
        ec[(np.abs(P[:, 0] - c[0]) < r * 0.13) & (fr > 0.75)] = [0.0, 0.0, 0.0]
        cols[em] = ec
    jaw = body & head & (V[:, 1] < J["jaw"].y + 0.04)
    for k in range(4):   # heat pits along the upper lip/jaw
        for sx in (-1, 1):
            q = np.array([sx * (0.018 + 0.011 * k), J["jaw"].y + 0.012 + 0.006 * k, V[lips, 2].mean() + 0.004 - 0.003 * k])
            d = np.linalg.norm(V - q, axis=1)
            cols[d < 0.0045] = [0.02, 0.01, 0.01]
    set_vcols(p.h, cols)
    skin = mat_vcol("M_Onini_Skin", rough=0.35)
    me.materials.clear(); me.materials.append(skin)
    # --- split into upper and lower parts
    upper = p.h; lower = upper.copy(); lower.data = upper.data.copy(); link(lower)
    arm_x = abs(J["l-shoulder"].x) * 0.95
    for o, keep in ((upper, lambda c: c.z >= z_up or (abs(c.x) > arm_x and c.z > J["pelvis"].z - 0.15)), (lower, lambda c: c.z <= z_lo and (abs(c.x) < arm_x or c.z < J["l-knee"].z))):
        bm = bmesh.new(); bm.from_mesh(o.data); bm.verts.ensure_lookup_table()
        bmesh.ops.delete(bm, geom=[v for v in bm.verts if not keep(v.co)], context='VERTS')
        if o is lower:   # short, thin legs
            for v in bm.verts:
                if v.co.z < J["pelvis"].z - 0.05:
                    side = 1 if v.co.x > 0 else -1
                    t = (J["pelvis"].z - v.co.z) / J["pelvis"].z
                    axis_x = side * (0.10 + 0.07 * t)
                    v.co.x = axis_x + (v.co.x - axis_x) * 0.72
                    v.co.y = J["pelvis"].y + (v.co.y - J["pelvis"].y) * 0.75
                    v.co.z = J["pelvis"].z - (J["pelvis"].z - v.co.z) * 0.72
        bm.to_mesh(o.data); bm.free()
    lift = J["pelvis"].z * 0.28   # legs got shorter: drop the lower part so the feet touch the ground
    for v in lower.data.vertices:
        v.co.z -= lift
    def ring_size(o, z):
        P = np.array([v.co[:] for v in o.data.vertices]); m = (np.abs(P[:, 2] - z) < 0.012) & (np.abs(P[:, 0]) < 0.2)
        Q = P[m]; return float(np.abs(Q[:, 0]).max()), float((Q[:, 1].max() - Q[:, 1].min()) / 2), float((Q[:, 1].max() + Q[:, 1].min()) / 2)
    rx0, ry0, cy0 = ring_size(lower, z_lo - lift)
    rx1, ry1, cy1 = ring_size(upper, z_up)
    RAISE = 0.8; TAIL = 3.4
    for v in upper.data.vertices:
        v.co.z += RAISE
    for v in lower.data.vertices:
        v.co.y += TAIL
    # --- the impossible torso: a long tube from the hips, along the ground, up to the reared chest
    ctrl = [Vector((0, TAIL + cy0, z_lo - lift - 0.02)), Vector((0, TAIL + cy0, z_lo - lift + 0.25)), Vector((0.1, TAIL - 0.5, 0.45)),
            Vector((0.55, TAIL - 1.3, 0.24)), Vector((-0.45, TAIL - 2.3, 0.24)),
            Vector((0.0, cy1 + 0.35, 0.45)), Vector((0, cy1, z_up + RAISE - 0.45)), Vector((0, cy1, z_up + RAISE + 0.02))]
    def catmull(pts, n=24):
        out = []
        P = [pts[0]] + pts + [pts[-1]]
        for i in range(1, len(P) - 2):
            for t in [float(x) for x in np.linspace(0, 1, n, endpoint=False)]:
                p0, p1, p2, p3 = P[i - 1], P[i], P[i + 1], P[i + 2]
                out.append(0.5 * ((2 * p1) + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (-p0 + 3 * p1 - 3 * p2 + p3) * t ** 3))
        out.append(pts[-1]); return out
    path = catmull(ctrl)
    L = [0.0]
    for i in range(1, len(path)):
        L.append(L[-1] + (path[i] - path[i - 1]).length)
    segs = 24
    bm = bmesh.new(); rings = []; vcol = []
    n1 = Vector((1, 0, 0))
    for i, c in enumerate(path):
        t = L[i] / L[-1]
        tg = (path[min(i + 1, len(path) - 1)] - path[max(i - 1, 0)]).normalized()
        n1 = (n1 - tg * n1.dot(tg)).normalized(); n2 = tg.cross(n1).normalized()
        rx = rx0 + (rx1 - rx0) * t; ry = ry0 + (ry1 - ry0) * t
        bulge = 1 + 0.15 * math.sin(t * math.pi)
        ring = []
        for k in range(segs):
            a = 2 * math.pi * k / segs
            off = rx * bulge * math.cos(a) * n1 + ry * bulge * math.sin(a) * n2
            ring.append(bm.verts.new(c + off))
            w = python_pattern(np.array([L[i]]), np.array([k / segs]))[0]
            col = (0.66, 0.46, 0.20) if w > 0.35 else ((0.03, 0.02, 0.015) if w > 0.15 else (0.16, 0.10, 0.05))
            down = max(0.0, -off.normalized().dot(Vector((0, 0.0, 1.0)))) if tg.z < 0.7 else max(0.0, -off.normalized().dot(Vector((0, 1, 0))))
            b_ = min(1.0, max(0.0, (down - 0.55) * 3))
            vcol.append([col[j] * (1 - b_) + (0.80, 0.72, 0.55)[j] * b_ for j in range(3)])
        rings.append(ring)
    for i in range(len(rings) - 1):
        for k in range(segs):
            l = (k + 1) % segs
            bm.faces.new((rings[i][k], rings[i][l], rings[i + 1][l], rings[i + 1][k]))
    torso = new_obj_from_bm("Onini_Torso", bm, skin)
    set_vcols(torso, np.array(vcol)); shade_smooth(torso, 80)
    # --- brass rings stacked down the length of the spine
    brass = mat_flat("M_Onini_Brass", (0.80, 0.60, 0.25), 0.3, metal=1.0)
    rings_o = []
    step = 0.2
    s_ = 0.6
    while s_ < L[-1] - 0.5:
        i = int(np.searchsorted(L, s_)); c = path[i]
        tg = (path[min(i + 1, len(path) - 1)] - path[max(i - 1, 0)]).normalized()
        t = L[i] / L[-1]; r = max(rx0 + (rx1 - rx0) * t, ry0 + (ry1 - ry0) * t) * (1 + 0.15 * math.sin(t * math.pi)) + 0.004
        o = lathe("ring", [(r, -0.026), (r + 0.016, -0.012), (r + 0.016, 0.012), (r, 0.026)], 20, brass, False, False)
        o.location = c; o.rotation_euler = tg.to_track_quat('Z', 'Y').to_euler()
        rings_o.append(o); s_ += step
    for o in rings_o:
        apply_mods(o)
        bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
        bpy.ops.object.transform_apply(location=True, rotation=True)
    # --- raffia skirts at the hips and under the ribs, river-shell beads at the neck
    raffia = mat_flat("M_Onini_Raffia", (0.72, 0.60, 0.36), 0.95)
    shell = mat_flat("M_Onini_Shell", (0.90, 0.86, 0.78), 0.35)
    def raffia_skirt(center, rx, ry, length, n=70, name="skirt"):
        out = []
        rng = np.random.default_rng(len(name))
        for k in range(n):
            a = 2 * math.pi * k / n
            base = center + Vector((math.sin(a) * rx, -math.cos(a) * ry, 0))
            ln = length * (0.8 + 0.4 * rng.random())
            tip = base + Vector((math.sin(a) * 0.05, -math.cos(a) * 0.05, -ln))
            out.append(tube_along(f"{name}{k}", [base, base.lerp(tip, 0.5) + Vector((math.sin(a) * 0.02, -math.cos(a) * 0.02, 0)), tip], [0.012, 0.009, 0.004], 4, raffia))
        return out
    sk1 = raffia_skirt(Vector((0, TAIL + cy0, z_lo - lift + 0.1)), rx0 + 0.04, ry0 + 0.04, 0.42, name="hipskirt")
    sk2 = raffia_skirt(Vector((0, cy1, z_up + RAISE + 0.06)), rx1 + 0.04, ry1 + 0.04, 0.3, name="ribskirt")
    beads = []
    nz = J["neck"].z + RAISE - 0.04
    for row, (rr, dz) in enumerate(((0.085, 0.0), (0.11, -0.04), (0.14, -0.085))):
        for k in range(int(30 + row * 8)):
            a = 2 * math.pi * k / (30 + row * 8)
            b_ = lathe(f"bead{row}{k}", [(0.0, -0.01), (0.009, 0.0), (0.0, 0.01)], 8, shell)
            b_.location = (math.sin(a) * rr, J["neck"].y - math.cos(a) * rr * 0.95, nz + dz - 0.03 * max(0, -math.cos(a)))
            apply_mods(b_); bpy.ops.object.transform_apply(location=True); beads.append(b_)
    parts = [upper, lower, torso] + rings_o + sk1 + sk2 + beads
    for o in parts:
        o.select_set(False)
    body = join(parts, "SM_Onini_Display")
    k = 1.5
    body.scale = (k, k, k)
    bpy.ops.object.select_all(action='DESELECT'); body.select_set(True); bpy.context.view_layer.objects.active = body
    bpy.ops.object.transform_apply(scale=True)
    print("ONINI_LENGTH_M", (L[-1] + 1.8) * k, "TOP", max(v.co.z for v in body.data.vertices))
    save("Onini")
    return body


def preview(fn, prefix, h, **kw):
    fn()
    setup_preview_scene()
    render_views(prefix, h, views=((0, "front"), (35, "three_quarter")), **kw)

if who in ("ghost", "all"):
    preview(hungry_ghost, "ghost", 1.7, lens=55)
if who in ("keeper", "all"):
    preview(grave_keeper, "gravekeeper", 1.9, lens=55)
if who in ("herald", "all"):
    preview(herald, "herald", 2.1, lens=55)
if who in ("hunter", "all"):
    preview(hunter, "hunter", 2.0, lens=55)
if who in ("ntikuma", "all"):
    preview(ntikuma, "ntikuma", 1.3, lens=55)
if who in ("onini", "all"):
    onini()
    setup_preview_scene()
    render_views("onini", 4.0, views=((0, "front"), (60, "three_quarter"), (90, "side")), center=(0, 3.5, 1.6), dist=12.0, lens=35)
print("DONE")
