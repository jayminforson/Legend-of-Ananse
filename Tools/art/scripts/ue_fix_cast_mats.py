# Give the five characters that imported without a material their own textured material, built in Unreal
# (base colour from the generated texture, opaque, roughness 0.7, no emission), on every material slot.
import os, unreal
log = lambda m: unreal.log_warning("FM " + str(m))
T = os.path.expanduser("~/Desktop/Legend of Ananse/ArtSource/blend/textures")
mel = unreal.MaterialEditingLibrary; at = unreal.AssetToolsHelpers.get_asset_tools(); eal = unreal.EditorAssetLibrary
for n in ("Ananse", "Ntikuma", "OwuoHerald", "OwuoHunter", "HungryGhost"):
    D = f"/Game/Ananse/Art/Characters/{n}"
    t = unreal.AssetImportTask(); t.filename = f"{T}/T_{n}_BASE COLOR.png"; t.destination_path = D
    t.destination_name = f"T_{n}_BaseColor"; t.automated = True; t.replace_existing = True; t.save = True
    at.import_asset_tasks([t])
    tex = unreal.load_asset(f"{D}/T_{n}_BaseColor")
    mp = f"{D}/M_{n}_Body"
    if eal.does_asset_exist(mp):
        eal.delete_asset(mp)
    m = at.create_asset(f"M_{n}_Body", D, unreal.Material, unreal.MaterialFactoryNew())
    s = mel.create_material_expression(m, unreal.MaterialExpressionTextureSample, -400, 0); s.texture = tex
    r = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -200, 200); r.r = 0.7
    mel.connect_material_property(s, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(m)
    sk = unreal.load_asset(f"{D}/SKM_{n}")
    sk.modify()
    mats = sk.get_editor_property("materials")
    for sm in mats:
        sm.set_editor_property("material_interface", m)
    sk.set_editor_property("materials", mats)
    for a in (tex, m):
        eal.save_loaded_asset(a)
    eal.save_asset(f"{D}/SKM_{n}", only_if_is_dirty=False)
    log(f"{n}: {len(mats)} slot(s) -> {m.get_name()}")
log("DONE")
unreal.SystemLibrary.quit_editor()
