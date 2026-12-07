"""Imports Data/Campaign/StoryBeats.csv as the /Game/Data/DT_StoryBeats data table."""
import unreal

from sc_common import asset_tools, data_path, log, warn

TABLE_FOLDER = "/Game/Data"
TABLE_NAME = "DT_StoryBeats"
ROW_STRUCT = "/Script/SteelCircuit.SCStoryBeat"


def run():
    row_struct = unreal.load_object(None, ROW_STRUCT)
    if row_struct is None:
        warn(f"{ROW_STRUCT} not found. Build the C++ project in Visual Studio first.")
        return False

    settings = unreal.CSVImportSettings()
    settings.set_editor_property("import_row_struct", row_struct)
    settings.set_editor_property("import_type", unreal.CSVImportType.ECSV_DATA_TABLE)

    factory = unreal.CSVImportFactory()
    factory.set_editor_property("automated_import_settings", settings)

    task = unreal.AssetImportTask()
    task.set_editor_property("filename", data_path("Campaign", "StoryBeats.csv"))
    task.set_editor_property("destination_path", TABLE_FOLDER)
    task.set_editor_property("destination_name", TABLE_NAME)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", True)
    task.set_editor_property("factory", factory)

    asset_tools.import_asset_tasks([task])
    imported = task.get_editor_property("imported_object_paths")
    if not imported:
        warn("Story beat import failed; see the Output Log above for the row that broke it.")
        return False

    table = unreal.load_asset(f"{TABLE_FOLDER}/{TABLE_NAME}")
    rows = unreal.DataTableFunctionLibrary.get_data_table_row_names(table)
    log(f"Imported {len(rows)} story beats into {TABLE_FOLDER}/{TABLE_NAME}.")
    return True


if __name__ == "__main__":
    run()
