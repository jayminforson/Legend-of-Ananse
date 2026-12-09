import bpy, sys, os, math
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from alib import *
arm = bpy.data.objects["SK_Onini"]; body = bpy.data.objects["SKM_Onini"]
setup_preview_scene(bg=(0.30, 0.28, 0.30), sun_col=(1.0, 0.92, 0.85), strength=5.0)
g = bpy.data.objects["Ground"]; g.scale = (100, 100, 1); g.data.materials.clear(); g.data.materials.append(mat_flat("M_G4", (0.45, 0.40, 0.36), 0.95))
for act, fr in (("Onini_Idle", 1), ("Onini_Lunge", 14), ("Onini_Lunge", 8), ("Onini_Bite", 5)):
    arm.animation_data.action = bpy.data.actions[act]; bpy.context.scene.frame_set(fr)
    render_views(f"onini_{act}{fr}", 4.5, views=((40, "q"),), center=(0, -1.0, 1.6), dist=13, lens=40, size=(700, 600))
