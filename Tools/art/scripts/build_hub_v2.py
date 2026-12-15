# Hub stub kit v2: the great silk-cotton tree (Ceiba pentandra) base with plank buttress roots, root ledges,
# spiral sky stair, brass-caster's forge, web altar under a golden Ananse Ntontan web, silk anchor post, carved plinth.
# Usage: Blender -b -P build_hub_v2.py [-- preview|norender]
import bpy, bmesh, math, os, sys, types
import numpy as np
from mathutils import Vector, Matrix, noise
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from alib import *
from alib import tube_along
from envlib import *
import envlib
import adinkra

clear_scene()
ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
R = types.ModuleType("roofkit")
exec(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "roofkit.py")).read(), R.__dict__)
M = {
    "bark": pbr("M_HUB_CeibaBark", "bark_platanus", tint=(1.0, 1.02, 1.05)),
    "thatch": pbr("M_HUB_Thatch", "thatch_roof_angled", tint=(1.15, 1.0, 0.72)),
    "pole": pbr("M_HUB_PoleBark", "bark_brown_02", tint=(0.85, 0.75, 0.62)),
    "plank": pbr("M_HUB_StairPlanks", "weathered_brown_planks", tint=(0.9, 0.8, 0.68)),
    "plaster": pbr("M_HUB_Plaster", "clay_plaster", tint=(1.0, 0.9, 0.78)),
    "laterite": pbr("M_HUB_Laterite", "red_plaster_weathered", tint=(0.95, 0.6, 0.5)),
    "clay": pbr("M_HUB_FurnaceClay", "red_mud_stones", tint=(0.9, 0.75, 0.65)),
    "stone": pbr("M_HUB_AnvilStone", "rock_surface", tint=(0.8, 0.78, 0.75)),
    "redwood": pbr("M_HUB_AltarWood", "bark_willow_02", tint=(0.85, 0.42, 0.30)),
    "brass": mat_flat("M_HUB_Brass", (0.80, 0.60, 0.25), 0.35, metal=1.0),
    "leather": mat_flat("M_HUB_Leather", (0.35, 0.22, 0.13), 0.7),
    "gold": mat_flat("M_HUB_SilkGold", (1.0, 0.80, 0.35), 0.3, emit=(1.0, 0.75, 0.3), emit_strength=3.0),
    "ember": mat_flat("M_HUB_Ember", (1.0, 0.45, 0.1), 0.6, emit=(1.0, 0.4, 0.08), emit_strength=8.0),
    "dark": mat_flat("M_HUB_Shadow", (0.04, 0.03, 0.025), 1.0),
}

TRUNK_R = 4.2          # trunk radius above the buttresses (m)
_rng = np.random.default_rng(11)
BUTT = [(a + _rng.uniform(-0.12, 0.12), _rng.uniform(8, 15), _rng.uniform(6, 12), _rng.uniform(-0.35, 0.35))
        for a in np.linspace(0, 2 * math.pi, 12)[:-1]]


def trunk_radius(theta, z):
    """Trunk surface radius: tapering cylinder + plank buttresses that snake outward and flare at the base."""
    r = TRUNK_R * (1 + 0.05 * noise.noise(Vector((math.cos(theta) * 2, math.sin(theta) * 2, z * 0.15))))
    r *= (1 - 0.08 * min(1, z / 40)) * (1 + 0.35 * max(0, 1 - z / 8) ** 2)
    for a, L, H, curl in BUTT:
        if z < H:
            t = 1 - z / H
            reach = L * t ** 1.5
            a_ = a + curl * t ** 2                     # fins curl sideways as they run out
            d = math.atan2(math.sin(theta - a_), math.cos(theta - a_))
            w = 0.07 + 0.12 * (1 - t)
            r += reach * math.exp(-(d / w) ** 2) + 1.2 * t * math.exp(-(d / 0.3) ** 2)
    return r


def surface_roots():
    """Roots that continue beyond each buttress tip and wander across the ground."""
    parts = []
    for k, (a, L, H, curl) in enumerate(BUTT):
        a_ = a + curl; r0 = trunk_radius(a_, 0.2) - 0.5
        pts = []; rad = []
        for i, t in enumerate(np.linspace(0, 1, 12)):
            rr = r0 + t * (6 + L * 0.6); aa = a_ + 0.25 * math.sin(t * 3 + k) * t
            pts.append((rr * math.cos(aa), rr * math.sin(aa), 0.25 * (1 - t) - 0.05)); rad.append(float(0.55 * (1 - 0.8 * t) + 0.08))
        rt = tube_along("root", pts, rad, 10, M["bark"]); world_uv(rt, 0.3); parts.append(rt)
    return parts


def ceiba(name, height=36.0):
    na, nz = 288, 52
    zs = [height * (k / (nz - 1)) ** 1.5 for k in range(nz)]
    bm = bmesh.new(); rings = []
    for z in zs:
        ring = []
        for i in range(na):
            th = 2 * math.pi * i / na; r = trunk_radius(th, z)
            p = Vector((r * math.cos(th), r * math.sin(th), z - 0.5 * (z < 0.01)))
            p += noise.noise_vector(p * 0.35) * 0.15
            ring.append(bm.verts.new(p))
        rings.append(ring)
    for k in range(nz - 1):
        for i in range(na):
            j = (i + 1) % na
            bm.faces.new((rings[k][i], rings[k][j], rings[k + 1][j], rings[k + 1][i]))
    bm.faces.new(rings[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    o = new_obj_from_bm(name, bm, M["bark"])
    world_uv(o, 0.3)
    shade_smooth(o, 70)
    # thorns (Ceiba has conical prickles on young bark): small cones scattered on the upper trunk
    rng = np.random.default_rng(4); parts = [o]
    for k in range(140):
        th = rng.uniform(0, 2 * math.pi); z = rng.uniform(10, height - 2); r = trunk_radius(th, z)
        n = Vector((math.cos(th), math.sin(th), 0))
        base = n * (r - 0.05) + Vector((0, 0, z))
        c = lathe("thorn", [(0.09, 0), (0.0, 0.22)], 6, M["bark"])
        c.rotation_euler = n.to_track_quat('Z', 'Y').to_euler(); c.location = base; world_uv(c, 0.3); parts.append(c)
    parts += surface_roots()
    # three great limbs at the top to suggest the crown (the full canopy is a later pass)
    for k, a in enumerate((0.3, 2.4, 4.4)):
        d = Vector((math.cos(a), math.sin(a), 0))
        pts = [Vector((0, 0, height - 3)) + d * (s * 14) + Vector((0, 0, 7 * math.sin(s * 1.6))) for s in np.linspace(0, 1, 8)]
        lb = tube_along("limb", pts, [float(2.2 * (1 - 0.7 * s)) for s in np.linspace(0, 1, 8)], 14, M["bark"]); world_uv(lb, 0.3); parts.append(lb)
    o = join(parts, name)
    return finish(o, name, "Hub", pivot="none")


def root_ledge(name, L=6.0, seed=0):
    """Gnarled walkable root shelf, flat-ish on top (SM_HUB_RootLedge_A)."""
    pts = [(x, 0.25 * math.sin(x * 0.9 + seed), 0.5 + 0.15 * math.sin(x * 0.6)) for x in np.linspace(0, L, 14)]
    rad = [float(0.75 * (1 - 0.4 * (x / L)) + 0.1 * math.sin(x * 2.1)) for x in np.linspace(0, L, 14)]
    o = tube_along(name, pts, rad, 16, M["bark"])
    for v in o.data.vertices:   # flatten the top for footing, sink the bottom
        if v.co.z > 0.85:
            v.co.z = 0.85 + (v.co.z - 0.85) * 0.25
        v.co += noise.noise_vector(v.co * 0.9 + Vector((seed, 0, 0))) * 0.08
    me = o.data; me.uv_layers.new(name="UVMap"); uv = me.uv_layers.active.data
    for p in me.polygons:
        for li in p.loop_indices:
            vi = me.loops[li].vertex_index; co = me.vertices[vi].co
            uv[li].uv = ((vi % 16) / 16 * 1.5, co.x / 3)
    shade_smooth(o, 60)
    return finish(o, name, "Hub", pivot="none")


def sky_stair(name, r0=TRUNK_R + 1.4, z0=11.5, z1=30.0, turns=1.1, a0=0.0):
    """Carved timber stair wrapping the trunk: treads on cantilevered brackets, posts and a rail."""
    parts = []; n = int((z1 - z0) / 0.2)
    for k in range(n):
        t = k / (n - 1); a = a0 + turns * 2 * math.pi * t; z = z0 + (z1 - z0) * t
        c = Vector((math.cos(a), math.sin(a), 0)); tg = Vector((-math.sin(a), math.cos(a), 0))
        rr = max(r0, trunk_radius(a, z) + 1.25)
        tread = cube(-0.18, -0.65, -0.06, 0.18, 0.65, 0.0, M["plank"])
        tread.rotation_euler = (0, 0, a); tread.location = c * rr + Vector((0, 0, z)); parts.append(tread)
        if k % 3 == 0:   # bracket from trunk + outer post
            parts.append(pole(c * (rr - 0.8) + Vector((0, 0, z - 0.9)), c * (rr + 0.55) + Vector((0, 0, z - 0.05)), 0.05, M["pole"], seed=k))
            parts.append(pole(c * (rr + 0.6) + Vector((0, 0, z)), c * (rr + 0.6) + Vector((0, 0, z + 1.0)), 0.04, M["pole"], seed=k + 1))
    rail = [Vector((math.cos(a0 + turns * 2 * math.pi * t), math.sin(a0 + turns * 2 * math.pi * t), 0)) * (max(r0, trunk_radius(a0 + turns * 2 * math.pi * t, z0 + (z1 - z0) * t) + 1.25) + 0.6)
            + Vector((0, 0, z0 + (z1 - z0) * t + 1.0)) for t in np.linspace(0, 1, 120)]
    parts.append(tube_along("rail", rail, [0.035] * len(rail), 6, M["pole"]))
    for b in parts:
        if not b.data.uv_layers:
            world_uv(b, 0.5)
    o = join(parts, name)
    return finish(o, name, "Hub", pivot="none")


def straight_stair(name, rise=11.5, run=0.3, step=0.2, w=1.3):
    """Long carved timber flight on posts with railings, climbing to the spiral's first landing."""
    parts = []; n = int(rise / step)
    for k in range(n):
        x = k * run; z = (k + 1) * step
        parts.append(cube(x, -w / 2, z - 0.06, x + run + 0.04, w / 2, z, M["plank"]))
    L = n * run
    for s_ in (-1, 1):
        parts.append(pole((0, s_ * w / 2, 0), (L, s_ * w / 2, rise), 0.08, M["pole"], seed=s_ + 3))         # stringers
        parts.append(pole((0, s_ * (w / 2 + 0.05), 1.0), (L, s_ * (w / 2 + 0.05), rise + 1.0), 0.04, M["pole"]))  # rails
        for k in range(0, n, 6):
            x = k * run; z = k * step
            parts.append(pole((x, s_ * (w / 2 + 0.05), -0.3 if z > 1 else 0), (x, s_ * (w / 2 + 0.05), z + 1.0), 0.06, M["pole"], seed=k))
            if z > 1.5:
                parts.append(pole((x, s_ * w / 2, 0), (x, s_ * w / 2, z), 0.08, M["pole"], seed=k + 1))
    for b in parts:
        if not b.data.uv_layers:
            world_uv(b, 0.5)
    return finish(join(parts, name), name, "Hub", pivot="none")


def forge(name):
    parts = []
    W, D = 5.0, 4.0
    for x in (-W / 2, W / 2):
        for y in (-D / 2, D / 2):
            parts.append(pole((x, y, 0), (x, y, 2.7), 0.1, M["pole"], seed=int(x + y * 3)))
    parts += R.gable(W, D, 2.7, 45, 0.6, 9, M["thatch"], M["pole"], ridge_poles=True, gable_mat=M["pole"])
    pl = cube(-W / 2 - 0.3, -D / 2 - 0.3, 0, W / 2 + 0.3, D / 2 + 0.3, 0.25, M["laterite"]); bevel(pl, 0.06, 2); apply_mods(pl); world_uv(pl, 0.5); parts.append(pl)
    # clay furnace: squat dome with a stoke mouth and glowing coals
    fu = lathe("furnace", [(0.0, 0.25), (0.75, 0.25), (0.8, 0.7), (0.6, 1.3), (0.28, 1.55), (0.22, 1.75), (0.0, 1.75)], 20, M["clay"], wobble=0.05, seed=2)
    boolean_cut(fu, cube(0.3, -0.25, 0.3, 1.0, 0.25, 0.75))
    world_uv(fu, 0.6); fu.location = (-1.3, -0.6, 0); parts.append(fu)
    em = lathe("coals", [(0.0, 0.3), (0.45, 0.3), (0.3, 0.45), (0.0, 0.48)], 12, M["ember"]); em.location = (-1.3, -0.6, 0); parts.append(em)
    for s in (-1, 1):   # pair of leather pot bellows with wooden nozzles
        b = lathe("bellow", [(0.0, 0.25), (0.35, 0.27), (0.38, 0.4), (0.3, 0.5), (0.0, 0.52)], 14, M["leather"], wobble=0.06, seed=s + 5)
        b.location = (-0.1, -0.6 + s * 0.45, 0); parts.append(b)
        parts.append(pole((-0.1, -0.6 + s * 0.45, 0.35), (-0.8, -0.6 + s * 0.15, 0.45), 0.04, M["clay"], seed=7))
    an = stone_block = cube(0.9, 0.5, 0.25, 1.6, 1.1, 0.85, M["stone"]); bevel(an, 0.08, 2); apply_mods(an); subdivide(an, 1); wobble(an, 0.05, 1.5, 3); world_uv(an, 0.5); parts.append(an)
    anv = cube(1.05, 0.65, 0.85, 1.45, 0.95, 0.98, M["brass"]); parts.append(anv)
    # rack of brass gold-weights (abrammoo)
    for x in (2.0, 2.3):
        for y in (-1.6, 0.0):
            parts.append(pole((x, y, 0.25), (x, y, 1.6), 0.03, M["pole"]))
    for z in (0.7, 1.1, 1.5):
        parts.append(cube(1.95, -1.65, z, 2.35, 0.05, z + 0.04, M["plank"]))
        for k in range(8):
            g = lathe("gw", [(0.0, 0), (0.05, 0.0), (0.05, 0.04), (0.03, 0.08), (0.0, 0.1)], 6, M["brass"]); g.location = (2.15, -1.5 + k * 0.2, z + 0.04); parts.append(g)
    for b in parts:
        if not b.data.uv_layers:
            world_uv(b, 0.5)
    return finish(join(parts, name), name, "Hub")


def golden_web(c, R_, rings=9, spokes=16, plane='YZ'):
    """Ananse Ntontan web: radial spokes + spiral capture thread, as thin glowing tubes."""
    parts = []
    def P(r, a):
        y, z = r * math.cos(a), r * math.sin(a)
        return Vector((0, y, z)) + Vector(c)
    for s in range(spokes):
        a = 2 * math.pi * s / spokes
        parts.append(tube_along("spoke", [P(0.05, a), P(R_ * (0.92 + 0.08 * math.sin(s * 1.7)), a)], [0.012, 0.012], 4, M["gold"]))
    pts = [P(R_ * 0.1 + R_ * 0.85 * t, t * rings * 2 * math.pi) for t in np.linspace(0, 1, rings * 40)]
    parts.append(tube_along("spiral", pts, [0.01] * len(pts), 4, M["gold"]))
    return parts


def web_altar(name):
    parts = []
    base = cube(-0.6, -0.9, 0, 0.6, 0.9, 0.35, M["laterite"]); bevel(base, 0.05, 2); apply_mods(base); world_uv(base, 0.5); parts.append(base)
    box = cube(-0.45, -0.7, 0.35, 0.45, 0.7, 1.25, M["redwood"]); bevel(box, 0.04, 2); apply_mods(box); world_uv(box, 0.5); parts.append(box)
    top = cube(-0.55, -0.8, 1.25, 0.55, 0.8, 1.35, M["redwood"]); bevel(top, 0.03, 2); apply_mods(top); world_uv(top, 0.5); parts.append(top)
    back = cube(-0.45, -0.45, 1.35, -0.25, 0.45, 2.6, M["redwood"]); bevel(back, 0.06, 2); apply_mods(back); world_uv(back, 0.5); parts.append(back)
    for sym, loc, size in (("ananse_ntontan", (0.45, 0, 0.8), 0.7), ("sankofa", (-0.25, 0, 2.05), 0.6)):
        r = R.relief(adinkra, sym, size, M["redwood"]); r.location = loc; parts.append(r)
    # timber frame holding the great web behind the altar
    for y in (-2.2, 2.2):
        parts.append(pole((-1.0, y, 0), (-1.0, y, 4.6), 0.12, M["pole"], seed=int(y)))
    parts.append(pole((-1.0, -2.6, 4.4), (-1.0, 2.6, 4.4), 0.11, M["pole"]))
    parts += golden_web((-1.0, 0, 2.3), 2.0)
    return finish(join(parts, name), name, "Hub")


def anchor_post_silk(name):
    parts = [pole((0, -1.2, 0), (0, -1.2, 3.0), 0.12, M["pole"]), pole((0, 1.2, 0), (0, 1.2, 3.0), 0.12, M["pole"]),
             pole((0, -1.5, 2.85), (0, 1.5, 2.85), 0.1, M["pole"])]
    parts += golden_web((0, 0, 1.55), 1.15, rings=7, spokes=12)
    return finish(join(parts, name), name, "Hub")


def hub_plinth(name):
    parts = []
    b = cube(-0.6, -1.0, 0, 0.6, 1.0, 0.9, M["laterite"]); bevel(b, 0.06, 2); apply_mods(b); subdivide(b, 1); wobble(b, 0.02, 1.5, 1); world_uv(b, 0.5); parts.append(b)
    s = cube(-0.25, -0.5, 0.9, 0.25, 0.5, 2.1, M["plaster"]); bevel(s, 0.06, 2); apply_mods(s); world_uv(s, 0.5); parts.append(s)
    r = R.relief(adinkra, "sankofa", 0.7, M["plaster"]); r.location = (0.25, 0, 1.5); parts.append(r)
    for k, y in enumerate(np.linspace(-1.6, -1.05, 1)):
        pass
    for x in np.linspace(-0.55, 0.55, 8):   # woven screen behind
        parts.append(pole((x - 0.9, -1.3, 0), (x - 0.9, -1.3, 1.6), 0.025, M["pole"], seed=int(x * 10)))
    for z in np.linspace(0.2, 1.5, 7):
        parts.append(pole((-1.5, -1.3, z), (-0.3, -1.3, z), 0.02, M["pole"]))
    return finish(join(parts, name), name, "Hub")


TR = ceiba("SM_HUB_SilkCottonTree")
RL = [root_ledge(f"SM_HUB_RootLedge_{c}", L, seed=i) for i, (c, L) in enumerate((("A", 6.0), ("B", 9.0)))]
A0 = math.radians(200)
SS = sky_stair("SM_HUB_SkyStair_Spiral", a0=A0)
SF = straight_stair("SM_HUB_SkyStair_Flight")
FG = forge("SM_HUB_Forge")
WA = web_altar("SM_HUB_WebAltar")
AP = anchor_post_silk("SM_HUB_AnchorPost_Silk")
PL = hub_plinth("SM_HUB_Plinth_01")

if "preview" not in ARGS:
    print("EXPORTED", len(export_all()))
if "norender" in ARGS:
    print("DONE"); bpy.ops.wm.quit_blender()
for o, _ in envlib.ASSETS:
    o.hide_render = True
def place(src, loc, rotz=0, s=1.0):
    c = src.copy(); c.data = src.data; link(c); c.hide_render = False
    c.location = loc; c.rotation_euler = (0, 0, math.radians(rotz)); c.scale = (s, s, s); return c
place(TR, (0, 0, 0)); place(SS, (0, 0, 0))
rr = max(TRUNK_R + 1.4, trunk_radius(A0, 11.5) + 1.25)
E = Vector((math.cos(A0), math.sin(A0), 0)) * rr; tg = Vector((-math.sin(A0), math.cos(A0), 0))
Lf = int(11.5 / 0.2) * 0.3
place(SF, E - tg * Lf, math.degrees(math.atan2(tg.y, tg.x)))
place(FG, (-15, -11, 0), 35)
wa_a = min(np.radians(np.linspace(-50, 10, 121)), key=lambda t: max(trunk_radius(t + d, 0.5) for d in np.radians(np.linspace(-20, 20, 21)))); wa_r = trunk_radius(wa_a, 0.5) + 2.2
place(WA, (wa_r * math.cos(wa_a), wa_r * math.sin(wa_a), 0), math.degrees(wa_a)); place(AP, (16, 6, 0), 90); place(PL, (-9, -14, 0), 120)
place(RL[0], (9, -12, 0), 140); place(RL[1], (-6, 11, 0), 60)
g = pbr("M_HUB_Ground", "red_laterite_soil_stones")
preview_scene(sun_rot=(52, 0, -30), sun_col=(1.0, 0.85, 0.65), sun_e=3.5, sky_e=1.0, ground_mat=g, hdri="belfast_sunset_puresky", hdri_rot=-30)
Rd = os.path.join(ROOT, "renders")
camera_shot(os.path.join(Rd, "env_hub_tree.jpg"), (36, -26, 6), (0, 0, 13), lens=22)
camera_shot(os.path.join(Rd, "env_hub_court.jpg"), (15, -9, 3.0), (2, 1, 3.5), lens=24)
print("DONE")
