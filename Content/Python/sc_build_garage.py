"""Builds /Game/Maps/Garage: the family garage at night (story beat D1.1 and the build hub).

Layout, in centimetres, origin at the centre of the garage floor, +Y toward the back wall:
  - 9.6 m x 7.6 m garage, 3.6 m ceiling, open roll-up door on the -Y side onto the driveway
  - build, wiring and coding benches along the back wall, each with a use station
  - Dad's "hobby bot" under a drop cloth in the corner (his Neon League bot, hidden in plain sight)
  - warm bench lights inside, a sodium streetlight and moonlight outside, neon accents
    in the Forged Voltage palette: cyan for the School League, magenta for the Neon League
"""
import unreal

import sc_materials
from sc_common import GEN_TAG, log, prop, warn

MAP_PATH = "/Game/Maps/Garage"

actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

CUBE = "/Engine/BasicShapes/Cube"
CYLINDER = "/Engine/BasicShapes/Cylinder"
SPHERE = "/Engine/BasicShapes/Sphere"


def _tag(actor, folder):
    actor.set_editor_property("tags", [unreal.Name(GEN_TAG)])
    actor.set_folder_path(unreal.Name(folder))
    return actor


def _spawn(actor_class, location, rotation=(0, 0, 0)):
    pitch, yaw, roll = rotation
    return actor_subsystem.spawn_actor_from_class(
        actor_class, unreal.Vector(*location), unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw))


def block(name, mesh, location, size_cm, material, folder="Garage", rotation=(0, 0, 0)):
    """A mesh scaled to size_cm (engine basic shapes are 100 cm)."""
    actor = _spawn(unreal.StaticMeshActor, location, rotation)
    actor.set_actor_label(name)
    component = actor.static_mesh_component
    component.set_static_mesh(unreal.load_asset(mesh))
    component.set_material(0, material)
    actor.set_actor_scale3d(unreal.Vector(size_cm[0] / 100.0, size_cm[1] / 100.0, size_cm[2] / 100.0))
    return _tag(actor, folder)


def light(actor_class, component_class, name, location, rotation=(0, 0, 0), **props):
    actor = _spawn(actor_class, location, rotation)
    actor.set_actor_label(name)
    component = actor.get_component_by_class(component_class)
    component.set_mobility(unreal.ComponentMobility.MOVABLE)
    for key, value in props.items():
        if key == "light_color":
            # LightColor is stored as an 8-bit FColor; the setter converts a linear colour properly.
            component.set_light_color(value)
        else:
            prop(component, key, value)
    return _tag(actor, "Lighting")


def clear_generated():
    doomed = [a for a in actor_subsystem.get_all_level_actors() if unreal.Name(GEN_TAG) in a.tags]
    if doomed:
        actor_subsystem.destroy_actors(doomed)
    log(f"Cleared {len(doomed)} generated actors.")


def open_map():
    if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
        level_subsystem.load_level(MAP_PATH)
        clear_generated()
    else:
        level_subsystem.new_level(MAP_PATH)


def build_shell(m):
    # Floor, slab ceiling and three walls; the front (-Y) is mostly the open roll-up door.
    block("Floor", CUBE, (0, 0, -10), (980, 780, 20), m["MI_Concrete"])
    block("Ceiling", CUBE, (0, 0, 370), (980, 780, 20), m["MI_PaintedDrywall"])
    block("BackWall", CUBE, (0, 390, 180), (980, 20, 360), m["MI_PaintedDrywall"])
    block("LeftWall", CUBE, (-490, 0, 180), (20, 780, 360), m["MI_PaintedDrywall"])
    block("RightWall", CUBE, (490, 0, 180), (20, 780, 360), m["MI_PaintedDrywall"])
    block("FrontWallLeft", CUBE, (-400, -390, 180), (180, 20, 360), m["MI_PaintedDrywall"])
    block("FrontWallRight", CUBE, (400, -390, 180), (180, 20, 360), m["MI_PaintedDrywall"])
    block("DoorHeader", CUBE, (0, -390, 320), (620, 20, 80), m["MI_PaintedDrywall"])
    block("RollUpDoor", CUBE, (0, -380, 300), (600, 30, 40), m["MI_Gunmetal"])

    # Driveway and street outside.
    block("Driveway", CUBE, (0, -1000, -12), (700, 1200, 20), m["MI_Concrete"], folder="Outside")
    block("Street", CUBE, (0, -2100, -14), (4000, 1000, 20), m["MI_Asphalt"], folder="Outside")
    block("StreetlightPole", CYLINDER, (520, -1700, 300), (18, 18, 600), m["MI_Gunmetal"], folder="Outside")
    block("StreetlightHead", CUBE, (440, -1700, 600), (180, 40, 20), m["MI_Gunmetal"], folder="Outside")


def build_benches(m):
    # Three benches along the back wall: build, wiring, coding.
    for label, x in (("Build", -280), ("Wiring", 0), ("Coding", 280)):
        block(f"{label}BenchTop", CUBE, (x, 330, 90), (220, 80, 8), m["MI_WorkbenchWood"], folder="Benches")
        block(f"{label}BenchShelf", CUBE, (x, 330, 25), (210, 70, 4), m["MI_WorkbenchWood"], folder="Benches")
        for dx in (-100, 100):
            for dy in (-34, 34):
                block(f"{label}BenchLeg", CUBE, (x + dx, 330 + dy, 45), (6, 6, 90), m["MI_Gunmetal"], folder="Benches")
        block(f"{label}Pegboard", CUBE, (x, 378, 200), (220, 4, 140), m["MI_Pegboard"], folder="Benches")

    # The Hornets' starter bot on the build bench: frame, two wheels, spinner bar.
    block("StarterBotFrame", CUBE, (-280, 325, 108), (60, 40, 12), m["MI_HornetYellow"], folder="Benches")
    for side in (-1, 1):
        block("StarterBotWheel", CYLINDER, (-280 + side * 34, 325, 108), (22, 22, 8), m["MI_RubberTire"],
              folder="Benches", rotation=(90, 0, 0))
    block("StarterBotSpinner", CUBE, (-280, 300, 122), (70, 6, 3), m["MI_BrushedSteel"], folder="Benches")

    # A wiring board on the wiring bench: dark panel with a glowing cyan trace.
    block("WiringBoard", CUBE, (0, 330, 96), (90, 60, 3), m["MI_Gunmetal"], folder="Benches")
    block("WiringTrace", CUBE, (0, 330, 98), (70, 2, 1), m["MI_NeonCyan"], folder="Benches")

    # Coding bench: a monitor glowing warm.
    block("Monitor", CUBE, (280, 350, 130), (70, 4, 42), m["MI_WarmPanel"], folder="Benches")

    # Dad's hobby bot under a drop cloth, front-left corner by the door.
    block("HobbyBotSheet", CUBE, (-370, -230, 40), (130, 110, 80), m["MI_DropCloth"], folder="Props")
    block("HobbyBotSheetTop", SPHERE, (-370, -230, 80), (130, 110, 30), m["MI_DropCloth"], folder="Props")

    # Neon accents: cyan along the back wall, a magenta strip by the door for the nights.
    block("NeonStripBack", CUBE, (0, 384, 300), (900, 2, 3), m["MI_NeonCyan"], folder="Props")
    block("NeonStripDoor", CUBE, (-488, -200, 220), (2, 300, 3), m["MI_NeonMagenta"], folder="Props")


def build_lighting():
    # Moonlight and night sky.
    light(unreal.DirectionalLight, unreal.DirectionalLightComponent, "Moon", (0, 0, 2000), rotation=(-25, 70, 0),
          intensity=0.6, light_color=unreal.LinearColor(0.55, 0.65, 1.0, 1.0), atmosphere_sun_light=True)
    sky = _spawn(unreal.SkyAtmosphere, (0, 0, 0))
    _tag(sky, "Lighting")
    light(unreal.SkyLight, unreal.SkyLightComponent, "SkyLight", (0, 0, 500), real_time_capture=True, intensity=1.0)
    fog = _spawn(unreal.ExponentialHeightFog, (0, 0, -100))
    _tag(fog, "Lighting")
    fog_component = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
    prop(fog_component, "fog_density", 0.02)
    prop(fog_component, "volumetric_fog", True)

    # Warm work lights over each bench (rect lights read like shop fluorescents).
    for x in (-280, 0, 280):
        light(unreal.RectLight, unreal.RectLightComponent, "BenchLight", (x, 300, 340), rotation=(-90, 0, 0),
              intensity_units=unreal.LightUnits.LUMENS, intensity=2200.0, use_temperature=True, temperature=4300.0,
              source_width=120.0, source_height=20.0, attenuation_radius=900.0)

    # One cool overhead fixture in the middle of the room.
    light(unreal.RectLight, unreal.RectLightComponent, "Overhead", (0, -40, 355), rotation=(-90, 0, 0),
          intensity_units=unreal.LightUnits.LUMENS, intensity=1500.0, use_temperature=True, temperature=5600.0,
          source_width=150.0, source_height=25.0, attenuation_radius=1000.0)

    # Neon spill: cyan at the back, magenta by the door.
    light(unreal.PointLight, unreal.PointLightComponent, "NeonCyanSpill", (0, 360, 290),
          intensity_units=unreal.LightUnits.LUMENS, intensity=600.0,
          light_color=unreal.LinearColor(0.25, 0.88, 1.0, 1.0), attenuation_radius=600.0)
    light(unreal.PointLight, unreal.PointLightComponent, "NeonMagentaSpill", (-460, -200, 220),
          intensity_units=unreal.LightUnits.LUMENS, intensity=500.0,
          light_color=unreal.LinearColor(1.0, 0.25, 0.7, 1.0), attenuation_radius=500.0)

    # Sodium streetlight pooling on the driveway.
    light(unreal.SpotLight, unreal.SpotLightComponent, "Streetlight", (440, -1700, 590), rotation=(-90, 0, 0),
          intensity_units=unreal.LightUnits.LUMENS, intensity=9000.0, use_temperature=True, temperature=2100.0,
          outer_cone_angle=55.0, inner_cone_angle=30.0, attenuation_radius=1600.0)

    # Post-processing: Lumen everywhere, filmic touches.
    volume = _spawn(unreal.PostProcessVolume, (0, 0, 0))
    _tag(volume, "Lighting")
    prop(volume, "unbound", True)
    settings = volume.get_editor_property("settings")
    for key, value in (
        ("dynamic_global_illumination_method", unreal.DynamicGlobalIlluminationMethod.LUMEN),
        ("reflection_method", unreal.ReflectionMethod.LUMEN),
        ("lumen_final_gather_quality", 2.0),
        ("bloom_intensity", 0.6),
        ("vignette_intensity", 0.35),
        ("film_grain_intensity", 0.06),
        ("auto_exposure_bias", 0.7),
    ):
        prop(settings, f"override_{key}", True)
        prop(settings, key, value)
    volume.set_editor_property("settings", settings)


def build_stations():
    station_class = unreal.load_class(None, "/Script/SteelCircuit.SCInteractionStation")
    if station_class is None:
        warn("SCInteractionStation not found. Build the C++ project first.")
        return

    def station(name, kind, location, display, action, **extra):
        actor = _spawn(station_class, location)
        actor.set_actor_label(name)
        prop(actor, "station_type", getattr(unreal.SCStationType, kind))
        prop(actor, "display_name", unreal.Text(display))
        prop(actor, "action_text", unreal.Text(action))
        for key, value in extra.items():
            prop(actor, key, value)
        _tag(actor, "Stations")

    station("Station_Build", "BUILD_BENCH", (-280, 250, 0), "BUILD BENCH", "Build and paint your bot")
    station("Station_Wiring", "WIRING_BENCH", (0, 250, 0), "WIRING BENCH", "Wire the electronics")
    station("Station_Coding", "CODING_BENCH", (280, 250, 0), "CODING BENCH", "Write assist code")
    station("Station_Calendar", "STORY_TRIGGER", (420, 150, 0), "FAMILY CALENDAR", "Go to the next story beat")
    # The driveway leads to the next league match when one is due, otherwise to the warehouse.
    warehouse = "/Game/Maps/Warehouse"
    door = {"goes_to_matches": True}
    if unreal.EditorAssetLibrary.does_asset_exist(warehouse):
        door["destination_level"] = unreal.load_asset(warehouse)
    station("Station_Driveway", "DOOR", (0, -330, 0), "DRIVEWAY", "Head out (next match or the warehouse)", **door)


def run():
    materials = sc_materials.run()

    open_map()
    build_shell(materials)
    build_benches(materials)
    build_lighting()
    build_stations()

    start = _spawn(unreal.PlayerStart, (0, -150, 100), rotation=(0, 90, 0))
    _tag(start, "Gameplay")

    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    game_mode = unreal.load_class(None, "/Script/SteelCircuit.SCGameMode")
    if game_mode is not None:
        prop(world.get_world_settings(), "default_game_mode", game_mode)

    level_subsystem.save_current_level()
    log(f"Garage built and saved to {MAP_PATH}.")


if __name__ == "__main__":
    run()
