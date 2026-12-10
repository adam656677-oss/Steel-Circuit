"""Builds /Game/Maps/Warehouse: the abandoned warehouse where the bots first fight (Phase 2 Training Mode).

Layout, in centimetres, origin at the centre of the ring's top surface:
  - 13 m square steel ring raised 3 m over the warehouse floor; off the edge is a ring-out
  - hazard striping round the ring edge, neon corner posts (cyan and magenta)
  - a 44 m x 32 m warehouse shell, 11 m to the roof trusses, tall windows letting in moonlight
  - bleachers on two sides, crates and pallet racking around the walls
  - a truss rig over the ring with work lights, sodium lamps hanging over the floor, volumetric haze
The ring is marked for the game mode with tagged actors: SC_ArenaCenter, SC_PlayerStart, SC_OpponentStart.
"""
import unreal

import sc_materials
from sc_build_garage import CUBE, CYLINDER, _spawn, _tag, block, clear_generated, level_subsystem, light
from sc_common import GEN_TAG, log, prop, warn

MAP_PATH = "/Game/Maps/Warehouse"

RING_HALF = 650.0       # must match ASCArenaGameMode.ArenaHalfExtent
RING_DROP = 300.0       # ring top to warehouse floor
FLOOR_Z = -RING_DROP


def open_map():
    if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
        level_subsystem.load_level(MAP_PATH)
        clear_generated()
    else:
        level_subsystem.new_level(MAP_PATH)


def build_shell(m):
    # Warehouse floor and walls.
    block("WarehouseFloor", CUBE, (0, 0, FLOOR_Z - 10), (4400, 3200, 20), m["MI_Concrete"])
    block("WallNorth", CUBE, (0, 1600, FLOOR_Z + 550), (4400, 30, 1100), m["MI_PaintedDrywall"])
    block("WallSouth", CUBE, (0, -1600, FLOOR_Z + 550), (4400, 30, 1100), m["MI_PaintedDrywall"])
    block("WallEast", CUBE, (2200, 0, FLOOR_Z + 550), (30, 3200, 1100), m["MI_PaintedDrywall"])
    block("WallWest", CUBE, (-2200, 0, FLOOR_Z + 550), (30, 3200, 1100), m["MI_PaintedDrywall"])
    block("Roof", CUBE, (0, 0, FLOOR_Z + 1120), (4400, 3200, 20), m["MI_Gunmetal"])

    # Tall windows on the long walls, glowing faintly with the night outside.
    for x in range(-1800, 1801, 600):
        block("WindowNorth", CUBE, (x, 1580, FLOOR_Z + 700), (380, 6, 420), m["MI_WindowNight"], folder="Shell")
        block("WindowSouth", CUBE, (x, -1580, FLOOR_Z + 700), (380, 6, 420), m["MI_WindowNight"], folder="Shell")

    # Roof trusses: rusted steel beams across the short span.
    for x in range(-2000, 2001, 500):
        block("Truss", CUBE, (x, 0, FLOOR_Z + 1060), (40, 3200, 60), m["MI_RustedSteel"], folder="Shell")
    for y in (-1000, 0, 1000):
        block("Purlin", CUBE, (0, y, FLOOR_Z + 1030), (4400, 25, 25), m["MI_RustedSteel"], folder="Shell")

    # Steel columns.
    for x in (-2000, -1000, 1000, 2000):
        for y in (-1450, 1450):
            block("Column", CUBE, (x, y, FLOOR_Z + 550), (40, 40, 1100), m["MI_RustedSteel"], folder="Shell")


def build_ring(m):
    side = RING_HALF * 2
    # The ring: a steel deck on a concrete plinth.
    block("RingPlinth", CUBE, (0, 0, -RING_DROP / 2 - 10), (side - 40, side - 40, RING_DROP - 20), m["MI_Concrete"], folder="Ring")
    block("RingDeck", CUBE, (0, 0, -10), (side, side, 20), m["MI_ArenaSteel"], folder="Ring")

    # Deck plate seams.
    for i in range(-2, 3):
        offset = i * side / 5
        block("Seam", CUBE, (offset, 0, 0.5), (3, side, 1), m["MI_Gunmetal"], folder="Ring")
        block("Seam", CUBE, (0, offset, 0.5), (side, 3, 1), m["MI_Gunmetal"], folder="Ring")

    # Hazard striping round the edge: alternating yellow and black blocks.
    stripe = 60.0
    count = int(side // stripe)
    for i in range(count):
        pos = -RING_HALF + stripe * (i + 0.5)
        mat = m["MI_HazardYellow"] if i % 2 == 0 else m["MI_PitBlack"]
        for x, y, sx, sy in ((pos, RING_HALF - 15, stripe, 30), (pos, -RING_HALF + 15, stripe, 30),
                             (RING_HALF - 15, pos, 30, stripe), (-RING_HALF + 15, pos, 30, stripe)):
            block("Hazard", CUBE, (x, y, 1), (sx, sy, 2), mat, folder="Ring")

    # Centre mark and start lines.
    block("CentreMark", CYLINDER, (0, 0, 1), (120, 120, 2), m["MI_Gunmetal"], folder="Ring")
    block("StartLinePlayer", CUBE, (-350, 0, 1.5), (8, 180, 2), m["MI_NeonCyan"], folder="Ring")
    block("StartLineOpponent", CUBE, (350, 0, 1.5), (8, 180, 2), m["MI_NeonMagenta"], folder="Ring")

    # Corner posts with neon caps: cyan on the player's side, magenta on the opponent's.
    for x in (-1, 1):
        for y in (-1, 1):
            neon = m["MI_NeonCyan"] if x < 0 else m["MI_NeonMagenta"]
            px, py = x * (RING_HALF + 60), y * (RING_HALF + 60)
            block("CornerPost", CYLINDER, (px, py, FLOOR_Z + 260), (24, 24, 520), m["MI_Gunmetal"], folder="Ring")
            block("CornerNeon", CYLINDER, (px, py, 140), (30, 30, 40), neon, folder="Ring")

    # The pit floor around the ring is dark and scattered with scrap.
    block("PitApron", CUBE, (0, 0, FLOOR_Z + 1), (side + 600, side + 600, 2), m["MI_PitBlack"], folder="Ring")
    scrap = ((-900, 400, 20), (820, -500, 55), (300, 880, 120), (-500, -860, 200), (950, 700, 300))
    for x, y, yaw in scrap:
        block("Scrap", CUBE, (x, y, FLOOR_Z + 12), (90, 40, 24), m["MI_RustedSteel"], folder="Ring", rotation=(0, yaw, 8))


def build_props(m):
    # Bleachers on the long sides: stepped rows.
    for side in (-1, 1):
        for row in range(5):
            y = side * (1100 + row * 70)
            block("Bleacher", CUBE, (0, y, FLOOR_Z + 30 + row * 45), (2200, 70, 12), m["MI_RustedSteel"], folder="Props")
            block("BleacherRiser", CUBE, (0, y + side * 30, FLOOR_Z + 15 + row * 45), (2200, 8, 30 + row * 90), m["MI_Gunmetal"], folder="Props")

    # Crates and pallet racking along the short walls.
    crates = ((-1950, -1200, 0), (-1950, -1080, 15), (-1820, -1200, 4), (-1950, -1200, 1),
              (1900, 1150, 10), (1780, 1150, 0), (1900, 1030, 30), (1900, 1150, 1))
    for i, (x, y, yaw) in enumerate(crates):
        stacked = i in (3, 7)
        z = FLOOR_Z + (150 if stacked else 50)
        block("Crate", CUBE, (x, y, z), (100, 100, 100), m["MI_CrateWood"], folder="Props", rotation=(0, yaw, 0))
    for y in (-600, 0, 600):
        for level in (0, 1, 2):
            block("RackShelf", CUBE, (2080, y, FLOOR_Z + 40 + level * 160), (120, 500, 8), m["MI_HazardYellow"], folder="Props")
        for dy in (-245, 245):
            block("RackUpright", CUBE, (2080, y + dy, FLOOR_Z + 200), (12, 12, 400), m["MI_Gunmetal"], folder="Props")

    # A rolled-up loading door on the west wall.
    block("LoadingDoor", CUBE, (-2180, 0, FLOOR_Z + 300), (10, 600, 600), m["MI_Gunmetal"], folder="Props")
    block("LoadingDoorRoll", CYLINDER, (-2170, 0, FLOOR_Z + 640), (60, 60, 620), m["MI_RustedSteel"], folder="Props", rotation=(0, 0, 90))

    # Lighting truss over the ring.
    rig_z = 700
    for y in (-RING_HALF, RING_HALF):
        block("RigBeam", CUBE, (0, y, rig_z), (side_len(), 30, 30), m["MI_Gunmetal"], folder="Rig")
    for x in (-RING_HALF, RING_HALF):
        block("RigBeam", CUBE, (x, 0, rig_z), (30, side_len(), 30), m["MI_Gunmetal"], folder="Rig")
    for x in (-RING_HALF, RING_HALF):
        for y in (-RING_HALF, RING_HALF):
            block("RigChain", CYLINDER, (x, y, rig_z + 210), (4, 4, 400), m["MI_Gunmetal"], folder="Rig")

    # Hanging sodium lamps over the warehouse floor.
    for x, y in ((-1500, -900), (-1500, 900), (1500, -900), (1500, 900)):
        block("LampShade", CYLINDER, (x, y, FLOOR_Z + 780), (80, 80, 20), m["MI_Gunmetal"], folder="Rig")
        block("LampBulb", CYLINDER, (x, y, FLOOR_Z + 766), (50, 50, 8), m["MI_SodiumGlow"], folder="Rig")
        block("LampCord", CYLINDER, (x, y, FLOOR_Z + 960), (3, 3, 340), m["MI_Gunmetal"], folder="Rig")


def side_len():
    return RING_HALF * 2 + 60


def build_lighting():
    # Moonlight through the windows; the inside is dark apart from the rig.
    light(unreal.DirectionalLight, unreal.DirectionalLightComponent, "Moon", (0, 0, 3000), rotation=(-35, 60, 0),
          intensity=0.4, light_color=unreal.LinearColor(0.5, 0.6, 1.0, 1.0), atmosphere_sun_light=True)
    sky = _spawn(unreal.SkyAtmosphere, (0, 0, 0))
    _tag(sky, "Lighting")
    light(unreal.SkyLight, unreal.SkyLightComponent, "SkyLight", (0, 0, 800), real_time_capture=True, intensity=0.6)

    # Haze so the rig lights cut visible beams.
    fog = _spawn(unreal.ExponentialHeightFog, (0, 0, FLOOR_Z))
    _tag(fog, "Lighting")
    fog_component = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
    prop(fog_component, "fog_density", 0.03)
    prop(fog_component, "volumetric_fog", True)
    prop(fog_component, "volumetric_fog_scattering_distribution", 0.6)

    # Work lights on the rig, angled into the ring from each side.
    for x, y, yaw in ((-RING_HALF, 0, 0), (RING_HALF, 0, 180), (0, -RING_HALF, 90), (0, RING_HALF, -90)):
        light(unreal.SpotLight, unreal.SpotLightComponent, "RigSpot", (x, y, 680), rotation=(-55, yaw, 0),
              intensity_units=unreal.LightUnits.LUMENS, intensity=14000.0, use_temperature=True, temperature=5200.0,
              outer_cone_angle=42.0, inner_cone_angle=24.0, attenuation_radius=2200.0, volumetric_scattering_intensity=2.0)
    # A soft top light so bots read from above.
    light(unreal.RectLight, unreal.RectLightComponent, "RingTop", (0, 0, 690), rotation=(-90, 0, 0),
          intensity_units=unreal.LightUnits.LUMENS, intensity=6000.0, use_temperature=True, temperature=6000.0,
          source_width=600.0, source_height=600.0, attenuation_radius=1800.0)

    # Sodium lamps over the floor.
    for x, y in ((-1500, -900), (-1500, 900), (1500, -900), (1500, 900)):
        light(unreal.SpotLight, unreal.SpotLightComponent, "SodiumLamp", (x, y, FLOOR_Z + 750), rotation=(-90, 0, 0),
              intensity_units=unreal.LightUnits.LUMENS, intensity=5000.0, use_temperature=True, temperature=2100.0,
              outer_cone_angle=60.0, inner_cone_angle=35.0, attenuation_radius=1400.0)

    # Neon spill from the corner posts.
    for x in (-1, 1):
        for y in (-1, 1):
            colour = unreal.LinearColor(0.25, 0.88, 1.0, 1.0) if x < 0 else unreal.LinearColor(1.0, 0.25, 0.7, 1.0)
            light(unreal.PointLight, unreal.PointLightComponent, "CornerGlow",
                  (x * (RING_HALF + 60), y * (RING_HALF + 60), 150),
                  intensity_units=unreal.LightUnits.LUMENS, intensity=900.0, light_color=colour, attenuation_radius=700.0)

    volume = _spawn(unreal.PostProcessVolume, (0, 0, 0))
    _tag(volume, "Lighting")
    prop(volume, "unbound", True)
    settings = volume.get_editor_property("settings")
    for key, value in (
        ("dynamic_global_illumination_method", unreal.DynamicGlobalIlluminationMethod.LUMEN),
        ("reflection_method", unreal.ReflectionMethod.LUMEN),
        ("lumen_final_gather_quality", 2.0),
        ("bloom_intensity", 0.9),
        ("vignette_intensity", 0.45),
        ("film_grain_intensity", 0.08),
        ("auto_exposure_bias", 0.5),
        ("motion_blur_amount", 0.25),
    ):
        prop(settings, f"override_{key}", True)
        prop(settings, key, value)
    volume.set_editor_property("settings", settings)


def build_markers():
    """The three tagged points the arena game mode looks for."""
    def marker(name, tag, location, yaw=0.0):
        actor = _spawn(unreal.TargetPoint, location, rotation=(0, yaw, 0))
        actor.set_actor_label(name)
        _tag(actor, "Gameplay")
        actor.set_editor_property("tags", [unreal.Name(GEN_TAG), unreal.Name(tag)])
        return actor

    marker("ArenaCenter", "SC_ArenaCenter", (0, 0, 0))
    marker("PlayerStart_Bot", "SC_PlayerStart", (-350, 0, 40), 0.0)
    marker("OpponentStart_Bot", "SC_OpponentStart", (350, 0, 40), 180.0)
    # The engine wants a PlayerStart even though the game mode spawns the bots itself.
    start = _spawn(unreal.PlayerStart, (-350, 0, 120))
    _tag(start, "Gameplay")


def run(materials=None):
    materials = materials or sc_materials.run()

    open_map()
    build_shell(materials)
    build_ring(materials)
    build_props(materials)
    build_lighting()
    build_markers()

    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    game_mode = unreal.load_class(None, "/Script/SteelCircuit.SCArenaGameMode")
    if game_mode is not None:
        prop(world.get_world_settings(), "default_game_mode", game_mode)
    else:
        warn("SCArenaGameMode not found. Build the C++ project first.")

    level_subsystem.save_current_level()
    log(f"Warehouse built and saved to {MAP_PATH}.")


if __name__ == "__main__":
    run()
