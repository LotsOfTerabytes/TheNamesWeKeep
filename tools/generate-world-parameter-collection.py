"""Create the US-REN-03 material parameter collection in the Unreal Editor."""

import unreal


ASSET_NAME = "MPC_World"
ASSET_FOLDER = "/Game/Rendering/Atmosphere"
ASSET_PATH = f"{ASSET_FOLDER}/{ASSET_NAME}"

# Match the Atmosphere Director's material units, including snow line in centimetres.
SCALAR_DEFAULTS = {
    "Wetness": 0.0,
    "SnowAmount": 0.0,
    "SnowLine": 320000.0,
    "WindStrength": 0.0,
    "Temperature": 15.0,
    "FoliageSeason": 0.0,
    "AspenGold": 0.0,
    "DustAmount": 0.0,
    "FireGlow": 0.0,
}
WIND_DEFAULT = unreal.LinearColor(1.0, 0.0, 0.0, 0.0)


def make_parameter(parameter_type, name, default):
    parameter = parameter_type()
    parameter.set_editor_property("parameter_name", name)
    parameter.set_editor_property("default_value", default)
    return parameter


def validate(collection):
    if not isinstance(collection, unreal.MaterialParameterCollection):
        raise RuntimeError(f"{ASSET_PATH} is not a material parameter collection")

    scalars = collection.get_editor_property("scalar_parameters")
    vectors = collection.get_editor_property("vector_parameters")
    if len(scalars) != len(SCALAR_DEFAULTS) or len(vectors) != 1:
        raise RuntimeError(f"{ASSET_PATH} has an unexpected number of parameters")

    actual = {
        str(parameter.get_editor_property("parameter_name")): parameter.get_editor_property("default_value")
        for parameter in scalars
    }
    wind = vectors[0]
    wind_value = wind.get_editor_property("default_value")
    if (
        actual != SCALAR_DEFAULTS
        or str(wind.get_editor_property("parameter_name")) != "WindDir"
        or (wind_value.r, wind_value.g, wind_value.b, wind_value.a) != (1.0, 0.0, 0.0, 0.0)
    ):
        raise RuntimeError(f"{ASSET_PATH} differs from the Atmosphere Director's material contract")


def main():
    assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
    if assets.does_asset_exist(ASSET_PATH):
        validate(assets.load_asset(ASSET_PATH))
        unreal.log(f"Verified existing {ASSET_PATH} without changing parameter IDs")
        return

    collection = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        ASSET_NAME, ASSET_FOLDER, unreal.MaterialParameterCollection,
        unreal.MaterialParameterCollectionFactoryNew(),
    )
    if collection is None:
        raise RuntimeError(f"Could not create {ASSET_PATH}")

    collection.set_editor_property("scalar_parameters", [
        make_parameter(unreal.CollectionScalarParameter, name, default)
        for name, default in SCALAR_DEFAULTS.items()
    ])
    collection.set_editor_property("vector_parameters", [
        make_parameter(unreal.CollectionVectorParameter, "WindDir", WIND_DEFAULT)
    ])
    validate(collection)
    if not assets.save_loaded_asset(collection):
        raise RuntimeError(f"Could not save {ASSET_PATH}")
    unreal.log(f"Created {ASSET_PATH} with 10 material parameters")


if __name__ == "__main__":
    main()
