# Import Onini's palm-bind assets (body segment v2 + silk binding) next to SKM_Onini. Quits when done.
import os, unreal
log = lambda m: unreal.log_warning("BI " + str(m))
SRC = os.path.expanduser("~/Desktop/Legend of Ananse/ArtSource/export/CHR")
tasks = []
for name in ("SM_Onini_BodySegment", "SM_Onini_SilkBind"):
    ui = unreal.FbxImportUI(); ui.import_mesh = True; ui.import_as_skeletal = False
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH; ui.import_materials = True; ui.import_textures = True
    t = unreal.AssetImportTask(); t.filename = f"{SRC}/{name}.fbx"; t.destination_path = "/Game/Ananse/Art/Characters/Onini"
    t.destination_name = name; t.automated = True; t.replace_existing = True; t.save = True; t.options = ui; tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for t in tasks:
    log(list(t.imported_object_paths))
log("DONE")
unreal.SystemLibrary.quit_editor()
