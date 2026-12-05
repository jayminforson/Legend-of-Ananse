# Kweku Ananse, Prologue look (Character Bible §2): 1.68 m, thin from hunger, long fingers, bald with an old burn
# scar across the crown, faded patched cloth over one shoulder stamped with adinkra, a string of cowries, bare feet,
# the hooked walking staff. Photo skin, real eyes, brows and lashes from MakeHuman's CC0 packs.
# Run: Blender -b -P build_ananse.py [-- --norender]
import bpy, bmesh, math, os, sys
import numpy as np
from mathutils import Vector
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from alib import *
from people import Person, adinkra_cloth, cyl_uv, scale_group

clear_scene()
SKIN = np.array([0.36, 0.21, 0.13])
p = Person("Ananse", {"gender": 1.0, "age": 0.55, "muscle": 0.6, "weight": 0.03, "proportions": 0.85, "height": 0.3,
                      "cupsize": 0.5, "firmness": 0.5, "race": {"asian": 0.0, "caucasian": 0.0, "african": 1.0}},
           targets=(("head-oval", 0.5), ("l-cheek-bones-incr", 0.7), ("r-cheek-bones-incr", 0.7), ("neck-scale-vert-incr", 0.4),
                    ("stomach-pregnant-decr", 0.8), ("l-hand-fingers-length-incr", 1.0), ("r-hand-fingers-length-incr", 1.0),
                    ("mouth-angles-up", 0.3), ("mouth-laugh-lines-out", 0.7), ("mouth-dimples-in", 0.3),
                    ("l-lowerarm-muscle-incr", 0.6), ("r-lowerarm-muscle-incr", 0.6)),
           look={"skin": "mindfront_skin_male_african_middleage", "eyes": "brown", "brows": "mindfront_eyebrows_03",
                 "lashes": "mindfront_eyelashes_02"})
J, V = p.J, p.V
p.paint(skin=tuple(SKIN))      # sets up texture x tint material
# tint layer: the burn scar across the crown (lighter, pinker keloid), darker rim, hunger-hollowed cheeks
cols = np.tile(SKIN, (len(V), 1))
crown = (V[:, 2] > J["l-eye"].z + 0.045) & (V[:, 1] > J["l-eye"].y - 0.02)
top = V[crown, 2].max() if crown.any() else J["head-2"].z
sc_n = np.sin(V[:, 0] * 160 + 1.0) * np.sin(V[:, 1] * 140) + 0.6 * np.sin(V[:, 0] * 37 - V[:, 1] * 51)
band = np.abs(V[:, 0] - 0.012 + 0.25 * (V[:, 1] - J["head"].y))
scar = crown & (V[:, 2] > top - 0.035) & (band < 0.026 + 0.01 * sc_n) & (V[:, 1] > J["head"].y - 0.04)
cols[scar] = np.array([0.56, 0.34, 0.27]) + 0.04 * sc_n[scar, None]
rim = crown & ~scar & (band < 0.04 + 0.01 * sc_n) & (V[:, 2] > top - 0.045) & (V[:, 1] > J["head"].y - 0.05)
cols[rim] *= 0.75
cheek = (np.abs(V[:, 0]) > 0.035) & (np.abs(V[:, 0]) < 0.06) & (np.abs(V[:, 2] - (J["mouth"].z + 0.01)) < 0.02) & (V[:, 1] < J["jaw"].y + 0.05)
cols[cheek] *= 0.88
set_vcols(p.h, cols / SKIN, tint=True)

# cloth: faded indigo-grey ground, stamped with Ananse Ntontan (his own sign), Sankofa (going back for what was lost)
# and Nkyinkyim (the twisting path), mended with patches
cloth = adinkra_cloth("Ananse_Cloth", (0.40, 0.39, 0.46), (0.08, 0.06, 0.07), ["ananse_ntontan", "sankofa", "nkyinkyim"],
                      cells=3, seed=11, faded=0.35, patches=6)
wrap = p.wrap(cloth, offset=0.012)
skirt = p.skirt(cloth, hem_frac=0.45, flare=0.3, folds=9)
fold = lathe("Ananse_WaistRoll", [(1.0, -0.02), (1.07, -0.007), (1.07, 0.007), (1.0, 0.02)], 64, cloth, False, False)
fold.scale = (p.rx * 1.04, p.ry * 1.08, 1.0); fold.location = (0, p.cy0, p.ring_z + 0.045)
apply_mods(fold); bpy.ops.object.transform_apply(location=True, rotation=True, scale=True); cyl_uv(fold, 2.0, 0.5)
knot = lathe("knot", [(0.0, -0.03), (0.03, -0.02), (0.035, 0.0), (0.03, 0.02), (0.0, 0.03)], 14, cloth, wobble=0.15, seed=3)
knot.location = J["l-shoulder"] + Vector((-0.06, -0.05, 0.06)); apply_mods(knot); bpy.ops.object.transform_apply(location=True)

# string of cowries tied over the waist fold, sagging across the front-left hip
cow = mat_flat("M_Ananse_Cowrie", (0.90, 0.86, 0.76), 0.25)
cord = mat_flat("M_Ananse_Cord", (0.30, 0.20, 0.12), 0.9)
gear = []
loop_pts = []
for k in range(49):
    a = 2 * math.pi * k / 48
    sag = 0.05 * max(0.0, -math.cos(a - 0.5)) ** 2
    loop_pts.append(Vector((math.sin(a) * p.rx * 1.13, p.cy0 - math.cos(a) * p.ry * 1.17, p.ring_z + 0.03 - sag)))
gear.append(tube_along("Ananse_CowrieCord", loop_pts, [0.003] * len(loop_pts), 6, cord))
for k in range(-7, 8):
    a = 0.5 + k * 0.15
    i = int(round(((a % (2 * math.pi)) / (2 * math.pi)) * 48)) % 48
    c = loop_pts[i]
    sh = lathe(f"cowrie{k}", [(0.0, -0.013), (0.008, -0.009), (0.0105, 0.0), (0.008, 0.009), (0.0, 0.013)], 12, cow)
    sh.scale = (1.0, 0.65, 1.0)
    out = (c - Vector((0, p.cy0, c.z))).normalized()
    sh.location = c + out * 0.007
    sh.rotation_euler = (0, 0, math.atan2(out.y, out.x) + math.pi / 2)
    gear.append(sh)
for o in gear:
    apply_mods(o)
    bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
gear = join(gear, "Ananse_Gear")

# hooked walking staff: hand-carved, slightly crooked, three dark bands where he grips it
wood = mat_flat("M_Staff_Wood", (0.36, 0.22, 0.12), 0.6)
dark = mat_flat("M_Staff_Bands", (0.10, 0.06, 0.04), 0.5)
rng = np.random.default_rng(2)
pts = [(0, 0, 0)] + [(0.006 * math.sin(i * 0.9) + 0.002 * rng.random(), 0.004 * math.cos(i * 0.7), 0.05 * i) for i in range(1, 30)]
hook = [(0.06 - 0.06 * math.cos(a), 0, 1.45 + 0.065 * math.sin(a)) for a in np.linspace(0.25, 3.6, 18)]
spine = pts + hook
rad = [0.019 - 0.005 * (i / len(spine)) + 0.0015 * math.sin(i * 2.3) for i in range(len(spine))]
staff = tube_along("SM_AnanseStaff", spine, rad, 14, wood)
bands = []
for zb in (0.95, 1.05, 1.15):
    b = lathe(f"band{zb}", [(0.0185, -0.012), (0.022, -0.006), (0.022, 0.006), (0.0185, 0.012)], 16, dark, False, False)
    b.location = (0, 0, zb); bands.append(b)
staff.data.materials.append(dark)
for b in bands:
    bpy.ops.object.select_all(action='DESELECT'); b.select_set(True); bpy.context.view_layer.objects.active = b
    bpy.ops.object.transform_apply(location=True)
staff = join([staff] + bands, "SM_AnanseStaff")
staff.location = (J["r-shoulder"].x - 0.16, J["r-hand"].y - 0.06, 0.0)

scale_group([p.h, wrap, skirt, fold, knot, gear] + p.assets, 1.68)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ROOT, "blend", "Ananse.blend"))
if "--norender" not in sys.argv:
    setup_preview_scene()
    render_views("ananse", 1.75, views=((0, "front"), (35, "three_quarter")), lens=55)
    render_views("ananse_face", 0.3, views=((20, "closeup"),), center=(0, -0.05, 1.56), dist=0.9, lens=85, size=(800, 800))
print("DONE")
