# Export Ananse's built MetaHuman (face + body meshes, baked textures) to FBX/PNG for a Blender review render,
# and mark the brood / river spirit skeletons compatible with SK_Mannequin. Quits when done.
import unreal, os
log = lambda m: unreal.log_warning("EX " + str(m))
OUT = os.path.expanduser("~/Desktop/Legend of Ananse/ArtSource/mh_review"); os.makedirs(OUT, exist_ok=True)
eal = unreal.EditorAssetLibrary
manny = unreal.load_asset("/Game/Characters/Mannequins/Meshes/SK_Mannequin")
for folder in ("/Game/Ananse/Art/Characters/OniniBrood", "/Game/Ananse/Art/Characters/RiverSpirit"):
    for p in eal.list_assets(folder, recursive=False):
        a = unreal.load_asset(p)
        if isinstance(a, unreal.Skeleton) and manny:
            a.add_compatible_skeleton(manny); manny.add_compatible_skeleton(a)
            eal.save_loaded_asset(a); eal.save_loaded_asset(manny); log(f"compatible {p}")
B = "/Game/Ananse/Art/MetaHumans/Built/MHC_Ananse"
def export(obj, fn):
    t = unreal.AssetExportTask(); t.object = obj; t.filename = os.path.join(OUT, fn); t.automated = True; t.prompt = False; t.replace_identical = True
    if fn.endswith(".fbx"):
        o = unreal.FbxExportOption(); o.level_of_detail = False; o.collision = False; o.export_morph_targets = False; t.options = o
    ok = unreal.Exporter.run_asset_export_task(t); log(f"{fn} ok={ok}")
export(unreal.load_asset(f"{B}/Face/SKM_MHC_Ananse_FaceMesh"), "face.fbx")
export(unreal.load_asset(f"{B}/Body/SKM_MHC_Ananse_BodyMesh"), "body.fbx")
for p in eal.list_assets(B, recursive=True):
    a = unreal.load_asset(p)
    if isinstance(a, unreal.Texture2D):
        export(a, a.get_name() + ".png")
log("DONE")
unreal.SystemLibrary.quit_editor()
