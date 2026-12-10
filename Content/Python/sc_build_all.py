"""Runs every Steel Circuit editor build step in order.

In the Unreal editor: Window > Output Log, switch the input box from "Cmd" to "Python", then type:
    import sc_build_all; sc_build_all.run()
Safe to run again any time; it updates everything in place.
"""
import importlib

import sc_build_garage
import sc_build_warehouse
import sc_common
import sc_create_parts
import sc_import_campaign
import sc_materials


def run():
    # Pick up script edits without restarting the editor.
    for module in (sc_common, sc_materials, sc_create_parts, sc_import_campaign, sc_build_garage, sc_build_warehouse):
        importlib.reload(module)

    sc_common.log("Step 1/4: campaign data")
    sc_import_campaign.run()
    sc_common.log("Step 2/4: bot parts")
    sc_create_parts.run()
    sc_common.log("Step 3/4: materials and warehouse arena")
    sc_build_warehouse.run()
    # The garage goes last: its driveway door points at the warehouse, and it stays open in the editor.
    sc_common.log("Step 4/4: garage level")
    sc_build_garage.run()
    sc_common.log("Done. Press Play (Alt+P) to walk the garage; the driveway door leads to the warehouse.")


if __name__ == "__main__":
    run()
