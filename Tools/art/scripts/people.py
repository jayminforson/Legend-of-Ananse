# Generic MPFB-based person builder shared by Ntikuma, the Grave-Keeper and Owuo's herald.
import bpy, bmesh, math
import numpy as np
from mathutils import Vector
from alib import *
from bl_ext.user_default.mpfb.services.humanservice import HumanService
from bl_ext.user_default.mpfb.services.targetservice import TargetService
import os, glob

MH = os.path.expanduser("~/Library/Application Support/Blender/4.5/mpfb/data")   # CC0 MakeHuman asset packs


def mh_file(sub, name, ext):
    hits = glob.glob(os.path.join(MH, sub, name, "*." + ext)) or glob.glob(os.path.join(MH, sub, name + "." + ext))
    return hits[0] if hits else None


class Person:
    def __init__(self, name, macro, targets=(), rig=True, look=None):
        h = HumanService.create_human(macro_detail_dict=macro, scale=0.1)
        for t, w in targets:
            p = TargetService.target_full_path(t)
            if p:
                TargetService.load_target(h, p, weight=w)
        self.rig = None
        if rig:
            HumanService.add_builtin_rig(h, "game_engine")
            self.rig = h.parent
            self.rig.name = name + "_Rig"
        look = look or {}
        self.textured = bool(look.get("skin"))
        self.assets = []
        if self.textured:
            HumanService.set_character_skin(mh_file("skins", look["skin"], "mhmat"), h, skin_type="GAMEENGINE")
        for key, sub, typ in (("eyes", "eyes", "Eyes"), ("brows", "eyebrows", "Eyebrows"), ("lashes", "eyelashes", "Eyelashes"),
                              ("hair", "hair", "Hair"), ("beard", "clothes", "Clothes")):
            if look.get(key):
                f = mh_file(sub, "high-poly" if key == "eyes" else look[key], "mhclo")
                o = HumanService.add_mhclo_asset(f, h, asset_type=typ, subdiv_levels=0, material_type="MAKESKIN")
                if key == "eyes" and look["eyes"] != "default":
                    em = mh_file("eyes/materials", look["eyes"], "png")
                    for slot in o.material_slots:
                        for n in slot.material.node_tree.nodes:
                            if n.type == 'TEX_IMAGE' and em and ("eye" in (n.image.name.lower() if n.image else "")):
                                n.image = bpy.data.images.load(os.path.join(MH, "eyes/materials", look["eyes"] + "_eye.png"), check_existing=True)
                if key == "hair":   # MakeHuman hair textures are light; dye it near-black with a multiply
                    for slot in o.material_slots:
                        nt = slot.material.node_tree
                        b = next((n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED'), None)
                        if b and b.inputs["Base Color"].links:
                            src = b.inputs["Base Color"].links[0].from_socket
                            mx = nt.nodes.new("ShaderNodeMixRGB"); mx.blend_type = 'MULTIPLY'; mx.inputs["Fac"].default_value = 1.0
                            mx.inputs["Color2"].default_value = (0.035, 0.028, 0.024, 1)
                            nt.links.new(src, mx.inputs["Color1"]); nt.links.new(mx.outputs["Color"], b.inputs["Base Color"])
                o.name = f"{name}_{typ}"
                self.assets.append(o)
        for m in list(h.modifiers):
            if m.type != 'ARMATURE':
                h.modifiers.remove(m)
        if h.data.shape_keys:
            bpy.context.view_layer.objects.active = h
            bpy.ops.object.shape_key_add(from_mix=True)
            keep = h.data.shape_keys.key_blocks[-1]
            for kb in list(h.data.shape_keys.key_blocks):
                if kb != keep:
                    h.shape_key_remove(kb)
            h.shape_key_remove(h.data.shape_keys.key_blocks[0])
        self.h = h; me = h.data
        self.V = np.array([v.co[:] for v in me.vertices])
        self.J = {}
        for g in h.vertex_groups:
            if g.name.startswith("joint-"):
                m = self.members(g.name)
                if m.any():
                    self.J[g.name[6:]] = Vector(self.V[m].mean(axis=0))
        keep = self.members("body") | ((self.members("helper-l-eye") | self.members("helper-r-eye")) if not look.get("eyes") else False)
        bm = bmesh.new(); bm.from_mesh(me); bm.verts.ensure_lookup_table()
        bmesh.ops.delete(bm, geom=[bm.verts[i] for i in range(len(self.V)) if not keep[i]], context='VERTS')
        bm.to_mesh(me); bm.free()
        self.V = np.array([v.co[:] for v in me.vertices])
        h.name = me.name = name + "_Body"
        self.name = name
        shade_smooth(h, 60)

    def members(self, gname):
        me = self.h.data
        i = self.h.vertex_groups[gname].index
        return np.array([any(g.group == i and g.weight > 0.01 for g in v.groups) for v in me.vertices])

    def paint(self, skin, hair=None, eye_iris=(0.16, 0.08, 0.04), eye_white=(0.78, 0.74, 0.68), eye_glow=None):
        V, J = self.V, self.J
        body = self.members("body"); leye = self.members("helper-l-eye"); reye = self.members("helper-r-eye")
        lips = self.members("lips")
        skin = np.array(skin)
        nz = (np.sin(V[:, 0] * 90) * np.sin(V[:, 1] * 70) * np.sin(V[:, 2] * 80)) * 0.015
        cols = np.tile(skin, (len(V), 1)) + nz[:, None]
        if hair is not None:
            hm = self.members("scalp") | ((V[:, 2] > J["l-eye"].z + 0.045) & (V[:, 1] > J["l-eye"].y - 0.02) & body)
            cols[hm] = hair
        cols[lips] = skin * 0.65
        for em in (leye, reye):
            P = V[em]
            if not len(P):
                continue
            c = P.mean(axis=0); r = (P[:, 1].max() - P[:, 1].min()) / 2
            front = (c[1] - P[:, 1]) / r
            ec = np.tile(np.array(eye_glow if eye_glow else eye_white), (len(P), 1))
            if not eye_glow:
                ec[front > 0.78] = eye_iris
                ec[front > 0.93] = [0.01, 0.01, 0.01]
            cols[em] = ec
        if self.textured:
            # the photo skin texture carries colour; vertex colour becomes a multiply tint (scars, ash, hollow sockets)
            cols = np.clip(cols / np.maximum(skin, 1e-3), 0, 2.5)
            if not eye_glow:
                cols[leye | reye] = 1.0
            set_vcols(self.h, cols, tint=True)
            self.tint_material()
        else:
            set_vcols(self.h, cols)
        self.eyes = leye | reye

    def tint_material(self, sat=1.0, bright=1.0):
        """Skin material = photo texture x vertex tint, then saturation/brightness grade (mirrored in UE's M_CharSkin)."""
        mat = self.h.data.materials[0]
        nt = mat.node_tree
        bsdf = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED')
        link = bsdf.inputs["Base Color"].links
        if not link:
            return
        src = link[0].from_socket
        vc = nt.nodes.new("ShaderNodeVertexColor"); vc.layer_name = "Col"
        mul = nt.nodes.new("ShaderNodeMixRGB"); mul.blend_type = 'MULTIPLY'; mul.inputs["Fac"].default_value = 1.0
        hsv = nt.nodes.new("ShaderNodeHueSaturation"); hsv.inputs["Saturation"].default_value = sat; hsv.inputs["Value"].default_value = bright
        nt.links.new(src, mul.inputs["Color1"]); nt.links.new(vc.outputs["Color"], mul.inputs["Color2"])
        nt.links.new(mul.outputs["Color"], hsv.inputs["Color"]); nt.links.new(hsv.outputs["Color"], bsdf.inputs["Base Color"])
        mat.name = f"M_{self.name}_Skin"
        self.grade_nodes = hsv

    def grade(self, sat, bright):
        if getattr(self, "grade_nodes", None):
            self.grade_nodes.inputs["Saturation"].default_value = sat
            self.grade_nodes.inputs["Value"].default_value = bright

    def wrap(self, mat, both_shoulders=False, offset=0.014, low=-0.12, name="ClothWrap"):
        V, J = self.V, self.J
        body = self.members("body")
        sh_l, sh_r = J["l-shoulder"], J["r-shoulder"]
        arm_x = abs(sh_l.x) * 0.80; armpit_z = sh_l.z - 0.10
        x0, z0 = -abs(sh_r.x) * 0.95, armpit_z - 0.07
        x1, z1 = J["neck"].x + 0.035, J["neck"].z + 0.01

        def diag_ok(x, z):
            t = (x - x0) / (x1 - x0)
            return z < z0 + np.clip(t, 0, 1.4) * (z1 - z0) + np.where(t <= 1, 0.0, 0.2)
        hip_z = J["pelvis"].z
        torso = body & (V[:, 2] > hip_z + low) & (V[:, 2] < sh_l.z + 0.08) & (np.abs(V[:, 0]) < arm_x) & (V[:, 2] < J["neck"].z - 0.01)
        sel = torso & (True if both_shoulders else diag_ok(V[:, 0], V[:, 2]))
        for side in ((1, -1) if both_shoulders else (1,)):
            sel |= body & (side * V[:, 0] > 0.03) & (V[:, 2] > armpit_z - 0.02) & (V[:, 2] < sh_l.z + 0.07) & \
                (side * V[:, 0] < abs(sh_l.x) + 0.11) & (V[:, 2] < J["neck"].z)
        bm = bmesh.new(); bm.from_mesh(self.h.data); bm.verts.ensure_lookup_table()
        dead = [f for f in bm.faces if not all(sel[v.index] for v in f.verts)]
        bmesh.ops.delete(bm, geom=dead, context='FACES')
        bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context='VERTS')
        for v in bm.verts:
            v.co += v.normal * offset
        w = new_obj_from_bm(f"{self.name}_{name}", bm, mat)
        for vg in list(w.vertex_groups):
            w.vertex_groups.remove(vg)
        sub = w.modifiers.new("sub", 'SUBSURF'); sub.levels = 2
        apply_mods(w)
        # soft hanging folds: stronger lower down and on the front, running from the knotted shoulder
        for v in w.data.vertices:
            k = np.clip((sh_l.z - v.co.z) / 0.5, 0, 1)
            a = math.atan2(v.co.x, -v.co.y)
            d = 0.0045 * k * math.sin(a * 6 + v.co.z * 7 + 2.5 * math.sin(v.co.x * 14 + v.co.z * 5)) * (0.6 + 0.4 * math.sin(a * 2.3 + 1.1)) \
                + 0.0015 * math.sin(a * 17 + v.co.z * 13)
            v.co += v.normal * d
        s = w.modifiers.new("thick", 'SOLIDIFY'); s.thickness = 0.006; s.offset = 1; s.use_rim = True
        apply_mods(w); cyl_uv(w, rep_u=2.0, scale_v=0.5); shade_smooth(w, 70)
        if not both_shoulders:
            from mathutils.bvhtree import BVHTree
            bvh = BVHTree.FromObject(w, bpy.context.evaluated_depsgraph_get())
            pts = []
            path = [Vector((x0, J["neck"].y - 0.12, z0)), Vector((x0 * 0.4 + x1 * 0.6, J["neck"].y - 0.14, z0 * 0.4 + z1 * 0.6)),
                    Vector((x1 + 0.02, J["neck"].y - 0.06, z1 + 0.02)), Vector((x1 + 0.06, J["neck"].y + 0.02, z1 + 0.035)),
                    Vector((x1 + 0.02, J["neck"].y + 0.1, z1 - 0.02)), Vector((x0 * 0.4 + x1 * 0.6, J["neck"].y + 0.13, z0 * 0.4 + z1 * 0.6)),
                    Vector((x0, J["neck"].y + 0.11, z0))]
            for a_, b_ in zip(path[:-1], path[1:]):
                for t in np.linspace(0, 1, 8, endpoint=False):
                    q = a_.lerp(b_, float(t)); loc, nrm, _, _ = bvh.find_nearest(q)
                    pts.append(loc + nrm * 0.012 if loc else q)
            roll = tube_along(f"{self.name}_{name}_Roll", pts, [0.016 + 0.004 * math.sin(i * 0.9) for i in range(len(pts))], 10, mat)
            cyl_uv(roll, rep_u=2.0, scale_v=0.5)
            w = join([w, roll], f"{self.name}_{name}")
        return w

    def skirt(self, mat, hem_frac=0.5, flare=0.32, folds=9, name="ClothSkirt", hem_z=None):
        V, J = self.V, self.J
        body = self.members("body")
        hip_z = J["pelvis"].z; ring_z = hip_z - 0.06
        band = body & (np.abs(V[:, 2] - ring_z) < 0.03) & (np.abs(V[:, 0]) < 0.24)
        rx = np.abs(V[band, 0]).max() + 0.025; ry = np.abs(V[band, 1] - V[band, 1].mean()).max() + 0.03
        cy0 = V[band, 1].mean()
        if hem_z is None:
            hem_z = J["l-knee"].z + (J["l-ankle"].z - J["l-knee"].z) * hem_frac
        bm = bmesh.new(); segs = 128; rows = 30; grid = []
        rng = np.random.default_rng(len(name) + folds)
        ph = rng.random(6) * 6.28
        for r in range(rows + 1):
            t = r / rows
            z = ring_z + 0.05 - t * (ring_z + 0.05 - hem_z)
            row = []
            for i in range(segs):
                a = 2 * math.pi * i / segs
                fl = 1 + flare * t ** 1.3
                # gathered at the waist, then deep irregular folds that widen toward the hem
                fo = 1 + (0.012 + 0.07 * t) * math.sin(a * folds + ph[0] + 0.6 * math.sin(a * 3 + ph[1])) \
                       + (0.004 + 0.025 * t) * math.sin(a * (folds * 2 + 3) + ph[2]) + 0.03 * t * math.sin(a * 4 + ph[3]) \
                       + 0.008 * (1 - t) * math.sin(a * 40)
                zz = z + (0.035 * t * math.sin(a * 3 + ph[4]) + 0.012 * t * math.sin(a * 11 + ph[5]) if r >= rows - 1 else 0)
                row.append(bm.verts.new((math.sin(a) * rx * fl * fo, cy0 - math.cos(a) * ry * fl * fo, zz)))
            grid.append(row)
        for r in range(rows):
            for i in range(segs):
                j = (i + 1) % segs
                bm.faces.new((grid[r][i], grid[r][j], grid[r + 1][j], grid[r + 1][i]))
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        sk = new_obj_from_bm(f"{self.name}_{name}", bm, mat)
        s2 = sk.modifiers.new("thick", 'SOLIDIFY'); s2.thickness = 0.007; s2.use_rim = True
        apply_mods(sk); cyl_uv(sk); shade_smooth(sk, 70)
        self.rx, self.ry, self.cy0, self.ring_z = rx, ry, cy0, ring_z
        return sk


def cyl_uv(o, rep_u=3.0, scale_v=0.35):
    me2 = o.data
    while me2.uv_layers:
        me2.uv_layers.remove(me2.uv_layers[0])
    uvl = me2.uv_layers.new(name="UVMap")
    for poly in me2.polygons:
        us = []
        for li in poly.loop_indices:
            co = me2.vertices[me2.loops[li].vertex_index].co
            us.append(((math.atan2(co.x, -co.y) / (2 * math.pi)) % 1.0, co.z / scale_v))
        uu = [u for u, _ in us]
        if max(uu) - min(uu) > 0.5:
            us = [((u + 1.0) if u < 0.5 else u, v) for u, v in us]
        for li, (u, v) in zip(poly.loop_indices, us):
            uvl.data[li].uv = (u * rep_u, v)


def weave_normal(S=1024, seed=0, strength=2.0):
    """Woven-cloth normal map (tangent space) from a weave height field plus slub noise."""
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float32) / S
    hgt = 0.5 * (np.sin(xx * S * 0.9) * np.sign(np.sin(yy * S * 0.45))) + 0.5 * (np.sin(yy * S * 0.9) * np.sign(np.sin(xx * S * 0.45)))
    hgt = hgt * 0.6 + noise2d(S, S, 60, seed=seed) * 0.8
    gy, gx = np.gradient(hgt)
    n = np.dstack([-gx * strength, gy * strength, np.ones_like(hgt)])
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    return n * 0.5 + 0.5


def cloth_material(name, D, rough=0.9, normal_strength=0.6):
    """D: HxWx3 sRGB array. Saves T_<name>_D and T_<name>_N and wires a Principled material (also read by the UE import)."""
    img = save_png(np.clip(D, 0, 1).astype(np.float32), f"T_{name}_D")
    nimg = save_png(weave_normal(D.shape[0], seed=len(name)).astype(np.float32), f"T_{name}_N")
    nimg.colorspace_settings.name = 'Non-Color'
    m = mat_tex(f"M_{name}", img, rough)
    nt = m.node_tree; b = nt.nodes["Principled BSDF"]
    tn = nt.nodes.new("ShaderNodeTexImage"); tn.image = nimg
    nm = nt.nodes.new("ShaderNodeNormalMap"); nm.inputs["Strength"].default_value = normal_strength
    nt.links.new(tn.outputs["Color"], nm.inputs["Color"]); nt.links.new(nm.outputs["Normal"], b.inputs["Normal"])
    b.inputs["Sheen Weight"].default_value = 0.3
    return m


def adinkra_cloth(name, base, ink, symbols, S=1024, cells=3, seed=1, faded=0.0, patches=0, lines=True):
    """Hand-stamped adinkra cloth: dyed ground, symbols printed in a grid of comb-ruled squares, wear and fading."""
    import adinkra
    n = noise2d(S, S, 6, seed=seed); n2 = noise2d(S, S, 40, seed=seed + 1)
    D = np.array(base)[None, None, :] * (0.82 + 0.28 * n[..., None] + 0.06 * n2[..., None])
    m = adinkra.stamp_sheet(symbols, S, cells, wear_seed=seed + 2, lines=lines)
    D = D * (1 - m[..., None] * 0.92) + np.array(ink)[None, None, :] * m[..., None] * 0.92
    if faded:
        f = np.clip(noise2d(S, S, 3, seed=seed + 3) * 1.4 - 0.2, 0, 1)[..., None] * faded
        D = D * (1 - f) + np.array([0.72, 0.68, 0.62]) * f
    rng = np.random.default_rng(seed)
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float32) / S
    for k in range(patches):
        cx, cy = rng.random(2); w, h = 0.05 + 0.06 * rng.random(), 0.04 + 0.06 * rng.random()
        col = [(0.42, 0.22, 0.12), (0.20, 0.19, 0.27), (0.58, 0.50, 0.32), (0.28, 0.24, 0.17)][k % 4]
        pm = (np.abs(xx - cx) < w) & (np.abs(yy - cy) < h)
        edge = pm & ((np.abs(np.abs(xx - cx) - w) < 0.004) | (np.abs(np.abs(yy - cy) - h) < 0.004)) & ((((xx + yy) * S) % 10) < 5)
        D = np.where(pm[..., None], np.array(col) * (0.8 + 0.3 * n[..., None]), D)
        D = np.where(edge[..., None], np.array([0.85, 0.8, 0.7]), D)
    return cloth_material(name, D)


def stripe_cloth(name, base, stripes, S=512, seed=1, vertical=False):
    """Woven cloth: base colour + list of (pos 0..1, width, rgb) bands; slight weave noise."""
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float32) / S
    n = noise2d(S, S, 8, seed=seed)
    img = np.array(base)[None, None, :] * (0.8 + 0.35 * n[..., None])
    weave = 0.06 * (np.sin(xx * S * 1.2) * np.sin(yy * S * 1.2))
    coord = xx if vertical else yy
    for pos, wdt, col in stripes:
        m = (np.abs(coord - pos) < wdt / 2)[..., None]
        img = np.where(m, np.array(col)[None, None, :] * (0.85 + 0.3 * n[..., None]), img)
    img = img * (1 + weave[..., None])
    return save_png(np.clip(img, 0, 1).astype(np.float32), name)


def scale_group(objs, height):
    """Uniformly scale meshes (and their rigs) so the tallest point is `height` m; keeps armature links."""
    meshes = [o for o in objs if o.type == 'MESH']
    top = max((o.matrix_world @ v.co).z for o in meshes for v in o.data.vertices)
    k = height / top
    rigs = {o.parent for o in objs if o.parent and o.parent.type == 'ARMATURE'}
    rigs |= {m.object for o in meshes for m in o.modifiers if m.type == 'ARMATURE' and m.object}
    for o in objs:
        if o.parent:
            mw = o.matrix_world.copy(); o.parent = None; o.matrix_world = mw
    for o in list(objs) + list(rigs):
        o.scale = (k, k, k)
        bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
        bpy.ops.object.transform_apply(location=False, scale=True)
    return k
