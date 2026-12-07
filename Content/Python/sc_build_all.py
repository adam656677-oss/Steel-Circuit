"""Runs every Steel Circuit editor build step in order.

In the Unreal editor: Window > Output Log, switch the input box from "Cmd" to "Python", then type:
    import sc_build_all; sc_build_all.run()
Safe to run again any time; it updates everything in place.
"""
import importlib

import sc_build_garage
import sc_common
import sc_create_parts
import sc_import_campaign
import sc_materials


def run():
    # Pick up script edits without restarting the editor.
    for module in (sc_common, sc_materials, sc_create_parts, sc_import_campaign, sc_build_garage):
        importlib.reload(module)

    sc_common.log("Step 1/3: campaign data")
    sc_import_campaign.run()
    sc_common.log("Step 2/3: bot parts")
    sc_create_parts.run()
    sc_common.log("Step 3/3: materials and garage level")
    sc_build_garage.run()
    sc_common.log("Done. Press Play (Alt+P) to walk the garage.")


if __name__ == "__main__":
    run()
