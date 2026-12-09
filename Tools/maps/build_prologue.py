"""
Builds /Game/Ananse/Maps/Lvl_Prologue: the Prologue in grey box (engine shapes only).

  A  Village compound at dusk: Ananse's hut, tutorial prompts (move, lock-on, staff, slip/silk), shrine.
  B  Path to the funeral ground: two hungry-ghost fights, a silk-anchor + lever puzzle opening a gate, shrine.
  C  Grave-Keeper Wraith arena (elite, boss bar); the exit gate opens when it falls; shrine.
  D  Funeral-ground gauntlet: two waves of ghosts, explosive pots, a ledge over a pit.
  E  Story beat (Owuo's herald takes Ntikuma), silk-thread climb up an anchor chain, end card.

Story text is a draft for Jaymin to approve: Docs/story/act1_cards.md.

Run headless from the repo root (delete the old .umap first if rebuilding):
  "<UE_5.7>/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$PWD/Ananse.uproject" \\
      -run=pythonscript -script="$PWD/Tools/maps/build_prologue.py" -unattended -nullrhi
"""
import unreal

MAP = "/Game/Ananse/Maps/Lvl_Prologue"
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

if unreal.EditorAssetLibrary.does_asset_exist(MAP):
    unreal.EditorAssetLibrary.delete_asset(MAP)
unreal.log("ANANSEMAP new_level %s" % les.new_level(MAP, False))

CUBE = unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Cube.Cube")
CONE = unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Cone.Cone")
CYL = unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Cylinder.Cylinder")


def cls(name):
    return unreal.load_class(None, "/Script/Ananse." + name)


def spawn(c, loc, rot=(0, 0, 0), label=None):
    """rot is (pitch, yaw, roll). unreal.Rotator's positional order is (roll, pitch, yaw): always pass by name."""
    pitch, yaw, roll = rot
    a = eas.spawn_actor_from_class(c, unreal.Vector(*loc), unreal.Rotator(pitch=pitch, yaw=yaw, roll=roll))
    if label:
        a.set_actor_label(label)
    return a


def box(center, size, label, mesh=CUBE):
    """Axis-aligned block, size in cm (engine shapes are 100 cm)"""
    a = spawn(unreal.StaticMeshActor, center, label=label)
    a.static_mesh_component.set_static_mesh(mesh)
    a.set_actor_scale3d(unreal.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0))
    return a


def floor(x0, x1, y0, y1, label, top=0):
    return box(((x0 + x1) / 2, (y0 + y1) / 2, top - 50), (x1 - x0, y1 - y0, 100), label)


def wall_x(x, y0, y1, label, h=400):
    """Wall running along Y at a fixed X"""
    return paint(box((x, (y0 + y1) / 2, h / 2), (50, y1 - y0, h), label), PLASTER)


def wall_y(y, x0, x1, label, h=400):
    """Wall running along X at a fixed Y"""
    return paint(box(((x0 + x1) / 2, y, h / 2), (x1 - x0, 50, h), label), PLASTER)


def tower(x, y, top, label, size=400):
    return paint(box((x, y, top / 2), (size, size, top), label), LATERITE)


# ---------------------------------------------------------------- art kit (Content/Environment, Content/Ananse/Art)
# Every kit helper falls back to the grey-box shape if the art asset is missing from this copy.
SHR = "/Game/Environment/Shared/"
VIL = "/Game/Environment/Village/"


def kit(path):
    full = path if "." in path.split("/")[-1] else path + "." + path.split("/")[-1]
    if not unreal.EditorAssetLibrary.does_asset_exist(full.split(".")[0]):
        return None
    return unreal.EditorAssetLibrary.load_asset(full)


def kit_mat(name):
    return kit(SHR + name) or kit(VIL + name)


PLASTER = kit_mat("M_SHR_MudPlaster")
LATERITE = kit_mat("M_SHR_Laterite")


def piece(mesh, loc, yaw=0, label=None, scale=(1, 1, 1), collide=True):
    """Kit mesh (pivot at its foot) as a StaticMeshActor; returns None if the mesh is missing"""
    m = kit(mesh) if isinstance(mesh, str) else mesh
    if not m:
        return None
    a = spawn(unreal.StaticMeshActor, loc, (0, yaw, 0), label)
    a.static_mesh_component.set_static_mesh(m)
    a.set_actor_scale3d(unreal.Vector(*scale))
    if not collide:
        a.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    return a


def paint(actor, mat):
    if actor and mat:
        actor.static_mesh_component.set_material(0, mat)
    return actor


def hut(x, y, label):
    """A 4 x 4 m Asante house from the kit: plastered walls with a red base, a doorway, a hipped thatch roof.
    (x, y) is the centre; the doorway faces the middle of the compound (y = 0)."""
    x0, y0 = x - 200, y - 200
    walls = [
        # (mesh, location, yaw): kit walls span x 0..33, y -400..0 at yaw 0 (and x 0..400, y 0..33 at yaw 90)
        (SHR + "SM_SHR_Wall_4m_RedBase", (x0, y0 + 400, 0), 0),          # west
        (SHR + "SM_SHR_Wall_4m_Relief", (x0 + 367, y0 + 400, 0), 0),     # east
    ]
    front_y, back_y = (y0, y0 + 367) if y > 0 else (y0 + 367, y0)
    walls.append((SHR + "SM_SHR_Wall_4m_RedBase", (x0, back_y, 0), 90))
    walls.append((SHR + "SM_SHR_Doorway_2m", (x0 + 100, front_y, 0), 90))
    walls.append((SHR + "SM_SHR_Wall_1m_RedBase", (x0, front_y, 0), 90))
    walls.append((SHR + "SM_SHR_Wall_1m_RedBase", (x0 + 300, front_y, 0), 90))
    placed = [piece(m, l, yaw, "%s_Wall%d" % (label, i)) for i, (m, l, yaw) in enumerate(walls)]
    roof = piece(SHR + "SM_SHR_ThatchRoof_Hip_4x4", (x0, y0 + 400, 120), 0, label + "_Roof")
    if all(placed) and roof:
        return
    for a in placed + [roof]:
        if a:
            a.destroy_actor()
    box((x, y, 150), (400, 400, 300), label)
    cone = spawn(unreal.StaticMeshActor, (x, y, 400), label=label + "_Roof")
    cone.static_mesh_component.set_static_mesh(CONE)
    cone.set_actor_scale3d(unreal.Vector(5.0, 5.0, 2.0))


def earth(x0, x1, y0, y1, label, top=0):
    """Beaten-earth kit tiles (4 x 4 m) over a floor area, laid just above the grey floor"""
    tile = kit(SHR + "SM_SHR_Floor_BeatenEarth_4x4")
    if not tile:
        return
    bb = tile.get_bounding_box()
    sx, sy = bb.max.x - bb.min.x, bb.max.y - bb.min.y
    n = 0
    x = x0
    while x < x1 - 1:
        y = y0
        while y < y1 - 1:
            # scale the last row/column down so tiles stop at the floor's edge
            fx, fy = min(1.0, (x1 - x) / sx), min(1.0, (y1 - y) / sy)
            loc = (x - bb.min.x * fx, y - bb.min.y * fy, top - bb.max.z + 0.5)
            piece(tile, loc, 0, "%s_Earth_%d" % (label, n), scale=(fx, fy, 1), collide=False)
            n += 1
            y += sy
        x += sx


def hook_post(x, y, ground, top, label):
    """Silk-anchor hook post standing on the ground, reaching up to the glowing anchor (no collision)"""
    post = kit(SHR + "SM_SHR_SilkAnchor_HookPost")
    if post:
        h = post.get_bounding_box().max.z
        piece(post, (x, y, ground), 0, label, scale=(1, 1, max(1.0, (top - ground) / h)), collide=False)


def text(s):
    return unreal.Text(s)


def story(loc, extent, style, title, body, duration, label, end=False, objective="", area=""):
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
    t.set_editor_property("end_of_demo", end)
    return t


def trail(points, label, color=None):
    """Glowing waypoint orbs along the way on"""
    for i, (x, y) in enumerate(points):
        m = spawn(cls("AnanseTrailMarker"), (x, y, 150), label="%s_%d" % (label, i))
        if color:
            m.set_editor_property("color", color)


def shrine(x, y, label, extent):
    s = spawn(cls("AnanseShrine"), (x, y, 0), label=label)
    s.set_trigger_extent(unreal.Vector(*extent))   # spans the route: nobody walks past
    return s


CARD = unreal.AnanseStoryStyle.CARD
PROMPT = unreal.AnanseStoryStyle.PROMPT
GHOST = cls("AnanseHungryGhost")


def gate_in_wall(x, label, y0=-600, y1=600, gap=200):
    """Wall across the way at X with a 4 m gate in the middle"""
    wall_x(x, y0, -gap, label + "_WallS")
    wall_x(x, gap, y1, label + "_WallN")
    return spawn(cls("AnanseGate"), (x, 0, 200), label=label)


# ---------------------------------------------------------------- lighting (dusk)
sun = spawn(unreal.DirectionalLight, (0, 0, 1000), (-14, 215, 0), "Sun_Dusk")
sun.light_component.set_editor_property("atmosphere_sun_light", True)
sun.light_component.set_intensity(5.0)
sun.light_component.set_light_color(unreal.LinearColor(1.0, 0.62, 0.38, 1.0))
assert sun.get_actor_rotation().pitch < -5, "sun must point down"
spawn(unreal.SkyAtmosphere, (0, 0, 0), label="SkyAtmosphere")
sky = spawn(unreal.SkyLight, (0, 0, 500), label="SkyLight")
sky.light_component.set_editor_property("real_time_capture", True)
sky.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
spawn(unreal.ExponentialHeightFog, (0, 0, 0), label="Fog")

# ---------------------------------------------------------------- A: village compound
floor(-600, 3000, -1500, 1500, "Village_Floor")
wall_x(-600, -1500, 1500, "Village_WallW")
wall_y(-1500, -600, 3000, "Village_WallS")
wall_y(1500, -600, 3000, "Village_WallN")
wall_x(3000, -1500, -600, "Village_WallE_S")
wall_x(3000, 600, 1500, "Village_WallE_N")
hut(-250, 900, "Hut_Ananse")
for i, (x, y) in enumerate([(700, 1000), (900, -1000), (1700, 1050), (2300, -950)]):
    hut(x, y, "Hut_%d" % i)

earth(-600, 3000, -1500, 1500, "Village")
# Courtyard life, kept off the walking line (y -350..450)
piece(VIL + "SM_VIL_CookingHearth", (150, 650, 0), 0, "Prop_Hearth")
piece(VIL + "SM_VIL_ClayPot_E", (-50, 600, 0), 0, "Prop_WaterPot")
piece(VIL + "SM_VIL_Stool_A", (260, 560, 0), 30, "Prop_Stool_0")
piece(VIL + "SM_VIL_Stool_B", (60, 820, 0), -20, "Prop_Stool_1")
piece(VIL + "SM_VIL_MortarPestle", (380, 700, 0), 0, "Prop_Mortar")
piece(VIL + "SM_VIL_Loom", (900, -620, 0), 0, "Prop_Loom")
piece(VIL + "SM_VIL_DryingRack", (1350, -1250, 0), 90, "Prop_DryingRack")
piece(VIL + "SM_VIL_Basket", (1100, -700, 0), 0, "Prop_Basket_0")
piece(VIL + "SM_VIL_Calabash", (1180, -760, 0), 0, "Prop_Calabash")
for i, (x, y, m) in enumerate([(650, 650, "C"), (720, 600, "A"), (1650, 700, "D"), (1720, 640, "B"), (2250, -620, "C"), (2330, -680, "F")]):
    piece(VIL + "SM_VIL_ClayPot_" + m, (x, y, 0), i * 40, "Prop_Pot_%d" % i)
piece(VIL + "SM_VIL_GoatPenFence_4m", (2000, 1450, 0), 90, "Prop_GoatPen")
ntikuma = spawn(cls("AnanseStoryFigure"), (250, 560, 0), (0, 230, 0), "Ntikuma")   # Ananse's son, by the hearth
ntikuma.set_editor_property("figure", unreal.AnanseFigureKind.NTIKUMA)
# Ananse's mother, Okonore Yaa, and old Ya Nsia by the hearth
okonore = spawn(cls("AnanseStoryFigure"), (420, 760, 0), (0, 235, 0), "OkonoreYaa")
okonore.set_editor_property("figure", unreal.AnanseFigureKind.OKONORE_YAA)
yansia = spawn(cls("AnanseStoryFigure"), (90, 780, 0), (0, 260, 0), "YaNsia")
yansia.set_editor_property("figure", unreal.AnanseFigureKind.YA_NSIA)

spawn(unreal.PlayerStart, (0, 0, 100), (0, 0, 0), "PlayerStart")
story((80, 0, 150), (120, 1400, 300), CARD, "The compound of Kweku Ananse",
      "Dusk settles over the village. From the funeral ground beyond the path comes the sound of a drum no living hand is beating.", 6.0, "Story_Intro",
      objective="Leave the compound - follow the silk lights east to the gap in the wall", area="Ananse's Compound")
story((450, 0, 150), (100, 1400, 300), PROMPT, "",
      "Move: left stick / WASD.  Camera: right stick / mouse.  Jump: Cross / Space.", 6.0, "Tutorial_Move")
story((1150, 0, 150), (100, 1400, 300), PROMPT, "",
      "A training post. Lock on: R3 (press the right stick) / Tab.  Switch target: D-pad / Q E.  Strike: Square / left click.", 8.0, "Tutorial_LockOn")
spawn(cls("AnanseTrainingDummy"), (1500, 0, 100), (0, 180, 0), "Village_TrainingPost")
story((1800, 0, 150), (100, 1400, 300), PROMPT, "",
      "Throw your staff: R2 / right click - it pins what it hits.  Call it back: R1 / R - it strikes on the way.", 8.0, "Tutorial_Staff")
story((2450, 0, 150), (100, 1400, 300), PROMPT, "",
      "Slip an attack: Circle / Option.  Silk Pull: L1 / F.  Hits drain Composure - when an enemy shows BROKEN, Twist it: Triangle / V.", 9.0, "Tutorial_Combat")
shrine(2700, -380, "Shrine_Village", (180, 1500, 300))
trail([(400, 250), (1000, 250), (1900, 250), (2500, 0), (2950, 0)], "Trail_Village")
# Landmark: the village drum tower by the way out
paint(box((2550, 1150, 600), (300, 300, 1200), "Landmark_DrumTower", mesh=CYL), PLASTER)
roof = spawn(unreal.StaticMeshActor, (2550, 1150, 1300), label="Landmark_DrumTower_Roof")
roof.static_mesh_component.set_static_mesh(CONE)
roof.set_actor_scale3d(unreal.Vector(4.0, 4.0, 2.0))
paint(roof, kit_mat("M_SHR_Thatch"))
piece(VIL + "SM_VIL_TalkingDrum_Stand", (2300, 1000, 0), -60, "Prop_TalkingDrums")

# ---------------------------------------------------------------- B: the path
floor(3000, 7000, -600, 600, "Path_Floor")
story((3150, 0, 150), (100, 600, 300), PROMPT, "", "", 1.0, "Story_PathEntry",
      objective="Clear the hungry ghosts on the path", area="The Village Lanes")
# Landmark: a stone arch over the start of the path
paint(box((3250, -520, 300), (120, 120, 600), "Landmark_Arch_S"), LATERITE)
paint(box((3250, 520, 300), (120, 120, 600), "Landmark_Arch_N"), LATERITE)
paint(box((3250, 0, 660), (160, 1200, 120), "Landmark_Arch_Top"), LATERITE)
trail([(3600, 0), (4500, 0), (5300, 0), (5650, -100)], "Trail_Path")
earth(3000, 7000, -600, 600, "Path")
piece(VIL + "SM_VIL_MarketStall", (4550, -470, 0), 90, "Prop_MarketStall_0")
piece(VIL + "SM_VIL_MarketStall", (6100, 480, 0), -90, "Prop_MarketStall_1")
for i, (x, y, m) in enumerate([(3500, 540, "B"), (3570, 500, "A"), (4800, 540, "D"), (6650, -540, "C")]):
    piece(VIL + "SM_VIL_ClayPot_" + m, (x, y, 0), i * 55, "Prop_LanePot_%d" % i)
piece(VIL + "SM_VIL_Basket", (4350, -540, 0), 0, "Prop_LaneBasket")
piece(VIL + "SM_VIL_Stool_C", (4700, -330, 0), 15, "Prop_LaneStool")
wall_y(-650, 3000, 7000, "Path_WallS")
wall_y(650, 3000, 7000, "Path_WallN")
spawn(GHOST, (3900, -250, 100), (0, 180, 0), "Path_Ghost_0")
spawn(GHOST, (4100, 250, 100), (0, 180, 0), "Path_Ghost_1")
spawn(GHOST, (5000, -300, 100), (0, 180, 0), "Path_Ghost_2")
spawn(GHOST, (5250, 300, 100), (0, 180, 0), "Path_Ghost_3")
spawn(cls("AnanseExplosivePot"), (5100, 0, 45), label="Path_Pot")

# Lever puzzle: the lever sits on a high ledge behind a parapet (not visible from the path);
# zip up with the silk anchor, then pull the lever to open the gate
tower(5900, 375, 500, "Puzzle_Ledge", size=450)  # ledge top at z=500, y 150..600
paint(box((5900, 165, 600), (450, 30, 200), "Puzzle_Parapet"), LATERITE)
lever = spawn(cls("AnanseSilkLever"), (5900, 500, 500), (0, 180, 0), "Puzzle_Lever")
# Anchor hangs high over the ledge's path-side edge so it can be seen from the path; landing on the ledge
puzzle_anchor = spawn(cls("AnanseSilkAnchor"), (5900, 180, 1050), label="Puzzle_Anchor")
puzzle_anchor.set_landing_offset(unreal.Vector(0, 120, -550))
hook_post(5900, 180, 500, 1050, "Puzzle_AnchorPost")
story((5550, 0, 150), (100, 600, 300), PROMPT, "",
      "The red gate is shut. The yellow lever is up on the ledge. Near the glowing white anchor, press L1 / F to zip up - then L1 / F again by the lever.", 12.0, "Tutorial_Puzzle",
      objective="Zip up to the ledge (L1 / F by the white anchor), then pull the yellow lever (L1 / F)")
path_gate = gate_in_wall(6400, "Path_Gate")
lever.set_editor_property("linked_gate", path_gate)
shrine(6750, -400, "Shrine_Path", (160, 700, 300))
trail([(6500, 0), (6900, 0)], "Trail_Gate")

# ---------------------------------------------------------------- C: Grave-Keeper arena
floor(7000, 9200, -1100, 1100, "Wraith_Floor")
wall_y(-1100, 7000, 9200, "Wraith_WallS")
wall_y(1100, 7000, 9200, "Wraith_WallN")
wall_x(7000, -1100, -600, "Wraith_WallW_S")
wall_x(7000, 600, 1100, "Wraith_WallW_N")
for i, (x, y) in enumerate([(7700, -600), (7700, 600), (8700, -600), (8700, 600)]):
    box((x, y, 150), (120, 120, 300), "Wraith_Grave_%d" % i, mesh=CYL)
earth(7000, 9200, -1100, 1100, "Wraith")
for i, (x, y) in enumerate([(7700, -600), (7700, 600), (8700, -600), (8700, 600)]):
    piece(VIL + "SM_VIL_GraveMound_" + "ABCA"[i], (x, y + (-220 if y < 0 else 220), 0), 0, "Prop_WraithMound_%d" % i)
piece(VIL + "SM_VIL_BrokenPotSet", (7300, 900, 0), 0, "Prop_WraithPots_0")
piece(VIL + "SM_VIL_BrokenPotSet", (9000, -900, 0), 120, "Prop_WraithPots_1")
wraith = spawn(cls("AnanseGraveKeeper"), (8400, 0, 150), (0, 180, 0), "GraveKeeper")
story((7250, 0, 150), (100, 600, 300), CARD, "The Grave-Keeper",
      "A keeper of the dead bars the way: the graves have woken, and it wants no spider among them.\nWhen it rears up for its Grave Slam, slip it (Circle / Option).", 6.0, "Story_GraveKeeper",
      objective="Defeat the Grave-Keeper - slip its Grave Slam (Circle / Option)", area="The Village Shrine")
# Landmark: a tall grave obelisk
paint(box((8100, -880, 750), (180, 180, 1500), "Landmark_Obelisk"), LATERITE)
wraith_gate = gate_in_wall(9200, "Wraith_Gate", y0=-1100, y1=1100)
wraith_gate.set_editor_property("open_when_defeated", [wraith])
shrine(9500, -200, "Shrine_Wraith", (160, 1200, 300))

# ---------------------------------------------------------------- D: funeral-ground gauntlet
floor(9200, 12600, -700, 1500, "Gauntlet_Floor")   # the south edge (y=-700) is a ledge over the pit
wall_y(1500, 9200, 12600, "Gauntlet_WallN")
pit = spawn(cls("AnanseKillVolume"), (10900, -1100, -700), label="Gauntlet_Pit")
pit.set_extent(unreal.Vector(1700, 400, 300))
for i, (x, y) in enumerate([(10300, 650), (11000, -350), (11700, 950)]):
    spawn(cls("AnanseExplosivePot"), (x, y, 45), label="Gauntlet_Pot_%d" % i)
spawner = spawn(cls("AnanseWaveSpawner"), (9850, 400, 150), label="Gauntlet_Waves")
spawner.set_extent(unreal.Vector(150, 1100, 300))
spawner.add_wave([unreal.Vector(1100, 0, 0), unreal.Vector(1400, -600, 0), unreal.Vector(1400, 700, 0)])
spawner.add_wave([unreal.Vector(1900, 300, 0), unreal.Vector(2100, -500, 0), unreal.Vector(2300, 900, 0)])
story((9700, 400, 150), (100, 1100, 300), CARD, "The funeral ground",
      "Owuo's wraiths pour into the funeral ground. Hold it - the pots of palm oil and the edge of the pit are your friends.", 6.0, "Story_Gauntlet",
      objective="Survive both waves of ghosts - pots and the pit edge help", area="The Funeral Ground")
earth(9200, 12600, -700, 1500, "Gauntlet")
piece(VIL + "SM_VIL_FuneralCanopy_6m", (10600, 1100, 0), 0, "Prop_FuneralCanopy", collide=False)
piece(VIL + "SM_VIL_FuneralBier", (10600, 1150, 0), 0, "Prop_FuneralBier")
piece(VIL + "SM_VIL_TalkingDrum_Stand", (10150, 1250, 0), 30, "Prop_FuneralDrums_0")
piece(VIL + "SM_VIL_TalkingDrum_Stand", (11050, 1250, 0), -30, "Prop_FuneralDrums_1")
for i, (x, y) in enumerate([(9700, 1300), (12000, 1250), (12300, 1250)]):
    piece(VIL + "SM_VIL_GraveMound_" + "ABC"[i], (x, y, 0), 0, "Prop_FuneralMound_%d" % i)
# Landmark: a great dead silk-cotton tree
paint(box((11200, 1250, 900), (260, 260, 1800), "Landmark_DeadTree", mesh=CYL), kit_mat("M_SHR_DarkWood"))
trail([(10200, 400), (11200, 400), (12200, 400), (12550, 400)], "Trail_Gauntlet")
wall_x(12600, -700, 100, "Gauntlet_WallE_S")
wall_x(12600, 700, 1500, "Gauntlet_WallE_N")
gauntlet_gate = spawn(cls("AnanseGate"), (12600, 400, 200), label="Gauntlet_Gate")
spawner.set_editor_property("linked_gate", gauntlet_gate)

# ---------------------------------------------------------------- E: the herald, the climb, the end
floor(12600, 13700, -300, 1100, "End_Floor")
earth(12600, 13700, -300, 1100, "End")
# A shrine (full heal) before the herald's arena, as before every boss
shrine(12750, -150, "Shrine_Herald", (120, 700, 300))
story((12950, 400, 150), (100, 700, 300), CARD, "Owuo's herald",
      "Drums sound from the sky road. Owuo, Death himself, has sent his herald for Ntikuma.\nStand your ground.", 6.0, "Story_Herald",
      objective="Stand against Owuo's herald", area="The Sky Road")
# The Prologue boss: a short fight Ananse can't win - the herald takes Ntikuma (AAnanseOwuoHerald)
spawn(cls("AnanseOwuoHerald"), (13350, 500, 130), (0, 200, 0), "OwuoHerald")
taken = spawn(cls("AnanseStoryFigure"), (13450, 900, 0), (0, 200, 0), "Ntikuma_Taken")
taken.set_editor_property("figure", unreal.AnanseFigureKind.NTIKUMA)
# Owuo himself, hidden until his herald takes the boy
owuo = spawn(cls("AnanseStoryFigure"), (13650, 850, 0), (0, 205, 0), "Owuo")
owuo.set_editor_property("figure", unreal.AnanseFigureKind.OWUO)
climb = [(13450, 400, 500), (13950, 800, 1000), (14450, 400, 1500), (14950, 0, 2000)]
for i, (x, y, top) in enumerate(climb):
    tower(x, y, top, "Climb_Tower_%d" % i)
    # Anchor hangs over the tower's near (west) edge so the tower top doesn't hide it; land on the centre
    anchor = spawn(cls("AnanseSilkAnchor"), (x - 170, y, top + 500), label="Climb_Anchor_%d" % i)
    anchor.set_landing_offset(unreal.Vector(170, 0, -500))
    hook_post(x - 170, y, top, top + 500, "Climb_AnchorPost_%d" % i)
end = story((14950, 0, top + 150), (180, 180, 200), CARD, "Gate of the Sky Court",
      "At the top of the thread waits Nyame, the Sky God, keeper of every story. Ananse has come to bargain for his son.", 5.0, "Story_End")
end.set_editor_property("next_level", "Lvl_Act1_Tano")   # on to Act I

# ---------------------------------------------------------------- safety net
safety = spawn(cls("AnanseKillVolume"), (7000, 0, -2500), label="KillVolume_Safety")
safety.set_extent(unreal.Vector(12000, 6000, 300))
safety.set_editor_property("twist_hazard", False)


# ---------------------------------------------------------------- post-process: fixed exposure, soft bloom
# Auto exposure lifted dark skin and cloth against the bright ground; the models have baked shading, so a
# fixed exposure keeps them solid. EV100 picked from Ananse.ExposureSweep screenshots (these maps are lit low:
# sun intensity 7, so the values are near 0, not the 10-11 of physically lit scenes). Bloom low, local exposure off (contrast scales 1).
ppv = spawn(unreal.PostProcessVolume, (0, 0, 0), label="PostProcess_Look")
ppv.set_editor_property("unbound", True)
pps = ppv.get_editor_property("settings")
for prop, val in (("auto_exposure_min_brightness", -1.5), ("auto_exposure_max_brightness", -1.5),
                  ("auto_exposure_bias", 0.0), ("bloom_intensity", 0.35),
                  ("local_exposure_highlight_contrast_scale", 1.0), ("local_exposure_shadow_contrast_scale", 1.0)):
    pps.set_editor_property("override_" + prop, True)
    pps.set_editor_property(prop, val)
ppv.set_editor_property("settings", pps)

ws = unreal.EditorLevelLibrary.get_editor_world().get_world_settings()
ws.set_editor_property("default_game_mode", cls("AnanseGameMode"))

unreal.log("ANANSEMAP saved %s" % les.save_current_level())
