# Prologue village kit v2: Asante compound houses (mud plaster over a red laterite base, Adinkra reliefs, steep thatch),
# compound wall, veranda house, funeral canopy, cloth awning, drum stand, plus a preview of the funeral-ground street.
# CC0 Poly Haven materials. Metres, Z up, front faces +X, pivot bottom centre.
# Usage: Blender -b -P build_village_v2.py [-- noexport]
import bpy, bmesh, math, os, sys
import numpy as np
from mathutils import Vector, Matrix
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from alib import *
from envlib import *
import envlib
import adinkra
from people import adinkra_cloth, stripe_cloth

clear_scene()
ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
M = {
    "plaster": pbr("M_VIL_MudPlaster", "clay_plaster", tint=(1.0, 0.9, 0.78)),
    "plaster_relief": pbr("M_VIL_MudPlasterPattern", "patterned_clay_plaster", tint=(1.0, 0.86, 0.70)),
    "laterite": pbr("M_VIL_RedLaterite", "red_plaster_weathered", tint=(0.95, 0.62, 0.50)),
    "plinth": pbr("M_VIL_LateriteStones", "red_mud_stones"),
    "thatch": pbr("M_VIL_Thatch", "thatch_roof_angled", tint=(1.25, 1.05, 0.75)),
    "wood": pbr("M_VIL_WeatheredWood", "weathered_brown_planks"),
    "pole": pbr("M_VIL_PoleBark", "bark_brown_02", tint=(0.95, 0.85, 0.72)),
    "ground": pbr("M_VIL_RedEarth", "red_dirt_mud_01"),
    "dark": mat_flat("M_VIL_Shadow", (0.05, 0.035, 0.03), 1.0),
}
M["funeral"] = adinkra_cloth("VIL_FuneralCloth", (0.48, 0.08, 0.05), (0.05, 0.03, 0.03), ["owuo_atwedee", "adinkrahene"], cells=3, seed=21)
_kimg = stripe_cloth("T_VIL_AwningCloth_D", (0.75, 0.30, 0.10), [(0.1, 0.08, (0.9, 0.65, 0.1)), (0.3, 0.05, (0.15, 0.35, 0.12)),
                          (0.5, 0.12, (0.65, 0.10, 0.06)), (0.72, 0.05, (0.9, 0.65, 0.1)), (0.9, 0.08, (0.12, 0.08, 0.05))], seed=4)
M["kente"] = mat_tex("M_VIL_AwningCloth", _kimg, 0.9)

BASE_H = 1.0     # red laterite band height above the plinth


def relief(symbol, size=0.7, depth=0.035, res=96):
    """Raised plaster Adinkra relief facing +X (sits on a wall face)."""
    m = adinkra.SYMBOLS[symbol](res)
    pad = np.pad(m, 2); k = 5
    m = sum(pad[i:i + res, j:j + res] for i in range(k) for j in range(k)) / (k * k)
    bm = bmesh.new()
    vs = [[bm.verts.new((depth * m[r, c], (c / (res - 1) - 0.5) * size, (0.5 - r / (res - 1)) * size)) for c in range(res)] for r in range(res)]
    for r in range(res - 1):
        for c in range(res - 1):
            bm.faces.new((vs[r][c], vs[r + 1][c], vs[r + 1][c + 1], vs[r][c + 1]))
    o = new_obj_from_bm("relief", bm, M["plaster"])
    for p in o.data.polygons:
        p.use_smooth = True
    d = o.modifiers.new("d", 'DECIMATE'); d.decimate_type = 'DISSOLVE'; d.angle_limit = math.radians(2)
    apply_mods(o)
    world_uv(o, 0.5)
    return o


def at(o, loc, rotz=0.0):
    o.rotation_euler = (0, 0, math.radians(rotz)); o.location = loc
    bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    return o


def mud_walls(W, D, H, T=0.32, z0=0.0, door=(0.95, 1.95), windows=((-1, 1.25),), back_door=False, seed=0):
    """Hollow rectangular room, rounded corners, door in +X wall, small windows. Returns walls object."""
    o = cube(-W / 2, -D / 2, z0, W / 2, D / 2, z0 + H, None, "walls")
    inner = cube(-W / 2 + T, -D / 2 + T, z0 - 0.1, W / 2 - T, D / 2 - T, z0 + H + 0.1)
    boolean_cut(o, inner)
    dw, dh = door
    boolean_cut(o, cube(W / 2 - T - 0.2, -dw / 2, z0 - 0.05, W / 2 + 0.2, dw / 2, z0 + dh))
    if back_door:
        boolean_cut(o, cube(-W / 2 - 0.2, -dw / 2, z0 - 0.05, -W / 2 + T + 0.2, dw / 2, z0 + dh))
    for side, yc in windows:   # side: -1/+1 = -Y/+Y wall, 2 = front wall
        if side == 2:
            boolean_cut(o, cube(W / 2 - T - 0.2, yc - 0.25, z0 + 1.35, W / 2 + 0.2, yc + 0.25, z0 + 1.85))
        else:
            y = side * D / 2
            boolean_cut(o, cube(yc - 0.25, y - 0.5, z0 + 1.35, yc + 0.25, y + 0.5, z0 + 1.85))
    bev = bevel(o, 0.09, 3, 50); apply_mods(o)
    bisect_z(o, [z0 + BASE_H])
    subdivide(o, 1)
    wobble(o, 0.025, 1.2, seed)
    world_uv(o, 0.5)
    assign_by(o, [M["plaster"], M["laterite"]], lambda c, n: 1 if c.z < z0 + BASE_H else 0)
    shade_smooth(o, 35)
    return o


def plinth(W, D, h=0.45, steps_front=True, step_w=1.6, seed=0):
    o = cube(-W / 2, -D / 2, 0, W / 2, D / 2, h, M["plinth"], "plinth")
    parts = [o]
    if steps_front:
        n = 2; sd = 0.32
        for i in range(n):
            sh = h * (n - i) / (n + 1)
            parts.append(cube(W / 2 + sd * i, -step_w / 2, 0, W / 2 + sd * (i + 1), step_w / 2, sh, M["plinth"]))
    o = join(parts, "plinth")
    bevel(o, 0.07, 3, 50); apply_mods(o)
    subdivide(o, 1); wobble(o, 0.02, 1.5, seed + 3)
    world_uv(o, 0.5); shade_smooth(o, 35)
    return o


def thatch_slab(p_eave_a, p_eave_b, p_ridge_a, p_ridge_b, thick=0.28, rows=10, cols=14, seed=0, fringe=0.12):
    """Thick thatch plane from eave line to ridge line, ragged hanging eave edge, UV: u along ridge, v down-slope."""
    rng = np.random.default_rng(seed)
    E0, E1, R0, R1 = map(Vector, (p_eave_a, p_eave_b, p_ridge_a, p_ridge_b))
    nrm = (E1 - E0).cross(R0 - E0).normalized()
    if nrm.z < 0:
        nrm = -nrm
    bm = bmesh.new(); top = []; bot = []
    for r in range(rows + 1):
        t = r / rows
        rt, rb = [], []
        for c in range(cols + 1):
            s = c / cols
            p = (E0.lerp(E1, s)).lerp(R0.lerp(R1, s), t)
            bulge = 0.06 * math.sin(math.pi * t) + rng.normal(0, 0.015)
            if r == 0:
                p = p - Vector((0, 0, rng.uniform(0, fringe)))     # ragged eave
            rt.append(bm.verts.new(p + nrm * (thick + bulge)))
            rb.append(bm.verts.new(p))
        top.append(rt); bot.append(rb)
    for r in range(rows):
        for c in range(cols):
            bm.faces.new((top[r][c], top[r][c + 1], top[r + 1][c + 1], top[r + 1][c]))
            bm.faces.new((bot[r][c], bot[r + 1][c], bot[r + 1][c + 1], bot[r][c + 1]))
    for c in range(cols):   # eave edge and ridge edge
        bm.faces.new((bot[0][c], bot[0][c + 1], top[0][c + 1], top[0][c]))
        bm.faces.new((top[rows][c], top[rows][c + 1], bot[rows][c + 1], bot[rows][c]))
    for r in range(rows):   # verges
        bm.faces.new((top[r][0], top[r + 1][0], bot[r + 1][0], bot[r][0]))
        bm.faces.new((bot[r][cols], bot[r + 1][cols], top[r + 1][cols], top[r][cols]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    o = new_obj_from_bm("thatch", bm, M["thatch"])
    me = o.data; me.uv_layers.new(name="UVMap"); uv = me.uv_layers.active.data
    L = (E1 - E0).length; S = ((R0 + R1) / 2 - (E0 + E1) / 2).length; ax = (E1 - E0).normalized()
    for p in me.polygons:
        for li in p.loop_indices:
            co = me.vertices[me.loops[li].vertex_index].co
            u = (co - E0).dot(ax); v = (co - E0).dot(((R0 + R1) / 2 - (E0 + E1) / 2).normalized())
            uv[li].uv = (u / 2.0, v / 2.0)
    sd = ((R0 + R1) / 2 - (E0 + E1) / 2).normalized()
    for p in me.polygons:   # verge and eave edges: show strand ends instead of streaks
        n = Vector(p.normal)
        if abs(n.dot(ax)) > 0.6 or abs(n.dot(sd)) > 0.6:
            for li in p.loop_indices:
                co = me.vertices[me.loops[li].vertex_index].co
                a = (co - E0).dot(sd) if abs(n.dot(ax)) > 0.6 else (co - E0).dot(ax)
                uv[li].uv = (a / 2.0, (co - E0).dot(nrm) * 1.5 + 0.37)
    shade_smooth(o, 60)
    return o


def gable_roof(W, D, z_eave, pitch=50, over=0.55, ridge_axis='Y', seed=0, ridge_poles=True):
    """Two thatch slabs, ridge along Y (parallel to the +X front), gable ends filled with plaster, crossed ridge poles."""
    hw = W / 2 + over; hd = D / 2 + over * 0.6
    rise = (W / 2 + over) * math.tan(math.radians(pitch))
    zw = z_eave; z_eave += 0.12
    zr = z_eave - over * math.tan(math.radians(pitch)) + rise
    ze = z_eave - over * math.tan(math.radians(pitch))
    parts = [thatch_slab((hw, -hd, ze), (hw, hd, ze), (0, -hd, zr), (0, hd, zr), seed=seed),
             thatch_slab((-hw, hd, ze), (-hw, -hd, ze), (0, hd, zr), (0, -hd, zr), seed=seed + 1)]
    # ridge cap roll
    parts.append(pole((0, -hd - 0.05, zr + 0.3), (0, hd + 0.05, zr + 0.3), 0.2, M["thatch"], segs=10, taper=1.0, seed=seed))
    # gable triangles (plaster) above wall height
    bm = bmesh.new()
    for y in (-D / 2, D / 2):
        a = bm.verts.new((W / 2, y, zw)); b = bm.verts.new((-W / 2, y, zw)); c = bm.verts.new((0, y, zr - 0.05))
        a2 = bm.verts.new((W / 2, y + (0.3 if y < 0 else -0.3), zw)); b2 = bm.verts.new((-W / 2, y + (0.3 if y < 0 else -0.3), zw)); c2 = bm.verts.new((0, y + (0.3 if y < 0 else -0.3), zr - 0.05))
        bm.faces.new((a, b, c)); bm.faces.new((a2, c2, b2)); bm.faces.new((a, a2, b2, b)); bm.faces.new((b, b2, c2, c)); bm.faces.new((c, c2, a2, a))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    g = new_obj_from_bm("gable", bm, M["plaster"]); world_uv(g, 0.5); parts.append(g)
    if ridge_poles:
        # crossed bamboo poles at each gable end + poles lying on the slopes (as on the reference house)
        for y in (-hd + 0.15, hd - 0.15):
            for s in (1, -1):
                parts.append(pole((s * (hw * 0.55), y, zr - rise * 0.55 + 0.25), (-s * 0.55, y, zr + 0.75), 0.05, M["pole"], seed=seed + 7))
        for k, y in enumerate(np.linspace(-hd + 0.6, hd - 0.6, 4)):
            for s in (1, -1):
                parts.append(pole((s * hw * 0.92, y, ze + 0.32), (s * 0.15, y, zr + 0.25), 0.04, M["pole"], seed=seed + 11 + k))
    # rafters visible under the eaves
    for y in np.linspace(-hd + 0.2, hd - 0.2, 7):
        for s in (1, -1):
            parts.append(pole((s * (hw - 0.05), y, ze + 0.05), (s * 0.1, y, zr - 0.15), 0.035, M["pole"], seed=int(y * 10)))
    return parts


def house(name, W=4.6, D=4.0, H=3.0, reliefs=("sankofa", "dwennimmen"), seed=0, windows=((-1, 0.0), (1, 0.6))):
    ph = 0.45
    parts = [plinth(W + 0.9, D + 0.9, ph, seed=seed)]
    parts.append(mud_walls(W, D, H, z0=ph, windows=windows, seed=seed))
    # door: dark interior plane, carved timber frame, threshold
    parts.append(cube(W / 2 - 0.34, -0.48, ph, W / 2 - 0.30, 0.48, ph + 1.95, M["dark"]))
    for yy in (-0.53, 0.53):
        parts.append(cube(W / 2 - 0.05, yy - 0.07, ph, W / 2 + 0.06, yy + 0.07, ph + 2.05, M["wood"]))
    parts.append(cube(W / 2 - 0.05, -0.68, ph + 1.95, W / 2 + 0.07, 0.68, ph + 2.15, M["wood"]))
    # window bars
    for side, yc in windows:
        if side in (-1, 1):
            y = side * D / 2
            for k in (-0.12, 0.0, 0.12):
                parts.append(pole((yc + k, y, ph + 1.33), (yc + k, y, ph + 1.87), 0.018, M["wood"], segs=6, taper=1, seed=3))
    # Adinkra reliefs either side of the door, on the plaster band
    for sym, yy in zip(reliefs, (-1.35, 1.35)):
        r = relief(sym, 0.75); at(r, (W / 2 + 0.005, yy, ph + BASE_H + 0.65)); parts.append(r)
    # raised moulding line between plaster and laterite
    for y0, y1 in ((-D / 2 - 0.02, -0.62), (0.62, D / 2 + 0.02)):
        parts.append(at(pole((0, y0, 0), (0, y1, 0), 0.035, M["laterite"], segs=6, taper=1), (W / 2 + 0.01, 0, ph + BASE_H)))
    parts += gable_roof(W, D, ph + H, seed=seed)
    o = join(parts, name)
    return finish(o, name, "Village")


def compound_wall(name, L=4.0, H=1.9, T=0.4, broken=False, seed=0):
    o = cube(-T / 2, -L / 2, 0, T / 2, L / 2, H, None, "cw")
    if broken:
        boolean_cut(o, cube(-1, L * 0.1, H * 0.55, 1, L / 2 + 0.1, H + 0.1))
    bevel(o, 0.1, 3, 50); apply_mods(o)
    bisect_z(o, [0.7]); subdivide(o, 2)
    wobble(o, 0.035, 1.0, seed)
    # rounded, eroded cap
    for v in o.data.vertices:
        if v.co.z > H - 0.15:
            v.co.z -= 0.08 * (abs(v.co.x) / (T / 2)) ** 2
    world_uv(o, 0.5)
    assign_by(o, [M["plaster"], M["laterite"]], lambda c, n: 1 if c.z < 0.7 else 0)
    shade_smooth(o, 35)
    return finish(o, name, "Village")


def veranda_house(name, W=5.0, D=4.4, seed=5):
    """Open-fronted house: back room + raised platform with carved posts and Adinkra panels, hip-ish thatch."""
    ph = 0.6
    parts = [plinth(W + 1.0, D + 0.6, ph, step_w=1.4, seed=seed)]
    room_w = W * 0.5
    walls = mud_walls(room_w, D, 2.6, z0=ph, windows=(), door=(0.9, 1.9), seed=seed)
    at(walls, (-W / 2 + room_w / 2, 0, 0)); parts.append(walls)
    for y in (-D / 2 + 0.2, -D / 6, D / 6, D / 2 - 0.2):
        p = pole((W / 2 - 0.1, y, ph), (W / 2 - 0.1, y, ph + 2.6), 0.13, M["wood"], segs=10, taper=0.95, seed=int(y * 9))
        parts.append(p)
        for k in range(4):   # carved rings on posts
            parts.append(pole((W / 2 - 0.1, y, ph + 0.4 + k * 0.55), (W / 2 - 0.1, y, ph + 0.48 + k * 0.55), 0.155, M["wood"], segs=10, taper=1))
    # low relief panels at the platform front (as in the painting)
    for yy, sym in ((-D / 2 + 0.75, "sankofa"), (D / 2 - 0.75, "nkyinkyim")):
        pnl = cube(-0.12, -0.6, 0, 0.12, 0.6, 1.0, M["plaster"]); bevel(pnl, 0.05, 2); apply_mods(pnl); world_uv(pnl, 0.5)
        at(pnl, (W / 2 + 0.25, yy, ph)); parts.append(pnl)
        r = relief(sym, 0.75); at(r, (W / 2 + 0.375, yy, ph + 0.5)); parts.append(r)
    # hanging funeral cloths along the back wall
    for k, y in enumerate(np.linspace(-D / 2 + 0.6, D / 2 - 0.6, 4)):
        c = cube(-0.01, -0.35, 0, 0.01, 0.35, 1.7, M["funeral"] if k % 2 == 0 else M["kente"])
        bpy.ops.object.select_all(action='DESELECT'); c.select_set(True); bpy.context.view_layer.objects.active = c
        bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.uv.reset(); bpy.ops.object.mode_set(mode='OBJECT')
        at(c, (-W / 2 + room_w + 0.03, y, ph + 0.75)); parts.append(c)
    parts += gable_roof(W, D, ph + 2.6, pitch=48, over=0.9, seed=seed, ridge_poles=False)
    o = join(parts, name)
    return finish(o, name, "Village")


def funeral_canopy(name, size=6.0):
    parts = []
    for x in (-size / 2, size / 2):
        for y in (-size / 2, size / 2):
            parts.append(pole((x, y, 0), (x, y, 2.8), 0.07, M["pole"], seed=int(x + y)))
    for x in (-size / 2, size / 2):
        parts.append(pole((x, -size / 2, 2.75), (x, size / 2, 2.75), 0.05, M["pole"]))
    # sagging cloth roof
    bm = bmesh.new(); n = 12; vs = []
    for i in range(n + 1):
        row = []
        for j in range(n + 1):
            x = -size / 2 + size * i / n; y = -size / 2 + size * j / n
            sag = 0.35 * math.sin(math.pi * i / n) * math.sin(math.pi * j / n)
            row.append(bm.verts.new((x, y, 2.85 - sag)))
        vs.append(row)
    for i in range(n):
        for j in range(n):
            bm.faces.new((vs[i][j], vs[i + 1][j], vs[i + 1][j + 1], vs[i][j + 1]))
    c = new_obj_from_bm("cloth", bm, M["funeral"]); world_uv(c, 0.35)
    sol = c.modifiers.new("s", 'SOLIDIFY'); sol.thickness = 0.02; apply_mods(c); shade_smooth(c, 60)
    parts.append(c)
    # hanging valance strips
    for y in np.linspace(-size / 2, size / 2, 9)[:-1]:
        v = cube(size / 2 - 0.01, y + 0.02, 2.3, size / 2 + 0.01, y + size / 8 - 0.02, 2.8, M["funeral"]); world_uv(v, 0.35); parts.append(v)
    return finish(join(parts, name), name, "Village")


def awning(name, L=4.0, Dp=2.6):
    parts = []
    for x, h in ((0, 2.4), (Dp, 2.0)):
        for y in (-L / 2, L / 2):
            parts.append(pole((x, y, 0), (x, y, h + 0.15), 0.05, M["pole"], seed=int(x * 3 + y)))
    bm = bmesh.new(); n = 10; vs = []
    for i in range(n + 1):
        row = []
        for j in range(4):
            t = i / n; x = Dp * (j / 3); z = 2.4 - 0.4 * (j / 3) - 0.18 * math.sin(math.pi * t) * math.sin(math.pi * j / 3)
            row.append(bm.verts.new((x, -L / 2 + L * t, z)))
        vs.append(row)
    for i in range(n):
        for j in range(3):
            bm.faces.new((vs[i][j], vs[i + 1][j], vs[i + 1][j + 1], vs[i][j + 1]))
    c = new_obj_from_bm("aw", bm, M["kente"]); world_uv(c, 0.5)
    s = c.modifiers.new("s", 'SOLIDIFY'); s.thickness = 0.015; apply_mods(c); shade_smooth(c, 60)
    parts.append(c)
    return finish(join(parts, name), name, "Village")


def drum_stand(name):
    parts = []
    for s in (-1, 1):
        parts.append(pole((0.35, s * 0.3, 0), (-0.35, s * 0.3, 1.0), 0.03, M["wood"], seed=s))
        parts.append(pole((-0.35, s * 0.3, 0), (0.35, s * 0.3, 1.0), 0.03, M["wood"], seed=s + 5))
    for z in (0.35, 0.7):
        parts.append(pole((0, -0.4, z), (0, 0.4, z), 0.025, M["wood"]))
    return finish(join(parts, name), name, "Village")


def ground_tile(name, S=8.0):
    """Beaten red-earth patch with a soft raised rim, to break up the landscape around compounds."""
    bm = bmesh.new(); n = 24; vs = []
    for i in range(n + 1):
        row = []
        for j in range(n + 1):
            x = -S / 2 + S * i / n; y = -S / 2 + S * j / n
            r = max(abs(x), abs(y)) / (S / 2)
            z = 0.03 * noise.noise(Vector((x * 0.7, y * 0.7, 3.1))) - 0.04 * max(0, r - 0.85) / 0.15
            row.append(bm.verts.new((x, y, z)))
        vs.append(row)
    for i in range(n):
        for j in range(n):
            bm.faces.new((vs[i][j], vs[i + 1][j], vs[i + 1][j + 1], vs[i][j + 1]))
    o = new_obj_from_bm(name, bm, M["ground"]); world_uv(o, 0.33); shade_smooth(o, 80)
    return finish(o, name, "Village")


from mathutils import noise
H1 = house("SM_VIL_House_A", seed=1, reliefs=("sankofa", "dwennimmen"))
H2 = house("SM_VIL_House_B", W=4.0, D=3.6, seed=2, reliefs=("fihankra", "akoma"), windows=((-1, -0.4),))
H3 = house("SM_VIL_House_C", W=5.2, D=4.2, seed=3, reliefs=("adinkrahene", "nkyinkyim"), windows=((-1, 0.5), (1, -0.5)))
V1 = veranda_house("SM_VIL_VerandaHouse_A")
W1 = compound_wall("SM_VIL_Compound_Wall_A", seed=4)
W2 = compound_wall("SM_VIL_Compound_Wall_Broken", seed=5, broken=True)
W3 = compound_wall("SM_VIL_Compound_Wall_2m", L=2.0, seed=6)
C1 = funeral_canopy("SM_VIL_FuneralCanopy_6m")
A1 = awning("SM_VIL_ClothAwning_4m")
DS = drum_stand("SM_VIL_Funeral_DrumStand")
GT = ground_tile("SM_VIL_GroundPatch_8m")

if "noexport" not in ARGS and "preview" not in ARGS:
    print("EXPORTED", len(export_all()))

# ---------- preview: the funeral-ground street at dusk ----------
if "norender" in ARGS:
    print("DONE"); bpy.ops.wm.quit_blender()
for o, _ in envlib.ASSETS:
    o.hide_render = True
def place(src, loc, rotz=0):
    c = src.copy(); c.data = src.data; link(c); c.hide_render = False
    c.location = loc; c.rotation_euler = (0, 0, math.radians(rotz)); return c
place(H1, (0, -7, 0), 90); place(H2, (8, -8, 0), 75); place(V1, (-8, -6.5, 0), 100)
place(H3, (1, 8, 0), -90); place(H2, (9, 8.5, 0), -100)
place(W1, (-4.5, -9.5, 0), 90); place(W2, (4.5, -10.5, 0), 80); place(W1, (-5, 9.5, 0), 90)
place(C1, (5, 0.5, 0), 0); place(A1, (-4, 3.5, 0), -90); place(DS, (3.5, -2.5, 0), 30)
preview_scene(sun_rot=(74, 0, -70), sun_col=(1.0, 0.62, 0.38), sun_e=3.5, sky_e=1.0, ground_mat=M["ground"], hdri="belfast_sunset_puresky", hdri_rot=-70)
R = os.path.join(ROOT, "renders")
camera_shot(os.path.join(R, "env_village_street.jpg"), (-15, 3.5, 2.4), (4, -2.0, 2.0), lens=26)
camera_shot(os.path.join(R, "env_village_houseA.jpg"), (-3.5, 1.5, 1.8), (0.5, -7, 2.4), lens=24)
print("DONE")
