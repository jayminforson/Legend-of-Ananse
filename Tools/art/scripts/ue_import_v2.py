# Import the v2 cast (reference-sheet models, sharper textures) fresh at the same paths, plus the separate props.
import os, unreal
log = lambda m: unreal.log_warning("V2 " + str(m))
SK = os.path.expanduser("~/Desktop/Legend of Ananse/ArtSource/export/SKEL")
PR = os.path.expanduser("~/Desktop/Legend of Ananse/ArtSource/export/PROPS")
eal = unreal.EditorAssetLibrary; at = unreal.AssetToolsHelpers.get_asset_tools()
manny = unreal.load_asset("/Game/Characters/Mannequins/Meshes/SK_Mannequin")
CAST = ["Ananse", "Ntikuma", "OkonoreYaa", "YaNsia", "HungryGhost", "OwuoHunter", "GraveKeeper", "OwuoHerald", "Owuo", "RiverSpirit", "OniniBrood"]
for n in CAST:
    D = f"/Game/Ananse/Art/Characters/{n}"
    if eal.does_directory_exist(D):
        for p in eal.list_assets(D, recursive=False):
            b = p.split(".")[0]
            if not b.endswith("PhysicsAsset"):
                eal.delete_asset(b)
tasks = []
for n in CAST:
    ui = unreal.FbxImportUI()
    ui.import_mesh = True; ui.import_as_skeletal = True; ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
    ui.import_materials = True; ui.import_textures = True; ui.create_physics_asset = False; ui.import_animations = False
    ui.skeleton = manny
    t = unreal.AssetImportTask(); t.filename = f"{SK}/SKM_{n}.fbx"; t.destination_path = f"/Game/Ananse/Art/Characters/{n}"
    t.destination_name = f"SKM_{n}"; t.automated = True; t.replace_existing = True; t.save = True; t.options = ui
    tasks.append(t)
for f in sorted(os.listdir(PR)):
    if not f.endswith(".fbx"): continue
    owner = f[3:].split("_")[0]
    ui = unreal.FbxImportUI(); ui.import_mesh = True; ui.import_as_skeletal = False
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH; ui.import_materials = True; ui.import_textures = True
    t = unreal.AssetImportTask(); t.filename = f"{PR}/{f}"; t.destination_path = f"/Game/Ananse/Art/Props/{owner}"
    t.destination_name = f[:-4]; t.automated = True; t.replace_existing = True; t.save = True; t.options = ui
    tasks.append(t)
at.import_asset_tasks(tasks)
for n in CAST:
    D = f"/Game/Ananse/Art/Characters/{n}"; sk = unreal.load_asset(f"{D}/SKM_{n}")
    pa = f"{D}/SKM_{n}_PhysicsAsset"
    if eal.does_asset_exist(pa):
        sk.set_editor_property("physics_asset", unreal.load_asset(pa))
    eal.save_loaded_asset(sk, only_if_is_dirty=False)
    log(f"{n} skel={sk.skeleton.get_name()} mats={[m.material_interface.get_name() if m.material_interface else None for m in sk.materials]} h={sk.get_bounds().box_extent.z * 2:.0f}")
for p in eal.list_assets("/Game/Ananse/Art/Props", recursive=True):
    a = unreal.load_asset(p)
    if isinstance(a, unreal.StaticMesh):
        log(f"prop {a.get_name()} mat={a.get_material(0).get_name() if a.get_material(0) else None}")
eal.save_directory("/Game/Ananse/Art", only_if_is_dirty=True, recursive=True)
log("DONE")
unreal.SystemLibrary.quit_editor()
