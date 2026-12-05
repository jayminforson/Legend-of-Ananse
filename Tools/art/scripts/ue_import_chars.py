# Unreal 5.7 Python: import the characters skinned to SK_Mannequin, plus refreshed character props.
import os, unreal
SRC = os.path.expanduser("~/Desktop/Legend of Ananse/ArtSource/export")
skel = unreal.load_asset("/Game/Characters/Mannequins/Meshes/SK_Mannequin")
tasks = []
for f in sorted(os.listdir(os.path.join(SRC, "SKEL"))):
    if not f.endswith(".fbx"):
        continue
    name = f[:-4]
    ui = unreal.FbxImportUI()
    ui.import_mesh = True; ui.import_as_skeletal = True; ui.import_animations = False
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
    ui.skeleton = skel
    ui.import_materials = True; ui.import_textures = True
    ui.create_physics_asset = False
    t = unreal.AssetImportTask()
    t.filename = os.path.join(SRC, "SKEL", f); t.destination_path = "/Game/Ananse/Art/Characters/" + name.replace("SKM_", "")
    t.destination_name = name; t.automated = True; t.replace_existing = True; t.save = True; t.options = ui
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for t in tasks:
    for p in t.imported_object_paths:
        a = unreal.load_asset(p)
        unreal.log(f"CHAR_IMPORTED {p} {type(a).__name__}")
        if isinstance(a, unreal.SkeletalMesh):
            unreal.log(f"CHAR_SKELETON {p} {a.skeleton.get_path_name() if a.skeleton else None}")
unreal.EditorAssetLibrary.save_directory("/Game/Ananse/Art", only_if_is_dirty=True, recursive=True)
