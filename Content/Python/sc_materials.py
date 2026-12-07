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
}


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


def build_master():
    path = f"{FOLDER}/{MASTER}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)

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

    mel.recompile_material(material)
    save_asset(material)
    return material


def run():
    master = build_master()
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
