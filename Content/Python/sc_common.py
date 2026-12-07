"""Shared helpers for the Steel Circuit editor build scripts.

Every script is safe to run again: assets are updated in place and generated
level actors (tagged SCGen) are cleared and rebuilt.
"""
import json
import os
import re

import unreal

GEN_TAG = "SCGen"

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary


def log(msg):
    unreal.log(f"[SteelCircuit] {msg}")


def warn(msg):
    unreal.log_warning(f"[SteelCircuit] {msg}")


def project_dir():
    return unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())


def data_path(*parts):
    return os.path.join(project_dir(), "Data", *parts)


def load_json(*parts):
    with open(data_path(*parts), encoding="utf-8") as f:
        return json.load(f)


def enum_value(enum_type, pascal_name):
    """'PowerCore' -> enum_type.POWER_CORE (Unreal's Python naming)."""
    snake = re.sub(r"(?<!^)(?=[A-Z])", "_", pascal_name).upper()
    return getattr(enum_type, snake)


def prop(obj, name, value):
    """Sets an editor property, warning instead of stopping the whole build if a name changed between engine versions."""
    try:
        obj.set_editor_property(name, value)
        return True
    except Exception as exc:  # noqa: BLE001 - keep building, report clearly
        owner = obj.get_name() if hasattr(obj, "get_name") else type(obj).__name__
        warn(f"could not set {name} on {owner}: {exc}")
        return False


def get_or_create_asset(name, folder, asset_class, factory):
    path = f"{folder}/{name}"
    if eal.does_asset_exist(path):
        return eal.load_asset(path)
    return asset_tools.create_asset(name, folder, asset_class, factory)


def save_asset(asset):
    eal.save_loaded_asset(asset, only_if_is_dirty=False)
