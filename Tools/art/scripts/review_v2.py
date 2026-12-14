# Review render of GEN_<Name>.blend (after enhance_v2): front, 3/4, side, back under neutral light.
import bpy, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from alib import *
NAME = sys.argv[sys.argv.index("--") + 1]
bpy.ops.wm.open_mainfile(filepath=os.path.join(ROOT, "blend", f"GEN_{NAME}.blend"))
o = next(x for x in bpy.data.objects if x.type == 'MESH')
setup_preview_scene(bg=(0.32, 0.31, 0.33), sun_col=(1.0, 0.95, 0.9), strength=3.5)
h = o.dimensions.z
render_views(f"v2_{NAME}", h, center=(0, 0, h * 0.5), dist=h * 2.4, lens=50, size=(700, 900))
