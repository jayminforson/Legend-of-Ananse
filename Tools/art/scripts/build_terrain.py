# Terrain meshes that wrap each level's grey-box play area (from Tools/maps/build_*.py). Inside the play rectangles the
# terrain sits 5 cm under the blockout floors (gameplay keeps its own floors and collision); outside it rolls up into hills,
# drops into the funeral-ground pit, the gorge under the sky road, and the Tano river channel and falls.
# Units: Unreal cm in the rectangles below, metres in Blender. Exports export/ENV2/Terrain/SM_<LVL>_Terrain.fbx
import bpy, bmesh, math, os, sys
import numpy as np
from mathutils import Vector, noise
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from alib import *
from envlib import *
import envlib

clear_scene()
UE_Y = -1   # Unreal is left-handed: Blender +Y = Unreal -Y (the FBX export flips it), so mirror Y here


def rect_dist(x, y, r):
    x0, x1, y0, y1 = r
    dx = max(x0 - x, 0, x - x1); dy = max(y0 - y, 0, y - y1)
    return math.hypot(dx, dy)


def terrain(name, bounds, step, rects, base=-0.05, extra=None, mats=None, hill=12.0, hill_dist=45.0, seed=0):
    """bounds/rects in Unreal cm (x0,x1,y0,y1). extra(x,y,h)->h in metres for carving."""
    x0, x1, y0, y1 = [v / 100 for v in bounds]
    R = [[v / 100 for v in r] for r in rects]
    nx = int((x1 - x0) / step) + 1; ny = int((y1 - y0) / step) + 1
    bm = bmesh.new(); vs = []
    off = Vector((seed * 13.1, seed * 7.7, 0))
    for i in range(nx):
        row = []
        for j in range(ny):
            x = x0 + i * step; y = y0 + j * step
            d = min(rect_dist(x, y, r) for r in R)
            t = min(1.0, d / hill_dist)
            h = base + hill * (t * t * (3 - 2 * t)) * (0.55 + 0.45 * noise.noise(Vector((x * 0.012, y * 0.012, 0)) + off))
            h += (0.6 * noise.noise(Vector((x * 0.05, y * 0.05, 1)) + off)) * min(1.0, d / 6)
            if extra:
                h = extra(x * 100, y * 100, h)
            row.append(bm.verts.new((x, UE_Y * y, h)))
        vs.append(row)
    for i in range(nx - 1):
        for j in range(ny - 1):
            f = bm.faces.new((vs[i][j], vs[i + 1][j], vs[i + 1][j + 1], vs[i][j + 1]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    for f in bm.faces:
        if f.normal.z < 0:
            f.normal_flip()
    o = new_obj_from_bm(name, bm, None)
    world_uv(o, 0.2)
    rng = np.random.default_rng(seed)
    def pick(c, n):
        slope = 1 - n.z
        nz = noise.noise(Vector((c.x * 0.08, c.y * 0.08, 5)))
        if slope > 0.45:
            return 2                                   # rock on steep banks
        if c.z > 1.2 + 1.5 * nz:
            return 1                                   # forest floor on the hills
        return 0                                       # beaten earth near the play area
    assign_by(o, mats, pick)
    shade_smooth(o, 80)
    return finish(o, name, "Terrain", pivot="none")


TERR = {
    "PRO": [pbr("M_VIL_RedEarth", "red_dirt_mud_01"), pbr("M_TER_ForestFloor", "forest_ground_04"), pbr("M_TER_Rock", "rock_surface", tint=(0.8, 0.7, 0.62))],
    "TAN": [pbr("M_TER_RiverMud", "brown_mud_leaves_01"), pbr("M_TER_ForestFloor", "forest_ground_04"), pbr("M_TER_Rock", "rock_surface", tint=(0.8, 0.7, 0.62))],
    "HUB": [pbr("M_TER_Laterite", "red_laterite_soil_stones"), pbr("M_TER_ForestFloor", "forest_ground_04"), pbr("M_TER_Rock", "rock_surface", tint=(0.8, 0.7, 0.62))],
}

# ---------------- Prologue ----------------
PRO_RECTS = [(-600, 3000, -1500, 1500), (3000, 7000, -600, 600), (7000, 9200, -1100, 1100), (9200, 12600, -700, 1500), (12600, 13700, -300, 1100)]
def pro_extra(x, y, h):
    if 9200 < x < 12600 and y < -700:                      # the pit beside the funeral ground
        k = min(1.0, (-700 - y) / 300)
        h = h * (1 - k) - 15 * k
    if x > 13700:                                          # gorge under the sky road
        k = min(1.0, (x - 13700) / 1500)
        h = h * (1 - k) - 40 * k + 6 * noise.noise(Vector((x * 0.0004, y * 0.0004, 2)))
    return h
terrain("SM_PRO_Terrain", (-12000, 26000, -16000, 16000), 2.5, PRO_RECTS, extra=pro_extra, mats=TERR["PRO"], seed=1)

# ---------------- Act I ----------------
TAN_RECTS = [(-600, 4000, -2000, 2000), (4900, 7000, -2000, 2000), (7000, 10200, -1700, 1700)]
def tan_extra(x, y, h):
    if 3900 < x < 5000:                                    # river channel, continuing up and downstream
        k = min(1.0, min(x - 3900, 5000 - x) / 120)
        bed = -1.4 if y < 2000 else -1.4 - 18 * min(1.0, (y - 2000) / 600)   # the falls downstream (+Y)
        h = h * (1 - k) + bed * k
    if 7000 < x < 10200 and abs(y) < 1700:                 # drowned grove: shallow basin under the water
        h = min(h, -0.05)
    return h
terrain("SM_TAN_Terrain", (-12000, 22000, -14000, 14000), 2.5, TAN_RECTS, extra=tan_extra, mats=TERR["TAN"], hill=9.0, seed=2)

# ---------------- Hub ----------------
HUB_RECTS = [(-4500, 4500, -4500, 4500)]
terrain("SM_HUB_Terrain", (-16000, 16000, -16000, 16000), 2.5, HUB_RECTS, mats=TERR["HUB"], hill=14.0, hill_dist=60, seed=3)

print("EXPORTED", len(export_all()))
