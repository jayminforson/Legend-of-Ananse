# Re-import the 11 humanoid characters after the reskin (capsule weights, split fused geometry, grafted jointed hands).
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
at.import_asset_tasks(tasks)
for n in CAST:
    D = f"/Game/Ananse/Art/Characters/{n}"; sk = unreal.load_asset(f"{D}/SKM_{n}")
    pa = f"{D}/SKM_{n}_PhysicsAsset"
    if eal.does_asset_exist(pa):
        sk.set_editor_property("physics_asset", unreal.load_asset(pa))
    eal.save_loaded_asset(sk, only_if_is_dirty=False)
    # two-sided: the slivers left between the arm/torso caps never read as see-through holes
    for sm in sk.materials:
        mi = sm.material_interface
        base = mi.get_base_material() if mi else None
        if base and not base.get_editor_property("two_sided"):
            base.set_editor_property("two_sided", True)
            unreal.MaterialEditingLibrary.recompile_material(base); eal.save_loaded_asset(base)
    log(f"{n} skel={sk.skeleton.get_name()} mats={[m.material_interface.get_name() if m.material_interface else None for m in sk.materials]} h={sk.get_bounds().box_extent.z * 2:.0f}")
eal.save_directory("/Game/Ananse/Art", only_if_is_dirty=True, recursive=True)
log("DONE")
import builtins
if not getattr(builtins, "ANANSE_CHAIN", False):
    unreal.SystemLibrary.quit_editor()
