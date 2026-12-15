# Close the open holes in a bound character mesh (blend/v2bound/<Out>_Bound.blend) and re-export its FBX.
# Unreal draws one side of each face, so every hole reads as a see-through gap. Two kinds of hole:
#  - holes inside one body region (left by the generator or the hand graft): filled with a fan of triangles;
#  - the cuts bind_gen.py makes between regions (arm/torso below the armpit, thigh/thigh): each side is capped on its
#    own, so the arm still lifts away from the torso without a stretched bridge.
# Cap vertices take their skin weights and UVs from the hole's rim. Usage: Blender -b -P close_holes.py -- <Out> [render]
import bpy, bmesh, os, sys
import numpy as np
from mathutils import Vector
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from alib import ROOT

args = sys.argv[sys.argv.index("--") + 1:]
OUTNAME = args[0]
BL = os.path.join(ROOT, "blend", "v2bound", OUTNAME + "_Bound.blend")
bpy.ops.wm.open_mainfile(filepath=BL)
me_o = next(o for o in bpy.data.objects if o.type == 'MESH' and o.name == OUTNAME)
arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
gnames = {g.index: g.name for g in me_o.vertex_groups}


def region(name):
    for k, r in (("upperarm_l", "arm_l"), ("lowerarm_l", "arm_l"), ("hand_l", "arm_l"), ("_l", None),
                 ("upperarm_r", "arm_r"), ("lowerarm_r", "arm_r"), ("hand_r", "arm_r")):
        if k in name and r:
            return r
    if any(name.startswith(p) for p in ("index", "middle", "ring", "pinky", "thumb")):
        return "arm_l" if name.endswith("_l") else "arm_r"
    for k, r in (("thigh_l", "leg_l"), ("calf_l", "leg_l"), ("foot_l", "leg_l"), ("ball_l", "leg_l"),
                 ("thigh_r", "leg_r"), ("calf_r", "leg_r"), ("foot_r", "leg_r"), ("ball_r", "leg_r")):
        if k in name:
            return r
    return "body"


if "noclose" in args:
    loops = []
bm = bmesh.new(); bm.from_mesh(me_o.data)
bm.verts.ensure_lookup_table(); bm.faces.ensure_lookup_table()
dl = bm.verts.layers.deform.verify()
uvl = bm.loops.layers.uv.active


def reg_of(v):
    d = v[dl]
    if not d:
        return "body"
    g = max(d.items(), key=lambda kv: kv[1])[0]
    return region(gnames.get(g, ""))


def vert_uv(v):
    for l in v.link_loops:
        return l[uvl].uv.copy()
    return Vector((0, 0))


new_faces = []; caps = 0; fills = 0


def add_center(pts, wsrc):
    c = bm.verts.new(sum((p.co for p in pts), Vector()) / len(pts))
    acc = {}
    for p in wsrc:
        for g, w in p[dl].items():
            acc[g] = acc.get(g, 0) + w
    s = sum(acc.values()) or 1
    for g, w in acc.items():
        c[dl][g] = w / s
    return c


def fan(chain, closed, mat):
    """Triangles from the chain to a new centre vertex. The rim runs a -> b in the old faces, so new faces use b -> a."""
    c = add_center(chain, chain)
    pairs = list(zip(chain, chain[1:])) + ([(chain[-1], chain[0])] if closed else [])
    cuv = sum((vert_uv(p) for p in chain), Vector((0, 0))) / len(chain)
    for a, b in pairs:
        try:
            f = bm.faces.new((b, a, c))
        except ValueError:
            continue
        f.material_index = mat; f.smooth = True
        for l in f.loops:
            l[uvl].uv = cuv if l.vert is c else vert_uv(l.vert)
        new_faces.append(f)


for PASS in range(4):
    bnd = [e for e in bm.edges if e.is_boundary]
    print("BOUNDARY_BEFORE", len(bnd), flush=True)
    # walk the boundary into ordered loops, following each edge's face winding (a -> b as the face sees it)
    nxt = {}
    for e in bnd:
        f = e.link_faces[0]
        for l in f.loops:
            if l.edge == e:
                a, b = l.vert, l.link_loop_next.vert
        nxt.setdefault(a, []).append(b)
    used = set(); loops = []
    for start in list(nxt):
        while nxt.get(start):
            cur = start; ring = [start]
            while True:
                outs = nxt.get(cur)
                if not outs:
                    break
                n = outs.pop()
                if n is start:
                    break
                if n in ring:   # pinched loop: cut it here
                    break
                ring.append(n); cur = n
            if len(ring) >= 3:
                loops.append(ring)

    if "noclose" in args:
        loops = []
    for ring in loops:
        mat = ring[0].link_faces[0].material_index if ring[0].link_faces else 0
        regs = [reg_of(v) for v in ring]
        if len(set(regs)) == 1 or len(ring) <= 12:
            fan(ring, True, mat); fills += 1
            continue
        # a cut between regions: split the rim into runs of one region and cap each run on its own
        k0 = next(i for i in range(len(ring)) if regs[i] != regs[i - 1])
        ring = ring[k0:] + ring[:k0]; regs = regs[k0:] + regs[:k0]
        run = [ring[0]]
        for v, r, rp in zip(ring[1:], regs[1:], regs[:-1]):
            if r == rp:
                run.append(v)
            else:
                if len(run) >= 3:
                    fan(run, False, mat); caps += 1
                run = [v]
        if len(run) >= 3:
            fan(run, False, mat); caps += 1

    bm.normal_update()
    if not loops: break
bm.normal_update()
print("HOLES", len(loops), "filled", fills, "caps", caps, "faces_added", len(new_faces),
      "BOUNDARY_AFTER", sum(1 for e in bm.edges if e.is_boundary), flush=True)
bm.to_mesh(me_o.data); bm.free(); me_o.data.update()
for m in me_o.data.materials:
    if m:
        m.use_backface_culling = True

def render(path):
    sc = bpy.context.scene; sc.render.engine = 'BLENDER_WORKBENCH'
    sh = sc.display.shading; sh.light = 'STUDIO'; sh.color_type = 'TEXTURE'; sh.show_backface_culling = True
    sh.background_type = 'VIEWPORT'; sh.background_color = (0.75, 0.75, 0.78)
    sc.render.resolution_x, sc.render.resolution_y = 1500, 900; sc.render.image_settings.file_format = 'JPEG'
    import math
    bb = [me_o.matrix_world @ Vector(c) for c in me_o.bound_box]; zc = (min(v.z for v in bb) + max(v.z for v in bb)) / 2
    cam = bpy.data.objects.new("C", bpy.data.cameras.new("C")); sc.collection.objects.link(cam); sc.camera = cam
    cam.data.type = 'ORTHO'; cam.data.ortho_scale = 2.1
    tiles = []
    for i, yaw in enumerate((0, 180, 35, 215, 90)):
        a = math.radians(yaw - 90); cam.location = (math.cos(a) * 5, math.sin(a) * 5, zc)
        cam.rotation_euler = (math.radians(90), 0, math.radians(yaw))
        sc.render.resolution_x, sc.render.resolution_y = 600, 1000
        f = path.replace(".jpg", f"_{i}.jpg"); sc.render.filepath = f; bpy.ops.render.render(write_still=True); tiles.append(f)
    print("RENDERED", tiles, flush=True)


if "render" in args or "noclose" in args:
    render(os.path.join(ROOT, "renders", f"holes_{OUTNAME}_{'before' if 'noclose' in args else 'after'}.jpg"))
else:
    OUT = os.path.join(ROOT, "export", "SKEL")
    bpy.ops.object.mode_set(mode='OBJECT') if bpy.context.object and bpy.context.object.mode != 'OBJECT' else None
    bpy.ops.object.select_all(action='DESELECT'); arm.select_set(True); me_o.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, OUTNAME + ".fbx"), use_selection=True, add_leaf_bones=False, bake_anim=False,
                             apply_scale_options='FBX_SCALE_ALL', mesh_smooth_type='FACE', use_armature_deform_only=False,
                             primary_bone_axis='Y', secondary_bone_axis='X', path_mode='COPY')
    bpy.ops.wm.save_as_mainfile(filepath=BL)
    print("CLOSED_EXPORTED", OUTNAME, flush=True)
