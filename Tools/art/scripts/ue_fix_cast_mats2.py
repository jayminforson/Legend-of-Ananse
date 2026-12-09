# Assign the already-built M_<Name>_Body materials to the five meshes with fresh SkeletalMaterial structs; read back and save.
import unreal
log = lambda m: unreal.log_warning("FN " + str(m))
eal = unreal.EditorAssetLibrary
for n in ("Ananse", "Ntikuma", "OwuoHerald", "OwuoHunter", "HungryGhost"):
    D = f"/Game/Ananse/Art/Characters/{n}"
    m = unreal.load_asset(f"{D}/M_{n}_Body"); sk = unreal.load_asset(f"{D}/SKM_{n}")
    old = sk.get_editor_property("materials")
    new = []
    for o in old:
        s = unreal.SkeletalMaterial()
        s.set_editor_property("material_interface", m)
        s.set_editor_property("material_slot_name", o.get_editor_property("material_slot_name"))
        new.append(s)
    sk.modify(); sk.set_editor_property("materials", new)
    back = [x.get_editor_property("material_interface") for x in sk.get_editor_property("materials")]
    ok = eal.save_loaded_asset(sk, only_if_is_dirty=False)
    log(f"{n}: {[b.get_name() if b else None for b in back]} saved={ok}")
log("DONE")
unreal.SystemLibrary.quit_editor()
