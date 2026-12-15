import unreal as ue

library = ue.MaterialEditingLibrary
tools = ue.AssetToolsHelpers.get_asset_tools()

def make(name, roughness, metal):
    path = "/Game/" + name
    if ue.EditorAssetLibrary.does_asset_exist(path):
        return
    mat = tools.create_asset(name, "/Game", ue.Material, ue.MaterialFactoryNew())
    color = library.create_material_expression(mat, ue.MaterialExpressionVertexColor, -360, -80)
    library.connect_material_property(color, "", ue.MaterialProperty.MP_BASE_COLOR)
    for value, prop, y in [(roughness, ue.MaterialProperty.MP_ROUGHNESS, 130),
                           (metal, ue.MaterialProperty.MP_METALLIC, 260)]:
        exp = library.create_material_expression(mat, ue.MaterialExpressionConstant, -350, y)
        exp.set_editor_property("r", value)
        library.connect_material_property(exp, "", prop)
    mat.set_editor_property("two_sided", True)
    ue.EditorAssetLibrary.save_loaded_asset(mat)

make("PoolSurface", .19, .19)
make("WetSkin", .37, .01)
make("Deck", .75, .01)
