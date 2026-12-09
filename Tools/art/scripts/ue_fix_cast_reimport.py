# The five grey characters: remove the stale old-pipeline materials/textures in their folders (not the mesh),
# re-import the FBX into the existing SKM so the importer builds M_<Name> + texture exactly as for Okonore Yaa,
# then log diagnostics (material, texture size, UV channels).
import os, unreal
log = lambda m: unreal.log_warning("RI " + str(m))
SRC = os.path.expanduser("~/Desktop/Legend of Ananse/ArtSource/export/SKEL")
eal = unreal.EditorAssetLibrary; at = unreal.AssetToolsHelpers.get_asset_tools()
manny = unreal.load_asset("/Game/Characters/Mannequins/Meshes/SK_Mannequin")
NAMES = ["Ananse", "Ntikuma", "OwuoHerald", "OwuoHunter", "HungryGhost"]
# Diagnose Okonore Yaa (the working one) first
ok = unreal.load_asset("/Game/Ananse/Art/Characters/OkonoreYaa/SKM_OkonoreYaa")
log(f"OkonoreYaa mats={[m.material_interface.get_path_name() if m.material_interface else None for m in ok.materials]} folder={eal.list_assets('/Game/Ananse/Art/Characters/OkonoreYaa', recursive=False)}")
for n in NAMES:
    D = f"/Game/Ananse/Art/Characters/{n}"
    for p in eal.list_assets(D, recursive=True):
        a = p.split(".")[0]
        if a.endswith(f"/SKM_{n}") or "_Physics" in a or "PhysicsAsset" in a:
            continue
        cls = eal.find_asset_data(a).asset_class_path.asset_name
        if cls in ("Material", "MaterialInstanceConstant", "Texture2D"):
            eal.delete_asset(a); log(f"deleted {a}")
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
    D = f"/Game/Ananse/Art/Characters/{n}"
    sk = unreal.load_asset(f"{D}/SKM_{n}")
    mats = [m.material_interface for m in sk.materials]
    log(f"{n} skel={sk.skeleton.get_name()} mats={[m.get_path_name() if m else None for m in mats]} folder={eal.list_assets(D, recursive=False)}")
    for p in eal.list_assets(D, recursive=False):
        a = unreal.load_asset(p)
        if isinstance(a, unreal.Texture2D):
            log(f"  tex {a.get_name()} {a.blueprint_get_size_x()}x{a.blueprint_get_size_y()}")
    eal.save_loaded_asset(sk, only_if_is_dirty=False)
unreal.EditorAssetLibrary.save_directory("/Game/Ananse/Art/Characters", only_if_is_dirty=True, recursive=True)
log("DONE")
unreal.SystemLibrary.quit_editor()
