"""Hook the art thread's environment sublevels into the playable maps.

Run in the editor (the level edits need it):
  ANANSE_QUIT=1 UnrealEditor Ananse.uproject -ExecutePythonScript="$PWD/Tools/maps/add_art_sublevels.py" -unattended

For each persistent map:
  - adds its art sublevel as Always Loaded (idempotent)
  - hides the grey-box floors in game (their collision and nav stay exactly as they are; nothing moves)
For each art sublevel:
  - art meshes collide with the camera only (or nothing): ground traces, the thrown staff and pawns pass through, so
    art never blocks a play path, the Onini branch, the river or the arena (the grey box keeps all gameplay collision)
  - logs the heaviest meshes (triangles x instances), for the art thread's budget
Logs ARTSUB lines.
"""
import os
import unreal

MAPS = {
    "/Game/Ananse/Maps/Lvl_Prologue": "/Game/Ananse/Maps/Lvl_Prologue_Art",
    "/Game/Ananse/Maps/Lvl_Act1_Tano": "/Game/Ananse/Maps/Lvl_Act1_Art",
}
# Grey-box floors the art terrain covers (labels from Tools/maps/build_*.py). The river bed is not one: the terrain
# doesn't dip with it.
FLOOR_SUFFIX = "_Floor"

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def log(m):
    unreal.log_warning("ARTSUB " + m)


def tris(mesh):
    try:
        return mesh.get_num_triangles(0)
    except Exception:
        return 0


def tidy_art(art_path):
    les.load_level(art_path)
    counts = {}
    blocked = 0
    total = 0
    for a in eas.get_all_level_actors():
        for c in a.get_components_by_class(unreal.StaticMeshComponent):
            total += 1
            # Art is scenery: the grey box carries every gameplay collision. Ground traces (spawns, tests, shrines),
            # the thrown staff and pawns all go through the art; only the camera still collides with it
            if c.get_collision_enabled() != unreal.CollisionEnabled.NO_COLLISION:
                cam = c.get_collision_response_to_channel(unreal.CollisionChannel.ECC_CAMERA)
                if c.get_collision_profile_name() != "Custom" or any(
                        c.get_collision_response_to_channel(ch) != unreal.CollisionResponseType.ECR_IGNORE
                        for ch in (unreal.CollisionChannel.ECC_PAWN, unreal.CollisionChannel.ECC_VISIBILITY,
                                   unreal.CollisionChannel.ECC_WORLD_STATIC, unreal.CollisionChannel.ECC_WORLD_DYNAMIC)):
                    blocked += 1
                c.set_collision_profile_name("NoCollision")
                if cam == unreal.CollisionResponseType.ECR_BLOCK:
                    c.set_collision_enabled(unreal.CollisionEnabled.QUERY_ONLY)
                    c.set_collision_response_to_all_channels(unreal.CollisionResponseType.ECR_IGNORE)
                    c.set_collision_response_to_channel(unreal.CollisionChannel.ECC_CAMERA, unreal.CollisionResponseType.ECR_BLOCK)
            m = c.get_editor_property("static_mesh")
            if m:
                n = 1
                if isinstance(c, unreal.InstancedStaticMeshComponent):
                    n = c.get_instance_count()
                k = m.get_path_name()
                t, i = counts.get(k, (tris(m), 0))
                counts[k] = (t, i + n)
    log("%s: %d mesh components, %d made camera-only / NoCollision" % (art_path, total, blocked))
    heavy = sorted(counts.items(), key=lambda kv: -kv[1][0] * kv[1][1])
    sum_tris = sum(t * i for t, i in counts.values())
    log("%s: %.2fM triangles placed" % (art_path, sum_tris / 1e6))
    for k, (t, i) in heavy[:10]:
        log("HEAVY %s %s %d tris x %d = %.0fk" % (art_path.split("/")[-1], k.split(".")[-1], t, i, t * i / 1e3))
    les.save_current_level()


def hook(map_path, art_path):
    les.load_level(map_path)
    world = unreal.EditorLevelLibrary.get_editor_world()
    names = [l.get_outer().get_path_name().split(".")[0] for l in unreal.EditorLevelUtils.get_levels(world) if l.get_outer()]
    if art_path not in names:
        lvl = unreal.EditorLevelUtils.add_level_to_world(world, art_path, unreal.LevelStreamingAlwaysLoaded)
        log("%s: added %s (%s)" % (map_path, art_path, "ok" if lvl else "FAILED"))
    else:
        log("%s: already has %s" % (map_path, art_path))
    hidden = 0
    for a in eas.get_all_level_actors():
        if a.get_level() and a.get_level().get_outer() and a.get_level().get_outer().get_path_name().split(".")[0] != map_path:
            continue
        if a.get_actor_label().endswith(FLOOR_SUFFIX):
            a.set_actor_hidden_in_game(True)
            hidden += 1
            log("%s: hid %s (collision %s)" % (map_path, a.get_actor_label(), a.get_actor_enable_collision()))
    log("%s: %d grey-box floors hidden in game" % (map_path, hidden))
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)


try:
    for m, art in MAPS.items():
        tidy_art(art)
    for m, art in MAPS.items():
        hook(m, art)
    log("DONE")
finally:
    if os.environ.get("ANANSE_QUIT"):
        unreal.SystemLibrary.quit_editor()
