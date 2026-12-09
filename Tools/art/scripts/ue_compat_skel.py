# Let Manny's animations (ABP_Unarmed etc.) play on the creature skeletons: mark SK_Mannequin compatible both ways.
import unreal
log = lambda m: unreal.log_warning("CS " + str(m))
manny = unreal.load_asset("/Game/Characters/Mannequins/Meshes/SK_Mannequin")
for p in ("/Game/Ananse/Art/Characters/OniniBrood/SKM_OniniBrood_Skeleton", "/Game/Ananse/Art/Characters/RiverSpirit/SKM_RiverSpirit_Skeleton"):
    sk = unreal.load_asset(p)
    log(f"{p} props: {[x for x in dir(sk) if 'compat' in x.lower()]}")
    try:
        cur = list(sk.get_editor_property("compatible_skeletons"))
        if manny not in cur:
            cur.append(manny); sk.set_editor_property("compatible_skeletons", cur)
        m = list(manny.get_editor_property("compatible_skeletons"))
        if sk not in m:
            m.append(sk); manny.set_editor_property("compatible_skeletons", m)
        unreal.EditorAssetLibrary.save_loaded_asset(sk); unreal.EditorAssetLibrary.save_loaded_asset(manny)
        log(f"compatible set for {p}")
    except Exception as e:
        log(f"FAIL {p}: {e}")
log("DONE")
