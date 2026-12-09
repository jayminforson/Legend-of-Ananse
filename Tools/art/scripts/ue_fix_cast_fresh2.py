# Delete the five SKMs (and stray textures) and import each FBX fresh at the same path, exactly as Okonore Yaa was.
import os, unreal
log = lambda m: unreal.log_warning("F2 " + str(m))
SRC = os.path.expanduser("~/Desktop/Legend of Ananse/ArtSource/export/SKEL")
eal = unreal.EditorAssetLibrary; at = unreal.AssetToolsHelpers.get_asset_tools()
manny = unreal.load_asset("/Game/Characters/Mannequins/Meshes/SK_Mannequin")
NAMES = ["Ananse", "Ntikuma", "OwuoHerald", "OwuoHunter", "HungryGhost"]
for n in NAMES:
    if eal.does_directory_exist(f"/Game/Ananse/Art/_tmp_{n}"): eal.delete_directory(f"/Game/Ananse/Art/_tmp_{n}")
    D = f"/Game/Ananse/Art/Characters/{n}"
    for p in eal.list_assets(D, recursive=False):
        b = p.split(".")[0]
        if not b.endswith("PhysicsAsset"): eal.delete_asset(b)
tasks = []
for n in NAMES:
    ui = unreal.FbxImportUI()
    ui.import_mesh = True; ui.import_as_skeletal = True; ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
    ui.import_materials = True; ui.import_textures = True; ui.create_physics_asset = False; ui.import_animations = False
    ui.skeleton = manny
    t = unreal.AssetImportTask(); t.filename = f"{SRC}/SKM_{n}.fbx"; t.destination_path = f"/Game/Ananse/Art/Characters/{n}"
    t.destination_name = f"SKM_{n}"; t.automated = True; t.replace_existing = True; t.save = True; t.options = ui
    tasks.append(t)
at.import_asset_tasks(tasks)
for n in NAMES:
    D = f"/Game/Ananse/Art/Characters/{n}"; sk = unreal.load_asset(f"{D}/SKM_{n}")
    pa = f"{D}/SKM_{n}_PhysicsAsset"
    if eal.does_asset_exist(pa):
        sk.set_editor_property("physics_asset", unreal.load_asset(pa))
    eal.save_loaded_asset(sk, only_if_is_dirty=False)
    log(f"{n} skel={sk.skeleton.get_name()} mats={[m.material_interface.get_path_name() if m.material_interface else None for m in sk.materials]} folder={eal.list_assets(D, recursive=False)}")
eal.save_directory("/Game/Ananse/Art", only_if_is_dirty=True, recursive=True)
log("DONE")
unreal.SystemLibrary.quit_editor()
