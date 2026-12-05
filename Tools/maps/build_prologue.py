"""
Builds /Game/Ananse/Maps/Lvl_Prologue: the Prologue in grey box (engine shapes only).

  A  Village compound at dusk: Ananse's hut, tutorial prompts (move, lock-on, staff, slip/silk), shrine.
  B  Path to the funeral ground: two hungry-ghost fights, a silk-anchor + lever puzzle opening a gate, shrine.
  C  Grave-Keeper Wraith arena (elite, boss bar); the exit gate opens when it falls; shrine.
  D  Funeral-ground gauntlet: two waves of ghosts, explosive pots, a ledge over a pit.
  E  Story beat (Owuo's herald takes Ntikuma), silk-thread climb up an anchor chain, end card.

Story text is placeholder, marked [TODO story] for Jaymin.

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
    return box((x, (y0 + y1) / 2, h / 2), (50, y1 - y0, h), label)


def wall_y(y, x0, x1, label, h=400):
    """Wall running along X at a fixed Y"""
    return box(((x0 + x1) / 2, y, h / 2), (x1 - x0, 50, h), label)


def tower(x, y, top, label, size=400):
    return box((x, y, top / 2), (size, size, top), label)


def hut(x, y, label):
    box((x, y, 150), (400, 400, 300), label)
    roof = spawn(unreal.StaticMeshActor, (x, y, 400), label=label + "_Roof")
    roof.static_mesh_component.set_static_mesh(CONE)
    roof.set_actor_scale3d(unreal.Vector(5.0, 5.0, 2.0))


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

spawn(unreal.PlayerStart, (0, 0, 100), (0, 0, 0), "PlayerStart")
story((80, 0, 150), (120, 1400, 300), CARD, "The compound of Kweku Ananse",
      "[TODO story] Dusk settles over the village. Something is wrong at the funeral ground beyond the path.", 6.0, "Story_Intro",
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
box((2550, 1150, 600), (300, 300, 1200), "Landmark_DrumTower", mesh=CYL)
roof = spawn(unreal.StaticMeshActor, (2550, 1150, 1300), label="Landmark_DrumTower_Roof")
roof.static_mesh_component.set_static_mesh(CONE)
roof.set_actor_scale3d(unreal.Vector(4.0, 4.0, 2.0))

# ---------------------------------------------------------------- B: the path
floor(3000, 7000, -600, 600, "Path_Floor")
story((3150, 0, 150), (100, 600, 300), PROMPT, "", "", 1.0, "Story_PathEntry",
      objective="Clear the hungry ghosts on the path", area="The Village Lanes")
# Landmark: a stone arch over the start of the path
box((3250, -520, 300), (120, 120, 600), "Landmark_Arch_S")
box((3250, 520, 300), (120, 120, 600), "Landmark_Arch_N")
box((3250, 0, 660), (160, 1200, 120), "Landmark_Arch_Top")
trail([(3600, 0), (4500, 0), (5300, 0), (5650, -100)], "Trail_Path")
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
box((5900, 165, 600), (450, 30, 200), "Puzzle_Parapet")
lever = spawn(cls("AnanseSilkLever"), (5900, 500, 500), (0, 180, 0), "Puzzle_Lever")
# Anchor hangs high over the ledge's path-side edge so it can be seen from the path; landing on the ledge
puzzle_anchor = spawn(cls("AnanseSilkAnchor"), (5900, 180, 1050), label="Puzzle_Anchor")
puzzle_anchor.set_landing_offset(unreal.Vector(0, 120, -550))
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
wraith = spawn(cls("AnanseGraveKeeper"), (8400, 0, 150), (0, 180, 0), "GraveKeeper")
story((7250, 0, 150), (100, 600, 300), CARD, "The Grave-Keeper",
      "[TODO story] A keeper of the dead bars the way to the funeral ground.\nWhen it rears up for its Grave Slam, slip it (Circle / Option).", 6.0, "Story_GraveKeeper",
      objective="Defeat the Grave-Keeper - slip its Grave Slam (Circle / Option)", area="The Village Shrine")
# Landmark: a tall grave obelisk
box((8100, -880, 750), (180, 180, 1500), "Landmark_Obelisk")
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
      "[TODO story] The restless dead gather. The pots of palm oil and the edge of the pit are your friends.", 6.0, "Story_Gauntlet",
      objective="Survive both waves of ghosts - pots and the pit edge help", area="The Funeral Ground")
# Landmark: a great dead silk-cotton tree
box((11200, 1250, 900), (260, 260, 1800), "Landmark_DeadTree", mesh=CYL)
trail([(10200, 400), (11200, 400), (12200, 400), (12550, 400)], "Trail_Gauntlet")
wall_x(12600, -700, 100, "Gauntlet_WallE_S")
wall_x(12600, 700, 1500, "Gauntlet_WallE_N")
gauntlet_gate = spawn(cls("AnanseGate"), (12600, 400, 200), label="Gauntlet_Gate")
spawner.set_editor_property("linked_gate", gauntlet_gate)

# ---------------------------------------------------------------- E: the herald, the climb, the end
floor(12600, 13700, -300, 1100, "End_Floor")
story((12800, 400, 150), (120, 700, 300), CARD, "Owuo's herald takes Ntikuma",
      "[TODO story] Placeholder: Death's herald seizes Ananse's son Ntikuma and carries him up into the sky.\nFollow the thread.", 7.0, "Story_Herald",
      objective="Climb the silk thread: L1 / F by each glowing white anchor", area="The Sky Road")
story((13050, 400, 150), (100, 700, 300), PROMPT, "",
      "Climb the silk thread: by each glowing white anchor, press L1 / F to zip up.", 8.0, "Tutorial_Climb")
climb = [(13450, 400, 500), (13950, 800, 1000), (14450, 400, 1500), (14950, 0, 2000)]
for i, (x, y, top) in enumerate(climb):
    tower(x, y, top, "Climb_Tower_%d" % i)
    # Anchor hangs over the tower's near (west) edge so the tower top doesn't hide it; land on the centre
    anchor = spawn(cls("AnanseSilkAnchor"), (x - 170, y, top + 500), label="Climb_Anchor_%d" % i)
    anchor.set_landing_offset(unreal.Vector(170, 0, -500))
end = story((14950, 0, top + 150), (180, 180, 200), CARD, "Gate of the Sky Court",
      "[TODO story] Ananse climbs after his son, into the realm of the Sky God.", 5.0, "Story_End")
end.set_editor_property("next_level", "Lvl_Act1_Tano")   # on to Act I

# ---------------------------------------------------------------- safety net
safety = spawn(cls("AnanseKillVolume"), (7000, 0, -2500), label="KillVolume_Safety")
safety.set_extent(unreal.Vector(12000, 6000, 300))
safety.set_editor_property("twist_hazard", False)

ws = unreal.EditorLevelLibrary.get_editor_world().get_world_settings()
ws.set_editor_property("default_game_mode", cls("AnanseGameMode"))

unreal.log("ANANSEMAP saved %s" % les.save_current_level())
