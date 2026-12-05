# Unreal 5.7 Python: import the static FBX exports into the project.
# Run: UnrealEditor-Cmd Ananse.uproject -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
import os
import unreal

SRC = os.path.expanduser("~/Desktop/Legend of Ananse/ArtSource/export")
DEST = {"SHR": "/Game/Environment/Shared", "VIL": "/Game/Environment/Village", "TAN": "/Game/Environment/Tano",
        "CHR": "/Game/Ananse/Art/Props"}
SMALL = ("Stool", "ClayPot_A", "ClayPot_B", "Calabash", "Basket", "MortarPestle", "GhostBowl", "Lantern", "Drumstick", "BrokenPot")

tasks = []
for region, dest in DEST.items():
    folder = os.path.join(SRC, region)
    if not os.path.isdir(folder):
        continue
    for f in sorted(os.listdir(folder)):
        if not f.lower().endswith(".fbx"):
            continue
        name = f[:-4]
        ui = unreal.FbxImportUI()
        ui.import_mesh = True
        ui.import_as_skeletal = False
        ui.import_materials = True
        ui.import_textures = True
        ui.import_animations = False
        ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
        sm = ui.static_mesh_import_data
        sm.combine_meshes = True
        sm.auto_generate_collision = False          # we ship UCX_ hulls
        sm.generate_lightmap_u_vs = True
        sm.remove_degenerates = True
        sm.import_uniform_scale = 1.0
        t = unreal.AssetImportTask()
        t.filename = os.path.join(folder, f)
        t.destination_path = dest
        t.destination_name = name
        t.automated = True
        t.replace_existing = True
        t.save = True
        t.options = ui
        tasks.append((t, name))

unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t for t, _ in tasks])

# LODs: no Nanite on the target Mac; LOD1/2/3 at 50/25/12 % of triangles (spec section 1)
for t, name in tasks:
    for path in t.imported_object_paths:
        asset = unreal.load_asset(path)
        if isinstance(asset, unreal.StaticMesh):
            opts = unreal.EditorScriptingMeshReductionOptions()
            opts.auto_compute_lod_screen_size = True
            opts.reduction_settings = [unreal.EditorScriptingMeshReductionSettings(1.0, 1.0),
                                       unreal.EditorScriptingMeshReductionSettings(0.5, 0.5),
                                       unreal.EditorScriptingMeshReductionSettings(0.25, 0.3),
                                       unreal.EditorScriptingMeshReductionSettings(0.12, 0.15)]
            if asset.get_num_triangles(0) > 200:
                unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem).set_lods(asset, opts)
            unreal.EditorAssetLibrary.save_loaded_asset(asset)
            unreal.log(f"IMPORTED {path} tris={asset.get_num_triangles(0)}")
