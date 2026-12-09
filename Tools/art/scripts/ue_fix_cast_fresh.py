# Import each FBX fresh into a temp folder (as Okonore Yaa was: importer builds M_<Name> + T_<Name>_BASE_COLOR),
# move that material and texture into the character folder, assign to the existing SKM_<Name>, delete the temp mesh.
import os, unreal
log = lambda m: unreal.log_warning("FR " + str(m))
SRC = os.path.expanduser("~/Desktop/Legend of Ananse/ArtSource/export/SKEL")
eal = unreal.EditorAssetLibrary; at = unreal.AssetToolsHelpers.get_asset_tools()
manny = unreal.load_asset("/Game/Characters/Mannequins/Meshes/SK_Mannequin")
NAMES = ["Ananse", "Ntikuma", "OwuoHerald", "OwuoHunter", "HungryGhost"]
for n in NAMES:
    D = f"/Game/Ananse/Art/Characters/{n}"; TMP = f"/Game/Ananse/Art/_tmp_{n}"
    ui = unreal.FbxImportUI()
    ui.import_mesh = True; ui.import_as_skeletal = True; ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
    ui.import_materials = True; ui.import_textures = True; ui.create_physics_asset = False; ui.import_animations = False
    ui.skeleton = manny
    t = unreal.AssetImportTask(); t.filename = f"{SRC}/SKM_{n}.fbx"; t.destination_path = TMP
    t.destination_name = f"SKM_{n}"; t.automated = True; t.replace_existing = True; t.save = True; t.options = ui
    at.import_asset_tasks([t])
    got = eal.list_assets(TMP, recursive=True); log(f"{n} tmp={got}")
    mat = None
    for p in got:
        a = unreal.load_asset(p); base = p.split(".")[0]; nm = base.split("/")[-1]
        if isinstance(a, (unreal.Material, unreal.Texture2D)):
            dst = f"{D}/{nm}"
            if eal.does_asset_exist(dst): eal.delete_asset(dst)
            eal.rename_asset(base, dst)
            if isinstance(a, unreal.Material): mat = unreal.load_asset(dst)
    sk = unreal.load_asset(f"{D}/SKM_{n}")
    new = []
    for o in sk.get_editor_property("materials"):
        s = unreal.SkeletalMaterial(); s.set_editor_property("material_interface", mat)
        s.set_editor_property("material_slot_name", o.get_editor_property("material_slot_name")); new.append(s)
    sk.modify(); sk.set_editor_property("materials", new)
    eal.save_loaded_asset(sk, only_if_is_dirty=False)
    eal.delete_directory(TMP)
    log(f"{n} -> {[m.material_interface.get_path_name() if m.material_interface else None for m in sk.materials]} folder={eal.list_assets(D, recursive=False)}")
eal.save_directory("/Game/Ananse/Art/Characters", only_if_is_dirty=True, recursive=True)
log("DONE")
unreal.SystemLibrary.quit_editor()
