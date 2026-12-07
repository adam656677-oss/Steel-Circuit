"""Creates bot part data assets under /Game/Data/Parts from Data/Parts/Parts.json."""
import unreal

from sc_common import enum_value, get_or_create_asset, load_json, log, prop, save_asset

PARTS_FOLDER = "/Game/Data/Parts"

# JSON key -> (USCBotPartDefinition property, converter)
NUMBER_FIELDS = {
    "mass_kg": "mass_kg",
    "power_draw_w": "power_draw_watts",
    "armor_rating": "armor_rating",
    "durability": "durability",
    "max_payload_kg": "max_payload_kg",
    "drag_area": "drag_area",
    "drive_force_n": "drive_force_n",
    "traction": "traction",
    "rolling_resistance": "rolling_resistance",
    "weapon_damage": "weapon_damage",
    "capacity_wh": "capacity_wh",
    "voltage": "voltage",
}


def run():
    part_class = unreal.load_class(None, "/Script/SteelCircuit.SCBotPartDefinition")
    if part_class is None:
        unreal.log_warning("[SteelCircuit] SCBotPartDefinition not found. Build the C++ project first.")
        return {}

    data = load_json("Parts", "Parts.json")
    created = {}
    for entry in data["parts"]:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", part_class)
        part = get_or_create_asset(entry["asset"], PARTS_FOLDER, part_class, factory)

        prop(part, "slot", enum_value(unreal.SCPartSlot, entry["slot"]))
        prop(part, "display_name", unreal.Text(entry["name"]))
        prop(part, "description", unreal.Text(entry.get("description", "")))
        prop(part, "league", enum_value(unreal.SCLeagueAvailability, entry.get("league", "Both")))
        for key, field in NUMBER_FIELDS.items():
            prop(part, field, float(entry.get(key, 0.0)))
        if "locomotion" in entry:
            prop(part, "locomotion", enum_value(unreal.SCLocomotion, entry["locomotion"]))
        if "weapon" in entry:
            prop(part, "weapon", enum_value(unreal.SCWeaponArchetype, entry["weapon"]))

        save_asset(part)
        created[entry["asset"]] = part

    log(f"Created or updated {len(created)} bot parts in {PARTS_FOLDER}.")
    return created


def bench_parts():
    """The parts shown on the Garage build bench, in Parts.json order."""
    data = load_json("Parts", "Parts.json")
    return [unreal.load_asset(f"{PARTS_FOLDER}/{name}") for name in data.get("bench", [])]


if __name__ == "__main__":
    run()
