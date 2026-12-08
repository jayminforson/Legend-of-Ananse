# Import the Kaggle-generated creatures: brood + river spirit onto SK_Mannequin, Onini with its own skeleton and
# animations, and the Onini body segment for spline meshes. Quits when done.
import os, unreal
SRC = os.path.expanduser("~/Desktop/Legend of Ananse/ArtSource/export")
log = lambda m: unreal.log_warning("CR " + str(m))
for d in ("/Game/Ananse/Art/Characters/OniniBrood", "/Game/Ananse/Art/Characters/RiverSpirit", "/Game/Ananse/Art/Characters/Onini"):
    if unreal.EditorAssetLibrary.does_directory_exist(d):
        unreal.EditorAssetLibrary.delete_directory(d)
manny = unreal.load_asset("/Game/Characters/Mannequins/Meshes/SK_Mannequin")
tasks = []

def skel_task(fbx, dest, name, skeleton=None, anims=False):
    ui = unreal.FbxImportUI()
    ui.import_mesh = True; ui.import_as_skeletal = True; ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
    ui.import_materials = True; ui.import_textures = True; ui.create_physics_asset = True
    ui.import_animations = anims
    if skeleton:
        ui.skeleton = skeleton
    t = unreal.AssetImportTask(); t.filename = fbx; t.destination_path = dest; t.destination_name = name
    t.automated = True; t.replace_existing = True; t.save = True; t.options = ui
    return t

tasks.append(skel_task(f"{SRC}/SKEL/SKM_OniniBrood.fbx", "/Game/Ananse/Art/Characters/OniniBrood", "SKM_OniniBrood", manny))
tasks.append(skel_task(f"{SRC}/SKEL/SKM_RiverSpirit.fbx", "/Game/Ananse/Art/Characters/RiverSpirit", "SKM_RiverSpirit", manny))
tasks.append(skel_task(f"{SRC}/SKEL/SKM_Onini.fbx", "/Game/Ananse/Art/Characters/Onini", "SKM_Onini", None, anims=True))
ui = unreal.FbxImportUI(); ui.import_mesh = True; ui.import_as_skeletal = False; ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
ui.import_materials = True; ui.import_textures = True
t = unreal.AssetImportTask(); t.filename = f"{SRC}/CHR/SM_Onini_BodySegment.fbx"; t.destination_path = "/Game/Ananse/Art/Characters/Onini"
t.destination_name = "SM_Onini_BodySegment"; t.automated = True; t.replace_existing = True; t.save = True; t.options = ui
tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for t in tasks:
    for p in t.imported_object_paths:
        a = unreal.load_asset(p)
        extra = ""
        if isinstance(a, unreal.SkeletalMesh):
            extra = f" skel={a.skeleton.get_name() if a.skeleton else None} h={a.get_bounds().box_extent.z * 2:.0f}"
        log(f"{p} {type(a).__name__}{extra}")
unreal.EditorAssetLibrary.save_directory("/Game/Ananse/Art/Characters", only_if_is_dirty=True, recursive=True)
log("DONE")
unreal.SystemLibrary.quit_editor()
