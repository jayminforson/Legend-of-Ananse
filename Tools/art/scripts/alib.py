# Shared helpers for the Legend of Ananse art scripts (Blender 4.5, run headless).
import bpy, bmesh, math, os
import numpy as np
from mathutils import Vector

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TEX = os.path.join(ROOT, "textures")
os.makedirs(TEX, exist_ok=True)


def clear_scene():
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    for coll in (bpy.data.meshes, bpy.data.materials, bpy.data.images, bpy.data.curves, bpy.data.armatures):
        for d in list(coll):
            if d.users == 0:
                coll.remove(d)


def srgb_to_lin(c):
    c = np.asarray(c, dtype=np.float32)
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


def save_png(arr, name):
    """arr: HxWx3 or HxWx4 float 0..1 (sRGB). Saves to textures/<name>.png and returns the bpy image."""
    h, w = arr.shape[:2]
    if arr.shape[2] == 3:
        arr = np.concatenate([arr, np.ones((h, w, 1), np.float32)], axis=2)
    path = os.path.join(TEX, name + ".png")
    img = bpy.data.images.get(name) or bpy.data.images.new(name, w, h, alpha=True)
    img.scale(w, h)
    img.pixels.foreach_set(np.flipud(arr).astype(np.float32).ravel())
    img.filepath_raw = path
    img.file_format = 'PNG'
    img.save()
    return img


def noise2d(h, w, scale=8, seed=0, octaves=4):
    rng = np.random.default_rng(seed)
    out = np.zeros((h, w), np.float32)
    amp, tot = 1.0, 0.0
    for o in range(octaves):
        s = scale * (2 ** o)
        g = rng.random((s + 1, s + 1)).astype(np.float32)
        ys = np.linspace(0, s, h, endpoint=False); xs = np.linspace(0, s, w, endpoint=False)
        y0 = ys.astype(int); x0 = xs.astype(int); fy = (ys - y0)[:, None]; fx = (xs - x0)[None, :]
        fy = fy * fy * (3 - 2 * fy); fx = fx * fx * (3 - 2 * fx)
        a = g[y0][:, x0]; b = g[y0][:, x0 + 1]; c = g[y0 + 1][:, x0]; d = g[y0 + 1][:, x0 + 1]
        out += amp * ((a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy)
        tot += amp; amp *= 0.5
    return out / tot


def mat_flat(name, rgb, rough=0.8, emit=None, emit_strength=0.0, metal=0.0):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*srgb_to_lin(rgb), 1)
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    if emit is not None:
        b.inputs["Emission Color"].default_value = (*srgb_to_lin(emit), 1)
        b.inputs["Emission Strength"].default_value = emit_strength
    return m


def mat_tex(name, img, rough=0.85, vcol=False):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    b.inputs["Roughness"].default_value = rough
    t = nt.nodes.new("ShaderNodeTexImage"); t.image = img
    nt.links.new(t.outputs["Color"], b.inputs["Base Color"])
    return m


def mat_vcol(name, rough=0.6, sss=0.0):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    b.inputs["Roughness"].default_value = rough
    a = nt.nodes.new("ShaderNodeVertexColor"); a.layer_name = "Col"
    nt.links.new(a.outputs["Color"], b.inputs["Base Color"])
    if sss:
        b.inputs["Subsurface Weight"].default_value = sss
        b.inputs["Subsurface Radius"].default_value = (0.4, 0.15, 0.08)
        b.inputs["Subsurface Scale"].default_value = 0.01
    return m


def set_vcols(obj, cols, tint=False):
    """cols: N x 3 sRGB per vertex -> point color attribute 'Col' (stored linear).
    tint=True: cols are multiply ratios (may exceed 1), stored as ratio**2.2 without clipping."""
    if tint:
        lin = np.clip(np.asarray(cols, np.float32), 0, 4) ** 2.2
        me = obj.data
        if "Col" in me.color_attributes:
            me.color_attributes.remove(me.color_attributes["Col"])
        ca = me.color_attributes.new("Col", 'FLOAT_COLOR', 'POINT')
        rgba = np.concatenate([lin, np.ones((len(lin), 1), np.float32)], axis=1)
        ca.data.foreach_set("color", rgba.ravel())
        me.color_attributes.active_color = ca
        return
    me = obj.data
    if "Col" in me.color_attributes:
        me.color_attributes.remove(me.color_attributes["Col"])
    ca = me.color_attributes.new("Col", 'FLOAT_COLOR', 'POINT')
    lin = srgb_to_lin(np.clip(cols, 0, 1))
    rgba = np.concatenate([lin, np.ones((len(lin), 1), np.float32)], axis=1)
    ca.data.foreach_set("color", rgba.ravel())
    me.color_attributes.active_color = ca


def link(obj, coll=None):
    (coll or bpy.context.scene.collection).objects.link(obj)
    return obj


def new_obj_from_bm(name, bm, mat=None):
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new(name, me)
    link(o)
    if mat:
        me.materials.append(mat)
    return o


def shade_smooth(o, angle=40):
    for p in o.data.polygons:
        p.use_smooth = True
    try:
        o.data.set_sharp_from_angle(angle=math.radians(angle))
    except Exception:
        pass


def lathe(name, profile, segs=24, mat=None, cap_bottom=True, cap_top=True, wobble=0.0, seed=0):
    """profile: list of (radius, z). Builds a surface of revolution about Z."""
    rng = np.random.default_rng(seed)
    bm = bmesh.new()
    rings = []
    for (r, z) in profile:
        ring = []
        for i in range(segs):
            a = 2 * math.pi * i / segs
            rr = r * (1 + wobble * (rng.random() - 0.5))
            ring.append(bm.verts.new((rr * math.cos(a), rr * math.sin(a), z)))
        rings.append(ring)
    for k in range(len(rings) - 1):
        for i in range(segs):
            j = (i + 1) % segs
            bm.faces.new((rings[k][i], rings[k][j], rings[k + 1][j], rings[k + 1][i]))
    if cap_bottom and profile[0][0] > 1e-4:
        bm.faces.new(list(reversed(rings[0])))
    if cap_top and profile[-1][0] > 1e-4:
        bm.faces.new(rings[-1])
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    o = new_obj_from_bm(name, bm, mat)
    shade_smooth(o)
    return o


def tube_along(name, pts, radii, segs=12, mat=None):
    """Tube through 3D points with per-point radius."""
    bm = bmesh.new()
    rings = []
    pts = [Vector(p) for p in pts]
    up = Vector((0, 0, 1))
    for i, p in enumerate(pts):
        t = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized()
        ref = up if abs(t.dot(up)) < 0.9 else Vector((1, 0, 0))
        n1 = t.cross(ref).normalized(); n2 = t.cross(n1).normalized()
        ring = [bm.verts.new(p + radii[i] * (math.cos(2 * math.pi * k / segs) * n1 + math.sin(2 * math.pi * k / segs) * n2)) for k in range(segs)]
        rings.append(ring)
    for a in range(len(rings) - 1):
        for k in range(segs):
            l = (k + 1) % segs
            bm.faces.new((rings[a][k], rings[a][l], rings[a + 1][l], rings[a + 1][k]))
    bm.faces.new(list(reversed(rings[0]))); bm.faces.new(rings[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    o = new_obj_from_bm(name, bm, mat)
    shade_smooth(o)
    return o


def join(objs, name):
    bpy.ops.object.select_all(action='DESELECT')
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.object.join()
    objs[0].name = name
    objs[0].data.name = name
    return objs[0]


def apply_mods(o):
    bpy.ops.object.select_all(action='DESELECT')
    bpy.context.view_layer.objects.active = o
    o.select_set(True)
    for m in list(o.modifiers):
        bpy.ops.object.modifier_apply(modifier=m.name)


def box_uv(o, size=1.0):
    bpy.ops.object.select_all(action='DESELECT')
    bpy.context.view_layer.objects.active = o; o.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.cube_project(cube_size=size)
    bpy.ops.object.mode_set(mode='OBJECT')


# ---------------- preview rendering ----------------

def setup_preview_scene(bg=(0.30, 0.28, 0.30), sun_col=(1.0, 0.88, 0.75), strength=4.0):
    sc = bpy.context.scene
    sc.render.engine = 'BLENDER_EEVEE_NEXT'
    sc.render.resolution_x, sc.render.resolution_y = 900, 1100
    sc.render.film_transparent = False
    sc.view_settings.view_transform = 'AgX'
    sc.view_settings.look = 'AgX - Medium High Contrast'
    w = bpy.data.worlds.get("PreviewWorld") or bpy.data.worlds.new("PreviewWorld")
    w.use_nodes = True
    w.node_tree.nodes["Background"].inputs[0].default_value = (*srgb_to_lin(bg), 1)
    w.node_tree.nodes["Background"].inputs[1].default_value = 0.6
    sc.world = w
    for n, rot, col, en in (("Key", (math.radians(55), 0, math.radians(-35)), sun_col, strength),
                            ("Rim", (math.radians(70), 0, math.radians(160)), (0.55, 0.65, 1.0), strength * 0.7)):
        if n in bpy.data.objects:
            continue
        L = bpy.data.lights.new(n, 'SUN'); L.energy = en; L.color = srgb_to_lin(col)
        L.angle = math.radians(8)
        o = bpy.data.objects.new(n, L); o.rotation_euler = rot; link(o)
    if "Ground" not in bpy.data.objects:
        bpy.ops.mesh.primitive_plane_add(size=30)
        g = bpy.context.active_object; g.name = "Ground"
        g.data.materials.append(mat_flat("M_PreviewGround", (0.45, 0.40, 0.36), 0.95))


def render_views(prefix, target_h, views=((0, "front"), (35, "three_quarter"), (90, "side"), (180, "back")), center=None, dist=None, lens=50, size=None):
    sc = bpy.context.scene
    if size:
        sc.render.resolution_x, sc.render.resolution_y = size
    cam = bpy.data.objects.get("PrevCam")
    if not cam:
        cam = bpy.data.objects.new("PrevCam", bpy.data.cameras.new("PrevCam")); link(cam)
    cam.data.lens = lens
    sc.camera = cam
    c = Vector(center or (0, 0, target_h * 0.52))
    d = dist or target_h * 2.6
    out = []
    for deg, tag in views:
        a = math.radians(deg)
        # character faces -Y; camera at -Y rotated by deg about Z
        pos = c + Vector((d * math.sin(a), -d * math.cos(a), target_h * 0.08))
        cam.location = pos
        cam.rotation_euler = (c - pos).to_track_quat('-Z', 'Y').to_euler()
        path = os.path.join(ROOT, "renders", f"{prefix}_{tag}.png")
        sc.render.filepath = path
        bpy.ops.render.render(write_still=True)
        out.append(path)
    return out
