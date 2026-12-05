# Creates two helper materials in /Game/Ananse/Materials:
#  M_AnanseRim       - translucent unlit fresnel rim, VectorParameter "Color" (+ScalarParameter "Strength");
#                      used as an overlay on art characters so gameplay state colours stay readable.
#  M_AnanseHairCard  - masked two-sided card, TextureParameter "Tex" (alpha = mask), VectorParameter "Tint";
#                      replaces imported eyebrow/eyelash slots that came in opaque (dark patches).
import unreal
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
PATH = "/Game/Ananse/Materials"


def fresh(name):
    full = f"{PATH}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(full):
        unreal.EditorAssetLibrary.delete_asset(full)
    return tools.create_asset(name, PATH, unreal.Material, unreal.MaterialFactoryNew()), full


rim, rim_path = fresh("M_AnanseRim")
rim.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
rim.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
rim.set_editor_property("used_with_skeletal_mesh", True)
col = mel.create_material_expression(rim, unreal.MaterialExpressionVectorParameter, -700, 0)
col.set_editor_property("parameter_name", "Color")
col.set_editor_property("default_value", unreal.LinearColor(0.6, 0.8, 1, 1))
strength = mel.create_material_expression(rim, unreal.MaterialExpressionScalarParameter, -700, 200)
strength.set_editor_property("parameter_name", "Strength")
strength.set_editor_property("default_value", 3.0)
fres = mel.create_material_expression(rim, unreal.MaterialExpressionFresnel, -700, 350)
fres.set_editor_property("exponent", 2.5)
fres.set_editor_property("base_reflect_fraction", 0.08)
m1 = mel.create_material_expression(rim, unreal.MaterialExpressionMultiply, -400, 0)
mel.connect_material_expressions(col, "", m1, "A")
mel.connect_material_expressions(strength, "", m1, "B")
m2 = mel.create_material_expression(rim, unreal.MaterialExpressionMultiply, -200, 0)
mel.connect_material_expressions(m1, "", m2, "A")
mel.connect_material_expressions(fres, "", m2, "B")
mel.connect_material_property(m2, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
op = mel.create_material_expression(rim, unreal.MaterialExpressionMultiply, -200, 350)
k = mel.create_material_expression(rim, unreal.MaterialExpressionConstant, -400, 450)
k.set_editor_property("r", 0.85)
mel.connect_material_expressions(fres, "", op, "A")
mel.connect_material_expressions(k, "", op, "B")
mel.connect_material_property(op, "", unreal.MaterialProperty.MP_OPACITY)
mel.recompile_material(rim)
unreal.EditorAssetLibrary.save_asset(rim_path)

hair, hair_path = fresh("M_AnanseHairCard")
hair.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
hair.set_editor_property("two_sided", True)
hair.set_editor_property("used_with_skeletal_mesh", True)
hair.set_editor_property("opacity_mask_clip_value", 0.4)
tex = mel.create_material_expression(hair, unreal.MaterialExpressionTextureSampleParameter2D, -600, 0)
tex.set_editor_property("parameter_name", "Tex")
tint = mel.create_material_expression(hair, unreal.MaterialExpressionVectorParameter, -600, 300)
tint.set_editor_property("parameter_name", "Tint")
tint.set_editor_property("default_value", unreal.LinearColor(0.05, 0.035, 0.03, 1))
mel.connect_material_property(tint, "", unreal.MaterialProperty.MP_BASE_COLOR)
mel.connect_material_property(tex, "A", unreal.MaterialProperty.MP_OPACITY_MASK)
rough = mel.create_material_expression(hair, unreal.MaterialExpressionConstant, -600, 450)
rough.set_editor_property("r", 0.7)
mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
mel.recompile_material(hair)
unreal.EditorAssetLibrary.save_asset(hair_path)
