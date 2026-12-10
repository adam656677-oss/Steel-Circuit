"""Builds the eight league venues under /Game/Maps/Arenas (Phase 3).

School League: three school gyms (Hollis Park, St. Bartholomew, Whitaker) and the Coliseum.
Neon League pits: the Hull (a ship's flooded hold), the Underpass, the Kiln (an old foundry)
and the Vault (Viktor Lang's private arena).

Every venue shares the same skeleton, in centimetres with the origin at the centre of the ring's
top surface: a square ring (its size comes from Data/League/League.json), a drop off its edges
for ring-outs, the tagged markers the arena game mode looks for (SC_ArenaCenter, SC_PlayerStart,
SC_OpponentStart), crowd stands (SCCrowd), hazards (SCArenaHazard), lighting and post-processing.
Each venue's look is its own function. Safe to run again: generated actors are rebuilt in place.
"""
import math

import unreal

import sc_materials
from sc_build_garage import CUBE, CYLINDER, SPHERE, _spawn, _tag, block, clear_generated, level_subsystem, light
from sc_common import GEN_TAG, enum_value, load_json, log, prop, warn

ARENA_DIR = "/Game/Maps/Arenas"

CYAN = unreal.LinearColor(0.25, 0.88, 1.0, 1.0)
MAGENTA = unreal.LinearColor(1.0, 0.25, 0.7, 1.0)


def rgb(values):
    return unreal.LinearColor(values[0], values[1], values[2], 1.0)


# Shared pieces ---------------------------------------------------------------------------


class Venue:
    """What a venue builder needs: its league entry, the ring size and the material palette."""

    def __init__(self, entry, teams, materials):
        self.id = entry["id"]
        self.name = entry["name"]
        self.league = entry["league"]
        self.map = entry["map"]
        self.half = float(entry["ring_half"])
        self.crowd = int(entry["crowd"])
        self.teams = teams
        self.m = materials

    def team_colours(self, *ids):
        out = []
        for team_id in ids:
            team = self.teams.get(team_id)
            if team:
                out.append(rgb(team["paint"]))
                out.append(rgb(team["trim"]))
        return out


def open_map(path):
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        level_subsystem.load_level(path)
        clear_generated()
    else:
        level_subsystem.new_level(path)


def ring(v, deck, plinth, drop, edge_a, edge_b, folder="Ring"):
    """The square ring: deck, plinth down to the floor, striped edge, seams, start lines."""
    side = v.half * 2
    block("RingPlinth", CUBE, (0, 0, -drop / 2 - 10), (side - 40, side - 40, drop - 20), plinth, folder=folder)
    block("RingDeck", CUBE, (0, 0, -10), (side, side, 20), deck, folder=folder)
    for i in range(-2, 3):
        offset = i * side / 5
        block("Seam", CUBE, (offset, 0, 0.5), (3, side, 1), v.m["MI_Gunmetal"], folder=folder)
        block("Seam", CUBE, (0, offset, 0.5), (side, 3, 1), v.m["MI_Gunmetal"], folder=folder)
    stripe = 60.0
    count = int(side // stripe)
    for i in range(count):
        pos = -v.half + stripe * (i + 0.5)
        mat = edge_a if i % 2 == 0 else edge_b
        for x, y, sx, sy in ((pos, v.half - 15, stripe, 30), (pos, -v.half + 15, stripe, 30),
                             (v.half - 15, pos, 30, stripe), (-v.half + 15, pos, 30, stripe)):
            block("EdgeStripe", CUBE, (x, y, 1), (sx, sy, 2), mat, folder=folder)
    start = v.half * 0.55
    block("StartLinePlayer", CUBE, (-start, 0, 1.5), (8, 180, 2), v.m["MI_NeonCyan"], folder=folder)
    block("StartLineOpponent", CUBE, (start, 0, 1.5), (8, 180, 2), v.m["MI_NeonMagenta"], folder=folder)


def corner_posts(v, height, cap_a, cap_b, floor_z, folder="Ring"):
    for x in (-1, 1):
        for y in (-1, 1):
            px, py = x * (v.half + 60), y * (v.half + 60)
            block("CornerPost", CYLINDER, (px, py, (floor_z + height) / 2), (24, 24, height - floor_z), v.m["MI_Gunmetal"], folder=folder)
            block("CornerCap", CYLINDER, (px, py, height), (32, 32, 36), cap_a if x < 0 else cap_b, folder=folder)


def markers(v):
    """The three tagged points the arena game mode looks for, plus the PlayerStart the engine wants."""
    def marker(name, tag, location, yaw=0.0):
        actor = _spawn(unreal.TargetPoint, location, rotation=(0, yaw, 0))
        actor.set_actor_label(name)
        _tag(actor, "Gameplay")
        actor.set_editor_property("tags", [unreal.Name(GEN_TAG), unreal.Name(tag)])
        return actor

    start = v.half * 0.55
    marker("ArenaCenter", "SC_ArenaCenter", (0, 0, 0))
    marker("PlayerStart_Bot", "SC_PlayerStart", (-start, 0, 40), 0.0)
    marker("OpponentStart_Bot", "SC_OpponentStart", (start, 0, 40), 180.0)
    player_start = _spawn(unreal.PlayerStart, (-start, 0, 120))
    _tag(player_start, "Gameplay")


_hazard_class = None
_crowd_class = None


def hazard(kind, location, yaw=0.0, size=90.0, period=8.0, phase=0.0, damage=1.0):
    global _hazard_class
    _hazard_class = _hazard_class or unreal.load_class(None, "/Script/SteelCircuit.SCArenaHazard")
    if _hazard_class is None:
        warn("SCArenaHazard not found. Build the C++ project first.")
        return None
    actor = _spawn(_hazard_class, location, rotation=(0, yaw, 0))
    actor.set_actor_label(f"Hazard_{kind}")
    prop(actor, "hazard_type", enum_value(unreal.SCHazardType, kind))
    prop(actor, "size", float(size))
    prop(actor, "period", float(period))
    prop(actor, "phase_offset", float(phase))
    prop(actor, "damage_scale", float(damage))
    return _tag(actor, "Hazards")


def crowd(location, yaw, count, rows, width, shirts, phones=False, seed=7, row_depth=80.0, row_rise=45.0):
    """A block of fans. The crowd's +X faces the ring; rows climb backwards from there."""
    global _crowd_class
    _crowd_class = _crowd_class or unreal.load_class(None, "/Script/SteelCircuit.SCCrowd")
    if _crowd_class is None:
        warn("SCCrowd not found. Build the C++ project first.")
        return None
    actor = _spawn(_crowd_class, location, rotation=(0, yaw, 0))
    actor.set_actor_label("Crowd")
    prop(actor, "count", int(count))
    prop(actor, "rows", int(rows))
    prop(actor, "width", float(width))
    prop(actor, "row_depth", float(row_depth))
    prop(actor, "row_rise", float(row_rise))
    prop(actor, "shirts", shirts)
    prop(actor, "phone_lights", phones)
    prop(actor, "seed", int(seed))
    return _tag(actor, "Crowd")


def stands(v, floor_z, distance, rows, width, material, sides, folder="Stands"):
    """Stepped bleachers. sides: which of 'N', 'S', 'E', 'W' get them. Returns the seat positions for crowds."""
    seats = []
    for s in sides:
        # (axis direction away from the ring, yaw that faces the ring)
        out = {"N": ((0, 1), -90.0), "S": ((0, -1), 90.0), "E": ((1, 0), 180.0), "W": ((-1, 0), 0.0)}[s]
        (dx, dy), yaw = out
        along_x = dy != 0
        for row in range(rows):
            d = distance + row * 80
            z = floor_z + 25 + row * 45
            loc = (dx * d, dy * d, z)
            size = (width, 80, 12) if along_x else (80, width, 12)
            block("Bleacher", CUBE, loc, size, material, folder=folder)
            riser = (dx * (d + 38), dy * (d + 38), floor_z + (z - floor_z) / 2)
            rsize = (width, 6, z - floor_z) if along_x else (6, width, z - floor_z)
            block("BleacherRiser", CUBE, riser, rsize, v.m["MI_Gunmetal"], folder=folder)
        seats.append(((dx * distance, dy * distance, floor_z + 40), yaw))
    return seats


def fill_stands(v, seats, rows, width, shirts, phones=False):
    per = max(10, v.crowd // max(1, len(seats)))
    for i, (loc, yaw) in enumerate(seats):
        crowd(loc, yaw, per, rows, width * 0.92, shirts, phones=phones, seed=11 + i * 17)


def post_process(exposure=0.5, bloom=0.9, vignette=0.4, grain=0.06, temperature=None, saturation=None):
    volume = _spawn(unreal.PostProcessVolume, (0, 0, 0))
    _tag(volume, "Lighting")
    prop(volume, "unbound", True)
    settings = volume.get_editor_property("settings")
    values = [
        ("dynamic_global_illumination_method", unreal.DynamicGlobalIlluminationMethod.LUMEN),
        ("reflection_method", unreal.ReflectionMethod.LUMEN),
        ("lumen_final_gather_quality", 2.0),
        ("bloom_intensity", bloom),
        ("vignette_intensity", vignette),
        ("film_grain_intensity", grain),
        ("auto_exposure_bias", exposure),
        ("motion_blur_amount", 0.25),
    ]
    if temperature is not None:
        values.append(("white_temp", temperature))
    if saturation is not None:
        values.append(("color_saturation", unreal.Vector4(saturation, saturation, saturation, 1.0)))
    for key, value in values:
        prop(settings, f"override_{key}", True)
        prop(settings, key, value)
    volume.set_editor_property("settings", settings)


def sky_and_fog(fog_z, density, moon=0.0, sky=0.5, fog_colour=None):
    if moon > 0.0:
        light(unreal.DirectionalLight, unreal.DirectionalLightComponent, "Moon", (0, 0, 3000), rotation=(-35, 60, 0),
              intensity=moon, light_color=unreal.LinearColor(0.5, 0.6, 1.0, 1.0), atmosphere_sun_light=True)
        atmosphere = _spawn(unreal.SkyAtmosphere, (0, 0, 0))
        _tag(atmosphere, "Lighting")
    light(unreal.SkyLight, unreal.SkyLightComponent, "SkyLight", (0, 0, 800), real_time_capture=True, intensity=sky)
    fog = _spawn(unreal.ExponentialHeightFog, (0, 0, fog_z))
    _tag(fog, "Lighting")
    component = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
    prop(component, "fog_density", density)
    prop(component, "volumetric_fog", True)
    prop(component, "volumetric_fog_scattering_distribution", 0.6)
    if fog_colour is not None:
        prop(component, "volumetric_fog_albedo", unreal.Color(*fog_colour, 255))


def ring_spots(v, height, lumens, kelvin, count=4, cone=40.0):
    """Spotlights from a rig over the ring, angled in from each side."""
    for i in range(count):
        a = 2 * math.pi * i / count
        x, y = math.cos(a) * v.half, math.sin(a) * v.half
        yaw = math.degrees(a) + 180
        light(unreal.SpotLight, unreal.SpotLightComponent, "RingSpot", (x, y, height), rotation=(-55, yaw, 0),
              intensity_units=unreal.LightUnits.LUMENS, intensity=lumens, use_temperature=True, temperature=kelvin,
              outer_cone_angle=cone, inner_cone_angle=cone * 0.55, attenuation_radius=height * 3.5,
              volumetric_scattering_intensity=2.0)
    light(unreal.RectLight, unreal.RectLightComponent, "RingTop", (0, 0, height + 10), rotation=(-90, 0, 0),
          intensity_units=unreal.LightUnits.LUMENS, intensity=lumens * 0.45, use_temperature=True, temperature=kelvin,
          source_width=v.half, source_height=v.half, attenuation_radius=height * 3.0)


def coloured_point(name, location, colour, lumens, radius):
    light(unreal.PointLight, unreal.PointLightComponent, name, location,
          intensity_units=unreal.LightUnits.LUMENS, intensity=lumens, light_color=colour, attenuation_radius=radius)


def rig(v, z, material):
    side = v.half * 2 + 60
    for y in (-v.half, v.half):
        block("RigBeam", CUBE, (0, y, z), (side, 30, 30), material, folder="Rig")
    for x in (-v.half, v.half):
        block("RigBeam", CUBE, (x, 0, z), (30, side, 30), material, folder="Rig")


# School gyms -----------------------------------------------------------------------------

GYM_STYLES = {
    # wall paint, pad colour, the home team's banner colours, the other schools in the stands
    "Gym_HollisPark": dict(wall="MI_Cinderblock", pad="MI_GymPad", home="Hornets", guests=("Gators", "Knights", "Comets"),
                           kelvin=4300.0, size=(3200, 2400, 900)),
    "Gym_StBartholomew": dict(wall="MI_WorkbenchWood", pad="MI_HullPaint", home="Mules", guests=("Muses", "Comets", "Hornets"),
                              kelvin=3600.0, size=(3600, 2600, 1100)),
    "Gym_Whitaker": dict(wall="MI_ArenaWhite", pad="MI_Gunmetal", home="Titans", guests=("Hornets", "Senators", "Knights"),
                         kelvin=6200.0, size=(3800, 2800, 1200)),
}


def build_gym(v):
    style = GYM_STYLES[v.id]
    m = v.m
    length, width, height = style["size"]
    floor_z = -60.0  # the ring is a low stage on the basketball court; off the edge is a ring-out

    # The court.
    block("Court", CUBE, (0, 0, floor_z - 10), (length, width, 20), m["MI_GymMaple"], folder="Gym")
    block("CenterCircle", CYLINDER, (0, 0, floor_z + 0.6), (360, 360, 1), m["MI_CourtLine"], folder="Gym")
    block("CenterCircleIn", CYLINDER, (0, 0, floor_z + 0.8), (350, 350, 1), m["MI_GymMaple"], folder="Gym")
    block("HalfLine", CUBE, (0, 0, floor_z + 0.5), (6, width - 200, 1), m["MI_CourtLine"], folder="Gym")
    for sx in (-1, 1):
        block("Baseline", CUBE, (sx * (length / 2 - 120), 0, floor_z + 0.5), (6, width - 200, 1), m["MI_CourtLine"], folder="Gym")
        block("Sideline", CUBE, (0, sx * (width / 2 - 100), floor_z + 0.5), (length - 240, 6, 1), m["MI_CourtLine"], folder="Gym")
        # Folded-up hoops on the end walls.
        block("Backboard", CUBE, (sx * (length / 2 - 60), 0, floor_z + 420), (6, 180, 110), m["MI_ArenaWhite"], folder="Gym")
        block("HoopArm", CUBE, (sx * (length / 2 - 30), 0, floor_z + 470), (60, 12, 12), m["MI_Gunmetal"], folder="Gym")

    # Walls, wall pads and the roof.
    for sy in (-1, 1):
        block("WallLong", CUBE, (0, sy * width / 2, floor_z + height / 2), (length, 30, height), m[style["wall"]], folder="Gym")
        block("WallPad", CUBE, (0, sy * (width / 2 - 20), floor_z + 100), (length, 10, 200), m[style["pad"]], folder="Gym")
    for sx in (-1, 1):
        block("WallEnd", CUBE, (sx * length / 2, 0, floor_z + height / 2), (30, width, height), m[style["wall"]], folder="Gym")
        block("WallPad", CUBE, (sx * (length / 2 - 20), 0, floor_z + 100), (10, width, 200), m[style["pad"]], folder="Gym")
    block("Roof", CUBE, (0, 0, floor_z + height + 10), (length, width, 20), m["MI_Gunmetal"], folder="Gym")
    for x in range(-int(length / 2) + 300, int(length / 2), 600):
        block("RoofTruss", CUBE, (x, 0, floor_z + height - 40), (30, width, 60), m["MI_Gunmetal"], folder="Gym")

    # The scoreboard and the home team's banners.
    block("Scoreboard", CUBE, (-length / 2 + 40, 0, floor_z + 600), (30, 420, 180), m["MI_PitBlack"], folder="Gym")
    block("ScoreboardDigits", CUBE, (-length / 2 + 58, 0, floor_z + 600), (4, 360, 120), m["MI_Scoreboard"], folder="Gym")
    for i, x in enumerate(range(-int(length / 2) + 500, int(length / 2) - 300, 450)):
        team_id = style["home"] if i % 2 == 0 else style["guests"][i // 2 % len(style["guests"])]
        mi = banner_material(v, team_id)
        block("Banner", CUBE, (x, width / 2 - 30, floor_z + height - 250), (160, 4, 260), mi, folder="Gym")

    # The stage the ring sits on: plywood, painted.
    ring(v, m["MI_ArenaSteel"], m["MI_PitBlack"], 60, m["MI_HazardYellow"], m["MI_PitBlack"])
    corner_posts(v, 110, m["MI_NeonCyan"], m["MI_NeonMagenta"], floor_z)
    # Safety rope (low polycarbonate panels on two sides so parents don't get hit).
    for sy in (-1, 1):
        block("SafetyPanel", CUBE, (0, sy * (v.half + 200), floor_z + 60), (v.half * 2 + 300, 4, 120), m["MI_WindowNight"], folder="Ring")

    # Folding bleachers on the long sides, judges' table at one end.
    seats = stands(v, floor_z, v.half + 380, 6, length * 0.7, m["MI_WorkbenchWood"], ("N", "S"))
    shirts = v.team_colours(style["home"], *style["guests"]) + [rgb((0.8, 0.8, 0.8)), rgb((0.1, 0.1, 0.12))]
    fill_stands(v, seats, 6, length * 0.7, shirts)
    block("JudgesTable", CUBE, (v.half + 330, 0, floor_z + 40), (80, 360, 80), m["MI_GymPad"], folder="Gym")
    for y in (-120, 0, 120):
        block("JudgeChair", CUBE, (v.half + 400, y, floor_z + 30), (50, 50, 60), m["MI_Gunmetal"], folder="Gym")

    # Hazards: Whitaker's arena has flipper panels; the others are flat.
    if v.id == "Gym_Whitaker":
        hazard("FloorFlipper", (0, v.half * 0.5, 0), yaw=90, size=70, period=9.0, phase=0.0)
        hazard("FloorFlipper", (0, -v.half * 0.5, 0), yaw=-90, size=70, period=9.0, phase=4.5)

    # Light: overhead gym lamps, with a theatrical rig over the ring for the broadcast.
    sky_and_fog(floor_z, 0.008, sky=0.8)
    for x in range(-int(length / 2) + 400, int(length / 2), 800):
        for y in (-width / 4, width / 4):
            block("GymLamp", CYLINDER, (x, y, floor_z + height - 90), (70, 70, 30), m["MI_WarmPanel"], folder="Lights")
            light(unreal.SpotLight, unreal.SpotLightComponent, "GymLamp", (x, y, floor_z + height - 110), rotation=(-90, 0, 0),
                  intensity_units=unreal.LightUnits.LUMENS, intensity=9000.0, use_temperature=True, temperature=style["kelvin"],
                  outer_cone_angle=65.0, inner_cone_angle=40.0, attenuation_radius=height * 2.0)
    rig(v, 650, m["MI_Gunmetal"])
    ring_spots(v, 640, 12000.0, 5600.0)
    post_process(exposure=0.8, bloom=0.6, vignette=0.3, grain=0.03)


def banner_material(v, team_id):
    """Team banners use the team's paint colour: a dynamic material isn't needed, the closest palette entry does."""
    team = v.teams.get(team_id)
    if not team:
        return v.m["MI_GymPad"]
    r, g, b = team["paint"]
    if r > 0.6 and g > 0.45:
        return v.m["MI_HornetYellow"]
    if r > g and r > b:
        return v.m["MI_HullPaint"]
    if g > r and g > b:
        return v.m["MI_NeonGreen"]
    return v.m["MI_GymPad"]


# The Coliseum ----------------------------------------------------------------------------


def build_coliseum(v):
    m = v.m
    floor_z = -150.0
    radius = 2600.0
    # A round arena floor, tiered seating all the way round, a jumbotron over the ring.
    block("Floor", CYLINDER, (0, 0, floor_z - 10), (radius * 2, radius * 2, 20), m["MI_PitBlack"], folder="Coliseum")
    block("FloorRing", CYLINDER, (0, 0, floor_z - 5), (v.half * 3.2, v.half * 3.2, 12), m["MI_ArenaWhite"], folder="Coliseum")
    ring(v, m["MI_ArenaSteel"], m["MI_ArenaWhite"], 150, m["MI_ArenaWhite"], m["MI_GoldTrim"])
    corner_posts(v, 160, m["MI_NeonCyan"], m["MI_NeonMagenta"], floor_z)

    # Tiers: concentric steps in 12 segments.
    tiers = 9
    segments = 12
    shirts = []
    for team_id in ("Hornets", "Titans", "Knights", "Gators", "Comets", "Mules", "Muses", "Senators"):
        shirts += v.team_colours(team_id)
    for s in range(segments):
        a = 2 * math.pi * s / segments
        yaw = math.degrees(a)
        for t in range(tiers):
            r = 1500 + t * 110
            z = floor_z + 40 + t * 70
            block("Tier", CUBE, (math.cos(a) * r, math.sin(a) * r, z), (110, 2 * math.pi * r / segments + 10, 20),
                  m["MI_Concrete"], folder="Stands", rotation=(0, yaw, 0))
        seat = (math.cos(a) * 1500, math.sin(a) * 1500, floor_z + 55)
        crowd(seat, yaw + 180, max(10, v.crowd // segments), tiers, 2 * math.pi * 1500 / segments * 0.9, shirts,
              phones=True, seed=30 + s, row_depth=110.0, row_rise=70.0)
    # Outer wall and roof ring.
    for s in range(24):
        a = 2 * math.pi * s / 24
        block("OuterWall", CUBE, (math.cos(a) * radius, math.sin(a) * radius, floor_z + 900), (40, 2 * math.pi * radius / 24 + 20, 1800),
              m["MI_Gunmetal"], folder="Coliseum", rotation=(0, math.degrees(a), 0))
        block("RoofRib", CUBE, (math.cos(a) * radius / 2, math.sin(a) * radius / 2, floor_z + 1800), (radius, 30, 40),
              m["MI_Gunmetal"], folder="Coliseum", rotation=(0, math.degrees(a), 0))

    # Jumbotron: four screens hung over the ring.
    for s in range(4):
        a = math.pi / 2 * s
        block("Jumbotron", CUBE, (math.cos(a) * 260, math.sin(a) * 260, 1100), (20, 460, 260), m["MI_Jumbotron"],
              folder="Rig", rotation=(0, math.degrees(a), 0))
    block("JumbotronCore", CUBE, (0, 0, 1100), (520, 520, 280), m["MI_Gunmetal"], folder="Rig")

    # Corner saws.
    for i, (sx, sy) in enumerate(((1, 1), (-1, 1), (-1, -1), (1, -1))):
        hazard("FloorSaw", (sx * v.half * 0.62, sy * v.half * 0.62, 0), yaw=45 + 90 * i, size=70, period=10.0, phase=2.5 * i)

    sky_and_fog(floor_z, 0.012, sky=0.35)
    rig(v, 800, m["MI_Gunmetal"])
    ring_spots(v, 800, 22000.0, 6000.0, count=8, cone=34.0)
    for s in range(8):
        a = 2 * math.pi * s / 8
        coloured_point("TierWash", (math.cos(a) * 1900, math.sin(a) * 1900, floor_z + 900), CYAN if s % 2 else MAGENTA, 6000.0, 1800.0)
    post_process(exposure=0.6, bloom=1.0, vignette=0.35, grain=0.04)


# Neon League pits ------------------------------------------------------------------------


def neon_shirts():
    return [rgb((0.08, 0.08, 0.09)), rgb((0.15, 0.15, 0.17)), rgb((0.3, 0.05, 0.08)), rgb((0.05, 0.1, 0.25)), rgb((0.4, 0.4, 0.42))]


def build_hull(v):
    """A cargo ship's hold: the ring is a steel deck over flooded bilge; a cargo hook swings through."""
    m = v.m
    water_z = -220.0
    length, width, height = 4200.0, 2400.0, 1300.0
    block("BilgeWater", CUBE, (0, 0, water_z - 10), (length, width, 20), m["MI_BilgeWater"], folder="Hull")
    block("HoldFloor", CUBE, (0, 0, water_z - 120), (length, width, 20), m["MI_RustedSteel"], folder="Hull")
    # Curved hull sides suggested by stepped plates.
    for sy in (-1, 1):
        for i in range(6):
            z = water_z - 100 + i * 220
            inset = (5 - i) * 40
            block("HullPlate", CUBE, (0, sy * (width / 2 - inset), z), (length, 30, 230), m["MI_HullPaint"], folder="Hull",
                  rotation=(0, 0, sy * (8 - i * 1.5)))
        for x in range(-int(length / 2) + 200, int(length / 2), 400):
            block("Rib", CUBE, (x, sy * (width / 2 - 60), water_z + 600), (30, 60, 1400), m["MI_RustedSteel"], folder="Hull")
    for sx in (-1, 1):
        block("Bulkhead", CUBE, (sx * length / 2, 0, water_z + height / 2), (40, width, height), m["MI_HullPaint"], folder="Hull")
    # The open hatch above, with the night sky through it.
    for sy in (-1, 1):
        block("Deck", CUBE, (0, sy * (width / 4 + 400), water_z + height), (length, width / 2 - 600, 30), m["MI_RustedSteel"], folder="Hull")

    ring(v, m["MI_ArenaSteel"], m["MI_RustedSteel"], 220, m["MI_HazardYellow"], m["MI_PitBlack"])
    corner_posts(v, 140, m["MI_NeonCyan"], m["MI_NeonMagenta"], water_z)

    # Catwalks round the hold where the crowd stands.
    for sy in (-1, 1):
        block("Catwalk", CUBE, (0, sy * (v.half + 600), 120), (length - 400, 220, 12), m["MI_Gunmetal"], folder="Stands")
        block("CatwalkRail", CUBE, (0, sy * (v.half + 495), 175), (length - 400, 4, 100), m["MI_Gunmetal"], folder="Stands")
        crowd((0, sy * (v.half + 520), 130), -90 if sy > 0 else 90, v.crowd // 2, 2, length - 600, neon_shirts(),
              phones=True, seed=5 + sy)
    # Cargo crates stacked in the corners.
    for x, y in ((-1700, -900), (-1700, 900), (1700, -900), (1700, 900)):
        for k in range(3):
            block("Container", CUBE, (x, y, 140 + k * 250), (600, 240, 250), m["MI_HullPaint"] if k % 2 else m["MI_Gunmetal"], folder="Props")

    # The hook swings across the ring.
    hazard("CargoHook", (0, 0, 0), yaw=90, size=v.half * 0.7, period=7.0)
    block("Gantry", CUBE, (0, 0, 960), (200, width, 60), m["MI_HazardYellow"], folder="Rig")

    sky_and_fog(water_z, 0.05, moon=0.25, sky=0.2, fog_colour=(40, 60, 70))
    for x in (-1400, -500, 500, 1400):
        block("CageLamp", SPHERE, (x, 0, 900), (40, 40, 40), m["MI_SodiumGlow"], folder="Rig")
        light(unreal.SpotLight, unreal.SpotLightComponent, "CageLamp", (x, 0, 880), rotation=(-90, 0, 0),
              intensity_units=unreal.LightUnits.LUMENS, intensity=7000.0, use_temperature=True, temperature=2200.0,
              outer_cone_angle=55.0, inner_cone_angle=30.0, attenuation_radius=2200.0, volumetric_scattering_intensity=3.0)
    ring_spots(v, 760, 9000.0, 5200.0)
    coloured_point("WaterGlow", (0, 0, water_z + 40), unreal.LinearColor(0.1, 0.5, 0.6, 1.0), 3000.0, 2500.0)
    post_process(exposure=0.3, bloom=1.1, vignette=0.55, grain=0.1, temperature=5600.0)


def build_underpass(v):
    """Under a freeway: graffiti pillars, a chain-link cage, a livestream crowd with phones up, flame jets."""
    m = v.m
    floor_z = -120.0
    block("Asphalt", CUBE, (0, 0, floor_z - 10), (6000, 4000, 20), m["MI_Asphalt"], folder="Underpass")
    block("Overpass", CUBE, (0, 0, 1300), (6000, 2600, 120), m["MI_Concrete"], folder="Underpass")
    for x in (-2200, -800, 800, 2200):
        for y in (-1100, 1100):
            block("Pillar", CUBE, (x, y, 600), (180, 180, 1450), m["MI_Concrete"], folder="Underpass")
            block("Tag", CUBE, (x, y - 91 if y > 0 else y + 91, 300), (150, 2, 220), m["MI_Graffiti"], folder="Underpass")
    for x in range(-2800, 2801, 700):
        block("Girder", CUBE, (x, 0, 1220), (60, 2600, 80), m["MI_RustedSteel"], folder="Underpass")

    ring(v, m["MI_ArenaSteel"], m["MI_Concrete"], 120, m["MI_NeonGreen"], m["MI_PitBlack"])
    corner_posts(v, 240, m["MI_NeonGreen"], m["MI_NeonMagenta"], floor_z)
    # Chain-link cage panels round the drop.
    for sx in (-1, 1):
        block("Fence", CUBE, (sx * (v.half + 260), 0, floor_z + 150), (4, v.half * 2 + 520, 300), m["MI_Gunmetal"], folder="Ring")
        block("Fence", CUBE, (0, sx * (v.half + 260), floor_z + 150), (v.half * 2 + 520, 4, 300), m["MI_Gunmetal"], folder="Ring")

    # The crowd stands on cars and pallets, phones up.
    for i, (x, y, yaw) in enumerate(((0, 1500, -90), (0, -1500, 90), (-1600, 0, 0), (1600, 0, 180))):
        crowd((x, y, floor_z + 10), yaw, v.crowd // 4, 3, 1600, neon_shirts(), phones=True, seed=40 + i, row_rise=20.0)
    for x, y, yaw in ((-1900, 1300, 20), (1800, -1350, -15), (-2100, -1200, 75)):
        block("Car", CUBE, (x, y, floor_z + 70), (420, 180, 120), m["MI_Gunmetal"], folder="Props", rotation=(0, yaw, 0))
        block("CarRoof", CUBE, (x, y, floor_z + 160), (220, 160, 60), m["MI_WindowNight"], folder="Props", rotation=(0, yaw, 0))

    # Flame jets on two sides of the ring, a saw along the middle.
    hazard("FlameJet", (-(v.half + 40), v.half * 0.4, 0), yaw=0, size=v.half * 0.6, period=8.0, phase=0.0)
    hazard("FlameJet", (v.half + 40, -v.half * 0.4, 0), yaw=180, size=v.half * 0.6, period=8.0, phase=4.0)
    hazard("FloorSaw", (0, 0, 0), yaw=90, size=80, period=11.0, phase=6.0)

    sky_and_fog(floor_z, 0.04, moon=0.15, sky=0.15, fog_colour=(50, 40, 70))
    for x in (-2200, 2200):
        block("Streetlamp", CYLINDER, (x, 0, 1100), (40, 40, 30), m["MI_SodiumGlow"], folder="Rig")
        light(unreal.SpotLight, unreal.SpotLightComponent, "Streetlamp", (x, 0, 1080), rotation=(-90, 0, 0),
              intensity_units=unreal.LightUnits.LUMENS, intensity=8000.0, use_temperature=True, temperature=2000.0,
              outer_cone_angle=60.0, inner_cone_angle=30.0, attenuation_radius=2500.0, volumetric_scattering_intensity=3.0)
    ring_spots(v, 900, 10000.0, 6500.0)
    for i, (x, y) in enumerate(((-v.half - 60, -v.half - 60), (v.half + 60, v.half + 60), (-v.half - 60, v.half + 60), (v.half + 60, -v.half - 60))):
        coloured_point("NeonSpill", (x, y, 260), unreal.LinearColor(0.3, 1.0, 0.35, 1.0) if i % 2 == 0 else MAGENTA, 1500.0, 900.0)
    post_process(exposure=0.2, bloom=1.3, vignette=0.6, grain=0.12, saturation=1.1)


def build_kiln(v):
    """An abandoned foundry: firebrick, slag channels glowing round the ring, a drop hammer in the middle."""
    m = v.m
    floor_z = -260.0
    length, width, height = 4600.0, 3200.0, 1500.0
    block("FoundryFloor", CUBE, (0, 0, floor_z - 10), (length, width, 20), m["MI_Concrete"], folder="Kiln")
    for sy in (-1, 1):
        block("WallLong", CUBE, (0, sy * width / 2, floor_z + height / 2), (length, 40, height), m["MI_Firebrick"], folder="Kiln")
    for sx in (-1, 1):
        block("WallEnd", CUBE, (sx * length / 2, 0, floor_z + height / 2), (40, width, height), m["MI_Firebrick"], folder="Kiln")
    block("Roof", CUBE, (0, 0, floor_z + height + 10), (length, width, 20), m["MI_RustedSteel"], folder="Kiln")
    # Slag channel round the ring: the drop glows.
    channel = v.half + 160
    for sx in (-1, 1):
        block("Slag", CUBE, (sx * channel, 0, floor_z + 4), (220, channel * 2 + 220, 8), m["MI_MoltenSlag"], folder="Kiln")
        block("Slag", CUBE, (0, sx * channel, floor_z + 4), (channel * 2 - 220, 220, 8), m["MI_MoltenSlag"], folder="Kiln")
    # Old kilns and a ladle along the walls.
    for x in (-1600, 1600):
        block("Kiln", CYLINDER, (x, width / 2 - 400, floor_z + 400), (500, 500, 800), m["MI_Firebrick"], folder="Props")
        block("KilnMouth", CUBE, (x, width / 2 - 660, floor_z + 200), (180, 10, 160), m["MI_MoltenSlag"], folder="Props")
        coloured_point("KilnGlow", (x, width / 2 - 720, floor_z + 220), unreal.LinearColor(1.0, 0.4, 0.08, 1.0), 4000.0, 1200.0)
    block("Ladle", CYLINDER, (-1200, -900, floor_z + 900), (300, 300, 260), m["MI_RustedSteel"], folder="Props")
    block("CraneRail", CUBE, (0, 0, floor_z + 1300), (length, 60, 60), m["MI_HazardYellow"], folder="Rig")

    ring(v, m["MI_ArenaSteel"], m["MI_Firebrick"], 260, m["MI_HazardYellow"], m["MI_PitBlack"])
    corner_posts(v, 140, m["MI_NeonOrange"], m["MI_NeonMagenta"], floor_z)

    # Workers' gantries for the crowd.
    for sy in (-1, 1):
        block("Gantry", CUBE, (0, sy * (channel + 520), 80), (length - 600, 400, 16), m["MI_Gunmetal"], folder="Stands")
        crowd((0, sy * (channel + 360), 90), -90 if sy > 0 else 90, v.crowd // 2, 3, length - 900, neon_shirts(), phones=False, seed=60 + sy)

    hazard("DropHammer", (0, 0, 0), yaw=0, size=110, period=9.0, phase=3.0)

    sky_and_fog(floor_z, 0.06, sky=0.12, fog_colour=(90, 50, 30))
    ring_spots(v, 900, 8000.0, 3200.0)
    for sx in (-1, 1):
        for sy in (-1, 1):
            coloured_point("SlagGlow", (sx * channel, sy * channel * 0.5, floor_z + 60), unreal.LinearColor(1.0, 0.35, 0.05, 1.0), 3500.0, 1300.0)
    post_process(exposure=0.3, bloom=1.4, vignette=0.55, grain=0.1, temperature=4800.0)


def build_vault(v):
    """Viktor Lang's private arena under his tower: black glass, chrome, gold, every hazard he owns."""
    m = v.m
    floor_z = -400.0
    size = 4400.0
    height = 1600.0
    block("VaultFloor", CUBE, (0, 0, floor_z - 10), (size, size, 20), m["MI_VaultBlack"], folder="Vault")
    for s in range(4):
        a = math.pi / 2 * s
        block("VaultWall", CUBE, (math.cos(a) * size / 2, math.sin(a) * size / 2, floor_z + height / 2), (40, size, height),
              m["MI_VaultBlack"], folder="Vault", rotation=(0, math.degrees(a), 0))
        block("GoldBand", CUBE, (math.cos(a) * (size / 2 - 25), math.sin(a) * (size / 2 - 25), floor_z + height - 200), (8, size, 30),
              m["MI_GoldTrim"], folder="Vault", rotation=(0, math.degrees(a), 0))
    block("VaultCeiling", CUBE, (0, 0, floor_z + height + 10), (size, size, 20), m["MI_VaultBlack"], folder="Vault")
    # The vault door, behind the opponent's corner.
    block("VaultDoor", CYLINDER, (size / 2 - 60, 0, floor_z + 600), (1000, 1000, 60), m["MI_VaultChrome"], folder="Vault", rotation=(90, 0, 0))
    for k in range(8):
        a = 2 * math.pi * k / 8
        block("DoorBolt", CYLINDER, (size / 2 - 110, math.cos(a) * 400, floor_z + 600 + math.sin(a) * 400), (60, 60, 80),
              m["MI_GoldTrim"], folder="Vault", rotation=(90, 0, 0))

    ring(v, m["MI_VaultChrome"], m["MI_VaultBlack"], 400, m["MI_GoldTrim"], m["MI_VaultBlack"])
    corner_posts(v, 180, m["MI_NeonCyan"], m["MI_GoldTrim"], floor_z)

    # A private box of guests behind glass, high on the far wall: Lang's invited few.
    block("SkyBox", CUBE, (-size / 2 + 300, 0, 500), (400, 2400, 400), m["MI_VaultBlack"], folder="Stands")
    block("SkyBoxGlass", CUBE, (-size / 2 + 505, 0, 520), (6, 2300, 320), m["MI_WindowNight"], folder="Stands")
    crowd((-size / 2 + 440, 0, 330), 0, v.crowd // 2, 2, 2200,
          [rgb((0.05, 0.05, 0.06)), rgb((0.9, 0.9, 0.88)), rgb((0.6, 0.45, 0.15))], phones=False, seed=90)
    for sy in (-1, 1):
        block("Balcony", CUBE, (0, sy * (size / 2 - 300), 0), (size - 1200, 500, 16), m["MI_VaultBlack"], folder="Stands")
        crowd((0, sy * (size / 2 - 420), 10), -90 if sy > 0 else 90, v.crowd // 4, 2, size - 1600,
              [rgb((0.05, 0.05, 0.06)), rgb((0.15, 0.15, 0.17))], phones=True, seed=91 + sy)

    hazard("ShockRail", (0, 0, 0), size=v.half, period=12.0, phase=6.0)
    hazard("FloorSaw", (-v.half * 0.45, 0, 0), yaw=90, size=70, period=10.0, phase=0.0)
    hazard("FloorSaw", (v.half * 0.45, 0, 0), yaw=90, size=70, period=10.0, phase=5.0)
    hazard("FloorFlipper", (0, v.half * 0.55, 0), yaw=90, size=65, period=11.0, phase=2.5, damage=1.2)

    sky_and_fog(floor_z, 0.02, sky=0.1, fog_colour=(30, 40, 60))
    rig(v, 900, m["MI_GoldTrim"])
    ring_spots(v, 900, 16000.0, 7000.0, count=8, cone=30.0)
    for s in range(4):
        a = math.pi / 2 * s + math.pi / 4
        coloured_point("GoldWash", (math.cos(a) * 1600, math.sin(a) * 1600, floor_z + 1200), unreal.LinearColor(1.0, 0.7, 0.3, 1.0), 5000.0, 2000.0)
    post_process(exposure=0.4, bloom=1.0, vignette=0.5, grain=0.05, temperature=7000.0)


BUILDERS = {
    "Gym_HollisPark": build_gym,
    "Gym_StBartholomew": build_gym,
    "Gym_Whitaker": build_gym,
    "Coliseum": build_coliseum,
    "Hull": build_hull,
    "Underpass": build_underpass,
    "Kiln": build_kiln,
    "Vault": build_vault,
}


def build_venue(entry, teams, materials):
    v = Venue(entry, teams, materials)
    builder = BUILDERS.get(v.id)
    if builder is None:
        warn(f"No builder for venue {v.id}; skipped.")
        return False
    open_map(v.map)
    builder(v)
    markers(v)
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    game_mode = unreal.load_class(None, "/Script/SteelCircuit.SCArenaGameMode")
    if game_mode is not None:
        prop(world.get_world_settings(), "default_game_mode", game_mode)
    else:
        warn("SCArenaGameMode not found. Build the C++ project first.")
    level_subsystem.save_current_level()
    log(f"{v.name} built and saved to {v.map}.")
    return True


def run(materials=None, only=None):
    """Builds every venue, or just the ids in `only` (e.g. run(only=["Kiln"]))."""
    materials = materials or sc_materials.run()
    league = load_json("League", "League.json")
    teams = {t["id"]: t for t in league["teams"]}
    built = 0
    for entry in league["venues"]:
        if only and entry["id"] not in only:
            continue
        if build_venue(entry, teams, materials):
            built += 1
    log(f"Built {built} arena(s).")


if __name__ == "__main__":
    run()
