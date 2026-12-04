# Generic MPFB-based person builder shared by Ntikuma, the Grave-Keeper and Owuo's herald.
import bpy, bmesh, math
import numpy as np
from mathutils import Vector
from alib import *
from bl_ext.user_default.mpfb.services.humanservice import HumanService
from bl_ext.user_default.mpfb.services.targetservice import TargetService


class Person:
    def __init__(self, name, macro, targets=(), rig=True):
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
        keep = self.members("body") | self.members("helper-l-eye") | self.members("helper-r-eye")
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
        set_vcols(self.h, cols)
        self.eyes = leye | reye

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
        s = w.modifiers.new("thick", 'SOLIDIFY'); s.thickness = 0.006; s.offset = 1
        sub = w.modifiers.new("sub", 'SUBSURF'); sub.levels = 1
        apply_mods(w); cyl_uv(w); shade_smooth(w, 70)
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
        bm = bmesh.new(); segs = 64; rows = 16; grid = []
        for r in range(rows + 1):
            t = r / rows
            z = ring_z + 0.05 - t * (ring_z + 0.05 - hem_z)
            row = []
            for i in range(segs):
                a = 2 * math.pi * i / segs
                fl = 1 + flare * t ** 1.3
                fo = 1 + (0.02 + 0.06 * t) * math.sin(a * folds + 1.3) + 0.03 * t * math.sin(a * 4)
                zz = z + (0.03 * t * math.sin(a * 3 + 0.5) if r == rows else 0)
                row.append(bm.verts.new((math.sin(a) * rx * fl * fo, cy0 - math.cos(a) * ry * fl * fo, zz)))
            grid.append(row)
        for r in range(rows):
            for i in range(segs):
                j = (i + 1) % segs
                bm.faces.new((grid[r][i], grid[r][j], grid[r + 1][j], grid[r + 1][i]))
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        sk = new_obj_from_bm(f"{self.name}_{name}", bm, mat)
        s2 = sk.modifiers.new("thick", 'SOLIDIFY'); s2.thickness = 0.006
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
