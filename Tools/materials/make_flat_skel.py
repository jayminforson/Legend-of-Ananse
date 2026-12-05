# Creates /Game/Ananse/Materials/M_AnanseFlat: a flat-colour material (VectorParameter "Color")
# flagged for skeletal meshes, so tinted placeholder characters don't fall back to the grid material.
import unreal
path, name = "/Game/Ananse/Materials", "M_AnanseFlat"
full = f"{path}/{name}"
if unreal.EditorAssetLibrary.does_asset_exist(full):
    unreal.EditorAssetLibrary.delete_asset(full)
mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, path, unreal.Material, unreal.MaterialFactoryNew())
mel = unreal.MaterialEditingLibrary
col = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -400, 0)
col.set_editor_property("parameter_name", "Color")
col.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
mel.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
rough = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -400, 200)
rough.set_editor_property("r", 0.6)
mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
mat.set_editor_property("used_with_skeletal_mesh", True)
mel.recompile_material(mat)
unreal.EditorAssetLibrary.save_asset(full)
print("FLATMAT_OK", unreal.EditorAssetLibrary.does_asset_exist(full))
