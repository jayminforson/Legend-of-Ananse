# Convert CC0 Poly Haven glTF models (rocks, plants, trees) to kit FBX: one object per model, bottom-centre pivot,
# cut-out foliage using the RGBA diffuse baked by ph_alpha.py, lightmap UVs. -> export/ENV2/Nature/SM_NAT_<Id>.fbx
import bpy, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from alib import clear_scene, join
import envlib
from envlib import finish, export_all
SRC = os.path.join(envlib.ROOT, "polyhaven", "model")
ONLY = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else sorted(os.listdir(SRC))
clear_scene()
def camel(s):
    return "".join(w.capitalize() for w in s.split("_"))
SKIP = ("island_tree_01", "island_tree_02", "island_tree_03")
def target(mid):
    for keys, n in ((("grass", "fern", "moss", "weed", "nettle"), 4000), (("shrub",), 10000), (("pachira", "tree_0"), 40000),
                    (("pot", "basket", "stool", "fire_pit"), 4000)):
        if any(k in mid for k in keys):
            return n
    return 8000
for mid in ONLY:
    if mid in SKIP:
        continue
    g = [f for f in os.listdir(os.path.join(SRC, mid)) if f.endswith(".gltf")]
    if not g:
        continue
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=os.path.join(SRC, mid, g[0]))
    objs = [o for o in bpy.data.objects if o not in before and o.type == 'MESH']
    for o in [o for o in bpy.data.objects if o not in before and o.type != 'MESH']:
        for c in o.children:
            c.matrix_parent_inverse = c.matrix_parent_inverse  # keep world transform
    bpy.ops.object.select_all(action='DESELECT')
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.object.parent_clear(type='CLEAR_KEEP_TRANSFORM')
    for o in [o for o in bpy.data.objects if o not in before and o.type != 'MESH']:
        bpy.data.objects.remove(o, do_unlink=True)
    o = join(objs, mid) if len(objs) > 1 else objs[0]
    tri = sum(len(p.vertices) - 2 for p in o.data.polygons)
    if tri > target(mid):
        d = o.modifiers.new("dec", 'DECIMATE'); d.ratio = target(mid) / tri; d.use_collapse_triangulate = True
        bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
        bpy.ops.object.modifier_apply(modifier="dec")
    for m in o.data.materials:
        if not m:
            continue
        stem = m.name
        m.name = "M_NAT_" + camel(stem)
        nt = m.node_tree; b = nt.nodes.get("Principled BSDF")
        rgba = os.path.join(SRC, mid, "textures", stem + "_diffa_2k.png")
        if os.path.exists(rgba) and b:
            img = bpy.data.images.load(rgba, check_existing=True)
            for n in nt.nodes:
                if n.type == 'TEX_IMAGE' and n.image and "_diff_" in n.image.filepath:
                    n.image = img
                    nt.links.new(n.outputs["Alpha"], b.inputs["Alpha"])
        elif b and b.inputs["Alpha"].is_linked:
            for l in list(nt.links):
                if l.to_socket == b.inputs["Alpha"]:
                    nt.links.remove(l)
        for n in list(nt.nodes):   # drop packed ARM (roughness lives in G): use a flat roughness instead
            if n.type == 'TEX_IMAGE' and n.image and "_arm_" in n.image.filepath:
                nt.nodes.remove(n)
        if b:
            b.inputs["Roughness"].default_value = 0.85; b.inputs["Metallic"].default_value = 0.0
    finish(o, "SM_NAT_" + camel(mid), "Nature")
    print("NAT", mid, len(o.data.polygons), flush=True)
print("EXPORTED", len(export_all()))
