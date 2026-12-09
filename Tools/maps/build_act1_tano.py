"""
Builds /Game/Ananse/Maps/Lvl_Act1_Tano: the Act I slice in grey box (engine shapes only).

  A  Tano floodplain: raffia palms, Silk Bind tutorial, a mad-river-spirit fight, Onini's brood + a pot.
  B  The river: a current too strong to wade (it sweeps you over the falls); bind the raised palm
     trunk to the post on the far bank to make a bridge.
  C  Far bank: a mixed fight, a shrine before the arena.
  D  The drowned palm grove: Onini the python and the fallen palm branch of the folk trick.

Story text is a draft for Jaymin to approve: Docs/story/act1_cards.md.
  Mid-act elite: Odenkyem the crocodile (grey box) on the floodplain's river bank; his lunge previews Onini's.

Run headless from the repo root (delete the old .umap first if rebuilding):
  "<UE_5.7>/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$PWD/Ananse.uproject" \\
      -run=pythonscript -script="$PWD/Tools/maps/build_act1_tano.py" -unattended -nullrhi
"""
import unreal

MAP = "/Game/Ananse/Maps/Lvl_Act1_Tano"
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if unreal.EditorAssetLibrary.does_asset_exist(MAP):
    unreal.EditorAssetLibrary.delete_asset(MAP)
unreal.log("ANANSEMAP new_level %s" % les.new_level(MAP, False))

CUBE = unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Cube.Cube")
CONE = unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Cone.Cone")
CYL = unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Cylinder.Cylinder")
SPHERE = unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Sphere.Sphere")
WATER = unreal.LinearColor(0.08, 0.28, 0.42, 1)
MUD = unreal.LinearColor(0.32, 0.24, 0.14, 1)
FROND = unreal.LinearColor(0.18, 0.42, 0.12, 1)
TRUNK = unreal.LinearColor(0.36, 0.26, 0.15, 1)


def cls(name):
    return unreal.load_class(None, "/Script/Ananse." + name)


def spawn(c, loc, rot=(0, 0, 0), label=None):
    """rot is (pitch, yaw, roll); unreal.Rotator's positional order is (roll, pitch, yaw), so pass by name"""
    pitch, yaw, roll = rot
    a = eas.spawn_actor_from_class(c, unreal.Vector(*loc), unreal.Rotator(pitch=pitch, yaw=yaw, roll=roll))
    if label:
        a.set_actor_label(label)
    return a


def shape(mesh, center, size, color, label, blocks=True, rot=(0, 0, 0)):
    a = spawn(cls("AnanseColorShape"), center, rot, label)
    a.setup(mesh, color, blocks)
    a.set_actor_scale3d(unreal.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0))
    return a


def floor(x0, x1, y0, y1, label, top=0, color=MUD):
    return shape(CUBE, ((x0 + x1) / 2, (y0 + y1) / 2, top - 50), (x1 - x0, y1 - y0, 100), color, label)


def water(x0, x1, y0, y1, label, z):
    return shape(CUBE, ((x0 + x1) / 2, (y0 + y1) / 2, z - 2), (x1 - x0, y1 - y0, 4), WATER, label, blocks=False)


def palm(x, y, label, h=700):
    shape(CYL, (x, y, h / 2), (45, 45, h), TRUNK, label)
    for i, yaw in enumerate([0, 72, 144, 216, 288]):
        shape(CONE, (x, y, h + 20), (90, 90, 260), FROND, "%s_Frond%d" % (label, i), blocks=False, rot=(-110, yaw, 0))


def text(s):
    return unreal.Text(s)


def story(loc, extent, style, title, body, duration, label, objective="", area=""):
    """Story card / prompt; objective= replaces the objective line, area= shows a zone banner (empty body = objective only)"""
    t = spawn(cls("AnanseStoryTrigger"), loc, label=label)
    if objective:
        t.set_editor_property("objective", text(objective))
    if area:
        t.set_editor_property("area_name", text(area))
    t.set_extent(unreal.Vector(*extent))
    t.set_editor_property("style", style)
    t.set_editor_property("title", text(title))
    t.set_editor_property("body", text(body))
    t.set_editor_property("duration", duration)
    return t


def trail(points, label):
    """Glowing waypoint orbs along the way on"""
    for i, (x, y) in enumerate(points):
        spawn(cls("AnanseTrailMarker"), (x, y, 150), label="%s_%d" % (label, i))


def shrine(x, y, label, extent):
    s = spawn(cls("AnanseShrine"), (x, y, 0), label=label)
    s.set_trigger_extent(unreal.Vector(*extent))   # spans the route: nobody walks past
    return s


# ---------------------------------------------------------------- art kit (falls back to grey box if missing)
SHR = "/Game/Environment/Shared/"
VIL = "/Game/Environment/Village/"
TAN = "/Game/Environment/Tano/"


def kit(path):
    if not unreal.EditorAssetLibrary.does_asset_exist(path):
        return None
    return unreal.EditorAssetLibrary.load_asset(path)


def piece(mesh, loc, yaw=0, label=None, scale=(1, 1, 1), collide=True):
    m = kit(mesh) if isinstance(mesh, str) else mesh
    if not m:
        return None
    a = spawn(unreal.StaticMeshActor, loc, (0, yaw, 0), label)
    a.static_mesh_component.set_static_mesh(m)
    a.set_actor_scale3d(unreal.Vector(*scale))
    if not collide:
        a.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    return a


def hook_post(x, y, ground, top, label):
    """Silk hook post from the ground up to height top (no collision); None if the kit is missing"""
    post = kit(SHR + "SM_SHR_SilkAnchor_HookPost")
    if not post:
        return None
    h = post.get_bounding_box().max.z
    return piece(post, (x, y, ground), 0, label, scale=(1, 1, max(1.0, (top - ground) / h)), collide=False)


CARD = unreal.AnanseStoryStyle.CARD
PROMPT = unreal.AnanseStoryStyle.PROMPT

# ---------------------------------------------------------------- lighting (hot afternoon)
sun = spawn(unreal.DirectionalLight, (0, 0, 1000), (-38, 150, 0), "Sun")
sun.light_component.set_editor_property("atmosphere_sun_light", True)
sun.light_component.set_intensity(7.0)
assert sun.get_actor_rotation().pitch < -5, "sun must point down"
spawn(unreal.SkyAtmosphere, (0, 0, 0), label="SkyAtmosphere")
sky = spawn(unreal.SkyLight, (0, 0, 500), label="SkyLight")
sky.light_component.set_editor_property("real_time_capture", True)
sky.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
spawn(unreal.ExponentialHeightFog, (0, 0, 0), label="Fog")

# ---------------------------------------------------------------- A: floodplain
floor(-600, 4000, -2000, 2000, "Floodplain_Floor")
for i, (x, y) in enumerate([(-300, -1500), (500, 1500), (1200, -1700), (2100, 1600), (3300, -1500), (3600, 1400), (900, -600), (2600, 700)]):
    palm(x, y, "Palm_%d" % i)
spawn(unreal.PlayerStart, (0, 0, 100), (0, 0, 0), "PlayerStart")
story((80, 0, 150), (120, 1900, 300), CARD, "Act I - The Tano river",
      "Nyame named his price for the stories: Onini the python, the Mmoboro hornets, Osebo the leopard and Mmoatia. Ananse, laughing, added his own mother.\nFirst, Onini. Ananse follows the Tano river to the drowned palm grove.", 7.0, "Story_Act1",
      objective="Follow the glowing orbs east along the Tano", area="The Floodplain Reed Beds")
story((700, 0, 150), (100, 1900, 300), PROMPT, "",
      "New silk: Silk Bind (G / L2) ties your target to what is near it - another enemy, a pot, a post.", 9.0, "Tutorial_Bind")
shrine(300, 900, "Shrine_Tano", (180, 600, 300))
trail([(500, 0), (1100, 0), (2000, 0), (3300, 0), (3800, 0)], "Trail_Floodplain")
story((1300, 0, 150), (100, 1900, 300), PROMPT, "", "", 1.0, "Objective_Spirits",
      objective="Defeat the mad river spirits and Onini's young snakes")
spawn(cls("AnanseRiverSpirit"), (1600, -500, 100), (0, 180, 0), "Spirit_0")
spawn(cls("AnanseRiverSpirit"), (1700, 450, 100), (0, 180, 0), "Spirit_1")
for i, (x, y) in enumerate([(2800, -400), (2900, 300), (3100, -100), (3000, 700)]):
    spawn(cls("AnanseYoungSnake"), (x, y, 60), (0, 180, 0), "Snake_%d" % i)
spawn(cls("AnanseExplosivePot"), (2900, 1000, 45), label="Floodplain_Pot")
# Mid-act elite: Odenkyem the crocodile guards the way down to the river (his lunge previews Onini's)
spawn(cls("AnanseOdenkyem"), (3450, -900, 70), (0, 180, 0), "Odenkyem")
story((3250, 0, 150), (100, 1900, 300), PROMPT, "",
      "Odenkyem the crocodile! Watch his long, low LUNGE - step aside or slip it (Circle / Option). Onini strikes the same way.", 8.0, "Tutorial_Odenkyem",
      objective="Get past Odenkyem the crocodile to the river")
# A fishing camp by the shrine: drying rack, baskets, pots and a calabash
piece(VIL + "SM_VIL_DryingRack", (150, 1500, 0), 0, "Camp_DryingRack")
piece(VIL + "SM_VIL_Basket", (420, 1350, 0), 0, "Camp_Basket_0")
piece(VIL + "SM_VIL_Basket", (480, 1420, 0), 30, "Camp_Basket_1")
piece(VIL + "SM_VIL_Calabash", (360, 1450, 0), 0, "Camp_Calabash")
piece(VIL + "SM_VIL_ClayPot_C", (-100, 1300, 0), 0, "Camp_Pot_0")
piece(VIL + "SM_VIL_ClayPot_E", (-160, 1380, 0), 40, "Camp_Pot_1")
piece(VIL + "SM_VIL_Stool_B", (260, 1250, 0), 10, "Camp_Stool")

# ---------------------------------------------------------------- B: the river and the bind bridge
floor(4000, 4900, -2000, 1500, "Riverbed", top=-140)
water(4000, 4900, -2000, 2000, "River_Water", z=-30)
current = spawn(cls("AnanseRiverCurrent"), (4450, 0, -40), (0, 90, 0), "River_Current")   # pushes +Y, downstream
current.set_extent(unreal.Vector(1800, 450, 200))   # box is in the actor's frame: X along the flow
current.set_editor_property("strength", 2600.0)
falls = spawn(cls("AnanseKillVolume"), (4450, 2200, -600), label="River_Falls")
falls.set_extent(unreal.Vector(600, 500, 500))
falls.set_editor_property("twist_hazard", False)
bridge = spawn(cls("AnanseBindBridge"), (4000, 0, 0), (0, 0, 0), "River_Bridge")
bridge.set_editor_property("length", 900.0)
post = spawn(cls("AnanseSilkAnchor"), (5050, 0, 380), label="River_BindPost")
post.set_editor_property("enabled", False)   # a bind post, not a zip anchor
if not hook_post(5050, 0, 0, 380, "River_PostPole"):
    shape(CYL, (5050, 0, 190), (40, 40, 380), TRUNK, "River_PostPole")
story((3650, 0, 150), (100, 1900, 300), PROMPT, "",
      "The current is too strong to wade. Lock on to the raised palm trunk (Tab / R3) and Silk Bind it (G / L2) to the post across the water.", 10.0, "Tutorial_Bridge",
      objective="Cross the river: Silk Bind (L2 / G) the raised palm trunk to the far post", area="The Tano River")

# ---------------------------------------------------------------- C: far bank
floor(4900, 7000, -2000, 2000, "FarBank_Floor")
for i, (x, y) in enumerate([(5300, -1600), (6000, 1500), (6600, -1200)]):
    palm(x, y, "FarPalm_%d" % i)
spawn(cls("AnanseRiverSpirit"), (5900, 0, 100), (0, 180, 0), "Spirit_2")
for i, (x, y) in enumerate([(5800, -600), (6000, 600), (6100, -300)]):
    spawn(cls("AnanseYoungSnake"), (x, y, 60), (0, 180, 0), "FarSnake_%d" % i)
shrine(6650, -700, "Shrine_Grove", (180, 1600, 300))
story((5100, 0, 150), (100, 1900, 300), PROMPT, "", "", 1.0, "Objective_FarBank",
      objective="Clear the brood on the far bank, then rest at the shrine", area="The Drowned Palm Grove")
trail([(5200, 0), (5700, 0), (6300, 0), (6900, 0)], "Trail_FarBank")

# ---------------------------------------------------------------- D: the drowned palm grove
floor(7000, 10200, -1700, 1700, "Grove_Floor")
water(7000, 10200, -1700, 1700, "Grove_Water", z=10)
for i, (x, y) in enumerate([(7500, -1200), (7600, 1300), (8600, -1400), (9600, -900), (9700, 1200), (8400, 300)]):
    palm(x, y, "GrovePalm_%d" % i, h=800)
# Landmark: the giant fallen palm lying along the grove's north side (decor only, no collision)
giant = kit(TAN + "SM_TAN_FallenPalm_Giant")
if giant:
    bb = giant.get_bounding_box()
    along_y = (bb.max.y - bb.min.y) > (bb.max.x - bb.min.x)
    piece(giant, (7300, 1450, 0), 90 if along_y else 0, "Landmark_GiantFallenPalm", collide=False)
branch = spawn(cls("AnansePalmBranch"), (8000, 950, 0), (0, 0, 0), "PalmBranch")
branch.set_editor_property("length", 1200.0)
spawn(cls("AnanseOnini"), (8900, -350, 120), (0, 180, 0), "Onini")
story((7200, 0, 150), (120, 1600, 300), CARD, "The drowned palm grove",
      "Onini lies coiled in the flooded grove and boasts that nothing in the forest is longer than he is.\nAnanse has cut a palm branch - and has a question ready.", 6.0, "Story_Grove",
      objective="Break Onini's Composure, then Silk Bind him to the fallen palm branch", area="Onini's Lagoon")
for name, (x0, x1, y0, y1) in [("Grove_WallN", (7000, 10200, 1700, 1750)), ("Grove_WallS", (7000, 10200, -1750, -1700)), ("Grove_WallE", (10200, 10250, -1700, 1700))]:
    shape(CUBE, ((x0 + x1) / 2, (y0 + y1) / 2, 200), (x1 - x0, y1 - y0, 400), MUD, name)

# ---------------------------------------------------------------- safety net
safety = spawn(cls("AnanseKillVolume"), (5000, 0, -2500), label="KillVolume_Safety")
safety.set_extent(unreal.Vector(9000, 6000, 300))
safety.set_editor_property("twist_hazard", False)


# ---------------------------------------------------------------- post-process: fixed exposure, soft bloom
# Auto exposure lifted dark skin and cloth against the bright ground; the models have baked shading, so a
# fixed exposure keeps them solid. EV100 picked from Ananse.ExposureSweep screenshots (these maps are lit low:
# sun intensity 7, so the values are near 0, not the 10-11 of physically lit scenes). Bloom low, local exposure off (contrast scales 1).
ppv = spawn(unreal.PostProcessVolume, (0, 0, 0), label="PostProcess_Look")
ppv.set_editor_property("unbound", True)
pps = ppv.get_editor_property("settings")
for prop, val in (("auto_exposure_min_brightness", 0.5), ("auto_exposure_max_brightness", 0.5),
                  ("auto_exposure_bias", 0.0), ("bloom_intensity", 0.35),
                  ("local_exposure_highlight_contrast_scale", 1.0), ("local_exposure_shadow_contrast_scale", 1.0)):
    pps.set_editor_property("override_" + prop, True)
    pps.set_editor_property(prop, val)
ppv.set_editor_property("settings", pps)

ws = unreal.EditorLevelLibrary.get_editor_world().get_world_settings()
ws.set_editor_property("default_game_mode", cls("AnanseGameMode"))
unreal.log("ANANSEMAP saved %s" % les.save_current_level())
