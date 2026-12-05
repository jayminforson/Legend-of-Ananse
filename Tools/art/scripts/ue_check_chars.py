import unreal
for p in unreal.EditorAssetLibrary.list_assets("/Game/Ananse/Art/Characters", recursive=True):
    a = unreal.load_asset(p)
    if isinstance(a, unreal.SkeletalMesh):
        b = a.get_bounds()
        unreal.log_warning(f"CHK_SKM {a.get_name()} skel={a.skeleton.get_name() if a.skeleton else None} height={b.box_extent.z*2:.1f} mats={[m.material_interface.get_name() if m.material_interface else None for m in a.materials]}")
    elif isinstance(a, unreal.Material):
        unreal.log_warning(f"CHK_MAT {a.get_name()} blend={a.get_editor_property('blend_mode')} twosided={a.get_editor_property('two_sided')}")
