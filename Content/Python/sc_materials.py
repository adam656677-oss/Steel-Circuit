"""Builds the master surface material and the Forged Voltage material instances.

These are clean placeholder surfaces with real physically based values; Megascans
and Fab textures replace them in the art phase without touching level layout.
"""
import unreal

from sc_common import get_or_create_asset, log, mel, save_asset

FOLDER = "/Game/Materials"
MASTER = "M_SC_Surface"

# name: (base color, metallic, roughness, emissive color, emissive strength)
PALETTE = {
    "MI_Concrete": ((0.30, 0.30, 0.31), 0.0, 0.85, (0, 0, 0), 0.0),
    "MI_Asphalt": ((0.05, 0.05, 0.055), 0.0, 0.9, (0, 0, 0), 0.0),
    "MI_PaintedDrywall": ((0.42, 0.44, 0.47), 0.0, 0.75, (0, 0, 0), 0.0),
    "MI_Gunmetal": ((0.12, 0.13, 0.15), 1.0, 0.35, (0, 0, 0), 0.0),
    "MI_BrushedSteel": ((0.70, 0.72, 0.75), 1.0, 0.25, (0, 0, 0), 0.0),
    "MI_WorkbenchWood": ((0.30, 0.19, 0.10), 0.0, 0.6, (0, 0, 0), 0.0),
    "MI_Pegboard": ((0.45, 0.33, 0.22), 0.0, 0.8, (0, 0, 0), 0.0),
    "MI_DropCloth": ((0.62, 0.60, 0.55), 0.0, 0.95, (0, 0, 0), 0.0),
    "MI_RubberTire": ((0.02, 0.02, 0.02), 0.0, 0.7, (0, 0, 0), 0.0),
    "MI_HornetYellow": ((0.85, 0.62, 0.05), 0.2, 0.4, (0, 0, 0), 0.0),
    "MI_NeonCyan": ((0.02, 0.02, 0.02), 0.0, 0.3, (0.25, 0.88, 1.0), 40.0),
    "MI_NeonMagenta": ((0.02, 0.02, 0.02), 0.0, 0.3, (1.0, 0.25, 0.7), 40.0),
    "MI_WarmPanel": ((0.9, 0.85, 0.75), 0.0, 0.5, (1.0, 0.85, 0.65), 12.0),
    # Warehouse (Phase 2)
    "MI_ArenaSteel": ((0.16, 0.17, 0.18), 1.0, 0.45, (0, 0, 0), 0.0),
    "MI_RustedSteel": ((0.30, 0.15, 0.07), 0.6, 0.75, (0, 0, 0), 0.0),
    "MI_HazardYellow": ((0.85, 0.65, 0.04), 0.0, 0.55, (0, 0, 0), 0.0),
    "MI_PitBlack": ((0.015, 0.015, 0.017), 0.0, 0.95, (0, 0, 0), 0.0),
    "MI_CrateWood": ((0.36, 0.25, 0.14), 0.0, 0.8, (0, 0, 0), 0.0),
    "MI_SodiumGlow": ((0.05, 0.03, 0.01), 0.0, 0.4, (1.0, 0.55, 0.2), 30.0),
    "MI_WindowNight": ((0.02, 0.03, 0.05), 0.0, 0.1, (0.12, 0.18, 0.35), 2.0),
    # Arenas (Phase 3).
    "MI_GymMaple": ((0.62, 0.40, 0.20), 0.0, 0.22, (0, 0, 0), 0.0),
    "MI_CourtLine": ((0.85, 0.85, 0.82), 0.0, 0.3, (0, 0, 0), 0.0),
    "MI_Cinderblock": ((0.55, 0.57, 0.60), 0.0, 0.9, (0, 0, 0), 0.0),
    "MI_GymPad": ((0.06, 0.12, 0.35), 0.0, 0.7, (0, 0, 0), 0.0),
    "MI_Scoreboard": ((0.02, 0.02, 0.02), 0.0, 0.4, (1.0, 0.3, 0.1), 25.0),
    "MI_ArenaWhite": ((0.75, 0.76, 0.78), 0.3, 0.35, (0, 0, 0), 0.0),
    "MI_Jumbotron": ((0.02, 0.02, 0.03), 0.0, 0.2, (0.3, 0.55, 1.0), 18.0),
    "MI_HullPaint": ((0.18, 0.06, 0.04), 0.5, 0.7, (0, 0, 0), 0.0),
    "MI_BilgeWater": ((0.01, 0.025, 0.03), 0.0, 0.05, (0, 0, 0), 0.0),
    "MI_Graffiti": ((0.05, 0.05, 0.05), 0.0, 0.6, (0.9, 0.2, 1.0), 6.0),
    "MI_NeonGreen": ((0.02, 0.02, 0.02), 0.0, 0.3, (0.3, 1.0, 0.35), 40.0),
    "MI_NeonOrange": ((0.02, 0.02, 0.02), 0.0, 0.3, (1.0, 0.45, 0.08), 40.0),
    "MI_Firebrick": ((0.32, 0.10, 0.06), 0.0, 0.85, (0, 0, 0), 0.0),
    "MI_MoltenSlag": ((0.05, 0.02, 0.01), 0.0, 0.6, (1.0, 0.35, 0.05), 35.0),
    "MI_VaultChrome": ((0.85, 0.86, 0.9), 1.0, 0.08, (0, 0, 0), 0.0),
    "MI_VaultBlack": ((0.02, 0.02, 0.025), 0.8, 0.15, (0, 0, 0), 0.0),
    "MI_GoldTrim": ((0.95, 0.68, 0.25), 1.0, 0.2, (0, 0, 0), 0.0),
}

SMOKE = "M_SC_Smoke"


def _scalar(material, name, default, x, y):
    node = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", default)
    return node


def _vector(material, name, default, x, y):
    node = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", unreal.LinearColor(*default, 1.0))
    return node


def _allow_instancing(material):
    """Bot sparks, flame and smoke are instanced spheres: the material must be compiled for that."""
    if not material.get_editor_property("used_with_instanced_static_meshes"):
        material.set_editor_property("used_with_instanced_static_meshes", True)
        mel.recompile_material(material)
        save_asset(material)


def build_master():
    path = f"{FOLDER}/{MASTER}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        material = unreal.load_asset(path)
        _allow_instancing(material)
        return material

    material = get_or_create_asset(MASTER, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    base = _vector(material, "BaseColor", (0.5, 0.5, 0.5), -700, -300)
    metallic = _scalar(material, "Metallic", 0.0, -700, -120)
    roughness = _scalar(material, "Roughness", 0.5, -700, 0)
    emissive = _vector(material, "EmissiveColor", (0.0, 0.0, 0.0), -900, 200)
    strength = _scalar(material, "EmissiveStrength", 0.0, -900, 380)
    multiply = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -500, 260)

    mel.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(metallic, "", unreal.MaterialProperty.MP_METALLIC)
    mel.connect_material_property(roughness, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_expressions(emissive, "", multiply, "A")
    mel.connect_material_expressions(strength, "", multiply, "B")
    mel.connect_material_property(multiply, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    material.set_editor_property("used_with_instanced_static_meshes", True)
    mel.recompile_material(material)
    save_asset(material)
    return material


def build_smoke():
    """Translucent lit smoke for damaged bots: grey, half see-through, catches the arena lights."""
    path = f"{FOLDER}/{SMOKE}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        material = unreal.load_asset(path)
        _allow_instancing(material)
        return material

    material = get_or_create_asset(SMOKE, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("used_with_instanced_static_meshes", True)
    base = _vector(material, "BaseColor", (0.08, 0.08, 0.085), -600, -200)
    opacity = _scalar(material, "Opacity", 0.55, -600, 0)
    roughness = _scalar(material, "Roughness", 1.0, -600, 120)
    mel.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)
    mel.connect_material_property(roughness, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(material)
    save_asset(material)
    return material


def run():
    master = build_master()
    build_smoke()
    instances = {}
    for name, (base, metallic, roughness, emissive, strength) in PALETTE.items():
        mi = get_or_create_asset(name, FOLDER, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mel.set_material_instance_parent(mi, master)
        mel.set_material_instance_vector_parameter_value(mi, "BaseColor", unreal.LinearColor(*base, 1.0))
        mel.set_material_instance_scalar_parameter_value(mi, "Metallic", metallic)
        mel.set_material_instance_scalar_parameter_value(mi, "Roughness", roughness)
        mel.set_material_instance_vector_parameter_value(mi, "EmissiveColor", unreal.LinearColor(*emissive, 1.0))
        mel.set_material_instance_scalar_parameter_value(mi, "EmissiveStrength", strength)
        mel.update_material_instance(mi)
        save_asset(mi)
        instances[name] = mi
    log(f"Built {MASTER} and {len(instances)} material instances.")
    return instances


if __name__ == "__main__":
    run()
