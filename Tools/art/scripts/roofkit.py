# Shared thatch-roof, mud-wall and relief builders used by the Tano and hub kits (same look as the village kit).
import bpy, bmesh, math
import numpy as np
from mathutils import Vector, noise
from alib import new_obj_from_bm, shade_smooth, apply_mods
from envlib import cube, boolean_cut, bevel, bisect_z, subdivide, wobble, world_uv, assign_by, pole


def thatch_slab(E0, E1, R0, R1, mat, thick=0.28, rows=10, cols=14, seed=0, fringe=0.12):
    rng = np.random.default_rng(seed)
    E0, E1, R0, R1 = map(Vector, (E0, E1, R0, R1))
    nrm = (E1 - E0).cross(R0 - E0).normalized()
    if nrm.z < 0:
        nrm = -nrm
    bm = bmesh.new(); top = []; bot = []
    for r in range(rows + 1):
        t = r / rows; rt, rb = [], []
        for c in range(cols + 1):
            s = c / cols
            p = (E0.lerp(E1, s)).lerp(R0.lerp(R1, s), t)
            bulge = 0.06 * math.sin(math.pi * t) + rng.normal(0, 0.015)
            if r == 0:
                p = p - Vector((0, 0, rng.uniform(0, fringe)))
            rt.append(bm.verts.new(p + nrm * (thick + bulge))); rb.append(bm.verts.new(p))
        top.append(rt); bot.append(rb)
    for r in range(rows):
        for c in range(cols):
            bm.faces.new((top[r][c], top[r][c + 1], top[r + 1][c + 1], top[r + 1][c]))
            bm.faces.new((bot[r][c], bot[r + 1][c], bot[r + 1][c + 1], bot[r][c + 1]))
    for c in range(cols):
        bm.faces.new((bot[0][c], bot[0][c + 1], top[0][c + 1], top[0][c]))
        bm.faces.new((top[rows][c], top[rows][c + 1], bot[rows][c + 1], bot[rows][c]))
    for r in range(rows):
        bm.faces.new((top[r][0], top[r + 1][0], bot[r + 1][0], bot[r][0]))
        bm.faces.new((bot[r][cols], bot[r + 1][cols], top[r + 1][cols], top[r][cols]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    o = new_obj_from_bm("thatch", bm, mat)
    me = o.data; me.uv_layers.new(name="UVMap"); uv = me.uv_layers.active.data
    ax = (E1 - E0).normalized(); sd = ((R0 + R1) / 2 - (E0 + E1) / 2).normalized()
    for p in me.polygons:
        n = Vector(p.normal)
        for li in p.loop_indices:
            co = me.vertices[me.loops[li].vertex_index].co
            if abs(n.dot(ax)) > 0.6:
                uv[li].uv = ((co - E0).dot(sd) / 2, (co - E0).dot(nrm) * 1.5 + 0.37)
            elif abs(n.dot(sd)) > 0.6:
                uv[li].uv = ((co - E0).dot(ax) / 2, (co - E0).dot(nrm) * 1.5 + 0.37)
            else:
                uv[li].uv = ((co - E0).dot(ax) / 2, (co - E0).dot(sd) / 2)
    shade_smooth(o, 60)
    return o


def gable(W, D, z_wall, pitch, over, seed, thatch, polemat, ridge_poles=True, gable_mat=None):
    hw = W / 2 + over; hd = D / 2 + over * 0.6
    rise = hw * math.tan(math.radians(pitch))
    z_eave = z_wall + 0.12
    ze = z_eave - over * math.tan(math.radians(pitch)); zr = ze + rise
    parts = [thatch_slab((hw, -hd, ze), (hw, hd, ze), (0, -hd, zr), (0, hd, zr), thatch, seed=seed),
             thatch_slab((-hw, hd, ze), (-hw, -hd, ze), (0, hd, zr), (0, -hd, zr), thatch, seed=seed + 1)]
    parts.append(pole((0, -hd - 0.05, zr + 0.3), (0, hd + 0.05, zr + 0.3), 0.2, thatch, segs=10, taper=1.0, seed=seed))
    bm = bmesh.new()
    for y in (-D / 2, D / 2):
        dy = 0.1 if y < 0 else -0.1
        a = bm.verts.new((W / 2, y, z_wall)); b = bm.verts.new((-W / 2, y, z_wall)); c = bm.verts.new((0, y, zr - 0.05))
        a2 = bm.verts.new((W / 2, y + dy, z_wall)); b2 = bm.verts.new((-W / 2, y + dy, z_wall)); c2 = bm.verts.new((0, y + dy, zr - 0.05))
        bm.faces.new((a, b, c)); bm.faces.new((a2, c2, b2)); bm.faces.new((a, a2, b2, b)); bm.faces.new((b, b2, c2, c)); bm.faces.new((c, c2, a2, a))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    g = new_obj_from_bm("gable", bm, gable_mat or polemat); world_uv(g, 0.5); parts.append(g)
    if ridge_poles:
        for y in (-hd + 0.15, hd - 0.15):
            for s in (1, -1):
                parts.append(pole((s * hw * 0.55, y, zr - rise * 0.55 + 0.25), (-s * 0.55, y, zr + 0.75), 0.05, polemat, seed=seed + 7))
        for k, y in enumerate(np.linspace(-hd + 0.6, hd - 0.6, 4)):
            for s in (1, -1):
                parts.append(pole((s * hw * 0.92, y, ze + 0.32), (s * 0.15, y, zr + 0.25), 0.04, polemat, seed=seed + 11 + k))
    for y in np.linspace(-hd + 0.2, hd - 0.2, 7):
        for s in (1, -1):
            parts.append(pole((s * (hw - 0.05), y, ze + 0.05), (s * 0.1, y, zr - 0.15), 0.035, polemat, seed=abs(int(y * 10))))
    return parts


def mud_walls(W, D, H, z0, upper, base, base_h=1.0, T=0.32, door=(0.95, 1.95), seed=0):
    o = cube(-W / 2, -D / 2, z0, W / 2, D / 2, z0 + H, None, "walls")
    boolean_cut(o, cube(-W / 2 + T, -D / 2 + T, z0 - 0.1, W / 2 - T, D / 2 - T, z0 + H + 0.1))
    dw, dh = door
    boolean_cut(o, cube(W / 2 - T - 0.2, -dw / 2, z0 - 0.05, W / 2 + 0.2, dw / 2, z0 + dh))
    bevel(o, 0.12, 3, 50); apply_mods(o)
    bisect_z(o, [z0 + base_h]); subdivide(o, 1); wobble(o, 0.03, 1.2, seed); world_uv(o, 0.5)
    assign_by(o, [upper, base], lambda c, n: 1 if c.z < z0 + base_h else 0)
    shade_smooth(o, 35)
    return o


def relief(adinkra, symbol, size, mat, depth=0.035, res=96):
    m = adinkra.SYMBOLS[symbol](res)
    pad = np.pad(m, 2); k = 5
    m = sum(pad[i:i + res, j:j + res] for i in range(k) for j in range(k)) / (k * k)
    bm = bmesh.new()
    vs = [[bm.verts.new((depth * m[r, c], (c / (res - 1) - 0.5) * size, (0.5 - r / (res - 1)) * size)) for c in range(res)] for r in range(res)]
    for r in range(res - 1):
        for c in range(res - 1):
            bm.faces.new((vs[r][c], vs[r + 1][c], vs[r + 1][c + 1], vs[r][c + 1]))
    o = new_obj_from_bm("relief", bm, mat)
    for p in o.data.polygons:
        p.use_smooth = True
    d = o.modifiers.new("d", 'DECIMATE'); d.decimate_type = 'DISSOLVE'; d.angle_limit = math.radians(2)
    apply_mods(o); world_uv(o, 0.5)
    return o
