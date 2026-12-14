# Re-import Onini v2 (clean-sheet model, spear separate) keeping his skeleton and animation assets, plus SM_Onini_Spear.
import os, unreal
log = lambda m: unreal.log_warning("ONI " + str(m))
SRC = os.path.expanduser("~/Desktop/Legend of Ananse/ArtSource/export")
eal = unreal.EditorAssetLibrary; D = "/Game/Ananse/Art/Characters/Onini"
for n in ("SKM_Onini", "M_Onini", "T_Onini_BASE_COLOR", "SM_Onini_BodySegment", "M_Onini_BodySegment", "T_Onini_BodySegment_D", "T_Onini_BodySegment_N"):
    if eal.does_asset_exist(f"{D}/{n}"): eal.delete_asset(f"{D}/{n}")
skel = unreal.load_asset(f"{D}/SKM_Onini_Skeleton")
ui = unreal.FbxImportUI(); ui.import_mesh = True; ui.import_as_skeletal = True; ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
ui.import_materials = True; ui.import_textures = True; ui.create_physics_asset = False; ui.import_animations = True; ui.skeleton = skel
t1 = unreal.AssetImportTask(); t1.filename = f"{SRC}/SKEL/SKM_Onini.fbx"; t1.destination_path = D; t1.destination_name = "SKM_Onini"
t1.automated = True; t1.replace_existing = True; t1.save = True; t1.options = ui
tasks = [t1]
for fbx, dest, name in ((f"{SRC}/CHR/SM_Onini_BodySegment.fbx", D, "SM_Onini_BodySegment"), (f"{SRC}/PROPS/SM_Onini_Spear.fbx", "/Game/Ananse/Art/Props/Onini", "SM_Onini_Spear")):
    u = unreal.FbxImportUI(); u.import_mesh = True; u.import_as_skeletal = False; u.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    u.import_materials = True; u.import_textures = True
    t = unreal.AssetImportTask(); t.filename = fbx; t.destination_path = dest; t.destination_name = name
    t.automated = True; t.replace_existing = True; t.save = True; t.options = u; tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for t in tasks:
    for p in t.imported_object_paths:
        a = unreal.load_asset(p); x = ""
        if isinstance(a, unreal.SkeletalMesh):
            x = f" skel={a.skeleton.get_name()} mats={[m.material_interface.get_name() if m.material_interface else None for m in a.materials]} h={a.get_bounds().box_extent.z * 2:.0f}"
        if isinstance(a, unreal.StaticMesh):
            x = f" mat={a.get_material(0).get_name() if a.get_material(0) else None}"
        log(f"{p.split('.')[0]} {type(a).__name__}{x}")
eal.save_directory("/Game/Ananse/Art", only_if_is_dirty=True, recursive=True)
log("DONE")
unreal.SystemLibrary.quit_editor()
