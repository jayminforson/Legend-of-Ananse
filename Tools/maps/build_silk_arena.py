"""
Builds /Game/Ananse/Maps/Lvl_SilkArena_Test from scratch (grey box, engine shapes only).

Run headless from the repo root (delete the old .umap first; the editor won't replace its startup map):
  rm Content/Ananse/Maps/Lvl_SilkArena_Test.umap
  "<UE_5.7>/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$PWD/Ananse.uproject" \
      -run=pythonscript -script="$PWD/Tools/maps/build_silk_arena.py" -unattended -nullrhi
"""
import unreal

MAP = "/Game/Ananse/Maps/Lvl_SilkArena_Test"
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

if unreal.EditorAssetLibrary.does_asset_exist(MAP):
    unreal.EditorAssetLibrary.delete_asset(MAP)
unreal.log("ANANSEMAP new_level %s" % les.new_level(MAP, False))

def cls(name):
    return unreal.load_class(None, "/Script/Ananse." + name)

def spawn(c, loc, rot=(0, 0, 0), label=None):
    """rot is (pitch, yaw, roll) in degrees. unreal.Rotator's positional order is (roll, pitch, yaw),
    so always pass it by name - passing it positionally pointed the sun below the horizon (black map)."""
    pitch, yaw, roll = rot
    a = eas.spawn_actor_from_class(c, unreal.Vector(*loc), unreal.Rotator(pitch=pitch, yaw=yaw, roll=roll))
    if label:
        a.set_actor_label(label)
    return a

def box(center, size, label):
    """Axis-aligned block from engine Cube (100 cm). size in cm"""
    a = spawn(unreal.StaticMeshActor, center, label=label)
    a.static_mesh_component.set_static_mesh(unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Cube.Cube"))
    a.set_actor_scale3d(unreal.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0))
    return a

def pillar(x, y, label):
    a = spawn(unreal.StaticMeshActor, (x, y, 200), label=label)
    a.static_mesh_component.set_static_mesh(unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Cylinder.Cylinder"))
    a.set_actor_scale3d(unreal.Vector(1.2, 1.2, 4))

# Floors (top at z=0): main floor x -2000..1000, a 6 m pit, far ledge x 1600..2400
box((-500, 0, -50), (3000, 4000, 100), "Floor_Main")
box((2000, 0, -50), (800, 4000, 100), "Floor_FarLedge")

# Outer walls, with a 4 m doorway in the west wall closed by a gate
box((-2000, -1100, 150), (50, 1800, 300), "Wall_West_S")
box((-2000, 1100, 150), (50, 1800, 300), "Wall_West_N")
box((2400, 0, 150), (50, 4000, 300), "Wall_East")
box((200, 2000, 150), (4400, 50, 300), "Wall_North")
box((200, -2000, 150), (4400, 50, 300), "Wall_South")

# Raised platform (top at z=400) with a silk anchor above it
box((0, 1500, 200), (800, 800, 400), "RaisedPlatform")
pillar(-1000, 1000, "Pillar_0")
pillar(-1000, -1200, "Pillar_1")

# Lighting
sun = spawn(unreal.DirectionalLight, (0, 0, 1000), (-45, 30, 0), "Sun")
sun.light_component.set_editor_property("atmosphere_sun_light", True)
sun.light_component.set_intensity(8.0)
assert sun.get_actor_rotation().pitch < -10, "sun must point down (negative pitch)"
spawn(unreal.SkyAtmosphere, (0, 0, 0), label="SkyAtmosphere")
sky = spawn(unreal.SkyLight, (0, 0, 500), label="SkyLight")
sky.light_component.set_editor_property("real_time_capture", True)
sky.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
spawn(unreal.ExponentialHeightFog, (0, 0, 0), label="Fog")

spawn(unreal.PlayerStart, (-400, 0, 100), (0, 0, 0), "PlayerStart")

# Training dummies on the main floor, and one on the far ledge by the pit
dummy = cls("AnanseTrainingDummy")
for i, (x, y) in enumerate([(500, -350), (650, 0), (500, 350)]):
    spawn(dummy, (x, y, 100), (0, 180, 0), "TrainingDummy_%d" % i)
spawn(dummy, (1750, 0, 100), (0, 180, 0), "TrainingDummy_Ledge")
attacker = spawn(dummy, (-500, -1200, 100), (0, 90, 0), "TrainingDummy_Attacker")
attacker.set_editor_property("attacks", True)

# Hungry ghosts (west side of the arena) and explosive pots
ghost = cls("AnanseHungryGhost")
for i, (x, y) in enumerate([(-1300, 700), (-1600, 1600), (-1100, 1650)]):
    spawn(ghost, (x, y, 100), (0, 0, 0), "HungryGhost_%d" % i)
spawn(cls("AnanseExplosivePot"), (-1600, 1300, 45), label="ExplosivePot_0")
spawn(cls("AnanseExplosivePot"), (-900, 400, 45), label="ExplosivePot_1")

# Silk anchors (landing point is 400 cm below each anchor by default)
spawn(cls("AnanseSilkAnchor"), (0, 1500, 800), label="SilkAnchor_Platform")
spawn(cls("AnanseSilkAnchor"), (2000, -900, 400), label="SilkAnchor_FarLedge")

# Gate in the west doorway (mesh is centred: z=200 puts its base on the floor) and its lever
gate = spawn(cls("AnanseGate"), (-2000, 0, 200), label="Gate_West")
lever = spawn(cls("AnanseSilkLever"), (-1600, -600, 0), (0, 0, 0), "SilkLever_Gate")
lever.set_editor_property("linked_gate", gate)

# Anything that falls below the arena is caught here
pit = spawn(cls("AnanseKillVolume"), (1300, 0, -600), label="KillVolume_Pit")
pit.set_extent(unreal.Vector(300, 2000, 300))
safety = spawn(cls("AnanseKillVolume"), (0, 0, -2000), label="KillVolume_Safety")
safety.set_extent(unreal.Vector(8000, 8000, 300))
safety.set_editor_property("twist_hazard", False)

# Map uses the C++ game mode, independent of template Blueprints
ws = unreal.EditorLevelLibrary.get_editor_world().get_world_settings()
ws.set_editor_property("default_game_mode", cls("AnanseGameMode"))

unreal.log("ANANSEMAP saved %s" % les.save_current_level())
