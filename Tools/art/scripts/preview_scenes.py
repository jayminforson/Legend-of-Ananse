# Preview renders: a village diorama from the kit, and the Prologue cast lineup.
import bpy, math, os, sys
from mathutils import Vector
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from alib import *

B = os.path.join(ROOT, "blend")
bpy.ops.wm.open_mainfile(filepath=os.path.join(B, "Env_Kit.blend"))
kit = {o.name: o for o in bpy.data.objects}
for o in kit.values():
    o.hide_render = True


def put(name, loc, rot=0.0, scale=(1, 1, 1)):
    src = kit[name]
    o = src.copy(); link(o); o.hide_render = False
    o.location = loc; o.rotation_euler = (0, 0, math.radians(rot)); o.scale = scale
    return o


def room(x, y, z=0.6, door=True, relief=False):
    put("SM_SHR_Wall_4m_Relief" if relief else "SM_SHR_Wall_4m_RedBase", (x, y, z), 0)
    put("SM_SHR_Wall_4m_RedBase", (x + 4, y + 4, z), 180)
    put("SM_SHR_Wall_4m_RedBase", (x, y + 4, z), -90)
    if door:
        put("SM_SHR_Doorway_2m", (x + 4, y, z), 90); put("SM_SHR_DoorFrame_Carved", (x + 4, y, z), 90)
        put("SM_SHR_Wall_2m_RedBase", (x + 2, y, z), 90)
    else:
        put("SM_SHR_Wall_4m_RedBase", (x + 4, y, z), 90)
    put("SM_SHR_ThatchRoof_Hip_4x4", (x, y, z))
    put("SM_SHR_Plinth_4m", (x - 0.5, y - 0.5, 0), 0, (5.0, 1.25, 1.0))


# --- Ananse's compound: three rooms on plinths round a courtyard
room(0, 0, door=True, relief=True)
room(6, 0, door=True)
room(-6, 0, door=True)
put("SM_SHR_Floor_BeatenEarth_4x4", (-4, -8, 0.0), 0, (4.0, 2.0, 1))
put("SM_VIL_CookingHearth", (1.5, -4.5, 0))
put("SM_VIL_Stool_A", (3.0, -4.0, 0), 30)
put("SM_VIL_Loom", (-5.0, -5.0, 0), 90)
for k, (n, p) in enumerate((("SM_VIL_ClayPot_F", (-1.5, -1.2)), ("SM_VIL_ClayPot_D", (-0.8, -1.4)), ("SM_VIL_ClayPot_B", (-1.1, -2.0)),
                           ("SM_VIL_Basket", (5.5, -1.5)), ("SM_VIL_Calabash", (5.0, -2.0)), ("SM_VIL_MortarPestle", (7.5, -2.5)))):
    put(n, (*p, 0))
put("SM_VIL_DryingRack", (9.0, -5.0, 0), 20)
put("SM_VIL_GoatPenFence_4m", (11.0, -3.0, 0), 0)
put("SM_SHR_SilkAnchor_HookPost", (-9.0, -3.5, 0))
# --- funeral ground beyond
fx, fy = 2.0, -16.0
put("SM_VIL_FuneralCanopy_6m", (fx, fy - 4, 0))
put("SM_VIL_FuneralBier", (fx, fy - 4, 0))
for k in range(10):
    a = math.pi * (0.15 + 0.7 * k / 9)
    put(("SM_VIL_Stool_A", "SM_VIL_Stool_B", "SM_VIL_Stool_C")[k % 3], (fx + 9 * math.cos(a + math.pi), fy - 4 + 9 * math.sin(a + math.pi), 0), math.degrees(a))
put("SM_VIL_TalkingDrum_Stand", (fx - 4, fy - 1, 0)); put("SM_VIL_TalkingDrum_Stand", (fx - 4.6, fy - 1.5, 0))
put("SM_VIL_GraveMound_A", (fx + 8, fy - 10, 0), 20); put("SM_VIL_GraveMound_B", (fx + 11, fy - 9, 0), -10)
put("SM_VIL_BrokenPotSet", (fx + 9, fy - 7, 0))
put("SM_VIL_MarketStall", (-12, -10, 0), 10)

setup_preview_scene(bg=(0.55, 0.38, 0.30), sun_col=(1.0, 0.62, 0.35), strength=4.0)
g = bpy.data.objects["Ground"]; g.scale = (4, 4, 1)
g.data.materials[0] = bpy.data.materials["M_SHR_BeatenEarth"] if "M_SHR_BeatenEarth" in bpy.data.materials else g.data.materials[0]
bpy.data.objects["Key"].rotation_euler = (math.radians(78), 0, math.radians(-60))
render_views("village", 6.0, views=((-35, "diorama"),), center=(0, -8, 1.5), dist=30.0, lens=30, size=(1600, 900))

# --- cast lineup
bpy.ops.wm.read_homefile(use_empty=True)
lineup = [("Ananse", ["Ananse_Body", "Ananse_ClothWrap", "Ananse_ClothSkirt", "Ananse_WaistRoll", "Ananse_Gear", "SM_AnanseStaff"]),
          ("Ntikuma", ["SKM_Ntikuma_Body"]), ("HungryGhost", ["SKM_HungryGhost", "SM_GhostBowl"]),
          ("GraveKeeper", ["SKM_GraveKeeper_Body", "SM_GraveKeeperHoe", "SM_GraveKeeperLantern"]),
          ("OwuoHerald", ["SKM_OwuoHerald_Body", "SM_HeraldDrumstick_L", "SM_HeraldDrumstick_R"])]
x = -4.6
for blend, names in lineup:
    with bpy.data.libraries.load(os.path.join(B, blend + ".blend")) as (src, dst):
        dst.objects = [n for n in src.objects if n in names]
    objs = [o for o in dst.objects if o and o.name != "SM_GhostBowl"]
    for o in objs:
        link(o)
    for o in objs:
        o.location.x += x
    x += 2.3
setup_preview_scene()
bpy.context.scene.render.resolution_x, bpy.context.scene.render.resolution_y = 1800, 900
render_views("cast", 2.4, views=((0, "lineup"),), center=(0, 0, 1.2), dist=11.5, lens=38, size=(1800, 900))
print("DONE")
