"""Generate the US-ENG-02 preset assets and original 150 m benchmark scene.

Run once in UnrealEditor-Cmd with -run=PythonScript, -script=<this file>, and
-EnablePlugins=PythonScriptPlugin. The generator creates missing assets and
preserves existing authored assets. It needs the TNWKPlatform editor module.
"""

import unreal


PACKAGE = "/Game/Performance"
BENCHMARK_MAP = f"{PACKAGE}/L_Bench_FirstLaunch"
FIXTURE_MAP = f"{PACKAGE}/FT_PresetLookInvariance"
ASSETS = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
ACTORS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ASSET_TOOLS = unreal.AssetToolsHelpers.get_asset_tools()


def project_class(name):
    cls = unreal.load_class(None, f"/Script/TNWKPlatform.{name}")
    if cls is None:
        raise RuntimeError(f"Missing TNWKPlatform class {name}")
    return cls


def save(asset):
    if not ASSETS.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {asset.get_path_name()}")


def create_data_asset(name, cls):
    path = f"{PACKAGE}/{name}"
    if ASSETS.does_asset_exist(path):
        return None
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", cls)
    asset = ASSET_TOOLS.create_asset(name, PACKAGE, cls, factory)
    if asset is None:
        raise RuntimeError(f"Could not create {path}")
    return asset


def create_presets():
    cls = project_class("TNWKPresetDefinition")
    # The tuple holds preset, output, internal, frame cap, pool in MiB, and quality level.
    for name, preset, output, internal, cap, pool, quality in (
        ("Lowest", unreal.TNWKPreset.LOWEST, (1920, 1080), (960, 540), 30, 1024, 0),
        ("Laptop", unreal.TNWKPreset.LAPTOP, (1920, 1080), (1280, 720), 30, 1536, 1),
        ("High", unreal.TNWKPreset.HIGH, (2560, 1440), (1712, 963), 60, 4096, 3),
    ):
        asset = create_data_asset(f"DA_Preset_{name}", cls)
        if asset is None:
            continue
        asset.set_editor_property("preset", preset)
        asset.set_editor_property("output_resolution", unreal.IntPoint(*output))
        asset.set_editor_property("internal_resolution", unreal.IntPoint(*internal))
        asset.set_editor_property("target_frames_per_second", cap)
        asset.set_editor_property("texture_pool_mi_b", pool)
        mode = unreal.TNWKPresetUpscalerMode.PERFORMANCE if name == "Lowest" else unreal.TNWKPresetUpscalerMode.QUALITY
        asset.set_editor_property("upscaler_mode", mode)
        groups = asset.get_editor_property("scalability")
        for group in ("view_distance", "anti_aliasing", "texture"):
            groups.set_editor_property(group, quality)
        asset.set_editor_property("scalability", groups)
        save(asset)

    tuning = create_data_asset("DA_PresetPickerTuning", project_class("TNWKPresetPickerTuningAsset"))
    if tuning is not None:
        save(tuning)


def surface(name, color, roughness):
    path = f"{PACKAGE}/{name}"
    existing = ASSETS.load_asset(path) if ASSETS.does_asset_exist(path) else None
    if existing is not None:
        return existing
    material = ASSET_TOOLS.create_asset(name, PACKAGE, unreal.Material, unreal.MaterialFactoryNew())
    if material is None:
        raise RuntimeError(f"Could not create {path}")
    graph = unreal.MaterialEditingLibrary
    tint = graph.create_material_expression(material, unreal.MaterialExpressionConstant3Vector, -400, -100)
    tint.set_editor_property("constant", unreal.LinearColor(*color, 1.0))
    finish = graph.create_material_expression(material, unreal.MaterialExpressionConstant, -400, 100)
    finish.set_editor_property("r", roughness)
    if not graph.connect_material_property(tint, "", unreal.MaterialProperty.MP_BASE_COLOR):
        raise RuntimeError(f"Could not connect base color on {path}")
    if not graph.connect_material_property(finish, "", unreal.MaterialProperty.MP_ROUGHNESS):
        raise RuntimeError(f"Could not connect roughness on {path}")
    graph.recompile_material(material)
    save(material)
    return material


def spawn(cls, name, position, rotation=None):
    actor = ACTORS.spawn_actor_from_class(cls, unreal.Vector(*position), rotation or unreal.Rotator())
    if actor is None:
        raise RuntimeError(f"Could not spawn {name}")
    actor.set_actor_label(name)
    return actor


def box(cube, material, label, position, size, yaw=0.0):
    actor = spawn(unreal.StaticMeshActor, label, position, unreal.Rotator(yaw=yaw))
    actor.set_actor_scale3d(unreal.Vector(*(centimeters / 100.0 for centimeters in size)))
    component = actor.get_component_by_class(unreal.StaticMeshComponent)
    component.set_static_mesh(cube)
    component.set_material(0, material)


def set_light(actor, light_type, intensity, color):
    component = actor.get_component_by_class(light_type)
    component.set_mobility(unreal.ComponentMobility.MOVABLE)
    component.set_editor_property("intensity", intensity)
    component.set_editor_property("light_color", unreal.Color(*color, 255))
    return component


def create_scene(path, cube, soil, wood, stone, is_benchmark):
    if ASSETS.does_asset_exist(path):
        return
    if not LEVELS.new_level(path):
        raise RuntimeError(f"Could not create {path}")

    box(cube, soil, "Earth cut", (7500, 0, -100), (15000, 4800, 200))
    for index in range(15 if is_benchmark else 1):
        x = 500 + 1000 * index
        for side in (-1, 1):
            y = side * (760 + (index % 4) * 120)
            height = 150 + (index % 5) * 60
            box(cube, wood, f"Timber {side} {index}", (x, y, height / 2), (240, 150, height), side * 9)
            box(cube, stone, f"Cut stone {side} {index}", (x + 240, y * 1.6, 65), (180, 230, 130), side * 22)
            box(cube, wood, f"Fence rail {side} {index}", (x, side * 1700, 120), (900, 24, 20))

    lamp_color = (255, 214, 156)
    for index, x in enumerate((3500, 11400), start=1):
        box(cube, wood, f"Lamp post {index}", (x, 350, 105), (24, 24, 210))
        lamp = spawn(unreal.PointLight, f"Lamp {index}", (x, 350, 240))
        component = set_light(lamp, unreal.PointLightComponent, 1100.0, lamp_color)
        component.set_editor_property("attenuation_radius", 700.0)

    sun = spawn(unreal.DirectionalLight, "Fixed sun", (0, 0, 1250), unreal.Rotator(pitch=-41.0, yaw=-35.0))
    sun_component = set_light(sun, unreal.DirectionalLightComponent, 2.1, (255, 240, 220))
    sun_component.set_editor_property("atmosphere_sun_light", True)
    spawn(unreal.SkyAtmosphere, "Sky atmosphere", (0, 0, 0))
    sky = spawn(unreal.SkyLight, "Fixed skylight", (0, 0, 800))
    sky_component = set_light(sky, unreal.SkyLightComponent, 0.6, (190, 217, 255))
    sky_component.set_editor_property("real_time_capture", True)
    spawn(unreal.ExponentialHeightFog, "Fixed fog", (0, 0, 0))
    post = spawn(unreal.PostProcessVolume, "Fixed grade", (0, 0, 0))
    post.set_editor_property("unbound", True)
    settings = post.get_editor_property("settings")
    settings.set_editor_property("override_auto_exposure_min_brightness", True)
    settings.set_editor_property("override_auto_exposure_max_brightness", True)
    settings.set_editor_property("auto_exposure_min_brightness", 1.0)
    settings.set_editor_property("auto_exposure_max_brightness", 1.0)
    post.set_editor_property("settings", settings)
    spawn(unreal.PlayerStart, "Benchmark start", (10, 150, 210))
    if is_benchmark:
        camera = spawn(project_class("TNWKFirstLaunchBenchmarkCamera"), "Benchmark camera", (10, 0, 235))
        camera.set_editor_property("travel_offset", unreal.Vector(14970, 0, 0))
    else:
        spawn(unreal.CameraActor, "Look fixture camera", (10, 0, 235))

    if not LEVELS.save_current_level():
        raise RuntimeError(f"Could not save {path}")


def main():
    create_presets()
    cube = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
    if cube is None:
        raise RuntimeError("Unreal Engine cube primitive unavailable")
    soil = surface("M_BenchEarth", (0.20, 0.13, 0.08), 0.9)
    wood = surface("M_BenchTimber", (0.32, 0.20, 0.10), 0.72)
    stone = surface("M_BenchStone", (0.26, 0.27, 0.24), 0.83)
    create_scene(BENCHMARK_MAP, cube, soil, wood, stone, is_benchmark=True)
    create_scene(FIXTURE_MAP, cube, soil, wood, stone, is_benchmark=False)
    unreal.log("TNWK US-ENG-02 benchmark preset assets and maps generated")


if __name__ == "__main__":
    main()
