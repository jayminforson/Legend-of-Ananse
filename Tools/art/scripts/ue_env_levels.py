# Unreal 5.7 editor Python: build the art sublevels Lvl_Prologue_Art, Lvl_Act1_Art and Lvl_Hub_Art from the V2 kits.
# Layout follows the grey boxes in Tools/maps/build_prologue.py and build_act1_tano.py (cm, Unreal axes).
# Rules agreed with the gameplay thread: art never blocks the player (NoCollision, or camera/visibility-only on solid
# pieces); no lights or post-process duplicated in levels whose persistent map already has them (the hub has no persistent
# map yet, so its art level carries its own lighting).
# Steps (scripts/ue_env_steps.txt): levels, shots, quit.
import os, math, random, unreal

ROOT = os.path.expanduser("~/Desktop/Legend of Ananse/ArtSource")
STEPS = [s.strip() for s in open(os.path.join(ROOT, "scripts", "ue_env_steps.txt")).read().split() if s.strip()]
K = "/Game/Environment/V2"
MAPS = "/Game/Ananse/Maps"
log = lambda m: unreal.log_warning("ENVL " + str(m))
eal = unreal.EditorAssetLibrary
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
CC = unreal.CollisionChannel


def mesh(name):
    for f in ("Village", "SkyRoad", "Tano", "Hub", "Nature", "Terrain", "Props"):
        p = f"{K}/{f}/{name}"
        if eal.does_asset_exist(p):
            return unreal.load_asset(p)
    log("missing mesh " + name)
    return None


def collide(comp, mode):
    mode = "none"   # gameplay (2026-12-16): any art collision caught traces, the thrown staff and the camera
    if mode == "none":
        comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    elif mode == "block":
        comp.set_collision_profile_name("BlockAll")
    else:   # camera: solid to the camera and traces, never to pawns
        comp.set_collision_profile_name("Custom")
        comp.set_collision_enabled(unreal.CollisionEnabled.QUERY_ONLY)
        comp.set_collision_response_to_all_channels(unreal.CollisionResponseType.ECR_IGNORE)
        comp.set_collision_response_to_channel(CC.ECC_CAMERA, unreal.CollisionResponseType.ECR_BLOCK)
        comp.set_collision_response_to_channel(CC.ECC_VISIBILITY, unreal.CollisionResponseType.ECR_BLOCK)


def put(name, loc, yaw=0.0, scale=1.0, col="none", label=None, folder="Art", cull=0):
    m = mesh(name) if isinstance(name, str) else name
    if not m:
        return None
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*loc), unreal.Rotator(pitch=0, yaw=yaw, roll=0))
    c = a.static_mesh_component
    c.set_static_mesh(m)
    s = scale if isinstance(scale, (tuple, list)) else (scale, scale, scale)
    a.set_actor_scale3d(unreal.Vector(*s))
    collide(c, col)
    c.set_editor_property("mobility", unreal.ComponentMobility.STATIC)
    if cull:
        c.set_editor_property("ld_max_draw_distance", float(cull))
    a.set_actor_label(label or (m.get_name() + "_" + str(int(loc[0])) + "_" + str(int(loc[1]))))
    a.set_folder_path(folder)
    return a


# ---------------- instanced scatter (one actor per mesh type) ----------------
_sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)


def ism_actor(m, label, cull):
    """Actor with a HierarchicalInstancedStaticMeshComponent, or None if the editor won't let Python add it."""
    try:
        a = eas.spawn_actor_from_class(unreal.Actor, unreal.Vector(0, 0, 0))
        a.set_actor_label(label); a.set_folder_path("Art/Scatter")
        handles = _sds.k2_gather_subobject_data_for_instance(a)
        p = unreal.AddNewSubobjectParams(parent_handle=handles[0], new_class=unreal.HierarchicalInstancedStaticMeshComponent, blueprint_context=None)
        h, fail = _sds.add_new_subobject(p)
        if not fail.is_empty():
            raise RuntimeError(str(fail))
        comp = unreal.SubobjectDataBlueprintFunctionLibrary.get_object(unreal.SubobjectDataBlueprintFunctionLibrary.get_data(h))
        comp.set_static_mesh(m)
        collide(comp, "none")
        comp.set_editor_property("instance_end_cull_distance", int(cull))
        comp.set_editor_property("instance_start_cull_distance", int(cull * 0.8))
        comp.set_editor_property("cast_shadow", cull > 6000)
        return a, comp
    except Exception as e:
        log(f"ism unavailable ({e}); using single actors")
        try:
            a.destroy_actor()
        except Exception:
            pass
        return None, None


def scatter(name, pts, scale=(0.8, 1.2), cull=12000, sink=0.0):
    m = mesh(name)
    if not m or not pts:
        return 0
    rng = random.Random(hash(name) & 0xffff)
    a, comp = ism_actor(m, "Scatter_" + name, cull)
    n = 0
    for (x, y, z) in pts:
        s = rng.uniform(*scale); yaw = rng.uniform(0, 360)
        if comp:
            comp.add_instance(unreal.Transform(location=unreal.Vector(x, y, z - sink * s), rotation=unreal.Rotator(pitch=0, yaw=yaw, roll=0), scale=unreal.Vector(s, s, s)), True)
        else:
            put(m, (x, y, z - sink * s), yaw, s, "none", folder="Art/Scatter", cull=cull)
        n += 1
    return n


def inside(x, y, rects, pad=0):
    return any(r[0] - pad < x < r[1] + pad and r[2] - pad < y < r[3] + pad for r in rects)


def ring_points(n, rects, area, pad, seed, keep=None, z=0.0):
    """n random points in area (x0,x1,y0,y1), at least pad cm outside every play rect."""
    rng = random.Random(seed); out = []; tries = 0
    while len(out) < n and tries < n * 60:
        tries += 1
        x = rng.uniform(area[0], area[1]); y = rng.uniform(area[2], area[3])
        if inside(x, y, rects, pad):
            continue
        if keep and not keep(x, y):
            continue
        out.append((x, y, z(x, y) if callable(z) else z))
    return out


def wall_run(x0, y0, x1, y1, seed, label):
    """Compound wall segments (4 m) along a grey-box wall line."""
    L = math.hypot(x1 - x0, y1 - y0); n = max(1, int(round(L / 400)))
    yaw = 0 if abs(x1 - x0) < 1 else 90          # kit wall runs along local Y
    rng = random.Random(seed)
    for i in range(n):
        t = (i + 0.5) / n
        x, y = x0 + (x1 - x0) * t, y0 + (y1 - y0) * t
        mesh_name = "SM_VIL_Compound_Wall_Broken" if rng.random() < 0.15 else "SM_VIL_Compound_Wall_A"
        put(mesh_name, (x, y, 0), yaw + (180 if rng.random() < 0.5 else 0), (1.0, L / n / 400, 1.0), "camera", f"{label}_{i}", "Art/Walls")


def water_plane(x0, x1, y0, y1, z, label):
    a = put("/Engine/BasicShapes/Plane" and unreal.load_asset("/Engine/BasicShapes/Plane"), ((x0 + x1) / 2, (y0 + y1) / 2, z), 0,
            ((x1 - x0) / 100, (y1 - y0) / 100, 1), "none", label, "Art/Water")
    if a:
        a.static_mesh_component.set_material(0, unreal.load_asset(f"{K}/Materials/MI_ENV_Water"))
    return a


def ensure_water_material():
    p = f"{K}/Materials/MI_ENV_Water"
    if eal.does_asset_exist(p):
        return
    at = unreal.AssetToolsHelpers.get_asset_tools(); mel = unreal.MaterialEditingLibrary
    mi = at.create_asset("MI_ENV_Water", f"{K}/Materials", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, unreal.load_asset(f"{K}/Materials/M_ENV_V2_Master"))
    mel.set_material_instance_static_switch_parameter_value(mi, "UseBaseTex", False)
    mel.set_material_instance_vector_parameter_value(mi, "BaseColor", unreal.LinearColor(0.025, 0.06, 0.05, 1))
    mel.set_material_instance_scalar_parameter_value(mi, "Roughness", 0.06)
    tn = f"{K}/Textures/T_TAN_IslandMud_N"
    mel.update_material_instance(mi); eal.save_loaded_asset(mi)


def new_art_level(name):
    path = f"{MAPS}/{name}"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    ok = les.new_level(path, False)
    log(f"new level {path} {ok}")
    return path


# ======================================================================= PROLOGUE
PRO_RECTS = [(-600, 3000, -1500, 1500), (3000, 7000, -600, 600), (7000, 9200, -1100, 1100), (9200, 12600, -700, 1500), (12600, 13700, -300, 1100)]


def build_prologue():
    new_art_level("Lvl_Prologue_Art")
    put("SM_PRO_Terrain", (0, 0, 0), 0, 1.0, "none", "Terrain_Prologue", "Art/Terrain")
    # houses on the grey-box hut spots (gameplay keeps the hut collision; doorways face the walking line y = 0)
    for i, (x, y) in enumerate([(-250, 900), (700, 1000), (900, -1000), (1700, 1050), (2300, -950)]):
        put(["SM_VIL_House_B", "SM_VIL_House_A", "SM_VIL_House_B", "SM_VIL_House_C", "SM_VIL_House_B"][i], (x, y, 0), -90 if y > 0 else 90, 1.0, "camera", f"House_Hut_{i}", "Art/Houses")
    # compound and lane walls along the grey-box wall lines
    for k, (a, b, c, d) in enumerate([(-600, -1500, -600, 1500), (-600, -1500, 3000, -1500), (-600, 1500, 3000, 1500), (3000, -1500, 3000, -600), (3000, 600, 3000, 1500),
                                      (3000, -650, 7000, -650), (3000, 650, 7000, 650), (7000, -1100, 9200, -1100), (7000, 1100, 9200, 1100),
                                      (7000, -1100, 7000, -600), (7000, 600, 7000, 1100), (9200, 1500, 12600, 1500)]):
        wall_run(a, b, c, d, k, f"Wall_{k}")
    # the village beyond the walls: more compounds, veranda houses facing in
    rng = random.Random(5)
    for i, x in enumerate(range(-200, 2900, 850)):
        for s in (-1, 1):
            y = s * rng.uniform(2150, 2500)
            put(rng.choice(["SM_VIL_House_A", "SM_VIL_House_B", "SM_VIL_House_C", "SM_VIL_VerandaHouse_A"]), (x + rng.uniform(-120, 120), y, 0), (-90 if s > 0 else 90) + rng.uniform(-12, 12), 1.0, "camera", f"House_Outer_{i}_{s}", "Art/Houses")
    for i, x in enumerate(range(3300, 7000, 950)):
        for s in (-1, 1):
            y = s * rng.uniform(1250, 1500)
            put(rng.choice(["SM_VIL_House_A", "SM_VIL_House_B", "SM_VIL_VerandaHouse_A"]), (x + rng.uniform(-100, 100), y, 0), (-90 if s > 0 else 90) + rng.uniform(-10, 10), 1.0, "camera", f"House_Lane_{i}_{s}", "Art/Houses")
    for i, x in enumerate(range(-400, -3200, -1100)):
        put(rng.choice(["SM_VIL_House_A", "SM_VIL_House_C"]), (x, rng.uniform(-900, 900), 0), rng.uniform(-20, 20), 1.0, "camera", f"House_West_{i}", "Art/Houses")
    # funeral ground: canopies, awnings, a drum stand, beaten-earth patches (kept to the north edge, off the fight space)
    put("SM_VIL_FuneralCanopy_6m", (11900, 1150, 0), 0, 1.0, "none", "Funeral_Canopy_2", "Art/Funeral")
    put("SM_VIL_ClothAwning_4m", (9700, 1250, 0), -90, 1.0, "none", "Funeral_Awning_0", "Art/Funeral")
    put("SM_VIL_ClothAwning_4m", (1300, 1300, 0), -90, 1.0, "none", "Village_Awning_0", "Art/Village")
    put("SM_VIL_Funeral_DrumStand", (10900, 1350, 0), 15, 1.0, "none", "Funeral_DrumStand", "Art/Funeral")
    put("SM_VIL_Drums_Hero", (11250, 1300, 0), -20, 1.0, "none", "Funeral_Drums", "Art/Funeral")
    put("SM_VIL_DrumStand_Hero", (2150, 1250, 0), 30, 1.0, "none", "Village_DrumStand", "Art/Village")
    # village life just inside the compound walls, well off the walking line (y -350..450)
    for i, (x, y, yaw) in enumerate([(-450, 1250, 10), (1400, -1300, 60), (2650, -1250, -30), (5200, 520, 0)]):
        put("SM_VIL_Pots_Hero", (x, y, 0), yaw, 1.0, "none", f"Village_Pots_{i}", "Art/Village")
    for i, (x, y, yaw) in enumerate([(300, -1150, 15), (1150, 1250, -70)]):
        put("SM_VIL_Stool_Hero", (x, y, 0), yaw, 1.0, "none", f"Village_Stool_{i}", "Art/Village")
    put("SM_VIL_Loom_Hero", (1950, -1250, 0), 90, 1.0, "none", "Village_Loom", "Art/Village")
    for i, (x, y) in enumerate([(-1500, 0), (3200, 1200), (8100, 1600), (12100, 1900)]):
        put("SM_VIL_GroundPatch_8m", (x, y, -2), i * 37, 1.0, "none", f"GroundPatch_{i}", "Art/Ground")
    # sky road: cloud-stone platforms on the climb towers, a gate arch at the top, Nyame's court floating beyond
    climb = [(13450, 400, 500), (13950, 800, 1000), (14450, 400, 1500), (14950, 0, 2000)]
    for i, (x, y, top) in enumerate(climb):
        put("SM_SKY_CloudStone_Platform_02", (x, y, top - 3), i * 50, 1.15, "none", f"Sky_Platform_{i}", "Art/SkyRoad")
        if i in (0, 2):
            put("SM_SKY_Monolith_B", (x + 120, y - 150, top), i * 33, 1.0, "none", f"Sky_Monolith_{i}", "Art/SkyRoad")
    for i, (x, y, z) in enumerate([(13700, 700, 800), (14200, 650, 1300), (14700, 250, 1800), (13300, -500, 1200), (14800, 1500, 900), (15600, -900, 2300)]):
        put("SM_SKY_SteppingStone_0%d" % (1 + i % 2), (x, y, z), i * 60, 1.0, "none", f"Sky_Step_{i}", "Art/SkyRoad")
    for i, (x, y, z, s) in enumerate([(13200, -1500, 1500, 1.5), (15200, 1800, 1300, 2.0), (16000, -1600, 2700, 1.2), (14300, -1200, 600, 1.8), (16900, 1500, 3100, 1.4)]):
        put("SM_SKY_DebrisRock_01", (x, y, z), i * 70, s, "none", f"Sky_Debris_{i}", "Art/SkyRoad")
    put("SM_SKY_StoneArch_Gate", (15130, 0, 2000), 0, 1.0, "none", "Sky_Gate", "Art/SkyRoad")
    put("SM_SKY_CloudStone_Platform_Large", (17600, 0, 2600), 0, 1.0, "none", "Sky_Court_Island", "Art/SkyRoad")
    put("SM_SKY_Throne_Hero", (17600, 0, 2600), 180, 1.0, "none", "Sky_Court_Throne", "Art/SkyRoad")
    put("SM_SKY_Hook_Hero", (15000, 380, 2000), 20, 1.0, "none", "Sky_Gate_Hook", "Art/SkyRoad")
    put("SM_SKY_CloudStone_Platform_01", (16300, -300, 2250), 25, 1.0, "none", "Sky_Platform_Approach", "Art/SkyRoad")
    # vegetation outside the walls
    area = (-9000, 16000, -9000, 9000)
    ok = lambda x, y: not (x > 13700) and not (9200 < x < 12600 and -1800 < y < -700)
    zf = lambda x, y: -5.0
    n = 0
    n += scatter("SM_TAN_CoconutPalm_A", ring_points(45, PRO_RECTS, area, 500, 1, ok, zf), (0.8, 1.25), 20000)
    n += scatter("SM_TAN_CoconutPalm_B", ring_points(35, PRO_RECTS, area, 500, 2, ok, zf), (0.8, 1.2), 20000)
    n += scatter("SM_NAT_PachiraAquatica01", ring_points(30, PRO_RECTS, area, 900, 3, ok, zf), (1.2, 2.2), 20000)
    near = (-2500, 14000, -4000, 4000)
    for i, nm in enumerate(["SM_NAT_Shrub01", "SM_NAT_Shrub02", "SM_NAT_Shrub03", "SM_NAT_Shrub04"]):
        n += scatter(nm, ring_points(45, PRO_RECTS, near, 120, 10 + i, ok, zf), (0.8, 1.4), 9000)
    for i, nm in enumerate(["SM_NAT_GrassMedium01", "SM_NAT_GrassMedium02", "SM_NAT_Fern02", "SM_NAT_WeedPlant02"]):
        n += scatter(nm, ring_points(110, PRO_RECTS, near, 60, 20 + i, ok, zf), (0.8, 1.5), 5000)
    n += scatter("SM_NAT_Rock07", ring_points(25, PRO_RECTS, near, 150, 30, ok, zf), (0.6, 1.6), 9000, sink=10)
    n += scatter("SM_NAT_Boulder01", [(x, y, -900) for x, y, _ in ring_points(8, [], (9300, 12500, -1900, -1000), 0, 31)], (1.5, 3.0), 12000)
    # village torches at dusk: small warm point lights by the doorways (the persistent map keeps sun, sky and fog)
    for i, (x, y) in enumerate([(-250, 600), (700, 680), (900, -680), (1700, 730), (2300, -630), (10600, 800), (11900, 850)]):
        L = eas.spawn_actor_from_class(unreal.PointLight, unreal.Vector(x, y, 230))
        L.light_component.set_intensity(60.0); L.light_component.set_light_color(unreal.LinearColor(1.0, 0.55, 0.25, 1))
        L.light_component.set_attenuation_radius(700.0); L.light_component.set_cast_shadows(False)
        L.set_actor_label(f"Torch_{i}"); L.set_folder_path("Art/Lights")
    log(f"prologue scatter {n}")
    les.save_current_level()


# ======================================================================= ACT I
TAN_RECTS = [(-600, 4000, -2000, 2000), (4000, 4900, -2000, 1500), (4900, 7000, -2000, 2000), (7000, 10200, -1700, 1700)]


def build_act1():
    new_art_level("Lvl_Act1_Art")
    ensure_water_material()
    put("SM_TAN_Terrain", (0, 0, 0), 0, 1.0, "none", "Terrain_Act1", "Art/Terrain")
    # the river beyond the play space (upstream), with a stilt village on both banks
    water_plane(3900, 5000, -14000, -2000, -30, "Water_Upstream")
    water_plane(10200, 14500, -2600, 2600, 10, "Water_ShrineLagoon")
    for i, y in enumerate([-2700, -3800, -5000, -6300]):
        put("SM_TAN_StiltHouse_A" if i % 2 == 0 else "SM_TAN_StiltHouse_B", (3350, y, 0), 0, 1.0, "camera", f"Stilt_W_{i}", "Art/Village")
        put("SM_TAN_StiltHouse_B" if i % 2 == 0 else "SM_TAN_StiltHouse_A", (5550, y - 400, 0), 180, 1.0, "camera", f"Stilt_E_{i}", "Art/Village")
        for k in range(2):
            put("SM_TAN_Plank_Walkway_2m", (3870 + k * 200, y, -70), 0, 1.0, "none", f"Walk_W_{i}_{k}", "Art/Village")
        put("SM_TAN_Canoe_Hero", (4450 + (i % 2) * 120, y + 300, -45), 80 + i * 15, 1.0, "none", f"Canoe_{i}", "Art/Village")
        put("SM_TAN_FishTrap_Hero", (4100, y - 200, -40), 30 * i, 1.0, "none", f"FishTrap_{i}", "Art/Village")
    put("SM_TAN_NetRack", (700, 1750, 0), 0, 1.0, "none", "Camp_NetRack", "Art/Village")
    put("SM_TAN_Canoe_Hero", (3800, 1600, 0), 20, 1.0, "none", "Bank_Canoe", "Art/Village")
    put("SM_TAN_Ladder_2m", (3330, -2420, -60), 90, 1.0, "none", "Stilt_Ladder", "Art/Village")
    # Tano's island shrine: the act's landmark, visible from the start across the lagoon
    put("SM_TAN_StonePlinth_Hero", (11450, 260, -20), 0, 1.0, "none", "Shrine_Plinth", "Art/Shrine")
    put("SM_TAN_FallenPalm_Hero", (9700, -1450, 10), 25, 1.0, "none", "Grove_FallenPalm", "Art/Grove")
    put("SM_TAN_IslandShrine", (12200, 0, -20), 180, 1.0, "camera", "Landmark_TanoShrine", "Art/Shrine")
    # river stones along the banks
    for i in range(18):
        r = random.Random(i)
        put(f"SM_TAN_RiverStone_0{1 + i % 3}", (r.choice([3950, 4950]) + r.uniform(-60, 60), r.uniform(-1900, 1400), -60), r.uniform(0, 360), r.uniform(0.6, 1.3), "none", f"BankStone_{i}", "Art/River")
    # palms: floodplain edges, far bank, and the drowned grove's rim (kept off the Onini fight space)
    area = (-8000, 16000, -9000, 9000)
    ok = lambda x, y: not (3900 < x < 5000)
    zf = lambda x, y: -5.0
    n = 0
    n += scatter("SM_TAN_CoconutPalm_A", ring_points(60, TAN_RECTS, area, 400, 41, ok, zf), (0.85, 1.3), 22000)
    n += scatter("SM_TAN_CoconutPalm_B", ring_points(50, TAN_RECTS, area, 400, 42, ok, zf), (0.8, 1.25), 22000)
    grove_rim = [(x, y, 10) for x, y, _ in ring_points(26, [], (7000, 10200, -1700, 1700), 0, 43) if abs(y) > 1350 or x > 9900]
    n += scatter("SM_TAN_CoconutPalm_A", grove_rim, (0.9, 1.35), 22000)
    n += scatter("SM_NAT_PachiraAquatica01", ring_points(40, TAN_RECTS, area, 900, 44, ok, zf), (1.3, 2.4), 22000)
    near = (-3000, 12000, -5000, 5000)
    n += scatter("SM_TAN_Reeds_Clump", ring_points(70, TAN_RECTS, (3000, 11000, -4000, 4000), 50, 45, None, zf), (0.8, 1.4), 7000)
    for i, nm in enumerate(["SM_NAT_Shrub01", "SM_NAT_Shrub02", "SM_NAT_Shrub04", "SM_NAT_Fern02"]):
        n += scatter(nm, ring_points(50, TAN_RECTS, near, 120, 50 + i, ok, zf), (0.8, 1.4), 9000)
    for i, nm in enumerate(["SM_NAT_GrassMedium01", "SM_NAT_GrassMedium02", "SM_NAT_GrassBermuda01"]):
        n += scatter(nm, ring_points(120, TAN_RECTS, near, 60, 60 + i, ok, zf), (0.8, 1.5), 5000)
    n += scatter("SM_NAT_RockMossSet01", ring_points(20, TAN_RECTS, near, 200, 70, ok, zf), (0.8, 1.5), 9000)
    n += scatter("SM_NAT_RootCluster01", ring_points(12, TAN_RECTS, near, 200, 71, ok, zf), (0.8, 1.4), 9000)
    log(f"act1 scatter {n}")
    les.save_current_level()


# ======================================================================= HUB (no persistent map yet: carries its own light)
HUB_EMBER_CD = 80.0


def build_hub():
    new_art_level("Lvl_Hub_Art")
    put("SM_HUB_Terrain", (0, 0, 0), 0, 1.0, "none", "Terrain_Hub", "Art/Terrain")
    put("SM_HUB_SilkCottonTree", (0, 0, 0), 0, 1.0, "block", "Hub_SilkCottonTree", "Art/Tree")
    put("SM_HUB_SilkCottonCanopy", (0, 0, 0), 0, 1.0, "none", "Hub_SilkCottonCanopy", "Art/Tree", cull=0)
    put("SM_HUB_SkyStair_Spiral", (0, 0, 0), 0, 1.0, "block", "Hub_SkyStair_Spiral", "Art/Tree")
    a0 = math.radians(200); rr = 5.6 * 100
    ex, ey = math.cos(a0) * rr, math.sin(a0) * rr; tx, ty = -math.sin(a0), math.cos(a0); L = int(11.5 / 0.2) * 30
    # Blender +Y is Unreal -Y: mirror the kit's own layout
    put("SM_HUB_SkyStair_Flight", (ex - tx * L, -(ey - ty * L), 0), -math.degrees(math.atan2(ty, tx)), 1.0, "block", "Hub_SkyStair_Flight", "Art/Tree")
    put("SM_HUB_Forge_Hero", (-1500, 1100, 0), -35, 1.0, "block", "Hub_Forge", "Art/Court")
    put("SM_HUB_WebAltar_Hero", (900, 300, 0), 15, 1.0, "block", "Hub_WebAltar", "Art/Court")
    put("SM_HUB_AnchorPost_Silk", (1800, -700, 0), -90, 1.0, "block", "Hub_AnchorPost", "Art/Court")
    put("SM_HUB_Plinth_Hero", (-900, 1500, 0), -120, 1.0, "block", "Hub_Plinth", "Art/Court")
    put("SM_HUB_RootLedge_A", (900, 1300, 0), -140, 1.0, "block", "Hub_RootLedge_A", "Art/Court")
    put("SM_HUB_RootLedge_B", (-600, -1100, 0), -60, 1.0, "block", "Hub_RootLedge_B", "Art/Court")
    area = (-15000, 15000, -15000, 15000)
    n = scatter("SM_NAT_PachiraAquatica01", ring_points(60, [(-4500, 4500, -4500, 4500)], area, 300, 81, None, -5.0), (1.4, 2.6), 22000)
    n += scatter("SM_TAN_CoconutPalm_A", ring_points(25, [(-4500, 4500, -4500, 4500)], area, 300, 82, None, -5.0), (0.9, 1.3), 22000)
    for i, nm in enumerate(["SM_NAT_Shrub01", "SM_NAT_Shrub03", "SM_NAT_Fern02", "SM_NAT_GrassMedium01"]):
        n += scatter(nm, ring_points(70, [(-3000, 3000, -3000, 3000)], (-7000, 7000, -7000, 7000), 50, 83 + i, None, -5.0), (0.8, 1.4), 7000)
    sun = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 1000), unreal.Rotator(pitch=-32, yaw=140, roll=0))
    sun.light_component.set_editor_property("atmosphere_sun_light", True); sun.light_component.set_intensity(6.0)
    sun.light_component.set_light_color(unreal.LinearColor(1.0, 0.82, 0.62, 1)); sun.set_actor_label("Hub_Sun"); sun.set_folder_path("Art/Lights")
    eas.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0)).set_folder_path("Art/Lights")
    sky = eas.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 500))
    sky.light_component.set_editor_property("real_time_capture", True); sky.light_component.set_mobility(unreal.ComponentMobility.MOVABLE); sky.set_folder_path("Art/Lights")
    fog = eas.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 0)); fog.set_folder_path("Art/Lights")
    fog.component.set_editor_property("fog_density", 0.025)
    for i, (x, y) in enumerate([(-1350, 900), (950, 250)]):
        L = eas.spawn_actor_from_class(unreal.PointLight, unreal.Vector(x, y, 120))
        # warm ember glow (2500 cd blew the forge and altar out to white)
        L.light_component.set_intensity(HUB_EMBER_CD); L.light_component.set_light_color(unreal.LinearColor(1.0, 0.5, 0.2, 1)); L.light_component.set_attenuation_radius(500.0)
        L.set_folder_path("Art/Lights")
    log(f"hub scatter {n}")
    les.save_current_level()


if "levels" in STEPS:
    build_prologue()
    build_act1()
    build_hub()
    log("levels built")

# ======================================================================= screenshots (persistent + art, nothing saved)
# P_CAMS[0] = funeral ground: from the pit ledge looking north, so the canopy, bier, drums and grave mounds all sit in frame
# (the old (10650, 650, 260) shot sat inside the grey-box canopy and looked at a wall)
P_CAMS = [((11000, -1200, 520), (-8, 90, 0)), ((1450, -600, 260), (-10, -55, 0)), ((16200, -1100, 3000), (-8, 35, 0)), ((-450, -300, 260), (0, 25, 0)), ((2600, -900, 500), (-12, 150, 0)), ((8800, 600, 700), (-14, 10, 0)), ((12900, -1500, 1800), (2, 40, 0))]
A_CAMS = [((-300, -800, 400), (-8, 30, 0)), ((4450, -1700, 300), (-6, -90, 0)), ((7200, -1200, 700), (-10, 20, 0))]
SHOTS = {   # group: (streamed levels, temporary light or None, cameras)
    "Prologue": (["Lvl_Prologue_Art"], ((-14, 215), (1.0, 0.62, 0.38), 5.0, 0.02), P_CAMS),
    "PrologueCheck": (["Lvl_Prologue", "Lvl_Prologue_Art"], None, P_CAMS[:2]),
    "Act1": (["Lvl_Act1_Art"], ((-38, 150), (1.0, 0.93, 0.82), 7.0, 0.015), A_CAMS),
    "Act1Check": (["Lvl_Act1_Tano", "Lvl_Act1_Art"], None, A_CAMS[:2]),
    "Chars": ([], ((-35, 200), (1.0, 0.95, 0.9), 6.0, 0.0), [((0, 450, 95), (-2, -90, 0)), ((0, -450, 95), (-2, 90, 0)), ((320, 320, 120), (-6, -135, 0))]),
    "Hub": (["Lvl_Hub_Art"], None, [((6500, -6500, 1200), (8, 135, 0)), ((-600, 400, 260), (-6, 140, 0)), ((3200, -2600, 600), (-4, 140, 0)), ((1800, -200, 250), (0, 175, 0))]),
}
if "shots" in STEPS:
    import time
    queue = [(g, loc, rot) for g, (_, _, cams) in SHOTS.items() for loc, rot in cams]
    state = {"t": 0.0, "i": 0, "phase": 0, "g": None, "n": 0}
    def _tick(dt):
        state["t"] += dt
        if state["t"] < 6:
            return
        state["t"] = 0
        if state["i"] >= len(queue):
            if "quit" in STEPS:
                unreal.SystemLibrary.quit_editor()
            return
        g, loc, rot = queue[state["i"]]
        if state["g"] != g:
            # a throwaway /Temp world that streams the levels in: nothing real gets dirty
            subs, light, _ = SHOTS[g]
            les.new_level(f"/Temp/EnvShots_{int(time.time())}_{state['n']}", False); state["n"] += 1
            w = unreal.EditorLevelLibrary.get_editor_world()
            for sub in subs:
                unreal.EditorLevelUtils.add_level_to_world(w, f"{MAPS}/{sub}", unreal.LevelStreamingAlwaysLoaded)
            if light:
                (pitch, yaw), col, inten, fogd = light
                sun = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 1000), unreal.Rotator(pitch=pitch, yaw=yaw, roll=0))
                sun.light_component.set_editor_property("atmosphere_sun_light", True); sun.light_component.set_intensity(inten)
                sun.light_component.set_light_color(unreal.LinearColor(col[0], col[1], col[2], 1))
                eas.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0))
                sky = eas.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 500))
                sky.light_component.set_editor_property("real_time_capture", True); sky.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
                fog = eas.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 0))
                fog.component.set_editor_property("fog_density", fogd)
            if g == "Chars":
                fl = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, -50))
                fl.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube")); fl.set_actor_scale3d(unreal.Vector(30, 30, 1))
                for k, n in enumerate(["Ananse", "Ntikuma", "OkonoreYaa"]):
                    ch = eas.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector((k - 1) * 130, 0, 0), unreal.Rotator(pitch=0, yaw=0, roll=0))
                    ch.skeletal_mesh_component.set_skinned_asset_and_update(unreal.load_asset(f"/Game/Ananse/Art/Characters/{n}/SKM_{n}"))
            state["g"] = g; state["t"] = -14
            return
        if state["phase"] == 0:
            unreal.UnrealEditorSubsystem().set_level_viewport_camera_info(unreal.Vector(*loc), unreal.Rotator(pitch=rot[0], yaw=rot[1], roll=0))
            state["phase"] = 1
        else:
            unreal.SystemLibrary.execute_console_command(unreal.EditorLevelLibrary.get_editor_world(), f"HighResShot 1920x1080 filename=env_{g}_{state['i']}")
            # also a scene capture: it renders even when the editor window is in the background
            try:
                w = unreal.EditorLevelLibrary.get_editor_world()
                rt = unreal.RenderingLibrary.create_render_target2d(w, 1600, 900, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
                cap = eas.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector(*loc), unreal.Rotator(pitch=rot[0], yaw=rot[1], roll=0))
                cc = cap.capture_component2d
                cc.set_editor_property("texture_target", rt); cc.set_editor_property("fov_angle", 90.0)
                cc.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
                cc.capture_scene()
                unreal.RenderingLibrary.export_render_target(w, rt, os.path.join(ROOT, "renders", "ue"), f"cap_{g}_{state['i']}.png")
                cap.destroy_actor()
            except Exception as e:
                log(f"capture failed {e}")
            state["phase"] = 0; state["i"] += 1
    unreal.register_slate_post_tick_callback(_tick)
    log("shots queued")
elif "quit" in STEPS:
    unreal.SystemLibrary.quit_editor()
log("DONE")
