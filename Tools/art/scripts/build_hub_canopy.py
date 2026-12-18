# SM_HUB_SilkCottonCanopy: the silk-cotton tree's flat, wide crown, as clusters of leaf cards along and around the three
# great limbs (z 33-42 m). Uses the CC0 Poly Haven pachira leaf texture (same material name as the nature kit, so Unreal
# reuses MI_NAT_PachiraAquatica01Leaves). Exports export/ENV2/Hub/SM_HUB_SilkCottonCanopy.fbx.
import bpy, bmesh, math, os, sys
import numpy as np
from mathutils import Vector, Matrix
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from alib import *
from envlib import *

clear_scene()
H = 36.0
LEAF = os.path.join(ROOT, "polyhaven", "model", "pachira_aquatica_01", "textures", "pachira_aquatica_01_leaves_diffa_2k.png")
mat = image_mat("M_NAT_PachiraAquatica01Leaves", LEAF, rough=0.7, alpha=True)
rng = np.random.default_rng(7)
centres = []
for a in (0.3, 2.4, 4.4):                      # along each limb (matches build_hub_v2.ceiba)
    d = Vector((math.cos(a), math.sin(a), 0))
    for s in np.linspace(0.35, 1.0, 5):
        centres.append((Vector((0, 0, H - 3)) + d * (s * 14) + Vector((0, 0, 7 * math.sin(s * 1.6) + 1.5)), 4.0 + 2.0 * s))
for k in range(34):                             # the umbrella between and over the limbs
    a = rng.uniform(0, 2 * math.pi); r = rng.uniform(3, 21)
    centres.append((Vector((math.cos(a) * r, math.sin(a) * r, H + 3 + rng.uniform(0, 4) - 0.12 * r)), rng.uniform(3.5, 5.5)))
bm = bmesh.new(); uv = bm.loops.layers.uv.new("UVMap")
for c, rad in centres:
    for _ in range(int(70 * rad / 3.5)):
        # a point inside a flattened ellipsoid, card facing outward-and-up, about 1.4 m
        p = Vector(rng.normal(size=3)); p.normalize(); p *= rad * rng.uniform(0.35, 1.0); p.z *= 0.45
        n = (p + Vector((0, 0, rad * 0.6))).normalized()
        q = n.to_track_quat('Z', 'Y') @ Matrix.Rotation(rng.uniform(0, 2 * math.pi), 3, 'Z').to_quaternion()
        s = rng.uniform(1.6, 2.6)
        vs = [bm.verts.new(c + p + q @ Vector((x * s / 2, y * s / 2, 0))) for x, y in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        f = bm.faces.new(vs)
        # pick a random quarter of the leaf atlas so cards don't repeat
        u0, v0 = rng.integers(0, 2) * 0.5, rng.integers(0, 2) * 0.5
        for l, (x, y) in zip(f.loops, ((0, 0), (1, 0), (1, 1), (0, 1))):
            l[uv].uv = (u0 + x * 0.5, v0 + y * 0.5)
o = new_obj_from_bm("SM_HUB_SilkCottonCanopy", bm, mat)
print("CANOPY cards", len(o.data.polygons), "clusters", len(centres))
finish(o, "SM_HUB_SilkCottonCanopy", "Hub", pivot="none", lightmap=False)
export_all()
if "preview" in sys.argv:
    tree = os.path.join(ROOT, "export", "ENV2", "Hub", "SM_HUB_SilkCottonTree.fbx")
    bpy.ops.import_scene.fbx(filepath=tree)
    preview_scene(sun_rot=(50, 0, 30), sun_col=(1, 0.92, 0.8), sky=(0.55, 0.65, 0.8), sky_e=1.0, res=(1200, 900))
    camera_shot(os.path.join(ROOT, "renders", "env_hub_canopy.jpg"), (55, -55, 20), (0, 0, 25), lens=30)
