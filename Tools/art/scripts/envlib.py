# Environment kit helpers (Blender 4.5): CC0 Poly Haven PBR materials, solid modelling helpers, FBX export, preview renders.
import bpy, bmesh, math, os, random
import numpy as np
from mathutils import Vector, Matrix, noise
from alib import ROOT, link, new_obj_from_bm, shade_smooth, srgb_to_lin, mat_flat, join, apply_mods

PH = os.path.join(ROOT, "polyhaven", "tex")
ETEX = os.path.join(ROOT, "textures", "env")
EXPORT = os.path.join(ROOT, "export", "ENV2")
os.makedirs(ETEX, exist_ok=True)


def _img(src, dst, size=2048, normal=False):
    """Copy a Poly Haven map into textures/env at <= size (JPG colour, PNG normal), once."""
    if not os.path.exists(dst):
        import subprocess
        fmt = "png" if dst.endswith(".png") else "jpeg"
        subprocess.run(["sips", "-s", "format", fmt, "-s", "formatOptions", "90", "-Z", str(size), src, "--out", dst],
                       check=True, capture_output=True)
    img = bpy.data.images.load(dst, check_existing=True)
    if normal or "_R." in dst or "_N." in dst:
        img.colorspace_settings.name = "Non-Color"
    return img


def pbr(name, phid, tint=None, rough_mul=1.0, size=2048):
    """Principled material from a Poly Haven texture set. Saves T_<name>_D.jpg / _N.png / _R.jpg in textures/env."""
    m = bpy.data.materials.get(name)
    if m:
        return m
    m = bpy.data.materials.new(name); m.use_nodes = True
    nt = m.node_tree; b = nt.nodes["Principled BSDF"]
    d = os.path.join(PH, phid)
    base = name.replace("M_", "T_")
    di = _img(os.path.join(d, f"{phid}_diff_2k.png"), os.path.join(ETEX, f"{base}_D.jpg"), size)
    td = nt.nodes.new("ShaderNodeTexImage"); td.image = di
    col = td.outputs["Color"]
    if tint is not None:
        mix = nt.nodes.new("ShaderNodeMix"); mix.data_type = 'RGBA'; mix.blend_type = 'MULTIPLY'
        mix.inputs["Factor"].default_value = 1.0
        nt.links.new(col, mix.inputs[6]); mix.inputs[7].default_value = (*srgb_to_lin(tint), 1)
        col = mix.outputs[2]
    nt.links.new(col, b.inputs["Base Color"])
    rp = os.path.join(d, f"{phid}_rough_2k.png")
    if os.path.exists(rp):
        tr = nt.nodes.new("ShaderNodeTexImage"); tr.image = _img(rp, os.path.join(ETEX, f"{base}_R.jpg"), size)
        if rough_mul != 1.0:
            mm = nt.nodes.new("ShaderNodeMath"); mm.operation = 'MULTIPLY'; mm.inputs[1].default_value = rough_mul
            nt.links.new(tr.outputs["Color"], mm.inputs[0]); nt.links.new(mm.outputs[0], b.inputs["Roughness"])
        else:
            nt.links.new(tr.outputs["Color"], b.inputs["Roughness"])
    np_ = os.path.join(d, f"{phid}_nor_gl_2k.png")
    if os.path.exists(np_):
        tn = nt.nodes.new("ShaderNodeTexImage"); tn.image = _img(np_, os.path.join(ETEX, f"{base}_N.png"), size, normal=True)
        nm = nt.nodes.new("ShaderNodeNormalMap")
        nt.links.new(tn.outputs["Color"], nm.inputs["Color"]); nt.links.new(nm.outputs["Normal"], b.inputs["Normal"])
    return m


def image_mat(name, path, rough=0.85, alpha=False):
    m = bpy.data.materials.get(name)
    if m:
        return m
    m = bpy.data.materials.new(name); m.use_nodes = True
    nt = m.node_tree; b = nt.nodes["Principled BSDF"]
    t = nt.nodes.new("ShaderNodeTexImage"); t.image = bpy.data.images.load(path, check_existing=True)
    nt.links.new(t.outputs["Color"], b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = rough
    if alpha:
        nt.links.new(t.outputs["Alpha"], b.inputs["Alpha"])
        try:
            m.surface_render_method = 'DITHERED'
        except Exception:
            m.blend_method = 'CLIP'
    return m


# ---------------- geometry ----------------
def cube(x0, y0, z0, x1, y1, z1, mat=None, name="box"):
    bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co = Vector((x0 + (v.co.x + 0.5) * (x1 - x0), y0 + (v.co.y + 0.5) * (y1 - y0), z0 + (v.co.z + 0.5) * (z1 - z0)))
    return new_obj_from_bm(name, bm, mat)


def bevel(o, w=0.04, segs=2, angle=40):
    m = o.modifiers.new("bev", 'BEVEL'); m.width = w; m.segments = segs
    m.limit_method = 'ANGLE'; m.angle_limit = math.radians(angle)
    m.harden_normals = False
    return m


def boolean_cut(o, cutter, op='DIFFERENCE'):
    m = o.modifiers.new("bool", 'BOOLEAN'); m.object = cutter; m.operation = op; m.solver = 'EXACT'
    apply_mods(o)
    bpy.data.objects.remove(cutter, do_unlink=True)


def bisect_z(o, zs):
    bm = bmesh.new(); bm.from_mesh(o.data)
    for z in zs:
        geom = bm.verts[:] + bm.edges[:] + bm.faces[:]
        bmesh.ops.bisect_plane(bm, geom=geom, plane_co=(0, 0, z), plane_no=(0, 0, 1))
    bm.to_mesh(o.data); bm.free()


def subdivide(o, cuts=2):
    bm = bmesh.new(); bm.from_mesh(o.data)
    bmesh.ops.subdivide_edges(bm, edges=bm.edges[:], cuts=cuts, use_grid_fill=True)
    bm.to_mesh(o.data); bm.free()


def assign_by(o, mats, fn):
    """mats: list of materials; fn(face_center, normal) -> index into mats."""
    me = o.data
    me.materials.clear()
    for m in mats:
        me.materials.append(m)
    for p in me.polygons:
        p.material_index = fn(Vector(p.center), Vector(p.normal))


def wobble(o, amp=0.02, scale=1.5, seed=0, zmin=-1e9, axis_mask=(1, 1, 1)):
    """Hand-made unevenness: displace vertices by 3D noise (only above zmin)."""
    off = Vector((seed * 17.3, seed * 5.1, seed * 9.7))
    for v in o.data.vertices:
        if v.co.z < zmin:
            continue
        n = noise.noise_vector(v.co * scale + off)
        v.co += Vector((n.x * axis_mask[0], n.y * axis_mask[1], n.z * axis_mask[2])) * amp


def world_uv(o, scale=0.5, mode="box"):
    """Box-project UVs in world metres * scale (scale 0.5 = texture repeats every 2 m), by face normal."""
    me = o.data
    if not me.uv_layers:
        me.uv_layers.new(name="UVMap")
    uv = me.uv_layers.active.data
    for p in me.polygons:
        n = p.normal; ax = max(range(3), key=lambda i: abs(n[i]))
        for li in p.loop_indices:
            co = me.vertices[me.loops[li].vertex_index].co
            if ax == 0:
                u, v = co.y * (1 if n.x > 0 else -1), co.z
            elif ax == 1:
                u, v = -co.x * (1 if n.y > 0 else -1), co.z
            else:
                u, v = co.x, co.y
            uv[li].uv = (u * scale, v * scale)


def add_uv2(o):
    """Lightmap UV channel (UE uses channel 1) via smart project."""
    me = o.data
    if len(me.uv_layers) < 2:
        me.uv_layers.new(name="Lightmap")
    bpy.ops.object.select_all(action='DESELECT'); bpy.context.view_layer.objects.active = o; o.select_set(True)
    me.uv_layers.active_index = 1
    bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.01)
    bpy.ops.object.mode_set(mode='OBJECT')
    me.uv_layers.active_index = 0


def pole(p0, p1, r=0.06, mat=None, segs=8, taper=0.85, seed=0):
    """Rough timber/bamboo pole between two points."""
    from alib import tube_along
    p0, p1 = Vector(p0), Vector(p1)
    n = max(3, int((p1 - p0).length / 0.5) + 1)
    rng = np.random.default_rng(abs(int(seed)))
    pts = [p0.lerp(p1, float(t)) + Vector(rng.normal(0, r * 0.15, 3)) * float(0 < i < n - 1) for i, t in enumerate(np.linspace(0, 1, n))]
    rad = [float(r * (1 - (1 - taper) * t)) for t in np.linspace(0, 1, n)]
    o = tube_along("pole", pts, rad, segs, mat)
    # UV: u around, v along length (1 unit per metre)
    me = o.data
    if not me.uv_layers:
        me.uv_layers.new(name="UVMap")
    uvl = me.uv_layers.active.data
    L = (p1 - p0).length; d = (p1 - p0).normalized()
    for poly in me.polygons:
        for li in poly.loop_indices:
            vi = me.loops[li].vertex_index; co = me.vertices[vi].co
            t = (co - p0).dot(d)
            ring = vi % segs
            uvl[li].uv = (ring / segs * 0.5, t * 0.5)
    return o


ASSETS = []


def finish(o, name, folder, pivot="bottom_centre", lightmap=True):
    """Apply modifiers/transforms, set pivot, add lightmap UVs, queue for export to export/ENV2/<folder>/<name>.fbx."""
    o.name = name; o.data.name = name
    bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
    for m in list(o.modifiers):
        bpy.ops.object.modifier_apply(modifier=m.name)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    P = np.array([v.co[:] for v in o.data.vertices])
    if pivot == "bottom_centre":
        off = Vector(((P[:, 0].max() + P[:, 0].min()) / 2, (P[:, 1].max() + P[:, 1].min()) / 2, P[:, 2].min()))
        o.data.transform(Matrix.Translation(-off))
    if lightmap:
        add_uv2(o)
    ASSETS.append((o, folder))
    return o


def export_all(only=None):
    os.makedirs(EXPORT, exist_ok=True)
    out = []
    for o, folder in ASSETS:
        if only and o.name not in only:
            continue
        d = os.path.join(EXPORT, folder); os.makedirs(d, exist_ok=True)
        loc = o.location.copy(); o.location = (0, 0, 0)
        bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
        p = os.path.join(d, o.name + ".fbx")
        bpy.ops.export_scene.fbx(filepath=p, use_selection=True, apply_unit_scale=True, apply_scale_options='FBX_SCALE_ALL',
                                 axis_forward='-Y', axis_up='Z', mesh_smooth_type='FACE', use_tspace=True,
                                 path_mode='STRIP', embed_textures=False, add_leaf_bones=False, bake_space_transform=False)
        o.location = loc
        out.append(p)
    write_manifest()
    return out


def write_manifest():
    """export/ENV2/materials.json: every material used by the kit -> its textures or flat values, for the Unreal importer."""
    import json
    path = os.path.join(EXPORT, "materials.json")
    man = json.load(open(path)) if os.path.exists(path) else {}
    for o, _ in ASSETS:
        for m in o.data.materials:
            if not m or m.name in man:
                continue
            nt = m.node_tree; b = nt.nodes.get("Principled BSDF"); e = {}
            for n in nt.nodes:
                if n.type == 'TEX_IMAGE' and n.image:
                    f = bpy.path.abspath(n.image.filepath)
                    base = os.path.basename(f)
                    tag = "N" if ("_N." in base or "_nor_" in base) else ("R" if "_R." in base else "D")
                    e[tag] = f
                if n.type == 'MIX' and n.blend_type == 'MULTIPLY':
                    e["tint"] = list(n.inputs[7].default_value)[:3]
            if b:
                e["base"] = list(b.inputs["Base Color"].default_value)[:3]
                e["rough"] = b.inputs["Roughness"].default_value
                e["metal"] = b.inputs["Metallic"].default_value
                es = b.inputs["Emission Strength"].default_value
                if es > 0:
                    e["emit"] = [c * es for c in list(b.inputs["Emission Color"].default_value)[:3]]
                e["masked"] = bool(b.inputs["Alpha"].is_linked)
            man[m.name] = e
    json.dump(man, open(path, "w"), indent=1)


# ---------------- preview ----------------
def preview_scene(sun_rot=(58, 0, -40), sun_col=(1.0, 0.62, 0.38), sun_e=3.0, sky=(0.42, 0.30, 0.30), sky_e=0.8, ground_mat=None, res=(1600, 900), hdri=None, hdri_rot=0.0):
    sc = bpy.context.scene
    sc.render.engine = 'CYCLES'
    sc.cycles.samples = 48; sc.cycles.use_denoising = True
    try:
        sc.cycles.device = 'CPU'
    except Exception:
        pass
    sc.render.resolution_x, sc.render.resolution_y = res
    sc.render.image_settings.file_format = 'JPEG'; sc.render.image_settings.quality = 90
    sc.view_settings.view_transform = 'AgX'
    sc.view_settings.look = 'AgX - Punchy'
    w = bpy.data.worlds.get("EnvWorld") or bpy.data.worlds.new("EnvWorld"); w.use_nodes = True
    w.node_tree.nodes["Background"].inputs[0].default_value = (*srgb_to_lin(sky), 1)
    w.node_tree.nodes["Background"].inputs[1].default_value = sky_e
    if hdri:
        nt = w.node_tree; env = nt.nodes.new("ShaderNodeTexEnvironment")
        env.image = bpy.data.images.load(os.path.join(ROOT, "polyhaven", "hdri", hdri + ".hdr"), check_existing=True)
        tc = nt.nodes.new("ShaderNodeTexCoord"); mp = nt.nodes.new("ShaderNodeMapping")
        mp.inputs["Rotation"].default_value[2] = math.radians(hdri_rot)
        nt.links.new(tc.outputs["Generated"], mp.inputs["Vector"]); nt.links.new(mp.outputs["Vector"], env.inputs["Vector"])
        nt.links.new(env.outputs["Color"], nt.nodes["Background"].inputs[0])
    sc.world = w
    L = bpy.data.lights.new("Sun", 'SUN'); L.energy = sun_e; L.color = srgb_to_lin(sun_col); L.angle = math.radians(3)
    so = bpy.data.objects.new("Sun", L); so.rotation_euler = [math.radians(a) for a in sun_rot]; link(so)
    if ground_mat:
        bpy.ops.mesh.primitive_plane_add(size=80); g = bpy.context.active_object; g.name = "PrevGround"
        g.data.materials.append(ground_mat); world_uv(g, 0.25)


def camera_shot(path, loc, target, lens=35):
    sc = bpy.context.scene
    cam = bpy.data.objects.get("EnvCam")
    if not cam:
        cam = bpy.data.objects.new("EnvCam", bpy.data.cameras.new("EnvCam")); link(cam)
    cam.data.lens = lens; sc.camera = cam
    cam.location = Vector(loc)
    cam.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)
