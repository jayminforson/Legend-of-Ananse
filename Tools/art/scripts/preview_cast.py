# Preview renders: a village diorama from the kit, and the Prologue cast lineup.
import bpy, math, os, sys
from mathutils import Vector
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from alib import *

B = os.path.join(ROOT, "blend")
B = os.path.join(ROOT, "blend")
# --- cast lineup
bpy.ops.wm.read_homefile(use_empty=True)
lineup = [("Ananse", None),
          ("Ntikuma", ["SKM_Ntikuma_Body"]), ("HungryGhost", ["SKM_HungryGhost", "SM_GhostBowl"]),
          ("OwuoHunter", ["SKM_OwuoHunter_Body"]),
          ("GraveKeeper", ["SKM_GraveKeeper_Body", "SM_GraveKeeperHoe", "SM_GraveKeeperLantern"]),
          ("OwuoHerald", ["SKM_OwuoHerald_Body", "SM_HeraldDrumstick_L", "SM_HeraldDrumstick_R"])]
x = -5.6
for blend, names in lineup:
    with bpy.data.libraries.load(os.path.join(B, blend + ".blend")) as (src, dst):
        dst.objects = [n for n in src.objects if (names is None or n in names)]
    objs = [o for o in dst.objects if o and o.name != "SM_GhostBowl" and o.type == 'MESH']
    for o in objs:
        link(o)
    for o in objs:
        o.location.x += x
    x += 2.3
setup_preview_scene()
bpy.context.scene.render.resolution_x, bpy.context.scene.render.resolution_y = 1800, 900
render_views("cast", 2.4, views=((0, "lineup"),), center=(0.3, 0, 1.2), dist=15.5, lens=38, size=(1800, 900))
print("DONE")
