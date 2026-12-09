# Import the reference-matched cast (Kaggle-generated, skinned to SK_Mannequin), replacing the older models in place.
import os, unreal
log = lambda m: unreal.log_warning("C2 " + str(m))
SRC = os.path.expanduser("~/Desktop/Legend of Ananse/ArtSource/export/SKEL")
manny = unreal.load_asset("/Game/Characters/Mannequins/Meshes/SK_Mannequin")
NAMES = ["Ananse", "Ntikuma", "OkonoreYaa", "YaNsia", "HungryGhost", "OwuoHunter", "GraveKeeper", "OwuoHerald", "Owuo"]
tasks = []
for n in NAMES:
    ui = unreal.FbxImportUI()
    ui.import_mesh = True; ui.import_as_skeletal = True; ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
    ui.import_materials = True; ui.import_textures = True; ui.create_physics_asset = True; ui.import_animations = False
    ui.skeleton = manny
    t = unreal.AssetImportTask(); t.filename = f"{SRC}/SKM_{n}.fbx"; t.destination_path = f"/Game/Ananse/Art/Characters/{n}"
    t.destination_name = f"SKM_{n}"; t.automated = True; t.replace_existing = True; t.save = True; t.options = ui
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for t in tasks:
    for p in t.imported_object_paths:
        a = unreal.load_asset(p)
        if isinstance(a, unreal.SkeletalMesh):
            log(f"{p} skel={a.skeleton.get_name() if a.skeleton else None} h={a.get_bounds().box_extent.z * 2:.0f}")
unreal.EditorAssetLibrary.save_directory("/Game/Ananse/Art/Characters", only_if_is_dirty=True, recursive=True)
log("DONE")
unreal.SystemLibrary.quit_editor()
