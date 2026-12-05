# Export every static asset (kit, props, character props) to FBX with UCX_ convex collision.
# Output: ArtSource/export/<Region>/<Name>.fbx  (Region = SHR, VIL, TAN, CHR)
import bpy, os, sys, bmesh
from mathutils import Matrix, Vector
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from alib import ROOT

OUT = os.path.join(ROOT, "export")
B = os.path.join(ROOT, "blend")
CHAR_PROPS = {"Ananse": ["SM_AnanseStaff"], "GraveKeeper": ["SM_GraveKeeperHoe", "SM_GraveKeeperLantern"],
              "OwuoHerald": ["SM_HeraldDrumstick_L", "SM_HeraldDrumstick_R"], "HungryGhost": ["SM_GhostBowl"],
              "Onini": ["SM_Onini_Display"]}


def recentre_bottom(o):
    P = np.array([v.co[:] for v in o.data.vertices])
    off = Vector(((P[:, 0].max() + P[:, 0].min()) / 2, (P[:, 1].max() + P[:, 1].min()) / 2, P[:, 2].min()))
    o.data.transform(Matrix.Translation(-off))


def export(o, region, convex=True):
    os.makedirs(os.path.join(OUT, region), exist_ok=True)
    o.location = (0, 0, 0)
    bpy.ops.object.select_all(action='DESELECT')
    o.hide_set(False); o.hide_render = False
    o.select_set(True); bpy.context.view_layer.objects.active = o
    sel = [o]
    if convex:
        bm = bmesh.new(); bm.from_mesh(o.data)
        res = bmesh.ops.convex_hull(bm, input=bm.verts)
        bmesh.ops.delete(bm, geom=[g for g in res["geom_interior"] + res["geom_unused"] if isinstance(g, bmesh.types.BMVert)], context='VERTS')
        me = bpy.data.meshes.new(f"UCX_{o.name}_00"); bm.to_mesh(me); bm.free()
        u = bpy.data.objects.new(f"UCX_{o.name}_00", me); bpy.context.scene.collection.objects.link(u)
        u.select_set(True); sel.append(u)
    path = os.path.join(OUT, region, o.name + ".fbx")
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, apply_scale_options='FBX_SCALE_UNITS', mesh_smooth_type='FACE',
                             add_leaf_bones=False, bake_anim=False, path_mode='COPY', embed_textures=False, axis_forward='X', axis_up='Z')
    for u in sel[1:]:
        bpy.data.objects.remove(u, do_unlink=True)
    print("EXPORTED", path)


bpy.ops.wm.open_mainfile(filepath=os.path.join(B, "Env_Kit.blend"))
for o in list(bpy.data.objects):
    if o.type == 'MESH' and o.name.startswith("SM_"):
        region = o.name.split("_")[1]
        export(o, region, convex=not o.name.startswith("SM_SHR_Floor"))

for blend, names in CHAR_PROPS.items():
    bpy.ops.wm.open_mainfile(filepath=os.path.join(B, blend + ".blend"))
    for n in names:
        o = bpy.data.objects.get(n)
        if not o:
            print("MISSING", n); continue
        bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
        bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
        recentre_bottom(o)
        export(o, "CHR", convex=(n != "SM_Onini_Display"))
print("DONE")
