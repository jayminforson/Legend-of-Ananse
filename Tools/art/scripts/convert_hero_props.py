# Hunyuan3D hero props (gen/env3d/ENV_<REGION>_<Name>.glb, made from Jaymin's environment sheets) -> game props.
# Each: joined, scaled to real size, pivot at the bottom centre, decimated, painted texture saved as a 2K PNG,
# exported as export/ENV2/Props/SM_<REGION>_<Name>_Hero.fbx with an entry in materials.json.
import bpy, os, sys, subprocess
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from alib import ROOT
import envlib
from envlib import finish, export_all, image_mat, ETEX
from mathutils import Vector

# name: (axis, metres, faces): axis "H" = height, "L" = longest horizontal side
SPEC = {
    "VIL_Drums": ("H", 1.15, 6000), "VIL_DrumStand": ("H", 1.25, 3000), "VIL_Stool": ("H", 0.45, 3000),
    "VIL_Pots": ("H", 0.75, 4000), "VIL_Loom": ("H", 1.8, 8000),
    "TAN_Canoe": ("L", 5.0, 4000), "TAN_FishTrap": ("L", 1.2, 6000), "TAN_FallenPalm": ("L", 8.0, 6000),
    "TAN_StonePlinth": ("L", 2.0, 3000),
    "SKY_Throne": ("L", 4.2, 12000), "SKY_Hook": ("H", 1.8, 3000),
    "HUB_WebAltar": ("L", 2.4, 10000), "HUB_Forge": ("L", 4.5, 14000), "HUB_Plinth": ("L", 2.0, 5000),
}
SRC = os.path.join(ROOT, "gen", "env3d")
only = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else list(SPEC)
for key in only:
    axis, size, faces = SPEC[key]
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    bpy.ops.import_scene.gltf(filepath=os.path.join(SRC, f"ENV_{key}.glb"))
    ms = [o for o in bpy.context.scene.objects if o.type == 'MESH']
    bpy.ops.object.select_all(action='DESELECT')
    for o in ms:
        o.select_set(True)
    bpy.context.view_layer.objects.active = ms[0]
    if len(ms) > 1:
        bpy.ops.object.join()
    o = bpy.context.view_layer.objects.active
    o.parent = None
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    P = [v.co for v in o.data.vertices]
    lo = Vector([min(p[i] for p in P) for i in range(3)]); hi = Vector([max(p[i] for p in P) for i in range(3)])
    d = hi - lo
    k = size / (d.z if axis == "H" else max(d.x, d.y))
    o.scale = (k, k, k)
    dec = o.modifiers.new("dec", 'DECIMATE'); dec.ratio = min(1.0, faces / max(1, len(o.data.polygons)))
    # painted texture -> 2K PNG in textures/env, one material per prop
    region, name = key.split("_", 1)
    img = next((n.image for m in o.data.materials if m and m.use_nodes for n in m.node_tree.nodes
                if n.type == 'TEX_IMAGE' and n.image), None)
    mname = f"M_{region}_{name}_Hero"
    if img:
        tmp = os.path.join(ETEX, f"_tmp_{key}.png")
        img.filepath_raw = tmp; img.file_format = 'PNG'; img.save()
        dst = os.path.join(ETEX, f"T_{region}_{name}_Hero_D.png")
        subprocess.run(["sips", "-Z", "2048", tmp, "--out", dst], capture_output=True); os.remove(tmp)
        mat = image_mat(mname, dst, rough=0.8)
    else:
        mat = bpy.data.materials.new(mname)
    o.data.materials.clear(); o.data.materials.append(mat)
    for p in o.data.polygons:
        p.use_smooth = True
    finish(o, f"SM_{region}_{name}_Hero", "Props")
    print("HERO", key, round(k, 3), len(o.data.polygons), flush=True)
    export_all(only=[f"SM_{region}_{name}_Hero"])
    envlib.ASSETS.clear()
print("DONE")
