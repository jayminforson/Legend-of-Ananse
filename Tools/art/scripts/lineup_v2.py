# Lineup of the v2 cast (enhanced GEN_ blends) with their props stood beside them.
import bpy, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from alib import *
CAST = ["Ananse", "Ntikuma", "OkonoreYaa", "YaNsia", "HungryGhost", "OwuoHunter", "GraveKeeper", "OwuoHerald", "Owuo", "RiverSpirit", "OniniBrood"]
clear_scene()
def grab(stem):
    p = os.path.join(ROOT, "blend", f"GEN_{stem}.blend")
    if not os.path.exists(p): return None
    with bpy.data.libraries.load(p) as (src, dst):
        dst.objects = [n for n in src.objects]
    o = [x for x in dst.objects if x and x.type == 'MESH'][0]
    bpy.context.scene.collection.objects.link(o); return o
x = 0.0
for n in CAST:
    o = grab(n); o.location = (x, 0, 0); w = o.dimensions.x
    px = x + w / 2 + 0.05
    for i in range(3):
        pr = grab(f"{n}_prop{i}")
        if pr is None: break
        pr.location = (px + pr.dimensions.x / 2, 0.2, 0); px += pr.dimensions.x + 0.05
    x = px + 0.6
setup_preview_scene(bg=(0.30, 0.29, 0.31), sun_col=(1.0, 0.95, 0.9), strength=3.0)
bpy.ops.object.light_add(type='AREA', location=((x - 0.6) / 2, -8, 3)); L = bpy.context.object
L.data.energy = 6000; L.data.size = 10; L.rotation_euler = (1.3, 0, 0)
g = bpy.data.objects.get("Ground")
if g: g.scale = (12, 12, 1)
render_views("v2_cast", 2.6, views=((0, "lineup"),), center=((x - 0.6) / 2, 0, 1.2), dist=16.5, lens=35, size=(2800, 900))
