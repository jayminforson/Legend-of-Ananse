# Export the v2 props as static meshes with the origin at the grip point (long axis = +Z), for hand sockets.
import bpy, os, sys
import numpy as np
from mathutils import Vector, Matrix
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from alib import ROOT
PROPS = {  # stem: (asset name, grip height fraction)
    "Ananse_prop0": ("SM_Ananse_Staff", 0.60), "GraveKeeper_prop0": ("SM_GraveKeeper_Scythe", 0.45),
    "GraveKeeper_prop1": ("SM_GraveKeeper_Lantern", 0.96), "HungryGhost_prop0": ("SM_HungryGhost_Bowl", 0.02),
    "OkonoreYaa_prop0": ("SM_OkonoreYaa_Shuttle", 0.5), "OwuoHerald_prop0": ("SM_OwuoHerald_Drum", 0.5),
    "OwuoHerald_prop1": ("SM_OwuoHerald_Rattle", 0.9), "OwuoHunter_prop0": ("SM_OwuoHunter_Blade", 0.86),
    "Owuo_prop0": ("SM_Owuo_Ladder", 0.5), "YaNsia_prop0": ("SM_YaNsia_WalkingStick", 0.92),
    "Onini_prop0": ("SM_Onini_Spear", 0.45)}
if os.environ.get("ONLY"): PROPS = {k: v for k, v in PROPS.items() if k == os.environ["ONLY"]}
OUT = os.path.join(ROOT, "export", "PROPS"); os.makedirs(OUT, exist_ok=True)
for stem, (name, g) in PROPS.items():
    bpy.ops.wm.open_mainfile(filepath=os.path.join(ROOT, "blend", f"GEN_{stem}.blend"))
    o = next(x for x in bpy.data.objects if x.type == 'MESH')
    P = np.array([v.co[:] for v in o.data.vertices]); lo, hi = P.min(0), P.max(0)
    z = lo[2] + g * (hi[2] - lo[2]); band = np.abs(P[:, 2] - z) < 0.02 * (hi[2] - lo[2]) + 0.005
    c = P[band].mean(0) if band.any() else (lo + hi) / 2; c[2] = z
    o.data.transform(Matrix.Translation(Vector((-c[0], -c[1], -c[2]))))
    o.name = o.data.name = name
    for m in o.data.materials: m.name = "M_" + name[3:]
    for e in [x for x in bpy.data.objects if x != o]: bpy.data.objects.remove(e)
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, name + ".fbx"), use_selection=False, object_types={'MESH'},
                             apply_scale_options='FBX_SCALE_UNITS', path_mode='COPY', embed_textures=False, mesh_smooth_type='FACE')
    print("PROP", name, tuple(round(float(v), 3) for v in c), flush=True)
