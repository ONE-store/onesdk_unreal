"""
Creates (or refills) the sample product table /Game/IAP/DT_Products (row struct FOssProductRow).
Run from the editor (Tools > Execute Python Script) or headless:

  UnrealEditor-Cmd.exe "<project>.uproject" -run=pythonscript -script="<project>/Content/Python/create_product_table.py"

After that, edit the table in the editor.
  Row name                                  the game's name for the product (here the product ID)
  ProductId                                 product ID in the store consoles
  ONEstoreProductId / GooglePlayProductId   only when that store uses a different ID
  Type                                      InApp (consumed on finalize) or Subscription (acknowledged)
  GoldReward                                gold given for one purchase - game data, never derived from the store price
  Icon                                      picture on the product cell
"""
import unreal

PACKAGE_PATH = "/Game/IAP"
ASSET_NAME = "DT_Products"
ROW_STRUCT = "/Script/OneStoreIapOssDemo.OssProductRow"
ICONS = "/Game/UI/Textures/"

# Same products as the ONEsdk facade sample (registered for both sample apps)
PRODUCTS = [
    # product ID,          type,           gold, icon
    ("coin_pack_starter", "InApp",          100, "Item0"),
    ("coin_pack_small",   "InApp",          300, "Item1"),
    ("coin_pack_medium",  "InApp",         1000, "Item2"),
    ("coin_pack_large",   "InApp",         3000, "Item3"),
    ("coin_pack_mega",    "InApp",         5000, "Item0"),
    ("sub_char_allpass",  "Subscription",  1000, "Item1"),
    ("sub_char_warden",   "Subscription",   300, "Item2"),
    ("sub_char_drifter",  "Subscription",   300, "Item3"),
    ("sub_char_hopper",   "Subscription",   300, "Item0"),
]


def make_csv():
    rows = ["---,ProductId,ONEstoreProductId,GooglePlayProductId,Type,GoldReward,Icon"]
    for product_id, product_type, gold, icon in PRODUCTS:
        rows.append('%s,%s,,,%s,%d,"%s%s.%s"' % (product_id, product_id, product_type, gold, ICONS, icon, icon))
    return "\n".join(rows) + "\n"


def main():
    row_struct = unreal.load_object(None, ROW_STRUCT)
    if row_struct is None:
        raise RuntimeError("Row struct not found: " + ROW_STRUCT + " (build the project first)")

    path = PACKAGE_PATH + "/" + ASSET_NAME
    table = unreal.EditorAssetLibrary.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if table is None:
        factory = unreal.DataTableFactory()
        factory.set_editor_property("struct", row_struct)
        table = unreal.AssetToolsHelpers.get_asset_tools().create_asset(ASSET_NAME, PACKAGE_PATH, unreal.DataTable, factory)
    if table is None:
        raise RuntimeError("Could not create " + path)

    if not unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(table, make_csv()):
        raise RuntimeError("Could not fill " + path)
    unreal.EditorAssetLibrary.save_loaded_asset(table, only_if_is_dirty=False)
    rows = unreal.DataTableFunctionLibrary.get_data_table_row_names(table)
    unreal.log("[create_product_table] " + path + ": " + ", ".join(str(r) for r in rows))


main()
