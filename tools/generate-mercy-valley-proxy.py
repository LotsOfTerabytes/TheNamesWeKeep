"""Generate the US-WLD-01 partitioned valley in an isolated Development editor project.

Run with UnrealEditor-Cmd -run=PythonScript -EnablePlugins=PythonScriptPlugin
and -script=<this file>. Build TNWKWorld first. This script never overwrites a map.
The result references TEMP_ assets and must not be added to a Shipping map list.
"""

import math
import random
import unreal


PACKAGE = "/Game/World/Prototype"
MAP = f"{PACKAGE}/WP_MercyValley"
GRID_NAME = "Grid_Main"
CELL_CM = 12800
HALF_X_CM = 200000
HALF_Y_CM = 150000
ASSETS = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
ACTORS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
ASSET_TOOLS = unreal.AssetToolsHelpers.get_asset_tools()


def save(asset):
    if not ASSETS.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {asset.get_path_name()}")


def data_asset(name, cls):
    path = f"{PACKAGE}/{name}"
    if ASSETS.does_asset_exist(path):
        return ASSETS.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", cls)
    asset = ASSET_TOOLS.create_asset(name, PACKAGE, cls, factory)
    if asset is None:
        raise RuntimeError(f"Could not create {path}")
    return asset


def mesh_copy(shape):
    path = f"{PACKAGE}/TEMP_Valley{shape}"
    asset = ASSETS.load_asset(path) if ASSETS.does_asset_exist(path) else ASSETS.duplicate_asset(f"/Engine/BasicShapes/{shape}", path)
    if asset is None:
        raise RuntimeError(f"Could not create {path}")
    save(asset)
    return asset


def surface(name, color):
    path = f"{PACKAGE}/{name}"
    if ASSETS.does_asset_exist(path):
        return ASSETS.load_asset(path)
    asset = ASSET_TOOLS.create_asset(name, PACKAGE, unreal.Material, unreal.MaterialFactoryNew())
    if asset is None:
        raise RuntimeError(f"Could not create {path}")
    graph = unreal.MaterialEditingLibrary
    tint = graph.create_material_expression(asset, unreal.MaterialExpressionConstant3Vector, -300, 0)
    tint.set_editor_property("constant", unreal.LinearColor(*color, 1.0))
    if not graph.connect_material_property(tint, "", unreal.MaterialProperty.MP_BASE_COLOR):
        raise RuntimeError(f"Could not build material {path}")
    graph.recompile_material(asset)
    save(asset)
    return asset


def hlod_layer(name, layer_type, parent=None):
    path = f"{PACKAGE}/{name}"
    if ASSETS.does_asset_exist(path):
        return ASSETS.load_asset(path)
    asset = ASSET_TOOLS.create_asset(name, PACKAGE, unreal.HLODLayer, unreal.HLODLayerFactory())
    if asset is None:
        raise RuntimeError(f"Could not create {path}")
    asset.set_editor_property("layer_type", layer_type)
    if parent is not None:
        asset.set_editor_property("parent_layer", parent)
    save(asset)
    return asset


def setup_partition(world, merged, distant):
    if not unreal.TNWKValleyAuthoring.configure_proxy_partition(world, merged, distant):
        raise RuntimeError("Could not configure the fresh World Partition runtime grid and its HLOD layers")

def spawn(cls, label, location, pitch=0.0, yaw=0.0):
    actor = ACTORS.spawn_actor_from_class(cls, unreal.Vector(*location), unreal.Rotator(pitch=pitch, yaw=yaw))
    if actor is None:
        raise RuntimeError(f"Could not place {label}")
    actor.set_actor_label(label)
    return actor


def piece(mesh, material, label, location, size, layer=None, spatial=True, collision=True, yaw=0.0):
    actor = spawn(unreal.StaticMeshActor, label, location, yaw=yaw)
    actor.set_actor_scale3d(unreal.Vector(*(dimension / 100.0 for dimension in size)))
    actor.set_editor_property("is_spatially_loaded", spatial)
    if spatial:
        actor.set_editor_property("runtime_grid", GRID_NAME)
    actor.set_editor_property("enable_auto_lod_generation", layer is not None)
    if layer is not None:
        actor.set_editor_property("hlod_layer", layer)
    component = actor.get_component_by_class(unreal.StaticMeshComponent)
    component.set_static_mesh(mesh)
    component.set_material(0, material)
    if not collision:
        component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    return actor


def valley_surface(cube, ground, ridge, merged):
    rng = random.Random(413)
    for ix, left in enumerate(range(-HALF_X_CM, HALF_X_CM, CELL_CM)):
        width = min(CELL_CM, HALF_X_CM - left)
        for iy, bottom in enumerate(range(-HALF_Y_CM, HALF_Y_CM, CELL_CM)):
            height = min(CELL_CM, HALF_Y_CM - bottom)
            x, y = left + width / 2, bottom + height / 2
            piece(cube, ground[(ix + iy // 3) % len(ground)], f"TEMP_ValleyTile_{ix:02}_{iy:02}",
                  (x, y, -60), (width, height, 120), merged)
            # Separate actors provide streaming work beyond a grid of terrain tiles.
            for prop in range(3):
                px = left + width * rng.uniform(0.20, 0.80)
                py = bottom + height * rng.uniform(0.20, 0.80)
                height_cm = rng.randint(90, 310)
                piece(cube, ridge, f"TEMP_ValleyStone_{ix:02}_{iy:02}_{prop}", (px, py, height_cm / 2),
                      (rng.randint(140, 540), rng.randint(140, 410), height_cm), merged,
                      collision=False, yaw=rng.randrange(180))


def mountain_ring(cone, ridge, distant):
    for index in range(36):
        angle = index * math.tau / 36
        x, y = 430000 * math.cos(angle), 380000 * math.sin(angle)
        peak = 34000 + 2400 * (index % 6)
        piece(cone, ridge, f"TEMP_OuterRidge_{index:02}", (x, y, peak / 2 - 250),
              (140000, 140000, peak), distant, collision=False, yaw=(index * 17) % 360)


def mercy_landmark(cube, wood, merged):
    for x in range(-12500, 12501, 2500):
        piece(cube, wood, f"TEMP_MercyFenceWest_{x}", (x, -12500, 68), (2460, 36, 136), merged, collision=False)
        piece(cube, wood, f"TEMP_MercyFenceEast_{x}", (x, 12500, 68), (2460, 36, 136), merged, collision=False)
    for index, y in enumerate((-770, 1730, 3820)):
        piece(cube, wood, f"TEMP_MercyWorkshop_{index}", (4150 + index * 1230, y, 238),
              (1350, 925, 476), merged)


def toggle_fixture(cube, timber):
    layer_asset = data_asset("L_Test_Toggle", unreal.DataLayerAsset)
    layer_asset.set_editor_property("data_layer_type", unreal.DataLayerType.RUNTIME)
    save(layer_asset)
    editor = unreal.get_editor_subsystem(unreal.DataLayerEditorSubsystem)
    params = unreal.DataLayerCreationParameters()
    params.set_editor_property("data_layer_asset", layer_asset)
    params.set_editor_property("is_private", False)
    instance = editor.create_data_layer_instance(params)
    if instance is None:
        raise RuntimeError("Could not create runtime layer L_Test_Toggle")
    instance.set_editor_property("initial_runtime_state", unreal.DataLayerRuntimeState.UNLOADED)
    for index, (x, y) in enumerate(((650, -240), (810, 265), (1100, 70)), start=1):
        stable_id = f"crate_{index:02}"
        marker = piece(cube, timber, f"TEMP_Toggle_{stable_id}", (x, y, 61), (85, 86, 120),
                       spatial=False, collision=False)
        marker.set_editor_property("tags", [unreal.Name(f"TNWK.Toggle.Id.{stable_id}")])
        if not editor.add_actor_to_data_layer(marker, instance):
            raise RuntimeError(f"Could not assign {stable_id} to L_Test_Toggle")

    probe_class = unreal.load_class(None, "/Script/TNWKWorld.TNWKDataLayerToggleProbe")
    if probe_class:
        probe = spawn(probe_class, "Data Layer identity probe", (0, 0, 20))
        probe.set_editor_property("is_spatially_loaded", False)


def light_scene():
    sun = spawn(unreal.DirectionalLight, "Valley fixture sun", (0, 0, 2000), pitch=-38, yaw=120)
    sun.set_editor_property("is_spatially_loaded", False)
    sunlight = sun.get_component_by_class(unreal.DirectionalLightComponent)
    sunlight.set_mobility(unreal.ComponentMobility.MOVABLE)
    sunlight.set_editor_property("intensity", 2.7)
    sunlight.set_editor_property("atmosphere_sun_light", True)
    sky = spawn(unreal.SkyAtmosphere, "Valley fixture atmosphere", (0, 0, 0))
    sky.set_editor_property("is_spatially_loaded", False)


def main():
    if ASSETS.does_asset_exist(MAP):
        raise RuntimeError(f"{MAP} exists. Generate a fresh isolated project to preserve previously authored maps.")

    mode = unreal.load_class(None, "/Script/TNWKWorld.TNWKValleyProxyGameMode")
    if mode is None:
        raise RuntimeError("Build TNWKWorld before generating the valley")
    if not LEVELS.new_level(MAP, True):
        raise RuntimeError(f"Could not create {MAP}")
    world = EDITOR.get_editor_world()
    world_settings = world.get_world_settings()
    world_settings.set_editor_property("default_game_mode", mode)

    settings_class = unreal.load_class(None, "/Script/TNWKWorld.TNWKStreamingSettings")
    settings = data_asset("DA_StreamingSettings", settings_class)
    save(settings)
    distant = hlod_layer("HLOD1_Distant", unreal.HLODLayerType.MESH_SIMPLIFY)
    merged = hlod_layer("HLOD0_Merged", unreal.HLODLayerType.MESH_MERGE, distant)
    setup_partition(world, merged, distant)
    cube, cone = mesh_copy("Cube"), mesh_copy("Cone")
    colors = ((0.25, 0.19, 0.09), (0.27, 0.22, 0.12), (0.29, 0.23, 0.13))
    ground = [surface(f"TEMP_ValleyGround{index}", tint) for index, tint in enumerate(colors)]
    timber = surface("TEMP_ValleyCedar", (0.27, 0.13, 0.057))
    ridge = surface("TEMP_ValleyRidge", (0.22, 0.20, 0.16))
    valley_surface(cube, ground, ridge, merged)
    mountain_ring(cone, ridge, distant)
    mercy_landmark(cube, timber, merged)
    toggle_fixture(cube, timber)
    light_scene()
    start = spawn(unreal.PlayerStart, "Mercy starting point", (0, 0, 95))
    start.set_editor_property("is_spatially_loaded", False)
    if not LEVELS.save_current_level() or not unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True):
        raise RuntimeError(f"Could not save {MAP} and its external actors")
    unreal.log(f"Generated {MAP}; run WorldPartitionHLODsBuilder separately before cooking.")


if __name__ == "__main__":
    main()
