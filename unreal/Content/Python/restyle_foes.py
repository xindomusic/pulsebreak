# Hostile-machine livery (loop 4): painted dark oxide armor, gunmetal frames,
# hot amber/crimson emissive weak points. And the carbine in the hero palette.
import unreal

ASSETS = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary

FOE = {
    "RustPlate": ((0.26, 0.07, 0.035), 0.60, 0.0, None, 0),
    "RustDark": ((0.055, 0.045, 0.035), 0.65, 0.0, None, 0),
    "Gunmetal": ((0.16, 0.17, 0.19), 0.48, 1.0, None, 0),
    "Titanium": ((0.40, 0.42, 0.45), 0.32, 1.0, None, 0),
    "Steel": ((0.08, 0.082, 0.09), 0.3, 0.9, None, 0),
    "DarkFrame": ((0.018, 0.02, 0.024), 0.68, 0.0, None, 0),
    "Rubber": ((0.01, 0.01, 0.012), 0.8, 0.0, None, 0),
    "Brass": ((0.45, 0.26, 0.08), 0.35, 1.0, None, 0),
    "Copper": ((0.30, 0.12, 0.05), 0.35, 1.0, None, 0),
    "GlowAmber": ((0.02, 0.01, 0.0), 0.4, 0.0, (1.0, 0.45, 0.06), 16.0),
    "GlowOrange": ((0.02, 0.008, 0.0), 0.4, 0.0, (1.0, 0.30, 0.04), 18.0),
    "GlowHot": ((0.02, 0.01, 0.0), 0.4, 0.0, (1.0, 0.70, 0.35), 20.0),
    "GlowRed": ((0.02, 0.0, 0.0), 0.4, 0.0, (1.0, 0.05, 0.06), 20.0),
    "Visor": ((0.02, 0.0, 0.0), 0.2, 0.0, (1.0, 0.12, 0.05), 18.0),
}
RIFLE = {
    "Ceramic": ((0.10, 0.15, 0.23), 0.28, 0.6, None, 0),
    "Gunmetal": ((0.022, 0.024, 0.03), 0.32, 0.9, None, 0),
    "Titanium": ((0.05, 0.055, 0.065), 0.3, 0.9, None, 0),
    "DarkFrame": ((0.012, 0.013, 0.017), 0.55, 0.5, None, 0),
    "Rubber": ((0.01, 0.01, 0.012), 0.8, 0.0, None, 0),
    "Brass": ((0.62, 0.40, 0.12), 0.3, 1.0, None, 0),
    "Copper": ((0.01, 0.02, 0.03), 0.4, 0.0, (0.25, 0.75, 1.0), 4.0),
    "GlowArc": ((0.01, 0.02, 0.03), 0.4, 0.0, (0.25, 0.80, 1.0), 14.0),
    "GlowHot": ((0.02, 0.03, 0.04), 0.4, 0.0, (0.70, 0.95, 1.0), 14.0),
    "GlowKinetic": ((0.01, 0.02, 0.03), 0.4, 0.0, (0.25, 0.80, 1.0), 12.0),
    "GlowPlasma": ((0.01, 0.02, 0.03), 0.4, 0.0, (0.25, 0.80, 1.0), 12.0),
    "GlowScatter": ((0.01, 0.02, 0.03), 0.4, 0.0, (0.25, 0.80, 1.0), 12.0),
    "Visor": ((0.0, 0.01, 0.02), 0.15, 0.0, (0.30, 0.90, 1.0), 14.0),
}


def _rebuild(path, base, rough, metal, emis, strength):
    """Imported glTF materials are instances: drive their factor parameters."""
    mat = ASSETS.load_asset(path) if ASSETS.does_asset_exist(path) else None
    if not isinstance(mat, unreal.MaterialInstanceConstant):
        return False
    MEL.set_material_instance_vector_parameter_value(mat, "BaseColorFactor", unreal.LinearColor(base[0], base[1], base[2], 1))
    MEL.set_material_instance_scalar_parameter_value(mat, "MetallicFactor", metal)
    MEL.set_material_instance_scalar_parameter_value(mat, "RoughnessFactor", rough)
    if emis:
        MEL.set_material_instance_vector_parameter_value(mat, "EmissiveFactor", unreal.LinearColor(emis[0], emis[1], emis[2], 1))
        MEL.set_material_instance_scalar_parameter_value(mat, "EmissiveStrength", strength)
    else:
        MEL.set_material_instance_vector_parameter_value(mat, "EmissiveFactor", unreal.LinearColor(0, 0, 0, 1))
    try:
        MEL.set_material_instance_scalar_parameter_value(mat, "ClearCoatFactor", 0.25)
    except Exception:
        pass
    MEL.update_material_instance(mat)
    ASSETS.save_asset(path)
    return True


def run():
    n = 0
    for role in ("gunner", "charger", "bruiser", "splitter", "mite", "boss"):
        for name, spec in FOE.items():
            n += _rebuild(f"/Game/Imported/{role}/{role}/Materials/{name}", *spec)
    for name, spec in RIFLE.items():
        n += _rebuild(f"/Game/Imported/rifles/rifles/Materials/{name}", *spec)
    unreal.log(f"PB foes restyled: {n} materials")
    return n
